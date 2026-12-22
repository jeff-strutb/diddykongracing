/* fxpull.c: the effect of an effect bus: a line of delays over one ring of samples. Every frame
 * the bus's sound goes into the ring and each delay mixes an older part of it with a newer one,
 * through a low-pass filter or a resampler that sways where the delay has one.
 */
#include "alibrary.h"

#define UNITY_PITCH 0x8000
#define CONVERT 173123.404906676        /* cents of a full sway: 1200 / ln 2 * 100 */
#define RANGE 2.0

#define SWAP(in, out)       \
    {                       \
        s16 t = out;        \
        out = in;           \
        in = t;             \
    }

extern u8 gFxEnabled;

Acmd *fxLoadOutput(ALFx *r, ALDelay *d, s32 buff, s32 incount, Acmd *p);
Acmd *fxLoadBuffer(ALFx *r, s16 *curr_ptr, s32 buff, s32 count, Acmd *p);
Acmd *fxSaveBuffer(ALFx *r, s16 *curr_ptr, s32 buff, s32 count, Acmd *p);
Acmd *fxFilterBuffer(ALLowPass *lp, s32 buff, s32 count, Acmd *p);
f32 fxSway(ALDelay *d, s32 count);

/* @implements 0x80063C30 us fxPull
   WHAT IT DOES: makes the audio commands of one bus's effect
   HOW: the bus first, its two sides mixed into one and saved in the ring; then each delay in turn;
   with the effects off only the bus itself
   WAITS: no
   entry: the effect, output, samples, their number so far, the list; exit: the list's end */
Acmd *fxPull(void *filter, s16 *outp, s32 outCount, s32 sampleOffset, Acmd *p) {
    Acmd *ptr = p;
    ALFx *r = (ALFx *) filter;
    ALFilter *source = r->filter.source;
    s16 i;
    s16 buff1;
    s16 buff2;
    s16 input;
    s16 output;
    s16 *in_ptr;
    s16 *out_ptr;
    s16 *prev_rptr = NULL;
    ALDelay *d;

    ptr = (*source->handler)(source, outp, outCount, sampleOffset, p);
    if (!gFxEnabled) {
        return ptr;
    }
    input = AL_AUX_L_OUT;
    output = AL_AUX_R_OUT;
    buff1 = AL_TEMP_0;
    buff2 = AL_TEMP_1;

    aSetBuffer(ptr++, 0, 0, 0, outCount << 1);
    aMix(ptr++, 0, 0xDA83, AL_AUX_L_OUT, input);
    aMix(ptr++, 0, 0x5A82, AL_AUX_R_OUT, input);
    ptr = fxSaveBuffer(r, r->input, input, outCount, ptr);
    aClearBuffer(ptr++, output, outCount << 1);

    for (i = 0; i < r->section_count; i++) {
        d = &r->delay[i];
        in_ptr = &r->input[-d->input];
        out_ptr = &r->input[-d->output];

        if (in_ptr == prev_rptr) {
            SWAP(buff1, buff2);
        } else {
            ptr = fxLoadBuffer(r, in_ptr, buff1, outCount, ptr);
        }
        ptr = fxLoadOutput(r, d, buff2, outCount, ptr);

        if (d->ffcoef) {
            aMix(ptr++, 0, (u16) d->ffcoef, buff1, buff2);
            if (!d->rs && !d->lp) {
                ptr = fxSaveBuffer(r, out_ptr, buff2, outCount, ptr);
            }
        }
        if (d->fbcoef) {
            aMix(ptr++, 0, (u16) d->fbcoef, buff2, buff1);
            ptr = fxSaveBuffer(r, in_ptr, buff1, outCount, ptr);
        }
        if (d->lp) {
            ptr = fxFilterBuffer(d->lp, buff2, outCount, ptr);
        }
        if (!d->rs) {
            ptr = fxSaveBuffer(r, out_ptr, buff2, outCount, ptr);
        }
        if (d->gain) {
            aMix(ptr++, 0, (u16) d->gain, buff2, output);
        }
        prev_rptr = &r->input[d->output];
    }

    r->input += outCount;
    if (r->input > &r->base[r->length]) {
        r->input -= r->length;
    }
    aDMEMMove(ptr++, output, AL_AUX_L_OUT, outCount << 1);
    return ptr;
}

