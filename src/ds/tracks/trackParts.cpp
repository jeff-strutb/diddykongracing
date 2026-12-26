/* trackParts.cpp: a course as it is drawn: an object for every block of the file, one with moving water where the block has any, and
   the sky. Water lies in patches on a grid of 1.2 units; how high it is somewhere comes from the four points round it. */
#include "ds.h"
#include "nitro.h"
#include "trackfile.h"

extern "C" {

#define GRID 0x1333                             /* 1.2 */
#define NO_LIMIT 0x7FFFFFFF
#define BATCH_WATER 0x80                        /* in the flags of a block and of a batch */

/* where one looks from */
typedef struct { Vec eye; Mtx43 matrix; } TrackView;

struct TrackPart {
    virtual void draw(TrackView *view);         /* +00 */
    virtual BOOL getPart(s16 **out);            /* +04 */
    virtual TrackPart *destroy();               /* +08 */
    virtual TrackPart *del();                   /* +0C */
    virtual BOOL getHeight(fx32 x, fx32 z, fx32 *out);  /* +10: of the water; only WaterPart has it */
    TrackPart *prev, *next;                     /* 04: in the list of the scene */
    Vec min, size;                              /* 0C */
    s16 polygon;                                /* 24: its place in the display list cache, -1 none */
    u8 flags;                                   /* 26 */
    s16 number;                                 /* 28: of the block */
    TrackDraw *track;                           /* 2C */
};                                              /* 30 */

typedef struct { u8 pad00[0x30]; fx32 height; } WaterShape;     /* how strong the waves are */

/* a flat piece of water, a rectangle */
typedef struct {
    s16 width, depth;                           /* 00: points of the grid of the waves */
    void *waves;                                /* 04 */
    WaterShape *shape;                          /* 08 */
    s16 batch;                                  /* 0C: of the block */
    Vec min, max;                               /* 10: 64 to a unit; only x and z of max */
} WaterPatch;                                   /* 28 */

struct WaterPart : TrackPart {
    WaterPatch *patches;                        /* 30 */
    s32 count;                                  /* 34 */
};                                              /* 38 */

typedef struct { u8 pad00[0x10]; s32 listSize; u8 pad14[0x10]; } SkyModel;      /* 24 */
struct Sky {
    void *vt;
    TrackPart *prev, *next;                     /* 04 */
    Vec min, size;
    s16 polygon;                                /* 24 */
    u8 flags;                                   /* 26 */
    SkyModel model;                             /* 28 */
};                                              /* 4C */

typedef struct {
    TrackDraw draw;                             /* 00 */
    s16 count;                                  /* 08 */
    _Bool hasWater;                             /* 0A */
    TrackPart **parts;                          /* 0C: one for each block */
    Sky *sky;                                   /* 10 */
    void *drawList;                             /* 14 */
} TrackParts;

typedef struct { u32 table[8]; s16 offset; u16 colour; } Fog;

extern u8 vtSky[];                        /* Sky */
extern u8 vtTrackPart[];                        /* TrackPart */
extern u8 vtWaterPart[];                        /* WaterPart */

fx32 fxLerp(fx32 a, fx32 b, fx32 t);
fx32 fxApproach(fx32 a, fx32 b, fx32 part);
s32 remainderS32(s32 a, s32 b);
s32 divideS32(s32 a, s32 b);
void areaTreeFindCorners(TrackParts *self, TrackBox *box, s16 *out);
void patchDraw(WaterPatch *self, TrackView *view, TrackDraw *track, s32 number, GXDLInfo *l);
void waterModelDraw(WaterPart *self);
void vecMinMax(Vec *a, Vec *b, Vec *min, Vec *max);
void drawListBegin(GXDLInfo *l);
void drawListEnd(GXDLInfo *l);
void keptListBegin(s32 size, s16 *polygon, GXDLInfo *l);
void keptListDraw(s32 polygon);
void keptListEnd(s32 polygon, GXDLInfo *l);
void trackDrawInit(TrackParts *self, TrackFile *file);
void trackDrawDestroy(TrackParts *self);
s32 trackDrawCountBlocks(TrackParts *self);
void trackDrawGetBox(TrackDraw *self, s32 number, Vec *box);
TrackBlock *trackFileGetBlock(TrackFile *file, s32 number);
TrackTriangle *trackBlockGetTriangle(TrackBlock *block, s32 number);
BOOL boxIsOver(TrackBox *box, Vec *at);
void mtx43Move(Mtx43 *from, Mtx43 *to, fx32 x, fx32 y, fx32 z);
void modelLoad(SkyModel *self, s32 model);
void modelDestroy(SkyModel *self);
void modelFinish(SkyModel *self, GXDLInfo *l);
void modelBegin(SkyModel *self, Mtx43 *view, Mtx43 *place, GXDLInfo *l);
void sceneSetRooms(void *list, TrackParts *parts);
void sceneAdd(void *list, void *thing, s32 kind);
void sceneRemove(void *list, void *thing);
void *waterPlacesFind(s32 water, TrackBlock *block, WaterShape **shape);
s32 wavesGetHeight(void *waves, s32 x, s32 z);
void heapNameNext(s32 tag);
void *objectNew(u32 size);
void *arrayNew(u32 size);
void objectFree(void *p);
void arrayFree(void *p);

void trackPartsLoad(TrackParts *self, void *drawList, TrackFile *file, s32 sky, s32 water);
void trackPartsSet(TrackParts *self, s32 number, TrackPart *part);
void trackPartsMake(TrackParts *self, s32 water);
WaterPart *waterPartInit(WaterPart *self, TrackDraw *track, s32 number, s32 water);

static inline void vecSet(Vec *v, fx32 x, fx32 y, fx32 z) { v->x = x; v->y = y; v->z = z; }
static inline fx32 waterMul(fx32 a, fx32 b) { return FX_MUL(a, b); }

/* @implements main:02006E08 ds trackPartInit */
TrackPart *trackPartInit(TrackPart *self, TrackDraw *track, s32 number) {
    self->next = NULL;
    self->prev = NULL;
    *(void **) self = vtTrackPart;
    self->track = track;
    self->number = number;
    trackDrawGetBox(self->track, self->number, &self->min);
    return self;
}

/* @implements main:02006E30 ds trackPartInit2 */
TrackPart *trackPartInit2(TrackPart *self, TrackDraw *track, s32 number) {
    self->next = NULL;
    self->prev = NULL;
    *(void **) self = vtTrackPart;
    self->track = track;
    self->number = number;
    trackDrawGetBox(self->track, self->number, &self->min);
    return self;
}

/* @implements main:02006E58 ds trackPartDestroy */
void trackPartDestroy(TrackPart *self) {
}

/* @implements main:02006E5C ds trackPartDelete */
TrackPart *trackPartDelete(TrackPart *self) {
    objectFree(self);
    return self;
}

/* @implements main:02006E68 ds trackPartDestroy2 */
void trackPartDestroy2(TrackPart *self) {
}

/* @implements main:02006E6C ds skyInit */
Sky *skyInit(Sky *self, s32 model) {
    self->next = NULL;
    self->prev = NULL;
    self->vt = vtSky;
    self->flags |= 4;
    modelLoad(&self->model, model);
    return self;
}

/* @implements main:02006E9C ds skyDestroy */
Sky *skyDestroy(Sky *self) {
    self->vt = vtSky;
    modelDestroy(&self->model);
    return self;
}

/* @implements main:02006EB4 ds skyDraw
   it goes along with the eye, but not up and down */
void skyDraw(Sky *self, TrackView *view) {
    GXDLInfo l;
    Mtx43 place;
    MTX_Scale43_(&place, 0x190000, 0x190000, 0x190000);
    mtx43Move(&place, &place, view->eye.x, 0, view->eye.z);
    drawListBegin(&l);
    modelBegin(&self->model, &view->matrix, &place, &l);
    drawListEnd(&l);
    if (self->polygon == -1) {
        keptListBegin(self->model.listSize, &self->polygon, &l);
        modelFinish(&self->model, &l);
        keptListEnd(self->polygon, &l);
    }
    keptListDraw(self->polygon);
}

/* @implements main:02006F2C ds skyGetPart */
BOOL skyGetPart(Sky *self) {
    return FALSE;
}

/* @implements main:02006F30 ds trackPartsInit */
TrackParts *trackPartsInit(TrackParts *self, void *drawList, TrackFile *file, s32 sky, s32 water) {
    trackPartsLoad(self, drawList, file, sky, water);
    return self;
}

/* @implements main:02006F40 ds trackPartsLoad
   `sky` and `water` are numbers of files, 0 for none */
void trackPartsLoad(TrackParts *self, void *drawList, TrackFile *file, s32 sky, s32 water) {
    self->drawList = drawList;
    trackDrawInit(self, file);
    self->count = trackDrawCountBlocks(self);
    self->parts = (TrackPart **) arrayNew(self->count * sizeof(TrackPart *));
    trackPartsMake(self, water);
    if (sky > 0) {
        Sky *made = (Sky *) objectNew(sizeof(Sky));
        if (made)
            made = skyInit(made, sky);
        self->sky = made;
        sceneAdd(self->drawList, self->sky, 1);
    }
    sceneSetRooms(drawList, self);
}

/* @implements main:02006F98 ds trackPartsDestroy */
TrackParts *trackPartsDestroy(TrackParts *self) {
    for (s32 i = 0; i < self->count; i++)
        trackPartsSet(self, i, NULL);
    objectFree(self->parts);
    self->parts = NULL;
    if (self->sky) {
        sceneRemove(self->drawList, self->sky);
        Sky *sky = self->sky;
        if (sky) {
            skyDestroy(sky);
            objectFree(sky);
        }
        self->sky = NULL;
    }
    trackDrawDestroy(self);
    return self;
}

/* @implements main:02006FF4 ds trackPartsSet
   the object for a block, in place of the one there is */
void trackPartsSet(TrackParts *self, s32 number, TrackPart *part) {
    if (self->parts[number]) {
        sceneRemove(self->drawList, self->parts[number]);
        if (self->parts[number])
            self->parts[number]->del();
        self->parts[number] = NULL;
    }
    self->parts[number] = part;
    if (self->parts[number])
        sceneAdd(self->drawList, self->parts[number], 2);
}

/* @implements main:02007034 ds trackPartsMake
   the list of those with water is thrown away again */
void trackPartsMake(TrackParts *self, s32 water) {
    WaterPart **withWater = (WaterPart **) arrayNew(self->count * sizeof(WaterPart *));
    s32 found = 0;
    self->hasWater = FALSE;
    if (water) {
        for (s32 i = 0; i < self->count; i++) {
            if (trackFileGetBlock(self->draw.file, i)->flags & BATCH_WATER) {
                WaterPart *part = (WaterPart *) objectNew(sizeof(WaterPart));
                if (part)
                    part = waterPartInit(part, &self->draw, i, water);
                trackPartsSet(self, i, part);
                withWater[found++] = part;
                self->hasWater = TRUE;
            } else {
                TrackPart *part = (TrackPart *) objectNew(sizeof(TrackPart));
                if (part)
                    part = trackPartInit2(part, &self->draw, i);
                trackPartsSet(self, i, part);
            }
        }
    } else {
        for (s32 i = 0; i < self->count; i++) {
            TrackPart *part = (TrackPart *) objectNew(sizeof(TrackPart));
            if (part)
                part = trackPartInit2(part, &self->draw, i);
            trackPartsSet(self, i, part);
        }
    }
    arrayFree(withWater);
}

/* @implements main:020070FC ds trackPartsSetFog */
void trackPartsSetFog(TrackParts *self, Fog *fog) {
    G3X_SetFogTable(fog->table);
    reg_G3X_FOG_COLOR = fog->colour | 0x1F0000;
    G3X_SetFog(TRUE, 0, 7, fog->offset);
}

/* @implements main:02007128 ds trackPartsGetSpeed
   one step nearer to the speed the ground allows: each of three kinds of ground makes it lower by the same part */
fx32 trackPartsGetSpeed(TrackParts *self, u32 flags, fx32 now, fx32 part, fx32 step) {
    fx32 speed = FX_ONE;
    if (flags & 0x10)
        speed = FX_MulFunc(speed, part);
    if (flags & 0x20)
        speed = FX_MulFunc(speed, part);
    if (flags & 0x40)
        speed = FX_MulFunc(speed, part);
    return fxApproach(now, speed, step);
}

/* @implements main:02007170 ds trackPartsGetWater
   the height of the water at a place, `none` where there is none or where it lies above the limit */
fx32 trackPartsGetWater(TrackParts *self, fx32 x, fx32 z, fx32 none, fx32 limit) {
    TrackBox box;
    fx32 height[4];
    s16 number[4];
    if (!self->hasWater)
        return none;
    box.min.z = z;
    box.size.x = GRID;
    box.size.z = GRID;
    box.min.x = x;
    areaTreeFindCorners(self, &box, number);
    height[0] = height[1] = height[2] = height[3] = none;
    if (number[0] != -1)
        self->parts[number[0]]->getHeight(x, z, &height[0]);
    if (number[1] != -1)
        self->parts[number[1]]->getHeight(x, z + GRID, &height[1]);
    if (number[2] != -1)
        self->parts[number[2]]->getHeight(x + GRID, z, &height[2]);
    if (number[3] != -1)
        self->parts[number[3]]->getHeight(x + GRID, z + GRID, &height[3]);
    if (limit != NO_LIMIT) {
        for (s32 i = 0; i < 4; i++) {
            if (height[i] > limit)
                height[i] = none;
        }
    }
    if (height[0] == height[1] && height[0] == height[2] && height[0] == height[3])
        return height[0];
    x = FX_MulFunc(0xD55, remainderS32(x, GRID));
    z = FX_MulFunc(0xD55, remainderS32(z, GRID));
    if (x < 0)
        x += FX_ONE;
    if (z < 0)
        z += FX_ONE;
    if (height[0] == none)
        height[0] = height[2];
    if (height[2] == none)
        height[2] = height[0];
    fx32 back = fxLerp(height[0], height[2], x);
    if (height[1] == none)
        height[1] = height[3];
    if (height[3] == none)
        height[3] = height[1];
    fx32 front = fxLerp(height[1], height[3], x);
    if (back == none)
        back = front;
    if (front == none)
        front = back;
    return fxLerp(back, front, z);
}

void waterPatchDestroy(WaterPatch *self);
void waterPatchLoad(WaterPatch *self, TrackDraw *track, s32 batch, s32 number, s32 water);

/* @implements main:0200730C ds waterPartInit
   a patch for every batch of water in the block; the box gets a margin of one point */
WaterPart *waterPartInit(WaterPart *self, TrackDraw *track, s32 number, s32 water) {
    trackPartInit(self, track, number);
    *(void **) self = vtWaterPart;
    TrackBlock *block = trackFileGetBlock(self->track->file, self->number);
    self->count = 0;
    for (s32 i = 0; i < block->batches; i++) {
        if (block->batch[i].flags & BATCH_WATER)
            self->count++;
    }
    heapNameNext(0x22);
    self->patches = (WaterPatch *) __cxa_vec_new(self->count, sizeof(WaterPatch), 8, NULL, (NitroDtor) waterPatchDestroy);
    self->count = 0;
    for (s32 i = 0; i < block->batches; i++) {
        if (block->batch[i].flags & BATCH_WATER) {
            waterPatchLoad(&self->patches[self->count], self->track, i, number, water);
            self->count++;
        }
    }
    self->min.x -= GRID;
    self->min.y -= GRID;
    self->min.z -= GRID;
    fx32 margin = FX_MulFunc(2 * FX_ONE, GRID);
    self->size.x += margin;
    self->size.y += margin;
    self->size.z += margin;
    return self;
}

/* @implements main:020073F4 ds waterPartDraw */
void waterPartDraw(WaterPart *self, TrackView *view) {
    GXDLInfo l;
    waterModelDraw(self);
    drawListBegin(&l);
    for (s32 i = 0; i < self->count; i++)
        patchDraw(&self->patches[i], view, self->track, self->number, &l);
    drawListEnd(&l);
}

/* @implements main:02007438 ds waterPartDestroy */
WaterPart *waterPartDestroy(WaterPart *self) {
    *(void **) self = vtWaterPart;
    __cxa_vec_delete(self->patches, sizeof(WaterPatch), 8, (NitroDtor) waterPatchDestroy);
    self->patches = NULL;
    trackPartDestroy2(self);
    return self;
}

/* @implements main:02007464 ds waterPartDelete */
WaterPart *waterPartDelete(WaterPart *self) {
    *(void **) self = vtWaterPart;
    __cxa_vec_delete(self->patches, sizeof(WaterPatch), 8, (NitroDtor) waterPatchDestroy);
    self->patches = NULL;
    trackPartDestroy2(self);
    objectFree(self);
    return self;
}

BOOL waterPatchGetHeight(WaterPatch *self, fx32 x, fx32 z, fx32 *out);

/* @implements main:02007494 ds waterPartGetHeight */
BOOL waterPartGetHeight(WaterPart *self, fx32 x, fx32 z, fx32 *out) {
    x = FX_MulFunc(x, 0x40);
    z = FX_MulFunc(z, 0x40);
    for (s32 i = 0; i < self->count; i++) {
        if (waterPatchGetHeight(&self->patches[i], x, z, out))
            return TRUE;
    }
    return FALSE;
}

void waterPatchScaleTop(WaterPatch *self);
void waterPatchFindTop(WaterPatch *self, TrackBlock *block);
void waterPatchFindBox(WaterPatch *self, TrackBlock *block);

/* @implements main:020074E8 ds waterPatchDestroy */
void waterPatchDestroy(WaterPatch *self) {
}

/* @implements main:020074EC ds waterPatchLoad */
void waterPatchLoad(WaterPatch *self, TrackDraw *track, s32 batch, s32 number, s32 water) {
    self->batch = batch;
    TrackBlock *block = trackFileGetBlock(track->file, number);
    waterPatchFindTop(self, block);
    self->waves = waterPlacesFind(water, block, &self->shape);
    if (self->waves) {
        waterPatchScaleTop(self);
        waterPatchFindBox(self, block);
    }
}

/* @implements main:02007528 ds waterPatchScaleTop */
void waterPatchScaleTop(WaterPatch *self) {
    self->min.y = FX_Div(self->min.y, self->shape->height);
}


/* @implements main:0200753C ds waterPatchFindTop
   from its first corner */
void waterPatchFindTop(WaterPatch *self, TrackBlock *block) {
    TrackTriangle *triangle = trackBlockGetTriangle(block, block->batch[self->batch].first);
    Vec16 *corner = (Vec16 *) ((u8 *) block + block->positions) + (triangle->corners & 0x3FF);
    self->min.y = corner->y;
    self->min.y += block->move.y;
    self->min.y = FX_MulFunc(self->min.y, 0x40000);
}


/* @implements main:02007580 ds waterPatchFindBox
   how far it goes, from the corners of all its triangles, and how many points of the waves that is */
void waterPatchFindBox(WaterPatch *self, TrackBlock *block) {
    Vec min;
    Vec max;
    Vec at;
    Vec unused;
    min.x = 0x7FFFFFFF;
    min.y = 0x7FFFFFFF;
    min.z = 0x7FFFFFFF;
    max.x = 0x80000000;
    max.y = 0x80000000;
    max.z = 0x80000000;
    TrackTriangle *triangle = trackBlockGetTriangle(block, block->batch[self->batch].first);
    Vec16 *positions = (Vec16 *) ((u8 *) block + block->positions);
    s32 count = block->batch[self->batch].count;
    for (s32 i = 0; i < count; i++) {
        for (s32 shift = 0; shift < 30; shift += 10) {
            Vec16 *corner = &positions[(triangle->corners >> shift) & 0x3FF];
            vecSet(&at, corner->x, corner->y, corner->z);
            vecMinMax(&min, &at, &min, &unused);
            vecMinMax(&max, &at, &unused, &max);
        }
        triangle++;
    }
    min.x += block->move.x;
    max.x += block->move.x;
    min.z += block->move.z;
    max.z += block->move.z;
    min.x = min.x - remainderS32(min.x, 0x4D);
    min.z = min.z - remainderS32(min.z, 0x4D);
    max.x = max.x - remainderS32(max.x, 0x4D);
    max.z = max.z - remainderS32(max.z, 0x4D);
    self->width = divideS32(max.x - min.x, 0x4D) + 1;
    self->depth = divideS32(max.z - min.z, 0x4D) + 1;
    self->min.x = min.x;
    self->min.z = min.z;
    self->max.x = max.x;
    self->max.z = max.z;
}


/* @implements main:020076C4 ds waterPatchGetHeight
   FALSE beside it */
BOOL waterPatchGetHeight(WaterPatch *self, fx32 x, fx32 z, fx32 *out) {
    Vec at;
    at.x = x;
    at.z = z;
    TrackBox box = *(TrackBox *) &self->min;
    if (boxIsOver(&box, &at)) {
        x = waterMul(x, 0x35555) >> 12;                       /* the number of a point, by its place */
        z = waterMul(z, 0x35555) >> 12;
        fx32 height = wavesGetHeight(self->waves, x + 0x10000, z + 0x10000);
        *out = waterMul(self->shape->height, height + self->min.y);
        return TRUE;
    }
    return FALSE;
}

}
