/* alibrary.h: what the synthesizer and the sequence player need beside audio.h: the audio
 * microcode's commands, the filters' parameter numbers, the MIDI numbers, and the calls the files
 * seqplayer.c, seqcommands.c, fxpull.c, synthfilters.c and synthdriver.c make to each other.
 */
#ifndef ALIBRARY_H
#define ALIBRARY_H

#include "ultra.h"
#include "gbi.h"
#include "audio.h"

/* Audio commands */
#define A_CLEARBUFF 2
#define A_LOADBUFF 4
#define A_RESAMPLE 5
#define A_SAVEBUFF 6
#define A_SEGMENT 7
#define A_SETBUFF 8
#define A_DMEMMOVE 10
#define A_LOADADPCM 11
#define A_MIXER 12
#define A_POLEF 14

#define aClearBuffer(pkt, d, c)                                         \
{                                                                       \
    Acmd *_a = (Acmd *)pkt;                                             \
                                                                        \
    _a->words.w0 = _SHIFTL(A_CLEARBUFF, 24, 8) | _SHIFTL(d, 0, 24);     \
    _a->words.w1 = (unsigned int)(c);                                   \
}

#define aLoadBuffer(pkt, s)                                             \
{                                                                       \
    Acmd *_a = (Acmd *)pkt;                                             \
                                                                        \
    _a->words.w0 = _SHIFTL(A_LOADBUFF, 24, 8);                          \
    _a->words.w1 = (unsigned int)(s);                                   \
}

#define aSaveBuffer(pkt, s)                                             \
{                                                                       \
    Acmd *_a = (Acmd *)pkt;                                             \
                                                                        \
    _a->words.w0 = _SHIFTL(A_SAVEBUFF, 24, 8);                          \
    _a->words.w1 = (unsigned int)(s);                                   \
}

#define aResample(pkt, f, p, s)                                         \
{                                                                       \
    Acmd *_a = (Acmd *)pkt;                                             \
                                                                        \
    _a->words.w0 = (_SHIFTL(A_RESAMPLE, 24, 8) | _SHIFTL(f, 16, 8) |    \
                    _SHIFTL(p, 0, 16));                                 \
    _a->words.w1 = (unsigned int)(s);                                   \
}

#define aSegment(pkt, s, b)                                             \
{                                                                       \
    Acmd *_a = (Acmd *)pkt;                                             \
                                                                        \
    _a->words.w0 = _SHIFTL(A_SEGMENT, 24, 8);                           \
    _a->words.w1 = _SHIFTL(s, 24, 8) | _SHIFTL(b, 0, 24);               \
}

#define aSetBuffer(pkt, f, i, o, c)                                     \
{                                                                       \
    Acmd *_a = (Acmd *)pkt;                                             \
                                                                        \
    _a->words.w0 = (_SHIFTL(A_SETBUFF, 24, 8) | _SHIFTL(f, 16, 8) |     \
                    _SHIFTL(i, 0, 16));                                 \
    _a->words.w1 = _SHIFTL(o, 16, 16) | _SHIFTL(c, 0, 16);              \
}

#define aDMEMMove(pkt, i, o, c)                                         \
{                                                                       \
    Acmd *_a = (Acmd *)pkt;                                             \
                                                                        \
    _a->words.w0 = _SHIFTL(A_DMEMMOVE, 24, 8) | _SHIFTL(i, 0, 24);      \
    _a->words.w1 = _SHIFTL(o, 16, 16) | _SHIFTL(c, 0, 16);              \
}

#define aLoadADPCM(pkt, c, d)                                           \
{                                                                       \
    Acmd *_a = (Acmd *)pkt;                                             \
                                                                        \
    _a->words.w0 = _SHIFTL(A_LOADADPCM, 24, 8) | _SHIFTL(c, 0, 24);     \
    _a->words.w1 = (unsigned int)(d);                                   \
}

#define aMix(pkt, f, g, i, o)                                           \
{                                                                       \
    Acmd *_a = (Acmd *)pkt;                                             \
                                                                        \
    _a->words.w0 = (_SHIFTL(A_MIXER, 24, 8) | _SHIFTL(f, 16, 8) |       \
                    _SHIFTL(g, 0, 16));                                 \
    _a->words.w1 = _SHIFTL(i, 16, 16) | _SHIFTL(o, 0, 16);              \
}

#define aPoleFilter(pkt, f, g, s)                                       \
{                                                                       \
    Acmd *_a = (Acmd *)pkt;                                             \
                                                                        \
    _a->words.w0 = (_SHIFTL(A_POLEF, 24, 8) | _SHIFTL(f, 16, 8) |       \
                    _SHIFTL(g, 0, 16));                                 \
    _a->words.w1 = (unsigned int)(s);                                   \
}

