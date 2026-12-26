/* startplay.cpp: what the player does on the lower screen before the start: the car's wheel is spun with strokes,
   the plane's propeller with circles, the hovercraft's fan by blowing at the microphone. All feed one number, the power,
   which runs down by itself; eighteen lamps and the engine's sound show it, and it becomes the boost at the start. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "startplay.h"

extern u8 vtStartPlay[], vtStartPlayHover[];
extern const s16 startLampPowers[START_LAMPS];       /* the power that lights each lamp */
extern const s16 startLampBoosts[START_LAMPS];       /* the boost for it, 0x1000 all */
extern u8 gPad[];                         /* who listens to the buttons */
extern void *gScene;                        /* the race */

extern StartPlay *objectInit(void *self);
extern void objectDestroy2(void *self);
extern void objectFree(void *p);
extern s32 fxClamp(s32 x, s32 low, s32 high);     /* held between */
extern void spriteListInit(StartSpriteList *list);
extern void spriteListDestroy(StartSpriteList *list);
extern void spriteListDraw(StartSpriteList *list);       /* drawn */
extern void spriteListRemoveAll(StartSpriteList *list, s32 a);        /* all let go of */
extern void spriteListSetOrder(StartSpriteList *list, StartSprite *sprite, s32 layer, s32 order);
extern StartSprite *spriteListAddAt(StartSpriteList *list, s32 picture, s32 palette, s32 x, s32 y, s32 a);
extern StartSprite *spriteListAddTextAt(StartSpriteList *list, void *text, s32 font, s32 x, s32 y, s32 a);
extern void textSpriteCentreAt(StartSprite *text, s32 x, s32 y);     /* its middle there */
extern void *textGet(s32 text, s32 a);
extern void spriteSetFlags(StartSprite *sprite, s32 flags);      /* set; 0x40 hidden */
extern void spriteClearFlags(StartSprite *sprite, s32 flags);      /* cleared */
extern void spriteSetPriority(StartSprite *sprite, s32 priority);
extern void spriteSetSize(StartSprite *sprite, fx32 scaleX, fx32 scaleY, s32 angle);
extern void spriteSetFrame(StartSprite *sprite, s32 frame);
extern void spritePlay(StartSprite *sprite, fx32 frames);    /* the picture goes on by so many */
extern void spriteDrawAt(StartSprite *sprite, s32 x, s32 y, s32 a);
extern void bgSetInit(void *icons);
extern void bgSetDestroy(void *icons);
extern void bgSetLoadNumber(void *icons, s32 kind, s32 a);
extern void bgSetScroll(void *icons, s32 x, s32 y);
extern void bgSetFlush(void *icons);
extern void padAddUser(void *buttons, StartButtons *self, s32 order);
extern void padRemoveUser(void *buttons, StartButtons *self);
extern void padReadUser(void *buttons, StartButtons *self);
extern BOOL touchRead(s32 *x, s32 *y);      /* where the stylus is, read now */
extern u8 touchIsDown(void);                  /* is it down? */
extern u8 touchIsPressed(void);                  /* since this frame? */
extern void touchGetPlace(s32 *x, s32 *y);
extern BOOL freezeIsOn(void);                /* is the game stopped? */
extern BOOL freezeHas(s32 by);
extern void *raceGetCountdown(void *race);
extern void pauseMenuSetFade(void *panel, s32 a, s32 b, s32 which);
extern void gameSceneSetFadeStep(void *race, fx32 power);
extern void gameSceneFadeTo(void *race, s32 which, fx32 a, s32 b);
extern s32 soundPlay(s16 sound, s32 volume, s32 a, s32 pitch, s32 pan, fx32 speed, s32 loop, s32 b);
extern void soundStop(s32 sound);
extern void soundSetVolume(s32 sound, s32 volume);
extern void soundSetPitch(s32 sound, s32 pitch);
extern void soundMicInit(void);                /* the microphone: on */
extern void soundMicFree(void);                /* off */
extern void soundMicListen(s32 rate);            /* it listens */
extern void soundMicStop(void);                /* no more */
extern void soundMicGetHistogram(s32 **spectrum, s32 *count);
extern fx32 fxApproach(fx32 now, fx32 to, fx32 part);
extern s32 divideS32(s32 a, s32 b);

fx32 startPlayFindLevel(StartPlay *self, const s16 *limits);
void startPlayCarStroke(StartPlayCar *self);
void startPlayPlaneTurn(StartPlayPlane *self);
s32 startPlayPlaneGetQuarter(StartPlayPlane *self, s32 x, s32 y);
void startPlayHoverBlow(StartPlayHover *self);

