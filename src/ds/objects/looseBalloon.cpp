/* looseBalloon.cpp: a golden balloon that floats about in a world: it flies in a circle, a little faster all the time,
   until the player's racer comes near and takes it. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "game.h"

#define CIRCLE 0x3800
#define NEAR 0x1000
#define MOST_SPEED 0x333
#define SHADOW_PLACES 8

typedef struct { u8 pad00[0x20]; Vec pos; } Racer;
typedef struct { void *vt; void *ground; } Course;
typedef struct { u8 bytes[0x24]; } ObjectLight;

/* the triangles of the ground under a shadow */
typedef struct { u8 pad00[4]; u16 max, count; u8 pad08[8]; u8 triangles[SHADOW_PLACES][0x38]; } Shadow;

typedef struct {
    const void *vt;                             /* 00 */
    u8 pad04[0x1C];
    Vec pos, scale, rot;                        /* 20 */
    u8 pad44[0x34];
    u8 picture[0xC];                            /* 78 */
    fx32 width, height;                         /* 84 */
    u32 drawFlags;                              /* 8C: how billboardDraw draws it */
    u8 pad90[0x14];
    void *light;                                /* A4 */
    Vec middle;                                 /* A8: of the circle */
    u8 taken;                                   /* B4 */
    u8 padB5[3];
    fx32 speed;                                 /* B8: of the angle, each frame */
} LooseBalloon;

extern Course *gGround;
extern void *gObjects;
extern Racer *gRacers[8];

fx32 vecDistanceSquared(const Vec *a, const Vec *b);
fx32 fxSin(fx32 angle);
fx32 fxCos(fx32 angle);
void drawListBegin(GXDLInfo *list);
void drawListEnd(GXDLInfo *list);
s32 shadowListSize(s32 triangles);
void shadowDraw(void *ground, Shadow *shadow, s32 a, Vec *at, fx32 size, ObjectLight *light, GXDLInfo *list, s32 b, s32 c);
void objectKill(void *self);
void solidObjectSetBox(void *self, Vec *middle, fx32 x, fx32 y, fx32 z);
void *spriteObjectDestroy2(void *self);
void spriteObjectSetAsset(void *self, s32 file);
void *objectListMakeOwn(void *maker, s32 kind, s32 a, fx32 x, fx32 y, fx32 z);
u8 *objectListFindKind(void *maker, s32 kind);
void billboardDrawAt(void *picture, void *view, GXDLInfo *list, Vec *pos);
void textureGetState(void *light, ObjectLight *out);
void *textureUse(u32 hash, s32 a);
s32 soundPlaySimple(s16 sound, s32 volume, u8 priority, s32 x);
void objectFree(void *self);
void hudSend(s32 part, s32 how, s32 value);
void mapAdd(void *self, s32 a, s32 b, s32 c, s32 d);
void mapRemove(void *self);

void gameSave(void);
void progressAddBalloon(GameProgress *self);
s32 progressGetBalloons(GameProgress *self);
void progressTakeNewBalloon(GameProgress *self);

void looseBalloonTake(LooseBalloon *self);
void looseBalloonSetBox(LooseBalloon *self);

/* @implements main:02042C34 ds looseBalloonStart */
void looseBalloonStart(LooseBalloon *self) {
    spriteObjectSetAsset(self, 0x60B);
    self->drawFlags = 0x14;
    looseBalloonSetBox(self);
    self->light = textureUse(0x3DF99785, 0);
    mapAdd(self, 0xBCC, 0xBCD, 0, 1);
    self->middle.x = self->pos.x;
    self->middle.y = self->pos.y;
    self->middle.z = self->pos.z;
    self->middle.z += CIRCLE;
    self->rot.y = 0x80000;
    self->speed = 0;
    self->taken = FALSE;
}

/* @implements main:02042CB8 ds looseBalloonUpdate */
void looseBalloonUpdate(LooseBalloon *self) {
    if (!self->taken) {
        Vec here = self->pos;
        Racer *racer;
        here.y = 0;
        racer = gRacers[0];
        if (racer) {
            Vec there = racer->pos;
            there.y = 0;
            if (vecDistanceSquared(&here, &there) < NEAR)
                looseBalloonTake(self);
        }
    }
    if (self->speed < MOST_SPEED)
        self->speed += 4;
    self->rot.y += self->speed;
    self->pos.x = self->middle.x + FX_MulFunc(CIRCLE, fxSin(self->rot.y));
    self->pos.z = self->middle.z + FX_MulFunc(CIRCLE, fxCos(self->rot.y));
    looseBalloonSetBox(self);
}

/* @implements main:02042D74 ds looseBalloonDestroy */
LooseBalloon *looseBalloonDestroy(LooseBalloon *self) {
    spriteObjectDestroy2(self);
    return self;
}

/* @implements main:02042D80 ds looseBalloonDelete */
LooseBalloon *looseBalloonDelete(LooseBalloon *self) {
    spriteObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:02042D94 ds looseBalloonDraw
   with a shadow on the ground */
void looseBalloonDraw(LooseBalloon *self, void *view) {
    Shadow shadow;
    ObjectLight light;
    GXDLInfo list;

    drawListBegin(&list);
    billboardDrawAt(self->picture, view, &list, &self->pos);
    shadowListSize(SHADOW_PLACES);
    textureGetState(self->light, &light);
    shadow.max = SHADOW_PLACES;
    shadowDraw(gGround->ground, &shadow, 0, &self->pos, 0x99A, &light, &list, 0, 0);
    drawListEnd(&list);
}

/* @implements main:02042E04 ds looseBalloonTake
   counted, saved, shown and heard */
void looseBalloonTake(LooseBalloon *self) {
    s32 balloons;
    u8 *hub;

    mapRemove(self);
    objectListMakeOwn(gObjects, 0x38, 4, self->pos.x, self->pos.y, self->pos.z);
    progressAddBalloon(&gameProgress);
    progressTakeNewBalloon(&gameProgress);
    gameSave();
    balloons = progressGetBalloons(&gameProgress);
    hudSend(0x1F, 0, balloons);
    if (balloons == 1)
        hudSend(0x1F, 3, 0);
    soundPlaySimple(0x23, 0x1000, 4, 0);
    hub = objectListFindKind(gObjects, 0x73);
    if (hub)
        hub[0x3F4] = TRUE;
    objectKill(self);
}

/* @implements main:02042E8C ds looseBalloonSetBox */
void looseBalloonSetBox(LooseBalloon *self) {
    Vec middle = self->pos;

    middle.y -= 0x400;
    solidObjectSetBox(self, &middle, self->width, 0x800, self->width);
}

/* @implements main:02042EC4 ds looseBalloonPartDraw
   from the part at 0x48 to the whole: the compiler's step */
asm void looseBalloonPartDraw(void) {
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =looseBalloonDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
