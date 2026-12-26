/* raceoptions.cpp: the page with the options of a race: weapons and drivers of the computer on or off, and a third line,
   mirrored tracks, that the page has but does not count. The chosen line stands between two arrows; either arrow turns
   its value over. */
#include "ds.h"
#include "nitro.h"
#include "frontscreen.h"

typedef struct OptionRow {
    s32 text;                                   /* 00 */
    fx32 nameX;                                 /* 04 */
    fx32 y;                                     /* 08 */
    fx32 valueX;                                /* 0C */
    fx32 leftX, rightX;                         /* 10, 14: the arrows */
} OptionRow;                                    /* 18 */

struct RaceOptions : Frontend {
    u8 pad3C4[0x15C];
    Widget *help;                               /* 520 */
    u8 helpIsOld;                               /* 524 */
    u8 pad525[0x63];
    Widget *arrows[2];                          /* 588 */
    u8 pad590[0x60];
    Widget *names[3];                           /* 5F0 */
    Widget *values[3];                          /* 5FC */
    u8 pad608[4];
    s32 selected;                               /* 60C */
    const OptionRow *rows;                      /* 610 */
    s32 count;                                  /* 614 */
};

typedef struct {
    u8 pad00[0xC];
    u8 weapons;                                 /* C */
    u8 drivers;                                 /* D */
    u8 padE;
    u8 mirrored;                                /* F */
} RaceSettings;

