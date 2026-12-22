/* fxpull.c: the effect of an effect bus: a line of delays over one ring of samples. With every block
 * the bus's sound goes into the ring and each delay mixes an older part of it with a newer one,
 * through a low-pass filter or a resampler that sways where the delay has one.
 */
#include <string.h>
#include "game.h"
#include "alibrary.h"

#define AUDIO_COLOUR 0xFFFFFF
#define UNITY_PITCH 0x8000
#define SCALE 16384
#define CONVERT 173123.404906676        /* cents of a full sway: 1200 / ln 2 * 100 */
#define RANGE 2.0
#define TAPS 8
#define LEFT_ONTO_ITSELF ((s16) 0xDA83) /* the two sides into one, for the left has itself already */
#define RIGHT_ONTO_LEFT 0x5A82
#define MOST_READ (2 * AL_BLOCK + 1)    /* the resampler reads no faster than two to one */

typedef struct LowPass {
    s16 fc;                     /* what it is made for */
    s16 gain;
    s16 onLast[TAPS];           /* how much of the last output of the 8 before goes into each of 8 */
    s16 onInput[TAPS];          /* and of the inputs before it, the nearest first */
    s16 last;
} LowPass;

typedef struct Delay {
    s32 input;                  /* samples back from the newest: the newer end */
    s32 output;                 /* the older end */
    s16 fbcoef;                 /* older into newer */
    s16 ffcoef;                 /* newer into older */
    s16 gain;                   /* how much is heard */
    u8 sways;
    u8 filtered;
    f32 rsinc;                  /* the sway's phase in a sample */
    f32 rsval;                  /* the phase, -2 to 2 */
    s32 rsdelta;                /* samples it has strayed */
    f32 rsgain;                 /* samples it goes at most */
    f32 rest;                   /* the part of a sample not read yet */
    u32 fraction;               /* its resampler's, as a voice has one */
    s16 lastRead[4];
    LowPass lp;
} Delay;

typedef struct Effect {
    s16 *base;                  /* the ring */
    s32 length;
    s32 input;                  /* where the newest go */
    s32 sections;
    Delay *delay;
} Effect;

static Effect gEffects[AL_BUSES];
extern u8 gFxEnabled;

/* @implements 0x80064950 us fxLowPassInit
   WHAT IT DOES: works out a low-pass filter's coefficients from its frequency
   HOW: the powers of the coefficient, as the microcode's pole filter wants them
   WAITS: no
   entry: the filter with fc set; exit: gain and coefficients */
static void fxLowPassInit(LowPass *lp) {
    s32 i;
    s16 fc;
    f64 ffc;
    f64 fcoef;

    fc = (lp->fc * SCALE) >> 15;
    lp->gain = SCALE - fc;
    lp->last = 0;
    lp->onLast[0] = fc;
    fcoef = ffc = (f64) fc / SCALE;
    for (i = 1; i < TAPS; i++) {
        fcoef *= ffc;
        lp->onLast[i] = (s16) (fcoef * SCALE);
    }
    for (i = 0; i < TAPS; i++) {
        lp->onInput[i] = (lp->onLast[i] * (lp->gain << 2)) >> 16;
    }
}

/* @implements 0x80064A08 us fxNew
   WHAT IT DOES: makes the effect of one bus
   HOW: from a table of numbers: how many delays, the ring's length, then eight to a delay
   WAITS: no
   entry: the bus, the table; exit: the effect */
