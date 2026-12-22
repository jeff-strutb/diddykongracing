/* mathutil.c: the hand-written functions of mathutil.s in C: the guard of the interrupts, matrices,
 * random numbers, angles, sines and arctangents. Angles: 0x10000 is a full turn. A matrix is four
 * rows, a point is multiplied from the left: x' = x m00 + y m10 + z m20 + m30.
 * @cflags -O2 -mips2
 */
#include "level.h"

#define SINE_SCALE (1.0f / 65536.0f)    /* the table's sines are 16.16 */
#define FIXED_ONE 65536.0f
#define NO_NORMALS 255                  /* TriangleBatch.frameFraction: the batch is not lit */

/* To the nearest whole number, a half to the even one: the processor's own way when nothing is set */
#define ROUND(result, value) \
    { \
        f32 rest; \
        result = (s32) (value); \
        if ((value) > -8388608.0f && (value) < 8388608.0f) { \
            rest = (value) - (f32) result; \
            if (rest > 0.5f || (rest == 0.5f && (result & 1))) { \
                result++; \
            } else if (rest < -0.5f || (rest == -0.5f && (result & 1))) { \
                result--; \
            } \
        } \
    }

extern s8 gInterruptsGuarded;           /* 0: interruptsOff and interruptsRestore do nothing */
extern u32 gRandomSeed;
extern u32 gRandomSeedSaved;
extern u16 gSineTable[1025];            /* a quarter turn, 0x8000 is 1 */
extern s16 gArctanTable[1025];          /* the angles whose tangents are 0 to 1 */

#pragma intrinsic(sqrtf)

void __osSetWatchLo(u32 value);
void __osSetWatchHi(u32 value);

void guMtxXFMF(MtxF m, f32 x, f32 y, f32 z, f32 *ox, f32 *oy, f32 *oz);
s32 mathAtan2(s32 x, s32 z);
f32 mathSinf(s16 angle);
f32 mathCosf(s16 angle);
s32 mathCos(s16 angle);
s32 mathSin(s16 angle);
s32 mathCosCoarse(s16 angle);
s32 mathSinCoarse(s16 angle);

/* @draft 0x8006F510 us interruptsOff
   WHAT IT DOES: turns the interrupts off
   HOW: clears bit 0 of the status register, if gInterruptsGuarded says so; __osDisableInt does the same
   WAITS: no
   entry: nothing; exit: bit 0 as it was, for interruptsRestore; when not guarded, whatever v0 held */
s32 interruptsOff(void) {
    if (gInterruptsGuarded) {
        return __osDisableInt();
    }
}

/* @draft 0x8006F53C us interruptsRestore
   WHAT IT DOES: turns the interrupts on again if they were on
   HOW: ors the mask into the status register, if gInterruptsGuarded says so; __osRestoreInt does the same
   WAITS: no
   entry: what interruptsOff gave; exit: nothing */
void interruptsRestore(s32 mask) {
    if (gInterruptsGuarded) {
        __osRestoreInt(mask);
    }
}

/* @implements 0x8006F564 us interruptsSetGuard
   WHAT IT DOES: says whether interruptsOff and interruptsRestore do anything
   HOW: stores a byte
   WAITS: no
   entry: 1 or 0; exit: gInterruptsGuarded */
void interruptsSetGuard(s32 on) {
    gInterruptsGuarded = on;
}

/* @implements 0x8006F570 us interruptsGetGuard
   WHAT IT DOES: whether interruptsOff and interruptsRestore do anything (unreached)
   HOW: loads the byte, unsigned
   WAITS: no
   entry: nothing; exit: gInterruptsGuarded */
u8 interruptsGetGuard(void) {
    return *(u8 *) &gInterruptsGuarded;
}

/* @draft 0x8006F57C us mtxFixedToHalves
   WHAT IT DOES: cuts a 16.16 matrix into halves, in the order a vector unit loads them (unreached)
   HOW: from rows 0 and 1, and from the same places in rows 2 and 3, takes one number each: first
   the two high halves, then the two low ones
   WAITS: no
   entry: the matrix, where to; exit: 32 halves */
void mtxFixedToHalves(s32 *in, volatile s16 *out) {
    s32 i;
    u32 a;
    u32 b;
    u32 c;
    u32 d;

    for (i = 4; i != 0; i--) {
        a = in[0];
        b = in[8];
        c = in[1];
        d = in[9];
        out[2] = a;
        out[3] = b;
        out[6] = c;
        out[7] = d;
        a >>= 16;
        b >>= 16;
        c >>= 16;
        d >>= 16;
        out[0] = a;
        out[1] = b;
        out[4] = c;
        out[5] = d;
        in += 2;
        out += 8;
    }
}

