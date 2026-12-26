/* groundmark.cpp: the mark something leaves on the ground while it moves: a band that is made of as few pieces as its
   bends allow. While it goes straight on, the last piece is only drawn out. */
#include "ds.h"

extern "C" {

#include "nitro.h"
#include "marktrail.h"

typedef struct {
    MarkTrail trail;
    Vec last;                                   /* 1A0: the last point that was laid */
    Vec way;                                    /* 1AC: from there to the newest place, of length one */
    Vec lastWay;                                /* 1B8: the same for the piece before */
} GroundMark;                                   /* 1C4 */

extern u32 gFrame;                          /* the frame counter */

fx32 vecLengthSquared(const Vec *v);               /* the length */
void vecShiftRight(const Vec *v, Vec *out, s32 shift);
void vecToFx16(const Vec *v, s16 *out);
void vecScale(fx32 by, const Vec *v, Vec *out);
void markTrailClear(MarkTrail *self);
void markTrailSetFade(MarkTrail *self, s16 after, s16 time);
void markTrailSetColour(MarkTrail *self, u16 colour);
void markTrailCut(MarkTrail *self);
MarkPoint *markTrailAdd(MarkTrail *self);
MarkPoint *markTrailGetLast(MarkTrail *self);

void groundMarkSetEdges(GroundMark *self, MarkPoint *point, const Vec *at, const Vec *way, const Vec *up);

/* @implements main:02033120 ds groundMarkInit */
void *groundMarkInit(GroundMark *self) {
    markTrailClear(&self->trail);
    markTrailCut(&self->trail);
    markTrailSetColour(&self->trail, 20);
    markTrailSetFade(&self->trail, 30, 25);
    return self;
}

/* @implements main:02033144 ds groundMarkAdd
   a new piece begins at a bend, and when the place has moved hardly or too far */
void groundMarkAdd(GroundMark *self, const Vec *pos, const Vec *up) {
    Vec at, way;
    fx32 oldX, oldY, oldZ;
    fx32 length;
    if (self->trail.length == -1) {
        self->last.x = pos->x;
        self->last.y = pos->y;
        self->last.z = pos->z;
        self->trail.length = 0;
        return;
    }
    VEC_Subtract(pos, &self->last, &way);
    length = vecLengthSquared(&way);
    if (length == 0)
        return;
    oldX = self->way.x;
    oldY = self->way.y;
    oldZ = self->way.z;
    VEC_Normalize(&way, &self->way);
    at.x = pos->x;
    at.y = pos->y;
    at.z = pos->z;
    if (self->trail.length > 1 && length > 10 && length < 0x9000 &&
        VEC_DotProduct(&self->lastWay, &self->way) > 0xFF0) {
        groundMarkSetEdges(self, markTrailGetLast(&self->trail), &at, &self->way, up);
    } else {
        groundMarkSetEdges(self, markTrailAdd(&self->trail), &at, &self->way, up);
        self->lastWay.x = oldX;
        self->lastWay.y = oldY;
        self->lastWay.z = oldZ;
        self->last.x = pos->x;
        self->last.y = pos->y;
        self->last.z = pos->z;
    }
}

/* @implements main:02033244 ds groundMarkSetEdges
   left and right of the place, a little above the ground */
void groundMarkSetEdges(GroundMark *self, MarkPoint *point, const Vec *at, const Vec *way, const Vec *up) {
    Vec side, lift, left, right;
    point->time = gFrame;
    point->colour = self->trail.colour;
    VEC_CrossProduct(way, up, &side);
    vecScale(0x11F, &side, &side);
    VEC_Add(at, &side, &left);
    VEC_Subtract(at, &side, &right);
    vecScale(0x7B, up, &lift);
    VEC_Add(&left, &lift, &left);
    VEC_Add(&right, &lift, &right);
    vecShiftRight(&left, &left, 6);
    vecShiftRight(&right, &right, 6);
    vecToFx16(&left, point->left);
    vecToFx16(&right, point->right);
}

}
