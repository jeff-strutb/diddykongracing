/* audio.h: the audio library's types as this program lays them out, and the game's own audio
 * structures. Offsets are the ROM's. The library's sequence player was changed by the game's makers:
 * it has a limit on sounding voices, a channel has a fade level, and the synthesizer has two
 * effect buses, so every voice knows which one it feeds.
 */
#ifndef AUDIO_H
#define AUDIO_H

#include "ultra.h"

typedef s32 ALMicroTime;
typedef u8 ALPan;
typedef union {
    struct { u32 w0, w1; } words;
    long long force_structure_alignment;
} Acmd;

#define AL_FX_CUSTOM 6
#define AL_STOPPED 0
#define AL_PLAYING 1
#define AL_STOPPING 2
#define AL_VOL_FULL 127
#define AL_PAN_CENTER 64
#define AL_GAIN_CHANGE_TIME 1000
#define AL_DEFAULT_PRIORITY 5
#define AL_PHASE_ATTACK 0
#define AL_PHASE_NOTEON 0
#define AL_PHASE_DECAY 1
#define AL_PHASE_SUSTAIN 2
#define AL_PHASE_RELEASE 3
#define AL_PHASE_SUSTREL 4

/* The sequence player's events */
enum {
    AL_SEQ_REF_EVT,
    AL_SEQ_MIDI_EVT,
    AL_SEQP_MIDI_EVT,
    AL_TEMPO_EVT,
    AL_SEQ_END_EVT,
    AL_NOTE_END_EVT,
    AL_SEQP_ENV_EVT,
    AL_SEQP_META_EVT,
    AL_SEQP_PROG_EVT,
    AL_SEQP_API_EVT,
    AL_SEQP_VOL_EVT,
    AL_SEQP_LOOP_EVT,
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
    AL_TREM_OSC_EVT,
    AL_VIB_OSC_EVT
};

typedef struct ALLink_s {
    struct ALLink_s *next;
    struct ALLink_s *prev;
} ALLink;

typedef struct {
    u8 *base;                   /* 0x00 */
    u8 *cur;                    /* 0x04 */
    s32 len;                    /* 0x08 */
    s32 count;                  /* 0x0C */
} ALHeap;

/* Banks */
typedef struct {
    u8 *offset;
    s32 len;
} ALSeqData;

typedef struct {
    s16 revision;               /* 0x00 */
    s16 seqCount;               /* 0x02 */
    ALSeqData seqArray[1];      /* 0x04 */
} ALSeqFile;

typedef struct {
    s32 order;
    s32 npredictors;
    s16 book[1];
} ALADPCMBook;

typedef struct {
    u32 start;
    u32 end;
    u32 count;
    s16 state[16];
} ALADPCMloop;

typedef struct {
    u32 start;
    u32 end;
    u32 count;
} ALRawLoop;

typedef struct {
    u8 *base;                   /* 0x00 */
    s32 len;                    /* 0x04 */
    u8 type;                    /* 0x08 */
    u8 flags;                   /* 0x09 */
    union {
        struct { ALADPCMloop *loop; ALADPCMBook *book; } adpcmWave;
        struct { ALRawLoop *loop; } rawWave;
    } waveInfo;                 /* 0x0C */
} ALWaveTable;

typedef struct {
    u8 velocityMin;             /* 0x00  a sound effect: low bits of the next sound of its chain */
    u8 velocityMax;             /* 0x01  a sound effect: frames until that sound starts */
    u8 keyMin;                  /* 0x02  a sound effect: volume group, top 2 bits of the next sound */
    u8 keyMax;                  /* 0x03  a sound effect: effect mix, flags in the high 4 bits */
    u8 keyBase;                 /* 0x04 */
    s8 detune;                  /* 0x05 */
} ALKeyMap;

typedef struct {
    ALMicroTime attackTime;     /* 0x00 */
    ALMicroTime decayTime;      /* 0x04  -1: sounds until stopped */
    ALMicroTime releaseTime;    /* 0x08 */
    u8 attackVolume;            /* 0x0C */
    u8 decayVolume;             /* 0x0D */
} ALEnvelope;

