/* hovercraftdrive.cpp: how a hovercraft moves. The fan pushes it where its nose points, on land and on water with
   different power; the drag grows with the speed and the slope and has no direction, so it slides through the bends.
   In the air it does not turn, except after a hop. Its fan is a picture that swings with the steering. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "hovercraftview.h"

typedef struct { u8 pad00[0xC]; Vec pos; } HoverCamera;

/* where a picture stands: its place in the world and the matrix made of it */
typedef struct { Vec rot, pos; fx32 scale; u8 work[0x70]; } SpriteBase;
typedef struct { Vec turn, pos; s32 frame; Mtx43 mtx; } SpritePart;
typedef struct { s32 f[9]; } SpritePicture;

typedef struct { u8 pad00[0x3C]; fx32 heading; u8 pad40[0x8C]; Vec at, right, velocity; } HoverTrail;    /* CC, D8, E4 */

extern const SurfaceKind surfaceKinds[5];
extern u8 raceIsOver;

extern fx32 vecLengthSquared(const Vec *v);                                        /* the length, squared */
extern BOOL surfaceTestHovercraft(u32 flags);
extern void hovercraftDraw(Hovercraft *self, HoverCamera *camera);
extern u32 animStateGetFrames(void *anim);
extern s32 assetGet(s32 file);
extern s32 divideSmall(s32 a, s32 n);
extern void texFlipInit(FanSprite *sprite, s32 file, BOOL inVram);
extern void textureAnimShow(FanSprite *sprite, SpritePicture *out, s32 frame, HoverCamera *camera, Vec *pos, s32 id);
extern void pictureDrawSquare(Mtx43 *matrix, GXDLInfo *info, SpritePicture *picture, u16 colour);
extern s32 soundPlaySimple(s16 sound, s32 volume, s32 a, s32 b);
extern BOOL soundIsPlaying(s32 sound);
extern void soundStop(s32 sound);
extern void soundSetVolume(s32 sound, s32 volume);
extern void soundSetPitch(s32 sound, s32 pitch);
extern void soundGetListener(Vec *ear, Vec *right);
extern void twinTrailEmit(HoverTrail *trail, u16 colour, fx32 a, fx32 b, s32 c);
extern void racerSlowDown(Racer *self, s32 frames);
extern void racerThrowAside(Racer *self, fx32 by, BOOL a);
extern void racerHandleHit(Racer *self, void *hit);
extern void racerSetDust(Racer *self, Trail **dust, s32 which, const Vec *left, const Vec *right);
extern void racerSlideOff(Racer *self, const Vec *normal, const Vec *move, const Vec *at, Vec *velocity, Vec *out,
                          const Vec *was, s64 part);
extern BOOL racerIsPlayer(Racer *self);
extern BOOL racerIsComputer(Racer *self);
extern BOOL racerIsMine(Racer *self);
extern void racerGetStream(Racer *self, Vec *push);
extern BOOL racerFindWater(Racer *self, fx32 *height);
extern void racerGetWind(Racer *self, Vec *push);
extern void spriteBaseSet(HoverCamera *camera, SpriteBase *base, Vec *eye, s32 order);
extern void spritePartSet(SpriteBase *base, SpritePart *part, s32 order);
extern BOOL sceneIsCoinRace(s32 track);
extern BOOL freezeIsOn(void);

void hovercraftGetGravity(Hovercraft *self, Vec *out);
void hovercraftGetForward(Hovercraft *self, Vec *out, fx32 turn);
void hovercraftGetSlope(Hovercraft *self, fx32 *out);
void hovercraftMeasure(Hovercraft *self, Vec *way, fx32 *flat, fx32 *side);
void hovercraftGetDrag(Hovercraft *self, fx32 slope, Vec *way, Vec *out);
void hovercraftLimitSpeed(Hovercraft *self, Vec *way);
void hovercraftSteer(Hovercraft *self);

