/* resultsbuttons.cpp: the buttons of the results screen, a plate with a text each in a list from the bottom to the top, the
   two arrows beside the chosen one, the lists themselves, the message by which all consoles learn what comes next, and
   what makes the screen. */
#include "ds.h"
#include "nitro.h"
#include "resultsscreen.h"

extern "C" {

extern u8 vtResultsMaker[];                    /* what makes the screen */
extern u8 vtResults[];                    /* ResultsScreen */
extern const s16 resultsButtonTexts[];              /* the texts of the buttons */
extern u8 gDrawnTrack[0x24];                     /* the track that was drawn */

void *heapAlloc(u32 size, s32 align);
void saveBeginFile(s32 what, void *data, s32 size, s32 a, s32 b);
s32 plateFrameForWidth(s32 width, BOOL many);        /* a plate that is wide enough */
void *sceneMakerInit(void *self);
void *sceneMakerDestroy(void *self);
void mainSceneInit(void *self);
ResultsButtons *resultsButtonsInit(ResultsButtons *self);

/* The states of the screen, a pointer to a member for each place that names one. The compiler reads the function through the
   first of them and the rest at the constant itself. */
typedef struct { void *fn; s32 adj; } StateWords;
typedef struct { StateWords state[23]; } StateBlock;
extern const StateBlock resultsStates;
extern const MenuState resultsSlideAsk, resultsAddAsk;      /* state[4] and state[6]: resultsAsk */

/* On the boards of a trophy race that goes on the picture of the next course needs the left side, but not for a
   question: is the state another one than `ask`? */
static inline BOOL resultsButtonsAside(ResultsScreen *self, const StateWords *inBlock, const MenuState *ask) {
    BOOL aside = FALSE;
    BOOL going = (self->kind == RESULTS_CUP_BOARD || self->kind == RESULTS_NET_CUP_BOARD) && !trophyIsOver();

    if (going) {
        const StateWords *now = (const StateWords *) &self->state;
        BOOL differs = TRUE;
        void *other = inBlock->fn;
        const StateWords *rest = (const StateWords *) ask;
        void *fn = now->fn;

        if (fn == other && (now->adj == rest->adj || fn == NULL))
            differs = FALSE;
        if (differs)
            aside = TRUE;
    }
    return aside;
}

#pragma optimize_for_size on

/* @implements ov2:020E9D48 ds resultsAddButton
   the new button is the lowest and the others move up; or it goes to a row counted from below */
ResultsButton *resultsAddButton(ResultsScreen *self, ResultsButtons *list, s32 what, s32 row)
{
    s32 right, up;
    s32 y;
    s32 count;
    ResultsButton *button;

    button = (ResultsButton *) objectNew(sizeof(ResultsButton));
    if (button)
        button = resultsButtonInit(button, what);
    if (list->tail) {
        button->prev = list->tail;
        list->tail->next = button;
    } else {
        list->head = button;
    }
    list->tail = button;
    list->count++;
    count = self->buttons.count;
    if (resultsButtonsAside(self, &resultsStates.state[6], &resultsAddAsk)) {
        right = 0x38;
        up = -0x2D;
    } else {
        up = 0;
        right = 0;
    }
    if (row == -1) {
        if (count == 1) {
            resultsButtonMove(button, 0x80, 0xAD);
        } else {
            y = 0xAD;
            right += 0x80;
            for (ResultsButton *each = button; each; each = each->prev) {
                resultsButtonMove(each, right, y + up);
                y -= BUTTON_STEP;
            }
        }
    } else {
        resultsButtonMove(button, right + 0x80, up + 0xAD - row * BUTTON_STEP);
    }
    if (!self->arrows[0])
        resultsMakeArrows(self);
    return button;
}

/* @implements ov2:020E9E64 ds resultsMakeArrows */
void resultsMakeArrows(ResultsScreen *self)
{
    resultsRelease(&self->arrows[0]);
    resultsRelease(&self->arrows[1]);
    self->arrows[0] = spriteListAddAt(self->sprites, 0xD0C, 0xD0A, -0x20, -0x20, 0);
    self->arrows[1] = spriteListAddAt(self->sprites, 0xD0C, 0xD0A, -0x20, -0x20, 0);
    spriteSetPriority(self->arrows[0], 0);
    spriteSetPriority(self->arrows[1], 0);
    spriteSetFlags(self->arrows[0], 1);
}

/* @implements ov2:020E9EF4 ds resultsSlideButtons
   out to the left, or in to the middle */
void resultsSlideButtons(ResultsScreen *self)
{
    if (self->buttonsGo) {
        if (self->buttonsX > BUTTONS_OUT) {
            self->buttonsX -= 0x14;
            if (self->buttonsX < BUTTONS_OUT)
                self->buttonsX = BUTTONS_OUT;
        }
    } else {
        s32 x = 0x80;
        if (resultsButtonsAside(self, &resultsStates.state[4], &resultsSlideAsk))
            x += 0x38;
        if (self->buttonsX < x) {
            self->buttonsX += 0x14;
            if (self->buttonsX > x)
                self->buttonsX = x;
        }
    }
}

/* @implements ov2:020E9FA0 ds resultsPressButtons
   a touch chooses a button and a second one presses it; the pad does the same. Leaves the result in pressed */
void resultsPressButtons(ResultsScreen *self, ResultsButtons *list, s32 penX, s32 penY)
{
    self->pressed = 0;
    for (ResultsButton *button = list->head; button; button = button->next) {
        if (!button->still)
            resultsButtonMove(button, self->buttonsX, button->y);
        if ((!self->buttonsGo || button->still) && touchIsPressed()
                && isNearMiddle(penX, penY, button->x, button->y, button->width >> 1, 0x10)) {
            ResultsButton *selected = self->selected;
            if (selected->what == button->what) {
                if (!selected->disabled)
                    self->pressed = button->what;
                else
                    soundMenuDenied();
            } else {
                soundMenuMove();
                resultsSelect(self, button);
            }
            break;
        }
    }
    if (self->selected) {
        if (self->pad.pressed & MENU_KEY_A) {
            if (!self->selected->disabled)
                self->pressed = self->selected->what;
            else
                soundMenuDenied();
        } else if (self->pad.pressed & MENU_KEY_UP) {
            if (self->selected->prev) {
                resultsSelect(self, self->selected->prev);
                soundMenuMove();
            }
        } else if (self->pad.pressed & MENU_KEY_DOWN) {
            if (self->selected->next) {
                resultsSelect(self, self->selected->next);
                soundMenuMove();
            }
        }
    }
    resultsSelect(self, self->selected);
}

/* @implements ov2:020EA0AC ds resultsDropButtons */
void resultsDropButtons(ResultsScreen *self, ResultsButtons *list)
{
    ResultsButton *button = list->head;
    while (button) {
        ResultsButton *gone = button;
        button = button->next;
        resultsButtonsRemove(list, gone);
        if (gone) {
            resultsButtonDestroy(gone);
            objectFree(gone);
        }
    }
    self->selected = NULL;
}

#pragma optimize_for_size off

/* @implements ov2:020EA0E0 ds resultsSelect */
void resultsSelect(ResultsScreen *self, ResultsButton *button)
{
    self->selected = button;
    if (button && self->arrows[0] && self->arrows[1]) {
        s32 half = self->selected->width >> 1;
        self->arrows[0]->moveTo((button->x - half - 0x14) << 12, (button->y + 4) << 12);
        self->arrows[1]->moveTo((half + button->x + 0x14) << 12, (button->y + 4) << 12);
    }
}

/* @implements ov2:020EA13C ds resultsSaveTrack
   hands a copy of the drawn track to the writer of saved games */
void resultsSaveTrack(ResultsScreen *self)
{
    self->trackCopy = heapAlloc(sizeof(gDrawnTrack), 0x29);
    MI_CpuCopy8(gDrawnTrack, self->trackCopy, sizeof(gDrawnTrack));
    saveBeginFile(5, self->trackCopy, sizeof(gDrawnTrack), 0xFFFF, 0);
    self->trackSaved = TRUE;
}

/* @implements ov2:020EA184 ds resultsButtonInit */
ResultsButton *resultsButtonInit(ResultsButton *self, s32 what)
{
    self->next = NULL;
    self->prev = NULL;
    self->text = NULL;
    self->plate = NULL;
    self->disabled = FALSE;
    resultsButtonSetText(self, resultsButtonTexts[what]);
    self->x = 0;
    self->y = 0;
    self->what = what;
    return self;
}

/* @implements ov2:020EA1B4 ds resultsButtonDestroy */
ResultsButton *resultsButtonDestroy(ResultsButton *self)
{
    resultsRelease(&self->text);
    resultsRelease(&self->plate);
    return self;
}

/* @implements ov2:020EA1DC ds resultsButtonMove */
void resultsButtonMove(ResultsButton *self, s32 x, s32 y)
{
    self->x = x;
    self->y = y;
    self->text->moveTo((x - (self->text->width >> 1)) << 12, (y - (self->text->height >> 1) + 2) << 12);
    self->plate->moveTo(x << 12, y << 12);
}

/* @implements ov2:020EA210 ds resultsButtonDisable
   dims it; it can be chosen but not pressed */
void resultsButtonDisable(ResultsButton *self)
{
    spriteSetFlags(self->plate, 4);
    spriteSetFlags(self->text, 4);
    self->disabled = TRUE;
}

/* @implements ov2:020EA22C ds resultsButtonSetText
   makes the text and a plate for its width: one of six, with other colours when many play */
void resultsButtonSetText(ResultsButton *self, s32 text)
{
    s32 frame;
    s32 width;
    resultsRelease(&self->text);
    resultsRelease(&self->plate);
    self->text = spriteListAddTextAt(gSprites, textGet(text, NULL), 2, 0, 0, 0);
    spriteSetPriority(self->text, 0);
    width = self->text->width;
    frame = plateFrameForWidth(width, playersAreMany());
    self->plate = spriteListAddAt(gSprites, frame, playersAreMany() ? 0x119B : 0x9C7, -0x20, 0, 0);
    spriteSetPriority(self->plate, 1);
    switch (frame) {
    case 0x9C8:
    case 0x119C:
        self->width = 0x20;
        break;
    case 0x9C9:
    case 0x119D:
        self->width = 0x40;
        break;
    case 0x9CA:
    case 0x119E:
        self->width = 0x60;
        break;
    case 0x9CB:
    case 0x119F:
        self->width = 0x80;
        break;
    case 0x9CC:
    case 0x11A0:
        self->width = 0xA0;
        break;
    case 0x9CD:
    case 0x11A1:
        self->width = 0xC0;
        break;
    default:
        self->width = 0x80;
        break;
    }
    if (self->disabled)
        resultsButtonDisable(self);
    resultsButtonMove(self, self->x, self->y);
}

/* @implements ov2:020EA360 ds resultsHear
   message 8 of the leading console: what comes next */
void resultsHear(ResultsScreen *self, u8 *message)
{
    self->agreed = message[1];
}

/* @implements ov2:020EA36C ds resultsButtonsRemove */
void resultsButtonsRemove(ResultsButtons *self, ResultsButton *button)
{
    if (self->head == self->tail) {
        self->head = NULL;
        self->tail = NULL;
    } else if (self->head == button) {
        ResultsButton *next = button->next;
        self->head = next;
        next->prev = NULL;
    } else if (self->tail == button) {
        ResultsButton *prev = button->prev;
        self->tail = prev;
        prev->next = NULL;
    } else {
        ResultsButton *prev = button->prev;
        ResultsButton *next = button->next;
        prev->next = next;
        next->prev = prev;
    }
    button->next = NULL;
    button->prev = NULL;
    self->count--;
}

/* @implements ov2:020EA3B0 ds resultsMarksRemove */
void resultsMarksRemove(ResultsMarks *self, ResultsMark *mark)
{
    if (self->head == self->tail) {
        self->head = NULL;
        self->tail = NULL;
    } else if (self->head == mark) {
        ResultsMark *next = mark->next;
        self->head = next;
        next->prev = NULL;
    } else if (self->tail == mark) {
        ResultsMark *prev = mark->prev;
        self->tail = prev;
        prev->next = NULL;
    } else {
        ResultsMark *prev = mark->prev;
        ResultsMark *next = mark->next;
        prev->next = next;
        next->prev = prev;
    }
    mark->next = NULL;
    mark->prev = NULL;
    self->count--;
}

/* @implements ov2:020EA3F4 ds resultsMakerInit
   what opens the screen by its number, 0x13 */
void *resultsMakerInit(void *self)
{
    sceneMakerInit(self);
    *(void **) self = vtResultsMaker;
    return self;
}

/* @implements ov2:020EA408 ds resultsMakerDestroy */
void *resultsMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov2:020EA414 ds resultsMake */
ResultsScreen *resultsMake(void)
{
    ResultsScreen *self = (ResultsScreen *) objectNew(sizeof(ResultsScreen));
    if (self) {
        menuPageInit(self);
        *(void **) self = vtResults;
        bgSetInit(&self->pictures[0]);
        bgSetInit(&self->pictures[1]);
        mainSceneInit(self->particleScene);
        self->marks.head = NULL;
        self->marks.tail = NULL;
        self->marks.count = 0;
        resultsButtonsInit(&self->buttons);
        resultsButtonsInit(&self->answers);
    }
    return self;
}

/* @implements ov2:020EA47C ds resultsButtonsInit */
ResultsButtons *resultsButtonsInit(ResultsButtons *self)
{
    self->head = NULL;
    self->tail = NULL;
    self->count = 0;
    return self;
}

}
