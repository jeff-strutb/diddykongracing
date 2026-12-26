/* bossBreath.cpp: the smoke a boss breathes: a glow at his mouth and puffs that drift the way he looks. When he stops
   the puffs that are left scatter and grow dark. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "worldobject.h"
#include "random.h"

#define EMIT_BREATH 0x1BD
enum { BREATH_OFF, BREATH_ON, BREATH_FADES };

struct BossBreath : Emitter {
    ObjectModel glow;                           /* 0C8 */
    Mtx43 matrix;                               /* 0EC: of the glow */
    fx32 pulse;                                 /* 11C: an angle */
    fx32 up;                                    /* 120: how far over the place the puffs begin */
    fx32 speedX, speedY, speedZ;                /* 124: besides the way he looks */
    fx32 glowX, glowY, glowZ;                   /* 130: in the boss's own directions */
    u16 next;                                   /* 13C: the puff that is taken again when all are used */
    u32 endTime;                                /* 140 */
    u32 time;                                   /* 144 */
    s32 state;                                  /* 148: BREATH_ */
    s32 sound;                                  /* 14C */
    u8 sputters;                                /* 150: the sound goes on after the end, on and off */
};

extern const void *vtBossBreath[], *vtBossBreathPart[];

extern fx32 fxSin(fx32 angle);          /* sine */
extern fx32 fxCos(fx32 angle);          /* cosine */
extern s32 fxWrap(s32 x, s32 low, s32 high);             /* round and round between the two */
extern void particlesSetPos(void *self, u16 i, fx32 x, fx32 y, fx32 z);                   /* the place */
extern void particlesSetAnyAngle(void *self, u16 i);   /* any angle */
extern void particlesGrow(void *self, u16 i, fx32 by);          /* grows */
extern void particlesFade(void *self, u16 i);   /* fades */
extern void billboardsDrawEach(void *eye, GXDLInfo *info, const Vec *origin, fx32 size, u16 colour, const Vec *places,
                          const s16 *sizes, const s16 *sins, const s16 *coses, const u8 *alphas, const u16 *colours,
                          s32 count, u32 flags, ObjectLight *picture);

/* @implements ov3:020EF158 ds bossBreathCreate */
void bossBreathCreate(BossBreath *self, s32 max)
{
    particlesCreate(self, EMIT_BREATH, max);
}

/* @implements ov3:020EF168 ds bossBreathStart */
void bossBreathStart(BossBreath *self)
{
    particlesCreate(self, EMIT_BREATH, 8);
    particlesSetScale(self, 0x1CCD);
    particlesSetTexture(self, assetGet(0xBB4));
    solidObjectSetBox(self, &self->pos, 0x3000, 0x2000, 0x3000);
    modelLoad(&self->glow, 0x1457);
    self->glowX = 0;
    self->glowY = 0x333;
    self->glowZ = 0x666;
    self->up = 0x4CD;
    self->scale.x = 0xCCD;
    self->scale.y = 0xCCD;
    self->unseen = 0;
    self->time = 50;
    self->pulse = 0x1000;
    self->state = BREATH_OFF;
    self->sputters = 0;
}

/* @implements ov3:020EF210 ds bossBreathPlace
   the glow at the mouth; it gets longer and shorter */
void bossBreathPlace(BossBreath *self, const Mtx43 *mouth)
{
    if (self->state != BREATH_OFF) {
        self->matrix = *mouth;
        MTX_TransApply43(&self->matrix, &self->matrix, self->glowX, self->glowY, self->glowZ);
        self->pulse += 0x32000;
        MTX_ScaleApply43(&self->matrix, &self->matrix, 0xCCD, 0xCCD, FX_MulFunc(0x800, fxSin(self->pulse)) + 0x1333);
    }
}

/* @implements ov3:020EF288 ds bossBreathSputter */
void bossBreathSputter(BossBreath *self)
{
    if (self->sputters) {
        if (!self->sound) {
            s32 volume = soundGetVolumeAt(0xC00, &self->pos, &gCameras->camera->pos, 0x640000, 3);

            if (volume > 0) {
                self->sound = soundPlaySimple(0x17, volume, 2, 0);
                soundSetPitch(self->sound, -0x500);
            }
        }
        if (self->sound) {
            if (!(gFrame & 4))
                soundSetVolume(self->sound, 0xC00);
            else
                soundSetVolume(self->sound, 0);
        }
    }
}

/* @implements ov3:020EF310 ds bossBreathUpdate
   up to three new puffs in a frame; when there is no room the oldest are taken again */
void bossBreathUpdate(BossBreath *self)
{
    self->moveAll();
    self->time++;
    if (self->time < self->endTime) {
        fx32 near = drawBudgetPayObject(&gCameras->detail, &self->pos, self->id, 0x7FFFFFFF);

        if (near > 0x333 || !(gFrame & 1)) {
            s32 count = 3;

            if (self->state == BREATH_FADES && near > 0x800)
                count = 1;
            if (randomBelow(&gRandom, 5) == 0)
                count = 0;
            while (count > 0 && self->max - self->count < 1) {
                if (self->next < self->count)
                    self->spawn(self->next);
                self->next = fxWrap(self->next + 1, 0, self->count - 1);
                count--;
            }
            particlesEmit(self, count);
        }
    }
    if (self->state == BREATH_FADES && self->time > self->endTime)
        self->state = BREATH_OFF;
    bossBreathSputter(self);
    solidObjectSetBox(self, &self->pos, 0x3000, 0x2000, 0x3000);
}

