/* waterWaves.cpp: the waves on a stretch of water: two grids of heights, the present and the last one, stepped by the
   wave equation. The grid repeats in both directions; a border of one point surrounds it. waterPatch.cpp draws them. */
#include "ds.h"
#include "nitro.h"

typedef struct {
    u8 pad00[0x14];
    fx16 time, speed, damping;                  /* 14, 16, 18: of one step */
    u8 width, depth;                            /* 1A, 1B: in units of four points */
    u8 pad1C[0x1B];
    u8 pictureTime;                             /* 37: frames for each picture of the texture */
} WavesSetup;

typedef struct {
    s16 f0, f2, f4;
    u16 f6;
    void *file;                                 /* 08 */
} PictureSet;

typedef struct {
    PictureSet pictures;                        /* 00 */
    s8 picture;                                 /* 0C */
    s8 pictureStep;                             /* 0D: 1 or -1, they go to and fro */
    u8 pictureAge;                              /* 0E */
    u8 pad0F[9];
    s32 width, depth;                           /* 18, 1C: points */
    fx32 keep, keepLast, spread;                /* 20, 24, 28: the shares of a height, the one before it, its neighbours */
    WavesSetup *setup;                          /* 2C */
    s32 f30;
    s16 *heights[2];                            /* 34 */
    s16 now;                                    /* 3C: which of the two is the present */
} Waves;

typedef struct { s32 format, sizeS, sizeT, repeat, f10, f14; u32 address, palette; s32 f20; } WavesTexture;

