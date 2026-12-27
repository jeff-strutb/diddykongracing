/* dsdriver.c: a racer of this game that drives as in the Nintendo DS game: the four who are only there, with a
 * player at the wheel. What the player presses, what hits it and what pushes it goes to that game's racer; that one
 * makes a frame of its own every second tick, and its place, its angles and what it stands on come back to this
 * game's racer, whose camera, sounds, flames and dust go by them. */
#include <math.h>
#include "bigracer.h"
#include "dsdrive.h"
#include "assets.h"
#include "files.h"
#include "gamestate.h"
#include "kinds.h"
#include "level.h"
#include "model.h"
#include "netrace.h"
#include "objectmap.h"
#include "racercar.h"
#include "racerinput.h"
#include "racers.h"
#include "racertick.h"

#define UNIT 64.0f                      /* to one of this game */
#define SPEED 2048.0f                   /* a velocity there, by a frame and 16 times as fine, to one of a tick here */
#define FAR_MOVE 100.0f                 /* moved so far by something else it is set down anew */
#define STICK_MOST 70                   /* the stick at its end: joypadDeadZone */
#define STICK_ASIDE 15                  /* so far a car here takes it for a side to slide to: carDrive */
#define STICK_PUSHED 25                 /* and for up or down: carUpdate */
#define STICK_LEFT 0x0200               /* the pad's cross */
#define STICK_RIGHT 0x0100
#define STICK_UP 0x0800
#define STICK_DOWN 0x0400
#define FULL_WEIGHT 0x400               /* what a frame in the air adds to the speed down */
#define EARLY 50                        /* frames before the start */
#define GOOD 7
#define PERFECT 3
#define LATE 3
#define ZIPPER_ASIDE 0x12000            /* a zipper that points farther away than this is waited for */
#define MOST_TICKS 125                  /* Racer.boostTime holds no more */
#define SLIP_REACH 0x31000000           /* seven of that game's units, squared */
#define SLIP_SPEED 0x1800
#define SLIP_STRAIGHT 0xF00
#define LEAST_PUSH (0x250 / (2 * UNIT)) /* racers meet at least so fast */
/* surfaces of this game: */
#define SURFACE_BOOST 3
#define SURFACE_THROWS_BACK 10          /* a car, onto the track */
#define SURFACE_TALK 12
#define STEER_LENGTH 80                 /* the driver's steering from one side to the other, as an animation here counts */
#define SOUND_HURT 450
#define SOUND_CHEER 354
#define SOUND_ZIPPER 263

extern const WheelPoint *gRacerWheels;
extern s32 gSurfaceSkidParticles[19];
extern s32 gSurfaceDriveParticles[19];

DsDriver gDsDrivers[RACERS_ROOM];
u32 gDsFrame;

/* ---- who drives so ------------------------------------------------------------------------ */

s32 dsDrives(const Racer *racer) {
    return gDsTables != NULL && racer->characterId >= OLD_RACERS && racer->racerIndex >= 0
           && racer->racerIndex < RACERS_ROOM && gDsDrivers[racer->racerIndex].drives;
}

/* a new level: its ground, and nobody is in it yet */
void dsDriversLoad(s32 modelId) {
    s32 i;

    gDsTables = packCount(PACK_DS_DRIVE) != 0 ? packFile(PACK_DS_DRIVE, 0) : NULL;
    gDsGround = gDsTables != NULL && modelId < packCount(PACK_DS_GROUND) ? packFile(PACK_DS_GROUND, modelId) : NULL;
    for (i = 0; i < RACERS_ROOM; i++) {
        gDsDrivers[i].drives = FALSE;
    }
}

/* does it drive so in this tick? In a loop, held or thrown by something, at a door and when it is the computer's it
 * goes this game's way, and is set down anew afterwards */
s32 dsDriverTakes(Racer *racer) {
    s32 takes;
    s32 i;

    if (gDsTables == NULL || racer->characterId < OLD_RACERS || characterIsBig(racer->characterId)
        || racer->racerIndex < 0 || racer->racerIndex >= RACERS_ROOM) {
        return FALSE;
    }
    takes = gDsGround != NULL && racer->playerIndex != COMPUTER && racer->finished == 0 && racer->vehicle >= 0
            && racer->vehicle < DS_VEHICLES && racer->holder == NULL && racer->door == NULL && racer->thrownBack == 0;
    if (racer->vehicle == 0 && racer->waterDepth != 0.0f && levelGetHeader()->waterThrowsCars) {
        takes = FALSE;
    }
    for (i = 0; i < DS_WHEELS && racer->vehicle == 0; i++) {
        if (racer->wheelSurfaces[i] == SURFACE_THROWS_BACK) {
            takes = FALSE;
        }
    }
    if (!takes) {
        gDsDrivers[racer->racerIndex].drives = FALSE;
    }
    return takes;
}

/* ---- its place ---------------------------------------------------------------------------- */

static void Matrix(MtxF mtx, s16 yaw, s16 pitch, s16 roll) {
    Transform turn;

    turn = (Transform) { 0 };
    turn.yaw = yaw;
    turn.pitch = pitch;
    turn.roll = roll;
    turn.scale = 1.0f;
    mtxFromTransform(mtx, &turn);
}

