/* music.c: the tunes, the jingles over them, and the way in for every sound effect. One sequence
 * player plays the level's tune, a second one jingles; both wait for the old tune to end before
 * the next begins. The tunes of the DS cartridge have the numbers behind the cartridge's own; for them the
 * player of tuneplayer.c takes the first one's place.
 */
#include <stdio.h>
#include <stdlib.h>
#include "game.h"
#include "alibrary.h"
#include "netrace.h"

#define AUDIO_COLOUR 0xFFFFFF
#define CHANNELS AL_CHANNELS
#define GROUPS 64
#define VOLUME_FULL 256
#define GROUP_FULL 32767
#define TICKS_A_SECOND 60.0f
#define US_A_MINUTE 60000000
#define TICK_MS (1000.0f / 60.0f)
#define DELAYED_SOUNDS 8        /* room is made for so many at a time */
#define NO_CHANNEL 100
#define NO_MASK -1
#define NO_TEMPO 182            /* beats a minute while no tune plays */

typedef struct DelayedSound {
    u16 soundId;
    s16 delay;                  /* ticks */
    SoundState **handle;
} DelayedSound;

extern const SequenceTable *gSequences;
extern u8 *gMusicBuffer;                /* the tune's bytes, which its player writes to */
extern u8 *gJingleBuffer;
extern u8 gMusicId;
extern u8 gJingleId;
extern s32 gMusicStartTempo;
extern const ALBank *gMusicBank;
extern const ALBank *gSoundBank;
extern const SoundDef *gSoundTable;
extern const MusicDef *gMusicTable;
extern s32 gSoundCount;
extern s32 gMusicCount;
extern s16 gMusicTempo;
extern f32 gMusicBeatTime;              /* milliseconds into two beats */
extern s32 gMusicFadeTime;
extern s32 gMusicFadeLength;            /* above 0 fades in, below 0 out */
extern u8 gMusicStarted;
extern u8 gJingleStarted;
static DelayedSound *gDelayedSounds;
static s32 gDelayedSoundRoom;
extern ALCSeq gMusicSeq;
extern ALCSeq gJingleSeq;
extern u8 gAudioVolumeMode;
extern u8 gAudioMuteMode;
extern s32 gMusicNextChannels;
extern SoundState *gSoundUnownedAt;
extern SoundState *gSoundUnownedRaw;
extern ALCSPlayer *gMusicPlayer;
extern ALCSPlayer *gJinglePlayer;
extern u8 gMusicLevel;
extern u8 gJingleVolume;
extern u8 gMusicOn;
extern u8 gJingleLocked;
extern s32 gMusicLocked;
extern u32 gMusicBeatCount;             /* gMusicTicks at the last musicBeat */
static u32 gMusicTicks;                 /* the time musicBeat goes by */
extern f32 gMusicFade;
extern s32 gMusicMasterVolume;
extern s32 gDelayedSoundCount;
extern u8 gMusicNext;
extern u8 gJingleNext;
extern s32 gAudioVolume;

/* @implements 0x80000450 us musicInit
   WHAT IT DOES: sets up all sound: banks, tables, synthesizer, both sequence players, sound player
   HOW: the banks and tables are the pack's. The buffers of the players' tunes have room for the longest
   WAITS: no
   entry: nothing; exit: the mixer's thread runs */
void musicInit(void) {
    const SoundTable *sounds;
    const MusicTable *tunes;
    s32 i;
    s32 longest;

    MachineSoundLock();
    gSoundBank = packFile(PACK_SOUND, PACK_SOUND_BANK);
    gMusicBank = packFile(PACK_SOUND, PACK_SOUND_MUSIC_BANK);
    sounds = packFile(PACK_SOUND, PACK_SOUND_TABLE);
    gSoundTable = sounds->sounds;
    gSoundCount = sounds->count;
    tunes = packFile(PACK_SOUND, PACK_SOUND_MUSIC_TABLE);
    gMusicTable = tunes->tunes;
    gMusicCount = tunes->count;
    gSequences = packFile(PACK_SOUND, PACK_SOUND_SEQUENCES);
    longest = 0;
    for (i = 0; i < gSequences->count; i++) {
        if (longest < gSequences->sequences[i].size) {
            longest = gSequences->sequences[i].size;
        }
    }
    synthNew();
    gMusicPlayer = musicNewPlayer();
    gJinglePlayer = musicNewPlayer();
    gMusicBuffer = memAllocOutside(longest, AUDIO_COLOUR);
    gJingleBuffer = memAllocOutside(longest, AUDIO_COLOUR);
    soundPlayerInit();
    audioSetMuteMode(0);
    gMusicLocked = FALSE;
    gMusicStarted = FALSE;
    gJingleStarted = FALSE;
    gDelayedSoundCount = 0;
    gAudioVolumeMode = 0;
    gAudioMuteMode = 0;
    MachineSoundUnlock();
    MachineSoundStart();
}

/* @implements 0x80000890 us audioFullVolume
   WHAT IT DOES: puts the volume groups back to full
   HOW: only with no mute mode on and when asked with 0
   WAITS: no
   entry: 0 for full volume; exit: nothing */
