/* carsetup.cpp: how a car is made: its models, its camera, its handling from the numbers of the driver and of the parts
   built in, and the marks its four wheels leave when they skid. How it drives is in car.cpp. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "racerbase.h"
#include "marktrail.h"

/* a driver's numbers as the car reads them */
typedef struct {
    fx32 weight;
    fx32 steerSlow, steerFast;                  /* 4, 8 */
    u16 steerRate;                              /* C */
    u16 power;                                  /* E */
    u16 topSpeed;                               /* 10 */
} CarStats;

/* what the parts add, as a share of them */
typedef struct { s16 topSpeed, f02, f04, power, f08, f0A, steerSlow, steerFast; } CarParts;

typedef struct { MarkTrail marks; u8 pad1A0[0x24]; } CarSkid;           /* 1C4 */

typedef struct { s16 model; s16 f02[7]; } CarDriver;

struct Car : Racer {
    u8 pad8AC[0x48];
    u8 skidding[4];                             /* 8F4: a wheel's mark goes on */
    CarSkid skid[4];                            /* 8F8 */
    s16 skidTime[4];                            /* 1008: frames a wheel still leaves a mark after a landing */
    s32 driftDir;                               /* 1010: -1, 0, 1 */
    fx32 bumpAngle;                             /* 1014 */
    u32 brakeTime;                              /* 1018 */
    fx32 leanSteer, leanBump;                   /* 101C, 1020 */
    s32 driftTime;                              /* 1024 */
    fx32 frontWheelTurn;                        /* 1028 */
    fx32 driftLean;                             /* 102C */
    fx32 topSpeed;                              /* 1030 */
    fx32 power;                                 /* 1034 */
    fx32 steerRate;                             /* 1038 */
    fx32 steerSlow, steerFast;                  /* 103C, 1040 */
    s16 airTime;                                /* 1044 */
    s16 reversing;                              /* 1046 */
    s32 engineSound;                            /* 1048 */
    u8 pad104C[0x10];
    fx32 engineRev;                             /* 105C */
};

extern const s32 carWheelBones[4];                 /* 0 1 2 3 */
extern u8 vtCar[], vtCarPart[];
extern void *gColliders;

extern void carInitWheels(Car *self);
extern void carUpdateWheels(Car *self);
extern void carUpdateTrail(Car *self);
extern s32 assetFind(s32 file);
extern s32 assetGet(s32 file);
extern void modelInit(RacerModel *model, s32 file);
extern void textureSetAdd(s32 texture, s32 a);
extern s32 textureUse(u32 hash, s32 a);
extern void animPlayerInit(void *anim);
extern void colliderSetKind(HitSphere *sphere, s32 with);
extern void *objectListMakeOwn(void *maker, s32 kind, s32 a, fx32 x, fx32 y, fx32 z);
extern void heapNameNext(s32 a);
extern void *objectNew(s32 size);
extern void *carCameraInit(void *camera, Racer *racer);
extern void cameraControlChange(void *views, void *camera, BOOL slides, fx32 speed, s32 a);
extern void markTrailCut(MarkTrail *self);
extern void groundMarkInit(CarSkid *skid);
extern void groundMarkAdd(CarSkid *skid, Vec *at, Vec *normal);
extern CarParts *racerGetUpgrade(Racer *self, s32 parts);
extern void racerInit(Racer *self);
extern void racerInitTrails(Racer *self);
extern void racerInitWheels(Racer *self);
extern void racerSlowDown(Racer *self, s32 frames);
extern void racerThrowAside(Racer *self, fx32 way, s32 a);
extern void racerUpdateMotion(Racer *self);
extern void racerUpdate(Racer *self);
extern void racerSetKit(Racer *self, RacerKit *kit, s32 a);
extern BOOL racerIsPlayer(Racer *self);
extern BOOL racerIsComputer(Racer *self);
extern BOOL racerIsMine(Racer *self);
extern CarDriver *driverFiles(void);
extern fx32 trackSpeedFactor(void);

void carUpdateSkids(Car *self);

#define FIELD(self, type, at) (*(type *) ((u8 *) (self) + (at)))
/* where the wheels hang, and the ground under each */
typedef struct { u8 pad000[0x5CC]; Vec pos[4]; Vec16 normal[4]; } WheelView;
#define CAR_WHEEL_POS(self, i) (&((WheelView *) (self))->pos[i])
#define CAR_WHEEL_NORMAL(self, i) (&((WheelView *) (self))->normal[i])

