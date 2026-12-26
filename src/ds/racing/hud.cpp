/* hud.cpp: the display over a race: what all its widgets have in common (they slide in and out, redraw what has
   changed), the list of those that are there, and the functions by which the rest of the game speaks to them. */
#include "ds.h"
#include "nitro.h"
#include "hudwidget.h"

extern "C" {
extern const u8 vtHudWidget[];                  /* of a widget without a class */
extern const u8 vtHudNumberMaker[], vtHudIconMaker[], vtHudTextMaker[], vtHudPairMaker[], vtHudFractionMaker[], vtHudClockMaker[],
    vtHudPlaceMaker[], vtHudItemMaker[], vtHudRacerMaker[], vtHudGaugeMaker[], vtHudHeldMaker[];
extern const u8 vtHudMaker[];                   /* of a maker without a class */
extern const u16 hudDigitTexts[11];             /* "0123456789:" */
extern const HudKind hudKinds[];              /* all kinds, ends with kind 0 */
typedef struct HudTables {
    u8 before[0x60];
    HudKind kinds[1];                           /* 60: hudKinds */
} HudTables;
extern const HudTables hudTables;              /* this file's tables, from their start */

void keyTableAdd(HudMap *self, HudMapLink *link);
HudMapLink *keyTableFind(HudMap *self, s64 key);
void keyTableInit(HudMap *self);
void keyTableDestroyBase(HudMap *self);

void hudWidgetDraw(HudWidget *self, u16 how);
void hudRemoveAll(Hud *self);
HudWidget *hudFindWidget(Hud *self, s32 kind, s32 owner);
void hudAddMakers(Hud *self);
void hudUpdateWidgets(Hud *self);
void hudRemoveWidget(Hud *self, HudWidget *widget);
void hudWidgetListAdd(HudWidgetList *self, HudWidget *widget);
void hudWidgetListRemove(HudWidgetList *self, HudWidget *widget);
void hudWidgetListClear(HudWidgetList *self);
HudWidget *hudMapMake(HudMap *self, s32 widgetClass);
void hudMapAdd(HudMap *self, s32 widgetClass, HudMaker *maker);

/* @implements main:020553D4 ds hudDigitsMake
   outside the screen, where they are never seen */
Sprite **hudDigitsMake(Sprite **self)
{
    u16 text[2];
    text[1] = 0;
    for (s32 i = 0; i < 11; i++) {
        text[0] = hudDigitTexts[i];
        self[i] = spriteListAddTextAt(gSprites, text, 2, 280, 220, 0);
    }
    return self;
}

/* @implements main:0205541C ds hudDigitsDestroy */
Sprite **hudDigitsDestroy(Sprite **self)
{
    for (s32 i = 0; i < 11; i++)
        self[i]->destroy();
    return self;
}

/* @implements main:02055438 ds hudDigitsDraw */
void hudDigitsDraw(Sprite **self, s32 digit, s32 x, s32 y, u8 flip)
{
    if (flip)
        spriteDrawAt(self[digit], x, y, 4);
    else
        spriteDrawAt(self[digit], x, y, 0);
}

/* @implements main:02055468 ds hudWidgetInit */
HudWidget *hudWidgetInit(HudWidget *self)
{
    self->next = NULL;
    self->prev = NULL;
    *(const void **) self = vtHudWidget;
    self->parts = NULL;
    self->kind = 0;
    self->isChanged = 0;
    self->isShown = 0;
    self->x = 0;
    self->y = 0;
    self->screen = 0;
    self->slide = SLIDE_NONE;
    self->away = 0;
    self->comesIn = 0;
    self->step = 0;
    self->frames = 0;
    self->framesLeft = 0;
    self->width = 0;
    self->height = 0;
    self->flags = 0;
    self->spin = 0;
    self->angle = 0;
    self->priority = 1;
    self->isDead = 0;
    self->playSpeed = FX_ONE;
    self->scale = FX_ONE;
    self->isFlipped = 0;
    return self;
}

/* @implements main:020554C4 ds hudWidgetDestroy */
HudWidget *hudWidgetDestroy(HudWidget *self)
{
    return self;
}

/* @implements main:020554C8 ds hudWidgetDelete */
HudWidget *hudWidgetDelete(HudWidget *self)
{
    objectFree(self);
    return self;
}

/* @implements main:020554D4 ds hudWidgetDestroyBase */
HudWidget *hudWidgetDestroyBase(HudWidget *self)
{
    return self;
}

/* @implements main:020554D8 ds hudWidgetSetFlipped */
void hudWidgetSetFlipped(HudWidget *self, u8 isFlipped)
{
    self->isFlipped = isFlipped;
    self->isChanged = 1;
}

/* @implements main:020554E8 ds hudWidgetSetKind */
void hudWidgetSetKind(HudWidget *self, const HudKind *kind)
{
    self->parts = kind->parts;
    self->kind = kind->kind;
}

/* @implements main:020554F4 ds hudWidgetPlace */
void hudWidgetPlace(HudWidget *self, s32 x, s32 y, s32 screen)
{
    self->x = x;
    self->y = y;
    self->nowX = self->x;
    self->nowY = self->y;
    self->screen = screen;
}

/* @implements main:02055504 ds hudWidgetSetSlide
   puts it outside, ready to come in */
void hudWidgetSetSlide(HudWidget *self, s32 slide, s32 side, fx32 step, s32 frames)
{
    self->slide = slide;
    self->away = FX_ONE;
    self->comesIn = 0;
    self->step = step;
    self->frames = frames;
    self->framesLeft = 0;
    self->side = side;
    if (self->frames == 0)
        self->frames = 1;
    hudWidgetFindAway(self);
}

/* @implements main:02055530 ds hudWidgetSetSpin */
void hudWidgetSetSpin(HudWidget *self, s32 turns)
{
    self->spin = turns << 16;
    self->angle = 0;
    self->flags |= WIDGET_SPINS;
}

/* @implements main:0205554C ds hudWidgetSetRunning */
void hudWidgetSetRunning(HudWidget *self, s32 isRunning)
{
    if (isRunning)
        self->flags &= ~WIDGET_STOPPED;
    else
        self->flags |= WIDGET_STOPPED;
}

/* @implements main:02055570 ds hudWidgetSetPriority */
void hudWidgetSetPriority(HudWidget *self, s32 priority)
{
    self->priority = priority;
    if (self->isShown)
        self->isChanged = 1;
}

/* @implements main:02055584 ds hudWidgetFindAway
   the way from its place to just outside the screen */
void hudWidgetFindAway(HudWidget *self)
{
    switch (self->side) {
    case SIDE_BELOW:
        self->awayX = 0;
        self->awayY = (self->height + (192 - self->y)) << 12;
        break;
    case SIDE_ABOVE:
        self->awayX = 0;
        self->awayY = -(self->height + self->y) << 12;
        break;
    case SIDE_RIGHT:
        self->awayX = (self->width + (256 - self->x)) << 12;
        self->awayY = 0;
        break;
    case SIDE_LEFT:
        self->awayX = -(self->width + self->x) << 12;
        self->awayY = 0;
        break;
    }
}

/* @implements main:020555EC ds hudWidgetUpdate
   one step of its slide, then as much drawing as that and its changes ask for */
void hudWidgetUpdate(HudWidget *self)
{
    fx32 before = self->away;
    u16 how = 0;
    bool isOut = FALSE;
    BOOL isSeen = TRUE;
    if (self->slide != SLIDE_NONE) {
        switch (self->slide) {
        case SLIDE_NONE:
            break;
        case SLIDE_TO:
            if (!self->comesIn)
                self->away = fxStep(before, FX_ONE, self->step);
            else
                self->away = fxStep(before, 0, self->step);
            if (self->away == FX_ONE && before == FX_ONE) {
                isSeen = FALSE;
                isOut = TRUE;
            }
            break;
        case SLIDE_AT_ONCE:
            if (!self->comesIn) {
                self->away = FX_ONE;
                isOut = TRUE;
                isSeen = FALSE;
            } else {
                self->away = 0;
            }
            break;
        case SLIDE_IN_AND_OUT:
            if (!self->comesIn)
                self->away = fxStep(before, FX_ONE, self->step);
            else
                self->away = fxStep(before, 0, self->step);
            if (self->away == 0)
                self->framesLeft++;
            if (self->framesLeft == self->frames) {
                self->framesLeft = 0;
                self->comesIn = 0;
            }
            if (self->away == FX_ONE && before == FX_ONE) {
                isSeen = FALSE;
                if (self->comesAgain) {
                    if (self->flags & WIDGET_REDRAWN_OUTSIDE)
                        self->isChanged = 1;
                    self->comesIn = 1;
                    self->framesLeft = 0;
                    self->comesAgain = 0;
                } else {
                    isOut = TRUE;
                }
            }
            break;
        case SLIDE_IN_TURNS:
            if (!self->comesIn)
                self->away = fxStep(before, FX_ONE, self->step);
            else
                self->away = fxStep(before, 0, self->step);
            if (self->away == FX_ONE) {
                isSeen = FALSE;
                self->framesLeft--;
            }
            if (self->framesLeft == 0) {
                self->framesLeft = self->frames;
                self->comesIn = 1;
                if (self->flags & WIDGET_REDRAWN_OUTSIDE)
                    self->isChanged = 1;
            }
            break;
        }
    }
    if (isSeen && !self->isShown)
        self->isChanged = 1;
    if (self->flags & WIDGET_NO_REDRAW) {
        self->isChanged = 0;
        self->isFaceChanged = 0;
        self->areThingsChanged = 0;
    }
    if (self->isChanged) {
        self->measure();
        hudWidgetFindAway(self);
    }
    if (self->slide != SLIDE_NONE) {
        if (self->awayX != 0) {
            self->nowX = self->x + (FX_MulFunc(self->awayX, self->away) >> 12);
            how |= DRAW_MOVED;
        }
        if (self->awayY != 0) {
            self->nowY = self->y + (FX_MulFunc(self->awayY, self->away) >> 12);
            how |= DRAW_MOVED;
        }
        if ((self->flags & WIDGET_SPINS) && before != self->away) {
            s32 angle = FX_MulFunc(self->away, self->spin << 12) >> 12;
            self->angle = angle - ((u16) ((u32) angle >> 16) << 16);
            how |= DRAW_TURNED;
        }
    }
    if (self->flags & WIDGET_STOPPED)
        return;
    if (self->isChanged == 1) {
        if (!self->isShown)
            hudWidgetDraw(self, DRAW_FIRST);
        else
            hudWidgetDraw(self, DRAW_AGAIN);
        self->isChanged = 0;
    } else if (self->isFaceChanged == 1) {
        hudWidgetDraw(self, DRAW_FACE);
        self->isFaceChanged = 0;
    } else if (self->areThingsChanged == 1) {
        hudWidgetDraw(self, DRAW_THINGS);
        self->areThingsChanged = 0;
    } else if (isOut == TRUE) {
        hudWidgetDraw(self, DRAW_OUT);
    } else {
        hudWidgetDraw(self, how);
    }
}

/* @implements main:02055894 ds hudWidgetDraw */
void hudWidgetDraw(HudWidget *self, u16 how)
{
    if (how & DRAW_MEASURE) {
        self->measure();
        hudWidgetFindAway(self);
        return;
    }
    if (self->isShown) {
        if (how & DRAW_OUT)
            self->hide();
        else
            self->draw(how);
        return;
    }
    if (how & DRAW_FIRST) {
        self->draw(how);
        self->isShown = 1;
    }
}

/* @implements main:020558E0 ds hudWidgetTell */
void hudWidgetTell(HudWidget *self, s32 what, s32 value)
{
    switch (what) {
    case TELL_SHOW:
        hudWidgetShow(self);
        break;
    case TELL_HIDE:
        hudWidgetLeave(self);
        break;
    default:
        self->tell(what, value);
        break;
    }
}

/* @implements main:02055900 ds hudWidgetTellNothing
   for the classes that cannot be told anything */
void hudWidgetTellNothing(HudWidget *self, s32 what, s32 value)
{
}

/* @implements main:02055904 ds hudWidgetShow */
void hudWidgetShow(HudWidget *self)
{
    self->isChanged = 1;
    self->comesIn = 1;
    self->framesLeft = 0;
}

/* @implements main:02055918 ds hudWidgetLeave */
void hudWidgetLeave(HudWidget *self)
{
    self->comesIn = 0;
    self->framesLeft = self->frames;
}

/* @implements main:02055928 ds hudWidgetHide */
void hudWidgetHide(HudWidget *self)
{
    if (self->isShown)
        self->hide();
}

/* @implements main:0205593C ds hudFindKind */
const HudKind *hudFindKind(s32 kind)
{
    const HudKind *entry = hudKinds;
    s32 at = hudTables.kinds[0].kind;

    while (at != 0) {
        if (at == kind)
            return entry;
        entry++;
        at = entry->kind;
    }
    return NULL;
}

/* @implements main:02055964 ds hudFindPart
   the number of the next part with a role, -1 when there is none */
s32 hudFindPart(s32 from, s32 role, const HudPart *parts)
{
    for (s32 i = from; i < 8; i++) {
        if (role == parts[i].role)
            return i;
    }
    return -1;
}

static inline void hudMakerInit(HudMaker *self, const void *functions)
{
    self->link.next = NULL;
    *(s64 *) &self->link.keyLow = -2;           /* no class yet; both halves at once */
    self->vt = vtHudMaker;
    self->vt = functions;
}

/* @implements main:02055984 ds hudInit */
Hud *hudInit(Hud *self)
{
    hudMakerInit(&self->maker0, vtHudNumberMaker);
    hudMakerInit(&self->maker2, vtHudClockMaker);
    hudMakerInit(&self->maker3, vtHudTextMaker);
    hudMakerInit(&self->maker4, vtHudPairMaker);
    hudMakerInit(&self->maker1, vtHudFractionMaker);
    hudMakerInit(&self->maker5, vtHudIconMaker);
    hudMakerInit(&self->maker6, vtHudPlaceMaker);
    hudMakerInit(&self->maker7, vtHudItemMaker);
    hudMakerInit(&self->maker10, vtHudRacerMaker);
    hudMakerInit(&self->maker8, vtHudGaugeMaker);
    hudMakerInit(&self->maker9, vtHudHeldMaker);
    keyTableInit(&self->makers);
    self->widgets.head = NULL;
    self->widgets.tail = NULL;
    self->widgets.count = 0;
    hudDigitsMake(self->digits);
    gHud = self;
    return self;
}

/* @implements main:02055AA0 ds hudDestroy */
Hud *hudDestroy(Hud *self)
{
    gHud = NULL;
    hudRemoveAll(self);
    hudDigitsDestroy(self->digits);
    hudWidgetListClear(&self->widgets);
    keyTableDestroyBase(&self->makers);
    return self;
}

/* @implements main:02055AD4 ds hudSetUsual */
void hudSetUsual(Hud *self, s32 slide, s32 frames, fx32 step)
{
    self->slide = slide;
    self->frames = frames;
    self->step = step;
}

/* @implements main:02055AE8 ds hudAddWidget */
HudWidget *hudAddWidget(Hud *self, s32 kind, s32 owner, s32 x, u16 y, s32 screen, s32 slide, s32 side, s32 frames,
                        fx32 step)
{
    const HudKind *entry = hudFindKind(kind);
    HudWidget *widget = hudMapMake(&self->makers, entry->widgetClass);
    widget->reset();
    widget->owner = owner;
    widget->setKind(entry);
    hudWidgetPlace(widget, x, y, screen);
    widget->setSlide(slide, side, step, frames);
    hudWidgetDraw(widget, DRAW_MEASURE);
    hudWidgetListAdd(&self->widgets, widget);
    return widget;
}

/* @implements main:02055B54 ds hudRemoveKind */
void hudRemoveKind(Hud *self, s32 kind, s32 owner)
{
    HudWidget *widget = hudFindWidget(self, kind, owner);
    if (widget != NULL) {
        hudWidgetListRemove(&self->widgets, widget);
        if (widget != NULL)
            widget->free();
    }
}

/* @implements main:02055B7C ds hudRemoveWidget */
void hudRemoveWidget(Hud *self, HudWidget *widget)
{
    hudWidgetListRemove(&self->widgets, widget);
    if (widget != NULL)
        widget->free();
}

/* @implements main:02055B98 ds hudRemoveAll */
void hudRemoveAll(Hud *self)
{
    HudWidget *widget = self->widgets.head;
    while (widget != NULL) {
        HudWidget *old = widget;
        widget = widget->next;
        if (old != NULL)
            old->free();
    }
    hudWidgetListClear(&self->widgets);
}

/* @implements main:02055BC4 ds hudFindWidget */
HudWidget *hudFindWidget(Hud *self, s32 kind, s32 owner)
{
    for (HudWidget *widget = self->widgets.head; widget != NULL; widget = widget->next) {
        if (kind == widget->kind && (owner == widget->owner || owner == ANY_OWNER))
            return widget;
    }
    return NULL;
}

/* @implements main:02055BF0 ds hudTell */
void hudTell(Hud *self, s32 kind, s32 owner, s32 what, s32 value)
{
    HudWidget *widget = hudFindWidget(self, kind, owner);
    if (widget != NULL)
        hudWidgetTell(widget, what, value);
}

/* @implements main:02055C08 ds hudPlaceKind */
void hudPlaceKind(Hud *self, s32 kind, s32 owner, s32 x, u16 y)
{
    HudWidget *widget = hudFindWidget(self, kind, owner);
    if (widget != NULL)
        hudWidgetPlace(widget, x, y, widget->screen);
}

/* @implements main:02055C28 ds hudAddMakers */
void hudAddMakers(Hud *self)
{
    hudMapAdd(&self->makers, 0, &self->maker0);
    hudMapAdd(&self->makers, 2, &self->maker2);
    hudMapAdd(&self->makers, 3, &self->maker3);
    hudMapAdd(&self->makers, 4, &self->maker4);
    hudMapAdd(&self->makers, 1, &self->maker1);
    hudMapAdd(&self->makers, 5, &self->maker5);
    hudMapAdd(&self->makers, 6, &self->maker6);
    hudMapAdd(&self->makers, 7, &self->maker7);
    hudMapAdd(&self->makers, 8, &self->maker8);
    hudMapAdd(&self->makers, 9, &self->maker9);
    hudMapAdd(&self->makers, 10, &self->maker10);
}

/* @implements main:02055CC4 ds hudUpdateWidgets */
void hudUpdateWidgets(Hud *self)
{
    HudWidget *widget = self->widgets.head;
    while (widget != NULL) {
        widget->update();
        HudWidget *old = widget;
        widget = widget->next;
        if (old->isDead)
            hudRemoveWidget(self, old);
    }
}

/* @implements main:02055CF0 ds hudHideScreen */
void hudHideScreen(Hud *self, s32 screen)
{
    for (HudWidget *widget = self->widgets.head; widget != NULL; widget = widget->next) {
        if (screen == widget->screen)
            hudWidgetHide(widget);
    }
}

/* @implements main:02055D14 ds hudExists */
s32 hudExists(void)
{
    return gHud != NULL ? 1 : 0;
}

/* @implements main:02055D28 ds hudCreate */
void hudCreate(void)
{
    if (gHud == NULL) {
        heapNameNext(0x19);
        Hud *hud = (Hud *) objectNew(sizeof(Hud));
        if (hud != NULL)
            hud = hudInit(hud);
        gHud = hud;
        hudAddMakers(hud);
    }
}

/* @implements main:02055D58 ds hudRemove */
void hudRemove(void)
{
    Hud *hud = gHud;
    if (hud != NULL) {
        if (hud != NULL) {
            hudDestroy(hud);
            objectFree(hud);
        }
        gHud = NULL;
    }
}

/* From here on the display there is; callers need not know it. */

/* @implements main:02055D7C ds hudUpdate */
void hudUpdate(void)
{
    hudUpdateWidgets(gHud);
}

/* @implements main:02055D8C ds hudGet */
Hud *hudGet(void)
{
    return gHud;
}

/* @implements main:02055D98 ds hudSend
   tells the first widget of a kind, whoever owns it */
void hudSend(s32 kind, s32 what, s32 value)
{
    hudTell(gHud, kind, ANY_OWNER, what, value);
}

/* @implements main:02055DB8 ds hudSendTo */
void hudSendTo(s32 kind, s32 owner, s32 what, s32 value)
{
    hudTell(gHud, kind, owner, what, value);
}

/* @implements main:02055DDC ds hudAdd */
HudWidget *hudAdd(s32 kind, s32 x, u16 y, s32 screen, s32 slide, s32 side, s32 frames, fx32 step)
{
    return hudAddWidget(gHud, kind, ANY_OWNER, x, y, screen, slide, side, frames, step);
}

/* @implements main:02055E10 ds hudAddFor */
HudWidget *hudAddFor(s32 kind, s32 owner, s32 x, u16 y, s32 screen, s32 slide, s32 side, s32 frames, fx32 step)
{
    return hudAddWidget(gHud, kind, owner, x, y, screen, slide, side, frames, step);
}

/* @implements main:02055E48 ds hudPlace */
void hudPlace(s32 kind, s32 x, u16 y)
{
    hudPlaceKind(gHud, kind, ANY_OWNER, x, y);
}

/* @implements main:02055E68 ds hudAddUsual
   comes and goes as hudSetSlide has said */
HudWidget *hudAddUsual(s32 kind, s32 x, u16 y, s32 screen, s32 side)
{
    Hud *hud = gHud;
    return hudAddWidget(hud, kind, ANY_OWNER, x, y, screen, hud->slide, side, hud->frames, hud->step);
}

/* @implements main:02055EA4 ds hudSetSlide */
void hudSetSlide(s32 slide, s32 frames, fx32 step)
{
    hudSetUsual(gHud, slide, frames, step);
}

/* @implements main:02055EC0 ds hudDrop */
void hudDrop(s32 kind, s32 owner)
{
    hudRemoveKind(gHud, kind, owner);
}

/* @implements main:02055ED8 ds hudFind */
HudWidget *hudFind(s32 kind, s32 owner)
{
    return hudFindWidget(gHud, kind, owner);
}

/* @implements main:02055EF0 ds hudDrawDigit */
void hudDrawDigit(s32 digit, s32 x, s32 y, u8 flip)
{
    hudDigitsDraw(gHud->digits, digit, x, y, flip);
}

/* @implements main:02055F18 ds hudWidgetListAdd */
void hudWidgetListAdd(HudWidgetList *self, HudWidget *widget)
{
    if (self->tail != NULL) {
        widget->prev = self->tail;
        self->tail->next = widget;
    } else {
        self->head = widget;
    }
    self->tail = widget;
    self->count++;
}

/* @implements main:02055F34 ds hudWidgetListRemove */
void hudWidgetListRemove(HudWidgetList *self, HudWidget *widget)
{
    if (self->head == self->tail) {
        self->head = NULL;
        self->tail = NULL;
    } else if (self->head == widget) {
        HudWidget *next = widget->next;
        self->head = next;
        next->prev = NULL;
    } else if (self->tail == widget) {
        HudWidget *prev = widget->prev;
        self->tail = prev;
        prev->next = NULL;
    } else {
        HudWidget *prev = widget->prev;
        HudWidget *next = widget->next;
        prev->next = next;
        next->prev = prev;
    }
    widget->next = NULL;
    widget->prev = NULL;
    self->count--;
}

/* @implements main:02055F78 ds hudWidgetListClear */
void hudWidgetListClear(HudWidgetList *self)
{
    while (self->head != NULL)
        hudWidgetListRemove(self, self->head);
}

/* @implements main:02055F90 ds hudMapMake */
HudWidget *hudMapMake(HudMap *self, s32 widgetClass)
{
    HudMaker *maker = (HudMaker *) keyTableFind(self, widgetClass);
    if (maker != NULL)
        maker = (HudMaker *) ((u8 *) maker - 4);        /* from its link */
    if (maker != NULL)
        return ((HudMakerCalls *) maker)->make();
    return NULL;
}

/* @implements main:02055FB0 ds hudMapAdd */
void hudMapAdd(HudMap *self, s32 widgetClass, HudMaker *maker)
{
    s64 key = widgetClass;
    if (keyTableFind(self, key) == NULL) {
        maker->link.keyLow = (s32) key;
        maker->link.keyHigh = (s32) (key >> 32);
        HudMapLink *link = (HudMapLink *) maker;
        if (link != NULL)
            link = &maker->link;
        keyTableAdd(self, link);
    }
}
}
