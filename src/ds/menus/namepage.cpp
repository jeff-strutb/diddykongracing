/* namepage.cpp: the page on which the player writes his name, and the sounds and icons all menus share. */
#include "ds.h"
#include "nitro.h"
#include "menupage.h"

extern "C" {

typedef struct { s32 f0; s32 x, y; } NameKey;

/* The letters to touch, an object of kind 0xED. */
typedef struct {
    u8 pad0[0x1D0];
    u8 done;                        /* 1D0 */
    u8 pad1D1[0x17];
    s32 selected;                   /* 1E8: the first 0x24 are letters */
    NameKey *letters;               /* 1EC */
    NameKey *wideKeys;              /* 1F0 */
} NameKeyboard;

/* The screen of the player's own things, of which writing the name is one page. */
struct NamePage : MenuPages {
    u8 pad3EC[0x120];
    s32 page;                       /* 50C: of the shop */
    s32 nextShopPage;               /* 510 */
    u8 pad514[0xC];
    s32 text;                       /* 520 */
    u8 pad524[0xC];
    u8 cancelled;                   /* 530 */
    u8 pad531[0x3];
    NameKeyboard *keyboard;         /* 534 */
    Sprite *marks;                  /* 538: four corners round the chosen key */
};

extern u8 gameProgress[];                                 /* what is saved */
extern u16 gOwnName[];                                /* the player's name */
extern u32 gFrame;                                  /* the frame */
extern void *gSprites;                                /* the sprites */
extern void *gObjects;                                /* the objects */

void objectKill(void *object);
void *objectListMakeOwn(void *objects, s32 kind, s32 flags, fx32 x, fx32 y, fx32 z);
void spriteDrawAt(Sprite *self, s32 x, s32 y, s32 corner);
void spriteListSetOrder(void *sprites, Sprite *sprite, s32 depth, s32 layer);
Sprite *spriteListAdd(void *sprites, s32 frame, s32 palette, s32 screen);
void objPaletteRotate(s32 palette, s32 a, s32 b, s32 c, s32 d);
s32 objGetPriority(void);
void textCopy(void *name, u16 *to);
s32 soundPlaySimple(s16 id, fx32 volume, s32 group, s32 pan);
s32 progressGetWizpigAmulet(void *self);
BOOL saveIsBusy(void);
void saveGame(void);
void keyboardEnter(NameKeyboard *self);
void keyboardSetText2(NameKeyboard *self, u16 *name);
void *keyboardGetText(NameKeyboard *self);
void hudUpdate(void);
void wishShopUpdateModels(NamePage *self);
void wishListReset(NamePage *self);

void menuPageAddBack(MenuPage *self, s32 screen);
BOOL menuPageGetTouch(MenuPage *self, s32 *x, s32 *y);
BOOL menuPageIsBack(MenuPage *self, s32 x, s32 y);
void menuPagesTurn(MenuPages *self);
void soundMenuBack(void);
void soundMenuDenied(void);

/* @implements main:02043D9C ds namePageBuild
   Puts up the letters. The way back is only there when the save already has a name. */
void namePageBuild(NamePage *self)
{
    if (progressGetWizpigAmulet(gameProgress) >= 4) {
        menuPageAddBack(self, 1);
    }
    self->text = 0x714;
    self->keyboard = (NameKeyboard *) objectListMakeOwn(gObjects, 0xED, 1, 0, 0, 0);
    keyboardSetText2(self->keyboard, gOwnName);
    self->cancelled = FALSE;
}

/* @implements main:02043DFC ds namePageControl
   Moves the marks to the chosen key, and leaves when the name is written or given up. */
void namePageControl(NamePage *self)
{
    s32 x, y;

    wishShopUpdateModels(self);
    if (progressGetWizpigAmulet(gameProgress) >= 4) {
        hudUpdate();
    }
    if (menuPageGetTouch(self, &x, &y) && menuPageIsBack(self, x, y) && self->keyboard != NULL) {
        if (progressGetWizpigAmulet(gameProgress) < 4) {
            soundMenuDenied();
        } else {
            soundMenuBack();
            keyboardEnter(self->keyboard);
            self->cancelled = TRUE;
        }
    }
    if (self->marks == NULL) {
        self->marks = spriteListAdd(gSprites, 0x1152, 0x114E, 1);
        spriteListSetOrder(gSprites, self->marks, 0, objGetPriority());
    }
    if (gFrame & 1) {
        objPaletteRotate(self->marks->palette, 1, 0xF, 1, 1);
    }
    if (self->keyboard != NULL) {
        s32 key = self->keyboard->selected;

        if (key > 0x23) {
            NameKey *keys = self->keyboard->wideKeys;

            key -= 0x24;
            self->marks->moveTo((keys[key].x - 0x23) << 12, (keys[key].y - 0xB) << 12);
            spriteDrawAt(self->marks, keys[key].x + 0x22, keys[key].y - 0xB, 1);
            spriteDrawAt(self->marks, keys[key].x - 0x23, keys[key].y + 0xB, 2);
            spriteDrawAt(self->marks, keys[key].x + 0x22, keys[key].y + 0xB, 3);
            spriteDrawAt(self->marks, keys[key].x - 0x23, keys[key].y - 0xB, 0);
        } else {
            NameKey *keys = self->keyboard->letters;

            self->marks->moveTo((keys[key].x - 9) << 12, (keys[key].y - 0xA) << 12);
            spriteDrawAt(self->marks, keys[key].x + 9, keys[key].y - 0xA, 1);
            spriteDrawAt(self->marks, keys[key].x - 9, keys[key].y + 9, 2);
            spriteDrawAt(self->marks, keys[key].x + 9, keys[key].y + 9, 3);
            spriteDrawAt(self->marks, keys[key].x - 9, keys[key].y - 0xA, 0);
        }
    }
    if (self->keyboard != NULL && self->keyboard->done) {
        if (!self->cancelled) {
            textCopy(keyboardGetText(self->keyboard), gOwnName);
            saveGame();
        }
        if (self->keyboard != NULL) {
            objectKill(self->keyboard);
            self->keyboard = NULL;
        }
    }
    if (self->keyboard == NULL && !saveIsBusy()) {
        if (progressGetWizpigAmulet(gameProgress) < 4) {
            wishListReset(self);
            self->nextPage = 0x15;
            menuPagesTurn(self);
            self->nextShopPage = self->page = 0x19;
        } else {
            self->nextPage = 5;
            menuPagesTurn(self);
            self->nextShopPage = self->page = 0x19;
        }
    }
}

/* @implements main:02044050 ds namePageLeave */
void namePageLeave(NamePage *self)
{
    if (self->marks != NULL) {
        self->marks->release();
        self->marks = NULL;
    }
}

/* @implements main:02044070 ds soundMenuMove */
void soundMenuMove(void)
{
    soundPlaySimple(0x11D, FX_ONE, 3, 0);
}

/* @implements main:02044088 ds soundMenuChoose */
void soundMenuChoose(void)
{
    soundPlaySimple(0x11E, FX_ONE, 3, 0);
}

/* @implements main:020440A0 ds soundMenuBack */
void soundMenuBack(void)
{
    soundPlaySimple(6, FX_ONE, 3, 0);
}

/* @implements main:020440B4 ds soundMenuDenied */
void soundMenuDenied(void)
{
    soundPlaySimple(0x1B, FX_ONE, 3, 0);
}

/* @implements main:020440C8 ds soundMenuOpen */
void soundMenuOpen(void)
{
    soundPlaySimple(0x2C, FX_ONE, 3, 0);
}

/* @implements main:020440DC ds plateFrameForWidth
   The picture of the plate that fits behind a text of so many dots; there is a second row of them for other screens. */
s32 plateFrameForWidth(s32 width, BOOL second)
{
    if (width < 0x20) {
        if (second) {
            return 0x119C;
        }
        return 0x9C8;
    }
    if (width < 0x40) {
        if (second) {
            return 0x119D;
        }
        return 0x9C9;
    }
    if (width < 0x60) {
        if (second) {
            return 0x119E;
        }
        return 0x9CA;
    }
    if (width < 0x80) {
        if (second) {
            return 0x119F;
        }
        return 0x9CB;
    }
    if (width < 0xA0) {
        if (second) {
            return 0x11A0;
        }
        return 0x9CC;
    }
    if (second) {
        return 0x11A1;
    }
    return 0x9CD;
}

}
