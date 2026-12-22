/* alibrary.h: what the sound's own files share: the events the players live by, the sequence player,
 * the sound player and the synthesizer's voices. The rest of the game sees audio.h.
 *
 * The console's audio library ran the players once an audio frame and handed the synthesizer's work to
 * a second processor. Here the mixer's thread asks for sound (SoundMix), the synthesizer runs each
 * player at the sample its next event is due, and mixes the voices itself between two events. All
 * that both threads touch is changed under MachineSoundLock.
 */
#ifndef ALIBRARY_H
#define ALIBRARY_H

#include "types.h"
#include "audio.h"

#define AL_GAIN_CHANGE_TIME 1000
#define AL_DEFAULT_PRIORITY 5
#define AL_PHASE_ATTACK 0
#define AL_PHASE_NOTEON 0
#define AL_PHASE_DECAY 1
#define AL_PHASE_SUSTAIN 2
#define AL_PHASE_RELEASE 3
#define AL_PHASE_SUSTREL 4

#define AL_EVTQ_END 0x7FFFFFFF          /* after all that waits */
#define AL_USEC_PER_FRAME 16000
#define AL_DEFAULT_USPT 488
#define AL_SUSTAIN 63

/* MIDI */
#define AL_MIDI_STATUS_MASK 0xF0
#define AL_MIDI_CHANNEL_MASK 0x0F
#define AL_MIDI_NOTE_OFF 0x80
#define AL_MIDI_NOTE_ON 0x90
#define AL_MIDI_KEY_PRESSURE 0xA0
#define AL_MIDI_CONTROL 0xB0
#define AL_MIDI_PROGRAM 0xC0
#define AL_MIDI_CHANNEL_PRESSURE 0xD0
#define AL_MIDI_PITCH_BEND 0xE0
#define AL_MIDI_META 0xFF
#define AL_MIDI_META_LOOP_END 0x2D
#define AL_MIDI_META_LOOP_START 0x2E
#define AL_MIDI_META_TRACK_END 0x2F
#define AL_MIDI_META_TEMPO 0x51
#define AL_MIDI_VOLUME_CTRL 7
#define AL_MIDI_FADE_CTRL 8             /* the game's own */
#define AL_MIDI_PAN_CTRL 10
#define AL_MIDI_PRIORITY_CTRL 16
#define AL_MIDI_SUSTAIN_CTRL 64
#define AL_MIDI_FXMIX_CTRL 91
#define AL_MIDI_LEAST_FXMIX_CTRL 95     /* the game's own */
#define AL_MIDI_CHANNEL_OFF_CTRL 106    /* the game's own */
#define AL_MIDI_CHANNEL_ON_CTRL 108     /* the game's own */

/* The sequence player's events */
enum {
    AL_SEQ_REF_EVT,             /* the tune's next event is due */
    AL_SEQ_MIDI_EVT,
    AL_SEQP_MIDI_EVT,
    AL_TEMPO_EVT,
    AL_SEQ_END_EVT,
    AL_NOTE_END_EVT,
    AL_SEQP_ENV_EVT,
    AL_SEQP_META_EVT,
    AL_SEQP_API_EVT,            /* comes round every frame of the library's */
    AL_SEQP_VOL_EVT,
    AL_SEQP_PRIORITY_EVT,
    AL_SEQP_SEQ_EVT,
    AL_SEQP_BANK_EVT,
    AL_SEQP_PLAY_EVT,
    AL_SEQP_STOP_EVT,
    AL_SEQP_STOPPING_EVT,
    AL_TRACK_END,
    AL_CSP_LOOPSTART,
    AL_CSP_LOOPEND,
    AL_CSP_NOTEOFF_EVT,
    AL_NO_EVT = -1
};

typedef struct ALLink {
    struct ALLink *next;
    struct ALLink *prev;
} ALLink;

/* An event of either player; the sound player's kinds are SOUND_EVT_... of audio.h */
typedef struct ALEvent ALEvent;
struct ALEvent {
    s16 type;
    union {
        struct { u32 ticks; u8 status, byte1, byte2; u32 duration; } midi;
        struct { u32 ticks; u8 status, type, byte1, byte2, byte3; } tempo;
        struct { struct ALVoice *voice; } note;
        struct { struct ALVoice *voice; ALMicroTime delta; u8 vol; } vol;
        struct { s16 vol; } spvol;
        struct { u8 chan, priority; } sppriority;
        struct { struct ALCSeq *seq; } spseq;
        struct { const ALBank *bank; } spbank;
        struct { SoundState *state; union { s32 i; f32 f; } param; const ALBank *bank; } sound;
    } msg;
};

typedef struct ALEventListItem {
    ALLink node;                /* first: the lists link these */
    ALMicroTime delta;          /* after the one before it */
    ALEvent evt;
} ALEventListItem;

typedef struct ALEventQueue {
    ALLink freeList;
    ALLink allocList;
} ALEventQueue;

/* A voice of the synthesizer: a wave read at a pitch, and an envelope mixer that puts it left and
 * right, dry and into its bus's effect. Its volume goes in a line to where it was told */
