/* textbox.cpp: the window in which somebody talks: it opens, writes its text letter by letter with a sound, waits for
   a key or the pen after each page, and closes. Behind it the choice box, a text box that owns a list of sprites. */
#include "ds.h"
#include "nitro.h"
#include "textbox.h"

#define TEXT_FONT 2
#define TEXT_MARGIN 8

extern "C" {
extern u8 vtTextBox[];                        /* of the text box */
extern u8 vtChoiceBox[];                        /* of the choice box */
extern void *gSubBack;                        /* what draws windows */
/* The states a box is compared with or put into, one constant for each place that names one. */
typedef void (TextBox::*TextBoxState)();
static inline TextBoxState textBoxState(TextBox *self) { return (TextBoxState) self->state; }
extern const TextBoxState textBoxOpening1, textBoxClosed1, textBoxShowing1, textBoxShowing2, textBoxIsOpening2,
    textBoxOpening2, textBoxIsClosed2, textBoxShowing3, textBoxIsOpening3, textBoxOpening3, textBoxIsClosed3, textBoxClosing;
const TextBoxState textBoxIsClosed3 = &TextBox::textBoxStateClosed;
const TextBoxState textBoxOpening3 = &TextBox::textBoxStateOpening;
const TextBoxState textBoxIsOpening3 = &TextBox::textBoxStateOpening;
const TextBoxState textBoxShowing3 = &TextBox::textBoxStateShowing;
const TextBoxState textBoxIsClosed2 = &TextBox::textBoxStateClosed;
const TextBoxState textBoxOpening2 = &TextBox::textBoxStateOpening;
const TextBoxState textBoxIsOpening2 = &TextBox::textBoxStateOpening;
const TextBoxState textBoxShowing2 = &TextBox::textBoxStateShowing;
const TextBoxState textBoxShowing1 = &TextBox::textBoxStateShowing;
const TextBoxState textBoxClosed1 = &TextBox::textBoxStateClosed;
const TextBoxState textBoxOpening1 = &TextBox::textBoxStateOpening;
const TextBoxState textBoxClosing = &TextBox::textBoxStateClosing;

void boxDraw(s32 left, s32 top, s32 right, s32 bottom, void *window, s32 style);
void boxClear(void *window);
s32 divideS32(s32 a, s32 b);

void textBoxSetText(TextBox *self, s32 message);
void textBoxSetRect(TextBox *self, s32 left, s32 top, s32 right, s32 bottom);
void textBoxLockKeys(TextBox *self);
void textBoxUnlockKeys(TextBox *self);
void textBoxFreePages(TextBox *self);
void textBoxSplitPages(TextBox *self);
void textBoxMakeText(TextBox *self);
void textBoxDimBehind(TextBox *self);
void choiceBoxRemoveLast(ChoiceBox *self);
void choiceBoxClear(ChoiceBox *self);

/* @implements main:020517CC ds textBoxInit */
TextBox *textBoxInit(TextBox *self)
{
    objectInit(self);
    *(void **) self = vtTextBox;
    spriteListInit(&self->sprites);
    self->keys.prev = NULL;
    self->keys.next = NULL;
    self->keys.pressed = 0;
    self->keys.held = 0;
    self->keys.mask = KEYS_ALL;
    keyRepeatInit(&self->up);
    keyRepeatInit(&self->down);
    self->unusedB1 = 0;
    self->message = -1;
    self->page = 0;
    self->pageCount = 0;
    self->pages = NULL;
    self->closed = 0;
    self->quick = 0;
    self->text = NULL;
    self->screen = 1;
    self->style = 2;
    self->letterDelay = 1;
    self->hasInsert = 0;
    self->window = gSubBack;
    self->busy = 1;
    self->everySecond = 0;
    self->second = 0;
    self->frozen = 0;
    self->wait = 0;
    self->unusedBB = 0;
    self->locked = 0;
    self->wasUnlocked = 0;
    self->shown = 1;
    self->centreX = 1;
    self->centreY = 0;
    textBoxSetRect(self, 0x30, 0x14, 0xD0, 0xB0);
    return self;
}

static inline void textBoxDropText(TextBox *self)
{
    if (self->text != NULL) {
        self->text->destroy();
        self->text = NULL;
    }
}

static inline void textBoxEnd(TextBox *self)
{
    *(void **) self = vtTextBox;
    boxClear(self->window);
    textBoxDropText(self);
    textBoxFreePages(self);
    padRemoveUser(&gPad, &self->keys);
    spriteListRemoveAll(&self->sprites, 1);
    spriteListDestroy(&self->sprites);
    objectDestroy2(self);
}

/* @implements main:020518CC ds textBoxDestroy */
TextBox *textBoxDestroy(TextBox *self)
{
    textBoxEnd(self);
    return self;
}

/* @implements main:0205192C ds textBoxDelete */
TextBox *textBoxDelete(TextBox *self)
{
    textBoxEnd(self);
    objectFree(self);
    return self;
}

/* @implements main:02051990 ds textBoxDestroyBase
   the same as textBoxDestroy, for the choice box */
TextBox *textBoxDestroyBase(TextBox *self)
{
    textBoxEnd(self);
    return self;
}

/* @implements main:020519F0 ds textBoxStart */
void textBoxStart(TextBox *self)
{
    padAddUser(&gPad, &self->keys, 4);
    self->keys.mask = KEYS_ALL;
    objectSetState(self, (ActorState) textBoxOpening1);
}

/* @implements main:02051A20 ds textBoxUpdate */
void textBoxUpdate(TextBox *self)
{
    padReadUser(&gPad, &self->keys);
    if (!keyRepeatUpdate(&self->up, self->keys.held & KEY_UP ? 1 : 0, 2))
        keyRepeatUpdate(&self->down, self->keys.held & KEY_DOWN ? 1 : 0, 2);
    (self->*self->state)();
    if (self->shown)
        spriteListDraw(&self->sprites);
}

/* @implements main:02051AA0 ds textBoxClose */
void textBoxClose(TextBox *self)
{
    textBoxDropText(self);
    objectSetState(self, (ActorState) textBoxClosing);
}

/* @implements main:02051ACC ds textBoxSetText */
void textBoxSetText(TextBox *self, s32 message)
{
    self->message = message;
    textBoxSplitPages(self);
}

/* @implements main:02051ADC ds textBoxOpen
   another text: opens a closed box, and starts anew in an open one */
void textBoxOpen(TextBox *self, s32 message)
{
    self->closed = 0;
    textBoxSetText(self, message);
    if (textBoxState(self) == textBoxIsClosed3) {
        objectSetState(self, (ActorState) textBoxOpening3);
        return;
    }
    if (textBoxState(self) != textBoxIsOpening3) {
        self->wait = 2;
        textBoxDropText(self);
        objectSetState(self, (ActorState) textBoxShowing3);
    }
}

/* @implements main:02051BB0 ds textBoxNextPage
   goes on by one page, when there is a page with the number given */
void textBoxNextPage(TextBox *self, u8 page)
{
    if (page < self->pageCount) {
        self->page++;
        self->closed = 0;
        if (textBoxState(self) == textBoxIsClosed2) {
            objectSetState(self, (ActorState) textBoxOpening2);
            return;
        }
        if (textBoxState(self) != textBoxIsOpening2) {
            self->wait = 2;
            textBoxDropText(self);
            objectSetState(self, (ActorState) textBoxShowing2);
        }
    }
}

/* @implements main:02051C94 ds textBoxSetRect */
void textBoxSetRect(TextBox *self, s32 left, s32 top, s32 right, s32 bottom)
{
    self->left = left;
    self->top = top;
    self->right = right;
    self->bottom = bottom;
}

/* @implements main:02051CB4 ds textBoxSetInsert
   the words that are put into the text; before textBoxSetText */
void textBoxSetInsert(TextBox *self, const u16 *text)
{
    self->hasInsert = 1;
    textCopy(text, self->insert);
}

/* @implements main:02051CCC ds textBoxLockKeys */
void textBoxLockKeys(TextBox *self)
{
    self->keys.mask = 0;
    self->locked = 1;
}

/* @implements main:02051CDC ds textBoxUnlockKeys */
void textBoxUnlockKeys(TextBox *self)
{
    self->keys.mask = KEYS_ALL;
    self->locked = 0;
}

/* @implements main:02051CF0 ds textBoxIsWritten */
s32 textBoxIsWritten(TextBox *self)
{
    return self->busy == 0 ? 1 : 0;
}

/* @implements main:02051D00 ds textBoxStateOpening */
void textBoxStateOpening(TextBox *self)
{
    boxDraw(self->left, self->top, self->right, self->bottom, self->window, self->style);
    self->busy = 1;
    objectSetState(self, (ActorState) textBoxShowing1);
}

/* @implements main:02051D4C ds textBoxFreePages */
void textBoxFreePages(TextBox *self)
{
    if (self->pages != NULL) {
        arrayFree(self->pages);
        self->pages = NULL;
    }
}

/* the text with its insert, broken into lines as wide as the window */
static inline Message *textBoxMakeMessage(TextBox *self)
{
    Message *message;
    if (self->hasInsert) {
        message = (Message *) objectNew(sizeof(Message));
        if (message != NULL)
            message = gameTextInitInsert(message, textGet(self->message, 0), self->insert);
    } else {
        message = (Message *) objectNew(sizeof(Message));
        if (message != NULL)
            message = gameTextInit(message, textGet(self->message, 0));
    }
    gameTextWrap(message, self->right - self->left - 2 * TEXT_MARGIN, TEXT_FONT);
    return message;
}

static inline void messageDelete(Message *message)
{
    if (message != NULL) {
        gameTextDestroy(message);
        objectFree(message);
    }
}

/* @implements main:02051D64 ds textBoxSplitPages
   finds where each page of the text begins and ends */
void textBoxSplitPages(TextBox *self)
{
    textBoxFreePages(self);
    self->page = 0;
    Message *message = textBoxMakeMessage(self);
    s32 lines = textCountBreaks(message->chars);
    s32 linesOfPage = divideS32(self->bottom - self->top - 2 * TEXT_MARGIN, fontGet(TEXT_FONT)->height);
    self->pageCount = divideS32(lines, linesOfPage) + 1;
    self->pages = (u16 (*)[2]) arrayNew(self->pageCount * sizeof(self->pages[0]));
    self->pages[0][0] = 0;
    u8 i = 1;
    u16 *text = message->chars;
    for (; i < self->pageCount; i++) {
        s32 count = textAfterBreak(text, linesOfPage);
        self->pages[i][0] = count + self->pages[i - 1][0];
        self->pages[i - 1][1] = self->pages[i][0] - 1;
        text += count;
    }
    self->pages[i - 1][1] = textLength(message->chars);
    messageDelete(message);
}

/* @implements main:02051EA8 ds textBoxMakeText
   the sprite with the text of the page */
void textBoxMakeText(TextBox *self)
{
    Message *message = textBoxMakeMessage(self);
    u16 *text = message->chars;
    if (self->pageCount > 1) {
        text += self->pages[self->page][0];
        text[(u16) (self->pages[self->page][1] - self->pages[self->page][0])] = 0;
    }
    self->text = spriteListAddTextAt(&self->sprites, text, 0xA00 | TEXT_FONT, 0, 0, self->screen);
    messageDelete(message);
    s32 x = 0;
    s32 y = 0;
    if (self->centreX)
        x = self->left + ((self->right - self->left) >> 1);
    if (self->centreY)
        y = self->top + ((self->bottom - self->top) >> 1);
    textSpriteCentreAt(self->text, x, y);
    spriteGetPlace(self->text, &x, &y);
    if (!self->centreX)
        x = self->left + TEXT_MARGIN;
    if (!self->centreY)
        y = self->top + TEXT_MARGIN;
    self->text->moveTo(x << 12, y << 12);
    spriteSetPriority(self->text, 0);
    self->text->letterDelay = self->letterDelay;
}

/* @implements main:02052028 ds textBoxStateShowing
   the letters come with a sound; a key shows the rest at once, the next one turns the page or closes the box */
void textBoxStateShowing(TextBox *self)
{
    if (self->frozen)
        return;
    if (self->wait) {
        self->wait--;
        return;
    }
    if (objectIsNewState(self)) {
        self->busy = 1;
        textBoxMakeText(self);
    }
    BOOL pressed = FALSE;
    if (!self->locked && (touchIsPressed() || (self->keys.pressed & (KEY_A | KEY_START))))
        pressed = TRUE;
    if (self->text == NULL)
        return;
    if (self->text->isFinished()) {
        self->busy = 0;
        if (pressed) {
            if (self->page < self->pageCount - 1)
                textBoxNextPage(self, self->page + 1);
            else if (!self->stays)
                textBoxClose(self);
        }
        return;
    }
    if (self->quick || pressed) {
        if (!textFlowAtEnd(self->text->pause))
            self->text->finish();
        self->busy = 0;
    }
    if (self->busy && self->text->lettersLeft == 0) {
        if (self->everySecond) {
            self->second ^= 1;
            if (self->second)
                soundPlaySimple(0xCF, 0xB33, 3, 0);
        } else {
            soundPlaySimple(0xCF, 0xB33, 3, 0);
        }
    }
}

/* @implements main:02052168 ds textBoxHide
   takes the box off the screen until textBoxShow */
void textBoxHide(TextBox *self)
{
    self->hadText = 0;
    if (self->text != NULL)
        self->hadText = 1;
    spriteListRemoveAll(&self->sprites, 1);
    self->text = NULL;
    boxClear(self->window);
    self->shown = 0;
    self->wasUnlocked = 0;
    if (!self->locked) {
        self->wasUnlocked = 1;
        textBoxLockKeys(self);
    }
}

/* @implements main:020521C8 ds textBoxShow */
void textBoxShow(TextBox *self)
{
    boxDraw(self->left, self->top, self->right, self->bottom, self->window, self->style);
    self->shown = 1;
    if (self->hadText)
        textBoxMakeText(self);
    textBoxDimBehind(self);
    if (self->wasUnlocked)
        textBoxUnlockKeys(self);
}

/* @implements main:0205222C ds textBoxDimBehind */
void textBoxDimBehind(TextBox *self)
{
    if (self->screen == 1)
        G2S_SetBlendAlpha(1, 0x14, 10, 6);
    else
        G2_SetBlendAlpha(1, 0x14, 10, 6);
}

/* @implements main:02052264 ds textBoxSetQuick */
void textBoxSetQuick(TextBox *self)
{
    self->quick = 1;
}

/* @implements main:0205226C ds textBoxStateClosing */
void textBoxStateClosing(TextBox *self)
{
    boxClear(self->window);
    objectSetState(self, (ActorState) textBoxClosed1);
}

/* @implements main:02052288 ds textBoxStateClosed */
void textBoxStateClosed(TextBox *self)
{
    if (objectIsNewState(self))
        self->closed = 1;
}

/* @implements main:0205229C ds choiceBoxDestroy */
ChoiceBox *choiceBoxDestroy(ChoiceBox *self)
{
    *(void **) self = vtChoiceBox;
    choiceBoxClear(self);
    textBoxDestroyBase(self);
    return self;
}

/* @implements main:020522B8 ds choiceBoxDelete */
ChoiceBox *choiceBoxDelete(ChoiceBox *self)
{
    *(void **) self = vtChoiceBox;
    choiceBoxClear(self);
    textBoxDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:020522D8 ds choiceBoxRemoveLast */
void choiceBoxRemoveLast(ChoiceBox *self)
{
    Choice *choice = &self->choices[self->choiceCount - 1];
    choice->on = 0;
    if (choice->sprite != NULL) {
        choice->sprite->destroy();
        choice->sprite = NULL;
    }
    self->choiceCount--;
}

/* @implements main:0205230C ds choiceBoxClear */
void choiceBoxClear(ChoiceBox *self)
{
    while (self->choiceCount != 0)
        choiceBoxRemoveLast(self);
}
}