static inline void hoverCopy(Vec *to, const Vec *from)
{
    to->x = from->x;
    to->y = from->y;
    to->z = from->z;
}

static inline void hoverSet(Vec *v, fx32 x, fx32 y, fx32 z)
{
    v->x = x;
    v->y = y;
    v->z = z;
}

static inline fx32 hoverAbs(fx32 x)
{
    fx32 sign = x >> 31;

    return (x ^ sign) - sign;
}

static inline BOOL hoverStands(Hovercraft *self) { return self->groundWheels | self->waterWheels ? TRUE : FALSE; }

/* @implements main:0202CE30 ds hovercraftDrive
   what pushes it, and what slows it, are summed up apart: slowing alone never turns a speed around. A boost drives by
   itself, engine and brake do nothing then */
void hovercraftDrive(Hovercraft *self)
{
    Vec push, braking, stream, wind, drag, velocity, forward, way, gravity;
    fx32 slope, water;
    BOOL stands = hoverStands(self);
    s32 i;

    vecZero(&push);
    vecZero(&braking);
    vecZero(&wind);
    vecZero(&stream);
    vecZero(&velocity);
    vecZero(&drag);
    vecZero(&way);
    if (self->hopTime) {
        self->hopTime--;
        self->hopTime = fxClamp(self->hopTime, 0, 5);
    } else if (stands) {
        self->hopping = 0;
    }
    hovercraftGetForward(self, &forward, 0);
    hovercraftGetSlope(self, &slope);
    hovercraftMeasure(self, &way, &self->flatSpeed, &self->sideSpeed);
    hovercraftSteer(self);
    if (stands || self->noFriction) {
        if (self->boost) {
            vecScale(self->boostSpeed, &forward, &push);
        } else {
            if (self->buttons.accel && !self->bubbleTime && self->flatSpeed < self->topSpeed)
                vecScale(self->wheelsOnWater ? self->waterPower : self->power, &forward, &push);
            if (self->buttons.brake && stands)
                vecScale(!racerIsPlayer(self) ? -0x148 : -0xA4, &self->velocity, &braking);
        }
    }
    if (self->velocity.y && self->wheelsOnWater == 4 && !self->bubbleTime && !self->hopping) {
        for (i = 0; i < 4; i++)
            self->wheelFall[i] += self->velocity.y;
        self->velocity.y = 0;
    }
    racerGetStream(self, &stream);
    if (self->flatSpeed < self->topSpeed)
        racerGetWind(self, &wind);
    hovercraftGetGravity(self, &gravity);
    hoverCopy(&velocity, &self->velocity);
    VEC_Add(&push, &stream, &push);
    VEC_Add(&push, &wind, &push);
    VEC_Add(&push, &gravity, &push);
    VEC_Add(&push, &velocity, &velocity);
    hovercraftGetDrag(self, slope, &way, &drag);
    self->velocity.x = braking.x + (velocity.x + drag.x);
    if ((velocity.x ^ self->velocity.x) < 0)
        self->velocity.x = 0;
    self->velocity.y = braking.y + (velocity.y + drag.y);
    if ((velocity.y ^ self->velocity.y) < 0)
        self->velocity.y = 0;
    self->velocity.z = braking.z + (velocity.z + drag.z);
    if ((velocity.z ^ self->velocity.z) < 0)
        self->velocity.z = 0;
    hovercraftLimitSpeed(self, &way);
    if (racerFindWater(self, &water)) {
        fx32 below = water - self->pos.y;

        if (below < 0x1800 && self->velocity.y > 0) {
            s32 part = fxClamp(below, 0, 0x1800) / 0x1800;

            self->velocity.y = FX_MulFunc(part, self->velocity.y);
        }
    }
}

/* @implements main:0202D0C4 ds hovercraftUpdateSound
   the fan's note rises with the engine on, and falls back; the player also hears his motor, by the speed */
