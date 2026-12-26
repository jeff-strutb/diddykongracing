/* cornersign.cpp: a sign that comes up from below at the lower left corner of the lower screen and stays there until it
   is sent away. Its owner looks at "gone". */
#include "ds.h"
#include "nitro.h"
#include "menuparts.h"

struct CornerSign : Actor {
    SpriteGroup sprites;                        /* 48 */
    Sprite *sprite;                             /* 54 */
    u8 gone;                                    /* 58 */
    u8 pad59[3];
};

#define SIGN_HIDDEN_Y 0xCE
#define SIGN_Y 0xAE

extern "C" {

extern u8 vtCornerSign[];
extern const ActorState cornerSignStateStay, cornerSignStateIn;

/* @implements main:0204E784 ds cornerSignInit */
CornerSign *cornerSignInit(CornerSign *self)
{
    objectInit(self);
    *(void **) self = vtCornerSign;
    spriteListInit(&self->sprites);
    self->gone = FALSE;
    return self;
}

/* @implements main:0204E7A8 ds cornerSignDestroy */
CornerSign *cornerSignDestroy(CornerSign *self)
{
    *(void **) self = vtCornerSign;
    spriteListRemoveAll(&self->sprites, 1);
    spriteListDestroy(&self->sprites);
    objectDestroy2(self);
    return self;
}

/* @implements main:0204E7D0 ds cornerSignDelete */
CornerSign *cornerSignDelete(CornerSign *self)
{
    *(void **) self = vtCornerSign;
    spriteListRemoveAll(&self->sprites, 1);
    spriteListDestroy(&self->sprites);
    objectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:0204E800 ds cornerSignStart */
void cornerSignStart(CornerSign *self)
{
    self->sprite = spriteListAddAt(&self->sprites, 0xB41, 0xB42, 9, SIGN_HIDDEN_Y, 0);
    objectSetState(self, cornerSignStateIn);
}

/* @implements main:0204E834 ds cornerSignUpdate */
void cornerSignUpdate(CornerSign *self)
{
    (self->*self->state)();
    spriteListDraw(&self->sprites);
}

/* @implements main:0204E860 ds cornerSignSlideIn */
void cornerSignSlideIn(CornerSign *self)
{
    s32 y = self->sprite->y >> 12;

    if (y <= SIGN_Y) {
        self->sprite->moveTo(self->sprite->x & ~0xFFF, SIGN_Y << 12);
        objectSetState(self, cornerSignStateStay);
    } else {
        self->sprite->moveTo(self->sprite->x & ~0xFFF, (y - 2) << 12);
    }
}

/* @implements main:0204E8A0 ds cornerSignStay */
void cornerSignStay(CornerSign *self)
{
}

/* @implements main:0204E8A4 ds cornerSignSlideOut */
void cornerSignSlideOut(CornerSign *self)
{
    s32 y = self->sprite->y >> 12;

    if (y >= SIGN_HIDDEN_Y) {
        self->gone = TRUE;
    } else {
        self->sprite->moveTo(self->sprite->x & ~0xFFF, (y + 2) << 12);
    }
}

}
