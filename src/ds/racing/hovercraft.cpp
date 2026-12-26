/* hovercraft.cpp: the hovercraft. The engine pushes it towards where its nose points, what it had of speed fades, and
   so it slides through the bends. It floats on water, sways and bobs while in the air, hops when it leaves the ground
   fast, and is thrown back by walls. */
#include "ds.h"
#include "racercore.h"

struct Hover : RacerCore {
    RacerSprite flame;                          /* 8B0 */
    RacerSprite jet[2];                         /* 8BC */
    HoverWake wake[2];                          /* 8D4 */
    s32 cleared0, cleared1;                      /* C6C: the cleared ones are set to 0 and not read */
    s32 flameFrame;                             /* C74 */
    u8 padC78[0x4];
    s32 engineOff;                              /* C7C: frames without engine after a hard crash */
    fx32 steerStep;                             /* C80 */
    fx32 push;                                  /* C84: the speed the engine gives, against it when negative */
    fx32 turn;                                  /* C88 */
    s32 cleared2, cleared3;                              /* C8C */
    fx32 bobPhase;                              /* C94 */
    fx32 jetLength, jetScale;                    /* C98 */
    fx32 spinShare;                             /* CA0: of a spin once round */
    fx32 spinAngle;                             /* CA4 */
    fx32 travel;                                /* CA8: the length of the velocity */
    fx32 enginePitch;                           /* CAC */
    fx32 boostTop;                              /* CB0: what a boost adds to the top speed */
    fx32 rollTo, rollFrom, rollShare;             /* CB4 */
    fx32 pitchFrom, pitchTo, pitchShare;          /* CC0 */
    s32 cleared4, cleared5;                              /* CCC */
    fx32 bobSize, bobSizeTo, unreadRate, bobRate;   /* CD4 */
    fx32 swayPhase, swaySize, swaySizeTo, swayRate, sway; /* CE4 */
    fx32 rollPart;                              /* CF8: the roll in parts of the greatest */
    fx32 hopPitch;                              /* CFC */
    u8 padD00[0x4];
    s32 engine;                                 /* D04: which of the engine sounds, -1 none yet */
    s32 knockTime;                              /* D08: until it touches the ground again */
    u8 padD0C[0x4];
    s32 engineSound;                            /* D10 */
    Vec oldPos;                                 /* D14 */
    Vec nose, lastNose;                          /* D20 */
    bool isHopping;                            /* D38 */
    bool isFloating;                           /* D39 */
    bool clearedFlag;                                 /* D3A */
    bool isUnderCeiling;                       /* D3B */
    bool isBobbing, isSwaying;                  /* D3C */
    bool isSliding;                            /* D3E */
    bool hitBelow;                             /* D3F */
    fx32 topSpeed, lowerSpeed, turnRate, steerRate; /* D40 */
    s32 brakeTime;                              /* D50 */
};                                              /* D54 */

typedef struct { Vec rot, pos; fx32 scale; u8 work[0x70]; } SpriteBase;
typedef struct { Vec turn, pos; s32 frame; Mtx43 mtx; } SpritePart;
typedef struct { s32 f[9]; } SpritePicture;
typedef struct { s16 body; u8 pad02[0xE]; } DriverFiles;
typedef struct { s32 last; u32 steepKnown; } HoverEngines;     /* 1 to 3 in turn, the player's own is 0 */

/* the figure that turns round above him */
typedef struct { u8 pad00[0xF0]; RacerCore *racer; } CourseObjectOfRacer;

#define FX_INT(x) ((fx32) ((x) > 0 ? ((x) * 4096 + 0.5f) : ((x) * 4096 - 0.5f)))
#define JET_LONGEST 0x23D
#define ROLL_GREATEST 0x3CCC0