typedef struct {
    ALEnvelope *envelope;       /* 0x00 */
    ALKeyMap *keyMap;           /* 0x04 */
    ALWaveTable *wavetable;     /* 0x08 */
    ALPan samplePan;            /* 0x0C */
    u8 sampleVolume;            /* 0x0D */
    u8 flags;                   /* 0x0E */
} ALSound;

typedef struct {
    u8 volume;                  /* 0x00 */
    ALPan pan;                  /* 0x01 */
    u8 priority;                /* 0x02 */
    u8 flags;                   /* 0x03 */
    u8 tremType;                /* 0x04 */
    u8 tremRate;                /* 0x05 */
    u8 tremDepth;               /* 0x06 */
    u8 tremDelay;               /* 0x07 */
    u8 vibType;                 /* 0x08 */
    u8 vibRate;                 /* 0x09 */
    u8 vibDepth;                /* 0x0A */
    u8 vibDelay;                /* 0x0B */
    s16 bendRange;              /* 0x0C */
    s16 soundCount;             /* 0x0E */
    ALSound *soundArray[1];     /* 0x10 */
} ALInstrument;

typedef struct {
    s16 instCount;              /* 0x00 */
    u8 flags;                   /* 0x02 */
    u8 pad;                     /* 0x03 */
    s32 sampleRate;             /* 0x04 */
    ALInstrument *percussion;   /* 0x08 */
    ALInstrument *instArray[1]; /* 0x0C */
} ALBank;

typedef struct {
    s16 revision;               /* 0x00 */
    s16 bankCount;              /* 0x02 */
    ALBank *bankArray[1];       /* 0x04 */
} ALBankFile;

/* The synthesizer's filters */
typedef Acmd *(*ALCmdHandler)(void *, s16 *, s32, s32, Acmd *);
typedef s32 (*ALSetParam)(void *, s32, void *);
typedef s32 (*ALDMAproc)(s32 addr, s32 len, void *state);
typedef ALDMAproc (*ALDMANew)(void *state);

typedef struct ALFilter_s {
    struct ALFilter_s *source;  /* 0x00 */
    ALCmdHandler handler;       /* 0x04 */
    ALSetParam setParam;        /* 0x08 */
    s16 inp;                    /* 0x0C */
    s16 outp;                   /* 0x0E */
    s32 type;                   /* 0x10 */
} ALFilter;

typedef struct {
    ALFilter filter;            /* 0x00 */
    s16 *state;                 /* 0x14 */
    s16 *lstate;                /* 0x18 */
    ALRawLoop loop;             /* 0x1C */
    ALWaveTable *table;         /* 0x28 */
    s32 bookSize;               /* 0x2C */
    ALDMAproc dma;              /* 0x30 */
    void *dmaState;             /* 0x34 */
    s32 sample;                 /* 0x38 */
    s32 lastsam;                /* 0x3C */
    s32 first;                  /* 0x40 */
    s32 memin;                  /* 0x44 */
} ALLoadFilter;

typedef struct {
    ALFilter filter;            /* 0x00 */
    s16 *state;                 /* 0x14 */
    f32 ratio;                  /* 0x18 */
    s32 upitch;                 /* 0x1C */
    f32 delta;                  /* 0x20 */
    s32 first;                  /* 0x24 */
    struct ALParam_s *ctrlList; /* 0x28 */
    struct ALParam_s *ctrlTail; /* 0x2C */
    s32 motion;                 /* 0x30 */
} ALResampler;

typedef struct {
    s16 fc;
    s16 fgain;
    union {
        s16 fccoef[16];
        s64 force_aligned;
    } fcvec;
    s16 *fstate;
    s32 first;
} ALLowPass;

typedef struct {
    u32 input;                  /* 0x00 */
    u32 output;                 /* 0x04 */
    s16 ffcoef;                 /* 0x08 */
    s16 fbcoef;                 /* 0x0A */
    s16 gain;                   /* 0x0C */
    f32 rsinc;                  /* 0x10 */
    f32 rsval;                  /* 0x14 */
    s32 rsdelta;                /* 0x18 */
    f32 rsgain;                 /* 0x1C */
    ALLowPass *lp;              /* 0x20 */
    ALResampler *rs;            /* 0x24 */
} ALDelay;

typedef s32 (*ALSetFXParam)(void *, s32, void *);