/* a number and the share of it the parts add */
static inline fx32 carWithParts(fx32 value, s32 share) { return value + (value * share >> 12); }

/* @implements main:02028E4C ds carGetWheelBone */
s32 carGetWheelBone(Car *self, s32 wheel)
{
    return carWheelBones[wheel];
}

/* @implements main:02028E58 ds carInit */
Car *carInit(Car *self)
{
    CarSkid *skid;

    racerInit(self);
    *(void **) self = vtCar;
    *(void **) self->drawable = vtCarPart;
    skid = self->skid;
    do {
        groundMarkInit(skid);
        skid++;
    } while (skid < self->skid + 4);
    self->forwardSpeed = 0;
    self->Racer::skid = NULL;
    self->reverseTime = 0;
    self->frontWheelTurn = 0x800;
    self->driftLean = 0;
    self->brakeTime = 0;
    self->airTime = 0;
    return self;
}

/* @implements main:02028EC0 ds carInit2 */
Car *carInit2(Car *self)
{
    CarSkid *skid;

    racerInit(self);
    *(void **) self = vtCar;
    *(void **) self->drawable = vtCarPart;
    skid = self->skid;
    do {
        groundMarkInit(skid);
        skid++;
    } while (skid < self->skid + 4);
    self->forwardSpeed = 0;
    self->Racer::skid = NULL;
    self->reverseTime = 0;
    self->frontWheelTurn = 0x800;
    self->driftLean = 0;
    self->brakeTime = 0;
    self->airTime = 0;
    return self;
}

/* @implements main:02028F28 ds carGetSize */
void carGetSize(Car *self, fx32 *x, fx32 *y, fx32 *z)
{
    *x = 0x1000;
    *y = 0x1800;
    *z = 0xE66;
}

/* @implements main:02028F40 ds carInitSpheres
   all wheels hang as low as the first */
void carInitSpheres(Car *self)
{
    s32 i;

    racerInitWheels(self);
    colliderSetKind(&self->bodySphere, 13);
    for (i = 0; i < 4; i++) {
        if (i > 0)
            CAR_WHEEL_POS(self, i)->y = CAR_WHEEL_POS(self, 0)->y;
    }
}

/* @implements main:02028F70 ds carMakeEffects */
void carMakeEffects(Car *self)
{
    self->leftBone = 1;
    self->rightBone = 0;
    racerInitTrails(self);
    if (racerIsMine(self))
        self->Racer::skid = (Skid *) objectListMakeOwn(gObjects, 0x113, 4, self->pos.x, self->pos.y, self->pos.z);
}

/* @implements main:02028FBC ds carLoadModels */
void carLoadModels(Car *self)
{
    modelInit(&self->driver, assetGet(driverFiles()[self->setup->character].model));
    modelInit(&self->body, assetGet(0x513));
    racerSetKit(self, &self->setup->kit, 0);
    animPlayerInit(self->anim);
    self->setState(0);
    textureSetAdd(assetFind(0x7B1), 0);
    self->lightKind = textureUse(0xB9CFDB6F, -1);
}

/* @implements main:02029048 ds carMakeCamera
   one that follows it; it slides there from where the last one was, or is there at once */
void carMakeCamera(Car *self, BOOL slides)
{
    heapNameNext(0x18);
    if (slides) {
        void *camera = objectNew(0x110);

        if (camera)
            camera = carCameraInit(camera, self);
        cameraControlChange(gCameras, camera, 1, 0xCD, 0);
    } else {
        void *camera = objectNew(0x110);

        if (camera)
            camera = carCameraInit(camera, self);
        cameraControlChange(gCameras, camera, 0, 0, 0);
    }
}

/* @implements main:020290A8 ds carSetSteering
   from the second or the first set of the driver's numbers */
void carSetSteering(Car *self, CarParts *parts, BOOL second)
{
    if (!parts)
        parts = racerGetUpgrade(self, self->setup->kit.parts);
    if (second) {
        self->steerSlow = carWithParts(((CarStats *) self->machineStats)->steerSlow, parts->steerSlow);
        self->steerFast = carWithParts(((CarStats *) self->machineStats)->steerFast, parts->steerFast);
        self->steerRate = ((CarStats *) self->machineStats)->steerRate;
    } else {
        self->steerSlow = carWithParts(((CarStats *) self->stats)->steerSlow, parts->steerSlow);
        self->steerFast = carWithParts(((CarStats *) self->stats)->steerFast, parts->steerFast);
        self->steerRate = ((CarStats *) self->stats)->steerRate;
    }
}