void hovercraftUpdateSound(Hovercraft *self)
{
    Vec flat = self->velocity;
    Vec ear, right;
    fx32 part, turning;
    BOOL mine;
    s32 low, high, fanVolume, player, motorVolume, volume;

    flat.y = 0;
    part = fxClamp(FX_Div(VEC_Mag(&flat), self->topSpeed), 0, 0x1000);
    soundGetListener(&ear, &right);
    mine = racerIsMine(self);
    low = mine ? -0x1CCD : 0x19A;
    high = mine ? -0x333 : 0x1000;
    playersGetLocal();
    fanVolume = 0x7AF;
    motorVolume = 0x4A9;
    if (self->soundOn) {
        s32 want, step;

        player = self->player;
        if (player != playersGetLocal() || raceIsOver) {
            fanVolume = soundGetVolumeAt(0x7AF, &self->pos, &ear, 0x79000, 34);
            motorVolume = FX_MulFunc(soundGetVolumeAt(0x4A9, &self->pos, &ear, 0x79000, 34), 0x1333);
        }
        if (!soundIsPlaying(self->motorSound))
            self->motorSound = 0;
        if (!soundIsPlaying(self->fanSound))
            self->fanSound = 0;
        if (mine) {
            s32 pitch;

            if (!self->motorSound)
                self->motorSound = soundPlaySimple(0xDE, motorVolume, 0x7F, 0);
            else
                soundSetVolume(self->motorSound, motorVolume);
            pitch = 0;
            if (self->motorSound && self->flatSpeed >= 0)
                pitch = FX_MulFunc(part, 0x1400) - 0x333;
            self->motorPitch = fxStep(self->motorPitch, pitch, 0x250);
            soundSetPitch(self->motorSound, self->motorPitch - 0x578);
        }
        if (!self->fanSound) {
            if (mine)
                self->fanSound = soundPlaySimple(0x10D, fanVolume, 0x7F, 0);
            else
                self->fanSound = soundPlaySimple(0xDD, fanVolume, 0x7F, 0);
        }
        if (self->buttons.accel) {
            s32 more = 0;

            if (part > 0xF33)
                more = 0x666;
            want = high + more;
            if (self->fanPitch > high)
                step = 4;
            else
                step = 0x3D;
        } else {
            want = low;
            step = 0x66;
        }
        if (self->hitWall) {
            self->fanPitch -= 0x333;
            if (self->fanPitch < low)
                self->fanPitch = low;
            self->hitWall = 0;
        }
        self->fanPitch = fxStep(self->fanPitch, want, step);
        turning = fxClamp(FX_Div(self->fanPitch - low, high - low), 0, 0x1000);
        if (racerIsMine(self))
            volume = FX_MulFunc(FX_MulFunc(fanVolume, 0x1000 - FX_MulFunc(turning, 0x5C3)), 0x800);
        else
            volume = FX_MulFunc(fanVolume, 0x1000 - FX_MulFunc(turning, 0x266));
        soundSetPitch(self->fanSound, self->fanPitch);
        soundSetVolume(self->fanSound, volume);
    } else {
        if (self->fanSound)
            soundStop(self->fanSound);
        if (self->motorSound)
            soundStop(self->motorSound);
        self->fanSound = 0;
        self->motorSound = 0;
    }
}

/* @implements main:0202D388 ds hovercraftUpdateDust */
void hovercraftUpdateDust(Hovercraft *self)
{
    Vec left, right;

    modelGetPointAt(&self->body, self->leftBone, &self->bones, &left);
    modelGetPointAt(&self->body, self->rightBone, &self->bones, &right);
    VEC_Subtract(&left, &self->pos, &left);
    VEC_Subtract(&right, &self->pos, &right);
    racerSetDust(self, &self->dust[0], 1, &left, &right);
    racerSetDust(self, &self->dust[1], 2, &left, &right);
    racerSetDust(self, &self->dust[2], 3, &left, &right);
}

