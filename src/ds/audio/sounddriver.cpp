/* sounddriver.cpp: the lowest layer of the game's sound over the library's: one piece of music, sixteen effects that are
   sequences, sixteen that are waves. An effect that finds no free player is to take the one with the lowest priority. */
#include "ds.h"
#include "nitro.h"
#include "sound.h"

extern "C" {

#define SOUND_PLAYERS 16

s32 NNS_SndPlayerCountPlayingSeqBySeqNo(s32 seqNo);                           /* how many players play it */
void NNS_SndWaveOutSetPan(NNSSndWaveOutHandle handle, s32 pan);
void NNS_SndWaveOutSetSpeed(NNSSndWaveOutHandle handle, s32 speed);
void NNS_SndWaveOutSetVolume(NNSSndWaveOutHandle handle, s32 volume);

/* @implements main:0201B26C ds soundInit */
void soundInit(void)
{
    MIC_Init();
    NNS_SndInit();
    soundMicInit();
    soundMicFree();
    soundReset();
    NNS_SndHandleInit(&gSoundWork.sound.music);
    for (s32 i = 0; i < SOUND_PLAYERS; i++) {
        NNS_SndHandleInit(&gSoundWork.sound.seqs[i].handle);
    }
    soundForgetMusic();
    NNS_SndUpdateDriverInfo();
}

/* @implements main:0201B2AC ds soundForgetMusic */
void soundForgetMusic(void)
{
    gSoundWork.sound.musicNo = -1;
    gSoundWork.sound.seqArc = -1;
    gSoundWork.sound.bank = -1;
    gSoundWork.sound.loadedCount = 0;
}

/* @implements main:0201B2C4 ds soundUpdate */
void soundUpdate(void)
{
    soundUpdateEffects();
}

/* @implements main:0201B2CC ds soundRunDriver */
void soundRunDriver(void)
{
    NNS_SndMain();
    NNS_SndUpdateDriverInfo();
}

/* @implements main:0201B2D8 ds soundReset */
void soundReset(void)
{
    for (s32 i = 0; i < SOUND_PLAYERS; i++) {
        gSound.waves[i].used = FALSE;
        gSound.seqs[i].used = FALSE;
    }
}

/* @implements main:0201B300 ds soundMusicStart
   nothing when it is not in memory */
void soundMusicStart(s32 musicNo)
{
    BOOL found = FALSE;

    for (s32 i = 0; i < gSoundWork.sound.loadedCount; i++) {
        if (musicNo == gSound.loaded[i]) {
            found = TRUE;
            break;
        }
    }
    if (found) {
        gSoundWork.sound.musicNo = musicNo;
        NNS_SndArcPlayerStartSeqEx(&gSound.music, 0, -1, 0x7F, musicNo);
    }
}

/* @implements main:0201B350 ds soundMusicStop */
void soundMusicStop(s32 frames)
{
    if (gSoundWork.sound.musicNo != -1) {
        NNS_SndPlayerStopSeq(&gSoundWork.sound.music, frames);
    }
}

/* @implements main:0201B370 ds soundMusicPause */
void soundMusicPause(BOOL pause)
{
    if (gSoundWork.sound.musicNo != -1) {
        NNS_SndPlayerPause(&gSoundWork.sound.music, pause);
    }
}

/* @implements main:0201B390 ds soundMusicSetTempo */
void soundMusicSetTempo(fx32 tempo)
{
    if (gSoundWork.sound.musicNo != -1) {
        NNS_SndPlayerSetTempoRatio(&gSoundWork.sound.music, tempo >> 4);
    }
}

/* @implements main:0201B3B4 ds soundMusicMoveVolume */
void soundMusicMoveVolume(s32 volume, s32 frames)
{
    if (gSoundWork.sound.musicNo != -1) {
        NNS_SndPlayerMoveVolume(&gSoundWork.sound.music, volume, frames);
    }
}

/* @implements main:0201B3D8 ds soundMusicCountPlaying */
s32 soundMusicCountPlaying(s32 musicNo)
{
    return NNS_SndPlayerCountPlayingSeqBySeqNo(musicNo);
}

/* @implements main:0201B3E0 ds soundMusicSetTrackVolume */
void soundMusicSetTrackVolume(u32 tracks, s32 volume)
{
    if (gSoundWork.sound.musicNo != -1) {
        NNS_SndPlayerSetTrackVolume(&gSoundWork.sound.music, tracks, volume);
    }
}

/* @implements main:0201B404 ds soundSeqPlay
   returns the player, -1 for none */
s32 soundSeqPlay(s32 index, s32 volume, s32 priority, BOOL loops)
{
    s32 player = soundSeqFindFree();

    if (player == -1) {
        player = soundSeqFindWeaker(priority);
        if (player != -1) {
            soundSeqStop(player);
        } else {
            return -1;
        }
    }
    if (!NNS_SndArcPlayerStartSeqArcEx(&gSoundWork.sound.seqs[player].handle, player + 16, -1, priority,
            gSoundWork.sound.seqArc, index)) {
        return -1;
    }
    gSoundWork.sound.seqs[player].priority = priority;
    gSoundWork.sound.seqs[player].used = TRUE;
    gSoundWork.sound.seqs[player].loops = loops;
    gSoundWork.sound.seqs[player].index = index;
    gSoundWork.sound.seqs[player].volume = volume;
    gSoundWork.sound.seqs[player].pan = 0;
    gSoundWork.sound.seqs[player].pitch = 0;
    gSoundWork.sound.seqs[player].started = 1;
    gSoundWork.sound.seqs[player].tempo = 256;
    NNS_SndPlayerSetVolume(&gSoundWork.sound.seqs[player].handle, volume);
    return player;
}

/* @implements main:0201B4D0 ds soundSeqStop */
void soundSeqStop(s32 player)
{
    if (gSoundWork.sound.seqs[player].used == TRUE) {
        NNS_SndPlayerStopSeq(&gSoundWork.sound.seqs[player].handle, 0);
        gSoundWork.sound.seqs[player].used = FALSE;
    }
}

/* @implements main:0201B4F8 ds soundSeqSetVolume */
void soundSeqSetVolume(s32 player, s32 volume)
{
    gSoundWork.sound.seqs[player].volume = volume;
    NNS_SndPlayerSetVolume(&gSoundWork.sound.seqs[player].handle, volume);
}

/* @implements main:0201B514 ds soundSeqSetTempo */
void soundSeqSetTempo(s32 player, s32 tempo)
{
    gSoundWork.sound.seqs[player].tempo = tempo;
    NNS_SndPlayerSetTempoRatio(&gSoundWork.sound.seqs[player].handle, tempo);
}

/* @implements main:0201B530 ds soundSeqStopAll */
void soundSeqStopAll(void)
{
    for (s32 i = 0; i < SOUND_PLAYERS; i++) {
        soundSeqStop(i);
    }
}

/* @implements main:0201B544 ds soundSeqSetPan */
void soundSeqSetPan(s32 player, s32 pan)
{
    gSoundWork.sound.seqs[player].pan = pan;
    NNS_SndPlayerSetTrackPan(&gSoundWork.sound.seqs[player].handle, 0xFFFF, gSoundWork.sound.seqs[player].pan);
}

/* @implements main:0201B56C ds soundSeqSetPitch */
void soundSeqSetPitch(s32 player, s32 pitch)
{
    gSoundWork.sound.seqs[player].pitch = pitch;
    NNS_SndPlayerSetTrackPitch(&gSoundWork.sound.seqs[player].handle, 0xFFFF, gSoundWork.sound.seqs[player].pitch);
}

/* @implements main:0201B594 ds soundSeqIsUsed */
BOOL soundSeqIsUsed(s32 player)
{
    return gSoundWork.sound.seqs[player].used ? TRUE : FALSE;
}

/* @implements main:0201B5AC ds soundSeqPause */
void soundSeqPause(s32 player, BOOL pause)
{
    NNS_SndPlayerPause(&gSoundWork.sound.seqs[player].handle, pause);
}

/* @implements main:0201B5C0 ds soundWavePlay
   format 0 has 8 bits, 1 has 16; returns the player, -1 for none */
s32 soundWavePlay(const void *data, s32 format, s32 size, s32 rate, s32 volume, s32 priority, u8 loop, u16 pan, s32 speed)
{
    s32 player = soundWaveFindFree();
    NNSSndWaveOutHandle handle;

    if (player == -1) {
        player = soundWaveFindWeaker(priority);
        if (player != -1) {
            soundWaveStop(player);
        } else {
            return -1;
        }
    }
    handle = NNS_SndWaveOutAllocChannel(player);
    if (handle == NULL) {
        return -1;
    }
    if (format == 1) {
        size >>= 1;
    }
    if (!NNS_SndWaveOutStart(handle, format, data, loop, 0, size, rate, volume, speed + 0x8000, pan)) {
        NNS_SndWaveOutFreeChannel(handle);
        return -1;
    }
    gSoundWork.sound.waves[player].priority = priority;
    gSoundWork.sound.waves[player].used = TRUE;
    gSoundWork.sound.waves[player].handle = handle;
    return player;
}

/* @implements main:0201B674 ds soundWaveStop */
void soundWaveStop(s32 player)
{
    if (gSoundWork.sound.waves[player].used == TRUE) {
        NNS_SndWaveOutStop(gSoundWork.sound.waves[player].handle);
        NNS_SndWaveOutFreeChannel(gSoundWork.sound.waves[player].handle);
        gSoundWork.sound.waves[player].used = FALSE;
    }
}

/* @implements main:0201B6A0 ds soundWaveSetVolume */
void soundWaveSetVolume(s32 player, s32 volume)
{
    NNS_SndWaveOutSetVolume(gSoundWork.sound.waves[player].handle, volume);
}

/* @implements main:0201B6B4 ds soundWaveStopAll */
void soundWaveStopAll(void)
{
    for (s32 i = 0; i < SOUND_PLAYERS; i++) {
        soundWaveStop(i);
    }
}

/* @implements main:0201B6C8 ds soundWaveSetPan */
void soundWaveSetPan(s32 player, s32 pan)
{
    NNS_SndWaveOutSetPan(gSoundWork.sound.waves[player].handle, pan);
}

/* @implements main:0201B6DC ds soundWaveSetSpeed */
void soundWaveSetSpeed(s32 player, s32 speed)
{
    NNS_SndWaveOutSetSpeed(gSoundWork.sound.waves[player].handle, speed >> 1);
}

/* @implements main:0201B6F4 ds soundWaveIsUsed */
BOOL soundWaveIsUsed(s32 player)
{
    return gSoundWork.sound.waves[player].used ? TRUE : FALSE;
}

static inline BOOL soundSeqHasPlayer(s32 player)
{
    return gSound.seqs[player].handle.player != NULL ? TRUE : FALSE;
}

static inline BOOL soundSeqIsUsedInline(s32 player)
{
    return gSound.seqs[player].used ? TRUE : FALSE;
}

/* @implements main:0201B70C ds soundUpdateEffects
   an effect that came to its end is begun again or let go */
void soundUpdateEffects(void)
{
    for (s32 i = 0; i < SOUND_PLAYERS; i++) {
        if (soundSeqIsUsedInline(i) == TRUE && !soundSeqHasPlayer(i)) {
            if (gSound.seqs[i].loops == TRUE) {
                NNS_SndArcPlayerStartSeqArcEx(&gSound.seqs[i].handle, i + 16, -1,
                    gSound.seqs[i].priority, gSoundWork.sound.seqArc, gSound.seqs[i].index);
                NNS_SndPlayerSetInitialVolume(&gSound.seqs[i].handle, gSound.seqs[i].volume);
                NNS_SndPlayerSetTrackPan(&gSound.seqs[i].handle, 0xFFFF, gSound.seqs[i].pan);
                NNS_SndPlayerSetTrackPitch(&gSound.seqs[i].handle, 0xFFFF, gSound.seqs[i].pitch);
            } else {
                gSound.seqs[i].used = FALSE;
            }
        }
    }
    for (s32 i = 0; i < SOUND_PLAYERS; i++) {
        if (gSound.waves[i].used == TRUE && !NNS_SndWaveOutIsPlaying(gSound.waves[i].handle)) {
            NNS_SndWaveOutFreeChannel(gSound.waves[i].handle);
            gSound.waves[i].used = FALSE;
        }
    }
}

/* @implements main:0201B7F4 ds soundSeqFindFree */
s32 soundSeqFindFree(void)
{
    for (s32 i = 0; i < SOUND_PLAYERS; i++) {
        if (!gSound.seqs[i].used) {
            return i;
        }
    }
    return -1;
}

/* @implements main:0201B814 ds soundSeqFindWeaker
   always -1: the priorities are compared with the number of the best player so far, a mistake of the game */
s32 soundSeqFindWeaker(u16 priority)
{
    s32 best = -1;

    for (s32 i = 0; i < SOUND_PLAYERS; i++) {
        if (gSound.seqs[i].priority < priority && gSound.seqs[i].priority < best) {
            best = i;
        }
    }
    return best;
}

/* @implements main:0201B840 ds soundWaveFindFree */
s32 soundWaveFindFree(void)
{
    for (s32 i = 0; i < SOUND_PLAYERS; i++) {
        if (!gSound.waves[i].used) {
            return i;
        }
    }
    return -1;
}

/* @implements main:0201B860 ds soundWaveFindWeaker
   with the same mistake */
s32 soundWaveFindWeaker(u16 priority)
{
    s32 best = -1;

    for (s32 i = 0; i < SOUND_PLAYERS; i++) {
        if (gSound.waves[i].priority < priority && gSound.waves[i].priority < best) {
            best = i;
        }
    }
    return best;
}

}