void audioFullVolume(u8 mode) {
    if (gAudioMuteMode == 0) {
        gAudioVolumeMode = mode;
        if (gAudioVolumeMode == 0) {
            gAudioVolume = VOLUME_FULL;
            musicSetVolume(gMusicLevel);
            soundSetGroupVolume(0, gAudioVolume * 128 - 1);
            soundSetGroupVolume(1, gAudioVolume * 128 - 1);
            soundSetGroupVolume(2, gAudioVolume * 128 - 1);
            soundSetGroupVolume(4, gAudioVolume * 128 - 1);
        }
    }
}

/* the volume of the tune's player, whichever it is
   entry: 0 to 32767; exit: nothing */
static void musicPlayerSetVolume(s32 volume) {
    alCSPSetVol(gMusicPlayer, volume);
    tuneSetVolume(volume);
}

/* @implements 0x80000968 us audioSetMuteMode
   WHAT IT DOES: picks which volume groups are heard
   HOW: 0 all; 1 (paused) only group 1, the music at a quarter; 2 all but group 0; 3 only group 1
   WAITS: no
   entry: the mode; exit: it is kept in gAudioMuteMode */
void audioSetMuteMode(s32 mode) {
    switch (mode) {
        case 1:
            soundSetGroupVolume(0, 0);
            soundSetGroupVolume(1, GROUP_FULL);
            soundSetGroupVolume(2, 0);
            soundSetGroupVolume(4, 0);
            musicPlayerSetVolume((gMusicLevel * gMusicMasterVolume) >> 2);
            alCSPSetVol(gJinglePlayer, 0);
            break;
        case 2:
            soundSetGroupVolume(0, 0);
            soundSetGroupVolume(1, GROUP_FULL);
            soundSetGroupVolume(2, GROUP_FULL);
            soundSetGroupVolume(4, GROUP_FULL);
            break;
        case 3:
            soundSetGroupVolume(0, 0);
            soundSetGroupVolume(1, GROUP_FULL);
            soundSetGroupVolume(2, 0);
            soundSetGroupVolume(4, 0);
            break;
        default:
            soundSetGroupVolume(0, GROUP_FULL);
            soundSetGroupVolume(1, GROUP_FULL);
            soundSetGroupVolume(2, GROUP_FULL);
            soundSetGroupVolume(4, GROUP_FULL);
            musicPlayerSetVolume(gMusicLevel * gMusicMasterVolume);
            alCSPSetVol(gJinglePlayer, soundGetMasterVolume() * gJingleVolume);
            break;
    }
    gAudioMuteMode = mode;
}

/* @implements 0x80000B18 us musicLock
   WHAT IT DOES: keeps the tune as it is: no other starts and it does not stop
   HOW: a flag
   WAITS: no
   entry: nothing; exit: nothing */
void musicLock(void) {
    gMusicLocked = TRUE;
}

/* @implements 0x80000B28 us musicUnlock
   WHAT IT DOES: lets tunes change again
   HOW: a flag
   WAITS: no
   entry: nothing; exit: nothing */
void musicUnlock(void) {
    gMusicLocked = FALSE;
}

/* @implements 0x80000B34 us musicPlay
   WHAT IT DOES: changes to another tune
   HOW: queues it; musicUpdate starts it when the old one has ended
   WAITS: no
   entry: the tune; exit: nothing */
void musicPlay(u8 id) {
    if (!netRaceTells(TELLS_MUSIC, id)) {
        return;
    }
    if (!gMusicLocked && gMusicMasterVolume != 0) {
        gMusicId = id;
        gMusicLevel = 127;
        if (gMusicOn) {
            musicQueue(gMusicId, gMusicPlayer);
        }
        gMusicStartTempo = alCSPGetTempo(gMusicPlayer);
        gMusicBeatCount = gMusicTicks;
        gMusicStarted = TRUE;
        gMusicNextChannels = NO_MASK;
    }
}

/* @implements 0x80000C68 us musicSetLeastFxMix
   WHAT IT DOES: sends controller 95 to the tune's player (unreached)
   HOW: with seqpSetLeastFxMix
   WAITS: no
   entry: the value; exit: nothing */
void musicSetLeastFxMix(u8 value) {
    seqpSetLeastFxMix(gMusicPlayer, value);
}

/* @implements 0x80000C98 us musicFade
   WHAT IT DOES: starts a fade of the tune
   HOW: sets its length in ticks; musicUpdate does the fading
   WAITS: no
   entry: 256ths of a second, below 0 to fade out; exit: nothing */
void musicFade(s32 length) {
    gMusicFadeTime = 0;
    gMusicFadeLength = (length * 60) >> 8;
}

/* @implements 0x80000CBC us musicFadeCancel
   WHAT IT DOES: ends a fade at once with the tune at its full volume
   HOW: clears the fade and sets the volume again
   WAITS: no
   entry: nothing; exit: nothing */
void musicFadeCancel(void) {
    gMusicFadeTime = 0;
    gMusicFadeLength = 0;
    gMusicFade = 1.0f;
    musicSetVolume(gMusicLevel);
}

/* @implements 0x80000D00 us musicUpdate
   WHAT IT DOES: a frame of the fade, the delayed sounds, the queued tune and jingle, the tempo
   HOW: the tempo is read from the player once a tune without a set one has begun
   WAITS: no
   entry: ticks since the last frame; exit: nothing
   The original moved only the first of the delayed sounds down when one had played: of three that
   waited the last was lost. */
