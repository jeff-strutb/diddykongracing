/* picturemenu.cpp: the small menu that asks what to do with an icon or a billboard: the picture at the top, below it
   Edit, Erase and Set as Favorite, those of them that are allowed. The boxes slide in from both sides by turns. The two
   functions before it belong to the list of the icons. */
#include "ds.h"
#include "nitro.h"
#include "wishshop.h"

#define MENU_CLOSED 0
#define MENU_OPEN 1
#define MENU_COMES 2
#define MENU_GOES 3
#define ROW_HEIGHT 0x23
#define SCREEN_MIDDLE 0x80
#define ARROW_GAP 0x16                          /* between the box and the arrow beside it */

typedef struct { u16 width; s16 frame; } BoxFrame;

extern "C" {
extern const s16 pictureMenuTexts[4];             /* messages of the rows, by PICTURE_... */
extern const BoxFrame pictureMenuBoxes[6];        /* boxes by the width they take */
extern u8 gPad[];                         /* those who listen to the buttons */

fx32 fxStep(fx32 now, fx32 to, fx32 step);
void textSpriteCentreAt(Sprite *self, s32 x, s32 y);
void spriteDrawAt(Sprite *self, s32 x, s32 y, s32 corner);
void *keyRepeatInit(KeyRepeat *self);
BOOL keyRepeatUpdate(KeyRepeat *self, BOOL held, s32 step);
void padAddUser(void *listeners, KeyListener *self, s32 priority);
void padRemoveUser(void *listeners, KeyListener *self);
BOOL padHasUser(void *listeners, KeyListener *self);
void padReadUser(void *listeners, KeyListener *self);

void pictureMenuClose(PictureMenu *self);

/* @implements ov7:02107F84 ds iconListCursorKind
   Which cursor the list shows: 1 the mark of a place in the player's own icons when there is one, -1 none. */
s32 iconListCursorKind(PictureList *self)
{
    switch (self->section) {
    case 0:
        if (self->cursor->shown)
            return 1;
        return -1;
    case 1:
        return -1;
    default:
        return -1;
    }
}

/* @implements ov7:02107FB4 ds iconListEmptyKind
   The other one: 0 in the section of the game's icons, else -1. */
s32 iconListEmptyKind(PictureList *self)
{
    switch (self->section) {
    case 0:
        return -1;
    case 1:
        return 0;
    default:
        return -1;
    }
}

/* @implements ov7:02107FD4 ds pictureMenuKeysInit
   Sets a listener up: it wants all buttons. */
void pictureMenuKeysInit(KeyListener *self)
{
    self->prev = NULL;
    self->next = NULL;
    self->pressed = 0;
    self->held = 0;
    self->mask = 0x2FFF;
}

/* The arrow stands behind the box of the row chosen. */
static inline void placeArrow(PictureMenu *self)
{
    self->arrow->moveTo((self->rows[self->chosen].x + (self->rows[self->chosen].width + ARROW_GAP)) << 12,
        self->rows[self->chosen].y << 12);
}

/* The picture and its frame come down from above. */
static inline void placePicture(PictureMenu *self, s32 away)
{
    self->picture->moveTo(self->pictureX << 12, (self->pictureY - away) << 12);
    self->pictureFrame->moveTo(self->pictureX << 12, (self->pictureY - away) << 12);
}

#pragma optimize_for_size on

/* @implements ov7:02107FE8 ds pictureMenuInit
   Makes the menu with the rows whose bit is set in choices, in boxes as wide as their texts need, and with the picture;
   kind 1 shows a billboard, at half its size. The game clears the rows with four places although there are three. */
PictureMenu *pictureMenuInit(PictureMenu *self, u32 choices, void *image, s32 kind)
{
    pictureMenuKeysInit(&self->keys);
    keyRepeatInit(&self->up);
    keyRepeatInit(&self->down);
    MI_CpuFill8(self->rows, 0, 4 * sizeof(PictureMenuRow));
    self->count = 0;
    for (s32 i = PICTURE_EDIT; i < PICTURE_FAVOURITE + 1; i++) {
        if (!(choices & (1 << i)))
            continue;
        self->rows[self->count].id = i;
        self->rows[self->count].x = SCREEN_MIDDLE;
        self->rows[self->count].y = 0;
        self->rows[self->count].side = self->count & 1 ? 1 : -1;
        s32 text = pictureMenuTexts[i];
        s32 width = textWidth(textGet(text, 0), 2);
        self->rows[self->count].width = 0x20;
        s32 frame = 0x9C8;
        for (s32 j = 1; j < sizeof(pictureMenuBoxes) / sizeof(pictureMenuBoxes[0]); j++) {
            if (width + 0x28 < pictureMenuBoxes[j].width)
                break;
            frame = pictureMenuBoxes[j].frame;
            self->rows[self->count].width = pictureMenuBoxes[j].width;
        }
        self->rows[self->count].width >>= 1;
        self->rows[self->count].frame = spriteListAddAt(gSprites, frame, 0x9C7, 0, 0, 1);
        self->rows[self->count].text = spriteListAddTextAt(gSprites, textGet(text, 0), 2, 0, 0, 1);
        self->count++;
    }
    fx32 scale = 0;
    switch (kind) {
    case 0:
        scale = FX_ONE;
        break;
    case 1:
        scale = FX_ONE / 2;
        break;
    }
    s32 row, firstY, top;
    row = 0;
    top = (0xC0 - (self->count * ROW_HEIGHT + 0x30)) >> 1;
    firstY = top + 0x43;
    for (; row < self->count; row++)
        self->rows[row].y = firstY + row * ROW_HEIGHT;
    self->pictureX = SCREEN_MIDDLE;
    self->pictureY = top + 0x18;
    self->picture = spriteListAddFile(gSprites, image, 0x61E, self->pictureX, self->pictureY, 1);
    spriteSetFlags(self->picture, 0x400000);
    spriteSetSize(self->picture, scale, scale, 0);
    self->pictureFrame = spriteListAddAt(gSprites, 0x10F7, 0x10F5, self->pictureX, self->pictureY, 1);
    spriteSetSize(self->pictureFrame, FX_ONE / 2, FX_ONE / 2, 0);
    self->done = FALSE;
    self->state = MENU_COMES;
    self->nextState = MENU_COMES;
    self->slide = FX_ONE;
    self->chosen = 0;
    self->cancelled = FALSE;
    return self;
}

/* @implements ov7:02108260 ds pictureMenuDestroy
   Stops listening to the buttons and takes the sprites away. */
PictureMenu *pictureMenuDestroy(PictureMenu *self)
{
    if (padHasUser(gPad, &self->keys))
        padRemoveUser(gPad, &self->keys);
    if (self->arrow)
        self->arrow->destroy();
    if (self->picture)
        self->picture->destroy();
    if (self->pictureFrame)
        self->pictureFrame->destroy();
    for (s32 i = 0; i < self->count; i++) {
        if (self->rows[i].text) {
            self->rows[i].text->destroy();
            self->rows[i].frame->destroy();
        }
    }
    return self;
}

/* @implements ov7:021082DC ds pictureMenuUpdate
   A frame of the menu: the boxes come in, a row is chosen with the pen or the buttons, the boxes go out. Returns true
   once the choice is made. */
BOOL pictureMenuUpdate(PictureMenu *self, s32 x, s32 y)
{
    if (self->nextState != self->state)
        self->state = self->nextState;
    switch (self->state) {
    case MENU_CLOSED:
        break;
    case MENU_COMES: {
        self->slide = fxStep(self->slide, 0, 0x333);
        s32 away = FX_MulFunc(self->slide, 0x100000) >> 12;
        for (s32 i = 0; i < self->count; i++) {
            textSpriteCentreAt(self->rows[i].text, self->rows[i].x + away * self->rows[i].side, self->rows[i].y + 2);
            self->rows[i].frame->moveTo((self->rows[i].x + away * self->rows[i].side) << 12, self->rows[i].y << 12);
            placePicture(self, away);
        }
        if (self->slide == 0) {
            self->nextState = MENU_OPEN;
            self->arrow = spriteListAdd(gSprites, 0xD0C, 0xD0A, 1);
            placeArrow(self);
            padAddUser(gPad, &self->keys, 7);
        }
        break;
    }
    case MENU_OPEN: {
        padReadUser(gPad, &self->keys);
        BOOL up = keyRepeatUpdate(&self->up, self->keys.held & KEY_UP ? TRUE : FALSE, 2);
        BOOL down = keyRepeatUpdate(&self->down, self->keys.held & KEY_DOWN ? TRUE : FALSE, 2);
        BOOL taken = FALSE;
        if (touchIsPressed()) {
            for (s32 i = 0; i < self->count; i++) {
                if (isNearMiddle(x, y, self->rows[i].x, self->rows[i].y, self->rows[i].width, 0x10)) {
                    if (i == self->chosen) {
                        taken = TRUE;
                    } else {
                        soundMenuMove();
                        self->arrow->moveTo((self->rows[i].x + (self->rows[i].width + ARROW_GAP)) << 12,
                            self->rows[i].y << 12);
                    }
                    self->chosen = i;
                }
            }
        } else if (up) {
            if (self->chosen > 0) {
                self->chosen--;
                placeArrow(self);
                soundMenuMove();
            }
        } else if (down) {
            if (self->chosen < self->count - 1) {
                soundMenuMove();
                self->chosen++;
                placeArrow(self);
            }
        } else if (self->keys.pressed & KEY_A) {
            taken = TRUE;
        }
        if (taken) {
            soundMenuChoose();
            pictureMenuClose(self);
            padRemoveUser(gPad, &self->keys);
        }
        if (self->arrow) {
            spriteDrawAt(self->arrow, SCREEN_MIDDLE - (self->rows[self->chosen].width + ARROW_GAP),
                self->rows[self->chosen].y, 1);
        }
        break;
    }
    case MENU_GOES: {
        self->slide = fxStep(self->slide, FX_ONE, 0x333);
        s32 away = FX_MulFunc(self->slide, 0x100000) >> 12;
        for (s32 i = 0; i < self->count; i++) {
            textSpriteCentreAt(self->rows[i].text, SCREEN_MIDDLE - away * self->rows[i].side, self->rows[i].y + 2);
            self->rows[i].frame->moveTo((self->rows[i].x - away * self->rows[i].side) << 12, self->rows[i].y << 12);
            placePicture(self, away);
        }
        if (self->slide == FX_ONE)
            self->nextState = MENU_CLOSED;
        break;
    }
    }
    return self->done;
}

#pragma optimize_for_size off

/* @implements ov7:02108678 ds pictureMenuClose
   Ends the choice: the arrow goes and the boxes slide out. */
void pictureMenuClose(PictureMenu *self)
{
    if (!self->done) {
        self->nextState = MENU_GOES;
        self->done = TRUE;
        if (self->arrow) {
            self->arrow->destroy();
            self->arrow = NULL;
        }
    }
}

/* @implements ov7:021086A8 ds pictureMenuCancel
   Closes the menu without a choice. */
void pictureMenuCancel(PictureMenu *self)
{
    pictureMenuClose(self);
    self->cancelled = TRUE;
}

/* @implements ov7:021086B8 ds pictureMenuAnswer
   The row chosen, PICTURE_..., or 0 when the menu was left. */
s32 pictureMenuAnswer(PictureMenu *self)
{
    if (self->cancelled == TRUE)
        return 0;
    return self->rows[self->chosen].id;
}
}