typedef struct {
    ALFilter filter;            /* 0x00 */
    s16 *base;                  /* 0x14 */
    s16 *input;                 /* 0x18 */
    u32 length;                 /* 0x1C */
    ALDelay *delay;             /* 0x20 */
    u8 section_count;           /* 0x24 */
    ALSetFXParam paramHdl;      /* 0x28 */
} ALFx;

typedef struct {
    ALFilter filter;            /* 0x00 */
    s16 *state;                 /* 0x14 */
    s16 pan;                    /* 0x18 */
    s16 volume;                 /* 0x1A */
    s16 cvolL;                  /* 0x1C */
    s16 cvolR;                  /* 0x1E */
    s16 dryamt;                 /* 0x20 */
    s16 wetamt;                 /* 0x22 */
    u16 lratl;                  /* 0x24 */
    s16 lratm;                  /* 0x26 */
    s16 ltgt;                   /* 0x28 */
    u16 rratl;                  /* 0x2A */
    s16 rratm;                  /* 0x2C */
    s16 rtgt;                   /* 0x2E */
    s32 delta;                  /* 0x30 */
    s32 segEnd;                 /* 0x34 */
    s32 first;                  /* 0x38 */
    struct ALParam_s *ctrlList; /* 0x3C */
    struct ALParam_s *ctrlTail; /* 0x40 */
    ALFilter **sources;         /* 0x44 */
    s32 motion;                 /* 0x48 */
} ALEnvMixer;

typedef struct {
    ALFilter filter;            /* 0x00 */
    s32 sourceCount;            /* 0x14 */
    s32 maxSources;             /* 0x18 */
    ALFilter **sources;         /* 0x1C */
} ALMainBus;

/* An effect bus: 0x4C bytes */
typedef struct {
    ALFilter filter;            /* 0x00 */
    s32 sourceCount;            /* 0x14 */
    s32 maxSources;             /* 0x18 */
    ALFilter **sources;         /* 0x1C */
    ALFx fx[1];                 /* 0x20 */
} ALAuxBus;

typedef struct {
    ALFilter filter;            /* 0x00 */
    s32 dramout;                /* 0x14 */
    s32 first;                  /* 0x18 */
} ALSave;

/* Voices. A physical voice: 0xE0 bytes */
typedef struct PVoice_s {
    ALLink node;                /* 0x00 */
    struct ALVoice_s *vvoice;   /* 0x08 */
    ALFilter *channelKnob;      /* 0x0C */
    ALLoadFilter decoder;       /* 0x10 */
    ALResampler resampler;      /* 0x58 */
    ALEnvMixer envmixer;        /* 0x8C */
    s32 offset;                 /* 0xD8 */
    u8 auxBus;                  /* 0xDC  the effect bus it feeds */
} PVoice;

typedef struct ALVoice_s {
    ALLink node;                /* 0x00 */
    PVoice *pvoice;             /* 0x08 */
    ALWaveTable *table;         /* 0x0C */
    void *clientPrivate;        /* 0x10 */
    s16 state;                  /* 0x14 */
    s16 priority;               /* 0x16 */
    s16 fxBus;                  /* 0x18 */
    s16 unityPitch;             /* 0x1A */
} ALVoice;

typedef struct {
    s16 priority;               /* 0x00 */
    s16 fxBus;                  /* 0x02 */
    u8 unityPitch;              /* 0x04 */
} ALVoiceConfig;

/* A change to a voice, waiting for its sample */
typedef struct ALParam_s {
    struct ALParam_s *next;     /* 0x00 */
    s32 delta;                  /* 0x04 */
    s16 type;                   /* 0x08 */
    union { f32 f; s32 i; } data;       /* 0x0C */
    union { f32 f; s32 i; } moredata;   /* 0x10 */
    union { f32 f; s32 i; } stillmoredata;      /* 0x14 */
    union { f32 f; s32 i; } yetstillmoredata;   /* 0x18 */
} ALParam;

typedef struct {
    struct ALParam_s *next;     /* 0x00 */
    s32 delta;                  /* 0x04 */
    s16 type;                   /* 0x08 */
    s16 unity;                  /* 0x0A */
    ALWaveTable *wave;          /* 0x0C */
} ALStartParam;