/* @draft 0x8006F5E0 us mtxToFixed
   WHAT IT DOES: makes a matrix of floats one of 16.16 numbers
   HOW: times 65536, the fraction dropped
   WAITS: no
   entry: the matrix, where to; exit: 16 words */
void mtxToFixed(f32 *in, s32 *out) {
    s32 i;
    f32 a;
    f32 b;
    f32 c;
    f32 d;

    for (i = 4; i != 0; i--) {
        a = in[0];
        b = in[1];
        c = in[2];
        d = in[3];
        out[0] = (s32) (a * FIXED_ONE);
        out[1] = (s32) (b * FIXED_ONE);
        out[2] = (s32) (c * FIXED_ONE);
        out[3] = (s32) (d * FIXED_ONE);
        in += 4;
        out += 4;
    }
}

/* @draft 0x8006F64C us guMtxXFMF
   WHAT IT DOES: moves a point by a matrix
   HOW: each result is stored before the next is worked out
   WAITS: no
   entry: the matrix, x, y, z, where to put each; exit: the three results */
void guMtxXFMF(MtxF m, f32 x, f32 y, f32 z, f32 *ox, f32 *oy, f32 *oz) {
    *ox = m[3][0] + (x * m[0][0] + y * m[1][0] + z * m[2][0]);
    *oy = m[3][1] + (x * m[0][1] + y * m[1][1] + z * m[2][1]);
    *oz = m[3][2] + (x * m[0][2] + y * m[1][2] + z * m[2][2]);
}

/* @draft 0x8006F6EC us mtxRotateVec
   WHAT IT DOES: turns a vector by a matrix, without the matrix's movement
   HOW: reads the vector first, so both may be the same
   WAITS: no
   entry: the matrix, the vector, where to; exit: the turned vector */
void mtxRotateVec(MtxF m, Vec3f *in, Vec3f *out) {
    f32 x;
    f32 y;
    f32 z;

    x = in->x;
    y = in->y;
    z = in->z;
    out->x = x * m[0][0] + y * m[1][0] + z * m[2][0];
    out->y = x * m[0][1] + y * m[1][1] + z * m[2][1];
    out->z = x * m[0][2] + y * m[1][2] + z * m[2][2];
}

/* @draft 0x8006F768 us mtxMultiply
   WHAT IT DOES: multiplies two matrices: first a, then b
   HOW: row by row; the middle two products are added, then the outer two, then both sums
   WAITS: no
   entry: a, b, where to, which may be a; exit: the product */
void mtxMultiply(MtxF a, MtxF b, MtxF out) {
    s32 i;
    f32 x;
    f32 y;
    f32 z;
    f32 w;
    f32 inner;
    f32 outer;

    for (i = 0; i < 4; i++) {
        x = a[i][0];
        y = a[i][1];
        z = a[i][2];
        w = a[i][3];
        outer = x * b[0][0];
        inner = y * b[1][0];
        inner += z * b[2][0];
        outer += w * b[3][0];
        out[i][0] = inner + outer;
        inner = y * b[1][1];
        outer = x * b[0][1];
        inner += z * b[2][1];
        outer += w * b[3][1];
        out[i][1] = inner + outer;
        inner = y * b[1][2];
        outer = x * b[0][2];
        inner += z * b[2][2];
        outer += w * b[3][2];
        out[i][2] = inner + outer;
        inner = y * b[1][3];
        outer = x * b[0][3];
        inner += z * b[2][3];
        outer += w * b[3][3];
        out[i][3] = inner + outer;
    }
}

/* @draft 0x8006F870 us mtxToRsp
   WHAT IT DOES: makes a matrix of floats one the graphics microcode takes
   HOW: 16.16 numbers, rounded to the nearest; all high halves first, then all low halves
   WAITS: no
   entry: the matrix, where to; exit: 64 bytes */
void mtxToRsp(f32 *in, s16 *out) {
    s32 row;
    s32 a;
    s32 b;
    s32 c;
    s32 d;
    f32 fa;
    f32 fb;
    f32 fc;
    f32 fd;

    for (row = 4; row != 0; row--) {
        fa = in[0] * FIXED_ONE;
        fb = in[1] * FIXED_ONE;
        fc = in[2] * FIXED_ONE;
        fd = in[3] * FIXED_ONE;
        ROUND(a, fa);
        ROUND(b, fb);
        ROUND(c, fc);
        ROUND(d, fd);
        out[16] = a;
        out[17] = b;
        out[18] = c;
        out[19] = d;
        out[0] = (u32) a >> 16;
        out[1] = (u32) b >> 16;
        out[2] = (u32) c >> 16;
        out[3] = (u32) d >> 16;
        in += 4;
        out += 4;
    }
}

