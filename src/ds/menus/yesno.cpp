/* yesno.cpp: the question with the answers yes and no: a picture or a text slides in from above and the answers from
   the sides, one of them is taken with the pen or a key, and all slides out again. */
#include "ds.h"
#include "nitro.h"
#include "yesno.h"

#define SLIDE_STEP 0x333                        /* a fifth of the way in each frame */

extern "C" {
void yesNoClose(YesNo *self);

/* @implements main:0205364C ds yesNoInit
   with the picture that asks "is that all right" */
YesNo *yesNoInit(YesNo *self)
{
    self->keys.prev = NULL;
    self->keys.next = NULL;
    self->keys.pressed = 0;
    self->keys.held = 0;
    self->keys.mask = KEYS_ALL;
    self->yes = NULL;
    self->no = NULL;
    self->state = YESNO_OPENING;
    self->nextState = YESNO_OPENING;
    self->away = FX_ONE;
    self->closing = 0;
    self->answer = 0;
    self->isText = 0;
    self->questionY = 0x60;
    self->questionWay = 128 << 12;
    self->answerY = 0x8C;
    self->answerWay = 40 << 12;
    self->single = 0;
    self->yes = spriteListAddText(gSprites, textGet(0x81F, 0), 0x205, 1);
    spriteListAddSymbol(gSprites, self->yes);
    self->yes->moveTo(80 << 12, self->questionY << 12);
    self->no = spriteListAddText(gSprites, textGet(0x820, 0), 5, 1);
    spriteListAddSymbol(gSprites, self->no);
    self->no->moveTo(176 << 12, self->questionY << 12);
    self->question = NULL;
    self->picture = spriteListAddAt(gSprites, 0x828, 0x128, 128, self->questionY - self->questionWay, 1);
    padAddUser(&gPad, &self->keys, 7);
    return self;
}

/* @implements main:02053740 ds yesNoDestroy */
YesNo *yesNoDestroy(YesNo *self)
{
    if (padHasUser(&gPad, &self->keys))
        padRemoveUser(&gPad, &self->keys);
    if (self->yes != NULL)
        self->yes->destroy();
    if (self->no != NULL)
        self->no->destroy();
    if (self->picture != NULL)
        self->picture->destroy();
    if (self->question != NULL)
        self->question->destroy();
    return self;
}

/* puts question and answers where they are while they slide */
static inline void yesNoPlace(YesNo *self, s32 noX)
{
    s32 way = FX_MulFunc(self->away, self->answerWay) >> 12;
    if (self->single) {
        self->yes->moveTo(113 << 12, (self->answerY + way) << 12);
    } else {
        self->yes->moveTo((40 - way) << 12, self->answerY << 12);
        self->no->moveTo((way + noX) << 12, self->answerY << 12);
    }
    way = FX_MulFunc(self->away, self->questionWay) >> 12;
    if (self->isText == 1)
        textSpriteCentreAt(self->question, 128, self->questionY - way);
    else
        self->picture->moveTo(128 << 12, (self->questionY - way) << 12);
}

/* is the pen on the answer */
/* @implements main:02053790 ds yesNoUpdate
   returns true from the moment an answer was given */
u8 yesNoUpdate(YesNo *self)
{
    s32 y, x;
    if (self->nextState != self->state)
        self->state = self->nextState;
    switch (self->state) {
    case YESNO_GONE:
        break;
    case YESNO_OPENING:
        self->away = fxStep(self->away, 0, SLIDE_STEP);
        yesNoPlace(self, 186);
        if (self->away == 0)
            self->nextState = YESNO_OPEN;
        break;
    case YESNO_OPEN:
        padReadUser(&gPad, &self->keys);
        touchGetPlace(&x, &y);
        if (touchIsPressed()) {
            s32 halfWidth = textSpriteWidth(self->yes) >> 1;
            s32 halfHeight = textSpriteHeight(self->yes) >> 1;
            if (isNearMiddle(x, y, halfWidth + (self->yes->x >> 12), halfHeight + (self->yes->y >> 12), halfWidth,
                              halfHeight))
                self->answer = 1;
            if (self->no != NULL) {
                halfWidth = textSpriteWidth(self->no) >> 1;
                halfHeight = textSpriteHeight(self->no) >> 1;
                if (isNearMiddle(x, y, halfWidth + (self->no->x >> 12), halfHeight + (self->no->y >> 12), halfWidth,
                                  halfHeight))
                    self->answer = 2;
            }
        } else if (self->keys.pressed & KEY_A) {
            self->answer = 1;
        } else if (self->keys.pressed & KEY_B) {
            self->answer = 2;
        }
        switch (self->answer) {
        case 1:
            soundMenuChoose();
            yesNoClose(self);
            break;
        case 2:
            soundMenuBack();
            yesNoClose(self);
            break;
        }
        break;
    case YESNO_CLOSING:
        self->away = fxStep(self->away, FX_ONE, SLIDE_STEP);
        yesNoPlace(self, 216);
        if (self->away == FX_ONE)
            self->nextState = YESNO_GONE;
        break;
    }
    return self->closing;
}

/* @implements main:020539AC ds yesNoAnswerNo */
void yesNoAnswerNo(YesNo *self)
{
    yesNoClose(self);
    self->answer = 2;
    soundMenuBack();
}

/* @implements main:020539C0 ds yesNoSetQuestion
   a text takes the place of the picture; question and answers stand in the middle of the screen together */
void yesNoSetQuestion(YesNo *self, const u16 *text)
{
    Message message;
    gameTextInit(&message, text);
    gameTextWrap(&message, 160, 5);
    s32 height = textHeight(message.chars, 5);
    s32 top = (192 - (height + 56)) >> 1;
    self->questionY = top + (height >> 1);
    self->questionWay = self->questionY << 12;
    if (self->picture != NULL)
        self->picture->destroy();
    if (self->question != NULL)
        self->question->destroy();
    self->picture = NULL;
    self->question = NULL;
    self->question = spriteListAddTextAt(gSprites, message.chars, 0x205, 0, 0, 1);
    self->isText = 1;
    self->answerY = top + height + 44;
    self->answerWay = self->single ? (224 - self->answerY) << 12 : 40 << 12;
    gameTextDestroy(&message);
}

/* @implements main:02053A5C ds yesNoMakeSingle
   one answer, OK, instead of two */
void yesNoMakeSingle(YesNo *self)
{
    self->single = 1;
    if (self->no != NULL) {
        self->yes->destroy();
        self->yes = NULL;
        self->no->destroy();
        self->no = NULL;
        self->yes = spriteListAddText(gSprites, textGet(0x14F3, 0), 0x205, 1);
        spriteListAddSymbol(gSprites, self->yes);
        self->yes->moveTo(80 << 12, self->questionY << 12);
    }
    if (self->yes != NULL) {
        s32 x, y;
        spriteGetPlace(self->yes, &x, &y);
        self->yes->moveTo(128 << 12, y << 12);
        self->answerWay = (224 - self->answerY) << 12;
    }
}

/* @implements main:02053AF0 ds yesNoClose */
void yesNoClose(YesNo *self)
{
    self->nextState = YESNO_CLOSING;
    self->closing = 1;
    padRemoveUser(&gPad, &self->keys);
}
}
