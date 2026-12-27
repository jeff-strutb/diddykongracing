/* dsmaths.c: the Nintendo DS game's arithmetic, as its processor, its divider and its library work it out:
 * whole numbers with 12 bits behind the point (../src/ds/math and docs/ds). */
#include "dsdrive.h"

#define ARC_QUARTER 0x1922              /* of a turn, in 4096 for the length of the radius */
#define ARC_HALF 0x3244
#define ANGLE_QUARTER 0x40000

const DsTables *gDsTables;

/* ---- numbers ---- */

fx32 dsClamp(fx32 x, fx32 low, fx32 high) {
    return x < low ? low : x > high ? high : x;
}

fx32 dsWrap(fx32 x, fx32 low, fx32 high) {
    s32 range;

    range = high - low + 1;
    if (range == 0) {
        return low;
    }
    while (x < low) {
        x += range;
    }
    while (x > high) {
        x -= range;
    }
    return x;
}

/* the divider's: a number of 32 bits with 32 more behind it by one of 32 */
s64 dsDivide64(fx32 a, fx32 b) {
    if (b == 0) {
        return a < 0 ? 1 : -1;
    }
    return ((s64) ((u64) (s64) a << 32)) / b;
}

fx32 dsDiv(fx32 a, fx32 b) {
    return (fx32) ((dsDivide64(a, b) + 0x80000) >> 20);
}

s32 dsDivideWhole(s32 a, s32 b) {
    if (b == 0) {
        return a < 0 ? 1 : -1;
    }
    return (s32) ((s64) a / b);
}

s32 dsDivideSmall(s32 a, s32 b) {
    if (b > 2) {
        return dsDivideWhole(a, b);
    }
    return b < 2 ? a : a / 2;
}

fx32 dsMulPart(fx32 a, s64 part) {
    return (fx32) ((a * part + 0x80000000LL) >> 32);
}

static u32 Root(u64 x) {
    u64 root;
    u64 bit;

    root = 0;
    for (bit = 1ULL << 62; bit > x; bit >>= 2) {
    }
    for (; bit != 0; bit >>= 2) {
        if (x >= root + bit) {
            x -= root + bit;
            root = (root >> 1) + bit;
        } else {
            root >>= 1;
        }
    }
    return (u32) root;
}

fx32 dsSqrt(fx32 x) {
    if (x <= 0) {
        return 0;
    }
    return (fx32) ((Root((u64) x << 32) + 0x200) >> 10);
}

fx32 dsLerp(fx32 a, fx32 b, fx32 t) {
    return a + dsMulDown(b - a, t);
}

/* from a to b, fast at first: t goes through a quarter of the sine */
fx32 dsEaseOut(fx32 a, fx32 b, fx32 t) {
    return dsLerp(a, b, gDsTables->sines[(u16) (t << 2) >> 4][0]);
}

/* a part of the way from a to b each time; b itself once the step is nothing or too far */
fx32 dsApproach(fx32 a, fx32 b, fx32 part) {
    fx32 way;
    fx32 step;

    way = b - a;
    step = dsMulDown(way, part);
    a += step;
    if (step == 0 || ((b - a) ^ way) < 0) {
        a = b;
    }
    return a;
}

/* a fixed step from a toward b, and not past it */
fx32 dsStep(fx32 a, fx32 b, fx32 step) {
    fx32 way;

    way = b - a;
    if (way > 0) {
        a += step;
    } else if (way < 0) {
        a -= step;
    }
    if (((b - a) ^ way) < 0) {
        a = b;
    }
    return a;
}

/* from angle a toward b by the short way */
fx32 dsAngleLerp(fx32 a, fx32 b, fx32 t) {
    s32 way;

    a &= DS_ANGLE_MASK;
    b &= DS_ANGLE_MASK;
    way = b - a;
    if (way > DS_ANGLE_HALF) {
        way -= DS_ANGLE_FULL;
    } else if (way < -DS_ANGLE_HALF) {
        way += DS_ANGLE_FULL;
    }
    return a + (way * t >> 12);
}

/* from one angle to another the short way */
s32 dsAngleWay(s32 from, s32 to) {
    s32 up;
    s32 down;

    if (to >= from) {
        up = to - from;
        down = -(from + (DS_ANGLE_FULL - to));
    } else {
        up = to + (DS_ANGLE_FULL - from);
        down = to - from;
    }
    return dsAbs(up) < dsAbs(down) ? up : down;
}