static inline void trailSetWay(void *trail, fx32 x, fx32 y, fx32 z)
{
    HoverTrail *t = (HoverTrail *) trail;

    t->velocity.x = x;
    t->velocity.y = y;
    t->velocity.z = z;
}

static inline void trailTurnWay(void *trail, const Vec *way)
{
    HoverTrail *t = (HoverTrail *) trail;

    t->velocity.x = way->x;
    t->velocity.y = way->y;
    t->velocity.z = way->z;
}

/* a jet of the spray, thrown back at an angle to the heading */
#define HOVER_SPRAY(angle) \
    c = fxSinCos(angle, &s); \
    vecTurnY(&back, &out, s, c); \
    ((HoverTrail *) self->trail)->heading = angle; \
    trailTurnWay(self->trail, &out); \
    twinTrailEmit((HoverTrail *) self->trail, colour, 0xB33, 0xE66, 26)

/* @implements main:0202D414 ds hovercraftUpdateTrail
   dust or spray in the colour of the ground: every second frame above a speed of 0.75, when it lands, and six jets to all
   sides when it comes down on water */
void hovercraftUpdateTrail(Hovercraft *self)
{
    s32 count, red, green, blue;
    bool splash = FALSE;
    BOOL makes;
    u32 surface;
    u16 colour;

    hoverCopy(&((HoverTrail *) self->trail)->at, &self->pos);
    ((HoverTrail *) self->trail)->heading = self->rot.y;
    trailSetWay(self->trail, 0, 0, 0);
    makes = FALSE;
    if (self->groundWheels || self->waterWheels) {
        BOOL landed = FALSE;

        if (self->groundWheels && !self->lastGroundWheels)
            landed = TRUE;
        if (self->waterWheels && !self->lastWaterWheels && !self->hopTime)
            splash = makes = TRUE;
        if (landed)
            makes = TRUE;
        if (hoverAbs(self->speed > 0xC00)) {
            self->trailTime++;
            if (self->trailTime > 1) {
                makes = TRUE;
                self->trailTime = 0;
            }
        }
    }
    if (!makes)
        return;
    surface = self->surface & 0xF800;
    count = 0;
    red = 0;
    green = 0;
    blue = 0;
    if (self->waterWheels) {
        red = 31;
        green = 31;
        blue = 31;
    }
    if (surface == 0x800) {
        const SurfaceKind *kind = &surfaceKinds[1];

        count++;
        red = kind->red;
        green = kind->green;
        blue = kind->blue;
    } else {
        if (surface & 0x1000) {
            const SurfaceKind *kind = &surfaceKinds[2];

            count++;
            red = kind->red;
            green = kind->green;
            blue = kind->blue;
        }
        if (surface & 0x2000) {
            const SurfaceKind *kind = &surfaceKinds[3];

            count++;
            red = kind->red;
            green = kind->green;
            blue = kind->blue;
        }
        if (surface & 0x4000) {
            const SurfaceKind *kind = &surfaceKinds[4];

            count++;
            red = kind->red;
            green = kind->green;
            blue = kind->blue;
        }
        if (sceneIsBoss(gLevel) && (surface & 0x8000)) {
            const SurfaceKind *kind = &surfaceKinds[3];

            count++;
            red = kind->red;
            green = kind->green;
            blue = kind->blue;
        }
    }
    if (count > 1) {
        s32 share = divideSmall(0x1000, count);

        red = red * share >> 12;
        green = green * share >> 12;
        blue = blue * share >> 12;
    }
    colour = red | green << 5 | blue << 10;
    if (splash) {
        Vec back, out;
        fx32 s, c;

        back.x = 0;
        back.y = 0;
        back.z = -0x400;
        HOVER_SPRAY(self->rot.y - 0x20000);
        HOVER_SPRAY(self->rot.y + 0x20000);
        HOVER_SPRAY(self->rot.y - 0x34000);
        HOVER_SPRAY(self->rot.y + 0x34000);
        HOVER_SPRAY(self->rot.y);
        HOVER_SPRAY(self->rot.y);
    } else {
        twinTrailEmit((HoverTrail *) self->trail, colour, 0x400, 0xE66, 26);
    }
}