void musicUpdate(u8 ticks) {
    s32 i;
    s32 j;

    gMusicTicks += ticks;
    if (gMusicFadeLength > 0) {
        gMusicFadeTime += ticks;
        gMusicFade = (f32) gMusicFadeTime / (f32) gMusicFadeLength;
        if (gMusicFade > 1.0) {
            gMusicFade = 1.0f;
            gMusicFadeTime = 0;
            gMusicFadeLength = 0;
        }
        musicSetVolume(gMusicLevel);
    } else if (gMusicFadeLength < 0) {
        gMusicFadeTime -= ticks;
        gMusicFade = 1.0f - (f32) gMusicFadeTime / (f32) gMusicFadeLength;
        if (gMusicFade < 0.0) {
            gMusicFade = 0.0f;
            gMusicFadeTime = 0;
            gMusicFadeLength = 0;
        }
        musicSetVolume(gMusicLevel);
    }
    if (gDelayedSoundCount > 0) {
        i = 0;
        while (i < gDelayedSoundCount) {
            gDelayedSounds[i].delay -= ticks;
            if (gDelayedSounds[i].delay <= 0) {
                soundPlay(gDelayedSounds[i].soundId, gDelayedSounds[i].handle);
                gDelayedSoundCount--;
                for (j = i; j < gDelayedSoundCount; j++) {
                    gDelayedSounds[j] = gDelayedSounds[j + 1];
                }
            } else {
                i++;
            }
        }
    }
    musicStartQueued(gMusicPlayer, gMusicBuffer, &gMusicNext, &gMusicSeq);
    musicStartQueued(gJinglePlayer, gJingleBuffer, &gJingleNext, &gJingleSeq);
    if (gMusicTempo == -1) {
        s32 beat;

        beat = alCSPGetTempo(gMusicPlayer);
        if (beat > 0) {
            gMusicTempo = US_A_MINUTE / beat;
        }
    }
}

/* @implements 0x80000FDC us soundPlayDelayed
   WHAT IT DOES: plays a sound after a time
   HOW: musicUpdate counts it down
   WAITS: no
   entry: the sound, its owner's pointer, seconds; exit: nothing */
void soundPlayDelayed(u16 id, SoundState **handle, f32 seconds) {
    if (netRaceIsTicking()) {
        return;
    }
    if (gDelayedSoundCount == gDelayedSoundRoom) {
        gDelayedSoundRoom += DELAYED_SOUNDS;
        gDelayedSounds = realloc(gDelayedSounds, gDelayedSoundRoom * sizeof(DelayedSound));
        if (gDelayedSounds == NULL) {
            fprintf(stderr, "dkr: no memory for the sounds that wait\n");
            abort();
        }
    }
    gDelayedSounds[gDelayedSoundCount].soundId = id;
    gDelayedSounds[gDelayedSoundCount].delay = seconds * TICKS_A_SECOND;
    gDelayedSounds[gDelayedSoundCount].handle = handle;
    gDelayedSoundCount++;
}

/* @implements 0x80001050 us soundCancelDelayed
   WHAT IT DOES: forgets the sounds that wait
   HOW: sets their count to 0
   WAITS: no
   entry: nothing; exit: nothing */
void soundCancelDelayed(void) {
    gDelayedSoundCount = 0;
}

/* Memory of the game's is given back: no sound that waits has its owner there any more
   entry: the memory, its size */
void soundForgetDelayed(const void *memory, size_t size) {
    const u8 *from;
    const u8 *owner;
    s32 i;

    from = memory;
    for (i = 0; i < gDelayedSoundCount; i++) {
        owner = (const u8 *) gDelayedSounds[i].handle;
        if (owner >= from && owner < from + size) {
            gDelayedSounds[i].handle = NULL;
        }
    }
}

/* @implements 0x8000105C us musicGetChannels
   WHAT IT DOES: gives the tune's channels that are on
   HOW: the player's mask
   WAITS: no
   entry: nothing; exit: a bit for each channel */
u16 musicGetChannels(void) {
    return gMusicPlayer->chanMask;
}

/* @implements 0x80001074 us musicSetChannels
   WHAT IT DOES: turns the tune's channels on and off
   HOW: at once, or when the queued tune has started
   WAITS: no
   entry: a bit for each channel; exit: nothing */
void musicSetChannels(u16 mask) {
    s32 i;

    if (gMusicNext != 0) {
        gMusicNextChannels = mask;
    } else {
        MachineSoundLock();
        gMusicPlayer->chanMask = mask;
        for (i = 0; i != CHANNELS; i++) {
            if (mask & (1 << i)) {
                musicChannelOn(i);
            } else {
                musicChannelOff(i);
            }
        }
        MachineSoundUnlock();
    }
}

/* musicNextChannel: turns a channel of the queued tune on or off, for when it starts. The player would
   lose the order: the old tune's end drops what waits and turns every channel on. On the console the
   old tune had mostly ended while a level was loaded, which here takes no time
   entry: the channel, 1 for on; exit: 0 when no tune is queued, and nothing is done */
static s32 musicNextChannel(u8 chan, s32 on) {
    if (gMusicNext == 0) {
        return FALSE;
    }
    if (gMusicNextChannels == NO_MASK) {
        gMusicNextChannels = (1 << CHANNELS) - 1;
    }
    if (on) {
        gMusicNextChannels |= 1 << chan;
    } else {
        gMusicNextChannels &= ~(1 << chan);
    }
    return TRUE;
}

/* @implements 0x80001114 us musicChannelOff
   WHAT IT DOES: turns one channel of the tune off
   HOW: with the player's controller 106, or when the queued tune has started
   WAITS: no
   entry: the channel; exit: nothing */
