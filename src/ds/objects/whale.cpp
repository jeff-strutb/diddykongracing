/* whale.cpp: two whales. One swims along a path. The other lies low until something touches its trigger; then it comes up
   so that the racers can drive over it, stays for three seconds after the last touch and goes down again. */
#include "actor.h"

#define WHALE_STAYS 180

/* what an animated model is moved by, and one with triangles to run into, as this file needs them */
typedef struct { u8 pad00[0xB8]; } WhaleAnim;
typedef struct { ActorModel model; u8 pad24[0x164]; } WhaleMesh;

struct SwimmingWhale : Solid {
    ActorModel model;                           /* 78 */
    WhaleAnim anim;                             /* 9C */
    Mtx43 matrix;                               /* 154 */
    PathMover path;                             /* 184 */
    fx32 distance;                              /* 1B8 */
};

struct RisingWhale : Solid {
    ActorModel model;                           /* 78 */
    WhaleAnim anim;                             /* 9C */
    Mtx43 matrix;                               /* 154 */
    fx32 low, high;                             /* 184, 188 */
    s32 stayed;                                 /* 18C: frames */
    WhaleMesh mesh;                             /* 190 */

    void whaleLie();
    void whaleRise();
    void whaleSink();
    void whaleStay();
};

extern "C" {

extern u8 vtSwimmingWhale[], vtSwimmingWhalePart[];
extern u8 vtWhale[], vtWhalePart[];
extern u8 gTajRace;                           /* time trial */

/* the states the rising whale is compared with or put into, one constant for each place that names one */
typedef void (RisingWhale::*WhaleState)();
extern const WhaleState whaleSunkRise, whaleIsSinking, whaleIsStaying, whaleLowRise, whaleIsLow, whaleDownLie, whaleLeftSink,
    whaleUpStay, whaleStartLie;
const WhaleState whaleUpStay = &RisingWhale::whaleStay;
const WhaleState whaleLeftSink = &RisingWhale::whaleSink;
const WhaleState whaleDownLie = &RisingWhale::whaleLie;
const WhaleState whaleIsLow = &RisingWhale::whaleLie;
const WhaleState whaleLowRise = &RisingWhale::whaleRise;
const WhaleState whaleIsStaying = &RisingWhale::whaleStay;
const WhaleState whaleIsSinking = &RisingWhale::whaleSink;
const WhaleState whaleSunkRise = &RisingWhale::whaleRise;
const WhaleState whaleStartLie = &RisingWhale::whaleLie;

void animPlayerInit(WhaleAnim *anim);
void animPlayerStartFile(WhaleAnim *anim, s32 file, s32 fade, s32 delay, s32 mode, fx32 speed);
void splineGetMatrix(PathMover *path, fx32 *distance, Vec *pos, Vec *scale, Mtx43 *matrix);
void mtx43GetRow(Mtx43 *matrix, Vec *rot, s32 order);
void hitMeshLoad(WhaleMesh *mesh, s32 file);
void hitMeshDestroy(WhaleMesh *mesh);
void hitMeshPlace(WhaleMesh *mesh, Vec *scale, Vec *rot, Vec *pos);

void swimmingWhaleFindPath(SwimmingWhale *self);
void swimmingWhaleMove(SwimmingWhale *self);

static inline WhaleState whaleState(RisingWhale *self) { return (WhaleState) self->state; }

/* @implements ov0:020E8490 ds swimmingWhaleStart
   the record: 14 its size, 18 the path */
void swimmingWhaleStart(SwimmingWhale *self)
{
    modelLoad(&self->model, 0x3AA);
    animPlayerInit(&self->anim);
    animPlayerStartFile(&self->anim, 0x928, 0, 0, 3, 0x4CD);
    fx32 size = self->setup[5];
    placedSetScale(self, size, size, size);
    swimmingWhaleFindPath(self);
    solidObjectSetBox(self, &self->pos, 0x4000, 0x3000, 0x4000);
    mapAdd(self, 0x9F1, 0x9F2, 0, 1);
}

/* @implements ov0:020E8508 ds swimmingWhaleUpdate */
void swimmingWhaleUpdate(SwimmingWhale *self)
{
    swimmingWhaleMove(self);
    solidObjectSetBox(self, &self->pos, 0x4000, 0x3000, 0x4000);
}

/* @implements ov0:020E852C ds swimmingWhaleDestroy */
SwimmingWhale *swimmingWhaleDestroy(SwimmingWhale *self)
{
    *(void **) self = vtSwimmingWhale;
    self->vtDrawn = vtSwimmingWhalePart;
    modelDestroy(&self->model);
    splineDestroy(&self->path);
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov0:020E855C ds swimmingWhaleDelete */
SwimmingWhale *swimmingWhaleDelete(SwimmingWhale *self)
{
    *(void **) self = vtSwimmingWhale;
    self->vtDrawn = vtSwimmingWhalePart;
    modelDestroy(&self->model);
    splineDestroy(&self->path);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov0:020E8594 ds swimmingWhaleFindPath */
void swimmingWhaleFindPath(SwimmingWhale *self)
{
    splineStartAtId(&self->path, self->setup[6], gSetups, 5);
}

/* @implements ov0:020E85B4 ds swimmingWhaleMove */
void swimmingWhaleMove(SwimmingWhale *self)
{
    splineGetMatrix(&self->path, &self->distance, &self->pos, &self->scale, &self->matrix);
    mtx43GetRow(&self->matrix, &self->rot, 2);
    self->distance += 0xCD;
}

/* @implements ov0:020E85F8 ds whaleStart
   the record: 14 its size, 18 its heading, 1C how far it comes up. In a time trial it is always up */
void whaleStart(RisingWhale *self)
{
    self->order = 3;
    modelLoad(&self->model, 0x3AA);
    hitMeshLoad(&self->mesh, 0x121D);
    animPlayerInit(&self->anim);
    animPlayerStartFile(&self->anim, 0x928, 0, 0, 3, 0);
    self->low = self->pos.y;
    self->high = self->pos.y + self->setup[7];
    self->rot.y = self->setup[6];
    fx32 size = self->setup[5];
    placedSetScale(self, size, size, size);
    mapAdd(self, 0x9F1, 0x9F2, 0, 0);
    if (gTajRace)
        self->pos.y = self->high;
    solidObjectSetBox(self, &self->pos, 0x4000, 0x3000, 0x4000);
    objectSetState(self, (ActorState) whaleStartLie);
    placedGetMtx(self, &self->matrix);
}

/* @implements ov0:020E86C4 ds whaleUpdate */
void whaleUpdate(RisingWhale *self)
{
    Vec one;
    vecFill(&one, 0x1000);
    hitMeshPlace(&self->mesh, &one, &self->rot, &self->pos);
    (self->*self->state)();
}

/* @implements ov0:020E8708 ds whaleLie */
void whaleLie(RisingWhale *self)
{
}

/* @implements ov0:020E870C ds whaleRise */
void whaleRise(RisingWhale *self)
{
    self->pos.y += 0x7B;
    if (self->pos.y > self->high) {
        self->pos.y = self->high;
        self->stayed = 0;
        objectSetState(self, (ActorState) whaleUpStay);
    }
    solidObjectSetBox(self, &self->pos, 0x4000, 0x3000, 0x4000);
    placedGetMtx(self, &self->matrix);
}

/* @implements ov0:020E875C ds whaleStay */
void whaleStay(RisingWhale *self)
{
    self->stayed++;
    if (self->stayed > WHALE_STAYS)
        objectSetState(self, (ActorState) whaleLeftSink);
}

/* @implements ov0:020E877C ds whaleSink */
void whaleSink(RisingWhale *self)
{
    self->pos.y -= 0x7B;
    if (self->pos.y < self->low) {
        self->pos.y = self->low;
        objectSetState(self, (ActorState) whaleDownLie);
    }
    solidObjectSetBox(self, &self->pos, 0x4000, 0x3000, 0x4000);
    placedGetMtx(self, &self->matrix);
}

/* @implements ov0:020E87C4 ds whaleTrigger */
void whaleTrigger(RisingWhale *self)
{
    if (gTajRace)
        return;
    if (whaleState(self) == whaleIsLow) {
        objectSetState(self, (ActorState) whaleLowRise);
    } else if (whaleState(self) == whaleIsStaying) {
        self->stayed = 0;
    } else if (whaleState(self) == whaleIsSinking) {
        self->stayed = 0;
        objectSetState(self, (ActorState) whaleSunkRise);
    }
}

/* @implements ov0:020E88C0 ds whaleDestroy */
RisingWhale *whaleDestroy(RisingWhale *self)
{
    *(void **) self = vtWhale;
    self->vtDrawn = vtWhalePart;
    hitMeshDestroy(&self->mesh);
    modelDestroy(&self->model);
    mapRemove(self);
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov0:020E88F8 ds whaleDelete */
RisingWhale *whaleDelete(RisingWhale *self)
{
    *(void **) self = vtWhale;
    self->vtDrawn = vtWhalePart;
    hitMeshDestroy(&self->mesh);
    modelDestroy(&self->model);
    mapRemove(self);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

}
