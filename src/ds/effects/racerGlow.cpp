/* racerGlow.cpp: the ring that turns around a racer with a swarm of coloured particles in it, and the grey puff that is
   left when it ends. */
#include "particles.h"

/* what a kind of glow looks like */
typedef struct { fx32 hue, hueStep; s32 colour; s32 f0C; } GlowKind;

#define GLOW_OFF 0
#define GLOW_ON 1
#define GLOW_PUFF 2

struct RacerGlow : Particles {
    ActorModel model;                           /* C8: the ring */
    Mtx43 matrix;                               /* EC */
    fx32 swing;                                 /* 11C: the ring's length goes up and down with its sine */
    fx32 height;                                /* 120: of the particles over its place */
    Vec velocity0;                              /* 124: of the racer */
    Vec ringAt;                                 /* 130: from its place */
    u16 next;                                   /* 13C: the particle whose turn it is */
    u16 f13E;
    s32 mode;                                   /* 140 */
    u16 puffTime;                               /* 144 */
    u16 f146;
    s32 glowKind;                               /* 148 */
    fx32 hue;                                   /* 14C: 0 to 192, goes round */
};

extern const GlowKind racerGlowKinds[];
extern u8 vtRacerGlow[], vtRacerGlowPart[];

extern "C" {

void mtx43MoveWithin(const Mtx43 *in, Mtx43 *out, const Vec *move);

/* @implements main:02021C90 ds colourFromHue
   once around the colours in 192 steps: red, yellow, green, cyan, blue, violet */
u16 colourFromHue(u32 hue)
{
    u8 red, green, blue;

    if (hue == 192)
        hue = 0;
    if (hue < 32) {
        red = 31;
        green = hue;
        blue = 0;
    } else if (hue < 64) {
        red = 31 - (hue - 32);
        green = 31;
        blue = 0;
    } else if (hue < 96) {
        red = 0;
        green = 31;
        blue = hue - 64;
    } else if (hue < 128) {
        red = 0;
        green = 31 - (hue - 96);
        blue = 31;
    } else if (hue < 160) {
        red = hue - 128;
        green = 0;
        blue = 31;
    } else if (hue < 192) {
        red = 31;
        green = 0;
        blue = 31 - (hue - 160);
    }
    return red | green << 5 | blue << 10;
}

/* @implements main:02021D08 ds racerGlowSetMax */
void racerGlowSetMax(RacerGlow *self, u16 max)
{
    particlesCreate(self, PARTICLE_POS | PARTICLE_VELOCITY | PARTICLE_ANGLE | PARTICLE_SIZE | PARTICLE_COLOUR
                    | PARTICLE_DEAD | PARTICLE_LIFE, max);
}

/* @implements main:02021D18 ds racerGlowStart */
void racerGlowStart(RacerGlow *self)
{
    particlesCreate(self, PARTICLE_POS | PARTICLE_VELOCITY | PARTICLE_ANGLE | PARTICLE_SIZE | PARTICLE_COLOUR
                    | PARTICLE_DEAD | PARTICLE_LIFE, 8);
    particlesSetScale(self, 0x99A);
    particlesSetTexture(self, assetGet(0xBB4));
    solidObjectSetBox(self, &self->pos, 0x3000, 0x2000, 0x3000);
    modelLoad(&self->model, 0xBB5);
    self->ringAt.x = 0;
    self->ringAt.y = 0x333;
    self->ringAt.z = 0x666;
    self->height = 0x4CD;
    self->scale.x = 0xCCD;
    self->scale.y = 0xCCD;
    self->puffTime = 0;
    self->hue = 0;
    self->unseenToo = 0;
}

/* @implements main:02021DAC ds racerGlowUpdate
   far away a new particle comes only in every second frame, and none in one frame of five */
void racerGlowUpdate(RacerGlow *self)
{
    self->stepAll();
    if (self->mode != GLOW_OFF) {
        fx32 detail = drawBudgetPayObject(&gCameras->detail, &self->pos, self->id, 0x7FFFFFFF);
        if (detail > 0x333 || !(gFrame & 1) || self->mode == GLOW_PUFF) {
            s32 n = 1;
            if (self->mode == GLOW_PUFF && detail > 0x800)
                n = 2;
            if (actorRand(5) == 0)
                n = 0;
            while (n > 0 && particlesRoom(self) < 1) {
                particlesRenew(self, &self->next);
                n--;
            }
            particlesEmit(self, n);
        }
        if (self->mode == GLOW_ON) {
            self->hue = fxWrap(self->hue + racerGlowKinds[self->glowKind].hueStep, 0, 192 << 12);
            self->swing += 0x32000;
            self->scale.z = FX_MulFunc(0x2B8, fxSin(self->swing)) + 0xCCD;
            placedGetMtx(self, &self->matrix);
            mtx43MoveWithin(&self->matrix, &self->matrix, &self->ringAt);
        } else {
            self->puffTime++;
            if (self->puffTime > 9) {
                self->mode = GLOW_OFF;
                self->puffTime = 0;
            }
        }
    }
    solidObjectSetBox(self, &self->pos, 0x3000, 0x2000, 0x3000);
}

/* @implements main:02021F3C ds racerGlowBegin */
void racerGlowBegin(RacerGlow *self, s32 kind)
{
    self->glowKind = kind;
    self->hue = racerGlowKinds[kind].hue;
    self->mode = GLOW_ON;
}

/* @implements main:02021F58 ds racerGlowSpawn
   in the ring with the present colour; in the puff somewhere near, in any grey */
void racerGlowSpawn(RacerGlow *self, u16 i)
{
    fx32 x, z;

    if (self->mode == GLOW_ON) {
        particlesSetPos(self, i, self->pos.x, self->pos.y + self->height, self->pos.z);
        u16 colour = colourFromHue((u16) (self->hue >> 12));
        self->colour[i] = colour;
    } else {
        u8 grey;
        x = actorRand(0x400);
        z = actorRand(0x400);
        particlesSetPos(self, i, self->pos.x + x - 0x200, self->pos.y + self->height, self->pos.z + z - 0x200);
        grey = actorRand(16);
        self->colour[i] = grey | grey << 5 | grey << 10;
    }
    x = FX_MulFunc(0x29, fxSin(self->rot.y));
    z = FX_MulFunc(0x29, fxCos(self->rot.y));
    particlesSetVelocity(self, i, self->velocity0.x + x, self->velocity0.y, self->velocity0.z + z);
    self->life[i] = 31;
    particlesSetAnyAngle(self, i);
    self->size[i] = 0x666;
}

/* @implements main:0202209C ds racerGlowStep */
void racerGlowStep(RacerGlow *self, u16 i)
{
    particlesMove(self, i);
    particlesGrow(self, i, 0x1266);
    if (self->size[i] > 0x1666)
        self->size[i] = 0x1666;
    particlesSlow(self, i, 0xF85);
    particlesFade(self, i);
    if (self->life[i] == 1) {
        particlesKill(self, i);
        particlesTurnAfter(self, &self->next, i);
    }
}

/* @implements main:02022138 ds racerGlowDestroy */
RacerGlow *racerGlowDestroy(RacerGlow *self)
{
    *(void **) self = vtRacerGlow;
    self->vtDrawn = vtRacerGlowPart;
    modelDestroy(&self->model);
    particlesDestroyBase(self);
    return self;
}

/* @implements main:02022160 ds racerGlowDelete */
RacerGlow *racerGlowDelete(RacerGlow *self)
{
    *(void **) self = vtRacerGlow;
    self->vtDrawn = vtRacerGlowPart;
    modelDestroy(&self->model);
    particlesDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:0202218C ds racerGlowDraw
   the ring is not there without a particle */
void racerGlowDraw(RacerGlow *self, u8 *view)
{
    GXDLInfo list;
    Texture texture;
    Vec none = { 0, 0, 0 };

    if (self->mode == GLOW_OFF || self->count != 0) {
        drawListBegin(&list);
        textureGetState(self->texture, &texture);
        billboardsDrawEach(view + 0xC, &list, &none, self->drawScale, self->drawColour, self->at, self->size, self->sine,
                      self->cosine, self->life, self->colour, self->count, self->drawFlags, &texture);
        if (self->mode != GLOW_OFF) {
            modelBegin(&self->model, view + 0xC, &self->matrix, &list);
            modelFinish(&self->model, &list);
        }
        drawListEnd(&list);
    }
}

/* @implements main:02022250 ds racerGlowDrawFromList
   from the drawn part to the whole */
asm void racerGlowDrawFromList(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =racerGlowDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
