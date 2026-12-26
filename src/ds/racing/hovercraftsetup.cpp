/* hovercraftsetup.cpp: how a hovercraft is made: its models, its camera, its numbers from the driver's and the parts'; and
   how it is drawn. How it drives is in hovercraftdrive.cpp. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "hovercraftview.h"

typedef struct { u8 pad00[0xC]; Vec pos; } HoverCamera;
typedef struct { s16 model; s16 f02[7]; } DriverFiles;

extern const s32 hovercraftWheelBones[4];                 /* 0 1 2 3 */
extern u8 vtHovercraft[], vtHovercraftPart[];

extern DriverFiles *driverFiles(void);
extern void drawListBegin(GXDLInfo *info);
extern void drawListEnd(GXDLInfo *info);
extern void keptListBegin(s32 size, s16 *list, GXDLInfo *info);
extern void keptListDraw(s32 list);
extern void keptListKeep(s32 list);
extern void keptListEnd(s32 list, GXDLInfo *info);
extern void animPlayerInit(void *anim);
extern void cameraControlChange(void *views, void *camera, BOOL slides, fx32 speed, s32 a);
extern void *hoverCameraInit(void *camera, Racer *racer);
extern s32 assetFind(s32 file);
extern void modelLoad(RacerModel *model, s32 file);
extern void modelFinish(RacerModel *model, GXDLInfo *info);
extern void modelBegin(RacerModel *model, Vec *eye, Mtx43 *matrix, GXDLInfo *info);
extern void modelPose(RacerModel *model, void *anim, Vec *eye, Mtx43 *matrix, GXDLInfo *info, s32 detail);
extern void textureSetAdd(s32 texture, s32 a);
extern s32 textureUse(u32 hash, s32 a);
extern void texFlipDestroy(FanSprite *sprite);
extern s32 drawBudgetPayCar(HoverCamera *camera, Vec *pos);
extern s32 drawBudgetPayShadow(HoverCamera *camera, Vec *pos);
extern void colliderSetKind(HitSphere *sphere, s32 with);
extern void soundStop(s32 sound);
extern void heapNameNext(s32 a);
extern void *objectNew(s32 size);
extern void objectFree(void *p);
extern HovercraftParts *racerGetUpgrade(Racer *self, s32 parts);
extern void racerDestroy2(Racer *self);
extern void racerInit(Racer *self);
extern void racerInitTrails(Racer *self);
extern void racerInitWheels(Racer *self);
extern void racerUpdateMotion(Racer *self);
extern void racerUpdate(Racer *self);
extern void racerSetKit(Racer *self, RacerKit *kit, s32 vehicle);
extern void racerIsVisible(Racer *self, HoverCamera *camera);
extern void racerDrawShadow(Racer *self, GXDLInfo *info);
extern BOOL racerIsPlayer(Racer *self);
extern void racerUpdateState(Racer *self);
extern fx32 trackSpeedFactor(void);

void hovercraftInitFan(Hovercraft *self);
void hovercraftDrawFan(Hovercraft *self, HoverCamera *camera, GXDLInfo *info);

/* a number and the share of it the parts add */
static inline fx32 hovercraftWithParts(fx32 value, s32 share) { return value + (value * share >> 12); }

/* @implements main:0202C900 ds hovercraftInit */
Hovercraft *hovercraftInit(Hovercraft *self)
{
    racerInit(self);
    *(void **) self = vtHovercraft;
    *(void **) self->drawable = vtHovercraftPart;
    self->turnSpeed = 0;
    self->fanFrame = 0;
    self->rudder = 0;
    self->fanTurn = 0;
    self->unused8C4 = 0;
    self->unused8CC = 0;
    self->fanSound = 0;
    self->motorSound = 0;
    self->fanPitch = -0x1B33;
    self->hitWall = 0;
    self->hopReleased = 1;
    self->hopHeading = 0;
    return self;
}

