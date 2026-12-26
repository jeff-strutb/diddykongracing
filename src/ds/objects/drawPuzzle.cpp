/* drawPuzzle.cpp: the stone on the island on which the player draws with the stylus: one of three signs drawn on it gives
   a prize: a scratch card and a balloon once, ten coins five times. The drawing counts by which of the 64 cells of the
   field the stylus has crossed. */
#include "ds.h"
#include "nitro.h"
#include "hub.h"

#define FIELD_LEFT 0x40
#define FIELD_RIGHT 0xC0
#define FIELD_TOP 0x20
#define FIELD_BOTTOM 0xA0
#define SIGNS 3
#define TRAIL 3
#define KIND_SCRATCH_CARD 0x61
#define KIND_COIN 0x10A
#define KIND_BALLOON 0x60

struct DrawPuzzle : HubObject {
    u8 pad78[0xDC];
    Mtx43 mtx;                          /* 154 */
    u8 pad184[0x6C];
    fx32 far2;                          /* 1F0: the squares of the distances between which the stone can be touched */
    u8 pad1F4[0x1C];
    fx32 far1;                          /* 210 */
    fx32 touchHeight;                   /* 214 */
    u8 pad218[4];
    u8 objects[0x38];                   /* 21C: those of the drawing screen */
    HubKeys keys;                       /* 254 */
    HubCamera *oldCamera;               /* 268 */
    HubObject *field;                   /* 26C */
    HubBackButton *back;                /* 270 */
    s32 sound;                          /* 274 */
    u16 trailNext;                      /* 278 */
    struct { s32 x, y; } trail[TRAIL];  /* 27C: where the stylus was */
    u8 sprites[0xC];                    /* 294 */
    HubSprite *pen;                     /* 2A0 */
    s32 firstX, firstY;                 /* 2A4: where the line begins, -1 when that is marked already */
    s32 lastX, lastY;                   /* 2AC */
    fx32 near2;                         /* 2B4 */
    s32 sign;                           /* 2B8: the one that was drawn, -1 none */
    u32 cells[2];                       /* 2BC: 8 to a row, a bit each */
    s32 prizeKind;                      /* 2C4 */
    fx32 prizeHeight;                   /* 2C8 */
    s32 prizeCount;                     /* 2CC */
    s32 timer;                          /* 2D0 */
};

typedef struct { u32 must[2], mustNot[2]; } DrawSign;
typedef struct { s32 kind[3]; } PrizeKinds;
/* its record in the placement file */
typedef struct { u8 pad00[0x14]; fx32 near, far; } DrawPuzzlePlace;

