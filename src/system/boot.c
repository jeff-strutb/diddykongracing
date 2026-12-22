/* boot.c: the program's start: the idle thread and the game's thread. The sound output's pan rule
 * and the synthesizer call that uses it were compiled here too.
 */
#include "game.h"

#define MAIN_STACK_WORDS 1024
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
extern u8 gIdleStackTop[];                 /* the idle thread's stack ends here */
extern u64 gMainStack[MAIN_STACK_WORDS + 1];
extern OSThread gIdleThread;
extern OSThread gMainThread;

VoiceStart *synthAllocParam(void);
s32 synthTimeToSamples(SynthState *synth, s32 microseconds);
void gameThread(void *arg);
void osInitialize(void);
void debugPrintf(const char *format, ...);
void crashStartThread(void);

void bootSetSoundOutput(s32 output);
s32 bootPan(s32 pan);
void bootIdle(void *arg);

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

/* @draft 0x80065BEC us bootPan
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
            return (pan >> 1) + PAN_CENTRE;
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

/* @implements 0x80065D40 us bootMain
   WHAT IT DOES: the first C function: starts the system and the idle thread
   HOW: the entry stub jumps here with .bss cleared
   WAITS: no
   entry: nothing; exit: the idle thread runs */
void bootMain(void) {
    osInitialize();
    osCreateThread(&gIdleThread, 1, bootIdle, NULL, gIdleStackTop, 0);
    osStartThread(&gIdleThread);
}

/* @draft 0x80065D98 us bootIdle
   WHAT IT DOES: starts the crash thread and the game's thread, then idles
   HOW: clears the words at both ends of the game's stack for bootCheckStack
   WAITS: never ends
   entry: nothing; exit: never */
void bootIdle(void *arg) {
    crashStartThread();
    osCreateThread(&gMainThread, 3, gameThread, NULL, &gMainStack[MAIN_STACK_WORDS], 10);
    gMainStack[MAIN_STACK_WORDS] = 0;
    gMainStack[0] = 0;
    osStartThread(&gMainThread);
    osSetThreadPri(NULL, 0);
    while (TRUE) {}
}

/* @implements 0x80065E30 us bootCheckStack
   WHAT IT DOES: warns when the game's stack ran past one of its ends
   HOW: the words at the ends count together, once a frame; they differ when one was written over
   WAITS: no
   entry: gMainStack; exit: the counts, a message */
void bootCheckStack(void) {
    gMainStack[MAIN_STACK_WORDS]++;
    gMainStack[0]++;
    if (gMainStack[MAIN_STACK_WORDS] != gMainStack[0]) {
        debugPrintf("WARNING: Stack overflow/underflow!!!\n");
    }
}