/* @implements main:0202D7DC ds hovercraftHandleHit */
void hovercraftHandleHit(Hovercraft *self, void *hit)
{
    racerHandleHit(self, hit);
}

/* @implements main:0202D7E4 ds hovercraftInitFan
   the last three kinds of parts have a fan of their own */
void hovercraftInitFan(Hovercraft *self)
{
    s32 file = 0xD62;
    BOOL inVram;

    switch (self->setup->kit.parts) {
    case 5:
        file = 0x1108;
        break;
    case 6:
        file = 0x1109;
        break;
    case 7:
        file = 0x110A;
        break;
    }
    inVram = sceneIsRace(gLevel) || sceneIsCoinRace(gLevel);
    texFlipInit(&self->fan, assetGet(file), inVram);
}

/* @implements main:0202D850 ds hovercraftDrawFan
   turns at half speed with the engine off. The fans of the last three parts have no pictures of turning */
void hovercraftDrawFan(Hovercraft *self, HoverCamera *camera, GXDLInfo *info)
{
    SpriteBase base;
    SpritePart part;
    SpritePicture picture;
    s32 parts, light;
    fx32 turn;

    hoverCopy(&base.rot, &self->rot);
    base.scale = self->scale.x;
    hoverCopy(&base.pos, &self->pos);
    spriteBaseSet(camera, &base, &camera->pos, 3);
    turn = FX_MulFunc(FX_Div(0x3C000 - self->fanTurn, 0x78000), -0x50000) + 0x28000;
    part.frame = 0;
    part.turn.y = 0x385;
    part.turn.x = turn + 0x40000;
    part.turn.z = 0x1000;
    if (self->scale.x != self->scale.y)
        part.turn.z = FX_Div(self->scale.y, self->scale.x);
    modelGetPointAt(&self->body, 6, &self->bones, &part.pos);
    spritePartSet(&base, &part, 3);
    if (!freezeIsOn()) {
        if (self->buttons.accel)
            self->fanFrame--;
        else if (gTime & 2)
            self->fanFrame--;
        if (self->fanFrame < 0)
            self->fanFrame = 3;
    }
    parts = self->setup->kit.parts;
    if (parts != 5 && parts != 6 && parts != 7)
        part.frame += self->fanFrame << 4;
    textureAnimShow(&self->fan, &picture, part.frame, camera, &part.pos, self->player + 1);
    light = FX_MulFunc(31, self->light);
    pictureDrawSquare(&part.mtx, info, &picture, light | light << 5 | light << 10);
}

/* @implements main:0202D990 ds hovercraftTurnAround */
void hovercraftTurnAround(Hovercraft *self, s32 frames, BOOL toRight)
{
    racerSlowDown(self, frames);
    racerThrowAside(self, randomBetween(&self->random, -0x4CD, 0x4CD) + 0x1000, TRUE);
}

/* @implements main:0202D9C0 ds hovercraftUpdateSpeed */
void hovercraftUpdateSpeed(Hovercraft *self)
{
    self->speed = 0;
    if (vecLengthSquared(&self->velocity))
        self->speed = VEC_Mag(&self->velocity);
}

/* @implements main:0202D9E8 ds hovercraftGetWheelHeight */
fx32 hovercraftGetWheelHeight(Hovercraft *self)
{
    return 0x30A;
}

/* @implements main:0202D9F0 ds hovercraftGetGravity
   on the ground only the part along it, the less the steeper; none on water, in a bubble or while it hops */