/* @implements 0x8006F90C us randomSetSeed
   WHAT IT DOES: sets the start of the random numbers
   HOW: stores it
   WAITS: no
   entry: the seed; exit: gRandomSeed */
void randomSetSeed(u32 seed) {
    gRandomSeed = seed;
}

/* @draft 0x8006F918 us randomSaveSeed
   WHAT IT DOES: puts the seed aside, so that numbers can be drawn from a fixed one
   HOW: one place only, a second call writes over the first
   WAITS: no
   entry: nothing; exit: gRandomSeedSaved */
void randomSaveSeed(void) {
    gRandomSeedSaved = gRandomSeed;
}

/* @draft 0x8006F92C us randomRestoreSeed
   WHAT IT DOES: takes back the seed put aside
   HOW: copies it
   WAITS: no
   entry: nothing; exit: gRandomSeed */
void randomRestoreSeed(void) {
    gRandomSeed = gRandomSeedSaved;
}

/* @implements 0x8006F940 us randomGetSeed
   WHAT IT DOES: the seed as it is now (unreached)
   HOW: loads it
   WAITS: no
   entry: nothing; exit: gRandomSeed */
u32 randomGetSeed(void) {
    return gRandomSeed;
}

/* @draft 0x8006F94C us randomRange
   WHAT IT DOES: a random whole number from low to high, both possible
   HOW: the next seed is s/2 xor s*4096, with its own top 12 bits xored into the lowest ones. The
   assembly works in 64 bits and carries the lowest bit of s along in bit 32, but drops it when it
   stores the seed, so 32 bits give the same. Then the rest of a division without sign
   WAITS: no
   entry: low, high; exit: the number, gRandomSeed */
s32 randomRange(s32 low, s32 high) {
    u32 seed;

    seed = (u32) ((s32) gRandomSeed >> 1) ^ (gRandomSeed << 12);
    seed ^= seed >> 20;
    gRandomSeed = seed;
    return (seed - low) % (u32) (high - low + 1) + low;
}

/* @draft 0x8006F9B8 us vecReflect
   WHAT IT DOES: mirrors a direction at a surface, for the texture that looks like a reflection
   HOW: 2 (d n) n - d, with 0x2000 for 1. BUG: x is taken from the third result where z is meant
   WAITS: no
   entry: the direction, the result behind it; the normal, which may be the result's place;
   exit: direction[1] */
void vecReflect(Vec3s *direction, Vec3s *normal) {
    s32 x;
    s32 y;
    s32 nx;
    s32 ny;
    s32 nz;
    s32 dot;

    x = direction[0].x;
    nx = normal->x;
    dot = x * nx;
    y = direction[0].y;
    ny = normal->y;
    dot += y * ny;
    nz = normal->z;
    dot += direction[0].z * nz;
    dot >>= 12;
    direction[1].x = (dot * nx >> 13) - x;
    direction[1].y = (dot * ny >> 13) - y;
    direction[1].z = (dot * nz >> 13) - x;
}

/* @draft 0x8006FA40 us mtxFromRsp
   WHAT IT DOES: puts the halves of a microcode matrix together again (unreached)
   HOW: the high half and the low one 32 bytes on
   WAITS: no
   entry: the matrix, where to; exit: 16 numbers in 16.16 */
void mtxFromRsp(s16 *in, s32 *out) {
    s32 i;

    for (i = 0; i != 16; i++) {
        *out = (in[0] << 16) | (u16) in[16];
        in++;
        out++;
    }
}

/* @draft 0x8006FA78 us mtxTransformShort
   WHAT IT DOES: moves a point of whole numbers by a 16.16 matrix (unreached)
   HOW: in place, the fraction cut off
   WAITS: no
   entry: the matrix, the point; exit: the point */
void mtxTransformShort(s32 m[4][4], Vec3s *point) {
    s32 x;
    s32 y;
    s32 z;

    x = point->x;
    y = point->y;
    z = point->z;
    point->x = (x * m[0][0] + y * m[1][0] + z * m[2][0] + m[3][0]) >> 16;
    point->y = (x * m[0][1] + y * m[1][1] + z * m[2][1] + m[3][1]) >> 16;
    point->z = (x * m[0][2] + y * m[1][2] + z * m[2][2] + m[3][2]) >> 16;
}

/* @draft 0x8006FB60 us mtxRotateShort
   WHAT IT DOES: turns a vector of whole numbers by a 16.16 matrix
   HOW: in place, without the matrix's movement, the fraction cut off
   WAITS: no
   entry: the matrix, the vector; exit: the vector */