/* how much higher this game's middle of a racer is than that game's: its wheels are balls */
static f32 MiddleHeight(const DsRacer *self) {
    f32 height;
    s32 i;

    height = 0.0f;
    for (i = 0; i < DS_WHEELS; i++) {
        height += self->wheelAt[i].y / UNIT + gRacerWheels[i].radius - gRacerWheels[i].y;
    }
    return height / DS_WHEELS;
}

/* the driver's arms, the front wheels and the fan (carGetSteerFrame, hovercraftGetSteerFrame, hoverGetSteerFrame, and
 * where that game draws the wheels and the fan) */
static void SteerOf(const DsRacer *self, DsPose *pose) {
    fx32 share;

    if (self->vehicle == DS_CAR) {
        share = self->frontWheelTurn;
    } else if (self->vehicle == DS_HOVER) {
        share = dsDiv(self->turnMost - self->rudder, self->turnMost << 1);
    } else {
        share = dsClamp(dsDiv(self->roll + ROLL_GREATEST, 2 * ROLL_GREATEST), 0, FX_ONE);
    }
    pose->steers = share / (f32) FX_ONE;
    pose->frontWheels = dsMul(0x800 - self->frontWheelTurn, 0x24000) >> 4;
    pose->fan = (dsMul(dsDiv(0x3C000 - self->fanTurn, 0x78000), -0x50000) + 0x28000 + 0x40000) >> 4;
}

/* the racer as this game places it */
static void PoseOf(const DsRacer *self, DsPose *pose) {
    MtxF mtx;
    f32 height;
    fx32 camera;                        /* the heading without the turns a hit makes, which the camera does not follow */

    camera = self->heading - self->turnedBy;
    if (self->vehicle == DS_PLANE) {
        camera += self->spinAngle;
    }
    pose->heading = -(camera >> 4);
    pose->yaw = self->rot.y >> 4;
    if (self->vehicle == DS_CAR) {
        pose->drawYaw = self->spin >> 4;
        pose->yaw -= pose->drawYaw;
    } else {
        pose->drawYaw = -((self->spin + self->shakeHeading) >> 4);
        pose->yaw -= pose->drawYaw;
    }
    pose->pitch = self->pitch >> 4;
    pose->drawPitch = (self->spinFall + self->shakePitch) >> 4;
    pose->roll = (self->roll + self->shakeRoll) >> 4;
    Matrix(mtx, pose->yaw, pose->pitch, pose->roll);
    height = MiddleHeight(self);
    pose->x = self->pos.x / UNIT + mtx[1][0] * height;
    pose->y = self->pos.y / UNIT + mtx[1][1] * height;
    pose->z = self->pos.z / UNIT + mtx[1][2] * height;
    SteerOf(self, pose);
}

static s16 AngleBetween(s16 from, s16 to) {
    return from + (s16) (to - from) / 2;
}

/* it comes from somewhere else: that game's racer is set down where this one is, with its speed */
static void SetDown(DsDriver *driver, Object *obj, Racer *racer) {
    DsRacer *self;

    self = &driver->self;
    if (!driver->drives || self->vehicle != racer->vehicle) {
        *driver = (DsDriver) { 0 };
        dsRacerInit(self, racer->characterId, racer->vehicle, FALSE, FALSE, FX_ONE);
        driver->sinceStart = LATE;
    }
    dsRacerPlace(self, obj->trans.x * UNIT, (obj->trans.y - MiddleHeight(self)) * UNIT, obj->trans.z * UNIT,
                 -((s32) racer->heading << 4) & DS_ANGLE_MASK);
    dsVecSet(&self->velocity, obj->velX * SPEED, obj->velY * SPEED, obj->velZ * SPEED);
    self->turnedBy = 0;
    self->thrown = 0;
    driver->drives = TRUE;
    PoseOf(self, &driver->to);
    driver->from = driver->to;
}

/* what else moved it or changed its speed since the last tick */
static void TakeOver(DsDriver *driver, Object *obj, Racer *racer) {
    DsRacer *self;
    f32 x;
    f32 y;
    f32 z;

    self = &driver->self;
    x = obj->trans.x - driver->x;
    y = obj->trans.y - driver->y;
    z = obj->trans.z - driver->z;
    if (!driver->drives || self->vehicle != racer->vehicle || x * x + y * y + z * z > FAR_MOVE * FAR_MOVE) {
        SetDown(driver, obj, racer);
        return;
    }
    if (x != 0.0f || y != 0.0f || z != 0.0f) {
        self->pos.x += x * UNIT;
        self->pos.y += y * UNIT;
        self->pos.z += z * UNIT;
        driver->to.x += x;
        driver->to.y += y;
        driver->to.z += z;
    }
    self->velocity.x += (obj->velX - driver->velX) * SPEED;
    self->velocity.y += (obj->velY - driver->velY) * SPEED;
    self->velocity.z += (obj->velZ - driver->velZ) * SPEED;
}

/* ---- what is done to it -------------------------------------------------------------------- */

/* the boost of a balloon; of a zipper it is only told, for that game asks for the throttle then */
static void NoteBoost(DsDriver *driver, Racer *racer, s32 isBalloon) {
    if (!isBalloon) {
        driver->self.boostAside = FALSE;
        driver->self.zipped = TRUE;
    } else if (driver->self.bubbleTime == 0) {
        dsRacerStartBoost(&driver->self, DS_BOOST_BALLOON + (racer->boostKind & 3));
    }
}

