/* bell.cpp: two flat things that hang and swing when they are hit, the harder the wider, for as long as the swing lasts.
   One of them is the bell: when the player rings it the drawbridge comes down. */
#include "actor.h"

#define KIND_HANGING 0x52
#define KIND_BELL 0x55
#define KIND_DRAWBRIDGE 0xDA
#define SWING_TIME (60 << 12)                   /* there and back */
#define SWING_MOST (15 << 12)

/* what it is told of the one who runs into it */
typedef struct { u8 pad00[0x20]; HitBody *other; } BellContact;

struct Bell : Solid {
    Billboard picture;                          /* 78 */
    s32 shadow;                                 /* 90: a texture */
    HitBody body;                               /* 94 */
    u8 swings;                                  /* D8 */
    fx32 side;                                  /* DC: one or minus one, the side it goes to first */
    fx32 time;                                  /* E0 */
    fx32 angle;                                 /* E4 */
    fx32 strength;                              /* E8 */
};

extern "C" {

extern u8 vtBell[], vtBellPart[];
extern u8 gTajRace;                           /* time trial */

void *objectListFindKind(void *all, s32 kind);
void billboardDrawTurnedAt(Billboard *b, void *view, GXDLInfo *list, Vec *at, fx32 sine, fx32 cosine);

void drawbridgeOpen(void *drawbridge);
void bellDraw(Bell *self, void *view);

/* @implements ov0:020E7888 ds bellStart */
void bellStart(Bell *self)
{
    s32 file;
    fx32 drop;

    self->swings = 0;
    if (self->kind == KIND_HANGING) {
        file = 0x455;
        drop = -0x3333;
    } else {
        file = 0x456;
        drop = -0x6333;
    }
    billboardLoad(&self->picture, assetGet(file), 4);
    self->picture.colour = 0x24;
    solidObjectSetBox(self, &self->pos, 0xCCD, 0x3000, 0xCCD);
    self->pos.y += FX_Div(self->picture.height, 0x2000);
    self->shadow = textureUse(0x3DF99785, 0);
    objectSetBody(self, &self->body, 15, 0x800);
    Vec middle;
    middle = self->pos;
    middle.y += drop;
    colliderPlace(&self->body, &middle);
    colliderSetKind(&self->body, 4);
    colliderSetKind(&self->body, 5);
    colliderSetKind(&self->body, 6);
    self->body.flags |= 2;
    colliderListAdd(gColliders, &self->body);
}

/* @implements ov0:020E7974 ds bellHit
   a hit much harder than the swing it is in is heard */
void bellHit(Bell *self, BellContact *contact)
{
    fx32 strength = FX_MulFunc(actorAbs(vecDistanceSquared(&contact->other->from, &contact->other->to)), 250 << 12);

    if (strength > self->strength << 1) {
        if (self->kind == KIND_BELL) {
            soundPlaySimple(0x20, soundGetVolumeAt(0x1000, &self->pos, &gCameras->camera->pos, 225 << 12, 18), 3, 0);
            s32 who;
            if (!gTajRace && (!playersAreMany() || (who = contact->other->id, who == playersGetLocal()))) {
                void *drawbridge = objectListFindKind(gObjects, KIND_DRAWBRIDGE);
                if (drawbridge)
                    drawbridgeOpen(drawbridge);
            }
        } else {
            soundPlaySimple(0x22, soundGetVolumeAt(0x1000, &self->pos, &gCameras->camera->pos, 225 << 12, 18), 2, 0);
        }
    }
    if (!self->swings) {
        self->swings = 1;
        self->side = MATH_Rand32(&gRandom, 2) ? 0x1000 : -0x1000;
        self->time = 0;
        self->strength = strength;
    } else {
        self->strength = strength;
    }
    self->strength = self->strength < SWING_MOST ? self->strength : SWING_MOST;
}

/* @implements ov0:020E7AB0 ds bellUpdate */
void bellUpdate(Bell *self)
{
    if (self->swings) {
        self->time = FX_ModS32(self->time + 0x1000, SWING_TIME);
        self->strength = FX_MulFunc(self->strength, 0xFEC);
        if (self->strength < 0x19A && self->time < 0x5000) {
            self->swings = 0;
            self->angle = 0;
        } else {
            fx32 swing = fxSin(FX_MulFunc(FX_Div(self->time, SWING_TIME), 0x100000));
            self->angle = FX_MulFunc(FX_MulFunc(swing, self->side), self->strength);
        }
    }
}

/* @implements ov0:020E7B4C ds bellDestroy */
Bell *bellDestroy(Bell *self)
{
    *(void **) self = vtBell;
    self->vtDrawn = vtBellPart;
    colliderListTake(gColliders, &self->body);
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov0:020E7B7C ds bellDelete */
Bell *bellDelete(Bell *self)
{
    *(void **) self = vtBell;
    self->vtDrawn = vtBellPart;
    colliderListTake(gColliders, &self->body);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov0:020E7BB0 ds bellDraw
   the picture turned by the swing, and once and for all the shadow */
void bellDraw(Bell *self, void *view)
{
    struct { u32 f00; u16 max; u16 f06; u32 f08, f0C; u8 triangle[8][0x38]; } shadow;
    GXDLInfo list;
    GXDLInfo kept;
    Texture texture;

    drawListBegin(&list);
    fx32 sine = fxSin(self->angle);
    fx32 cosine = fxCos(self->angle);
    billboardDrawTurnedAt(&self->picture, view, &list, &self->pos, sine, cosine);
    drawListEnd(&list);
    if (self->list == -1) {
        keptListBegin(shadowListSize(8), &self->list, &kept);
        textureGetState(self->shadow, &texture);
        shadow.max = 8;
        shadowDraw(gGround->ground, (Shadow *) &shadow, 0, &self->pos, 0x1000, &texture, &kept, 0, 0);
        keptListEnd(self->list, &kept);
    }
    keptListDraw(self->list);
}

/* @implements ov0:020E7C58 ds bellPartDraw
   from the part at 0x48 to the whole: the compiler's step */
asm void bellPartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =bellDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