void mtxRotateShort(s32 m[4][4], Vec3s *vec) {
    s32 x;
    s32 y;
    s32 z;

    x = vec->x;
    y = vec->y;
    z = vec->z;
    vec->x = (y * m[1][0] + z * m[2][0] + x * m[0][0]) >> 16;
    vec->y = (y * m[1][1] + z * m[2][1] + x * m[0][1]) >> 16;
    vec->z = (y * m[1][2] + z * m[2][2] + x * m[0][2]) >> 16;
}

/* @draft 0x8006FC30 us mtxFromTransform
   WHAT IT DOES: the matrix that puts a thing where its transform says
   HOW: turns by roll, then pitch, then yaw, grows by the scale, moves
   WAITS: no
   entry: where to, the transform; exit: the matrix, and its address in a3, which mtxScaleY takes */
void mtxFromTransform(MtxF m, Transform *trans) {
    f32 sinYaw;
    f32 cosYaw;
    f32 sinPitch;
    f32 cosPitch;
    f32 sinRoll;
    f32 cosRoll;
    f32 scale;

    sinYaw = mathSin(trans->yaw) * SINE_SCALE;
    cosYaw = mathCos(trans->yaw) * SINE_SCALE;
    sinPitch = mathSin(trans->pitch) * SINE_SCALE;
    cosPitch = mathCos(trans->pitch) * SINE_SCALE;
    sinRoll = mathSin(trans->roll) * SINE_SCALE;
    cosRoll = mathCos(trans->roll) * SINE_SCALE;
    scale = trans->scale;
    m[0][3] = 0.0f;
    m[1][3] = 0.0f;
    m[2][3] = 0.0f;
    m[0][0] = (sinPitch * sinYaw * sinRoll + cosRoll * cosYaw) * scale;
    m[0][1] = sinRoll * cosPitch * scale;
    m[0][2] = (sinPitch * cosYaw * sinRoll - cosRoll * sinYaw) * scale;
    m[1][0] = (sinPitch * sinYaw * cosRoll - sinRoll * cosYaw) * scale;
    m[1][1] = cosRoll * cosPitch * scale;
    m[1][2] = (sinPitch * cosYaw * cosRoll + sinRoll * sinYaw) * scale;
    m[2][0] = cosPitch * sinYaw * scale;
    m[2][1] = -(sinPitch * scale);
    m[2][2] = cosPitch * cosYaw * scale;
    m[3][0] = trans->x;
    m[3][1] = trans->y;
    m[3][2] = trans->z;
    m[3][3] = 1.0f;
}

/* @draft 0x8006FE04 us mtxScaleY
   WHAT IT DOES: makes a thing taller or flatter: grows the matrix's second row
   HOW: BUG: the middle number is read through a3, which is no argument of the callers. It still
   holds the matrix there, because mtxFromTransform ran before and left it
   WAITS: no
   entry: the matrix, the factor, a2 unused, a3 as mtxFromTransform left it; exit: the matrix */
void mtxScaleY(MtxF m, f32 scale, s32 unused, MtxF left) {
    m[1][0] = m[1][0] * scale;
    m[1][1] = left[1][1] * scale;
    m[1][2] = m[1][2] * scale;
}

/* @draft 0x8006FE30 us mtxMoveY
   WHAT IT DOES: moves a thing along its own upward direction
   HOW: adds the second row, times the distance, to the fourth
   WAITS: no
   entry: the matrix, how far; exit: the matrix */
void mtxMoveY(MtxF m, f32 distance) {
    f32 x;
    f32 y;
    f32 z;

    x = m[1][0] * distance + m[3][0];
    y = m[1][1] * distance + m[3][1];
    z = m[1][2] * distance + m[3][2];
    m[3][0] = x;
    m[3][1] = y;
    m[3][2] = z;
}

/* @draft 0x8006FE74 us mtxFromInverse
   WHAT IT DOES: the matrix that takes the world to where a thing is, for a camera: its angles and
   place come in negated
   HOW: moves first, then turns by yaw, pitch and roll; no scale
   WAITS: no
   entry: where to, the negated transform; exit: the matrix */
