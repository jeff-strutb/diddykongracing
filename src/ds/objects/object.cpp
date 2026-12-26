/* object.cpp: what every thing of a level is built on. An Object has a place, a size, a turn and a state: the function
   that is called for it each frame. A SolidObject also has a box, so that it is drawn and met only where the course's
   areas say; for that it holds a second object, its part, that stands in the course's list. */
#include "ds.h"
#include "nitro.h"
#include "object.h"

extern "C" {

/* what a thing runs into others with */
typedef struct {
    u8 pad00[0x2C];
    u32 id;                                     /* 2C */
    s32 kind;                                   /* 30 */
    u8 pad34[8];
    fx32 radius;                                /* 3C */
    Object *owner;                              /* 40: of a ball; a cylinder has its height here */
    Object *cylinderOwner;                      /* 44 */
} ObjectBody;

typedef struct { u8 pad00[0x14]; } Course;

extern u8 vtObject[], vtSolidObject[], vtSolidObjectPart[], vtAreaPart[];
extern const ObjectState __ptmf_null;            /* no state */
extern Course *gGround;

extern void mtx43LookAlong(Mtx43 *out, Vec *way);
extern void sceneAdd(Course *course, void *part, s32 a);
extern void sceneRemove(Course *course, void *part);
extern void sceneItemSetBox(ObjectPart *part, Vec *middle, fx32 x, fx32 y, fx32 z);
extern void colliderPlace(ObjectBody *body, Vec *pos);
extern void objectFree(void *p);
extern BOOL objectPlaceTest(s32 range, fx32 x, fx32 y, fx32 z);
extern void areaTreeFindCorners(void *tree, Vec *box, s16 *areas);

s32 solidObjectGetAreas(SolidObject *self, void *tree, s16 **areas);

static inline void vecScaleBy(fx32 *v, fx32 s) {
    v[0] = FX_MulFunc(v[0], s);
    v[1] = FX_MulFunc(v[1], s);
    v[2] = FX_MulFunc(v[2], s);
}

/* the part, but nothing for nothing */
static inline void *solidObjectGetPart(SolidObject *self) {
    void *part = self;
    if (self)
        part = &self->part;
    return part;
}

static inline void solidObjectTakeOut(SolidObject *self) {
    *(void **) self = vtSolidObject;
    self->part.vt = vtSolidObjectPart;
    sceneRemove(gGround, solidObjectGetPart(self));
    objectDestroy2(self);
}

/* @implements main:0200E500 ds objectInit */
Object *objectInit(Object *self) {
    self->next = NULL;
    self->prev = NULL;
    *(void **) self = vtObject;
    self->kind = 0;
    self->flags |= OBJECT_JUST_MADE;
    self->place = NULL;
    self->state = __ptmf_null;
    return self;
}

/* @implements main:0200E534 ds objectDestroy */
Object *objectDestroy(Object *self) {
    return self;
}

/* @implements main:0200E538 ds objectDelete */
Object *objectDelete(Object *self) {
    objectFree(self);
    return self;
}

/* @implements main:0200E544 ds objectDestroy2 */
Object *objectDestroy2(Object *self) {
    return self;
}

/* @implements main:0200E548 ds objectIsNewState
   TRUE once, the first time a state asks */
BOOL objectIsNewState(Object *self) {
    BOOL is = self->flags & OBJECT_NEW_STATE;
    self->flags &= ~OBJECT_NEW_STATE;
    return is;
}

/* @implements main:0200E568 ds objectSetState */
void objectSetState(Object *self, ObjectState state) {
    self->flags |= OBJECT_NEW_STATE;
    self->state = state;
}

/* @implements main:0200E588 ds objectKill
   the list takes it out at the end of the frame */
void objectKill(Object *self) {
    self->flags |= OBJECT_DEAD;
}

/* @implements main:0200E598 ds objectIsNear
   near enough to the player to go on being */
BOOL objectIsNear(Object *self) {
    return objectPlaceTest(self->range, self->pos.x, self->pos.y, self->pos.z);
}

/* @implements main:0200E5AC ds objectSetIdentity */
void objectSetIdentity(Object *self, s32 kind, u32 id, s32 order) {
    self->kind = kind;
    self->id = id;
    self->order = order;
}

/* @implements main:0200E5B8 ds objectSetPlacement */
void objectSetPlacement(Object *self, Placement *place, u32 id, s32 order) {
    objectSetIdentity(self, place->kind, id, order);
    self->place = place;
    self->range = place->range;
}

/* @implements main:0200E5D4 ds objectMakeMtx
   turned to look the way given, with its own size and place */
void objectMakeMtx(Object *self, Vec *way, Mtx43 *out) {
    mtx43LookAlong(out, way);
    fx32 x = self->scale.x;
    if (x != FX_ONE)
        vecScaleBy(out->m[0], x);
    fx32 y = self->scale.y;
    if (y != FX_ONE)
        vecScaleBy(out->m[1], y);
    fx32 z = self->scale.z;
    if (z != FX_ONE)
        vecScaleBy(out->m[2], z);
    out->m[3][0] = self->pos.x;
    out->m[3][1] = self->pos.y;
    out->m[3][2] = self->pos.z;
}

/* @implements main:0200E668 ds objectHit
   a body of the object ran into something; nothing, unless the kind has its own */
void objectHit(Object *self) {
}

/* @implements main:0200E66C ds objectMoved
   a body of the object was moved; nothing, unless the kind has its own */
void objectMoved(Object *self) {
}

/* @implements main:0200E670 ds objectSetBody
   a ball at the object's place */
void objectSetBody(Object *self, ObjectBody *body, s32 kind, fx32 radius) {
    body->owner = self;
    body->id = self->id;
    body->kind = kind;
    body->radius = radius;
    colliderPlace(body, &self->pos);
}

/* @implements main:0200E68C ds objectSetBody2
   a cylinder; its height stands where a ball has its owner */
void objectSetBody2(Object *self, ObjectBody *body, s32 kind, fx32 radius, fx32 height) {
    body->cylinderOwner = self;
    body->id = self->id;
    body->kind = kind;
    body->radius = radius;
    *(fx32 *) &body->owner = height;
    colliderPlace(body, &self->pos);
}

/* @implements main:0200E6AC ds objectTrigger
   a touch plate linked to it was touched; nothing, unless the kind has its own */
void objectTrigger(Object *self) {
}

/* @implements main:0200E6B0 ds objectReceive
   a message from another object; most kinds end with this for those they do not know */
void objectReceive(Object *self, void *message) {
}

/* @implements main:0200E6B4 ds objectUpdate */
void objectUpdate(Object *self) {
}

/* @implements main:0200E6B8 ds objectStart */
void objectStart(Object *self) {
}

/* @implements main:0200E6BC ds solidObjectInit */
SolidObject *solidObjectInit(SolidObject *self) {
    objectInit(self);
    self->part.next = NULL;
    self->part.prev = NULL;
    self->part.vt = vtAreaPart;
    *(void **) self = vtSolidObject;
    self->part.vt = vtSolidObjectPart;
    self->part.areas[0] = -1;
    sceneAdd(gGround, solidObjectGetPart(self), 3);
    return self;
}

/* @implements main:0200E704 ds solidObjectDestroy */
SolidObject *solidObjectDestroy(SolidObject *self) {
    solidObjectTakeOut(self);
    return self;
}

/* @implements main:0200E738 ds solidObjectDelete */
SolidObject *solidObjectDelete(SolidObject *self) {
    solidObjectTakeOut(self);
    objectFree(self);
    return self;
}

/* @implements main:0200E770 ds solidObjectDestroy2 */
SolidObject *solidObjectDestroy2(SolidObject *self) {
    solidObjectTakeOut(self);
    return self;
}

/* @implements main:0200E7A4 ds solidObjectGetAreas
   the areas its box stands in, looked up once; there is always room for four */
s32 solidObjectGetAreas(SolidObject *self, void *tree, s16 **areas) {
    if (self->part.areas[0] == -1)
        areaTreeFindCorners(tree, &self->part.boxMin, self->part.areas);
    *areas = self->part.areas;
    return 4;
}

/* @implements main:0200E7CC ds solidObjectSetBox */
void solidObjectSetBox(SolidObject *self, Vec *middle, fx32 x, fx32 y, fx32 z) {
    self->part.areas[0] = -1;
    sceneItemSetBox(&self->part, middle, x, y, z);
}

#ifndef DS_NO_ASM

/* @implements main:0200E7E4 ds solidPartGetAreas
   solidObjectGetAreas, called with the part */
asm s32 solidPartGetAreas(ObjectPart *part, void *tree, s16 **areas) {
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =solidObjectGetAreas
    push {r2}
    mov r2, r12
    pop {pc}
}

#else

s32 solidPartGetAreas(ObjectPart *part, void *tree, s16 **areas) {
    return solidObjectGetAreas((SolidObject *) ((u8 *) part - 0x48), tree, areas);
}

#endif

}
