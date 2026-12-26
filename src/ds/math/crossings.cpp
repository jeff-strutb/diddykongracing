/* crossings.cpp: where ways, balls, lines and areas meet. Times are 32.32, 1 the end of the way; -1 is never. */
#include "ds.h"
#include "nitro.h"

extern "C" {

#define ONE64 (1LL << 32)
#define NEVER (-ONE64)
#define ABS(x) ((x) < 0 ? -(x) : (x))

typedef struct { fx32 x, y; } Vec2;

extern fx32 vecDistanceSquared(const Vec *a, const Vec *b);                  /* the distance squared */
extern fx32 vec2Cross(const Vec2 *a, const Vec2 *b);                /* a.x * b.y - a.y * b.x */
extern s32 fxClamp(s32 x, s32 low, s32 high);
extern s32 fxSolveQuadratic(fx32 a, fx32 b, fx32 c, fx64c *low, fx64c *high);

void segmentGetNearest(const Vec *start, const Vec *way, const Vec *point, Vec *out);

/* @implements main:02010118 ds pointMeetsBall
   when a point on its way comes into a ball: at once if it is in, never if it goes away */
fx64c pointMeetsBall(const Vec *from, const Vec *way, const Vec *centre, fx32 radius) {
    Vec apart;
    fx64c time;
    VEC_Subtract(from, centre, &apart);
    fx32 b = VEC_DotProduct(&apart, way);
    time = NEVER;
    if (b < 0) {
        fx32 c = VEC_DotProduct(&apart, &apart) - FX_MUL(radius, radius);
        if (c <= 0)
            return 0;
        fx32 a = VEC_DotProduct(way, way);
        if (a > 0) {
            if (fxSolveQuadratic(a, b, c, &time, NULL) == 0 || time < 0 || time > ONE64)
                time = NEVER;
        }
    }
    return time;
}

static inline s32 absolute(s32 x) {
    s32 sign = x >> 31;
    return (x ^ sign) - sign;
}

/* @implements main:020101C0 ds ballMeetsPlane
   when a ball on its way touches a plane, from either side */
fx64c ballMeetsPlane(const Vec *from, const Vec *way, fx32 radius, const Vec *point, const Vec *normal) {
    Vec apart;
    Vec to;
    VEC_Subtract(from, point, &apart);
    fx32 before = VEC_DotProduct(&apart, normal);
    VEC_Add(from, way, &to);
    VEC_Subtract(&to, point, &apart);
    fx32 after = VEC_DotProduct(&apart, normal);
    fx64c time = NEVER;
    if (before <= 0 && after <= 0) {
        before = -before;
        after = -after;
    }
    if (before > after)
        return FX_DivFx64c(before - radius, before - after);
    if (before == after && absolute(before) <= radius)
        time = 0;
    return time;
}

/* @implements main:02010234 ds segmentGetNearest
   the point of a line, from its start on along its way, that is nearest to another */
void segmentGetNearest(const Vec *start, const Vec *way, const Vec *point, Vec *out) {
    fx32 part;
    fx32 length = VEC_DotProduct(way, way);
    if (length) {
        Vec apart;
        FX_DivAsync(FX_ONE, length);
        VEC_Subtract(point, start, &apart);
        fx32 along = VEC_DotProduct(&apart, way);
        part = fxClamp(FX_Mul32x64c(along, FX_GetDivResultFx64c()), 0, FX_ONE);
    } else {
        part = 0;
    }
    VEC_MultAdd(part, way, start, out);
}

/* @implements main:02010294 ds triangleGetNearest
   the nearest point on the three sides, and how far it is, squared */
fx32 triangleGetNearest(const Vec *corners, const Vec *point, Vec *out) {
    Vec nearest[3];
    Vec way;
    fx32 least = FX32_MAX;
    s32 best;
    const Vec *before = &corners[2];
    for (s32 i = 0; i < 3; i++) {
        VEC_Subtract(before, corners, &way);
        segmentGetNearest(corners, &way, point, &nearest[i]);
        fx32 distance = vecDistanceSquared(&nearest[i], point);
        if (distance < least) {
            least = distance;
            best = i;
        }
        before = corners++;
    }
    if (out) {
        out->x = nearest[best].x;
        out->y = nearest[best].y;
        out->z = nearest[best].z;
    }
    return least;
}

/* @implements main:02010310 ds flatLinesCross
   the lines a b and c d in the plane, and where they cross */
BOOL flatLinesCross(const Vec2 *a, const Vec2 *b, const Vec2 *c, const Vec2 *d, Vec2 *out) {
    Vec2 ab, cd, ca;
    ab.x = b->x - a->x;
    ab.y = b->y - a->y;
    cd.x = d->x - c->x;
    cd.y = d->y - c->y;
    fx32 cross = vec2Cross(&ab, &cd);
    if (absolute(cross) < 4)
        return FALSE;
    FX_DivAsync(FX_ONE, cross);
    ca.x = a->x - c->x;
    ca.y = a->y - c->y;
    fx32 alongAb = vec2Cross(&cd, &ca);
    fx32 alongCd = vec2Cross(&ab, &ca);
    fx64c inverse = FX_GetDivResultFx64c();
    alongAb = FX_Mul32x64c(alongAb, inverse);
    if (alongAb < 0 || alongAb > FX_ONE)
        return FALSE;
    alongCd = FX_Mul32x64c(alongCd, inverse);
    if (alongCd < 0 || alongCd > FX_ONE)
        return FALSE;
    if (out) {
        out->x = a->x + FX_MulFunc(alongAb, ab.x);
        out->y = a->y + FX_MulFunc(alongAb, ab.y);
    }
    return TRUE;
}

/* @implements main:020105EC ds isNearMiddle
   x, y lies less than width beside and less than height above or below the middle */
BOOL isNearMiddle(s32 x, s32 y, s32 middleX, s32 middleY, s32 width, s32 height) {
    return x > middleX - width && x < middleX + width && y > middleY - height && y < middleY + height;
}

/* @implements main:02010618 ds spansMeet
   the area from left, top to right, bottom begins or ends within another */
BOOL spansMeet(s32 left, s32 top, s32 right, s32 bottom, s32 otherLeft, s32 otherTop, s32 otherRight, s32 otherBottom) {
    if (((otherLeft <= left && left < otherRight) || (otherLeft < right && right <= otherRight))
        && ((otherTop <= top && top < otherBottom) || (otherTop < bottom && bottom <= otherBottom)))
        return TRUE;
    return FALSE;
}

}
