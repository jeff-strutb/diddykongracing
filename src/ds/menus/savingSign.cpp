/* savingSign.cpp: the text on the screen that says that the game is being saved. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "game.h"

#define TEXT_SAVING 0xCC7

extern void *gSprites;                        /* the texts on the screen */

void spriteListSetOrder(void *texts, SignSprite *text, s32 a, s32 b);
SignSprite *spriteListAddText(void *texts, u16 *text, s32 a, s32 screen);
void textSpriteCentreAt(SignSprite *text, s32 x, s32 y);
u16 *textGet(s32 text, s32 a);
BOOL saveIsBusy(void);

void savingSignReset(SavingSign *self);

/* @implements main:02040FD4 ds savingSignInit */
SavingSign *savingSignInit(SavingSign *self) {
    savingSignReset(self);
    return self;
}

/* @implements main:02040FE0 ds savingSignDestroy */
SavingSign *savingSignDestroy(SavingSign *self) {
    if (self->sprite) {
        self->sprite->free();
        self->sprite = NULL;
    }
    return self;
}

/* @implements main:02040FF8 ds savingSignUpdate */
void savingSignUpdate(SavingSign *self, s32 screen) {
    if (saveIsBusy() && !self->sprite) {
        self->sprite = spriteListAddText(gSprites, textGet(TEXT_SAVING, 0), 0, screen);
        textSpriteCentreAt(self->sprite, self->x, self->y);
        spriteListSetOrder(gSprites, self->sprite, 0, 0);
    } else if (!saveIsBusy() && self->sprite) {
        self->sprite->free();
        self->sprite = NULL;
    }
}

/* @implements main:02041060 ds savingSignSetPos */
void savingSignSetPos(SavingSign *self, s32 x, s32 y) {
    self->x = x;
    self->y = y;
}

/* @implements main:02041068 ds savingSignReset
   the sprite went with the scene */
void savingSignReset(SavingSign *self) {
    self->sprite = NULL;
    self->x = 0x80;
    self->y = 0xAF;
}

}