/* a zipper in the air has a way of its own, to which the racer is turned before the boost begins */
static void TakeAirZipper(DsDriver *driver, Object *obj, Racer *racer) {
    DsRacer *self;
    const Transform *way;

    self = &driver->self;
    way = &racer->airZipper->trans;
    racer->airZipperHit = 0;
    if (self->bubbleTime != 0) {
        return;
    }
    if (self->boost < GOOD) {
        soundPlayAt(SOUND_ZIPPER, obj->trans.x, obj->trans.y, obj->trans.z, NULL);
        racerPlayVoice(obj, SOUND_CHEER, 8, 130);
        rumbleStart(racer->playerIndex, 8);
    }
    dsVecSet(&self->boostWay, (s32) way->pitch << 4, (s32) way->yaw << 4, (s32) way->roll << 4);
    self->boostAside = dsAbs(dsAngleWay(self->heading, -self->boostWay.y)) > ZIPPER_ASIDE;
    self->zipped = TRUE;
}

/* What hit it. This game takes the bananas and makes the sounds, that one says what the hit does */
static void TakeHit(DsDriver *driver, Object *obj, Racer *racer) {
    static const s8 sHits[] = { 0, DS_HIT_SPIN, DS_HIT_ROLL, 0, DS_HIT_SQUASH, DS_HIT_SPIN_LONG, DS_HIT_BUBBLE };
    DsRacer *self;
    s32 kind;

    self = &driver->self;
    if (racer->spins != 0) {            /* it touched one with a shield */
        racer->spins = 0;
        if (self->hurtWait <= 0) {
            dsRacerThrowAside(self, FX_ONE);
            self->hurtWait = 150;
        }
    }
    kind = racer->hitKind;
    racer->hitKind = 0;
    racer->tumbling = 0;
    if (kind <= 0 || kind >= (s32) (sizeof(sHits)) || sHits[kind] == 0 || racer->shieldTime > 0) {
        return;
    }
    if (self->hurtWait > 0) {
        return;
    }
    self->hit = sHits[kind];
    if (kind == 4 && self->squashTime >= 0) {
        return;
    }
    if (kind != 4 && (kind != 2 || racer->vehicle != 0)) {
        racerDropBananas(obj, racer, 2);
    }
    racer->hitTime = 360;
    if (racer->aiWant == 8) {
        racer->aiWant = 0;
    }
    racerPlayVoice(obj, SOUND_HURT, 8, 129);
    if (kind == 2) {
        racerPlaySound(obj, 315);
    } else if (kind == 5) {
        racerPlaySound(obj, 313);
    }
}

/* Two racers, or a racer and something that stands, have met: that game's push, by the weight of both (racerHandleHit
 * in ../src/ds/racing/racerHits.cpp). FALSE: this racer does not drive so
 * Entry: the racer; the other one, whether only its place on the ground counts, and its speed, NULL when it stands */
s32 dsDriverPush(Object *obj, const Object *other, s32 isUpright, const Vec3f *otherSpeed) {
    const Racer *racer;
    const Racer *otherRacer;
    f32 weight;
    f32 otherWeight;
    f32 x;
    f32 y;
    f32 z;
    f32 wayX;
    f32 wayY;
    f32 wayZ;
    f32 length;
    f32 speed;

    if (obj->behaviorId != KIND_RACER || !dsDrives(obj->data.racer)) {
        return FALSE;
    }
    racer = obj->data.racer;
    x = obj->trans.x - other->trans.x;
    y = isUpright ? 0.0f : obj->trans.y - other->trans.y;
    z = obj->trans.z - other->trans.z;
    length = sqrtf(x * x + y * y + z * z);
    if (length == 0.0f) {
        return TRUE;
    }
    x /= length;
    y /= length;
    z /= length;
    wayX = -obj->velX;
    wayY = -obj->velY;
    wayZ = -obj->velZ;
    weight = gDsDrivers[racer->racerIndex].self.weight;
    otherWeight = weight;
    if (otherSpeed != NULL) {
        wayX += otherSpeed->x;
        wayY += otherSpeed->y;
        wayZ += otherSpeed->z;
        speed = sqrtf(wayX * wayX + wayY * wayY + wayZ * wayZ);
        if (speed > 0.0f && speed < LEAST_PUSH) {
            wayX *= LEAST_PUSH / speed;
            wayY *= LEAST_PUSH / speed;
            wayZ *= LEAST_PUSH / speed;
        }
        otherRacer = other->data.racer;
        otherWeight = dsDrives(otherRacer) ? gDsDrivers[otherRacer->racerIndex].self.weight
                                           : gDsTables->stats[otherRacer->characterId].weight;
    }
    speed = wayX * x + wayY * y + wayZ * z;
    if (speed <= 0.0f) {
        return TRUE;                    /* they are on their way apart */
    }
    if (otherSpeed != NULL) {
        speed *= otherWeight / (weight + otherWeight);
    }
    obj->velX += x * speed;
    obj->velY += y * speed;
    obj->velZ += z * speed;
    return TRUE;
}