typedef struct ALVoice {
    struct ALVoice *next;       /* those in use */
    struct ALVoice *prev;
    void *clientPrivate;
    const ALWaveTable *wave;
    s32 position;               /* the next sample of the wave */
    u32 fraction;               /* 65536ths of the way to it */
    u32 step;                   /* 65536ths of a sample of the wave to one of the output */
    s16 last[4];                /* the samples read last */
    s16 volume;                 /* where it goes */
    s16 pan;
    s16 dry;
    s16 wet;
    s32 done;                   /* samples of the way behind it, and all of them */
    s32 length;
    s16 level[2];               /* where each side set out from */
    s16 target[2];
    s16 rate[2];                /* change in 8 samples, whole and in 65536ths */
    u16 rateLow[2];
    s32 lanes[2][8];            /* the volumes of 8 samples on end, 65536ths */
    u8 aimed;                   /* the lanes and the rate are worked out for this way */
    u8 playing;
    u8 used;
    u8 bus;                     /* 0: the tunes' effect, 1: the sound effects' */
} ALVoice;

#define AL_BLOCK 160            /* samples made in one go: no delay of an effect is shorter */
#define AL_BUSES 2

/* A client of the synthesizer: a sequence player or the sound player */
typedef struct ALPlayer {
    struct ALPlayer *next;
    void *clientData;
    ALMicroTime (*handler)(void *clientData);   /* does what is due, gives the time to its next turn */
    s32 samplesLeft;            /* the sample of its next turn */
} ALPlayer;

/* A sequence as it plays */
typedef struct ALCSeq {
    u32 validTracks;            /* a bit for each that has not ended */
    f32 qnpt;                   /* quarter notes in a tick */
    u32 lastTicks;
    u32 lastDeltaTicks;
    u32 deltaFlag;
    u8 *curLoc[16];
    u8 *curBUPtr[16];           /* in a part that repeats an earlier one, and what is left of it */
    u8 curBULen[16];
    u8 lastStatus[16];
    u32 evtDeltaTicks[16];
} ALCSeq;

/* The sequence player */
typedef struct ALVoiceState {
    struct ALVoiceState *next;
    ALVoice voice;
    const ALSound *sound;
    ALMicroTime envEndTime;
    f32 pitch;
    u8 envGain;
    u8 channel;
    u8 key;
    u8 velocity;
    u8 envPhase;
    u8 phase;
} ALVoiceState;

typedef struct ALChanState {
    const ALInstrument *instrument;
    s16 bendRange;
    u8 fxId;
    ALPan pan;
    u8 priority;
    u8 vol;                     /* tuneVol times fade */
    u8 fxmix;
    u8 sustain;
    f32 pitchBend;
    u8 fade;                    /* the game's own second volume, 0 to 127 */
    u8 tuneVol;                 /* the volume the tune asked for last */
} ALChanState;

#define AL_CHANNELS 16

typedef struct ALCSPlayer {
    ALPlayer node;
    ALCSeq *target;
    ALMicroTime curTime;
    const ALBank *bank;
    s32 uspt;                   /* microseconds of a tick */
    s32 nextDelta;
    s32 state;
    u16 chanMask;               /* a bit for each channel that is on */
    s16 vol;
    u8 maxChannels;
    u8 leastFxMix;
    ALEvent nextEvent;
    ALEventQueue evtq;
    ALMicroTime frameTime;
    ALChanState chanState[AL_CHANNELS];
    ALVoiceState *vAllocHead;
    ALVoiceState *vAllocTail;
    ALVoiceState *vFreeList;
    u8 voiceLimit;              /* no new voice when more than this many sound */
    u8 voiceCount;
} ALCSPlayer;

/* The game's sound player. A sound effect is a chain of bank sounds; each has a state while it
 * waits or sounds. */
#define SOUND_FREE 0
#define SOUND_PLAYING 1
#define SOUND_RELEASING 2
#define SOUND_STOLEN 3
#define SOUND_WAITING 4         /* no voice was free: tried again a frame later */
#define SOUND_NEW 5

#define SOUND_FIRST 0x01        /* the last made of its chain, which the handle holds */
#define SOUND_LOOPED 0x02       /* its envelope holds, or never decays */
#define SOUND_VOICED 0x04       /* it has a synthesizer voice */
#define SOUND_CHAINED 0x10      /* plays the chain again from its marked sound */
#define SOUND_SWEEP 0x20        /* the detune is no detune: it changes the pitch every frame */

struct SoundState {
    SoundState *next;
    SoundState *prev;
    const ALSound *sound;
    ALVoice voice;
    f32 basePitch;              /* from the bank's key */
    f32 pitch;
    SoundState **handle;        /* the owner's pointer, cleared when the sound ends */
    s16 volume;
    u8 priority;
    s32 retries;
    u8 pan;
    u8 fxMix;
    u8 flags;
    u8 phase;
};

typedef struct SoundList {
    SoundState *head;           /* in use, the newest first */
    SoundState *tail;
    SoundState *free;
} SoundList;

typedef struct SoundPlayer {
    ALPlayer node;
    ALEventQueue evtq;
    ALEvent nextEvent;
    s32 maxVoices;
    s32 voiceLimit;
    ALMicroTime frameTime;
    ALMicroTime nextDelta;
    ALMicroTime curTime;
} SoundPlayer;

extern const SynthTables *gSynthTables; /* synthdriver.c: the pack's */

/* The microcode's arithmetic: 16 bits a sample, 32768 for a whole, rounded, never past the ends */
static inline s32 sampleClamp(s32 x) {
    return x > 32767 ? 32767 : x < -32768 ? -32768 : x;
}
static inline s32 sampleScale(s32 x, s32 gain) {
    return sampleClamp((x * gain + 0x4000) >> 15);
}
/* what the microcode's mixers do: the sum keeps 32767 of its 32768 parts each time */
static inline s32 sampleMix(s32 sum, s32 x, s32 gain) {
    return sampleClamp((sum * 0x7FFF + x * gain + 0x4000) >> 15);
}

#endif
