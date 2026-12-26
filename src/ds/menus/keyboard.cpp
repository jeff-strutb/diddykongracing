/* keyboard.cpp: the keyboard on the lower screen: four rows of letters and three buttons (delete, space, enter), used
   with the pen or with a cursor. Places which are not filled yet are shown as strokes. */
#include "ds.h"
#include "nitro.h"
#include "keyboard.h"

extern "C" {

extern u8 vtKeyboard[];
extern const ActorState keyboardStateType, keyboardStateClose, keyboardStateOpen;
extern const KeyboardButton keyboardButtons[3];
extern const KeyboardLetter keyboardLetters[KEYBOARD_LETTERS];

void keyboardErase(Keyboard *self);
void keyboardSpace(Keyboard *self);
void keyboardUseEnter(Keyboard *self);
void keyboardType(Keyboard *self, u16 letter);
void keyboardDrawPlates(Keyboard *self);

static inline void keyboardFreeSprites(Keyboard *self)
{
    for (s32 i = 0; i < 64; i++) {
        SPRITE_DROP(self->letterTexts[i])
    }
    for (s32 i = 0; i < 3; i++) {
        SPRITE_DROP(self->buttonTexts[i])
    }
    SPRITE_DROP(self->letterPlate)
    SPRITE_DROP(self->buttonPlate)
}

static inline void keyboardDropSprites(Keyboard *self)
{
    s32 i;

    for (i = 0; i < 64; i++) {
        SPRITE_DROP(self->letterTexts[i])
    }
    for (i = 0; i < 3; i++) {
        SPRITE_DROP(self->buttonTexts[i])
    }
    SPRITE_DROP(self->letterPlate)
    SPRITE_DROP(self->buttonPlate)
}

/* a text was put with its corner on the place; now its middle comes there */
static inline void keyboardCentre(Sprite *sprite)
{
    spritePlace(sprite, (sprite->x >> 12) - (sprite->width >> 1), (sprite->y >> 12) - (sprite->height >> 1) + 1);
}

/* @implements main:0204DD5C ds keyboardDestroy */
Keyboard *keyboardDestroy(Keyboard *self)
{
    *(void **) self = vtKeyboard;
    keyboardFreeSprites(self);
    SPRITE_DROP(self->textSprite)
    padRemoveUser(&gPad, &self->keys);
    objectDestroy2(self);
    return self;
}

/* @implements main:0204DE10 ds keyboardDelete */
Keyboard *keyboardDelete(Keyboard *self)
{
    *(void **) self = vtKeyboard;
    keyboardFreeSprites(self);
    SPRITE_DROP(self->textSprite)
    padRemoveUser(&gPad, &self->keys);
    objectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:0204DECC ds keyboardStart */
void keyboardStart(Keyboard *self)
{
    self->closing = FALSE;
    padAddUser(&gPad, &self->keys, 4);
    self->keys.mask = 0x2FFD;
    s32 i;
    for (i = 0; i < 64; i++) {
        self->letterTexts[i] = NULL;
    }
    for (i = 0; i < 3; i++) {
        self->buttonTexts[i] = NULL;
    }
    keyboardSetLayout(self, 5, 0x22, 0x18, keyboardLetters, keyboardButtons);
    self->textSprite = NULL;
    self->done = FALSE;
    self->cursor = 0;
    objectSetState(self, keyboardStateOpen);
}

/* @implements main:0204DF60 ds keyboardUpdate */
void keyboardUpdate(Keyboard *self)
{
    (self->*self->state)();
}

/* @implements main:0204DF80 ds keyboardPutLetters */
void keyboardPutLetters(Keyboard *self)
{
    for (s32 i = 0; i < 3; i++) {
        const KeyboardButton *button = &self->buttons[i];
        Sprite *sprite;

        SPRITE_DROP(self->buttonTexts[i])
        sprite = spriteListAddTextAt(gSprites, textGet(button->text, 0), 2, button->x, button->y, 1);
        sprite->finish();
        spriteSetPriority(sprite, 0);
        keyboardCentre(sprite);
        self->buttonTexts[i] = sprite;
    }
    for (u32 i = 0; i < KEYBOARD_LETTERS; i++) {
        const KeyboardLetter *letter = &self->letters[i];
        Sprite *sprite;

        SPRITE_DROP(self->letterTexts[i])
        sprite = spriteListAddTextAt(gSprites, &letter->letter, 2, letter->x, letter->y, 1);
        sprite->finish();
        spriteSetPriority(sprite, 0);
        keyboardCentre(sprite);
        self->letterTexts[i] = sprite;
    }
}

/* @implements main:0204E098 ds keyboardSetText */
void keyboardSetText(Keyboard *self, const u16 *text)
{
    u16 shown[12];
    s32 length;

    textCopy(text, self->text);
    textCopy(text, shown);
    length = textLength(shown);
    while (length < KEYBOARD_MOST) {
        shown[length++] = '-';
    }
    shown[length] = 0;
    SPRITE_DROP(self->textSprite)
    self->textSprite = spriteListAddTextAt(gSprites, shown, self->font, 0, 0, 1);
    textSpriteCentreAt(self->textSprite, 0x80, self->textY + 8);
    self->textSprite->finish();
}

/* @implements main:0204E12C ds keyboardDrawPlates
   the plates stand under the first letter and the first button; here they are drawn under the others */
void keyboardDrawPlates(Keyboard *self)
{
    for (s32 i = 1; i < 3; i++) {
        spriteDrawAt(self->buttonPlate, self->buttons[i].x, self->buttons[i].y, 0);
    }
    for (u32 i = 1; i < KEYBOARD_LETTERS; i++) {
        spriteDrawAt(self->letterPlate, self->letters[i].x, self->letters[i].y, 0);
    }
}

/* @implements main:0204E17C ds keyboardTouch */
void keyboardTouch(Keyboard *self)
{
    s32 x;
    s32 y;
    s32 found = FALSE;

    touchGetPlace(&x, &y);
    for (s32 i = 0; i < 3; i++) {
        const KeyboardButton *button = &self->buttons[i];

        if (x > button->x - 32 && x < button->x + 32 && y > button->y - 12 && y < button->y + 10) {
            found = TRUE;
            switch (i) {
            case 2:
                keyboardUseEnter(self);
                self->cursor = KEY_ENTER;
                break;
            case 0:
                keyboardErase(self);
                self->cursor = KEY_ERASE;
                break;
            case 1:
                keyboardSpace(self);
                self->cursor = KEY_SPACE;
                break;
            }
        }
    }
    if (!found) {
        u16 letter = 0;

        for (u32 i = 0; i < KEYBOARD_LETTERS; i++) {
            const KeyboardLetter *place = &self->letters[i];

            if (x > place->x - 13 && x < place->x + 14 && y > place->y - 12 && y < place->y + 10) {
                letter = place->letter;
                self->cursor = i;
            }
        }
        if (letter != 0) {
            keyboardType(self, letter);
            soundMenuMove();
        }
    }
}

/* @implements main:0204E25C ds keyboardErase */
void keyboardErase(Keyboard *self)
{
    u16 text[30];

    if (self->textSprite != NULL) {
        textCopy(self->text, text);
        if (textLength(text) != 0) {
            text[textLength(text) - 1] = 0;
            keyboardSetText(self, text);
            soundMenuBack();
        } else {
            soundMenuDenied();
        }
    } else {
        soundMenuDenied();
    }
}

/* @implements main:0204E2B0 ds keyboardSpace
   not as the first letter */
void keyboardSpace(Keyboard *self)
{
    if (self->text[0] == 0) {
        soundMenuDenied();
        return;
    }
    keyboardType(self, ' ');
    soundMenuMove();
}

/* @implements main:0204E2D0 ds keyboardUseEnter */
void keyboardUseEnter(Keyboard *self)
{
    if (self->text[0] == 0) {
        soundMenuDenied();
        return;
    }
    keyboardEnter(self);
    soundMenuOpen();
}

/* @implements main:0204E2EC ds keyboardEnter */
void keyboardEnter(Keyboard *self)
{
    if (!self->closing) {
        self->keys.mask = 0;
        objectSetState(self, keyboardStateClose);
    }
}

/* @implements main:0204E310 ds keyboardType */
void keyboardType(Keyboard *self, u16 letter)
{
    u16 text[30];
    s32 length;

    if (self->textSprite == NULL) {
        length = 0;
    } else {
        textCopy(self->text, text);
        length = textLength(text);
    }
    if (length < KEYBOARD_MOST) {
        text[length++] = letter;
        text[length] = 0;
        keyboardSetText(self, text);
    } else {
        soundMenuDenied();
    }
}

/* @implements main:0204E35C ds keyboardOpen */
void keyboardOpen(Keyboard *self)
{
    struct GameMode *mode = gScene;

    if (objectIsNewState(self)) {
        if (!self->embedded) {
            self->oldBackground = gMainBack->screen;
            bgSetClear(gMainBack);
            bgSetLoadNumber(gMainBack, 0x50, 1);
            bgSetScroll(gMainBack, 0, 0);
            bgSetFlush(gMainBack);
        }
        keyboardPutLetters(self);
        if (!self->embedded) {
            self->letterPlate = spriteListAddAt(gSprites, 0x9FA, 0x9C7, self->letters[0].x, self->letters[0].y, 1);
            spriteSetPriority(self->letterPlate, 1);
            self->buttonPlate = spriteListAddAt(gSprites, 0x9FB, 0x9C7, self->buttons[0].x, self->buttons[0].y, 1);
            spriteSetPriority(self->buttonPlate, 1);
        }
        if (self->textSprite == NULL) {
            u16 empty = 0;

            keyboardSetText(self, &empty);
        }
        gameSceneFadeInSub(mode, 0);
    }
    if (!self->embedded) {
        keyboardDrawPlates(self);
    }
    gameSceneFade(mode);
    if (!gameSceneIsFading(mode)) {
        objectSetState(self, keyboardStateType);
    }
}

/* @implements main:0204E474 ds keyboardControl */
void keyboardControl(Keyboard *self)
{
    s32 key;

    if (touchIsPressed()) {
        keyboardTouch(self);
    }
    padReadUser(&gPad, &self->keys);
    key = self->cursor;
    if (keyRepeatUpdate(&self->up, (self->keys.held & KEY_UP) ? TRUE : FALSE, 2)) {
        if (key > 9) {
            if (key <= 19) {
                key -= 10;
            } else if (key <= 28) {
                key -= 9;
            } else if (key <= 35) {
                key -= 8;
            } else if (key == KEY_ERASE) {
                key = 29;
            } else if (key == KEY_SPACE) {
                key = 32;
            } else if (key == KEY_ENTER) {
                key = 35;
            }
        }
        soundMenuMove();
    } else if (keyRepeatUpdate(&self->down, (self->keys.held & KEY_DOWN) ? TRUE : FALSE, 2)) {
        if (key <= 9) {
            key += 10;
        } else if (key == 10) {
            key += 10;
        } else if (key <= 19) {
            key += 9;
        } else if (key == 20) {
            key = 29;
        } else if (key == 28) {
            key = 35;
        } else if (key <= 28) {
            key += 8;
        } else if (key == 29 || key == 30) {
            key = KEY_ERASE;
        } else if (key >= 31 && key <= 33) {
            key = KEY_SPACE;
        } else if (key == 34 || key == 35) {
            key = KEY_ENTER;
        }
        soundMenuMove();
    } else if (keyRepeatUpdate(&self->left, (self->keys.held & KEY_LEFT) ? TRUE : FALSE, 2)) {
        if (key != 0 && key != 10 && key != 20 && key != 29 && key != KEY_ERASE) {
            key--;
        }
        soundMenuMove();
    } else if (keyRepeatUpdate(&self->right, (self->keys.held & KEY_RIGHT) ? TRUE : FALSE, 2)) {
        if (key != 9 && key != 19 && key != 28 && key != 35 && key != KEY_ENTER) {
            key++;
        }
        soundMenuMove();
    } else if (self->keys.pressed & KEY_A) {
        if (key == KEY_ERASE) {
            keyboardErase(self);
        } else if (key == KEY_ENTER) {
            keyboardUseEnter(self);
        } else if (key == KEY_SPACE) {
            keyboardSpace(self);
        } else {
            keyboardType(self, self->letters[key].letter);
            soundMenuMove();
        }
    }
    self->cursor = key;
    if (!self->embedded) {
        keyboardDrawPlates(self);
    }
}

/* @implements main:0204E63C ds keyboardClose */
void keyboardClose(Keyboard *self)
{
    struct GameMode *mode = gScene;

    if (!self->embedded) {
        if (objectIsNewState(self)) {
            gameSceneFadeOutSub(mode, 0);
        }
        if (self->buttonPlate != NULL) {
            keyboardDrawPlates(self);
        }
        gameSceneFade(mode);
    }
    self->closing = TRUE;
    if (self->embedded || !gameSceneIsFading(mode)) {
        keyboardDropSprites(self);
        if (!self->embedded) {
            bgSetClear(gMainBack);
            bgSetLoadNumber(gMainBack, self->oldBackground, 1);
            bgSetScroll(gMainBack, 0, 0);
            bgSetFlush(gMainBack);
        }
        self->done = TRUE;
    }
}

/* @implements main:0204E750 ds keyboardSetText2 */
void keyboardSetText2(Keyboard *self, const u16 *text)
{
    keyboardSetText(self, text);
}

/* @implements main:0204E758 ds keyboardGetText */
u16 *keyboardGetText(Keyboard *self)
{
    return self->text;
}

/* @implements main:0204E760 ds keyboardSetLayout */
void keyboardSetLayout(Keyboard *self, s32 font, s32 spare, s32 textY, const KeyboardLetter *letters,
                       const KeyboardButton *buttons)
{
    self->font = font;
    self->spare1E0 = spare;
    self->textY = textY;
    self->letters = letters;
    self->buttons = buttons;
}

}