/* close behind another racer, and straight behind it, it is drawn along (raceUpdateSlipstream in
 * ../src/ds/racing/racefield.cpp). Not in Taj's race */
static void FindSlipstream(DsRacer *self, const Object *obj) {
    Object **racers;
    const Racer *other;
    DsVec way;
    DsVec velocity;
    s64 square;
    fx32 speed;
    fx32 straight;
    fx32 share;
    fx32 strength;
    fx32 top;
    s32 count;
    s32 i;

    self->slipRacer = -1;
    self->slip = 0;
    if (challengeGet()) {
        return;
    }
    racers = racersGet(&count);
    for (i = 0; i < count; i++) {
        other = racers[i]->data.racer;
        if (racers[i] == obj || other->characterId < 0 || other->characterId >= CHARACTERS) {
            continue;
        }
        top = other->playerIndex == COMPUTER ? gDsTables->machineStats.topSpeed : gDsTables->stats[other->characterId].topSpeed;
        dsVecSet(&way, racers[i]->trans.x * UNIT - self->pos.x, racers[i]->trans.y * UNIT - self->pos.y,
                 racers[i]->trans.z * UNIT - self->pos.z);
        square = (s64) way.x * way.x + (s64) way.y * way.y + (s64) way.z * way.z;
        if (top == 0 || square >= SLIP_REACH) {
            continue;
        }
        dsVecSet(&velocity, racers[i]->velX * SPEED, racers[i]->velY * SPEED, racers[i]->velZ * SPEED);
        speed = dsVecToUnit(&velocity, &velocity);
        if (speed <= SLIP_SPEED) {
            continue;
        }
        dsVecNormalize(&way, &way);
        straight = dsVecDot(&velocity, &way);
        if (straight <= SLIP_STRAIGHT) {
            continue;
        }
        share = FX_ONE - dsDiv(FX_ONE - straight, 0x100);
        share = dsMulDown(share, FX_ONE - (fx32) ((square << 12) / SLIP_REACH));
        strength = dsMulShort(share, dsDiv(speed, top));
        if (strength > self->slip) {
            self->slip = strength;
            self->slipRacer = other->racerIndex;
        }
    }
}

/* ---- what the player does ------------------------------------------------------------------ */

static void NotePressed(DsDriver *driver) {
    if (gRacerButtonsPressed & PAD_A) {
        driver->pressed |= DS_PRESSED_ACCEL;
    }
    if (gRacerButtonsPressed & PAD_B) {
        driver->pressed |= DS_PRESSED_BRAKE;
    }
}

/* -1 to 1; the pad's cross counts as the stick at its end */
static fx32 StickOf(s32 stick, s32 isLow, s32 isHigh) {
    if (isLow || isHigh) {
        return isLow && isHigh ? 0 : isLow ? -FX_ONE : FX_ONE;
    }
    return dsClamp(stick * FX_ONE / STICK_MOST, -FX_ONE, FX_ONE);
}

/* The stick steers as far as it is held. That game's own cross knows only all the way; where it asks for a side or for
 * up and down as such, to begin a drift, the stick says so when it is pushed */
static void ReadButtons(DsDriver *driver) {
    DsButtons *buttons;

    buttons = &driver->self.buttons;
    *buttons = (DsButtons) { 0 };
    buttons->accel = (gRacerButtons & PAD_A) != 0;
    buttons->brake = (gRacerButtons & PAD_B) != 0;
    buttons->drift = (gRacerButtons & PAD_R) != 0;
    buttons->brakePressed = (driver->pressed & DS_PRESSED_BRAKE) != 0;
    buttons->left = gRacerStickX < -STICK_ASIDE || (gRacerButtons & STICK_LEFT);
    buttons->right = gRacerStickX > STICK_ASIDE || (gRacerButtons & STICK_RIGHT);
    buttons->noseDown = gRacerStickY > STICK_PUSHED || (gRacerButtons & STICK_UP);
    buttons->noseUp = gRacerStickY < -STICK_PUSHED || (gRacerButtons & STICK_DOWN);
    buttons->steers = StickOf(gRacerStickX, gRacerButtons & STICK_LEFT, gRacerButtons & STICK_RIGHT);
    buttons->dives = StickOf(gRacerStickY, gRacerButtons & STICK_DOWN, gRacerButtons & STICK_UP);
}

/* the throttle pressed just before the start, or at once after it (startboost.cpp there) */
static void CountStart(DsDriver *driver, Object *obj, Racer *racer) {
    s32 frames;
    s32 player;

    if (gRacerCountdown != 0) {
        player = racer->playerIndex;
        if (sharedTurn()) {
            player = 1 - player;
        }
        driver->sinceStart = 0;
        frames = gRacerCountdown >> 1;
        if ((joypadHeld(player) & PAD_A) && !driver->heldEarly && driver->startBoost == 0) {
            if (frames < GOOD) {
                if (driver->pressed & DS_PRESSED_ACCEL) {
                    driver->startBoost = frames < PERFECT ? DS_BOOST_START_PERFECT : DS_BOOST_START;
                    if (driver->startBoost == DS_BOOST_START_PERFECT) {
                        racerPlaySound(obj, 34);
                    }
                }
            } else if (frames < EARLY) {
                driver->heldEarly = TRUE;
            }
        }
        return;
    }
    if (driver->sinceStart < LATE) {
        driver->sinceStart++;
        if (driver->startBoost == 0 && !driver->heldEarly && (driver->pressed & DS_PRESSED_ACCEL)) {
            driver->startBoost = DS_BOOST_START;
        }
    }
    if (driver->startBoost != 0) {
        dsRacerStartBoost(&driver->self, driver->startBoost);
        driver->startBoost = 0;
        driver->sinceStart = LATE;
        racer->boostKind = 1;
        racerPlayVoice(obj, SOUND_CHEER, 8, 130);
        racerPlaySound(obj, 33);
        rumbleStart(racer->playerIndex, 6);
    }
}

