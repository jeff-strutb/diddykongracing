/* ringdoor.cpp: the door that is opened by drawing a ring on the lower screen. The camera goes to it, the pen marks an 8 by 8
   field, and when the pen is lifted the marks are held against the shape of a ring. A door that was opened stays open. */
#include "ds.h"
#include "nitro.h"
#include "hubobjects.h"

#define RING_DOOR_OPEN 8                        /* the bit in the saved progress */
#define PAD_B 2

struct RingDoor : Talker {
    BigModel door;                              /* 21C */
    ObjectList things;                          /* 3A4: what lies on the lower screen */
    Input input;                                /* 3DC */
    s32 f3EC;
    void *oldView;                              /* 3F0 */
    Thing *picture;                             /* 3F4 */
    Sign *back;                                 /* 3F8 */
    s32 marks[2];                               /* 3FC: a bit for each square of the field */
    u8 shaking;                                 /* 404: frames left */
    u8 solved;                                  /* 405 */
    s32 sound;                                  /* 408 */
    u8 modelGone;                               /* 40C */

    void cornerButtonSlideOut();
    void ringDoorLook();
    void ringDoorOpen();
    void ringDoorOpened();
    void ringDoorReturn();
    void ringDoorRub();
    void ringDoorShake();
    void ringDoorWait();
};