/* @implements ov3:020EF430 ds bossBreathBegin */
void bossBreathBegin(BossBreath *self)
{
    self->state = BREATH_ON;
    self->time = 0;
    self->endTime = 50;
    if (!self->sound) {
        s32 volume = soundGetVolumeAt(0x1000, &self->pos, &gCameras->camera->pos, 0x640000, 3);

        if (volume > 0) {
            self->sound = soundPlaySimple(0x17, volume, 2, 0);
            soundSetPitch(self->sound, -0x2500);
        }
    }
    if (self->sputters) {
        self->sputters = 0;
        if (self->sound) {
            soundSetVolume(self->sound, 0x1000);
            soundSetPitch(self->sound, -0x2500);
        }
    }
}

/* @implements ov3:020EF4C0 ds bossBreathEnd */
void bossBreathEnd(BossBreath *self, BOOL sputters)
{
    self->state = BREATH_FADES;
    self->time = 0;
    self->endTime = 50;
    self->sputters = sputters;
    if (self->sound && soundIsPlaying(self->sound)) {
        soundStop(self->sound);
        self->sound = 0;
    }
}

static inline void bossBreathSetColour(BossBreath *self, u32 i, u32 colour)
{
    self->colour[i] = colour;
}

/* @implements ov3:020EF504 ds bossBreathSpawn */
void bossBreathSpawn(BossBreath *self, u16 i)
{
    fx32 x;

    if (self->state == BREATH_ON) {
        particlesSetPos(self, i, self->pos.x, self->pos.y + self->up, self->pos.z);
        bossBreathSetColour(self, i, 0);
    } else {
        u32 dx = randomBelow(&gRandom, 1024);
        u32 dz = randomBelow(&gRandom, 1024);
        u8 grey;

        particlesSetPos(self, i, self->pos.x + dx - 0x200, self->pos.y + self->up, self->pos.z + dz - 0x200);
        grey = randomBelow(&gRandom, 14);
        bossBreathSetColour(self, i, grey | grey << 5 | grey << 10);
    }
    x = FX_MulFunc(0x29, fxSin(self->rot.y));
    particlesSetVelocity(self, i, self->speedX + x, self->speedY,
                  self->speedZ + FX_MulFunc(0x29, fxCos(self->rot.y)));
    self->life[i] = 31;
    particlesSetAnyAngle(self, i);
    self->sizes[i] = 0x666;
}

/* @implements ov3:020EF638 ds bossBreathMove
   a puff grows, slows down and fades */
void bossBreathMove(BossBreath *self, u16 i)
{
    Vec16 *speed;

    particlesMove(self, i);
    particlesGrow(self, i, 0x1266);
    if (self->sizes[i] > 0x1666)
        self->sizes[i] = 0x1666;
    speed = &self->speed[i];
    speed->x = FX_MulFunc(speed->x, 0xF85);
    speed->z = FX_MulFunc(speed->z, 0xF85);
    particlesFade(self, i);
    if (self->life[i] == 1) {
        particlesKill(self, i);
        if (self->count)
            self->next = fxWrap(i + 1, 0, self->count - 1);
        else
            self->next = 0;
    }
}

/* @implements ov3:020EF6D4 ds bossBreathDestroy */
BossBreath *bossBreathDestroy(BossBreath *self)
{
    *(const void **) self = vtBossBreath;
    self->vtDrawable = vtBossBreathPart;
    modelDestroy(&self->glow);
    particlesDestroyBase(self);
    return self;
}

/* @implements ov3:020EF6FC ds bossBreathDelete */
BossBreath *bossBreathDelete(BossBreath *self)
{
    *(const void **) self = vtBossBreath;
    self->vtDrawable = vtBossBreathPart;
    modelDestroy(&self->glow);
    particlesDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov3:020EF728 ds bossBreathDraw */
void bossBreathDraw(BossBreath *self, u8 *view)
{
    GXDLInfo list;
    ObjectLight picture;
    Vec zero = { 0, 0, 0 };

    drawListBegin(&list);
    textureGetState(self->material, &picture);
    if (self->count)
        billboardsDrawEach(view + 0xC, &list, &zero, self->size, self->drawColour, self->at, self->sizes, self->sine, self->cosine,
                      self->life, self->colour, self->count, self->drawFlags, &picture);
    if (self->state == BREATH_ON) {
        modelBegin(&self->glow, view + 0xC, &self->matrix, &list);
        modelFinish(&self->glow, &list);
    }
    drawListEnd(&list);
}

/* @implements ov3:020EF7DC ds bossBreathDrawPart
   the drawing through its second table: self is 0x48 further there */
asm void bossBreathDrawPart(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =bossBreathDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
