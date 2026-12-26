/* car.cpp: the car, one of the three kinds of racer: how it drives, how its wheels, its sound and its picture follow.
   carDrive is the heart of it. Each frame it turns the velocity after the steering, adds engine, brakes, drift, slope
   and drag to it, and turns the nose. A drift (driftDir) starts with the drift button at speed and steers by itself;
   held long enough with the wheel turned into it, the car turns around. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "random.h"
#include "racer.h"

typedef Racer Car;

typedef struct { s32 sound; fx32 pitch, pitchRange; } CarEngine;

typedef struct { s32 bone; fx32 size; } CarWheel;

/* where a picture stands: its place in the world and the matrix made of it */
typedef struct { Vec rot, pos; fx32 scale; u8 work[0x70]; } SpriteBase;
typedef struct { Vec turn, pos; s32 frame; Mtx43 mtx; } SpritePart;
typedef struct { s32 f[9]; } SpritePicture;

typedef struct { u8 pad00[0xC]; Vec pos; } Camera;

extern const CarEngine gCarEngines[3];       /* two for the computer's cars, the last is the player's */
extern u8 gCarEngineUsed[2];                    /* the first two are in use */
extern const CarWheel gCarWheels[4];
extern const void *vtCar[];
extern const void *vtCarPart[];
extern Random gRandom;
extern u32 gFrame;                          /* the frame counter */
extern s32 gLevel;                          /* the track */
extern u8 raceIsOver;

extern s32 fxClamp(s32 x, s32 low, s32 high);
extern fx32 fxLerp(fx32 a, fx32 b, fx32 t);
extern fx32 fxApproach(fx32 a, fx32 b, fx32 t);
extern fx32 fxStep(fx32 a, fx32 b, fx32 step);
extern fx32 divideS32(fx32 a, fx32 b);
extern void mtx33FromAngles(Mtx33 *m, const Vec *rot);
extern void vecScale(fx32 s, const Vec *v, Vec *out);
extern BOOL vecIsZero(const Vec *v);
extern void vecZero(Vec *v);
extern fx32 vecToUnit(const Vec *v, Vec *out);              /* to the length of one; returns the length */
extern fx32 fxSin(fx32 angle);          /* sine */
extern fx32 fxCos(fx32 angle);          /* cosine */
extern fx32 fxSinCos(fx32 angle, fx32 *sin);
extern fx32 fxAtan2(fx32 y, fx32 x);      /* the angle of a direction */
extern s32 playersGetLocal(void);
extern void drawListBegin(GXDLInfo *l);
extern void drawListEnd(GXDLInfo *l);
extern void keptListBegin(s32 size, s16 *id, GXDLInfo *l);
extern void keptListDraw(s32 id);
extern void keptListKeep(s32 id);
extern void keptListEnd(s32 id, GXDLInfo *l);
extern void racerMove(Car *self);
extern BOOL sceneIsRace(s32 track);
extern BOOL sceneIsTajRace(s32 track);
extern BOOL surfaceTestCar(u32 flags);
extern u32 animStateGetFrames(void *x);
extern void animPlayerUpdate(void *anim, s32 which, fx32 speed);
extern BOOL animPlayerGetLoops(void *anim);
extern s32 assetGet(s32 file);
extern void modelSetFlip(RacerModel *m, s32 which, s32 frame);
extern void modelGetPointAt(RacerModel *m, s32 bone, void *bones, Vec *out);
extern void modelFinish(RacerModel *m, GXDLInfo *l);
extern void modelBegin(RacerModel *m, Vec *eye, void *bones, GXDLInfo *l);
extern void modelPose(RacerModel *m, void *anim, Vec *eye, void *bones, GXDLInfo *l, s32 detail);
extern void texFlipInit(RacerSprite *s, s32 file, BOOL inVram);
extern void texFlipDestroy(RacerSprite *s);
extern void textureAnimShow(RacerSprite *s, SpritePicture *out, s32 frame, Camera *cam, Vec *pos, s32 id);
extern s32 drawBudgetPayCar(Camera *cam, Vec *pos);
extern s32 drawBudgetPayShadow(Camera *cam, Vec *pos);
extern void pictureDrawSquare(Mtx43 *m, GXDLInfo *l, SpritePicture *p, u16 color);
extern s32 soundPlaySimple(s16 sound, s32 pitch, s32 volume, s32 x);
extern s32 soundPlay(s16 sound, s32 pitch, s32 volume, s32 x, s32 pan, s32 speed, s32 y, s32 z);
extern BOOL soundIsPlaying(s32 sound);
extern void soundStop(s32 sound);
extern void soundSetVolume(s32 sound, s32 volume);
extern void soundSetPan(s32 sound, u16 pan);
extern void soundSetPitch(s32 sound, s32 pitch);
extern void soundGetListener(Vec *pos, Vec *right);
extern s32 soundGetVolumeAt(s32 volume, Vec *pos, Vec *ear, fx32 range, s32 x);
extern void objectFree(void *p);
extern void wheelTrailSetHot(RacerTrail *t, BOOL on);
extern void markTrailDraw(RacerSkid *s, GXDLInfo *l);
extern fx32 speedGetDrag(fx32 speed, fx32 top, fx32 range, fx32 power, fx32 grip);
extern void racerVecFromFine(Vec *v, Vec *out);
extern void racerDestroy2(Car *self);
extern void racerHandleHit(Car *self, void *x);
extern BOOL racerGetDrag(Car *self, fx32 *drag, fx32 t);
extern BOOL racerIsVisible(Car *self, Camera *cam);
extern void racerDrawShadow(Car *self, GXDLInfo *l);
extern u8 racerIsComputer(Car *self);
extern BOOL racerIsMine(Car *self);
extern void racerUpdateState(Car *self);
extern void racerGetStream(Car *self, Vec *out);
extern BOOL racerFindWater(Car *self, fx32 *height);
extern void racerClearItems(Car *self);
extern void spriteBaseSet(Camera *cam, SpriteBase *b, Vec *eye, s32 mode);
extern void spritePartSet(SpriteBase *b, SpritePart *p, s32 mode);
extern BOOL sceneIsCoinRace(s32 track);

