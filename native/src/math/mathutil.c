/* mathutil.c: matrices, random numbers, angles, sines and arctangents. Angles: 0x10000 is a full
 * turn. A matrix is four rows, a point is multiplied from the left: x' = x m00 + y m10 + z m20 + m30.
 */
#include <math.h>
#include "game.h"

#define SINE_SCALE (1.0f / 65536.0f)    /* the table's sines are 16.16 */
#define FIXED_ONE 65536.0f

extern u32 gRandomSeed;
extern u32 gRandomSeedSaved;
extern u16 gSineTable[1025];            /* a quarter turn, 0x8000 is 1 */
extern s16 gArctanTable[1025];          /* the angles whose tangents are 0 to 1 */

/* mtxToFixed: makes a matrix of floats one of 16.16 numbers, the fraction dropped
   Entry: the matrix, where to; exit: 16 numbers */
void mtxToFixed(MtxF in, s32 out[4][4]) {
    s32 i;
    s32 j;

    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            out[i][j] = (s32) (in[i][j] * FIXED_ONE);
        }
    }
}

/* guMtxXFMF: moves a point by a matrix
   Each result is stored before the next is worked out
   Entry: the matrix, x, y, z, where to put each; exit: the three results */
void guMtxXFMF(MtxF m, f32 x, f32 y, f32 z, f32 *ox, f32 *oy, f32 *oz) {
    *ox = m[3][0] + (x * m[0][0] + y * m[1][0] + z * m[2][0]);
    *oy = m[3][1] + (x * m[0][1] + y * m[1][1] + z * m[2][1]);
    *oz = m[3][2] + (x * m[0][2] + y * m[1][2] + z * m[2][2]);
}

/* mtxRotateVec: turns a vector by a matrix, without the matrix's movement
   Reads the vector first, so both may be the same
   Entry: the matrix, the vector, where to; exit: the turned vector */