/* @implements 0x80063F94 us fxParam
   WHAT IT DOES: tells the effect which filter feeds it
   HOW: that is the only parameter it knows
   WAITS: no
   entry: the effect, AL_FILTER_SET_SOURCE, the filter; exit: 0 */
s32 fxParam(void *filter, s32 paramID, void *param) {
    if (paramID == AL_FILTER_SET_SOURCE) {
        ((ALFilter *) filter)->source = (ALFilter *) param;
    }
    return 0;
}

/* @implements 0x80063FAC us fxSetSection
   WHAT IT DOES: changes one number of one delay of an effect
   HOW: from 2 on, eight parameters to a delay: input, output, feedback, feed forward, gain, sway
   rate, sway depth, low-pass frequency
   WAITS: no
   entry: the effect, the parameter's number, its value; exit: 0 */
s32 fxSetSection(void *filter, s32 paramID, void *param) {
    ALFx *f = (ALFx *) filter;
    s32 number = (u32) (paramID - 2) % 8;
    s32 val = *(s32 *) param;

#define SECTION f->delay[(paramID - 2) / 8]
    switch (number) {
        case 0:
            SECTION.input = val & ~7;
            break;
        case 1:
            SECTION.output = val & ~7;
            break;
        case 3:
            SECTION.ffcoef = val;
            break;
        case 2:
            SECTION.fbcoef = val;
            break;
        case 4:
            SECTION.gain = val;
            break;
        case 5:
            SECTION.rsinc = ((f32) val / 1000.0f) * RANGE / alGlobals->drvr.outputRate;
            break;
        case 6:
            SECTION.rsgain = (SECTION.output - SECTION.input) * ((f32) val / CONVERT);
            break;
        case 7:
            if (SECTION.lp) {
                SECTION.lp->fc = val;
                fxLowPassInit(SECTION.lp);
            }
            break;
    }
#undef SECTION
    return 0;
}

/* @implements 0x80064224 us fxLoadOutput
   WHAT IT DOES: loads the older end of a delay
   HOW: a delay that sways is resampled a little faster or slower than the ring runs, and keeps how
   far it has strayed in rsdelta
   WAITS: no
   entry: the effect, the delay, where to, samples, the list; exit: the list's end */
Acmd *fxLoadOutput(ALFx *r, ALDelay *d, s32 buff, s32 incount, Acmd *p) {
    Acmd *ptr = p;
    s32 ratio;
    s32 count;
    s32 rbuff = AL_TEMP_2;
    s16 *out_ptr;
    f32 fincount;
    f32 fratio;
    f32 delta;
    s32 ramalign = 0;
    s32 length;

    if (d->rs) {
        length = d->output - d->input;
        delta = fxSway(d, incount);
        delta /= length;
        delta = (s32) (delta * UNITY_PITCH);
        delta = delta / UNITY_PITCH;
        fratio = 1.0 - delta;
        fincount = d->rs->delta + (fratio * (f32) incount);
        count = (s32) fincount;
        d->rs->delta = fincount - (f32) count;

        out_ptr = &r->input[-(d->output - d->rsdelta)];
        ramalign = ((s32) out_ptr & 0x7) >> 1;
        ptr = fxLoadBuffer(r, out_ptr - ramalign, rbuff, count + ramalign, ptr);

        ratio = (s32) (fratio * UNITY_PITCH);
        aSetBuffer(ptr++, 0, rbuff + (ramalign << 1), buff, incount << 1);
        aResample(ptr++, d->rs->first, ratio, osVirtualToPhysical(d->rs->state));
        d->rs->first = 0;
        d->rsdelta += count - incount;
    } else {
        out_ptr = &r->input[-d->output];
        ptr = fxLoadBuffer(r, out_ptr, buff, incount, ptr);
    }
    return ptr;
}

/* @implements 0x800644A0 us fxLoadBuffer
   WHAT IT DOES: loads samples from the ring
   HOW: in two pieces when they run over its end
   WAITS: no
   entry: the effect, the place in the ring, where to, samples, the list; exit: the list's end */