#define FX_MUL_DOWN(a, b) ((fx32) (((s64) (a) * (b)) >> 12))    /* no rounding */

void carTurnWheel(Car *self, s32 wheel, fx32 by);
void carDrawWheels(Car *self, Camera *cam, GXDLInfo *l);

static inline s32 carAbs(s32 x) {
    s32 sign = x >> 31;
    return (x ^ sign) - sign;
}

static inline fx32 carMul(fx32 a, fx32 b) {
    return a * b >> 12;
}

/* the same, on its own copy of a */
static inline fx32 carMulCopy(fx32 a, fx32 b) {
    a *= b;
    return a >> 12;
}

static inline void carVecSet(Vec *v, fx32 x, fx32 y, fx32 z) {
    v->x = x;
    v->y = y;
    v->z = z;
}

static inline BOOL carBothPedals(Car *self) {
    return self->accel && self->brake;
}

static inline BOOL carSpinsWheels(Car *self) {
    return carBothPedals(self) && !self->boost;
}

static inline BOOL carIsThrown(Car *self) {
    return self->thrown != 0 && self->thrown < FX_ONE;
}

/* @implements main:02029468 ds carUpdateState
   the driver looks back while the car rolls backwards */
void carUpdateState(Car *self) {
    BOOL again;
    if (self->forwardSpeed < -0x400) {
        if (self->state != 6)
            self->setState(6);
    } else if (self->state == 6)
        self->setState(7);
    do {
        again = FALSE;
        switch (self->state) {
        case 6:
            animPlayerUpdate(self->anim, 2, 0x380);
            break;
        case 7:
            animPlayerUpdate(self->anim, 2, -0x500);
            if (animPlayerGetLoops(self->anim)) {
                self->setState(0);
                again = TRUE;
            }
            break;
        default:
            racerUpdateState(self);
            break;
        }
    } while (again);
}

/* @implements main:020294F8 ds carUpdateWheels
   a wheel in the air hangs lower; all turn with the speed. With both pedals down the back wheels alone spin,
   with the brake the front ones stand still */
void carUpdateWheels(Car *self) {
    s32 i;
    fx32 turn, speed;
    for (i = 0; i < 4; i++) {
        if (self->wheelGround[i] == WHEEL_IN_AIR) {
            self->wheelStretch[i] -= 0x80;
            if (self->wheelStretch[i] < 0x1000)
                self->wheelStretch[i] = 0x1000;
        } else {
            self->wheelStretch[i] += 0x80;
            if (self->wheelStretch[i] > 0x1800)
                self->wheelStretch[i] = 0x1800;
        }
    }
    turn = self->forwardSpeed * 0x140 >> 8;
    if (self->brake && !self->accel) {
        if (self->forwardSpeed < 0) {
            carTurnWheel(self, 2, turn);
            carTurnWheel(self, 3, turn);
            speed = -self->forwardSpeed;
            if (speed > 0x2000)
                speed = 0x2000;
            turn = speed * 0x140 >> 8;
            carTurnWheel(self, 0, turn);
            carTurnWheel(self, 1, turn);
        } else {
            turn = -(self->forwardSpeed * 0x140) >> 8;
            carTurnWheel(self, 0, turn);
            carTurnWheel(self, 1, turn);
        }
    } else if ((self->accel && self->brake) || (self->accel && !self->brake)) {
        if (self->brake) {
            if (self->forwardSpeed >= 0) {
                carTurnWheel(self, 0, turn);
                carTurnWheel(self, 1, turn);
            } else {
                speed = -self->forwardSpeed;
                if (speed > 0x1000)
                    speed = 0x1000;
                speed = FX_Div(speed, 0x1000);
                turn = -(speed * 0x140) >> 8;
                carTurnWheel(self, 0, turn);
                carTurnWheel(self, 1, turn);
            }
        } else {
            carTurnWheel(self, 2, turn);
            carTurnWheel(self, 3, turn);
            if (self->forwardSpeed >= 0) {
                carTurnWheel(self, 0, turn);
                carTurnWheel(self, 1, turn);
            } else {
                speed = -self->forwardSpeed;
                if (speed > 0x1000)
                    speed = 0x1000;
                speed = FX_Div(speed, 0x1000);
                turn = -(speed * 0x140) >> 8;
                carTurnWheel(self, 0, turn);
                carTurnWheel(self, 1, turn);
            }
        }
    } else if (!self->accel && !self->brake) {
        carTurnWheel(self, 2, turn);
        carTurnWheel(self, 3, turn);
        carTurnWheel(self, 0, turn);
        carTurnWheel(self, 1, turn);
    }
}

/* @implements main:020296D8 ds carFreeEngine
   gives the engine's sound back for another car */
void carFreeEngine(Car *self) {
    s32 i;
    if (self->soundOn) {
        for (i = 0; i < 2; i++) {
            if (self->engineSoundId == gCarEngines[i].sound) {
                gCarEngineUsed[i] = 0;
                self->engineSoundId = 0;
                return;
            }
        }
    }
}

/* @implements main:0202971C ds carChooseEngine
   the player has an engine of his own, the others take one that is free */
void carChooseEngine(Car *self) {
    s32 i;
    s32 player = self->player;
    if (player == playersGetLocal()) {
        i = 2;
    } else {
        u32 n;
        s32 count = 0;
        for (s32 k = 0; k < 2; k++) {
            if (!gCarEngineUsed[k])
                count++;
        }
        n = randomBelow(&gRandom, count);
        for (i = 0; i < 2; i++) {
            if (!gCarEngineUsed[i]) {
                if (n == 0) {
                    gCarEngineUsed[i] = 1;
                    break;
                }
                n--;
            }
        }
    }
    self->engineSoundId = gCarEngines[i].sound;
    self->enginePitch = gCarEngines[i].pitch;
    self->enginePitchRange = gCarEngines[i].pitchRange;
}

/* @implements main:020297C8 ds carUpdateSound
   the engine by distance, side and pedals, and the player's squeal of tyres in a drift, a turn or before a jump ends */