void mtxFromInverse(MtxF m, Transform *trans) {
    f32 sinYaw;
    f32 cosYaw;
    f32 sinPitch;
    f32 cosPitch;
    f32 sinRoll;
    f32 cosRoll;
    f32 x;
    f32 y;
    f32 z;

    sinYaw = mathSin(trans->yaw) * SINE_SCALE;
    cosYaw = mathCos(trans->yaw) * SINE_SCALE;
    sinPitch = mathSin(trans->pitch) * SINE_SCALE;
    cosPitch = mathCos(trans->pitch) * SINE_SCALE;
    sinRoll = mathSin(trans->roll) * SINE_SCALE;
    cosRoll = mathCos(trans->roll) * SINE_SCALE;
    m[0][3] = 0.0f;
    m[1][2] = sinPitch;
    m[1][3] = 0.0f;
    m[2][3] = 0.0f;
    m[0][0] = cosYaw * cosRoll - sinPitch * sinRoll * sinYaw;
    m[0][1] = sinPitch * cosRoll * sinYaw + cosYaw * sinRoll;
    m[0][2] = -(sinYaw * cosPitch);
    m[1][0] = -(cosPitch * sinRoll);
    m[1][1] = cosPitch * cosRoll;
    m[2][0] = sinPitch * sinRoll * cosYaw + sinYaw * cosRoll;
    m[2][1] = sinYaw * sinRoll - sinPitch * cosRoll * cosYaw;
    m[2][2] = cosYaw * cosPitch;
    x = trans->x;
    y = trans->y;
    z = trans->z;
    m[3][0] = m[0][0] * x + m[1][0] * y + m[2][0] * z;
    m[3][1] = m[0][1] * x + m[1][1] * y + m[2][1] * z;
    m[3][2] = m[0][2] * x + m[1][2] * y + m[2][2] * z;
    m[3][3] = 1.0f;
}

/* @draft 0x80070058 us mtxStartInverse
   WHAT IT DOES: the beginning of a matrix like mtxFromInverse, given up unfinished (unreached)
   HOW: works out all six sines and three products, but stores only the fourth column. The sines
   have no effect and are left out here
   WAITS: no
   entry: where to, the transform; exit: the fourth column of the matrix */
void mtxStartInverse(MtxF m, Transform *trans) {
    m[0][3] = 0.0f;
    m[1][3] = 0.0f;
    m[2][3] = 0.0f;
    m[3][3] = 1.0f;
}

/* @draft 0x80070130 us mtxFlatTurn
   WHAT IT DOES: the matrix of a flat picture: turned about the line of sight, grown
   HOW: a turn by one angle; the second row's own number has a factor more, for the shape of pixels
   WAITS: no
   entry: where to, the angle, the size, the factor; exit: the matrix */
void mtxFlatTurn(MtxF m, s32 angle, f32 scale, f32 aspect) {
    f32 sine;
    f32 cosine;

    sine = mathSin(angle) * SINE_SCALE;
    cosine = mathCos(angle) * SINE_SCALE;
    sine *= scale;
    cosine *= scale;
    m[0][2] = 0.0f;
    m[0][3] = 0.0f;
    m[1][2] = 0.0f;
    m[1][3] = 0.0f;
    m[2][0] = 0.0f;
    m[2][1] = 0.0f;
    m[2][2] = scale;
    m[2][3] = 0.0f;
    m[3][0] = 0.0f;
    m[3][1] = 0.0f;
    m[3][2] = 0.0f;
    m[3][3] = 1.0f;
    m[0][0] = cosine;
    m[0][1] = sine;
    m[1][0] = -sine;
    m[1][1] = cosine * aspect;
}

/* @draft 0x800701E4 us vecRotateShort
   WHAT IT DOES: turns a vector of whole numbers by three angles
   HOW: about z, x and y in turn, the fraction cut off after each. The angles lie the other way round
   than in a Transform: the first turns about z
   WAITS: no
   entry: the angles, the vector; exit: the vector */
void vecRotateShort(Vec3s *angles, Vec3s *vec) {
    s32 x;
    s32 y;
    s32 z;
    s32 sine;
    s32 cosine;
    s32 old;

    x = vec->x;
    y = vec->y;
    z = vec->z;
    sine = mathSin(angles->x);
    cosine = mathCos(angles->x);
    old = x;
    x = (x * cosine - y * sine) >> 16;
    y = (y * cosine + old * sine) >> 16;
    sine = mathSin(angles->y);
    cosine = mathCos(angles->y);
    old = y;
    y = (y * cosine - z * sine) >> 16;
    z = (z * cosine + old * sine) >> 16;
    sine = mathSin(angles->z);
    cosine = mathCos(angles->z);
    vec->y = y;
    vec->x = (x * cosine + z * sine) >> 16;
    vec->z = (z * cosine - x * sine) >> 16;
}

/* @draft 0x80070320 us vecRotate
   WHAT IT DOES: turns a vector the way a transform is turned
   HOW: by roll, then pitch, then yaw
   WAITS: no
   entry: the transform, of which only the angles are read, the vector; exit: the vector */
