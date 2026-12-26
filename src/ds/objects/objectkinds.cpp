/* objectkinds.cpp: small things that go by the kind of an object: what any control of a racer does when its own kind says
   nothing, how the cylinders of props pass a hit on, the size of a record in the level's file, which class a part of a
   film is made of, and whether an object is there at all. */
#include "ds.h"
#include "nitro.h"
#include "racecontrol.h"

extern "C" {

typedef struct FrameModel FrameModel;
typedef struct ShapeOwner ShapeOwner;

typedef struct { const void *vt; u8 pad04[0x40]; ShapeOwner *owner; } HitShape;

struct ShapeOwner {
    virtual void start();
    virtual void update();
    virtual void destroy();
    virtual void free();
    virtual void onMeet(HitShape *mine, void *other);   /* +10 */
    virtual void onHit(void *contact);          /* +14 */
};

typedef struct { s32 pad0; void *ground; } Course;
typedef BOOL (*ObjectPlaceTest)(fx32 x, fx32 y, fx32 z);

/* the parts of a film that are not plain models */
#define PROP_NO_ACTOR 0xE28
#define PROP_RACER 0xE29
#define PART_FLICKER 0x10A1
#define PART_FILM 0x116B
#define PART_FLICKER_2 0xF54

extern s16 objectRecordSizes[];                        /* the size of the record of each kind */
extern ObjectPlaceTest objectPlaceTests[];
extern s32 gLevel;                          /* the scene */
extern Course *gGround;

void objectDestroy2(void *self);
void *frameModelPartInit2(void *self, FrameModel *owner, s32 index, s32 model);
void *framePropInit(void *self, FrameModel *owner, s32 kind, Mtx43 *matrix);
void heapNameNext(s32 tag);
void *objectNew(u32 size);
void objectFree(void *p);
void *textBoxInit(void *self);
void *noActorInit(void *self, FrameModel *owner, Mtx43 *matrix);
void *racerActorInit(void *self, FrameModel *owner, Mtx43 *matrix);
void *flickerActorInit(void *self, FrameModel *owner, s32 index, s32 model);
void *filmActorInit(void *self, FrameModel *owner, s32 index, s32 model);
void *flickerActorInit2(void *self, FrameModel *owner, s32 index, s32 model);

/* @implements main:0205D6C4 ds raceControlDelete */
RaceControl *raceControlDelete(RaceControl *self)
{
    objectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:0205D6D8 ds raceControlDestroy */
RaceControl *raceControlDestroy(RaceControl *self)
{
    objectDestroy2(self);
    return self;
}

/* @implements main:0205D6E4 ds raceControlSetSide */
void raceControlSetSide(RaceControl *self, s32 side)
{
    ((s32 *) self)[0x12] = side;
}

/* @implements main:0205D6E8 ds raceControlJam */
void raceControlJam(RaceControl *self)
{
}

/* @implements main:0205D6EC ds raceControlWantsGo */
BOOL raceControlWantsGo(RaceControl *self)
{
    return FALSE;
}

/* @implements main:0205D6F0 ds touchCylinderOnHit
   the owner is told */
void touchCylinderOnHit(HitShape *self, void *contact)
{
    self->owner->onHit(contact);
}

/* @implements main:0205D6FC ds touchCylinderOnMeet */
void touchCylinderOnMeet(HitShape *self, void *other)
{
    self->owner->onMeet(self, other);
}

/* @implements main:0205D710 ds bodyCylinderOnHit
   the same again, for the cylinders that racers run into */
void bodyCylinderOnHit(HitShape *self, void *contact)
{
    self->owner->onHit(contact);
}

/* @implements main:0205D71C ds bodyCylinderOnMeet */
void bodyCylinderOnMeet(HitShape *self, void *other)
{
    self->owner->onMeet(self, other);
}

/* @implements main:0205D730 ds textBoxNew */
void *textBoxNew(void)
{
    void *box = objectNew(0xCC);

    if (box != NULL)
        box = textBoxInit(box);
    return box;
}

/* @implements main:0205D744 ds objectRecordSize */
s32 objectRecordSize(s32 kind)
{
    return objectRecordSizes[kind];
}

/* @implements main:0205D750 ds framePropNew
   a thing that a joint of a film carries; two kinds stand for a racer or for nobody */
void *framePropNew(FrameModel *owner, s32 kind, Mtx43 *matrix)
{
    void *memory;

    heapNameNext(0x2F);
    switch (kind) {
    case PROP_RACER:
        if (gGround != NULL && gGround->ground != NULL) {
            memory = objectNew(8);
            if (memory != NULL)
                memory = racerActorInit(memory, owner, matrix);
            return memory;
        }
        memory = objectNew(0x88);
        if (memory != NULL)
            memory = framePropInit(memory, owner, kind, matrix);
        return memory;
    case PROP_NO_ACTOR:
        memory = objectNew(8);
        if (memory != NULL)
            memory = noActorInit(memory, owner, matrix);
        return memory;
    }
    memory = objectNew(0x88);
    if (memory != NULL)
        memory = framePropInit(memory, owner, kind, matrix);
    return memory;
}

/* @implements main:0205D7D4 ds framePartNew
   a part of a film by its model: some have a picture that changes */
void *framePartNew(FrameModel *owner, s32 index, s32 model)
{
    void *memory;

    heapNameNext(0x2F);
    if (model == PART_FLICKER && (gLevel == 0xB2 || gLevel == 0xB8)) {
        memory = objectNew(0x6C);
        if (memory != NULL)
            memory = flickerActorInit(memory, owner, index, model);
        return memory;
    }
    if (model == PART_FILM) {
        memory = objectNew(0x68);
        if (memory != NULL)
            memory = filmActorInit(memory, owner, index, model);
        return memory;
    }
    if (model == PART_FLICKER_2 && gLevel == 0xB1) {
        memory = objectNew(0x6C);
        if (memory != NULL)
            memory = flickerActorInit2(memory, owner, index, model);
        return memory;
    }
    memory = objectNew(0x68);
    if (memory != NULL)
        memory = frameModelPartInit2(memory, owner, index, model);
    return memory;
}

/* @implements main:0205D870 ds objectPlaceAny
   test 0 and 3: gives nothing back, so what remains is the x it was called with */
fx32 objectPlaceAny(fx32 x, fx32 y, fx32 z)
{
    return x;
}

/* @implements main:0205D874 ds objectPlaceAlways */
BOOL objectPlaceAlways(fx32 x, fx32 y, fx32 z)
{
    return TRUE;
}

/* @implements main:0205D878 ds objectPlaceNever */
BOOL objectPlaceNever(fx32 x, fx32 y, fx32 z)
{
    return FALSE;
}

/* @implements main:0205D87C ds objectPlaceTest
   asks the test of this number about a place */
BOOL objectPlaceTest(s32 test, fx32 x, fx32 y, fx32 z)
{
    return objectPlaceTests[test](x, y, z);
}

}