void hovercraftGetGravity(Hovercraft *self, Vec *out)
{
    if (self->wheelsOnGround && self->moved) {
        fx32 slope = FX_Sqrt(self->up.x * self->up.x + self->up.z * self->up.z) >> 6;
        fx32 pull = FX_MulFunc(FX_MulFunc(0x548, fxCos(fxAtan2(self->up.y, slope))), 0x99A);
        fx32 dot;

        out->x = 0;
        out->y = -pull;
        out->z = 0;
        dot = VEC_DotProduct(out, &self->up);
        out->x = (fx32) (((s64) (out->x << 12) - (s64) self->up.x * dot) >> 12);
        out->y = (fx32) (((s64) (out->y << 12) - (s64) self->up.y * dot) >> 12);
        out->z = (fx32) (((s64) (out->z << 12) - (s64) self->up.z * dot) >> 12);
    } else if (self->waterWheels) {
        out->x = 0;
        out->y = 0;
        out->z = 0;
    } else if (!self->bubbleTime && !self->hopTime) {
        out->x = 0;
        out->y = -0x548;
        out->z = 0;
    } else {
        vecZero(out);
    }
}

/* @implements main:0202DB14 ds hovercraftGetForward */
void hovercraftGetForward(Hovercraft *self, Vec *out, fx32 turn)
{
    fx32 s, c;

    out->x = 0;
    out->y = 0;
    out->z = -0x1000;
    if (self->wheelsOnGround) {
        c = fxSinCos(self->pitch, &s);
        vecTurnX(out, out, s, c);
    }
    c = fxSinCos(-(self->heading + turn), &s);
    vecTurnY(out, out, s, c);
}

/* @implements main:0202DB70 ds hovercraftGetSlope
   the square of a sine: one on level ground, none on a wall */
void hovercraftGetSlope(Hovercraft *self, fx32 *out)
{
    fx32 slope = FX_Sqrt(self->up.x * self->up.x + self->up.z * self->up.z) >> 6;

    slope = hoverAbs(fxSin(fxAtan2(self->up.y, slope)));
    *out = slope * slope >> 12;
}

/* @implements main:0202DBB0 ds hovercraftGetSurfaceTest
   the test that tells which triangles of the course count for a hovercraft */
void *hovercraftGetSurfaceTest(Hovercraft *self)
{
    return (void *) surfaceTestHovercraft;
}

/* @implements main:0202DBB8 ds hovercraftSlideOff */
void hovercraftSlideOff(Hovercraft *self, const Vec *normal, const Vec *move, const Vec *at, Vec *velocity, Vec *out,
                        const Vec *was, s64 part)
{
    self->hitWall = 1;
    racerSlideOff(self, normal, move, at, velocity, out, was, part);
}

/* @implements main:0202DBE4 ds hovercraftSteerTo
   the computer's: brakes above the speed the course allows, and lets go of the engine to turn more than a right angle */
void hovercraftSteerTo(Hovercraft *self, Vec *target)
{
    Vec way;
    fx32 turn;

    VEC_Subtract(target, &self->pos, &way);
    turn = self->heading;
    turn = ((fxAtan2(way.x, -way.z) & 0xFFFFF) - turn) << 12 >> 12;
    if (self->speed > FX_MulFunc(FX_MulFunc(HOVER_PATH_SPEED(self) << 12, 16), self->topSpeed))
        self->buttons.brake = TRUE;
    else
        self->buttons.accel = TRUE;
    if (hoverAbs(turn) > 0x4000) {
        if (hoverAbs(turn) > 0x40000)
            self->buttons.accel = FALSE;
        if (turn < 0)
            self->buttons.left = TRUE;
        else if (turn >= 0)
            self->buttons.right = TRUE;
    }
}

/* @implements main:0202DC88 ds hovercraftMeasure
   the way it goes, and how fast over the ground. The first value for that is written over at once */
