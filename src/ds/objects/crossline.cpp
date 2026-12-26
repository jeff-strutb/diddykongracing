/* crossline.cpp: the line across the way that starts and ends the races of the open world. It is not drawn; the race asks it
   whether an object has gone over it. */
#include "ds.h"
#include "nitro.h"
#include "hubobjects.h"
#include "hubrace.h"

extern "C" {
s64 ballMeetsPlane(Vec *pos, Vec *velocity, fx32 radius, Vec *point, Vec *normal);

/* @implements ov1:020EB8A4 ds crossLineInit */
void crossLineInit(CrossLine *self)
{
    s32 angle = self->place->turned.angle - 0x40000;
    self->normal.y = 0;
    self->normal.x = fxSin(angle);
    self->normal.z = fxCos(angle);
}

/* @implements ov1:020EB8C8 ds crossLineUpdate */
void crossLineUpdate(CrossLine *self)
{
}

/* @implements ov1:020EB8CC ds crossLineIsCrossed
   within this frame, by a ball that moves by velocity; one that stays in front of the line cannot have crossed it */
BOOL crossLineIsCrossed(CrossLine *self, Vec *pos, Vec *velocity, fx32 radius)
{
    if (pos->z < self->pos.z && pos->z + velocity->z < self->pos.z)
        return FALSE;
    s64 when = ballMeetsPlane(pos, velocity, radius, &self->pos, &self->normal);
    if (when >= 0 && when <= 0x100000000LL)
        return TRUE;
    return FALSE;
}

/* @implements ov1:020EB924 ds crossLineDestroy */
CrossLine *crossLineDestroy(CrossLine *self)
{
    objectDestroy2(self);
    return self;
}

/* @implements ov1:020EB930 ds crossLineDelete */
CrossLine *crossLineDelete(CrossLine *self)
{
    objectDestroy2(self);
    objectFree(self);
    return self;
}
}
