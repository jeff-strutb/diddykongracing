/* penracers.cpp: the car, the hovercraft and the plane of the boss races and of the races driven with the pen. They
   drive like the usual ones, but fill their buttons from a control object (racecontrols.cpp): the car and the hovercraft
   turn towards a far point in the direction of the last line drawn, the plane follows the steering wheel. */
#include "ds.h"
#include "nitro.h"
#include "racecontrol.h"

extern "C" {

#define TURN_MASK 0xFFFFF
#define TURN_NEAR 0x5000                        /* nearer than this it does not steer */
#define TARGET_FAR 0x3E8000
#define CAR_GO_TIME 300
#define HOVER_GO_TIME 150
#define ITEM_BOOST 2
#define KEY_A 1
#define KEY_B 2
#define KEY_RIGHT 0x10
#define KEY_LEFT 0x20
#define KEY_UP 0x40
#define KEY_DOWN 0x80
#define KEY_X 0x400
#define KEY_Y 0x800

struct RaceMode { u8 pad00[0x1E]; s16 fade; };
struct LevelRecord { s32 word00, kind; Vec pos; s32 way; fx32 size; s32 choice; };
struct HitBox { u8 pad00[0x2C]; s32 player, group; };
struct HitInfo { u8 pad00[0x20]; HitBox *other; };
struct StunShow { u8 pad00[0xF0]; Racer *racer; };

extern u8 vtPenCar[], vtPenCarPart[], vtPenHover[], vtPenHoverPart[];
extern u8 gPad[];                         /* the list of pads */
extern void *gSetups;                        /* the records of the level */
extern RaceMode *gScene;
extern void *gObjects;                        /* the objects of the level */
extern s32 gLevel;                          /* what is played */

void *carInit(void *self);
void *hovercraftInit(void *self);
void carDestroy2(void *self);
void hovercraftDestroyBase(void *self);
void hoverDestroy2(void *self);
void carHandleHit(void *self, HitInfo *hit);
void hoverHit(void *self, HitInfo *hit);
void carDraw(void);
void hovercraftDraw(void);
void hoverDraw(void);
void carUpdate(void *self);
void hovercraftUpdate(void *self);
void racerStart(void *self);
void racerReadButtons(void *self, u16 pressed, u16 held);
void padReadUser(void *pads, RacerPad *pad);
LevelRecord *spawnerFindFirst(void *records, s32 kind);
void *objectListMakeOwn(void *objects, s32 kind, s32 a, fx32 x, fx32 y, fx32 z);
void objectFree(void *p);
void gameSceneFadeInMain(RaceMode *mode, s32 a);
fx32 fxAtan2(fx32 y, fx32 x);             /* the angle of a direction */
fx32 vecLengthSquared(const Vec *v);               /* the length times itself */
void vecZero(Vec *v);
BOOL drawIsMirrored(void);                       /* is the world mirrored? */
void bossMineBurst(MapObject *shot);
void bossMineThrow(MapObject *shot, fx32 speed, fx32 angle);
void bossBubbleTap(MapObject *bubble);

void penCarTurnTo(PenCar *self, const Vec *to);
void penCarAimAhead(PenCar *self);
void penCarSetTarget(PenCar *self, fx32 x, fx32 z);
void penHoverAimAhead(PenHover *self);
void penHoverSetTarget(PenHover *self, fx32 x, fx32 z);
void penHoverReadKeys(PenHover *self, u16 pressed, u16 held);
void penHoverFollowLine(PenHover *self);
void penPlaneStun(PenPlane *self);

static inline fx32 turnAbs(fx32 x) {
    s32 sign = x >> 31;
    return (x ^ sign) - sign;
}

static inline fx32 lengthSquared(const Vec *v) {
    return FX_MUL(v->x, v->x) + FX_MUL(v->y, v->y) + FX_MUL(v->z, v->z);
}

static inline void sceneFlash(RaceMode *scene) {
    scene->fade = 270;
    gameSceneFadeInMain(scene, 1);
}

static inline BOOL keyIsDown(u16 keys, u32 key) {
    return (keys & key) == key;
}

static inline BOOL keyEither(u16 keys, u32 a, u32 b) {
    BOOL down = TRUE;
    if (!(keys & a) && !(keys & b))
        down = FALSE;
    return down;
}

/* @implements ov3:020EA88C ds penCarInit */
PenCar *penCarInit(PenCar *self)
{
    carInit(self);
    *(void **) self = vtPenCar;
    *(void **) ((u8 *) self + 0x48) = vtPenCarPart;
    return self;
}

/* @implements ov3:020EA8A8 ds penCarDestroy */
PenCar *penCarDestroy(PenCar *self)
{
    carDestroy2(self);
    return self;
}

/* @implements ov3:020EA8B4 ds penCarDelete */
PenCar *penCarDelete(PenCar *self)
{
    carDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov3:020EA8C8 ds penCarStart */
void penCarStart(PenCar *self)
{
    racerStart(self);
    penCarAimAhead(self);
    self->target.y = 0;
    self->lineEnd.y = 0;
    self->waitTime = 0;
    self->lineState = LINE_FOLLOW;
    self->goTime = CAR_GO_TIME;
}

/* @implements ov3:020EA900 ds penCarTurnTo
   presses left or right until the point lies ahead */
void penCarTurnTo(PenCar *self, const Vec *to)
{
    fx32 heading = self->heading;
    fx32 turn = ((fxAtan2(to->x - self->pos.x, -(to->z - self->pos.z)) & TURN_MASK) - heading) << 12 >> 12;
    if (turnAbs(turn) >= TURN_NEAR) {
        BOOL left = FALSE;
        BOOL right = FALSE;
        if (turn < 0)
            left = TRUE;
        else if (turn >= 0)
            right = TRUE;
        self->buttons.left = left ? TRUE : FALSE;
        self->buttons.right = right ? TRUE : FALSE;
    }
}

/* @implements ov3:020EA970 ds penCarAimAhead
   straight on, as if a line had been drawn the way it goes */
void penCarAimAhead(PenCar *self)
{
    fx32 angle = 0x40000 - self->heading;
    penCarSetTarget(self, FX_CosIdx(angle >> 4), -FX_SinIdx(angle >> 4));
    self->lineEnd.x = self->target.x;
    self->lineEnd.z = self->target.z;
}

/* @implements ov3:020EA9B8 ds penCarSetTarget */
void penCarSetTarget(PenCar *self, fx32 x, fx32 z)
{
    self->target.x = FX_MulFunc(x, TARGET_FAR);
    self->target.z = FX_MulFunc(z, TARGET_FAR);
    self->target.x += self->pos.x;
    self->target.z += self->pos.z;
}

/* @implements ov3:020EA9FC ds penCarReadControl
   the buttons of this frame: a new line gives a new target (that end of it that lies ahead), going lasts for a while
   after the tyre was rubbed, a tap on the car itself uses the item, a tap on a thing on the map takes it */
void penCarReadControl(PenCar *self)
{
    Vec from, to, way, facing, end, away;
    u32 steer;
    u16 angleIdx;
    MapObject *object;
    MI_CpuFill8(&self->buttons, 0, sizeof(self->buttons));
    if (self->driveState == 1 || self->driveState == 2)
        return;
    if (self->control == NULL) {
        racerReadButtons(self, self->pad.pressed, self->pad.held);
        return;
    }
    self->control->getLine(&from, &to, &steer);
    if (steer & STEER_LINE) {
        self->lineState = LINE_FOLLOW;
        VEC_Subtract(&to, &from, &way);
        if (vecLengthSquared(&way) > 0x4000) {
            way.z = -way.z;
            VEC_Normalize(&way, &way);
            angleIdx = self->rot.y >> 4;
            facing.x = -FX_SinIdx(angleIdx);
            facing.y = 0;
            facing.z = FX_CosIdx(angleIdx);
            if (VEC_DotProduct(&facing, &way) < 0)
                end = from;
            else
                end = to;
            if (self->lineEnd.x != end.x || self->lineEnd.z != end.z) {
                VEC_Subtract(&end, &self->pos, &away);
                if (lengthSquared(&away) >= 0x19A) {
                    self->lineEnd.x = end.x;
                    self->lineEnd.z = end.z;
                    penCarSetTarget(self, away.x, away.z);
                }
            }
        }
    } else if (self->lineState == LINE_NONE) {
        penCarAimAhead(self);
        self->lineState = LINE_FOLLOW;
    }
    if (self->control->wantsGo())
        self->goTime = 0;
    self->buttons.brake = self->control->wantsBrake() && self->forwardSpeed >= 0;
    if (self->buttons.brake) {
        self->goTime = CAR_GO_TIME;
        penCarAimAhead(self);
    }
    if (self->goTime <= CAR_GO_TIME)
        self->goTime++;
    self->buttons.accel = self->goTime < CAR_GO_TIME ? TRUE : FALSE;
    if (self->lineState == LINE_FOLLOW)
        penCarTurnTo(self, &self->target);
    self->buttons.dropItem = keyIsDown(self->pad.pressed, self->buttonMap->dropItem);
    object = self->control->takeDoubleTapped();
    if (object != NULL) {
        if (object == (MapObject *) self) {
            self->buttons.useItem = TRUE;
            return;
        }
        if (object->kind == 0x93 || object->kind == 0x9A || object->kind == 0x9C || object->kind == 0x9B || object->kind == 0xB6) {
            object->take(0);
            if (object->kind == 0x93) {
                object->take(0);
                object->take(0);
                return;
            }
        } else if (object->kind == 0xE3 && self->item != ITEM_BOOST) {
            self->buttons.useItem = TRUE;
        }
    }
}

/* @implements ov3:020EACBC ds raceControlNeverGoes
   of the controls that have nothing to rub: the racer is not told to go */
BOOL raceControlNeverGoes(RaceControl *self)
{
    return FALSE;
}

/* @implements ov3:020EACC0 ds penCarHandleHit */
void penCarHandleHit(PenCar *self, HitInfo *hit)
{
    carHandleHit(self, hit);
}

/* @implements ov3:020EACC8 ds penCarUpdate
   ten frames after the line was lost it goes straight on */
void penCarUpdate(PenCar *self)
{
    carUpdate(self);
    if (self->lineState == LINE_LOST) {
        self->waitTime = 0;
        self->lineState = LINE_WAIT;
    }
    if (self->lineState == LINE_WAIT) {
        self->waitTime++;
        if (self->waitTime >= 10)
            self->lineState = LINE_NONE;
    }
}

/* @implements ov3:020EAD08 ds penCarReceive
   these races are not run over the network */
void penCarReceive(PenCar *self, u8 *message)
{
}

/* @implements ov3:020EAD0C ds penRacerGetLastWay */
s32 penRacerGetLastWay(Racer *self)
{
    return 99;
}

/* @implements ov3:020EAD10 ds penRacerGetFirstWay */
s32 penRacerGetFirstWay(Racer *self)
{
    return 0;
}

/* @implements ov3:020EAD14 ds penRacerDoNothing */
void penRacerDoNothing(Racer *self)
{
}

/* @implements ov3:020EAD18 ds penRacerStandStill */
void penRacerStandStill(Racer *self)
{
    self->velocity.x = 0;
    self->velocity.y = 0;
    self->velocity.z = 0;
}

/* @implements ov3:020EAD2C ds penCarSetTopSpeed */
void penCarSetTopSpeed(PenCar *self, fx32 speed)
{
    self->topSpeed = speed;
}

/* @implements ov3:020EAD38 ds penCarGetRadius */
fx32 penCarGetRadius(PenCar *self)
{
    return 0x785;
}

/* @implements ov3:020EAD40 ds penCarGetBackRadius */
fx32 penCarGetBackRadius(PenCar *self)
{
    return 0x666;
}

/* @implements ov3:020EAD48 ds penCarGetFrontRadius */
fx32 penCarGetFrontRadius(PenCar *self)
{
    return 0x4CD;
}

/* @implements ov3:020EAD50 ds penCarGetBodyRadius */
fx32 penCarGetBodyRadius(PenCar *self)
{
    return 0x666;
}

/* @implements ov3:020EAD58 ds penCarPartDraw
   from the second table at 0x48 to the whole car: the compiler's step */
asm void penCarPartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =carDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements ov3:020EAD74 ds penHoverInit */
PenHover *penHoverInit(PenHover *self)
{
    hovercraftInit(self);
    *(void **) self = vtPenHover;
    *(void **) ((u8 *) self + 0x48) = vtPenHoverPart;
    return self;
}

/* @implements ov3:020EAD90 ds penHoverDestroy */
PenHover *penHoverDestroy(PenHover *self)
{
    hovercraftDestroyBase(self);
    return self;
}

/* @implements ov3:020EAD9C ds penHoverDelete */
PenHover *penHoverDelete(PenHover *self)
{
    hovercraftDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov3:020EADB0 ds penHoverStart */
void penHoverStart(PenHover *self)
{
    racerStart(self);
    vecZero(&self->target);
    penHoverAimAhead(self);
    self->usesKeys = 0;
    self->goTime = HOVER_GO_TIME;
    self->waitTime = 0;
    self->lineState = LINE_FOLLOW;
    MI_CpuFill8(&self->buttons, 0, sizeof(self->buttons));
}

/* @implements ov3:020EADF0 ds penHoverAimAhead */
void penHoverAimAhead(PenHover *self)
{
    fx32 angle = 0x40000 - self->heading;
    penHoverSetTarget(self, FX_CosIdx(angle >> 4), -FX_SinIdx(angle >> 4));
    self->lineEnd.x = self->target.x;
    self->lineEnd.y = self->target.y;
    self->lineEnd.z = self->target.z;
}

/* @implements ov3:020EAE40 ds penHoverSetTarget */
void penHoverSetTarget(PenHover *self, fx32 x, fx32 z)
{
    self->target.x = FX_MulFunc(x, TARGET_FAR);
    self->target.z = FX_MulFunc(z, TARGET_FAR);
    self->target.x += self->pos.x;
    self->target.z += self->pos.z;
}

/* @implements ov3:020EAE84 ds penHoverReadControl
   while usesKeys is set it reads the cross and the buttons, although it has a control */
void penHoverReadControl(PenHover *self)
{
    MI_CpuFill8(&self->buttons, 0, sizeof(self->buttons));
    if (self->driveState == 1 || self->driveState == 2)
        return;
    if (self->control == NULL) {
        racerReadButtons(self, self->pad.pressed, self->pad.held);
        return;
    }
    if (self->usesKeys == 0) {
        penHoverFollowLine(self);
        return;
    }
    padReadUser(gPad, &self->pad);
    penHoverReadKeys(self, self->pad.pressed, self->pad.held);
}

/* @implements ov3:020EAEF0 ds penHoverUpdate */
void penHoverUpdate(PenHover *self)
{
    hovercraftUpdate(self);
    if (self->lineState == LINE_LOST) {
        self->waitTime = 0;
        self->lineState = LINE_WAIT;
    }
    if (self->lineState == LINE_WAIT) {
        self->waitTime++;
        if (self->waitTime >= 10)
            self->lineState = LINE_NONE;
    }
}

/* @implements ov3:020EAF38 ds penHoverReadKeys
   always goes; left and right by the cross, or by Y and A for the left hand */
void penHoverReadKeys(PenHover *self, u16 pressed, u16 held)
{
    BOOL left, right;
    self->buttons.accel = TRUE;
    left = (keyIsDown(held, KEY_LEFT) | keyIsDown(held, KEY_Y)) ? TRUE : FALSE;
    right = (keyIsDown(held, KEY_RIGHT) | keyIsDown(held, KEY_A)) ? TRUE : FALSE;
    if (drawIsMirrored()) {
        self->buttons.left = right;
        self->buttons.right = left;
    } else {
        self->buttons.left = left;
        self->buttons.right = right;
    }
}

/* @implements ov3:020EAFB0 ds penHoverTurnTo
   as the car does it, and goes */
void penHoverTurnTo(PenHover *self, const Vec *to)
{
    fx32 heading = self->heading;
    fx32 turn = ((fxAtan2(to->x - self->pos.x, -(to->z - self->pos.z)) & TURN_MASK) - heading) << 12 >> 12;
    if (turnAbs(turn) >= TURN_NEAR) {
        if (turn < 0)
            self->buttons.left = TRUE;
        else if (turn >= 0)
            self->buttons.right = TRUE;
    }
    self->buttons.accel = TRUE;
}

/* @implements ov3:020EB010 ds penHoverReceive */
void penHoverReceive(PenHover *self, u8 *message)
{
}

/* @implements ov3:020EB014 ds penHoverFollowLine
   like the car's; besides, what the boss throws can be tapped or flicked away */
void penHoverFollowLine(PenHover *self)
{
    Vec from, to, way, facing, end, away;
    u32 steer;
    s32 length;
    fx32 angle;
    u16 angleIdx;
    MapObject *object;
    self->control->getLine(&from, &to, &steer);
    if (steer & STEER_LINE) {
        self->lineState = LINE_FOLLOW;
        VEC_Subtract(&to, &from, &way);
        if (vecLengthSquared(&way) > 0x4000) {
            way.z = -way.z;
            VEC_Normalize(&way, &way);
            angleIdx = self->rot.y >> 4;
            facing.x = -FX_SinIdx(angleIdx);
            facing.y = 0;
            facing.z = FX_CosIdx(angleIdx);
            if (VEC_DotProduct(&facing, &way) < 0)
                end = from;
            else
                end = to;
            if (self->lineEnd.x != end.x || self->lineEnd.z != end.z) {
                VEC_Subtract(&end, &self->pos, &away);
                if (lengthSquared(&away) >= 0x19A) {
                    self->lineEnd.x = end.x;
                    self->lineEnd.z = end.z;
                    penHoverSetTarget(self, away.x, away.z);
                }
            }
        }
    } else if (self->lineState == LINE_NONE) {
        penHoverAimAhead(self);
        self->lineState = LINE_FOLLOW;
    }
    if (self->lineState == LINE_FOLLOW)
        penHoverTurnTo(self, &self->target);
    if (self->control->wantsGo())
        self->goTime = 0;
    if (self->goTime <= HOVER_GO_TIME)
        self->goTime++;
    self->buttons.accel = self->goTime < HOVER_GO_TIME ? TRUE : FALSE;
    self->buttons.brake = (self->control->wantsBrake() && self->hoverSpeed >= 0) ? TRUE : FALSE;
    if (self->buttons.brake)
        penHoverAimAhead(self);
    self->buttons.dropItem = keyIsDown(self->pad.pressed, self->buttonMap->dropItem);
    object = self->control->takeTapped();
    if (object != NULL) {
        if (object->kind == KIND_BOSS_SHOT_2) {
            self->control->jam();
            bossMineBurst(object);
        } else if (object->kind == KIND_BOSS_BUBBLE) {
            bossBubbleTap(object);
        }
    }
    object = self->control->takeDoubleTapped();
    if (object != NULL) {
        if (object == (MapObject *) self) {
            self->buttons.useItem = TRUE;
        } else if (object->kind == 0x93 || object->kind == 0x9A || object->kind == 0x9C || object->kind == 0x9B
                   || object->kind == 0xB6) {
            object->take(0);
        } else if (object->kind == 0xE4 && self->item != ITEM_BOOST) {
            self->buttons.useItem = TRUE;
        }
    }
    object = self->control->takeFlicked(&length, &angle);
    if (object != NULL && object->kind == KIND_BOSS_SHOT)
        bossMineThrow(object, 0x9C4, angle);
}

/* @implements ov3:020EB2D4 ds raceControlDoNotJam
   of the controls that nothing can jam */
void raceControlDoNotJam(RaceControl *self)
{
}

/* @implements ov3:020EB2D8 ds penHoverGetRadius */
fx32 penHoverGetRadius(PenHover *self)
{
    return 0x852;
}

/* @implements ov3:020EB2E0 ds penHoverGetBackRadius */
fx32 penHoverGetBackRadius(PenHover *self)
{
    return 0x666;
}

/* @implements ov3:020EB2E8 ds penHoverGetFrontRadius */
fx32 penHoverGetFrontRadius(PenHover *self)
{
    return 0x4CD;
}

/* @implements ov3:020EB2F0 ds penHoverGetBodyRadius */
fx32 penHoverGetBodyRadius(PenHover *self)
{
    return 0x666;
}

/* @implements ov3:020EB2F8 ds penHoverPartDraw */
asm void penHoverPartDraw(void)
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

/* @implements ov3:020EB314 ds penPlaneStart
   the level's record 0x6D is where the plane comes down after the race */
void penPlaneStart(PenPlane *self)
{
    LevelRecord *record;
    self->stunTime = 0;
    racerStart(self);
    record = spawnerFindFirst(gSetups, 0x6D);
    self->landAt.x = record->pos.x;
    self->landAt.y = 0;
    self->landAt.z = record->pos.z;
    self->landNode.pos.x = record->pos.x;
    self->landNode.pos.y = record->pos.y;
    self->landNode.pos.z = record->pos.z;
    self->landNode.size = record->size;
    self->landNode.way = record->way;
    self->landNode.choice = record->choice;
    self->pathNode = &self->landNode;
    self->landTime = 0;
    self->landed = FALSE;
}

/* @implements ov3:020EB394 ds penPlaneLand
   flies to its landing place, and stands still 25 frames after the wheels touch */
void penPlaneLand(PenPlane *self)
{
    if (!self->landed) {
        if (self->wheelsOnGround != 0) {
            self->landed = TRUE;
            self->landTime = 25;
        } else {
            self->steerTo(&self->landAt);
        }
    } else {
        self->landTime--;
        if (self->landTime == 0)
            self->standStill();
    }
}

/* @implements ov3:020EB3DC ds penPlaneReadControl
   the wheel on the touch screen steers, the buttons go and brake; a stunned plane only brakes */
void penPlaneReadControl(PenPlane *self)
{
    MI_CpuFill8(&self->buttons, 0, sizeof(self->buttons));
    if (self->driveState == 1 || self->driveState == 2) {
        if (self->driveState == 2)
            penPlaneLand(self);
        return;
    }
    if (self->stunTime > 0) {
        self->buttons.brake = TRUE;
    } else {
        u32 steer;
        BOOL left, right;
        if (self->control == NULL) {
            racerReadButtons(self, self->pad.pressed, self->pad.held);
            return;
        }
        left = FALSE;
        right = FALSE;
        self->control->getLine(NULL, NULL, &steer);
        if (steer & STEER_RIGHT)
            right = TRUE;
        else if (steer & STEER_LEFT)
            left = TRUE;
        if (drawIsMirrored()) {
            self->buttons.left = right;
            self->buttons.right = left;
        } else {
            self->buttons.left = left;
            self->buttons.right = right;
        }
        if (steer & STEER_HARD)
            self->buttons.hop = TRUE;
        if (steer & STEER_UP) {
            if (self->pad.upsideDown)
                self->buttons.down = TRUE;
            else
                self->buttons.up = TRUE;
        } else if (steer & STEER_DOWN) {
            if (self->pad.upsideDown)
                self->buttons.up = TRUE;
            else
                self->buttons.down = TRUE;
        }
        padReadUser(gPad, &self->pad);
        self->buttons.accel = keyEither(self->pad.held, KEY_UP, KEY_X) == TRUE ? TRUE : FALSE;
        self->buttons.brake = keyEither(self->pad.held, KEY_DOWN, KEY_B) == TRUE ? TRUE : FALSE;
    }
    if (self->control != NULL) {
        self->buttons.dropItem = keyIsDown(self->pad.pressed, self->buttonMap->dropItem);
        if (self->control->takeTapped() != NULL)
            self->buttons.useItem = TRUE;
    }
}

/* @implements ov3:020EB56C ds penPlaneHandleHit
   the things of group 0x1A do more here: on track 0x89 the plane is stunned and its race is lost */
void penPlaneHandleHit(PenPlane *self, HitInfo *hit)
{
    if (hit->other->group == 0x1A) {
        if (gLevel == 0x89) {
            if (self->hurtWait <= 0 && !self->inChute) {
                self->spinOut(0);
                self->setState(2);
                penPlaneStun(self);
                self->hurtWait = 150;
                sceneFlash(gScene);
            }
        } else if (gLevel == 0x87) {
            if (self->hurtWait <= 0 && !self->inChute) {
                self->setState(2);
                self->hurtWait = 150;
            }
        }
    } else {
        hoverHit(self, hit);
    }
}

/* @implements ov3:020EB5FC ds penPlaneStun */
void penPlaneStun(PenPlane *self)
{
    StunShow *show = (StunShow *) objectListMakeOwn(gObjects, 0x159, 4, self->pos.x, self->pos.y + 0x333, self->pos.z);
    show->racer = self;
    self->stunTime = 50;
}

/* @implements ov3:020EB638 ds penPlaneReceive */
void penPlaneReceive(PenPlane *self, u8 *message)
{
}

/* @implements ov3:020EB63C ds penPlaneGetRadius */
fx32 penPlaneGetRadius(PenPlane *self)
{
    return 0x800;
}

/* @implements ov3:020EB644 ds penPlaneGetBackRadius */
fx32 penPlaneGetBackRadius(PenPlane *self)
{
    return 0xA66;
}

/* @implements ov3:020EB64C ds penPlaneGetFrontRadius */
fx32 penPlaneGetFrontRadius(PenPlane *self)
{
    return 0x666;
}

/* @implements ov3:020EB654 ds penPlaneGetBodyRadius */
fx32 penPlaneGetBodyRadius(PenPlane *self)
{
    return 0xA66;
}

/* @implements ov3:020EB65C ds penPlaneGetLastWay */
s32 penPlaneGetLastWay(PenPlane *self)
{
    return 200;
}

/* @implements ov3:020EB660 ds penPlaneGetFirstWay */
s32 penPlaneGetFirstWay(PenPlane *self)
{
    return 100;
}

/* @implements ov3:020EB664 ds penPlaneGetPush */
fx32 penPlaneGetPush(PenPlane *self)
{
    return self->push;
}

/* @implements ov3:020EB670 ds penPlaneSetPush */
void penPlaneSetPush(PenPlane *self, fx32 push)
{
    self->push = push;
}

/* @implements ov3:020EB67C ds penPlaneDestroy */
PenPlane *penPlaneDestroy(PenPlane *self)
{
    hoverDestroy2(self);
    return self;
}

/* @implements ov3:020EB688 ds penPlaneDelete */
PenPlane *penPlaneDelete(PenPlane *self)
{
    hoverDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov3:020EB69C ds penPlanePartDraw */
asm void penPlanePartDraw(void)
{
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
