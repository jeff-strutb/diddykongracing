/* placed.cpp: who plays on this machine, and the place, size and turn that every object of a level has. */
#include "ds.h"

extern "C" {
#include "nitro.h"

typedef struct Players Players;
typedef struct {
    void *before[4];
    BOOL (*isRunning)(Players *self);           /* +10 */
    void *between[3];                           /* +14 */
    s32 (*getLocal)(Players *self);             /* +20 */
} PlayersVtable;
struct Players { const PlayersVtable *vt; };

typedef struct { u8 pad00[0x20]; Vec pos, scale, rot; } Placed;

extern Players *gNetSession;                    /* who plays, when there is more than one */

extern void vecGetAngles(Vec *way, fx32 *length, s32 a, s32 b);
extern void mtx43FromParts(Mtx43 *m, Vec *scale, Vec *rot, Vec *pos, s32 order);

/* @implements itcm:01FFB060 ds playersAreMany
   FALSE without a list of players: one player alone */
BOOL playersAreMany(void) {
    if (gNetSession)
        return gNetSession->vt->isRunning(gNetSession);
    return FALSE;
}

/* @implements itcm:01FFB07C ds playersGetLocal
   the number of the racer that is steered here */
s32 playersGetLocal(void) {
    if (playersAreMany())
        return gNetSession->vt->getLocal(gNetSession);
    return 0;
}

/* @implements itcm:01FFB09C ds playersGetLocalSlot
   the same where more than one is known to play */
s32 playersGetLocalSlot(void) {
    return gNetSession->vt->getLocal(gNetSession);
}

/* @implements itcm:01FFB0B0 ds placedSetPos */
void placedSetPos(Placed *self, fx32 x, fx32 y, fx32 z) {
    self->pos.x = x;
    self->pos.y = y;
    self->pos.z = z;
}

/* @implements itcm:01FFB0B8 ds placedGetPos */
void placedGetPos(Placed *self, fx32 *x, fx32 *y, fx32 *z) {
    *x = self->pos.x;
    *y = self->pos.y;
    *z = self->pos.z;
}

/* @implements itcm:01FFB0CC ds placedGetRot */
void placedGetRot(Placed *self, fx32 *x, fx32 *y, fx32 *z) {
    *x = self->rot.x;
    *y = self->rot.y;
    *z = self->rot.z;
}

/* @implements itcm:01FFB0E0 ds placedGetDistance */
fx32 placedGetDistance(Placed *self, Vec *to) {
    Vec way;
    fx32 length;
    VEC_Subtract(&self->pos, to, &way);
    vecGetAngles(&way, &length, 0, 0);
    return length;
}

/* @implements itcm:01FFB100 ds placedSetScale */
void placedSetScale(Placed *self, fx32 x, fx32 y, fx32 z) {
    self->scale.x = x;
    self->scale.y = y;
    self->scale.z = z;
}

/* @implements itcm:01FFB108 ds placedSetRot */
void placedSetRot(Placed *self, fx32 x, fx32 y, fx32 z) {
    self->rot.x = x;
    self->rot.y = y;
    self->rot.z = z;
}

/* @implements itcm:01FFB110 ds placedGetMtx */
void placedGetMtx(Placed *self, Mtx43 *m) {
    mtx43FromParts(m, &self->scale, &self->rot, &self->pos, 3);
}

}