void musicChannelOff(u8 chan) {
    if (chan < CHANNELS && !musicNextChannel(chan, FALSE)) {
        seqpChannelOff(gMusicPlayer, chan);
    }
}

/* @implements 0x8000114C us musicChannelIsOff
   WHAT IT DOES: says whether a channel of the tune is off
   HOW: by the player's mask
   WAITS: no
   entry: the channel; exit: 1 when off */
s32 musicChannelIsOff(s32 chan) {
    return (gMusicPlayer->chanMask & (1 << chan)) == 0;
}

/* @implements 0x80001170 us musicChannelOn
   WHAT IT DOES: turns one channel of the tune on
   HOW: with the player's controller 108, or when the queued tune has started
   WAITS: no
   entry: the channel; exit: nothing */
void musicChannelOn(u8 chan) {
    if (chan < CHANNELS && !musicNextChannel(chan, TRUE)) {
        seqpChannelOn(gMusicPlayer, chan);
    }
}

/* @implements 0x800011A8 us musicChannelSetPan
   WHAT IT DOES: sets the place of a channel of the tune between left and right
   HOW: with the library
   WAITS: no
   entry: the channel, 0 to 127; exit: nothing */
void musicChannelSetPan(u8 chan, u8 pan) {
    if (chan < CHANNELS) {
        alCSPSetChlPan(gMusicPlayer, chan, pan);
    }
}

/* @implements 0x800011E8 us musicChannelSetVolume
   WHAT IT DOES: sets the volume of a channel of the tune
   HOW: with the library
   WAITS: no
   entry: the channel, 0 to 127; exit: nothing */
void musicChannelSetVolume(u8 chan, u8 volume) {
    if (chan < CHANNELS) {
        alCSPSetChlVol(gMusicPlayer, chan, volume);
    }
}

/* @implements 0x80001228 us musicChannelGetVolume
   WHAT IT DOES: gives the volume of a channel of the tune (unreached)
   HOW: with the library
   WAITS: no
   entry: the channel; exit: 0 to 127 */
u8 musicChannelGetVolume(u8 chan) {
    if (chan >= CHANNELS) {
        return 0;
    }
    return alCSPGetChlVol(gMusicPlayer, chan);
}

/* @implements 0x80001268 us musicChannelSetFade
   WHAT IT DOES: sets the second volume of a channel of the tune
   HOW: with the player's controller 8
   WAITS: no
   entry: the channel, 0 to 127; exit: nothing */
void musicChannelSetFade(u8 chan, u8 fade) {
    if (chan < CHANNELS) {
        seqpSetChannelFade(gMusicPlayer, chan, fade);
    }
}

/* @implements 0x800012A8 us musicChannelGetFade
   WHAT IT DOES: gives the second volume of a channel of the tune
   HOW: from the player's channel
   WAITS: no
   entry: the channel; exit: 0 to 127 */
u8 musicChannelGetFade(u8 chan) {
    if (chan >= CHANNELS) {
        return 0;
    }
    return seqpGetChannelFade(gMusicPlayer, chan);
}

/* @implements 0x800012E8 us musicChannelsReset
   WHAT IT DOES: turns all channels of the tune on at full volume
   HOW: one after the other, unless the tune is locked
   WAITS: no
   entry: nothing; exit: nothing */
void musicChannelsReset(void) {
    s32 i;

    if (!gMusicLocked) {
        for (i = 0; i != CHANNELS; i++) {
            musicChannelOn(i);
            musicChannelSetFade(i, 127);
            musicChannelSetVolume(i, 127);
        }
    }
}

/* @implements 0x80001358 us musicCrossFade
   WHAT IT DOES: raises one channel of the tune and lowers another by the same step (unreached)
   HOW: kept inside 0 to 127; 100 stands for no channel
   WAITS: no
   entry: the channel to raise, the one to lower, the step; exit: the volume of the lowered one.
   The original's fault: with neither channel the result is what the stack held. */
u8 musicCrossFade(u8 up, u8 down, s32 step) {
    u8 upVolume;
    u8 downVolume;

    if (up != NO_CHANNEL) {
        upVolume = alCSPGetChlVol(gMusicPlayer, up) + step;
        if (upVolume > 127) {
            upVolume = 127;
        }
        alCSPSetChlVol(gMusicPlayer, up, upVolume);
    }
    if (down != NO_CHANNEL) {
        downVolume = alCSPGetChlVol(gMusicPlayer, down);
        if (downVolume > step) {
            downVolume -= step;
        } else {
            downVolume = 0;
        }
        alCSPSetChlVol(gMusicPlayer, down, downVolume);
        return downVolume;
    }
    return 127 - upVolume;
}

/* @implements 0x80001440 us musicGetEffectMixes
   WHAT IT DOES: gives the effect mix of every channel of the tune (unreached)
   HOW: with the library
   WAITS: no
   entry: a byte for each channel; exit: they are set */
void musicGetEffectMixes(u8 *mixes) {
    s32 i;

    for (i = 0; i < gMusicPlayer->maxChannels; i++) {
        mixes[i] = alCSPGetChlFXMix(gMusicPlayer, i);
    }
}

/* @implements 0x800014BC us musicScaleTempo
   WHAT IT DOES: makes the tune faster or slower
   HOW: the tempo in the low byte of gMusicTempo times the scale
   WAITS: no
   entry: the scale; exit: nothing */
