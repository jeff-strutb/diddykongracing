/* turntable.cpp: a thing that turns and rocks under the racers who drive against it and pushes them aside. Between
   machines it turns evenly, and each one tells the others its heading once a second. */
#include "actor.h"

/* a racer as this thing sees him */
typedef struct { u8 pad00[0x20]; Vec pos; u8 pad2C[0x12C]; Vec velocity; } PushedRacer;         /* 158: times 16 */

typedef struct { u8 pad00[0x38]; PushedRacer *racer; Vec normal; } HitContact;

struct HitModel {                               /* the model that others drive on */
    u8 pad00[0x13E];
    u8 touched;                                 /* 13E (2C2): somebody did in this frame */
    u8 pad13F;
    HitContact contact;                         /* 140 (2C4): the racer at 2FC, the normal at 300 */
};

struct Turntable : Solid {
    virtual void drawModel(void *view, HitModel *model, s32 a, Mtx43 *at, s16 *list);   /* +34 */
    u8 pad78[0xDC];
    Mtx43 matrix;                               /* 154 */
    HitModel model;                             /* 184 */
    u32 sentTime;                               /* 30C */
    fx32 rock;                                  /* 310: of the rotation about x in a frame */
    fx32 turn;                                  /* 314: of the heading */
};

typedef struct { u8 *at; s32 bit; } BitWriter;

extern u8 vtTurntable[], vtTurntablePart[];
extern u32 gTime;                          /* the frame counter that all machines share */

