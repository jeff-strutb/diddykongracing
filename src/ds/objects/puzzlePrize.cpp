/* puzzlePrize.cpp: the prize that rests on the ball of the rolling puzzle. When the puzzle is solved it rises, grows to
   its full size and becomes a real balloon. */
#include "ds.h"
#include "nitro.h"
#include "hub.h"

extern "C" {

void puzzlePrizeSetBox(PuzzlePrize *self);
void puzzlePrizeDraw(PuzzlePrize *self, HubCamera *view);

/* @implements ov1:020E7214 ds puzzlePrizeStart */
void puzzlePrizeStart(PuzzlePrize *self)
{
    spriteObjectSetAsset(self, 0x60B);
    self->fullHeight = self->height;
    self->fullWidth = self->width;
    self->height = FX_MulFunc(self->height, 0xC00);
    self->width = FX_MulFunc(self->width, 0xC00);
    self->shadow = textureUse(0x3DF99785);
    self->rising = 0;
    self->shown = 1;
    self->hasShadow = 1;
}

/* @implements ov1:020E728C ds puzzlePrizeUpdate */
void puzzlePrizeUpdate(PuzzlePrize *self)
{
    if (self->rising) {
        fx32 top;

        self->pos.y += 0x7B;
        self->height = fxStep(self->height, self->fullHeight, 0xA4);
        self->width = fxStep(self->width, self->fullWidth, 0xA4);
        top = self->from + 0x119A;
        if (self->pos.y >= top) {
            self->pos.y = top;
            objectListMakeOwn(gObjects, 0x60, 4, self->pos.x, top - (self->height >> 1), self->pos.z);
            progressAddNewBalloon(PROGRESS);
            progressSet(PROGRESS, 0x40000);
            saveGame();
            objectKill(self);
        }
    }
    puzzlePrizeSetBox(self);
}

/* @implements ov1:020E7330 ds puzzlePrizeRise */
void puzzlePrizeRise(PuzzlePrize *self)
{
    self->from = self->pos.y;
    self->rising = 1;
}

/* @implements ov1:020E7340 ds puzzlePrizeDraw */
void puzzlePrizeDraw(PuzzlePrize *self, HubCamera *view)
{
    HubDrawList draw;
    HubTexture texture;

    if (self->shown) {
        drawListBegin(&draw.list);
        billboardDrawAt(self->picture, view, &draw.list, &self->pos);
        if (self->hasShadow) {
            textureGetState(self->shadow, &texture);
            draw.shadow.alpha = 10;
            shadowDraw(gGround->mesh, &draw.shadow.colour, 0, &self->pos, 0x99A, &texture, &draw.list, 0, 0);
        }
        drawListEnd(&draw.list);
    }
}

/* @implements ov1:020E73BC ds puzzlePrizeSetBox
   the room it takes, for seeing whether it is on the screen */
void puzzlePrizeSetBox(PuzzlePrize *self)
{
    Vec at = self->pos;

    solidObjectSetBox(self, &at, self->width, self->height, self->width);
}

/* @implements ov1:020E73EC ds puzzlePrizeDestroy */
PuzzlePrize *puzzlePrizeDestroy(PuzzlePrize *self)
{
    spriteObjectDestroy2(self);
    return self;
}

/* @implements ov1:020E73F8 ds puzzlePrizeDelete */
PuzzlePrize *puzzlePrizeDelete(PuzzlePrize *self)
{
    spriteObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020E740C ds puzzlePrizeDrawThunk */
asm void puzzlePrizeDrawThunk(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =puzzlePrizeDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
