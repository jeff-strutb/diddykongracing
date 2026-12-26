/* netScreenBase.cpp: what the screens of a game with others have in common: the panel of the players, a camera for the
   vehicles on it, the title, the text at the bottom, the button that goes back, and the strength of the signal. */
#include "ds.h"
#include "nitro.h"
#include "frontscreen.h"

extern "C" {
#include "netscreens.h"

typedef struct LookCamera LookCamera;

extern u8 vtNetScreen[];
extern void *gCameras;                        /* the camera that shows the objects */

s32 remainderS32(s32 a, s32 b);
void *cameraControlInit(void *camera);
void *cameraControlDestroy(void *camera);
void cameraControlChange(void *self, LookCamera *way, s32 a, s32 b, s32 c);           /* it now goes this way */
void cameraControlUpdate(void *self, void *a, void *b, void *c, void *view);
LookCamera *fixedCameraInit(LookCamera *self, fx32 x, fx32 y, fx32 z, fx32 toX, fx32 toY, fx32 toZ);
void netSessionUpdateOnStack(void **p);
s32 netSessionGetStrength(void);                        /* how strong the signal is, 0 to 3 */
s32 spriteFrameCount(Sprite *self);                /* how many pictures it has */
void gameSceneFade(Frontend *self);
void netRaceReadNames(void);
PlayersPanel *playersPanelInit(PlayersPanel *self);
PlayersPanel *playersPanelDestroy(PlayersPanel *self);

/* the engine that draws the lower screen */
static inline s32 lowerScreen(void)
{
    return GX_GetDispSelect() == 1 ? SCREEN_MAIN : SCREEN_SUB;
}

/* @implements ov2:020F086C ds netScreenInit */
NetScreen *netScreenInit(NetScreen *self)
{
    *(void **) self = vtNetScreen;
    playersPanelInit(&self->panel);
    cameraControlInit(self->camera);
    self->title = NULL;
    self->bottomText = NULL;
    self->backButton = NULL;
    self->signal = NULL;
    for (s32 i = 0; i < 2; i++) {
        self->waitSigns[i] = NULL;
    }
    self->screen = 0;
    return self;
}

/* @implements ov2:020F08AC ds netScreenDestroy */
NetScreen *netScreenDestroy(NetScreen *self)
{
    cameraControlDestroy(self->camera);
    playersPanelDestroy(&self->panel);
    return self;
}

/* @implements ov2:020F08C8 ds netScreenDelete */
NetScreen *netScreenDelete(NetScreen *self)
{
    cameraControlDestroy(self->camera);
    playersPanelDestroy(&self->panel);
    objectFree(self);
    return self;
}

/* @implements ov2:020F08EC ds netScreenDestroy2
   the same again, for the screens built on this one */
NetScreen *netScreenDestroy2(NetScreen *self)
{
    cameraControlDestroy(self->camera);
    playersPanelDestroy(&self->panel);
    return self;
}

/* @implements ov2:020F0908 ds netScreenStart */
void netScreenStart(NetScreen *self, Frontend *menu)
{
    self->nextScreen = 0;
    self->nextMode = 0;
    self->menu = menu;
    netScreenMakeCamera(self);
}

/* @implements ov2:020F0918 ds netScreenMakeCamera
   it stands still; for a battle a little higher */
void netScreenMakeCamera(NetScreen *self)
{
    fx32 y, z;
    LookCamera *way;
    u8 *view;

    if (gNetGameKind == 1) {
        y = 0x2800;
        z = -0x2000;
    } else {
        y = 0x14CD;
        z = -0x219A;
    }
    gCameras = self->camera;
    way = (LookCamera *) objectNew(0x90);
    if (way) {
        way = fixedCameraInit(way, 0, y, z, 0, 0, 0x3000);
    }
    cameraControlChange(gCameras, way, 0, 0, 0);
    view = (u8 *) self->menu + 0x378;
    cameraControlUpdate(gCameras, view, view + 4, view + 8, (u8 *) self->menu + 0x390);
}

/* @implements ov2:020F09A0 ds netScreenUpdate */
void netScreenUpdate(NetScreen *self)
{
    touchRead(NULL, NULL);
    gameSceneFade(self->menu);
    if (playersAreMany()) {
        netRaceReadNames();
        netSessionUpdateOnStack(&self->netStack);
    }
    for (s32 i = 0; i < 2; i++) {
        if (self->boxTimes[i] > 0 && --self->boxTimes[i] == 0) {
            s32 screen = self->screen;

            self->screen = i;
            mpScreenSay(self, NO_TEXT, FRAMES_FOR_EVER, FALSE);
            self->screen = screen;
        }
    }
    if (self->countdown) {
        self->countdown--;
    }
    if (self->backButton && menuButtonTakePress(self->backButton)) {
        self->backPressed = 1;
    } else {
        self->backPressed = 0;
    }
    if (playersAreMany()) {
        if (!self->signal) {
            if (gOverInternet) {
                self->signal = spriteListAdd(gSprites, 0xD5A, 0xD5D, lowerScreen());
            } else {
                self->signal = spriteListAdd(gSprites, 0x832, 0x830, lowerScreen());
            }
            self->signal->moveTo(0xF6000, 0xB6000);
        }
        if (self->signal) {
            spriteSetFrame(self->signal, 3 - netSessionGetStrength());
        }
        if (self->hidesSignal) {
            spriteSetFlags(self->signal, SPRITE_HIDDEN);
            self->hidesSignal = 0;
        }
        if (self->showsSignal) {
            spriteClearFlags(self->signal, SPRITE_HIDDEN);
            self->showsSignal = 0;
        }
    }
    for (s32 i = 0; i < 2; i++) {
        if (self->waitSigns[i]) {
            s32 picture = *(fx32 *) ((u8 *) self->waitSigns[i] + 0x40) >> 12;

            spriteSetFrame(self->waitSigns[i], remainderS32(picture + 1, spriteFrameCount(self->waitSigns[i])));
        }
    }
}

/* @implements ov2:020F0B20 ds netScreenStop */
void netScreenStop(NetScreen *self)
{
    PlayersPanel *panel;

    G2S_SetBlendBrightness(0x1F, -16);
    G2_SetBlendBrightness(0x1F, -16);
    panel = &self->panel;
    panel->clear();
    mpScreenHideBack(self);
    spriteRemoveIn(&self->signal);
    textSymbolRemove(&self->countSprite);
}

/* @implements ov2:020F0B68 ds netScreenSetTitle */
void netScreenSetTitle(NetScreen *self, s32 text, s32 screen)
{
    if (self->title) {
        menuLabelPointerRelease(&self->title);
    }
    if (text != NO_TEXT) {
        self->title = objectListMakeOwn(gObjects, 0x12A, 4, 0x80000, 0x10000, 0);
        menuLabelSetText(self->title, textGet(text, 0), 2, screen);
    }
}

/* @implements ov2:020F0BC4 ds netScreenSetBottomText */
void netScreenSetBottomText(NetScreen *self, s32 text, s32 screen, s32 down)
{
    if (self->bottomText) {
        menuLabelPointerRelease(&self->bottomText);
    }
    if (text != NO_TEXT) {
        self->bottomText = objectListMakeOwn(gObjects, 0x12A, 4, 0x80000, (down << 12) + 0xB2000, 0);
        menuLabelSetText(self->bottomText, textGet(text, 0), 2, screen);
        menuLabelSetAreaTo(self->bottomText, 0x3A, down + 0xA4, 0xC6, down + 0xBA);
    }
}

}
