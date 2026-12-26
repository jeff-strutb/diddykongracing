/* racer.cpp: what car, hovercraft and plane share from the start of a race to its end: a racer's objects and models, the
   tables his driver has, the buttons he uses, his path, and the spheres he is hit by. */
#include "ds.h"
#include "racercore.h"

typedef struct { const RacerStats *stats; s32 number; } DriverStats;
typedef struct { const RacerUpgrade *steps; s32 number; } DriverUpgrades;
typedef struct { const s16 *masks; s32 number; } ButtonSetting;
typedef struct { s16 anim, texture; } DriverAnim;

/* the third object of a map: it draws the dots */
typedef struct MapDots MapDots;
struct MapDots {
    virtual void v00(); virtual void v04(); virtual void v08();
    virtual s32 addRacer(s32 x, s32 model, s32 texture);        /* +0C */
};

typedef struct { u8 pad00[0xD4]; Vec *lean; } WindLines;
typedef struct { u8 pad00[0x38]; u8 pulses; } HeadMarker;

extern "C" {

extern const void *const vtRacer[];
extern const void *const vtRacerPart[];
extern const void *const vtShot[];
extern const void *const vtCannonball[];
extern const void *const vtShotPart[];
extern const DriverStats gDriverStats[];
extern const DriverStats gDriverStatsFrom2[];          /* the same table from its third row */
extern const RacerStats gBossRaceStats;
extern const DriverUpgrades gDriverUpgrades[];
extern const RacerBoost gBoostKinds[];
extern const ButtonSetting gButtonSettings[];
extern const DriverAnim characterFaces[];
extern const s32 gRacerEndMeets[4];                 /* what the front and the back of a racer react to */
extern const s32 gRacerBodyMeets[4];                 /* and his body */
extern u8 gPad[];                         /* the list of pads */
extern MapDots *gCourseBar;
extern void *gCoursePath;                        /* the path of the course */
extern u32 gNetRacerCount;                          /* the racers so far */
extern s32 gNetPlaces[8];                       /* their numbers */
extern Vec gWindLean;                           /* what the lines of wind take off their tips */
extern Vec racerBodyPlace[3];                       /* where the spheres stand on a racer: body, back, front */

void *solidObjectInit(void *self);
void *colliderInit(Collider *c);
void keptListForget(s32 list);
BOOL sceneIsTajRace(s32 track);
BOOL surfaceTestShadow(void *hit);
s32 netSessionGetFirst(void);
void padAddUser(void *pads, void *pad, s32 x);
void padRemoveUser(void *pads, void *pad);
BOOL padHasUser(void *pads, void *pad);
void *objectNew(u32 size);
void racerGlowSetMax(CourseObject *exhaust, s32 x);
void *racerPickWay(RacerCore *self, void *place, s32 first, s32 last, BOOL any);
void racerPlaceOnGround(RacerCore *self, fx32 x, fx32 y, fx32 z, fx32 heading, s32 a);
void racerHide(RacerCore *self);
void *padInit(void *pad);
void padDestroy(void *pad);
void padRunTape(void *pad);
void racerSetUpDriver(RacerCore *self);
BOOL sceneIsLateBoss(s32 track);
BOOL sceneIsStory(s32 track);
s32 progressGetBalloons(void *done);
s32 progressGetCoins(void *done);
s32 coursePathGetCount(void *path);
void *coursePathNext(void *path, s32 place);
RacerPathNode *coursePathFindItem(void *path, s32 place, s32 way);
HeadMarker *mapFindMarker(void *anims, void *owner, s32 a, s32 b);
void mapAddFixed(void *self, s32 anim, s32 texture, s32 a, s32 b);
void mapRemoveFixed(void *self);
void *mapGet(void);
void *followerTrailInit(void *list);
void followerTrailSetSpacing(void *list, fx32 a, s32 b, fx32 c);
void followerTrailSetOwner(void *list, RacerCore *racer);

void racerStartBoost(RacerCore *self, s32 boost);
void racerStartGhostBoost(RacerCore *self, fx32 share);
void racerSetButtons(RacerCore *self, s32 setting);

/* it hits, and is an object that moves */
static inline void racerColliderInit(Collider *c) {
    colliderInit(c);
    *(const void *const **) c = vtShot;
    c->one = 1;
    *(const void *const **) c = vtCannonball;
    *(const void *const **) c = vtShotPart;
}

/* @implements main:0203401C ds racerGetUpgrade
   the values a driver has more at one of the fourteen steps; anything above is taken as it is */
const RacerUpgrade *racerGetUpgrade(RacerCore *self, s32 upgrade) {
    const RacerUpgrade *steps = gDriverUpgrades[self->setup->driver].steps;
    const RacerUpgrade *step = (const RacerUpgrade *) upgrade;
    switch (upgrade) {
    case 0:
        step = &steps[0];
        break;
    case 1:
        step = &steps[1];
        break;
    case 2:
        step = &steps[2];
        break;
    case 3:
        step = &steps[3];
        break;
    case 4:
        step = &steps[4];
        break;
    case 5:
        step = &steps[8];
        break;
    case 6:
        step = &steps[9];
        break;
    case 7:
        step = &steps[10];
        break;
    case 8:
        step = &steps[5];
        break;
    case 9:
        step = &steps[6];
        break;
    case 10:
        step = &steps[7];
        break;
    case 11:
        step = &steps[11];
        break;
    case 12:
        step = &steps[12];
        break;
    case 13:
        step = &steps[13];
        break;
    }
    return step;
}

/* @implements main:020340B4 ds racerStartBoost
   the first two kinds keep the direction he was given before */
void racerStartBoost(RacerCore *self, s32 boost) {
    BOOL hadBoost = self->boost ? TRUE : FALSE;
    const RacerBoost *kind = &gBoostKinds[boost];
    self->boostKind = kind;
    self->boost = kind->time;
    self->boostTold = boost;
    if (!hadBoost)
        self->boostSpeed = 0;
    if (boost != 1 && boost != 2) {
        vecZero(&self->boostWay);
        self->boostAside = FALSE;
    }
    self->setState(1);
}

/* @implements main:0203411C ds racerStartGhostBoost
   the boost of a good start, which a recorded race keeps */
void racerStartGhostBoost(RacerCore *self, fx32 share) {
    if (self->ghost != NULL) {
        if (!self->isGhost && self->ghost != NULL)
            self->ghost->boost = share;
        else
            share = self->ghost->boost;
    }
    if (share) {
        racerStartBoost(self, 10);
        self->boost = FX_MulFunc(self->boost, share);
    }
}

/* @implements main:02034164 ds racerSetButtons */
void racerSetButtons(RacerCore *self, s32 setting) {
    if (setting == 0)
        setting = 2;
    self->buttons = gButtonSettings[setting].masks;
}

/* @implements main:0203417C ds racerReadButtons */
void racerReadButtons(RacerCore *self, u32 pressed, u32 held) {
    const s16 *mask = self->buttons;
    self->accel = (mask[0] & held) == mask[0];
    self->brake = (mask[1] & held) == mask[1];
    self->drift = (mask[2] & held) == mask[2];
    self->hop = (mask[2] & pressed) == mask[2];
    self->useItem = (mask[3] & pressed) == mask[3];
    self->upgradeItem = (mask[7] & pressed) == mask[7];
    self->dropItem = (mask[8] & pressed) == mask[8];
    self->left = (held & 0x20) == 0x20;
    self->right = (held & 0x10) == 0x10;
    self->noseDown = (held & 0x40) == 0x40;
    self->noseUp = (held & 0x80) == 0x80;
    self->brakePressed = (mask[1] & pressed) == mask[1];
}

/* @implements main:020342A4 ds racerVecToFine */
void racerVecToFine(const Vec *v, Vec *out) {
    out->x = v->x << 4;
    out->y = v->y << 4;
    out->z = v->z << 4;
}

/* @implements main:020342B8 ds racerVecFromFine
   -1 and -2 become 0, so that a small speed can end */
void racerVecFromFine(const Vec *v, Vec *out) {
    out->x = v->x >> 4;
    out->y = v->y >> 4;
    out->z = v->z >> 4;
    if (v->x < 0 && v->x > -3)
        out->x = 0;
    if (v->y < 0 && v->y > -3)
        out->y = 0;
    if (v->z < 0 && v->z > -3)
        out->z = 0;
}

/* @implements main:02034304 ds racerDestroy */
void *racerDestroy(RacerCore *self) {
    *(const void **) self = vtRacer;
    self->vtDrawable = vtRacerPart;
    racerHide(self);
    if (self->driverList != -1) {
        keptListForget(self->driverList);
        self->driverList = -1;
    }
    modelDestroy(&self->bodyModel);
    modelDestroy(&self->driverModel);
    if (padHasUser(gPad, self->pad))
        padRemoveUser(gPad, self->pad);
    colliderListTake(gColliders, &self->body);
    colliderListTake(gColliders, &self->front);
    colliderListTake(gColliders, &self->back);
    mapRemove(self);
    mapRemoveFixed(self);
    if (self->scrapeSound) {
        soundStop(self->scrapeSound);
        self->scrapeSound = 0;
    }
    if (self->cargoList != NULL) {
        objectFree(self->cargoList);
        self->cargoList = NULL;
    }
    if (self->trail != NULL) {
        objectKill(self->trail);
        self->trail = NULL;
    }
    if (self->exhaust != NULL) {
        objectKill(self->exhaust);
        self->exhaust = NULL;
    }
    if (self->face != NULL) {
        objectKill(self->face);
        self->face = NULL;
    }
    if (self->wind != NULL) {
        objectKill(self->wind);
        self->wind = NULL;
    }
    if (self->skid != NULL) {
        objectKill(self->skid);
        self->skid = NULL;
    }
    if (self->dust[0] != NULL) {
        objectKill(self->dust[0]);
        self->dust[0] = NULL;
    }
    if (self->dust[1] != NULL) {
        objectKill(self->dust[1]);
        self->dust[1] = NULL;
    }
    if (self->dust[2] != NULL) {
        objectKill(self->dust[2]);
        self->dust[2] = NULL;
    }
    padDestroy(self->pad);
    solidObjectDestroy2(self);
    return self;
}

/* @implements main:0203449C ds racerDelete */
void *racerDelete(RacerCore *self) {
    *(const void **) self = vtRacer;
    self->vtDrawable = vtRacerPart;
    racerHide(self);
    if (self->driverList != -1) {
        keptListForget(self->driverList);
        self->driverList = -1;
    }
    modelDestroy(&self->bodyModel);
    modelDestroy(&self->driverModel);
    if (padHasUser(gPad, self->pad))
        padRemoveUser(gPad, self->pad);
    colliderListTake(gColliders, &self->body);
    colliderListTake(gColliders, &self->front);
    colliderListTake(gColliders, &self->back);
    mapRemove(self);
    mapRemoveFixed(self);
    if (self->scrapeSound) {
        soundStop(self->scrapeSound);
        self->scrapeSound = 0;
    }
    if (self->cargoList != NULL) {
        objectFree(self->cargoList);
        self->cargoList = NULL;
    }
    if (self->trail != NULL) {
        objectKill(self->trail);
        self->trail = NULL;
    }
    if (self->exhaust != NULL) {
        objectKill(self->exhaust);
        self->exhaust = NULL;
    }
    if (self->face != NULL) {
        objectKill(self->face);
        self->face = NULL;
    }
    if (self->wind != NULL) {
        objectKill(self->wind);
        self->wind = NULL;
    }
    if (self->skid != NULL) {
        objectKill(self->skid);
        self->skid = NULL;
    }
    if (self->dust[0] != NULL) {
        objectKill(self->dust[0]);
        self->dust[0] = NULL;
    }
    if (self->dust[1] != NULL) {
        objectKill(self->dust[1]);
        self->dust[1] = NULL;
    }
    if (self->dust[2] != NULL) {
        objectKill(self->dust[2]);
        self->dust[2] = NULL;
    }
    padDestroy(self->pad);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:0203463C ds racerDestroy2 */
void *racerDestroy2(RacerCore *self) {
    *(const void **) self = vtRacer;
    self->vtDrawable = vtRacerPart;
    racerHide(self);
    if (self->driverList != -1) {
        keptListForget(self->driverList);
        self->driverList = -1;
    }
    modelDestroy(&self->bodyModel);
    modelDestroy(&self->driverModel);
    if (padHasUser(gPad, self->pad))
        padRemoveUser(gPad, self->pad);
    colliderListTake(gColliders, &self->body);
    colliderListTake(gColliders, &self->front);
    colliderListTake(gColliders, &self->back);
    mapRemove(self);
    mapRemoveFixed(self);
    if (self->scrapeSound) {
        soundStop(self->scrapeSound);
        self->scrapeSound = 0;
    }
    if (self->cargoList != NULL) {
        objectFree(self->cargoList);
        self->cargoList = NULL;
    }
    if (self->trail != NULL) {
        objectKill(self->trail);
        self->trail = NULL;
    }
    if (self->exhaust != NULL) {
        objectKill(self->exhaust);
        self->exhaust = NULL;
    }
    if (self->face != NULL) {
        objectKill(self->face);
        self->face = NULL;
    }
    if (self->wind != NULL) {
        objectKill(self->wind);
        self->wind = NULL;
    }
    if (self->skid != NULL) {
        objectKill(self->skid);
        self->skid = NULL;
    }
    if (self->dust[0] != NULL) {
        objectKill(self->dust[0]);
        self->dust[0] = NULL;
    }
    if (self->dust[1] != NULL) {
        objectKill(self->dust[1]);
        self->dust[1] = NULL;
    }
    if (self->dust[2] != NULL) {
        objectKill(self->dust[2]);
        self->dust[2] = NULL;
    }
    padDestroy(self->pad);
    solidObjectDestroy2(self);
    return self;
}

/* @implements main:020347D4 ds racerInit */
void *racerInit(RacerCore *self) {
    solidObjectInit(self);
    *(const void *const **) self = vtRacer;
    self->vtDrawable = vtRacerPart;
    padInit(self->pad);
    racerColliderInit(&self->body);
    racerColliderInit(&self->front);
    racerColliderInit(&self->back);
    self->item = 0;
    self->itemLevel = 0;
    self->itemShots = 0;
    self->seesNear = FALSE;
    self->scrapeSound = 0;
    self->notDrifting = TRUE;
    self->pathHeight = 0;
    self->bubbleLifts = FALSE;
    self->exhaustBone = -1;
    self->spinTime = 0;
    self->scrapeTime = 0;
    self->lostTime = 0;
    self->spinning = 0;
    self->spin = 0;
    self->soundOn = FALSE;
    self->hopping = 0;
    self->unread638 = 0xC80;
    self->stuckTime = 0;
    self->wayTime = 0;
    self->nextPlace = 0;
    self->boostSound = 0;
    self->turnLeft = 0;
    self->reverseTime = 0;
    self->pitchLeft = 0;
    self->straight = TRUE;
    self->moved = FALSE;
    self->atChute = FALSE;
    self->sideSpeed = 0;
    self->forwardSpeed = 0;
    self->speed = 0;
    self->shakeHeading = 0;
    self->shakePitch = 0;
    self->shakeRoll = 0;
    vecZero(&self->lastPos2);
    self->height = 0;
    self->hasNoName = FALSE;
    self->groundWheels = 0;
    self->surface = 0;
    self->lastGroundWheels = 0;
    self->material = NULL;
    vecZero(&self->boostWay);
    self->boostAside = FALSE;
    self->driverList = -1;
    self->frames = 0;
    self->magnetTime = 0;
    self->magnetWait = 0;
    self->magnetState = 0;
    self->magnetTarget = -1;
    self->pullSpeed = 0;
    self->pull = 0;
    self->magnetAura = -1;
    self->targetAura = -1;
    self->shieldAura = -1;
    self->shieldTime = 0;
    MI_CpuFill8(self->shields, 0, sizeof(self->shields));
    self->hitTime = 0;
    self->driveKind = 0;
    self->carried = NULL;
    self->egg = NULL;
    self->eggsInNest = 0;
    self->cargoSound = 0;
    self->lives = 0;
    self->gotTime = 0;
    if (sceneIsCoinRace(gLevel))
        self->bankTime = 0;
    else
        self->bankTime = -1;
    self->outTime = -1;
    self->hasBalloon = FALSE;
    self->itemSign = 0;
    self->barIcon = 0;
    self->lapTime = 0;
    self->lap = 0;
    self->pathIndex = 0;
    self->slot = 0;
    self->lapPart = 0;
    self->progress = 0;
    self->lastProgress = 0;
    self->bestProgress = 0;
    self->linesBack = 0;
    self->wrongWay = 0;
    self->pathNode = NULL;
    self->squashTime = -1;
    self->turnedBy = 0;
    self->bubbleTime = 0;
    self->raceTime = -1;
    self->leftBone = -1;
    self->visible = TRUE;
    self->hasVoice = TRUE;
    self->random.x = 0x03F1A78B2F45D307ULL;
    self->random.mul = 0x5D588B656C078965ULL;
    self->random.add = 0x269EC3;
    return self;
}

/* @implements main:02034AD8 ds racerSetControl
   3 begins the race: the recording runs, and a recorded racer gets the boost he had */
void racerSetControl(RacerCore *self, s32 control) {
    self->control = control;
    if (control == 3 && self->ghost != NULL) {
        padRunTape(self->pad);
        if (self->isGhost && self->ghost != NULL)
            racerStartGhostBoost(self, self->ghost->boost);
    }
}

/* @implements main:02034B18 ds racerStart */
void racerStart(RacerCore *self) {
    s32 anim, texture;
    s32 dot, dotTexture;
    self->setup = (RacerSetup *) ((CourseObject *) self)->setup;
    self->stats = gDriverStats[self->setup->driver].stats;
    self->carStats = gDriverStatsFrom2[1].stats;
    if (sceneIsBoss(gLevel) && gRaceKind == 3)
        self->stats = &gBossRaceStats;
    dot = 0xBA1;
    dotTexture = 0x7ED;
    anim = characterFaces[self->setup->driver].anim;
    texture = characterFaces[self->setup->driver].texture;
    if (anim == -1 || texture == -1) {
        anim = 0x7EE;
        texture = 0x7ED;
    }
    if (sceneIsArena(gLevel)) {
        switch (self->setup->team) {
        case 0:
            dot = 0xBA6;
            dotTexture = 0x7FC;
            break;
        case 1:
            dot = 0xBA8;
            dotTexture = 0x7F8;
            break;
        case 2:
            dot = 0xBA1;
            dotTexture = 0x7ED;
            break;
        case 3:
            dot = 0xCCB;
            dotTexture = 0x956;
            break;
        default:
            dot = 0xBA1;
            dotTexture = 0x7ED;
            break;
        }
    } else {
        switch (self->setup->driver) {
        case 7:
            dot = 0xBA2;
            dotTexture = 0x7F6;
            break;
        case 4:
            dot = 0xBA3;
            dotTexture = 0x7F7;
            break;
        case 2:
            dot = 0xBA8;
            dotTexture = 0x7F8;
            break;
        case 8:
            dot = 0xBA4;
            dotTexture = 0x7F9;
            break;
        case 6:
            dot = 0xBA5;
            dotTexture = 0x7FA;
            break;
        case 5:
            dot = 0xBA7;
            dotTexture = 0x7FB;
            break;
        case 1:
            dot = 0xBA6;
            dotTexture = 0x7FC;
            break;
        case 9:
            dot = 0xBAA;
            dotTexture = 0x996;
            break;
        case 10:
            dot = 0xBA9;
            dotTexture = 0x995;
            break;
        case 3:
            dot = 0xBA1;
            dotTexture = 0x7ED;
            break;
        case 11:
            dot = 0xCCB;
            dotTexture = 0x956;
            break;
        case 12:
            dot = 0xF50;
            dotTexture = 0x11BE;
            break;
        }
    }
    if (sceneIsRace(gLevel) || sceneIsBoss(gLevel) || sceneIsTajRace(gLevel))
        self->barIcon = gCourseBar->addRacer(0, dot, dotTexture);
    if (!sceneIsStory(gLevel) && !sceneIsLateBoss(gLevel)) {
        s32 id = self->id;
        s32 last = id == playersGetLocal() ? 4 : 3;
        mapAdd(self, anim, texture, 2, last);
        mapAddFixed(self, dot, dotTexture, 0, 0);
        id = self->id;
        if (id == playersGetLocal())
            mapFindMarker(mapGet(), self, 1, 0)->pulses = TRUE;
    }
    self->linesBack = 1;
    if (sceneIsRace(gLevel) || sceneIsBoss(gLevel) || sceneIsTajRace(gLevel)) {
        self->pathIndex = coursePathGetCount(gCoursePath) - 1;
        self->landPlace = self->pathIndex;
    } else {
        self->pathIndex = 0;
    }
    self->cargoList = NULL;
    if (sceneIsArena(gLevel) || sceneIsCoinRace(gLevel)) {
        void *list = objectNew(0x38);
        if (list != NULL)
            list = followerTrailInit(list);
        self->cargoList = list;
        followerTrailSetOwner(self->cargoList, self);
    }
    if (self->setup->control == 2)
        self->initPath();
    if (playersGetLocal() == objectGetId(self))
        self->coins = progressGetCoins(gameProgress);
    if (!playersAreMany() || objectGetId(self) == playersGetLocal()
        || (self->setup->isComputer && self->setup->control == 2))
        self->machine = playersGetLocal();
    else if (self->setup->isComputer)
        self->machine = netSessionGetFirst();
    else
        self->machine = self->id;
    if (self->setup->control == 1) {
        padAddUser(gPad, self->pad, 11);
        self->padMask = 0x2FFF;
    }
    self->initModels();
    racerSetUpDriver(self);
    placedSetScale(self, 0xD9A, 0xD9A, 0xD9A);
    self->heading = -(self->setup->heading & RACER_ANGLE_MASK);
    self->initStats();
    racerPlaceOnGround(self, self->setup->x, self->setup->y, self->setup->z, self->heading, 0);
    racerSetButtons(self, self->setup->buttons);
    self->up.x = 0;
    self->up.y = FX_ONE;
    self->up.z = 0;
    if (!sceneIsStory(gLevel)) {
        s32 id = self->id;
        if (id == playersGetLocal())
            self->makeCamera(FALSE);
    }
    if (gLevel == 0x81 || gLevel == 0x82)
        followerTrailSetSpacing(self->cargoList, 0x4CD, 0x171, 0x3555);
    self->initTrails();
    self->initWheels();
    if (gNetRacerCount < 8) {
        self->slot = gNetRacerCount;
        gNetPlaces[gNetRacerCount] = self->id;
    } else {
        self->slot = 0;
        gNetPlaces[0] = self->id;
    }
    gNetRacerCount++;
}

/* @implements main:02034FC0 ds racerNothing */
void racerNothing(RacerCore *self) {
}

/* @implements main:02034FC4 ds racerNothing2 */
void racerNothing2(RacerCore *self) {
}

/* @implements main:02034FC8 ds racerRemove */
void racerRemove(RacerCore *self) {
    if (self->egg != NULL) {
        objectKill(self->egg);
        self->egg = NULL;
    }
    objectKill(self);
}

/* @implements main:02034FEC ds racerInitPath
   where the computer begins on the path, and how good it is by what the player has won */
void racerInitPath(RacerCore *self) {
    if (gCoursePath != NULL && coursePathGetCount(gCoursePath)) {
        void *place;
        s32 first;
        self->pathNode = coursePathFindItem(gCoursePath, self->pathIndex, self->getFirstWay());
        place = coursePathNext(gCoursePath, self->pathIndex);
        first = self->getFirstWay();
        self->pathNode = (RacerPathNode *) racerPickWay(self, place, first, self->getLastWay(), TRUE);
        self->lastPlace = self->pathIndex;
        self->pathHeight = self->pathNode != NULL ? self->pathNode->y : 0;
        self->stuckTime = 0;
        self->skill = (fx32) ((s64) progressGetBalloons(gameProgress) * 0x199999 >> 12);
        if (self->skill > FX_ONE)
            self->skill = FX_ONE;
    }
}

/* @implements main:020350B4 ds racerInitTrails
   the objects that follow him: the face over the player, the lines of wind, the exhaust */
void racerInitTrails(RacerCore *self) {
    BOOL isLocal = playersGetLocal() == objectGetId(self) ? TRUE : FALSE;
    if (isLocal)
        self->face = objectListMakeOwn(gObjects, 0x116, 4, self->pos.x, self->pos.y, self->pos.z);
    self->wind = objectListMakeOwn(gObjects, 0x116, 4, self->pos.x, self->pos.y, self->pos.z);
    ((WindLines *) self->wind)->lean = &gWindLean;
    self->exhaust = objectListMakeOwn(gObjects, 0x117, 4, self->pos.x, self->pos.y, self->pos.z);
    racerGlowSetMax(self->exhaust, isLocal ? 8 : 1);
    self->trail = NULL;
    if (self->leftBone > 0 || self->rightBone > 0)
        self->trail = objectListMakeOwn(gObjects, 0x114, 4, self->pos.x, self->pos.y, self->pos.z);
    self->skid = NULL;
}

/* @implements main:02035194 ds racerInitWheels
   the four points he stands on, and his three spheres */
void racerInitWheels(RacerCore *self) {
    s32 kind;
    for (s32 i = 0; i < 4; i++) {
        self->wheelWater[i] = NO_WATER_LEVEL;
        modelGetPoint(&self->bodyModel, self->getWheelBone(i), &self->wheelBone[i]);
        self->wheelBone[i].y -= self->getWheelHeight();
    }
    surfaceHitsInit(self->groundHits, 1, surfaceTestShadow);
    kind = 4;
    if (self->setup->isComputer)
        kind = 6;
    objectSetBody(self, &self->front, kind, self->getFrontRadius());
    objectSetBody(self, &self->back, kind, self->getBackRadius());
    objectSetBody(self, &self->body, 7, self->getBodyRadius());
    for (s32 i = 0; i < 4; i++) {
        colliderSetKind(&self->front, gRacerEndMeets[i]);
        colliderSetKind(&self->back, gRacerEndMeets[i]);
    }
    for (s32 i = 0; i < 4; i++)
        colliderSetKind(&self->body, gRacerBodyMeets[i]);
    self->front.flags |= COLLIDER_ON;
    self->back.flags |= COLLIDER_ON;
    self->body.flags &= ~COLLIDER_ON;
    racerBodyPlace[0].x = 0;
    racerBodyPlace[0].y = 0;
    racerBodyPlace[0].z = -0x1EC;
    racerBodyPlace[2].x = 0;
    racerBodyPlace[2].y = 0x800;
    racerBodyPlace[2].z = -0x1EC;
    racerBodyPlace[1].x = 0;
    racerBodyPlace[1].y = 0;
    racerBodyPlace[1].z = -0x1EC;
    colliderListAdd(gColliders, &self->body);
    colliderListAdd(gColliders, &self->front);
    colliderListAdd(gColliders, &self->back);
    self->lastPos = self->lastPos2 = self->pos;
}

/* @implements main:02035354 ds racerGetBodyRadius */
fx32 racerGetBodyRadius(RacerCore *self) {
    return 0x4CD;
}

/* @implements main:0203535C ds racerGetFrontRadius */
fx32 racerGetFrontRadius(RacerCore *self) {
    return 0x666;
}

/* @implements main:02035364 ds racerGetBackRadius */
fx32 racerGetBackRadius(RacerCore *self) {
    return 0x666;
}

}