extern "C" {

extern u8 vtDrawPuzzle[];
extern u8 vtDrawPuzzlePart[];
extern const HubObjectState drawPuzzleButtonOut;             /* of the back button */
extern const HubObjectState drawPuzzlePrizedWait;
extern const HubObjectState drawPuzzleLeftWait;
extern const HubObjectState drawPuzzleEnteredDraw;
extern const HubObjectState drawPuzzleDrawnLeave;
extern const HubObjectState drawPuzzleLeftPrize;
extern const HubObjectState drawPuzzleStartWait;
extern const HubObjectState drawPuzzleTouchedEnter;
extern const PrizeKinds drawPuzzlePrizeKinds;
extern const DrawSign drawPuzzleSigns[SIGNS];
extern struct { u8 grows; u16 size; } drawPuzzleBrush;   /* the brush */

void drawPuzzleClear(DrawPuzzle *self);

/* @implements ov1:020E83CC ds drawPuzzleDestroy */
DrawPuzzle *drawPuzzleDestroy(DrawPuzzle *self)
{
    *(void **) self = vtDrawPuzzle;
    self->vt2 = vtDrawPuzzlePart;
    padRemoveUser(gPad, &self->keys);
    objectListEmpty(self->objects);
    spriteListRemoveAll(self->sprites, 1);
    spriteListDestroy(self->sprites);
    objectListDestroy(self->objects);
    touchObjectDestroy2(self);
    return self;
}

/* @implements ov1:020E8424 ds drawPuzzleDelete */
DrawPuzzle *drawPuzzleDelete(DrawPuzzle *self)
{
    *(void **) self = vtDrawPuzzle;
    self->vt2 = vtDrawPuzzlePart;
    padRemoveUser(gPad, &self->keys);
    objectListEmpty(self->objects);
    spriteListRemoveAll(self->sprites, 1);
    spriteListDestroy(self->sprites);
    objectListDestroy(self->objects);
    touchObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020E8484 ds drawPuzzleStart */
void drawPuzzleStart(DrawPuzzle *self)
{
    fx32 near1, far1;

    touchObjectStart(self);
    near1 = ((DrawPuzzlePlace *) self->place)->near;
    far1 = ((DrawPuzzlePlace *) self->place)->far;
    self->far1 = far1;
    self->far2 = FX_MUL(far1, far1);
    self->near2 = FX_MUL(near1, near1);
    placedGetMtx(self, &self->mtx);
    objectSetState(self, drawPuzzleStartWait);
    padAddUser(gPad, &self->keys, 9);
    self->keys.mask = 0;
    touchObjectMakeMarker(self);
    drawPuzzleClear(self);
    self->sign = -1;
    self->pen = NULL;
    self->trailNext = 0;
}

/* @implements ov1:020E8534 ds drawPuzzleDraw
   the stone is a part of the level */
void drawPuzzleDraw(DrawPuzzle *self, HubCamera *view)
{
}

/* @implements ov1:020E8538 ds drawPuzzleSetTouchSize */
void drawPuzzleSetTouchSize(DrawPuzzle *self)
{
    self->far1 = 0x800;
    self->touchHeight = 0x1000;
}

/* @implements ov1:020E854C ds drawPuzzleTouched */
void drawPuzzleTouched(DrawPuzzle *self)
{
    if (!freezeIsOn() && touchIsPressed() && !gScene->puzzleOn) {
        gScene->puzzleOn = 1;
        self->keys.mask = 0x2FFF;
        gRacers[playersGetLocal()]->touched();
        gRacers[playersGetLocal()]->busy = 1;
        self->show(FALSE);
        objectSetState(self, drawPuzzleTouchedEnter);
    }
}

/* @implements ov1:020E85C8 ds drawPuzzleUpdate */
void drawPuzzleUpdate(DrawPuzzle *self)
{
    padReadUser(gPad, &self->keys);
    touchObjectUpdate(self);
    objectListUpdate(self->objects, NULL);
}

/* @implements ov1:020E85F0 ds drawPuzzleClear */
void drawPuzzleClear(DrawPuzzle *self)
{
    for (s32 i = 0; i < 2; i++) {
        self->cells[i] = 0;
    }
}

/* @implements ov1:020E8604 ds drawPuzzleDrawTrail
   the pen at the stylus, turned the way it goes and as long as it is fast, and three older ones behind it */
void drawPuzzleDrawTrail(DrawPuzzle *self, s32 x, s32 y, s32 speed)
{
    if (speed >= 5) {
        fx32 size = speed << 4;
        s32 angle;

        size = size > 0x1000 ? size : 0x1000;
        size = size < 0x2000 ? size : 0x2000;
        angle = (u16) ((fxAtan2(y - self->lastY, x - self->lastX) + 0x40000) >> 4);
        spriteSetSize(self->pen, size, size, angle);
        self->pen->moveTo(x << 12, y << 12);
        for (s32 i = 0; i < self->trailNext; i++) {
            spriteDrawAt(self->pen, self->trail[i].x, self->trail[i].y, 0);
        }
        self->trail[self->trailNext].x = self->lastX;
        self->trail[self->trailNext].y = self->lastY;
        self->trailNext++;
        if (self->trailNext >= TRAIL) {
            self->trailNext = 0;
        }
        spriteListDraw(self->sprites);
    }
}

/* @implements ov1:020E86E8 ds drawPuzzleSound
   the scratching of the stylus: the faster the higher and louder */
void drawPuzzleSound(DrawPuzzle *self, s32 speed)
{
    if (self->sound == 0 || !soundIsPlaying(self->sound)) {
        self->sound = soundPlaySimple(0x17, 0x1000, 3, 0);
    }
    soundSetPitch(self->sound, fxClamp((speed << 5) - 0x1000, -0x1000, 0x800));
    soundSetVolume(self->sound, FX_MulFunc(fxClamp((speed << 10) >> 12, 0, 127) << 12, 0x20));
}

/* @implements ov1:020E8758 ds drawPuzzleStopSound */
void drawPuzzleStopSound(DrawPuzzle *self)
{
    if (self->sound != 0 && soundIsPlaying(self->sound)) {
        soundStop(self->sound);
        self->sound = 0;
    }
}

/* @implements ov1:020E8784 ds drawPuzzleMatches */
BOOL drawPuzzleMatches(u32 must, u32 mustNot, u32 cells)
{
    if (must == (must & cells) && !(mustNot & cells)) {
        return TRUE;
    }
    return FALSE;
}

/* @implements ov1:020E879C ds drawPuzzleFindSign
   which sign the crossed cells make, -1 none */
s32 drawPuzzleFindSign(DrawPuzzle *self)
{
    for (s32 i = 0; i < SIGNS; i++) {
        s32 halves = 0;

        if (drawPuzzleMatches(drawPuzzleSigns[i].must[0], drawPuzzleSigns[i].mustNot[0], self->cells[0])) {
            halves++;
        }
        if (drawPuzzleMatches(drawPuzzleSigns[i].must[1], drawPuzzleSigns[i].mustNot[1], self->cells[1])) {
            halves++;
        }
        if (halves == 2) {
            return i;
        }
    }
    return -1;
}

/* @implements ov1:020E87EC ds drawPuzzleMark
   the cell under a point of the screen */
void drawPuzzleMark(DrawPuzzle *self, s32 x, s32 y)
{
    s32 row = (y - FIELD_TOP) >> 4;
    s32 bit = ((x - FIELD_LEFT) >> 4) + row * 8;

    if (bit > 31) {
        bit -= 32;
    }
    self->cells[row >> 2] |= 1 << bit;
}

/* @draft ov1:020E8818 ds drawPuzzleGivePrize
   what the drawn sign gives, if it has not been given before; 2 can be had five times */
void drawPuzzleGivePrize(DrawPuzzle *self)
{
    BOOL fresh;
    s16 sound;
    s32 bit = 0;

    self->prizeKind = 0;
    self->prizeHeight = 0x2800;
    self->prizeCount = 1;
    self->timer = 0;
    sound = 0x1B;
    if (self->sign != -1) {
        switch (self->sign) {
        case 0:
            self->prizeKind = KIND_SCRATCH_CARD;
            bit = 1;
            self->prizeHeight = 0x1000;
            break;
        case 1:
            self->prizeKind = KIND_COIN;
            bit = 2;
            self->prizeCount = 10;
            break;
        case 2:
            self->prizeKind = KIND_BALLOON;
            bit = 0x40;
            break;
        }
        fresh = FALSE;
        if (bit != 0) {
            if (bit == 2) {
                u8 i = 2;

                while (i <= 0x20) {
                    if (!progressHasPuzzleFlag(PROGRESS, i)) {
                        fresh = TRUE;
                        bit = i;
                        break;
                    }
                    i <<= 1;
                }
            } else if (!progressHasPuzzleFlag(PROGRESS, bit)) {
                fresh = TRUE;
            }
        }
        if (fresh) {
            progressSetPuzzleFlag(PROGRESS, bit);
            if (self->sign == 2) {
                progressAddNewBalloon(PROGRESS);
            }
            sound = 0x1A;
            saveGame();
        } else {
            self->sign = -1;
        }
    }
    soundPlaySimple(sound, 0x1000, 3, 0);
}

/* @implements ov1:020E88F8 ds drawPuzzlePrizeIsNear
   whether a prize still lies at the stone */
BOOL drawPuzzlePrizeIsNear(DrawPuzzle *self, fx32 near2)
{
    PrizeKinds kinds = drawPuzzlePrizeKinds;

    if (objectListFindNear(gObjects, kinds.kind, 3, self, near2)) {
        return TRUE;
    }
    return FALSE;
}

/* @implements ov1:020E8934 ds drawPuzzleStateWait
   it can be touched when the camera is near, but not too near, and no prize lies there */
void drawPuzzleStateWait(DrawPuzzle *self)
{
    BOOL inside = FALSE;
    BOOL on = FALSE;
    BOOL flies = hubPlayerFlies();
    fx32 distance;

    if (gScene->puzzleOn || flies) {
        self->show(FALSE);
        return;
    }
    distance = vecDistanceSquared(&gCameras->pos, &self->pos);
    if (distance < self->far2 && distance > self->near2) {
        inside = TRUE;
    }
    if (inside) {
        on = self->canTouch(distance >> 12);
        if (on) {
            on = !drawPuzzlePrizeIsNear(self, self->far2);
        }
    }
    self->show(on);
}

/* @implements ov1:020E89E8 ds drawPuzzleStateEnter
   the camera goes to the stone */
void drawPuzzleStateEnter(DrawPuzzle *self)
{
    if (objectIsNewState(self)) {
        void *camera;

        heapNameNext(0x18);
        self->oldCamera = gCameras->current;
        camera = objectNew(0x90);
        if (camera != NULL) {
            camera = pointCameraInit(camera, 0xA, gSetups);
        }
        cameraControlChange(gCameras, camera, 2, 0x100, 8);
    }
    if (!hubCamerasMoving()) {
        objectSetState(self, drawPuzzleEnteredDraw);
    }
}

/* @implements ov1:020E8A60 ds drawPuzzleStateDraw */
void drawPuzzleStateDraw(DrawPuzzle *self)
{
    s32 x, y, dx, dy;

    if (objectIsNewState(self)) {
        self->field = (HubObject *) objectListMakeOwn(self->objects, 0x108, 1, 0, 0, 0);
        self->back = (HubBackButton *) objectListMakeOwn(self->objects, 0xEF, 1, 0, 0, 0);
        if (self->pen == NULL) {
            self->pen = spriteListAddAt(self->sprites, 0xBD4, 0xBD5, 10, 10, 0);
        }
        self->sound = 0;
        self->firstX = -1;
        self->firstY = -1;
    }
    if (self->back->pressed || (self->keys.pressed & 2)) {
        drawPuzzleStopSound(self);
        objectSetState(self->back, drawPuzzleButtonOut);
        objectKill(self->field);
        self->sign = drawPuzzleFindSign(self);
        drawPuzzleGivePrize(self);
        drawPuzzleClear(self);
        objectSetState(self, drawPuzzleDrawnLeave);
        return;
    }
    touchGetPlace(&x, &y);
    if (touchIsDown() && x >= FIELD_LEFT && x < FIELD_RIGHT && y >= FIELD_TOP && y < FIELD_BOTTOM) {
        s32 speed;

        if (touchIsPressed()) {
            self->firstX = x;
            self->firstY = y;
            self->lastX = x;
            self->lastY = y;
            return;
        }
        touchGetMove(&dx, &dy);
        speed = dx * dx + dy * dy;
        speed = speed > 0x2000 ? 0x2000 : speed;
        drawPuzzleSound(self, speed);
        if (self->firstX != -1) {
            self->firstX = x;
            self->firstY = y;
            drawPuzzleMark(self, self->firstX, self->firstY);
            self->firstX = -1;
            self->firstY = -1;
        }
        drawPuzzleMark(self, x, y);
        drawPuzzleDrawTrail(self, x, y, speed);
        self->lastX = x;
        self->lastY = y;
    } else {
        drawPuzzleStopSound(self);
    }
}

/* @implements ov1:020E8C1C ds drawPuzzleStateLeave
   the camera goes back to the player */
void drawPuzzleStateLeave(DrawPuzzle *self)
{
    if (objectIsNewState(self)) {
        cameraControlChange(gCameras, self->oldCamera, 1, 0x100, 0);
    }
    self->keys.mask = 0;
    if (!hubCamerasMoving() && self->back->done) {
        objectKill(self->back);
        gScene->puzzleOn = 0;
        gRacers[playersGetLocal()]->busy = 0;
        if (self->sign != -1) {
            objectSetState(self, drawPuzzleLeftPrize);
        } else {
            objectSetState(self, drawPuzzleLeftWait);
        }
    }
}

/* @implements ov1:020E8CCC ds drawPuzzleStatePrize
   the prizes appear above the stone, one every other frame */
void drawPuzzleStatePrize(DrawPuzzle *self)
{
    self->timer++;
    if (self->timer & 1) {
        fx32 x, y, z;

        if (self->prizeCount > 1) {
            z = self->pos.z + randomBetween(&gRandom, -0xCCD, 0xCCD);
            y = self->pos.y + self->prizeHeight;
            x = self->pos.x + randomBetween(&gRandom, -0xCCD, 0xCCD);
        } else {
            x = self->pos.x;
            y = self->pos.y + self->prizeHeight;
            z = self->pos.z;
        }
        objectListMakeOwn(gObjects, self->prizeKind, 4, x, y, z);
        self->prizeCount--;
        if (self->prizeCount == 0) {
            objectSetState(self, drawPuzzlePrizedWait);
        }
    }
}

/* @implements ov1:020E8D68 ds brushPulse
   the size of the brush of the rubbing pictures goes up and down between 1 and 5 */
void brushPulse(void)
{
    if (drawPuzzleBrush.grows) {
        drawPuzzleBrush.size++;
        if (drawPuzzleBrush.size > 5) {
            drawPuzzleBrush.size = 5;
            drawPuzzleBrush.grows = 0;
        }
    } else {
        drawPuzzleBrush.size--;
        if (drawPuzzleBrush.size < 1) {
            drawPuzzleBrush.size = 1;
            drawPuzzleBrush.grows = 1;
        }
    }
}

}