typedef struct {
    struct ALParam_s *next;     /* 0x00 */
    s32 delta;                  /* 0x04 */
    s16 type;                   /* 0x08 */
    s16 unity;                  /* 0x0A */
    f32 pitch;                  /* 0x0C */
    s16 volume;                 /* 0x10 */
    ALPan pan;                  /* 0x12 */
    u8 fxMix;                   /* 0x13 */
    s32 samples;                /* 0x14 */
    ALWaveTable *wave;          /* 0x18 */
} ALStartParamAlt;

typedef struct {
    struct ALParam_s *next;     /* 0x00 */
    s32 delta;                  /* 0x04 */
    s16 type;                   /* 0x08 */
    PVoice *pvoice;             /* 0x0C */
} ALFreeParam;

/* A client of the synthesizer: a sequence player or the sound player */
typedef ALMicroTime (*ALVoiceHandler)(void *);

typedef struct ALPlayer_s {
    struct ALPlayer_s *next;    /* 0x00 */
    void *clientData;           /* 0x04 */
    ALVoiceHandler handler;     /* 0x08 */
    ALMicroTime callTime;       /* 0x0C */
    s32 samplesLeft;            /* 0x10 */
} ALPlayer;

typedef struct {
    ALPlayer *head;             /* 0x00 */
    ALLink pFreeList;           /* 0x04 */
    ALLink pAllocList;          /* 0x0C */
    ALLink pLameList;           /* 0x14 */
    s32 paramSamples;           /* 0x1C */
    s32 curSamples;             /* 0x20 */
    ALDMANew dma;               /* 0x24 */
    ALHeap *heap;               /* 0x28 */
    ALParam *paramList;         /* 0x2C */
    ALMainBus *mainBus;         /* 0x30 */
    ALAuxBus *auxBus;           /* 0x34 */
    ALFilter *outputFilter;     /* 0x38 */
    s32 numPVoices;             /* 0x3C */
    s32 maxAuxBusses;           /* 0x40 */
    s32 outputRate;             /* 0x44 */
    s32 maxOutSamples;          /* 0x48 */
} ALSynth;

typedef struct {
    ALSynth drvr;
} ALGlobals;

/* What the synthesizer is made with: 0x28 bytes, the two effect buses' kinds and parameters */
typedef struct {
    s32 maxVVoices;             /* 0x00 */
    s32 maxPVoices;             /* 0x04 */
    s32 maxUpdates;             /* 0x08 */
    s32 maxFXbusses;            /* 0x0C */
    void *dmaproc;              /* 0x10 */
    ALHeap *heap;               /* 0x14 */
    s32 outputRate;             /* 0x18 */
    u8 fxType[2];               /* 0x1C */
    s32 *params[2];             /* 0x20 */
} ALSynConfig;

/* Compact sequences */
typedef struct {
    u32 trackOffset[16];        /* 0x00 */
    u32 division;               /* 0x40 */
} ALCMidiHdr;

typedef struct {
    ALCMidiHdr *base;           /* 0x00 */
    u32 validTracks;            /* 0x04 */
    f32 qnpt;                   /* 0x08 */
    u32 lastTicks;              /* 0x0C */
    u32 lastDeltaTicks;         /* 0x10 */
    u32 deltaFlag;              /* 0x14 */
    u8 *curLoc[16];             /* 0x18 */
    u8 *curBUPtr[16];           /* 0x58 */
    u8 curBULen[16];            /* 0x98 */
    u8 lastStatus[16];          /* 0xA8 */
    u32 evtDeltaTicks[16];      /* 0xB8 */
} ALCSeq;

typedef struct {
    u32 validTracks;
    s32 lastTicks;
    u32 lastDeltaTicks;
    u8 *curLoc[16];
    u8 *curBUPtr[16];
    u8 curBULen[16];
    u8 lastStatus[16];
    u32 evtDeltaTicks[16];
} ALCSeqMarker;

/* Events */
typedef struct {
    s32 ticks;
    u8 status;
    u8 byte1;
    u8 byte2;
    u32 duration;
} ALMIDIEvent;

typedef struct {
    s32 ticks;
    u8 status;
    u8 type;
    u8 len;
    u8 byte1;
    u8 byte2;
    u8 byte3;
} ALTempoEvent;

typedef struct {
    s32 ticks;
    u8 status;
    u8 type;
    u8 len;
} ALEndEvent;

