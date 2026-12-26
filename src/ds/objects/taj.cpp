/* taj.cpp: Taj on the island. He walks along his path until the player comes near, is called or has earned a challenge; then
   he comes over, a camera shows them both, and he talks or opens his menu: another vehicle, a challenge, the wishes.
   What he does is one function for each state; self->state holds the present one. */
#include "ds.h"
#include "nitro.h"

extern "C" {
#include "hubthings.h"

#define TAJ_MENU_ENTRIES 4
#define TAJ_CHOICES 5

enum { CHALLENGE_NONE = -1, CHALLENGE_CAR, CHALLENGE_HOVER, CHALLENGE_PLANE, CHALLENGE_TORCHES, CHALLENGE_TOKENS };

/* The object that runs a challenge; the race takes the vehicle, the other two nothing. */
struct RaceChallenge : HubThing {
    virtual void v20(); virtual void v24(); virtual void v28(); virtual void v2C(); virtual void v30(); virtual void v34();
    virtual void v38();
    virtual void begin(s32 which);              /* +3C */
};
struct TorchChallenge : HubThing {
    virtual void v20(); virtual void v24(); virtual void v28(); virtual void v2C(); virtual void v30(); virtual void v34();
    virtual void v38();
    virtual void begin();                       /* +3C */
    u8 pad48[0x68];
    s32 frames;                                 /* B0: gone by */
    u8 halted;                                  /* B4: while Taj talks */

    void challengeRun();
};

struct Taj : TapThing {
    ThingList things;                           /* 21C */
    u8 pad228[0x2C];
    ThingKeys keys;                             /* 254 */
    HitBody body;                               /* 268 */
    HubPicture *picture;                        /* 2AC */
    void *shadow;                               /* 2B0: its texture */
    ThingPath path;                             /* 2B4 */
    fx32 pathPos;                               /* 2E8 */
    u8 pad2EC[0x30];
    Vec goal;                                   /* 31C */
    s32 wantedYaw;                              /* 328 */
    fx32 reach;                                 /* 32C: squared, as near as he goes */
    fx32 farAway;                               /* 330: squared, the player has left him */
    Vec home;                                   /* 334: where he stood when the talk began */
    s32 homeYaw;                                /* 340: filled from the scale by mistake */
    HubPlayer *player;                          /* 344 */
    HubTextBox *box;                            /* 348 */
    u8 pad34C[0x18];
    u16 wait;                                   /* 364: frames until he can be spoken to again */
    u8 returning;                               /* 366 */
    u8 pad367;
    s32 text;                                   /* 368 */
    u32 timer;                                  /* 36C */
    u32 step;                                   /* 370: of the menu */
    u8 stepNew;                                 /* 374 */
    u8 cancelled;                               /* 375 */
    u8 pad376[2];
    HubSprite *entries[TAJ_MENU_ENTRIES];       /* 378 */
    HubSprite *choices[TAJ_CHOICES];            /* 388 */
    HubSprite *frame;                           /* 39C: drawn once behind every entry */
    HubSprite *leftArrow, *rightArrow;          /* 3A0 */
    u8 cursor;                                  /* 3A8 */
    u8 chosen;                                  /* 3A9 */
    u8 vehicle;                                 /* 3AA */
    u8 choiceCount;                             /* 3AB */
    s32 challenge;                              /* 3AC */
    u8 justWon;                                 /* 3B0 */
    u8 firstTime;                               /* 3B1 */
    u8 inChallenge;                             /* 3B2 */
    u8 metInChallenge;                          /* 3B3 */
    u8 visible;                                 /* 3B4 */
    u8 pad3B5[3];
    fx32 light;                                 /* 3B8: of both screens, 0 to -16 */
    TorchChallenge *torches;                    /* 3BC */
    Vec playerPos;                              /* 3C0: kept while the vehicle changes */
    Vec playerRot;                              /* 3CC */
    PlayerMotion playerMotion;                  /* 3D8 */
    u8 newsTold;                                /* 3F4 */
    u8 pad3F5[3];
    GroundHits hits;                            /* 3F8 */

    void tajAway();
    void tajChangeVehicle();
    void tajConjure();
    void tajEndTalk();
    void tajFadeToChallenge();
    void tajGreet();
    void tajLook();
    void tajMenu();
    void tajOpenWishes();
    void tajStandBeside();
    void tajTakeToTent();
    void tajTalk();
    void tajTalkOver();
    void tajTurnThere();
    void tajWalk();
    void tajWander();
    void tajWarpNear();
    void tajWarpToPath();
};

typedef struct { s16 file, colours; s32 x, y; } ChoicePlace;

extern u8 vtTaj[], vtTajPart[];

/* The states he is compared with or put into, one constant for each place that names one, and two states of others: of the
   picture behind the menu and of the torches. Behind them lie the places of the pictures one can choose from. */
typedef void (Taj::*TajState)();
typedef void (HubPicture::*PictureState)();
typedef void (TorchChallenge::*TorchState)();
static inline TajState tajState(Taj *self) { return (TajState) self->state; }
static inline TorchState torchState(TorchChallenge *self) { return (TorchState) self->state; }
extern const ChoicePlace tajVehiclePlaces[3], tajChallengePlaces[TAJ_CHOICES];
extern const PictureState tajPictureLeave;
extern const TorchState tajTorchesRunning;
extern const TajState tajChangedEndTalk, tajChangedConjure, tajConjuredFade, tajWarpedWalk, tajWarpedWander,
    tajTalkOverStand, tajGreetLook, tajStandLook, tajMenuExit, tajMenuWishes, tajMenuTalk, tajMenuSameVehicle,
    tajMenuChange, tajTalkEnd, tajTalkConjure, tajTalkChange, tajTalkToTent, tajTalkOverWarp, tajEndTalkOver,
    tajTurnedLook, tajTurnedWander, tajWalkedTurn, tajLostWarp, tajBegunStand, tajBegunAway, tajCalledWarp,
    tajCalledWalk, tajIsWandering, tajIsAway, tajIsWarping, tajIsConjuring, tajIsChanging, tajIsLooking,
    tajIsGreeting, tajIsInMenu, tajIsTalking, tajIsAwayFirst, tajStartWander, tajStartGreet, tajTalkMenu,
    tajLookedTalk;
const ChoicePlace tajVehiclePlaces[3] = {
    { 0x9E3, 0x9DE, 0x80, 0x60 },
    { 0x9E4, 0x9DF, 0x30, 0x60 },
    { 0x9E5, 0x9E0, 0xd0, 0x60 },
};
const TajState tajLookedTalk = &Taj::tajTalk;
const TajState tajTalkMenu = &Taj::tajMenu;
const TajState tajStartGreet = &Taj::tajGreet;
const TajState tajStartWander = &Taj::tajWander;
const TajState tajIsAwayFirst = &Taj::tajAway;
const TajState tajIsTalking = &Taj::tajTalk;
const TajState tajIsInMenu = &Taj::tajMenu;
const TajState tajIsGreeting = &Taj::tajGreet;
const TajState tajIsLooking = &Taj::tajLook;
const TajState tajIsChanging = &Taj::tajChangeVehicle;
const TajState tajIsConjuring = &Taj::tajConjure;
const TajState tajIsWarping = &Taj::tajWarpNear;
const TajState tajIsAway = &Taj::tajAway;
const TajState tajIsWandering = &Taj::tajWander;
const TajState tajCalledWalk = &Taj::tajWalk;
const TajState tajCalledWarp = &Taj::tajWarpNear;
const TajState tajBegunAway = &Taj::tajAway;
const TajState tajBegunStand = &Taj::tajStandBeside;
const TajState tajLostWarp = &Taj::tajWarpToPath;
const TajState tajWalkedTurn = &Taj::tajTurnThere;
const TajState tajTurnedWander = &Taj::tajWander;
const TajState tajTurnedLook = &Taj::tajLook;
const PictureState tajPictureLeave = &HubPicture::cornerButtonSlideOut;
const TajState tajTalkOverWarp = &Taj::tajWarpToPath;
const TajState tajTalkToTent = &Taj::tajTakeToTent;
const TajState tajTalkChange = &Taj::tajChangeVehicle;
const TajState tajTalkConjure = &Taj::tajConjure;
const TajState tajTalkEnd = &Taj::tajEndTalk;
const TajState tajMenuChange = &Taj::tajChangeVehicle;
const TajState tajMenuSameVehicle = &Taj::tajEndTalk;
const TajState tajMenuTalk = &Taj::tajTalk;
const TajState tajMenuWishes = &Taj::tajOpenWishes;
const TajState tajMenuExit = &Taj::tajEndTalk;
const TajState tajEndTalkOver = &Taj::tajTalkOver;
const TajState tajGreetLook = &Taj::tajLook;
const TajState tajTalkOverStand = &Taj::tajStandBeside;
const TajState tajWarpedWander = &Taj::tajWander;
const TajState tajWarpedWalk = &Taj::tajWalk;
const TajState tajConjuredFade = &Taj::tajFadeToChallenge;
const TajState tajStandLook = &Taj::tajLook;
const TajState tajChangedConjure = &Taj::tajConjure;
const TajState tajChangedEndTalk = &Taj::tajEndTalk;
const TorchState tajTorchesRunning = &TorchChallenge::challengeRun;
const ChoicePlace tajChallengePlaces[TAJ_CHOICES] = {
    { 0x9E3, 0x9DE, 0x80, 0x3c },
    { 0x9E5, 0x9E0, 0x58, 0x84 },
    { 0x9E4, 0x9DF, 0xa8, 0x84 },
    { 0x9E7, 0x9E2, 0x30, 0x3c },
    { 0x9E6, 0x9E1, 0xd0, 0x3c },
};
extern const s16 tajMenuTexts[TAJ_MENU_ENTRIES];

extern s32 gameKind;                          /* the kind of game */
u32 surfaceForBeast(u32 surface);
void racerPlaceSpheres(HubPlayer *player);
void progressAddNewBalloon(void *saved);
void progressSetLastVehicle(void *saved, s32 game, s32 vehicle);
void mapCentre(void *map, s32 a, Vec *at);
void *mapGet(void);
void hubPlacePlayer(void *level, s32 vehicle);
void hubRemovePlayer(void *level);

/* the numbers of his animations: 0x4BC stands, 0x4BD walks, 0x4BF talks, 0x83A conjures */
static inline void tajAnimate(Taj *self, s32 file, s32 mode, fx32 speed)
{
    animPlayerStartFile(&self->animator, file, 0, 0, mode, speed);
}

static inline void tajPuff(Taj *self)
{
    objectListMakeOwn(gObjects, 0x5C, 4, self->pos.x, self->pos.y, self->pos.z);
}

static inline void tajSparkle(const Vec *at)
{
    s32 aside = randomBelow(0x4CD);
    s32 ahead = randomBelow(0x4CD);
    objectListMakeOwn(gObjects, 0x119, 4, at->x + aside - 0x266, at->y + 0xCCD, at->z + ahead - 0x266);
}

static inline s32 tajPickVoice(void)
{
    switch (randomBelow(3)) {
    case 0: return 0xD6;
    case 1: return 0xD4;
    case 2: return 0xD5;
    }
    return 0;
}

/* @implements ov1:020F15E8 ds tajVoice */
void tajVoice(void)
{
    soundPlaySimple(tajPickVoice(), 0x1000, 3, 0);
}

/* @implements ov1:020F1644 ds tajDestroy */
Taj *tajDestroy(Taj *self)
{
    *(void **) self = vtTaj;
    self->vtDrawn = vtTajPart;
    colliderListTake(gColliders, &self->body);
    padRemoveUser(gPad, &self->keys);
    objectListEmpty(&self->things);
    modelDestroy(&self->model);
    splineDestroy(&self->path);
    objectListDestroy(&self->things);
    touchModelDestroy2(self);
    return self;
}

/* @implements ov1:020F16AC ds tajDelete */
Taj *tajDelete(Taj *self)
{
    *(void **) self = vtTaj;
    self->vtDrawn = vtTajPart;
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

void tajInitPath(Taj *self);

/* @implements ov1:020F1718 ds tajStart
   in a new game he speaks to the player at once */
void tajStart(Taj *self)
{
    touchModelStart(self);
    self->iconHeight = 0x3000;
    modelLoad(&self->model, 0x32A);
    animPlayerInit(&self->animator);
    tajAnimate(self, 0x4BD, 3, 0x500);
    placedSetScale(self, self->record->own.sized.scale, self->record->own.sized.scale, self->record->own.sized.scale);
    self->newsTold = 0;
    if (progressGetWizpigAmulet(gameProgress) < 4) {
        gScene[LEVEL_TALKING] = 1;
        pauseSetEnabled(FALSE);
        objectSetState(self, (ThingState) tajStartGreet);
        self->newsTold = 1;
    } else {
        objectSetState(self, (ThingState) tajStartWander);
    }
    tajInitPath(self);
    self->player = gRacers;
    padAddUser(gPad, &self->keys, 0xB);
    self->keys.mask = PAD_BUTTON_L;
    self->tapRange = 0x64000;
    mapAdd(self, 0x957, 0x956, 2, 2);
    touchObjectMakeMarker(self);
    objectSetBody(self, &self->body, 0xB, 0xB33);
    colliderSetKind(&self->body, 7);
    self->body.flags &= ~2;
    Vec at;
    at.x = self->pos.x;
    at.y = self->pos.y;
    at.z = self->pos.z;
    at.y += 0xB33;
    colliderPlace(&self->body, &at);
    colliderListAdd(gColliders, &self->body);
    for (s32 i = 0; i < TAJ_CHOICES; i++) {
        self->choices[i] = NULL;
        self->frame = NULL;
        if (i < TAJ_MENU_ENTRIES)
            self->entries[i] = NULL;
    }
    self->wait = 0;
    self->reach = 0;
    self->returning = 0;
    self->challenge = CHALLENGE_NONE;
    self->inChallenge = 0;
    self->metInChallenge = 0;
    self->visible = 1;
    self->picture = NULL;
    self->cancelled = 0;
    self->leftArrow = NULL;
    self->rightArrow = NULL;
    self->box = NULL;
    self->shadow = textureUse(0x3DF99785, 0);
    surfaceHitsInit(&self->hits, 1, surfaceForBeast);
}

BOOL tajBeginTalk(Taj *self, BOOL farAway);

/* @implements ov1:020F18F8 ds tajTapped */
void tajTapped(Taj *self)
{
    if (!freezeIsOn() && self->wait == 0 && touchIsPressed() && gRacers != NULL && gRacers->onGround)
        tajBeginTalk(self, FALSE);
}

/* @implements ov1:020F1938 ds tajUpdate
   while he talks the player's racer is held still, or falls, and nothing runs into him */
void tajUpdate(Taj *self)
{
    self->body.from.x = self->pos.x;
    self->body.from.y = self->pos.y;
    self->body.from.z = self->pos.z;
    if (tajState(self) != tajIsAwayFirst)
        padReadUser(gPad, &self->keys);
    touchModelUpdate(self);
    animPlayerUpdateSame(&self->animator);
    objectListUpdate(&self->things, 0);
    self->body.to.x = self->pos.x;
    self->body.to.y = self->pos.y;
    self->body.to.z = self->pos.z;
    if (tajState(self) == tajIsTalking || tajState(self) == tajIsInMenu || tajState(self) == tajIsGreeting
        || tajState(self) == tajIsLooking || tajState(self) == tajIsChanging || tajState(self) == tajIsConjuring
        || tajState(self) == tajIsWarping) {
        HubPlayer *player = gRacers;
        if (player != NULL) {
            if (player->onGround)
                vecZero(&player->motion.push);
            else
                player->motion.push.y -= 0x29;
        }
        if (!(self->body.flags & 1))
            self->body.flags |= 1;
    } else if (tajState(self) != tajIsAway) {
        if (self->body.flags & 1)
            self->body.flags &= ~1;
    }
}

/* @implements ov1:020F1C4C ds tajTouch */
void tajTouch(Taj *self)
{
    if (tajIsWandering == tajState(self) && self->wait == 0 && gRacers != NULL && gRacers->onGround)
        tajBeginTalk(self, FALSE);
}

/* @implements ov1:020F1CCC ds tajDraw
   his shadow on the ground, then himself */
void tajDraw(Taj *self, u8 *view, ThingModel *model, ThingAnimator *animator, Mtx43 *matrix, s16 *list)
{
    ThingShadow shadow;
    GXDLInfo info;
    TextureInfo texture;
    drawListBegin(&info);
    shadowListSize(8);
    textureGetState(self->shadow, &texture);
    shadow.max = 8;
    shadowDraw(gGround->ground, &shadow, 0, &self->pos, 0x14CD, &texture, &info, 0, 0);
    if (modelHasJoints(model))
        modelPose(model, animator, view + 0xC, matrix, &info, 0);
    else
        modelBegin(model, view + 0xC, matrix, &info);
    drawListEnd(&info);
    if (*list == -1) {
        keptListBegin(model->listSize, list, &info);
        modelFinish(model, &info);
        keptListEnd(*list, &info);
    }
    keptListDraw(*list);
}

/* @implements ov1:020F1D90 ds tajDrawIfVisible */
void tajDrawIfVisible(Taj *self, void *view)
{
    if (self->visible)
        modelObjectDraw(self, view);
}

/* @implements ov1:020F1DA4 ds tajInitPath */
void tajInitPath(Taj *self)
{
    splineStartAtId(&self->path, 0xA, gSetups, 0xA);
}

/* @implements ov1:020F1DC0 ds tajFollowPath */
void tajFollowPath(Taj *self)
{
    splineGetMatrix(&self->path, &self->pathPos, &self->pos, &self->scale, &self->matrix);
    self->rot.y = FX_Atan2Idx(self->matrix.m[2][0], self->matrix.m[2][2]) << 4;
    self->pathPos += 0x80;
}

/* @implements ov1:020F1E04 ds tajTurn
   a step towards the wanted way; TRUE when he looks there */
BOOL tajTurn(Taj *self)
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

/* @implements ov1:020F1E78 ds tajBeginTalk
   stops the player and comes over, or appears beside him from far away; FALSE when somebody else is talking.
   The way he stood is taken from the scale: the game's mistake */
BOOL tajBeginTalk(Taj *self, BOOL farAway)
{
    Vec *at = &self->player->pos;
    if (gScene[LEVEL_TALKING])
        return FALSE;
    gScene[LEVEL_TALKING] = 1;
    self->newsTold = 1;
    pauseSetEnabled(FALSE);
    padSetUserOrder(gPad, &self->keys, 0xA);
    self->keys.mask = 0x2FFF;
    self->player->halt();
    gRacers->busy = 1;
    self->allowTap(FALSE);
    vecSet(&self->home, self->pos.x, self->pos.y, self->pos.z);
    self->homeYaw = self->scale.y;
    self->returning = 0;
    vecSet(&self->goal, at->x, at->y, at->z);
    self->reach = 0x2400;
    if (!farAway)
        objectSetState(self, (ThingState) tajCalledWalk);
    else
        objectSetState(self, (ThingState) tajCalledWarp);
    return TRUE;
}

/* @implements ov1:020F1F5C ds tajHasNews
   TRUE when the player has not raced him yet or has the balloons for a challenge he has not won */
BOOL tajHasNews(Taj *self)
{
    if (progressGetWizpigAmulet(gameProgress) < 2
        || !progressHas(gameProgress, WON_CAR)
        || (!progressHas(gameProgress, WON_HOVER) && progressGetBalloons(gameProgress) >= 6)
        || (!progressHas(gameProgress, WON_PLANE) && progressGetBalloons(gameProgress) >= 4)
        || (!progressHas(gameProgress, WON_TORCHES) && progressGetBalloons(gameProgress) >= 24)
        || (!progressHas(gameProgress, WON_TOKENS) && progressGetBalloons(gameProgress) >= 28))
        return TRUE;
    return FALSE;
}

/* @implements ov1:020F1FD8 ds tajDrawMenuBars */
void tajDrawMenuBars(Taj *self)
{
    HubSprite *bar = self->frame;
    spriteDrawAt(bar, bar->x >> 12, 0x4E, 0);
    spriteDrawAt(bar, bar->x >> 12, 0x76, 0);
    spriteDrawAt(bar, bar->x >> 12, 0x9E, 0);
}

/* @implements ov1:020F200C ds tajSlideChoices
   TRUE when the first has come to x */
BOOL tajSlideChoices(Taj *self, s32 step, s32 x)
{
    for (s32 i = 0; i < self->choiceCount; i++) {
        HubSprite *choice = self->choices[i];
        spriteTo(choice, step + (choice->x >> 12), choice->y >> 12);
    }
    spriteTo(self->frame, self->choices[0]->x >> 12, self->choices[0]->y >> 12);
    s32 rest = x - (self->choices[0]->x >> 12);
    s32 stepSign = step >> 31;
    s32 restSign = rest >> 31;
    if ((rest ^ restSign) - restSign < (step ^ stepSign) - stepSign)
        return TRUE;
    return FALSE;
}

/* @implements ov1:020F2090 ds tajDrawChoiceFrames */
void tajDrawChoiceFrames(Taj *self)
{
    for (s32 i = 1; i < self->choiceCount; i++) {
        HubSprite *choice = self->choices[i];
        spriteDrawAt(self->frame, choice->x >> 12, choice->y >> 12, (i & 1) ? 1 : 2);
    }
}

/* @implements ov1:020F20D8 ds tajChallengeBegun
   at the torches he stands beside the first of them, in the others he is not on the island */
void tajChallengeBegun(Taj *self)
{
    if (self->challenge != CHALLENGE_TORCHES) {
        self->visible = 0;
        mapRemove(self);
        self->body.flags |= 1;
        objectSetState(self, (ThingState) tajBegunAway);
    } else {
        HubThing *torch = (HubThing *) objectListFindKind(gObjects, 0x5D);
        placedSetPos(self, torch->pos.x - 0x2000, torch->pos.y, torch->pos.z);
        self->rot.y = 0x86EEF;
        tajPuff(self);
        objectSetState(self, (ThingState) tajBegunStand);
    }
    self->keys.mask = 0;
    self->inChallenge = 1;
    pauseSetEnabled(TRUE);
}

/* @implements ov1:020F2178 ds tajEndChallenge */
void tajEndChallenge(Taj *self, BOOL won)
{
    if (self->challenge != CHALLENGE_TORCHES) {
        self->visible = 1;
        mapAdd(self, 0x957, 0x956, 2, 2);
        self->body.flags &= ~1;
        placedGetMtx(self, &self->matrix);
    }
    padSetUserOrder(gPad, &self->keys, 0xB);
    self->keys.mask = PAD_BUTTON_L;
    self->inChallenge = 0;
    if (!won) {
        self->challenge = CHALLENGE_NONE;
        objectSetState(self, (ThingState) tajLostWarp);
        return;
    }
    self->justWon = 1;
    self->rot.y = 0xB8000;
    tajPuff(self);
    gScene[LEVEL_TALKING] = 0;
    tajBeginTalk(self, FALSE);
}

/* @implements ov1:020F223C ds tajBodyToPlace */
void tajBodyToPlace(Taj *self)
{
    colliderPlace(&self->body, &self->pos);
}

/* @implements ov1:020F2250 ds tajTellNews
   called when the player comes to the island: with something to tell he appears beside him, once */
void tajTellNews(Taj *self)
{
    if (!self->newsTold && tajHasNews(self) && tajBeginTalk(self, TRUE))
        self->newsTold = 1;
}

/* @implements ov1:020F227C ds tajWander */
void tajWander(Taj *self)
{
    if (gScene[LEVEL_TALKING]) {
        self->allowTap(FALSE);
    } else {
        self->allowTap(TRUE);
        touchObjectCheck(self, 0);
    }
    if (objectIsNewState(self))
        tajAnimate(self, 0x4BD, 3, 0x500);
    tajFollowPath(self);
    self->pos.y += 0x1000;
    areaTreeFindGround(gGround->ground, &self->pos, &self->pos, 0, 0, &self->hits);
    self->matrix.m[3][1] = self->pos.y;
    if (self->wait == 0) {
        if (self->near && ((self->keys.pressed & PAD_BUTTON_L) || vecDistanceSquared(&self->pos, &self->player->pos) < 0x5100)
            && gRacers != NULL && gRacers->onGround)
            tajBeginTalk(self, FALSE);
    } else {
        self->wait--;
    }
}

/* @implements ov1:020F236C ds tajWalk
   to the goal, over the ground */
void tajWalk(Taj *self)
{
    if (objectIsNewState(self)) {
        if (self->returning)
            tajAnimate(self, 0x4BD, 3, 0x500);
        else
            tajAnimate(self, 0x4BD, 3, 0x700);
    }
    self->wantedYaw = placedGetDistance(self, &self->goal);
    tajTurn(self);
    fx32 speed = self->returning ? 0x80 : 0xA0;
    Vec way;
    Mtx43 turned;
    mtx43FromAngles(&turned, &self->rot, 3);
    mtx43GetRow(&turned, &way, 2);
    vecScale(-speed, &way, &way);
    VEC_Add(&self->pos, &way, &self->pos);
    self->pos.y += 0x1000;
    areaTreeFindGround(gGround->ground, &self->pos, &self->pos, 0, 0, &self->hits);
    if (vecDistanceSquaredFlat(&self->pos, &self->goal) < self->reach) {
        self->reach = 0;
        objectSetState(self, (ThingState) tajWalkedTurn);
    }
    placedGetMtx(self, &self->matrix);
}

/* @implements ov1:020F2474 ds tajTurnThere */
void tajTurnThere(Taj *self)
{
    if (objectIsNewState(self)) {
        tajAnimate(self, 0x4BC, 3, 0x500);
        if (self->returning)
            self->wantedYaw = self->homeYaw;
    }
    if (tajTurn(self)) {
        if (self->returning)
            objectSetState(self, (ThingState) tajTurnedWander);
        else
            objectSetState(self, (ThingState) tajTurnedLook);
    }
    placedGetMtx(self, &self->matrix);
}

/* @implements ov1:020F24F0 ds tajLook
   a camera to the side of the middle between them, high enough over the ground */
void tajLook(Taj *self)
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
    objectSetState(self, (ThingState) tajLookedTalk);
}

/* The choice of what he says is made when the talk begins; which challenge comes with it is kept in self->challenge. */
#define TAJ_OFFER(words, which) \
    self->text = words;         \
    self->challenge = which;    \
    self->firstTime = 1

/* @implements ov1:020F2620 ds tajTalk
   picks his words and shows them; when they have been read, the next words or what they lead to */
void tajTalk(Taj *self)
{
    u16 number[6];
    Vec way;
    BOOL menu = FALSE;
    BOOL hasNumber = FALSE;
    if (objectIsNewState(self)) {
        tajAnimate(self, 0x4BF, 3, 0x500);
        if (self->inChallenge) {
            s32 seconds = 60 - divideS32(self->torches->frames + 29, 30);
            self->text = seconds > 1 ? 0xC26 : 0x14D8;
            textFromNumber(seconds, number);
            hasNumber = TRUE;
        } else {
            switch (progressGetWizpigAmulet(gameProgress)) {
            case 0:
            case 1:
            case 2:
                if (gameKind == 0) {
                    self->text = 0x585;
                } else {
                    progressSetWizpigAmulet(gameProgress, 4);
                    TAJ_OFFER(0x588, CHALLENGE_CAR);
                }
                break;
            case 3:
                self->text = 0x585;
                break;
            case 4:
                if (self->justWon) {
                    if (self->firstTime) {
                        switch (self->challenge) {
                        case CHALLENGE_NONE: break;
                        case CHALLENGE_CAR: self->text = 0x58A; break;
                        case CHALLENGE_HOVER: self->text = 0x590; break;
                        case CHALLENGE_PLANE: self->text = 0x593; break;
                        case CHALLENGE_TORCHES: self->text = 0x58D; break;
                        case CHALLENGE_TOKENS: self->text = 0x596; break;
                        }
                        self->firstTime = 0;
                    } else {
                        switch (self->challenge) {
                        case CHALLENGE_NONE: break;
                        case CHALLENGE_CAR: self->text = 0xBAC; break;
                        case CHALLENGE_HOVER: self->text = 0xBAD; break;
                        case CHALLENGE_PLANE: self->text = 0xBAE; break;
                        case CHALLENGE_TORCHES: self->text = 0xBB0; break;
                        case CHALLENGE_TOKENS: self->text = 0xBB2; break;
                        }
                    }
                } else if (!progressHas(gameProgress, WON_CAR)) {
                    TAJ_OFFER(0x588, CHALLENGE_CAR);
                } else if (!progressHas(gameProgress, WON_PLANE) && progressGetBalloons(gameProgress) >= 4) {
                    TAJ_OFFER(0x592, CHALLENGE_PLANE);
                } else if (!progressHas(gameProgress, WON_HOVER) && progressGetBalloons(gameProgress) >= 6) {
                    TAJ_OFFER(0x58F, CHALLENGE_HOVER);
                } else if (!progressHas(gameProgress, WON_TORCHES) && progressGetBalloons(gameProgress) >= 24) {
                    TAJ_OFFER(0x58C, CHALLENGE_TORCHES);
                } else if (!progressHas(gameProgress, WON_TOKENS) && progressGetBalloons(gameProgress) >= 28) {
                    TAJ_OFFER(0x595, CHALLENGE_TOKENS);
                } else if (self->challenge != CHALLENGE_NONE) {
                    switch (self->challenge) {
                    case CHALLENGE_CAR: self->text = 0x589; break;
                    case CHALLENGE_HOVER: self->text = 0x589; break;
                    case CHALLENGE_PLANE: self->text = 0x589; break;
                    case CHALLENGE_TOKENS: self->text = 0xBB1; break;
                    case CHALLENGE_TORCHES:
                        self->text = 0xBAF;
                        hasNumber = TRUE;
                        textFromNumber(60, number);
                        break;
                    default:
                        self->text = 0x9C5;
                        menu = TRUE;
                        break;
                    }
                } else {
                    soundPlaySimple(randomBelow(2) == 0 ? 0xD3 : 0xDB, 0x1000, 3, 0);
                    self->text = 0x9C5;
                    if (gameChoices.language == 11)
                        self->text = 0x1496;
                    menu = TRUE;
                }
                break;
            }
        }
        self->box = (HubTextBox *) objectListMakeOwn(&self->things, 0xEE, 1, 0, 0, 0);
        self->box->style = 15;
        textBoxSetText(self->box, self->text);
        textBoxUnlockKeys(self->box);
        self->box->toldByTaj = 1;
        if (hasNumber)
            textBoxSetInsert(self->box, number);
        G2_SetBlendAlpha(0, 0xF, 0xB, 5);
        G2S_SetBlendAlpha(1, 0x1E, 0xC, 4);
        if (menu) {
            self->box->quick = 1;
            objectSetState(self, (ThingState) tajTalkMenu);
        }
    }
    self->wantedYaw = placedGetDistance(self, &gRacers->pos);
    tajTurn(self);
    HubTextBox *box = self->box;
    if (box->closed) {
        switch (self->text) {
        case 0x585:
            progressSetWizpigAmulet(gameProgress, 2);
            objectKill(self->box);
            self->box = NULL;
            objectSetState(self, (ThingState) tajTalkToTent);
            break;
        case 0x588:
            self->text = 0x589;
            textBoxOpen(self->box, self->text);
            break;
        case 0x58F:
            self->text = 0x589;
            textBoxOpen(self->box, self->text);
            break;
        case 0x592:
            self->text = 0x589;
            textBoxOpen(self->box, self->text);
            break;
        case 0x58C:
            self->text = 0xBAF;
            textBoxOpen(self->box, self->text);
            textFromNumber(60, number);
            textBoxSetInsert(self->box, number);
            break;
        case 0x595:
            self->text = 0xBB1;
            textBoxOpen(self->box, self->text);
            break;
        case 0x589:
        case 0xBAF:
        case 0xBB1:
            objectKill(box);
            self->box = NULL;
            if ((self->challenge == CHALLENGE_CAR && gVehicle != 0) || (self->challenge == CHALLENGE_HOVER && gVehicle != 1)
                || (self->challenge == CHALLENGE_PLANE && gVehicle != 2) || (self->challenge == CHALLENGE_TOKENS && gVehicle != 2)
                || (self->challenge == CHALLENGE_TORCHES && gVehicle != 1)) {
                switch (self->challenge) {
                case CHALLENGE_CAR:
                    self->vehicle = 0;
                    break;
                case CHALLENGE_HOVER:
                case CHALLENGE_TORCHES:
                    self->vehicle = 1;
                    break;
                case CHALLENGE_PLANE:
                case CHALLENGE_TOKENS:
                    self->vehicle = 2;
                    break;
                }
                objectSetState(self, (ThingState) tajTalkChange);
            } else {
                objectSetState(self, (ThingState) tajTalkConjure);
            }
            break;
        case 0x58A:
        case 0x58D:
        case 0x590:
        case 0x593:
        case 0x596:
            /* won for the first time: the balloon comes out beside the player */
            soundPlaySimple(0x1A, 0x1000, 3, 0);
            VEC_Subtract(&self->pos, &gRacers->pos, &way);
            if (vecLengthSquared(&way) < 0x9000 && !vecIsZero(&way)) {
                VEC_Normalize(&way, &way);
                VEC_MultAdd(0x3000, &way, &gRacers->pos, &way);
            } else {
                way.x = self->pos.x;
                way.y = self->pos.y;
                way.z = self->pos.z;
            }
            objectListMakeOwn(gObjects, 0x60, 4, way.x, way.y + 0x800, way.z);
            progressAddNewBalloon(gameProgress);
            gameSave();
        case 0xBAC:
        case 0xBAD:
        case 0xBAE:
        case 0xBB0:
        case 0xBB2:
            self->justWon = 0;
            self->challenge = CHALLENGE_NONE;
        default:
            objectKill(self->box);
            self->box = NULL;
            objectSetState(self, (ThingState) tajTalkEnd);
            break;
        }
    }
    placedGetMtx(self, &self->matrix);
}

static inline void tajDropSprite(HubSprite **sprite)
{
    if (*sprite != NULL) {
        (*sprite)->remove();
        *sprite = NULL;
    }
}

/* the chosen sprite swells and shrinks */
static inline void tajPulse(Taj *self)
{
    fx32 size = (fxSin(gFrame << 16) >> 3) + FX_ONE;
    spriteSetSize(self->choices[self->cursor], size, size, 0);
}

enum {
    MENU_COMES, MENU_CHOOSE, MENU_GOES,
    VEHICLES_COME, VEHICLES_CHOOSE, VEHICLES_GO,
    CHALLENGES_COME, CHALLENGES_CHOOSE, CHALLENGES_GO,
    MENU_ENDS
};

/* @implements ov1:020F2CF0 ds tajMenu
   the menu on the lower screen, in steps: the four entries slide in, are chosen from and slide out; so do the vehicles
   and the challenges. The fifth picture is not removed: the game's mistake */
void tajMenu(Taj *self)
{
    s32 x, y;
    s32 i;
    if (objectIsNewState(self)) {
        padSetUserOrder(gPad, &self->keys, 3);
        self->keys.mask = 0x2FFF;
        self->step = MENU_COMES;
        self->stepNew = 1;
        self->challenge = CHALLENGE_NONE;
        if (self->box != NULL)
            textBoxLockKeys(self->box);
    }
    u32 stepBefore = self->step;
    self->wantedYaw = placedGetDistance(self, &gRacers->pos);
    tajTurn(self);
    bool ok = false;
    bool back = false;
    if (self->keys.pressed & PAD_BUTTON_A)
        ok = true;
    else if (self->keys.pressed & PAD_BUTTON_B)
        back = true;
    switch (self->step) {
    case MENU_COMES:
        if (self->stepNew) {
            for (i = 0; i < TAJ_MENU_ENTRIES; i++) {
                self->entries[i] = spriteListAddTextAt(gSprites, textGet(tajMenuTexts[i], 0), 2, 0, 0, 0);
                HubSprite *entry = self->entries[i];
                spriteTo(entry, 0x140 - (entry->width >> 1), i * 0x28 + 0x28 - (entry->height >> 1));
                spriteSetPriority(entry, 0);
                entry->show();
            }
            self->frame = spriteListAddAt(gSprites, 0x9CB, 0x9C7, 0x140, 0x26, 0);
            spriteSetFlags(self->frame, 4);
            if (gameChoices.language == 11)
                textBoxOpen(self->box, 0x1496);
            else
                textBoxOpen(self->box, 0x9C5);
        }
        for (i = 0; i < TAJ_MENU_ENTRIES; i++)
            spriteTo(self->entries[i], (self->entries[i]->x >> 12) - 8, self->entries[i]->y >> 12);
        spriteTo(self->frame, (self->frame->x >> 12) - 8, self->frame->y >> 12);
        tajDrawMenuBars(self);
        if (self->frame->x >> 12 <= 0x80) {
            self->step = MENU_CHOOSE;
            self->leftArrow = spriteListAddAt(gSprites, 0xD0C, 0xD0A, 0x30, 0x28, 0);
            spriteSetFlags(self->leftArrow, 1);
            spriteSetPriority(self->leftArrow, 0);
            self->rightArrow = spriteListAddAt(gSprites, 0xD0C, 0xD0A, 0xD0, 0x28, 0);
            spriteSetPriority(self->rightArrow, 0);
            self->cursor = 0;
        }
        break;
    case MENU_CHOOSE: {
        BOOL moved = FALSE;
        if (touchIsPressed()) {
            touchGetPlace(&x, &y);
            s32 entry = -1;
            if (x > 0x3C && x < 0xC8) {
                if (y > 0x1E && y < 0x32)
                    entry = 0;
                else if (y > 0x46 && y < 0x5A)
                    entry = 1;
                else if (y > 0x6E && y < 0x82)
                    entry = 2;
                else if (y > 0x96 && y < 0xAA)
                    entry = 3;
                if (entry == self->cursor) {
                    soundMenuChoose();
                    self->chosen = entry;
                    self->step = MENU_GOES;
                } else if (entry != -1) {
                    self->cursor = entry;
                    moved = TRUE;
                }
            }
        }
        if (ok) {
            soundMenuChoose();
            self->chosen = self->cursor;
            self->step = MENU_GOES;
        }
        if (back) {
            soundMenuBack();
            self->chosen = 3;
            self->step = MENU_GOES;
        }
        if ((self->keys.pressed & PAD_KEY_DOWN) && self->cursor < 3) {
            self->cursor++;
            moved = TRUE;
        }
        if ((self->keys.pressed & PAD_KEY_UP) && self->cursor != 0) {
            self->cursor--;
            moved = TRUE;
        }
        if (moved) {
            soundMenuMove();
            spriteTo(self->leftArrow, 0x30, (self->cursor + 1) * 0x28);
            spriteTo(self->rightArrow, 0xD0, (self->cursor + 1) * 0x28);
        }
        tajDrawMenuBars(self);
        break;
    }
    case MENU_GOES:
        if (self->stepNew) {
            tajDropSprite(&self->leftArrow);
            tajDropSprite(&self->rightArrow);
        }
        for (i = 0; i < TAJ_MENU_ENTRIES; i++)
            spriteTo(self->entries[i], (self->entries[i]->x >> 12) + 8, self->entries[i]->y >> 12);
        spriteTo(self->frame, (self->frame->x >> 12) + 8, self->frame->y >> 12);
        tajDrawMenuBars(self);
        if (self->entries[0]->x >> 12 >= 0x140) {
            for (i = 0; i < TAJ_MENU_ENTRIES; i++)
                tajDropSprite(&self->entries[i]);
            tajDropSprite(&self->frame);
            switch (self->chosen) {
            case 0: self->step = VEHICLES_COME; break;
            case 1: self->step = CHALLENGES_COME; break;
            case 2: self->step = MENU_ENDS; break;
            case 3: self->step = MENU_ENDS; break;
            }
        }
        break;
    case VEHICLES_COME:
        if (self->stepNew) {
            self->picture = (HubPicture *) objectListMakeOwn(&self->things, 0xEF, 1, 0, 0, 0);
            soundPlaySimple(0xD9, 0x1000, 3, 0);
            textBoxOpen(self->box, 0x9C3);
            self->choiceCount = 3;
            for (i = 0; i < self->choiceCount; i++) {
                const ChoicePlace *place = &tajVehiclePlaces[i];
                self->choices[i] = spriteListAddAt(gSprites, place->file, place->colours, place->x - 0x100, place->y, 0);
                spriteSetPriority(self->choices[i], 0);
            }
            self->frame = spriteListAddAt(gSprites, 0x9E9, 0x9C7, self->choices[0]->x >> 12, self->choices[0]->y >> 12, 0);
            spriteSetFlags(self->frame, 4);
        }
        if (tajSlideChoices(self, 8, tajVehiclePlaces[0].x)) {
            self->cursor = 0;
            self->step = VEHICLES_CHOOSE;
        }
        tajDrawChoiceFrames(self);
        break;
    case VEHICLES_CHOOSE: {
        if (self->picture->left || back) {
            soundMenuBack();
            self->cancelled = 1;
            self->step = VEHICLES_GO;
        } else {
            if (touchIsPressed()) {
                s32 touchX, touchY, spriteY, spriteX;
                touchGetPlace(&touchX, &touchY);
                for (i = 0; i < self->choiceCount; i++) {
                    spriteGetPlace(self->choices[i], &spriteX, &spriteY);
                    s32 dx = touchX - spriteX;
                    s32 dy;
                    s32 sign = dx >> 31;
                    if ((dx ^ sign) - sign < 0x10) {
                        dy = touchY - spriteY;
                        sign = dy >> 31;
                        if ((dy ^ sign) - sign < 0x10) {
                            if (self->cursor == i) {
                                soundMenuOpen();
                                self->vehicle = i;
                                self->step = VEHICLES_GO;
                            } else {
                                soundMenuMove();
                                self->cursor = i;
                            }
                        }
                    }
                }
            }
            if (ok) {
                soundMenuOpen();
                self->vehicle = self->cursor;
                self->step = VEHICLES_GO;
            }
        }
        tajPulse(self);
        s32 before = self->cursor;
        if (self->keys.pressed & PAD_KEY_RIGHT) {
            if (self->cursor == 0) {
                soundMenuMove();
                self->cursor = 2;
            } else if (self->cursor == 1) {
                soundMenuMove();
                self->cursor = 0;
            }
        }
        if (self->keys.pressed & PAD_KEY_LEFT) {
            if (self->cursor == 0) {
                soundMenuMove();
                self->cursor = 1;
            } else if (self->cursor == 2) {
                soundMenuMove();
                self->cursor = 0;
            }
        }
        if (before != self->cursor)
            spriteSetSize(self->choices[before], FX_ONE, FX_ONE, 0);
        tajDrawChoiceFrames(self);
        break;
    }
    case VEHICLES_GO:
        if (self->stepNew)
            objectSetState(self->picture, (ThingState) tajPictureLeave);
        if (tajSlideChoices(self, -8, tajVehiclePlaces[0].x - 0x100)) {
            for (i = 0; i < 4; i++)
                tajDropSprite(&self->choices[i]);
            tajDropSprite(&self->frame);
            if (self->cancelled) {
                self->step = MENU_COMES;
                self->cancelled = 0;
            } else {
                self->step = MENU_ENDS;
            }
        } else {
            tajDrawChoiceFrames(self);
        }
        break;
    case CHALLENGES_COME:
        if (self->stepNew) {
            self->picture = (HubPicture *) objectListMakeOwn(&self->things, 0xEF, 1, 0, 0, 0);
            textBoxOpen(self->box, 0x9C4);
            if (progressHas(gameProgress, WON_TOKENS))
                self->choiceCount = 5;
            else if (progressHas(gameProgress, WON_TORCHES))
                self->choiceCount = 4;
            else if (progressHas(gameProgress, WON_HOVER))
                self->choiceCount = 3;
            else if (progressHas(gameProgress, WON_PLANE))
                self->choiceCount = 2;
            else
                self->choiceCount = 1;
            for (i = 0; i < self->choiceCount; i++) {
                const ChoicePlace *place = &tajChallengePlaces[i];
                self->choices[i] = spriteListAddAt(gSprites, place->file, place->colours, place->x - 0x100, place->y, 0);
                spriteSetPriority(self->choices[i], 0);
            }
            self->frame = spriteListAddAt(gSprites, 0x9E9, 0x9C7, self->choices[0]->x >> 12, self->choices[0]->y >> 12, 0);
            spriteSetFlags(self->frame, 4);
        }
        tajDrawChoiceFrames(self);
        if (tajSlideChoices(self, 8, tajChallengePlaces[0].x)) {
            self->cursor = 0;
            self->step = CHALLENGES_CHOOSE;
        }
        break;
    case CHALLENGES_CHOOSE: {
        if (self->picture->left || back) {
            soundMenuBack();
            self->cancelled = 1;
            self->step = CHALLENGES_GO;
        } else {
            if (touchIsPressed()) {
                s32 touchX, touchY, spriteY, spriteX;
                touchGetPlace(&touchX, &touchY);
                for (i = 0; i < self->choiceCount; i++) {
                    spriteGetPlace(self->choices[i], &spriteX, &spriteY);
                    s32 dx = touchX - spriteX;
                    s32 dy;
                    s32 sign = dx >> 31;
                    if ((dx ^ sign) - sign < 0x10) {
                        dy = touchY - spriteY;
                        sign = dy >> 31;
                        if ((dy ^ sign) - sign < 0x10) {
                            if (self->cursor == i) {
                                soundMenuOpen();
                                self->challenge = i;
                                self->step = CHALLENGES_GO;
                            } else {
                                soundMenuMove();
                                self->cursor = i;
                            }
                        }
                    }
                }
            }
            if (ok) {
                soundMenuOpen();
                self->challenge = self->cursor;
                self->step = CHALLENGES_GO;
            }
            /* the second picture is the plane, the third the hovercraft */
            if (self->challenge == CHALLENGE_HOVER)
                self->challenge = CHALLENGE_PLANE;
            else if (self->challenge == CHALLENGE_PLANE)
                self->challenge = CHALLENGE_HOVER;
        }
        tajPulse(self);
        s32 before = self->cursor;
        if (self->keys.pressed & PAD_KEY_RIGHT) {
            switch (self->cursor) {
            case 0:
                if (self->choiceCount >= 5)
                    self->cursor = 4;
                break;
            case 1:
                if (self->choiceCount >= 3)
                    self->cursor = 2;
                break;
            case 3:
                self->cursor = 0;
                break;
            }
        }
        if (self->keys.pressed & PAD_KEY_LEFT) {
            switch (self->cursor) {
            case 0:
                if (self->choiceCount >= 4)
                    self->cursor = 3;
                break;
            case 2:
                self->cursor = 1;
                break;
            case 4:
                self->cursor = 0;
                break;
            }
        }
        if (self->keys.pressed & PAD_KEY_UP) {
            switch (self->cursor) {
            case 1:
            case 2:
                self->cursor = 0;
                break;
            }
        }
        if (self->keys.pressed & PAD_KEY_DOWN) {
            switch (self->cursor) {
            case 0:
                if (self->choiceCount >= 2)
                    self->cursor = 1;
                break;
            case 3:
                self->cursor = 1;
                break;
            case 4:
                self->cursor = 2;
                break;
            }
        }
        if (before != self->cursor) {
            soundMenuMove();
            spriteSetSize(self->choices[before], FX_ONE, FX_ONE, 0);
        }
        tajDrawChoiceFrames(self);
        break;
    }
    case CHALLENGES_GO:
        if (self->stepNew)
            objectSetState(self->picture, (ThingState) tajPictureLeave);
        if (self->picture->gone && tajSlideChoices(self, -8, tajChallengePlaces[0].x - 0x100)) {
            for (i = 0; i < 4; i++)
                tajDropSprite(&self->choices[i]);
            if (self->cancelled) {
                self->step = MENU_COMES;
                self->cancelled = 0;
            } else {
                self->step = MENU_ENDS;
            }
            tajDropSprite(&self->frame);
            objectKill(self->picture);
            self->picture = NULL;
        } else {
            tajDrawChoiceFrames(self);
        }
        break;
    case MENU_ENDS:
        if (self->stepNew)
            textBoxClose(self->box);
        if (self->box->closed) {
            objectKill(self->box);
            self->box = NULL;
            padSetUserOrder(gPad, &self->keys, 0xA);
            self->keys.mask = 0x2FFF;
            switch (self->chosen) {
            case 0:
                if (!((gVehicle == 0 && self->vehicle == 0) || (gVehicle == 1 && self->vehicle == 1)
                      || (gVehicle == 2 && self->vehicle == 2)))
                    objectSetState(self, (ThingState) tajMenuChange);
                else
                    objectSetState(self, (ThingState) tajMenuSameVehicle);
                break;
            case 1:
                objectSetState(self, (ThingState) tajMenuTalk);
                break;
            case 2:
                objectSetState(self, (ThingState) tajMenuWishes);
                break;
            case 3:
                objectSetState(self, (ThingState) tajMenuExit);
                break;
            }
        }
        break;
    }
    self->stepNew = stepBefore != self->step ? 1 : 0;
    placedGetMtx(self, &self->matrix);
}

/* @implements ov1:020F39A8 ds tajEndTalk
   waits until the camera is back behind the player */
void tajEndTalk(Taj *self)
{
    if (objectIsNewState(self))
        gRacers->letGo(TRUE);
    if (!cameraMoves(gCameras)) {
        if (!self->inChallenge)
            tajPuff(self);
        objectSetState(self, (ThingState) tajEndTalkOver);
    }
    placedGetMtx(self, &self->matrix);
}

/* @implements ov1:020F3A24 ds tajTalkOver */
void tajTalkOver(Taj *self)
{
    pauseSetEnabled(TRUE);
    padSetUserOrder(gPad, &self->keys, 0xB);
    self->keys.mask = PAD_BUTTON_L;
    gRacers->busy = 0;
    if (!self->inChallenge) {
        self->wait = 100;
        self->returning = 1;
        vecSet(&self->goal, self->home.x, self->home.y, self->home.z);
        self->reach = 0x900;
        gScene[LEVEL_TALKING] = 0;
        objectSetState(self, (ThingState) tajTalkOverWarp);
    } else {
        self->torches->halted = 0;
        objectSetState(self, (ThingState) tajTalkOverStand);
    }
}

/* @implements ov1:020F3AD8 ds tajWarpToPath
   to the far side of his path */
void tajWarpToPath(Taj *self)
{
    tajPuff(self);
    fx32 length = self->path.lengths[self->path.count - 2];
    self->pathPos = fxWrap(self->pathPos + (length >> 1), 0, length - 1);
    tajFollowPath(self);
    tajBodyToPlace(self);
    tajPuff(self);
    objectSetState(self, (ThingState) tajWarpedWander);
}

/* @implements ov1:020F3B54 ds tajWarpNear
   to the place of his that is nearest to the player */
void tajWarpNear(Taj *self)
{
    Vec at;
    fx32 x, y, z;
    tajPuff(self);
    fx32 nearest = 0x7FFFFFFF;
    s32 yaw = 0;
    PlaceRecord *place = spawnerFindFirst(gSetups, 0x73);
    while (place != NULL) {
        vecSet(&at, place->pos.x, place->pos.y, place->pos.z);
        fx32 distance = vecDistanceSquared(&self->player->pos, &at);
        if (distance < nearest) {
            nearest = distance;
            x = at.x;
            yaw = place->own.sized.yaw;
            y = at.y;
            z = at.z;
        }
        place = spawnerFindNext(gSetups);
    }
    self->pos.x = x;
    self->pos.y = y;
    self->pos.z = z;
    self->rot.y = yaw;
    tajBodyToPlace(self);
    tajPuff(self);
    objectSetState(self, (ThingState) tajWarpedWalk);
}

/* both ways to conjure the player away: sparks round him, he vanishes, then Taj himself */
static inline void tajConjureAway(Taj *self)
{
    if (objectIsNewState(self)) {
        tajVoice();
        tajAnimate(self, 0x83A, 2, 0x500);
        self->timer = 0;
    }
    self->timer++;
    if (self->timer > 10 && self->timer < 20) {
        s32 aside = randomBelow(0x4CD);
        s32 ahead = randomBelow(0x4CD);
        HubPlayer *player = self->player;
        objectListMakeOwn(gObjects, 0x119, 4, player->pos.x + aside - 0x266, player->pos.y + 0xCCD,
                      player->pos.z + ahead - 0x266);
    }
    if (self->timer == 20) {
        sceneItemHide(&self->player->vtDrawn, TRUE);
        soundPlaySimple(0xD1, 0x1000, 3, 0);
    }
    if (animPlayerGetLoops(&self->animator) == 1)
        tajAnimate(self, 0x4BC, 3, 0x500);
    if (self->timer > 50) {
        self->visible = 0;
        if (self->timer == 51)
            tajPuff(self);
    }
}

/* @implements ov1:020F3C04 ds tajConjure */
void tajConjure(Taj *self)
{
    tajConjureAway(self);
    if (self->timer > 100)
        objectSetState(self, (ThingState) tajConjuredFade);
}

/* @implements ov1:020F3D74 ds tajFadeToChallenge
   the screens go dark, and the object that runs the challenge is made */
void tajFadeToChallenge(Taj *self)
{
    if (objectIsNewState(self)) {
        self->light = 0;
        G2_SetBlendBrightness(0x1F, self->light);
        G2S_SetBlendBrightness(0x1F, self->light);
    }
    self->light -= 0xB33;
    if (self->light >> 12 < -16) {
        self->light = -0x10000;
        RaceChallenge *race;
        HubPlayer *player = self->player;
        sceneItemHide(&player->vtDrawn, FALSE);
        player->letGo(FALSE);
        self->keys.mask = 0;
        switch (self->challenge) {
        case CHALLENGE_CAR:
        case CHALLENGE_HOVER:
        case CHALLENGE_PLANE:
            race = (RaceChallenge *) objectListMakeOwn(gObjects, 0x10E, 4, 0, 0, 0);
            race->begin(self->challenge);
            break;
        case CHALLENGE_TORCHES:
            self->torches = (TorchChallenge *) objectListMakeOwn(gObjects, 0x10F, 4, 0, 0, 0);
            self->torches->begin();
            break;
        case CHALLENGE_TOKENS:
            ((TorchChallenge *) objectListMakeOwn(gObjects, 0x110, 4, 0, 0, 0))->begin();
            break;
        }
        tajChallengeBegun(self);
    }
    G2_ChangeBlendBrightness(self->light >> 12);
    G2S_ChangeBlendBrightness(self->light >> 12);
}

/* @implements ov1:020F3E94 ds tajGreet
   the first meeting: two seconds, then he speaks */
void tajGreet(Taj *self)
{
    if (objectIsNewState(self)) {
        tajAnimate(self, 0x4BF, 3, 0x500);
        areaTreeFindGround(gTrack, &self->pos, &self->pos, 0, 0, NULL);
        padSetUserOrder(gPad, &self->keys, 0xA);
        self->keys.mask = 0x2FFF;
        self->player->halt();
        self->allowTap(FALSE);
        self->timer = 60;
        placedGetMtx(self, &self->matrix);
    }
    if (self->timer == 0)
        objectSetState(self, (ThingState) tajGreetLook);
    else
        self->timer--;
}

/* @implements ov1:020F3F40 ds tajTakeToTent */
void tajTakeToTent(Taj *self)
{
    tajConjureAway(self);
    if (self->timer == 90)
        hubLeaveTo(gScene, 0x7F, 0);
}

/* @implements ov1:020F40B0 ds tajOpenWishes */
void tajOpenWishes(Taj *self)
{
    if (objectIsNewState(self))
        hubLeaveTo(gScene, 0x11, 0);
}

/* @implements ov1:020F40CC ds tajChangeVehicle
   the player's racer is taken away in sparks and another made at the same place, going the same way */
void tajChangeVehicle(Taj *self)
{
    if (objectIsNewState(self)) {
        tajVoice();
        tajAnimate(self, 0x83A, 2, 0x500);
        self->timer = 0;
    }
    self->timer++;
    if (self->timer > 15 && self->timer < 25) {
        Vec *at = self->player != NULL ? &gRacers->pos : &self->playerPos;
        tajSparkle(at);
    }
    if (self->timer == 20) {
        vecCopy(&self->playerPos, &gRacers->pos);
        vecCopy(&self->playerRot, &gRacers->rot);
        self->playerMotion = gRacers->motion;
        vecZero(&self->playerMotion.push);
        hubRemovePlayer(gScene);
        soundPlaySimple(0xD1, 0x1000, 3, 0);
        self->player = NULL;
    }
    if (self->timer == 23) {
        gCameras->locked = 1;
        s32 vehicle = 0;
        if (self->vehicle == 1)
            vehicle = 1;
        else if (self->vehicle == 2)
            vehicle = 2;
        gVehicle = vehicle;
        hubPlacePlayer(gScene, vehicle);
        gCameras->locked = 0;
        placedSetPos(gRacers, self->playerPos.x, self->playerPos.y, self->playerPos.z);
        placedSetRot(gRacers, self->playerRot.x, self->playerRot.y, self->playerRot.z);
        gRacers->motion = self->playerMotion;
        racerPlaceSpheres(gRacers);
        gRacers->busy = 1;
        mapCentre(mapGet(), 0, &self->playerPos);
        self->player = gRacers;
        progressSetLastVehicle(gameProgress, gameKind, gVehicle);
        gameSave();
    }
    if (self->timer == 60) {
        if (self->challenge != CHALLENGE_NONE) {
            objectSetState(self, (ThingState) tajChangedConjure);
            return;
        }
        objectSetState(self, (ThingState) tajChangedEndTalk);
    }
}

/* @implements ov1:020F4390 ds tajAway */
void tajAway(Taj *self)
{
}

/* @implements ov1:020F4394 ds tajStandBeside
   during the torches: whoever drives up to him is spoken to, once until he has left again */
void tajStandBeside(Taj *self)
{
    if (objectIsNewState(self)) {
        tajAnimate(self, 0x4BC, 3, 0x500);
        self->reach = 0x4840;
        self->farAway = 0x4800;
        padSetUserOrder(gPad, &self->keys, 0xB);
        self->keys.mask = PAD_BUTTON_L;
    } else {
        self->visible = 1;
    }
    vecCopy(&self->goal, &self->player->pos);
    self->wantedYaw = placedGetDistance(self, &self->goal);
    tajTurn(self);
    if (!self->metInChallenge) {
        if (vecDistanceSquared(&self->pos, &self->goal) < self->reach) {
            TorchChallenge *torches = self->torches;
            if (torchState(torches) == tajTorchesRunning) {
                self->player->halt();
                self->metInChallenge = 1;
                self->torches->halted = 1;
                pauseSetEnabled(FALSE);
                objectSetState(self, (ThingState) tajStandLook);
            }
        }
    } else if (vecDistanceSquared(&self->pos, &self->goal) > self->farAway) {
        self->metInChallenge = 0;
    }
    placedGetMtx(self, &self->matrix);
}

/* @implements ov1:020F44EC ds tajDrawFromDrawn
   called through the second table: self comes in as &self->vtDrawn */
asm void tajDrawFromDrawn(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =tajDrawIfVisible
    push {r2}
    mov r2, r12
    pop {pc}
}
}