void hovercraftMeasure(Hovercraft *self, Vec *way, fx32 *flat, fx32 *side)
{
    *flat = 0;
    vecZero(way);
    if (!vecIsZero(&self->velocity)) {
        Mtx33 turn;
        Vec ahead;
        fx32 s, c;

        self->speed = vecToUnit(&self->velocity, way);
        c = fxSinCos(FX_Atan2(self->velocity.z, self->velocity.x), &s);
        MTX_RotAxis33(&turn, &self->up, s, c);
        MTX_MultVec33(&self->forward, &turn, &ahead);
        *flat = self->speed * VEC_DotProduct(&ahead, way) >> 12;

        Vec level = self->velocity;

        level.y = 0;
        *flat = VEC_Mag(&level);
    }
    *side = 0x1000;
}

/* @implements main:0202DD30 ds hovercraftGetDrag */
void hovercraftGetDrag(Hovercraft *self, fx32 slope, Vec *way, Vec *out)
{
    if (self->groundWheels | self->waterWheels) {
        fx32 part = fxClamp(FX_Div(self->speed, 0x1000), 0x20, 0x1000);

        vecScale(FX_MulFunc(-FX_MulFunc(0x150, part), slope), way, out);
    } else if (self->bubbleTime) {
        vecZero(out);
    }
}

/* @implements main:0202DD8C ds hovercraftLimitSpeed */
void hovercraftLimitSpeed(Hovercraft *self, Vec *way)
{
    self->speed = VEC_Mag(&self->velocity);
    if (self->speed > 0x9000) {
        VEC_Normalize(&self->velocity, way);
        vecScale(0x9000, way, &self->velocity);
        self->speed = 0x9000;
    }
}

/* the sign of a turn as the game writes it: a float that is made fixed */
#define HOVER_FX(x) ((fx32) ((x) > 0 ? (x) * 4096.0f + 0.5f : (x) * 4096.0f - 0.5f))
#define HOVER_SIGN(x) HOVER_FX((x) < 0 ? -1.0f : 1.0f)

/* @implements main:0202DDD8 ds hovercraftSteer
   the computer's also turns its speed along with the nose, and everyone's does while it hops */
void hovercraftSteer(Hovercraft *self)
{
    self->hop();
    if (self->buttons.left || (self->buttons.right && !self->bubbleTime)) {
        self->rudder = fxStep(self->rudder, self->buttons.right ? self->turnMost : -self->turnMost, 0x666);
        if (self->buttons.hop || self->hopping || self->wheelsOnGround || self->wheelsOnWater || self->noFriction) {
            self->turnSpeed = fxStep(self->turnSpeed, self->buttons.right ? self->turnMost : -self->turnMost, 0x1000);
            self->heading = self->heading + self->turnSpeed & 0xFFFFF;
        }
        if (racerIsComputer(self) || (gRaceKind == 3 && sceneIsBoss(gLevel))) {
            Mtx33 turn;
            Vec up;
            fx32 s, c;

            up.x = 0;
            up.y = 0x1000;
            up.z = 0;
            c = fxSinCos(FX_MulFunc(-self->turnSpeed, 0xB33), &s);
            MTX_RotAxis33(&turn, &up, s, c);
            MTX_MultVec33(&self->velocity, &turn, &self->velocity);
        }
        if (self->hopping) {
            Mtx33 turn;
            Vec up;
            fx32 s, c;

            up.x = 0;
            up.y = 0x1000;
            up.z = 0;
            c = fxSinCos(FX_MulFunc(-self->turnSpeed, 0x99A), &s);
            MTX_RotAxis33(&turn, &up, s, c);
            MTX_MultVec33(&self->velocity, &turn, &self->velocity);
        }
        if (racerIsComputer(self)) {
            fx32 part = FX_Div(hoverAbs(self->turnSpeed), self->turnMost);
            fx32 most = FX_MulFunc(part, 0x1E000);
            fx32 turnSpeed = self->turnSpeed;

            self->shakeHeading = fxStep(self->shakeHeading, FX_MulFunc(most, HOVER_SIGN(turnSpeed)), 0xCCD);
            most = FX_MulFunc(part, 0x2D000);
            turnSpeed = self->turnSpeed;
            self->fanTurn = fxStep(self->fanTurn, FX_MulFunc(most, HOVER_SIGN(turnSpeed)), 0x5000);
        }
    } else {
        self->fanTurn = fxApproach(self->fanTurn, 0, 0x333);
        self->rudder = fxStep(self->rudder, 0, 0x666);
        self->turnSpeed = fxStep(self->turnSpeed, 0, 0x2000);
    }
}

