/* boostMeter.cpp: the meter of the gate that a racer drives through for a boost: a mark swings along a bar, and a touch of
   the screen at the right moment gives a boost, three times, each time faster and with less room. Behind it the
   unmaking of the gate itself and of the missile, and the steps from their second and third tables to their functions. */
#include "ds.h"
#include "nitro.h"
#include "arena.h"

extern "C" {

/* what a racer carries for a while; its base keeps the states */
typedef struct {
    void *vt;                           /* 00 */
    Method state, nextState;            /* 04, 0C */
    u8 entered;                         /* 14: the first frame of the state */
    u8 active;                          /* 15 */
    u8 pad16[2];
    s32 started;                        /* 18: 0 when made, 1 from the start on */
    s32 player;                         /* 1C: number of its racer */
    ArenaSprite *text;                  /* 20 */
    ArenaSprite *hand;                  /* 24: shows how to touch */
    ArenaSprite *bar;                   /* 28 */
    ArenaSprite *mark;                  /* 2C */
    s32 round;                          /* 30: hits so far, 3 all */
    u8 pad34[4];
    fx32 open;                          /* 38: 0 above the screen, one in its place */
    s32 left, right;                    /* 3C: the way of the mark */
    s32 goodLeft, goodRight;            /* 44: where a touch counts */
    s32 startLeft, startRight;          /* 4C: left and right as they were at the start; nothing reads them */
    s32 x;                              /* 54: of the mark */
    s32 speed;                          /* 58 */
    u16 time;                           /* 5C: left for this round */
    s16 dark;                           /* 5E: brightness of the picture, -6 while the meter is up */
} BoostMeter;                           /* 60 */

typedef struct { s32 words[4]; Method states[11]; } BoostMeterData;
extern const BoostMeterData boostMeterData;
#define boostMeterOpen2 boostMeterData.states[0]
#define boostMeterRetract3 boostMeterData.states[1]
#define boostMeterClose4 boostMeterData.states[2]
#define boostMeterOpen5 boostMeterData.states[3]
#define boostMeterClose6 boostMeterData.states[4]
#define boostMeterBoost7 boostMeterData.states[5]
#define boostMeterMiss8 boostMeterData.states[6]
#define boostMeterHit9 boostMeterData.states[7]
#define boostMeterMiss10 boostMeterData.states[8]
#define boostMeterSwing11 boostMeterData.states[9]
#define boostMeterBoost12 boostMeterData.states[10]

void raceLockView(Arena *scene, BOOL shown);
void boostGateStart(void);
void boostGateUpdate(void);
void boostGateTouch(void);
void boostGateTaken(void);
void boostGateDraw(void);
void shotDraw(void);
void spriteGetPlace(ArenaSprite *self, s32 *x, s32 *y);
void spriteSetPriority(ArenaSprite *self, s32 priority);
void spriteSetFrame(ArenaSprite *self, s32 frame);
ArenaSprite *spriteListAddTextAt(void *sprites, void *image, s32 a, s32 x, s32 y, s32 screen);
void textSpriteCentreAt(ArenaSprite *self, s32 x, s32 y);
void *textGet(s32 text, s32 a);
void shotDestroyBase(Thing *self);
void keyDestroy2(Thing *self);
void racerStartBoost(ArenaRacer *self, s32 boost);
void racerStartShield(ArenaRacer *self, s32 a, s32 time);
void racerEndShield(ArenaRacer *self);
void racerLetGo(ArenaRacer *self);
void racerTakeBack(ArenaRacer *self);
void racerEndBoost(ArenaRacer *self);
void stateMachineUpdate(BoostMeter *self);
void gameSceneSetFade(Arena *scene, s32 a, s32 brightness, s32 b);
s32 gameSceneGetFade(Arena *scene, s32 screen);
void pauseMenuSetFade(void *self, s32 a, fx32 speed, s32 b);
void *pauseGetMenu(void);

ArenaRacer *boostMeterGetRacer(BoostMeter *self);
void boostMeterEnd(BoostMeter *self);

static inline void meterSend(s32 player, s32 what)
{
    MessageMeter message;

    message.head = 0x2C;
    message.head |= 0x40;
    message.head |= 0x80;
    bitsWrite(message.bits, 0, player, 3);
    bitsWrite(message.bits, 3, what, 3);
    NET_SEND(message, NET_EVERYBODY);
}

static inline fx32 meterVolume(const Vec *at)
{
    return soundGetVolumeFrom(0x1000, at, gCameras->current);
}

static inline void meterDarken(BoostMeter *self)
{
    if (self->dark > -6) {
        self->dark--;
    }
}

/* @implements ov0:020E9068 ds boostMeterStart
   puts the pictures up and stops the racer in a state of its own */
void boostMeterStart(BoostMeter *self)
{
    ArenaRacer *racer;
    fx32 volume;

    self->started = 1;
    self->left = 0x68;
    self->right = 0x98;
    self->goodLeft = 0x6E;
    self->goodRight = 0x92;
    self->x = 0x80;
    self->speed = 2;
    self->time = 120;
    self->round = 0;
    self->startLeft = self->left;
    self->startRight = self->right;
    self->open = 0;
    self->bar = spriteListAddAt(gSprites, 0xDCE, 0xDD0, 0x80, -0x14, 1);
    self->mark = spriteListAddAt(gSprites, 0xDCF, 0xDD1, self->x, -0x14, 1);
    self->hand = spriteListAddAt(gSprites, 0x1185, 0x907, 0x80, 0x90, 0);
    self->text = spriteListAddTextAt(gSprites, textGet(0x14A9, 0), 2, 0, 0, 0);
    textSpriteCentreAt(self->text, 0x80, 0x70);
    spriteSetPriority(self->bar, 0);
    spriteSetPriority(self->mark, 0);
    spriteSetPriority(self->text, 0);
    spriteSetPriority(self->hand, 0);
    spriteSetFlags(self->mark, 0x40);
    spriteSetFlags(self->hand, 2);
    racer = boostMeterGetRacer(self);
    racerStartBoost(racer, 6);
    volume = soundGetVolumeFrom(0x1000, &racer->pos, gCameras->current);
    if (volume != 0) {
        soundPlaySimple(0x2E, volume, 3, 0);
    }
    racerStartShield(racer, 1, 999);
    if (playersAreMany()) {
        meterSend(racer->id, 0);
    }
    racerLetGo(racer);
    self->nextState = boostMeterBoost12;
    self->active = 1;
    raceLockView(gScene, 1);
    self->dark = gameSceneGetFade(gScene, 0);
}

/* @implements ov0:020E9218 ds boostMeterActivate */
void boostMeterActivate(BoostMeter *self)
{
    self->active = 1;
}

/* @implements ov0:020E9220 ds boostMeterUpdate
   the brightness, the hand that goes up and down, then the state */
void boostMeterUpdate(BoostMeter *self)
{
    if (!freezeHas(2)) {
        gameSceneSetFade(gScene, 0, self->dark, 0);
        G2x_SetBlendBrightnessExt_(0x04000050, 5, 5, self->dark + 0x10, 0, self->dark);
    }
    if (self->hand != NULL) {
        s32 x, y;

        spriteGetPlace(self->hand, &x, &y);
        if (y < 0xA0) {
            y++;
        } else {
            y = 0x90;
        }
        arenaSpritePlace(self->hand, x, y);
    }
    stateMachineUpdate(self);
}

/* @implements ov0:020E9298 ds boostMeterOpen
   state: the bar comes down; then the room and the speed of the round are set */
void boostMeterOpen(BoostMeter *self)
{
    meterDarken(self);
    self->open = fxStep(self->open, 0x1000, 0x19A);
    arenaSpritePlace(self->bar, 0x80, fxWhole(FX_MulFunc(0x78000, self->open)) - 0x14);
    if (self->open == 0x1000) {
        s32 speed;

        spriteClearFlags(self->mark, 0x40);
        speed = 0;
        switch (self->round) {
        case 0:
            self->goodLeft = 0x6E;
            self->goodRight = 0x92;
            self->time = 120;
            speed = 2;
            break;
        case 1:
            self->goodLeft = 0x73;
            self->goodRight = 0x8D;
            self->time = 90;
            speed = 3;
            spriteSetFrame(self->bar, 1);
            break;
        case 2:
            self->goodLeft = 0x77;
            self->goodRight = 0x89;
            self->time = 60;
            speed = 4;
            spriteSetFrame(self->bar, 2);
            break;
        }
        if (self->speed < 0) {
            self->speed = -speed;
        } else {
            self->speed = speed;
        }
        self->nextState = boostMeterSwing11;
    }
}

/* @implements ov0:020E936C ds boostMeterSwing
   state: the mark swings until the screen is touched or the time is up */
void boostMeterSwing(BoostMeter *self)
{
    self->x += self->speed;
    self->mark->moveTo(self->x << 12, 100 << 12);
    meterDarken(self);
    boostMeterGetRacer(self);
    self->time--;
    if (self->time == 0) {
        soundPlaySimple(0x1B, 0x1000, 3, 0);
        self->nextState = boostMeterMiss10;
    } else if (touchIsPressed() && !freezeHas(2)) {
        if (self->x > self->goodLeft && self->x < self->goodRight) {
            soundPlaySimple(0x1A, 0x1000, 3, 0);
            self->nextState = boostMeterHit9;
        } else {
            soundPlaySimple(0x1B, 0x1000, 3, 0);
            self->nextState = boostMeterMiss8;
        }
    }
    if (self->x < self->left || self->x > self->right) {
        self->speed = -self->speed;
    }
}

/* @draft ov0:020E943C ds boostMeterHit
   state: the bar goes up again, then the racer gets the boost of this round */
void boostMeterHit(BoostMeter *self)
{
    ArenaRacer *racer = boostMeterGetRacer(self);

    if (self->entered) {
        spriteSetFlags(self->mark, 0x40);
    }
    self->open = fxStep(self->open, 0, 0x19A);
    arenaSpritePlace(self->bar, 0x80, fxWhole(FX_MulFunc(0x78000, self->open)) - 0x14);
    if (self->open == 0) {
        s32 boost, round;
        fx32 volume;

        switch (self->round) {
        case 0:
            round = 1;
            self->round = round;
            boost = 7;
            break;
        case 1:
            round = 2;
            self->round = round;
            boost = 8;
            break;
        case 2:
            round = 3;
            self->round = round;
            boost = 9;
            break;
        }
        racerStartBoost(racer, boost);
        if (playersAreMany()) {
            meterSend(racer->id, round);
        }
        self->nextState = boostMeterBoost7;
        volume = meterVolume(&racer->pos);
        if (volume != 0) {
            soundPlaySimple(0x2E, volume, 3, 0);
        }
        self->speed = 0;
    }
}

/* @implements ov0:020E9540 ds boostMeterRetract
   state: the bar goes up while the racer does something else */
void boostMeterRetract(BoostMeter *self)
{
    boostMeterGetRacer(self);
    meterDarken(self);
    if (self->entered) {
        spriteSetFlags(self->mark, 0x40);
    }
    self->open = fxStep(self->open, 0, 0x19A);
    if (self->open != 0) {
        arenaSpritePlace(self->bar, 0x80, fxWhole(FX_MulFunc(0x78000, self->open)) - 0x14);
    }
}

/* @implements ov0:020E959C ds boostMeterMiss
   state: too late or beside it: all goes away and the picture turns bright */
void boostMeterMiss(BoostMeter *self)
{
    if (self->entered) {
        racerEndBoost(boostMeterGetRacer(self));
        spriteSetFlags(self->mark, 0x40);
        spriteSetFlags(self->hand, 0x40);
        spriteSetFlags(self->text, 0x40);
    }
    self->open = fxStep(self->open, 0, 0x19A);
    if (self->dark < 0) {
        self->dark++;
    }
    arenaSpritePlace(self->mark, self->x, fxWhole(FX_MulFunc(0x78000, self->open)) - 0x14);
    if (self->open == 0 && self->dark == 0) {
        boostMeterEnd(self);
    }
}

/* @implements ov0:020E961C ds boostMeterBoost
   state: waits until the boost is nearly used up; the next round, or the end after the third */
void boostMeterBoost(BoostMeter *self)
{
    ArenaRacer *racer = boostMeterGetRacer(self);

    meterDarken(self);
    if (racer->boost < 0xF000) {
        if (self->round == 3) {
            self->nextState = boostMeterClose6;
        } else {
            self->nextState = boostMeterOpen5;
        }
    }
}

/* @implements ov0:020E9668 ds boostMeterClose
   state: the picture turns bright again */
void boostMeterClose(BoostMeter *self)
{
    spriteSetFlags(self->hand, 0x40);
    spriteSetFlags(self->text, 0x40);
    if (self->dark < 0) {
        self->dark++;
        return;
    }
    boostMeterEnd(self);
}

/* @implements ov0:020E9694 ds boostMeterEnd
   lets the racer go and takes the pictures away */
void boostMeterEnd(BoostMeter *self)
{
    ArenaRacer *racer;

    if (freezeHas(2)) {
        void *menu = pauseGetMenu();

        if (menu != NULL) {
            pauseMenuSetFade(menu, 0, 0x333, 0);
        }
    }
    racer = boostMeterGetRacer(self);
    if (!racer->frozen) {
        racerTakeBack(racer);
    }
    racerEndShield(racer);
    if (playersAreMany()) {
        meterSend(racer->id, 4);
    }
    self->mark->destroy();
    self->bar->destroy();
    self->hand->destroy();
    self->text->destroy();
    raceLockView(gScene, 0);
    self->active = 0;
}

/* @implements ov0:020E9758 ds boostMeterStop */
void boostMeterStop(BoostMeter *self)
{
    self->nextState = boostMeterClose4;
}

/* @implements ov0:020E9768 ds boostMeterHide */
void boostMeterHide(BoostMeter *self)
{
    self->nextState = boostMeterRetract3;
}

/* @implements ov0:020E9778 ds boostMeterShow */
void boostMeterShow(BoostMeter *self)
{
    self->nextState = boostMeterOpen2;
}

/* @implements ov0:020E9788 ds boostMeterGetRacer */
ArenaRacer *boostMeterGetRacer(BoostMeter *self)
{
    for (s32 i = 0; i < ARENA_RACERS; i++) {
        if (gRacers[i] != NULL && self->player == gRacers[i]->id) {
            return gRacers[i];
        }
    }
    return NULL;
}

/* @implements ov0:020E97B8 ds arenaMissileDestroy */
Thing *arenaMissileDestroy(Thing *self)
{
    shotDestroyBase(self);
    return self;
}

/* @implements ov0:020E97C4 ds arenaMissileDelete */
Thing *arenaMissileDelete(Thing *self)
{
    shotDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov0:020E97D8 ds boostGateDestroy */
Thing *boostGateDestroy(Thing *self)
{
    keyDestroy2(self);
    return self;
}

/* @implements ov0:020E97E4 ds boostGateDelete */
Thing *boostGateDelete(Thing *self)
{
    keyDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov0:020E97F8 ds arenaMissilePartDraw
   from the part at 0x48 to the whole: the compiler's step */
asm void arenaMissilePartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =shotDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements ov0:020E9814 ds boostGatePartDraw */
asm void boostGatePartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =boostGateDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements ov0:020E9830 ds boostGateHookTouch
   from here on: from the part at 0x78 */
asm void boostGateHookTouch(void)
{
    push {r2}
    ldr r2, =0xFFFFFF88
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =boostGateTouch
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements ov0:020E984C ds boostGateHookDraw */
asm void boostGateHookDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFF88
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =boostGateDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements ov0:020E9868 ds boostGateHookUpdate */
asm void boostGateHookUpdate(void)
{
    push {r2}
    ldr r2, =0xFFFFFF88
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =boostGateUpdate
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements ov0:020E9884 ds boostGateHookInit */
asm void boostGateHookInit(void)
{
    push {r2}
    ldr r2, =0xFFFFFF88
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =boostGateStart
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements ov0:020E98A0 ds boostGateHookWait */
asm void boostGateHookWait(void)
{
    push {r2}
    ldr r2, =0xFFFFFF88
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =boostGateTaken
    push {r2}
    mov r2, r12
    pop {pc}
}

}