void vecRotate(Transform *trans, Vec3f *vec) {
    f32 x;
    f32 y;
    f32 z;
    f32 sine;
    f32 cosine;
    f32 old;

    x = vec->x;
    y = vec->y;
    z = vec->z;
    sine = mathSinf(trans->roll);
    cosine = mathCosf(trans->roll);
    old = x;
    x = x * cosine - y * sine;
    y = y * cosine + old * sine;
    sine = mathSinf(trans->pitch);
    cosine = mathCosf(trans->pitch);
    old = y;
    y = y * cosine - z * sine;
    z = z * cosine + old * sine;
    sine = mathSinf(trans->yaw);
    cosine = mathCosf(trans->yaw);
    vec->y = y;
    vec->x = x * cosine + z * sine;
    vec->z = z * cosine - x * sine;
}

/* @draft 0x800703D8 us vecRotateInverse
   WHAT IT DOES: turns a vector back: from the world into a thing's own directions, the angles negated
   HOW: as vecRotate in the other order: by yaw, then pitch, then roll
   WAITS: no
   entry: the transform, of which only the angles are read, the vector; exit: the vector */
void vecRotateInverse(Transform *trans, Vec3f *vec) {
    f32 x;
    f32 y;
    f32 z;
    f32 sine;
    f32 cosine;
    f32 old;

    x = vec->x;
    y = vec->y;
    z = vec->z;
    sine = mathSinf(trans->yaw);
    cosine = mathCosf(trans->yaw);
    old = x;
    x = x * cosine + z * sine;
    z = z * cosine - old * sine;
    sine = mathSinf(trans->pitch);
    cosine = mathCosf(trans->pitch);
    old = y;
    y = y * cosine - z * sine;
    z = z * cosine + old * sine;
    sine = mathSinf(trans->roll);
    cosine = mathCosf(trans->roll);
    vec->z = z;
    vec->x = x * cosine - y * sine;
    vec->y = y * cosine + x * sine;
}

/* @draft 0x80070490 us vecRotateForward
   WHAT IT DOES: turns a vector that points straight ahead: a length into a direction
   HOW: as vecRotate, but only z is read, so roll does nothing
   WAITS: no
   entry: the transform, of which only yaw and pitch are read, the vector; exit: the vector */
void vecRotateForward(Transform *trans, Vec3f *vec) {
    f32 x;
    f32 y;
    f32 z;
    s16 yaw;

    z = vec->z;
    y = -(z * mathSinf(trans->pitch));
    z = z * mathCosf(trans->pitch);
    yaw = trans->yaw;
    x = z * mathSinf(yaw);
    vec->x = x;
    vec->y = y;
    vec->z = z * mathCosf(yaw);
}

/* @draft 0x800704F0 us pointInTriangle
   WHAT IT DOES: whether a point lies in a triangle, seen from above
   HOW: it does when it is on the same side of all three edges
   WAITS: no
   entry: the point's x and z, three corners; exit: 1 or 0 */
s32 pointInTriangle(s32 x, s32 z, Vec3s *a, Vec3s *b, Vec3s *c) {
    s32 side1;
    s32 side2;
    s32 side3;

    side1 = (x - a->x) * (b->z - a->z) - (b->x - a->x) * (z - a->z);
    side2 = (x - b->x) * (c->z - b->z) - (c->x - b->x) * (z - b->z);
    if ((side1 >= 0) != (side2 >= 0)) {
        return FALSE;
    }
    side3 = (x - c->x) * (a->z - c->z) - (a->x - c->x) * (z - c->z);
    if ((side3 >= 0) != (side2 >= 0)) {
        return FALSE;
    }
    return TRUE;
}

/* @draft 0x800705F8 us mtxTranslation
   WHAT IT DOES: the matrix that only moves
   HOW: clears it, then ones and the way
   WAITS: no
   entry: where to, x, y, z; exit: the matrix */
void mtxTranslation(MtxF m, f32 x, f32 y, f32 z) {
    f32 *entry;
    f32 *end;

    entry = m[0];
    end = entry + 16;
    do {
        *entry++ = 0.0f;
    } while (entry != end);
    m[0][0] = 1.0f;
    m[1][1] = 1.0f;
    m[2][2] = 1.0f;
    m[3][3] = 1.0f;
    m[3][0] = x;
    m[3][1] = y;
    m[3][2] = z;
}

/* @draft 0x80070638 us mtxScaling
   WHAT IT DOES: the matrix that only grows
   HOW: clears it, then the three factors
   WAITS: no
   entry: where to, x, y, z; exit: the matrix */
void mtxScaling(MtxF m, f32 x, f32 y, f32 z) {
    f32 *entry;
    f32 *end;

    entry = m[0];
    end = entry + 16;
    do {
        *entry++ = 0.0f;
    } while (entry != end);
    m[3][3] = 1.0f;
    m[0][0] = x;
    m[1][1] = y;
    m[2][2] = z;
}

