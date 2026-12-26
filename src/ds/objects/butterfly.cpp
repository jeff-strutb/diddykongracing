/* butterfly.cpp: butterflies, and the place of a level that makes them. Each flutters about in its round field, turns back
   at the edge and hops up now and then. There are none in a race between machines. */
#include "actor.h"

struct ButterflyField : Actor {
    fx32 radius;                                /* 48 */
    fx32 height;                                /* 4C */
    fx32 radiusSquared;                         /* 50 */
};

struct Butterfly : Solid {
    ButterflyField *field;                      /* 78 */
    Billboard picture;                          /* 7C */
    Mtx43 matrix;                               /* 94 */
    s32 flap;                                   /* C4: 0 to 15, one beat of the wings */
    fx32 turn;                                  /* C8: of the heading in a frame */
    s32 turnTime;                               /* CC: frames since it last chose where to turn */
    s32 hopTime;                                /* D0: since the last hop */
    fx32 climb;                                 /* D4: up in a frame, while it hops */
    fx32 hopFrom;                               /* D8: the height where the hop began */
    fx32 homeHeading;                           /* DC */
    fx32 length;                                /* E0: all four are halved: along the body, */
    fx32 left, middle, right;                   /* E4, E8, EC: and across it */
    fx32 texLength;                             /* F0 */
    fx32 texLeft, texBody0, texBody1, texRight; /* F4 */

    void butterflyFly();
    void butterflyHop();
    void butterflyTurnBack();
};

extern const fx32 butterflyWingLeans[5];                /* how high a wing's tip is and how far it leans in, 0 to 4 */
extern const fx32 butterflyWingHeights[5];

