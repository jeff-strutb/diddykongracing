/* showItem.cpp: things that are shown to the player one at a time: the wares of the shop and the vehicles of the menus.
   An item slides in from the side, stands with a text about itself, and slides out for the next one. The three vehicles
   carry a driver, wear the parts bought for them, and draw wheels and flames as flat pictures. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "worldobject.h"

/* the text about an item */
typedef struct {
    u8 pad00[0xA0];
    s32 screen;                                 /* A0: 1 the lower one */
    u8 padA4[0xC];
    u8 style;                                   /* B0 */
    u8 padB1[3];
    u8 closed;                                  /* B4 */
    u8 quick;                                   /* B5: the text is there at once */
    u8 padB6[0x12];
    s16 message;                                /* C8 */
} ItemText;

struct ShowItem : VisibleObject {
    virtual void drawModel();                   /* +34 */
    virtual void drawOnScreen();                /* +38 */
    virtual void draw();                        /* +3C */
    virtual void stateComes();                  /* +40 */
    virtual void stateStands();                 /* +44 */
    virtual void stateLeaves();                 /* +48 */
    virtual void stateGone();                   /* +4C */
    ObjectModel model;                          /* 78 */
    u8 anim[0xB8];                              /* 9C */
    Mtx43 matrix;                               /* 154 */
    s32 light;                                  /* 184 */
    ItemText *text;                             /* 188 */
    s32 message;                                /* 18C */
    u8 wantsText;                               /* 190 */
    u8 moves;                                   /* 191: the matrix is made again in each frame */
    u8 pad192[2];
    fx32 target;                                /* 194: where it slides to */
    u8 gone;                                    /* 198 */
    u8 pad199[3];
};

/* walks through the frames of a picture and counts how often it went round */
typedef struct {
    u16 mode, flags;                            /* 00 */
    u16 rounds;                                 /* 04 */
    u16 count;
    fx32 frame, speed;                          /* 08 */
} FrameWalker;

/* kind 0x13B: whoever keeps the shop, model 0x32A */
struct ShowKeeper : ShowItem {
    s32 blinkWait;                              /* 19C: frames until it blinks, below 0 */
    FrameWalker blink;                          /* 1A0 */
};

typedef struct { u32 f0[3]; } ItemPicture;

/* the parts a vehicle wears */
typedef struct {
    s16 colour[3];                              /* 00: red, green, blue, 1000 is one */
    s32 body;                                   /* 08: which of the 14 parts of the model */
    s32 choiceA, choiceB;                       /* 0C: kept and sent with two bits each; not read in this file */
} VehicleParts;

struct ShowVehicle : ShowItem {
    ObjectModel driver;                         /* 19C */
    u8 driverAnim[0xB8];                        /* 1C0 */
    s16 driverList;                             /* 278: his display list, -1 none */
    u8 hasDriver;                               /* 27A */
    u8 pad27B;
    s32 vehicle;                                /* 27C: 0 the car, 1 the hovercraft, 2 the plane */
    fx32 animSpeed;                             /* 280 */
    s32 animTurn;                               /* 284: whether the driver gets faster, 1, or slower, -1 */
    VehicleParts parts;                         /* 288 */
    u8 spins;                                   /* 29C */
    u8 pad29D[3];
};

struct ShowCar : ShowVehicle {
    ItemPicture wheels[4];                      /* 2A0 */
    Vec wheelPos[4];                            /* 2D0 */
    Mtx43 identity;                             /* 300: set to no change and not used in this file */
};

struct ShowHover : ShowVehicle {
    ItemPicture flame;                          /* 2A0 */
    s32 flameFrame;                             /* 2AC */
};

struct ShowPlane : ShowVehicle {
    ItemPicture flame;                          /* 2A0 */
    ItemPicture wheels[2];                      /* 2AC */
    s32 flameFrame;                             /* 2C4 */
};

/* where a picture stands in the world, and the matrix made of it */
typedef struct { Vec rot, pos; fx32 scale; u8 work[0x70]; } SpriteBase;
typedef struct { Vec turn, pos; s32 frame; Mtx43 mtx; } SpritePart;
typedef struct { s32 f[9]; } SpritePicture;
typedef struct { Vec pos; Mtx43 matrix; } ItemView;

