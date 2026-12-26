/* tt.cpp: T.T. on the island, once he has been freed. Like Taj he walks along a path, comes when he is called or met, says one
   thing and walks home; he has no menu. */
#include "ds.h"
#include "nitro.h"

extern "C" {
#include "hubthings.h"

struct ClockTT : TapThing {
    ThingList things;                           /* 21C */
    u8 pad228[0x3C];
    ThingKeys keys;                             /* 264 */
    HitBody body;                               /* 278 */
    ThingPath path;                             /* 2BC */
    fx32 pathPos;                               /* 2F0 */
    u8 pad2F4[0x30];
    Vec goal;                                   /* 324 */
    s32 wantedYaw;                              /* 330 */
    fx32 reach;                                 /* 334: squared, as near as he goes */
    Vec home;                                   /* 338: where he stood when the talk began */
    s32 homeYaw;                                /* 344 */
    HubPlayer *player;                          /* 348 */
    HubTextBox *box;                            /* 34C */
    u8 pad350[4];
    u16 wait;                                   /* 354: frames until he can be met again */
    u8 returning;                               /* 356 */
    u8 pad357;
    s32 text;                                   /* 358 */

    void ttEndTalk();
    void ttLook();
    void ttTalk();
    void ttTalkOver();
    void ttTurnThere();
    void ttWalk();
    void ttWander();
};

extern u8 vtTt[], vtTtPart[];

/* The states he is put into or compared with, one constant for each place that names one; the compiler lays them out from the
   last but one back to the first, then the last. */
typedef void (ClockTT::*TtState)();
extern const TtState ttTalkOverTurn, ttEndTalkOver, ttTalkEnd, ttLookedTalk, ttTurnedLook, ttTurnedWalk, ttTurnedWander,
    ttWalkedTurn, ttCalledWalk, ttIsWandering, ttStartWander;
const TtState ttIsWandering = &ClockTT::ttWander;
const TtState ttCalledWalk = &ClockTT::ttWalk;
const TtState ttWalkedTurn = &ClockTT::ttTurnThere;
const TtState ttTurnedWander = &ClockTT::ttWander;
const TtState ttTurnedWalk = &ClockTT::ttWalk;
const TtState ttTurnedLook = &ClockTT::ttLook;
const TtState ttLookedTalk = &ClockTT::ttTalk;
const TtState ttTalkEnd = &ClockTT::ttEndTalk;
const TtState ttEndTalkOver = &ClockTT::ttTalkOver;
const TtState ttTalkOverTurn = &ClockTT::ttTurnThere;
const TtState ttStartWander = &ClockTT::ttWander;

static inline TtState ttGetState(ClockTT *self) { return (TtState) self->state; }

s32 progressCountTtAmulet(void *saved);
BOOL progressAllTimesBeaten(void *saved);

/* the numbers of his animations: 0x5F3 walks, 0x5EF stands and talks */
static inline void ttAnimate(ClockTT *self, s32 file, s32 mode, fx32 speed)
{
    animPlayerStartFile(&self->animator, file, 0, 0, mode, speed);
}

/* @implements ov1:020F4508 ds ttDestroy */
ClockTT *ttDestroy(ClockTT *self)
{
    *(void **) self = vtTt;
    self->vtDrawn = vtTtPart;
    colliderListTake(gColliders, &self->body);
    padRemoveUser(gPad, &self->keys);
    objectListEmpty(&self->things);
    modelDestroy(&self->model);
    splineDestroy(&self->path);
    objectListDestroy(&self->things);
    touchModelDestroy2(self);
    return self;
}

/* @implements ov1:020F4570 ds ttDelete */
ClockTT *ttDelete(ClockTT *self)
{
    *(void **) self = vtTt;
    self->vtDrawn = vtTtPart;
    colliderListTake(gColliders, &self->body);
    padRemoveUser(gPad, &self->keys);
    objectListEmpty(&self->things);
    modelDestroy(&self->model);
    splineDestroy(&self->path);
    objectListDestroy(&self->things);
    touchModelDestroy2(self);
    objectFree(self);
    return self;
}

void ttInitPath(ClockTT *self);

/* @implements ov1:020F45DC ds ttStart */
void ttStart(ClockTT *self)
{
    touchModelStart(self);
    self->iconHeight = 0x3000;
    modelLoad(&self->model, 0x5EC);
    animPlayerInit(&self->animator);
    ttAnimate(self, 0x5F3, 3, 0x4000);
    objectSetState(self, (ThingState) ttStartWander);
    ttInitPath(self);
    self->player = gRacers;
    padAddUser(gPad, &self->keys, 0xB);
    self->keys.mask = PAD_BUTTON_L;
    self->tapRange = 0x64000;
    mapAdd(self, 0x9E8, 0x995, 2, 1);
    touchObjectMakeMarker(self);
    objectSetBody(self, &self->body, 0xB, 0x4CD);
    colliderSetKind(&self->body, 7);
    self->body.flags &= ~2;
    Vec at;
    at.x = self->pos.x;
    at.y = self->pos.y;
    at.z = self->pos.z;
    at.y += 0x4CD;
    colliderPlace(&self->body, &at);
    colliderListAdd(gColliders, &self->body);
    self->wait = 0;
    self->reach = 0;
    self->returning = 0;
}

void ttBeginTalk(ClockTT *self);

/* @implements ov1:020F46F4 ds ttTapped */
void ttTapped(ClockTT *self)
{
    if (!freezeIsOn() && touchIsPressed())
        ttBeginTalk(self);
}

/* @implements ov1:020F4710 ds ttUpdate */
void ttUpdate(ClockTT *self)
{
    self->body.from.x = self->pos.x;
    self->body.from.y = self->pos.y;
    self->body.from.z = self->pos.z;
    padReadUser(gPad, &self->keys);
    touchModelUpdate(self);
    animPlayerUpdateSame(&self->animator);
    objectListUpdate(&self->things, 0);
    self->body.to.x = self->pos.x;
    self->body.to.y = self->pos.y;
    self->body.to.z = self->pos.z;
}

static inline BOOL ttMayBeMet(ClockTT *self)
{
    return ttIsWandering == ttGetState(self) && self->wait == 0;
}

/* @implements ov1:020F4768 ds ttTouch */
void ttTouch(ClockTT *self)
{
    if (ttMayBeMet(self))
        ttBeginTalk(self);
}

/* @implements ov1:020F47B8 ds ttInitPath */
void ttInitPath(ClockTT *self)
{
    splineStartAtId(&self->path, 1, gSetups, 0xA);
}

/* @implements ov1:020F47D4 ds ttFollowPath */
void ttFollowPath(ClockTT *self)
{
    splineGetMatrix(&self->path, &self->pathPos, &self->pos, &self->scale, &self->matrix);
    self->rot.y = FX_Atan2Idx(self->matrix.m[2][0], self->matrix.m[2][2]) << 4;
    self->pathPos += 0x80;
}

/* @implements ov1:020F4818 ds ttTurn
   a step towards the wanted way; TRUE when he looks there */
BOOL ttTurn(ClockTT *self)
{
    s32 side = 0;
    BOOL done = FALSE;
    s32 yaw = self->rot.y;
    s32 want = fxWrap(self->wantedYaw, yaw - 0x80000, yaw + 0x7FFFF);
    if (want > yaw + 0x3000 && want <= yaw + 0x80000)
        side = 2;
    else if (want < yaw - 0x3000 && want >= yaw - 0x80000)
        side = 1;
    else
        done = TRUE;
    if (side == 1)
        self->rot.y -= 0x5000;
    else if (side == 2)
        self->rot.y += 0x5000;
    return done;
}

/* @implements ov1:020F488C ds ttBeginTalk
   what he says depends on how many of his ghosts the player has beaten */
void ttBeginTalk(ClockTT *self)
{
    if (!gScene[LEVEL_TALKING]) {
        gScene[LEVEL_TALKING] = 1;
        Vec *at = &self->player->pos;
        pauseSetEnabled(FALSE);
        padSetUserOrder(gPad, &self->keys, 0xA);
        self->keys.mask = 0x2FFF;
        gRacers->halt();
        self->allowTap(FALSE);
        vecSet(&self->home, self->pos.x, self->pos.y, self->pos.z);
        self->homeYaw = self->rot.y;
        if (progressAllTimesBeaten(gameProgress))
            self->text = 0x144E;
        else if (progressCountTtAmulet(gameProgress) > 1)
            self->text = 0xBDB;
        else
            self->text = 0xBDA;
        self->returning = 0;
        vecSet(&self->goal, at->x, at->y, at->z);
        self->reach = 0x12100;
        objectSetState(self, (ThingState) ttCalledWalk);
    }
}

/* @implements ov1:020F4988 ds ttWander */
void ttWander(ClockTT *self)
{
    if (gScene[LEVEL_TALKING]) {
        self->allowTap(FALSE);
    } else {
        self->allowTap(TRUE);
        touchObjectCheck(self, 0);
    }
    if (objectIsNewState(self))
        ttAnimate(self, 0x5F3, 3, 0x4000);
    ttFollowPath(self);
    self->pos.y += 0x1000;
    areaTreeFindGround(gGround->ground, &self->pos, &self->pos, 0, 0, NULL);
    self->matrix.m[3][1] = self->pos.y;
    if (self->near) {
        BOOL called = (self->keys.pressed & PAD_BUTTON_L) ? TRUE : FALSE;
        BOOL met = vecDistanceSquared(&self->pos, &self->player->pos) < 0x4000 ? TRUE : FALSE;
        if (called || (met && self->wait == 0))
            ttBeginTalk(self);
    }
    if (self->wait)
        self->wait--;
}

/* @implements ov1:020F4A78 ds ttWalk */
void ttWalk(ClockTT *self)
{
    if (objectIsNewState(self)) {
        if (self->returning)
            ttAnimate(self, 0x5F3, 3, 0x4000);
        else
            ttAnimate(self, 0x5F3, 3, 0x7000);
    }
    self->wantedYaw = placedGetDistance(self, &self->goal);
    ttTurn(self);
    fx32 speed = self->returning ? 0x80 : 0xA0;
    Vec way;
    Mtx43 turned;
    mtx43FromAngles(&turned, &self->rot, 3);
    mtx43GetRow(&turned, &way, 2);
    vecScale(-speed, &way, &way);
    VEC_Add(&self->pos, &way, &self->pos);
    if (vecDistanceSquared(&self->pos, &self->goal) < self->reach) {
        if (self->returning)
            self->wantedYaw = self->homeYaw;
        objectSetState(self, (ThingState) ttWalkedTurn);
    }
    self->pos.y += 0x800;
    areaTreeFindGround(gTrack, &self->pos, &self->pos, 0, 0, NULL);
    placedGetMtx(self, &self->matrix);
}

/* @implements ov1:020F4B84 ds ttTurnThere */
void ttTurnThere(ClockTT *self)
{
    if (objectIsNewState(self))
        ttAnimate(self, 0x5EF, 4, 0x4CD);
    if (ttTurn(self)) {
        if (self->returning) {
            if (vecDistanceSquared(&self->pos, &self->goal) < self->reach)
                objectSetState(self, (ThingState) ttTurnedWander);
            else
                objectSetState(self, (ThingState) ttTurnedWalk);
        } else {
            objectSetState(self, (ThingState) ttTurnedLook);
        }
    }
    placedGetMtx(self, &self->matrix);
}

/* @implements ov1:020F4C1C ds ttLook
   a camera to the side of the middle between them, high enough over the ground */
void ttLook(ClockTT *self)
{
    if (objectIsNewState(self)) {
        Vec middle, eye, ground;
        gRacers->busy = 1;
        gRacers->halt();
        u16 angle = placedGetDistance(self->player, &self->pos) >> 4;
        eye.x = FX_CosIdx(angle) * 0x4000 >> 12;
        eye.y = 0xA00;
        eye.z = -(FX_SinIdx(angle) * 0x3000 >> 12);
        vecSet(&middle, (self->pos.x + self->player->pos.x) >> 1, self->pos.y, (self->pos.z + self->player->pos.z) >> 1);
        VEC_Add(&middle, &eye, &eye);
        BOOL found = areaTreeFindGround(gTrack, &eye, &ground, 0, 0, NULL);
        s32 tries = 0;
        while (!found && tries < 4) {
            eye.y += 0x1000;
            found = areaTreeFindGround(gTrack, &eye, &ground, 0, 0, NULL);
            tries++;
        }
        if (eye.y - ground.y < 0x99A)
            eye.y = ground.y + 0x99A;
        void *camera = objectNew(0x90);
        if (camera != NULL)
            camera = fixedCameraInit(camera, eye.x, eye.y, eye.z, middle.x, middle.y + 0x1400, middle.z);
        cameraControlChange(gCameras, camera, 3, 0xCD, 0);
    }
    objectSetState(self, (ThingState) ttLookedTalk);
}

/* @implements ov1:020F4D4C ds ttTalk */
void ttTalk(ClockTT *self)
{
    if (objectIsNewState(self)) {
        ttAnimate(self, 0x5EF, 4, 0x4CD);
        self->box = (HubTextBox *) objectListMakeOwn(&self->things, 0xEE, 1, 0, 0, 0);
        textBoxSetText(self->box, self->text);
        G2S_SetBlendAlpha(1, 0x14, 0xA, 6);
    }
    if (self->box->closed) {
        objectKill(self->box);
        objectSetState(self, (ThingState) ttTalkEnd);
    }
    placedGetMtx(self, &self->matrix);
}

/* @implements ov1:020F4DE4 ds ttEndTalk */
void ttEndTalk(ClockTT *self)
{
    if (objectIsNewState(self))
        gRacers->letGo(TRUE);
    if (!cameraMoves(gCameras))
        objectSetState(self, (ThingState) ttEndTalkOver);
    placedGetMtx(self, &self->matrix);
}

/* @implements ov1:020F4E34 ds ttTalkOver */
void ttTalkOver(ClockTT *self)
{
    pauseSetEnabled(TRUE);
    padSetUserOrder(gPad, &self->keys, 0xB);
    self->keys.mask = PAD_BUTTON_L;
    gRacers->busy = 0;
    self->wait = 150;
    self->returning = 1;
    self->reach = 0x900;
    self->goal.x = self->home.x;
    self->goal.y = self->home.y;
    self->goal.z = self->home.z;
    if (vecDistanceSquared(&self->pos, &self->goal) < self->reach)
        self->wantedYaw = self->homeYaw;
    else
        self->wantedYaw = placedGetDistance(self, &self->goal);
    gScene[LEVEL_TALKING] = 0;
    objectSetState(self, (ThingState) ttTalkOverTurn);
}
}
