/* marktrail.cpp: the band a wheel leaves on the ground: a ring of twenty points, drawn as one four-sided piece from each
   to the next. A piece pales over fadeTime frames, once it is older than fadeAfter, and is then let go of. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "marktrail.h"

extern s32 gFrame;                          /* the frame counter */

extern void listVtx16(GXDLInfo *info, s16 x, s16 y, s16 z);                 /* a vertex */
extern s32 polygonNextId(void);                 /* the next number of a polygon */
extern s32 fxWrap(s32 x, s32 low, s32 high);     /* round and round between */

static inline s32 markWrap(s32 i)
{
    while (i > MARK_POINTS - 1)
        i -= MARK_POINTS;
    return i;
}

/* @implements main:020270B0 ds markTrailClear */
void markTrailClear(MarkTrail *self)
{
    self->tail = 0;
    self->head = 0;
}

/* @implements main:020270B8 ds markTrailSetFade */
void markTrailSetFade(MarkTrail *self, s16 after, s16 time)
{
    self->fadeAfter = after;
    self->fadeTime = time;
    self->fadeRate = FX_Div(12, self->fadeTime);
}

/* @implements main:020270D0 ds markTrailSetColour */
void markTrailSetColour(MarkTrail *self, u16 colour)
{
    self->colour = colour;
}

/* @implements main:020270D4 ds markTrailCut
   the next point begins a new band */
void markTrailCut(MarkTrail *self)
{
    self->length = -1;
}

/* @implements main:020270DC ds markTrailAdd
   the next point of the ring, to be filled by the caller */
MarkPoint *markTrailAdd(MarkTrail *self)
{
    MarkPoint *point = &self->point[self->head];

    point->begins = 0;
    if (self->length == 0)
        point->begins = 1;
    self->length++;
    self->head = markWrap(self->head + 1);
    if (self->head == self->tail)
        self->tail = markWrap(self->tail + 1);
    return point;
}

/* @implements main:02027144 ds markTrailGetLast */
MarkPoint *markTrailGetLast(MarkTrail *self)
{
    return &self->point[fxWrap(self->head - 1, 0, MARK_POINTS - 1)];
}

/* @implements main:02027160 ds markTrailDraw */
void markTrailDraw(MarkTrail *self, GXDLInfo *info)
{
    long pieces = fxWrap(self->head - self->tail, 0, MARK_POINTS - 1) - 1;
    long i = self->tail;
    long n, now, number;

    if (pieces <= 0)
        return;
    now = gFrame;
    G3C_TexImageParam(info, 0, 0, 0, 0, 0, 0, 1, 0);
    G3C_PushMtx(info);
    G3C_Scale(info, 0x40000, 0x40000, 0x40000);
    number = polygonNextId();
    for (n = 0; n < pieces; n++) {
        MarkPoint *from = &self->point[i];
        MarkPoint *to;
        long age;

        i = markWrap(i + 1);
        to = &self->point[i];
        age = now - to->time - self->fadeAfter;
        if (age >= self->fadeTime) {
            self->tail = i;
        } else if (!to->begins) {
            long alpha;

            if (age <= 0)
                age = 0;
            alpha = 12 - FX_MulFunc(age, self->fadeRate);
            if (alpha < 1)
                alpha = 1;
            G3C_PolygonAttr(info, 0, 0, 3, number, alpha, 0);
            G3C_Begin(info, 1);
            G3C_Color(info, from->colour);
            listVtx16(info, from->left[0], from->left[1], from->left[2]);
            listVtx16(info, from->right[0], from->right[1], from->right[2]);
            G3C_Color(info, to->colour);
            listVtx16(info, to->right[0], to->right[1], to->right[2]);
            listVtx16(info, to->left[0], to->left[1], to->left[2]);
            G3C_End(info);
        }
    }
    G3C_PopMtx(info, 1);
}

}
