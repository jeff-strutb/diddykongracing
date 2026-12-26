/* ballPuzzle.cpp: the puzzle with the large ball in a cave of the island. The player taps the ball, the camera goes above
   the field, and each flick of the stylus sends the ball rolling; it has to come past the edge at the far end. From there
   it follows a path to its place, and the balloon on it rises. */
#include "ds.h"
#include "nitro.h"
#include "hub.h"

/* how far the puzzle is */
enum { BALL_WAITS, BALL_ROLLS, BALL_TO_PATH, BALL_ON_PATH, BALL_THERE, BALL_SOLVED };

#define FLAG_PUZZLE_DONE 0x40000
#define FIELD_X_MIN ((fx32) 0xFFFCF4CD)
#define FIELD_Z_END ((fx32) 0xFFFD0CCD)
#define KIND_EXPLOSION 0x5C

struct BallPuzzle : HubObject {
    u8 model[0x24];                     /* 078 */
    u8 anim[0xB8];                      /* 09C */
    Mtx43 mtx;                          /* 154 */
    u8 pad184[0x6C];
    fx32 reach;                         /* 1F0: from how far it can be touched */
    fx32 boxX, boxY, boxZ;              /* 1F4 */
    u8 pad200[0x10];
    fx32 touchWidth, touchHeight;       /* 210 */
    u8 pad218[4];
    u8 objects[0x38];                   /* 21C: those of the puzzle's screen */
    HubKeys keys;                       /* 254 */
    HubBackButton *back;                /* 268 */
    PuzzlePrize *prize;                 /* 26C */
    s32 clearedAtStart;                 /* 270: set to 0 and not looked at in the code of the puzzle */
    HubCamera *oldCamera;               /* 274 */
    s32 rollSound;                      /* 278 */
    u8 done;                            /* 27C */
    u8 isTouched;                       /* 27D */
    u8 shown;                           /* 27E */
    u8 toStart;                         /* 27F */
    fx32 firstReach;                    /* 280 */
    s32 camera;                         /* 284: its number */
    Vec home;                           /* 288 */
    fx32 speedX, speedZ;                /* 294 */
    s32 stylusX, stylusY;               /* 29C: where the flick began */
    s32 timer;                          /* 2A4 */
    s32 frames;                         /* 2A8: since it is solved */
    s32 stage;                          /* 2AC */
    HubPath path;                       /* 2B0 */
    fx32 distance;                      /* 2E4 */
    Vec from, to;                       /* 2E8: on the way to the path */
    fx32 part;                          /* 300 */
    fx32 slope;                         /* 304: how much the path goes down, as speed */
    fx32 height;                        /* 308 */
    HubHitBox hitBox;                   /* 30C */
    s32 hitKind;                        /* 33C: the kind of the hit box: 12 while it is rolled, else B */

    void ballPuzzleStateEnter();
    void ballPuzzleStateFirst();
    void ballPuzzleStateFlick();
    void ballPuzzleStateGiveBack();
    void ballPuzzleStateGone();
    void ballPuzzleStateLeave();
    void ballPuzzleStateNone();
    void ballPuzzleStatePutBack();
    void ballPuzzleStateReady();
    void ballPuzzleStateSolved();
    void ballPuzzleStateToPath();
    void ballPuzzleStateWait();
};

/* the button that leaves the puzzle, for its state */
struct CornerButton : HubObject {
    void cornerButtonSlideOut();
};