void carUpdateSound(Car *self) {
    Vec ear, right, way, side;
    s32 volume = 0;
    s32 pan = 0;
    if (self->soundOn) {
        s32 player = self->player;
        if (player == playersGetLocal() && !raceIsOver) {
            volume = 80;
            pan = 64;
        } else {
            soundGetListener(&ear, &right);
            VEC_Subtract(&self->pos, &ear, &way);
            volume = soundGetVolumeAt(90, &self->pos, &ear, 0x79000, 34);
            if (volume > 0) {
                way.y = 0;
                if (!vecIsZero(&way)) {
                    VEC_Normalize(&way, &way);
                    side.x = -right.z;
                    side.y = 0;
                    side.z = right.x;
                    pan = (FX_MulFunc(VEC_DotProduct(&side, &way), 0x40000) >> 12) + 64;
                }
            }
        }
    }
    if (self->soundOn && volume) {
        s32 squeal, pitch;
        fx32 rev, speed;
        if (!soundIsPlaying(self->engineSound)) {
            self->engineSound = soundPlay(self->engineSoundId, 0x1000, 127, 0, 64, 0x1000, 0, 64);
            soundSetVolume(self->engineSound, 0);
        }
        if (self->engineSound) {
            soundSetVolume(self->engineSound, FX_MulFunc(volume << 12, 32));
            soundSetPan(self->engineSound, pan);
            if (self->wheelsOnGround || self->wheelsOnWater) {
                if (self->forwardSpeed >= 0) {
                    if (self->brake)
                        rev = 0;
                    else {
                        rev = FX_Div(self->forwardSpeed, self->topSpeed);
                        rev = FX_MUL_DOWN(rev, self->enginePitchRange);
                    }
                } else {
                    if (self->accel) {
                        rev = 0;
                    } else {
                        if (self->forwardSpeed < -0x2000)
                            self->forwardSpeed = -0x2000;
                        rev = FX_Div(carAbs(self->forwardSpeed), self->topSpeed);
                        rev = FX_MUL_DOWN(rev, self->enginePitchRange);
                    }
                }
            } else {
                rev = 0;
                if (self->accel || self->brake)
                    rev = self->enginePitchRange;
            }
            if (rev < 0)
                rev = 0;
            if (rev > self->enginePitchRange)
                rev = self->enginePitchRange;
            self->engineRev = fxStep(self->engineRev, rev, 0xFA);
            soundSetPitch(self->engineSound, self->engineRev + self->enginePitch);
        }
        squeal = 0;
        pitch = 0;
        speed = self->speed;
        if (speed > self->topSpeed)
            speed = self->topSpeed;
        if (self->wheelsOnGround && speed > 0x400) {
            if (self->brake) {
                squeal = speed * 40 >> 12;
                pitch = (self->speed * 128 >> 12) + 600;
                if (self->forwardSpeed < 0) {
                    if (self->forwardSpeed < 0) {
                        if (self->forwardSpeed < -0x2000) {
                            fx32 over = -0x2000 - self->forwardSpeed;
                            squeal = over * 20 >> 12;
                            pitch = (over * 128 >> 12) + 800;
                        } else {
                            squeal = 0;
                            pitch = 0;
                        }
                    } else {
                        squeal = self->forwardSpeed * 20 >> 12;
                        pitch = (self->forwardSpeed * 128 >> 12) + 800;
                    }
                }
            } else {
                fx32 side = carMul(carAbs(self->sideSpeed), 60);
                squeal = carMul(carMulCopy(side, speed), 0x480);
                pitch = speed * 0xC00 >> 16;
            }
        }
        if (self->event && self->event->kind == 10) {
            fx32 left = self->event->time - self->boost;
            if (left < 0x14000) {
                left = 20 - (left >> 12);
                if (left < 4)
                    squeal = 127 - (4 - left) * 10;
                else
                    squeal = 127;
                pitch = 1500;
            }
        }
        if (squeal >= 5 && !self->finished) {
            if (racerIsMine(self)) {
                if (!soundIsPlaying(self->skidSound)) {
                    self->skidSound = soundPlaySimple(14, 0x1000, 127, 0);
                    soundSetVolume(self->skidSound, 0);
                }
                if (squeal > 127)
                    squeal = 127;
                soundSetPitch(self->skidSound, pitch - 800);
                soundSetVolume(self->skidSound, FX_MulFunc(squeal << 12, 32));
            }
        } else if (self->skidSound) {
            soundStop(self->skidSound);
            self->skidSound = 0;
        }
    } else {
        if (self->engineSound) {
            soundStop(self->engineSound);
            self->engineSound = 0;
        }
        if (self->skidSound) {
            soundStop(self->skidSound);
            self->skidSound = 0;
        }
    }
}

/* @implements main:02029B4C ds carUpdateTrail
   dust from the back wheels while the car is slow or off the ground's two back wheels */
void carUpdateTrail(Car *self) {
    if (self->trail) {
        if (self->flags & 3) {
            BOOL standing = FALSE;
            Vec v;
            if (self->wheelGround[1] != WHEEL_IN_AIR && self->wheelGround[0] != WHEEL_IN_AIR) {
                wheelTrailSetHot(self->trail, TRUE);
                standing = TRUE;
            } else {
                wheelTrailSetHot(self->trail, FALSE);
            }
            if ((standing || self->speed < 0xA00) && !(self->flags & 0x10) && self->visible) {
                RacerTrail *t;
                self->trail->active = TRUE;
                modelGetPointAt(&self->body, 7, self->bones, &self->trail->left);
                modelGetPointAt(&self->body, 6, self->bones, &self->trail->right);
                self->trail->heading = self->rot.y;
                if (standing)
                    racerVecFromFine(&self->velocity, &v);
                else
                    vecZero(&v);
                t = self->trail;
                t->velocity.x = v.x;
                t->velocity.y = v.y;
                t->velocity.z = v.z;
            } else {
                self->trail->active = FALSE;
            }
        } else {
            self->trail->active = FALSE;
        }
    }
}