typedef struct {
    struct ALVoice_s *voice;
} ALNoteEvent;

typedef struct {
    struct ALVoice_s *voice;
    ALMicroTime delta;
    u8 vol;
} ALVolumeEvent;

typedef struct {
    s16 vol;
} ALSeqpVolEvent;

typedef struct {
    void *start;
    void *end;
    s32 count;
} ALSeqpLoopEvent;

typedef struct {
    u8 chan;
    u8 priority;
} ALSeqpPriorityEvent;

typedef struct {
    void *seq;
} ALSeqpSeqEvent;

typedef struct {
    ALBank *bank;
} ALSeqpBankEvent;

typedef struct {
    struct ALVoiceState_s *vs;
    void *oscState;
    u8 chan;
} ALOscEvent;

typedef struct {
    s16 type;                   /* 0x00 */
    union {
        ALMIDIEvent midi;
        ALTempoEvent tempo;
        ALEndEvent end;
        ALNoteEvent note;
        ALVolumeEvent vol;
        ALSeqpLoopEvent loop;
        ALSeqpVolEvent spvol;
        ALSeqpPriorityEvent sppriority;
        ALSeqpSeqEvent spseq;
        ALSeqpBankEvent spbank;
        ALOscEvent osc;
    } msg;                      /* 0x04 */
} ALEvent;

typedef struct {
    ALLink node;                /* 0x00 */
    ALMicroTime delta;          /* 0x08 */
    ALEvent evt;                /* 0x0C */
} ALEventListItem;

typedef struct {
    ALLink freeList;            /* 0x00 */
    ALLink allocList;           /* 0x08 */
    s32 eventCount;             /* 0x10 */
} ALEventQueue;

/* The sequence player */
typedef struct ALVoiceState_s {
    struct ALVoiceState_s *next; /* 0x00 */
    ALVoice voice;              /* 0x04 */
    ALSound *sound;             /* 0x20 */
    ALMicroTime envEndTime;     /* 0x24 */
    f32 pitch;                  /* 0x28 */
    f32 vibrato;                /* 0x2C */
    u8 envGain;                 /* 0x30 */
    u8 channel;                 /* 0x31 */
    u8 key;                     /* 0x32 */
    u8 velocity;                /* 0x33 */
    u8 envPhase;                /* 0x34 */
    u8 phase;                   /* 0x35 */
    u8 tremelo;                 /* 0x36 */
    u8 flags;                   /* 0x37  1: tremolo running, 2: vibrato running */
} ALVoiceState;

typedef struct {
    ALInstrument *instrument;   /* 0x00 */
    s16 bendRange;              /* 0x04 */
    u8 fxId;                    /* 0x06 */
    ALPan pan;                  /* 0x07 */
    u8 priority;                /* 0x08 */
    u8 vol;                     /* 0x09 */
    u8 fxmix;                   /* 0x0A */
    u8 sustain;                 /* 0x0B */
    f32 pitchBend;              /* 0x0C */
    u8 fade;                    /* 0x10  the game's own second volume, 0 to 127 */
    u8 tuneVol;                 /* 0x11  the volume the tune asked for last; vol is that times fade */
} ALChanState;

typedef ALMicroTime (*ALOscInit)(void **oscState, f32 *initVal, u8 oscType, u8 oscRate, u8 oscDepth, u8 oscDelay);
typedef ALMicroTime (*ALOscUpdate)(void *oscState, f32 *updateVal);
typedef void (*ALOscStop)(void *oscState);

typedef struct {
    s32 maxVoices;              /* 0x00 */
    s32 maxEvents;              /* 0x04 */
    u8 maxChannels;             /* 0x08 */
    u8 debugFlags;              /* 0x09 */
    ALHeap *heap;               /* 0x0C */
    u8 voiceLimit;              /* 0x10 */
    ALOscInit initOsc;          /* 0x14 */
    ALOscUpdate updateOsc;      /* 0x18 */
    ALOscStop stopOsc;          /* 0x1C */
} ALSeqpConfig;