void fxNew(s32 bus, const s32 *param) {
    Effect *r;
    Delay *d;
    s32 i;

    r = &gEffects[bus];
    r->sections = *param++;
    r->length = *param++;
    r->delay = memAllocOutside(r->sections * sizeof(Delay), AUDIO_COLOUR);
    r->base = memAllocOutside(r->length * sizeof(s16), AUDIO_COLOUR);
    r->input = 0;
    for (i = 0; i < r->sections; i++, param += 8) {
        d = &r->delay[i];
        d->input = param[0];
        d->output = param[1];
        d->fbcoef = param[2];
        d->ffcoef = param[3];
        d->gain = param[4];
        if (param[5] != 0) {
            d->sways = TRUE;
            d->rsinc = ((f32) param[5] / 1000.0f) * RANGE / SOUND_RATE;
            d->rsgain = ((f32) param[6] / CONVERT) * (d->output - d->input);
            d->rsval = 1.0f;
        }
        if (param[7] != 0) {
            d->filtered = TRUE;
            d->lp.fc = param[7];
            fxLowPassInit(&d->lp);
        }
    }
}

/* the place in the ring this many samples before the newest */
static s32 ringPlace(const Effect *r, s32 back) {
    s32 place;

    place = (r->input - back) % r->length;
    return place < 0 ? place + r->length : place;
}

/* @implements 0x800644A0 us fxLoadBuffer
   WHAT IT DOES: loads samples from the ring
   HOW: in two pieces when they run over its end
   WAITS: no
   entry: the effect, samples back from the newest, where to, samples; exit: nothing */
static void fxLoadBuffer(const Effect *r, s32 back, s16 *buff, s32 count) {
    s32 place;
    s32 before;

    place = ringPlace(r, back);
    before = MIN(count, r->length - place);
    memcpy(buff, &r->base[place], before * sizeof(s16));
    memcpy(buff + before, r->base, (count - before) * sizeof(s16));
}

/* @implements 0x80064638 us fxSaveBuffer
   WHAT IT DOES: saves samples into the ring
   HOW: in two pieces when they run over its end
   WAITS: no
   entry: the effect, samples back from the newest, where from, samples; exit: nothing */
static void fxSaveBuffer(Effect *r, s32 back, const s16 *buff, s32 count) {
    s32 place;
    s32 before;

    place = ringPlace(r, back);
    before = MIN(count, r->length - place);
    memcpy(&r->base[place], buff, before * sizeof(s16));
    memcpy(r->base, buff + before, (count - before) * sizeof(s16));
}

/* @implements 0x80064884 us fxSway
   WHAT IT DOES: how far a swaying delay is off now
   HOW: a triangle from -1 to 1: the phase runs from -2 to 2 and its distance from 0 is taken, less 1
   WAITS: no
   entry: the delay, the samples since the last call; exit: the distance in samples */
static f32 fxSway(Delay *d, s32 count) {
    f32 val;

    d->rsval += d->rsinc * count;
    d->rsval = (d->rsval > 2.0) ? d->rsval - 4.0 : d->rsval;
    val = d->rsval;
    val = (val < 0) ? -val : val;
    val -= 1.0;
    return d->rsgain * val;
}

/* @implements 0x80064224 us fxLoadOutput
   WHAT IT DOES: loads the older end of a delay
   HOW: a delay that sways is resampled a little faster or slower than the ring runs, and keeps how
   far it has strayed in rsdelta
   WAITS: no
   entry: the effect, the delay, where to; exit: a block */
static void fxLoadOutput(const Effect *r, Delay *d, s16 *buff) {
    s16 read[MOST_READ];
    s32 count;
    s32 at;
    s32 i;
    u32 step;
    f32 fincount;
    f32 fratio;
    f32 delta;

    if (!d->sways) {
        fxLoadBuffer(r, d->output, buff, AL_BLOCK);
        return;
    }
    delta = fxSway(d, AL_BLOCK);
    delta /= d->output - d->input;
    delta = (s32) (delta * UNITY_PITCH);
    delta = delta / UNITY_PITCH;
    fratio = 1.0 - delta;
    fincount = d->rest + (fratio * (f32) AL_BLOCK);
    count = (s32) fincount;
    d->rest = fincount - (f32) count;
    fxLoadBuffer(r, d->output - d->rsdelta, read, MOST_READ);

    step = (s32) (fratio * UNITY_PITCH) * 2;
    at = 0;
    for (i = 0; i < AL_BLOCK; i++) {
        buff[i] = synthBetween(d->lastRead, d->fraction);
        d->fraction += step;
        while (d->fraction >= 0x10000) {
            d->fraction -= 0x10000;
            d->lastRead[0] = d->lastRead[1];
            d->lastRead[1] = d->lastRead[2];
            d->lastRead[2] = d->lastRead[3];
            d->lastRead[3] = read[at++];
        }
    }
    d->rsdelta += count - AL_BLOCK;
}