void musicScaleTempo(f32 scale) {
    if (!netRaceTells(TELLS_MUSIC, -1)) {
        return;
    }
    musicSetTempo((u8) musicGetTempo() * scale);
}

/* @implements 0x80001534 us musicSetTempo
   WHAT IT DOES: sets the tune's tempo
   HOW: beats a minute into microseconds a beat; 0 does nothing
   WAITS: no
   entry: beats a minute; exit: nothing */
void musicSetTempo(s32 tempo) {
    if (tempo != 0) {
        alCSPSetTempo(gMusicPlayer, 1.0f / tempo * 60000000.0f);
        tuneSetTempo(tempo);
        gMusicTempo = tempo;
    }
}

/* @implements 0x800015B8 us musicGetTempo
   WHAT IT DOES: gives the tune's tempo
   HOW: as it was set or read last
   WAITS: no
   entry: nothing; exit: beats a minute */
s16 musicGetTempo(void) {
    return gMusicTempo;
}

/* @implements 0x800015C8 us musicIsPlaying
   WHAT IT DOES: says whether a tune sounds
   HOW: by the player's state
   WAITS: no
   entry: nothing; exit: 1 when it does */
u8 musicIsPlaying(void) {
    return alCSPGetState(gMusicPlayer) == AL_PLAYING || tuneIsPlaying();
}

/* @implements 0x800015F8 us musicBeat
   WHAT IT DOES: gives how far the time is into two beats of the tune
   HOW: adds the ticks since the last call and takes whole double beats off
   WAITS: no
   entry: nothing; exit: 0 to 1; with no tune the tempo is 182, and also until a tune's own is known */
f32 musicBeat(void) {
    f32 period;

    if (netRaceIsTicking()) {
        return (f32) (netRaceTick() % 40) / 40.0f;      /* what is run must not depend on what is heard */
    }
    gMusicBeatTime += (gMusicTicks - gMusicBeatCount) * TICK_MS;
    if (!gMusicStarted) {
        gMusicTempo = NO_TEMPO;
    }
    period = 120000.0f / (gMusicTempo > 0 ? gMusicTempo : NO_TEMPO);
    while (period < gMusicBeatTime) {
        gMusicBeatTime -= period;
    }
    gMusicBeatCount = gMusicTicks;
    return gMusicBeatTime / period;
}

/* @implements 0x80001728 us musicGetDef
   WHAT IT DOES: gives a tune's row of the table (unreached)
   HOW: copies its three bytes
   WAITS: no
   entry: the tune, where its tempo, volume and reverb go; exit: they are set */
void musicGetDef(u8 id, u8 *tempo, u8 *volume, u8 *reverb) {
    *tempo = gMusicTable[id].tempo;
    *volume = gMusicTable[id].volume;
    *reverb = gMusicTable[id].reverb;
}

/* @implements 0x80001784 us jinglePlay
   WHAT IT DOES: plays a jingle over the tune
   HOW: queues it, unless a locked one sounds
   WAITS: no
   entry: the jingle; exit: nothing */
void jinglePlay(u8 id) {
    if (!netRaceTells(TELLS_MUSIC, 256 + id)) {
        return;
    }
    if (jingleGetLocked() == 0) {
        gJingleId = id;
        musicQueue(gJingleId, gJinglePlayer);
        gJingleStarted = TRUE;
    }
}

/* @implements 0x800017D4 us jingleSetTempo
   WHAT IT DOES: sets the jingle's tempo
   HOW: beats a minute into microseconds a beat
   WAITS: no
   entry: beats a minute, not 0; exit: nothing */
void jingleSetTempo(s32 tempo) {
    alCSPSetTempo(gJinglePlayer, 1.0f / tempo * 60000000.0f);
}

/* @implements 0x80001844 us musicStop
   WHAT IT DOES: stops the tune
   HOW: unless it is locked
   WAITS: no
   entry: nothing; exit: nothing */
void musicStop(void) {
    if (!gMusicLocked) {
        musicStopPlayer(gMusicPlayer);
    }
}

/* @implements 0x80001878 us musicTurnOn
   WHAT IT DOES: turns the music on or off (unreached)
   HOW: starts the last tune again or stops it
   WAITS: no
   entry: 1 for on; exit: nothing */
void musicTurnOn(u8 on) {
    if (on != gMusicOn) {
        gMusicOn = on;
        if (on) {
            musicPlay(gMusicId);
        } else {
            musicStop();
        }
    }
}

/* @implements 0x800018D0 us musicIsOn
   WHAT IT DOES: says whether the music is turned on (unreached)
   HOW: a flag
   WAITS: no
   entry: nothing; exit: 1 when on */
u8 musicIsOn(void) {
    return gMusicOn;
}

/* @implements 0x800018E0 us jingleStop
   WHAT IT DOES: stops the jingle
   HOW: unless a locked one sounds
   WAITS: no
   entry: nothing; exit: nothing */
void jingleStop(void) {
    if (jingleGetLocked() == 0) {
        gJingleId = 0;
        musicStopPlayer(gJinglePlayer);
    }
}

/* @implements 0x80001918 us musicGetPlaying
   WHAT IT DOES: gives the tune that sounds
   HOW: by the player's state
   WAITS: no
   entry: nothing; exit: the tune, 0 for none */
