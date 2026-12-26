/* cornerbutton.cpp: the button that slides in at the upper right corner of the lower screen, waits for the pen and
   slides out again. Its owner looks at "pressed" and "gone". */
#include "ds.h"
#include "nitro.h"
#include "menuparts.h"


struct CornerButton : Actor {
    SpriteGroup sprites;                        /* 48 */
    Sprite *sprite;                             /* 54 */
    u8 pressed;                                 /* 58 */
    u8 gone;                                    /* 59 */
    u8 pad5A[2];
};

#define BUTTON_X 0xF2
#define BUTTON_HIDDEN_Y (-16)
#define BUTTON_Y 14

extern "C" {

extern u8 vtCornerButton[];
extern const ActorState cornerButtonStateOut, cornerButtonStateWait, cornerButtonStateIn;

/* @implements main:0204AADC ds cornerButtonInit */
CornerButton *cornerButtonInit(CornerButton *self)
{
    objectInit(self);
    *(void **) self = vtCornerButton;
    spriteListInit(&self->sprites);
    self->pressed = FALSE;
    self->gone = FALSE;
    return self;
}

/* @implements main:0204AB08 ds cornerButtonDestroy */
CornerButton *cornerButtonDestroy(CornerButton *self)
{
    *(void **) self = vtCornerButton;
    spriteListRemoveAll(&self->sprites, 1);
    spriteListDestroy(&self->sprites);
    objectDestroy2(self);
    return self;
}

/* @implements main:0204AB30 ds cornerButtonDelete */
CornerButton *cornerButtonDelete(CornerButton *self)
{
    *(void **) self = vtCornerButton;
    spriteListRemoveAll(&self->sprites, 1);
    spriteListDestroy(&self->sprites);
    objectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:0204AB60 ds cornerButtonStart */
void cornerButtonStart(CornerButton *self)
{
    self->sprite = NULL;
    objectSetState(self, cornerButtonStateIn);
}

/* @implements main:0204AB74 ds cornerButtonUpdate */
void cornerButtonUpdate(CornerButton *self)
{
    (self->*self->state)();
    spriteListDraw(&self->sprites);
}

/* @implements main:0204ABA0 ds cornerButtonSlideIn */
void cornerButtonSlideIn(CornerButton *self)
{
    if (objectIsNewState(self)) {
        if (self->sprite == NULL) {
            self->sprite = spriteListAddAt(&self->sprites, 0x14A, 0x149, BUTTON_X, BUTTON_HIDDEN_Y, 0);
        } else {
            self->sprite->moveTo(BUTTON_X << 12, BUTTON_HIDDEN_Y << 12);
        }
    }
    s32 y = self->sprite->y >> 12;
    if (y >= BUTTON_Y) {
        self->sprite->moveTo(self->sprite->x & ~0xFFF, BUTTON_Y << 12);
        objectSetState(self, cornerButtonStateWait);
        return;
    }
    self->sprite->moveTo(self->sprite->x & ~0xFFF, (y + 2) << 12);
}

/* @implements main:0204AC24 ds cornerButtonWait */
void cornerButtonWait(CornerButton *self)
{
    s32 x;
    s32 y;

    if (touchIsPressed()) {
        touchGetPlace(&x, &y);
        if (touchIsPressed() && x > 0xE2 && x < 0x102 && y > -2 && y < 0x1E) {
            self->pressed = TRUE;
            objectSetState(self, cornerButtonStateOut);
        }
    }
}

/* @implements main:0204AC7C ds cornerButtonSlideOut */
void cornerButtonSlideOut(CornerButton *self)
{
    if (self->sprite != NULL) {
        s32 y = self->sprite->y >> 12;

        if (y <= BUTTON_HIDDEN_Y) {
            self->gone = TRUE;
        } else {
            self->sprite->moveTo(self->sprite->x & ~0xFFF, (y - 2) << 12);
        }
    } else {
        self->gone = TRUE;
    }
}

}
