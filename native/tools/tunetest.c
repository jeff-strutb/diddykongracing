/* tunetest.c: plays every tune and says whether each of its notes sounds (tunetest.sh).
 *
 *   tunetest [SECONDS [FIRST [LAST]]]
 *
 * Each tune of the cartridge is played for so many seconds (300 when left out; most go round and round)
 * with all of its channels on, first by the tunes' player, then by the jingles', without a window and as
 * fast as it goes. It is the game's own player: seqplayer.c is compiled here, with two of its calls
 * counted. A note for which its instrument has a sound was asked for; one whose voice was started sounds.
 * A line for each tune: the notes asked for, those dropped, the most voices in use at a time in the first
 * and in the second half (a voice that is never given back would show there), and the samples that reached
 * the end of the scale. The program ends with 1 when a note was dropped.
 */
#include <stdio.h>
#include <stdlib.h>
#include "game.h"
#include "alibrary.h"
#include "host.h"
#include "plat.h"
#include "packrt.h"

extern ALCSPlayer *gMusicPlayer;
extern ALCSPlayer *gJinglePlayer;

static s32 sAsked;
static s32 sStarted;

static const ALSound *countLookup(ALCSPlayer *seqp, u8 key, u8 vel, u8 chan) {
    const ALSound *sound;

    sound = seqLookupSound(seqp, key, vel, chan);
    sAsked += sound != NULL;
    return sound;
}

static void countStart(ALVoice *voice, const ALWaveTable *wave, f32 pitch, s16 volume, u8 pan, u8 fxMix,
                       s32 microseconds) {
    sStarted++;
    bootStartVoice(voice, wave, pitch, volume, pan, fxMix, microseconds);
}

#define seqLookupSound countLookup
#define bootStartVoice countStart
#include "../src/audio/seqplayer.c"
#undef seqLookupSound
#undef bootStartVoice

/* mixer.c's, which is not linked: the sound is asked for here */
void MachineSoundStart(void) {
}

static s32 sClipped;

/* a tick of the game's and its sound; exit: the voices the player uses after it */
static s32 tick(ALCSPlayer *seqp) {
    static f32 lr[2 * (SOUND_RATE / 60 + 1)];
    static s32 owed;
    ALVoiceState *vs;
    s32 frames;
    s32 voices;
    s32 i;

    musicUpdate(1);
    owed += SOUND_RATE;
    frames = owed / 60;
    owed %= 60;
    SoundMix(lr, frames);
    for (i = 0; i < 2 * frames; i++) {
        sClipped += lr[i] >= 32767 / 32768.0f || lr[i] <= -1.0f;
    }
    voices = 0;
    for (vs = seqp->vAllocHead; vs != NULL; vs = vs->next) {
        voices++;
    }
    return voices;
}

static s32 playAll(const char *who, ALCSPlayer *seqp, void (*play)(u8 id), void (*stop)(void), s32 seconds,
                   s32 first, s32 last) {
    s32 asked;
    s32 dropped;
    s32 most[2];
    s32 voices;
    s32 id;
    s32 i;

    asked = 0;
    dropped = 0;
    for (id = first; id <= last; id++) {
        sAsked = sStarted = sClipped = 0;
        most[0] = most[1] = 0;
        play(id);
        for (i = 0; i < seconds * 60; i++) {
            voices = tick(seqp);
            most[i >= seconds * 30] = MAX(most[i >= seconds * 30], voices);
        }
        printf("%s %2d: %6d notes, %5d dropped, %3d and %3d voices at the most, %d clipped\n", who, id, sAsked,
               sAsked - sStarted, most[0], most[1], sClipped);
        asked += sAsked;
        dropped += sAsked - sStarted;
        stop();
        for (i = 0; i < 60 * 60 && seqp->state != AL_STOPPED; i++) {
            tick(seqp);
        }
    }
    printf("%s in all: %d notes, %d dropped\n", who, asked, dropped);
    return dropped;
}

int main(int argc, char **argv) {
    s32 seconds;
    s32 first;
    s32 last;
    s32 dropped;

    seconds = argc > 1 ? atoi(argv[1]) : 300;
    dkr_config.headless = 1;
    dkr_os_init();
    host_init(argc, argv);
    if (!dkr_pack_load()) {
        fprintf(stderr, "tunetest: no pack\n");
        return 2;
    }
    memInit();
    musicInit();
    first = argc > 2 ? atoi(argv[2]) : 1;
    last = argc > 3 ? atoi(argv[3]) : argc > 2 ? first : musicSequenceCount() - 1;
    dropped = playAll("tune", gMusicPlayer, musicPlay, musicStop, seconds, first, last);
    dropped += playAll("jingle", gJinglePlayer, jinglePlay, jingleStop, seconds, first, last);
    return dropped != 0;
}