typedef struct {
    ALPlayer node;              /* 0x00 */
    ALSynth *drvr;              /* 0x14 */
    ALCSeq *target;             /* 0x18 */
    ALMicroTime curTime;        /* 0x1C */
    ALBank *bank;               /* 0x20 */
    s32 uspt;                   /* 0x24 */
    s32 nextDelta;              /* 0x28 */
    s32 state;                  /* 0x2C */
    u16 chanMask;               /* 0x30 */
    s16 vol;                    /* 0x32 */
    u8 maxChannels;             /* 0x34 */
    u8 debugFlags;              /* 0x35 */
    u8 leastFxMix;                  /* 0x36  set to 127 by the game */
    ALEvent nextEvent;          /* 0x38 */
    ALEventQueue evtq;          /* 0x48 */
    ALMicroTime frameTime;      /* 0x5C */
    ALChanState *chanState;     /* 0x60 */
    ALVoiceState *vAllocHead;   /* 0x64 */
    ALVoiceState *vAllocTail;   /* 0x68 */
    ALVoiceState *vFreeList;    /* 0x6C */
    u8 voiceLimit;              /* 0x70  no new voice when more than this many sound */
    u8 voiceCount;              /* 0x71 */
    ALOscInit initOsc;          /* 0x74 */
    ALOscUpdate updateOsc;      /* 0x78 */
    ALOscStop stopOsc;          /* 0x7C */
} ALCSPlayer;

typedef ALCSPlayer ALSeqPlayer;

/* The library's functions */
extern ALGlobals *alGlobals;

void alHeapInit(ALHeap *hp, u8 *base, s32 len);
void *alHeapDBAlloc(u8 *file, s32 line, ALHeap *hp, s32 num, s32 size);
#define alHeapAlloc(hp, elem, size) alHeapDBAlloc(0, 0, (hp), (elem), (size))
void alBnkfNew(ALBankFile *file, u8 *table);
void alSeqFileNew(ALSeqFile *file, u8 *base);
void alLink(ALLink *element, ALLink *after);
void alUnlink(ALLink *element);
void alInit(ALGlobals *g, ALSynConfig *c);
void alClose(ALGlobals *g);
void alCSeqNew(ALCSeq *seq, u8 *ptr);
void alCSPSetSeq(ALCSPlayer *seqp, ALCSeq *seq);
void alCSPSetBank(ALCSPlayer *seqp, ALBank *b);
void alCSPPlay(ALCSPlayer *seqp);
void alCSPStop(ALCSPlayer *seqp);
s32 alCSPGetState(ALCSPlayer *seqp);
void alCSPSetVol(ALCSPlayer *seqp, s16 vol);
s32 alCSPGetTempo(ALCSPlayer *seqp);
void alCSPSetTempo(ALCSPlayer *seqp, s32 tempo);
void alCSPSetChlPan(ALCSPlayer *seqp, u8 chan, ALPan pan);
void alCSPSetChlVol(ALCSPlayer *seqp, u8 chan, u8 vol);
u8 alCSPGetChlVol(ALCSPlayer *seqp, u8 chan);
u8 alCSPGetChlFXMix(ALCSPlayer *seqp, u8 chan);
void alEvtqNew(ALEventQueue *evtq, ALEventListItem *items, s32 itemCount);
void alEvtqPostEvent(ALEventQueue *evtq, ALEvent *evt, ALMicroTime delta);
ALMicroTime alEvtqNextEvent(ALEventQueue *evtq, ALEvent *evt);
void alSynAddPlayer(ALSynth *s, ALPlayer *client);
s32 alSynAllocVoice(ALSynth *s, ALVoice *voice, ALVoiceConfig *vc);
void alSynFreeVoice(ALSynth *s, ALVoice *voice);
void alSynStartVoice(ALSynth *s, ALVoice *voice, ALWaveTable *w);
void alSynStopVoice(ALSynth *s, ALVoice *voice);
void alSynSetVol(ALSynth *s, ALVoice *voice, s16 volume, ALMicroTime delta);
void alSynSetPitch(ALSynth *s, ALVoice *voice, f32 ratio);
void alSynSetFXMix(ALSynth *s, ALVoice *voice, u8 fxmix);
void alSynSetPriority(ALSynth *s, ALVoice *voice, s16 priority);
f32 alCents2Ratio(s32 cents);
OSIntMask osSetIntMask(OSIntMask im);
void osStopThread(OSThread *t);
f32 sqrtf(f32 x);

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