u8 musicGetPlaying(void) {
    if (gMusicId != 0 && (gMusicPlayer->state == AL_PLAYING || tuneIsPlaying())) {
        return gMusicId;
    }
    return 0;
}

/* @implements 0x80001954 us musicGetNext
   WHAT IT DOES: gives the tune that is queued, or else the one that plays (unreached)
   HOW: from the two variables
   WAITS: no
   entry: nothing; exit: the tune */
u8 musicGetNext(void) {
    if (gMusicNext != 0) {
        return gMusicNext;
    }
    return gMusicId;
}

/* @implements 0x80001980 us jingleGetId
   WHAT IT DOES: gives the jingle that was played last
   HOW: from its variable
   WAITS: no
   entry: nothing; exit: the jingle, 0 for none */
u8 jingleGetId(void) {
    return gJingleId;
}

/* @implements 0x80001990 us musicSetVolume
   WHAT IT DOES: sets the tune's volume
   HOW: times the option's volume, the fade and gAudioVolume
   WAITS: no
   entry: 0 to 127; exit: nothing */
void musicSetVolume(u8 volume) {
    f32 level;

    gMusicLevel = volume;
    level = gMusicLevel * gMusicMasterVolume * gMusicFade;
    musicPlayerSetVolume((s32) (gAudioVolume * level) >> 8);
}

/* @implements 0x80001A3C us musicSetMasterVolume
   WHAT IT DOES: sets the option's music volume
   HOW: at most 256; the tune's volume is worked out again
   WAITS: no
   entry: 0 to 256; exit: nothing */
void musicSetMasterVolume(u32 volume) {
    f32 level;

    if (volume > VOLUME_FULL) {
        volume = VOLUME_FULL;
    }
    gMusicMasterVolume = volume;
    level = gMusicLevel * gMusicMasterVolume * gMusicFade;
    musicPlayerSetVolume((s32) (gAudioVolume * level) >> 8);
}

/* @implements 0x80001AEC us musicGetVolume
   WHAT IT DOES: gives the tune's volume
   HOW: from its variable
   WAITS: no
   entry: nothing; exit: 0 to 127 */
u8 musicGetVolume(void) {
    return gMusicLevel;
}

/* @implements 0x80001AFC us musicGetMasterVolume
   WHAT IT DOES: gives the option's music volume
   HOW: from its variable
   WAITS: no
   entry: nothing; exit: 0 to 256 */
s32 musicGetMasterVolume(void) {
    return gMusicMasterVolume;
}

/* @implements 0x80001B0C us jingleSetVolume
   WHAT IT DOES: sets the jingle's volume
   HOW: times the option's sound volume
   WAITS: no
   entry: 0 to 127; exit: nothing */
void jingleSetVolume(u8 volume) {
    gJingleVolume = volume;
    alCSPSetVol(gJinglePlayer, soundGetMasterVolume() * gJingleVolume);
}

/* @implements 0x80001B58 us jingleSetPan
   WHAT IT DOES: sets the place of the whole jingle between left and right
   HOW: on all its channels
   WAITS: no
   entry: 0 to 127; exit: nothing */
void jingleSetPan(u8 pan) {
    s32 i;

    for (i = 0; i != CHANNELS; i++) {
        alCSPSetChlPan(gJinglePlayer, i, pan);
    }
}

/* @implements 0x80001BC0 us jinglePlayLocked
   WHAT IT DOES: plays a jingle no other can cut off
   HOW: jingleGetLocked gives it until it ends
   WAITS: no
   entry: the jingle; exit: nothing */
void jinglePlayLocked(u8 id) {
    gJingleLocked = TRUE;
    gJingleId = id;
    musicQueue(gJingleId, gJinglePlayer);
}

/* @implements 0x80001C08 us jingleGetLocked
   WHAT IT DOES: gives the locked jingle while it sounds
   HOW: when it has ended the lock is taken off
   WAITS: no
   entry: nothing; exit: the jingle, 0 for none */
u8 jingleGetLocked(void) {
    if (netRaceIsTicking()) {
        return 0;
    }
    if (gJingleId != 0 && gJingleLocked && gJinglePlayer->state == AL_PLAYING) {
        return gJingleId;
    }
    gJingleLocked = FALSE;
    return 0;
}

/* @implements 0x80001C5C us soundSetAllGroupVolumes
   WHAT IT DOES: sets the volume of every group of sounds (unreached)
   HOW: one after the other
   WAITS: no
   entry: 0 to 127; exit: nothing */
void soundSetAllGroupVolumes(u16 volume) {
    s32 i;
    u16 level;

    level = volume << 8;
    for (i = 0; i != GROUPS; i++) {
        soundSetGroupVolume(i, level);
    }
}

/* @implements 0x80001CB8 us soundGetRange
   WHAT IT DOES: gives how far a sound is heard
   HOW: from the table
   WAITS: no
   entry: the sound; exit: its range, 0 for no such sound */
u16 soundGetRange(u16 id) {
    if (gSoundCount < id) {
        return 0;
    }
    return gSoundTable[id].range;
}

/* @implements 0x80001D04 us soundPlay
   WHAT IT DOES: plays a sound of the table
   HOW: its bank sound with the row's volume and pitch
   WAITS: no
   entry: the sound, the owner's pointer or NULL; exit: the pointer is set, NULL for no sound */