/* @implements main:0202913C ds carSetHandling */
void carSetHandling(Car *self)
{
    CarParts *parts;
    fx32 bonus;

    carInitWheels(self);
    self->engineRev = 0;
    self->engineSound = 0;
    parts = racerGetUpgrade(self, self->setup->kit.parts);
    bonus = racerIsPlayer(self) ? 0x1000 : trackSpeedFactor();
    if (racerIsPlayer(self)) {
        self->topSpeed = FX_MulFunc(((CarStats *) self->stats)->topSpeed, parts->topSpeed)
                       + FX_MulFunc(((CarStats *) self->stats)->topSpeed, bonus);
        self->power = carWithParts(((CarStats *) self->stats)->power, parts->power);
    } else {
        self->topSpeed = FX_MulFunc(((CarStats *) self->machineStats)->topSpeed, parts->topSpeed)
                       + FX_MulFunc(((CarStats *) self->machineStats)->topSpeed, bonus);
        self->power = carWithParts(((CarStats *) self->machineStats)->power, parts->power);
    }
    self->setStats((RacerStats *) parts, racerIsComputer(self));
}

/* @implements main:02029204 ds carUpdate */
void carUpdate(Car *self)
{
    if (self->visible) {
        racerUpdate(self);
        carUpdateWheels(self);
        carUpdateTrail(self);
        carUpdateSkids(self);
    }
}

/* @implements main:0202922C ds carUpdateSkids
   only the player's own car leaves marks: the rear wheels when it drifts or brakes, the two on one side when it slides,
   and every wheel for three frames after a landing; none under water */
void carUpdateSkids(Car *self)
{
    Vec at;
    s32 marks[4];
    Vec normal;
    s32 i;
    s32 player = self->player;

    if (player != playersGetLocal())
        return;
    for (i = 0; i < 4; i++)
        marks[i] = 0;
    if (self->driftDir == -1) {
        marks[3] = 1;
        marks[2] = 1;
    } else if (self->driftDir == 1) {
        marks[2] = 1;
        marks[3] = 1;
    }
    if (self->buttons.brake && !self->buttons.accel && self->forwardSpeed > 0) {
        marks[2] = 1;
        marks[3] = 1;
    }
    if (self->speed > 0x2500) {
        if (self->sideSpeed > 0x300) {
            marks[2] = 1;
            marks[1] = 1;
        } else if (self->sideSpeed < -0x300) {
            marks[3] = 1;
            marks[0] = 1;
        }
    }
    if (!self->lastGroundWheels && self->groundWheels && self->velocity.y < 0x3FE) {
        for (i = 0; i < 4; i++) {
            if (self->groundWheels & (1 << i))
                self->skidTime[i] = 3;
        }
    }
    for (i = 0; i < 4; i++) {
        if (self->wheelWater[i] == NO_WATER) {
            BOOL onGround;

            normal.x = CAR_WHEEL_NORMAL(self, i)->x;
            normal.y = CAR_WHEEL_NORMAL(self, i)->y;
            normal.z = CAR_WHEEL_NORMAL(self, i)->z;
            onGround = self->groundWheels & (1 << i);
            if (onGround && self->skidTime[i]) {
                if (!self->skidding[i]) {
                    markTrailCut(&self->skid[i].marks);
                    self->skidding[i] = 1;
                }
                MTX_MultVec43(CAR_WHEEL_POS(self, i), &self->bones, &at);
                groundMarkAdd(&self->skid[i], &at, &normal);
                self->skidTime[i]--;
            } else if (onGround && marks[i]) {
                if (!self->skidding[i]) {
                    markTrailCut(&self->skid[i].marks);
                    self->skidding[i] = 1;
                }
                MTX_MultVec43(CAR_WHEEL_POS(self, i), &self->bones, &at);
                groundMarkAdd(&self->skid[i], &at, &normal);
            } else {
                self->skidding[i] = 0;
                self->skidTime[i] = 0;
            }
        } else {
            self->skidding[i] = 0;
            self->skidTime[i] = 0;
        }
    }
}

/* @implements main:0202943C ds carUpdateDrive */
void carUpdateDrive(Car *self)
{
    racerUpdateMotion(self);
}

/* @implements main:02029444 ds carTurnAround */
void carTurnAround(Car *self, s32 frames, BOOL toRight)
{
    racerSlowDown(self, frames);
    racerThrowAside(self, toRight ? 0x1000 : -0x1000, 1);
}

}