/* @draft 0x8007066C us mathAtan2
   WHAT IT DOES: the angle of a direction: 0 along z, 0x4000 along x
   HOW: brings the direction into the first quarter, divides the smaller by the larger in 64 bits,
   and looks the quotient up in 1024 steps
   WAITS: no
   entry: x, z; exit: the angle, 0 to 0xFFFF; 0 for no direction */
s32 mathAtan2(s32 x, s32 z) {
    s32 angle;
    s32 old;
    s32 difference;
    u32 ratio;

    if (x == 0 && z == 0) {
        return 0;
    }
    old = x;
    if (x >= 0) {
        if (z >= 0) {
            angle = 0;
        } else {
            angle = 0x4000;
            x = -z;
            z = old;
        }
    } else if (z >= 0) {
        angle = 0xC000;
        x = z;
        z = -old;
    } else {
        angle = 0x8000;
        x = -x;
        z = -z;
    }
    difference = x - z;
    if (difference >= 0) {
        ratio = ((u64) (s64) z << 11) / (u64) (s64) x;
        angle = angle + 0x4000 - gArctanTable[(ratio & 0xFFE) >> 1];
    } else {
        ratio = ((u64) (s64) x << 11) / (u64) (s64) z;
        angle = angle + gArctanTable[(ratio & 0xFFE) >> 1];
    }
    return angle & 0xFFFF;
}

/* @draft 0x80070750 us mathAtan2f
   WHAT IT DOES: mathAtan2 for floats
   HOW: times 255, rounded to the nearest. Behind its jump the ROM has eleven instructions no code
   leads to: mathSqrtFixed, below
   WAITS: no
   entry: x, z; exit: the angle, 0 to 0xFFFF */
s32 mathAtan2f(f32 x, f32 z) {
    s32 wholeX;
    s32 wholeZ;

    x *= 255.0f;
    z *= 255.0f;
    ROUND(wholeX, x);
    ROUND(wholeZ, z);
    return mathAtan2(wholeX, wholeZ);
}

/* At 0x80070780, inside mathAtan2f as the ROM is cut into functions (unreached):
   WHAT IT DOES: the square root of a 16.16 number
   HOW: as a float, rounded to the nearest
   WAITS: no
   entry: the number; exit: its root in 16.16 */
s32 mathSqrtFixed(s32 value) {
    f32 root;
    s32 result;

    root = sqrtf((f32) value / FIXED_ONE) * FIXED_ONE;
    ROUND(result, root);
    return result;
}

/* @draft 0x800707AC us mathSqrt
   WHAT IT DOES: the square root of a float (unreached)
   HOW: the float comes in a0 and leaves in v0 as well as f0, as its bits
   WAITS: no
   entry: a float's bits; exit: the root's bits */
s32 mathSqrt(s32 bits) {
    f32 root;

    root = sqrtf(*(f32 *) &bits);
    return *(s32 *) &root;
}

/* @draft 0x800707C4 us mathSinf
   WHAT IT DOES: the sine of an angle as a float
   HOW: mathSin / 65536
   WAITS: no
   entry: the angle; exit: -1 to 1 */
f32 mathSinf(s16 angle) {
    return mathSin(angle) * SINE_SCALE;
}

/* @draft 0x800707F8 us mathCosf
   WHAT IT DOES: the cosine of an angle as a float
   HOW: mathCos / 65536
   WAITS: no
   entry: the angle; exit: -1 to 1 */
f32 mathCosf(s16 angle) {
    return mathCos(angle) * SINE_SCALE;
}

/* @draft 0x8007082C us mathCos
   WHAT IT DOES: the cosine of an angle
   HOW: one instruction: adds a quarter turn and runs on into mathSin
   WAITS: no
   entry: the angle; exit: 16.16, -1 to 1 */
s32 mathCos(s16 angle) {
    return mathSin(angle + 0x4000);
}

/* @draft 0x80070830 us mathSin
   WHAT IT DOES: the sine of an angle
   HOW: a table of a quarter turn in 1024 steps, and a straight line between two entries
   WAITS: no
   entry: the angle; exit: 16.16, -1 to 1 */
s32 mathSin(s16 angle) {
    u16 *entry;
    s32 value;
    s32 turn;

    turn = angle;
    if (turn & 0x4000) {
        turn ^= 0x7FFF;
    }
    entry = &gSineTable[(turn >> 4) & 0x3FF];
    value = entry[0] * 2 + ((u32) ((entry[1] - entry[0]) * (turn & 0xF)) >> 3);
    if (turn & 0x8000) {
        value = -value;
    }
    return value;
}

/* @draft 0x8007088C us mathCosCoarse
   WHAT IT DOES: the cosine of an angle, less exact (unreached)
   HOW: one instruction: adds a quarter turn and runs on into mathSinCoarse
   WAITS: no
   entry: the angle; exit: 16.16, -1 to 1 */