/* @implements main:02029C50 ds carHandleHit
   the car adds nothing to what every racer does */
void carHandleHit(Car *self, void *x) {
    racerHandleHit(self, x);
}

/* @implements main:02029C58 ds carTurnWheel */
void carTurnWheel(Car *self, s32 wheel, fx32 by) {
    self->wheelTurn[wheel] += by;
}

/* @implements main:02029C68 ds carDestroy */
Car *carDestroy(Car *self) {
    *(const void **) self = vtCar;
    self->vtDrawable = vtCarPart;
    soundStop(self->engineSound);
    soundStop(self->skidSound);
    texFlipDestroy(&self->wheelSprite[0]);
    texFlipDestroy(&self->wheelSprite[1]);
    texFlipDestroy(&self->wheelSprite[2]);
    texFlipDestroy(&self->wheelSprite[3]);
    racerDestroy2(self);
    return self;
}

/* @implements main:02029CCC ds carDelete */
Car *carDelete(Car *self) {
    *(const void **) self = vtCar;
    self->vtDrawable = vtCarPart;
    soundStop(self->engineSound);
    soundStop(self->skidSound);
    texFlipDestroy(&self->wheelSprite[0]);
    texFlipDestroy(&self->wheelSprite[1]);
    texFlipDestroy(&self->wheelSprite[2]);
    texFlipDestroy(&self->wheelSprite[3]);
    racerDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:02029D38 ds carDestroy2 */
Car *carDestroy2(Car *self) {
    *(const void **) self = vtCar;
    self->vtDrawable = vtCarPart;
    soundStop(self->engineSound);
    soundStop(self->skidSound);
    texFlipDestroy(&self->wheelSprite[0]);
    texFlipDestroy(&self->wheelSprite[1]);
    texFlipDestroy(&self->wheelSprite[2]);
    texFlipDestroy(&self->wheelSprite[3]);
    racerDestroy2(self);
    return self;
}

/* @implements main:02029D9C ds carDraw
   skid marks, wheels, body, driver. Body and driver are compiled once into a display list that stays */
void carDraw(Car *self, Camera *cam) {
    GXDLInfo l;
    s32 i;
    if (!self->visible)
        return;
    racerIsVisible(self, cam);
    drawListBegin(&l);
    for (i = 0; i < 4; i++)
        markTrailDraw(&self->skid[i], &l);
    if (!self->hidden) {
        carDrawWheels(self, cam, &l);
        if (drawBudgetPayShadow(cam, &self->pos)) {
            BOOL lights;
            racerDrawShadow(self, &l);
            lights = self->brake;
            if (lights)
                self->brakeTime = gFrame;
            if (!racerIsMine(self) && gFrame - self->brakeTime < 10)
                lights = TRUE;
            modelSetFlip(&self->body, 0, lights);
        }
        modelBegin(&self->body, &cam->pos, self->bones, &l);
    }
    drawListEnd(&l);
    if (!self->hidden) {
        s32 detail;
        if (self->bodyList == -1) {
            keptListBegin(self->body.listSize, &self->bodyList, &l);
            modelFinish(&self->body, &l);
            keptListEnd(self->bodyList, &l);
        }
        keptListDraw(self->bodyList);
        drawListBegin(&l);
        detail = drawBudgetPayCar(cam, &self->pos);
        modelPose(&self->driver, self->anim, &cam->pos, self->bones, &l, detail);
        drawListEnd(&l);
        if (self->driverList == -1) {
            keptListBegin(self->driver.listSize, &self->driverList, &l);
            modelFinish(&self->driver, &l);
            keptListEnd(self->driverList, &l);
        }
        keptListDraw(self->driverList);
    } else {
        keptListKeep(self->bodyList);
        keptListKeep(self->driverList);
    }
}

/* @implements main:02029F34 ds carInitWheels */
void carInitWheels(Car *self) {
    s32 file = assetGet(0x501);
    s32 i;
    for (i = 0; i < 4; i++) {
        texFlipInit(&self->wheelSprite[i], file, sceneIsRace(gLevel) || sceneIsCoinRace(gLevel));
        self->wheelStretch[i] = 0x1000;
    }
}

/* @implements main:02029F90 ds carDrawWheels
   the wheels are flat pictures with four steps of turning, the front ones (the last two) turn with the steering */
void carDrawWheels(Car *self, Camera *cam, GXDLInfo *l) {
    SpriteBase base;
    SpritePart part;
    SpritePicture picture;
    s32 i, light, color;
    base.rot.x = self->rot.x;
    base.rot.y = self->rot.y;
    base.rot.z = self->rot.z;
    base.scale = self->scale.x;
    base.pos.x = self->pos.x;
    base.pos.y = self->pos.y;
    base.pos.z = self->pos.z;
    spriteBaseSet(cam, &base, &cam->pos, 3);
    light = FX_MulFunc(31, self->light);
    color = (u16) (light | light << 5 | light << 10);
    for (i = 0; i < 4; i++) {
        modelGetPointAt(&self->body, gCarWheels[i].bone, self->bones, &part.pos);
        part.turn.y = gCarWheels[i].size;
        part.turn.y = part.turn.y * self->wheelStretch[i] >> 13;
        part.turn.z = 0x1000;
        if (self->scale.x != self->scale.y)
            part.turn.z = FX_Div(self->scale.y, self->scale.x);
        part.turn.x = 0;
        if (i >= 2)
            part.turn.x = FX_MulFunc(0x800 - self->frontWheelTurn, 0x24000);
        spritePartSet(&base, &part, 3);
        part.frame += ((u32) (-self->wheelTurn[i] >> 12) & 3) << 4;
        textureAnimShow(&self->wheelSprite[i], &picture, part.frame, cam, &part.pos, self->player + 1);
        pictureDrawSquare(&part.mtx, l, &picture, color);
    }
}

/* @implements main:0202A0A8 ds carSteerTo
   the computer's pedals and steering toward a place. A car that stands too long backs up for a while */
void carSteerTo(Car *self, Vec *target) {
    Vec way;
    fx32 turn, away, angle, top;
    VEC_Subtract(target, &self->pos, &way);
    turn = self->heading;
    angle = fxAtan2(way.x, -way.z) & RACER_ANGLE_MASK;
    turn = (angle - turn) << 12 >> 12;
    if (self->stuckTime <= 200 || self->reverseTime > 200) {
        top = FX_MulFunc(FX_MulFunc(self->pathNode->speed << 12, 16), self->topSpeed);
        if (self->pathNode->speed != 255 && self->speed > top)
            self->brake = TRUE;
        else
            self->accel = TRUE;
        away = carAbs(turn);
        if (away > 0x4000) {
            if (away > 0x40000) {
                self->accel = TRUE;
                self->brake = TRUE;
            }
            if (away > 0x60000 && !(self->flags & 3))
                self->heading = angle;
            if (turn < 0)
                self->steerLeft = TRUE;
            else if (turn >= 0)
                self->steerRight = TRUE;
        }
    } else {
        self->brake = TRUE;
        self->reverseTime++;
        if (self->reverseTime > 200) {
            self->reverseTime = 0;
            self->stuckTime = 0;
        }
    }
}

/* @implements main:0202A1BC ds carGetHopSpeed */
s32 carGetHopSpeed(Car *self) {
    return 0x214;
}

/* @implements main:0202A1C4 ds carUpdateLean
   the angles the car is drawn with, and how far the front wheels are turned */
void carUpdateLean(Car *self) {
    BOOL into, half, straight;
    fx32 lean, left, right, middle, to;
    racerMove(self);
    self->rot.x = self->pitch + self->spinFall;
    self->rot.y = -(self->leanBump + (self->heading + self->leanSteer) & RACER_ANGLE_MASK);
    self->rot.z = self->roll;
    if (self->driftDir && self->control != 1) {
        lean = 0x16000;
        if (self->sideSpeed > 0)
            lean = -0x16000;
        self->driftLean = fxApproach(self->driftLean, lean, 0x19A);
    } else
        self->driftLean = fxApproach(self->driftLean, 0, 0x19A);
    into = TRUE;
    half = self->driftDir == -1 && self->steerRight;
    if (!half && !(self->driftDir == 1 && self->steerLeft))
        into = FALSE;
    straight = FALSE;
    if (self->driftDir && !self->steerRight && !self->steerLeft)
        straight = TRUE;
    if (self->state) {
        self->frontWheelTurn = 0x800;
    } else {
        left = into ? 0xCCD : 0x1000;
        right = into ? 0x333 : 0;
        if (straight)
            middle = self->driftDir < 0 ? 0x1000 : self->driftDir > 0 ? 0 : 0x800;
        else
            middle = 0x800;
        if (self->control == 1)
            to = 0x800;
        else
            to = self->steerLeft ? left : self->steerRight ? right : middle;
        self->frontWheelTurn = fxApproach(self->frontWheelTurn, to, 0x148);
    }
    self->rot.y += self->driftLean;
    self->rot.y += self->spin;
}

/* @implements main:0202A33C ds carGetSurfaceTest
   the test that tells which triangles of the track count for a car */
void *carGetSurfaceTest(Car *self) {
    return surfaceTestCar;
}

/* @implements main:0202A344 ds carGetSteerFrame
   which picture of an animation shows the front wheels as they are turned */
s32 carGetSteerFrame(Car *self, void *anim) {
    return FX_MulFunc(self->frontWheelTurn, fxClamp(animStateGetFrames(anim) - 1, 0, 0x7FFFFFFF) << 12);
}

/* @implements main:0202A370 ds carUpdateBonus */
void carUpdateBonus(Car *self) {
    self->topSpeedBonus = self->tuning * 0x1000 >> 12;
    self->powerBonus = self->tuning * 0x200 >> 12;
}

/* @implements main:0202A390 ds carReset */
void carReset(Car *self) {
    s32 i;
    racerClearItems(self);
    self->driftLean = 0;
    self->leanSteer = 0;
    for (i = 0; i < 4; i++)
        self->skidding[i] = 0;
}

/* @implements main:0202A3BC ds carGetLastWay
   of the ways that this vehicle may take; also the hovercraft's */
s32 carGetLastWay(Car *self) {
    return 99;
}

/* @implements main:0202A3C0 ds carGetFirstWay */
s32 carGetFirstWay(Car *self) {
    return 0;
}

/* @implements main:0202A3C4 ds carDoNothing
   what the plane has a function of its own for; also the hovercraft's */
void carDoNothing(Car *self) {
}

/* @implements main:0202A3C8 ds racerStop */
void racerStop(Racer *self) {
    self->velocity.x = 0;
    self->velocity.y = 0;
    self->velocity.z = 0;
}

/* @implements main:0202A3DC ds carSetTopSpeed */
void carSetTopSpeed(Car *self, fx32 speed) {
    self->topSpeed = speed;
}

/* @implements main:0202A3E8 ds carGetWallRadius */
fx32 carGetWallRadius(Car *self) {
    return 0x785;
}

/* @implements main:0202A3F0 ds carGetBackRadius */
fx32 carGetBackRadius(Car *self) {
    return 0x666;
}

/* @implements main:0202A3F8 ds carGetFrontRadius */
fx32 carGetFrontRadius(Car *self) {
    return 0x4CD;
}

/* @implements main:0202A400 ds carGetBodyRadius */
fx32 carGetBodyRadius(Car *self) {
    return 0x666;
}

/* @implements main:0202A408 ds carDrawFromDrawable
   made by the compiler: the drawable part of the car is asked to draw, carDraw gets the whole car */
asm void carDrawFromDrawable(void *drawable, Camera *cam) {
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

/* @implements main:0202A424 ds carDrive
   the car's movement: steering, drift, engine, brakes, drag and what they make of the velocity */
void carDrive(Car *self) {
    Vec velocity, sideways, braking, push, drag, side, forward, backward, dir, up;
    Mtx33 m, world;
    Vec flat, flatDir, turn;
    fx32 s, c, dragPower, height;
    fx32 sideGrip, turnGrip, slowness, power;
    bool backwards;
    fx32 atTop, best;
    Vec *nose;
    bool into, against, burnout, offLimit;
    fx32 speed, steer;
    bool fast, squashed;
    fx32 angle, forwardSpeed, grip, slide, top, a, b;
    bool half, slow, inAir, reversing, shakes;
    s32 i;

    up.x = self->up.x;
    up.y = self->up.y;
    up.z = self->up.z;
    if (self->onRails) {
        up.x = 0;
        up.y = FX_ONE;
        up.z = 0;
    }
    steer = 0;
    sideGrip = 0x400;
    forwardSpeed = 0;
    turnGrip = 0x180;
    backwards = FALSE;
    if (sceneIsTajRace(gLevel) && racerIsComputer(self))
        turnGrip = FX_MulFunc(0x180, 0x2000);
    vecZero(&push);
    vecZero(&braking);
    vecZero(&sideways);
    vecZero(&velocity);
    vecZero(&drag);
    vecZero(&dir);
    turn.x = 0;
    turn.y = -self->heading;
    turn.z = 0;
    mtx33FromAngles(&world, &turn);
    c = fxSinCos(-self->steerAngle, &s);
    MTX_RotAxis33(&m, &up, s, c);
    MTX_MultVec33(&self->forward, &m, &forward);
    speed = vecToUnit(&self->velocity, &dir);
    if (speed)
        forwardSpeed = FX_MulFunc(speed, VEC_DotProduct(&forward, &dir));

    if (self->setup->control == 2) {
        Vec v1 = self->velocity;
        v1.y = 0;
        if (vecToUnit(&v1, &v1) < 0x100)
            self->reversing = TRUE;
    } else if (self->brakePressed) {
        Vec v2 = self->velocity;
        v2.y = 0;
        if (vecToUnit(&v2, &v2) < 0x100)
            self->reversing = TRUE;
    } else if (!self->brake || self->accel) {
        self->reversing = forwardSpeed < 0;
    }
    if (self->wheelsOnGround)
        self->airTime = 0;
    else
        self->airTime++;

    into = TRUE;
    half = self->driftDir == -1 && self->steerRight;
    if (!half && !(self->driftDir == 1 && self->steerLeft))
        into = FALSE;
    against = TRUE;
    if (!(self->driftDir == 1 && self->steerRight) && !(self->driftDir == -1 && self->steerLeft))
        against = FALSE;
    burnout = FALSE;
    if (carSpinsWheels(self) && self->squashTime < 0)
        burnout = TRUE;
    fast = speed >= self->stats->driftSpeed;
    slow = speed < FX_ONE;
    offLimit = TRUE;
    if (forwardSpeed <= self->topSpeed && !self->boost)
        offLimit = FALSE;
    reversing = !self->accel && self->brake && forwardSpeed < 0;
    inAir = TRUE;
    if (!reversing && !self->onRails && self->squashTime < 0 && self->airTime <= 16)
        inAir = FALSE;
    squashed = self->squashTime >= 0;
    if (carIsThrown(self)) {
        self->steerLeft = FALSE;
        self->steerRight = FALSE;
        self->accel = FALSE;
        self->brake = FALSE;
        self->driftButton = FALSE;
    }

    if (into && self->driftTime && !inAir) {
        self->driftTime--;
        if (self->driftTime == 0)
            self->turnAround(60, self->driftDir == 1);
    } else {
        self->driftTime = 60;
    }
    if (self->driftButton && ((self->driftDir == 0 && fast) || (self->driftDir != 0 && !slow)) && !inAir) {
        if (self->driftDir == 0) {
            self->driftTime = 60;
            self->driftDir = self->steerLeft ? -1 : self->steerRight;
        }
    } else if (self->driftDir) {
        self->driftDir = 0;
    }
    self->notDrifting = self->driftDir == 0;
    self->straight = self->driftDir == 0;
    if (self->slowTime) {
        a = fxLerp(0x333, 4, divideS32(self->slowTime, self->slowTotal));
        turnGrip = FX_MulFunc(a, turnGrip);
        sideGrip = FX_MulFunc(a, 0x400);
    }

    slowness = fxClamp(FX_Div(0x9000 - forwardSpeed, 0x9000), 0, 0x7FFFFFFF);
    if (!self->frozen && (self->driftDir || self->steerLeft || self->steerRight)) {
        fx32 atRest, factor;
        if (self->driftDir)
            sideGrip = 0;
        MTX_RotAxis33(&m, &up, FX_ONE, 0);
        MTX_MultVec33(&forward, &m, &side);
        s = VEC_DotProduct(&side, &dir);
        atRest = self->steerSlow;
        atTop = self->steerFast;
        factor = burnout ? 0x2666 : 0x1000;
        atRest = FX_MulFunc(atRest, factor);
        atTop = FX_MulFunc(atTop, factor);
        if (self->driftDir) {
            if (against) {
                atRest = FX_MulFunc(atRest, 0x14CD);
                atTop = FX_MulFunc(atTop, 0x14CD);
            } else if (into) {
                sideGrip = 0;
                turnGrip = 0;
                atTop = 0;
                atRest = 0;
            }
        } else {
            turnGrip = FX_MulFunc(turnGrip, burnout ? 0x3000 : 0x1000);
        }
        if (offLimit && atTop)
            atTop = 0x4800;
        steer = atTop + FX_MulFunc(atRest - atTop, slowness);
        steer = FX_MulFunc(steer, FX_ONE - carAbs(s));
        if (self->driftDir == -1 || self->steerLeft)
            steer = -steer;
    }
    a = offLimit ? FX_MulFunc(self->steerRate, 0xC00) : self->steerRate;
    self->steerAngle = fxStep(self->steerAngle, steer, FX_MulFunc(a, burnout ? 0x199A : 0x1000));
    c = fxSinCos(-self->steerAngle, &s);
    MTX_RotAxis33(&m, &up, s, c);
    MTX_MultVec33(&self->forward, &m, &forward);
    c = fxSinCos(self->steerAngle + 0x80000, &s);
    MTX_RotAxis33(&m, &up, s, c);
    MTX_MultVec33(&self->forward, &m, &backward);

    if (!self->bubbleTime) {
        if (self->wheelsOnGround || self->onRails) {
            Vec slope, wind, limit;
            a = FX_Sqrt(up.x * up.x + up.z * up.z) >> 6;
            a = fxAtan2(up.y, a);
            grip = carAbs(fxSin(a));
            grip = grip * grip >> 12;
            slide = fxCos(a) * 0x400 >> 12;
            if (self->frozen) {
                slide = 0;
                grip = FX_ONE;
            }
            if (!self->onRails && self->moved && !self->still) {
                vecScale(FX_MulFunc(slide, up.y), &up, &slope);
                slope.y -= slide;
                if (carAbs(slope.x) < 0x10)
                    slope.x = 0;
                if (carAbs(slope.y) < 0x10)
                    slope.y = 0;
                if (carAbs(slope.z) < 0x10)
                    slope.z = 0;
            } else if (!self->wheelsOnGround && !self->wheelsOnWater) {
                slope.x = 0;
                slope.y = -0x400;
                slope.z = 0;
            } else {
                slope.x = 0;
                slope.y = 0;
                slope.z = 0;
            }
            if (dir.x || dir.z) {
                fx32 along, limitDot;
                MTX_RotAxis33(&m, &up, FX_ONE, 0);
                MTX_MultVec33(&forward, &m, &side);
                s = VEC_DotProduct(&side, &dir);
                along = VEC_DotProduct(&forward, &dir);
                if (self->driftDir) {
                    if (into) {
                        angle = 0;
                    } else {
                        angle = burnout ? 0x2400 : 0x1800;
                        if (s >= 0)
                            angle = -angle;
                    }
                } else if (self->boost) {
                    MTX_MultVec33(&forward, &m, &side);
                    s = VEC_DotProduct(&side, &dir);
                    angle = s < 0 ? 0x3000 : -0x3000;
                } else {
                    fx32 back;
                    best = 0;
                    nose = NULL;
                    along = VEC_DotProduct(&forward, &dir);
                    back = VEC_DotProduct(&backward, &dir);
                    if (along < 0 && back < 0) {
                        angle = 0;
                    } else if (along >= 0 && back >= 0) {
                        if (along >= back) {
                            best = along;
                            nose = &forward;
                        } else {
                            best = back;
                            backwards = TRUE;
                            nose = &backward;
                        }
                    } else if (along >= 0) {
                        best = along;
                        nose = &forward;
                    } else if (back >= 0) {
                        best = back;
                        nose = &backward;
                        backwards = TRUE;
                    }
                    if (nose) {
                        angle = carAbs(turnGrip * best) >> 8;
                        MTX_MultVec33(nose, &m, &side);
                        s = VEC_DotProduct(&side, &dir);
                        if (s >= 0)
                            angle = -angle;
                        /* the product is thrown away: backwards the car turns as it does forward */
                        FX_MulFunc(angle, backwards ? -FX_ONE : FX_ONE);
                    }
                }
                a = angle * grip >> 12;
                limitDot = fxCos(a);
                if (along == limitDot
                    || ((along ^ limitDot) >= 0 && ((along > 0 && limitDot < along) || (along < 0 && limitDot > along)))) {
                    vecScale(speed, &forward, &velocity);
                } else {
                    c = fxSinCos(a, &s);
                    MTX_RotAxis33(&m, &up, s, c);
                    MTX_MultVec33(&self->velocity, &m, &velocity);
                }
            }
            vecToUnit(&velocity, &dir);
            top = self->topSpeed + self->topSpeedBonus;
            if (self->driftDir)
                top = self->topSpeed + 0x250;
            a = burnout ? 0xB33 : 0x1000;
            a = FX_MulFunc(a, squashed ? 0x900 : 0x1000);
            top = FX_MulFunc(top, a);
            power = self->power + self->powerBonus;
            if (self->boost) {
                vecScale(self->boostSpeed, &forward, &push);
            } else if (burnout) {
                fx32 half = FX_MulFunc(power, 0x800);
                if (forwardSpeed < 0)
                    a = FX_MulFunc(half, grip);
                else if (forwardSpeed < top)
                    a = FX_MulFunc(FX_MulFunc(half, fxCos(FX_MulFunc(FX_Div(forwardSpeed, top), 0x40000))), grip);
                else
                    a = speedGetDrag(forwardSpeed, top, FX_ONE, 0x140, grip);
                vecScale(a, &forward, &push);
            } else if (!self->accel && self->brake) {
                if (self->reversing) {
                    if (forwardSpeed > -0x2000) {
                        a = fxCos(FX_Div(forwardSpeed << 6, -0x2000)) * 0x200 >> 12;
                        vecScale(a * grip >> 12, &backward, &push);
                    } else {
                        vecScale(speedGetDrag(forwardSpeed, self->reversing ? -0x2000 : 0, FX_ONE, 0x100, grip), &forward, &push);
                    }
                } else if (speed) {
                    a = fxCos(FX_Div(speed << 6, top)) * 0x400 >> 12;
                    if (a < 0x200)
                        a = 0x200;
                    vecScale(-(a * grip >> 12), &dir, &braking);
                }
            } else if (self->accel && !self->brake) {
                if (forwardSpeed < 0) {
                    a = FX_Div(carAbs(forwardSpeed), top);
                    a = carMul(a, power);
                    a += power;
                    a = carMul(a, grip);
                } else if (self->speed < top) {
                    a = fxCos(FX_Div(self->speed << 6, top));
                    a = carMul(carMul(a, power), grip);
                } else {
                    a = speedGetDrag(self->speed, top, FX_ONE, 0x140, grip);
                }
                vecScale(a, &forward, &push);
            } else if (!self->accel && !self->brake) {
                a = fxClamp(FX_Div(carAbs(forwardSpeed), FX_ONE), 0x20, 0x1000);
                a = fxClamp(FX_MulFunc(FX_MulFunc(0x190, a), grip), 0x15, 0x7FFFFFFF);
                vecScale(-a, &dir, &braking);
            }

            racerGetStream(self, &wind);
            VEC_Add(&wind, &velocity, &velocity);
            VEC_Add(&push, &velocity, &velocity);
            VEC_Add(&slope, &velocity, &velocity);
            a = vecToUnit(&velocity, &dir);
            dragPower = 0;
            if (racerGetDrag(self, &dragPower, FX_Div(a, self->topSpeed))) {
                dragPower = grip * dragPower >> 12;
                vecScale(-dragPower, &dir, &drag);
            }
            if (dir.x || dir.z) {
                vecScale(carMul(VEC_DotProduct(&self->forward, &dir), a), &self->forward, &limit);
                c = fxSinCos(0x40000 - (self->steerAngle >> 1), &s);
                MTX_RotAxis33(&m, &up, s, c);
                MTX_MultVec33(&self->forward, &m, &side);
                s = VEC_DotProduct(&side, &dir);
                b = -(grip * sideGrip >> 12);
                s = s >= 0 ? FX_ONE : -FX_ONE;
                MTX_RotAxis33(&m, &up, s, 0);
                MTX_MultVec33(&self->forward, &m, &sideways);
                vecScale(b, &sideways, &sideways);
                if (!self->driftDir && !self->onRails) {
                    a = sideways.x;
                    a += velocity.x;
                    velocity.x = a;
                    if (sideways.x >= 0) {
                        if (velocity.x > limit.x)
                            velocity.x = limit.x;
                    } else {
                        if (velocity.x < limit.x)
                            velocity.x = limit.x;
                    }
                    a = sideways.y;
                    a += velocity.y;
                    velocity.y = a;
                    a = sideways.z;
                    a += velocity.z;
                    velocity.z = a;
                    if (sideways.z >= 0) {
                        if (velocity.z > limit.z)
                            velocity.z = limit.z;
                    } else {
                        if (velocity.z < limit.z)
                            velocity.z = limit.z;
                    }
                }
            }
            self->velocity.x = braking.x + (velocity.x + drag.x);
            if ((velocity.x ^ self->velocity.x) < 0)
                self->velocity.x = 0;
            self->velocity.y = braking.y + (velocity.y + drag.y);
            if ((velocity.y ^ self->velocity.y) < 0)
                self->velocity.y = 0;
            self->velocity.z = braking.z + (velocity.z + drag.z);
            if ((velocity.z ^ self->velocity.z) < 0)
                self->velocity.z = 0;
        } else {
            if (self->wheelsOnWater != 4 && !self->bubbleTime)
                self->velocity.y -= 0x400;
            if (!self->spinFall && !self->bubbleTime && self->velocity.y && self->wheelsOnWater == 4) {
                for (i = 0; i < 4; i++)
                    self->wheelFall[i] += self->velocity.y;
                self->velocity.y = 0;
            }
            if (self->wheelsOnWater) {
                flat.x = self->velocity.x;
                flat.y = self->velocity.y;
                flat.z = self->velocity.z;
                flat.y = 0;
                vecScale(vecToUnit(&flat, &flatDir) * 0xF00 >> 12, &flatDir, &flat);
                flat.y = self->velocity.y;
                self->velocity.x = flat.x;
                self->velocity.y = flat.y;
                self->velocity.z = flat.z;
                a = FX_MUL_DOWN(self->steerAngle, 0x180);
                if (self->brake || self->accel) {
                    if (self->brake && !self->accel)
                        a = -a;
                    self->heading = self->heading + a & RACER_ANGLE_MASK;
                    top = self->boost ? FX_MulFunc(0x3200, 0x1800) : 0x3200;
                    if (forwardSpeed < top) {
                        a = FX_MulFunc(0x200, fxCos(FX_Div(forwardSpeed, top) << 6));
                        carVecSet(&push, 0, 0, FX_MulFunc(a, self->accel ? -FX_ONE : FX_ONE));
                        c = fxSinCos(-self->heading, &s);
                        MTX_RotY33_(&m, s, c);
                        MTX_MultVec33(&push, &m, &push);
                    }
                    VEC_Add(&push, &self->velocity, &self->velocity);
                }
            }
        }
    }

    a = VEC_Mag(&self->velocity);
    if (a > 0x9000) {
        VEC_Normalize(&self->velocity, &dir);
        vecScale(0x9000, &dir, &self->velocity);
    }
    if (racerFindWater(self, &height)) {
        b = height - self->pos.y;
        /* a whole division, so the speed upward is kept in full or lost */
        if (b < 0x1800 && self->velocity.y > 0) {
            b = fxClamp(b, 0, 0x1800) / 0x1800;
            self->velocity.y = FX_MulFunc(b, self->velocity.y);
        }
    }
    if ((self->wheelsOnGround || self->onRails) && !self->bubbleTime) {
        fx32 rate = into ? 0x3000 : 0x1000;
        b = FX_MulFunc(FX_MulFunc(self->steerAngle, a), rate) >> 4;
        if (backwards)
            b = -b;
        self->heading = self->heading + b & RACER_ANGLE_MASK;
    }
    if (!self->frozen) {
        a = fxClamp(a, 0, self->topSpeed);
        self->leanSteer = FX_Div(a, self->topSpeed);
        self->leanSteer = self->leanSteer * 0x3000 >> 12;
        self->leanSteer = self->steerAngle * self->leanSteer >> 12;
    } else {
        self->leanSteer = 0;
    }
    shakes = TRUE;
    b = carAbs(forwardSpeed);
    if (b <= 0x3000 && !self->driftDir)
        shakes = FALSE;
    if (shakes && !self->frozen) {
        self->bumpAngle += 0x10000;
        a = self->sideSpeed;
        self->leanBump = fxSin(self->bumpAngle);
        self->leanBump = self->leanBump * a >> 12;
        self->leanBump = FX_MUL_DOWN(self->leanBump, 0x8000);
        self->leanBump = FX_Div(b, self->topSpeed - 0x3000) * self->leanBump >> 12;
    } else {
        self->bumpAngle = 0;
        self->leanBump = 0;
    }
}

}