extern "C" {

void vecReflect(const Vec *normal, Vec *v, fx32 share);
void vecShiftLeft(const Vec *v, Vec *out, s32 shift);
void vecShiftRight(const Vec *v, Vec *out, s32 shift);
BOOL netSessionIsHosting(void);
void hitMeshLoad(HitModel *model, s32 file);
void hitMeshDestroy(HitModel *model);
void hitMeshPlace(HitModel *model, Vec *scale, Vec *rot, Vec *pos);
void bitStreamInit(BitWriter *bits, void *data);
void bitStreamSeek(BitWriter *bits, s32 at);
s32 bitStreamRead(BitWriter *bits, s32 count, BOOL isSigned);
void bitStreamWrite(BitWriter *bits, s32 value, s32 count);
void turntablePush(Turntable *self);

/* @implements main:020243A8 ds turntableStart */
void turntableStart(Turntable *self)
{
    hitMeshLoad(&self->model, 0x3A0);
    self->order = 3;
    self->rot.y = self->setup[5];
    placedSetScale(self, self->setup[6], self->setup[6], self->setup[6]);
    solidObjectSetBox(self, &self->pos, 0xA000, 0x2000, 0xA000);
    self->rock = actorRand(0x2000) - 0x1000;
    self->turn = 0;
    self->sentTime = (self->id & 3) * 15;
    mapAdd(self, 0x12EB, 0x12EC, 1, 1);
}

/* @implements main:02024444 ds turntableUpdate */
void turntableUpdate(Turntable *self)
{
    if (!playersAreMany())
        turntablePush(self);
    self->rot.x += self->rock;
    self->rot.y += self->turn;
    if (playersAreMany()) {
        self->rock = 0x99A;
        self->turn = 0x1333;
        if (netSessionIsHosting() && gTime - self->sentTime > 60) {
            u8 message[8];
            BitWriter bits;
            message[0] = 0x15;
            message[0] |= 0x80;
            bitStreamInit(&bits, &message[1]);
            bitStreamWrite(&bits, self->id, 10);
            bitStreamWrite(&bits, self->rot.y, 20);
            netMessagesPost(gNet, message, 5, 0xFFFF);
            self->sentTime = gTime;
        }
    } else {
        self->turn = FX_MulFunc(self->turn, 0xFD7);
        if (actorAbs(self->rock) > 0x19A)
            self->rock = FX_MulFunc(self->rock, 0xFAE);
    }
    placedGetMtx(self, &self->matrix);
    hitMeshPlace(&self->model, &self->scale, &self->rot, &self->pos);
    self->model.touched = 0;
}

/* @implements main:02024564 ds turntableDraw */
void turntableDraw(Turntable *self, void *view)
{
    self->drawModel(view, &self->model, 0, &self->matrix, &self->list);
}

/* @implements main:02024588 ds turntablePush
   a racer who stands no higher than its middle is thrown back, and the thing gets a part of his speed. How far he is
   from the middle counts for both. */
void turntablePush(Turntable *self)
{
    HitContact *contact;
    PushedRacer *racer;
    const Vec *normal;
    Vec axis, v, push, side, off, rest, speed;
    fx32 distance, by, dot, k;

    contact = self->model.touched ? &self->model.contact : NULL;
    if (contact == NULL || (racer = self->model.contact.racer, racer->pos.y >= self->pos.y + 0x19A))
        return;
    FX_SqrtAsync(vecDistanceSquared(&racer->pos, &self->pos));
    axis.x = fxSin(self->rot.y);
    axis.y = 0;
    axis.z = fxCos(self->rot.y);
    normal = &self->model.contact.normal;
    v.x = normal->x;
    v.y = normal->y;
    v.z = normal->z;
    vecScale(VEC_DotProduct(&v, &axis), &axis, &v);
    distance = FX_GetSqrtResult();
    by = FX_MulFunc(FX_MulFunc(self->turn << 1, 0x3244), distance) >> 8;
    by = FX_MulFunc(by, FX_MulFunc(distance, 0x266));
    vecScale(by, &axis, &push);
    side.x = axis.z;
    side.z = -axis.x;
    side.y = 0;
    VEC_Subtract(&self->pos, &racer->pos, &off);
    dot = VEC_DotProduct(&side, &off);
    if (dot < 0) {
        push.x *= -1;
        push.z *= -1;
    }
    VEC_Subtract(&v, &push, &rest);
    k = VEC_DotProduct(&axis, &rest);
    if (dot < 0)
        k *= -1;
    self->turn += FX_MulFunc(FX_MulFunc(k, distance), 0x8000);
    self->turn = fxClamp(self->turn, -0x3800, 0x3800);
    self->rock += (actorRand(0x400) - 0x1000) >> 1;
    self->rock = fxClamp(self->rock, -0x1000, 0x1000);
    vecReflect(&axis, &rest, 0x99A);
    vecShiftRight(&racer->velocity, &speed, 4);
    VEC_Add(&rest, &speed, &rest);
    VEC_Add(&rest, &push, &v);
    vecShiftLeft(&v, &racer->velocity, 4);
}

/* @implements main:02024754 ds turntableReceive
   the heading as another machine has it */
void turntableReceive(Turntable *self, ActorMessage *message)
{
    if (MESSAGE_KIND(message) == 0x15) {
        BitWriter bits;
        bitStreamInit(&bits, &message->player);
        bitStreamSeek(&bits, 10);
        self->rot.y = bitStreamRead(&bits, 20, FALSE);
    } else {
        objectReceive(self, message);
    }
}

/* @implements main:0202478C ds turntableDestroy */
Turntable *turntableDestroy(Turntable *self)
{
    *(void **) self = vtTurntable;
    self->vtDrawn = vtTurntablePart;
    mapRemove(self);
    hitMeshDestroy(&self->model);
    solidObjectDestroy2(self);
    return self;
}

/* @implements main:020247B8 ds turntableDelete */
Turntable *turntableDelete(Turntable *self)
{
    *(void **) self = vtTurntable;
    self->vtDrawn = vtTurntablePart;
    mapRemove(self);
    hitMeshDestroy(&self->model);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:020247EC ds turntableDrawFromList
   from the drawn part to the whole */
asm void turntableDrawFromList(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =turntableDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