void mtxRotateVec(MtxF m, const Vec3f *in, Vec3f *out) {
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

/* mtxMultiply: multiplies two matrices: first a, then b
   Row by row; the middle two products are added, then the outer two, then both sums
   Entry: a, b, where to, which may be a; exit: the product */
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

/* mtxToRsp: a matrix for the display list: the drawer takes it as the game works it out
   Entry: the matrix, where to; exit: a copy of it */
void mtxToRsp(MtxF in, Mtx *out) {
    memcpy(out->m, in, sizeof(out->m));
}

/* randomSetSeed: sets the start of the random numbers
   Entry: the seed; exit: gRandomSeed */
void randomSetSeed(u32 seed) {
    gRandomSeed = seed;
}

/* randomSaveSeed: puts the seed aside, so that numbers can be drawn from a fixed one
   One place only, a second call writes over the first
   Entry: nothing; exit: gRandomSeedSaved */
void randomSaveSeed(void) {
    gRandomSeedSaved = gRandomSeed;
}

/* randomRestoreSeed: takes back the seed put aside
   Entry: nothing; exit: gRandomSeed */
void randomRestoreSeed(void) {
    gRandomSeed = gRandomSeedSaved;
}

/* randomGetSeed: the seed as it is now
   Entry: nothing; exit: gRandomSeed */
u32 randomGetSeed(void) {
    return gRandomSeed;
}

/* randomRange: a random whole number from low to high, both possible
   The next seed is s/2 xor s*4096, with its own top 12 bits xored into the lowest ones; the number is
   the rest of a division without sign
   Entry: low, high, not less than low; exit: the number, gRandomSeed */
s32 randomRange(s32 low, s32 high) {
    u32 seed;

    seed = (u32) ((s32) gRandomSeed >> 1) ^ (gRandomSeed << 12);
    seed ^= seed >> 20;
    gRandomSeed = seed;
    return (seed - low) % (u32) (high - low + 1) + low;
}

/* vecReflect: mirrors a direction at a surface, for the texture that looks like a reflection
   2 (d n) n - d, with 0x2000 for 1. BUG: x is taken from the third result where z is meant
   Entry: the direction, the result behind it; the normal, which may be the result's place;
   exit: direction[1] */
void vecReflect(Vec3s *direction, const Vec3s *normal) {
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

/* mtxRotateShort: turns a vector of whole numbers by a 16.16 matrix
   In place, without the matrix's movement, the fraction cut off
   Entry: the matrix, the vector; exit: the vector */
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

/* mtxFromTransform: the matrix that puts a thing where its transform says
   Turns by roll, then pitch, then yaw, grows by the scale, moves
   Entry: where to, the transform; exit: the matrix */
void mtxFromTransform(MtxF m, const Transform *trans) {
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

/* mtxScaleY: makes a thing taller or flatter: grows the matrix's second row
   Entry: the matrix, the factor; exit: the matrix */
void mtxScaleY(MtxF m, f32 scale) {
    m[1][0] = m[1][0] * scale;
    m[1][1] = m[1][1] * scale;
    m[1][2] = m[1][2] * scale;
}

/* mtxMoveY: moves a thing along its own upward direction
   Adds the second row, times the distance, to the fourth
   Entry: the matrix, how far; exit: the matrix */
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

/* mtxFromInverse: the matrix that takes the world to where a thing is, for a camera: its angles and
   place come in negated
   Moves first, then turns by yaw, pitch and roll; no scale
   Entry: where to, the negated transform; exit: the matrix */
void mtxFromInverse(MtxF m, const Transform *trans) {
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

/* mtxFlatTurn: the matrix of a flat picture: turned about the line of sight, grown
   A turn by one angle; the second row's own number has a factor more, for the shape of pixels
   Entry: where to, the angle, the size, the factor; exit: the matrix */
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

/* vecRotateShort: turns a vector of whole numbers by three angles
   About z, x and y in turn, the fraction cut off after each. The angles lie the other way round
   than in a Transform: the first turns about z
   Entry: the angles, the vector; exit: the vector */
void vecRotateShort(const Vec3s *angles, Vec3s *vec) {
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

/* vecRotate: turns a vector the way a transform is turned
   By roll, then pitch, then yaw
   Entry: the transform, of which only the angles are read, the vector; exit: the vector */
void vecRotate(const Transform *trans, Vec3f *vec) {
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

/* vecRotateInverse: turns a vector back: from the world into a thing's own directions, the angles negated
   As vecRotate in the other order: by yaw, then pitch, then roll
   Entry: the transform, of which only the angles are read, the vector; exit: the vector */
void vecRotateInverse(const Transform *trans, Vec3f *vec) {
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

/* vecRotateForward: turns a vector that points straight ahead: a length into a direction
   As vecRotate, but only z is read, so roll does nothing
   Entry: the transform, of which only yaw and pitch are read, the vector; exit: the vector */
void vecRotateForward(const Transform *trans, Vec3f *vec) {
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

/* pointInTriangle: whether a point lies in a triangle, seen from above
   It does when it is on the same side of all three edges
   Entry: the point's x and z, three corners; exit: 1 or 0 */
s32 pointInTriangle(s32 x, s32 z, const Vertex *a, const Vertex *b, const Vertex *c) {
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

/* mtxTranslation: the matrix that only moves
   Clears it, then ones and the way
   Entry: where to, x, y, z; exit: the matrix */
void mtxTranslation(MtxF m, f32 x, f32 y, f32 z) {
    memset(m, 0, sizeof(MtxF));
    m[0][0] = 1.0f;
    m[1][1] = 1.0f;
    m[2][2] = 1.0f;
    m[3][3] = 1.0f;
    m[3][0] = x;
    m[3][1] = y;
    m[3][2] = z;
}

/* mtxScaling: the matrix that only grows
   Clears it, then the three factors
   Entry: where to, x, y, z; exit: the matrix */
void mtxScaling(MtxF m, f32 x, f32 y, f32 z) {
    memset(m, 0, sizeof(MtxF));
    m[3][3] = 1.0f;
    m[0][0] = x;
    m[1][1] = y;
    m[2][2] = z;
}

/* mathAtan2: the angle of a direction: 0 along z, 0x4000 along x
   Brings the direction into the first quarter, divides the smaller by the larger in 64 bits,
   and looks the quotient up in 1024 steps
   Entry: x, z; exit: the angle, 0 to 0xFFFF; 0 for no direction */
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

/* mathAtan2f: mathAtan2 for floats
   Times 255, rounded to the nearest, a half to the even one
   Entry: x, z; exit: the angle, 0 to 0xFFFF */
s32 mathAtan2f(f32 x, f32 z) {
    return mathAtan2((s32) rintf(x * 255.0f), (s32) rintf(z * 255.0f));
}

/* mathSinf: the sine of an angle as a float
   Entry: the angle; exit: -1 to 1 */
f32 mathSinf(s16 angle) {
    return mathSin(angle) * SINE_SCALE;
}

/* mathCosf: the cosine of an angle as a float
   Entry: the angle; exit: -1 to 1 */
f32 mathCosf(s16 angle) {
    return mathCos(angle) * SINE_SCALE;
}

/* mathCos: the cosine of an angle
   The sine a quarter turn further
   Entry: the angle; exit: 16.16, -1 to 1 */
s32 mathCos(s16 angle) {
    return mathSin(angle + 0x4000);
}

/* mathSin: the sine of an angle
   A table of a quarter turn in 1024 steps, and a straight line between two entries
   Entry: the angle; exit: 16.16, -1 to 1 */
s32 mathSin(s16 angle) {
    const u16 *entry;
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

/* mathSinCoarse: the sine of an angle, less exact
   The table's entry as it is
   Entry: the angle; exit: 16.16, -1 to 1 */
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

/* triangleArea: the area of a triangle, from the places of its corners
   From the lengths of its sides by Heron's formula; a square below 0 counts as 0
   Entry: x and z of three corners; exit: the area */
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

