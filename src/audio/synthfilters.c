/* synthfilters.c: sets up the synthesizer's filters: decoder, resampler, envelope mixer, buses and
 * effects. The game made the effects' memory come from its own allocator and gave each of the two
 * effect buses its own kind of effect.
 */
#include "alibrary.h"

#define SCALE 16384
#define CONVERT 173123.404906676
#define RANGE 2.0
#define AUDIO_COLOUR 0xFFFFFF

extern s32 gFxSmallRoom[];
extern s32 gFxBigRoom[];
extern s32 gFxEcho[];
extern s32 gFxChorus[];
extern s32 gFxFlange[];
extern s32 gFxNone[];

void *memAllocSafe(s32 size, u32 colour);
void alFilterNew(ALFilter *f, ALCmdHandler handler, ALSetParam setParam, s32 type);

/* @implements 0x80064950 us fxLowPassInit
   WHAT IT DOES: works out a low-pass filter's coefficients from its frequency
   HOW: the powers of the coefficient, as the microcode's pole filter wants them
   WAITS: no
   entry: the filter with fc set; exit: gain and coefficients */
void fxLowPassInit(ALLowPass *lp) {
    s32 i;
    s32 temp;
    s16 fc;
    f64 ffc;
    f64 fcoef;

    temp = lp->fc * SCALE;
    fc = temp >> 15;
    lp->fgain = SCALE - fc;
    lp->first = 1;
    for (i = 0; i < 8; i++) {
        lp->fcvec.fccoef[i] = 0;
    }
    lp->fcvec.fccoef[i++] = fc;
    fcoef = ffc = (f64) fc / SCALE;
    for (; i < 16; i++) {
        fcoef *= ffc;
        lp->fcvec.fccoef[i] = (s16) (fcoef * SCALE);
    }
}

/* @implements 0x80064A08 us fxNew
   WHAT IT DOES: makes the effect of one bus
   HOW: from a table of numbers: how many delays, the ring's length, then eight to a delay
   WAITS: no
   entry: the effect, the synthesizer's configuration, the bus, the heap (unused); exit: the effect */
void fxNew(ALFx *r, ALSynConfig *c, s16 bus, ALHeap *hp) {
    u16 i;
    u16 j;
    u16 k;
    s32 *param;
    ALFilter *f = (ALFilter *) r;
    ALDelay *d;

    alFilterNew(f, NULL, fxParam, AL_FX);
    f->handler = fxPull;
    r->paramHdl = fxSetSection;

    switch (c->fxType[bus]) {
        case AL_FX_SMALLROOM:
            param = gFxSmallRoom;
            break;
        case AL_FX_BIGROOM:
            param = gFxBigRoom;
            break;
        case AL_FX_ECHO:
            param = gFxEcho;
            break;
        case AL_FX_CHORUS:
            param = gFxChorus;
            break;
        case AL_FX_FLANGE:
            param = gFxFlange;
            break;
        case AL_FX_CUSTOM:
            param = c->params[bus];
            break;
        default:
            param = gFxNone;
            break;
    }

    j = 0;
    r->section_count = param[j++];
    r->length = param[j++];
    r->delay = memAllocSafe(r->section_count * sizeof(ALDelay), AUDIO_COLOUR);
    r->base = memAllocSafe(r->length * sizeof(s16), AUDIO_COLOUR);
    r->input = r->base;
    for (k = 0; k < r->length; k++) {
        r->base[k] = 0;
    }

    for (i = 0; i < r->section_count; i++) {
        d = &r->delay[i];
        d->input = param[j++];
        d->output = param[j++];
        d->fbcoef = param[j++];
        d->ffcoef = param[j++];
        d->gain = param[j++];
        if (param[j]) {
            d->rsinc = ((f32) param[j++] / 1000.0f) * RANGE / c->outputRate;
            d->rsgain = ((f32) param[j++] / CONVERT) * (d->output - d->input);
            d->rsval = 1.0f;
            d->rsdelta = 0;
            d->rs = memAllocSafe(sizeof(ALResampler), AUDIO_COLOUR);
            d->rs->state = memAllocSafe(RESAMPLE_STATE_BYTES, AUDIO_COLOUR);
            d->rs->delta = 0.0f;
            d->rs->first = 1;
        } else {
            d->rs = NULL;
            j++;
            j++;
        }
        if (param[j]) {
            d->lp = memAllocSafe(sizeof(ALLowPass), AUDIO_COLOUR);
            d->lp->fstate = memAllocSafe(POLEF_STATE_BYTES, AUDIO_COLOUR);
            d->lp->fc = param[j++];
            fxLowPassInit(d->lp);
        } else {
            d->lp = NULL;
            j++;
        }
    }
}

