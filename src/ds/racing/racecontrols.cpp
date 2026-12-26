/* racecontrols.cpp: what steers a racer from the touch screen. The pen control lets one draw a line round the racer on the
   map: the line leaves a trail of ink that fades, and once it has passed through the middle of the map and the pen is lifted,
   its two ends are the way to go. Beside the map stands a tyre or a propeller: rubbing it upwards goes, holding it brakes.
   Things on the map can be tapped, tapped twice and flicked. The wheel control is the plane's: a steering wheel that is
   turned, pushed and pulled, with a horn in its middle. The last one steers nothing. */
#include "ds.h"
#include "nitro.h"
#include "racecontrol.h"

extern "C" {

#define PICTURE_POT_INK 0xD55                   /* palettes of the pot */
#define PICTURE_POT_RED 0x1379
#define PALETTE_CHANGED 0x4000
#define SPARK_OFF_X 0x118000
#define WHEEL_HIDDEN_X -104
#define WHEEL_MIDDLE_Y 202
#define SOUND_PEN 0x17
#define SOUND_BRAKE 0xCB
#define RADIANS_TO_TURN 0x28BE60C000LL          /* 4.12 radians to 0x100000 for a turn */

typedef struct { s32 x, y; } PenPoint;
typedef struct { s32 pointCount, skip, image, step, mapX, mapY; } TrailState;

extern u8 vtPenControl[], vtWheelControl[];
extern TrailState penTrail;               /* of the line being drawn, and where the map stands */
extern const ControlState penControlHeldDraw, penControlHeldFlick, penControlFlickedWait, penControlDrawnWait, penControlStartWait, penControlHeldRub;
extern const ControlState penControlRubbedWait, penControlUnflickedWait, wheelControlReleasedWait, wheelControlTouchedSteer, wheelControlStartWait, noControlStartWait;
extern Racer *gRacers[8];
extern u32 gTime;                          /* the time of the race, in frames */
extern s32 gLevel;                          /* what is played */
extern void *gSubScene;                        /* the map */
extern void *gMainBack;

s32 playersGetLocal(void);
fx32 fxLerp(fx32 a, fx32 b, fx32 t);
fx32 fxStep(fx32 x, fx32 to, fx32 step);
fx32 fxApproach(fx32 x, fx32 to, fx32 part);
s32 fxClamp(s32 x, s32 low, s32 high);
void objectFree(void *p);
void objectDestroy2(void *self);
BOOL objectIsNewState(void *self);                 /* is this the state's first frame? */
void objectSetState(void *self, ControlState state);
void bgSetDestroy(void *view);
void bgSetScroll(void *view, s32 a, s32 b);
void bgSetFlush(void *view);
u8 touchIsDown(void);                         /* the pen is down */
u8 touchIsPressed(void);                         /* and was not in the frame before */
BOOL touchGetPlace(s32 *x, s32 *y);
void lineWalk(s32 x0, s32 y0, s32 x1, s32 y1, void (*point)(s32 x, s32 y, void *self), void *self);
ScreenSprite *spriteListAddAt(ScreenSprites *sprites, s32 image, s32 palette, s32 x, s32 y, s32 screen);
void spriteListRemoveAll(ScreenSprites *sprites, BOOL all);
void spriteListDestroy(ScreenSprites *sprites);
void spriteListDraw(ScreenSprites *sprites);
void spriteSetFlags(ScreenSprite *sprite, u32 flags);
u8 spriteFrameCount(ScreenSprite *sprite);         /* the number of its frames */
void spriteSetSize(ScreenSprite *sprite, fx32 x, fx32 y, s32 turn);
void spriteSetFrame(ScreenSprite *sprite, s32 frame);
void spritePlay(ScreenSprite *sprite, fx32 by);
void spriteDrawAt(ScreenSprite *sprite, s32 x, s32 y, s32 flags);
void spriteDrawSizedAt(ScreenSprite *sprite, s32 x, s32 y, fx32 width, fx32 height, u16 turn, s32 flags);
void mapScreenToMap(void *map, s32 *x, s32 *y);
void mapToWorld(void *map, s32 x, s32 y, Vec *out);
void mapGetScroll(void *map, s32 *x, s32 *y);
MapObject *mapObjectAt(void *map, s32 x, s32 y, s32 radius);
s32 soundPlaySimple(s16 sound, s32 volume, s32 a, s32 b);
BOOL soundIsPlaying(s32 sound);
void soundStop(s32 sound);
void soundSetVolume(s32 sound, s32 volume);
void soundSetPitch(s32 sound, s32 pitch);

void penControlAddPoint(PenControl *self, s32 x, s32 y, BOOL isFirst);
void penControlForgetLast(PenControl *self);
void penControlStopBrakeSound(PenControl *self);
void penControlStopPenSound(PenControl *self);
void penControlSoundBrake(PenControl *self);

static inline void spriteMoveTo(ScreenSprite *s, s32 x, s32 y) {
    s->moveTo(x << 12, y << 12);
}

/* @implements ov3:020EB6B8 ds penControlLinePoint
   called for each point between two places of the pen */
void penControlLinePoint(s32 x, s32 y, void *self)
{
    penControlAddPoint((PenControl *) self, x, y, FALSE);
}

/* @implements ov3:020EB6CC ds penControlDestroy */
PenControl *penControlDestroy(PenControl *self)
{
    *(void **) self = vtPenControl;
    spriteListRemoveAll(&self->sprites, TRUE);
    spriteListRemoveAll(&self->trailSprites, TRUE);
    spriteListDestroy(&self->trailSprites);
    spriteListDestroy(&self->sprites);
    objectDestroy2(self);
    return self;
}

/* @implements ov3:020EB708 ds penControlDelete */
PenControl *penControlDelete(PenControl *self)
{
    *(void **) self = vtPenControl;
    spriteListRemoveAll(&self->sprites, TRUE);
    spriteListRemoveAll(&self->trailSprites, TRUE);
    spriteListDestroy(&self->trailSprites);
    spriteListDestroy(&self->sprites);
    objectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov3:020EB748 ds penControlStart */
void penControlStart(PenControl *self)
{
    self->tapTime = 15;
    self->tail = 0;
    self->head = 0;
    for (s32 i = 0; i < TRAIL_POINTS; i++) {
        self->points[i].life = 0;
        self->points[i].kind = TRAIL_MIDDLE;
        self->points[i].counts = 0;
    }
    penControlForgetLast(self);
    self->goState = 0;
    self->ink = TRAIL_POINTS;
    self->trailImages[0] = spriteListAddAt(&self->trailSprites, 0x10B6, 0xD21, 260, 2, 1);
    self->trailImages[1] = spriteListAddAt(&self->trailSprites, 0x10B7, 0xD21, 260, 2, 1);
    self->trailImages[2] = spriteListAddAt(&self->trailSprites, 0x10B8, 0xD21, 260, 2, 1);
    self->trailImages[3] = spriteListAddAt(&self->trailSprites, 0x10B9, 0xD21, 260, 2, 1);
    self->trailImages[5] = spriteListAddAt(&self->trailSprites, 0x10BA, 0xD21, 260, 2, 1);
    self->trailImages[4] = spriteListAddAt(&self->trailSprites, 0xD20, 0xD21, 260, 2, 1);
    self->trailImages[6] = spriteListAddAt(&self->trailSprites, 0x10BB, 0xD21, 260, 2, 1);
    self->trailImages[7] = spriteListAddAt(&self->trailSprites, 0x10BC, 0xD21, 260, 2, 1);
    self->pot = spriteListAddAt(&self->sprites, 0xD54, PICTURE_POT_INK, 262, 175, 0);
    self->inkBar = spriteListAddAt(&self->sprites, 0xD58, 0xD58, 261, 174, 0);
    self->potIsRed = FALSE;
    self->cleared = 0;
    self->rubWay = 0;
    self->sparkPart = FX_ONE;
    self->lineReady = FALSE;
    self->steer = 0;
    self->isNew = TRUE;
    self->touched = NULL;
    self->tapped = NULL;
    self->doubleTapped = NULL;
    self->flicked = NULL;
    self->shown = FALSE;
    self->jammed = FALSE;
    self->brake = FALSE;
    self->go = FALSE;
    self->wheelOn = FALSE;
    self->jamTime = 0;
    self->wheelWait = 0;
    self->idleTime = 76;
    self->penSound = 0;
    self->brakeSound = 0;
    objectSetState(self, penControlStartWait);
}

/* @implements ov3:020EB960 ds penControlSetSide
   on the tracks 0x84 and 0x86 only the side other than 0 has the wheel */
void penControlSetSide(PenControl *self, s32 side)
{
    self->side = side;
    if (gLevel == 0x84 || gLevel == 0x86) {
        BOOL has;
        switch (side) {
        case 0:
            has = FALSE;
            break;
        default:
            has = TRUE;
            break;
        }
        self->hasWheel = has;
    } else {
        self->hasWheel = TRUE;
    }
    if (self->hasWheel == TRUE) {
        s32 image;
        if (self->kind == KIND_CONTROL_CAR) {
            image = 0xD51;
            self->wheelPalette = 0xD52;
            self->wheelFile = 0x1454;
        } else {
            image = 0xF04;
            self->wheelPalette = 0xF05;
            self->wheelFile = 0x1455;
        }
        self->wheelX = -66;
        self->wheel = spriteListAddAt(&self->sprites, image, self->wheelPalette, WHEEL_HIDDEN_X, 192, 1);
        self->spark = spriteListAddAt(&self->sprites, 0xEED, 0xEEE, 0, 192, 1);
        self->spark->moveTo(SPARK_OFF_X, 0);
        spriteSetSize(self->spark, FX_ONE, FX_ONE, 0);
    }
}

/* @implements ov3:020EBA1C ds penControlForgetLast */
void penControlForgetLast(PenControl *self)
{
    self->lastX = -10;
    self->lastY = -10;
}

/* @implements ov3:020EBA2C ds penControlStepBack
   one point back in the ring */
void penControlStepBack(PenControl *self, s32 *i)
{
    if (--*i < 0)
        *i = TRAIL_POINTS - 1;
}

/* @implements ov3:020EBA3C ds penControlStepOn */
void penControlStepOn(PenControl *self, s32 *i)
{
    if (++*i >= TRAIL_POINTS)
        *i = 0;
}

/* @implements ov3:020EBA4C ds penControlCountPoints */
s32 penControlCountPoints(PenControl *self)
{
    if (self->head > self->tail)
        return self->head - self->tail;
    if (self->head < self->tail)
        return TRAIL_POINTS - self->tail + self->head;
    return 0;
}

/* @implements ov3:020EBA70 ds penControlAddPoint
   of the points that are not the first of a line only every second is kept; later ones live longer */
void penControlAddPoint(PenControl *self, s32 x, s32 y, BOOL isFirst)
{
    TrailPoint *point;
    if (!isFirst) {
        if (++penTrail.skip < 2)
            return;
        penTrail.skip = 0;
    }
    if (penControlCountPoints(self) >= TRAIL_POINTS - 1)
        return;
    point = &self->points[self->head];
    y += penTrail.mapY - 96;
    point->x = x + (penTrail.mapX - 128);
    point->y = y;
    if (++penTrail.step == 3) {
        penTrail.step = 0;
        if (++penTrail.image >= 8)
            penTrail.image = 0;
    }
    point->image = penTrail.image;
    point->counts = 1;
    point->life = penTrail.pointCount + 25;
    penTrail.pointCount++;
    if (isFirst) {
        point->kind = TRAIL_FIRST;
    } else {
        s32 before = self->head;
        penControlStepBack(self, &before);
        TrailPoint *last = &self->points[before];
        if (last->kind != TRAIL_FIRST)
            last->kind = TRAIL_MIDDLE;
        point->kind = TRAIL_LAST;
    }
    penControlStepOn(self, &self->head);
    if (self->head == self->tail)
        penControlStepOn(self, &self->tail);
    else
        self->ink--;
}

/* @implements ov3:020EBB58 ds penControlIsNearWheel
   too near to draw */
BOOL penControlIsNearWheel(PenControl *self)
{
    s32 x, y;
    if (!self->hasWheel)
        return FALSE;
    touchGetPlace(&x, &y);
    s32 toX = x - self->wheelX;
    s32 toY = y - WHEEL_MIDDLE_Y;
    if (toX * toX + toY * toY <= 95 * 95)
        return TRUE;
    return FALSE;
}

/* @implements ov3:020EBBA0 ds penControlIsOnWheel */
BOOL penControlIsOnWheel(PenControl *self)
{
    s32 x, y;
    if (!self->hasWheel || !self->wheelOn)
        return FALSE;
    touchGetPlace(&x, &y);
    s32 toX = x - self->wheelX;
    s32 toY = y - WHEEL_MIDDLE_Y;
    if (toX * toX + toY * toY <= 80 * 80)
        return TRUE;
    return FALSE;
}

/* @implements ov3:020EBBF4 ds penControlUpdateWheel
   the wheel turns as fast as the racer drives; it is on the screen when the racer does not go */
void penControlUpdateWheel(PenControl *self)
{
    fx32 speed = gRacers[playersGetLocal()]->speed;
    if (speed <= 0x3FC)
        speed = 0;
    spritePlay(self->wheel, -speed);
    if (self->idleTime <= 75)
        self->idleTime++;
    if (self->wheelWait > 0)
        self->wheelWait--;
    if (self->goState == 0 && gRacers[playersGetLocal()]->buttons.accel) {
        self->goState = 1;
    } else if (self->goState == 1 && !gRacers[playersGetLocal()]->buttons.accel) {
        self->goState = 2;
        self->idleTime = 0;
    } else if (self->goState == 2) {
        if (gRacers[playersGetLocal()]->buttons.accel)
            self->goState = 1;
        else if (self->idleTime > 75)
            self->goState = 0;
    }
    if (!self->stopped) {
        if (self->goState == 1 && self->wheelWait == 0)
            self->wheelOn = TRUE;
        else if (self->goState == 2)
            self->wheelOn = TRUE;
        else if (self->goState == 1)
            self->wheelOn = FALSE;
    }
}

/* @implements ov3:020EBD08 ds penControlWantsGo */
BOOL penControlWantsGo(PenControl *self)
{
    if (self->hasWheel == TRUE) {
        if (self->go)
            self->wheelWait = 200;
        return self->go;
    }
    return TRUE;
}

/* @implements ov3:020EBD2C ds penControlSlideWheel */
void penControlSlideWheel(PenControl *self)
{
    if (self->shown && self->wheelOn) {
        s32 x = self->wheel->x >> 12;
        if (x < 0) {
            spriteMoveTo(self->wheel, x + 4, self->wheel->y >> 12);
            self->wheelX += 4;
        }
    } else {
        s32 x = self->wheel->x >> 12;
        if (x > WHEEL_HIDDEN_X) {
            spriteMoveTo(self->wheel, x - 4, self->wheel->y >> 12);
            self->wheelX -= 4;
        }
    }
}

/* @implements ov3:020EBD98 ds penControlUpdateJam
   while it is jammed the pot of ink blinks red */
void penControlUpdateJam(PenControl *self)
{
    if (self->jammed) {
        if (self->jamTime != 0)
            self->jamTime--;
        if (self->jamTime == 0) {
            self->jammed = FALSE;
            self->pot->palette = PICTURE_POT_INK;
            spriteSetFlags(self->pot, PALETTE_CHANGED);
        } else if (self->jamTime & 1) {
            if (self->potIsRed == FALSE) {
                self->pot->palette = PICTURE_POT_RED;
                spriteSetFlags(self->pot, PALETTE_CHANGED);
                self->potIsRed = TRUE;
            } else {
                self->pot->palette = PICTURE_POT_INK;
                spriteSetFlags(self->pot, PALETTE_CHANGED);
                self->potIsRed = FALSE;
            }
        }
    }
}

/* @implements ov3:020EBE20 ds penControlSlidePot */
void penControlSlidePot(PenControl *self)
{
    if (self->shown) {
        s32 x = self->pot->x >> 12;
        if (x > 240) {
            spriteMoveTo(self->pot, x - 1, self->pot->y >> 12);
            spriteMoveTo(self->inkBar, (self->inkBar->x >> 12) - 1, self->inkBar->y >> 12);
        }
    } else {
        s32 x = self->pot->x >> 12;
        if (x < 262) {
            spriteMoveTo(self->pot, x + 1, self->pot->y >> 12);
            spriteMoveTo(self->inkBar, (self->inkBar->x >> 12) + 1, self->inkBar->y >> 12);
        }
    }
}

/* @implements ov3:020EBE9C ds penControlStartSpark
   only when the racer drives fast and no other spark flies */
void penControlStartSpark(PenControl *self, s32 x, s32 y)
{
    if (self->sparkPart >= FX_ONE) {
        self->sparkFromX = x;
        self->sparkFromY = y;
        self->sparkPart = 0;
        if (gRacers[playersGetLocal()]->speed > 0x500) {
            self->sparkToX = x - 30;
            self->sparkToY = y - 30;
        } else {
            self->sparkPart = FX_ONE;
        }
    }
}

/* @implements ov3:020EBEF8 ds penControlUpdateSpark
   grows to three times its size on its way */
void penControlUpdateSpark(PenControl *self)
{
    s32 x, y;
    fx32 size;
    if (self->sparkPart >= FX_ONE) {
        penControlStopBrakeSound(self);
        return;
    }
    x = fxLerp(self->sparkFromX, self->sparkToX, self->sparkPart);
    y = fxLerp(self->sparkFromY, self->sparkToY, self->sparkPart);
    size = fxLerp(FX_ONE, 3 * FX_ONE, self->sparkPart);
    spriteMoveTo(self->spark, x, y);
    spriteSetSize(self->spark, size, size, 0);
    self->sparkPart += 0x666;
    penControlSoundBrake(self);
    if (self->sparkPart >= FX_ONE) {
        self->spark->moveTo(SPARK_OFF_X, 0);
        spriteSetSize(self->spark, FX_ONE, FX_ONE, 0);
    }
}

/* @implements ov3:020EBFA4 ds penControlCanTap */
MapObject *penControlCanTap(PenControl *self, MapObject *object)
{
    if (object == NULL)
        return NULL;
    if (object->kind == KIND_BOSS_SHOT_2 || object->kind == KIND_BOSS_BUBBLE || object->kind == KIND_PEN_CAR
        || object->kind == KIND_PEN_HOVER)
        return object;
    return NULL;
}

/* @implements ov3:020EBFCC ds penControlCanFlick */
MapObject *penControlCanFlick(PenControl *self, MapObject *object)
{
    if (object == NULL)
        return NULL;
    if (object->kind != KIND_BOSS_SHOT)
        object = NULL;
    return object;
}

/* @implements ov3:020EBFE8 ds penControlUseLine
   the points of one line, so that it does not count a second time */
void penControlUseLine(PenControl *self, s32 first)
{
    s32 i = first;
    do {
        self->points[i].counts = 0;
        penControlStepOn(self, &i);
    } while (self->points[i].kind != TRAIL_LAST && self->points[i].kind != TRAIL_FIRST && i != first);
    self->points[i].counts = 0;
}

/* @implements ov3:020EC028 ds penControlUpdateTrail
   draws and fades the points, and looks for a line that went through the middle of the map, where the racer is */
void penControlUpdateTrail(PenControl *self)
{
    s32 i = self->tail;
    PenPoint from, to;
    s32 passed = 0;
    s32 count = 0;
    s32 first = -1;
    bool open = FALSE;
    while (i != self->head) {
        TrailPoint *point = &self->points[i];
        if (point->life > 0) {
            s32 x = point->x - penTrail.mapX;
            s32 y = point->y - penTrail.mapY;
            spriteDrawAt(self->trailImages[point->image], x + 128, y + 96, 0);
            if (point->kind == TRAIL_FIRST && passed == 0) {
                from.x = x + 128;
                from.y = y + 96;
                open = TRUE;
                first = i;
            }
            count++;
            if (passed == 0 && open && point->counts && point->kind != TRAIL_FIRST && count > 3
                && x + 128 >= 118 && x + 128 <= 138 && y + 96 >= 86 && y + 96 <= 106) {
                passed = 1;
                open = FALSE;
                if (!self->drawing)
                    penControlUseLine(self, first);
            }
            if (point->kind == TRAIL_LAST) {
                count = 0;
                if (passed == 1) {
                    passed = 2;
                    to.x = x + 128;
                    to.y = y + 96;
                }
            }
        }
        if (penControlCountPoints(self) > 60)
            point->life -= 2;
        else
            point->life -= 1;
        if (point->life <= 0) {
            s32 next = i;
            penControlStepOn(self, &next);
            if (self->points[next].kind == TRAIL_MIDDLE)
                self->points[next].kind = TRAIL_FIRST;
            point->kind = TRAIL_MIDDLE;
            self->ink++;
            penControlStepOn(self, &self->tail);
        }
        penControlStepOn(self, &i);
    }
    if (passed == 2) {
        mapScreenToMap(gSubScene, &from.x, &from.y);
        mapToWorld(gSubScene, from.x, from.y, &self->lineFrom);
        mapScreenToMap(gSubScene, &to.x, &to.y);
        mapToWorld(gSubScene, to.x, to.y, &self->lineTo);
        self->lineReady = TRUE;
    }
}

/* @implements ov3:020EC1F4 ds penControlSoundPen
   louder and higher the faster the pen moves */
void penControlSoundPen(PenControl *self, s32 way)
{
    if (self->penSound == 0 || !soundIsPlaying(self->penSound))
        self->penSound = soundPlaySimple(SOUND_PEN, 0x1000, 3, 0);
    soundSetPitch(self->penSound, fxClamp((way << 5) - 0x1500, -0x1500, 0x100));
    soundSetVolume(self->penSound, FX_MulFunc(fxClamp(way << 10 >> 12, 0, 127) << 12, 32));
}

/* @implements ov3:020EC264 ds penControlStopPenSound */
void penControlStopPenSound(PenControl *self)
{
    if (self->penSound != 0 && soundIsPlaying(self->penSound)) {
        soundStop(self->penSound);
        self->penSound = 0;
    }
}

/* @implements ov3:020EC290 ds penControlSoundBrake */
void penControlSoundBrake(PenControl *self)
{
    if (self->brakeSound == 0 || !soundIsPlaying(self->brakeSound)) {
        self->brakeSound = soundPlaySimple(SOUND_BRAKE, 0x800, 3, 0);
        soundSetPitch(self->brakeSound, -512);
    }
}

/* @implements ov3:020EC2C8 ds penControlStopBrakeSound */
void penControlStopBrakeSound(PenControl *self)
{
    if (self->brakeSound != 0 && soundIsPlaying(self->brakeSound)) {
        soundStop(self->brakeSound);
        self->brakeSound = 0;
    }
}

/* @implements ov3:020EC2F4 ds penControlUpdate */
void penControlUpdate(PenControl *self)
{
    fx32 ink;
    if (self->isNew) {
        self->isNew = FALSE;
        mapGetScroll(gSubScene, &self->startMapX, &self->startMapY);
    }
    if (!self->stopped)
        (self->*self->state)();
    if (self->hasWheel == TRUE) {
        penControlUpdateWheel(self);
        penControlUpdateSpark(self);
        penControlSlideWheel(self);
    }
    penControlUpdateJam(self);
    penControlSlidePot(self);
    mapGetScroll(gSubScene, &penTrail.mapX, &penTrail.mapY);
    ink = FX_MulFunc(self->ink << 12, 0x33);
    if (ink < 0)
        ink = 0;
    spriteSetSize(self->inkBar, FX_ONE, ink, 0);
    spriteListDraw(&self->sprites);
    penControlUpdateTrail(self);
}

/* @implements ov3:020EC3AC ds penControlWait
   the state in which the pen is up, or down so shortly that it may be a tap */
void penControlWait(PenControl *self)
{
    s32 x, y;
    if (objectIsNewState(self))
        self->waitTime = gTime;
    if (touchIsPressed()) {
        if (gTime - self->tapTime < 15 && self->touched != NULL) {
            touchGetPlace(&x, &y);
            s32 toX = x - self->tapX;
            s32 toY = y - self->tapY;
            if (toX * toX + toY * toY < 15 * 15) {
                self->tapTime = 0;
                self->doubleTapped = self->touched;
            } else {
                self->tapTime = gTime;
            }
        } else {
            self->tapTime = gTime;
            touchGetPlace(&self->tapX, &self->tapY);
            self->touched = mapObjectAt(gSubScene, self->tapX, self->tapY, 12);
            self->tapped = penControlCanTap(self, self->touched);
        }
    }
    if (touchIsDown() && gTime - self->waitTime > 6 && self->shown) {
        if (penControlIsOnWheel(self)) {
            objectSetState(self, penControlHeldRub);
            self->tapped = NULL;
            self->doubleTapped = NULL;
        } else if (penControlCanFlick(self, self->touched) != NULL) {
            objectSetState(self, penControlHeldFlick);
        } else if (!penControlIsNearWheel(self) && !self->jammed) {
            objectSetState(self, penControlHeldDraw);
        }
    }
}

/* @implements ov3:020EC4FC ds penControlDraw
   the state in which the pen draws a line */
void penControlDraw(PenControl *self)
{
    BOOL isFirst = objectIsNewState(self) ? TRUE : FALSE;
    BOOL done = FALSE;
    self->drawing = TRUE;
    if (isFirst)
        penControlForgetLast(self);
    if (touchIsDown()) {
        if (penControlCountPoints(self) < TRAIL_POINTS - 1) {
            s32 x, y;
            s32 way;
            touchGetPlace(&x, &y);
            s32 toX = x - self->lastX;
            s32 toY = y - self->lastY;
            way = toX * toX + toY * toY;
            if (way > 9) {
                if (isFirst) {
                    penTrail.pointCount = 0;
                    penControlAddPoint(self, x, y, TRUE);
                } else {
                    lineWalk(self->lastX, self->lastY, x, y, penControlLinePoint, self);
                }
                self->lastX = x;
                self->lastY = y;
                penControlSoundPen(self, way);
            }
        } else {
            done = TRUE;
            penControlStopPenSound(self);
        }
    } else {
        done = TRUE;
        penControlStopPenSound(self);
    }
    if (done) {
        self->drawing = FALSE;
        objectSetState(self, penControlDrawnWait);
    }
}

/* @implements ov3:020EC5E0 ds penControlRub
   the state in which the pen is on the wheel: moved it goes, held still for 20 frames it brakes */
void penControlRub(PenControl *self)
{
    PenPoint pen;
    touchGetPlace(&pen.x, &pen.y);
    if (objectIsNewState(self)) {
        self->rubX = pen.x;
        self->rubY = pen.y;
        self->holdTime = gTime;
    }
    self->brake = FALSE;
    self->go = FALSE;
    if (touchIsDown()) {
        s32 x = pen.x - self->rubX;
        s32 y = pen.y - self->rubY;
        s32 way = x * x + y * y;
        fx16 angle;
        if (way <= 5 && penControlIsOnWheel(self)) {
            if (gTime - self->holdTime > 20) {
                self->holdTime = 0;
                self->brake = TRUE;
                penControlStartSpark(self, pen.x, pen.y);
            }
        } else {
            self->holdTime = gTime;
        }
        angle = FX_Atan2(y << 12, x << 12);
        if (angle > -0xC8F && angle < 0x25AE)
            self->rubWay = -1;
        else
            self->rubWay = 1;
        if (way > 500 && self->rubWay == -1)
            self->go = TRUE;
        self->rubX = pen.x;
        self->rubY = pen.y;
    } else {
        objectSetState(self, penControlRubbedWait);
    }
}

/* @implements ov3:020EC6F0 ds penControlFlick
   the state in which the pen is on a thing that can be flicked: more than 20 dots within 10 frames do it */
void penControlFlick(PenControl *self)
{
    Vec at;
    PenPoint pen;
    touchGetPlace(&pen.x, &pen.y);
    if (objectIsNewState(self)) {
        self->flickLength = 0;
        self->flickAngle = 0;
        self->flickTime = gTime;
    }
    if (touchIsDown() && gTime - self->flickTime < 10) {
        s32 x = pen.x - self->tapX;
        s32 y = pen.y - self->tapY;
        s32 way = x * x + y * y;
        if (way > 400) {
            PenPoint place;
            place.x = pen.x;
            place.y = pen.y;
            mapScreenToMap(gSubScene, &place.x, &place.y);
            mapToWorld(gSubScene, place.x, place.y, &at);
            self->flickAngle = FX_Mul32x64c(FX_Atan2(at.z - self->touched->pos.z, at.x - self->touched->pos.x), RADIANS_TO_TURN);
            self->flickLength = way;
            self->flicked = self->touched;
            self->touched = NULL;
            objectSetState(self, penControlFlickedWait);
        }
    } else {
        objectSetState(self, penControlUnflickedWait);
    }
}

/* @implements ov3:020EC7E0 ds penControlGetLine */
void penControlGetLine(PenControl *self, Vec *from, Vec *to, u32 *steer)
{
    u8 isReady = self->lineReady;
    *steer = self->steer;
    self->lineReady = FALSE;
    self->steer = 0;
    if (*steer == 0 && isReady) {
        from->x = self->lineFrom.x;
        from->y = 0;
        from->z = self->lineFrom.z;
        to->x = self->lineTo.x;
        to->y = 0;
        to->z = self->lineTo.z;
        *steer = STEER_LINE;
    }
}

/* @implements ov3:020EC82C ds penControlTakeTapped */
MapObject *penControlTakeTapped(PenControl *self)
{
    MapObject *object = self->tapped;
    self->tapped = NULL;
    return object;
}

/* @implements ov3:020EC83C ds penControlTakeDoubleTapped */
MapObject *penControlTakeDoubleTapped(PenControl *self)
{
    MapObject *object = self->doubleTapped;
    self->doubleTapped = NULL;
    return object;
}

/* @implements ov3:020EC84C ds penControlTakeFlicked */
MapObject *penControlTakeFlicked(PenControl *self, s32 *length, fx32 *angle)
{
    MapObject *object;
    if (length != NULL)
        *length = self->flickLength;
    if (angle != NULL)
        *angle = self->flickAngle;
    object = self->flicked;
    self->flicked = NULL;
    return object;
}

/* @implements ov3:020EC874 ds penControlStop */
void penControlStop(PenControl *self)
{
    self->stopped = TRUE;
    self->shown = FALSE;
    self->wheelOn = FALSE;
    penControlStopPenSound(self);
}

/* @implements ov3:020EC894 ds penControlJam */
void penControlJam(PenControl *self)
{
    self->jamTime = 75;
    self->jammed = TRUE;
}

/* @implements ov3:020EC8A4 ds penControlShow */
void penControlShow(PenControl *self)
{
    self->shown = TRUE;
    self->wheelOn = TRUE;
}

/* @implements ov3:020EC8B4 ds penControlHide */
void penControlHide(PenControl *self)
{
    self->shown = FALSE;
    self->wheelOn = FALSE;
}

/* @implements ov3:020EC8C4 ds raceControlGetNoPitch */
fx32 raceControlGetNoPitch(RaceControl *self)
{
    return 0;
}

/* @implements ov3:020EC8C8 ds penControlShowHorn
   it has none */
void penControlShowHorn(PenControl *self)
{
}

/* @implements ov3:020EC8CC ds penControlWantsBrake */
BOOL penControlWantsBrake(PenControl *self)
{
    return self->brake;
}

/* @implements ov3:020EC8D8 ds wheelControlDestroy */
WheelControl *wheelControlDestroy(WheelControl *self)
{
    *(void **) self = vtWheelControl;
    spriteListRemoveAll(&self->sprites, TRUE);
    bgSetDestroy(self->view);
    spriteListDestroy(&self->sprites);
    objectDestroy2(self);
    return self;
}

/* @implements ov3:020EC908 ds wheelControlDelete */
WheelControl *wheelControlDelete(WheelControl *self)
{
    *(void **) self = vtWheelControl;
    spriteListRemoveAll(&self->sprites, TRUE);
    bgSetDestroy(self->view);
    spriteListDestroy(&self->sprites);
    objectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov3:020EC940 ds wheelControlStart */
void wheelControlStart(WheelControl *self)
{
    self->wheel = spriteListAddAt(&self->sprites, 0xFB1, 0xFAF, 128, 175, 1);
    self->horn = spriteListAddAt(&self->sprites, 0xFB2, 0xFB0, 128, 183, 1);
    bgSetScroll(self->view, 0, 0);
    bgSetFlush(self->view);
    gMainBack = self->view;
    self->cleared[0] = 0;
    self->cleared[1] = 0;
    self->turn = 0;
    self->hornPressed = FALSE;
    self->hornTime = 0;
    self->frame = spriteFrameCount(self->wheel) >> 1;
    self->hornShown = FALSE;
    objectSetState(self, wheelControlStartWait);
}

/* @implements ov3:020EC9DC ds wheelControlIsOnHorn */
BOOL wheelControlIsOnHorn(WheelControl *self)
{
    s32 x = self->penX - 128;
    s32 y = self->penY - 176;
    if (x * x + y * y < 16 * 16)
        return TRUE;
    return FALSE;
}

/* @implements ov3:020ECA00 ds wheelControlShow
   turns the wheel towards where it is held, and shows it pushed or pulled; it is one half, drawn twice */
void wheelControlShow(WheelControl *self)
{
    fx32 frame;
    fx32 turn;
    if (self->steer & STEER_RIGHT)
        turn = self->steer & STEER_HARD ? 0x1F40 : FX_MulFunc(0xFA0, self->roll);
    else if (self->steer & STEER_LEFT)
        turn = self->steer & STEER_HARD ? -0x1F40 : -FX_MulFunc(0xFA0, self->roll);
    else
        turn = 0;
    self->turn = fxApproach(self->turn, turn, 0x400);
    frame = spriteFrameCount(self->wheel) >> 1 << 12;
    if (self->steer & STEER_DOWN) {
        fx32 further = FX_MulFunc(frame, self->pitch);
        further += frame;
        frame = further;
    } else if (self->steer & STEER_UP)
        frame -= FX_MulFunc(frame, self->pitch);
    self->frame = fxStep(self->frame, frame >> 12, 1);
    spriteSetFrame(self->wheel, self->frame);
    spriteSetFrame(self->horn, self->frame);
    if (self->hornTime != 0)
        spriteDrawSizedAt(self->horn, 128, 183, FX_ONE, FX_ONE, self->turn, 0);
    spriteDrawSizedAt(self->wheel, 128, 175, FX_ONE, FX_ONE, self->turn, 0);
    if (self->turn == 0)
        spriteDrawSizedAt(self->wheel, 128, 175, FX_ONE, FX_ONE, 0, 1);
    else
        spriteDrawSizedAt(self->wheel, 126, 175, -FX_ONE, FX_ONE, self->turn, 0);
}

/* @implements ov3:020ECB3C ds wheelControlUpdate */
void wheelControlUpdate(WheelControl *self)
{
    if (!self->stopped)
        (self->*self->state)();
    wheelControlShow(self);
    if (self->hornTime > 0)
        self->hornTime--;
}

/* @implements ov3:020ECB84 ds wheelControlWait
   the state in which nobody holds it */
void wheelControlWait(WheelControl *self)
{
    if (objectIsNewState(self))
        self->steer = 0;
    if (touchIsPressed()) {
        touchGetPlace(&self->penX, &self->penY);
        if (self->hornShown && wheelControlIsOnHorn(self)) {
            self->hornPressed = TRUE;
            self->hornTime = 2;
        }
        objectSetState(self, wheelControlTouchedSteer);
    }
}

/* @implements ov3:020ECBDC ds wheelControlSteer
   the state in which the pen holds it: the further from the middle, the more */
void wheelControlSteer(WheelControl *self)
{
    if (touchIsDown()) {
        PenPoint pen;
        touchGetPlace(&pen.x, &pen.y);
        self->steer = 0;
        self->pitch = 0;
        if (pen.y < 78) {
            self->steer |= STEER_UP;
            self->pitch = FX_Div((95 - pen.y) << 12, 85 << 12);
        } else if (pen.y > 114) {
            self->steer |= STEER_DOWN;
            self->pitch = FX_Div((pen.y - 97) << 12, 85 << 12);
        }
        self->pitch = fxClamp(self->pitch, 0, FX_ONE);
        self->roll = 0;
        if (pen.x < 110) {
            self->steer |= STEER_LEFT;
            self->roll = FX_Div((132 - pen.x) << 12, 112 << 12);
        } else if (pen.x > 146) {
            self->steer |= STEER_RIGHT;
            self->roll = FX_Div((pen.x - 124) << 12, 112 << 12);
        }
        self->roll = fxClamp(self->roll, 0, FX_ONE);
        if (pen.x >= 236)
            self->steer |= STEER_HARD;
        else if (pen.x <= 20)
            self->steer |= STEER_HARD;
    } else {
        objectSetState(self, wheelControlReleasedWait);
    }
}

/* @implements ov3:020ECCDC ds wheelControlGetSteer
   no line, only the flags */
void wheelControlGetSteer(WheelControl *self, Vec *from, Vec *to, u32 *steer)
{
    *steer = self->steer;
}

/* @implements ov3:020ECCE4 ds wheelControlTakeHorn
   itself once after the horn was pressed; before there is a horn, whenever the wheel is pulled */
void *wheelControlTakeHorn(WheelControl *self)
{
    if (!self->hornShown && (self->steer & STEER_DOWN) == STEER_DOWN)
        return self;
    if (self->hornPressed) {
        self->hornPressed = FALSE;
        return self;
    }
    return NULL;
}

/* @implements ov3:020ECD10 ds wheelControlTakeFlicked */
MapObject *wheelControlTakeFlicked(WheelControl *self, s32 *length, fx32 *angle)
{
    return NULL;
}

/* @implements ov3:020ECD14 ds wheelControlStop */
void wheelControlStop(WheelControl *self)
{
    self->stopped = TRUE;
    self->steer = 0;
}

/* @implements ov3:020ECD24 ds wheelControlShowHorn */
void wheelControlShowHorn(WheelControl *self)
{
    self->hornShown = TRUE;
}

/* @implements ov3:020ECD2C ds wheelControlHide */
void wheelControlHide(WheelControl *self)
{
    self->hornShown = FALSE;
}

/* @implements ov3:020ECD34 ds wheelControlShowNothing */
void wheelControlShowNothing(WheelControl *self)
{
}

/* @implements ov3:020ECD38 ds wheelControlTakeDoubleTapped */
MapObject *wheelControlTakeDoubleTapped(WheelControl *self)
{
    return NULL;
}

/* @implements ov3:020ECD3C ds wheelControlGetPitch */
fx32 wheelControlGetPitch(WheelControl *self)
{
    return self->pitch;
}

/* @implements ov3:020ECD40 ds wheelControlWantsBrake */
BOOL wheelControlWantsBrake(WheelControl *self)
{
    return FALSE;
}

/* @implements ov3:020ECD44 ds noControlDestroy */
NoControl *noControlDestroy(NoControl *self)
{
    objectDestroy2(self);
    return self;
}

/* @implements ov3:020ECD50 ds noControlDelete */
NoControl *noControlDelete(NoControl *self)
{
    objectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov3:020ECD64 ds noControlStart */
void noControlStart(NoControl *self)
{
    self->tapTime = 15;
    self->tapped = NULL;
    self->doubleTapped = NULL;
    self->flicked = NULL;
    objectSetState(self, noControlStartWait);
}

/* @implements ov3:020ECD88 ds noControlUpdate */
void noControlUpdate(NoControl *self)
{
    if (!self->stopped)
        (self->*self->state)();
}

/* @implements ov3:020ECDB4 ds noControlWait */
void noControlWait(NoControl *self)
{
}

/* @implements ov3:020ECDB8 ds noControlGetLine */
void noControlGetLine(NoControl *self, Vec *from, Vec *to, u32 *steer)
{
    from->x = 0;
    from->y = 0;
    from->z = 0;
    *steer = 0;
}

/* @implements ov3:020ECDC4 ds noControlTakeDoubleTapped */
MapObject *noControlTakeDoubleTapped(NoControl *self)
{
    MapObject *object = self->doubleTapped;
    self->doubleTapped = NULL;
    return object;
}

/* @implements ov3:020ECDD4 ds noControlTakeFlicked */
MapObject *noControlTakeFlicked(NoControl *self, s32 *length, fx32 *angle)
{
    MapObject *object = self->flicked;
    self->flicked = NULL;
    return object;
}

/* @implements ov3:020ECDE4 ds noControlStop */
void noControlStop(NoControl *self)
{
    self->stopped = TRUE;
}

/* @implements ov3:020ECDEC ds noControlHide */
void noControlHide(NoControl *self)
{
}

/* @implements ov3:020ECDF0 ds noControlShowHorn */
void noControlShowHorn(NoControl *self)
{
}

/* @implements ov3:020ECDF4 ds noControlShow */
void noControlShow(NoControl *self)
{
}

/* @implements ov3:020ECDF8 ds noControlTakeTapped */
MapObject *noControlTakeTapped(NoControl *self)
{
    return NULL;
}

/* @implements ov3:020ECDFC ds noControlWantsBrake */
BOOL noControlWantsBrake(NoControl *self)
{
    return FALSE;
}

}