extern "C" {

void *assetGet(s32 file);
void texFlipInit(PictureSet *set, void *file, s32 a);
void texFlipSetFrame(PictureSet *set, WavesTexture *out, s32 picture);
s32 texFlipFrames(PictureSet *set);
void *arrayNew(u32 size);
void arrayFree(void *p);
s32 remainderFast(s32 a, s32 b);
void wavesSetTexture(Waves *self, s32 file);
void wavesDestroy(Waves *self);

#define WAVES_CELL 0x2000                       /* twice the distance of two points */

/* a / b, both times ten first */
static inline fx32 wavesRatio(fx32 a, fx32 b)
{
    return FX_Div(FX_MulFunc(a, 0xA000), FX_MulFunc(b, 0xA000));
}

/* Values known at compile time are worked out while it runs here. */
#pragma opt_propagation off
/* @implements main:0201F0B4 ds wavesInit
   the three factors of a step: (4 - 8k) / (ut + 2), (ut - 2) / (ut + 2) and 2k / (ut + 2), k = c2 t2 / d2 */
Waves *wavesInit(Waves *self, WavesSetup *setup, s32 texture)
{
    s32 points, bytes;
    fx32 time, speed, damping, ct2, d2, top8, d210, below;
    u32 cell = WAVES_CELL;

    self->setup = setup;
    self->now = 0;
    self->width = self->setup->width << 2;
    self->depth = self->setup->depth << 2;
    points = (self->width + 2) * (self->depth + 2);
    bytes = points << 2;
    self->heights[0] = (s16 *) arrayNew(bytes);
    self->heights[1] = self->heights[0] + points;
    MIi_CpuClear16(0, self->heights[0], bytes);

    time = self->setup->time;
    speed = self->setup->speed;
    damping = self->setup->damping;
    ct2 = FX_MulFunc(FX_MulFunc(time, time), FX_MulFunc(speed, speed));
    below = FX_MulFunc(damping, speed);
    d2 = FX_MulFunc(cell >> 1, cell >> 1);
    top8 = FX_MulFunc(FX_MulFunc(0x8000, ct2), 0xA000);
    d210 = FX_MulFunc(d2, 0xA000);
    top8 = FX_MulFunc(0x4000 - FX_Div(top8, d210), 0xA000);
    below = FX_MulFunc(below + 0x2000, 0xA000);
    self->keep = FX_Div(top8, below);
    self->keepLast = FX_Div(FX_MulFunc(FX_MulFunc(damping, speed) - 0x2000, 0xA000), below);
    self->spread = FX_Div(FX_MulFunc(FX_Div(FX_MulFunc(FX_MulFunc(0x2000, ct2), 0xA000), d210), 0xA000), below);
    wavesSetTexture(self, texture);
    return self;
}

#pragma opt_propagation on

/* @implements main:0201F1DC ds wavesDelete
   only takes it apart, the memory is its owner's */
Waves *wavesDelete(Waves *self)
{
    wavesDestroy(self);
    return self;
}

/* @implements main:0201F1E8 ds wavesDestroy */
void wavesDestroy(Waves *self)
{
    if (self->heights[0]) {
        arrayFree(self->heights[0]);
        self->heights[0] = NULL;
        self->heights[1] = NULL;
    }
}

#pragma thumb off

#ifndef DS_NO_ASM

/* @implements main:0201F200 ds wavesStepGrid
   last = now * keep + last * keepLast + (the four neighbours) * spread, without the border */
asm void wavesStepGrid(const s16 *now, s16 *last, s32 width, s32 depth, fx32 keep, fx32 keepLast, fx32 spread)
{
    stmfd sp!, {r4, r5, r6, r7, r8, r9}
    ldrh r4, [sp, #24]
    ldrh r5, [sp, #28]
    orr r4, r4, r5, lsl #16
    ldrh r5, [sp, #32]
    add r2, r2, #2
    mov r2, r2, lsl #1
    add r8, r2, #2
    add r0, r0, r8
    add r1, r1, r8
    sub r3, r3, #1
    mov r7, r3
rows:
    sub r6, r2, #6
    ldrsh r8, [r0, #-2]
points:
    ldrsh r9, [r0, #2]
    add r8, r8, r9
    ldrsh r9, [r0, r2]
    add r8, r8, r9
    ldrsh r9, [r0, -r2]
    add r8, r8, r9
    mul r9, r8, r5
    ldrsh r8, [r1]
    smlabt r9, r8, r4, r9
    ldrsh r8, [r0], #2
    smlabb r9, r8, r4, r9
    mov r9, r9, lsr #12
    strh r9, [r1], #2
    subs r6, r6, #2
    bpl points
    add r0, r0, #4
    add r1, r1, #4
    subs r7, r7, #1
    bpl rows
    ldmfd sp!, {r4, r5, r6, r7, r8, r9}
    bx lr
}

#else

void wavesStepGrid(const s16 *now, s16 *last, s32 width, s32 depth, fx32 keep, fx32 keepLast, fx32 spread)
{
    s32 row = width + 2;
    s32 z = depth - 1;

    now += row + 1;
    last += row + 1;
    /* both loops test at their end: one row and one point are done even when there are none */
    do {
        s32 x = row * 2 - 6;                    /* in bytes */
        s32 left = now[-1];

        do {
            s32 sum = (left + now[1] + now[row] + now[-row]) * (u16) spread;

            sum += *last * (s16) keepLast;
            left = *now++;
            sum += left * (s16) keep;
            *last++ = (u32) sum >> 12;
        } while ((x -= 2) >= 0);
        now += 2;
        last += 2;
    } while (--z >= 0);
}

#endif

#pragma thumb on

/* @implements main:0201F28C ds wavesStep
   the next heights go where the last ones were; then the next picture of the texture */
void wavesStep(Waves *self)
{
    wavesStepGrid(self->heights[self->now], self->heights[1 - self->now], self->width, self->depth, self->keep,
                  self->keepLast, self->spread);
    self->now = 1 - self->now;
    self->pictureAge++;
    if (self->pictureAge > self->setup->pictureTime) {
        s32 end;
        self->pictureAge = 0;
        self->picture = self->picture + self->pictureStep;
        end = texFlipFrames(&self->pictures) - 1;
        if (self->picture > end) {
            self->picture = end * 2 - self->picture;
            self->pictureStep = -self->pictureStep;
        }
        if (self->picture < 0) {
            self->picture = -self->picture;
            self->pictureStep = -self->pictureStep;
        }
    }
}

#pragma thumb off

#ifndef DS_NO_ASM

/* @implements main:0201F31C ds wavesCopyRow
   count points, eight at a time; for the rest it jumps into the middle */
asm void wavesCopyRow(const s16 *from, s16 *to, s32 count)
{
again:
    subs r2, r2, #8
    bpl eight
    cmn r2, #8
    subgt pc, pc, r2, lsl #3
    bx lr
eight:
    ldrh r3, [r0], #2
    strh r3, [r1], #2
    ldrh r3, [r0], #2
    strh r3, [r1], #2
    ldrh r3, [r0], #2
    strh r3, [r1], #2
    ldrh r3, [r0], #2
    strh r3, [r1], #2
    ldrh r3, [r0], #2
    strh r3, [r1], #2
    ldrh r3, [r0], #2
    strh r3, [r1], #2
    ldrh r3, [r0], #2
    strh r3, [r1], #2
    ldrh r3, [r0], #2
    strh r3, [r1], #2
    b again
}

#else

void wavesCopyRow(const s16 *from, s16 *to, s32 count)
{
    while (count-- > 0)
        *to++ = *from++;
}

#endif

/* @implements main:0201F374 ds wavesCopyHeights
   a rectangle of the heights that begins at x, z, going round at the edges. It hands wavesCopyRow bytes where that wants
   points, so each piece writes twice its length; the next one mends all but the last. */
void wavesCopyHeights(Waves *self, s16 *out, s32 width, s32 depth, s32 x, s32 z)
{
    s16 *grid;

    x = remainderFast(x, self->width);
    z = remainderFast(z, self->depth);
    grid = self->heights[self->now] + (self->width + 3);
    while (depth--) {
        s16 *row = grid + z * (self->width + 2);
        s32 left = width;
        s32 at = x;
        while (left) {
            s32 n = self->width - at;
            if (n >= left)
                n = left;
            wavesCopyRow(row + at, out, n * 2);
            at += n;
            left -= n;
            if (at >= self->width)
                at = 0;
            out += n;
        }
        z++;
        if (z >= self->depth)
            z = 0;
    }
}

/* @implements main:0201F478 ds wavesGetHeight */
s32 wavesGetHeight(Waves *self, s32 x, s32 z)
{
    x = remainderFast(x, self->width);
    z = remainderFast(z, self->depth);
    return self->heights[self->now][(z + 1) * (self->width + 2) + (x + 1)];
}

#pragma thumb on

/* @implements main:0201F4CC ds wavesPush
   raises one point */
void wavesPush(Waves *self, s32 x, s32 z, s32 amount)
{
    self->heights[self->now][(x + 1) + (z + 1) * (self->width + 2)] += amount;
}

/* @implements main:0201F4F0 ds wavesSetTexture */
void wavesSetTexture(Waves *self, s32 file)
{
    texFlipInit(&self->pictures, assetGet(file), 0);
    self->picture = 0;
    self->pictureAge = 0;
    self->pictureStep = 1;
}

/* @implements main:0201F510 ds wavesGetTexture */
void wavesGetTexture(Waves *self, WavesTexture *out)
{
    texFlipSetFrame(&self->pictures, out, self->picture);
}

}
