/* synthfilters.c: what a voice goes through on its way to the buses: the resampler, which reads its
 * wave at the voice's pitch, and the envelope mixer, which moves its volume and puts it left and right,
 * dry and into the effect. The arithmetic is that of the console's audio microcode, 16 bits a sample.
 */
#include "game.h"
#include "alibrary.h"

#define LANES 8                 /* the envelope mixer works on 8 samples at a time */
#define RATE_WHOLE 32767
#define RATE_LOW 65535

/* the next sample of a voice's wave, and silence after its last */
static s32 waveNext(ALVoice *v) {
    const ALWaveTable *wave;

    wave = v->wave;
    if (wave->loopEnd != 0 && v->position >= wave->loopEnd) {
        v->position = wave->loopStart;
    }
    if (v->position >= wave->count) {
        return 0;
    }
    return wave->samples[v->position++];
}

/* four samples weighed for a place between the middle two
   entry: the samples, 65536ths of the way */
s32 synthBetween(const s16 *last, u32 fraction) {
    const s16 *taps;

    taps = gSynthTables->taps[fraction >> 10];
    return sampleClamp(sampleClamp(((last[0] * taps[0] + 0x4000) >> 15) + ((last[1] * taps[1] + 0x4000) >> 15)) +
                       sampleClamp(((last[2] * taps[2] + 0x4000) >> 15) + ((last[3] * taps[3] + 0x4000) >> 15)));
}

/* how much a side's volume changes in 8 samples on its way
   entry: the voice, the side, where it goes */
static void voiceRate(ALVoice *v, s32 side, s16 target) {
    f64 rate;

    v->target[side] = target;
    if (v->length == 0) {
        if (v->level[side] <= target) {
            v->rate[side] = RATE_WHOLE;
            v->rateLow[side] = RATE_LOW;
        } else {
            v->rate[side] = -RATE_WHOLE - 1;
            v->rateLow[side] = 0;
        }
        return;
    }
    rate = (target - v->level[side]) / (f64) (f32) v->length * 8.0;
    if (rate < 0.0) {
        rate -= 1.0;
    }
    v->rate[side] = (s16) (s32) rate;
    v->rateLow[side] = (s32) ((rate - (f32) v->rate[side]) * 65535.0);
}

/* the volume a side goes to by the voice's volume and pan */
static s16 voiceSide(const ALVoice *v, s32 side) {
    return (v->volume * gSynthTables->power[side == 0 ? v->pan : AL_VOL_FULL - v->pan]) >> 15;
}

/* a lane that went past where it goes stays there; on the way up one below 0 is taken for past it */
static s32 laneStop(const ALVoice *v, s32 side, s32 whole) {
    if (v->rate[side] > 0) {
        return whole < 0 ? v->target[side] : MIN(whole, v->target[side]);
    }
    return MAX(whole, v->target[side]);
}

/* sets the first volumes of a way, one to a sample */
static void voiceAim(ALVoice *v) {
    s32 side;
    s32 i;
    s32 part;
    s64 volume;

    for (side = 0; side < 2; side++) {
        voiceRate(v, side, voiceSide(v, side));
        for (i = 0; i < LANES; i++) {
            part = i == LANES - 1 ? 65535 : 8192 * (i + 1);
            volume = ((s64) v->level[side] << 16) + (s64) part * v->rate[side] +
                     (((s64) part * v->rateLow[side]) >> 16);
            v->lanes[side][i] = laneStop(v, side, sampleClamp((s32) (volume >> 16))) * 65536 + (s32) (volume & 0xFFFF);
        }
    }
    v->aimed = TRUE;
}

/* 8 samples further on the way */
static void voiceStep(ALVoice *v) {
    s32 side;
    s32 i;
    s32 low;
    s32 whole;

    for (side = 0; side < 2; side++) {
        for (i = 0; i < LANES; i++) {
            low = (v->lanes[side][i] & 0xFFFF) + v->rateLow[side];
            whole = sampleClamp((v->lanes[side][i] >> 16) + v->rate[side] + (low >> 16));
            v->lanes[side][i] = laneStop(v, side, whole) * 65536 + (low & 0xFFFF);
        }
    }
}

/* Mixes a voice's next samples into the buses
   entry: the voice, the dry sound and the effect's, left and right of each, samples, a multiple of 8 */
void synthMixVoice(ALVoice *v, s16 **dry, s16 **wet, s32 count) {
    s32 at;
    s32 i;
    s32 side;
    s32 volume;
    s32 sound;

    if (!v->playing) {
        return;
    }
    for (at = 0; at < count; at += LANES) {
        if (!v->aimed) {
            voiceAim(v);
        } else {
            voiceStep(v);
        }
        for (i = 0; i < LANES; i++) {
            sound = synthBetween(v->last, v->fraction);
            v->fraction += v->step;
            while (v->fraction >= 0x10000) {
                v->fraction -= 0x10000;
                v->last[0] = v->last[1];
                v->last[1] = v->last[2];
                v->last[2] = v->last[3];
                v->last[3] = waveNext(v);
            }
            for (side = 0; side < 2; side++) {
                volume = v->lanes[side][i] >> 16;
                dry[side][at + i] = sampleMix(dry[side][at + i], sound, sampleScale(volume, v->dry));
                wet[side][at + i] = sampleMix(wet[side][at + i], sound, sampleScale(volume, v->wet));
            }
        }
    }
    v->done = MIN(v->done + count, v->length);
}

/* how far a side's volume has come */
static s16 voiceLevel(s16 from, s32 samples, s16 rate, u16 rateLow) {
    f32 change;

    change = ((f32) (rate * 65536) + (f32) rateLow) / 65536.0;
    return (s16) (s32) (f32) ((f64) from + (f64) (change * (f32) samples) / 8.0);
}

/* A voice's volume, pan or effect mix is about to change: the new way sets out from where it is now */
void synthSettleVoice(ALVoice *v) {
    s32 side;

    for (side = 0; side < 2; side++) {
        if (v->done >= v->length) {
            v->target[side] = voiceSide(v, side);
            v->level[side] = v->target[side];
        } else {
            v->level[side] = voiceLevel(v->level[side], v->done, v->rate[side], v->rateLow[side]);
        }
        if (v->level[side] == 0) {
            v->level[side] = 1;
        }
    }
    v->done = MIN(v->done, v->length);
    v->aimed = FALSE;
}
