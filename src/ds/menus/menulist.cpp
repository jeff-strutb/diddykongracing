/* menulist.cpp: the parts of the screens for a game with others: a list of up to four lines with a frame of four corners
   round the chosen one, a pair of arrows, and a text that is a button. */
#include "ds.h"
#include "nitro.h"
#include "frontscreen.h"

extern "C" {

extern const s16 menuBarPalettes[4];                    /* the palette of the bar for one to four lines */
extern const s16 menuBarCells[4];                       /* and its cell */
extern const u32 menuLineHeights[4];                    /* the height of a line */
extern const s32 menuLineOffsets[4][4];                 /* where the lines stand, for one to four of them */

s32 remainderS32(s32 a, s32 b);
void arrowPairSetActive(ArrowPair *self, BOOL active);
void textButtonSetTakesA(TextButton *self, BOOL on);

#define LINE_Y(item) (menuLineOffsets[(item)->count - 1][(item)->index])
#define LINE_HEIGHT(item) (menuLineHeights[(item)->count - 1])

/* @implements ov2:020F19A0 ds menuListItemInit
   text and icon may each be -1; the text OK gets a narrow field to touch */
MenuListItem *menuListItemInit(MenuListItem *self, s32 text, s32 icon, s32 palette, s32 index, s32 help)
{
    self->index = index;
    self->count = index + 1;
    self->help = help;
    if (text != -1) {
        s32 half;

        self->text = objectListMakeOwn(gObjects, 0x129, 4, 0x80000, LINE_Y(self) << 12, 0);
        menuLabelSetText(self->text, textGet(text, 0), 2, 1);
        half = 0x6E;
        if (text == 0xB76) {
            half = 0x19;
        }
        menuLabelSetAreaTo(self->text, 0x80 - half, LINE_Y(self) - LINE_HEIGHT(self) / 2, half + 0x80,
                      LINE_HEIGHT(self) / 2 + LINE_Y(self));
    } else {
        self->text = NULL;
    }
    if (self->text != NULL && icon != -1 && palette != -1) {
        self->icon = spriteListAdd(gSprites, icon, palette, 1);
        self->icon->moveTo(((self->text->sprite->width >> 1) + 0x90) << 12, (LINE_Y(self) - 2) << 12);
    } else {
        self->icon = NULL;
    }
    return self;
}

/* @implements ov2:020F1AA4 ds menuListItemDestroy */
MenuListItem *menuListItemDestroy(MenuListItem *self)
{
    menuLabelPointerRelease(&self->text);
    spriteRemoveIn(&self->icon);
    return self;
}

/* @implements ov2:020F1AB8 ds menuListItemShowIcon */
void menuListItemShowIcon(MenuListItem *self)
{
    if (self->icon != NULL) {
        spriteClearFlags(self->icon, SPRITE_HIDDEN);
    }
}

/* @implements ov2:020F1AC8 ds menuListItemHideIcon */
void menuListItemHideIcon(MenuListItem *self)
{
    if (self->icon != NULL) {
        spriteSetFlags(self->icon, SPRITE_HIDDEN);
    }
}

/* @implements ov2:020F1AD8 ds menuListItemSetCount
   the list has grown: the line moves to its new place */
void menuListItemSetCount(MenuListItem *self, s32 count)
{
    self->count = count;
    if (self->text != NULL) {
        placedSetPos(self->text, 0x80000, LINE_Y(self) << 12, 0);
        menuLabelPlace(self->text);
        menuLabelSetAreaTo(self->text, 0x12, LINE_Y(self) - LINE_HEIGHT(self) / 2, 0xEE,
                      LINE_HEIGHT(self) / 2 + LINE_Y(self));
    }
    if (self->icon != NULL) {
        self->icon->moveTo(((self->text->sprite->width >> 1) + 0x90) << 12, (LINE_Y(self) - 2) << 12);
    }
}

static inline void keyListenerInit(KeyListener *self)
{
    self->prev = NULL;
    self->next = NULL;
    self->pressed = 0;
    self->held = 0;
    self->mask = KEYS_ALL;
}

/* @implements ov2:020F1B6C ds menuListInit */
MenuList *menuListInit(MenuList *self, MpScreen *screen)
{
    keyListenerInit(&self->keys);
    self->count = 0;
    self->selected = 0;
    self->taken = -1;
    self->screen = screen;
    padAddUser(&gPad, &self->keys, 7);
    return self;
}

/* @implements ov2:020F1BA0 ds menuListDestroy */
MenuList *menuListDestroy(MenuList *self)
{
    padRemoveUser(&gPad, &self->keys);
    menuListClear(self);
    return self;
}

static inline void menuListShowHelp(MenuList *self)
{
    mpScreenSay(self->screen, self->items[self->selected]->help, -1, FALSE);
}

/* @implements ov2:020F1BBC ds menuListUpdate
   the pad and the pen choose a line, its help is shown, and the frame goes round it */
void menuListUpdate(MenuList *self, BOOL active)
{
    if (active) {
        padReadUser(&gPad, &self->keys);
        if (self->count > 1 && (self->keys.pressed & KEY_DOWN)) {
            self->selected = remainderS32(self->selected + 1, self->count);
            menuListShowHelp(self);
            soundPlaySimple(0x11D, FX_ONE, 3, 0);
        }
        if (self->count > 1 && (self->keys.pressed & KEY_UP)) {
            self->selected = remainderS32(self->selected + self->count - 1, self->count);
            menuListShowHelp(self);
            soundPlaySimple(0x11D, FX_ONE, 3, 0);
        }
        if (self->count != 0 && (self->keys.pressed & KEY_A)) {
            self->taken = self->selected;
        }
        for (s32 i = 0; i < self->count; i++) {
            if (menuButtonTakePress(self->items[i]->text)) {
                if (self->selected == i) {
                    self->taken = i;
                } else {
                    self->selected = i;
                    menuListShowHelp(self);
                    soundPlaySimple(0x11D, FX_ONE, 3, 0);
                }
            }
        }
        if (self->screen->boxes[self->screen->screen] == NULL && self->items[self->selected] != NULL) {
            mpScreenSay(self->screen, self->items[self->selected]->help, -1, FALSE);
        }
        if (self->count != 0) {
            s32 left, right, top, bottom;

            if (self->corners[0] == NULL) {
                for (s32 i = 0; i < 4; i++) {
                    self->corners[i] = spriteListAddAt(gSprites, 0x786, 0x788, 0x10, 0x10, 1);
                    spriteListSetOrder(gSprites, self->corners[i], 0x50, objGetPriority());
                }
                spriteSetFlags(self->corners[1], SPRITE_FLIP_X);
                spriteSetFlags(self->corners[2], SPRITE_FLIP_Y);
                spriteSetFlags(self->corners[3], SPRITE_FLIP_X | SPRITE_FLIP_Y);
            }
            objPaletteRotate(self->corners[0]->palette, 1, 0xF, 1, 1);
            left = 0x12;
            right = 0xEE;
            top = menuLineOffsets[self->count - 1][self->selected] - menuLineHeights[self->count - 1] / 2 - 3;
            bottom = menuLineHeights[self->count - 1] / 2 + menuLineOffsets[self->count - 1][self->selected];
            if (self->count == 1) {
                left = 0x6A;
                right = 0x96;
                bottom -= 1;
            } else if (self->count == 2) {
                bottom += 2;
            }
            self->corners[0]->moveTo(left << 12, top << 12);
            self->corners[1]->moveTo(right << 12, top << 12);
            self->corners[2]->moveTo(left << 12, bottom << 12);
            self->corners[3]->moveTo(right << 12, bottom << 12);
        }
    }
    if (self->count != 0) {
        placedSetPos(self->bar, 0x80000, (menuLineOffsets[self->count - 1][self->selected] - 2) << 12, 0);
        menuIconPlace(self->bar);
    }
}

/* @implements ov2:020F1DF0 ds menuListAdd
   one line more, if there is room; all others move, and the bar is made anew in the height that fits */
void menuListAdd(MenuList *self, s32 text, s32 help, s32 icon, s32 palette)
{
    Sprite *bar;

    if (self->count < 4) {
        MenuListItem *item = (MenuListItem *) objectNew(sizeof(MenuListItem));

        if (item != NULL) {
            item = menuListItemInit(item, text, icon, palette, self->count, help);
        }
        self->items[self->count] = item;
        for (s32 i = 0; i < self->count; i++) {
            menuListItemSetCount(self->items[i], self->count + 1);
        }
        self->count++;
    }
    menuIconPointerRelease(&self->bar);
    self->bar = objectListMakeOwn(gObjects, 0x127, 4, 0, 0, 0);
    menuIconSetPicture(self->bar, menuBarCells[self->count - 1], menuBarPalettes[self->count - 1], 1);
    bar = self->bar->sprite;
    spriteListSetOrder(gSprites, bar, 0x96, objGetPriority());
}

static inline void menuListItemDelete(MenuListItem **items, s32 i)
{
    if (items != NULL) {
        MenuListItem *item = items[i];

        if (item != NULL) {
            menuListItemDestroy(item);
            objectFree(item);
        }
        items[i] = NULL;
    }
}

/* @implements ov2:020F1EA4 ds menuListClear */
void menuListClear(MenuList *self)
{
    for (s32 i = 0; i < self->count; i++) {
        menuListItemDelete(self->items, i);
    }
    if (self->bar != NULL) {
        spriteSetFlags(self->bar->sprite, SPRITE_HIDDEN);
        menuIconPointerRelease(&self->bar);
    }
    self->count = 0;
    self->selected = 0;
    for (s32 i = 0; i < 4; i++) {
        spriteRemoveIn(&self->corners[i]);
    }
}

/* @implements ov2:020F1F10 ds menuListItem */
MenuListItem *menuListItem(MenuList *self, s32 i)
{
    return self->items[i];
}

/* @implements ov2:020F1F18 ds menuListSelect */
void menuListSelect(MenuList *self, s32 i)
{
    self->selected = i;
}

/* @implements ov2:020F1F1C ds menuListTake
   the line that was pressed since the last call, or -1 */
s32 menuListTake(MenuList *self)
{
    s32 taken = self->taken;

    self->taken = -1;
    return taken;
}

/* @implements ov2:020F1F28 ds arrowPairInit
   the left one at x and y, the right one "gap" further on */
ArrowPair *arrowPairInit(ArrowPair *self, s32 x, s32 y, s32 gap)
{
    self->left = objectListMakeOwn(gObjects, 0x127, 4, (x + 0xE) << 12, (y + 0x18) << 12, 0);
    menuIconSetPicture(self->left, 0xF89, 0xF88, 1);
    menuIconPlace(self->left);
    menuIconSetAreaTo(self->left, x, y, x + 0x20, y + 0x30);
    self->right = objectListMakeOwn(gObjects, 0x127, 4, (x + gap + 0x10) << 12, (y + 0x18) << 12, 0);
    menuIconSetPicture(self->right, 0xF89, 0xF88, 1);
    spriteSetFlags(self->right->sprite, SPRITE_FLIP_X);
    menuIconPlace(self->right);
    menuIconSetAreaTo(self->right, x + gap, y, x + gap + 0x20, y + 0x30);
    self->leftOn = 1;
    self->rightOn = 1;
    arrowPairSetActive(self, FALSE);
    return self;
}

/* @implements ov2:020F1FE8 ds arrowPairDestroy */
ArrowPair *arrowPairDestroy(ArrowPair *self)
{
    menuIconPointerRelease(&self->left);
    menuIconPointerRelease(&self->right);
    return self;
}

/* @implements ov2:020F2000 ds arrowPairUpdate
   notes which arrow the pad or the pen pressed; it stays lit for three frames */
void arrowPairUpdate(ArrowPair *self)
{
    self->leftTime--;
    self->rightTime--;
    if (self->active ? self->leftTime > 0 : self->leftTime <= 0) {
        spriteSetFrame(self->left->sprite, 0);
    } else {
        spriteSetFrame(self->left->sprite, 1);
    }
    if (self->active ? self->rightTime > 0 : self->rightTime <= 0) {
        spriteSetFrame(self->right->sprite, 0);
    } else {
        spriteSetFrame(self->right->sprite, 1);
    }
    if (((gPad.pressed & KEY_LEFT) && self->active && self->leftOn)
        || (menuButtonTakePress(self->left) && self->leftOn)) {
        self->leftPressed = 1;
        self->leftTime = 3;
    } else if (((gPad.pressed & KEY_RIGHT) && self->active && self->rightOn)
               || (menuButtonTakePress(self->right) && self->rightOn)) {
        self->rightPressed = 1;
        self->rightTime = 3;
    }
}

/* @implements ov2:020F20E8 ds arrowPairSetActive
   whether the pad works on it */
void arrowPairSetActive(ArrowPair *self, BOOL active)
{
    self->active = active;
}

/* @implements ov2:020F20EC ds arrowPairShowLeft */
void arrowPairShowLeft(ArrowPair *self, BOOL on)
{
    self->leftOn = on;
    if (on) {
        spriteClearFlags(self->left->sprite, SPRITE_HIDDEN);
    } else {
        spriteSetFlags(self->left->sprite, SPRITE_HIDDEN);
    }
}

/* @implements ov2:020F2110 ds arrowPairShowRight */
void arrowPairShowRight(ArrowPair *self, BOOL on)
{
    self->rightOn = on;
    if (on) {
        spriteClearFlags(self->right->sprite, SPRITE_HIDDEN);
    } else {
        spriteSetFlags(self->right->sprite, SPRITE_HIDDEN);
    }
}

/* @implements ov2:020F2134 ds arrowPairTakeLeft */
BOOL arrowPairTakeLeft(ArrowPair *self)
{
    u8 pressed = self->leftPressed;

    self->leftPressed = 0;
    return pressed;
}

/* @implements ov2:020F2140 ds arrowPairTakeRight */
BOOL arrowPairTakeRight(ArrowPair *self)
{
    u8 pressed = self->rightPressed;

    self->rightPressed = 0;
    return pressed;
}

/* @implements ov2:020F214C ds textButtonInit
   x and y are its middle; the field to touch is 20 high */
TextButton *textButtonInit(TextButton *self, s32 x, s32 y, const u16 *text, s32 width)
{
    self->text = spriteListAddText(gSprites, text, 2, 1);
    textSpriteCentreAt(self->text, x, y);
    spriteSetPriority(self->text, 0);
    self->widget = objectListMakeOwn(gObjects, 0x127, 4, x << 12, y << 12, 0);
    menuIconSetAreaTo(self->widget, x - (width >> 1) + 4, y - 10, x + (width >> 1) + 4, y + 10);
    textButtonSetTakesA(self, FALSE);
    return self;
}

/* @implements ov2:020F21C4 ds textButtonDestroy */
TextButton *textButtonDestroy(TextButton *self)
{
    textSymbolRemove(&self->text);
    menuIconPointerRelease(&self->widget);
    return self;
}

/* @implements ov2:020F21D8 ds textButtonDelete
   of the one a pointer names; the pointer is cleared */
void textButtonDelete(TextButton **p)
{
    TextButton *button = *p;

    if (button != NULL) {
        if (button != NULL) {
            textButtonDestroy(button);
            objectFree(button);
        }
        *p = NULL;
    }
}

/* @implements ov2:020F21F8 ds textButtonSetTakesA */
void textButtonSetTakesA(TextButton *self, BOOL on)
{
    self->takesA = on;
}

/* @implements ov2:020F21FC ds textButtonIsPressed */
BOOL textButtonIsPressed(TextButton *self)
{
    if (menuButtonTakePress(self->widget) || (self->takesA && (gPad.pressed & KEY_A))) {
        return TRUE;
    }
    return FALSE;
}

/* @implements ov2:020F2228 ds textButtonShow */
void textButtonShow(TextButton *self, BOOL on)
{
    if (on) {
        spriteClearFlags(self->text, SPRITE_HIDDEN);
    } else {
        spriteSetFlags(self->text, SPRITE_HIDDEN);
    }
}

}