/* ---- the frame ----------------------------------------------------------------------------- */

/* the share of its weight that a wind upwards or a place without weight takes off */
static f32 LiftOfBox(const Racer *racer) {
    if (racer->boxEffect == 1) {
        return racer->boxStrength / 128.0f;
    }
    if (racer->boxEffect == 3) {
        return 1.0f - racer->boxStrength / 256.0f;
    }
    return 0.0f;
}

static void Step(DsDriver *driver, Object *obj, Racer *racer) {
    DsRacer *self;
    DsVec push;

    self = &driver->self;
    driver->from = driver->to;
    gDsFrame = driver->frames++;
    gDsBlock = obj->cell;
    gDsCeiling = gRacerMaxHeight * UNIT;
    self->control = gRacerCountdown != 0 ? 1 : 3;
    ReadButtons(driver);
    CountStart(driver, obj, racer);
    driver->pressed = 0;
    FindSlipstream(self, obj);
    dsSolidsFind(obj);
    if (racer->magnetTime != 0) {
        self->velocity.x = gMagnetVelX * SPEED;
        self->velocity.z = gMagnetVelZ * SPEED;
    }
    if (gRacersBrake != 0) {
        self->velocity.x *= 0.65f * 0.65f;
        self->velocity.z *= 0.65f * 0.65f;
    }
    if (!self->wheelsOnGround && !self->wheelsOnWater && self->control != 1) {
        self->velocity.y += FULL_WEIGHT * LiftOfBox(racer);
    }
    dsVecSet(&push, racer->boxPushX * SPEED, 0, racer->boxPushZ * SPEED);
    dsVecAdd(&self->velocity, &push, &self->velocity);
    dsRacerFrame(self);
    if (!self->touchesWall) {
        dsVecSub(&self->velocity, &push, &self->velocity);
    }
    PoseOf(self, &driver->to);
}

/* ---- what this game's racer takes from it -------------------------------------------------- */

/* the wheel of that game's four that is at the same corner */
static s32 WheelLike(const DsRacer *self, s32 wheel) {
    s32 i;

    for (i = 0; i < DS_WHEELS; i++) {
        if ((self->wheelAt[i].x > 0) == (gRacerWheels[wheel].x > 0.0f)
            && (self->wheelAt[i].z > 0) == (gRacerWheels[wheel].z > 0.0f)) {
            return i;
        }
    }
    return wheel;
}

/* the wheels: where they are, what they stand on; and the things of this game that notice a racer at them */
static void ShowWheels(DsDriver *driver, Object *obj, Racer *racer) {
    DsRacer *self;
    MtxF mtx;
    f32 places[DS_WHEELS * 3 + 3];
    f32 now[DS_WHEELS * 3 + 3];
    f32 radii[DS_WHEELS + 1];
    s8 surfaces[DS_WHEELS + 1];
    f32 height;
    s32 hits;
    s32 flags;
    s32 texture;
    s32 like;
    s32 i;

    self = &driver->self;
    Matrix(mtx, obj->trans.yaw, obj->trans.pitch, obj->trans.roll);
    racer->wheelBits = 0;
    height = 0.0f;
    for (i = 0; i < DS_WHEELS; i++) {
        guMtxXFMF(mtx, gRacerWheels[i].x, gRacerWheels[i].y, gRacerWheels[i].z, &places[i * 3], &places[i * 3 + 1],
                  &places[i * 3 + 2]);
        places[i * 3] += obj->trans.x;
        places[i * 3 + 1] += obj->trans.y;
        places[i * 3 + 2] += obj->trans.z;
        radii[i] = gRacerWheels[i].radius;
        surfaces[i] = -1;
        like = WheelLike(self, i);
        racer->wheelSurfaces[i] = NO_SURFACE;
        if (self->groundWheels & 1 << like) {
            texture = self->wheelTexture[like];
            racer->wheelBits |= 1 << i;
            racer->wheelSurfaces[i] = texture >= 0 && texture < gDsGround->textureCount ? gDsGround->surfaces[texture] : 0;
        }
    }
    for (i = 0; i < DS_WHEELS * 3; i++) {
        now[i] = places[i];
    }
    hits = 0;
    flags = objectHitModels(obj, DS_WHEELS, &hits, racer->wheelPlaces, now, radii, surfaces);
    if (flags & 0xF) {
        for (i = 0; i < DS_WHEELS; i++) {
            height += (now[i * 3 + 1] - places[i * 3 + 1]) / DS_WHEELS;
        }
        if (height < -tickStep(4.0f, gTickRate) && hits > 2) {   /* it came down on it: as racerCollideWheels */
            if (racer->squashSound == NULL && racer->shieldTime <= 0) {
                soundPlay(319, &racer->squashSound);
            }
            racer->hitKind = 4;
        }
    }
    racer->objectWheelBits = flags & 0xF & racer->wheelBits;
    for (i = 0; i < DS_WHEELS * 3; i++) {
        racer->wheelPlaces[i] = places[i];
    }
    racer->wheelsDown = self->wheelsOnGround;
}