/* between two entries of the table. Bits 6 and 7 of the angle go into the way between them, but not into the choice */
static fx32 Between(fx32 angle, s32 which) {
    s32 n;
    fx32 a;
    fx32 b;

    n = angle >> 8 & 0xFFF;
    a = gDsTables->sines[n][which];
    b = gDsTables->sines[(n + 1) & 0xFFF][which];
    return a + ((b - a) * (angle & 0xFF) >> 8);
}

fx32 dsSin(fx32 angle) {
    return Between(angle, 0);
}

fx32 dsCos(fx32 angle) {
    return Between(angle, 1);
}

fx32 dsSinCos(fx32 angle, fx32 *sine) {
    *sine = Between(angle, 0);
    return Between(angle, 1);
}

/* the library's angle of a direction, in 4096 to one: by the eighth of the turn it lies in, then by a table */
s16 dsArc(fx32 y, fx32 x) {
    fx32 less;
    fx32 more;
    s32 from;
    s32 back;

    if (y == 0) {
        return x < 0 ? ARC_HALF : 0;
    }
    from = 0;
    if (y > 0) {
        if (x >= 0) {
            back = x < y;
            from = back ? ARC_QUARTER : 0;
        } else {
            x = -x;
            back = x > y;
            from = back ? ARC_HALF : ARC_QUARTER;
        }
    } else {
        y = -y;
        if (x <= 0) {
            x = -x;
            back = x < y;
            from = back ? -ARC_QUARTER : -ARC_HALF;
        } else {
            back = x >= y;
            from = back ? 0 : -ARC_QUARTER;
        }
    }
    less = x < y ? x : y;
    more = x < y ? y : x;
    less = gDsTables->angles[dsDiv(less, more) >> 5];
    return (s16) (from + (back ? -less : less));
}

fx32 dsAtan2(fx32 y, fx32 x) {
    return (fx32) ((dsArc(y, x) * 0x28BE60C000LL + 0x80000000LL) >> 32);
}

/* ---- directions ---- */

void dsVecZero(DsVec *v) {
    dsVecSet(v, 0, 0, 0);
}

s32 dsVecIsZero(const DsVec *v) {
    return v->x == 0 && v->y == 0 && v->z == 0;
}

s32 dsVecEqual(const DsVec *a, const DsVec *b) {
    return a->x == b->x && a->y == b->y && a->z == b->z;
}

void dsVecAdd(const DsVec *a, const DsVec *b, DsVec *out) {
    dsVecSet(out, a->x + b->x, a->y + b->y, a->z + b->z);
}

void dsVecSub(const DsVec *a, const DsVec *b, DsVec *out) {
    dsVecSet(out, a->x - b->x, a->y - b->y, a->z - b->z);
}

void dsVecScale(fx32 s, const DsVec *v, DsVec *out) {
    dsVecSet(out, dsMulDown(s, v->x), dsMulDown(s, v->y), dsMulDown(s, v->z));
}

void dsVecShiftRight(const DsVec *v, DsVec *out, s32 shift) {
    dsVecSet(out, v->x >> shift, v->y >> shift, v->z >> shift);
}

fx32 dsVecDot(const DsVec *a, const DsVec *b) {
    return (fx32) (((s64) a->x * b->x + (s64) a->y * b->y + (s64) a->z * b->z + 0x800) >> 12);
}

fx32 dsVecDot16(const DsVec *a, const DsVec16 *b) {
    return (fx32) (((s64) a->x * b->x + (s64) a->y * b->y + (s64) a->z * b->z + 0x800) >> 12);
}

void dsVecCross(const DsVec *a, const DsVec *b, DsVec *out) {
    dsVecSet(out, (fx32) (((s64) a->y * b->z - (s64) a->z * b->y + 0x800) >> 12),
             (fx32) (((s64) a->z * b->x - (s64) a->x * b->z + 0x800) >> 12),
             (fx32) (((s64) a->x * b->y - (s64) a->y * b->x + 0x800) >> 12));
}

void dsVecMulAdd(fx32 s, const DsVec *v, const DsVec *add, DsVec *out) {
    dsVecSet(out, add->x + dsMulDown(s, v->x), add->y + dsMulDown(s, v->y), add->z + dsMulDown(s, v->z));
}