/* @implements main:020272C4 ds startPlayInit */
StartPlay *startPlayInit(StartPlay *self)
{
    objectInit(self);
    *(void **) self = vtStartPlay;
    spriteListInit(&self->sprites);
    bgSetInit(self->icons);
    self->buttons.next = NULL;
    self->buttons.prev = NULL;
    self->buttons.pressed = 0;
    self->buttons.held = 0;
    self->buttons.mask = 0x2FFF;
    return self;
}

/* @implements main:02027310 ds startPlayDestroy */
StartPlay *startPlayDestroy(StartPlay *self)
{
    *(void **) self = vtStartPlay;
    spriteListRemoveAll(&self->sprites, 1);
    soundStop(self->sound);
    padRemoveUser(gPad, &self->buttons);
    bgSetDestroy(self->icons);
    spriteListDestroy(&self->sprites);
    objectDestroy2(self);
    return self;
}

/* @implements main:02027358 ds startPlayDelete */
StartPlay *startPlayDelete(StartPlay *self)
{
    *(void **) self = vtStartPlay;
    spriteListRemoveAll(&self->sprites, 1);
    soundStop(self->sound);
    padRemoveUser(gPad, &self->buttons);
    bgSetDestroy(self->icons);
    spriteListDestroy(&self->sprites);
    objectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:020273A8 ds startPlayDestroyBase */
StartPlay *startPlayDestroyBase(StartPlay *self)
{
    *(void **) self = vtStartPlay;
    spriteListRemoveAll(&self->sprites, 1);
    soundStop(self->sound);
    padRemoveUser(gPad, &self->buttons);
    bgSetDestroy(self->icons);
    spriteListDestroy(&self->sprites);
    objectDestroy2(self);
    return self;
}

/* @implements main:020273F0 ds startPlayHide */
void startPlayHide(StartPlay *self)
{
    s32 i;

    spriteListRemoveAll(&self->sprites, 1);
    self->message = NULL;
    for (i = 0; i < START_LAMPS; i++)
        self->lamps[i] = NULL;
}

/* @implements main:02027414 ds startPlayStart */
void startPlayStart(StartPlay *self)
{
    s32 i;

    GXS_SetVisiblePlane(0x11);
    padAddUser(gPad, &self->buttons, 8);
    self->buttons.mask = 0x2FFF;
    for (i = 0; i < START_LAMPS; i++)
        self->lamps[i] = NULL;
    self->power = 0;
    self->message = NULL;
    self->messageTime = 100;
    self->running = 0;
    self->messageHidden = 0;
}

/* @implements main:0202747C ds startPlayReadButtons */
void startPlayReadButtons(StartPlay *self)
{
    padReadUser(gPad, &self->buttons);
}

/* @implements main:02027490 ds startPlayDraw
   nothing is kept while the game is stopped */
void startPlayDraw(StartPlay *self)
{
    if (!freezeIsOn())
        spriteListDraw(&self->sprites);
    else
        spriteListRemoveAll(&self->sprites, 1);
}

/* @implements main:020274B4 ds startPlayBegin */
void startPlayBegin(StartPlay *self)
{
    self->running = 1;
    if (freezeHas(2)) {
        pauseMenuSetFade(raceGetCountdown(gScene), 0, 0x3000, 1);
    } else {
        gameSceneSetFadeStep(gScene, 0x3000);
        gameSceneFadeTo(gScene, 1, 0, 1);
    }
}

/* @implements main:020274FC ds startPlaySetMessage */
void startPlaySetMessage(StartPlay *self, s32 text)
{
    self->messageText = text;
}

/* @implements main:02027504 ds startPlayUpdateMessage
   what to do, blinking for a hundred frames */
void startPlayUpdateMessage(StartPlay *self)
{
    if (!self->running)
        return;
    if (self->messageTime) {
        if (!self->message) {
            self->message = spriteListAddTextAt(&self->sprites, textGet(self->messageText, 0), 4, 0, 0, 1);
            textSpriteCentreAt(self->message, 128, 96);
            spriteSetFlags(self->message, 0x40);
            spriteListSetOrder(&self->sprites, self->message, 0, 0);
        }
        if (!(self->messageTime & 3)) {
            if (self->messageHidden) {
                spriteSetFlags(self->message, 0x40);
                self->messageHidden = 0;
            } else {
                spriteClearFlags(self->message, 0x40);
                self->messageHidden = 1;
            }
        }
        self->messageTime--;
    } else if (self->message) {
        self->message->destroy();
        self->message = NULL;
    }
}

/* @implements main:020275E0 ds startPlayMakeLamps */
void startPlayMakeLamps(StartPlay *self, s32 x)
{
    s32 i;

    for (i = 0; i < START_LAMPS; i++) {
        if (!self->lamps[i]) {
            self->lamps[i] = spriteListAddAt(&self->sprites, 0x43A, 0x439, x, 169, 1);
            spriteSetFrame(self->lamps[i], i);
            spriteSetFlags(self->lamps[i], 0x40);
            spriteSetPriority(self->lamps[i], 2);
        }
    }
}

/* @implements main:02027630 ds startPlayUpdateLamps */
void startPlayUpdateLamps(StartPlay *self)
{
    s32 i;

    for (i = 0; i < START_LAMPS; i++) {
        if (self->power > startLampPowers[i])
            spriteClearFlags(self->lamps[i], 0x40);
        else
            spriteSetFlags(self->lamps[i], 0x40);
    }
}

/* @implements main:02027668 ds startPlayUpdateSound
   louder and higher with the power, the pitch from low to high */
void startPlayUpdateSound(StartPlay *self, s32 sound, s32 low, s32 high)
{
    if (!self->sound) {
        self->sound = soundPlay(sound, 0xB33, 3, low, 0x40, 0x1000, 0, 0);
        self->pitch = low;
    } else {
        fx32 level = startPlayFindLevel(self, startLampPowers);
        s32 volume = FX_MulFunc(level, 0x4CD);

        self->pitch = fxApproach(self->pitch, low + FX_MulFunc(level, high - low), 0x4CD);
        soundSetVolume(self->sound, volume + 0xB33);
        soundSetPitch(self->sound, self->pitch);
    }
}

/* @implements main:02027700 ds startPlayFindLevel
   the boost for the lamps that are lit */
fx32 startPlayFindLevel(StartPlay *self, const s16 *limits)
{
    fx32 level = 0;
    s32 i;

    for (i = 1; i < START_LAMPS; i++) {
        if (self->power < limits[i])
            break;
        level = startLampBoosts[i];
    }
    return level > 0x1000 ? 0x1000 : level;
}

/* @implements main:02027738 ds startPlayGetLevel */
fx32 startPlayGetLevel(StartPlay *self)
{
    return startPlayFindLevel(self, startLampPowers);
}

/* @implements main:02027748 ds startPlayCarStart */
void startPlayCarStart(StartPlayCar *self)
{
    startPlayStart(self);
    bgSetLoadNumber(self->icons, 5, 1);
    bgSetScroll(self->icons, 0, 0);
    bgSetFlush(self->icons);
    startPlaySetMessage(self, 0x1183);
    self->tyre = NULL;
    self->rim = NULL;
    self->stroking = 0;
    self->strokeFrom = 0;
    self->strokeTo = 0;
}

/* @implements main:0202779C ds startPlayCarHide */
void startPlayCarHide(StartPlayCar *self)
{
    startPlayHide(self);
    self->tyre = NULL;
    self->rim = NULL;
}

/* @implements main:020277B4 ds startPlayCarUpdate */
void startPlayCarUpdate(StartPlayCar *self)
{
    if (freezeHas(2))
        return;
    startPlayReadButtons(self);
    if (!self->tyre) {
        self->tyre = spriteListAddAt(&self->sprites, 0x3E9, 0x3E8, 120, 100, 1);
        self->rim = spriteListAddAt(&self->sprites, 0x3F5, 0x3F4, 120, 100, 1);
        self->arrows[0] = spriteListAddAt(&self->sprites, 0x1185, 0x907, 0, 0, 1);
        self->arrows[1] = spriteListAddAt(&self->sprites, 0x1185, 0x907, 0, 0, 1);
        self->arrows[0]->moveTo(0xBA000, 0x64000);
        self->arrows[1]->moveTo(0x32000, 0x64000);
        spriteSetFlags(self->arrows[0], 2);
        spriteSetFlags(self->arrows[1], 2);
        spriteListSetOrder(&self->sprites, self->arrows[0], 0, 0);
        spriteListSetOrder(&self->sprites, self->arrows[1], 0, 0);
    }
    if (self->running) {
        s32 before;

        self->updateMessage();
        startPlayCarStroke(self);
        before = self->power;
        self->power *= 0xF8C;
        self->power >>= 12;
        spritePlay(self->tyre, before);
        spritePlay(self->rim, before);
        if (!self->lamps[0])
            startPlayMakeLamps(self, 220);
        self->updateLamps();
        startPlayUpdateSound(self, 0x12, -2000, 5000);
    }
    startPlayDraw(self);
}

/* @implements main:02027944 ds startPlayCarStroke
   a stroke down gives power when the stylus is lifted, 13 for each line */
void startPlayCarStroke(StartPlayCar *self)
{
    s32 x, y;

    touchGetPlace(&x, &y);
    if (self->stroking == 1) {
        if (touchIsDown()) {
            self->strokeTo = y;
            if (self->strokeTo < self->strokeFrom)
                self->strokeFrom = self->strokeTo;
        } else {
            s32 length;

            self->stroking = 0;
            length = self->strokeTo - self->strokeFrom;
            if (length > 0)
                self->power += length * 13;
        }
    } else if (touchIsPressed()) {
        self->strokeFrom = y;
        self->strokeTo = self->strokeFrom;
        self->stroking = 1;
    }
}

/* @implements main:020279D8 ds startPlayCarUpdateMessage */
void startPlayCarUpdateMessage(StartPlayCar *self)
{
    startPlayUpdateMessage(self);
    if (self->message)
        textSpriteCentreAt(self->message, 115, 100);
}

/* @implements main:020279F4 ds startPlayPlaneStart */
void startPlayPlaneStart(StartPlayPlane *self)
{
    startPlayStart(self);
    bgSetLoadNumber(self->icons, 5, 1);
    bgSetScroll(self->icons, 0, 0);
    bgSetFlush(self->icons);
    startPlaySetMessage(self, 0x1183);
    self->propeller = NULL;
}

/* @implements main:02027A30 ds startPlayPlaneHide */
void startPlayPlaneHide(StartPlayPlane *self)
{
    startPlayHide(self);
    self->propeller = NULL;
}

/* @implements main:02027A40 ds startPlayPlaneUpdate */
void startPlayPlaneUpdate(StartPlayPlane *self)
{
    if (freezeHas(2))
        return;
    startPlayReadButtons(self);
    if (!self->propeller) {
        self->propeller = spriteListAddAt(&self->sprites, 0x442, 0x441, 115, 100, 1);
        self->arrows[0] = spriteListAddAt(&self->sprites, 0x8FC, 0x907, 0, 0, 1);
        self->arrows[1] = spriteListAddAt(&self->sprites, 0x8FC, 0x907, 0, 0, 1);
        self->arrows[0]->moveTo(0xB0000, 0x2B000);
        self->arrows[1]->moveTo(0x3A000, 0x9D000);
        spriteSetSize(self->arrows[0], 0x1000, 0x1000, 0xF1B8);
        spriteSetSize(self->arrows[1], 0x1000, 0x1000, 0x71C0);
        spriteListSetOrder(&self->sprites, self->arrows[0], 0, 0);
        spriteListSetOrder(&self->sprites, self->arrows[1], 0, 0);
    }
    if (self->running) {
        s32 turn;

        self->updateMessage();
        startPlayPlaneTurn(self);
        turn = self->power << 1;
        self->power *= 0xF3C;
        self->power >>= 12;
        spritePlay(self->propeller, turn);
        if (!self->lamps[0])
            startPlayMakeLamps(self, 220);
        self->updateLamps();
        startPlayUpdateSound(self, 0x10E, -2000, 7000);
    }
    startPlayDraw(self);
}

/* @implements main:02027BBC ds startPlayPlaneTurn
   each step to the next quarter gives power: 750 when it took less than three frames, half of it up to six */
void startPlayPlaneTurn(StartPlayPlane *self)
{
    s32 x, y;

    touchRead(&x, &y);
    if (touchIsDown()) {
        s32 quarter = startPlayPlaneGetQuarter(self, x, y);
        s32 last;

        self->quarterTime++;
        last = self->quarter;
        if (last != quarter) {
            if ((quarter == 1 && last == 0) || (quarter == 2 && last == 1) || (quarter == 3 && last == 2)
                || (quarter == 0 && last == 3)) {
                if (self->quarterTime < 7) {
                    if (self->quarterTime < 3)
                        self->power += 750;
                    else
                        self->power += 375;
                }
            }
            self->quarter = quarter;
            self->quarterTime = 0;
        }
    } else if (touchIsPressed()) {
        self->quarter = startPlayPlaneGetQuarter(self, x, y);
        self->quarterTime = 0;
    } else {
        self->quarter = -1;
    }
}

/* @implements main:02027C8C ds startPlayPlaneGetQuarter
   against the clock from the upper right: 0 to 3 */
s32 startPlayPlaneGetQuarter(StartPlayPlane *self, s32 x, s32 y)
{
    StartSprite *middle = self->propeller;

    if (x < middle->x >> 12) {
        if (y < middle->y >> 12)
            return 1;
        return 2;
    }
    if (y < middle->y >> 12)
        return 0;
    return 3;
}

/* @implements main:02027CB8 ds startPlayHoverStart */
void startPlayHoverStart(StartPlayHover *self)
{
    startPlayStart(self);
    bgSetLoadNumber(self->icons, 3, 1);
    bgSetScroll(self->icons, 0, 0);
    bgSetFlush(self->icons);
    startPlaySetMessage(self, 0x1182);
    self->fan = NULL;
    soundMicInit();
    soundMicListen(4000);
    self->pitchHeard = 0;
}

/* @implements main:02027D08 ds startPlayHoverDestroy */
StartPlayHover *startPlayHoverDestroy(StartPlayHover *self)
{
    *(void **) self = vtStartPlayHover;
    soundMicStop();
    soundMicFree();
    startPlayDestroyBase(self);
    return self;
}

/* @implements main:02027D28 ds startPlayHoverDelete */
StartPlayHover *startPlayHoverDelete(StartPlayHover *self)
{
    *(void **) self = vtStartPlayHover;
    soundMicStop();
    soundMicFree();
    startPlayDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:02027D4C ds startPlayHoverHide */
void startPlayHoverHide(StartPlayHover *self)
{
    startPlayHide(self);
    self->fan = NULL;
}

/* @implements main:02027D5C ds startPlayHoverUpdate */
void startPlayHoverUpdate(StartPlayHover *self)
{
    if (freezeHas(2))
        return;
    startPlayReadButtons(self);
    if (!self->fan) {
        self->fan = spriteListAddAt(&self->sprites, 0x4DA, 0x4D9, 128, 100, 1);
        spriteListSetOrder(&self->sprites, self->fan, self->fan->order, 2);
    }
    if (self->running) {
        self->updateMessage();
        startPlayHoverBlow(self);
        spritePlay(self->fan, fxClamp(self->power, 0, 0x3000));
        if (!self->lamps[0])
            startPlayMakeLamps(self, 220);
        self->updateLamps();
        startPlayUpdateSound(self, 0x10D, -10000, -3000);
    }
    startPlayDraw(self);
}

/* @implements main:02027E1C ds micFindPitch
   the middle of the spectrum the microphone hears, weighed by strength, from one line on; 0 for silence */
u32 micFindPitch(s32 from)
{
    s32 *spectrum;
    s32 count;
    s32 middle;

    soundMicGetHistogram(&spectrum, &count);
    middle = 0;
    if (spectrum) {
        s32 weighed = 0;
        s32 sum = 0;

        for (; from < count; from++) {
            weighed += spectrum[from] * from;
            sum += spectrum[from];
        }
        if (sum)
            middle = divideS32(weighed, sum);
    }
    return middle;
}

/* @implements main:02027E68 ds startPlayHoverBlow
   blowing is a high noise: only one over 110 that does not sink counts */
void startPlayHoverBlow(StartPlayHover *self)
{
    u32 pitch = micFindPitch(50);
    fx32 strength = pitch << 5;

    if (pitch > 110 && pitch >= self->pitchHeard)
        self->power += FX_MulFunc(strength, 0x266);
    self->power = FX_MulFunc(self->power, 0xF5C);
    self->pitchHeard = pitch;
}

/* @implements main:02027EB8 ds startPlayHoverUpdateLamps */
void startPlayHoverUpdateLamps(StartPlayHover *self)
{
    s32 i;

    startPlayUpdateLamps(self);
    for (i = 0; i < START_LAMPS; i++)
        spriteDrawAt(self->lamps[i], 36, 169, 0);
}

/* @implements main:02027EDC ds startPlayCarDestroy */
StartPlayCar *startPlayCarDestroy(StartPlayCar *self)
{
    startPlayDestroyBase(self);
    return self;
}

/* @implements main:02027EE8 ds startPlayCarDelete */
StartPlayCar *startPlayCarDelete(StartPlayCar *self)
{
    startPlayDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:02027EFC ds startPlayPlaneDestroy */
StartPlayPlane *startPlayPlaneDestroy(StartPlayPlane *self)
{
    startPlayDestroyBase(self);
    return self;
}

/* @implements main:02027F08 ds startPlayPlaneDelete */
StartPlayPlane *startPlayPlaneDelete(StartPlayPlane *self)
{
    startPlayDestroyBase(self);
    objectFree(self);
    return self;
}

}
