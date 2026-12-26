/* ribbon.cpp: the pale band something draws behind it through the air, made of a mark's points. While it goes straight on
   the last point is moved along, so that the twenty points reach far. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "marktrail.h"

struct Ribbon {
    virtual void setPoint(MarkPoint *point, Vec *at, Vec *way, Vec *up, u8 wide);        /* +00 */
    MarkTrail marks;                            /* 004 */
    Vec last;                                   /* 1A4 */
    Vec way;                                    /* 1B0: to the newest point, length one */
    Vec lastWay;                                /* 1BC: at the last point that is kept */
    s32 light;                                  /* 1C8: 0 to 31, all three colours */
};

extern u8 vtRibbon[];
extern s32 gFrame;                          /* the frame counter */

extern void markTrailClear(MarkTrail *self);
extern void markTrailCut(MarkTrail *self);
extern void markTrailSetColour(MarkTrail *self, u16 colour);
extern void markTrailSetFade(MarkTrail *self, s16 after, s16 time);
extern MarkPoint *markTrailAdd(MarkTrail *self);
extern MarkPoint *markTrailGetLast(MarkTrail *self);
extern fx32 fxApproach(fx32 now, fx32 to, fx32 part);
extern void vecScale(fx32 by, const Vec *v, Vec *out);
extern fx32 vecLengthSquared(const Vec *v);        /* the length */
extern void vecShiftRight(const Vec *v, Vec *out, s32 shift);
extern void vecToFx16(const Vec *v, s16 *out);              /* in half the bits */

static inline void ribbonCopy(Vec *to, const Vec *from)
{
    to->x = from->x;
    to->y = from->y;
    to->z = from->z;
}

/* @implements main:0202B980 ds ribbonInit */
Ribbon *ribbonInit(Ribbon *self)
{
    markTrailClear(&self->marks);
    *(void **) self = vtRibbon;
    markTrailCut(&self->marks);
    self->light = 10;
    markTrailSetColour(&self->marks, self->light | self->light << 5 | self->light << 10);
    markTrailSetFade(&self->marks, 0, 3);
    return self;
}

/* @implements main:0202B9C4 ds ribbonInit2 */
Ribbon *ribbonInit2(Ribbon *self)
{
    markTrailClear(&self->marks);
    *(void **) self = vtRibbon;
    markTrailCut(&self->marks);
    self->light = 10;
    markTrailSetColour(&self->marks, self->light | self->light << 5 | self->light << 10);
    markTrailSetFade(&self->marks, 0, 3);
    return self;
}

/* @implements main:0202BA08 ds ribbonAdd
   lighter while it is wide */
void ribbonAdd(Ribbon *self, Vec *to, Vec *up, u8 wide)
{
    fx32 length;

    self->light = fxApproach(self->light, wide ? 30 : 10, 0x59A);
    markTrailSetColour(&self->marks, self->light | self->light << 5 | self->light << 10);
    if (self->marks.length == -1) {
        ribbonCopy(&self->last, to);
        self->marks.length = 0;
    } else {
        Vec at, move;

        VEC_Subtract(to, &self->last, &move);
        length = vecLengthSquared(&move);
        if (length != 0) {
            fx32 x = self->way.x;
            fx32 y = self->way.y;
            fx32 z = self->way.z;

            VEC_Normalize(&move, &self->way);
            ribbonCopy(&at, to);
            if (self->marks.length >= 0 && length > 0xA4 && length < 0x4000
                && VEC_DotProduct(&self->lastWay, &self->way) > 0xFF0) {
                self->setPoint(markTrailGetLast(&self->marks), &at, &self->way, up, wide);
            } else {
                self->setPoint(markTrailAdd(&self->marks), &at, &self->way, up, wide);
                self->lastWay.x = x;
                self->lastWay.y = y;
                self->lastWay.z = z;
                ribbonCopy(&self->last, to);
            }
        }
    }
}

/* @implements main:0202BB4C ds ribbonSetPoint
   the two edges, aside of the way */
void ribbonSetPoint(Ribbon *self, MarkPoint *point, Vec *at, Vec *way, Vec *up, u8 wide)
{
    Vec side, left, right;
    fx32 width;

    point->time = gFrame;
    point->colour = self->marks.colour;
    if (wide)
        width = FX_MulFunc(0x52, 0x2000);
    else
        width = 0x52;
    VEC_CrossProduct(way, up, &side);
    vecScale(width, &side, &side);
    VEC_Add(at, &side, &left);
    VEC_Subtract(at, &side, &right);
    vecShiftRight(&left, &left, 6);
    vecShiftRight(&right, &right, 6);
    vecToFx16(&left, point->left);
    vecToFx16(&right, point->right);
}

}
