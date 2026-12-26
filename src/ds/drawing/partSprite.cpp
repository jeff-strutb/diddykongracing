/* partSprite.cpp: flat pictures that stand for a round part of a model, a wheel for one: of the pictures of the part from
   all sides the right one is chosen and turned to the eye, so that it seems solid. First the whole, then each part. */
#include "ds.h"

extern "C" {
#include "nitro.h"

#define ANGLE_HALF 0x80000
#define ANGLE_QUARTER 0x40000
#define ANGLE_FULL 0x100000

/* the whole the parts belong to; from view on worked out by spriteBaseSet */
typedef struct {
    Vec rot, pos;                               /* 00, 0C */
    fx32 scale;                                 /* 18 */
    Vec view;                                   /* 1C: the eye, as seen from the whole */
    fx32 inverse;                               /* 28: one through the scale */
    Mtx43 toBase;                               /* 2C */
    Mtx43 mtx;                                  /* 5C */
} SpriteBase;                                   /* 8C */

typedef struct {
    fx32 turn;                                  /* 00 */
    fx32 size;                                  /* 04 */
    fx32 stretch;                               /* 08 */
    Vec pos;                                    /* 0C */
    s32 frame;                                  /* 18: of 15 in a quarter turn */
    Mtx43 mtx;                                  /* 1C */
} SpritePart;

typedef struct { Vec rot, pos; fx32 scale; } SpritePlace;

void vecFill(Vec *v, fx32 all);
fx32 fxAtan2(fx32 y, fx32 x);
void mtx43FromAnglesAt(Mtx43 *m, const Vec *angle, Vec *pos, s32 order);
void mtx43FromParts(Mtx43 *m, const Vec *scale, const Vec *angle, const Vec *pos, s32 order);
void vecScale(fx32 s, const Vec *v, Vec *out);

static inline void vecSet(Vec *v, fx32 x, fx32 y, fx32 z) {
    v->x = x;
    v->y = y;
    v->z = z;
}

/* @implements main:0203DB14 ds spriteBaseSet
   the order says how the three turns follow each other; back it is the other way round */
void spriteBaseSet(Vec *eye, SpriteBase *base, const Mtx43 *camera, u32 order) {
    Mtx44 room[2];                              /* never used */
    Mtx44 *first = room;
    Vec turnBack;
    Vec local;
    Vec scale;
    Vec moveBack;
    s32 back;

    if (first)
        FX_DivAsync(0x1000, base->scale);
    vecSet(&turnBack, -base->rot.x, -base->rot.y, -base->rot.z);
    vecFill(&scale, base->scale);
    mtx43FromParts(&base->mtx, &scale, &base->rot, &base->pos, order);
    MTX_Concat43(&base->mtx, camera, &base->mtx);
    switch (order) {
    case 0:
        back = 1;
        break;
    case 1:
        back = 0;
        break;
    case 2:
        back = 3;
        break;
    case 3:
        back = 2;
        break;
    default:
        back = 2;
        break;
    }
    vecSet(&moveBack, -base->pos.x, -base->pos.y, -base->pos.z);
    mtx43FromAnglesAt(&base->toBase, &turnBack, &moveBack, back);
    MTX_MultVec43(eye, &base->toBase, &local);
    base->inverse = FX_GetDivResult();
    vecScale(base->inverse, &local, &base->view);
}

#pragma thumb off

/* @draft main:0203DBCC ds spritePartSet
   how far the eye looks along the part's axle gives the picture, the way it lies to the eye the turn */
void spritePartSet(SpriteBase *base, SpritePart *part, s32 order) {
    SpritePlace room[4];                        /* never used */
    SpritePlace *first = room;
    SpritePlace place;
    Vec at;
    Vec way;
    Mtx43 m;
    Vec scale;
    fx32 sin, cos, lean, roll, angle, side, up, along;
    s32 mirrored;

    if (first)
        MTX_MultVec43(&part->pos, &base->toBase, &at);
    vecScale(base->inverse, &at, &at);
    VEC_Subtract(&base->view, &at, &way);
    sin = FX_SinIdx(part->turn >> 4);
    cos = FX_CosIdx(part->turn >> 4);
    side = FX_MUL(way.z, cos) - FX_MUL(way.x, sin);
    up = way.y;
    FX_SqrtAsync(FX_MUL(up, up) + FX_MUL(side, side));
    along = FX_MUL(way.x, cos) + FX_MUL(way.z, sin);
    angle = fxAtan2(along, FX_GetSqrtResult());
    lean = -FX_SinIdx(fxAtan2(along, side) >> 4);
    if (side < 0) {
        side = -side;
        lean = -lean;
        angle = -angle;
    }
    roll = fxAtan2(up, side);
    if (roll > ANGLE_HALF)
        roll -= ANGLE_FULL;
    roll = FX_MUL(roll, lean);
    mirrored = angle & ANGLE_QUARTER;
    angle &= ANGLE_QUARTER - 1;
    if (mirrored)
        angle = ANGLE_QUARTER - 1 - angle;
    angle = angle * 15 >> 18;
    FX_SqrtAsync(FX_MUL(way.x, way.x) + FX_MUL(way.z, way.z));
    place.rot.y = fxAtan2(way.x, way.z);
    place.rot.z = roll;
    place.scale = part->size;
    place.pos = at;
    place.rot.x = -fxAtan2(way.y, FX_GetSqrtResult());
    vecFill(&scale, place.scale);
    scale.y = FX_MUL(scale.y, part->stretch);
    if (!mirrored)
        scale.x = -scale.x;
    mtx43FromParts(&m, &scale, &place.rot, &place.pos, order);
    part->frame = angle;
    MTX_Concat43(&m, &base->mtx, &part->mtx);
}

#pragma thumb on

}