typedef struct { s16 model; s16 pad02[5]; s16 anim; s16 pad0E; } DriverFiles;
typedef struct { s32 points[4]; } WheelPoints;

/* the states, one constant for each place that names one */
typedef void (ShowItem::*ShowItemState)();
extern ShowItemState showItemArrivedStand, showItemPutStand, showItemAskedLeave, showItemIsStanding, showItemStartCome,
    showItemLeftGone;
ShowItemState showItemStartCome = &ShowItem::stateComes;
ShowItemState showItemIsStanding = &ShowItem::stateStands;
ShowItemState showItemAskedLeave = &ShowItem::stateLeaves;
ShowItemState showItemPutStand = &ShowItem::stateStands;
ShowItemState showItemLeftGone = &ShowItem::stateGone;
ShowItemState showItemArrivedStand = &ShowItem::stateStands;

extern u8 vtShowItem[], vtShowItemPart[];         /* the item */
extern u8 vtShowVehicle[], vtShowVehiclePart[];         /* the vehicle */
extern u8 vtShowCar[], vtShowCarPart[];         /* the car */
extern u8 vtShowHover[], vtShowHoverPart[];         /* the hovercraft */
extern u8 vtShowPlane[], vtShowPlanePart[];         /* the plane */
extern const fx32 hoverFlameSize, planeFlameSize;
const fx32 planeFlameSize = 0x666;
const fx32 hoverFlameSize = 0x385;
extern const WheelPoints gCarWheelPoints;
extern struct { u8 pad00[0x18]; s32 driver; } gRaceTimes[];     /* what each racer did in the last race */

fx32 fxStep(fx32 value, fx32 target, fx32 step);
void placedSetPos(void *self, fx32 x, fx32 y, fx32 z);
void placedSetRot(void *self, fx32 x, fx32 y, fx32 z);
void keptListForget(s32 list);
void billboardDraw(Mtx43 *view, GXDLInfo *info, Vec *at, fx32 width, fx32 height, s32 flags, SpritePicture *picture);
void animStateInit(FrameWalker *self, s32 count);
fx32 animStateGetPos(FrameWalker *self);
void animStateUpdate(FrameWalker *self, s32 frames, fx32 speed);
void animPlayerInit(void *anim);
void animPlayerStart(void *anim, s32 file, s32 blend, s32 a, s32 how, fx32 speed);
void animPlayerStartFile(void *anim, s32 file, s32 blend, s32 a, s32 how, fx32 speed);
void animPlayerUpdate(void *anim, s32 which, fx32 speed);
void animPlayerUpdateSame(void *anim);
void modelObjectDrawModel(void *self, void *view, ObjectModel *model, void *anim, Mtx43 *matrix, s16 *list);
s32 fxWrap(s32 value, s32 low, s32 high);
void modelInit(ObjectModel *model, s32 file);
s32 modelFlipFrames(ObjectModel *model, s32 picture);
void modelSetFlip(ObjectModel *model, s32 picture, s32 frame);
void modelSetColour(ObjectModel *model, s16 red, s16 green, s16 blue);
void modelShowPart(ObjectModel *model, s32 part);
void modelHidePart(ObjectModel *model, s32 part);
void modelGetPoint(ObjectModel *model, s32 point, Vec *out);
void modelGetPointAt(ObjectModel *model, s32 point, Mtx43 *matrix, Vec *out);
void modelMeasure(ObjectModel *model);
void modelPose(ObjectModel *model, void *anim, Mtx43 *view, Mtx43 *matrix, GXDLInfo *info, s32 detail);
void texFlipInit(ItemPicture *self, s32 file, BOOL inVram);
void texFlipSetFrame(ItemPicture *self, SpritePicture *out, s32 frame);
void texFlipDestroy(ItemPicture *self);
void pictureDrawSquare(Mtx43 *at, GXDLInfo *info, SpritePicture *picture, u16 colour);
DriverFiles *driverFilesOf(s32 vehicle);                /* one for each character */
void spriteBaseSet(ItemView *view, SpriteBase *base, Mtx43 *matrix, s32 light);
void spritePartSet(SpriteBase *base, SpritePart *part, s32 light);
s32 driverGetHead(s32 vehicle, s32 i);                  /* which part of its model, -1 none */
void textBoxClose(ItemText *text);
void textBoxSetText(ItemText *text, s32 message);
void textBoxOpen(ItemText *text, s32 message);
void textBoxSetRect(ItemText *text, s32 left, s32 top, s32 right, s32 bottom);
void textBoxLockKeys(ItemText *text);

