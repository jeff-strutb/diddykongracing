/* sound.h: what the sound system holds, for its own files only: the driver, the microphone, the loader and the music. */
#ifndef DS_SOUND_H
#define DS_SOUND_H
#include "ds.h"
#include "nitro.h"

/* A sound from the microphone, with its numbers behind it. */
typedef struct {
    s32 type;                       /* 00: as the microphone's */
    s32 rate;                       /* 04 */
    u32 size;                       /* 08: of the numbers */
    s8 bits;                        /* 0C: packed to so many bits each, -1 not packed */
    u8 header;                      /* 0D: where the numbers begin */
} SoundRecording;

typedef struct {
    MICAutoParam param;             /* 00 */
    void *buffer;                   /* 1C */
    u8 on;                          /* 20 */
    u8 done;                        /* 21: a recording is there */
    SoundRecording *recording;      /* 24 */
    s32 *histogram;                 /* 28: how often each loudness was there */
    s32 histogramSize;              /* 2C */
} SoundMic;

/* A sequence that plays as a sound effect, on the players from 16 on. */
typedef struct {
    NNSSndHandle handle;            /* 00 */
    s32 index;                      /* 04: in the archive of sequences */
    u16 priority;                   /* 08 */
    u16 volume;                     /* 0A */
    BOOL used;                      /* 0C */
    BOOL loops;                     /* 10: begun again at its end */
    s32 started;                    /* 14: 1 from its beginning on; nothing looks at it */
    s32 pan;                        /* 18 */
    s32 pitch;                      /* 1C */
    s32 tempo;                      /* 20 */
} SoundSeq;

typedef struct {
    NNSSndWaveOutHandle handle;     /* 00 */
    BOOL used;                      /* 04 */
    u16 priority;                   /* 08 */
} SoundWave;

typedef struct SoundSave SoundSave;

typedef struct {
    SoundMic *mic;                  /* 000 */
    SoundSave *save;                /* 004 */
    NNSSndArc arc;                  /* 008 */
    u8 *heapMemory;                 /* 098 */
    u32 heapSize;                   /* 09C */
    NNSSndHeapHandle heap;          /* 0A0 */
    NNSSndHandle music;             /* 0A4 */
    SoundSeq seqs[16];              /* 0A8 */
    SoundWave waves[16];            /* 2E8 */
    s16 loaded[5];                  /* 3A8: the music in memory */
    s16 loadedCount;                /* 3B2 */
    s32 musicNo;                    /* 3B4: what plays, -1 none */
    s32 seqArc;                     /* 3B8 */
    s32 bank;                       /* 3BC */
} Sound;

/* The sound heap as it is kept in a saved state. The words that are addresses are listed, for another place. */
struct SoundSave {
    u8 *base;                       /* 0000 */
    s32 count;                      /* 0004 */
    s32 words[2000];                /* 0008 */
    u32 usable[16];                 /* 1F48 */
    Sound sound;                    /* 1F88 */
};

typedef struct { s32 index; s32 value; } SoundAddress;

typedef struct {
    s32 heapEnd;                    /* 00: which end of the memory the heap is taken from */
    SoundAddress *addresses;        /* 04 */
    Sound sound;                    /* 08 */
} SoundWork;

extern "C" {
extern SoundWork gSoundWork;
extern Sound gSound;                 /* the sound part of it: the ROM reaches it by both addresses */
extern u32 gSoundUsable[16];         /* a bit for each effect that is loaded */

void *heapAlloc(u32 size, s32 tag);
void *heapAllocAligned(u32 size, s32 align, s32 tag);
void heapFree(void *memory);
void soundReset(void);
void soundMicInit(void);
void soundMicFree(void);
void soundForgetMusic(void);
void soundUpdateEffects(void);
void soundSeqStop(s32 player);
s32 soundSeqFindFree(void);
s32 soundSeqFindWeaker(u16 priority);
s32 soundWavePlay(const void *data, s32 format, s32 size, s32 rate, s32 volume, s32 priority, u8 loop, u16 pan,
    s32 speed);
void soundWaveStop(s32 player);
s32 soundWaveFindFree(void);
s32 soundWaveFindWeaker(u16 priority);
void soundMicEnd(void);
s32 soundGetWaveFormat(s32 type);
SoundRecording *soundRecordingCopy(SoundRecording *self, void *data, BOOL freeOld);
SoundRecording *soundRecordingTrim(SoundRecording *self);
SoundRecording *soundRecordingPack(SoundRecording *self, s32 bits);
s32 soundRecordingGetGain(SoundRecording *self);
void soundRecordingAmplify(SoundRecording *self, s32 gain);
BOOL soundIsUsable(s32 sound);
void soundUsableStore(u32 *to);
void soundUsableLoad(const u32 *from);
void soundUsableAdd(s32 sound);
void soundUsableClear(void);
}

#endif
