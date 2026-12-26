/* touchobjects.cpp: what the pen can touch in the balloon touch challenge, and the carpet the player rides on:
   balloons that pop, coins that are dragged to the purse on the lower screen, and scenery that shakes. */
#include "ds.h"
#include "nitro.h"
#include "touchrace.h"

extern "C" {

extern u8 vtTouchBalloon[], vtTouchBalloonPart[];         /* the balloon */
extern u8 vtCarpet[], vtCarpetPart[];         /* the carpet */
extern u8 vtTouchCoin[], vtTouchCoinPart[];         /* the coin */
extern u8 vtPurse[], vtPursePart[];         /* the purse's zone, the purse */
extern u8 vtTouchSceneryZone[];                            /* the zone of scenery */
extern u8 vtTouchScenery[], vtTouchSceneryPart[];         /* the scenery */
extern const HubObjectState touchBalloonTouchedPop;     /* touchBalloonStatePopping */
extern const HubObjectState touchBalloonStartIdle;     /* touchBalloonStateIdle */
extern const HubObjectState touchSceneryTouchedShake;     /* the one at +4C in the table: touchSceneryStateShake */
extern const HubObjectState touchSceneryShakenStand;     /* spinnerStepStand */
extern const HubObjectState touchSceneryStartStand;     /* spinnerStepStand */
/* The states a coin is put into or compared with, one constant for each place that names one. The number of the purse
   lies before them, as in the original's file; the compiler puts them in another order than they stand here. */
typedef void (TouchCoin::*TouchCoinState)();
s32 purseId = -1;                               /* the number of the purse, -1 before there is one */
TouchCoinState touchCoinDroppedIdle = &TouchCoin::touchCoinStateIdle;
TouchCoinState touchCoinInitIdle = &TouchCoin::touchCoinStateIdle;
TouchCoinState touchCoinMissedDrop = &TouchCoin::touchCoinStateDropped;
TouchCoinState touchCoinUnheldIdle = &TouchCoin::touchCoinStateIdle;
TouchCoinState touchCoinReachedPurse = &TouchCoin::touchCoinStateInPurse;
TouchCoinState touchCoinIsDragged = &TouchCoin::touchCoinStateDragged;
TouchCoinState touchCoinTouchedDrag = &TouchCoin::touchCoinStateDragged;
TouchCoinState touchCoinLetGoDrop = &TouchCoin::touchCoinStateDropped;
extern u8 penObjectsOn;               /* scenery answers to the pen */

#define MATERIAL_SHADOW 0x3DF99785

/* up to eight triangles of the ground that a shadow falls on */
typedef struct { s32 count; u16 max; u8 pad06[0x1CA]; } TouchGroundHits;
typedef struct {
    void *vt;
    void *mesh;                         /* 04 */
    u8 pad08[0xC];
    u8 view[0x30];                      /* 14 */
    void *projection;                   /* 44 */
} TouchGround;
#define TOUCH_GROUND ((TouchGround *) gGround)

BOOL areaTreeIsClear(void *world, Vec *from, Vec *to);    /* nothing stands between them */
void billboardDraw(void *view, GXDLInfo *l, Vec *pos, fx32 width, fx32 height, s32 a, void *texture);
s32 shadowListSize(s32 triangles);
BOOL surfaceTestGround(void);
BOOL surfaceForArenaShot(void);
void touchObjectSetBlocks(void *self, BOOL (*test)(void));
void touchObjectRemoveMarker(void *self);
void *touchPictureInit(void *self);
void *touchPictureDestroy2(void *self);
void touchPictureMeasure(void *self);
void touchPictureStart(void *self);
BOOL projectToScreen(void *view, void *projection, Vec *at, s32 *out, fx32 radius, s32 *outRadius);
void spriteSetFlags(void *sprite, u32 flags);
void spriteClearFlags(void *sprite, u32 flags);
void spriteSetAnimation(void *sprite, s32 anim, fx32 frame);
void spritePlayOnce(void *sprite, fx32 step);
void spritePlay(void *sprite, fx32 step);
void texFlipInit(void *anim, void *file, s32 a);
void texFlipSetFrame(void *anim, void *out, s32 frame);
void texFlipDestroy(void *anim);
void touchAddStackedArea(ZoneNode *node);     /* on */
void touchRemoveStackedArea(ZoneNode *node);     /* off */
void touchAreaSetEvent(ZoneNode *node, void *zones, ZoneId *what);
void touchCircleSet(ZoneNode *node, s32 x, s32 y, s32 radius, s32 distance);
void *listenersAsk(void *zones, void *question);
void listenersAdd(void *zones, void *zone);
void listenersRemove(void *zones, void *zone);
void eventFilterSet(void *what, s32 type, s32 kind, s32 id);
void eventInit(void *question);
void *listenerInit(void *zone);
s32 soundPlayAt(s32 sound, fx32 volume, s32 group, Vec *at, s32 a);
void spinnerStart(void *self);
void *spinnerDestroy2(void *self);
void spinnerDraw(void *self, HubCamera *view);
void spinnerThrowBits(void *self);

BOOL purseContains(TouchPurse *self, s32 x, s32 y);
BOOL touchSceneryIsOnScreen(TouchScenery *self, s32 distance);
void touchSceneryCheck(TouchScenery *self);
void touchBalloonUpdatePop(TouchBalloon *self);

static inline void spriteMoveTo(HubSprite *sprite, s32 x, s32 y) { sprite->moveTo(x << 12, y << 12); }

/* @implements ov0:020F1E0C ds touchBalloonInit */
TouchBalloon *touchBalloonInit(TouchBalloon *self)
{
    touchPictureInit(self);
    *(void **) self = vtTouchBalloon;
    self->vt2 = vtTouchBalloonPart;
    self->isPopped = FALSE;
    self->pop = NULL;
    self->isOn = FALSE;
    return self;
}

/* @implements ov0:020F1E38 ds touchBalloonDestroy */
TouchBalloon *touchBalloonDestroy(TouchBalloon *self)
{
    touchPictureDestroy2(self);
    return self;
}

/* @implements ov0:020F1E44 ds touchBalloonDelete */
TouchBalloon *touchBalloonDelete(TouchBalloon *self)
{
    touchPictureDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov0:020F1E58 ds touchBalloonStart */
void touchBalloonStart(TouchBalloon *self)
{
    self->box.x = 0x4800;
    self->box.y = 0x5333;
    self->box.z = 0x4800;
    self->picture.asset = 0x60B;
    touchPictureStart(self);
    self->range = 0x739000;
    self->radius = 0x800;
    self->height = 0;
    self->material = textureUse(MATERIAL_SHADOW);
    touchObjectSetBlocks(self, surfaceForArenaShot);
    objectSetState(self, touchBalloonStartIdle);
}

/* @implements ov0:020F1ECC ds touchBalloonTouched */
void touchBalloonTouched(TouchBalloon *self)
{
    if (!freezeIsOn() && self->isOn && touchIsPressed()) {
        touchRemoveStackedArea(&self->node);
        self->isTouchable = FALSE;
        touchObjectRemoveMarker(self);
        self->isShown = FALSE;
        soundPlayAt(0x35, 0x1000, 3, &self->pos, 0);
        objectSetState(self, touchBalloonTouchedPop);
        self->pop = (TouchSprite *) spriteListAddAt(gSprites, 0x727, 0x726, self->screenX, self->screenY, 0);
        self->isPopped = TRUE;
    }
}

/* @implements ov0:020F1F64 ds touchBalloonStateIdle */
void touchBalloonStateIdle(TouchBalloon *self)
{
    touchObjectCheck(self, FALSE);
}

/* @implements ov0:020F1F70 ds touchBalloonStatePopping */
void touchBalloonStatePopping(TouchBalloon *self)
{
    touchBalloonUpdatePop(self);
    self->isPopped = FALSE;
    if (self->pop == NULL) {
        objectKill(self);
    }
}

/* @implements ov0:020F1F90 ds touchBalloonUpdatePop
   the picture of the pop stays where the balloon was in the world, until it has been shown once */
void touchBalloonUpdatePop(TouchBalloon *self)
{
    if (self->pop != NULL) {
        spritePlayOnce(self->pop, 0x1000);
        self->isOnScreen = self->canTouch(FALSE);
        if (self->isOnScreen) {
            spriteClearFlags(self->pop, 0x40);
            spriteMoveTo(self->pop, self->screenX, self->screenY);
        } else {
            spriteSetFlags(self->pop, 0x40);
        }
        if (((u8 *) self->pop)[0x21]) {
            self->pop->release();
            self->pop = NULL;
        }
    }
}

/* @implements ov0:020F200C ds touchBalloonDraw
   with a round shadow that is worked out once */
void touchBalloonDraw(TouchBalloon *self, HubCamera *view)
{
    if (self->isShown) {
        TouchGroundHits hits;
        GXDLInfo l;
        HubTexture material;

        if (self->list == -1) {
            keptListBegin(shadowListSize(8), &self->list, &l);
            textureGetState(self->material, &material);
            hits.max = 8;
            shadowDraw(TOUCH_GROUND->mesh, (u32 *) &hits, 0, &self->pos, 0x99A, &material, &l, 0, 0);
            keptListEnd(self->list, &l);
        }
        drawListBegin(&l);
        billboardDrawAt(&self->picture, view, &l, &self->pos);
        drawListEnd(&l);
        keptListDraw(self->list);
    }
}

/* @implements ov0:020F20AC ds touchBalloonDrawFromDrawable
   made by the compiler: the second table's part of the balloon is asked to draw, touchBalloonDraw gets the whole */
asm void touchBalloonDrawFromDrawable(void *drawable, HubCamera *view) {
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =touchBalloonDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements ov0:020F20C8 ds carpetDestroy */
TouchCarpet *carpetDestroy(TouchCarpet *self)
{
    *(void **) self = vtCarpet;
    self->vt2 = vtCarpetPart;
    modelDestroy(self->model);
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov0:020F20F0 ds carpetDelete */
TouchCarpet *carpetDelete(TouchCarpet *self)
{
    *(void **) self = vtCarpet;
    self->vt2 = vtCarpetPart;
    modelDestroy(self->model);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov0:020F211C ds carpetStart */
void carpetStart(TouchCarpet *self)
{
    modelLoad(self->model, 0x6A6);
    animPlayerInit(self->anim);
    animPlayerStartFile(self->anim, 0xBD7, 0, 0, 3, 0x333);
    solidObjectSetBox(self, &self->pos, 0x1000, 0x1000, 0x1000);
}

/* @implements ov0:020F216C ds carpetPlace
   a little below the camera */
void carpetPlace(TouchCarpet *self, Mtx43 *mtx, Vec *pos)
{
    self->mtx = *mtx;
    self->pos.x = pos->x;
    self->pos.y = pos->y;
    self->pos.z = pos->z;
    self->pos.y -= 0xA66;
    self->mtx.m[3][1] -= 0xA66;
    solidObjectSetBox(self, &self->pos, 0x1000, 0x1000, 0x1000);
}

/* @implements ov0:020F21BC ds carpetUpdate */
void carpetUpdate(TouchCarpet *self)
{
    animPlayerUpdateSame(self->anim);
}

/* @implements ov0:020F21C8 ds carpetDraw */
void carpetDraw(TouchCarpet *self, HubCamera *view)
{
    Mtx43 m;
    GXDLInfo l;

    MTX_Scale43_(&m, 0x1000, 0x1000, 0x1000);
    MTX_Concat43(&m, &self->mtx, &m);
    drawListBegin(&l);
    modelPose(self->model, self->anim, &view->eye, &m, &l, 0);
    modelFinish(self->model, &l);
    drawListEnd(&l);
}

/* @implements ov0:020F2220 ds carpetDrawFromDrawable
   made by the compiler, like touchBalloonDrawFromDrawable */
asm void carpetDrawFromDrawable(void *drawable, HubCamera *view) {
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =carpetDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements ov0:020F223C ds touchCoinInit */
TouchCoin *touchCoinInit(TouchCoin *self)
{
    touchPictureInit(self);
    *(void **) self = vtTouchCoin;
    self->vt2 = vtTouchCoinPart;
    self->picture.asset = 0x618;
    self->box.x = 0x1000;
    self->box.y = 0x1000;
    self->box.z = 0x1000;
    self->sprite = NULL;
    self->frame = 0;
    self->isOn = FALSE;
    objectSetState(self, (HubObjectState) touchCoinInitIdle);
    return self;
}

/* @implements ov0:020F229C ds touchCoinDestroy */
TouchCoin *touchCoinDestroy(TouchCoin *self)
{
    *(void **) self = vtTouchCoin;
    self->vt2 = vtTouchCoinPart;
    if (self->sprite != NULL) {
        self->sprite->release();
    }
    texFlipDestroy(self->anim);
    touchPictureDestroy2(self);
    return self;
}

/* @implements ov0:020F22D4 ds touchCoinDelete */
TouchCoin *touchCoinDelete(TouchCoin *self)
{
    *(void **) self = vtTouchCoin;
    self->vt2 = vtTouchCoinPart;
    if (self->sprite != NULL) {
        self->sprite->release();
    }
    texFlipDestroy(self->anim);
    touchPictureDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov0:020F2314 ds touchCoinStart */
void touchCoinStart(TouchCoin *self)
{
    self->picture.scaleX = 0x3000;
    self->picture.scaleY = 0x3000;
    touchPictureStart(self);
    touchPictureMeasure(self);
    self->height = 0;
    self->range = 0x640000;
    self->radius = 0x800;
    texFlipInit(self->anim, assetGet(0x762), 0);
    eventFilterSet(&self->zone.what, 2, self->kind, self->id);
    self->zone.owner = self;
    listenersAdd(gNodes, &self->zone);
    eventFilterSet(&self->what, 2, self->kind, self->id);
    touchAreaSetEvent(&self->node, gNodes, &self->what);
    self->material = textureUse(MATERIAL_SHADOW);
    touchObjectSetBlocks(self, surfaceForArenaShot);
}

/* @implements ov0:020F23C8 ds touchCoinDraw
   turns while the game runs */
void touchCoinDraw(TouchCoin *self, HubCamera *view)
{
    if (!freezeIsOn()) {
        self->frame++;
        if (self->frame > 10) {
            self->frame = 0;
        }
    }
    if (self->isShown) {
        TouchGroundHits hits;
        GXDLInfo l;
        HubTexture material;
        HubTexture texture;

        if (self->list == -1) {
            keptListBegin(shadowListSize(8), &self->list, &l);
            textureGetState(self->material, &material);
            hits.max = 8;
            shadowDraw(TOUCH_GROUND->mesh, (u32 *) &hits, 0, &self->pos, 0xCCD, &material, &l, 0, 0);
            keptListEnd(self->list, &l);
        }
        drawListBegin(&l);
        texFlipSetFrame(self->anim, &texture, self->frame);
        billboardDraw(&view->eye, &l, &self->pos, self->picture.width, self->picture.height, 0, &texture);
        drawListEnd(&l);
        keptListDraw(self->list);
    }
}

/* @implements ov0:020F24A4 ds touchCoinIsHeld */
BOOL touchCoinIsHeld(TouchCoin *self)
{
    return self->sprite != NULL;
}

/* @implements ov0:020F24B8 ds touchCoinStateIdle */
void touchCoinStateIdle(TouchCoin *self)
{
    touchObjectCheck(self, FALSE);
}

/* @implements ov0:020F24C4 ds touchCoinStateDragged
   the coin becomes a sprite under the pen; where that is lifted the purse is asked whether it has it */
void touchCoinStateDragged(TouchCoin *self)
{
    ZoneQuestion question;
    s32 penX, penY;
    s32 x, y;

    touchGetPlace(&penX, &penY);
    if (self->sprite == NULL && touchIsPressed()) {
        self->sprite = (TouchSprite *) spriteListAddAt(gSprites, 0x744, 0x745, penX, penY, 0);
        spriteSetAnimation(self->sprite, 0, self->frame);
        self->isShown = FALSE;
        touchRemoveStackedArea(&self->node);
        self->isTouchable = FALSE;
    }
    if (self->sprite != NULL) {
        if (touchIsDown()) {
            spriteMoveTo(self->sprite, penX, penY);
            spritePlay(self->sprite, 0x1000);
            return;
        }
        eventInit(&question);
        spriteGetPlace(self->sprite, &x, &y);
        question.x = x;
        question.y = y;
        eventFilterSet(&question, 2, KIND_PURSE, purseId);
        if (((PurseZone *) listenersAsk(gNodes, &question))->isHit == TRUE) {
            objectSetState(self, (HubObjectState) touchCoinReachedPurse);
            return;
        }
        objectSetState(self, (HubObjectState) touchCoinMissedDrop);
        return;
    }
    objectSetState(self, (HubObjectState) touchCoinUnheldIdle);
}

/* @implements ov0:020F25E0 ds touchCoinStateInPurse */
void touchCoinStateInPurse(TouchCoin *self)
{
    soundPlaySimple(0x2D, 0x1000, 3, 0);
    hudSend(PANEL_COINS, 1, 1);
    if (self->sprite != NULL) {
        self->sprite->release();
        self->sprite = NULL;
    }
    objectKill(self);
}

/* @implements ov0:020F261C ds touchCoinStateDropped
   back to its place in the world, with a flash */
void touchCoinStateDropped(TouchCoin *self)
{
    if (self->sprite != NULL) {
        self->sprite->release();
        self->sprite = NULL;
    }
    self->isShown = TRUE;
    touchAddStackedArea(&self->node);
    self->isTouchable = TRUE;
    objectSetState(self, (HubObjectState) touchCoinDroppedIdle);
    objectListMakeOwn(gObjects, 0x38, 4, self->pos.x, self->pos.y + self->height, self->pos.z);
}

/* @implements ov0:020F2688 ds touchCoinTouched */
void touchCoinTouched(TouchCoin *self)
{
    if (!freezeIsOn() && self->isOn) {
        touchObjectRemoveMarker(self);
        objectSetState(self, (HubObjectState) touchCoinTouchedDrag);
    }
}

static inline TouchCoinState touchCoinGetState(TouchCoin *self) { return (TouchCoinState) self->state; }

/* @implements ov0:020F26B4 ds touchCoinLetGo */
void touchCoinLetGo(TouchCoin *self)
{
    if (touchCoinIsDragged == touchCoinGetState(self)) {
        objectSetState(self, (HubObjectState) touchCoinLetGoDrop);
    }
}

/* @implements ov0:020F26F8 ds touchCoinDrawFromDrawable
   made by the compiler, like touchBalloonDrawFromDrawable */
asm void touchCoinDrawFromDrawable(void *drawable, HubCamera *view) {
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =touchCoinDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements ov0:020F2714 ds purseZoneAnswer */
PurseZone *purseZoneAnswer(PurseZone *self, ZoneQuestion *question)
{
    self->isHit = purseContains(self->purse, question->x, question->y);
    return self;
}

/* @implements ov0:020F272C ds purseInit */
TouchPurse *purseInit(TouchPurse *self)
{
    objectInit(self);
    self->vt = vtPursePart;
    listenerInit(&self->zone);
    self->zone.vt = vtPurse;
    self->sprite = NULL;
    self->homeX = 0;
    self->awayX = 0;
    self->part = 0;
    self->distance = 0;
    self->state = PURSE_AWAY;
    return self;
}

/* @implements ov0:020F2764 ds purseDestroy */
TouchPurse *purseDestroy(TouchPurse *self)
{
    self->vt = vtPursePart;
    self->sprite->release();
    listenersRemove(gNodes, &self->zone);
    objectDestroy2(self);
    return self;
}

/* @implements ov0:020F2794 ds purseDelete */
TouchPurse *purseDelete(TouchPurse *self)
{
    self->vt = vtPursePart;
    self->sprite->release();
    listenersRemove(gNodes, &self->zone);
    objectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov0:020F27C8 ds purseStart
   it waits outside the nearer edge of the screen */
void purseStart(TouchPurse *self)
{
    eventFilterSet(&self->zone.what, 2, KIND_PURSE, self->id);
    self->zone.purse = self;
    listenersAdd(gNodes, &self->zone);
    self->homeX = self->x;
    if (self->homeX > 0x80) {
        self->awayX = 0x118;
    } else {
        self->awayX = -0x18;
    }
    self->distance = (self->awayX - self->homeX) << 12;
    self->sprite = (TouchSprite *) spriteListAddAt(gSprites, 0x9EB, 0x9EC, self->awayX, self->y, 0);
}

/* @implements ov0:020F2834 ds purseUpdate */
void purseUpdate(TouchPurse *self)
{
    switch (self->state) {
    case PURSE_COMES:
        self->part = fxStep(self->part, 0, 0x19A);
        if (self->part == 0) {
            self->state = PURSE_HERE;
        }
        break;
    case PURSE_GOES:
        self->part = fxStep(self->part, 0x1000, 0x19A);
        if (self->part == 0x1000) {
            self->state = PURSE_AWAY;
        }
        break;
    case PURSE_AWAY:
        self->part = 0x1000;
        break;
    case PURSE_HERE:
        self->part = 0;
        break;
    }
    if (self->sprite != NULL) {
        self->sprite->moveTo((self->homeX + (FX_MulFunc(self->part, self->distance) >> 12)) << 12, self->y << 12);
    }
}

/* @implements ov0:020F28C4 ds purseContains */
BOOL purseContains(TouchPurse *self, s32 x, s32 y)
{
    fx32 moved = FX_MulFunc(self->part, self->distance);
    s32 dy = self->y - y;
    s32 dx = self->homeX + (moved >> 12) - x;

    if (dx * dx + dy * dy <= 0x240) {
        return TRUE;
    }
    return FALSE;
}

/* @implements ov0:020F28FC ds touchSceneryDestroy */
TouchScenery *touchSceneryDestroy(TouchScenery *self)
{
    *(void **) self = vtTouchScenery;
    self->vt2 = vtTouchSceneryPart;
    if (self->isTouchable) {
        touchRemoveStackedArea(&self->node);
    }
    spinnerDestroy2(self);
    return self;
}

/* @implements ov0:020F292C ds touchSceneryDelete */
TouchScenery *touchSceneryDelete(TouchScenery *self)
{
    *(void **) self = vtTouchScenery;
    self->vt2 = vtTouchSceneryPart;
    if (self->isTouchable) {
        touchRemoveStackedArea(&self->node);
    }
    spinnerDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov0:020F2964 ds touchSceneryStart
   radius and middle of what the pen can meet, by the kind */
void touchSceneryStart(TouchScenery *self)
{
    spinnerStart(self);
    self->radius = 0;
    self->height = 0;
    self->isTouchable = FALSE;
    switch (self->kind) {
    case 0x3F:
    case 0x8D:
    case 0xAA:
    case 0xAB:
        self->radius = 0xCCD;
        self->height = FX_MulFunc(self->size, 0xC00);
        break;
    case 0x8C:
        self->radius = 0x800;
        self->height = FX_MulFunc(self->size, 0x99A);
        break;
    case 0x87:
        self->radius = 0xB33;
        self->height = FX_MulFunc(self->size, 0x800);
        break;
    case 0xA8:
    case 0xB1:
        self->radius = 0x1000;
        self->height = FX_MulFunc(self->size, 0xB33);
        break;
    case 0x86:
    case 0x8F:
    case 0x90:
    case 0xA9:
    case 0xAC:
    case 0xB0:
        self->radius = 0x1000;
        self->height = FX_MulFunc(self->size, 0x800);
        break;
    }
    colliderListTake(gColliders, self->collider);
    eventFilterSet(&self->zone.what, 2, self->kind, self->id);
    self->zone.owner = self;
    listenersAdd(gNodes, &self->zone);
    eventFilterSet(&self->what, 2, self->kind, self->id);
    touchAreaSetEvent(&self->node, gNodes, &self->what);
    touchObjectSetBlocks(self, surfaceTestGround);
    objectSetState(self, touchSceneryStartStand);
}

/* @implements ov0:020F2AE4 ds touchSceneryUpdate */
void touchSceneryUpdate(TouchScenery *self)
{
    touchSceneryCheck(self);
    (self->*self->state)();
}

/* @implements ov0:020F2B0C ds touchSceneryStateShake
   from side to side, less each time; when it stands still it can be touched again */
void touchSceneryStateShake(TouchScenery *self)
{
    fx32 angle;

    if (objectIsNewState(self)) {
        soundPlayAt(0x24, 0x1000, 3, &self->pos, 0);
        self->phase = 0;
        self->lean = 0x380;
        self->show(FALSE);
        spinnerThrowBits(self);
    }
    if (self->lean < 0x30) {
        self->lean = 0;
        self->phase = 0;
        self->show(TRUE);
        objectSetState(self, touchSceneryShakenStand);
    } else {
        self->lean -= 0x30;
        self->phase += 0x4000;
    }
    angle = self->lean * FX_SinIdx(self->phase) >> 8;
    self->sine = fxSin(angle);
    self->cosine = fxCos(angle);
}

/* @implements ov0:020F2BBC ds touchSceneryCheck
   it can be touched when it is near, on the screen and not hidden */
void touchSceneryCheck(TouchScenery *self)
{
    BOOL isVisible = FALSE;
    BOOL isNear = FALSE;
    BOOL isOnScreen = FALSE;
    s32 distance = vecDistanceSquared(&gCameras->pos, &self->pos) >> 12;

    if (distance < 900) {
        isNear = TRUE;
    }
    if (isNear) {
        isOnScreen = touchSceneryIsOnScreen(self, distance);
    }
    if (isOnScreen) {
        Vec middle;

        vecSet(&middle, self->pos.x, self->pos.y + self->height, self->pos.z);
        isVisible = TRUE;
        if (gTrack != NULL) {
            isVisible = areaTreeIsClear(gTrack, &gCameras->pos, &middle);
        }
    }
    self->show(isVisible);
}

/* @implements ov0:020F2C34 ds touchSceneryIsOnScreen
   and gives its zone the place there */
BOOL touchSceneryIsOnScreen(TouchScenery *self, s32 distance)
{
    Vec middle;

    vecSet(&middle, self->pos.x, self->pos.y + self->height, self->pos.z);
    if (projectToScreen(TOUCH_GROUND->view, TOUCH_GROUND->projection, &middle, &self->screenX, self->radius,
                      &self->screenRadius)) {
        touchCircleSet(&self->node, self->screenX, self->screenY, self->screenRadius, distance);
        return TRUE;
    }
    return FALSE;
}

/* @implements ov0:020F2CA4 ds touchScenerySetTouchable */
void touchScenerySetTouchable(TouchScenery *self, BOOL on)
{
    if (on) {
        if (!self->isTouchable) {
            touchAddStackedArea(&self->node);
        }
    } else {
        if (self->isTouchable) {
            touchRemoveStackedArea(&self->node);
        }
    }
    self->isTouchable = on;
}

/* @implements ov0:020F2CDC ds touchSceneryTouched */
void touchSceneryTouched(TouchScenery *self)
{
    if (!freezeIsOn() && penObjectsOn && self->isTouchable && touchIsPressed()) {
        objectSetState(self, touchSceneryTouchedShake);
        self->lean = 0x380;
    }
}

/* @implements ov0:020F2D20 ds touchSceneryZoneInit */
TouchZone *touchSceneryZoneInit(TouchZone *self)
{
    listenerInit(self);
    self->vt = vtTouchSceneryZone;
    self->owner = NULL;
    return self;
}

/* @implements ov0:020F2D38 ds touchSceneryZoneTouched */
void touchSceneryZoneTouched(TouchZone *self)
{
    touchSceneryTouched((TouchScenery *) self->owner);
}

/* @implements ov0:020F2D44 ds touchSceneryDrawFromDrawable
   made by the compiler, like touchBalloonDrawFromDrawable */
asm void touchSceneryDrawFromDrawable(void *drawable, HubCamera *view) {
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =spinnerDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