extern "C" {

extern RaceSettings gOwnChoice;
extern const OptionRow raceOptionRows[2];
extern const OptionRow raceOptionValueRows[3];

void saveGame(void);
void menuPagesAddTitle(RaceOptions *self);
void optionsMakeArrows(RaceOptions *self);              /* makes the arrows */
const u16 *optionsGetSwitchText(RaceOptions *self, s32 on);        /* ON or OFF */
void frontMenuLeavePage(RaceOptions *self);
void frontMenuMakeHelp(RaceOptions *self);              /* makes the help anew */

void raceOptionsPlaceArrows(RaceOptions *self);
void raceOptionsControl(RaceOptions *self, s32 x, s32 y);
void raceOptionsToggle(RaceOptions *self);
void raceOptionsShowRow(RaceOptions *self, s32 row);
void raceOptionsMakeName(RaceOptions *self, s32 row);
void raceOptionsMakeValue(RaceOptions *self, s32 row);

/* @implements ov2:020F2294 ds raceOptionsStart */
void raceOptionsStart(RaceOptions *self)
{
    menuPagesAddTitle(self);
    menuPageAddBack(self, TRUE);
    self->count = 2;
    self->rows = raceOptionRows;
    for (s32 i = 0; i < self->count; i++) {
        raceOptionsMakeName(self, i);
        raceOptionsMakeValue(self, i);
    }
    optionsMakeArrows(self);
    raceOptionsPlaceArrows(self);
    self->helpIsOld = 1;
}

/* @implements ov2:020F22F4 ds raceOptionsPlaceArrows */
void raceOptionsPlaceArrows(RaceOptions *self)
{
    fx32 y = self->rows[self->selected].y;

    placedSetPos(self->arrows[0], self->rows[self->selected].leftX, y, 0);
    placedSetPos(self->arrows[1], self->rows[self->selected].rightX, y, 0);
}

/* @implements ov2:020F2340 ds raceOptionsUpdate */
void raceOptionsUpdate(RaceOptions *self)
{
    s32 last = self->selected;
    s32 x, y;

    if (menuPageGetTouch(self, &x, &y)) {
        raceOptionsControl(self, x, y);
    }
    if (self->helpIsOld || last != self->selected) {
        s32 text = -1;

        frontMenuMakeHelp(self);
        switch (self->selected) {
        case 0:
            text = 0x14B4;
            break;
        case 1:
            text = 0x14B5;
            break;
        case 2:
            text = 0x14B6;
            break;
        }
        menuLabelSetText(self->help, textGet(text, 0), 5, 0);
        self->helpIsOld = 0;
    }
}

/* @implements ov2:020F23CC ds raceOptionsStop */
void raceOptionsStop(RaceOptions *self)
{
    for (s32 i = 0; i < self->count; i++) {
        menuLabelPointerRelease(&self->values[i]);
        menuLabelPointerRelease(&self->names[i]);
    }
    for (s32 i = 0; i < 2; i++) {
        menuIconPointerRelease(&self->arrows[i]);
    }
    menuLabelPointerRelease(&self->help);
}

#define raceOptionsTouches(widget, x, y, halfWidth, halfHeight) \
    (touchIsPressed() && isNearMiddle(x, y, (widget)->pos.x >> 12, (widget)->pos.y >> 12, halfWidth, halfHeight))

/* @implements ov2:020F2428 ds raceOptionsControl */
void raceOptionsControl(RaceOptions *self, s32 x, s32 y)
{
    u32 pressed = self->pressed;
    BOOL moved = FALSE;

    if (menuPageIsBack(self, x, y)) {
        soundMenuBack();
        frontMenuLeavePage(self);
        saveGame();
    } else {
        if (pressed & KEY_DOWN) {
            self->selected++;
            if (self->selected >= self->count) {
                self->selected = 0;
            }
            moved = TRUE;
            soundMenuMove();
        }
        if (pressed & KEY_UP) {
            self->selected--;
            if (self->selected < 0) {
                self->selected = self->count - 1;
            }
            moved = TRUE;
            soundMenuMove();
        }
        Widget *left = self->arrows[0];

        if (raceOptionsTouches(left, x, y, 0xC, 0xC) || (pressed & KEY_LEFT)) {
            raceOptionsToggle(self);
            raceOptionsShowRow(self, self->selected);
            soundMenuMove();
        }
        Widget *right = self->arrows[1];

        if (raceOptionsTouches(right, x, y, 0xC, 0xC) || (pressed & (KEY_RIGHT | KEY_A))) {
            raceOptionsToggle(self);
            raceOptionsShowRow(self, self->selected);
            soundMenuMove();
        }
        for (s32 i = 0; i < self->count; i++) {
            switch (i) {
            case 0:
            case 1:
            case 2: {
                Widget *value = self->values[i];

                if (raceOptionsTouches(value, x, y, 0x18, 0xC)) {
                    self->selected = i;
                    raceOptionsToggle(self);
                    raceOptionsShowRow(self, self->selected);
                    moved = TRUE;
                    soundMenuMove();
                }
                break;
            }
            }
        }
    }
    if (moved) {
        raceOptionsPlaceArrows(self);
    }
}

/* @implements ov2:020F25AC ds raceOptionsToggle */
void raceOptionsToggle(RaceOptions *self)
{
    switch (self->selected) {
    case 0:
        gOwnChoice.weapons = !gOwnChoice.weapons;
        break;
    case 1:
        gOwnChoice.drivers = !gOwnChoice.drivers;
        break;
    case 2:
        gOwnChoice.mirrored = !gOwnChoice.mirrored;
        break;
    }
}

/* @implements ov2:020F2604 ds raceOptionsShowRow */
void raceOptionsShowRow(RaceOptions *self, s32 row)
{
    switch (row) {
    case 0:
    case 1:
    case 2:
        raceOptionsMakeValue(self, row);
        break;
    }
}

/* @implements ov2:020F2618 ds raceOptionsMakeName
   comes in from the left */
void raceOptionsMakeName(RaceOptions *self, s32 row)
{
    Widget *name;

    menuLabelPointerRelease(&self->names[row]);
    name = objectListMakeOwn(self->objects, 0x129, 4, self->rows[row].nameX, self->rows[row].y, 0);
    menuButtonSetProgress(name, &self->out);
    slideSet(&((TextWidget *) name)->slide, 4, 0, FX_ONE);
    menuLabelSetText(name, textGet(self->rows[row].text, 0), 5, 1);
    ((TextWidget *) name)->align = 1;
    self->names[row] = name;
}

/* @implements ov2:020F269C ds raceOptionsMakeValue
   ON or OFF; comes in from the right */
void raceOptionsMakeValue(RaceOptions *self, s32 row)
{
    Widget *value;

    switch (row) {
    case 0:
        menuLabelPointerRelease(&self->values[row]);
        value = objectListMakeOwn(self->objects, 0x129, 4, self->rows[row].valueX, self->rows[row].y, 0);
        menuButtonSetProgress(value, &self->out);
        slideSet(&((TextWidget *) value)->slide, 3, 0, FX_ONE);
        menuLabelSetText(value, optionsGetSwitchText(self, gOwnChoice.weapons), 5, 1);
        ((TextWidget *) value)->align = 0;
        self->values[row] = value;
        break;
    case 1:
        menuLabelPointerRelease(&self->values[row]);
        value = objectListMakeOwn(self->objects, 0x129, 4, self->rows[row].valueX, self->rows[row].y, 0);
        menuButtonSetProgress(value, &self->out);
        slideSet(&((TextWidget *) value)->slide, 3, 0, FX_ONE);
        menuLabelSetText(value, optionsGetSwitchText(self, gOwnChoice.drivers), 5, 1);
        ((TextWidget *) value)->align = 0;
        self->values[row] = value;
        break;
    case 2:
        menuLabelPointerRelease(&self->values[row]);
        value = objectListMakeOwn(self->objects, 0x129, 4, raceOptionValueRows[row].valueX, raceOptionValueRows[row].y, 0);
        menuButtonSetProgress(value, &self->out);
        slideSet(&((TextWidget *) value)->slide, 3, 0, FX_ONE);
        menuLabelSetText(value, optionsGetSwitchText(self, gOwnChoice.mirrored), 5, 1);
        ((TextWidget *) value)->align = 0;
        self->values[row] = value;
        break;
    }
}

}