s32 mathCosCoarse(s16 angle) {
    return mathSinCoarse(angle + 0x4000);
}

/* @draft 0x80070890 us mathSinCoarse
   WHAT IT DOES: the sine of an angle, less exact
   HOW: the table's entry as it is
   WAITS: no
   entry: the angle; exit: 16.16, -1 to 1 */
s32 mathSinCoarse(s16 angle) {
    s32 turn;
    s32 value;

    turn = angle;
    if (turn & 0x4000) {
        turn ^= 0x7FFF;
    }
    value = gSineTable[(turn >> 4) & 0x3FF] * 2;
    if (turn & 0x8000) {
        value = -value;
    }
    return value;
}

/* @draft 0x800708D0 us blockLight
   WHAT IT DOES: lights the vertices of a level's block from one direction (unreached)
   HOW: normalVertices is a second list of vertices with normals for places; their colour is multiplied by
   their a, 128 for 1, to which the light adds. Batches that are not lit are stepped over
   WAITS: no
   entry: the block, the light's direction; exit: r, g, b of the block's vertices */
void blockLight(LevelBlock *block, s32 *light) {
    s32 lightX;
    s32 lightY;
    s32 lightZ;
    s32 batches;
    TriangleBatch *batch;
    Vertex *from;
    Vertex *to;
    s32 skipped;
    s32 count;
    s32 dot;
    u32 level;
    u32 r;
    u32 g;
    u32 b;

    lightX = light[0];
    lightY = light[1];
    lightZ = light[2];
    batches = *(u16 *) &block->batchCount;
    batch = block->batches;
    from = (Vertex *) block->normalVertices;
    to = block->vertices;
    skipped = 0;
    do {
        count = *(u16 *) &batch[1].vertexStart - *(u16 *) &batch[0].vertexStart;
        if (batch->frameFraction == NO_NORMALS) {
            batch++;
            skipped += count;
        } else {
            if (skipped != 0) {
                to += skipped;
                from += skipped;
                skipped = 0;
            }
            batch++;
            do {
                r = from->r;
                g = from->g;
                b = from->b;
                level = from->a;
                dot = from->x * lightX + from->y * lightY + from->z * lightZ;
                if (dot > 0) {
                    level += dot >> 22;
                    if (level > 128) {
                        level = 128;
                    }
                }
                to->r = level * r >> 7;
                to->g = level * g >> 7;
                to->b = level * b >> 7;
                from++;
                to++;
            } while (--count != 0);
        }
    } while (--batches != 0);
}

/* @draft 0x80070A2C us triangleArea
   WHAT IT DOES: the area of a triangle, from the places of its corners
   HOW: from the lengths of its sides by Heron's formula; a square below 0 counts as 0
   WAITS: no
   entry: x and z of three corners; exit: the area */
f32 triangleArea(f32 x1, f32 z1, f32 x2, f32 z2, f32 x3, f32 z3) {
    f32 dx;
    f32 dz;
    f32 a;
    f32 b;
    f32 c;
    f32 half;
    f32 square;

    dx = x2 - x1;
    dz = z2 - z1;
    a = sqrtf(dx * dx + dz * dz);
    dx = x3 - x2;
    dz = z3 - z2;
    b = sqrtf(dx * dx + dz * dz);
    dx = x1 - x3;
    dz = z1 - z3;
    c = sqrtf(dx * dx + dz * dz);
    half = 0.5f * (a + b + c);
    square = (half - a) * half * ((half - b) * (half - c));
    if (square < 0.0f) {
        square = 0.0f;
    }
    return sqrtf(square);
}

/* @draft 0x80070AD8 us debugWatchWrites
   WHAT IT DOES: makes the processor stop at the next write to an address, to find who does it (unreached)
   HOW: puts the address into the watch register with bit 0 for writes. C has no word for these
   registers: the two calls are the system library's, which this ROM does not hold
   WAITS: no
   entry: a physical address; exit: nothing */
void debugWatchWrites(u32 address) {
    __osSetWatchLo(address | 1);
    __osSetWatchHi(15);
}

/* @draft 0x80070B04 us memCopy16
   WHAT IT DOES: copies memory quickly, for a picture as large as the screen
   HOW: 16 bytes at a time, at least once; the end must be met exactly
   WAITS: no
   entry: from, to, where to stop; exit: the copy */
void memCopy16(u64 *from, u64 *to, u64 *end) {
    u64 a;
    u64 b;

    do {
        a = from[0];
        b = from[1];
        from += 2;
        to += 2;
        to[-2] = a;
        to[-1] = b;
    } while (to != end);
}
