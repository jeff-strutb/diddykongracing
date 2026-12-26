/* framemodel.cpp: a scene played from a file, with a camera, moving models and things that stand in it. The file has the
   place, turn and size of every bone for every frame, in packed pieces of so many frames. Three pieces are kept in
   memory; a thread of its own loads the next one while the others are played.

   The first frame of a piece has whole numbers, each later one what to add to the frame before. */
#include "ds.h"
#include "nitro.h"
#include "random.h"
#include "scene.h"

extern "C" {

typedef struct { Vec pos, angle, scale; } BoneFrame;

typedef struct {
    s32 model;                      /* 00 */
    s16 result;                     /* 04: what frameModelGetPartBone returns; its only caller does not look at it */
    s16 bone;                       /* 06 */
} FramePartInfo;

typedef struct {
    s32 kind;                       /* 00: a model, or 0xE28 and 0xE29 for particles */
    Mtx43 matrix;                   /* 04 */
} FramePropInfo;

typedef struct {
    s16 partCount;                  /* 00 */
    s16 rate;                       /* 02: frames in a second */
    s16 frameCount;                 /* 04 */
    s16 boneCount;                  /* 06 */
    s16 propCount;                  /* 08 */
    s16 cameraBone;                 /* 0A */
    s16 pieceFrames;                /* 0C: frames in a piece */
    s16 f0E;                        /* 0E */
    s32 parts;                      /* 10: from the start of the file, as are all of these */
    s32 props;                      /* 14 */
    s32 pieces;                     /* 18 */
    s32 parents;                    /* 1C: a number for each bone, -1 none */
} FrameModelFile;

typedef struct {
    s32 index;                      /* 00: -1 empty */
    s32 *data;                      /* 04 */
} FramePiece;

typedef struct {
    u8 f00[0x10];
    s32 listSize;                   /* 10 */
    u8 f14[8];
    Mtx43 *bones;                   /* 1C */
    u8 f20[4];
} Model;

typedef struct { fx32 frame; u16 loops; u16 f06; u32 f08; } AnimTimer;

struct FrameModelPart;
struct FrameProp;

typedef struct {
    FrameModelFile *file;           /* 00 */
    BoneFrame *frames;              /* 04: this frame of all bones, then the next */
    Mtx43 *bones;                   /* 08 */
    FrameModelPart **parts;         /* 0C */
    FrameProp **props;              /* 10 */
    Vec eye;                        /* 14 */
    Mtx43 base;                     /* 20: where the scene is put */
    u8 hasBase : 1;                 /* 50 */
    u8 loops : 1;
    fx32 frame;                     /* 54 */
    fx32 step;                      /* 58 */
    FramePiece pieces[3];           /* 5C */
    s32 pieceCount;                 /* 74: in the file */
    s32 pieceSize;                  /* 78 */
    s32 *scratch;                   /* 7C */
    s32 slot;                       /* 80: of the piece that plays */
    s32 loadedSlot;                 /* 84: the thread has done its work for this one */
    s32 piece;                      /* 88: that plays */
    s32 nextPiece;                  /* 8C: to load */
    Scene *scene;                   /* 90 */
} FrameModel;

/* One of the moving models. It blinks. */
struct FrameModelPart : SceneItem {
    virtual void update();          /* +08 */
    Model model;                    /* 28 */
    s32 index;                      /* 4C */
    FrameModel *owner;              /* 50 */
    s32 wait;                       /* 54: frames to the next blink, below 0 */
    AnimTimer timer;                /* 58 */
};

struct FramePropBase {
    virtual FrameProp *destroy();   /* +00 */
    virtual FrameProp *remove();    /* +04 */
    virtual void update();          /* +08 */
};

/* A thing that does not move, but for its picture. */
struct FrameProp : FramePropBase, SceneItem {
    Model model;                    /* 2C */
    FrameModel *owner;              /* 50 */
    Mtx43 matrix;                   /* 54 */
    s32 shift;                      /* 84 */
};

extern u8 vtAreaPart[];
extern u8 vtFrameModelPart[];
extern u8 vtFrameProp[];
extern u8 vtFramePropPart[];
extern u8 vtFramePropPart2[];
extern Random gRandom;

void vecLerp(const Vec *a, const Vec *b, Vec *out, fx32 t);
fx32 angleLerp(fx32 a, fx32 b, fx32 t);
void mtx43FromAnglesAt(Mtx43 *m, const Vec *angle, Vec *pos, s32 order);
void mtx43FromParts(Mtx43 *m, const Vec *scale, const Vec *angle, const Vec *pos, s32 order);
s32 divideS32(s32 a, s32 b);
s32 remainderFast(s32 a, s32 b);
void drawListBegin(GXDLInfo *info);
void drawListEnd(GXDLInfo *info);
void keptListBegin(s32 size, s16 *list, GXDLInfo *info);
void keptListDraw(s32 list);
void keptListEnd(s32 list, GXDLInfo *info);
void animStateInit(AnimTimer *timer, void *anim);
fx32 animStateGetPos(AnimTimer *timer);
void animStateUpdate(AnimTimer *timer, s32 mode, fx32 step);
s32 fxWrap(s32 x, s32 min, s32 max);
void modelLoad(Model *self, s32 file);
s32 modelFlipCount(Model *self);
void *modelFlipFrames(Model *self, s32 index);
void modelSetFlip(Model *self, s32 index, s32 frame);
void modelDestroy(Model *self);
void modelFinish(Model *self, GXDLInfo *info);
void modelBegin(Model *self, Mtx43 *view, Mtx43 *matrix, GXDLInfo *info);
void modelSlideTexture(Model *self, GXDLInfo *info, s32 s, s32 t);
BOOL objSharedScreens(void);
void *heapAlloc(u32 size, s32 tag);
void heapFree(void *memory);
void heapNameNext(s32 tag);
void *arrayNew(u32 size);
void objectFree(void *memory);
FrameProp *framePropNew(FrameModel *owner, s32 kind, Mtx43 *matrix);
FrameModelPart *framePartNew(FrameModel *owner, s32 index, s32 model);

void frameModelAddFrame(FrameModel *self, const s32 *from, s32 *to, FramePiece *piece, s32 frame);
void frameModelLoadPiece(FrameModel *self, s32 index, FramePiece *piece);
FrameModelPart *frameModelPartDestroy(FrameModelPart *self);
FramePartInfo *frameModelFileGetPart(FrameModelFile *file, s32 index);
FramePropInfo *frameModelFileGetProp(FrameModelFile *file, s32 index);
s16 *frameModelFileGetParents(FrameModelFile *file);
void *frameModelFileGetPiece(FrameModelFile *file, u32 index);

/* @implements main:02019C2C ds frameModelInit */
FrameModel *frameModelInit(FrameModel *self, FrameModelFile *file, Scene *scene, const Mtx43 *base)
{
    Mtx43 matrix;

    MTX_Identity43_(&self->base);
    if (base != NULL) {
        self->base = *base;
        self->hasBase = TRUE;
    }
    self->file = file;
    self->scene = scene;
    self->frames = (BoneFrame *) heapAlloc(file->boneCount * (2 * sizeof(BoneFrame)), 0x2F);
    self->bones = (Mtx43 *) heapAlloc(file->boneCount * sizeof(Mtx43), 0x2F);
    if (file->partCount > 0) {
        heapNameNext(0x2F);
        self->parts = (FrameModelPart **) arrayNew(file->partCount * sizeof(FrameModelPart *));
        for (s32 i = 0; i < file->partCount; i++) {
            self->parts[i] = framePartNew(self, i, frameModelFileGetPart(file, i)->model);
        }
    }
    if (file->propCount > 0) {
        heapNameNext(0x2F);
        self->props = (FrameProp **) arrayNew(file->propCount * sizeof(FrameProp *));
        for (s32 i = 0; i < file->propCount; i++) {
            FramePropInfo *info = frameModelFileGetProp(file, i);

            MTX_Concat43(&info->matrix, &self->base, &matrix);
            heapNameNext(0x2F);
            self->props[i] = framePropNew(self, info->kind, &matrix);
        }
    }
    self->pieceSize = file->boneCount * file->pieceFrames * sizeof(BoneFrame);
    self->pieceCount = divideS32(self->file->frameCount + (self->file->pieceFrames - 1), self->file->pieceFrames);
    for (s32 i = 0; i < 3; i++) {
        self->pieces[i].data = (s32 *) heapAlloc(self->pieceSize, 0x30);
    }
    self->scratch = (s32 *) heapAlloc(self->pieceSize + 8, 0x31);
    self->frame = 0;
    self->step = FX_Div(self->file->rate << 12, 60 * FX_ONE);
    self->loadedSlot = -1;
    self->piece = 0;
    self->slot = 0;
    self->nextPiece = 2;
    for (u32 i = 0; i < 3; i++) {
        self->pieces[i].index = -1;
    }
    frameModelLoadPiece(self, 0, &self->pieces[0]);
    if (self->file->frameCount > self->file->pieceFrames) {
        frameModelLoadPiece(self, 1, &self->pieces[1]);
    }
    return self;
}

/* @implements main:02019DF0 ds frameModelScaleSpeed */
void frameModelScaleSpeed(FrameModel *self, fx32 factor)
{
    self->step = FX_MulFunc(self->step, factor);
}

/* @implements main:02019E00 ds frameModelDestroy */
FrameModel *frameModelDestroy(FrameModel *self)
{
    heapFree(self->scratch);
    for (s32 i = 0; i < 3; i++) {
        heapFree(self->pieces[i].data);
    }
    for (s32 i = 0; i < self->file->partCount; i++) {
        FrameModelPart *part = self->parts[i];

        if (part != NULL) {
            frameModelPartDestroy(part);
            objectFree(part);
        }
    }
    objectFree(self->parts);
    for (s32 i = 0; i < self->file->propCount; i++) {
        FrameProp *prop = self->props[i];

        if (prop != NULL) {
            prop->remove();
        }
    }
    objectFree(self->props);
    heapFree(self->bones);
    heapFree(self->frames);
    return self;
}

/* @implements main:02019E90 ds framePropBaseDelete */
FramePropBase *framePropBaseDelete(FramePropBase *self)
{
    objectFree(self);
    return self;
}

/* @implements main:02019E9C ds frameModelGetCamera */
void frameModelGetCamera(FrameModel *self, Mtx43 *view, Vec *eye)
{
    *view = self->bones[self->file->cameraBone];
    eye->x = self->eye.x;
    eye->y = self->eye.y;
    eye->z = self->eye.z;
}

/* @implements main:02019ECC ds frameModelGetPartBone */
s32 frameModelGetPartBone(FrameModel *self, s32 index, Mtx43 **bone)
{
    FramePartInfo *part = frameModelFileGetPart(self->file, index);

    if (bone != NULL) {
        *bone = &self->bones[part->bone];
    }
    return part->result;
}

/* @implements main:02019EF0 ds frameModelGetFrame */
s32 frameModelGetFrame(FrameModel *self)
{
    return self->frame >> 12;
}

/* @implements main:02019EF8 ds frameModelGetTimeLeft
   in thirtieths of a second */
s32 frameModelGetTimeLeft(FrameModel *self)
{
    return divideS32((self->file->frameCount - (self->frame >> 12)) * 30, self->file->rate);
}

static inline s32 framePieceWrapSlot(s32 slot)
{
    while (slot > 2) {
        slot -= 3;
    }
    return slot;
}

static inline s32 fxCeil(fx32 x)
{
    return (x + 0xFFF) >> 12;
}

/* @implements main:02019F14 ds frameModelUpdate
   nothing moves while a piece it needs is not there yet */
void frameModelUpdate(FrameModel *self)
{
    Vec scale, angle, pos;
    Mtx43 matrix;
    s32 frame;
    s32 last;
    s32 next;
    fx32 at = self->frame;
    fx32 step = self->step;
    BoneFrame *a;
    BoneFrame *b;
    FramePiece *piece;
    FramePiece *nextPiece;
    fx32 t;
    s32 bone;
    s16 *parent;

    last = (at - step) >> 12;
    frame = at >> 12;
    next = frame + fxCeil(step);

    if (frame >= self->file->frameCount) {
        return;
    }
    if (last != frame) {
        s32 index;
        s32 nextIndex;
        s32 steps;

        if (self->loops) {
            next = fxWrap(next, 0, self->file->frameCount - 1);
        }
        index = divideS32(frame, self->file->pieceFrames);
        nextIndex = divideS32(next, self->file->pieceFrames);
        if (nextIndex >= self->pieceCount) {
            nextIndex = self->pieceCount - 1;
        }
        if (index != self->piece) {
            self->piece = index;
            self->slot = framePieceWrapSlot(self->slot + 1);
        }
        piece = NULL;
        nextPiece = NULL;
        for (u32 i = 0; i < 3; i++) {
            if (index == self->pieces[i].index) {
                piece = &self->pieces[i];
            }
            if (nextIndex == self->pieces[i].index) {
                nextPiece = &self->pieces[i];
            }
        }
        if (piece == NULL || nextPiece == NULL) {
            return;
        }
        steps = fxCeil(self->step);
        for (s32 i = 0; i < steps; i++) {
            frameModelAddFrame(self, (s32 *) self->frames, (s32 *) self->frames, piece, frame + i);
            frameModelAddFrame(self, (s32 *) self->frames, (s32 *) (self->frames + self->file->boneCount), nextPiece,
                next + i);
        }
    }

    t = self->frame & 0xFFF;
    if (self->loops && next < frame) {
        t = 0;
    }
    parent = frameModelFileGetParents(self->file);
    a = self->frames;
    b = a + self->file->boneCount;
    for (bone = 0; bone < self->file->boneCount; bone++) {
        vecLerp(&a->scale, &b->scale, &scale, t);
        vecLerp(&a->pos, &b->pos, &pos, t);
        angle.x = angleLerp(a->angle.x, b->angle.x, t);
        angle.y = angleLerp(a->angle.y, b->angle.y, t);
        angle.z = angleLerp(a->angle.z, b->angle.z, t);
        if (bone == self->file->cameraBone) {
            self->eye.x = pos.x;
            self->eye.y = pos.y;
            self->eye.z = pos.z;
            pos.x = -pos.x;
            pos.y = -pos.y;
            pos.z = -pos.z;
            angle.x = -angle.x;
            angle.y = -angle.y;
            angle.z = -angle.z;
            mtx43FromAnglesAt(&self->bones[bone], &angle, &pos, 1);
        } else {
            mtx43FromParts(&self->bones[bone], &scale, &angle, &pos, 0);
            if (*parent != -1) {
                MTX_Concat43(&self->bones[bone], &self->bones[*parent], &self->bones[bone]);
            }
        }
        parent++;
        a++;
        b++;
    }

    if (self->hasBase) {
        MTX_Inverse43(&self->bones[self->file->cameraBone], &matrix);
        MTX_Concat43(&matrix, &self->base, &matrix);
        MTX_Inverse43(&matrix, &self->bones[self->file->cameraBone]);
        for (s32 i = 0; i < self->file->boneCount; i++) {
            if (i != self->file->cameraBone) {
                MTX_Concat43(&self->bones[i], &self->base, &self->bones[i]);
            }
        }
        MTX_MultVec43(&self->eye, &self->base, &self->eye);
    }
    for (s32 i = 0; i < self->file->propCount; i++) {
        self->props[i]->update();
    }
    for (s32 i = 0; i < self->file->partCount; i++) {
        self->parts[i]->update();
    }
    self->frame += self->step;
    if (self->loops && self->frame >= self->file->frameCount << 12) {
        self->frame -= self->file->frameCount << 12;
    }
}

/* @implements main:0201A224 ds frameModelAddFrame */
void frameModelAddFrame(FrameModel *self, const s32 *from, s32 *to, FramePiece *piece, s32 frame)
{
    s32 inPiece = remainderFast(frame, self->file->pieceFrames);
    s32 bones = self->file->boneCount;
    const s32 *data = (const s32 *) &((const BoneFrame *) piece->data)[inPiece * bones];
    s32 count = bones * 9;

    if (inPiece == 0) {
        MI_CpuCopy8(data, to, count * 4);
        return;
    }
    while (count >= 2) {
        *to++ = *from++ + *data++;
        *to++ = *from++ + *data++;
        count -= 2;
    }
    if (count != 0) {
        *to = *from + *data;
    }
}

/* @implements main:0201A294 ds frameModelLoadAhead
   for each piece that was begun, the one after the next */
void frameModelLoadAhead(FrameModel *self)
{
    while (self->loadedSlot != self->slot) {
        s32 slot;

        self->loadedSlot = framePieceWrapSlot(self->loadedSlot + 1);
        slot = framePieceWrapSlot(self->loadedSlot + 2);
        if (self->nextPiece < self->pieceCount) {
            frameModelLoadPiece(self, self->nextPiece, &self->pieces[slot]);
            self->nextPiece++;
            if (self->loops && self->nextPiece >= self->pieceCount) {
                self->nextPiece -= self->pieceCount;
            }
        }
        if (self->nextPiece > self->pieceCount + 1) {
            self->nextPiece -= self->pieceCount + 1;
        }
    }
}

/* @implements main:0201A344 ds frameModelLoadThread */
void frameModelLoadThread(void *self)
{
    for (;;) {
        frameModelLoadAhead((FrameModel *) self);
    }
}

/* @implements main:0201A350 ds frameModelLoadPiece
   unpacks it twice, then puts the numbers in order: in the file all frames of one number of one bone follow each
   other, and every other word has its bytes turned round. A last piece that is full is left as it was in the file, a
   mistake of the game */
void frameModelLoadPiece(FrameModel *self, s32 index, FramePiece *piece)
{
    s32 bones;
    s32 frames;
    s32 count;
    s32 n;
    s32 *data;
    s32 *scratch;

    SVC_UncompressLZ8(frameModelFileGetPiece(self->file, index), self->scratch);
    SVC_UncompressRL8(self->scratch, piece->data);
    bones = self->file->boneCount;
    frames = self->file->pieceFrames;
    if (index == self->pieceCount - 1) {
        frames = remainderFast(self->file->frameCount, frames);
    }

    scratch = self->scratch;
    data = piece->data;
    count = bones * frames * 9;
    for (s32 i = 0; i < count; i++) {
        if (!(i & 1)) {
            u32 x = *data;

            *data = (x & 0xFF000000) >> 24 | ((x & 0xFF0000) >> 8 | (x << 24 | (x & 0xFF00) << 8));
        }
        data++;
    }

    data = piece->data;
    n = 0;
    for (s32 bone = 0; bone < bones; bone++) {
        for (s32 k = 0; k < 9; k++) {
            for (s32 frame = 0; frame < frames; frame++) {
                (scratch + bone * frames * 9)[frame * 9 + k] = data[n++];
            }
        }
    }

    data = piece->data;
    n = 0;
    for (s32 bone = 0; bone < bones; bone++) {
        for (s32 frame = 0; frame < frames; frame++) {
            s32 to = (bone + frame * bones) * 9;

            for (s32 k = 0; k < 9; k++) {
                data[to++] = scratch[n++];
            }
        }
    }
    piece->index = index;
}

/* @implements main:0201A4A4 ds frameModelPartInit */
FrameModelPart *frameModelPartInit(FrameModelPart *self, FrameModel *owner, s32 index, s32 model)
{
    self->next = NULL;
    self->prev = NULL;
    *(void **) self = vtFrameModelPart;
    self->owner = owner;
    self->index = index;
    modelLoad(&self->model, model);
    if (!objSharedScreens()) {
        self->flags = 4;
    }
    sceneAdd(self->owner->scene, self, 0);
    if (modelFlipCount(&self->model) > 0) {
        animStateInit(&self->timer, modelFlipFrames(&self->model, 0));
    }
    return self;
}

/* @implements main:0201A508 ds frameModelPartInit2 */
FrameModelPart *frameModelPartInit2(FrameModelPart *self, FrameModel *owner, s32 index, s32 model)
{
    self->next = NULL;
    self->prev = NULL;
    *(void **) self = vtFrameModelPart;
    self->owner = owner;
    self->index = index;
    modelLoad(&self->model, model);
    if (!objSharedScreens()) {
        self->flags = 4;
    }
    sceneAdd(self->owner->scene, self, 0);
    if (modelFlipCount(&self->model) > 0) {
        animStateInit(&self->timer, modelFlipFrames(&self->model, 0));
    }
    return self;
}

/* @implements main:0201A56C ds frameModelPartDestroy */
FrameModelPart *frameModelPartDestroy(FrameModelPart *self)
{
    *(void **) self = vtFrameModelPart;
    sceneRemove(self->owner->scene, self);
    modelDestroy(&self->model);
    return self;
}

static inline s32 animTimerGetLoops(const AnimTimer *self)
{
    return self->loops;
}

/* @implements main:0201A590 ds frameModelPartUpdate
   two blinks, then a wait of up to 110 frames */
void frameModelPartUpdate(FrameModelPart *self)
{
    if (modelFlipCount(&self->model) > 0) {
        if (self->wait < 0) {
            self->wait++;
            return;
        }
        animStateUpdate(&self->timer, 4, 0x59A);
        modelSetFlip(&self->model, 0, animStateGetPos(&self->timer) >> 12);
        if (animTimerGetLoops(&self->timer) >= 2) {
            self->timer.loops = 0;
            self->wait = -(s32) randomBelow(&gRandom, 110);
        }
    }
}

/* @implements main:0201A614 ds frameModelPartDraw */
void frameModelPartDraw(FrameModelPart *self, SceneView *view)
{
    Mtx43 matrix;
    GXDLInfo info;
    Mtx43 *bone;

    frameModelGetPartBone(self->owner, self->index, &bone);
    self->model.bones = bone;
    MTX_Identity43_(&matrix);
    drawListBegin(&info);
    modelBegin(&self->model, &view->matrix, &matrix, &info);
    drawListEnd(&info);
    if (self->polygon == -1) {
        keptListBegin(self->model.listSize, &self->polygon, &info);
        modelFinish(&self->model, &info);
        keptListEnd(self->polygon, &info);
    }
    keptListDraw(self->polygon);
    self->model.bones = NULL;
}

/* @implements main:0201A688 ds frameModelPartGetRooms */
s32 frameModelPartGetRooms(FrameModelPart *self, void *rooms, const s16 **list)
{
    return 0;
}

/* @implements main:0201A68C ds framePropInit */
FrameProp *framePropInit(FrameProp *self, FrameModel *owner, s32 model, const Mtx43 *matrix)
{
    ((void **) self)[0] = vtFrameProp;
    self->next = NULL;
    self->prev = NULL;
    ((void **) self)[1] = vtAreaPart;
    ((void **) self)[0] = vtFramePropPart;
    ((void **) self)[1] = vtFramePropPart2;
    self->owner = owner;
    self->matrix = *matrix;
    modelLoad(&self->model, model);
    if (!objSharedScreens()) {
        self->flags = 4;
    }
    sceneAdd(self->owner->scene, self, 0);
    return self;
}

/* @implements main:0201A6F8 ds framePropDestroy */
FrameProp *framePropDestroy(FrameProp *self)
{
    ((void **) self)[0] = vtFramePropPart;
    ((void **) self)[1] = vtFramePropPart2;
    sceneRemove(self->owner->scene, self);
    modelDestroy(&self->model);
    return self;
}

/* @implements main:0201A72C ds framePropDelete */
FrameProp *framePropDelete(FrameProp *self)
{
    ((void **) self)[0] = vtFramePropPart;
    ((void **) self)[1] = vtFramePropPart2;
    sceneRemove(self->owner->scene, self);
    modelDestroy(&self->model);
    objectFree(self);
    return self;
}

/* @implements main:0201A764 ds framePropUpdate */
void framePropUpdate(FrameProp *self)
{
}

/* @implements main:0201A768 ds framePropDraw
   its picture moves along by 3.5 dots a frame */
void framePropDraw(FrameProp *self, SceneView *view)
{
    GXDLInfo info;

    drawListBegin(&info);
    modelSlideTexture(&self->model, &info, 0, self->shift);
    modelBegin(&self->model, &view->matrix, &self->matrix, &info);
    self->shift = (self->shift - 0x3800) & 0x1FFFF;
    drawListEnd(&info);
    if (self->polygon == -1) {
        keptListBegin(self->model.listSize, &self->polygon, &info);
        modelFinish(&self->model, &info);
        keptListEnd(self->polygon, &info);
    }
    keptListDraw(self->polygon);
}

/* @implements main:0201A7F0 ds framePropGetRooms */
s32 framePropGetRooms(FrameProp *self, void *rooms, const s16 **list)
{
    return 0;
}

/* @implements main:0201A7F4 ds framePropBaseDestroy */
FramePropBase *framePropBaseDestroy(FramePropBase *self)
{
    return self;
}

/* @implements main:0201A7F8 ds framePropGetRoomsAsItem
   the same for a pointer to its second table */
asm void framePropGetRoomsAsItem(void)
{
    push {r2}
    ldr r2, =0xFFFFFFFC
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =framePropGetRooms
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:0201A814 ds framePropDrawAsItem */
asm void framePropDrawAsItem(void)
{
    push {r2}
    ldr r2, =0xFFFFFFFC
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =framePropDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:0201A830 ds frameModelFileGetPart */
FramePartInfo *frameModelFileGetPart(FrameModelFile *file, s32 index)
{
    return &((FramePartInfo *) ((u8 *) file + file->parts))[index];
}

/* @implements main:0201A83C ds frameModelFileGetProp */
FramePropInfo *frameModelFileGetProp(FrameModelFile *file, s32 index)
{
    return &((FramePropInfo *) ((u8 *) file + file->props))[index];
}

/* @implements main:0201A848 ds frameModelFileGetParents */
s16 *frameModelFileGetParents(FrameModelFile *file)
{
    return (s16 *) ((u8 *) file + file->parents);
}

/* @implements main:0201A850 ds frameModelFileGetPiece */
void *frameModelFileGetPiece(FrameModelFile *file, u32 index)
{
    u8 *at = (u8 *) file + file->pieces;

    for (u32 i = 0; i < index; i++) {
        at += ((*(u32 *) at >> 2) + 1) * 4;
    }
    return at + 4;
}

}