/* @implements main:0202E0AC ds hovercraftGetSteerFrame */
s32 hovercraftGetSteerFrame(Hovercraft *self, void *anim)
{
    s32 last = animStateGetFrames(anim) - 1;

    if (last < 0)
        last = 0;
    return FX_MulFunc(FX_Div(self->turnMost - self->rudder, self->turnMost << 1), last << 12);
}

/* @implements main:0202E0D8 ds hovercraftUpdateWeight
   up to one more by the speed */
void hovercraftUpdateWeight(Hovercraft *self)
{
    if (self->speed)
        self->bodySphere.weight = self->stats->weight + fxClamp(FX_Div(self->speed, self->topSpeed), 0, 0x1000);
    else
        self->bodySphere.weight = self->stats->weight;
}

/* @implements main:0202E11C ds hovercraftFreeEngine */
void hovercraftFreeEngine(Hovercraft *self)
{
}

/* @implements main:0202E120 ds hovercraftChooseEngine */
void hovercraftChooseEngine(Hovercraft *self)
{
}

/* @implements main:0202E124 ds hovercraftHop
   higher from water. The button must be let go of between two */
void hovercraftHop(Hovercraft *self)
{
    _Bool stands = self->groundWheels | self->waterWheels;

    if (self->hopTime == 0 && stands && !self->inChute) {
        if (self->buttons.hop && self->hopReleased) {
            Vec ear, right;
            fx32 rise;

            self->hopHeading = self->heading;
            self->hopTime = 5;
            rise = 0x900;
            if (self->wheelsOnWater)
                rise = FX_MulFunc(rise, 0x199A);
            if (self->velocity.y > 0)
                self->velocity.y += rise;
            else
                self->velocity.y = rise;
            self->wheelsOnGround = 0;
            self->wheelsOnWater = 0;
            self->groundWheels = 0;
            self->waterWheels = 0;
            self->hopReleased = 0;
            self->hopping = 1;
            soundGetListener(&ear, &right);
            soundPlaySimple(0x116, soundGetVolumeAt(0x7AF, &self->pos, &ear, 0x79000, 34), 0, 0);
        } else if (!self->hopReleased && !self->buttons.hop) {
            self->hopReleased = 1;
        }
    }
}

/* @implements main:0202E210 ds hovercraftUpdateBonus
   for a slipstream */
void hovercraftUpdateBonus(Hovercraft *self)
{
    self->topSpeedBonus = self->slip * 0x1000 >> 12;
    self->powerBonus = self->slip * 0x200 >> 12;
}

/* @implements main:0202E230 ds hovercraftSetTopSpeed */
void hovercraftSetTopSpeed(Hovercraft *self, fx32 speed)
{
    self->topSpeed = speed;
}

/* @implements main:0202E238 ds hovercraftGetWallRadius */
fx32 hovercraftGetWallRadius(Hovercraft *self)
{
    return 0x852;
}

/* @implements main:0202E240 ds hovercraftGetBackRadius */
fx32 hovercraftGetBackRadius(Hovercraft *self)
{
    return 0x666;
}

/* @implements main:0202E248 ds hovercraftGetFrontRadius */
fx32 hovercraftGetFrontRadius(Hovercraft *self)
{
    return 0x4CD;
}

/* @implements main:0202E250 ds hovercraftGetBodyRadius */
fx32 hovercraftGetBodyRadius(Hovercraft *self)
{
    return 0x666;
}

/* @implements main:0202E258 ds hovercraftDrawFromDrawable
   the same, called through the drawable part, 0x48 bytes into the object */
asm void hovercraftDrawFromDrawable(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =hovercraftDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