/* a wall: the knock and the sparks this game makes of one */
static void ShowBlow(DsRacer *self, Object *obj, Racer *racer) {
    f32 speed;

    if (self->blow == 0) {
        return;
    }
    speed = self->blow / SPEED;
    if (speed > 1.0f) {
        rumbleStartScaled(racer->playerIndex, 18, speed * 0.125f);
    }
    if (speed > 4.0f) {
        racer->animationFlags |= 8;
        gRacerCamera->shake = 3.0f;
        racerPlayVoice(obj, SOUND_HURT, 8, 130);
        racerPlaySound(obj, 12);
        racer->eventFlags |= 4;
    }
}

/* the tyres' dust and screech, by the marks this game's own cars leave */
static void ShowTyres(DsRacer *self, Object *obj, Racer *racer) {
    s32 drifts;
    s32 burnsOut;
    s32 skids;
    s32 i;

    drifts = self->driftDir != 0 && self->wheelsOnGround != 0;
    burnsOut = self->buttons.accel && self->buttons.brake && self->boost == 0 && self->wheelsOnGround != 0;
    skids = drifts || burnsOut || (racer->brake > 0.4f && racer->wheelsDown != 0);
    racer->slideSide = drifts ? self->driftDir : 0;
    racer->hopPause = burnsOut && racer->forwardSpeed > -2.0f ? 2 : 0;
    if (skids) {
        obj->particleFlags |= racer->slideSide > 0 ? 0x1400 : racer->slideSide < 0 ? 0x2800 : 0x3000;
    }
    for (i = 2; i < DS_WHEELS; i++) {
        if (racer->wheelSurfaces[i] == NO_SURFACE) {
            continue;
        }
        if ((skids && racer->forwardSpeed < -2.0f) || racer->hopPause != 0) {
            obj->particleFlags |= gSurfaceSkidParticles[SURFACE_LOOKS(racer->wheelSurfaces[i])] << (i - 2);
        }
        if (racer->forwardSpeed < -2.0f) {
            obj->particleFlags |= gSurfaceDriveParticles[SURFACE_LOOKS(racer->wheelSurfaces[i])] << (i - 2);
        }
    }
    if (drifts || burnsOut) {
        if (racer->skidSound == NULL) {
            soundPlayAt(1, obj->trans.x, obj->trans.y, obj->trans.z, &racer->skidSound);
        } else {
            soundSetReverbAt(racer->skidSound, obj->trans.x, obj->trans.y, obj->trans.z);
        }
    } else if (racer->skidSound != NULL) {
        soundStop(racer->skidSound);
    }
}

/* it lands: the sound and the squeeze of this game */
static void ShowLanding(Object *obj, Racer *racer, s32 updateRate) {
    s32 volume;

    if (racer->wheelsDown == 0 && racer->floatTime == 0) {
        if (obj->velY < 0.0f && racer->airState < 25) {
            racer->airState += updateRate;
        }
        return;
    }
    if (racer->airState >= 6 && gRacerCountdown == 0) {
        volume = (racer->airState << 1) + 50;
        if (racer->wheelsDown != 0) {
            soundPlay(174, &racer->landSound);
            soundSetVolumeOf(174, racer->landSound, volume);
        } else {
            racerPlaySound(obj, 175);
            obj->particleFlags |= 0x30;
        }
        racer->stretchWanted = 1.0f - (racer->airState - 5) * 0.02f;
    }
    racer->airState = 0;
}

/* flames: they go out by themselves when the boost is over */
static void ShowBoost(DsDriver *driver, Object *obj, Racer *racer) {
    const DsBoost *kind;
    const BoostEffect *flame;
    DsRacer *self;
    s32 ticks;
    s32 bit;

    self = &driver->self;
    ticks = 0;
    if (self->boost > 0) {
        kind = &gDsTables->boosts[self->boostKind];
        ticks = self->boost / (self->buttons.accel ? kind->use : kind->idleUse) * 2 + 1;
        if (ticks > MOST_TICKS) {
            ticks = MOST_TICKS;
        }
    }
    racer->boostTime = ticks;
    driver->boostTime = ticks;
    if (ticks != 0) {
        racer->boostKind = (racer->boostKind & 3) | (racer->aNotHeld != 0 ? 4 : 0);
        return;
    }
    flame = assetOwn(ASSET_BOOSTS);
    flame = &flame[racer->racerIndex];
    bit = racer->vehicle == 0 ? 16 : racer->vehicle == 1 ? 10 : 9;
    if (racer->boostKind & 4) {
        if (flame->state > 0 || flame->size > 0.0f) {
            obj->particleFlags |= 1 << (bit + 1);
        }
    } else if ((flame->state == 2 && flame->size < 0.5f) || (flame->state < 2 && flame->size > 0.0f)) {
        obj->particleFlags |= 1 << bit;
    }
}