void soundPlay(u16 id, SoundState **handle) {
    static SoundState *unowned;
    f32 pitch;
    s32 soundId;

    if (gSoundCount < id) {
        if (handle != NULL) {
            *handle = NULL;
        }
        return;
    }
    if (netRaceIsTicking()) {
        netSoundPlay(id, FALSE, FALSE, 0.0f, 0.0f, 0.0f, handle);
        return;
    }
    soundId = gSoundTable[id].soundId;
    if (soundId == 0) {
        if (handle != NULL) {
            *handle = NULL;
        }
        return;
    }
    pitch = gSoundTable[id].pitch / 100.0f;
    if (handle == NULL) {
        handle = &unowned;
    }
    MachineSoundLock();
    soundStartChain(gSoundBank, soundId, handle);
    if (*handle != NULL) {
        soundSend(*handle, SOUND_EVT_VOLUME, gSoundTable[id].volume << 8);
        soundSend(*handle, SOUND_EVT_PITCH, *(u32 *) &pitch);
    }
    MachineSoundUnlock();
}

/* @implements 0x80001EA8 us soundPlayAt
   WHAT IT DOES: plays a sound with the reverb of a place
   HOW: soundPlay, then the reverb lines near the place
   WAITS: no
   entry: the sound, the place, the owner's pointer or NULL; exit: as soundPlay */
void soundPlayAt(u16 id, f32 x, f32 y, f32 z, SoundState **handle) {
    if (netRaceIsTicking() && id <= gSoundCount) {
        netSoundPlay(id, FALSE, TRUE, x, y, z, handle);
        return;
    }
    if (handle == NULL) {
        handle = &gSoundUnownedAt;
    }
    soundPlay(id, handle);
    if (*handle != NULL) {
        soundSetReverbAt(*handle, x, y, z);
    }
}

/* @implements 0x80001F14 us soundPlayRaw
   WHAT IT DOES: plays a sound of the bank as it is
   HOW: without the table
   WAITS: no
   entry: the bank's sound, from 1, the owner's pointer or NULL; exit: the pointer is set */
void soundPlayRaw(u16 id, SoundState **handle) {
    if (id <= 0 || soundBankCount() < id) {
        if (handle != NULL) {
            *handle = NULL;
        }
    } else if (netRaceIsTicking()) {
        netSoundPlay(id, TRUE, FALSE, 0.0f, 0.0f, 0.0f, handle);
    } else if (handle != NULL) {
        soundStart(gSoundBank, id, handle);
    } else {
        soundStart(gSoundBank, id, &gSoundUnownedRaw);
    }
}

/* @implements 0x80001FB8 us soundSetVolumeOf
   WHAT IT DOES: sets a sound's volume as a part of its row's volume
   HOW: 127 is the row's own
   WAITS: no
   entry: the sound, its state or NULL, 0 to 127; exit: nothing */
void soundSetVolumeOf(u16 id, SoundState *state, u8 volume) {
    s32 scaled;

    scaled = (s32) (gSoundTable[id].volume * (volume / 127.0f)) << 8;
    if (state != NULL) {
        soundSend(state, SOUND_EVT_VOLUME, scaled);
    }
}

/* @implements 0x8000208C us soundSetVolume
   WHAT IT DOES: sets a sound's volume (unreached)
   HOW: with an event
   WAITS: no
   entry: its state or NULL, 0 to 127; exit: nothing */
void soundSetVolume(SoundState *state, u8 volume) {
    if (state != NULL) {
        soundSend(state, SOUND_EVT_VOLUME, volume << 8);
    }
}

/* @implements 0x800020BC us soundSetPitch
   WHAT IT DOES: sets a sound's pitch (unreached)
   HOW: with an event
   WAITS: no
   entry: its state or NULL, 1.0 for its own; exit: nothing */
void soundSetPitch(SoundState *state, f32 pitch) {
    if (state != NULL) {
        soundSend(state, SOUND_EVT_PITCH, *(u32 *) &pitch);
    }
}

/* @implements 0x800020E8 us soundBankCount
   WHAT IT DOES: gives how many sounds the bank holds
   HOW: of its first instrument
   WAITS: no
   entry: nothing; exit: the number */
u16 soundBankCount(void) {
    return gSoundBank->instArray[0]->soundCount;
}

/* @implements 0x80002110 us musicSequenceCount
   WHAT IT DOES: gives how many tunes there are
   HOW: from the sequence file, and those of the DS cartridge
   WAITS: no
   entry: nothing; exit: the number */
u8 musicSequenceCount(void) {
    return gSequences->count + tuneCount();
}

/* @implements 0x80002128 us soundGetTable
   WHAT IT DOES: gives the table of sounds
   HOW: into every pointer that is not NULL
   WAITS: no
   entry: where the table, its bytes and its rows go; exit: they are set */
void soundGetTable(const SoundDef **table, s32 *size, s32 *count) {
    if (table != NULL) {
        *table = gSoundTable;
    }
    if (size != NULL) {
        *size = gSoundCount * sizeof(SoundDef);
    }
    if (count != NULL) {
        *count = gSoundCount;
    }
}

/* @implements 0x8000216C us musicGetTable
   WHAT IT DOES: gives the table of tunes (unreached)
   HOW: into every pointer that is not NULL
   WAITS: no
   entry: where the table, its bytes and its rows go; exit: they are set */
