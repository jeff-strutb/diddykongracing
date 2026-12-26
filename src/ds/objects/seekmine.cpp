/* seekmine.cpp: the thing a racer drops that explodes when somebody touches it. It falls to the ground, and floats from
   there towards a racer who comes near, and back to its place when he is gone. */
#include "ds.h"
#include "pickup.h"

typedef struct SeekMine SeekMine;
struct SeekMine : Pickup {
    Vec home;                                   /* 104 */
    u32 age;                                    /* 110: frames */
    _Bool isArmed;                              /* 114 */
};

extern "C" {

extern const ObjectStep gSeekMineStepWait[1];
extern const ObjectStep gSeekMineStepFall[1];
extern void *gTrack;                        /* the water */

BOOL areaTreeIsClear(void *water, const Vec *from, const Vec *to);
void trapFall(SeekMine *self);
BOOL trapIsLost(SeekMine *self);
void trapPutDown(SeekMine *self, s32 x);
BOOL aimAtObjectNear(PickupRacer *racer);
PickupRacer *aimFindRacer(void *self, BOOL (*isWanted)(PickupRacer *racer), fx32 *reach);

void seekMineVanish(SeekMine *self);

/* @implements main:02033C04 ds seekMineStart */
void seekMineStart(SeekMine *self) {
    s32 volume;
    self->age = 0;
    self->isArmed = FALSE;
    pickupStart(self);
    objectSetState(self, gSeekMineStepFall[0]);
    volume = soundGetVolumeFrom(FX_ONE, &self->pos, gCameras->listener);
    if (volume)
        soundPlaySimple(0x34, volume, 3, 0);
    trapsAdd(self);
}

/* @implements main:02033C54 ds seekMineUpdate */
void seekMineUpdate(SeekMine *self) {
    self->part.collider.from = self->pos;
    if (self->age++ < 5)
        self->isArmed = TRUE;
    (self->*self->step)();
    solidObjectSetBox(self, &self->pos, self->width, 0x3000, self->width);
    self->part.collider.to = self->pos;
    if (gRacers[playersGetLocal()]->seesNear && !(self->inView & 3))
        self->vanish();
}

/* @implements main:02033CFC ds seekMineStepFall */
void seekMineStepFall(SeekMine *self) {
    trapFall(self);
    if (!self->hasLanded || self->floats) {
        objectSetState(self, gSeekMineStepWait[0]);
        self->home = self->pos;
    }
    if (trapIsLost(self))
        self->vanish();
}

/* @implements main:02033D4C ds seekMineStepWait */
void seekMineStepWait(SeekMine *self) {
    if (self->isArmed) {
        fx32 reach = 0x9000;
        PickupRacer *racer = aimFindRacer(self, aimAtObjectNear, &reach);
        if (racer != NULL) {
            Vec from = self->pos;
            from.y += 0x333;
            Vec to = racer->pos;
            to.y += 0x333;
            if (!areaTreeIsClear(gTrack, &from, &to))
                racer = NULL;
        }
        if (racer != NULL) {
            Vec way;
            VEC_Subtract(&racer->pos, &self->pos, &way);
            VEC_Normalize(&way, &way);
            VEC_MultAdd(0x7B, &way, &self->pos, &self->pos);
            trapPutDown(self, 0);
        } else {
            fx32 away = vecDistanceSquared(&self->pos, &self->home);
            if (away > 0) {
                if (away < 0x4CD) {
                    self->pos = self->home;
                } else {
                    Vec way;
                    VEC_Subtract(&self->home, &self->pos, &way);
                    VEC_Normalize(&way, &way);
                    VEC_MultAdd(0xF6, &way, &self->pos, &self->pos);
                    trapPutDown(self, 0);
                }
            }
        }
    }
}

/* @implements main:02033E58 ds seekMineTake */
void seekMineTake(SeekMine *self, u32 player) {
    pickupHitRacer(self, player, 2);
    seekMineVanish(self);
}

/* @implements main:02033EA4 ds seekMineVanish
   leaves an explosion */
void seekMineVanish(SeekMine *self) {
    objectListMakeOwn(gObjects, 0x11A, 4, self->pos.x, self->pos.y, self->pos.z);
    self->part.collider.flags |= COLLIDER_OFF;
    mapRemove(self);
    objectKill(self);
    trapsRemove(self);
}

/* @implements main:02033EF0 ds seekMineDraw */
void seekMineDraw(SeekMine *self, Camera *cam) {
    if (self->part.isThere) {
        spriteObjectDraw(self, cam);
        if (self->part.hasShadow) {
            GroundHits8 hits;
            GXDLInfo l;
            MaterialState state;
            textureGetState(self->part.material, &state);
            hits.max = 8;
            drawListBegin(&l);
            shadowDraw(gGround->ground, &hits, 0, &self->pos, 0x99A, &state, &l, 0, 0);
            drawListEnd(&l);
        }
    }
}

/* @implements main:02033F60 ds seekMineDestroy */
void *seekMineDestroy(SeekMine *self) {
    pickupPartDestroy(&self->part);
    spriteObjectDestroy2(self);
    return self;
}

/* @implements main:02033F74 ds seekMineDelete */
void *seekMineDelete(SeekMine *self) {
    pickupPartDestroy(&self->part);
    spriteObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:02033F90 ds seekMineDrawThunk
   called with the second table's part of the object */
asm void seekMineDrawThunk(void) {
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =seekMineDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:02033FAC ds seekMinePartDrawThunk
   this and the next with the third table's part */
asm void seekMinePartDrawThunk(void) {
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =seekMineDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:02033FC8 ds seekMinePartUpdateThunk */
asm void seekMinePartUpdateThunk(void) {
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =seekMineUpdate
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:02033FE4 ds seekMinePartStartThunk */
asm void seekMinePartStartThunk(void) {
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =seekMineStart
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:02034000 ds seekMinePartTakeThunk */
asm void seekMinePartTakeThunk(void) {
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =seekMineTake
    push {r2}
    mov r2, r12
    pop {pc}
}

}