/* @implements 0x800647D0 us fxFilterBuffer
   WHAT IT DOES: runs samples through a low-pass filter where they lie
   HOW: as the microcode's pole filter, 8 at a time: each from the last output of the 8 before and the
   inputs up to its own
   WAITS: no
   entry: the filter, a block; exit: nothing */
static void fxFilterBuffer(LowPass *lp, s16 *buff) {
    s16 in[TAPS];
    s64 sum;
    s32 at;
    s32 i;
    s32 j;

    for (at = 0; at < AL_BLOCK; at += TAPS) {
        memcpy(in, &buff[at], sizeof(in));
        for (i = 0; i < TAPS; i++) {
            sum = (s64) lp->onLast[i] * lp->last + (s64) lp->gain * in[i];
            for (j = 0; j < i; j++) {
                sum += (s64) lp->onInput[i - 1 - j] * in[j];
            }
            sum >>= 14;
            buff[at + i] = sum > 32767 ? 32767 : sum < -32768 ? -32768 : sum;
        }
        lp->last = buff[at + TAPS - 1];
    }
}

/* mixes a block into another */
static void blockMix(s16 *sum, const s16 *in, s32 gain) {
    s32 i;

    for (i = 0; i < AL_BLOCK; i++) {
        sum[i] = sampleMix(sum[i], in[i], gain);
    }
}

/* @implements 0x80063C30 us fxPull
   WHAT IT DOES: puts a block of one bus through its effect
   HOW: the two sides are mixed into one and saved in the ring; then each delay in turn; with the
   effects off the bus stays as it is
   WAITS: no
   entry: the bus, its left and right; exit: the effect in both */
void fxPull(s32 bus, s16 *left, s16 *right) {
    s16 newer[AL_BLOCK];
    s16 older[AL_BLOCK];
    Effect *r;
    Delay *d;
    s32 i;

    if (!gFxEnabled) {
        return;
    }
    r = &gEffects[bus];
    blockMix(left, left, LEFT_ONTO_ITSELF);
    blockMix(left, right, RIGHT_ONTO_LEFT);
    fxSaveBuffer(r, 0, left, AL_BLOCK);
    memset(right, 0, AL_BLOCK * sizeof(s16));

    for (i = 0; i < r->sections; i++) {
        d = &r->delay[i];
        fxLoadBuffer(r, d->input, newer, AL_BLOCK);
        fxLoadOutput(r, d, older);
        if (d->ffcoef != 0) {
            blockMix(older, newer, d->ffcoef);
        }
        if (d->fbcoef != 0) {
            blockMix(newer, older, d->fbcoef);
            fxSaveBuffer(r, d->input, newer, AL_BLOCK);
        }
        if (d->filtered) {
            fxFilterBuffer(&d->lp, older);
        }
        if (!d->sways) {
            fxSaveBuffer(r, d->output, older, AL_BLOCK);
        }
        if (d->gain != 0) {
            blockMix(right, older, d->gain);
        }
    }
    r->input = (r->input + AL_BLOCK) % r->length;
    memcpy(left, right, AL_BLOCK * sizeof(s16));
}

/* @implements 0x8006492C us fxSetEnabled
   WHAT IT DOES: turns the effects on or off
   HOW: fxPull asks each time
   WAITS: no
   entry: 0 for off; exit: gFxEnabled */
void fxSetEnabled(u8 enabled) {
    MachineSoundLock();
    gFxEnabled = enabled;
    MachineSoundUnlock();
}