void musicGetTable(const MusicDef **table, s32 *size, s32 *count) {
    if (table != NULL) {
        *table = gMusicTable;
    }
    if (size != NULL) {
        *size = gMusicCount * sizeof(MusicDef);
    }
    if (count != NULL) {
        *count = gMusicCount;
    }
}

/* @implements 0x800021B0 us soundIsLooped
   WHAT IT DOES: says whether a sound of the bank goes on until stopped
   HOW: its envelope never decays
   WAITS: no
   entry: the bank's sound, from 1; exit: 1 when it does */
u8 soundIsLooped(u16 id) {
    if (id <= 0 || gSoundBank->instArray[0]->soundCount < id) {
        return FALSE;
    }
    return gSoundBank->instArray[0]->soundArray[id - 1]->envelope->decayTime == -1;
}

/* @implements 0x80002224 us musicNewPlayer
   WHAT IT DOES: makes a sequence player
   HOW: with 16 channels and the music bank
   WAITS: no
   entry: nothing; exit: the player */
ALCSPlayer *musicNewPlayer(void) {
    ALCSPlayer *seqp;

    seqp = memAllocOutside(sizeof(ALCSPlayer), AUDIO_COLOUR);
    seqpNew(seqp);
    alCSPSetBank(seqp, gMusicBank);
    seqp->leastFxMix = 127;
    return seqp;
}

/* @implements 0x800022BC us musicQueue
   WHAT IT DOES: lets a tune or jingle follow on the one that plays
   HOW: stops the player and keeps the number for musicStartQueued
   WAITS: no
   entry: the sequence, the player; exit: nothing */
void musicQueue(u8 id, ALCSPlayer *seqp) {
    musicStopPlayer(seqp);
    if (id < (seqp == gMusicPlayer ? musicSequenceCount() : gSequences->count)) {
        if (seqp == gMusicPlayer) {
            gMusicNext = id;
        } else {
            gJingleNext = id;
        }
    }
}

/* @implements 0x8000232C us musicStartQueued
   WHAT IT DOES: starts the queued sequence once the player has stopped
   HOW: copies its bytes, for the player writes to them, and sets the volume, tempo and reverb of its row
   WAITS: no
   entry: the player, its buffer, its queued number, its sequence; exit: the number is 0 */
void musicStartQueued(ALCSPlayer *seqp, u8 *buffer, u8 *next, ALCSeq *seq) {
    const ALSequence *tune;
    s32 i;

    MachineSoundLock();
    if (alCSPGetState(seqp) == AL_STOPPED && *next >= gSequences->count) {
        if (!tuneIsBusy()) {
            musicSetVolume(127);
            tunePlay(*next - gSequences->count);
            gMusicTempo = tuneGetTempo();
            musicSetReverb(TRUE);       /* all tunes of the cartridge have it */
            gMusicId = *next;
            *next = 0;
        }
    } else if (alCSPGetState(seqp) == AL_STOPPED && *next != 0 && (seqp != gMusicPlayer || !tuneIsBusy())) {
        tune = &gSequences->sequences[*next];
        memcpy(buffer, tune->bytes, tune->size);
        alCSeqNew(seq, tune, buffer);
        alCSPSetSeq(seqp, seq);
        alCSPPlay(seqp);
        if (seqp == gMusicPlayer) {
            musicSetVolume(gMusicTable[*next].volume);
            if (gMusicTable[*next].tempo != 0) {
                musicSetTempo(gMusicTable[*next].tempo);
            } else {
                gMusicTempo = -1;
            }
            musicSetReverb(gMusicTable[*next].reverb);
            gMusicId = *next;
            if (gMusicNextChannels != NO_MASK) {
                for (i = 0; i != CHANNELS; i++) {
                    if ((1 << i) & gMusicNextChannels) {
                        seqpChannelOn(gMusicPlayer, i);
                    } else {
                        seqpChannelOff(gMusicPlayer, i);
                    }
                }
            }
        } else {
            jingleSetVolume(gMusicTable[*next].volume);
            if (gMusicTable[*next].tempo != 0) {
                jingleSetTempo(gMusicTable[*next].tempo);
            }
            gJingleId = *next;
        }
        *next = 0;
    }
    MachineSoundUnlock();
}

/* @implements 0x80002570 us musicStopPlayer
   WHAT IT DOES: stops the tune's or the jingle's player
   HOW: when it was started; its number and the queued one are forgotten
   WAITS: no
   entry: the player; exit: nothing */
void musicStopPlayer(ALCSPlayer *seqp) {
    if (seqp == gMusicPlayer && gMusicStarted) {
        alCSPStop(seqp);
        tuneStop();
        gMusicStarted = FALSE;
        gMusicId = 0;
        gMusicNext = 0;
    } else if (seqp == gJinglePlayer && gJingleStarted) {
        alCSPStop(seqp);
        gJingleStarted = FALSE;
        gJingleNext = 0;
    }
}

/* @implements 0x80002608 us musicSetReverb
   WHAT IT DOES: sets the reverb of the tune
   HOW: hands it to fxSetEnabled
   WAITS: no
   entry: the reverb; exit: nothing */
void musicSetReverb(u8 reverb) {
    fxSetEnabled(reverb);
}

/* @implements 0x80002630 us musicGetReverb
   WHAT IT DOES: gives the reverb of the tune that plays (unreached)
   HOW: from the table
   WAITS: no
   entry: nothing; exit: the reverb */
u8 musicGetReverb(void) {
    return gMusicTable[gMusicId].reverb;
}