extern "C" {

extern u8 vtBallPuzzle[];
extern u8 vtBallPuzzlePart[];
/* The states the ball is compared with or put into, one constant for each place that names one. */
typedef void (BallPuzzle::*BallPuzzleState)();
typedef void (CornerButton::*CornerButtonState)();
extern const CornerButtonState ballBackButtonOut;
extern const BallPuzzleState ballGivenBackNone, ballAtHomeLeave, ballNoStepGiveBack, ballVanishedLeave, ballTooSlowReady,
    ballLeftGiveBack, ballTouchedFlick, ballFirstTouchedReady, ballThereIsNone,
    ballEnteredFirst, ballSolvedLeave, ballHitIsSolved, ballPutBackWait, ballHitIsNone,
    ballCameraIsFlick, ballCameraIsReady, ballFlickedReady, ballOutToPath, ballRollIsFlick,
    ballRollIsReady, ballThereSolved, ballGivenUpPutBack, ballTouchIsReady, ballTouchIsFirst,
    ballTouchedEnter, ballTouchIsWait, ballStartWait, ballDoneGone;
const BallPuzzleState ballStartWait = &BallPuzzle::ballPuzzleStateWait;
const BallPuzzleState ballTouchIsWait = &BallPuzzle::ballPuzzleStateWait;
const BallPuzzleState ballTouchedEnter = &BallPuzzle::ballPuzzleStateEnter;
const BallPuzzleState ballTouchIsFirst = &BallPuzzle::ballPuzzleStateFirst;
const BallPuzzleState ballTouchIsReady = &BallPuzzle::ballPuzzleStateReady;
const BallPuzzleState ballGivenUpPutBack = &BallPuzzle::ballPuzzleStatePutBack;
const BallPuzzleState ballThereSolved = &BallPuzzle::ballPuzzleStateSolved;
const BallPuzzleState ballRollIsReady = &BallPuzzle::ballPuzzleStateReady;
const BallPuzzleState ballRollIsFlick = &BallPuzzle::ballPuzzleStateFlick;
const BallPuzzleState ballOutToPath = &BallPuzzle::ballPuzzleStateToPath;
const BallPuzzleState ballFlickedReady = &BallPuzzle::ballPuzzleStateReady;
const BallPuzzleState ballCameraIsReady = &BallPuzzle::ballPuzzleStateReady;
const BallPuzzleState ballCameraIsFlick = &BallPuzzle::ballPuzzleStateFlick;
const BallPuzzleState ballHitIsNone = &BallPuzzle::ballPuzzleStateNone;
const BallPuzzleState ballPutBackWait = &BallPuzzle::ballPuzzleStateWait;
const BallPuzzleState ballHitIsSolved = &BallPuzzle::ballPuzzleStateSolved;
const BallPuzzleState ballSolvedLeave = &BallPuzzle::ballPuzzleStateLeave;
const BallPuzzleState ballEnteredFirst = &BallPuzzle::ballPuzzleStateFirst;
const BallPuzzleState ballThereIsNone = &BallPuzzle::ballPuzzleStateNone;
const BallPuzzleState ballFirstTouchedReady = &BallPuzzle::ballPuzzleStateReady;
const BallPuzzleState ballTouchedFlick = &BallPuzzle::ballPuzzleStateFlick;
const BallPuzzleState ballLeftGiveBack = &BallPuzzle::ballPuzzleStateGiveBack;
const BallPuzzleState ballTooSlowReady = &BallPuzzle::ballPuzzleStateReady;
const CornerButtonState ballBackButtonOut = &CornerButton::cornerButtonSlideOut;
const BallPuzzleState ballVanishedLeave = &BallPuzzle::ballPuzzleStateLeave;
const BallPuzzleState ballNoStepGiveBack = &BallPuzzle::ballPuzzleStateGiveBack;
const BallPuzzleState ballAtHomeLeave = &BallPuzzle::ballPuzzleStateLeave;
const BallPuzzleState ballGivenBackNone = &BallPuzzle::ballPuzzleStateNone;
const BallPuzzleState ballDoneGone = &BallPuzzle::ballPuzzleStateGone;
extern const fx32 ballFieldRows[2];                    /* the rows of the field, by z, from the far one */
extern const Vec ballPuzzleUp;                        /* straight up */
extern const fx32 ballFieldColumns[3];                    /* its columns, by x */
extern const s32 ballFieldCameras[6];                   /* the camera of each part of the field */

void ballPuzzleStopSound(BallPuzzle *self);
void ballPuzzleRoll(BallPuzzle *self);
void ballPuzzleFollow(BallPuzzle *self);
void ballPuzzlePlacePrize(BallPuzzle *self);
void ballPuzzleChooseCamera(BallPuzzle *self);
void ballPuzzleDraw(BallPuzzle *self, HubCamera *view);

static inline BallPuzzleState ballPuzzleState(BallPuzzle *self)
{
    return (BallPuzzleState) self->state;
}

static inline s32 distanceFromZero(s32 x)
{
    s32 sign = x >> 31;

    return (x ^ sign) - sign;
}

static inline void *followCameraNew(s32 number, void *target)
{
    void *camera = objectNew(0x94);

    if (camera != NULL) {
        camera = pointObjectCameraInit(camera, number, gSetups, target);
    }
    return camera;
}

/* @implements ov1:020E5F60 ds ballPuzzleDestroy */
BallPuzzle *ballPuzzleDestroy(BallPuzzle *self)
{
    *(void **) self = vtBallPuzzle;
    self->vt2 = vtBallPuzzlePart;
    colliderListTake(gColliders, &self->hitBox);
    padRemoveUser(gPad, &self->keys);
    objectListEmpty(self->objects);
    modelDestroy(self->model);
    splineDestroy(&self->path);
    objectListDestroy(self->objects);
    touchModelDestroy2(self);
    return self;
}

/* @implements ov1:020E5FC8 ds ballPuzzleDelete */
BallPuzzle *ballPuzzleDelete(BallPuzzle *self)
{
    *(void **) self = vtBallPuzzle;
    self->vt2 = vtBallPuzzlePart;
    colliderListTake(gColliders, &self->hitBox);
    padRemoveUser(gPad, &self->keys);
    objectListEmpty(self->objects);
    modelDestroy(self->model);
    splineDestroy(&self->path);
    objectListDestroy(self->objects);
    touchModelDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020E6034 ds ballPuzzleStart */
void ballPuzzleStart(BallPuzzle *self)
{
    self->boxX = 0x6000;
    self->boxY = 0x6000;
    self->boxZ = 0x6000;
    solidObjectSetBox(self, &self->pos, 0x6000, 0x6000, 0x6000);
    touchModelStart(self);
    self->touchWidth = 0x400;
    self->touchHeight = 0xC00;
    self->firstReach = self->reach;
    modelLoad(self->model, 0xC2A);
    animPlayerInit(self->anim);
    animPlayerStartFile(self->anim, 0xC2B, 0, 0, 2, 0x800);
    placedGetMtx(self, &self->mtx);
    objectSetBody2(self, &self->hitBox, 0xB, 0xCCD, 0xCCD);
    self->hitBox.flags &= ~2;
    colliderSetKind(&self->hitBox, 7);
    colliderPlace(&self->hitBox, &self->pos);
    colliderListAdd(gColliders, &self->hitBox);
    padAddUser(gPad, &self->keys, 9);
    self->keys.mask = 0;
    self->clearedAtStart = 0;
    self->home = self->pos;
    self->done = 0;
    self->shown = 1;
    if (progressHas(PROGRESS, FLAG_PUZZLE_DONE)) {
        self->done = 1;
        objectSetState(self, (HubObjectState) ballDoneGone);
        return;
    }
    touchObjectMakeMarker(self);
    self->prize = (PuzzlePrize *) objectListMakeOwn(gObjects, 0x109, 4, self->pos.x, self->pos.y + 0x800, self->pos.z);
    objectSetState(self, (HubObjectState) ballStartWait);
}

/* @implements ov1:020E61B0 ds ballPuzzleSound
   the rolling of the ball: the faster the louder */
void ballPuzzleSound(BallPuzzle *self, fx32 speed)
{
    if (speed <= 0) {
        ballPuzzleStopSound(self);
        return;
    }
    if (self->rollSound == 0 || !soundIsPlaying(self->rollSound)) {
        self->rollSound = soundPlaySimple(0x17, 0x1000, 3, 0);
    }
    soundSetPitch(self->rollSound, -0x2000);
    soundSetVolume(self->rollSound, FX_MulFunc(fxClamp((speed << 12) >> 12, 0, 127) << 12, 0x20));
}

/* @implements ov1:020E6218 ds ballPuzzleStopSound */
void ballPuzzleStopSound(BallPuzzle *self)
{
    if (self->rollSound != 0 && soundIsPlaying(self->rollSound)) {
        soundStop(self->rollSound);
        self->rollSound = 0;
    }
}

/* @implements ov1:020E6244 ds ballPuzzleTouched
   the first tap takes the player's attention, the next ones begin the flicks */
void ballPuzzleTouched(BallPuzzle *self)
{
    if (!freezeIsOn()) {
        if (self->stage == BALL_WAITS && !gScene->puzzleOn) {
            gScene->puzzleOn = 1;
            self->keys.mask = 0x2FFF;
            if (gRacers[playersGetLocal()] != NULL) {
                gRacers[playersGetLocal()]->touched();
                gRacers[playersGetLocal()]->busy = 1;
            }
            self->stage = BALL_ROLLS;
            self->hitKind = 0x12;
        }
        if (self->stage == BALL_ROLLS && touchIsPressed()) {
            if (!(ballTouchIsWait != ballPuzzleState(self))) {
                self->show(FALSE);
                objectSetState(self, (HubObjectState) ballTouchedEnter);
            } else {
                BOOL counts = !(ballTouchIsFirst != ballPuzzleState(self)) || !(ballTouchIsReady != ballPuzzleState(self));

                if (counts) {
                    self->isTouched = 1;
                }
            }
        }
    }
}

/* @implements ov1:020E6390 ds ballPuzzleUpdate */
void ballPuzzleUpdate(BallPuzzle *self)
{
    padReadUser(gPad, &self->keys);
    touchModelUpdate(self);
    if (!self->done && self->stage != BALL_WAITS) {
        if (self->stage == BALL_ROLLS) {
            ballPuzzleRoll(self);
            ballPuzzleChooseCamera(self);
        } else if (self->stage == BALL_TO_PATH) {
            self->part += 0x29;
            vecLerp(&self->from, &self->to, &self->pos, self->part);
            if (self->part >= FX_ONE) {
                self->stage = BALL_ON_PATH;
                self->prize->hasShadow = 0;
            }
            ballPuzzleFollow(self);
        } else if (self->stage == BALL_ON_PATH) {
            splineGetMatrix(&self->path, &self->distance, &self->pos, &self->scale, &self->mtx);
            self->distance += self->slope + 0x3D7;
            if (self->pos.z > 0x12000) {
                self->stage = BALL_THERE;
                self->prize->hasShadow = 1;
            }
            ballPuzzleFollow(self);
        } else if (self->stage == BALL_THERE) {
            if (!(ballThereIsNone != ballPuzzleState(self))) {
                self->stage = BALL_SOLVED;
                objectSetState(self, (HubObjectState) ballThereSolved);
            }
        }
        ballPuzzlePlacePrize(self);
        objectListUpdate(self->objects, NULL);
        solidObjectSetBox(self, &self->pos, 0x6000, 0x6000, 0x6000);
    }
}

/* @implements ov1:020E64F4 ds ballPuzzleDraw */
void ballPuzzleDraw(BallPuzzle *self, HubCamera *view)
{
    if (!self->done && self->shown) {
        touchModelDraw(self, view);
    }
}

/* @implements ov1:020E6510 ds ballPuzzleRoll
   one frame of rolling: it slows down, bounces from walls and goes faster down a slope */
void ballPuzzleRoll(BallPuzzle *self)
{
    HubHit wall, ground;
    Vec slope, from, to;
    BOOL aside = ballRollIsReady != ballPuzzleState(self) && ballRollIsFlick != ballPuzzleState(self);

    if (aside) {
        return;
    }
    self->speedX = FX_MulFunc(self->speedX, 0xF33);
    self->speedZ = FX_MulFunc(self->speedZ, 0xF33);
    if (distanceFromZero(self->speedX) <= 2) {
        self->speedX = 0;
    }
    if (distanceFromZero(self->speedZ) <= 2) {
        self->speedZ = 0;
    }
    from = self->pos;
    self->hitBox.before = self->pos;
    to.x = self->pos.x + self->speedX;
    to.z = self->pos.z + self->speedZ;
    to.y = self->pos.y;
    if (to.x < FIELD_X_MIN) {
        to.x = FIELD_X_MIN;
    }
    if (to.z < FIELD_Z_END) {
        objectSetState(self, (HubObjectState) ballOutToPath);
    }
    surfaceHitsInit(&wall, 1, (void *) surfaceForStanding);
    if (areaTreeHitBallLine(gGround->mesh, &from, &to, 0xCCD, &wall)) {
        Vec normal;

        normal.x = wall.normal.x;
        normal.y = wall.normal.y;
        normal.z = wall.normal.z;
        Vec up = ballPuzzleUp;
        Vec speed = { 0, 0, 0 };
        Vec into;

        speed.x = self->speedX;
        speed.z = self->speedZ;
        if (VEC_DotProduct(&normal, &up) <= 0x800) {
            vecScale(-VEC_DotProduct(&speed, &normal), &normal, &into);
            VEC_MultAdd(0x1333, &into, &speed, &speed);
            self->speedX = speed.x;
            self->speedZ = speed.z;
        }
    } else {
        self->pos = to;
    }
    self->pos.y += FX_ONE;
    surfaceHitsInit(&ground, 1, NULL);
    if (!areaTreeFindGround(gGround->mesh, &self->pos, &self->pos, &slope, NULL, &ground)) {
        self->pos.y -= FX_ONE;
    }
    self->hitBox.after = self->pos;
    ballPuzzleSound(self, vecDistanceSquared(&from, &self->pos));
    self->speedX += FX_MulFunc(slope.x, 0x7B);
    self->speedZ += FX_MulFunc(slope.z, 0x7B);
}

/* @implements ov1:020E6770 ds ballPuzzleFollow
   on the path: it stays on the ground, and the slope gives it speed */
void ballPuzzleFollow(BallPuzzle *self)
{
    HubHit ground;
    Vec normal, probe;
    fx32 depth = 0;

    self->hitBox.before = self->pos;
    vecSet(&probe, self->pos.x, self->pos.y + 0x1800, self->pos.z);
    surfaceHitsInit(&ground, 1, NULL);
    if (!areaTreeFindGround(gGround->mesh, &probe, &probe, &normal, &depth, &ground)) {
        probe.y -= 0x1800;
    }
    self->height = fxStep(self->height, probe.y, 0x800);
    self->pos.y = self->height;
    self->hitBox.after = self->pos;
    self->slope = fxStep(self->slope, FX_MulFunc(FX_ONE - normal.y, 0x800), 0x19A);
}

static inline void ballPuzzleCarryPrize(BallPuzzle *self)
{
    if (!self->prize->rising) {
        placedSetPos(self->prize, self->pos.x, self->pos.y + 0x800, self->pos.z);
    }
}

/* @implements ov1:020E682C ds ballPuzzlePlacePrize */
void ballPuzzlePlacePrize(BallPuzzle *self)
{
    placedGetMtx(self, &self->mtx);
    ballPuzzleCarryPrize(self);
}

/* @implements ov1:020E685C ds ballPuzzleChooseCamera
   each part of the field has a camera of its own */
void ballPuzzleChooseCamera(BallPuzzle *self)
{
    BOOL aside = ballCameraIsReady != ballPuzzleState(self) && ballCameraIsFlick != ballPuzzleState(self);

    if (!aside) {
        s32 number = -1;

        for (s32 row = 0; row < 2; row++) {
            if (self->pos.z >= ballFieldRows[row]) {
                for (s32 column = 0; column < 3; column++) {
                    if (self->pos.x >= ballFieldColumns[column]) {
                        number = ballFieldCameras[row + column * 2];
                        break;
                    }
                }
                break;
            }
        }
        if (number != -1 && number != self->camera) {
            self->camera = number;
            cameraControlChange(gCameras, followCameraNew(number, self), 2, 0x24, 0);
        }
    }
}

/* @implements ov1:020E6958 ds ballPuzzleHit
   something has bumped into the ball or the ball into it: it goes on along the other's side */
void ballPuzzleHit(BallPuzzle *self, HubContact *contact)
{
    BOOL free = ballHitIsNone != ballPuzzleState(self) && ballHitIsSolved != ballPuzzleState(self);

    if (free) {
        Vec way, back, speed;

        VEC_Subtract(contact->at, &self->hitBox.after, &back);
        VEC_Subtract(contact->next, contact->at, &way);
        if (!vecIsZero(&way)) {
            VEC_Normalize(&way, &way);
            vecSet(&speed, self->speedX, 0, self->speedZ);
            vecReflect(&way, &speed, FX_ONE);
            self->hitBox.before = *contact->at;
            vecMultAdd64(contact->part, &speed, &self->hitBox.before, &self->hitBox.after);
            self->speedX = speed.x;
            self->speedZ = speed.z;
        } else {
            self->pos = *contact->at;
        }
    }
}

/* @implements ov1:020E6A5C ds ballPuzzleLeave
   gives up when the player wants to go back, or in any case */
BOOL ballPuzzleLeave(BallPuzzle *self, BOOL anyway, BOOL sound)
{
    if (self->back->pressed || (self->keys.pressed & 2) || anyway) {
        if (sound) {
            soundPlaySimple(0x1B, 0x1000, 3, 0);
        }
        self->show(FALSE);
        objectSetState(self->back, (HubObjectState) ballBackButtonOut);
        self->reach = self->firstReach;
        if (self->stage == BALL_ROLLS) {
            mapRemove(self);
            objectSetState(self, (HubObjectState) ballGivenUpPutBack);
        } else {
            objectSetState(self, (HubObjectState) ballSolvedLeave);
        }
        return TRUE;
    }
    return FALSE;
}

/* @implements ov1:020E6AEC ds ballPuzzleStateWait */
void ballPuzzleStateWait(BallPuzzle *self)
{
    BOOL flies;

    if (objectIsNewState(self)) {
        self->speedX = 0;
        self->speedZ = 0;
        self->stage = BALL_WAITS;
        self->show(TRUE);
    }
    flies = hubPlayerFlies();
    if (gScene->puzzleOn || flies) {
        self->show(FALSE);
    } else {
        touchObjectCheck(self, FALSE);
    }
}

/* @implements ov1:020E6B6C ds ballPuzzleStateEnter
   the camera goes to the field */
void ballPuzzleStateEnter(BallPuzzle *self)
{
    if (objectIsNewState(self)) {
        heapNameNext(0x18);
        self->oldCamera = gCameras->current;
        cameraControlChange(gCameras, followCameraNew(0xC, self), 2, 0x50, 8);
        self->camera = 0xC;
        mapAdd(self, 0x11E5, 0x11E4, 0, 1);
    }
    if (!hubCamerasMoving() && !touchIsDown()) {
        objectSetState(self, (HubObjectState) ballEnteredFirst);
    }
}

/* @implements ov1:020E6C08 ds ballPuzzleStateFirst
   until the ball has been touched for the first time */
void ballPuzzleStateFirst(BallPuzzle *self)
{
    if (objectIsNewState(self)) {
        self->back = (HubBackButton *) objectListMakeOwn(self->objects, 0xEF, 1, 0, 0, 0);
        self->rollSound = 0;
        self->isTouched = 0;
        self->toStart = 1;
        self->show(TRUE);
        self->reach = 0x64000;
    }
    if (!ballPuzzleLeave(self, FALSE, TRUE)) {
        touchObjectCheck(self, FALSE);
        if (self->isTouched) {
            self->isTouched = 0;
            self->toStart--;
            if (self->toStart == 0) {
                objectSetState(self, (HubObjectState) ballFirstTouchedReady);
            }
        }
    }
}

/* @implements ov1:020E6CA0 ds ballPuzzleStateReady
   until the stylus is put on the ball */
void ballPuzzleStateReady(BallPuzzle *self)
{
    if (objectIsNewState(self)) {
        self->show(TRUE);
    }
    if (!ballPuzzleLeave(self, FALSE, TRUE)) {
        touchObjectCheck(self, TRUE);
        if (self->isTouched) {
            self->isTouched = 0;
            touchGetPlace(&self->stylusX, &self->stylusY);
            objectSetState(self, (HubObjectState) ballTouchedFlick);
        }
    }
}

/* @implements ov1:020E6CFC ds ballPuzzleStateFlick
   the stylus has ten frames to move away from the ball; the ball goes the same way, as seen on the screen */
void ballPuzzleStateFlick(BallPuzzle *self)
{
    if (objectIsNewState(self)) {
        self->timer = gTime;
    }
    if (!ballPuzzleLeave(self, FALSE, TRUE)) {
        s32 y, x;

        touchGetPlace(&x, &y);
        if (touchIsDown() && gTime - self->timer < 10) {
            s32 dx = x - self->stylusX;
            s32 dy = y - self->stylusY;

            if (dx * dx + dy * dy > 1000) {
                Mtx43 *mtx = &gCameras->current->mtx;
                u16 angle = FX_Mul32x64c(FX_Atan2(mtx->m[2][0], mtx->m[0][0]), 0x28BE60C000LL) >> 4;
                fx32 sinVal = FX_SinIdx(angle);
                fx32 cosVal = FX_CosIdx(angle);

                self->speedX += FX_MulFunc(FX_MulFunc(dx, cosVal) + FX_MulFunc(dy, -sinVal), 0xF000);
                self->speedZ += FX_MulFunc(FX_MulFunc(dx, sinVal) + FX_MulFunc(dy, cosVal), 0xF000);
                objectSetState(self, (HubObjectState) ballFlickedReady);
            }
        } else {
            objectSetState(self, (HubObjectState) ballTooSlowReady);
        }
    }
}

static inline void explosionMake(const Vec &at)
{
    HubObject *explosion = (HubObject *) objectListMakeOwn(gObjects, KIND_EXPLOSION, 4, at.x, at.y, at.z);
    fx32 size = explosion->scale.x >> 2;

    placedSetScale(explosion, size, size, size);
}

/* @implements ov1:020E6E18 ds ballPuzzleStatePutBack
   the ball vanishes in a small explosion when the player has given up */
void ballPuzzleStatePutBack(BallPuzzle *self)
{
    if (objectIsNewState(self)) {
        self->hitKind = 0xB;
        if (vecEqual(&self->pos, &self->home)) {
            objectSetState(self, (HubObjectState) ballAtHomeLeave);
            return;
        }
        self->timer = 0;
        explosionMake(self->pos);
        self->shown = 0;
        self->prize->shown = 0;
    }
    self->timer++;
    if (self->timer < 5) {
        objectSetState(self, (HubObjectState) ballVanishedLeave);
    }
}

/* @implements ov1:020E6EB4 ds ballPuzzleStateLeave
   the camera goes back in two steps: first to one of two that look at the player */
void ballPuzzleStateLeave(BallPuzzle *self)
{
    if (objectIsNewState(self)) {
        s32 number;

        ballPuzzleStopSound(self);
        number = -1;
        switch (self->camera) {
        case 0xE:
        case 0x10:
        case 0x11:
            number = 0xC;
            break;
        case 0xD:
        case 0xF:
            number = 0xB;
            break;
        }
        if (number != -1) {
            void *camera = objectNew(0x94);

            if (camera != NULL) {
                camera = pointObjectCameraInit(camera, number, gSetups, gRacers[playersGetLocal()]);
            }
            cameraControlChange(gCameras, camera, 1, 0x50, 0);
        } else {
            objectSetState(self, (HubObjectState) ballNoStepGiveBack);
        }
    }
    if (!hubCamerasMoving()) {
        objectSetState(self, (HubObjectState) ballLeftGiveBack);
    }
}

/* @implements ov1:020E6F74 ds ballPuzzleStateGiveBack
   the player goes on; the ball stands at its first place again */
void ballPuzzleStateGiveBack(BallPuzzle *self)
{
    if (objectIsNewState(self)) {
        cameraControlChange(gCameras, self->oldCamera, 1, 0x50, 0);
    }
    self->keys.mask = 0;
    if (!hubCamerasMoving() && self->back->done) {
        objectKill(self->back);
        gScene->puzzleOn = 0;
        gRacers[playersGetLocal()]->busy = 0;
        if (self->stage == BALL_ROLLS) {
            if (!vecEqual(&self->pos, &self->home)) {
                explosionMake(self->home);
            }
            self->pos = self->home;
            colliderPlace(&self->hitBox, &self->pos);
            ballPuzzleCarryPrize(self);
            placedGetMtx(self, &self->mtx);
            self->shown = 1;
            self->prize->shown = 1;
            objectSetState(self, (HubObjectState) ballPutBackWait);
        } else {
            objectSetState(self, (HubObjectState) ballGivenBackNone);
        }
    }
}

/* @implements ov1:020E70C0 ds ballPuzzleStateNone */
void ballPuzzleStateNone(BallPuzzle *self)
{
}

/* @implements ov1:020E70C4 ds ballPuzzleStateToPath
   the ball has left the field: it rolls onto the path to its place while the player watches for four seconds */
void ballPuzzleStateToPath(BallPuzzle *self)
{
    if (objectIsNewState(self)) {
        void *camera = objectNew(0x90);

        if (camera != NULL) {
            camera = pointCameraInit(camera, 0x11, gSetups);
        }
        cameraControlChange(gCameras, camera, 2, 0x24, 0);
        self->show(FALSE);
        self->hitKind = 0xB;
        splineStartAtId(&self->path, 0x14, gSetups, 10);
        self->distance = 0;
        self->slope = 0;
        self->stage = BALL_TO_PATH;
        self->height = self->pos.y;
        splineGetPos(&self->path, &self->distance, &self->to);
        self->distance = 0;
        self->from = self->pos;
        self->part = 0;
        ballPuzzleStopSound(self);
        soundPlaySimple(0x1A, 0x1000, 3, 0);
        self->timer = 0;
    }
    self->timer++;
    ballPuzzleLeave(self, self->timer >= 250, FALSE);
}

/* @implements ov1:020E71B0 ds ballPuzzleStateSolved
   the ball opens, and after five seconds at the latest the balloon rises from it */
void ballPuzzleStateSolved(BallPuzzle *self)
{
    if (objectIsNewState(self)) {
        self->frames = 0;
    }
    animPlayerUpdateSame(self->anim);
    self->frames++;
    if (self->frames > 300 && !self->prize->rising) {
        puzzlePrizeRise(self->prize);
    }
    if (animPlayerGetLoops(self->anim) == 1) {
        mapRemove(self);
        objectKill(self);
    }
}

/* @implements ov1:020E720C ds ballPuzzleStateGone
   the puzzle was solved before */
void ballPuzzleStateGone(BallPuzzle *self)
{
    objectKill(self);
}

/* @implements ov1:020E7428 ds ballPuzzleDrawThunk */
asm void ballPuzzleDrawThunk(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =ballPuzzleDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