extern "C" {

extern const void *const vtHover[];
extern const void *const vtHoverPart[];
extern HoverEngines gHoverEngines;
extern fx32 gHoverSteep;
extern const s32 gHoverSounds[3];
extern const fx32 gHoverPitchBySpeed[3];
extern const fx32 gHoverVolume[3];
extern const fx32 gHoverConstants[];             /* of this file; 12 and 13 the bones of the two jets */
extern u8 gameOptions[];
extern u8 raceIsOver;

void *heapNameNext(s32 x);
void *objectNew(u32 size);
void *planeCameraInit(void *self, RacerCore *racer);
void cameraControlChange(Scene *scene, void *camera, s32 slot, s32 x, s32 y);
void texFlipInit(RacerSprite *s, s32 file, BOOL inVram);
void texFlipDestroy(RacerSprite *s);
void textureSetAdd(s32 file, s32 x);
void textureAnimShow(RacerSprite *s, SpritePicture *out, s32 frame, Camera *cam, Vec *pos, s32 id);
void pictureDrawSquare(Mtx43 *m, GXDLInfo *l, SpritePicture *p, u16 color);
void spriteBaseSet(Camera *cam, SpriteBase *b, const Vec *eye, s32 mode);
void spritePartSet(SpriteBase *b, SpritePart *p, s32 mode);
void mtxScaledY(fx32 by, const Mtx43 *m, Vec *out);
void soundGetListener(Vec *ear, Vec *right);
s32 soundGetVolumeAt(s32 volume, const Vec *pos, const Vec *ear, fx32 range, fx32 invRange);
void markTrailCut(RacerMark *mark);
void markTrailDraw(RacerMark *mark, GXDLInfo *l);
void *ribbonInit2(HoverWake *wake);
void ribbonAdd(HoverWake *wake, const Vec *pos, const Vec *up, BOOL isDark);
const RacerUpgrade *racerGetUpgrade(RacerCore *self, s32 upgrade);
void racerInitTrails(RacerCore *self);
void racerInitWheels(RacerCore *self);
void racerSlowDown(RacerCore *self);
void racerUpdateMotion(RacerCore *self);
void racerHandleHit(RacerCore *self, ObjectContact *contact);
void racerUpdate(RacerCore *self);
void racerSetKit(RacerCore *self, void *kit, s32 x);
void racerUpdateState(RacerCore *self);
fx32 trackSpeedFactor(void);
BOOL surfaceTestPlane(void *hit);
fx32 trackSpeedFactor(void);

BOOL hoverIsOnGround(Hover *self);
void hoverSpinOnce(Hover *self);
void hoverUpdateSpin(Hover *self);
void hoverUpdateBob(Hover *self);
void hoverUpdateWakes(Hover *self);
void hoverDrawFlame(Hover *self, Camera *cam, GXDLInfo *l);
void hoverDrawJets(Hover *self, Camera *cam, GXDLInfo *l);

/* @implements main:02030560 ds hoverInit */
void *hoverInit(Hover *self) {
    HoverWake *wake;
    racerInit(self);
    *(const void **) self = vtHover;
    self->vtDrawable = vtHoverPart;
    wake = self->wake;
    do {
        ribbonInit2(wake);
        wake++;
    } while (wake < &self->wake[2]);
    self->isSliding = TRUE;
    self->swayPhase = 0;
    self->swaySize = 0;
    self->swayRate = 0xB000;
    self->swaySizeTo = 0;
    self->sway = 0;
    self->isBobbing = FALSE;
    self->isSwaying = FALSE;
    self->bobSize = 0;
    self->bobSizeTo = 0;
    self->brakeTime = 0;
    self->spinShare = 0;
    self->pitchFrom = 0;
    self->unreadRate = 0xA000;
    self->bobRate = 0;
    self->pitchTo = 0;
    self->pitchShare = 0;
    self->steerStep = 0;
    self->clearedFlag = FALSE;
    self->cleared5 = 0;
    self->cleared4 = 0;
    self->cleared0 = 0;
    self->cleared1 = 0;
    self->engineOff = 0;
    self->isUnderCeiling = FALSE;
    self->bobSize = 0x4000;
    self->flameFrame = 0;
    self->turn = 0;
    self->jetLength = 0;
    self->jetScale = 0x1EC;
    self->engineSound = 0;
    self->rollPart = 0;
    self->spinAngle = 0;
    self->isHopping = FALSE;
    self->travel = 0;
    self->isFloating = FALSE;
    self->push = 0;
    self->enginePitch = 0;
    self->boostTop = 0;
    self->engine = -1;
    self->shakePitch = 0xF000;
    self->knockTime = 0;
    self->rollTo = 0;
    self->rollFrom = 0;
    self->rollShare = 0;
    self->cleared2 = 0;
    self->cleared3 = 0;
    self->bobPhase = 0;
    self->hitBelow = FALSE;
    vecZero(&self->nose);
    vecZero(&self->lastNose);
    return self;
}

/* @implements main:020306E4 ds hoverInit2 */
void *hoverInit2(Hover *self) {
    HoverWake *wake;
    racerInit(self);
    *(const void **) self = vtHover;
    self->vtDrawable = vtHoverPart;
    wake = self->wake;
    do {
        ribbonInit2(wake);
        wake++;
    } while (wake < &self->wake[2]);
    self->isSliding = TRUE;
    self->swayPhase = 0;
    self->swaySize = 0;
    self->swayRate = 0xB000;
    self->swaySizeTo = 0;
    self->sway = 0;
    self->isBobbing = FALSE;
    self->isSwaying = FALSE;
    self->bobSize = 0;
    self->bobSizeTo = 0;
    self->brakeTime = 0;
    self->spinShare = 0;
    self->pitchFrom = 0;
    self->unreadRate = 0xA000;
    self->bobRate = 0;
    self->pitchTo = 0;
    self->pitchShare = 0;
    self->steerStep = 0;
    self->clearedFlag = FALSE;
    self->cleared5 = 0;
    self->cleared4 = 0;
    self->cleared0 = 0;
    self->cleared1 = 0;
    self->engineOff = 0;
    self->isUnderCeiling = FALSE;
    self->bobSize = 0x4000;
    self->flameFrame = 0;
    self->turn = 0;
    self->jetLength = 0;
    self->jetScale = 0x1EC;
    self->engineSound = 0;
    self->rollPart = 0;
    self->spinAngle = 0;
    self->isHopping = FALSE;
    self->travel = 0;
    self->isFloating = FALSE;
    self->push = 0;
    self->enginePitch = 0;
    self->boostTop = 0;
    self->engine = -1;
    self->shakePitch = 0xF000;
    self->knockTime = 0;
    self->rollTo = 0;
    self->rollFrom = 0;
    self->rollShare = 0;
    self->cleared2 = 0;
    self->cleared3 = 0;
    self->bobPhase = 0;
    self->hitBelow = FALSE;
    vecZero(&self->nose);
    vecZero(&self->lastNose);
    return self;
}

/* @implements main:02030868 ds hoverDestroy */
void *hoverDestroy(Hover *self) {
    *(const void **) self = vtHover;
    self->vtDrawable = vtHoverPart;
    texFlipDestroy(&self->flame);
    texFlipDestroy(&self->jet[0]);
    texFlipDestroy(&self->jet[1]);
    if (self->engineSound)
        soundStop(self->engineSound);
    racerDestroy2(self);
    return self;
}

/* @implements main:020308B8 ds hoverDelete */
void *hoverDelete(Hover *self) {
    *(const void **) self = vtHover;
    self->vtDrawable = vtHoverPart;
    texFlipDestroy(&self->flame);
    texFlipDestroy(&self->jet[0]);
    texFlipDestroy(&self->jet[1]);
    if (self->engineSound)
        soundStop(self->engineSound);
    racerDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:0203090C ds hoverDestroy2 */
void *hoverDestroy2(Hover *self) {
    *(const void **) self = vtHover;
    self->vtDrawable = vtHoverPart;
    texFlipDestroy(&self->flame);
    texFlipDestroy(&self->jet[0]);
    texFlipDestroy(&self->jet[1]);
    if (self->engineSound)
        soundStop(self->engineSound);
    racerDestroy2(self);
    return self;
}

/* @implements main:0203095C ds hoverGetScale */
void hoverGetScale(Hover *self, fx32 *x, fx32 *y, fx32 *z) {
    *x = 0x1000;
    *y = 0x1800;
    *z = 0xE66;
}

/* @implements main:02030974 ds hoverInitModels */
void hoverInitModels(Hover *self) {
    BOOL inVram;
    s32 id;
    modelInit(&self->driverModel, assetGet(((DriverFiles *) driverFiles())[self->setup->driver].body));
    modelInit(&self->bodyModel, assetGet(0x56E));
    id = self->id;
    if (id == playersGetLocal())
        modelHidePart(&self->bodyModel, 14);
    else
        modelHidePart(&self->bodyModel, 13);
    racerSetKit(self, self->setup->parts, 2);
    animPlayerInit(self->anim);
    self->setState(0);
    textureSetAdd(assetFind(0xDF3), 0);
    self->material = textureUse(0x4BD6A849, 0);
    inVram = sceneIsRace(gLevel) || sceneIsCoinRace(gLevel);
    texFlipInit(&self->flame, assetGet(0xDF4), inVram);
    texFlipInit(&self->jet[0], assetGet(0x501), FALSE);
    texFlipInit(&self->jet[1], assetGet(0x501), FALSE);
}

/* @implements main:02030A8C ds hoverInitTrails */
void hoverInitTrails(Hover *self) {
    markTrailCut(&self->wake[0].mark);
    markTrailCut(&self->wake[1].mark);
    racerInitTrails(self);
}

/* @implements main:02030AB0 ds hoverInitWheels
   the four points it stands on are all as high as the first */
void hoverInitWheels(Hover *self) {
    racerInitWheels(self);
    for (s32 i = 0; i < 4; i++)
        self->wheelBone[i].y = self->wheelBone[0].y;
}

/* @implements main:02030AD0 ds hoverDraw */
void hoverDraw(Hover *self, Camera *cam) {
    GXDLInfo l;
    if (!self->visible)
        return;
    racerIsVisible(self, cam);
    drawListBegin(&l);
    if (!self->hidden) {
        if (drawBudgetPayShadow(cam, &self->pos))
            racerDrawShadow(self, &l);
        hoverDrawFlame(self, cam, &l);
        if (self->jetLength != JET_LONGEST)
            hoverDrawJets(self, cam, &l);
    }
    markTrailDraw(&self->wake[0].mark, &l);
    markTrailDraw(&self->wake[1].mark, &l);
    if (!self->hidden)
        modelBegin(&self->bodyModel, &cam->pos, &self->bodyMtx, &l);
    drawListEnd(&l);
    if (!self->hidden) {
        if (self->list == -1) {
            keptListBegin(self->bodyModel.listSize, &self->list, &l);
            modelFinish(&self->bodyModel, &l);
            keptListEnd(self->list, &l);
        }
        keptListDraw(self->list);
        drawListBegin(&l);
        modelPose(&self->driverModel, self->anim, &cam->pos, &self->bodyMtx, &l,
                      drawBudgetPayCar(cam, &self->pos));
        drawListEnd(&l);
        if (self->driverList == -1) {
            keptListBegin(self->driverModel.listSize, &self->driverList, &l);
            modelFinish(&self->driverModel, &l);
            keptListEnd(self->driverList, &l);
        }
        keptListDraw(self->driverList);
    } else {
        keptListKeep(self->list);
        keptListKeep(self->driverList);
    }
}

/* @implements main:02030C44 ds hoverGetWheelHeight */
fx32 hoverGetWheelHeight(Hover *self) {
    return 0x2B8;
}

/* @implements main:02030C4C ds hoverGetWheelBone */
s32 hoverGetWheelBone(Hover *self, s32 wheel) {
    switch (wheel) {
    case 0:
        return 14;
    case 1:
        return 15;
    case 2:
        return 10;
    case 3:
        return 11;
    }
    return 11;
}

/* @implements main:02030C78 ds hoverMakeCamera */
void hoverMakeCamera(Hover *self, BOOL isNear) {
    s32 frames;
    void *cam;
    heapNameNext(0x18);
    frames = isNear ? 0xCD : 0;
    isNear = isNear ? 1 : 0;
    cam = objectNew(0x110);
    if (cam != NULL)
        cam = planeCameraInit(cam, self);
    cameraControlChange(gCameras, cam, isNear, frames, 0);
}

/* @implements main:02030CC8 ds hoverInitStats */
void hoverInitStats(Hover *self) {
    const RacerUpgrade *more = racerGetUpgrade(self, self->setup->upgrade);
    fx32 share;
    if (racerIsPlayer(self))
        share = FX_ONE;
    else
        share = trackSpeedFactor();
    self->topSpeed = FX_MulFunc(self->stats->topSpeed, more->topSpeed) + FX_MulFunc(self->stats->topSpeed, share);
    self->lowerSpeed = self->stats->lowerSpeed + (self->stats->lowerSpeed * more->lowerSpeed >> 12);
    self->turnRate = self->stats->turnRate + (self->stats->turnRate * more->turnRate >> 12);
    self->steerRate = self->stats->steer + (self->stats->steer * more->steer >> 12);
    if (racerIsMine(self) && gameOptions[2])
        self->upsideDown = TRUE;
}

/* @implements main:02030D7C ds hoverReset */
void hoverReset(Hover *self) {
    racerUpdate(self);
}

/* @implements main:02030D84 ds hoverMove */
void hoverMove(Hover *self) {
    hoverUpdateSpin(self);
    racerUpdateMotion(self);
    self->bodyMtx.m[3][1] += self->sway;
}

/* @implements main:02030DA8 ds hoverUpdateState */
void hoverUpdateState(Hover *self) {
    racerUpdateState(self);
}

/* @implements main:02030DB0 ds hoverDrive
   one frame: where it turns and leans, what the engine gives, and the velocity that comes of it */
void hoverDrive(Hover *self) {
    Vec sum, drag, brake, gravity, dir, push, hold, lift, flat;
    fx32 sin, sin2, ceiling;
    fx32 pull = 0;
    BOOL isPlayer;
    u32 isOnGround, mask;
    BOOL isFast, isNear, isHigh;
    BOOL rightTouches, leftTouches;
    fx32 flatSpeed, share, slide, rate, turn, along, speed, step, limit, c;

    if (!racerIsPlayer(self))
        isPlayer = TRUE;
    else
        isPlayer = FALSE;
    vecZero(&gravity);
    vecZero(&brake);
    vecZero(&dir);
    vecZero(&sum);
    vecZero(&drag);
    vecZero(&lift);
    vecZero(&hold);
    flat = self->velocity;
    flat.y = 0;
    flatSpeed = VEC_Mag(&flat);
    if (self->spinShare || self->bubbleTime) {
        self->accel = FALSE;
        self->brake = FALSE;
        self->drift = FALSE;
        self->left = FALSE;
        self->right = FALSE;
        self->noseDown = FALSE;
        self->noseUp = FALSE;
    }
    if (self->brakeTime > 0) {
        self->brakeTime--;
        self->brake = TRUE;
    }
    hoverUpdateBob(self);
    if (!(gHoverEngines.steepKnown & 1)) {
        gHoverSteep = FX_MulFunc(0x14000, 0x1800);
        gHoverEngines.steepKnown |= 1;
    }
    if (self->isUnderCeiling)
        self->noseUp = FALSE;
    self->travel = vecToUnit(&self->velocity, &dir);
    isOnGround = self->groundWheels | self->waterWheels;
    self->height = racerGetHeight(self, 0x1000, 0x4CD);
    isFast = self->travel >= FX_MulFunc(self->topSpeed, 0x800);
    isNear = TRUE;
    if (!self->waterWheels && self->height >= 0x99A)
        isNear = FALSE;
    if (isFast && isNear && isOnGround && !self->spinShare && !self->knockTime && (self->accel || self->boost))
        self->isHopping = TRUE;
    if (self->isHopping) {
        if (isOnGround)
            self->hopPitch = self->pitch;
        lift.x = 0;
        lift.y = 0x2C0;
        lift.z = 0;
        if ((!isOnGround && !isNear) || !isFast)
            self->isHopping = FALSE;
    }
    share = self->boost ? 0x99A : 0x1000;
    mask = self->groundWheels | self->waterWheels;
    rightTouches = (mask & 0xD) != 0;
    leftTouches = (mask & 0xE) != 0;
    slide = self->drift ? 0x2000 : 0x1000;
    rate = FX_MulFunc(self->steerRate, slide);
    if (self->knockTime)
        rate = FX_MulFunc(rate, 0xCD);
    self->steerStep = fxApproach(self->steerStep, rate, 0x333);
    turn = FX_MulFunc(share, FX_MulFunc(self->turnRate, slide));
    if (!self->spinShare) {
        BOOL leansLeft, leansRight;
        fx32 lean;
        if (!self->boostAside) {
            if (self->left || self->right) {
                Mtx33 m;
                Vec axis;
                if (!self->right)
                    turn = -turn;
                if (self->push < 0 && mask)
                    turn = -turn;
                self->turn = fxStep(self->turn, turn, self->steerStep);
                self->heading = (self->heading + self->turn) & RACER_ANGLE_MASK;
                axis.x = 0;
                axis.y = FX_ONE;
                axis.z = 0;
                c = fxSinCos(-self->turn, &sin);
                MTX_RotAxis33(&m, &axis, sin, c);
                MTX_MultVec33(&self->velocity, &m, &self->velocity);
            } else {
                self->turn = fxStep(self->turn, 0, 0x4CD);
            }
        } else {
            self->heading = angleLerp(self->heading, -self->boostWay.y, 0x1EC);
        }
        lean = self->drift ? ROLL_GREATEST : 0x20000;
        leansLeft = self->left && !rightTouches;
        leansRight = self->right && !leftTouches;
        if (!self->groundWheels && !self->waterWheels) {
            if (self->boostAside && self->boost)
                lean = 0;
            else if (!leansLeft)
                lean = leansRight ? -lean : 0;
            if (lean != self->rollTo || self->rollShare == 0) {
                self->rollTo = lean;
                self->rollFrom = self->roll;
                self->rollShare = 0;
            }
            self->roll = fxEaseOut(self->rollFrom, self->rollTo, self->rollShare);
            self->rollShare = fxClamp(self->rollShare + (self->rollTo == 0 ? 0x52 : 0xA4), 0, FX_ONE);
        } else {
            self->rollShare = 0;
        }
    }

    if (!self->waterWheels && !self->groundWheels) {
        fx32 steep = self->drift ? gHoverSteep : 0x14000;
        BOOL isHeld = (self->groundWheels || self->waterWheels) && !self->isHopping;
        BOOL goesDown = FALSE;
        BOOL isFree = !isHeld;
        BOOL goesUp;
        fx32 kept, to;
        if (isFree && (self->noseDown || self->knockTime))
            goesDown = TRUE;
        goesUp = isFree && self->noseUp && !self->brake && !self->knockTime;
        kept = self->isHopping ? self->hopPitch : 0;
        to = FX_MulFunc(share, steep);
        if (self->boostAside && self->boost)
            to = self->boostWay.x;
        else if (self->isUnderCeiling)
            to = FX_MulFunc(-gHoverSteep, 0xA66);
        else if (!goesUp) {
            if (goesDown)
                kept = -to;
            to = kept;
        }
        if (to != self->pitchTo || self->pitchShare == 0) {
            self->pitchTo = to;
            self->pitchFrom = self->pitch;
            self->pitchShare = 0;
        }
        if (!self->isHopping || self->pitchTo != 0) {
            fx32 slow;
            self->pitch = fxEaseOut(self->pitchFrom, self->pitchTo, self->pitchShare);
            slow = isPlayer ? 0xA4 : 0x25;
            if (sceneIsBoss(gLevel) && gRaceKind == 3)
                step = FX_MulFunc(0x148, self->balance->getPitchStep());
            else
                step = 0x7B;
            if (self->pitchTo == 0 && !self->hitBelow)
                step = slow;
            self->pitchShare = fxClamp(self->pitchShare + step, 0, FX_ONE);
        }
    } else {
        self->pitchShare = 0;
    }

    self->shakePitch = fxStep(self->shakePitch, flatSpeed < (isOnGround ? 0x400 : 0x1800) ? 0xF000 : 0, 0xC00);
    racerGetStream(self, &push);
    if (self->speed < 0x3000)
        racerGetWind(self, &hold);
    self->lastNose = self->nose;
    if (self->spinShare) {
        if (flatSpeed)
            vecScale(FX_Div(FX_ONE, flatSpeed), &flat, &flat);
        self->nose = flat;
    } else {
        fx32 slope, flatUp;
        BOOL isLevel, dives;
        self->nose.x = 0;
        self->nose.y = 0;
        self->nose.z = -0x1000;
        dives = FALSE;
        isLevel = TRUE;
        if (self->pitch < 0 && self->isHopping)
            dives = TRUE;
        if (!dives && !self->waterWheels)
            isLevel = FALSE;
        c = fxSinCos(isLevel ? 0 : self->pitch, &sin2);
        vecTurnX(&self->nose, &self->nose, sin2, c);
        c = fxSinCos(-self->heading, &sin2);
        vecTurnY(&self->nose, &self->nose, sin2, c);
        flatUp = FX_Sqrt(self->up.x * self->up.x + self->up.z * self->up.z) >> 6;
        slope = fxAtan2(self->up.y, flatUp);
        c = fxCos(slope);
        fxSin(slope);
        pull = c * 0xEF >> 12;
    }

    self->engineOff--;
    if (self->engineOff < 0)
        self->engineOff = 0;
    along = fxClamp(VEC_DotProduct(&self->lastNose, &dir), -0x1000, 0x1000);
    step = isOnGround ? 0x280 : 0x140;
    isHigh = FALSE;
    if (self->height > 0x800 && !isOnGround)
        isHigh = TRUE;
    {
        BOOL stalls = FALSE;
        BOOL climbs = FALSE;
        if (self->noseUp && isHigh)
            climbs = TRUE;
        if (climbs && self->pitch >= 0)
            stalls = TRUE;
        if (self->bubbleTime) {
            self->push = 0;
        } else if (self->accel && !self->engineOff && !self->brake && !stalls) {
            self->push = fxStep(self->push, self->topSpeed + self->boostTop, step);
        } else if (self->brake) {
            self->push = fxStep(self->push, isOnGround && self->brake ? -0x1300 : 0, FX_MulFunc(0x50, 0x2CCD));
        } else {
            if (self->noseUp) {
                if (along >= 0xB33)
                    self->push = fxStep(self->push, 0, 0x50);
                else
                    self->push = fxStep(self->push, 0, FX_MulFunc(0x50, 0x1666));
            }
            if (self->left || self->right)
                self->push = fxStep(self->push, 0, FX_MulFunc(0x50, self->drift ? 0x800 : 0x4CD));
            self->push = fxStep(self->push, 0, FX_MulFunc(0x50, 0xCCD));
        }
    }
    if (self->boost) {
        self->push += FX_MUL(self->boostSpeed, 0x1CCD);
        self->boostTop += 0x1800;
    } else {
        self->boostTop -= 0x150;
    }
    self->boostTop = fxClamp(self->boostTop, 0, 0x4500);
    if (self->push >= 0)
        self->push = fxClamp(self->push, 0, fxClamp(self->topSpeed + self->boostTop, 0, 0x9000));
    else
        self->push = fxClamp(self->push, -FX_MulFunc(self->topSpeed, 0x666), self->topSpeed + self->boostTop);
    if (self->height > 0x59A) {
        self->jetLength = fxStep(self->jetLength, JET_LONGEST, 0x29);
        self->jetScale = fxStep(self->jetScale, 0x148, 0x29);
    } else {
        self->jetLength = fxStep(self->jetLength, 0, 0x29);
        self->jetScale = fxStep(self->jetScale, 0x1EC, 0x29);
    }

    {
        Vec old = self->velocity;
        Vec *velocity;
        fx32 back;
        along = fxClamp(VEC_DotProduct(&self->lastNose, &dir), -0x1000, 0x1000);
        speed = self->push;
        self->isFloating = speed < 0x3700 || speed < 0 || along < 0 || self->isUnderCeiling;
        if (self->isFloating && !self->waterWheels && !self->bubbleTime) {
            if (!self->moved) {
                gravity.x = 0;
                gravity.y = isOnGround ? 0 : -0xEF;
                gravity.z = 0;
            } else if (isOnGround && self->travel < FX_MulFunc(self->topSpeed, 0x333)) {
                fx32 dot;
                gravity.x = 0;
                gravity.y = -pull;
                gravity.z = 0;
                dot = VEC_DotProduct(&gravity, &self->up);
                gravity.x = (fx32) (((s64) (gravity.x << 12) - (s64) self->up.x * dot) >> 12);
                gravity.y = (fx32) (((s64) (gravity.y << 12) - (s64) self->up.y * dot) >> 12);
                gravity.z = (fx32) (((s64) (gravity.z << 12) - (s64) self->up.z * dot) >> 12);
            } else if (!isOnGround) {
                gravity.x = 0;
                gravity.y = -0xEF;
                gravity.z = 0;
            }
        } else if (self->waterWheels && self->wheelsOnWater != 4) {
            gravity.x = 0;
            gravity.y = -0xEF;
            gravity.z = 0;
        }
        back = FX_MulFunc(speed, 0xC00);
        if (along > 0x800)
            vecScale(-back, &self->lastNose, &brake);
        if (along <= 0 && speed < 0 && self->speed > 0x1300)
            speed = 0;
        if (self->engineOff)
            speed = 0;
        vecScale(speed, &self->nose, &sum);
        vecScale(0x20, &dir, &drag);
        if (!self->wheelsOnGround)
            drag.y = 0;
        VEC_Add(&sum, &gravity, &sum);
        VEC_Add(&sum, &push, &sum);
        VEC_Add(&sum, &hold, &sum);
        VEC_Add(&sum, &lift, &sum);
        VEC_Add(&sum, &old, &old);
        velocity = &self->velocity;
        velocity->x = drag.x + (old.x + brake.x);
        if ((old.x ^ velocity->x) < 0)
            velocity->x = 0;
        velocity->y = drag.y + (old.y + brake.y);
        velocity->z = drag.z + (old.z + brake.z);
        if ((old.z ^ velocity->z) < 0)
            velocity->z = 0;
    }
    if (self->boostAside) {
        self->velocity.x = 0;
        self->velocity.y = 0;
        self->velocity.z = 0;
    }
    self->travel = VEC_Mag(&self->velocity);
    self->isUnderCeiling = FALSE;
    if (racerFindWater(self, &ceiling)) {
        fx32 gap = ceiling - self->pos.y;
        if (gap < 0)
            self->isUnderCeiling = TRUE;
        else if (gap < 0x1800 && self->velocity.y > 0) {
            fx32 part = fxClamp(gap, 0, 0x1800) / 0x1800;     /* 0 below the whole: it stops at once */
            self->velocity.y = FX_MulFunc(part, self->velocity.y);
        }
    }
    limit = fxAbs(self->push);
    if (self->isSliding && !self->bubbleTime) {
        if (self->travel > limit && (isOnGround || along > 0xB33)) {
            if ((self->velocity.y <= 0 && self->isFloating) || (self->isHopping && self->waterWheels)) {
                Vec a = self->velocity;
                fx32 y = a.y;
                a.y = 0;
                if (!vecIsZero(&a)) {
                    VEC_Normalize(&a, &a);
                    vecScale(limit, &a, &a);
                }
                a.y = y;
                self->velocity = a;
                self->velocity.y = fxClamp(self->velocity.y, -0x2500, FX32_MAX);
            } else {
                VEC_Normalize(&self->velocity, &dir);
                vecScale(limit, &dir, &self->velocity);
                self->travel = limit;
            }
        }
    } else if (along > 0xB33 || isOnGround) {
        Vec b = self->velocity;
        b.y = 0;
        self->push = VEC_Mag(&b);
        self->isSliding = TRUE;
    }
    if (self->waterWheels && !self->lastWaterWheels) {
        for (s32 i = 0; i < 4; i++)
            self->wheelFall[i] += self->velocity.y;
        self->velocity.y = 0;
    }
    self->speed = self->travel;
    self->sideSpeed = VEC_DotProduct(&self->nose, &dir);
    self->oldPos = self->pos;
    self->rollPart = fxClamp(FX_Div(self->roll, ROLL_GREATEST), -0x1000, 0x1000);
}

/* @implements main:02031C44 ds hoverGetSkidKind */
s32 hoverGetSkidKind(Hover *self) {
    return 0;
}

/* @implements main:02031C48 ds hoverUpdateSound
   the engine sounds higher with the speed and lower while it leans or climbs */
void hoverUpdateSound(Hover *self) {
    s32 volume;
    fx32 pitch;
    if (self->engine < 0) {
        if (++gHoverEngines.last == 3)
            gHoverEngines.last = 1;
        if (racerIsMine(self))
            self->engine = 0;
        else
            self->engine = gHoverEngines.last;
    }
    if (self->soundOn) {
        Vec ear, right;
        s32 player;
        volume = 0x50A;
        soundGetListener(&ear, &right);
        player = self->id;
        if (player != playersGetLocal() || raceIsOver) {
            fx32 range = FX_MulFunc(0xB000, 0xB000);
            volume = FX_MulFunc(soundGetVolumeAt(0x50A, &self->pos, &ear, range, FX_Div(FX_ONE, range)),
                                gHoverVolume[self->engine]);
        }
        if (!soundIsPlaying(self->engineSound))
            self->engineSound = 0;
        if (!self->engineSound)
            self->engineSound = soundPlaySimple(gHoverSounds[self->engine], 0x50A, 0x7F, 0);
        pitch = 0;
        if (self->engineSound) {
            Vec v = self->velocity;
            fx32 speed, byRoll, byPitch;
            v.y = 0;
            speed = VEC_Mag(&v);
            if (speed >= 0)
                pitch = FX_MulFunc(FX_Div(speed, self->topSpeed), gHoverPitchBySpeed[self->engine]);
            byRoll = FX_MulFunc(0x333, fxClamp(FX_Div(ABS(self->roll), 0x20000), 0, FX_ONE));
            byPitch = fxClamp(FX_Div(ABS(self->pitch), 0x14000), 0, FX_ONE);
            if (self->pitch > 0)
                byPitch = -byPitch;
            pitch -= byRoll + FX_MulFunc(0x333, byPitch);
        }
        self->enginePitch = fxStep(self->enginePitch, pitch, 0x50);
        soundSetPitch(self->engineSound, self->enginePitch);
        soundSetVolume(self->engineSound, volume);
    } else if (self->engineSound) {
        soundStop(self->engineSound);
        self->engineSound = 0;
    }
}

/* @implements main:02031E2C ds hoverHit */
void hoverHit(Hover *self, ObjectContact *contact) {
    racerHandleHit(self, contact);
}

/* @implements main:02031E34 ds hoverIsOnGround */
BOOL hoverIsOnGround(Hover *self) {
    BOOL isOn = FALSE;
    if (self->groundWheels || self->waterWheels)
        isOn = TRUE;
    return isOn;
}

/* @implements main:02031E50 ds hoverFitGround
   how it lies on ground with this normal, seen in the direction it goes */
void hoverFitGround(Hover *self, const Vec *normal, fx32 heading, fx32 *pitch, fx32 *roll) {
    Vec v;
    fx32 sin;
    fx32 c = fxSinCos(heading, &sin);
    vecTurnY(normal, &v, sin, c);
    if (self->waterWheels | self->groundWheels) {
        *pitch = fxAtan2(v.z, v.y);
        c = fxSinCos(-*pitch, &sin);
        vecTurnX(&v, &v, sin, c);
        *roll = -fxAtan2(v.x, v.y);
    }
}

/* @implements main:02031EB0 ds hoverStop */
void hoverStop(Hover *self) {
    self->velocity.x = 0;
    self->velocity.y = 0;
    self->velocity.z = 0;
    self->push = 0;
}

/* @implements main:02031ECC ds hoverDrawFlame */
void hoverDrawFlame(Hover *self, Camera *cam, GXDLInfo *l) {
    SpriteBase base;
    SpritePart part;
    SpritePicture picture;
    s32 light;
    base.rot = self->rot;
    base.scale = self->scale.x;
    base.pos = self->pos;
    spriteBaseSet(cam, &base, &cam->pos, 3);
    part.frame = 0;
    part.turn.y = 0x666;
    part.turn.x = 0x40000;
    part.turn.z = FX_ONE;
    if (self->scale.y != self->scale.x)
        part.turn.z = FX_Div(self->scale.y, self->scale.x);
    modelGetPointAt(&self->bodyModel, 2, &self->bodyMtx, &part.pos);
    spritePartSet(&base, &part, 3);
    if (!freezeIsOn()) {
        self->flameFrame++;
        if (self->flameFrame > 2)
            self->flameFrame = 0;
    }
    part.frame += self->flameFrame << 4;
    textureAnimShow(&self->flame, &picture, part.frame, cam, &part.pos, self->id + 1);
    light = FX_MulFunc(0x1F, self->light);
    pictureDrawSquare(&part.mtx, l, &picture, light | light << 5 | light << 10);
}

/* @implements main:02031FB0 ds hoverDrawJets
   the two flames below it, which are drawn out the longer the higher it is */
void hoverDrawJets(Hover *self, Camera *cam, GXDLInfo *l) {
    SpriteBase base;
    SpritePart part;
    Vec down;
    SpritePicture picture;
    s32 bones[2];
    base.rot = self->rot;
    base.scale = self->scale.x;
    placedGetPos(self, &base.pos.x, &base.pos.y, &base.pos.z);
    spriteBaseSet(cam, &base, &cam->pos, 3);
    part.frame = 0;
    part.turn.y = self->jetScale;
    part.turn.x = 0;
    part.turn.z = FX_ONE;
    if (self->scale.y != self->scale.x)
        part.turn.z = FX_Div(self->scale.y, self->scale.x);
    bones[0] = gHoverConstants[12];
    bones[1] = gHoverConstants[13];
    for (s32 i = 0; i < 2; i++) {
        s32 light;
        modelGetPointAt(&self->bodyModel, bones[i], &self->bodyMtx, &part.pos);
        mtxScaledY(self->jetLength, &self->bodyMtx, &down);
        VEC_Add(&part.pos, &down, &part.pos);
        spritePartSet(&base, &part, 3);
        textureAnimShow(&self->jet[i], &picture, part.frame, cam, &part.pos, self->id + 1);
        light = FX_MulFunc(0x1F, self->light);
        pictureDrawSquare(&part.mtx, l, &picture, light | light << 5 | light << 10);
    }
}

/* @implements main:020320B0 ds hoverThrow */
void hoverThrow(Hover *self) {
    racerSlowDown(self);
    self->spinOut(0);
}

/* @implements main:020320C4 ds hoverSpinOnce */
void hoverSpinOnce(Hover *self) {
    if (!self->spinShare)
        self->spinShare = 1;
}

/* @implements main:020320D4 ds hoverUpdateSpin
   the spin takes 25 frames; the engine comes back when it is over and the push is gone */
void hoverUpdateSpin(Hover *self) {
    if (self->spinShare) {
        if (self->spinShare != FX_ONE) {
            fx32 old = self->spinAngle;
            self->spinShare += 0xA4;
            if (self->spinShare >= FX_ONE) {
                self->spinAngle = 0x100000;
                self->spinShare = FX_ONE;
            }
            self->spinAngle = fxEaseOut(0, 0x100000, self->spinShare);
            old = self->spinAngle - old;
            self->heading -= old;
        }
        self->push = fxStep(self->push, 0, 0x160);
        if (self->spinShare == FX_ONE && self->push == 0) {
            self->spinAngle = 0;
            self->spinShare = 0;
        }
    }
}

/* @implements main:02032160 ds hoverGetWheelSpan */
void hoverGetWheelSpan(Hover *self, const Vec *wheels, Vec *front, Vec *back) {
    VEC_Subtract(&wheels[1], &wheels[0], front);
    VEC_Subtract(&wheels[2], &wheels[3], back);
}

/* @implements main:02032180 ds hoverGetWheelSpan2 */
void hoverGetWheelSpan2(Hover *self, const Vec *wheels, Vec *front, Vec *back) {
    VEC_Subtract(&wheels[1], &wheels[0], front);
    VEC_Subtract(&wheels[2], &wheels[3], back);
}

/* @implements main:020321A0 ds hoverUpdateWheelFall
   how fast each corner falls, by the corners that touch: the far ones go on falling, so that it tips over.
   With three of them the second takes its value by the fourth. */
void hoverUpdateWheelFall(Hover *self, Vec *wheels, fx32 *fall, fx32 rise, fx32 drop) {
    u32 mask = self->groundWheels | self->waterWheels;
    u32 count = 0;
    u32 front, back;
    back = mask & 0xC;
    front = mask & 3;
    for (s32 i = 0; i < 4; i++) {
        if (mask & 1 << i)
            count++;
    }
    if (hoverIsOnGround(self)) {
        if (self->isHopping) {
            rise = FX_MulFunc(rise, 0x548);
            drop = FX_MulFunc(drop, 0x548);
        }
        if (!self->wheelsOnWater) {
            switch (count) {
            case 0:
                break;
            case 1:
                if (back) {
                    if (mask & 4) {
                        fall[3] += rise;
                        fall[2] = drop;
                    } else {
                        fall[2] += rise;
                        fall[3] = drop;
                    }
                    fall[0] += rise;
                    fall[1] += rise;
                } else {
                    fall[2] += rise;
                    fall[3] += rise;
                    if (mask & 1) {
                        fall[1] += rise;
                        fall[0] = drop;
                    } else {
                        fall[0] += rise;
                        fall[1] = drop;
                    }
                }
                break;
            case 2:
                if (back == 0xC || front == 3) {
                    fall[2] = drop;
                    fall[3] = drop;
                    fall[0] = drop;
                    fall[1] = drop;
                } else {
                    if (mask & 4) {
                        fall[2] = drop;
                        fall[3] += rise;
                    } else {
                        fall[2] += rise;
                        fall[3] = drop;
                    }
                    if (mask & 1) {
                        fall[1] += rise;
                        fall[0] = drop;
                    } else {
                        fall[0] += rise;
                        fall[1] = drop;
                    }
                }
                break;
            case 3:
                if (back == 0xC) {
                    fall[2] = drop;
                    fall[3] = drop;
                    fall[0] = drop;
                    fall[1] = drop;
                } else {
                    if (mask & 4)
                        fall[2] = drop;
                    else
                        fall[2] = rise;
                    if (mask & 8)
                        fall[3] = drop;
                    else
                        fall[3] = rise;
                    if (mask & 1)
                        fall[0] = drop;
                    else
                        fall[0] = rise;
                    if (mask & 8)
                        fall[1] = drop;
                    else
                        fall[1] = rise;
                }
                break;
            case 4:
                for (s32 i = 0; i < 4; i++)
                    fall[i] = drop;
                break;
            }
        } else {
            s32 bits[4] = { 1, 2, 4, 8 };
            for (s32 i = 0; i < 4; i++) {
                if (!(self->groundWheels & bits[i]))
                    self->dropWheel(wheels, fall, i);
                else
                    fall[i] = fxApproach(fall[i], 0, 0x400);
            }
        }
    } else {
        for (s32 i = 0; i < 4; i++)
            fall[i] = fxApproach(fall[i], 0, 0x400);
    }
}

/* @implements main:020323B8 ds hoverGetSurfaceTest */
void *hoverGetSurfaceTest(Hover *self) {
    return surfaceTestPlane;
}

/* @implements main:020323C0 ds hoverHitWall
   what is left of a step that ends at a wall: with the nose into it the hovercraft is thrown back and its engine
   stands still for a while, otherwise it slides along */
void hoverHitWall(Hover *self, const Vec *normal, const Vec *step, const Vec *from, Vec *velocity, Vec *to,
                  const Vec *dir, fx64c share) {
    Vec rest, unit, back;
    vecToUnit(velocity, &unit);
    VEC_DotProduct(dir, normal);
    self->hitBelow = vecLongestAxis(normal) == 1 && normal->y < 0;
    rest.x = FX_Mul32x64c(step->x, share);
    rest.y = FX_Mul32x64c(step->y, share);
    rest.z = FX_Mul32x64c(step->z, share);
    VEC_MultAdd((fx32) (0LL - VEC_DotProduct(&rest, normal)), normal, &rest, &rest);
    vecShiftRight(&rest, &rest, 4);
    if (!self->inChute) {
        if (VEC_DotProduct(dir, normal) < -0x800 && !self->hitBelow) {
            self->isSliding = FALSE;
            self->engineOff = 20;
            self->push = 0;
            velocity->x = step->x;
            velocity->y = step->y;
            velocity->z = step->z;
            vecReflect(normal, velocity, 0x8CD);
            if (vecToUnit(velocity, &back) < 0x1200)
                vecScale(0x1200, &back, velocity);
        } else {
            VEC_MultAdd((fx32) (0LL - VEC_DotProduct(velocity, normal)), normal, velocity, velocity);
            if (!self->hitBelow)
                vecScale(0xD1F, velocity, velocity);
        }
        if (!vecIsZero(dir)) {
            if (!self->hitBelow) {
                fx32 angle = fxAtan2(-dir->x, -dir->z);
                if (-angleWay(angle, fxAtan2(-velocity->x, -velocity->z)) >= 0)
                    self->turnLeft = 0xC000;
                else
                    self->turnLeft = -0xC000;
            }
            if (!self->wheelsOnGround && !self->wheelsOnWater) {
                fx32 flat = FX_Sqrt(FX_MUL(dir->x, dir->x) + FX_MUL(dir->z, dir->z));
                fx32 newFlat = FX_Sqrt(FX_MUL(velocity->x, velocity->x) + FX_MUL(velocity->z, velocity->z));
                fx32 angle = fxAtan2(dir->y, flat);
                if (angleWay(angle, fxAtan2(velocity->y, newFlat)) >= 0)
                    self->pitchLeft = 0x1A000;
                else
                    self->pitchLeft = -0x1A000;
            }
        }
    }
    VEC_Add(from, &rest, to);
}

/* @implements main:02032624 ds hoverSpinOut */
void hoverSpinOut(Hover *self, s32 x) {
    self->knockTime = 30;
    if (playersGetLocal() == objectGetId(self))
        rumbleStartHard(0x4CD, 1);
}

/* @implements main:02032648 ds hoverUpdateKnock
   thrown up by a hit it dives, and spins as soon as it touches something */
void hoverUpdateKnock(Hover *self) {
    if (self->knockTime) {
        self->knockTime--;
        if (self->waterWheels | self->groundWheels) {
            self->knockTime = 0;
            hoverSpinOnce(self);
        }
    }
}

/* @implements main:02032674 ds hoverSteerTo
   presses the buttons for the computer: towards the place, within the height of the way, and backwards for a while
   when it has been stuck */
void hoverSteerTo(Hover *self, const Vec *to) {
    Vec way;
    fx32 angle, high, size, low, off;
    fx32 heading;
    VEC_Subtract(to, &self->pos, &way);
    heading = self->heading;
    angle = (fxAtan2(way.x, -way.z) & RACER_ANGLE_MASK) - heading;
    angle = angle << 12 >> 12;
    size = ABS(angle);
    if (size > 0x5000) {
        if (size > 0x17000)
            self->drift = TRUE;
        if (angle < 0)
            self->left = TRUE;
        else if (angle >= 0)
            self->right = TRUE;
    }
    high = self->pathNode->y + FX_MulFunc(self->pathNode->size, 0x800);
    low = FX_MulFunc(self->pathNode->size, 0x800);
    low = self->pathNode->y - low;
    off = 0;
    if (self->pos.y > high + 0x4CD) {
        off = self->pos.y - high;
        self->noseDown = TRUE;
    } else if (self->pos.y < low - 0x4CD) {
        off = low - self->pos.y;
        self->noseUp = TRUE;
    }
    if (off && off > 0x3800)
        self->drift = TRUE;
    if (self->stuckTime <= 300) {
        fx32 limit = FX_MulFunc(FX_MulFunc(FX_INT(self->pathNode->speed), 0x10), self->topSpeed);
        if (self->travel > limit && self->pathNode->speed != 0xFF) {
            self->brake = TRUE;
            return;
        }
        self->accel = TRUE;
        if (self->wheelsOnGround && size > 0x30000)
            self->accel = FALSE;
    } else {
        self->brake = TRUE;
        self->reverseTime++;
        if (self->reverseTime > 140) {
            self->reverseTime = 0;
            self->stuckTime = 0;
        }
    }
}

/* @implements main:02032804 ds hoverUpdateWakes
   the two lines of spray behind the player of this machine */
void hoverUpdateWakes(Hover *self) {
    if (racerIsMine(self)) {
        Vec flat = self->velocity;
        Vec up, place;
        flat.y = 0;
        if (self->wheelsOnGround || VEC_Mag(&flat) < 0x1800) {
            markTrailCut(&self->wake[0].mark);
            markTrailCut(&self->wake[1].mark);
        }
        up.y = FX_ONE;
        up.x = 0;
        up.z = 0;
        for (s32 i = 0; i < 2; i++) {
            modelGetPointAt(&self->bodyModel, i == 0 ? 13 : 12, &self->bodyMtx, &place);
            ribbonAdd(&self->wake[i], &place, &up, self->drift && (self->left || self->right));
        }
    }
}

/* @implements main:020328D0 ds hoverUpdateEffects */
void hoverUpdateEffects(Hover *self) {
    racerUpdateFlame(self);
    hoverUpdateWakes(self);
}

/* @implements main:020328E0 ds hoverNothing */
void hoverNothing(Hover *self) {
}

/* @implements main:020328E4 ds hoverUpdateWeight
   it pushes others the harder the faster it is */
void hoverUpdateWeight(Hover *self) {
    if (self->speed) {
        fx32 share = fxClamp(FX_Div(self->speed, self->topSpeed), 0, FX_ONE);
        self->body.weight = self->stats->bodyReach + share;
    } else {
        self->body.weight = self->stats->bodyReach;
    }
}

/* @implements main:02032928 ds hoverGetSteerFrame */
fx32 hoverGetSteerFrame(Hover *self, void *anim) {
    s32 last = animStateGetFrames(anim) - 1;
    if (last < 0)
        last = 0;
    return FX_MulFunc(fxClamp(FX_Div(self->roll + ROLL_GREATEST, 2 * ROLL_GREATEST), 0, FX_ONE), last << 12);
}

/* @implements main:02032960 ds hoverNothing2 */
void hoverNothing2(Hover *self) {
}

/* @implements main:02032964 ds hoverNothing3 */
void hoverNothing3(Hover *self) {
}

/* @implements main:02032968 ds hoverUpdateBob
   while nothing touches it, it goes up and down and sways, by an amount that changes at random */
void hoverUpdateBob(Hover *self) {
    if (!self->groundWheels && !self->waterWheels && (self->isBobbing || self->bobPhase == 0)) {
        self->isBobbing = TRUE;
        self->bobPhase += self->bobRate;
        if (self->bobPhase >= 0x100000)
            self->bobPhase = 0;
        if (!(gFrame & 0x1F)) {
            if (self->left || self->right)
                self->bobSizeTo = RANDOM(0x2400) + 0x800;
            else
                self->bobSizeTo = RANDOM(0x1400) + 0x400;
        }
        if (!(gFrame & 0x3F))
            self->bobRate = RANDOM(0x5000) + 0x8000;
        self->bobSize = fxApproach(self->bobSize, self->bobSizeTo, 0x333);
        self->shakeRoll = FX_MulFunc(fxSin(self->bobPhase), self->bobSize);
    } else {
        self->isBobbing = FALSE;
        self->shakeRoll = fxApproach(self->shakeRoll, 0, 0x4CD);
        self->bobPhase = self->shakeRoll;
    }
    if (!self->groundWheels && !self->waterWheels && (self->isSwaying || self->sway == 0)) {
        fx32 part, sign;
        self->isSwaying = TRUE;
        self->swayPhase += self->swayRate;
        if (self->swayPhase >= 0x100000)
            self->swayPhase = 0;
        if (!(gFrame & 0x1F))
            self->swaySizeTo = 0x52;
        if (!(gFrame & 0x3F))
            self->swayRate = RANDOM(0xA000) + 0x4000;
        part = self->rollPart;
        sign = part >> 31;
        self->swaySize = fxApproach(self->swaySize, self->swaySizeTo, 0x4CD);
        self->sway = FX_MulFunc(fxSin(self->swayPhase), FX_MulFunc(self->swaySize, FX_ONE - ((part ^ sign) - sign)));
    } else {
        self->isSwaying = FALSE;
        self->sway = fxApproach(self->sway, 0, 0x4CD);
    }
}

/* @implements main:02032BF0 ds hoverUpdateBonus */
void hoverUpdateBonus(Hover *self) {
    self->topSpeedBonus = self->slip * 0x1000 >> 12;
    self->powerBonus = self->slip * 0x200 >> 12;
}

/* @implements main:02032C10 ds hoverSetTopSpeed */
void hoverSetTopSpeed(Hover *self, fx32 speed) {
    self->topSpeed = speed;
}

/* @implements main:02032C18 ds hoverTurnAround
   the driver is told that he goes the wrong way, and brakes */
void hoverTurnAround(Hover *self) {
    ((CourseObjectOfRacer *) objectListMakeOwn(gObjects, 0x159, 4, self->pos.x, self->pos.y + 0x333, self->pos.z))->racer =
        self;
    self->brakeTime = 50;
}

/* @implements main:02032C54 ds hoverGetBodyRadius */
fx32 hoverGetBodyRadius(Hover *self) {
    return 0x800;
}

/* @implements main:02032C5C ds hoverGetFrontRadius */
fx32 hoverGetFrontRadius(Hover *self) {
    return 0xA66;
}

/* @implements main:02032C64 ds hoverGetBackRadius */
fx32 hoverGetBackRadius(Hover *self) {
    return 0x666;
}

/* @implements main:02032C6C ds hoverGetWallRadius */
fx32 hoverGetWallRadius(Hover *self) {
    return 0xA66;
}

/* @implements main:02032C74 ds hoverGetLastWay */
s32 hoverGetLastWay(Hover *self) {
    return 200;
}

/* @implements main:02032C78 ds hoverGetFirstWay */
s32 hoverGetFirstWay(Hover *self) {
    return 100;
}

/* @implements main:02032C7C ds hoverGetPush */
fx32 hoverGetPush(Hover *self) {
    return self->push;
}

/* @implements main:02032C88 ds hoverSetPush */
void hoverSetPush(Hover *self, fx32 push) {
    self->push = push;
}

/* @implements main:02032C94 ds hoverDrawThunk
   called with the second table's part of the object */
asm void hoverDrawThunk(void) {
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =hoverDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
