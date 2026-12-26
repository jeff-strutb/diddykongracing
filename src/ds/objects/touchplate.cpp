/* touchplate.cpp: a round plate on the track that sets off the things linked to it while a racer stands on it. In a
   race of several consoles each tells the others when its racer steps on or off. */
#include "ds.h"
#include "nitro.h"
#include "menuparts.h"

struct LevelObject {
    u8 pad00[0x14];
    fx32 size;                                  /* 14: here the radius */
};

/* The body with which an object meets others: here an upright cylinder. */
struct CollisionShape {
    virtual void getSize(s16 *size);            /* +00 */
    virtual void meet(CollisionShape *other);   /* +04 */
    virtual s64 test(CollisionShape *other);    /* +08 */
    virtual void v0C();
    u8 pad04[8];
    Vec pos;                                    /* 0C */
    u8 pad18[0x10];
    s32 flags;                                  /* 28 */
    s32 id;                                     /* 2C */
    s32 kind;                                   /* 30 */
    u8 pad34[8];
    fx32 radius;                                /* 3C */
    fx32 radiusSquared;                         /* 40 */
    void *owner;                                /* 44 */
};

struct TouchPlate : Actor {
    s32 linkCount;                              /* 48 */
    LevelObject **links;                        /* 4C */
    Actor **targets;                            /* 50 */
    u8 found;                                   /* 54 */
    u8 touched;                                 /* 55: in this frame, by a racer of this console */
    u8 wasTouched;                              /* 56 */
    u8 pad57;
    u16 others;                                 /* 58: a bit for each player on it, as the consoles tell */
    u8 pad5A[2];
    CollisionShape shape;                       /* 5C */
};

#define PACKET_TOUCH_PLATE 0x14

extern "C" {
extern u8 vtTouchPlate[];                        /* of the plate */
extern void *gNet;                        /* the network */
extern struct Level *gSetups;
extern void *gColliders;                        /* all collision shapes */

struct LevelObjects;
void netMessagesPost(void *net, void *packet, s32 size, s32 to);
struct LevelObjects *spawnerGetFirst(struct Level *self);
Actor *objectListGetFirst(void *actors);
void objectReceive(Actor *self, u8 *packet);
void colliderPlace(CollisionShape *self, const Vec *pos);
void colliderSetKind(CollisionShape *self, s32 group);
void colliderListAdd(void *shapes, CollisionShape *shape);
u32 bitsRead(void *bits, s32 at, s32 count, s32 isSigned);
void bitsWrite(void *bits, s32 at, s32 value, s32 count);
s32 pathNodeCountNext(LevelObject *object, struct LevelObjects *objects);
LevelObject *pathNodeGetNext(LevelObject *object, s32 i, struct LevelObjects *objects);
s32 playersAreMany(void);
s32 playersGetLocalSlot(void);

/* @implements main:0205232C ds touchPlateStart */
void touchPlateStart(TouchPlate *self)
{
    struct LevelObjects *objects = spawnerGetFirst(gSetups);
    self->linkCount = pathNodeCountNext(self->object, objects);
    self->targets = NULL;
    if (self->linkCount > 0) {
        self->links = (LevelObject **) heapAlloc(self->linkCount * 4, 0x1C);
        self->targets = (Actor **) heapAlloc(self->linkCount * 4, 0x1C);
        for (s32 i = 0; i < self->linkCount; i++)
            self->links[i] = pathNodeGetNext(self->object, i, objects);
    }
    fx32 radius = self->object->size;
    self->shape.owner = self;
    self->shape.id = self->id;
    self->shape.kind = 12;
    colliderSetKind(&self->shape, 4);
    colliderSetKind(&self->shape, 6);
    self->shape.radius = radius;
    self->shape.radiusSquared = FX_MUL(radius, radius);
    colliderPlace(&self->shape, &self->pos);
    self->shape.flags |= 2;
    colliderListAdd(gColliders, &self->shape);
    self->others = 0;
}

static inline void touchPlateSend(s32 id, u8 touched)
{
    struct { u8 type; u8 bits[2]; } packet;
    u16 player = playersGetLocalSlot();
    packet.type = PACKET_TOUCH_PLATE;
    packet.type |= 0x80;
    bitsWrite(packet.bits, 0, player, 3);
    bitsWrite(packet.bits, 3, id, 12);
    bitsWrite(packet.bits, 15, touched, 1);
    netMessagesPost(gNet, &packet, 3, 0xFFFF);
}

/* @implements main:02052414 ds touchPlateUpdate */
void touchPlateUpdate(TouchPlate *self)
{
    if (!self->found) {
        for (s32 i = 0; i < self->linkCount; i++) {
            Actor *actor;
            for (actor = objectListGetFirst(gObjects); actor != NULL; actor = actor->next) {
                if (actor->object == self->links[i])
                    break;
            }
            self->targets[i] = actor;
        }
        self->found = 1;
    }
    if (playersAreMany()) {
        if (self->touched != self->wasTouched)
            touchPlateSend(self->id, self->touched);
        self->wasTouched = self->touched;
    }
    if (self->touched || self->others) {
        for (s32 i = 0; i < self->linkCount; i++)
            self->targets[i]->trigger();
    }
    self->touched = 0;
}

/* @implements main:02052514 ds touchPlateTouch */
void touchPlateTouch(TouchPlate *self)
{
    self->touched = 1;
}

/* @implements main:0205251C ds touchPlateReceive */
void touchPlateReceive(TouchPlate *self, u8 *packet)
{
    if ((packet[0] & 0x3F) == PACKET_TOUCH_PLATE) {
        if (bitsRead(packet + 1, 15, 1, 0) ? 1 : 0) {
            s32 player = bitsRead(packet + 1, 0, 3, 0);
            self->others = self->others | (1 << player);
        } else {
            s32 player = bitsRead(packet + 1, 0, 3, 0);
            self->others = self->others & ~(1 << player);
        }
    } else {
        objectReceive(self, packet);
    }
}

/* @implements main:0205258C ds touchPlateDestroy */
TouchPlate *touchPlateDestroy(TouchPlate *self)
{
    *(void **) self = vtTouchPlate;
    if (self->links != NULL)
        heapFree(self->links);
    if (self->targets != NULL)
        heapFree(self->targets);
    objectDestroy2(self);
    return self;
}

/* @implements main:020525B8 ds touchPlateDelete */
TouchPlate *touchPlateDelete(TouchPlate *self)
{
    *(void **) self = vtTouchPlate;
    if (self->links != NULL)
        heapFree(self->links);
    if (self->targets != NULL)
        heapFree(self->targets);
    objectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:020525E8 ds cylinderTest
   does the middle of the other shape stand inside; the answer is 1 or -1 in the upper half */
s64 cylinderTest(CollisionShape *self, CollisionShape *other)
{
    fx32 dz = other->pos.z - self->pos.z;
    fx32 dx = other->pos.x - self->pos.x;
    if (FX_MUL(dx, dx) + FX_MUL(dz, dz) < self->radiusSquared)
        return (s64) 1 << 32;
    return -((s64) 1 << 32);
}

/* @implements main:02052644 ds touchCylinderGetSize */
void touchCylinderGetSize(CollisionShape *self, s16 *size)
{
    size[0] = self->radius >> 4;
    size[1] = 0x6400;
    size[2] = self->radius >> 4;
}

/* @implements main:02052658 ds cylinderMeet */
void cylinderMeet(CollisionShape *self, CollisionShape *other)
{
    other->meet(self);
}
}