/* @implements 0x80064E54 us synthEnvMixerNew
   WHAT IT DOES: sets up an envelope mixer
   HOW: silent and stopped
   WAITS: no
   entry: the mixer, the heap; exit: the mixer */
void synthEnvMixerNew(ALEnvMixer *m, ALHeap *hp) {
    alFilterNew((ALFilter *) m, alEnvmixerPull, alEnvmixerParam, AL_ENVMIX);
    m->state = alHeapAlloc(hp, 1, ENVMIX_STATE_BYTES);
    m->first = 1;
    m->motion = AL_STOPPED;
    m->volume = 1;
    m->ltgt = 1;
    m->rtgt = 1;
    m->cvolL = 1;
    m->cvolR = 1;
    m->dryamt = 0;
    m->wetamt = 0;
    m->lratm = 1;
    m->lratl = 0;
    m->delta = 0;
    m->segEnd = 0;
    m->pan = 0;
    m->ctrlList = NULL;
    m->ctrlTail = NULL;
    m->sources = NULL;
}

/* @implements 0x80064EF8 us synthLoadNew
   WHAT IT DOES: sets up a decoder, which loads a voice's wave
   HOW: asks the audio manager for a function that fetches from the cartridge
   WAITS: no
   entry: the decoder, the manager's function, the heap; exit: the decoder */
void synthLoadNew(ALLoadFilter *f, ALDMANew dmaNew, ALHeap *hp) {
    alFilterNew((ALFilter *) f, alAdpcmPull, alLoadParam, AL_ADPCM);
    f->state = alHeapAlloc(hp, 1, ADPCM_STATE_BYTES);
    f->lstate = alHeapAlloc(hp, 1, ADPCM_STATE_BYTES);
    f->dma = (*dmaNew)(&f->dmaState);
    f->lastsam = 0;
    f->first = 1;
    f->memin = 0;
}

/* @implements 0x80064F9C us synthResampleNew
   WHAT IT DOES: sets up a resampler
   HOW: at the wave's own speed, stopped
   WAITS: no
   entry: the resampler, the heap; exit: the resampler */
void synthResampleNew(ALResampler *r, ALHeap *hp) {
    alFilterNew((ALFilter *) r, alResamplePull, alResampleParam, AL_RESAMPLE);
    r->state = alHeapAlloc(hp, 1, RESAMPLE_STATE_BYTES);
    r->delta = 0.0f;
    r->first = 1;
    r->motion = AL_STOPPED;
    r->ratio = 1.0f;
    r->upitch = 0;
    r->ctrlList = NULL;
    r->ctrlTail = NULL;
}

/* @implements 0x80065024 us synthAuxBusNew
   WHAT IT DOES: sets up an effect bus
   HOW: with nothing feeding it yet
   WAITS: no
   entry: the bus, room for its sources, how many; exit: the bus */
void synthAuxBusNew(ALAuxBus *m, void *sources, s32 maxSources) {
    alFilterNew((ALFilter *) m, synthAuxBusPull, synthAuxBusParam, AL_AUXBUS);
    m->sourceCount = 0;
    m->maxSources = maxSources;
    m->sources = (ALFilter **) sources;
}

/* @implements 0x80065084 us synthMainBusNew
   WHAT IT DOES: sets up the main bus
   HOW: with nothing feeding it yet
   WAITS: no
   entry: the bus, room for its sources, how many; exit: the bus */
void synthMainBusNew(ALMainBus *m, void *sources, s32 maxSources) {
    alFilterNew((ALFilter *) m, alMainBusPull, alMainBusParam, AL_MAINBUS);
    m->sourceCount = 0;
    m->maxSources = maxSources;
    m->sources = (ALFilter **) sources;
}

/* @implements 0x800650E4 us synthSaveNew
   WHAT IT DOES: sets up the last filter, which writes the samples to memory
   HOW: the place is told before each frame
   WAITS: no
   entry: the filter; exit: the filter */
void synthSaveNew(ALSave *f) {
    alFilterNew((ALFilter *) f, alSavePull, alSaveParam, AL_SAVE);
    f->dramout = 0;
    f->first = 1;
}