void showItemShowText(ShowItem *self);
void showCarLoadWheels(ShowCar *self);
void showCarDrawWheels(ShowCar *self, ItemView *view, GXDLInfo *list);
void showHoverLoadFlame(ShowHover *self);
void showHoverFreeFlame(ShowHover *self);
void showHoverDrawFlame(ShowHover *self, ItemView *view, GXDLInfo *list);
void showPlaneLoad(ShowPlane *self);
void showPlaneDrawFlame(ShowPlane *self, ItemView *view, GXDLInfo *list);
void showPlaneDrawWheels(ShowPlane *self, ItemView *view, GXDLInfo *list);

static inline u32 showRandom(u32 limit)
{
    gRandom.x = gRandom.add + (s64) gRandom.mul * (s64) gRandom.x;
    return (s64) (gRandom.x >> 32) * limit >> 32;
}

static inline ShowItemState showItemState(ShowItem *self)
{
    return (ShowItemState) self->state;
}

static inline void showItemRemoveText(ShowItem *self)
{
    if (self->text != NULL) {
        objectKill(self->text);
        self->text = NULL;
    }
}

/* @implements ov2:020EACC4 ds showItemDestroy */
ShowItem *showItemDestroy(ShowItem *self)
{
    *(void **) self = vtShowItem;
    self->vtDrawable = vtShowItemPart;
    showItemRemoveText(self);
    modelDestroy(&self->model);
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov2:020EAD00 ds showItemDelete */
ShowItem *showItemDelete(ShowItem *self)
{
    *(void **) self = vtShowItem;
    self->vtDrawable = vtShowItemPart;
    showItemRemoveText(self);
    modelDestroy(&self->model);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov2:020EAD44 ds showItemDestroy2 */
ShowItem *showItemDestroy2(ShowItem *self)
{
    *(void **) self = vtShowItem;
    self->vtDrawable = vtShowItemPart;
    showItemRemoveText(self);
    modelDestroy(&self->model);
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov2:020EAD80 ds showItemStart */
void showItemStart(ShowItem *self)
{
    self->seen |= 4;
    self->gone = 0;
    self->wantsText = 1;
    self->text = NULL;
    self->moves = 1;
    objectSetState(self, (ObjectState) showItemStartCome);
}

/* @implements ov2:020EADBC ds showItemUpdate */
void showItemUpdate(ShowItem *self)
{
    (self->*self->state)();
    showItemShowText(self);
    solidObjectSetBox(self, &self->pos, 0x2800, 0x2800, 0x2800);
    if (self->moves) {
        placedGetMtx(self, &self->matrix);
    }
}

/* @implements ov2:020EAE10 ds showItemShowText
   once the item stands: makes the box of the text, or puts another text into it */
void showItemShowText(ShowItem *self)
{
    if (showItemIsStanding == showItemState(self) && self->wantsText) {
        if (self->text == NULL) {
            self->text = (ItemText *) objectListMakeOwn(gObjects, 0xEE, 1, 0, 0, 0);
            if (self->kind == 0x13B) {
                textBoxSetRect(self->text, 0x5C, 8, 0xF8, 0xB8);
            } else {
                textBoxSetRect(self->text, 8, 0x70, 0xF8, 0xBA);
            }
            self->text->screen = 0;
            self->text->style = 15;
            textBoxLockKeys(self->text);
            textBoxSetText(self->text, self->message);
            self->text->quick = 1;
        } else if (self->message != self->text->message) {
            textBoxOpen(self->text, self->message);
        }
    }
}

/* @implements ov2:020EAEF8 ds showItemLeave
   half a screen to the left, or to the right */
void showItemLeave(ShowItem *self, BOOL left)
{
    self->target = left ? self->pos.x - 0x80000 : self->pos.x + 0x80000;
    objectSetState(self, (ObjectState) showItemAskedLeave);
}

/* @implements ov2:020EAF24 ds showItemSetText */
void showItemSetText(ShowItem *self, BOOL on)
{
    self->wantsText = on;
    if (!on) {
        showItemRemoveText(self);
    }
}

/* @implements ov2:020EAF48 ds showItemStand
   puts it at once where it was sliding to */
void showItemStand(ShowItem *self)
{
    self->pos.x = self->target;
    objectSetState(self, (ObjectState) showItemPutStand);
}

/* @implements ov2:020EAF60 ds showItemStateComes */
void showItemStateComes(ShowItem *self)
{
    placedSetPos(self, fxStep(self->pos.x, self->target, 0xC000), self->pos.y, self->pos.z);
    if (self->target == self->pos.x) {
        objectSetState(self, (ObjectState) showItemArrivedStand);
    }
}

/* @implements ov2:020EAF9C ds showItemStateStands */
void showItemStateStands(ShowItem *self)
{
}

/* @implements ov2:020EAFA0 ds showItemStateLeaves */
void showItemStateLeaves(ShowItem *self)
{
    if (objectIsNewState(self) && self->text != NULL) {
        textBoxClose(self->text);
    }
    if (self->text != NULL && self->text->closed) {
        objectKill(self->text);
        self->text = NULL;
    }
    placedSetPos(self, fxStep(self->pos.x, self->target, 0xC000), self->pos.y, self->pos.z);
    if (self->target == self->pos.x) {
        objectSetState(self, (ObjectState) showItemLeftGone);
    }
}

/* @implements ov2:020EB014 ds showItemStateGone */
void showItemStateGone(ShowItem *self)
{
    if (objectIsNewState(self)) {
        self->gone = 1;
    }
}

/* @implements ov2:020EB02C ds showKeeperStart */
void showKeeperStart(ShowKeeper *self)
{
    showItemStart(self);
    modelLoad(&self->model, 0x32A);
    animPlayerInit(self->anim);
    animPlayerStartFile(self->anim, 0x4BF, 0, 0, 3, 0x333);
    placedSetScale(self, 0x1000, 0x1000, 0x1000);
    placedSetRot(self, -0xA000, 0x80000, 0);
    animStateInit(&self->blink, modelFlipFrames(&self->model, 0));
}

/* @implements ov2:020EB0A4 ds showKeeperUpdate */
void showKeeperUpdate(ShowKeeper *self)
{
    showItemUpdate(self);
    animPlayerUpdateSame(self->anim);
    if (self->blinkWait < 0) {
        self->blinkWait++;
    } else {
        animStateUpdate(&self->blink, 4, 0xB33);
        modelSetFlip(&self->model, 0, animStateGetPos(&self->blink) >> 12);
        if ((s32) self->blink.rounds >= 2) {
            self->blink.rounds = 0;
            self->blinkWait = -showRandom(110);
        }
    }
}

/* @implements ov2:020EB130 ds showVehicleStart */
void showVehicleStart(ShowVehicle *self)
{
    showItemStart(self);
    placedSetScale(self, 0x1000, 0x1000, 0x1000);
    self->hasDriver = 0;
    self->driverList = -1;
    self->vehicle = 0;
    self->spins = 1;
}

/* @implements ov2:020EB164 ds showVehicleSetDriver
   character 0: the one the player at this machine plays */
void showVehicleSetDriver(ShowVehicle *self, s32 character)
{
    DriverFiles *files;
    s32 model, anim;

    self->hasDriver = 1;
    if (character == 0) {
        character = gRaceTimes[playersGetLocal()].driver;
        if (character == 0) {
            character = 3;
        }
    }
    files = driverFilesOf(self->vehicle);
    model = files[character].model;
    anim = files[character].anim;
    modelInit(&self->driver, assetGet(model));
    animPlayerInit(self->driverAnim);
    animPlayerStart(self->driverAnim, assetGet(anim), 0, 0, 4, 0x380);
}

/* @implements ov2:020EB1E4 ds showVehicleUpdate
   the driver moves now slower, now faster */
void showVehicleUpdate(ShowVehicle *self)
{
    showItemUpdate(self);
    if (self->hasDriver) {
        animPlayerUpdate(self->driverAnim, 3, self->animSpeed);
        self->animSpeed += self->animTurn * 32;
        if (self->animTurn > 0) {
            if (self->animSpeed > 0x780) {
                self->animTurn = -1;
            }
        } else if (self->animSpeed < 0x380) {
            self->animTurn = 1;
        }
    }
    if (self->spins) {
        self->rot.y += 0x1000;
    }
}

/* @implements ov2:020EB25C ds showVehicleDraw */
void showVehicleDraw(ShowVehicle *self, ItemView *view)
{
    modelObjectDrawModel(self, view, &self->model, self->anim, &self->matrix, &self->list);
    if (self->hasDriver) {
        GXDLInfo list;

        drawListBegin(&list);
        modelPose(&self->driver, self->driverAnim, &view->matrix, &self->matrix, &list, 0);
        drawListEnd(&list);
        if (self->driverList == -1) {
            keptListBegin(self->driver.listSize, &self->driverList, &list);
            modelFinish(&self->driver, &list);
            keptListEnd(self->driverList, &list);
        }
        keptListDraw(self->driverList);
    }
}

/* @implements ov2:020EB2F8 ds showVehicleSetParts
   the colour, and the one of 14 parts it wears. On the plane the first part stays with all but the last */
void showVehicleSetParts(ShowVehicle *self, const VehicleParts *parts)
{
    self->parts = *parts;
    modelSetColour(&self->model, self->parts.colour[0], self->parts.colour[1], self->parts.colour[2]);
    for (s32 i = 0; i < 14; i++) {
        s32 part = driverGetHead(self->vehicle, i);

        if (part >= 0) {
            BOOL stays = FALSE;

            if (self->vehicle == 2 && i == 0 && self->parts.body <= 11) {
                stays = TRUE;
            }
            if (i == self->parts.body || stays) {
                modelShowPart(&self->model, part);
            } else {
                modelHidePart(&self->model, part);
            }
        }
    }
    self->list = -1;
    modelMeasure(&self->model);
}

/* @implements ov2:020EB3A4 ds showVehicleDestroy */
ShowVehicle *showVehicleDestroy(ShowVehicle *self)
{
    *(void **) self = vtShowVehicle;
    self->vtDrawable = vtShowVehiclePart;
    if (self->driverList != -1) {
        keptListForget(self->driverList);
        self->driverList = -1;
    }
    if (self->hasDriver) {
        modelDestroy(&self->driver);
    }
    showItemDestroy2(self);
    return self;
}

/* @implements ov2:020EB3F4 ds showVehicleDelete */
ShowVehicle *showVehicleDelete(ShowVehicle *self)
{
    *(void **) self = vtShowVehicle;
    self->vtDrawable = vtShowVehiclePart;
    if (self->driverList != -1) {
        keptListForget(self->driverList);
        self->driverList = -1;
    }
    if (self->hasDriver) {
        modelDestroy(&self->driver);
    }
    showItemDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov2:020EB448 ds showVehicleDestroy2 */
ShowVehicle *showVehicleDestroy2(ShowVehicle *self)
{
    *(void **) self = vtShowVehicle;
    self->vtDrawable = vtShowVehiclePart;
    if (self->driverList != -1) {
        keptListForget(self->driverList);
        self->driverList = -1;
    }
    if (self->hasDriver) {
        modelDestroy(&self->driver);
    }
    showItemDestroy2(self);
    return self;
}

/* @implements ov2:020EB498 ds showCarStart */
void showCarStart(ShowCar *self)
{
    showVehicleStart(self);
    modelLoad(&self->model, 0x513);
    showCarLoadWheels(self);
    MTX_Identity43_(&self->identity);
    self->vehicle = 0;
}

/* @implements ov2:020EB4C8 ds showCarLoadWheels
   the wheels stand at four points of the model, all as high as the first */
void showCarLoadWheels(ShowCar *self)
{
    s32 file = assetGet(0x501);
    WheelPoints wheels = gCarWheelPoints;

    texFlipInit(&self->wheels[0], file, FALSE);
    texFlipInit(&self->wheels[1], file, FALSE);
    texFlipInit(&self->wheels[2], file, FALSE);
    texFlipInit(&self->wheels[3], file, FALSE);
    for (s32 i = 0; i < 4; i++) {
        modelGetPoint(&self->model, wheels.points[i], &self->wheelPos[i]);
        self->wheelPos[i].y -= 0x28F;
        if (i > 0) {
            self->wheelPos[i].y = self->wheelPos[0].y;
        }
    }
}

/* @implements ov2:020EB574 ds showCarDestroy */
ShowCar *showCarDestroy(ShowCar *self)
{
    *(void **) self = vtShowCar;
    self->vtDrawable = vtShowCarPart;
    texFlipDestroy(&self->wheels[0]);
    texFlipDestroy(&self->wheels[1]);
    texFlipDestroy(&self->wheels[2]);
    texFlipDestroy(&self->wheels[3]);
    showVehicleDestroy2(self);
    return self;
}

/* @implements ov2:020EB5BC ds showCarDelete */
ShowCar *showCarDelete(ShowCar *self)
{
    *(void **) self = vtShowCar;
    self->vtDrawable = vtShowCarPart;
    texFlipDestroy(&self->wheels[0]);
    texFlipDestroy(&self->wheels[1]);
    texFlipDestroy(&self->wheels[2]);
    texFlipDestroy(&self->wheels[3]);
    showVehicleDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov2:020EB608 ds showCarDestroy2 */
ShowCar *showCarDestroy2(ShowCar *self)
{
    *(void **) self = vtShowCar;
    self->vtDrawable = vtShowCarPart;
    texFlipDestroy(&self->wheels[0]);
    texFlipDestroy(&self->wheels[1]);
    texFlipDestroy(&self->wheels[2]);
    texFlipDestroy(&self->wheels[3]);
    showVehicleDestroy2(self);
    return self;
}

/* @implements ov2:020EB650 ds showCarDraw */
void showCarDraw(ShowCar *self, ItemView *view)
{
    GXDLInfo list;

    showVehicleDraw(self, view);
    drawListBegin(&list);
    showCarDrawWheels(self, view, &list);
    drawListEnd(&list);
}

/* @implements ov2:020EB678 ds showCarDrawWheels
   a wheel is seen from 32 sides; the second half of them is the first turned round */
void showCarDrawWheels(ShowCar *self, ItemView *view, GXDLInfo *list)
{
    Vec at;
    SpritePicture picture;
    fx32 size;

    for (s32 i = 0; i < 4; i++) {
        s32 side, flip;
        fx32 width;

        at.x = self->wheelPos[i].x;
        at.y = self->wheelPos[i].y;
        at.z = self->wheelPos[i].z;
        at.y += 0x28F;
        MTX_MultVec43(&at, &self->matrix, &at);
        switch (i) {
        case 0:
        case 1:
            size = 0x51F;
            break;
        case 2:
        case 3:
            size = 0x452;
            break;
        }
        side = (-FX_Atan2Idx(at.z - view->pos.z, at.x - view->pos.x) + 0x4000 - (self->rot.y >> 4)) / 1024 & 0x1F;
        flip = 0;
        if (side > 15) {
            side = 31 - side;
            flip |= 1;
        }
        texFlipSetFrame(&self->wheels[i], &picture, side);
        width = FX_MulFunc(FX_MulFunc(size, 0x1000), self->scale.x);
        billboardDraw(&view->matrix, list, &at, width, FX_MulFunc(size, self->scale.x), flip | 8, &picture);
    }
}

/* @implements ov2:020EB784 ds showHoverStart */
void showHoverStart(ShowHover *self)
{
    showVehicleStart(self);
    modelLoad(&self->model, 0x56F);
    self->vehicle = 1;
    self->flameFrame = 0;
    showHoverLoadFlame(self);
}

/* @implements ov2:020EB7B0 ds showHoverUpdate */
void showHoverUpdate(ShowHover *self)
{
    showVehicleUpdate(self);
    self->flameFrame++;
    self->flameFrame = fxWrap(self->flameFrame, 0, 3);
}

/* @implements ov2:020EB7D4 ds showHoverSetParts */
void showHoverSetParts(ShowHover *self, const VehicleParts *parts)
{
    showVehicleSetParts(self, parts);
    showHoverFreeFlame(self);
    showHoverLoadFlame(self);
}

/* @implements ov2:020EB7EC ds showHoverDraw */
void showHoverDraw(ShowHover *self, ItemView *view)
{
    GXDLInfo list;

    showVehicleDraw(self, view);
    drawListBegin(&list);
    showHoverDrawFlame(self, view, &list);
    drawListEnd(&list);
}

/* @implements ov2:020EB814 ds showHoverLoadFlame
   three of the bodies have a picture of their own at the back */
void showHoverLoadFlame(ShowHover *self)
{
    switch (self->parts.body) {
    case 5:
        texFlipInit(&self->flame, assetGet(0x1108), FALSE);
        break;
    case 6:
        texFlipInit(&self->flame, assetGet(0x1109), FALSE);
        break;
    case 7:
        texFlipInit(&self->flame, assetGet(0x110A), FALSE);
        break;
    default:
        texFlipInit(&self->flame, assetGet(0xD62), FALSE);
        break;
    }
}

/* @implements ov2:020EB894 ds showHoverFreeFlame */
void showHoverFreeFlame(ShowHover *self)
{
    texFlipDestroy(&self->flame);
}

/* @implements ov2:020EB8A4 ds showHoverDrawFlame */
void showHoverDrawFlame(ShowHover *self, ItemView *view, GXDLInfo *list)
{
    SpriteBase base;
    SpritePart part;
    SpritePicture picture;

    base.rot.x = self->rot.x;
    base.rot.y = self->rot.y;
    base.rot.z = self->rot.z;
    base.rot.y -= 0x40000;
    base.scale = self->scale.x;
    placedGetPos(self, &base.pos.x, &base.pos.y, &base.pos.z);
    spriteBaseSet(view, &base, &view->matrix, self->light);
    part.frame = 0;
    part.turn.y = hoverFlameSize;
    part.turn.z = 0x1000;
    part.turn.x = 0;
    modelGetPointAt(&self->model, 6, &self->matrix, &part.pos);
    spritePartSet(&base, &part, self->light);
    if (self->parts.body != 5 && self->parts.body != 6 && self->parts.body != 7) {
        part.frame += self->flameFrame << 4;
    }
    texFlipSetFrame(&self->flame, &picture, part.frame);
    pictureDrawSquare(&part.mtx, list, &picture, 0x7FFF);
}

/* @implements ov2:020EB958 ds showHoverDestroy */
ShowHover *showHoverDestroy(ShowHover *self)
{
    *(void **) self = vtShowHover;
    self->vtDrawable = vtShowHoverPart;
    showHoverFreeFlame(self);
    showVehicleDestroy2(self);
    return self;
}

/* @implements ov2:020EB97C ds showHoverDelete */
ShowHover *showHoverDelete(ShowHover *self)
{
    *(void **) self = vtShowHover;
    self->vtDrawable = vtShowHoverPart;
    showHoverFreeFlame(self);
    showVehicleDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov2:020EB9A4 ds showHoverDestroy2 */
ShowHover *showHoverDestroy2(ShowHover *self)
{
    *(void **) self = vtShowHover;
    self->vtDrawable = vtShowHoverPart;
    showHoverFreeFlame(self);
    showVehicleDestroy2(self);
    return self;
}

/* @implements ov2:020EB9C8 ds showPlaneStart */
void showPlaneStart(ShowPlane *self)
{
    showVehicleStart(self);
    modelLoad(&self->model, 0x56E);
    self->vehicle = 2;
    self->flameFrame = 0;
    showPlaneLoad(self);
}

/* @implements ov2:020EB9F4 ds showPlaneLoad
   the pictures of the flame and of the wheels */
void showPlaneLoad(ShowPlane *self)
{
    texFlipInit(&self->flame, assetGet(0xDF4), FALSE);
    texFlipInit(&self->wheels[0], assetGet(0x501), FALSE);
    texFlipInit(&self->wheels[1], assetGet(0x501), FALSE);
}

/* @implements ov2:020EBA40 ds showPlaneUpdate */
void showPlaneUpdate(ShowPlane *self)
{
    showVehicleUpdate(self);
    self->flameFrame++;
    if (self->flameFrame > 2) {
        self->flameFrame = 0;
    }
}

/* @implements ov2:020EBA60 ds showPlaneDraw */
void showPlaneDraw(ShowPlane *self, ItemView *view)
{
    GXDLInfo list;

    showVehicleDraw(self, view);
    drawListBegin(&list);
    showPlaneDrawWheels(self, view, &list);
    showPlaneDrawFlame(self, view, &list);
    drawListEnd(&list);
}

/* @implements ov2:020EBA90 ds showPlaneDrawFlame */
void showPlaneDrawFlame(ShowPlane *self, ItemView *view, GXDLInfo *list)
{
    SpriteBase base;
    SpritePart part;
    SpritePicture picture;

    base.rot.x = self->rot.x;
    base.rot.y = self->rot.y;
    base.rot.z = self->rot.z;
    base.rot.y -= 0x40000;
    base.scale = self->scale.x;
    placedGetPos(self, &base.pos.x, &base.pos.y, &base.pos.z);
    spriteBaseSet(view, &base, &view->matrix, self->light);
    part.frame = 0;
    part.turn.y = planeFlameSize;
    part.turn.z = 0x1000;
    part.turn.x = 0;
    modelGetPointAt(&self->model, 2, &self->matrix, &part.pos);
    part.pos.y += 0xCD;
    spritePartSet(&base, &part, self->light);
    part.frame += self->flameFrame << 4;
    texFlipSetFrame(&self->flame, &picture, part.frame);
    pictureDrawSquare(&part.mtx, list, &picture, 0x7FFF);
}

/* @implements ov2:020EBB34 ds showPlaneDrawWheels
   two wheels, set a little above their points of the model */
void showPlaneDrawWheels(ShowPlane *self, ItemView *view, GXDLInfo *list)
{
    SpriteBase base;
    SpritePart part;
    Mtx33 turn;
    Vec up;
    SpritePicture picture;

    base.rot.x = self->rot.x;
    base.rot.y = self->rot.y;
    base.rot.z = self->rot.z;
    base.scale = self->scale.x;
    placedGetPos(self, &base.pos.x, &base.pos.y, &base.pos.z);
    spriteBaseSet(view, &base, &view->matrix, 1);
    part.turn.y = 0x1EC;
    part.turn.z = 0x1000;
    part.frame = 0;
    part.turn.x = 0;
    s32 points[2] = { 4, 5 };
    for (s32 i = 0; i < 2; i++) {
        modelGetPointAt(&self->model, points[i], &self->matrix, &part.pos);
        MI_Copy36B(&self->matrix, &turn);
        up.x = 0;
        up.y = 0x29;
        up.z = 0;
        MTX_MultVec33(&up, &turn, &up);
        VEC_Add(&part.pos, &up, &part.pos);
        spritePartSet(&base, &part, 3);
        texFlipSetFrame(&self->wheels[i], &picture, part.frame);
        pictureDrawSquare(&part.mtx, list, &picture, 0x7FFF);
    }
}

/* @implements ov2:020EBC04 ds showPlaneDestroy */
ShowPlane *showPlaneDestroy(ShowPlane *self)
{
    *(void **) self = vtShowPlane;
    self->vtDrawable = vtShowPlanePart;
    texFlipDestroy(&self->flame);
    for (s32 i = 0; i < 2; i++) {
        texFlipDestroy(&self->wheels[i]);
    }
    showVehicleDestroy2(self);
    return self;
}

/* @implements ov2:020EBC44 ds showPlaneDelete */
ShowPlane *showPlaneDelete(ShowPlane *self)
{
    *(void **) self = vtShowPlane;
    self->vtDrawable = vtShowPlanePart;
    texFlipDestroy(&self->flame);
    for (s32 i = 0; i < 2; i++) {
        texFlipDestroy(&self->wheels[i]);
    }
    showVehicleDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov2:020EBC88 ds showPlaneDestroy2 */
ShowPlane *showPlaneDestroy2(ShowPlane *self)
{
    *(void **) self = vtShowPlane;
    self->vtDrawable = vtShowPlanePart;
    texFlipDestroy(&self->flame);
    for (s32 i = 0; i < 2; i++) {
        texFlipDestroy(&self->wheels[i]);
    }
    showVehicleDestroy2(self);
    return self;
}

/* @implements ov2:020EBCC8 ds showKeeperDestroy */
ShowKeeper *showKeeperDestroy(ShowKeeper *self)
{
    showItemDestroy2(self);
    return self;
}

/* @implements ov2:020EBCD4 ds showKeeperDelete */
ShowKeeper *showKeeperDelete(ShowKeeper *self)
{
    showItemDestroy2(self);
    objectFree(self);
    return self;
}

}
