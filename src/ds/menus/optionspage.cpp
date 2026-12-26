/* optionspage.cpp: page 1 of the front menu, the settings. Four rows: the rumble pak and the turned controls of the plane
   are on or off, the volumes of the music and of the effects are sliders of five steps. An arrow stands on each side of
   the chosen row. */
#include "ds.h"
#include "nitro.h"
#include "frontmenu.h"

extern "C" {

enum { OPTION_RUMBLE, OPTION_INVERT, OPTION_MUSIC, OPTION_EFFECTS, OPTION_COUNT };

typedef struct {
    s32 text;                       /* 0 */
    fx32 x;                         /* 4 */
    fx32 y;                         /* 8 */
    fx32 valueX;                    /* C */
    fx32 leftX;                     /* 10: the arrows */
    fx32 rightX;                    /* 14 */
} OptionRow;

/* The picture of a slider for each step from 0 to 5, then where the rows stand. */
typedef struct {
    u16 sliders[6];                 /* 0 */
    OptionRow rows[OPTION_COUNT];   /* C */
} OptionLayout;
extern OptionLayout optionLayout;               /* ov2:020FF3B8 */

/* the volume, 0 to 127, where the pen touches a slider; both sliders stand under each other */
#define SLIDER_VOLUME(x) (0x7F * FX_Div((x) - ((optionLayout.rows[OPTION_MUSIC].valueX >> 12) - 22), 44) >> 12)

extern struct {
    u8 music;                       /* 0: volumes, 0 to 127 */
    u8 effects;                     /* 1 */
    u8 invert;                      /* 2 */
    u8 rumble;                      /* 3 */
} gameOptions;

u8 soundGetVolumeOfStep(s32 step);                     /* the volume of a step */
void rumbleSwitchOn(void);                       /* rumble on */
void rumbleSwitchOff(void);                       /* off */
void rumbleStop(void);                       /* still */
void rumbleStartLight(s32 strength, s32 a);
void saveGame(void);

void optionsPlaceArrows(FrontMenu *self);
void optionsShowName(FrontMenu *self, s32 row);
void optionsShowValue(FrontMenu *self, s32 row);
void optionsControl(FrontMenu *self, s32 x, s32 y);
void optionsMakeArrows(FrontMenu *self);
void optionsRefreshValue(FrontMenu *self, s32 row);
void optionsChange(FrontMenu *self, s32 step);
u16 *optionsGetSwitchText(FrontMenu *self, s32 on);
s32 optionsGetVolumeStep(FrontMenu *self, u8 volume);

/* @implements ov2:020E241C ds optionsEnter */
void optionsEnter(FrontMenu *self)
{
    menuPagesAddTitle(self);
    menuPageAddBack(self, 1);
    for (s32 i = 0; i < OPTION_COUNT; i++) {
        optionsShowName(self, i);
        optionsShowValue(self, i);
    }
    optionsMakeArrows(self);
    optionsPlaceArrows(self);
    self->helpChanged = TRUE;
}

/* @implements ov2:020E245C ds optionsMakeArrows
   both use one picture, the right one turned over */
void optionsMakeArrows(FrontMenu *self)
{
    MenuIcon *arrow = (MenuIcon *) objectListMakeOwn(&self->objects, MENU_ICON, 4, 0, 0, 0);
    menuButtonSetProgress(arrow, &self->out);
    slideSet(&arrow->slide, SLIDE_ABOVE, 0, 0x1000);
    self->arrows[0] = arrow;
    menuIconSetPicture(self->arrows[0], 0x1226, 0x11F5, 1);

    arrow = (MenuIcon *) objectListMakeOwn(&self->objects, MENU_ICON, 4, 0, 0, 0);
    menuButtonSetProgress(arrow, &self->out);
    slideSet(&arrow->slide, SLIDE_ABOVE, 0, 0x1000);
    self->arrows[1] = arrow;
    menuIconSetPicture(self->arrows[1], 0x1226, 0x11F5, 1);
    spriteSetFlags(arrow->sprite, 1);
}

/* @implements ov2:020E24FC ds optionsPlaceArrows */
void optionsPlaceArrows(FrontMenu *self)
{
    fx32 y = optionLayout.rows[self->option].y;
    placedSetPos(self->arrows[0], optionLayout.rows[self->option].leftX, y, 0);
    placedSetPos(self->arrows[1], optionLayout.rows[self->option].rightX, y, 0);
}

/* @implements ov2:020E254C ds optionsShowName */
void optionsShowName(FrontMenu *self, s32 row)
{
    MenuLabel *name;
    if (self->optionNames[row]) {
        objectKill(self->optionNames[row]);
        self->optionNames[row] = NULL;
    }
    name = (MenuLabel *) objectListMakeOwn(&self->objects, MENU_LABEL, 4, optionLayout.rows[row].x, optionLayout.rows[row].y, 0);
    menuButtonSetProgress(name, &self->out);
    slideSet(&name->slide, SLIDE_LEFT, 0, 0x1000);
    menuLabelSetText(name, textGet(optionLayout.rows[row].text, NULL), 5, 1);
    name->align = 1;
    self->optionNames[row] = name;
}

/* @implements ov2:020E25E0 ds optionsShowValue
   the word ON or OFF, or the picture of a slider, made again */
void optionsShowValue(FrontMenu *self, s32 row)
{
    switch (row) {
    case OPTION_RUMBLE: {
        MenuLabel *value;
        menuLabelPointerRelease(&self->optionValues[row]);
        value = (MenuLabel *) objectListMakeOwn(&self->objects, MENU_LABEL, 4, optionLayout.rows[row].valueX,
                                            optionLayout.rows[row].y, 0);
        menuButtonSetProgress(value, &self->out);
        slideSet(&value->slide, SLIDE_ABOVE, 0, 0x1000);
        menuLabelSetText(value, optionsGetSwitchText(self, gameOptions.rumble), 5, 1);
        value->align = 0;
        self->optionValues[row] = value;
        break;
    }
    case OPTION_INVERT: {
        MenuLabel *value;
        menuLabelPointerRelease(&self->optionValues[row]);
        value = (MenuLabel *) objectListMakeOwn(&self->objects, MENU_LABEL, 4, optionLayout.rows[row].valueX,
                                            optionLayout.rows[row].y, 0);
        menuButtonSetProgress(value, &self->out);
        slideSet(&value->slide, SLIDE_ABOVE, 0, 0x1000);
        menuLabelSetText(value, optionsGetSwitchText(self, gameOptions.invert), 5, 1);
        value->align = 0;
        self->optionValues[row] = value;
        break;
    }
    case OPTION_MUSIC: {
        s32 step;
        MenuIcon *slider;
        menuIconPointerRelease(&self->optionSliders[row]);
        step = optionsGetVolumeStep(self, gameOptions.music);
        slider = (MenuIcon *) objectListMakeOwn(&self->objects, MENU_ICON, 4, optionLayout.rows[row].valueX,
                                            optionLayout.rows[row].y, 0);
        menuButtonSetProgress(slider, &self->out);
        slideSet(&slider->slide, SLIDE_BELOW, 0, 0x1000);
        menuIconSetPicture(slider, optionLayout.sliders[step], 0x123E, 1);
        self->optionSliders[row] = slider;
        break;
    }
    case OPTION_EFFECTS: {
        s32 step;
        MenuIcon *slider;
        menuIconPointerRelease(&self->optionSliders[row]);
        step = optionsGetVolumeStep(self, gameOptions.effects);
        slider = (MenuIcon *) objectListMakeOwn(&self->objects, MENU_ICON, 4, optionLayout.rows[row].valueX,
                                            optionLayout.rows[row].y, 0);
        menuButtonSetProgress(slider, &self->out);
        slideSet(&slider->slide, SLIDE_BELOW, 0, 0x1000);
        menuIconSetPicture(slider, optionLayout.sliders[step], 0x123E, 1);
        self->optionSliders[row] = slider;
        break;
    }
    }
}

/* @implements ov2:020E27D0 ds optionsUpdate
   the help line follows the chosen row; two sounds run while the volume of the effects is chosen, to be heard change */
void optionsUpdate(FrontMenu *self)
{
    s32 option = self->option;
    s32 x, y;
    if (menuPageGetTouch(self, &x, &y))
        optionsControl(self, x, y);
    if (self->helpChanged || option != self->option) {
        s32 text = -1;
        frontMenuMakeHelp(self);
        switch (self->option) {
        case OPTION_RUMBLE:
            text = 0x14B7;
            break;
        case OPTION_INVERT:
            text = 0x14B8;
            break;
        case OPTION_MUSIC:
            text = 0x14B9;
            break;
        case OPTION_EFFECTS:
            text = 0x14BA;
            break;
        }
        menuLabelSetText(self->help, textGet(text, NULL), 5, 0);
        self->helpChanged = FALSE;
    }
    if (self->option == OPTION_EFFECTS) {
        if (!self->testSounds[0]) {
            self->testSounds[0] = soundPlay(0x14, FX_MulFunc(0x7F000, 0x20), 3, 0, 0x40, 0x1000, 1, 0);
            self->testSounds[1] = soundPlay(0x12, FX_MulFunc(0x7F000, 0x20), 3, 0, 0x40, 0x1000, 1, 0);
        }
        if (self->testSounds[0]) {
            soundSetVolume(self->testSounds[0], FX_MulFunc(0x7F000, 0x20));
            soundSetVolume(self->testSounds[1], FX_MulFunc(0x7F000, 0x20));
        }
    } else if (self->testSounds[0]) {
        soundStop(self->testSounds[0]);
        soundStop(self->testSounds[1]);
        self->testSounds[0] = 0;
        self->testSounds[1] = 0;
    }
}

/* @implements ov2:020E292C ds optionsLeave */
void optionsLeave(FrontMenu *self)
{
    for (s32 i = 0; i < OPTION_COUNT; i++) {
        menuLabelPointerRelease(&self->optionValues[i]);
        menuIconPointerRelease(&self->optionSliders[i]);
        if (self->optionNames[i]) {
            objectKill(self->optionNames[i]);
            self->optionNames[i] = NULL;
        }
    }
    for (s32 i = 0; i < 2; i++)
        menuIconPointerRelease(&self->arrows[i]);
    if (self->testSounds[0]) {
        soundStop(self->testSounds[0]);
        soundStop(self->testSounds[1]);
        self->testSounds[0] = 0;
        self->testSounds[1] = 0;
    }
    menuLabelPointerRelease(&self->help);
}

static inline BOOL touches(s32 x, s32 y, Object *thing, s32 halfWidth, s32 halfHeight)
{
    return isNearMiddle(x, y, thing->pos.x >> 12, thing->pos.y >> 12, halfWidth, halfHeight);
}

/* @implements ov2:020E29C0 ds optionsControl
   the pad moves up and down and changes the value; the pen may touch an arrow or a value, and pull a slider */
void optionsControl(FrontMenu *self, s32 x, s32 y)
{
    u16 pressed = self->pad.pressed;
    s32 i;
    BOOL moved = FALSE;
    MenuIcon *arrow;
    if (menuPageIsBack(self, x, y)) {
        soundMenuBack();
        frontMenuLeavePage(self);
        saveGame();
    } else {
        if (pressed & MENU_KEY_DOWN) {
            self->option++;
            if (self->option >= OPTION_COUNT)
                self->option = 0;
            moved = TRUE;
            soundMenuMove();
        }
        if (pressed & MENU_KEY_UP) {
            self->option--;
            if (self->option < 0)
                self->option = OPTION_COUNT - 1;
            moved = TRUE;
            soundMenuMove();
        }
        arrow = self->arrows[0];
        if ((touchIsPressed() && touches(x, y, arrow, 12, 12)) || (pressed & MENU_KEY_LEFT)) {
            optionsChange(self, -1);
            optionsRefreshValue(self, self->option);
            soundMenuMove();
        }
        arrow = self->arrows[1];
        if ((touchIsPressed() && touches(x, y, arrow, 12, 12)) || (pressed & (MENU_KEY_RIGHT | MENU_KEY_A))) {
            optionsChange(self, 1);
            optionsRefreshValue(self, self->option);
            soundMenuMove();
        }
        for (i = 0; i < OPTION_COUNT; i++) {
            switch (i) {
            case OPTION_RUMBLE: {
                MenuLabel *value = self->optionValues[i];
                if (touchIsPressed() && touches(x, y, value, 24, 12)) {
                    self->option = OPTION_RUMBLE;
                    optionsChange(self, 1);
                    optionsRefreshValue(self, self->option);
                    moved = TRUE;
                    soundMenuMove();
                }
                break;
            }
            case OPTION_INVERT: {
                MenuLabel *value = self->optionValues[i];
                if (touchIsPressed() && touches(x, y, value, 24, 12)) {
                    self->option = OPTION_INVERT;
                    optionsChange(self, 1);
                    optionsRefreshValue(self, self->option);
                    moved = TRUE;
                    soundMenuMove();
                }
                break;
            }
            case OPTION_MUSIC:
                if (touches(x, y, self->optionSliders[i], 22, 12)) {
                    s32 volume = SLIDER_VOLUME(x);
                    gameOptions.music = soundGetVolumeOfStep(optionsGetVolumeStep(self, volume));
                    musicSetVolume(gameOptions.music, 0);
                    self->option = OPTION_MUSIC;
                    optionsRefreshValue(self, self->option);
                    moved = TRUE;
                }
                break;
            case OPTION_EFFECTS:
                if (touches(x, y, self->optionSliders[i], 22, 12)) {
                    s32 volume = SLIDER_VOLUME(x);
                    gameOptions.effects = soundGetVolumeOfStep(optionsGetVolumeStep(self, volume));
                    soundSetEffectsVolume(FX_Div(gameOptions.effects, 0x7F), 0);
                    self->option = OPTION_EFFECTS;
                    optionsRefreshValue(self, self->option);
                    moved = TRUE;
                }
                break;
            }
        }
    }
    if (moved)
        optionsPlaceArrows(self);
}

/* @implements ov2:020E2C88 ds optionsRefreshValue */
void optionsRefreshValue(FrontMenu *self, s32 row)
{
    switch (row) {
    case OPTION_RUMBLE:
    case OPTION_INVERT:
    case OPTION_MUSIC:
    case OPTION_EFFECTS:
        optionsShowValue(self, row);
        break;
    }
}

/* @implements ov2:020E2CA8 ds optionsChange
   turns the switch of the chosen row, or moves its slider by a step */
void optionsChange(FrontMenu *self, s32 step)
{
    s32 volume;
    switch (self->option) {
    case OPTION_RUMBLE:
        gameOptions.rumble = !gameOptions.rumble;
        if (gameOptions.rumble) {
            rumbleSwitchOn();
            rumbleStartLight(0xAA8, 2);
        } else {
            rumbleStop();
            rumbleSwitchOff();
        }
        break;
    case OPTION_INVERT:
        gameOptions.invert = !gameOptions.invert;
        break;
    case OPTION_MUSIC:
        volume = optionsGetVolumeStep(self, gameOptions.music);
        volume += step;
        if (volume < 0)
            volume = 0;
        else if (volume > 5)
            volume = 5;
        gameOptions.music = soundGetVolumeOfStep(volume);
        musicSetVolume(gameOptions.music, 0);
        break;
    case OPTION_EFFECTS:
        volume = optionsGetVolumeStep(self, gameOptions.effects);
        volume += step;
        if (volume < 0)
            volume = 0;
        else if (volume > 5)
            volume = 5;
        gameOptions.effects = soundGetVolumeOfStep(volume);
        soundSetEffectsVolume(FX_Div(gameOptions.effects, 0x7F), 0);
        break;
    }
}

/* @implements ov2:020E2D6C ds optionsGetSwitchText
   ON or OFF */
u16 *optionsGetSwitchText(FrontMenu *self, s32 on)
{
    return textGet(on ? 0x125C : 0x125D, NULL);
}

/* @implements ov2:020E2D88 ds optionsGetVolumeStep
   the nearest of the steps 0 to 5 for a volume of 0 to 127: one step is 25.4 */
s32 optionsGetVolumeStep(FrontMenu *self, u8 volume)
{
    return (FX_Div(volume << 12, 0x19666) + 0x800) >> 12;
}

}
