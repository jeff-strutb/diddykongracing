/* voicestart.c: the sound output's pan rule and the synthesizer call that starts a voice with all its
 * parameters at once.
 */
#include "game.h"

#define FILTER_ADD_UPDATE 3
#define FILTER_START_VOICE 13

#define OUTPUT_STEREO 0
#define OUTPUT_MONO 1
#define OUTPUT_HEADPHONES 2
#define PAN_CENTRE 64

/* a voice's parameters on their way to its filters */
typedef struct VoiceStart {
    struct VoiceStart *next;    /* 0x00 */
    s32 delta;                  /* 0x04 */
    s16 type;                   /* 0x08 */
    s16 unity;                  /* 0x0A */
    f32 pitch;                  /* 0x0C */
    s16 volume;                 /* 0x10 */
    u8 pan;                     /* 0x12 */
    u8 fxMix;                   /* 0x13 */
    s32 samples;                /* 0x14 */
    void *wave;                 /* 0x18 */
} VoiceStart;

typedef struct VoiceFilter {
    void *source;               /* 0x00 */
    void *handler;              /* 0x04 */
    s32 (*setParam)(struct VoiceFilter *filter, s32 param, void *value); /* 0x08 */
} VoiceFilter;

typedef struct {
    u8 pad0[0x0C];
    VoiceFilter *knob;          /* 0x0C */
    u8 pad10[0xC8];
    s32 offset;                 /* 0xD8 */
} PhysicalVoice;

typedef struct {
    u8 pad0[8];
    PhysicalVoice *physical;    /* 0x08 */
    u8 padC[0x0E];
    s16 unityPitch;             /* 0x1A */
} SynthVoice;

typedef struct {
    u8 pad0[0x1C];
    s32 paramSamples;           /* 0x1C */
} SynthState;

extern s16 gSoundOutput;

VoiceStart *synthAllocParam(void);
s32 synthTimeToSamples(SynthState *synth, s32 microseconds);

s32 bootPan(s32 pan);

/* @implements 0x80065BD0 us bootSetSoundOutput
   WHAT IT DOES: says what the sound goes to
   HOW: stores it: 0 stereo, 1 mono, 2 headphones
   WAITS: no
   entry: the output; exit: gSoundOutput */
void bootSetSoundOutput(s32 output) {
    gSoundOutput = output;
}

/* @implements 0x80065BDC us bootGetSoundOutput
   WHAT IT DOES: what the sound goes to
   HOW: reads it
   WAITS: no
   entry: nothing; exit: gSoundOutput (unreached) */
s32 bootGetSoundOutput(void) {
    return gSoundOutput;
}

/* @implements 0x80065BEC us bootPan
   WHAT IT DOES: a pan as the sound output wants it
   HOW: headphones get half the width, mono always the centre
   WAITS: no
   entry: pan 0 to 127; exit: the pan to use */
s32 bootPan(s32 pan) {
    switch (gSoundOutput) {
        case OUTPUT_STEREO:
            return pan;
        case OUTPUT_HEADPHONES:
            pan -= PAN_CENTRE;
            pan >>= 1;
            return pan + PAN_CENTRE;
        case OUTPUT_MONO:
        default:
            return PAN_CENTRE;
    }
}

/* @implements 0x80065C38 us bootStartVoice
   WHAT IT DOES: starts a synthesizer voice with all its parameters
   HOW: one update handed to the voice's filters; nothing happens without a physical voice or a
   free update
   WAITS: no
   entry: synthesizer, voice, wave, pitch, volume, pan, effect mix, microseconds to reach the
   volume; exit: the update queued */
void bootStartVoice(SynthState *synth, SynthVoice *voice, void *wave, f32 pitch, s16 volume, u8 pan, u8 fxMix,
                    s32 microseconds) {
    VoiceStart *update;

    if (voice->physical != NULL) {
        update = synthAllocParam();
        if (update != NULL) {
            update->delta = synth->paramSamples + voice->physical->offset;
            update->next = NULL;
            update->type = FILTER_START_VOICE;
            update->unity = voice->unityPitch;
            update->pan = bootPan(pan);
            update->volume = volume;
            update->fxMix = fxMix;
            update->pitch = pitch;
            update->samples = synthTimeToSamples(synth, microseconds);
            update->wave = wave;
            voice->physical->knob->setParam(voice->physical->knob, FILTER_ADD_UPDATE, update);
        }
    }
}