Acmd *fxLoadBuffer(ALFx *r, s16 *curr_ptr, s32 buff, s32 count, Acmd *p) {
    Acmd *ptr = p;
    s32 after_end;
    s32 before_end;
    s16 *updated_ptr;
    s16 *delay_end;

    delay_end = &r->base[r->length];
    if (curr_ptr < r->base) {
        curr_ptr += r->length;
    }
    updated_ptr = curr_ptr + count;

    if (updated_ptr > delay_end) {
        after_end = updated_ptr - delay_end;
        before_end = delay_end - curr_ptr;

        aSetBuffer(ptr++, 0, buff, 0, before_end << 1);
        aLoadBuffer(ptr++, osVirtualToPhysical(curr_ptr));
        aSetBuffer(ptr++, 0, buff + (before_end << 1), 0, after_end << 1);
        aLoadBuffer(ptr++, osVirtualToPhysical(r->base));
    } else {
        aSetBuffer(ptr++, 0, buff, 0, count << 1);
        aLoadBuffer(ptr++, osVirtualToPhysical(curr_ptr));
    }
    aSetBuffer(ptr++, 0, 0, 0, count << 1);
    return ptr;
}

/* @implements 0x80064638 us fxSaveBuffer
   WHAT IT DOES: saves samples into the ring
   HOW: in two pieces when they run over its end
   WAITS: no
   entry: the effect, the place in the ring, where from, samples, the list; exit: the list's end */
Acmd *fxSaveBuffer(ALFx *r, s16 *curr_ptr, s32 buff, s32 count, Acmd *p) {
    Acmd *ptr = p;
    s32 after_end;
    s32 before_end;
    s16 *updated_ptr;
    s16 *delay_end;

    delay_end = &r->base[r->length];
    if (curr_ptr < r->base) {
        curr_ptr += r->length;
    }
    updated_ptr = curr_ptr + count;

    if (updated_ptr > delay_end) {
        after_end = updated_ptr - delay_end;
        before_end = delay_end - curr_ptr;

        aSetBuffer(ptr++, 0, 0, buff, before_end << 1);
        aSaveBuffer(ptr++, osVirtualToPhysical(curr_ptr));
        aSetBuffer(ptr++, 0, 0, buff + (before_end << 1), after_end << 1);
        aSaveBuffer(ptr++, osVirtualToPhysical(r->base));
        aSetBuffer(ptr++, 0, 0, 0, count << 1);
    } else {
        aSetBuffer(ptr++, 0, 0, buff, count << 1);
        aSaveBuffer(ptr++, osVirtualToPhysical(curr_ptr));
    }
    return ptr;
}

/* @implements 0x800647D0 us fxFilterBuffer
   WHAT IT DOES: runs samples through a low-pass filter where they lie
   HOW: with the microcode's pole filter
   WAITS: no
   entry: the filter, the samples' place, how many, the list; exit: the list's end */
Acmd *fxFilterBuffer(ALLowPass *lp, s32 buff, s32 count, Acmd *p) {
    Acmd *ptr = p;

    aSetBuffer(ptr++, 0, buff, buff, count << 1);
    aLoadADPCM(ptr++, 32, osVirtualToPhysical(lp->fcvec.fccoef));
    aPoleFilter(ptr++, lp->first, lp->fgain, osVirtualToPhysical(lp->fstate));
    lp->first = 0;
    return ptr;
}

/* @implements 0x80064884 us fxSway
   WHAT IT DOES: how far a swaying delay is off now
   HOW: a triangle from -1 to 1: the phase runs from -2 to 2 and its distance from 0 is taken, less 1
   WAITS: no
   entry: the delay, the samples since the last call; exit: the distance in samples */
f32 fxSway(ALDelay *d, s32 count) {
    f32 val;

    d->rsval += d->rsinc * count;
    d->rsval = (d->rsval > 2.0) ? d->rsval - 4.0 : d->rsval;
    val = d->rsval;
    val = (val < 0) ? -val : val;
    val -= 1.0;
    return d->rsgain * val;
}

/* @implements 0x8006492C us fxSetEnabled
   WHAT IT DOES: turns the effects on or off
   HOW: fxPull asks each time
   WAITS: no
   entry: 0 for off; exit: gFxEnabled */
void fxSetEnabled(u8 enabled) {
    gFxEnabled = enabled;
}

/* @implements 0x8006493C us fxIsEnabled
   WHAT IT DOES: says whether the effects are on
   HOW: reads gFxEnabled
   WAITS: no
   entry: nothing; exit: the flag (unreached) */
u8 fxIsEnabled(void) {
    return gFxEnabled;
}