/* s has 32 bits behind the point */
void dsVecMulAddPart(s64 s, const DsVec *v, const DsVec *add, DsVec *out) {
    dsVecSet(out, add->x + dsMulPart(v->x, s), add->y + dsMulPart(v->y, s), add->z + dsMulPart(v->z, s));
}

static s64 Squares(const DsVec *v) {
    return (s64) v->x * v->x + (s64) v->y * v->y + (s64) v->z * v->z;
}

fx32 dsVecLength(const DsVec *v) {
    return (fx32) ((s32) (Root((u64) Squares(v) << 2) + 1) >> 1);
}

fx32 dsVecDistance(const DsVec *a, const DsVec *b) {
    DsVec way;

    dsVecSub(a, b, &way);
    return dsVecLength(&way);
}

fx32 dsVecDistanceSquared(const DsVec *a, const DsVec *b) {
    DsVec way;

    dsVecSub(b, a, &way);
    return (fx32) (Squares(&way) >> 12);
}

fx32 dsVecLengthSquared(const DsVec *v) {
    return dsMul(v->x, v->x) + dsMul(v->y, v->y) + dsMul(v->z, v->z);
}

/* brings v to the length of one; the length it had, twice */
static s32 Unit(const DsVec *v, DsVec *out) {
    s64 square;
    s32 root;

    square = Squares(v);
    root = (s32) Root((u64) square << 2);
    if (square != 0) {
        square = 0x0100000000000000LL / square;
    }
    square *= root;
    dsVecSet(out, (fx32) ((square * v->x + (1LL << 44)) >> 45), (fx32) ((square * v->y + (1LL << 44)) >> 45),
             (fx32) ((square * v->z + (1LL << 44)) >> 45));
    return root;
}

fx32 dsVecToUnit(const DsVec *v, DsVec *out) {
    return Unit(v, out) >> 1;
}

void dsVecNormalize(const DsVec *v, DsVec *out) {
    Unit(v, out);
}

/* v thrown back by a wall with this normal, and scaled */
void dsVecReflect(const DsVec *normal, DsVec *v, fx32 scale) {
    DsVec into;

    dsVecScale(dsVecDot(normal, v) * 2, normal, &into);
    dsVecSub(v, &into, v);
    dsVecScale(scale, v, v);
}

/* turned about x; out may be v */
void dsVecTurnX(const DsVec *v, DsVec *out, fx32 sine, fx32 cosine) {
    dsVecSet(out, v->x, (fx32) (((s64) v->y * cosine + (s64) v->z * -sine) >> 12),
             (fx32) (((s64) v->y * sine + (s64) v->z * cosine) >> 12));
}

void dsVecTurnY(const DsVec *v, DsVec *out, fx32 sine, fx32 cosine) {
    dsVecSet(out, (fx32) (((s64) v->x * cosine + (s64) v->z * sine) >> 12), v->y,
             (fx32) (((s64) v->x * -sine + (s64) v->z * cosine) >> 12));
}

/* 0, 1 or 2: along which axis v is longest */
s32 dsVecLongestAxis(const DsVec *v) {
    s32 x;
    s32 y;
    s32 axis;

    x = dsAbs(v->x);
    y = dsAbs(v->y);
    axis = (u32) (x - y) >> 31;
    return (axis ? y : x) < dsAbs(v->z) ? 2 : axis;
}

/* a velocity to the step of one frame: -1 and -2 become 0, so that a small speed can end */
static fx32 FromFine(fx32 x) {
    return x < 0 && x > -3 ? 0 : x >> 4;
}

void dsVecFromFine(const DsVec *v, DsVec *out) {
    dsVecSet(out, FromFine(v->x), FromFine(v->y), FromFine(v->z));
}

/* ---- turning ---- */

void dsMtxApply(const DsVec *v, const DsMtx *m, DsVec *out) {
    dsVecSet(out, (fx32) (((s64) v->x * m->m[0][0] + (s64) v->y * m->m[1][0] + (s64) v->z * m->m[2][0]) >> 12),
             (fx32) (((s64) v->x * m->m[0][1] + (s64) v->y * m->m[1][1] + (s64) v->z * m->m[2][1]) >> 12),
             (fx32) (((s64) v->x * m->m[0][2] + (s64) v->y * m->m[1][2] + (s64) v->z * m->m[2][2]) >> 12));
}