/* Places in the signal processor's data memory */
#define AL_TEMP_0 0
#define AL_TEMP_1 320
#define AL_TEMP_2 640
#define AL_AUX_L_OUT 1728
#define AL_AUX_R_OUT 2048

/* Kinds of filter */
#define AL_ADPCM 0
#define AL_RESAMPLE 1
#define AL_SAVE 3
#define AL_ENVMIX 4
#define AL_FX 5
#define AL_AUXBUS 6
#define AL_MAINBUS 7

/* What a filter can be told */
#define AL_FILTER_SET_SOURCE 1
#define AL_FILTER_ADD_SOURCE 2
#define AL_FILTER_ADD_UPDATE 3
#define AL_FILTER_SET_DRAM 6
#define AL_FILTER_SET_PAN 12
#define AL_FILTER_REMOVE_SOURCE 17      /* the game's own */

/* Kinds of effect; AL_FX_CUSTOM is in audio.h */
#define AL_FX_NONE 0
#define AL_FX_SMALLROOM 1
#define AL_FX_BIGROOM 2
#define AL_FX_CHORUS 3
#define AL_FX_FLANGE 4
#define AL_FX_ECHO 5

/* The sizes of the microcode's states, and the most samples it makes in one go */
#define ADPCM_STATE_BYTES 32
#define RESAMPLE_STATE_BYTES 32
#define POLEF_STATE_BYTES 8
#define ENVMIX_STATE_BYTES 80
#define AL_MAX_RSP_SAMPLES 160
#define AUX_BUSES 2

#define AL_EVTQ_END 0x7FFFFFFF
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

/* An oscillator's event as the sequence player posts it: ALOscEvent and the channel after it */
typedef struct {
    ALVoiceState *vs;           /* 0x00 */
    void *oscState;             /* 0x04 */
    u8 chan;                    /* 0x08 */
} ALChanOscEvent;

#define OSC_CHAN(evt) (((ALChanOscEvent *) &(evt).msg)->chan)

/* A channel's state with the byte ALChanState leaves out: the volume the tune asked for last. The
 * volume at 0x09 is that times the fade. */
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
    u8 fade;                    /* 0x10 */
    u8 tuneVol;                 /* 0x11 */
} ALChanVolumes;

#define CHAN_VOLUMES(seqp, chan) (((ALChanVolumes *) (seqp)->chanState)[chan])

/* fxpull.c */
Acmd *fxPull(void *filter, s16 *outp, s32 outCount, s32 sampleOffset, Acmd *p);
s32 fxParam(void *filter, s32 paramID, void *param);
s32 fxSetSection(void *filter, s32 paramID, void *param);

/* synthfilters.c */
void fxLowPassInit(ALLowPass *lp);
void fxNew(ALFx *r, ALSynConfig *c, s16 bus, ALHeap *hp);
void synthEnvMixerNew(ALEnvMixer *m, ALHeap *hp);
void synthLoadNew(ALLoadFilter *f, ALDMANew dmaNew, ALHeap *hp);
void synthResampleNew(ALResampler *r, ALHeap *hp);
void synthAuxBusNew(ALAuxBus *m, void *sources, s32 maxSources);
void synthMainBusNew(ALMainBus *m, void *sources, s32 maxSources);
void synthSaveNew(ALSave *f);

/* synthdriver.c */
Acmd *synthAuxBusPull(void *filter, s16 *outp, s32 outCount, s32 sampleOffset, Acmd *p);
s32 synthAuxBusParam(void *filter, s32 paramID, void *param);
void *synthAllocFx(ALSynth *drvr, s16 bus, ALSynConfig *c, ALHeap *hp);
void synthSetVoiceBus(ALSynth *drvr, PVoice *pvoice, s16 bus);
void synthSetPan(ALSynth *drvr, ALVoice *voice, u8 pan);

/* The library's filters */
s32 alMainBusParam(void *filter, s32 paramID, void *param);      /* main bus */
Acmd *alMainBusPull(void *filter, s16 *outp, s32 outCount, s32 sampleOffset, Acmd *p);
s32 alSaveParam(void *filter, s32 paramID, void *param);      /* save */
Acmd *alSavePull(void *filter, s16 *outp, s32 outCount, s32 sampleOffset, Acmd *p);
s32 alLoadParam(void *filter, s32 paramID, void *param);      /* load */
Acmd *alAdpcmPull(void *filter, s16 *outp, s32 outCount, s32 sampleOffset, Acmd *p);
s32 alResampleParam(void *filter, s32 paramID, void *param);      /* resampler */
Acmd *alResamplePull(void *filter, s16 *outp, s32 outCount, s32 sampleOffset, Acmd *p);
s32 alEnvmixerParam(void *filter, s32 paramID, void *param);      /* envelope mixer */
Acmd *alEnvmixerPull(void *filter, s16 *outp, s32 outCount, s32 sampleOffset, Acmd *p);

#endif