extern "C" {

/* the states, one constant for each place that sets one */
typedef void (Butterfly::*ButterflyState)();
extern const ButterflyState butterflyStartFly, butterflyHoppedFly, butterflyTurnedFly, butterflyFlownHop, butterflyStrayedTurnBack;
const ButterflyState butterflyFlownHop = &Butterfly::butterflyHop;
const ButterflyState butterflyTurnedFly = &Butterfly::butterflyFly;
const ButterflyState butterflyHoppedFly = &Butterfly::butterflyFly;
const ButterflyState butterflyStartFly = &Butterfly::butterflyFly;
const ButterflyState butterflyStrayedTurnBack = &Butterfly::butterflyTurnBack;

void butterflySetPicture(Butterfly *self, s32 kind);
void butterflyPlace(Butterfly *self);
void butterflyFlap(Butterfly *self);
void butterflyDrawBody(Butterfly *self, GXDLInfo *list, Texture *texture, fx32 near, fx32 far);

/* 0 to max-1, as the library has it: the product of two unsigned 64-bit values. Exact for a limit that is a variable */
static inline u32 randomTo(Random *r, u32 max)
{
    r->x = (s64) r->mul * (s64) r->x + r->add;
    if (max == 0)
        return (u32) (r->x >> 32);
    return (u32) ((r->x >> 32) * max >> 32);
}

static inline void butterflyLevel(Butterfly *self)
{
    if (self->rot.z > 0) {
        self->rot.z -= 0x12000;
        if (self->rot.z < 0)
            self->rot.z = 0;
    }
}

static inline void butterflyForward(Butterfly *self)
{
    fx32 sine;
    fx32 cosine = fxSinCos(self->rot.y - 0x40000, &sine);
    self->pos.x += FX_MulFunc(0x7B, sine);
    self->pos.z += FX_MulFunc(0x7B, cosine);
}

/* @implements main:02022E94 ds butterflyFieldStart
   the level says what kind; 0 is both by turns */
void butterflyFieldStart(ButterflyField *self)
{
    if (!playersAreMany()) {
        s32 count = self->setup[8];
        s32 kind = self->setup[7];
        s32 i;

        self->radius = self->setup[6];
        self->height = self->setup[5];
        self->radiusSquared = FX_MulFunc(self->radius, self->radius);
        for (i = 0; i < count; i++) {
            Butterfly *b = (Butterfly *) objectListMakeOwn(gObjects, 0xBA, 4, self->pos.x, self->pos.y, self->pos.z);
            butterflySetPicture(b, kind == 0 ? i % 2 + 1 : kind);
            b->field = self;
            butterflyPlace(b);
        }
    }
}

/* @implements main:02022F14 ds butterflyFieldUpdate */
void butterflyFieldUpdate(ButterflyField *self)
{
}

/* @implements main:02022F18 ds butterflyFieldDestroy */
ButterflyField *butterflyFieldDestroy(ButterflyField *self)
{
    objectDestroy2(self);
    return self;
}

/* @implements main:02022F24 ds butterflyFieldDelete */
ButterflyField *butterflyFieldDelete(ButterflyField *self)
{
    objectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:02022F38 ds butterflyStart */
void butterflyStart(Butterfly *self)
{
    placedSetScale(self, 0x2000, 0x2000, 0x2000);
    solidObjectSetBox(self, &self->pos, 0x99A, 0x99A, 0x99A);
    self->flap = 0;
    self->turnTime = 0;
    self->turn = 0;
    self->hopTime = 0;
    objectSetState(self, (ActorState) butterflyStartFly);
}

/* @implements main:02022F8C ds butterflySetPicture */
void butterflySetPicture(Butterfly *self, s32 kind)
{
    s32 file;
    Texture texture;
    fx32 width, length, half;

    switch (kind) {
    case 1:
        file = 0x44D;
        break;
    case 2:
        file = 0x47C;
        break;
    default:
        file = -1;
        break;
    }
    billboardLoad(&self->picture, assetGet(file), 4);
    length = self->picture.height >> 1;
    half = self->picture.width >> 1;
    self->length = length;
    self->left = -half;
    self->middle = half >> 1;
    self->right = half;
    textureGetState(self->picture.texture, &texture);
    width = texture.width << 12;
    self->texLength = texture.height << 12;
    self->texLeft = width;
    self->texBody0 = width + (width >> 1);
    self->texBody1 = (width >> 2) + self->texBody0;
    self->texRight = width << 1;
}

/* @implements main:02023034 ds butterflyPlace
   anywhere in its field */
void butterflyPlace(Butterfly *self)
{
    fx32 sine;
    fx32 angle = randomTo(&gRandom, 0xFF000);
    fx32 distance = randomTo(&gRandom, self->field->radius);
    fx32 cosine = fxSinCos(angle, &sine);
    self->pos.x = self->field->pos.x + FX_MulFunc(distance, sine);
    self->pos.z = self->field->pos.z + FX_MulFunc(distance, cosine);
    self->pos.y = self->field->height + self->field->pos.y - (self->field->height >> 1);
    self->rot.y = randomTo(&gRandom, 0xFF000);
}

/* @implements main:02023100 ds butterflyFly
   state: turns to the other side after half a second to two seconds */
void butterflyFly(Butterfly *self)
{
    butterflyFlap(self);
    self->turnTime++;
    self->hopTime++;
    if (self->turnTime > 120 || (self->turnTime > 30 && actorRand(60) == 1)) {
        if (self->turn > 0)
            self->turn = -(s32) actorRand(0x4000);
        else
            self->turn = actorRand(0x4000);
        self->turnTime = 0;
    }
    butterflyLevel(self);
    self->rot.y += self->turn;
    butterflyForward(self);
    if (vecDistanceSquared(&self->pos, &self->field->pos) > self->field->radiusSquared && self->turnTime >= 0)
        objectSetState(self, (ActorState) butterflyStrayedTurnBack);
    if (self->hopTime > 100 && actorRand(200) == 1) {
        self->climb = 0x1EC;
        self->hopFrom = self->pos.y;
        self->hopTime = 0;
        self->rot.z = -0x20000;
        objectSetState(self, (ActorState) butterflyFlownHop);
    }
}

/* @implements main:0202329C ds butterflyTurnBack
   state: until it heads for the middle; then it has a second and a half to get there */
void butterflyTurnBack(Butterfly *self)
{
    butterflyFlap(self);
    if (objectIsNewState(self)) {
        self->turn = 0x2000;
        self->homeHeading = (FX_Atan2Idx(self->pos.x - self->field->pos.x, self->pos.z - self->field->pos.z) << 4) - 0x40000;
    }
    self->rot.y += self->turn;
    butterflyLevel(self);
    butterflyForward(self);
    if (actorAbs(fxWrap(self->rot.y - self->homeHeading, 0, 0xFF000)) < 0x4000) {
        self->turnTime = -90;
        self->turn = 0;
        objectSetState(self, (ActorState) butterflyTurnedFly);
    }
}

/* @implements main:02023368 ds butterflyHop
   state: up and down again, nose first */
void butterflyHop(Butterfly *self)
{
    butterflyFlap(self);
    self->climb -= 0x29;
    self->rot.z = FX_MulFunc(FX_MulFunc(self->climb, 0x8555), -0x40000);
    butterflyForward(self);
    self->pos.y += self->climb;
    if (self->pos.y < self->hopFrom) {
        s32 volume;
        self->pos.y = self->hopFrom;
        objectSetState(self, (ActorState) butterflyHoppedFly);
        volume = soundGetVolumeFrom(0x1000, &self->pos, gCameras->camera);
        if (volume > 0)
            soundPlay(0x3A, volume, 1, 0x500, 0x40, FX_ONE, 0, 0);
    }
}

/* @implements main:02023428 ds butterflyUpdate */
void butterflyUpdate(Butterfly *self)
{
    (self->*self->state)();
    placedGetMtx(self, &self->matrix);
    solidObjectSetBox(self, &self->pos, 0x99A, 0x99A, 0x99A);
}

/* @implements main:0202346C ds butterflyFlap */
void butterflyFlap(Butterfly *self)
{
    s32 flap = self->flap + 1;
    while (flap > 15)
        flap -= 16;
    self->flap = flap;
}

/* @implements main:02023484 ds butterflyDraw */
void butterflyDraw(Butterfly *self, u8 *view)
{
    GXDLInfo list;
    Texture texture;
    fx32 near, far;

    drawListBegin(&list);
    if (self->flap <= 4) {
        near = butterflyWingHeights[self->flap];
        far = butterflyWingLeans[self->flap];
    } else if (self->flap <= 8) {
        near = butterflyWingHeights[8 - self->flap];
        far = butterflyWingLeans[8 - self->flap];
    } else if (self->flap <= 12) {
        near = -butterflyWingHeights[self->flap - 8];
        far = -butterflyWingLeans[self->flap - 8];
    } else {
        near = -butterflyWingHeights[16 - self->flap];
        far = -butterflyWingLeans[16 - self->flap];
    }
    textureGetState(self->picture.texture, &texture);
    butterflyDrawBody(self, &list, &texture, near, far);
    drawListEnd(&list);
}

/* @implements main:02023510 ds butterflyDrawBody
   a strip of three pieces: a wing, the body, a wing */
void butterflyDrawBody(Butterfly *self, GXDLInfo *list, Texture *texture, fx32 near, fx32 far)
{
    G3C_PolygonAttr(list, 0, 0, 3, 1, 31, 0x9000);
    G3C_TexImageParam(list, texture->format, 0, texture->sizeS, texture->sizeT, 3, 2, 1, texture->address);
    if (texture->format != 0 && texture->format != 7)
        G3C_TexPlttBase(list, texture->palette, texture->format);
    G3C_MtxMode(list, 1);
    G3C_PushMtx(list);
    G3C_MultMtx43(list, &self->matrix);
    G3C_Begin(list, 3);
    G3C_Color(list, 0x7FFF);
    listTexCoord(list, self->texLeft, self->texLength << 1);
    listVtx16(list, self->left, self->length, near);
    listTexCoord(list, self->texLeft, self->texLength);
    listVtx16(list, self->left, -self->length, near);
    listTexCoord(list, self->texBody0, self->texLength << 1);
    listVtx16(list, 0, self->length, 0);
    listTexCoord(list, self->texBody0, self->texLength);
    listVtx16(list, 0, -self->length, 0);
    listTexCoord(list, self->texBody1, self->texLength << 1);
    listVtx16(list, self->middle, self->length, near);
    listTexCoord(list, self->texBody1, self->texLength);
    listVtx16(list, self->middle, -self->length, near);
    listTexCoord(list, self->texRight, self->texLength << 1);
    listVtx16(list, self->right, self->length, far);
    listTexCoord(list, self->texRight, self->texLength);
    listVtx16(list, self->right, -self->length, far);
    G3C_End(list);
    G3C_PopMtx(list, 1);
}

/* @implements main:02023724 ds butterflyDestroy */
Butterfly *butterflyDestroy(Butterfly *self)
{
    solidObjectDestroy2(self);
    return self;
}

/* @implements main:02023730 ds butterflyDelete */
Butterfly *butterflyDelete(Butterfly *self)
{
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:02023744 ds butterflyDrawFromList
   from the drawn part to the whole */
asm void butterflyDrawFromList(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =butterflyDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