#define SOUND_EVT_PLAY 0x0001
#define SOUND_EVT_STOP 0x0002
#define SOUND_EVT_PAN 0x0004
#define SOUND_EVT_VOLUME 0x0008
#define SOUND_EVT_PITCH 0x0010
#define SOUND_EVT_FRAME 0x0020
#define SOUND_EVT_DECAY 0x0040
#define SOUND_EVT_END 0x0080
#define SOUND_EVT_FXMIX 0x0100
#define SOUND_EVT_CHAIN 0x0200
#define SOUND_EVT_RELEASE 0x0400
#define SOUND_EVT_GROUP 0x0800
#define SOUND_EVT_STOP_LOOPED 0x1000

typedef struct SoundState {
    struct SoundState *next;    /* 0x00 */
    struct SoundState *prev;    /* 0x04 */
    ALSound *sound;             /* 0x08 */
    ALVoice voice;              /* 0x0C */
    f32 basePitch;              /* 0x28  from the bank's key */
    f32 pitch;                  /* 0x2C */
    struct SoundState **handle; /* 0x30  the owner's pointer, cleared when the sound ends */
    s16 volume;                 /* 0x34 */
    u8 priority;                /* 0x36 */
    s32 retries;                /* 0x38 */
    u8 pan;                     /* 0x3C */
    u8 fxMix;                   /* 0x3D */
    u8 flags;                   /* 0x3E */
    u8 phase;                   /* 0x3F */
} SoundState;

/* The same 16 bytes as an ALEvent */
typedef struct {
    u16 type;                   /* 0x00 */
    SoundState *state;          /* 0x04 */
    union { s32 i; f32 f; } param;      /* 0x08 */
    ALBank *bank;               /* 0x0C */
} SoundEvent;

typedef struct {
    SoundState *head;           /* 0x00  in use, the newest first */
    SoundState *tail;           /* 0x04 */
    SoundState *free;           /* 0x08 */
} SoundList;

typedef struct {
    ALPlayer node;              /* 0x00 */
    ALEventQueue evtq;          /* 0x14 */
    ALEvent nextEvent;          /* 0x28 */
    ALSynth *drvr;              /* 0x38 */
    SoundState *target;         /* 0x3C  the last sound started */
    SoundState *states;         /* 0x40 */
    s32 maxVoices;              /* 0x44 */
    s32 voiceLimit;             /* 0x48 */
    ALMicroTime frameTime;      /* 0x4C */
    ALMicroTime nextDelta;      /* 0x50 */
    ALMicroTime curTime;        /* 0x54 */
} SoundPlayer;

typedef struct {
    u32 maxStates;              /* 0x00 */
    u32 maxEvents;              /* 0x04 */
    s32 maxVoices;              /* 0x08 */
    ALHeap *heap;               /* 0x0C */
    u16 groups;                 /* 0x10 */
} SoundPlayerConfig;

/* A sound effect as the ROM's table has it: 10 bytes */
typedef struct {
    u16 soundId;                /* 0x00  its first sound in the bank; 0: no sound */
    u8 volume;                  /* 0x02 */
    u8 minVolume;               /* 0x03  never quieter than this, however far */
    u8 pitch;                   /* 0x04  percent */
    u8 pad5;                    /* 0x05 */
    u16 range;                  /* 0x06  how far it is heard */
    u8 priority;                /* 0x08 */
    u8 pad9;                    /* 0x09 */
} SoundDef;

/* A tune as the ROM's table has it: 3 bytes */
typedef struct {
    u8 volume;                  /* 0x00 */
    u8 tempo;                   /* 0x01  beats a minute; 0: the tune's own */
    u8 reverb;                  /* 0x02 */
} MusicDef;

/* A sound that stays at a place in the world: 0x24 bytes */
typedef struct SoundPoint {
    f32 x;                      /* 0x00 */
    f32 y;                      /* 0x04 */
    f32 z;                      /* 0x08 */
    u16 soundId;                /* 0x0C */
    u8 volume;                  /* 0x0E */
    u8 pitch;                   /* 0x0F  percent */
    u8 minVolume;               /* 0x10 */
    u8 flags;                   /* 0x11  2: one shot at coming near, 4: removed when it has played */
    u8 near;                    /* 0x12 */
    s32 range;                  /* 0x14 */
    SoundState *handle;         /* 0x18 */
    struct SoundPoint **owner;  /* 0x1C */
    u8 squared;                 /* 0x20  the volume falls with the square */
    u8 priority;                /* 0x21 */
    u8 played;                  /* 0x22 */
} SoundPoint;