/* the car's front wheels, the plane's propeller and wheels, the hovercraft's fan */
static void ShowParts(DsRacer *self, const DsPose *pose, Object *obj, s32 updateRate) {
    Object *part;
    s32 i;

    if (obj->attach == NULL) {
        return;
    }
    if (self->vehicle == DS_CAR) {
        for (i = 2; i < DS_WHEELS && obj->attach->count >= DS_WHEELS; i++) {
            obj->attach->objects[i]->trans.yaw = pose->frontWheels;
        }
        return;
    }
    if (self->vehicle == DS_HOVER) {
        if (obj->attach->count == 1) {
            part = obj->attach->objects[0];
            part->trans.yaw = pose->fan;
            part->modelIndex = (part->modelIndex + gTickWhole) & 1;
        }
        return;
    }
    if (obj->attach->count < 3) {
        return;
    }
    part = obj->attach->objects[2];
    part->trans.yaw = 0x4000;
    part->modelIndex += gTickWhole;
    if (part->modelIndex >= part->header->numberOfModelIds) {
        part->modelIndex = 0;
    }
    for (i = 0; i < 2; i++) {
        part = obj->attach->objects[i];
        if (self->wheelsOnGround || self->height < 0x99A) {
            part->trans.y = part->trans.y > 0.0f ? part->trans.y - tickStep(1.0f, updateRate) : 0.0f;
            part->trans.flags &= ~OBJECT_HIDDEN;
        } else if (part->trans.y < 20.0f) {
            part->trans.y += tickStep(1.0f, updateRate);
        } else {
            part->trans.flags |= OBJECT_HIDDEN;
        }
    }
}

/* how the driver sits: his steering goes from one side to the other as that game counts it */
static void ShowDriver(DsRacer *self, const DsPose *pose, Object *obj, Racer *racer, s32 updateRate) {
    if (self->vehicle == DS_CAR) {
        carUpdateAnimation(obj, racer, updateRate);
    } else {
        obj->animationId = 0;
        racer->animationState = 0;
    }
    if (racer->animationState == 0 && obj->animationId == 0) {
        obj->animFrame = MIN(pose->steers * STEER_LENGTH, STEER_LENGTH - 1);
    }
}

