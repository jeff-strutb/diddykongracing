/* synthdriver.c: the synthesizer. Lets each of its players run at the sample its next event is due,
 * mixes the voices up to the next one, and puts what they sent to the two effect buses through their
 * effects. The console had 40 voices for all to share and took one from another; here every note and
 * every sound has its own.
 */
#include <string.h>
#include "game.h"
#include "alibrary.h"

#define MAX_RATIO 1.99996       /* the resampler reads no faster */
#define UNITY 32768

const SynthTables *gSynthTables;
static ALPlayer *gPlayers;
static ALVoice *gVoices;                /* those in use */
static s32 gSamples;                    /* made since the start */
static s16 gBlock[2][AL_BLOCK];         /* the last block made, left and right */
static f32 gTuneBlock[2][AL_BLOCK];     /* what a tune of the DS cartridge adds to it */
static s32 gBlockUsed = AL_BLOCK;       /* the samples of it handed out */

/* @implements 0x80065130 us synthNew
   WHAT IT DOES: makes the synthesizer
   HOW: gives each bus its effect
   WAITS: no
   entry: nothing; exit: no players, no voices */
void synthNew(void) {
    s32 bus;

    gSynthTables = packFile(PACK_SOUND, PACK_SOUND_SYNTH);
    gPlayers = NULL;
    gVoices = NULL;
    for (bus = 0; bus < AL_BUSES; bus++) {
        fxNew(bus, gSynthTables->effects[bus]);
    }
}

/* The library's: a player joins, its first turn now */
void alSynAddPlayer(ALPlayer *client) {
    MachineSoundLock();
    client->samplesLeft = gSamples;
    client->next = gPlayers;
    gPlayers = client;
    MachineSoundUnlock();
}

/* @implements 0x800657EC us synthNextPlayer
   WHAT IT DOES: finds the player whose turn comes first
   HOW: the least samples from now
   WAITS: no
   entry: nothing; exit: the player, NULL when there is none */
static ALPlayer *synthNextPlayer(void) {
    s32 delta;
    ALPlayer *first;
    ALPlayer *client;

    first = NULL;
    delta = 0x7FFFFFFF;
    for (client = gPlayers; client != NULL; client = client->next) {
        if (client->samplesLeft - gSamples < delta) {
            first = client;
            delta = client->samplesLeft - gSamples;
        }
    }
    return first;
}

/* @implements 0x80065754 us synthTimeToSamplesRaw
   WHAT IT DOES: microseconds as samples
   HOW: by the output rate, to the nearest
   WAITS: no
   entry: microseconds; exit: samples */
static s32 synthTimeToSamplesRaw(s32 micros) {
    f32 samples;

    samples = (f32) micros * SOUND_RATE / 1000000.0 + 0.5;
    return (s32) samples;
}

/* @implements 0x800657C4 us synthTimeToSamples
   WHAT IT DOES: microseconds as samples, in the steps in which a voice changes
   HOW: down to a multiple of 16
   WAITS: no
   entry: microseconds; exit: samples */
s32 synthTimeToSamples(s32 micros) {
    return synthTimeToSamplesRaw(micros) & ~0xF;
}

/* @implements 0x80065494 us synthFrame
   WHAT IT DOES: makes the next block of samples
   HOW: every player whose turn it is runs, the earliest first, and the voices are mixed up to the next
   turn; at the block's end the effects are added
   WAITS: no
   entry: nothing; exit: gBlock */
static void synthFrame(void) {
    static s16 aux[AL_BUSES][2][AL_BLOCK];
    ALPlayer *client;
    ALVoice *voice;
    s16 *dry[2];
    s16 *wet[2];
    s32 at;
    s32 count;
    s32 turn;
    s32 bus;
    s32 side;
    s32 i;

    memset(gBlock, 0, sizeof(gBlock));
    memset(aux, 0, sizeof(aux));
    at = 0;
    while (at < AL_BLOCK) {
        count = AL_BLOCK - at;
        client = synthNextPlayer();
        if (client != NULL) {
            turn = (client->samplesLeft & ~0xF) - gSamples;
            if (turn <= 0) {
                client->samplesLeft += synthTimeToSamplesRaw(client->handler(client->clientData));
                continue;
            }
            count = MIN(count, turn);
        }
        for (voice = gVoices; voice != NULL; voice = voice->next) {
            for (side = 0; side < 2; side++) {
                dry[side] = &gBlock[side][at];
                wet[side] = &aux[voice->bus][side][at];
            }
            synthMixVoice(voice, dry, wet, count);
        }
        at += count;
        gSamples += count;
    }
    for (bus = 0; bus < AL_BUSES; bus++) {
        fxPull(bus, aux[bus][0], aux[bus][1]);
        for (side = 0; side < 2; side++) {
            for (i = 0; i < AL_BLOCK; i++) {
                gBlock[side][i] = sampleMix(gBlock[side][i], aux[bus][side][i], 0x7FFF);
            }
        }
    }
    tuneMix(gTuneBlock[0], gTuneBlock[1], AL_BLOCK);
}

