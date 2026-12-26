/* touchobject.cpp: things of a level the pen can touch: a circle on the lower screen follows the thing, a sprite can
   show where it is, and what is touched is told so. TouchModel is drawn as a model, TouchPicture as a flat picture. */
#include "ds.h"
#include "nitro.h"
#include "object.h"

extern "C" {

#define KIND_TOUCHED 2                          /* the events of touched things */
#define CENTRE_X 128
#define CENTRE_Y 96
#define MARKER_IMAGE 0x881
#define MARKER_PALETTE 0x882
#define MARKER_SPEED 0x100

typedef struct { u8 pad00[0x28]; Vec pos; } Cameras;
typedef struct { u8 pad00[0x14]; Mtx43 view; Mtx44 *projection; } Scene;

extern u8 modelObjectPartTable[], vtTouchObject[];          /* a model object */
extern u8 vtTouchObjectListener[];
extern u8 vtTouchObjectPart[], vtObjectPart[];
extern u8 vtTouchModel[], vtTouchModelPart[];         /* TouchModel */
extern u8 vtTouchPicture[], vtTouchPicturePart[];         /* TouchPicture */
extern const ObjectState __ptmf_null;            /* no state */
extern Cameras *gCameras;
extern SpriteList *gSprites;
extern ListenerTable *gNodes;
extern Scene *gGround;
extern void *gTrack;                        /* the course */

extern void drawListBegin(GXDLInfo *list);
extern void drawListEnd(GXDLInfo *list);
extern _Bool areaTreeIsClearOf(void *course, const Vec *from, const Vec *to, SurfaceTest blocks);            /* nothing between */
extern fx32 vecDistanceSquared(const Vec *a, const Vec *b);                  /* the distance squared */
extern BOOL drawIsMirrored(void);                /* everything is drawn mirrored */
extern BOOL surfaceTestCamera(u32 surface);
extern BOOL vecEqual(const Vec *a, const Vec *b);
extern ModelFile *assetGet(s32 number);
extern BOOL projectToScreen(const Mtx43 *view, const Mtx44 *projection, const Vec *at, s32 *out, fx32 radius, s32 *outRadius);
extern BOOL isNearMiddle(s32 x, s32 y, s32 middleX, s32 middleY, s32 width, s32 height);
extern void spritePlay(Sprite *sprite, fx32 speed);                  /* spritePlay */
extern Sprite *spriteListAddAt(SpriteList *list, s32 image, s32 palette, s32 x, s32 y, s32 screen);
extern void touchAddStackedArea(void *area);          /* into the list of what can be touched, */
extern void touchRemoveStackedArea(void *area);          /* out of it */
extern void touchAreaSetEvent(void *area, ListenerTable *listeners, EventFilter *event);
extern void touchCircleInit(void *circle);
extern void touchCircleSet(void *circle, s32 x, s32 y, s32 radius, s32 order);
extern void listenersAdd(ListenerTable *listeners, Listener *listener);
extern void listenersRemove(ListenerTable *listeners, Listener *listener);
extern void eventFilterSet(EventFilter *event, s32 kind, s32 a, s32 b);
extern void eventInit2(EventFilter *event);
extern void listenerInit(Listener *listener);
extern void objectFree(void *p);

TouchObject *touchObjectDestroy2(TouchObject *self);

static inline void touchObjectFreeMarker(TouchObject *self) {
    if (self->marker) {
        self->marker->remove();
        self->marker = NULL;
    }
}

static inline void touchObjectEnd(TouchObject *self) {
    *(void **) self = vtTouchObjectPart;
    self->part.vt = vtObjectPart;
    touchObjectFreeMarker(self);
    listenersRemove(gNodes, &self->listener);
    self->setTouchable(FALSE);
    solidObjectDestroy2(self);
}

/* @implements main:0200F580 ds touchObjectListenerInit */
TouchObjectListener *touchObjectListenerInit(TouchObjectListener *self) {
    listenerInit(self);
    *(void **) self = vtTouchObjectListener;
    self->owner = NULL;
    return self;
}

/* @implements main:0200F598 ds touchObjectListenerHear */
void touchObjectListenerHear(TouchObjectListener *self, EventFilter *event) {
    self->owner->touched();
}

/* @implements main:0200F5A4 ds touchObjectInit */
TouchObject *touchObjectInit(TouchObject *self) {
    solidObjectInit(self);
    *(void **) self = modelObjectPartTable;
    self->part.vt = vtTouchObject;
    *(void **) self = vtTouchObjectPart;
    self->part.vt = vtObjectPart;
    eventInit2(&self->event);
    touchObjectListenerInit(&self->listener);
    touchCircleInit(self->circle);
    self->isTouchable = FALSE;
    self->range = 64 * FX_ONE;
    objectSetState(self, __ptmf_null);
    self->box.x = FX_ONE;
    self->box.y = FX_ONE;
    self->box.z = FX_ONE;
    self->marker = NULL;
    self->blocks = surfaceTestCamera;
    self->radius = FX_ONE;
    return self;
}

/* @implements main:0200F638 ds touchObjectDestroy */
TouchObject *touchObjectDestroy(TouchObject *self) {
    touchObjectEnd(self);
    return self;
}

/* @implements main:0200F68C ds touchObjectDelete */
TouchObject *touchObjectDelete(TouchObject *self) {
    touchObjectEnd(self);
    objectFree(self);
    return self;
}

/* @implements main:0200F6E4 ds touchObjectDestroy2 */
TouchObject *touchObjectDestroy2(TouchObject *self) {
    touchObjectEnd(self);
    return self;
}

/* @implements main:0200F738 ds touchObjectStart
   the pen's event carries the object's kind and id, and it listens for just that one */
void touchObjectStart(TouchObject *self) {
    self->measure();
    solidObjectSetBox(self, &self->pos, self->box.x, self->box.y, self->box.z);
    eventFilterSet(&self->listener.filter, KIND_TOUCHED, self->kind, self->id);
    self->listener.owner = self;
    listenersAdd(gNodes, &self->listener);
    eventFilterSet(&self->event, KIND_TOUCHED, self->kind, self->id);
    touchAreaSetEvent(self->circle, gNodes, &self->event);
}

/* @implements main:0200F7AC ds touchObjectUpdate */
void touchObjectUpdate(TouchObject *self) {
    Vec old;
    vecSet(&old, self->pos.x, self->pos.y, self->pos.z);
    (self->*self->state)();
    if (!vecEqual(&old, &self->pos))
        solidObjectSetBox(self, &self->pos, self->box.x, self->box.y, self->box.z);
    touchObjectMoveMarker(self);
}

/* @implements main:0200F810 ds touchObjectCheck
   it can be touched when it is near, on the screen and nothing stands before it; or always */
void touchObjectCheck(TouchObject *self, BOOL always) {
    _Bool touchable = FALSE;
    BOOL near = FALSE;
    BOOL onScreen = FALSE;
    fx32 distance = vecDistanceSquared(&gCameras->pos, &self->pos);
    if (distance < self->range)
        near = TRUE;
    if (near)
        onScreen = self->setCircle(distance >> 12);
    if (onScreen && !always) {
        Vec at;
        vecSet(&at, self->pos.x, self->height + self->pos.y, self->pos.z);
        touchable = TRUE;
        if (gTrack)
            touchable = areaTreeIsClearOf(gTrack, &gCameras->pos, &at, self->blocks);
    }
    if (always)
        touchable = TRUE;
    self->setTouchable(touchable);
}

/* @implements main:0200F8A4 ds touchObjectSetCircle
   the nearer ones are asked first */
BOOL touchObjectSetCircle(TouchObject *self, s32 distance) {
    Vec at;
    Mtx44 projection;

    vecSet(&at, self->pos.x, self->pos.y + self->height, self->pos.z);
    projection = *gGround->projection;
    if (drawIsMirrored())
        projection.m[0][0] = -projection.m[0][0];
    if (projectToScreen(&gGround->view, &projection, &at, self->screen, self->radius, &self->screenRadius)) {
        BOOL inside = isNearMiddle(self->screen[0], self->screen[1], CENTRE_X, CENTRE_Y, CENTRE_X, CENTRE_Y);
        if (self->screenRadius > 0 && inside) {
            if (drawIsMirrored())
                self->screen[0] = 2 * CENTRE_X - self->screen[0];
            touchCircleSet(self->circle, self->screen[0], self->screen[1], self->screenRadius, distance);
            return TRUE;
        }
    }
    return FALSE;
}

/* @implements main:0200F968 ds touchObjectSetTouchable */
void touchObjectSetTouchable(TouchObject *self, BOOL on) {
    if (on) {
        if (!self->isTouchable) {
            touchAddStackedArea(self->circle);
            if (self->marker)
                spriteClearFlags(self->marker, SPRITE_HIDDEN);
        }
    } else {
        if (self->isTouchable)
            touchRemoveStackedArea(self->circle);
        if (self->marker)
            spriteSetFlags(self->marker, SPRITE_HIDDEN);
    }
    self->isTouchable = on;
}

/* @implements main:0200F9C0 ds touchObjectSetBlocks */
void touchObjectSetBlocks(TouchObject *self, SurfaceTest blocks) {
    self->blocks = blocks;
}

/* @implements main:0200F9C8 ds touchObjectMakeMarker */
void touchObjectMakeMarker(TouchObject *self) {
    self->marker = spriteListAddAt(gSprites, MARKER_IMAGE, MARKER_PALETTE, self->screen[0], self->screen[1], 0);
}

/* @implements main:0200F9FC ds touchObjectRemoveMarker */
void touchObjectRemoveMarker(TouchObject *self) {
    touchObjectFreeMarker(self);
}

/* @implements main:0200FA1C ds touchObjectMoveMarker */
void touchObjectMoveMarker(TouchObject *self) {
    if (self->marker) {
        self->marker->moveTo(self->screen[0] << 12, self->screen[1] << 12);
        spritePlay(self->marker, MARKER_SPEED);
    }
}

/* @implements main:0200FA4C ds touchModelInit */
TouchObject *touchModelInit(TouchObject *self) {
    touchObjectInit(self);
    *(void **) self = vtTouchModel;
    self->part.vt = vtTouchModelPart;
    return self;
}

/* @implements main:0200FA68 ds touchModelDestroy */
TouchObject *touchModelDestroy(TouchObject *self) {
    touchObjectDestroy2(self);
    return self;
}

/* @implements main:0200FA74 ds touchModelDelete */
TouchObject *touchModelDelete(TouchObject *self) {
    touchObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:0200FA88 ds touchModelDestroy2 */
TouchObject *touchModelDestroy2(TouchObject *self) {
    touchObjectDestroy2(self);
    return self;
}

/* @implements main:0200FA94 ds touchModelStart */
void touchModelStart(TouchObject *self) {
    touchObjectStart(self);
}

/* @implements main:0200FA9C ds touchModelUpdate */
void touchModelUpdate(TouchObject *self) {
    touchObjectUpdate(self);
}

/* @implements main:0200FAA4 ds touchModelMeasure */
void touchModelMeasure(TouchObject *self) {
    self->radius = FX_ONE / 2;
    self->height = FX_ONE;
}

/* @implements main:0200FAB8 ds touchModelDraw */
void touchModelDraw(TouchObject *self, ObjectView *view) {
    modelObjectDraw(self, view);
}

#ifndef DS_NO_ASM

/* @implements main:0200FAC0 ds touchModelPartDraw
   touchModelDraw, called with the part */
asm void touchModelPartDraw(ObjectPart *part, ObjectView *view) {
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =touchModelDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

#else

void touchModelPartDraw(ObjectPart *part, ObjectView *view) {
    touchModelDraw((TouchObject *) ((u8 *) part - 0x48), view);
}

#endif

/* @implements main:0200FADC ds touchPictureInit */
TouchPicture *touchPictureInit(TouchPicture *self) {
    touchObjectInit(self);
    *(void **) self = vtTouchPicture;
    self->part.vt = vtTouchPicturePart;
    self->isShown = TRUE;
    self->asset = -1;
    self->sin = 0;
    self->cos = FX_ONE;
    self->scaleX = FX_ONE;
    self->scaleY = FX_ONE;
    return self;
}

/* @implements main:0200FB24 ds touchPictureDestroy */
TouchPicture *touchPictureDestroy(TouchPicture *self) {
    touchObjectDestroy2(self);
    return self;
}

/* @implements main:0200FB30 ds touchPictureDelete */
TouchPicture *touchPictureDelete(TouchPicture *self) {
    touchObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:0200FB44 ds touchPictureDestroy2 */
TouchPicture *touchPictureDestroy2(TouchPicture *self) {
    touchObjectDestroy2(self);
    return self;
}

/* @implements main:0200FB50 ds touchPictureMeasure */
void touchPictureMeasure(TouchPicture *self) {
    self->radius = self->picture.width > self->picture.height ? self->picture.width : self->picture.height;
    self->height = FX_ONE;
}

/* @implements main:0200FB70 ds touchPictureStart
   it stands on the place the level's file gives */
void touchPictureStart(TouchPicture *self) {
    billboardLoad(&self->picture, assetGet(self->asset), 4);
    self->picture.width = FX_MulFunc(self->picture.width, self->scaleX);
    self->picture.height = FX_MulFunc(self->picture.height, self->scaleY);
    self->pos.y += self->picture.height / 2;
    touchObjectStart(self);
}

/* @implements main:0200FBC8 ds touchPictureUpdate */
void touchPictureUpdate(TouchPicture *self) {
    touchObjectUpdate(self);
}

/* @implements main:0200FBD0 ds touchPictureDraw */
void touchPictureDraw(TouchPicture *self, ObjectView *view) {
    if (self->isShown) {
        GXDLInfo list;
        drawListBegin(&list);
        billboardDrawTurnedAt(&self->picture, view, &list, &self->pos, self->sin, self->cos);
        drawListEnd(&list);
    }
}

/* @implements main:0200FC10 ds touchPictureSetAsset */
void touchPictureSetAsset(TouchPicture *self, s32 number) {
    billboardLoad(&self->picture, assetGet(number), 4);
    vecSet(&self->middle, self->pos.x, (self->picture.height >> 1) + self->pos.y, self->pos.z);
    solidObjectSetBox(self, &self->middle, self->picture.width, self->picture.height, self->picture.width);
}

#ifndef DS_NO_ASM

/* @implements main:0200FC60 ds touchPicturePartDraw
   touchPictureDraw, called with the part */
asm void touchPicturePartDraw(ObjectPart *part, ObjectView *view) {
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =touchPictureDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

#else

void touchPicturePartDraw(ObjectPart *part, ObjectView *view) {
    touchPictureDraw((TouchPicture *) ((u8 *) part - 0x48), view);
}

#endif

}