/* The engine sounds of a character's vehicle, as the ROM has them: 0x4C bytes */
typedef struct {
    u16 sounds[2];              /* 0x00 */
    u8 pitchSpeeds[2][5];       /* 0x04  the speeds (percent) the pitches are given for */
    u8 volumeSpeeds[2][5];      /* 0x0E  the speeds the volumes are given for */
    u16 pitches[2][5];          /* 0x18  pitch * 10000 */
    u8 volumes[2][5];           /* 0x2C */
    u8 idleSound;               /* 0x36 */
    u8 idleVolume;              /* 0x37 */
    u8 idlePitchSlow;           /* 0x38  percent */
    u8 idlePitchFast;           /* 0x39 */
    u8 unreadA;                 /* 0x3A  copied to VehicleSound, never read there */
    u8 unreadB;                 /* 0x3B  copied to VehicleSound, never read there */
    s16 slidePitch;             /* 0x3C */
    s16 throttleUp;             /* 0x3E */
    s16 throttleDown;           /* 0x40 */
    s16 rollPitch;              /* 0x42 */
    s16 climbPitch;             /* 0x44 */
    s16 throttleMax;            /* 0x46 */
    s16 speedPitch;             /* 0x48 */
    u8 basePitch;               /* 0x4A  percent */
} VehicleSoundDef;

/* A racer's engine sounds (Racer.vehicleSound): 0xE0 bytes */
typedef struct {
    u16 sounds[2];              /* 0x00 */
    u8 pitchSpeeds[2][5];       /* 0x04 */
    u8 volumeSpeeds[2][5];      /* 0x0E */
    u16 pitches[2][5];          /* 0x18 */
    u8 volumes[2][5];           /* 0x2C */
    u8 idleSound;               /* 0x36 */
    u8 idleVolume;              /* 0x37 */
    u8 idlePitchSlow;           /* 0x38 */
    u8 idlePitchFast;           /* 0x39 */
    f32 boostPitch;             /* 0x3C  bananas raises it */
    f32 jumpPitch;              /* 0x40 */
    u8 engineFlags;                   /* 0x44  bit 0: the first engine sound is off */
    SoundState *engines[2];     /* 0x48 */
    SoundState *idle;           /* 0x50 */
    f32 volume[2];              /* 0x54 */
    f32 pitch[2];               /* 0x5C */
    u8 unreadA;                 /* 0x64  from the definition, never read */
    f32 doppler;                /* 0x68 */
    f32 lastDistance[2];        /* 0x6C  to each player */
    u8 slotState;               /* 0x74  0: no slot, 1: starts next frame, 2: sounds */
    f32 x;                      /* 0x78 */
    f32 y;                      /* 0x7C */
    f32 z;                      /* 0x80 */
    f32 distance;               /* 0x84 */
    u8 otherVolume;             /* 0x88  as the players hear another racer */
    f32 otherPitch;             /* 0x8C */
    s8 jitter;                  /* 0x90 */
    u8 pan;                     /* 0x91 */
    f32 holdPitch;              /* 0x94 */
    u8 acceleratedVolume;                   /* 0x98 */
    u8 pad99[7];
    u8 speed;                   /* 0xA0  percent */
    f32 throttle;               /* 0xA4 */
    SoundState *skid;           /* 0xA8 */
    u16 skidVolume;             /* 0xAC */
    f32 throttleUp;             /* 0xB0 */
    f32 throttleDown;           /* 0xB4 */
    u8 unreadB;                 /* 0xB8  from the definition, never read */
    f32 slidePitch;             /* 0xBC */
    f32 rollPitch;              /* 0xC0 */
    f32 climbPitch;             /* 0xC4 */
    f32 throttleMax;            /* 0xC8 */
    f32 speedPitch;             /* 0xCC */
    u8 skidTime;                /* 0xD0 */
    f32 basePitch;              /* 0xD4 */
    u8 diving;                  /* 0xD8 */
    SoundState *dive;           /* 0xDC */
} VehicleSound;

#endif
