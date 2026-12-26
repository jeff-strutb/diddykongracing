/* microphone.cpp: recording with the microphone. It listens without end and counts how often each loudness is there, for
   a picture on the screen, or it fills a buffer once. That recording then has its quiet ends cut off, is made as loud as
   it can be, and is packed to six bits a number to be kept. */
#include "ds.h"
#include "nitro.h"
#include "sound.h"

extern "C" {

static inline s32 absolute(s32 x)
{
    s32 sign = x >> 31;

    return (x ^ sign) - sign;
}

#define MIC_CLOCK 0x1FF61FE                             /* the processor's clock over 4096 */
#define MIC_LEVELS_8 0x81
#define MIC_LEVELS_16 0x801

typedef struct {
    u8 *data;
    u32 bit;
} BitStream;

/* What a quiet end is. */
typedef struct {
    s32 skip;                       /* 00: numbers after the first loud one */
    s32 window;                     /* 04: numbers that are looked at together */
    s32 quiet;                      /* 08 */
    s32 loud;                       /* 0C */
} TrimLevels;

void bitStreamInit(BitStream *self, void *data);
void bitStreamWrite(BitStream *self, u32 value, u32 count);
u32 bitStreamGetSize(BitStream *self);
u32 bitsUnpack(const void *data, u32 bit, u32 width, BOOL isSigned, u8 *out, s32 count);

void soundMicOnStart(int result, void *arg);
void soundMicOnStartOnce(int result, void *arg);
void soundMicOnFull(int result, void *arg);
void soundMicOnBlock(int result, void *arg);
SoundRecording *soundRecordingTrimSide(SoundRecording *self, s32 direction);
SoundRecording *soundRecordingTrimSide8(SoundRecording *self, const TrimLevels *levels, s32 direction);
SoundRecording *soundRecordingTrimSide16(SoundRecording *self, const TrimLevels *levels, s32 direction);
void soundCountLoud8(const s8 *at, s32 step, s32 count, s16 level, s32 *loud, s32 *quiet);
void soundCountLoud16(const s16 *at, s32 step, s32 count, s16 level, s32 *loud, s32 *quiet);
void soundRecordingAmplify8(SoundRecording *self, s32 gain);
void soundRecordingAmplify16(SoundRecording *self, s32 gain);
s32 soundRecordingGetSize(SoundRecording *self);

/* @implements main:0201B88C ds soundMicInit */
void soundMicInit(void)
{
    PM_SetAmp(1);
    PM_SetAmpGain(3);
    gSoundWork.sound.mic = (SoundMic *) heapAllocAligned(sizeof(SoundMic), 4, 0x11);
}

/* @implements main:0201B8B0 ds soundMicFree */
void soundMicFree(void)
{
    PM_SetAmp(0);
    heapFree(gSoundWork.sound.mic);
    gSoundWork.sound.mic = NULL;
}

/* @implements main:0201B8CC ds soundMicListen
   a thirtieth of a second at a time, over and over */
void soundMicListen(s32 rate)
{
    MICAutoParam *param;
    u32 size = ((FX_Div(rate * 2, 60) >> 12) + 31) & ~31;
    SoundRecording *recording;
    s32 levels;
    s32 format;

    gSoundWork.sound.mic->buffer = heapAllocAligned(size, 32, 0x11);
    if (gSoundWork.sound.mic->buffer == NULL) {
        return;
    }
    {
        u32 clocks = (u32) FX_Div(MIC_CLOCK, rate) >> 12;

        param = &gSoundWork.sound.mic->param;
        param->type = 2;
        param->buffer = gSoundWork.sound.mic->buffer;
        param->size = size;
        param->buffer = gSoundWork.sound.mic->buffer;
        param->size = size;
        param->rate = clocks;
    }
    param->loop = TRUE;
    param->full = soundMicOnBlock;
    param->full_arg = NULL;
    recording = (SoundRecording *) heapAllocAligned(sizeof(SoundRecording), 4, 0x11);
    if (recording != NULL) {
        recording->type = param->type;
        recording->header = 0;
        recording->size = size;
        recording->rate = rate;
        recording->bits = -1;
        gSoundWork.sound.mic->recording = recording;
        gSoundWork.sound.mic->on = TRUE;
        format = soundGetWaveFormat(recording->type);
        if (format == 0) {
            levels = MIC_LEVELS_8;
        } else if (format == 1) {
            levels = MIC_LEVELS_16;
        }
        gSoundWork.sound.mic->histogram = (s32 *) heapAllocAligned(levels * sizeof(s32), 4, 0x11);
        gSoundWork.sound.mic->histogramSize = levels;
        if (MIC_StartAutoSamplingAsync(&gSoundWork.sound.mic->param, soundMicOnStart, NULL) != 0) {
            return;
        }
    }
}

/* @implements main:0201B9A0 ds soundMicStop */
void soundMicStop(void)
{
    MIC_StopAutoSampling();
    heapFree(gSoundWork.sound.mic->histogram);
    gSoundWork.sound.mic->histogram = NULL;
    heapFree(gSoundWork.sound.mic->buffer);
    gSoundWork.sound.mic->buffer = NULL;
    heapFree(gSoundWork.sound.mic->recording);
    gSoundWork.sound.mic->recording = NULL;
    gSoundWork.sound.mic->on = FALSE;
}

/* @implements main:0201B9E4 ds soundMicRecord */
void soundMicRecord(s32 rate, u32 size)
{
    MICAutoParam *param;
    SoundRecording *recording;

    gSoundWork.sound.mic->buffer = heapAllocAligned(size, 32, 0x11);
    if (gSoundWork.sound.mic->buffer == NULL) {
        return;
    }
    {
        u32 clocks = (u32) FX_Div(MIC_CLOCK, rate) >> 12;

        param = &gSoundWork.sound.mic->param;
        param->type = 2;
        param->buffer = gSoundWork.sound.mic->buffer;
        param->size = size;
        param->rate = clocks;
    }
    param->loop = FALSE;
    param->full = soundMicOnFull;
    param->full_arg = NULL;
    if (MIC_StartAutoSamplingAsync(&gSoundWork.sound.mic->param, soundMicOnStartOnce, NULL) == 0) {
        recording = (SoundRecording *) heapAllocAligned(sizeof(SoundRecording), 4, 0x11);
        if (recording != NULL) {
            recording->type = param->type;
            recording->header = 0;
            recording->size = size;
            recording->rate = rate;
            recording->bits = -1;
            gSoundWork.sound.mic->recording = recording;
            gSoundWork.sound.mic->on = TRUE;
        }
    }
}

/* @implements main:0201BA74 ds soundMicGetBuffer */
void *soundMicGetBuffer(void)
{
    if (gSoundWork.sound.mic->on) {
        return gSoundWork.sound.mic->buffer;
    }
    return NULL;
}

/* @implements main:0201BA90 ds soundMicFinish
   ends a recording before its buffer is full */
void soundMicFinish(void)
{
    SoundRecording *recording = gSoundWork.sound.mic->recording;

    if (gSoundWork.sound.mic->on) {
        s32 format;

        MIC_StopAutoSampling();
        recording->size = (u8 *) MIC_GetLastSamplingAddress() + 2 - (u8 *) gSoundWork.sound.mic->buffer;
        format = soundGetWaveFormat(recording->type);
        if (format == 0) {
            recording->size &= ~3;
        } else if (format == 1) {
            recording->size &= ~1;
        }
        soundMicEnd();
    }
}

/* @implements main:0201BAE0 ds soundMicTakeRecording */
SoundRecording *soundMicTakeRecording(void)
{
    if (!gSoundWork.sound.mic->on) {
        SoundRecording *recording = gSoundWork.sound.mic->recording;

        gSoundWork.sound.mic->recording = NULL;
        gSoundWork.sound.mic->done = FALSE;
        return recording;
    }
    return NULL;
}

/* @implements main:0201BB04 ds soundMicGetHistogram */
void soundMicGetHistogram(s32 **histogram, s32 *size)
{
    *histogram = gSoundWork.sound.mic->histogram;
    *size = gSoundWork.sound.mic->histogramSize;
}

static inline void soundRecordingCopyHeader(SoundRecording *to, const SoundRecording *from)
{
    to->type = from->type;
    to->rate = from->rate;
    to->size = from->size;
    to->bits = from->bits;
    to->header = from->header;
}

static inline s32 soundRecordingGetSizeInline(const SoundRecording *self)
{
    s32 size = sizeof(SoundRecording);

    size += self->size;
    return size;
}

/* @implements main:0201BB18 ds soundRecordingCopy
   the same recording with other numbers */
SoundRecording *soundRecordingCopy(SoundRecording *self, void *data, BOOL freeOld)
{
    SoundRecording *copy = (SoundRecording *) heapAllocAligned(soundRecordingGetSizeInline(self), 4, 0x11);

    if (copy == NULL) {
        return NULL;
    }
    soundRecordingCopyHeader(copy, self);
    MIi_CpuCopyFast(data, copy + 1, self->size);
    if (freeOld) {
        heapFree(self);
        heapFree(data);
    }
    copy->header = sizeof(SoundRecording);
    return copy;
}

/* @implements main:0201BB70 ds soundMicOnStart */
void soundMicOnStart(int result, void *arg)
{
}

/* @implements main:0201BB74 ds soundMicOnStartOnce */
void soundMicOnStartOnce(int result, void *arg)
{
}

/* @implements main:0201BB78 ds soundMicOnFull */
void soundMicOnFull(int result, void *arg)
{
    soundMicEnd();
}

/* @implements main:0201BB80 ds soundMicEnd */
void soundMicEnd(void)
{
    SoundRecording *recording;

    DC_InvalidateRange(gSoundWork.sound.mic->buffer, gSoundWork.sound.mic->recording->size);
    gSoundWork.sound.mic->on = FALSE;
    gSoundWork.sound.mic->done = TRUE;
    recording = soundRecordingTrim(soundRecordingCopy(gSoundWork.sound.mic->recording, gSoundWork.sound.mic->buffer, TRUE));
    if (recording != NULL) {
        soundRecordingAmplify(recording, soundRecordingGetGain(recording));
        gSoundWork.sound.mic->recording = soundRecordingPack(recording, 6);
    } else {
        gSoundWork.sound.mic->recording = NULL;
    }
}

/* @implements main:0201BBE0 ds soundRecordingPlay */
s32 soundRecordingPlay(SoundRecording *self, s32 volume, s32 speed, s32 pan, u8 loop)
{
    s32 format = soundGetWaveFormat(self->type);

    return soundWavePlay((u8 *) self + self->header, format, self->size, self->rate, volume, 0x7FFF, loop, pan, speed);
}

/* @implements main:0201BC1C ds soundGetWaveFormat
   of a type of the microphone: 0 has 8 bits, 1 has 16 */
s32 soundGetWaveFormat(s32 type)
{
    switch (type) {
    case 0:
    case 2:
        return 0;
    case 1:
    case 3:
    case 4:
    case 5:
        return 1;
    }
    return type;
}

/* @implements main:0201BC40 ds soundRecordingTrim
   NULL when there is nothing loud in it */
SoundRecording *soundRecordingTrim(SoundRecording *self)
{
    self = soundRecordingTrimSide(self, 1);
    if (self != NULL) {
        self = soundRecordingTrimSide(self, -1);
    }
    return self;
}

/* @implements main:0201BC58 ds soundRecordingTrimSide
   direction 1: the beginning, -1: the end */
SoundRecording *soundRecordingTrimSide(SoundRecording *self, s32 direction)
{
    TrimLevels levels;

    levels.skip = 80;
    levels.window = 16;
    levels.quiet = 0xC00;
    levels.loud = 0x1800;
    if (soundGetWaveFormat(self->type) == 0) {
        levels.skip >>= 1;
        levels.window >>= 1;
        levels.quiet >>= 8;
        levels.loud >>= 8;
        return soundRecordingTrimSide8(self, &levels, direction);
    }
    return soundRecordingTrimSide16(self, &levels, direction);
}

/* @implements main:0201BCB0 ds soundRecordingTrimSide8
   goes in until half of a window is loud, then back out until a whole one is quiet. The copy that is made of the rest
   reads past its end, as the new size is set after it; harmless */
SoundRecording *soundRecordingTrimSide8(SoundRecording *self, const TrimLevels *levels, s32 direction)
{
    s32 loud;
    s32 quiet;
    s8 *data;
    s32 skip = levels->skip;
    s32 window = levels->window;
    s32 quietLevel = levels->quiet;
    s32 loudLevel = levels->loud;
    s8 *end;
    s8 *at;
    s32 size;
    void *copy;
    SoundRecording *result;

    data = (s8 *) self + self->header;
    end = data + self->size;
    at = data;
    if (direction == -1) {
        at = end - 1;
    }
    for (;;) {
        if (at >= end || at < data) {
            goto silent;
        }
        if (absolute(*at) >= quietLevel) {
            at += direction * skip;
            if (at >= end || at < data) {
                goto silent;
            }
            soundCountLoud8(at, direction, window, loudLevel, &loud, &quiet);
            if (quiet > loud) {
                at += direction * window;
            } else {
                break;
            }
        } else {
            at += direction;
        }
    }
    while (at < end - 1 && at >= data + 1) {
        if (*at < quietLevel) {
            soundCountLoud8(at, -direction, window, quietLevel, &loud, &quiet);
            if (quiet == window) {
                break;
            }
            at -= direction * window;
        }
        at -= direction;
    }

    at = (s8 *) ((u32) at & ~3);
    if (at < data) {
        at = data;
    }
    if (at > end) {
        at = end;
    }
    size = end - at;
    if (direction == -1) {
        size = at - data;
    }
    size &= ~3;
    copy = heapAllocAligned(size, 4, 0x11);
    if (direction == 1) {
        MIi_CpuCopyFast(at, copy, size);
    } else {
        MIi_CpuCopyFast(data, copy, size);
    }
    result = soundRecordingCopy(self, copy, TRUE);
    result->size = size;
    return result;

silent:
    heapFree(self);
    return NULL;
}

/* @implements main:0201BDF0 ds soundRecordingTrimSide16 */
SoundRecording *soundRecordingTrimSide16(SoundRecording *self, const TrimLevels *levels, s32 direction)
{
    s32 loud;
    s32 quiet;
    s32 skip = levels->skip;
    s32 window = levels->window;
    s32 quietLevel = levels->quiet;
    s32 loudLevel = levels->loud;
    s16 *data = (s16 *) ((u8 *) self + self->header);
    s16 *end = (s16 *) ((u8 *) data + self->size);
    s16 *at = data;
    s32 size;
    void *copy;
    SoundRecording *result;

    if (direction == -1) {
        at = end - 1;
    }
    for (;;) {
        if (at >= end || at < data) {
            goto silent;
        }
        if (absolute(*at) >= quietLevel) {
            at += direction * skip;
            if (at >= end || at < data) {
                goto silent;
            }
            soundCountLoud16(at, direction, window, loudLevel, &loud, &quiet);
            if (quiet > loud) {
                at += direction * window;
            } else {
                break;
            }
        } else {
            at += direction;
        }
    }
    while (at < end - 1 && at >= data + 1) {
        if (*at < quietLevel) {
            soundCountLoud16(at, -direction, window, quietLevel, &loud, &quiet);
            if (quiet == window) {
                break;
            }
            at -= direction * window;
        }
        at -= direction;
    }

    at = (s16 *) ((u32) at & ~3);
    if (at < data) {
        at = data;
    }
    if (at > end) {
        at = end;
    }
    size = (u8 *) end - (u8 *) at;
    if (direction == -1) {
        size = (u8 *) at - (u8 *) data;
    }
    size &= ~3;
    copy = heapAllocAligned(size, 4, 0x11);
    if (direction == 1) {
        MIi_CpuCopyFast(at, copy, size);
    } else {
        MIi_CpuCopyFast(data, copy, size);
    }
    result = soundRecordingCopy(self, copy, TRUE);
    result->size = size;
    return result;

silent:
    heapFree(self);
    return NULL;
}

/* @implements main:0201BF3C ds soundCountLoud8 */
void soundCountLoud8(const s8 *at, s32 step, s32 count, s16 level, s32 *loud, s32 *quiet)
{
    *loud = 0;
    *quiet = 0;
    level = absolute(level);
    while (count != 0) {
        if (absolute(*at) >= level) {
            (*loud)++;
        } else {
            (*quiet)++;
        }
        at += step;
        count--;
    }
}

/* @implements main:0201BF84 ds soundCountLoud16 */
void soundCountLoud16(const s16 *at, s32 step, s32 count, s16 level, s32 *loud, s32 *quiet)
{
    *loud = 0;
    *quiet = 0;
    level = absolute(level);
    while (count != 0) {
        if (absolute(*at) >= level) {
            (*loud)++;
        } else {
            (*quiet)++;
        }
        at += step;
        count--;
    }
}

/* @implements main:0201BFD0 ds soundMicOnBlock */
void soundMicOnBlock(int result, void *arg)
{
    s32 size;
    s32 *histogram;

    DC_InvalidateRange(gSoundWork.sound.mic->buffer, gSoundWork.sound.mic->recording->size);
    MIi_CpuClearFast(0, gSoundWork.sound.mic->histogram, gSoundWork.sound.mic->histogramSize * sizeof(s32));
    histogram = gSoundWork.sound.mic->histogram;
    size = gSoundWork.sound.mic->recording->size;
    if (soundGetWaveFormat(gSoundWork.sound.mic->recording->type) == 0) {
        const s8 *at = (const s8 *) gSoundWork.sound.mic->buffer;

        for (s32 i = 0; i < size; i++) {
            histogram[absolute(*at++)]++;
        }
    }
}

/* a number of 256ths as a whole number */
static inline s32 wholeOf256ths(s32 x)
{
    x >>= 8;
    return x;
}

/* @implements main:0201C030 ds soundRecordingGetGain
   so that one number in fifty is cut off. The counts are never cleared, a mistake of the game */
s32 soundRecordingGetGain(SoundRecording *self)
{
    s32 format = soundGetWaveFormat(self->type);
    s32 levels;
    s32 *counts;
    s32 size = self->size;
    s32 limit;
    s32 sum;
    s32 level;
    fx32 gain;

    if (format == 0) {
        levels = MIC_LEVELS_8;
    } else if (format == 1) {
        levels = MIC_LEVELS_16;
        size >>= 1;
    }
    counts = (s32 *) heapAllocAligned(levels * sizeof(s32), 4, 0x11);
    limit = size * 5;
    sum = 0;
    if (format == 0) {
        const s8 *at = (const s8 *) self + self->header;

        for (s32 i = 0; i < size; i++) {
            counts[absolute(*at++)]++;
        }
    } else if (format == 1) {
        const s16 *at = (const s16 *) ((u8 *) self + self->header);

        for (s32 i = 0; i < size; i++, at++) {
            counts[absolute(*at) >> 4]++;
        }
    }
    for (level = levels - 1; level >= 0; level--) {
        sum += counts[level];
        if (sum >= wholeOf256ths(limit)) {
            break;
        }
    }
    gain = FX_Div(0x8000, level);
    heapFree(counts);
    return gain >> 12;
}

/* @implements main:0201C0F8 ds soundRecordingAmplify
   256 is as it was */
void soundRecordingAmplify(SoundRecording *self, s32 gain)
{
    s32 format = soundGetWaveFormat(self->type);

    if (format == 0) {
        soundRecordingAmplify8(self, gain);
    } else if (format == 1) {
        soundRecordingAmplify16(self, gain);
    }
}

/* @implements main:0201C120 ds soundRecordingAmplify8 */
void soundRecordingAmplify8(SoundRecording *self, s32 gain)
{
    s32 i;
    s8 *at;
    s32 count;

    at = (s8 *) ((u8 *) self + self->header);
    count = self->size;
    i = 0;
    for (; i < count; i++) {
        s32 x = *at;

        x = x * gain >> 8;
        if (x < 0) {
            if (x < -0x7F) {
                x = -0x7F;
            }
        } else if (x > 0x7F) {
            x = 0x7F;
        }
        *at = x;
        at++;
    }
}

/* @implements main:0201C15C ds soundRecordingAmplify16 */
void soundRecordingAmplify16(SoundRecording *self, s32 gain)
{
    s32 i;
    s16 *at;
    s32 count;

    at = (s16 *) ((u8 *) self + self->header);
    count = self->size >> 1;
    i = 0;
    for (; i < count; i++) {
        s32 x = *at;

        x = x * gain >> 8;
        if (x < 0) {
            if (x < -0x7FFF) {
                x = -0x7FFF;
            }
        } else if (x > 0x7FFF) {
            x = 0x7FFF;
        }
        *at = x;
        at++;
    }
}

/* @implements main:0201C1A0 ds soundRecordingGetSize */
s32 soundRecordingGetSize(SoundRecording *self)
{
    return soundRecordingGetSizeInline(self);
}

/* @implements main:0201C1A8 ds soundRecordingPack
   keeps the upper bits of each number; the old one is freed */
SoundRecording *soundRecordingPack(SoundRecording *self, s32 bits)
{
    BitStream stream;
    void *packed = heapAllocAligned(self->size, 4, 0x11);
    SoundRecording *result;
    u32 count;
    u32 size;
    s32 need;
    s32 format;

    if (packed == NULL) {
        return NULL;
    }
    bitStreamInit(&stream, packed);
    count = self->size;
    format = soundGetWaveFormat(self->type);
    if (format == 0) {
        u32 i;
        s32 shift = 8 - bits;
        u8 *at = (u8 *) self + self->header;

        for (i = 0; i < count; i++) {
            *at = *at >> shift;
            at++;
        }
        at = (u8 *) self + self->header;
        for (i = 0; i < count; i++) {
            bitStreamWrite(&stream, *at, bits);
            at++;
        }
    } else if (format == 1) {
        s32 shift = 16 - bits;
        u16 *at = (u16 *) ((u8 *) self + self->header);

        count >>= 1;
        for (u32 i = 0; i < count; i++) {
            *at = *at >> shift;
            at++;
        }
        at = (u16 *) ((u8 *) self + self->header);
        for (u32 i = 0; i < count; i++) {
            bitStreamWrite(&stream, *at, bits);
            at++;
        }
    }
    size = bitStreamGetSize(&stream);
    need = soundRecordingGetSize(self) - self->size;
    need += size;
    result = (SoundRecording *) heapAllocAligned(need, 4, 0x11);
    if (result == NULL) {
        heapFree(packed);
        return NULL;
    }
    soundRecordingCopyHeader(result, self);
    MI_CpuCopy8(packed, (u8 *) result + result->header, size);
    result->size = size;
    result->bits = bits;
    heapFree(self);
    heapFree(packed);
    return result;
}

/* @implements main:0201C2CC ds soundRecordingUnpack
   a new one, to be played; the packed one stays */
SoundRecording *soundRecordingUnpack(SoundRecording *self)
{
    u32 count = (u32) FX_Div(self->size << 3, self->bits) >> 12;
    u8 *data;
    s32 need = soundRecordingGetSize(self) - self->size;
    SoundRecording *result;
    s32 bits;
    s32 format;

    need += count;
    result = (SoundRecording *) heapAllocAligned(need, 4, 0x11);
    soundRecordingCopyHeader(result, self);
    bits = self->bits;
    data = (u8 *) result + result->header;
    bitsUnpack((u8 *) self + self->header, 0, bits, TRUE, data, count);
    result->size = count;
    format = soundGetWaveFormat(self->type);
    if (format == 0) {
        s32 shift = 8 - bits;

        for (long i = 0; i < count; i++) {
            *data = *data << shift;
            data++;
        }
    } else if (format == 1) {
        s32 shift = 16 - bits;
        u16 *at = (u16 *) data;

        count >>= 1;
        for (u32 i = 0; i < count; i++) {
            *at = *at << shift;
            at++;
        }
    }
    result->bits = -1;
    DC_StoreAll();
    return result;
}

/* @implements main:0201C380 ds soundMicIsDone */
u8 soundMicIsDone(void)
{
    return gSoundWork.sound.mic->done;
}

}
