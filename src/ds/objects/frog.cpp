/* frog.cpp: the frogs of the island. They sit and hop; a racer that runs over one squashes it flat; the stylus can pull one
   and flick it through the air. The one that comes down on the right place turns into Drumstick, and running over him frees
   him. The last two functions are the ribbon a flying frog draws behind it. */
#include "ds.h"
#include "nitro.h"

extern "C" {
#include "hubthings.h"

/* Two sides of a ribbon's end. */
typedef struct {
    Vec16 left, right;                          /* 00: in 1/64 */
    u32 stamp;                                  /* 0C: the frame it was made in, times two, and a mark */
    u16 colour;                                 /* 10 */
} TrailEnd;

typedef struct { u16 colour; u8 pad02[0x1C6]; } Ribbon;
struct FrogTrail {
    virtual void newEnd(TrailEnd *end, const Vec *pos, const Vec *along, const Vec *up);   /* +00 */
    Ribbon ribbon;                              /* 04 */
};

/* What the way of a frame ran into. */
typedef struct {
    void *filter;                               /* 00 */
    u16 max, count;
    fx64c part;                                 /* 08: of the way */
    u8 pad10[8];
    Vec16 normal;                               /* 18 */
    u8 pad1E[0x1A];
    fx64c speedPart;                            /* 38 */
    u8 pad40[8];
} WayHits;

struct Frog : TapThing {
    Vec speed;                                  /* 21C */
    u16 timer;                                  /* 228 */
    u8 pad22A[2];
    s32 startX, startY;                         /* 22C: where the stylus came down */
    u8 pad234[8];
    s32 pullX, pullY;                           /* 23C */
    fx32 stretch;                               /* 244 */
    fx32 wantedStretch;                         /* 248 */
    s32 lean;                                   /* 24C */
    WayHits hits;                               /* 250 */
    s32 squash;                                 /* 298: frames since it was run over, -1 none */
    HitBody body;                               /* 29C */
    Vec magicPlace;                             /* 2E0: where Drumstick comes out */
    u8 isDrumstick;                             /* 2EC */
    u8 freed;                                   /* 2ED: the scene of his freeing is to begin */
    u8 pad2EE[2];
    FrogTrail trail;                            /* 2F0 */
    fx32 water;                                 /* 4BC: its height here */
    u8 turn;                                    /* 4C0: which of eight frames looks for the water */
    u8 count;                                   /* 4C1 */

    void frogAppear();
    void frogFling();
    void frogHop();
    void frogPull();
    void frogSit();
};

#define NO_WATER ((fx32) 0x90000000)

extern u8 vtFrogTrail[], vtFrog[], vtFrogPart[];
/* The states a frog is compared with or put into, one constant for each place that names one. */
typedef void (Frog::*FrogState)();
static inline FrogState frogState(Frog *self) { return (FrogState) self->state; }
extern const FrogState frogFlungAppear, frogFlungSit, frogIsFlung, frogIsSitting, frogIsSittingTap,
    frogIsSittingTouch, frogLandedSit, frogPulledFling, frogSatHop, frogStartSit, frogTappedPull, frogTooWeakSit;
const FrogState frogIsSitting = &Frog::frogSit;
const FrogState frogTooWeakSit = &Frog::frogSit;
const FrogState frogIsSittingTouch = &Frog::frogSit;
const FrogState frogIsSittingTap = &Frog::frogSit;
const FrogState frogFlungAppear = &Frog::frogAppear;
const FrogState frogLandedSit = &Frog::frogSit;
const FrogState frogPulledFling = &Frog::frogFling;
const FrogState frogFlungSit = &Frog::frogSit;
const FrogState frogStartSit = &Frog::frogSit;
const FrogState frogSatHop = &Frog::frogHop;
const FrogState frogTappedPull = &Frog::frogPull;
const FrogState frogIsFlung = &Frog::frogFling;
extern const Vec frogTrailUp;
extern const Vec frogHopUp;
extern const Vec frogFlingUp;
extern const fx32 frogFlatten[5];
extern const fx32 frogRiseHeight[10];
extern const fx32 frogRiseWidth[10];
extern u8 drumstickIsOut;

extern void *gAreas;                        /* the racers */
extern s32 gLastLevel;
u32 surfaceForArenaCoin(u32 surface);
fx32 trackDrawGetLowest(void *ground);
fx32 trackPartsGetWater(void *ground, fx32 x, fx32 z, fx32 low, fx32 high);
BOOL areaTreeHitLine(void *ground, const Vec *from, Vec *to, WayHits *hits);
void *objectCameraInit(void *camera, Frog *frog, fx32 x, fx32 y, fx32 z);
void triggerSetRemoveVisitor(void *racers, HubPlayer *player);
s32 soundPlayAt(s16 sound, s32 volume, s32 a, Vec *at, u8 b);
s32 soundPlayAtFull(s16 sound, s32 volume, s32 a, s32 pitch, s32 b, s32 c, Vec *at, s32 d);
s32 soundGetVolumeAt(s32 volume, Vec *pos, Vec *ear, fx32 range, s32 part);
void markTrailSetFade(Ribbon *ribbon, s16 a, s16 b);
void markTrailSetColour(Ribbon *ribbon, u16 colour);
void markTrailCut(Ribbon *ribbon);
void markTrailDraw(Ribbon *ribbon, GXDLInfo *info);
void ribbonInit(FrogTrail *self);
void ribbonAdd(FrogTrail *self, Vec *pos, const Vec *up, s32 a);
void progressUnlock(void *saved, u32 flag);
BOOL progressIsUnlocked(void *saved, u32 flag);
BOOL saveIsBusy(void);
void saveCommon(void);
void touchModelDraw(void *self);
void vecShiftRight(const Vec *from, Vec *to, s32 by);
void vecMultAdd64(fx64c by, const Vec *v, const Vec *add, Vec *out);
s32 remainderS32(s32 a, s32 b);

/* 0x52E: hops */
static inline void frogAnimate(Frog *self, fx32 speed)
{
    animPlayerStartFile(&self->animator, 0x52E, 0, 0, 2, speed);
}

static inline void frogSound(Frog *self, s16 sound)
{
    s32 volume = soundGetVolumeAt(0x800, &self->pos, &gCameras->now->pos, 0x190000, 10);
    if (volume > 0)
        soundPlaySimple(sound, volume, 2, 0);
}

/* @implements ov1:020F4EF8 ds frogDestroy */
Frog *frogDestroy(Frog *self)
{
    *(void **) self = vtFrog;
    self->vtDrawn = vtFrogPart;
    modelDestroy(&self->model);
    colliderListTake(gColliders, &self->body);
    if (self->isDrumstick)
        drumstickIsOut = 0;
    touchModelDestroy2(self);
    return self;
}

/* @implements ov1:020F4F44 ds frogDelete */
Frog *frogDelete(Frog *self)
{
    *(void **) self = vtFrog;
    self->vtDrawn = vtFrogPart;
    modelDestroy(&self->model);
    colliderListTake(gColliders, &self->body);
    if (self->isDrumstick)
        drumstickIsOut = 0;
    touchModelDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020F4F98 ds frogStart */
void frogStart(Frog *self)
{
    touchObjectStart(self);
    self->iconHeight = 0x800;
    touchObjectMakeMarker(self);
    modelLoad(&self->model, 0x33D);
    animPlayerInit(&self->animator);
    frogAnimate(self, 0);
    self->squash = -1;
    self->freed = 0;
    self->isDrumstick = 0;
    placedGetMtx(self, &self->matrix);
    solidObjectSetBox(self, &self->pos, 0x800, 0x800, 0x800);
    surfaceHitsInit((GroundHits *) &self->hits, 1, surfaceForArenaCoin);
    PlaceRecord *place = spawnerFindFirst(gSetups, 0xC);
    while (place != NULL) {
        if (place->own.mark.number == 700)
            break;
        place = spawnerFindNext(gSetups);
    }
    if (place == NULL)
        vecZero(&self->magicPlace);
    else
        vecSet(&self->magicPlace, place->pos.x, place->pos.y, place->pos.z);
    self->water = NO_WATER;
    self->turn = remainderS32(self->id, 8);
    self->count = 0;
    markTrailCut(&self->trail.ribbon);
    objectSetBody(self, &self->body, 0x11, 0x333);
    colliderPlace(&self->body, &self->pos);
    colliderSetKind(&self->body, 4);
    self->body.flags |= 2;
    colliderListAdd(gColliders, &self->body);
    objectSetState(self, (ThingState) frogStartSit);
}

static inline BOOL frogIsFree(Frog *self)
{
    return frogIsSittingTap == frogState(self) && !gScene[LEVEL_TALKING];
}

static inline BOOL frogCanBePulled(Frog *self)
{
    return !freezeIsOn() && touchIsPressed() && frogIsFree(self);
}

/* @implements ov1:020F50F4 ds frogTapped */
void frogTapped(Frog *self)
{
    if (frogCanBePulled(self)) {
        self->allowTap(FALSE);
        objectSetState(self, (ThingState) frogTappedPull);
    }
}

void frogUpdateSquash(Frog *self);

/* @implements ov1:020F517C ds frogUpdate
   in water it rises to the top; far below the track it is gone */
void frogUpdate(Frog *self)
{
    self->body.from.x = self->pos.x;
    self->body.from.y = self->pos.y;
    self->body.from.z = self->pos.z;
    touchModelUpdate(self);
    frogUpdateSquash(self);
    if (frogState(self) != frogIsFlung)
        placedGetMtx(self, &self->matrix);
    self->body.to.x = self->pos.x;
    self->body.to.y = self->pos.y;
    self->body.to.z = self->pos.z;
    if (self->freed && !saveIsBusy()) {
        gLastLevel = 0x7E;
        hubLeaveTo(gScene, 0x9B, 0);
        self->freed = 0;
    }
    if (frogState(self) == frogIsSitting)
        markTrailCut(&self->trail.ribbon);
    else
        ribbonAdd(&self->trail, &self->pos, &frogTrailUp, 1);
    self->count++;
    if (self->count == 8)
        self->count = 0;
    if (self->count == self->turn)
        self->water = trackPartsGetWater(gTrack, self->pos.x, self->pos.z, NO_WATER, 0x7FFFFFFF);
    if (self->water != NO_WATER && self->water > self->pos.y)
        self->pos.y += FX_MulFunc(self->water - self->pos.y, 0xCD);
    if (self->pos.y < trackDrawGetLowest(gGround->ground) - 0x5000)
        objectKill(self);
}

/* @implements ov1:020F5320 ds frogDraw */
void frogDraw(Frog *self)
{
    GXDLInfo info;
    touchModelDraw(self);
    drawListBegin(&info);
    markTrailDraw(&self->trail.ribbon, &info);
    drawListEnd(&info);
}

void frogRunOver(Frog *self);

/* @implements ov1:020F5348 ds frogTouch */
void frogTouch(Frog *self)
{
    if (frogState(self) == frogIsSittingTouch)
        frogRunOver(self);
}

/* @implements ov1:020F5394 ds frogRunOver
   Drumstick is freed by it */
void frogRunOver(Frog *self)
{
    BOOL heard = FALSE;
    if (self->squash == -1) {
        self->squash = 0;
        heard = TRUE;
    } else if (self->squash > 5 && self->squash < 60) {
        self->squash = 5;
    } else if (self->squash >= 60) {
        self->squash = 2;
        heard = TRUE;
    }
    if (heard)
        frogSound(self, 0xC8);
    if (self->isDrumstick) {
        progressUnlock(gameProgress, 0x80);
        saveCommon();
        drumstickIsOut = 0;
        self->freed = 1;
        triggerSetRemoveVisitor(gAreas, gRacers);
    }
}

/* @implements ov1:020F5444 ds frogUpdateSquash
   flat within five frames, flat for a second, then up again with a wobble */
void frogUpdateSquash(Frog *self)
{
    s32 time = self->squash;
    if (time >= 0) {
        if (time < 5) {
            self->scale.y = frogFlatten[time];
        } else if (time >= 5 && time < 60) {
            self->scale.y = 0x19A;
        } else if (time < 70) {
            s32 step = time - 60;
            self->scale.y = frogRiseHeight[step];
            self->scale.z = self->scale.x = frogRiseWidth[step];
            if (step == 0)
                frogSound(self, 0xC7);
        } else {
            self->squash = -2;
            self->scale.y = FX_ONE;
            self->scale.x = FX_ONE;
            self->scale.z = FX_ONE;
        }
        self->squash++;
    }
}

/* @implements ov1:020F54E8 ds frogBecomeDrumstick */
void frogBecomeDrumstick(Frog *self)
{
    modelDestroy(&self->model);
    modelLoad(&self->model, 0x33B);
    self->list = -1;
    self->isDrumstick = 1;
    drumstickIsOut = 1;
    self->allowTap(FALSE);
}

/* @implements ov1:020F5528 ds frogFly
   one frame of a hop: bounces off walls; TRUE when it has landed on level ground or in water */
BOOL frogFly(Frog *self)
{
    Vec next, normal;
    BOOL landed = FALSE;
    VEC_Add(&self->pos, &self->speed, &next);
    self->speed.y -= self->isDrumstick ? 0x29 : 0x66;
    animPlayerUpdateSame(&self->animator);
    BOOL hit = areaTreeHitLine(gGround->ground, &self->pos, &next, &self->hits);
    BOOL inWater = FALSE;
    if (self->water != NO_WATER && next.y < self->water)
        inWater = TRUE;
    if (hit || inWater) {
        normal.x = self->hits.normal.x;
        normal.y = self->hits.normal.y;
        normal.z = self->hits.normal.z;
        Vec up = frogHopUp;
        if (inWater || VEC_DotProduct(&up, &normal) > 0x800) {
            self->stretch = FX_ONE;
            placedSetScale(self, FX_ONE, FX_ONE, FX_ONE);
            if (!inWater)
                vecMultAdd64(self->hits.speedPart, &self->speed, &self->pos, &self->pos);
            else
                vecCopy(&self->pos, &next);
            self->pos.y += 0x52;
            objectSetState(self, (ThingState) frogLandedSit);
            landed = TRUE;
        } else {
            Vec bounce;
            vecScale(-VEC_DotProduct(&self->speed, &normal), &normal, &bounce);
            VEC_MultAdd(0x1D48, &bounce, &self->speed, &self->speed);
        }
    } else {
        vecCopy(&self->pos, &next);
    }
    return landed;
}

/* @implements ov1:020F566C ds frogSit */
void frogSit(Frog *self)
{
    if (objectIsNewState(self)) {
        if (self->isDrumstick)
            self->timer = 5;
        else
            self->timer = randomBelow(170) + 10;
    }
    if (self->timer == 0) {
        objectSetState(self, (ThingState) frogSatHop);
        return;
    }
    if (gScene[LEVEL_TALKING] || self->squash >= 0 || self->isDrumstick) {
        self->allowTap(FALSE);
    } else {
        self->allowTap(TRUE);
        touchObjectCheck(self, 0);
    }
    if (self->squash == -1)
        self->timer--;
}

/* @implements ov1:020F5738 ds frogHop
   any way it likes */
void frogHop(Frog *self)
{
    if (objectIsNewState(self)) {
        Vec way;
        Mtx43 turned;
        frogAnimate(self, 0x333);
        self->rot.y = randomBelow(0xBE60C000);
        mtx43FromAngles(&turned, &self->rot, 3);
        mtx43GetRow(&turned, &way, 2);
        vecScale(-0xCD, &way, &way);
        vecSet(&self->speed, way.x, 0x333, way.z);
        soundPlayAt(0x48, 0xC00, 2, &self->pos, 0);
        self->allowTap(FALSE);
    }
    frogFly(self);
}

/* @implements ov1:020F57F4 ds frogPull
   held by the stylus it stretches and leans; pulled up or too far aside it does not; after five seconds it goes anyway */
void frogPull(Frog *self)
{
    if (objectIsNewState(self)) {
        self->timer = 0;
        self->stretch = FX_ONE;
        self->wantedStretch = FX_ONE;
        self->lean = 0;
        self->pullX = 0;
        self->pullY = 0;
        touchGetPlace(&self->startX, &self->startY);
        soundPlayAtFull(0xC8, 0xC00, 4, 0xFA0, 0x1000, 0, &self->pos, 0);
    }
    self->timer++;
    if (touchIsDown() && self->timer < 150) {
        s32 x, y;
        touchGetPlace(&x, &y);
        self->pullX = x - self->startX;
        self->pullY = y - self->startY;
        FX_SqrtAsync((self->pullX * self->pullX + self->pullY * self->pullY) << 12);
        self->rot.y = gCameras->now->yaw - 0x80000;
        s32 lean = fxWrap((FX_Atan2Idx(self->pullY, self->pullX) << 4) + 0x40000, -0x80000, 0x80000);
        BOOL wrongWay = FALSE;
        if (lean < -0x28000 || lean > 0x28000) {
            lean = 0;
            wrongWay = TRUE;
        }
        self->lean += (lean - self->lean) >> 1;
        self->rot.z = self->lean;
        fx32 length = FX_GetSqrtResult() >> 4;
        if (wrongWay)
            self->wantedStretch = FX_ONE;
        else
            self->wantedStretch = fxClamp(length, 0xB33, 0x4000);
        self->stretch += (self->wantedStretch - self->stretch) >> 1;
        placedSetScale(self, FX_ONE, self->stretch, FX_ONE);
    } else {
        objectSetState(self, (ThingState) frogPulledFling);
    }
}

/* @implements ov1:020F5974 ds frogFling
   lets go: it flies the harder the further down it was pulled */
void frogFling(Frog *self)
{
    Vec next;
    if (objectIsNewState(self)) {
        Mtx43 turned;
        fx32 force = -(self->pullY * 33);
        frogAnimate(self, 0x333);
        self->speed.x = -FX_MulFunc(force, fxSin(self->rot.z));
        self->speed.y = FX_MulFunc(force, fxCos(self->rot.z));
        self->speed.z = 0x19A;
        self->rot.z = 0;
        self->rot.x = 0;
        mtx43FromAngles(&turned, &self->rot, 3);
        MTX_MultVec43(&self->speed, &turned, &self->speed);
        if (self->speed.y <= 0 || vecLengthSquared(&self->speed) < 0xA4) {
            self->stretch = FX_ONE;
            placedSetScale(self, FX_ONE, FX_ONE, FX_ONE);
            objectSetState(self, (ThingState) frogTooWeakSit);
            return;
        }
        soundPlayAtFull(0xC7, 0xC00, 4, 0xFA0, 0x1800, 0, &self->pos, 0);
    }
    VEC_Add(&self->pos, &self->speed, &next);
    self->speed.y -= 0x66;
    objectMakeMtx(self, &self->speed, &self->matrix);
    animPlayerUpdateSame(&self->animator);
    if (self->stretch > FX_ONE)
        self->stretch = FX_MulFunc(self->stretch, 0xE66);
    else if (self->stretch < FX_ONE)
        self->stretch = FX_ONE;
    placedSetScale(self, FX_ONE, self->stretch, FX_ONE);
    BOOL hit = areaTreeHitLine(gGround->ground, &self->pos, &next, &self->hits);
    BOOL inWater = FALSE;
    if (self->water != NO_WATER && next.y < self->water)
        inWater = TRUE;
    if (hit || inWater) {
        Vec normal;
        normal.x = self->hits.normal.x;
        normal.y = self->hits.normal.y;
        normal.z = self->hits.normal.z;
        Vec up = frogFlingUp;
        if (inWater || VEC_DotProduct(&normal, &up) > 0x800) {
            self->stretch = FX_ONE;
            placedSetScale(self, FX_ONE, FX_ONE, FX_ONE);
            if (!inWater) {
                Vec way;
                VEC_Subtract(&next, &self->pos, &way);
                self->pos.x += FX_Mul32x64c(way.x, self->hits.part);
                self->pos.y += FX_Mul32x64c(way.y, self->hits.part);
                self->pos.z += FX_Mul32x64c(way.z, self->hits.part);
            } else {
                vecCopy(&self->pos, &next);
            }
            if (!progressIsUnlocked(gameProgress, 0x80) && vecDistanceSquared(&self->pos, &self->magicPlace) < 0x19000 && !drumstickIsOut) {
                frogBecomeDrumstick(self);
                objectSetState(self, (ThingState) frogFlungAppear);
                return;
            }
            objectSetState(self, (ThingState) frogFlungSit);
        } else {
            Vec bounce;
            vecScale(-VEC_DotProduct(&self->speed, &normal), &normal, &bounce);
            VEC_MultAdd(0x1D48, &bounce, &self->speed, &self->speed);
        }
    } else {
        vecCopy(&self->pos, &next);
    }
}

/* @implements ov1:020F5C40 ds frogAppear
   Drumstick is looked at from where the camera was, a little higher; then he makes a high hop */
void frogAppear(Frog *self)
{
    if (objectIsNewState(self)) {
        self->timer = 0;
        Vec *eye = &gCameras->now->pos;
        void *camera = objectNew(0x94);
        if (camera != NULL)
            camera = objectCameraInit(camera, self, eye->x, eye->y + 0x6000, eye->z);
        cameraControlChange(gCameras, camera, 3, 0x29, 0);
    }
    self->timer++;
    if (self->timer == 40) {
        Vec way;
        Mtx43 turned;
        frogAnimate(self, 0x333);
        self->rot.y = 0;
        mtx43FromAngles(&turned, &self->rot, 3);
        mtx43GetRow(&turned, &way, 2);
        vecScale(-0x666, &way, &way);
        vecSet(&self->speed, way.x, 0x2B8, way.z);
        soundPlaySimple(0x98, 0x800, 3, 0);
    }
    if (self->timer > 40 && frogFly(self))
        gRacers->letGo(TRUE);
}

/* @implements ov1:020F5D34 ds frogTrailInit */
FrogTrail *frogTrailInit(FrogTrail *self)
{
    ribbonInit(self);
    *(void **) self = vtFrogTrail;
    markTrailCut(&self->ribbon);
    markTrailSetColour(&self->ribbon, 0x7FFF);
    markTrailSetFade(&self->ribbon, 10, 10);
    return self;
}

/* @implements ov1:020F5D64 ds frogTrailNewEnd
   an end of the ribbon lies across its way, as wide on both sides */
void frogTrailNewEnd(FrogTrail *self, TrailEnd *end, const Vec *pos, const Vec *along, const Vec *up)
{
    Vec across, left, right;
    end->stamp = (end->stamp & 1) | (gFrame << 1);
    end->colour = self->ribbon.colour;
    VEC_CrossProduct(along, up, &across);
    vecScale(0x333, &across, &across);
    VEC_Add(pos, &across, &left);
    VEC_Subtract(pos, &across, &right);
    vecShiftRight(&left, &left, 6);
    vecShiftRight(&right, &right, 6);
    vecToFx16(&left, &end->left);
    vecToFx16(&right, &end->right);
}

/* @implements ov1:020F5DD8 ds frogDrawFromDrawn
   called through the second table: self comes in as &self->vtDrawn */
asm void frogDrawFromDrawn(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =frogDraw
    push {r2}
    mov r2, r12
    pop {pc}
}
}