/* a sample of the last block, between -1 and 1 */
static f32 synthSample(s32 side, s32 at) {
    f32 sample;

    sample = gBlock[side][at] / 32768.0f + gTuneBlock[side][at];
    return sample > 1.0f ? 1.0f : sample < -1.0f ? -1.0f : sample;
}

/* The mixer's thread asks for sound
   entry: where it goes, left and right by turns, samples of each at SOUND_RATE */
void SoundMix(f32 *lr, s32 frames) {
    s32 i;

    MachineSoundLock();
    for (i = 0; i < frames; i++) {
        if (gBlockUsed == AL_BLOCK) {
            synthFrame();
            gBlockUsed = 0;
        }
        lr[2 * i] = synthSample(0, gBlockUsed);
        lr[2 * i + 1] = synthSample(1, gBlockUsed);
        gBlockUsed++;
    }
    MachineSoundUnlock();
}

/* The library's: gives a voice back */
void alSynFreeVoice(ALVoice *voice) {
    MachineSoundLock();
    if (voice->used) {
        if (voice->prev != NULL) {
            voice->prev->next = voice->next;
        } else {
            gVoices = voice->next;
        }
        if (voice->next != NULL) {
            voice->next->prev = voice->prev;
        }
        voice->used = FALSE;
        voice->playing = FALSE;
    }
    MachineSoundUnlock();
}

/* The library's: takes a voice into use, silent
   entry: the voice, the bus whose effect it feeds */
void alSynAllocVoice(ALVoice *voice, s32 bus) {
    void *client;

    MachineSoundLock();
    alSynFreeVoice(voice);
    client = voice->clientPrivate;
    memset(voice, 0, sizeof(ALVoice));
    voice->clientPrivate = client;
    voice->step = 0x10000;
    voice->volume = 1;
    voice->pan = AL_PAN_CENTER;
    voice->level[0] = voice->level[1] = 1;
    voice->target[0] = voice->target[1] = 1;
    voice->bus = bus;
    voice->used = TRUE;
    synthSetMix(voice, 0);
    voice->next = gVoices;
    if (gVoices != NULL) {
        gVoices->prev = voice;
    }
    gVoices = voice;
    MachineSoundUnlock();
}

/* The library's: a voice plays a wave from its start */
void alSynStartVoice(ALVoice *voice, const ALWaveTable *wave) {
    MachineSoundLock();
    voice->wave = wave;
    voice->position = 0;
    voice->aimed = FALSE;
    voice->playing = wave != NULL;
    MachineSoundUnlock();
}

/* The library's: stops a voice at once */
void alSynStopVoice(ALVoice *voice) {
    MachineSoundLock();
    voice->playing = FALSE;
    voice->volume = 1;
    voice->aimed = FALSE;
    voice->fraction = 0;
    memset(voice->last, 0, sizeof(voice->last));
    MachineSoundUnlock();
}

/* The library's: sends a voice's volume to another
   entry: the voice, volume 0 to 32767, microseconds to reach it */
void alSynSetVol(ALVoice *voice, s16 volume, s32 microseconds) {
    MachineSoundLock();
    synthSettleVoice(voice);
    voice->done = 0;
    voice->length = synthTimeToSamples(microseconds);
    voice->volume = volume;
    MachineSoundUnlock();
}

/* The library's: sets how fast a voice reads its wave, 1.0 for a sample of it to one of the output */
void alSynSetPitch(ALVoice *voice, f32 ratio) {
    MachineSoundLock();
    if (ratio > MAX_RATIO) {
        ratio = MAX_RATIO;
    }
    voice->step = ratio > 0.0f ? (s32) (ratio * UNITY) * 2 : 0;
    MachineSoundUnlock();
}

/* the dry and the wet part of a voice, of equal power
   entry: the voice, 0 for dry to 127 for the effect alone */
void synthSetMix(ALVoice *voice, u8 fxMix) {
    fxMix = MIN(fxMix, AL_VOL_FULL);
    voice->dry = gSynthTables->power[fxMix];
    voice->wet = gSynthTables->power[AL_VOL_FULL - fxMix];
}

/* The library's: sets how much of a voice goes into its bus's effect */
void alSynSetFXMix(ALVoice *voice, u8 fxMix) {
    MachineSoundLock();
    synthSettleVoice(voice);
    synthSetMix(voice, fxMix);
    MachineSoundUnlock();
}

/* @implements 0x80065B20 us synthSetPan
   WHAT IT DOES: sets a voice's pan
   HOW: made fit for the kind of output
   WAITS: no
   entry: the voice, pan 0 to 127; exit: nothing */
void synthSetPan(ALVoice *voice, u8 pan) {
    MachineSoundLock();
    synthSettleVoice(voice);
    voice->pan = MIN(bootPan(pan), AL_VOL_FULL);
    MachineSoundUnlock();
}

/* The library's: hundredths of a semitone as a ratio of pitch */
f32 alCents2Ratio(s32 cents) {
    f32 step;
    f32 ratio;

    ratio = 1.0f;
    if (cents >= 0) {
        step = gSynthTables->centUp;
    } else {
        step = gSynthTables->centDown;
        cents = -cents;
    }
    while (cents != 0) {
        if (cents & 1) {
            ratio *= step;
        }
        step *= step;
        cents >>= 1;
    }
    return ratio;
}
