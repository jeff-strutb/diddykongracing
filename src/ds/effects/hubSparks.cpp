/* hubSparks.cpp: the small sparks that fly up behind something fast on the island: a swarm of particles that lives less
   than half a second. */
#include "ds.h"
#include "nitro.h"
#include "hub.h"

struct HubSparks {
    virtual void start();               /* +00 */
    virtual void update();
    virtual void destroy();
    virtual void free();
    virtual void f10(); virtual void f14(); virtual void f18(); virtual void f1C();
    virtual void f20(); virtual void f24(); virtual void f28(); virtual void f2C(); virtual void f30();
    virtual void spawn(u16 i);          /* +34 */
    virtual void step(u16 i);           /* +38 */
    virtual void stepAll();             /* +3C */
    u8 pad04[0xC];
    s32 id;                             /* 10 */
    u8 pad14[0xC];
    Vec pos;                            /* 20 */
    u8 pad2C[0x78];
    s16 *size;                          /* A4: of each */
    u8 padA8[0x16];
    u16 colour;                         /* BE */
    u8 plain;                           /* C0: drawn without turning */
    u8 padC1[7];
    s32 age;                            /* C8 */
};

#define SPARKS_MOST 0x96

extern "C" {

s32 drawBudgetPayObject(Vec *eye, Vec *at, s32 id, fx32 far2);        /* how much may be drawn there */
void *particlesDestroyBase(void *self);
void particlesCreate(void *self, u32 parts, u32 most);
void particlesSetTexture(void *self, void *file);
void particlesEmit(void *self, u16 count);
void particlesKill(void *self, s32 i);
void particlesSetScale(void *self, s16 scale);
void particlesSetOffsetIn(void *self, s32 i, fx32 spread);
void particlesSetSpread(void *self, s32 i, s16 up, s16 wide, s16 loose);
void particlesAddRise(void *self, s32 i, s32 add);
void particlesMoveOffset(void *self, s32 i);
void particlesDraw(void *self, HubCamera *view);

/* @implements ov1:020E5DA8 ds hubSparksStart */
void hubSparksStart(HubSparks *self)
{
    s32 most = FX_MulFunc(4, drawBudgetPayObject(&gCameras->pos, &self->pos, self->id, 0x7FFFFFFF));

    if (most == 0) {
        objectKill(self);
        return;
    }
    particlesCreate(self, SPARKS_MOST, most);
    particlesSetScale(self, 0x333);
    particlesSetTexture(self, assetGet(0x8D5));
    solidObjectSetBox(self, &self->pos, 0x2000, 0x2000, 0x2000);
    self->age = 0;
    self->plain = 1;
    self->colour = 0x7ED6;
}

/* @implements ov1:020E5E34 ds hubSparksUpdate */
void hubSparksUpdate(HubSparks *self)
{
    self->age++;
    self->stepAll();
    if (self->age <= 10) {
        particlesEmit(self, 1);
    }
    if (self->age > 25) {
        objectKill(self);
    }
}

/* @implements ov1:020E5E70 ds hubSparksSpawn
   a new spark: anywhere near, flying up, of any size */
void hubSparksSpawn(HubSparks *self, s32 i)
{
    particlesSetOffsetIn(self, i, 0x666);
    particlesSetSpread(self, i, 0x52, 0x19A, 0x52);
    self->size[i] = MATH_Rand32(&gRandom, 0x1000) + 0x200;
}

/* @implements ov1:020E5ECC ds hubSparksStep
   one frame of a spark: it falls and grows, and goes out after eight frames or so */
void hubSparksStep(HubSparks *self, s32 i)
{
    particlesAddRise(self, i, -0x29);
    particlesMoveOffset(self, i);
    self->size[i] += 0x29;
    if (MATH_Rand32(&gRandom, 8) == 0) {
        particlesKill(self, i);
    }
}

/* @implements ov1:020E5F24 ds hubSparksDestroy */
HubSparks *hubSparksDestroy(HubSparks *self)
{
    particlesDestroyBase(self);
    return self;
}

/* @implements ov1:020E5F30 ds hubSparksDelete */
HubSparks *hubSparksDelete(HubSparks *self)
{
    particlesDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020E5F44 ds particlesDrawThunk
   draws a swarm, called by the second table of the object */
asm void particlesDrawThunk(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =particlesDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