/* @implements main:0202C96C ds hovercraftInit2 */
Hovercraft *hovercraftInit2(Hovercraft *self)
{
    racerInit(self);
    *(void **) self = vtHovercraft;
    *(void **) self->drawable = vtHovercraftPart;
    self->turnSpeed = 0;
    self->fanFrame = 0;
    self->rudder = 0;
    self->fanTurn = 0;
    self->unused8C4 = 0;
    self->unused8CC = 0;
    self->fanSound = 0;
    self->motorSound = 0;
    self->fanPitch = -0x1B33;
    self->hitWall = 0;
    self->hopReleased = 1;
    self->hopHeading = 0;
    return self;
}

/* @implements main:0202C9D8 ds hovercraftDestroy */
Hovercraft *hovercraftDestroy(Hovercraft *self)
{
    *(void **) self = vtHovercraft;
    *(void **) self->drawable = vtHovercraftPart;
    soundStop(self->fanSound);
    soundStop(self->motorSound);
    texFlipDestroy(&self->fan);
    racerDestroy2(self);
    return self;
}

/* @implements main:0202CA18 ds hovercraftDelete */
Hovercraft *hovercraftDelete(Hovercraft *self)
{
    *(void **) self = vtHovercraft;
    *(void **) self->drawable = vtHovercraftPart;
    soundStop(self->fanSound);
    soundStop(self->motorSound);
    texFlipDestroy(&self->fan);
    racerDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:0202CA5C ds hovercraftDestroyBase */
Hovercraft *hovercraftDestroyBase(Hovercraft *self)
{
    *(void **) self = vtHovercraft;
    *(void **) self->drawable = vtHovercraftPart;
    soundStop(self->fanSound);
    soundStop(self->motorSound);
    texFlipDestroy(&self->fan);
    racerDestroy2(self);
    return self;
}

/* @implements main:0202CA9C ds hovercraftGetScale */
void hovercraftGetScale(Hovercraft *self, fx32 *x, fx32 *y, fx32 *z)
{
    *x = 0x1000;
    *y = 0x1800;
    *z = 0xE66;
}

/* @implements main:0202CAB4 ds hovercraftLoadModels */
void hovercraftLoadModels(Hovercraft *self)
{
    s32 driver = driverFiles()[self->setup->character].model;

    modelLoad(&self->body, 0x56F);
    modelLoad(&self->driver, driver);
    racerSetKit(self, &self->setup->kit, 1);
    animPlayerInit(self->anim);
    self->setState(0);
    textureSetAdd(assetFind(0xDCD), 0);
    self->lightKind = textureUse(0x5F2020AE, 0);
}

typedef struct { u8 pad000[0x130]; Vec at; } HoverFlame;

static inline void hovercraftFlameAt(void *flame, fx32 x, fx32 y, fx32 z)
{
    HoverFlame *f = (HoverFlame *) flame;

    f->at.x = x;
    f->at.y = y;
    f->at.z = z;
}

/* @implements main:0202CB34 ds hovercraftMakeEffects */
void hovercraftMakeEffects(Hovercraft *self)
{
    self->leftBone = 1;
    self->rightBone = 0;
    racerInitTrails(self);
    hovercraftFlameAt(self->flame, 0, 0, 0x4CD);
    self->flame->height = 0;
    self->trail->leftOnly = 1;
    self->trail->fast = 1;
}

/* @implements main:0202CB84 ds hovercraftInitSpheres
   all four corners hang as low as the first */
void hovercraftInitSpheres(Hovercraft *self)
{
    s32 i;

    racerInitWheels(self);
    colliderSetKind(&self->bodySphere, 13);
    for (i = 0; i < 4; i++) {
        if (i > 0)
            HOVER_WHEEL_POS(self, i)->y = HOVER_WHEEL_POS(self, 0)->y;
    }
}

/* @implements main:0202CBB4 ds hovercraftDraw */
void hovercraftDraw(Hovercraft *self, HoverCamera *camera)
{
    GXDLInfo info;

    if (!self->visible)
        return;
    racerIsVisible(self, camera);
    if (!self->hidden) {
        s32 detail;

        drawListBegin(&info);
        hovercraftDrawFan(self, camera, &info);
        if (drawBudgetPayShadow(camera, &self->pos))
            racerDrawShadow(self, &info);
        modelBegin(&self->body, &camera->pos, &self->bones, &info);
        drawListEnd(&info);
        if (self->bodyList == -1) {
            keptListBegin(self->body.listSize, &self->bodyList, &info);
            modelFinish(&self->body, &info);
            keptListEnd(self->bodyList, &info);
        }
        keptListDraw(self->bodyList);
        drawListBegin(&info);
        detail = drawBudgetPayCar(camera, &self->pos);
        modelPose(&self->driver, self->anim, &camera->pos, &self->bones, &info, detail);
        drawListEnd(&info);
        if (self->driverList == -1) {
            keptListBegin(self->driver.listSize, &self->driverList, &info);
            modelFinish(&self->driver, &info);
            keptListEnd(self->driverList, &info);
        }
        keptListDraw(self->driverList);
    } else {
        keptListKeep(self->bodyList);
        keptListKeep(self->driverList);
    }
}

/* @implements main:0202CCE0 ds hovercraftGetWheelBone */
s32 hovercraftGetWheelBone(Hovercraft *self, s32 wheel)
{
    return hovercraftWheelBones[wheel];
}

/* @implements main:0202CCEC ds hovercraftMakeCamera
   one that follows it; it slides there from where the last one was, or is there at once */
void hovercraftMakeCamera(Hovercraft *self, BOOL slides)
{
    heapNameNext(0x18);
    if (slides) {
        void *camera = objectNew(0x110);

        if (camera)
            camera = hoverCameraInit(camera, self);
        cameraControlChange(gCameras, camera, 1, 0xCD, 0);
    } else {
        void *camera = objectNew(0x110);

        if (camera)
            camera = hoverCameraInit(camera, self);
        cameraControlChange(gCameras, camera, 0, 0, 0);
    }
}

/* @implements main:0202CD4C ds hovercraftSetHandling
   the top speed is set twice; the second time without the share for the track */
void hovercraftSetHandling(Hovercraft *self)
{
    HovercraftParts *parts;
    fx32 bonus;

    hovercraftInitFan(self);
    self->flameBone = 6;
    parts = racerGetUpgrade(self, self->setup->kit.parts);
    bonus = racerIsPlayer(self) ? 0x1000 : trackSpeedFactor();
    self->topSpeed = FX_MulFunc(((HovercraftStats *) self->stats)->topSpeed, parts->topSpeed)
                   + FX_MulFunc(((HovercraftStats *) self->stats)->topSpeed, bonus);
    self->topSpeed = hovercraftWithParts(((HovercraftStats *) self->stats)->topSpeed, parts->topSpeed);
    self->power = hovercraftWithParts(((HovercraftStats *) self->stats)->power, parts->power);
    self->waterPower = hovercraftWithParts(((HovercraftStats *) self->machineStats)->power, parts->power);
    self->turnMost = hovercraftWithParts(((HovercraftStats *) self->stats)->turnMost, parts->turnMost);
    self->turnStep = hovercraftWithParts(((HovercraftStats *) self->stats)->turnStep, parts->turnStep);
}

/* @implements main:0202CE18 ds hovercraftUpdate */
void hovercraftUpdate(Hovercraft *self)
{
    racerUpdate(self);
}

/* @implements main:0202CE20 ds hovercraftMove */
void hovercraftMove(Hovercraft *self)
{
    racerUpdateMotion(self);
}

/* @implements main:0202CE28 ds hovercraftUpdateState */
void hovercraftUpdateState(Hovercraft *self)
{
    racerUpdateState(self);
}

}