void dsMtxTurnAxis(DsMtx *m, const DsVec *axis, fx32 sine, fx32 cosine) {
    s64 rest;
    fx32 xy;
    fx32 yz;
    fx32 zx;
    fx32 xs;
    fx32 ys;
    fx32 zs;

    rest = FX_ONE - cosine;
    xy = (fx32) (((axis->x * rest) * axis->y) >> 24);
    yz = (fx32) (((axis->y * rest) * axis->z) >> 24);
    zx = (fx32) (((axis->z * rest) * axis->x) >> 24);
    xs = dsMulDown(axis->x, sine);
    ys = dsMulDown(axis->y, sine);
    zs = dsMulDown(axis->z, sine);
    m->m[0][0] = (fx32) (((axis->x * rest) * axis->x) >> 24) + cosine;
    m->m[1][1] = (fx32) (((axis->y * rest) * axis->y) >> 24) + cosine;
    m->m[2][2] = (fx32) (((axis->z * rest) * axis->z) >> 24) + cosine;
    m->m[0][1] = xy + zs;
    m->m[1][0] = xy - zs;
    m->m[0][2] = zx - ys;
    m->m[2][0] = zx + ys;
    m->m[1][2] = yz + xs;
    m->m[2][1] = yz - xs;
}

void dsMtxTurnY(DsMtx *m, fx32 sine, fx32 cosine) {
    m->m[0][0] = cosine;
    m->m[0][1] = 0;
    m->m[0][2] = -sine;
    m->m[1][0] = 0;
    m->m[1][1] = FX_ONE;
    m->m[1][2] = 0;
    m->m[2][0] = sine;
    m->m[2][1] = 0;
    m->m[2][2] = cosine;
}

static fx32 SumDown(s64 a, s64 b) {
    return (fx32) ((a + b) >> 12);
}

/* turned about z, then x, then y */
void dsMtxFromAngles(DsMtx *m, const DsVec *angle) {
    fx32 sx;
    fx32 sy;
    fx32 sz;
    fx32 cx;
    fx32 cy;
    fx32 cz;
    fx32 a;
    fx32 b;

    cz = dsSinCos(angle->z, &sz);
    cy = dsSinCos(angle->y, &sy);
    cx = dsSinCos(angle->x, &sx);
    a = dsMulDown(sx, sz);
    b = dsMulDown(sx, cz);
    m->m[0][0] = SumDown((s64) cy * cz, (s64) sy * a);
    m->m[0][1] = dsMulDown(cx, sz);
    m->m[0][2] = SumDown(-(s64) sy * cz, (s64) a * cy);
    m->m[1][0] = SumDown((s64) b * sy, -(s64) cy * sz);
    m->m[1][1] = dsMulDown(cx, cz);
    m->m[1][2] = SumDown((s64) sy * sz, (s64) b * cy);
    m->m[2][0] = dsMulDown(cx, sy);
    m->m[2][1] = -sx;
    m->m[2][2] = dsMulDown(cx, cy);
}

/* a place moved by s along the matrix's second axis */
void dsMtxMoveUp(fx32 s, const DsMtx *m, const DsVec *from, DsVec *out) {
    dsVecSet(out, from->x + dsMul(s, m->m[1][0]), from->y + dsMul(s, m->m[1][1]), from->z + dsMul(s, m->m[1][2]));
}

/* ---- chance ---- */

u32 dsRandomBelow(DsRandom *random, u32 max) {
    random->x = random->mul * random->x + random->add;
    if (max == 0) {
        return random->x >> 32;
    }
    return (u32) ((u64) (u32) (random->x >> 32) * max >> 32);
}

s32 dsRandomBetween(DsRandom *random, s32 low, s32 high) {
    return low + (s32) dsRandomBelow(random, high - low + 1);
}

/* ---- the drive's own ---- */

/* what is taken off a speed above the top one: once the engine's power, or as much as twice that near the top, but
 * never below it; more than range above it only the engine's power. All by the share of the grip */
fx32 dsSpeedDrag(fx32 speed, fx32 top, fx32 range, fx32 power, fx32 grip) {
    fx32 over;
    fx32 drag;

    if (speed > top + range) {
        return -dsMul(power, grip);
    }
    over = speed - top;
    drag = power + dsMul(dsCos(dsMul(dsDiv(over, range), ANGLE_QUARTER)), power);
    if (speed - drag < top) {
        drag = over;
    }
    return -dsMul(drag, grip);
}
