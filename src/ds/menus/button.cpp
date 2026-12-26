/* button.cpp: the things on a menu that can be touched: a picture, two pictures, a line of text with an icon, and a line
   of text on a plate. Each slides in and out with its page, which tells it how far it is out. */
#include "ds.h"
#include "nitro.h"
#include "menupage.h"

extern "C" {

extern const void *const vtMenuButton[];                 /* ButtonListener */
extern const void *const vtMenuPlate[];                 /* MenuPlate */
extern const void *const vtMenuLabel[];                 /* MenuLabel */
extern const void *const vtMenuButtonPart[];                 /* MenuButton */
extern const void *const vtMenuIconPair[];                 /* MenuIconPair */
extern const void *const vtMenuIcon[];                 /* MenuIcon */
extern void *gSprites;                                /* the sprites */
extern void *gNodes;                                /* who listens to touches */

void objectInit(void *self);
void objectDestroy2(void *self);
void objectKill(void *object);
void spritePlay(Sprite *self, s32 speed);
void spriteListSetOrder(void *sprites, Sprite *sprite, s32 depth, s32 layer);
Sprite *spriteListAdd(void *sprites, s32 frame, s32 palette, s32 screen);
void spriteListAddSymbol(void *sprites, Sprite *sprite);
Sprite *spriteListAddText(void *sprites, u16 *text, s32 flags, s32 font);
s32 objGetPriority(void);
s32 textSpriteWidth(Sprite *text);
s32 textSpriteHeight(Sprite *text);
void textFromAscii(char *text, u16 *to);
void touchAddArea(TouchArea *self);
void touchRemoveArea(TouchArea *self);
void touchAreaSetEvent(TouchArea *self, void *listeners, s32 *event);
void touchBoxInit(TouchArea *self);
void listenersAdd(void *listeners, ButtonListener *listener);
void listenersRemove(void *listeners, ButtonListener *listener);
void eventFilterSet(s32 *self, s32 kind, s32 which, s32 id);
void eventInit2(s32 *self);
void listenerInit(ButtonListener *self);
void objectFree(void *p);

MenuButton *menuButtonDestroyBase(MenuButton *self);
void menuButtonUnlisten(MenuButton *self);
void menuButtonSetArea(MenuButton *self, s32 x0, s32 y0, s32 x1, s32 y1);
MenuIcon *menuIconDestroyBase(MenuIcon *self);
MenuLabel *menuLabelDestroyBase(MenuLabel *self);
void menuIconPlace(MenuIcon *self);
void menuIconPairPlaceSecond(MenuIconPair *self);
void menuLabelPlace(MenuLabel *self);
void menuPlatePlace(MenuPlate *self);

/* @implements main:02044168 ds slideInit */
void slideInit(Slide *self)
{
    self->direction = 0;
    self->start = 0;
    self->speed = FX_ONE;
}

/* @implements main:02044178 ds slideGetAmount
   How far a thing stands from its place when the page is out by so much. */
fx32 slideGetAmount(fx32 *progress, Slide *slide)
{
    fx32 amount = ((*progress - slide->start) >> 12) * slide->speed;

    if (amount < 0) {
        amount = 0;
    }
    return amount;
}

/* @implements main:0204418C ds buttonListenerTouched */
void buttonListenerTouched(ButtonListener *self)
{
    self->button->press();
}

/* @implements main:02044198 ds menuButtonInit */
MenuButton *menuButtonInit(MenuButton *self)
{
    objectInit(self);
    *(const void **) self = vtMenuButtonPart;
    touchBoxInit(&self->area);
    eventInit2(self->event);
    listenerInit(&self->listener);
    *(const void **) &self->listener = vtMenuButton;
    self->listener.button = NULL;
    self->progress = NULL;
    return self;
}

/* @implements main:020441DC ds menuButtonDestroy */
MenuButton *menuButtonDestroy(MenuButton *self)
{
    *(const void **) self = vtMenuButtonPart;
    touchRemoveArea(&self->area);
    menuButtonUnlisten(self);
    objectDestroy2(self);
    return self;
}

/* @implements main:02044200 ds menuButtonDelete */
MenuButton *menuButtonDelete(MenuButton *self)
{
    *(const void **) self = vtMenuButtonPart;
    touchRemoveArea(&self->area);
    menuButtonUnlisten(self);
    objectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:0204422C ds menuButtonDestroyBase */
MenuButton *menuButtonDestroyBase(MenuButton *self)
{
    *(const void **) self = vtMenuButtonPart;
    touchRemoveArea(&self->area);
    menuButtonUnlisten(self);
    objectDestroy2(self);
    return self;
}

/* @implements main:02044250 ds menuButtonStart
   Ties the button to the touches of its own area, by its number among the objects. */
void menuButtonStart(MenuButton *self)
{
    eventFilterSet(self->event, 2, -1, self->id);
    eventFilterSet(self->listener.key, 2, -1, self->id);
    self->listener.button = self;
    touchAddArea(&self->area);
}

/* @implements main:02044280 ds menuButtonUpdate */
void menuButtonUpdate(MenuButton *self)
{
}

/* @implements main:02044284 ds menuButtonTakePress
   Whether the button was touched since the last time this was asked. */
BOOL menuButtonTakePress(MenuButton *self)
{
    if (self->pressed) {
        self->pressed = FALSE;
        return TRUE;
    }
    return FALSE;
}

/* @implements main:0204429C ds menuButtonPress */
void menuButtonPress(MenuButton *self)
{
    self->pressed = TRUE;
}

/* @implements main:020442A4 ds menuButtonListen */
void menuButtonListen(MenuButton *self)
{
    listenersAdd(gNodes, &self->listener);
    touchAreaSetEvent(&self->area, gNodes, self->event);
}

/* @implements main:020442CC ds menuButtonUnlisten */
void menuButtonUnlisten(MenuButton *self)
{
    listenersRemove(gNodes, &self->listener);
}

/* @implements main:020442E0 ds menuButtonSetDefaultArea
   16 by 16 dots round its place. */
void menuButtonSetDefaultArea(MenuButton *self)
{
    s32 y = self->pos.y >> 12;
    s32 x = self->pos.x >> 12;

    menuButtonSetArea(self, x - 8, y - 8, x + 8, y + 8);
}

/* @implements main:02044300 ds menuButtonSetArea */
void menuButtonSetArea(MenuButton *self, s32 x0, s32 y0, s32 x1, s32 y1)
{
    self->area.setRect(x0, y0, x1, y1);
}

/* @implements main:02044324 ds menuButtonSetProgress
   Gives the button the value of its page that says how far it is out. */
void menuButtonSetProgress(MenuButton *self, fx32 *progress)
{
    self->progress = progress;
}

/* @implements main:0204432C ds menuButtonGetX */
fx32 menuButtonGetX(MenuButton *self, Slide *slide)
{
    switch (slide->direction) {
    case 3: {
        fx32 x = self->pos.x;
        return x + slideGetAmount(self->progress, slide);
    }
    case 4: {
        fx32 x = self->pos.x;
        return x - slideGetAmount(self->progress, slide);
    }
    }
    return self->pos.x;
}

/* @implements main:0204435C ds menuButtonGetY */
fx32 menuButtonGetY(MenuButton *self, Slide *slide)
{
    switch (slide->direction) {
    case 1: {
        fx32 y = self->pos.y;
        return y + slideGetAmount(self->progress, slide);
    }
    case 2: {
        fx32 y = self->pos.y;
        return y - slideGetAmount(self->progress, slide);
    }
    }
    return self->pos.y;
}

/* @implements main:0204438C ds menuIconInitBase */
MenuIcon *menuIconInitBase(MenuIcon *self)
{
    menuButtonInit(self);
    *(const void **) self = vtMenuIcon;
    self->sprite = NULL;
    slideInit(&self->slide);
    return self;
}

/* @implements main:020443B0 ds menuIconInit */
MenuIcon *menuIconInit(MenuIcon *self)
{
    menuButtonInit(self);
    *(const void **) self = vtMenuIcon;
    self->sprite = NULL;
    slideInit(&self->slide);
    return self;
}

/* @implements main:020443D4 ds menuIconDestroy */
MenuIcon *menuIconDestroy(MenuIcon *self)
{
    *(const void **) self = vtMenuIcon;
    if (self->sprite != NULL) {
        self->sprite->release();
        self->sprite = NULL;
    }
    menuButtonDestroyBase(self);
    return self;
}

/* @implements main:02044404 ds menuIconDelete */
MenuIcon *menuIconDelete(MenuIcon *self)
{
    *(const void **) self = vtMenuIcon;
    if (self->sprite != NULL) {
        self->sprite->release();
        self->sprite = NULL;
    }
    menuButtonDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:02044438 ds menuIconDestroyBase */
MenuIcon *menuIconDestroyBase(MenuIcon *self)
{
    *(const void **) self = vtMenuIcon;
    if (self->sprite != NULL) {
        self->sprite->release();
        self->sprite = NULL;
    }
    menuButtonDestroyBase(self);
    return self;
}

/* @implements main:02044468 ds menuIconPointerRelease
   Takes an icon off the screen and forgets it. */
void menuIconPointerRelease(MenuIcon **self)
{
    if (*self != NULL) {
        objectKill(*self);
        *self = NULL;
    }
}

/* @implements main:0204447C ds menuIconPlace */
void menuIconPlace(MenuIcon *self)
{
    fx32 x = menuButtonGetX(self, &self->slide);
    fx32 y = menuButtonGetY(self, &self->slide);

    self->sprite->moveTo(x, y);
}

/* @implements main:020444A4 ds menuIconUpdate */
void menuIconUpdate(MenuIcon *self)
{
    if (self->sprite != NULL) {
        menuIconPlace(self);
    }
}

/* @implements main:020444B8 ds menuIconSetPicture */
void menuIconSetPicture(MenuIcon *self, s32 frame, s32 palette, s32 screen)
{
    if (self->sprite != NULL) {
        self->sprite->release();
        self->sprite = NULL;
    }
    self->sprite = spriteListAdd(gSprites, frame, palette, screen);
    spriteListSetOrder(gSprites, self->sprite, 0x64, objGetPriority());
    menuIconPlace(self);
}

/* @implements main:02044510 ds menuIconSetArea
   The area to touch is the picture. */
void menuIconSetArea(MenuIcon *self)
{
    s32 x0, x1, y0, y1;
    s32 x, y;

    self->sprite->getBox(&x0, &y0, &x1, &y1);
    y = self->pos.y >> 12;
    x = self->pos.x >> 12;
    menuButtonSetArea(self, x0 + x, y0 + y, x1 + x, y1 + y);
    menuButtonListen(self);
}

/* @implements main:02044558 ds menuIconSetAreaTo */
void menuIconSetAreaTo(MenuIcon *self, s32 x0, s32 y0, s32 x1, s32 y1)
{
    menuButtonSetArea(self, x0, y0, x1, y1);
    menuButtonListen(self);
}

/* @implements main:0204456C ds menuIconPairInit */
MenuIconPair *menuIconPairInit(MenuIconPair *self)
{
    menuIconInitBase(self);
    *(const void **) self = vtMenuIconPair;
    self->second = NULL;
    slideInit(&self->secondSlide);
    return self;
}

/* @implements main:02044590 ds menuIconPairDestroy */
MenuIconPair *menuIconPairDestroy(MenuIconPair *self)
{
    *(const void **) self = vtMenuIconPair;
    if (self->second != NULL) {
        self->second->release();
        self->second = NULL;
    }
    menuIconDestroyBase(self);
    return self;
}

/* @implements main:020445C0 ds menuIconPairDelete */
MenuIconPair *menuIconPairDelete(MenuIconPair *self)
{
    *(const void **) self = vtMenuIconPair;
    if (self->second != NULL) {
        self->second->release();
        self->second = NULL;
    }
    menuIconDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:020445F4 ds menuIconPairUpdate */
void menuIconPairUpdate(MenuIconPair *self)
{
    menuIconUpdate(self);
    if (self->second != NULL) {
        menuIconPairPlaceSecond(self);
    }
}

/* @implements main:02044610 ds menuIconPairPlaceSecond */
void menuIconPairPlaceSecond(MenuIconPair *self)
{
    fx32 x = menuButtonGetX(self, &self->secondSlide);
    fx32 y = menuButtonGetY(self, &self->secondSlide);

    self->second->moveTo(x, y);
}

/* @implements main:02044638 ds menuIconPairSetArea */
void menuIconPairSetArea(MenuIconPair *self)
{
    s32 x0, x1, y0, y1;
    s32 x, y;

    self->second->getBox(&x0, &y0, &x1, &y1);
    y = self->pos.y >> 12;
    x = self->pos.x >> 12;
    menuButtonSetArea(self, x0 + x, y0 + y, x1 + x, y1 + y);
    menuButtonListen(self);
}

/* @implements main:02044680 ds menuLabelInitBase */
MenuLabel *menuLabelInitBase(MenuLabel *self)
{
    menuButtonInit(self);
    *(const void **) self = vtMenuLabel;
    self->text = NULL;
    self->icon = NULL;
    self->iconSpeed = 0;
    slideInit(&self->slide);
    self->align = 0;
    self->layer = objGetPriority();
    self->depth = 100;
    return self;
}

/* @implements main:020446CC ds menuLabelInit */
MenuLabel *menuLabelInit(MenuLabel *self)
{
    menuButtonInit(self);
    *(const void **) self = vtMenuLabel;
    self->text = NULL;
    self->icon = NULL;
    self->iconSpeed = 0;
    slideInit(&self->slide);
    self->align = 0;
    self->layer = objGetPriority();
    self->depth = 100;
    return self;
}

/* @implements main:02044718 ds menuLabelDestroy */
MenuLabel *menuLabelDestroy(MenuLabel *self)
{
    *(const void **) self = vtMenuLabel;
    if (self->text != NULL) {
        self->text->release();
        self->text = NULL;
    }
    if (self->icon != NULL) {
        self->icon->release();
        self->icon = NULL;
    }
    menuButtonDestroyBase(self);
    return self;
}

/* @implements main:02044760 ds menuLabelDelete */
MenuLabel *menuLabelDelete(MenuLabel *self)
{
    *(const void **) self = vtMenuLabel;
    if (self->text != NULL) {
        self->text->release();
        self->text = NULL;
    }
    if (self->icon != NULL) {
        self->icon->release();
        self->icon = NULL;
    }
    menuButtonDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:020447AC ds menuLabelDestroyBase */
MenuLabel *menuLabelDestroyBase(MenuLabel *self)
{
    *(const void **) self = vtMenuLabel;
    if (self->text != NULL) {
        self->text->release();
        self->text = NULL;
    }
    if (self->icon != NULL) {
        self->icon->release();
        self->icon = NULL;
    }
    menuButtonDestroyBase(self);
    return self;
}

/* @implements main:020447F4 ds menuLabelPlace
   Puts the text to its side and the icon 13 dots behind it. */
void menuLabelPlace(MenuLabel *self)
{
    Sprite *text = self->text;
    fx32 x = menuButtonGetX(self, &self->slide);
    fx32 y;
    fx32 half = ((text->width << 12) >> 1) * self->text->scaleX >> 12;
    fx32 width = half * 2;
    fx32 iconX = width + 0xD000;

    switch (self->align) {
    case 0:
        if (self->icon != NULL) {
            half += 0xA800;
        }
        x -= half;
        break;
    case 1:
        break;
    case 2:
        if (self->icon != NULL) {
            width += 0x15000;
        }
        x -= width;
        break;
    }
    y = menuButtonGetY(self, &self->slide);
    text = self->text;
    y -= ((text->height << 12) >> 1) * text->scaleX >> 12;
    text->moveTo(x, y);
    if (self->icon != NULL) {
        self->icon->moveTo(x + iconX, y + 0x7000);
    }
}

/* @implements main:020448A4 ds menuLabelUpdate */
void menuLabelUpdate(MenuLabel *self)
{
    if (self->text != NULL) {
        menuLabelPlace(self);
    }
    if (self->icon != NULL && self->iconSpeed != 0) {
        spritePlay(self->icon, self->iconSpeed);
    }
}

/* @implements main:020448D0 ds menuLabelSetText */
void menuLabelSetText(MenuLabel *self, u16 *text, s32 flags, s32 font)
{
    self->text = spriteListAddText(gSprites, text, flags | 0x200, font);
    spriteListAddSymbol(gSprites, self->text);
    spriteListSetOrder(gSprites, self->text, self->depth, self->layer);
    menuLabelPlace(self);
}

/* @implements main:0204491C ds menuLabelSetAscii */
void menuLabelSetAscii(MenuLabel *self, char *text, s32 flags, s32 font)
{
    u16 wide[0x200];

    textFromAscii(text, wide);
    menuLabelSetText(self, wide, flags, font);
}

/* @implements main:02044948 ds menuLabelSetIcon
   Puts an icon behind the text, or takes it away with frame 0. */
void menuLabelSetIcon(MenuLabel *self, s32 frame, s32 palette, s32 speed)
{
    if (self->icon != NULL) {
        self->icon->release();
        self->icon = NULL;
    }
    self->iconSpeed = 0;
    if (frame != 0) {
        self->icon = spriteListAdd(gSprites, frame, palette, self->text->screen);
        spriteListSetOrder(gSprites, self->icon, self->depth, self->layer);
        self->iconSpeed = speed;
    }
    menuLabelPlace(self);
}

/* @implements main:020449BC ds menuLabelGetWidth */
s32 menuLabelGetWidth(MenuLabel *self)
{
    s32 width = textSpriteWidth(self->text);

    if (self->icon != NULL) {
        width += 0xD;
    }
    return width;
}

/* @implements main:020449D4 ds menuLabelGetHeight */
s32 menuLabelGetHeight(MenuLabel *self)
{
    return textSpriteHeight(self->text);
}

/* @implements main:020449E0 ds menuLabelSetArea */
void menuLabelSetArea(MenuLabel *self)
{
    s32 x0, x1, y0, y1;
    s32 x, y;
    Sprite *text;

    self->text->getBox(&x0, &y0, &x1, &y1);
    text = self->text;
    y = text->y >> 12;
    x = text->x >> 12;
    menuButtonSetArea(self, x0 + x, y0 + y, x1 + x, y1 + y);
    menuButtonListen(self);
}

/* @implements main:02044A2C ds menuLabelSetAreaTo */
void menuLabelSetAreaTo(MenuLabel *self, s32 x0, s32 y0, s32 x1, s32 y1)
{
    menuButtonSetArea(self, x0, y0, x1, y1);
    menuButtonListen(self);
}

/* @implements main:02044A40 ds menuPlateInit */
MenuPlate *menuPlateInit(MenuPlate *self)
{
    menuLabelInitBase(self);
    *(const void **) self = vtMenuPlate;
    self->plate = NULL;
    self->unread = 0;
    slideInit(&self->plateSlide);
    return self;
}

/* @implements main:02044A6C ds menuPlateDestroy */
MenuPlate *menuPlateDestroy(MenuPlate *self)
{
    *(const void **) self = vtMenuPlate;
    if (self->plate != NULL) {
        self->plate->release();
        self->plate = NULL;
    }
    menuLabelDestroyBase(self);
    return self;
}

/* @implements main:02044A9C ds menuPlateDelete */
MenuPlate *menuPlateDelete(MenuPlate *self)
{
    *(const void **) self = vtMenuPlate;
    if (self->plate != NULL) {
        self->plate->release();
        self->plate = NULL;
    }
    menuLabelDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:02044AD0 ds menuPlatePointerRelease */
void menuPlatePointerRelease(MenuPlate **self)
{
    if (*self != NULL) {
        objectKill(*self);
        *self = NULL;
    }
}

/* @implements main:02044AE4 ds menuPlateUpdate */
void menuPlateUpdate(MenuPlate *self)
{
    menuLabelUpdate(self);
    if (self->plate != NULL) {
        menuPlatePlace(self);
    }
}

/* @implements main:02044B00 ds menuPlatePlace */
void menuPlatePlace(MenuPlate *self)
{
    fx32 x = menuButtonGetX(self, &self->plateSlide);
    fx32 y = menuButtonGetY(self, &self->plateSlide);

    self->plate->moveTo(x, y - 0x2000);
}

/* @implements main:02044B30 ds menuPlateSetPicture */
void menuPlateSetPicture(MenuPlate *self, s32 frame, s32 palette, s32 screen)
{
    if (self->plate != NULL) {
        self->plate->release();
        self->plate = NULL;
    }
    self->plate = spriteListAdd(gSprites, frame, palette, screen);
    spriteListSetOrder(gSprites, self->plate, 0x96, objGetPriority());
    menuPlatePlace(self);
}

/* @implements main:02044B88 ds slideSet */
void slideSet(Slide *self, s32 direction, fx32 start, s32 speed)
{
    self->direction = direction;
    self->start = start;
    self->speed = speed;
}

/* @implements main:02044B90 ds glideInit */
void glideInit(Glide *self)
{
    self->value = 0;
    self->target = 0;
}

/* @implements main:02044B98 ds glideDestroy */
Glide *glideDestroy(Glide *self)
{
    return self;
}

/* @implements main:02044B9C ds glideStep
   Eight nearer to the target; TRUE when it is there. */
BOOL glideStep(Glide *self)
{
    if (self->value == self->target) {
        return TRUE;
    }
    if (self->value < self->target) {
        self->value += 0x8000;
        if (self->value >= self->target) {
            self->value = self->target;
            return TRUE;
        }
        return FALSE;
    }
    self->value -= 0x8000;
    if (self->value <= self->target) {
        self->value = self->target;
        return TRUE;
    }
    return FALSE;
}

}