extern "C" {
extern u8 vtRingDoor[];
extern u8 vtRingDoorPart[];
/* The states a door is compared with or put into, and those of the signs it puts up, one constant for each place that
   names one. */
typedef void (RingDoor::*RingDoorState)();
RingDoorState ringDoorThinkWait2 = &RingDoor::ringDoorWait;
RingDoorState ringDoorThinkLook = &RingDoor::ringDoorLook;
RingDoorState ringDoorThinkOpened2 = &RingDoor::ringDoorOpened;
RingDoorState ringDoorThinkRub = &RingDoor::ringDoorRub;
RingDoorState ringDoorThinkReturn2 = &RingDoor::ringDoorReturn;
RingDoorState ringDoorThinkWait = &RingDoor::ringDoorWait;
RingDoorState ringDoorThinkOpen = &RingDoor::ringDoorOpen;
RingDoorState ringDoorThinkReturn = &RingDoor::ringDoorReturn;
RingDoorState ringDoorThinkOpened = &RingDoor::ringDoorOpened;
RingDoorState ringDoorThinkShake = &RingDoor::ringDoorShake;
RingDoorState backThinkLeave = &RingDoor::cornerButtonSlideOut;
RingDoorState ringDoorThinkOpened3 = &RingDoor::ringDoorOpened;
static inline RingDoorState ringDoorState(RingDoor *self) { return (RingDoorState) self->think; }

void scribblePadClear(Thing *self);                /* empties the drawing */

void ringDoorClear(RingDoor *self);

/* @implements ov1:020E96D0 ds ringMatches
   all bits of the ring are set and none beside it */
BOOL ringMatches(u32 ring, u32 beside, u32 marks)
{
    if (ring == (ring & marks) && !(beside & marks))
        return TRUE;
    return FALSE;
}

/* @implements ov1:020E96E8 ds ringDoorDestroy */
RingDoor *ringDoorDestroy(RingDoor *self)
{
    *(void **) self = vtRingDoor;
    self->vt2 = vtRingDoorPart;
    if (padHasUser(gPad, &self->input))
        padRemoveUser(gPad, &self->input);
    objectListEmpty(&self->things);
    if (!self->modelGone)
        modelDestroy(&self->model);
    hitMeshDestroy(&self->door);
    objectListDestroy(&self->things);
    touchModelDestroy2(self);
    return self;
}

/* @implements ov1:020E9758 ds ringDoorDelete */
RingDoor *ringDoorDelete(RingDoor *self)
{
    *(void **) self = vtRingDoor;
    self->vt2 = vtRingDoorPart;
    if (padHasUser(gPad, &self->input))
        padRemoveUser(gPad, &self->input);
    objectListEmpty(&self->things);
    if (!self->modelGone)
        modelDestroy(&self->model);
    hitMeshDestroy(&self->door);
    objectListDestroy(&self->things);
    touchModelDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020E97D0 ds ringDoorInit */
void ringDoorInit(RingDoor *self)
{
    self->order = 3;
    hitMeshLoad(&self->door, 0xFC6);
    self->talkBox.x = 0x6000;
    self->talkBox.y = 0x5000;
    self->talkBox.z = 0x6000;
    touchModelStart(self);
    self->bubbleRadius = 0x2000;
    modelLoad(&self->model, 0x838);
    self->modelGone = 0;
    animPlayerInit(&self->anim);
    animPlayerStart(&self->anim, assetGet(0x894), 0, 0, 3, FX_ONE);
    fx32 scale = self->place->turned.scale;
    placedSetScale(self, scale, scale, scale);
    placedSetRot(self, 0, self->place->turned.angle, 0);
    placedGetMtx(self, &self->matrix);
    padAddUser(gPad, &self->input, 9);
    self->input.mask = 0;
    self->solved = 0;
    if (progressHasInAdventure(gameProgress, RING_DOOR_OPEN)) {
        objectSetState(self, (Think) ringDoorThinkOpened3);
        return;
    }
    touchObjectMakeMarker(self);
    ringDoorClear(self);
    objectSetState(self, (Think) ringDoorThinkWait2);
}

/* @implements ov1:020E98DC ds ringDoorChosen */
void ringDoorChosen(RingDoor *self)
{
    if (!freezeIsOn() && touchIsPressed()) {
        World *world = gScene;
        if (!world->busy) {
            world->busy = 1;
            self->input.mask = 0x2FFF;
            if (gRacers)
                DRIVER(gRacers)->stop();
            self->showBubble(FALSE);
            objectSetState(self, (Think) ringDoorThinkLook);
        }
    }
}

/* @implements ov1:020E9944 ds ringDoorUpdate */
void ringDoorUpdate(RingDoor *self)
{
    touchModelUpdate(self);
    objectListUpdate(&self->things, 0);
    hitMeshPlace(&self->door, &self->scale, &self->rot, &self->pos);
    placedGetMtx(self, &self->matrix);
}

/* @implements ov1:020E997C ds ringDoorRubSound
   higher and louder the faster the pen moves */
void ringDoorRubSound(RingDoor *self, s32 speed)
{
    if (self->sound == 0 || !soundIsPlaying(self->sound))
        self->sound = soundPlaySimple(0x17, FX_ONE, 3, 0);
    soundSetPitch(self->sound, fxClamp((speed << 5) - 0x1000, -0x1000, 0x800));
    soundSetVolume(self->sound, FX_MulFunc(fxClamp(speed << 10 >> 12, 0, 0x7F) << 12, 0x20));
}

/* @implements ov1:020E99E8 ds ringDoorStopSound */
BOOL ringDoorStopSound(RingDoor *self)
{
    if (self->sound && soundIsPlaying(self->sound)) {
        soundStop(self->sound);
        self->sound = 0;
        return TRUE;
    }
    return FALSE;
}

/* @implements ov1:020E9A18 ds ringDoorClear */
void ringDoorClear(RingDoor *self)
{
    for (s32 i = 0; i < 2; i++)
        self->marks[i] = 0;
}

/* @implements ov1:020E9A2C ds ringDoorMark
   the squares of the field are 16 points wide */
void ringDoorMark(RingDoor *self, s32 x, s32 y)
{
    s32 row = (y - 0x20) >> 4;
    s32 bit = ((x - 0x40) >> 4) + (row << 3);
    if (bit > 31)
        bit -= 32;
    self->marks[row >> 2] |= 1 << bit;
}

/* @implements ov1:020E9A58 ds ringDoorIsRing */
BOOL ringDoorIsRing(RingDoor *self)
{
    s32 halves = 0;
    if (ringMatches(0x42242424, 0x81C3C3, self->marks[0]))
        halves++;
    if (ringMatches(0x18420081, 0x81003C3C, self->marks[1]))
        halves++;
    if (halves == 2)
        return TRUE;
    return FALSE;
}

/* @implements ov1:020E9AA4 ds ringDoorDraw */
void ringDoorDraw(RingDoor *self, void *view)
{
    if (ringDoorState(self) != ringDoorThinkOpened2)
        touchModelDraw(self, view);
}

/* @implements ov1:020E9AF0 ds ringDoorWait */
void ringDoorWait(RingDoor *self)
{
    if (gScene->busy) {
        self->showBubble(FALSE);
        return;
    }
    self->showBubble(TRUE);
    touchObjectCheck(self, FALSE);
}

/* @implements ov1:020E9B24 ds ringDoorLook
   the camera goes to the door; the drawing starts when the pen has been lifted */
void ringDoorLook(RingDoor *self)
{
    if (objectIsNewState(self)) {
        heapNameNext(0x18);
        self->oldView = gCameras->view;
        void *view = objectNew(0x90);
        if (view)
            view = pointCameraInit(view, 0, gSetups);
        cameraControlChange(gCameras, view, 2, 0x100, 8);
    }
    if (!touchIsDown())
        objectSetState(self, (Think) ringDoorThinkRub);
}

/* @implements ov1:020E9B90 ds ringDoorRub */
void ringDoorRub(RingDoor *self)
{
    s32 x, y, dx, dy;

    if (objectIsNewState(self)) {
        self->picture = objectListMakeOwn(&self->things, 0xF0, 1, 0, 0, 0);
        self->back = (Sign *) objectListMakeOwn(&self->things, 0xEF, 1, 0, 0, 0);
        self->sound = 0;
    }
    padReadUser(gPad, &self->input);
    if (self->back->pressed || (self->input.pressed & PAD_B)) {
        ringDoorStopSound(self);
        soundPlaySimple(0x1B, FX_ONE, 3, 0);
        objectSetState(self->back, (Think) backThinkLeave);
        objectKill(self->picture);
        objectSetState(self, (Think) ringDoorThinkReturn2);
        return;
    }
    touchGetPlace(&x, &y);
    if (touchIsDown() && x > 0x40 && x < 0xC0 && y > 0x20 && y < 0xA0) {
        touchGetMove(&dx, &dy);
        ringDoorRubSound(self, dx * dx + dy * dy);
        ringDoorMark(self, x, y);
        return;
    }
    if (ringDoorIsRing(self)) {
        soundPlaySimple(0x1A, FX_ONE, 3, 0);
        objectSetState(self->back, (Think) backThinkLeave);
        objectKill(self->picture);
        self->solved = 1;
        objectSetState(self, (Think) ringDoorThinkShake);
    } else if (ringDoorStopSound(self)) {
        soundPlaySimple(0x1B, FX_ONE, 3, 0);
    }
    ringDoorClear(self);
    scribblePadClear(self->picture);
}

/* @implements ov1:020E9D04 ds ringDoorShake */
void ringDoorShake(RingDoor *self)
{
    if (objectIsNewState(self)) {
        self->shaking = 0x1E;
        self->sound = soundPlaySimple(0x18, FX_ONE, 3, 0);
    }
    if (self->shaking == 0) {
        Placement *place = self->place;
        soundStop(self->sound);
        placedSetPos(self, place->pos.x, place->pos.y, place->pos.z);
        objectSetState(self, (Think) ringDoorThinkOpen);
        return;
    }
    fx32 dx = randomBelow(&gRandom, 0x80);
    fx32 dy = randomBelow(&gRandom, 0x80);
    fx32 dz = randomBelow(&gRandom, 0x80);
    Placement *place = self->place;
    placedSetPos(self, place->pos.x + dx, place->pos.y + dy, place->pos.z + dz);
    self->shaking--;
}

/* @implements ov1:020E9DE0 ds ringDoorOpen */
void ringDoorOpen(RingDoor *self)
{
    if (objectIsNewState(self)) {
        self->sound = soundPlaySimple(0x19, FX_ONE, 3, 0);
        animPlayerStartFile(&self->anim, 0x894, 0, 0, 2, FX_ONE);
    }
    animPlayerUpdateSame(&self->anim);
    if (animPlayerGetLoops(&self->anim) == TRUE) {
        modelHidePart(&self->door, 1);
        ringDoorStopSound(self);
        objectSetState(self, (Think) ringDoorThinkReturn);
    }
}

/* @implements ov1:020E9E58 ds ringDoorReturn
   gives the camera back to the player */
void ringDoorReturn(RingDoor *self)
{
    if (objectIsNewState(self)) {
        cameraControlChange(gCameras, self->oldView, 1, 0x100, 0);
        gScene->busy = 0;
    }
    self->input.mask = 0;
    if (!cameraIsMoving(gCameras) && self->back->gone) {
        objectKill(self->back);
        if (self->solved) {
            progressSetInAdventure(gameProgress, RING_DOOR_OPEN);
            saveGame();
            objectSetState(self, (Think) ringDoorThinkOpened);
            return;
        }
        objectSetState(self, (Think) ringDoorThinkWait);
    }
}

/* @implements ov1:020E9F04 ds ringDoorOpened */
void ringDoorOpened(RingDoor *self)
{
    if (objectIsNewState(self)) {
        if (padHasUser(gPad, &self->input))
            padRemoveUser(gPad, &self->input);
        objectListEmpty(&self->things);
        modelHidePart(&self->door, 1);
        if (!self->modelGone) {
            modelDestroy(&self->model);
            self->modelGone = 1;
        }
    }
}

/* @implements ov1:020EA010 ds ringDoorPartDraw
   from the part at 0x48 to the whole: the compiler's step */
asm void ringDoorPartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =ringDoorDraw
    push {r2}
    mov r2, r12
    pop {pc}
}
}
