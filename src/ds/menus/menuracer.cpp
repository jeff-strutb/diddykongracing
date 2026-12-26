/* menuracer.cpp: the racer that drives onto the screen of a menu along a path, stops there and drives away again; and
   the ends of three classes of things that stand beside it. */
#include "ds.h"
#include "nitro.h"
#include "menupage.h"

extern "C" {

typedef struct { u8 f0[0x14]; } PathPoint;
typedef struct { PathPoint *points; s32 count; } MenuPath;

typedef struct {
    u8 pad0[0x10];
    fx32 *lengths;                  /* 10: the way to each point */
    s32 count;                      /* 14 */
    u8 pad18[0x1C];
} MenuSpline;

/* The vehicle with its driver, an object of kind 0x13F to 0x141. */
struct MenuVehicle : Object {
    virtual void f20();                     /* +20 */
    virtual void f24();                     /* +24 */
    virtual void f28();                     /* +28 */
    virtual void f2C();                     /* +2C */
    virtual void f30();                     /* +30 */
    virtual void f34();                     /* +34 */
    virtual void f38();                     /* +38 */
    virtual void f3C_();                    /* +3C */
    virtual void f40();                     /* +40 */
    virtual void f44();                     /* +44 */
    virtual void f48();                     /* +48 */
    virtual void f4C();                     /* +4C */
    virtual void setCharacter(s32 character); /* +50 */
    virtual void setParts(void *parts);     /* +54 */
    u8 pad48[0x10C];
    Mtx43 mtx;                      /* 154 */
    u8 pad184[0xD];
    u8 moves;                       /* 191: the matrix is made again in each frame */
    u8 pad192[0x10A];
    u8 spins;                       /* 29C */
};

/* vtMenuRacer */
struct MenuRacer : Object {
    MenuVehicle *vehicle;           /* 48 */
    s32 seat;                       /* 4C: which of the four paths */
    fx32 speed;                     /* 50 */
    fx32 way;                       /* 54: how far along the path */
    MenuSpline spline;              /* 58 */
    Mtx43 mtx;                      /* 8C */
    u8 ready;                       /* BC */
    u8 leave;                       /* BD */
    u8 padBE[0x2];
    PathPoint *points[1];           /* C0 */
};

typedef void (MenuRacer::*MenuRacerState)();

/* What stands beside the racer, and the part of it that is drawn, 0x48 bytes into it. */
struct MenuThing {
    virtual void f00();                     /* +00 */
    virtual void f04();                     /* +04 */
    virtual void f08();                     /* +08 */
    virtual void f0C();                     /* +0C */
    virtual void f10();                     /* +10 */
    virtual void f14();                     /* +14 */
    virtual void f18();                     /* +18 */
    virtual void f1C();                     /* +1C */
    virtual void f20();                     /* +20 */
    virtual void f24();                     /* +24 */
    virtual void f28();                     /* +28 */
    virtual void f2C();                     /* +2C */
    virtual void f30();                     /* +30 */
    virtual void f34();                     /* +34 */
    virtual void f38();                     /* +38 */
    virtual void draw(void *arg);           /* +3C */
};

extern const void *const vtMenuRacer[];
extern const MenuRacerState menuRacerStateWaitNear;     /* menuRacerWait, at the start of the path */
extern const MenuRacerState menuRacerStateEndFar;       /* menuRacerEnd, at the end of the path */
extern const MenuRacerState menuRacerStateWaitFar;      /* menuRacerWait */
extern const MenuRacerState menuRacerStateEndNear;      /* menuRacerEnd */
extern const ObjectState menuRacerVehicleStands;        /* a function of the vehicle, +44 of its table */
extern const MenuRacerState menuRacerStateDriveOut;     /* menuRacerDriveOut */
extern const MenuRacerState menuRacerStateDriveIn;      /* menuRacerDriveIn */
extern MenuPath *const menuRacerPathsTimeTrial[4];
extern MenuPath *const menuRacerPaths[4];
extern s32 gNetGameKind;                                  /* the kind of game */
extern void *gObjects;                                /* the objects */

void objectDestroy2(void *self);
BOOL objectIsNewState(void *self);
void objectKill(void *object);
void *objectListMakeOwn(void *objects, s32 kind, s32 flags, fx32 x, fx32 y, fx32 z);
void splineDestroy(MenuSpline *self);
void splineFree(MenuSpline *self);
void splineStartList(MenuSpline *self, PathPoint **points, s32 count, s32 kind);
void splineGetMatrix(MenuSpline *self, fx32 *way, Vec *pos, void *speed, Mtx43 *mtx);
void objectFree(void *p);
void showItemSetText(MenuVehicle *self, s32 a);
void showCarDestroy2(void *self);
void showHoverDestroy2(void *self);
void showPlaneDestroy2(void *self);

/* The same function as the vehicle's, by the type of the state it is given. */
void objectSetState(void *self, MenuRacerState state);

/* @implements main:020466AC ds menuRacerDestroy */
MenuRacer *menuRacerDestroy(MenuRacer *self)
{
    *(const void **) self = vtMenuRacer;
    objectKill(self->vehicle);
    splineFree(&self->spline);
    splineDestroy(&self->spline);
    objectDestroy2(self);
    return self;
}

/* @implements main:020466D8 ds menuRacerDelete */
MenuRacer *menuRacerDelete(MenuRacer *self)
{
    *(const void **) self = vtMenuRacer;
    objectKill(self->vehicle);
    splineFree(&self->spline);
    splineDestroy(&self->spline);
    objectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:0204670C ds menuRacerStart */
void menuRacerStart(MenuRacer *self)
{
    objectSetState(self, menuRacerStateDriveIn);
}

/* @implements main:0204671C ds menuRacerSetCharacter */
void menuRacerSetCharacter(MenuRacer *self, s32 character)
{
    self->vehicle->setCharacter(character);
}

/* @implements main:02046728 ds menuRacerSetVehicle */
void menuRacerSetVehicle(MenuRacer *self, s32 vehicle)
{
    s32 kind;

    switch (vehicle) {
    case 0:
        kind = 0x13F;
        break;
    case 1:
        kind = 0x140;
        break;
    case 2:
        kind = 0x141;
        break;
    default:
        kind = 0x13F;
        break;
    }
    self->vehicle = (MenuVehicle *) objectListMakeOwn(gObjects, kind, 4, 0, 0, 0);
    objectSetState(self->vehicle, *(const MenuRacerState *) &menuRacerVehicleStands);
    showItemSetText(self->vehicle, 0);
    self->vehicle->spins = 0;
}

/* @implements main:0204678C ds menuRacerSetParts */
void menuRacerSetParts(MenuRacer *self, void *parts)
{
    self->vehicle->setParts(parts);
}

/* @implements main:02046798 ds menuRacerSetSeat
   Each of the four that can be shown has a path of its own. */
void menuRacerSetSeat(MenuRacer *self, s32 seat)
{
    MenuPath *const *paths;
    s32 i;

    self->seat = seat;
    if (gNetGameKind == 1) {
        paths = menuRacerPathsTimeTrial;
    } else {
        paths = menuRacerPaths;
    }
    for (i = 0; i < paths[self->seat]->count; i++) {
        self->points[i] = &paths[self->seat]->points[i];
    }
    splineStartList(&self->spline, self->points, paths[self->seat]->count, 6);
}

static inline void vehicleSetMatrix(MenuVehicle *self, const Mtx43 *mtx)
{
    self->moves = 0;
    self->mtx = *mtx;
}

/* @implements main:020467F8 ds menuRacerUpdate
   Moves along and takes the vehicle with it. */
void menuRacerUpdate(MenuRacer *self)
{
    (self->*self->state)();
    self->vehicle->rot.y = self->rot.y;
    vehicleSetMatrix(self->vehicle, &self->mtx);
}

/* @implements main:0204683C ds menuRacerSetReady */
void menuRacerSetReady(MenuRacer *self)
{
    self->ready = TRUE;
}

/* @implements main:02046844 ds menuRacerLeave */
void menuRacerLeave(MenuRacer *self)
{
    self->leave = TRUE;
}

/* @implements main:0204684C ds menuRacerWait */
void menuRacerWait(MenuRacer *self)
{
    if (self->leave) {
        objectSetState(self, menuRacerStateDriveOut);
        self->leave = FALSE;
    }
}

/* @implements main:02046870 ds menuRacerEnd */
void menuRacerEnd(MenuRacer *self)
{
    if (objectIsNewState(self)) {
        objectKill(self);
    }
}

/* @implements main:02046884 ds menuRacerDriveIn
   Seats 2 and 3 drive their path backwards but for a time trial. Near the end the speed goes down with the way left. */
void menuRacerDriveIn(MenuRacer *self)
{
    if (objectIsNewState(self)) {
        if (gNetGameKind != 1 && (self->seat == 2 || self->seat == 3)) {
            self->way = self->spline.lengths[self->spline.count - 2];
        } else {
            self->way = 0;
        }
        self->speed = 0x19A;
    }
    if (gNetGameKind != 1 && (self->seat == 2 || self->seat == 3)) {
        self->way -= self->speed;
        if (self->way <= 0x1800) {
            self->speed = FX_MulFunc(0x19A, FX_Div(self->way, 0x1800)) + 0x14;
        }
        if (self->way <= 0) {
            objectSetState(self, menuRacerStateWaitNear);
        }
    } else {
        fx32 end;

        self->way += self->speed;
        end = self->spline.lengths[self->spline.count - 2];
        if (self->way >= end - 0x1800) {
            self->speed = FX_MulFunc(0x19A, FX_Div(end - self->way, 0x1800)) + 0x14;
        }
        if (self->way >= self->spline.lengths[self->spline.count - 2]) {
            objectSetState(self, menuRacerStateWaitFar);
        }
    }
    splineGetMatrix(&self->spline, &self->way, &self->pos, &self->scale, &self->mtx);
    self->rot.y = FX_Atan2Idx(self->mtx.m[2][0], self->mtx.m[2][2]) << 4;
}

/* @implements main:02046984 ds menuRacerDriveOut */
void menuRacerDriveOut(MenuRacer *self)
{
    if (objectIsNewState(self)) {
        self->speed = 0;
        if (gNetGameKind != 1 && (self->seat == 2 || self->seat == 3)) {
            self->way = 0;
        } else {
            self->way = self->spline.lengths[self->spline.count - 2];
        }
    }
    if (self->speed < 0x19A) {
        self->speed += 8;
    }
    if (gNetGameKind != 1 && (self->seat == 2 || self->seat == 3)) {
        self->way += self->speed;
        if (self->way >= self->spline.lengths[self->spline.count - 2]) {
            objectSetState(self, menuRacerStateEndFar);
        }
    } else {
        self->way -= self->speed;
        if (self->way <= 0) {
            objectSetState(self, menuRacerStateEndNear);
        }
    }
    splineGetMatrix(&self->spline, &self->way, &self->pos, &self->scale, &self->mtx);
}

/* @implements main:02046A38 ds menuThingADraw */
void menuThingADraw(MenuThing *self, void *arg)
{
    self->draw(arg);
}

/* @implements main:02046A44 ds menuThingBDraw */
void menuThingBDraw(MenuThing *self, void *arg)
{
    self->draw(arg);
}

/* @implements main:02046A50 ds menuThingCDraw */
void menuThingCDraw(MenuThing *self, void *arg)
{
    self->draw(arg);
}

/* @implements main:02046A5C ds menuThingADestroy
   vtMenuThingA */
void *menuThingADestroy(void *self)
{
    showCarDestroy2(self);
    return self;
}

/* @implements main:02046A68 ds menuThingADelete */
void *menuThingADelete(void *self)
{
    showCarDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:02046A7C ds menuThingBDestroy
   vtMenuThingBMain */
void *menuThingBDestroy(void *self)
{
    showHoverDestroy2(self);
    return self;
}

/* @implements main:02046A88 ds menuThingBDelete */
void *menuThingBDelete(void *self)
{
    showHoverDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:02046A9C ds menuThingCDestroy
   vtMenuThingC */
void *menuThingCDestroy(void *self)
{
    showPlaneDestroy2(self);
    return self;
}

/* @implements main:02046AA8 ds menuThingCDelete */
void *menuThingCDelete(void *self)
{
    showPlaneDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:02046ABC ds menuThingAPartDraw
   From the second table of the class: goes back from the part to the whole. */
asm void menuThingAPartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =menuThingADraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:02046AD8 ds menuThingBPartDraw */
asm void menuThingBPartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =menuThingBDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:02046AF4 ds menuThingCPartDraw */
asm void menuThingCPartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =menuThingCDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
