/* candle.cpp: a candle that is put out by blowing into the microphone, and the smoke that rises from it. The flame leans and
   grows with weak blowing, shrinks with strong blowing and goes out after six frames of it; it burns again a minute later. In
   the race for the candles (candlerace.cpp) it stays out. */
#include "ds.h"
#include "nitro.h"
#include "hubobjects.h"

#define CANDLE_NEAR 0x4000                      /* the square of the distance at which the player can blow */
#define CANDLE_BLOW 0x1E                        /* loud enough to count */

/* The smoke, an emitter of particles. */
struct Smoke : Drawn {
    u8 pad78[0x18];
    Vec16 *offset;                              /* 90 */
    Vec16 *velocity;                            /* 94 */
    u8 pad98[0x30];
    Vec push;                                   /* C8 */
    void *view;                                 /* D4 */
    fx32 radius;                                /* D8: of the ball the particles begin in */
    fx32 flatness;                              /* DC: of that ball */
    fx32 startSpeed;                            /* E0 */
    u16 colour, tipColour;                      /* E4 */
    s32 width;                                  /* E8 */
};

struct FlamePicture { u8 pad00[0x10]; };

struct Candle : Drawn {
    u8 box[0xC];                                /* 78: the outline of the model, for the flame */
    fx32 width, height;                         /* 84 */
    s32 drawFlags;                              /* 8C: how the flame is drawn; 4 upright, 10 it stands on its place */
    Vec centre;                                 /* 90 */
    fx32 leanSin, leanCos;                      /* 9C */
    s32 fA4;
    Collider collider;                          /* A8 */
    s16 near;                                   /* EC: the player is close */
    s16 out;                                    /* EE: frames until it burns again */
    s16 blown;                                  /* F0: frames of strong blowing without a break */
    s16 fF2;
    s16 lean;                                   /* F4 */
    s16 frame;                                  /* F6: of the flame, 0 to 15 */
    FlamePicture flame;                         /* F8 */
    u16 phase;                                  /* 108: of the flicker */
    Sign *sign;                                 /* 10C: the microphone on the lower screen */
    Smoke *smoke;                               /* 110 */
    fx32 flameSize;                             /* 114 */
    u8 inChallenge;                             /* 118: does not burn again */
    Model model;                                /* 11C */
    Mtx43 matrix;                               /* 140 */
};