/* the tick of such a racer, in the place of carUpdate, hoverUpdate and planeUpdate */
void dsDriverUpdate(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer) {
    static const s8 sCameras[DS_VEHICLES] = { 0, 4, 1 };
    DsDriver *driver;
    DsRacer *self;
    DsPose pose;
    f32 sine;
    f32 cosine;
    f32 ahead;
    f32 depth;
    s32 boostTime;
    s32 lost;
    s32 i;

    driver = &gDsDrivers[racer->racerIndex];
    self = &driver->self;
    TakeOver(driver, obj, racer);
    if (racer->magnetTime == 0 && racer->boostTime != driver->boostTime && racer->boostTime > 0) {
        NoteBoost(driver, racer, FALSE);
    }
    racer->boostTime = driver->boostTime;
    if (racer->airZipperHit != 0) {
        TakeAirZipper(driver, obj, racer);
    }
    if (racer->vehicle == 0) {
        carUpdateWheels(obj, racer, updateRateF);
    }
    racerUpdateGaze(obj, racer, updateRate);
    racerFollowStick(racer, 0, updateRateF);
    racerSetAxes(obj, racer);
    racerUpdateGravity(obj, racer);
    racerUpdatePedals(racer);
    boostTime = racer->boostTime;
    racerUseItem(obj, racer, updateRate);
    if (racer->boostTime != boostTime && racer->boostTime > 0) {
        NoteBoost(driver, racer, TRUE);
    }
    TakeHit(driver, obj, racer);
    NotePressed(driver);

    if (gTickRate == 2 || gTickWhole) {
        Step(driver, obj, racer);
    }
    pose = driver->to;
    if (gTickRate != 2 && gTickWhole) {         /* half of the frame's way in this tick, the other half in the next */
        pose.x = (driver->from.x + pose.x) * 0.5f;
        pose.y = (driver->from.y + pose.y) * 0.5f;
        pose.z = (driver->from.z + pose.z) * 0.5f;
        pose.yaw = AngleBetween(driver->from.yaw, pose.yaw);
        pose.pitch = AngleBetween(driver->from.pitch, pose.pitch);
        pose.roll = AngleBetween(driver->from.roll, pose.roll);
        pose.heading = AngleBetween(driver->from.heading, pose.heading);
        pose.drawYaw = AngleBetween(driver->from.drawYaw, pose.drawYaw);
        pose.drawPitch = AngleBetween(driver->from.drawPitch, pose.drawPitch);
        pose.frontWheels = AngleBetween(driver->from.frontWheels, pose.frontWheels);
        pose.fan = AngleBetween(driver->from.fan, pose.fan);
        pose.steers = (driver->from.steers + pose.steers) * 0.5f;
    }
    lost = objectMove(obj, pose.x - obj->trans.x, pose.y - obj->trans.y, pose.z - obj->trans.z);
    obj->trans.yaw = pose.yaw;
    obj->trans.pitch = pose.pitch;
    obj->trans.roll = pose.roll;
    racer->heading = pose.heading;
    racer->bodyYaw = pose.yaw - pose.heading;
    racer->groundRoll = pose.roll;
    racer->lean = 0;
    racer->drawYaw = pose.drawYaw;
    racer->drawPitch = pose.drawPitch;
    racer->drawPitchWanted = pose.drawPitch;    /* that game lifts nothing that leans */
    racer->drawRoll = 0;
    obj->velX = self->velocity.x / SPEED;
    obj->velY = self->velocity.y / SPEED;
    obj->velZ = self->velocity.z / SPEED;
    sine = mathSinf(racer->heading);
    cosine = mathCosf(racer->heading);
    ahead = obj->velX * sine + obj->velZ * cosine;
    racer->forwardSpeed = ahead;
    racer->sideSpeed = obj->velX * cosine - obj->velZ * sine;
    racer->upSpeed = obj->velY;
    racer->slideYaw = 0;
    racer->bounceTime = 0;
    racer->cameraSpeedZoom -= (racer->cameraSpeedZoom + racer->forwardSpeed * 0.05) * racerShare(0.125);
    racer->steeringY = racer->steering;

    ShowWheels(driver, obj, racer);
    if (self->wheelsOnWater != 0) {
        depth = 0.0f;
        for (i = 0; i < DS_WHEELS; i++) {
            if (self->wheelWater[i] != DS_NO_WATER) {
                depth = MAX(depth, self->wheelWater[i] / UNIT - (obj->trans.y - 5.0f));
            }
        }
        racer->waterDepth = racer->vehicle == 1 ? MAX(depth, 0.5f) : depth;
        racer->floatTime = 5;
    } else if (racer->vehicle == 1) {
        racer->waterDepth = 0.0f;
        racer->floatTime = 0;
    }
    racer->slowTime = self->bubbleTime * 2;
    if (self->squashTime >= 0 && self->squashTime < 60) {
        racer->stretchWanted = 0.1f;
    }
    if (gTickRate == 2 || gTickWhole) {
        ShowBlow(self, obj, racer);
        if (self->squashTime == 60) {
            racerPlaySound(obj, 320);
        }
    }
    ShowLanding(obj, racer, updateRate);
    if (racer->boxEffect == 0) {
        obj->particleFlags |= racer->vehicle == 0 ? 0x400 : 0x100;
    }
    if (racer->vehicle == 0) {
        ShowTyres(self, obj, racer);
        if (racer->waterDepth > 14.0f && randomRange(0, 1)) {
            obj->particleFlags |= 0x300000;
        }
    } else if (racer->vehicle == 1) {
        racer->hopPause = self->hopping ? 2 : 0;
        ahead = obj->velX * obj->velX + obj->velY * obj->velY + obj->velZ * obj->velZ;
        if (self->wheelsOnWater != 0 && ahead > 16.0f) {
            obj->particleFlags |= (ahead < 80.0f ? 0xC : 0) | (ahead > 28.0f ? 3 : 0) | 0x40;
        }
    } else if (racer->forwardSpeed < -4.0f) {
        obj->particleFlags |= self->boost != 0 || self->buttons.drift ? 0xC0 : 0xC;
    }
    ShowBoost(driver, obj, racer);
    ShowParts(self, &pose, obj, updateRate);
    ShowDriver(self, &pose, obj, racer, updateRate);
    if (racer->playerIndex == 0 && racer->wheelsDown != 0 && (gRacerButtonsPressed & PAD_Z)) {
        for (i = 0; i < DS_WHEELS; i++) {
            if (racer->wheelSurfaces[i] == SURFACE_TALK) {
                gRacerTalkState = 2;
            }
        }
    }
    for (i = 0; i < DS_WHEELS; i++) {
        if (racer->wheelSurfaces[i] == SURFACE_BOOST) {
            if (self->boost < GOOD) {
                racerPlaySound(obj, SOUND_ZIPPER);
                racerPlayVoice(obj, SOUND_CHEER, 8, 130);
                rumbleStart(racer->playerIndex, 8);
            }
            racer->boostKind = 2;
            self->boostAside = FALSE;
            self->zipped = TRUE;
        }
    }
    if (racer->vehicle == 1) {
        hoverTurnCamera(obj, racer);
    }
    emittersUpdateRacer(obj, updateRate);
    racerSetCameraMode(obj, racer, sCameras[racer->vehicle], updateRateF);
    if (racer->vehicle == 0 && gRacerViews == 1 && racer->forwardSpeed > -3.0 && gameStateGet()->level != 37) {
        trackSetBatchFlags(1);
    }
    driver->x = obj->trans.x;
    driver->y = obj->trans.y;
    driver->z = obj->trans.z;
    driver->velX = obj->velX;
    driver->velY = obj->velY;
    driver->velZ = obj->velZ;
    for (i = 0; i < gDsSolidCount; i++) {
        if (gDsSolids[i].isHit) {
            gDsSolids[i].isHit = FALSE;
            dsLogHit(gDsSolids[i].thing, obj, &gDsSolids[i].hitNormal);
        }
    }
    if (lost) {
        racerPutAtLastCheckpoint(obj, racer);
        cameraMarkCut(cameraGetActive());
        driver->drives = FALSE;
    }
}