extern "C" {
extern u8 vtCandle[];
extern u8 vtCandlePart[];
extern const Think micSignThinkShow;
extern const Think micSignThinkLeave;
extern const Think candleThinkBurn;
extern const Think candleThinkBurn2;
extern const Think candleThinkBurn3;
extern const Think candleThinkBurn4;
extern const Think candleThinkBlow;
extern const Think candleThinkOut;

void billboardDrawTurned(void *camera, DrawState *state, Vec *at, fx32 width, fx32 height, fx32 sinVal, fx32 cosVal, s32 drawFlags,
                   LightState *light);
void spriteObjectSetAsset(Drawn *self, s32 asset);
void billboardLoad(void *box, void *data, s32 a);
void texFlipInit(FlamePicture *picture, void *data, s32 a);
void texFlipSetFrame(FlamePicture *picture, LightState *light, s32 frame);
void texFlipDestroy(FlamePicture *picture);
void particlesDestroyBase(Smoke *self);
void particlesMove(Smoke *self, s32 i);
void streaksAdd(Smoke *self, s32 count);
void streaksAge(Smoke *self, s32 i);
void streaksDraw(void);

void candleRecover(Candle *self);
void candleLean(Candle *self);
s32 candleLoudness(Candle *self);
void candleSmoke(Candle *self);
void candleStopEffects(Candle *self);

/* @implements ov1:020E8F44 ds candleInit */
void candleInit(Candle *self)
{
    spriteObjectSetAsset(self, 0x475);
    texFlipInit(&self->flame, assetGet(0xB38), 0);
    billboardLoad(self->box, assetGet(0x475), 4);
    self->drawFlags = 0x14;
    modelLoad(&self->model, 0xC28);
    fx32 scale = self->place->sized.scale;
    placedSetScale(self, scale, scale, scale);
    placedSetRot(self, 0, self->place->sized.angle, 0);
    placedGetMtx(self, &self->matrix);
    self->pos.y -= 0x733;
    self->flameSize = FX_ONE;
    self->near = 0;
    self->lean = 0;
    self->blown = 0;
    self->out = 0;
    self->frame = 0;
    self->sign = NULL;
    self->smoke = NULL;
    self->inChallenge = 0;
    objectSetState(self, candleThinkBurn4);
}

static inline void candleRemoveSign(Candle *self)
{
    if (self->sign) {
        objectKill(self->sign);
        self->sign = NULL;
    }
}

/* @implements ov1:020E9010 ds candleUpdate */
void candleUpdate(Candle *self)
{
    (self->*self->think)();
    if (self->sign && self->sign->pressed)
        candleRemoveSign(self);
    if (gRacers)
        self->near = vecDistanceSquared(&self->pos, &gRacers->pos) < CANDLE_NEAR ? 1 : 0;
    else
        self->near = 0;
}

/* @implements ov1:020E9088 ds candleDestroy */
Candle *candleDestroy(Candle *self)
{
    *(void **) self = vtCandle;
    self->vt2 = vtCandlePart;
    candleStopEffects(self);
    modelDestroy(&self->model);
    texFlipDestroy(&self->flame);
    spriteObjectDestroy2(self);
    return self;
}

/* @implements ov1:020E90BC ds candleDelete */
Candle *candleDelete(Candle *self)
{
    *(void **) self = vtCandle;
    self->vt2 = vtCandlePart;
    candleStopEffects(self);
    modelDestroy(&self->model);
    texFlipDestroy(&self->flame);
    spriteObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020E90F8 ds candleDraw
   the flame, turned to the camera, then the candle */
void candleDraw(Candle *self, u8 *view)
{
    DrawState state;
    LightState light;

    if (self->out == 0) {
        fx32 width, height;

        self->frame++;
        if (self->frame == 16)
            self->frame = 0;
        if (self->flameSize == FX_ONE) {
            width = self->width;
            height = self->height;
        } else {
            width = self->width * self->flameSize >> 12;
            height = self->height * self->flameSize >> 12;
        }
        drawListBegin(&state);
        texFlipSetFrame(&self->flame, &light, self->frame);
        billboardDrawTurned(view + 0xC, &state, &self->pos, width, height, self->leanSin, self->leanCos, self->drawFlags, &light);
        drawListEnd(&state);
    }
    drawListBegin(&state);
    modelBegin(&self->model, view + 0xC, &self->matrix, &state);
    drawListEnd(&state);
    if (self->polygon == -1) {
        keptListBegin(self->model.listSize, &self->polygon, &state);
        modelFinish(&self->model, &state);
        keptListEnd(self->polygon, &state);
    }
    keptListDraw(self->polygon);
}

/* @implements ov1:020E91F8 ds candleHit */
void candleHit(Candle *self)
{
}

/* @implements ov1:020E91FC ds candleBurn */
void candleBurn(Candle *self)
{
    if (self->near) {
        objectSetState(self, candleThinkBlow);
        return;
    }
    candleRecover(self);
    candleLean(self);
}

/* @implements ov1:020E9224 ds candleBlow
   the player is close: listens to the microphone */
void candleBlow(Candle *self)
{
    if (!self->near) {
        self->blown = 0;
        self->lean = 0;
        self->leanSin = 0;
        self->leanCos = FX_ONE;
        if (self->sign)
            objectSetState(self->sign, micSignThinkLeave);
        objectSetState(self, candleThinkBurn3);
        return;
    }
    if (objectIsNewState(self)) {
        if (self->sign == NULL)
            self->sign = (Sign *) objectListMakeOwn(gObjects, 0xF1, 1, 0, 0, 0);
        else
            objectSetState(self->sign, micSignThinkShow);
    }
    s32 loudness = candleLoudness(self);
    if (loudness > CANDLE_BLOW) {
        self->blown++;
        if (self->blown == 1)
            candleSmoke(self);
        self->flameSize -= self->blown << 2;
    } else if (loudness > 0) {
        self->flameSize += loudness >> 3;
    } else {
        self->blown = 0;
    }
    if (loudness > 0)
        self->lean = loudness << 4;
    else
        candleRecover(self);
    if (self->blown >= 6) {
        if (self->sign)
            objectSetState(self->sign, micSignThinkLeave);
        candleSmoke(self);
        objectSetState(self, candleThinkOut);
    }
    candleLean(self);
}

/* @implements ov1:020E934C ds candleOut */
void candleOut(Candle *self)
{
    if (objectIsNewState(self)) {
        soundPlaySimple(0x25, soundGetVolumeFrom(FX_ONE, &self->pos, gCameras->view), 3, 0);
        objectListMakeOwn(gObjects, 0x5A, 4, self->pos.x, self->pos.y + 0x333, self->pos.z);
        self->out = 0x708;
        candleStopEffects(self);
    }
    if (!self->inChallenge) {
        if (self->out == 0) {
            objectSetState(self, candleThinkBurn2);
            return;
        }
        self->out--;
    }
}

/* @implements ov1:020E93E0 ds candleLean
   the flame swings by as much as it is blown at */
void candleLean(Candle *self)
{
    if (self->lean) {
        self->phase += 0x4000;
        s32 angle = FX_SinIdx(self->phase) * self->lean >> 8;
        self->leanSin = fxSin(angle);
        self->leanCos = fxCos(angle);
    }
}

/* @implements ov1:020E942C ds candleRecover
   the flame becomes upright and gets its size back */
void candleRecover(Candle *self)
{
    self->lean -= 0x30;
    if (self->lean < 0)
        self->lean = 0;
    if (self->flameSize < FX_ONE) {
        self->flameSize += FX_ONE / 4;
        if (self->flameSize > FX_ONE)
            self->flameSize = FX_ONE;
    } else if (self->flameSize > FX_ONE) {
        self->flameSize -= FX_ONE / 4;
        if (self->flameSize < FX_ONE)
            self->flameSize = FX_ONE;
    }
}

/* @implements ov1:020E947C ds candleLoudness
   the loudest of the high notes the microphone hears; below 1 is silence */
s32 candleLoudness(Candle *self)
{
    u32 *levels;
    s32 count;
    u32 loudest = 0;

    soundMicGetHistogram(&levels, &count);
    if (levels && count > 100) {
        for (s32 i = 100; i < count; i++) {
            if (levels[i] > loudest)
                loudest = levels[i];
        }
    }
    return loudest - 0x23;
}

/* @implements ov1:020E94B8 ds candleSmoke
   a puff of 5 to 14 particles */
void candleSmoke(Candle *self)
{
    if (self->smoke == NULL) {
        self->smoke = (Smoke *) objectListMakeOwn(gObjects, 0x115, 4, self->pos.x, self->pos.y, self->pos.z);
        placedSetPos(self->smoke, self->pos.x, self->pos.y + 0xB33, self->pos.z);
        self->smoke->radius = 0x333;
        self->smoke->startSpeed = 0xA4;
        self->smoke->width = 0x52;
    }
    self->smoke->view = (u8 *) gCameras->view + 4;
    Smoke *smoke = self->smoke;
    smoke->push.x = 0;
    smoke->push.y = 0;
    smoke->push.z = 0;
    streaksAdd(self->smoke, randomBelow(&gRandom, 10) + 5);
}

/* @implements ov1:020E9580 ds candleRelight */
void candleRelight(Candle *self, u8 inChallenge)
{
    self->inChallenge = inChallenge;
    self->blown = 0;
    self->lean = 0;
    self->leanSin = 0;
    self->leanCos = FX_ONE;
    if (self->sign)
        objectSetState(self->sign, micSignThinkLeave);
    self->out = 0;
    objectSetState(self, candleThinkBurn);
}

/* @implements ov1:020E95D4 ds candleStartEffects
   the glitter that shows the candles of the race */
void candleStartEffects(Candle *self)
{
    mapAdd(self, 0x1284, 0x1285, 0, 0);
    void *effects = mapGet();
    mapFindMarker(effects, self, 0, 0)[0x38] = 1;
    mapAddAtEdge(self, 0xC9C, 0xC9D);
    mapFindMarker(effects, self, 0, 1)[0x38] = 1;
}

/* @implements ov1:020E9620 ds candleStopEffects */
void candleStopEffects(Candle *self)
{
    mapRemove(self);
    mapRemoveAtEdge(self);
}

/* @implements ov1:020E9630 ds smokeStep
   moves one particle and slows it down */
void smokeStep(Smoke *self, s32 i)
{
    particlesMove(self, i);
    Vec16 *velocity = &self->velocity[i];
    velocity->x = FX_MulFunc(velocity->x, 0xFD7);
    velocity->y = FX_MulFunc(velocity->y, 0xFD7);
    velocity->z = FX_MulFunc(velocity->z, 0xFD7);
    streaksAge(self, i);
}

/* @implements ov1:020E9678 ds smokeDestroy */
Smoke *smokeDestroy(Smoke *self)
{
    particlesDestroyBase(self);
    return self;
}

/* @implements ov1:020E9684 ds smokeDelete */
Smoke *smokeDelete(Smoke *self)
{
    particlesDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020E9698 ds smokePartDraw
   from the part at 0x48 to the whole: the compiler's step */
asm void smokePartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =streaksDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements ov1:020E96B4 ds candlePartDraw */
asm void candlePartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =candleDraw
    push {r2}
    mov r2, r12
    pop {pc}
}
}
