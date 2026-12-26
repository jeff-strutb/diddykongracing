/* seekerBomb.cpp: the bomb that seeks a racer. It flies in front of its owner along the course; the racer in its sight
   gets a mark, and with the button the owner lets it go. Then it settles over that racer, whatever he does, until its
   time is up and everybody near is blown up. The second screen shows the time that is left.
   Here too is the ring of smoke of its explosion. */
#include "particles.h"
#include "homing.h"

typedef struct { u8 pad00[0x14]; u8 shown; u8 pad15[7]; s32 layer; fx32 x, y; u8 pad28[4]; fx32 width, height; } MapIcon;

typedef struct { s32 f00, f04, f08, f0C; } Plane;
typedef struct { Plane plane; fx32 range; fx32 wide; s32 owner; } Sight;

struct SeekerControl;
typedef void (SeekerControl::*ControlState)();

/* what the button of the owner does while the bomb is on its way */
struct SeekerControl {
    virtual void start();                       /* +00 */
    virtual void update();                      /* +04 */
    virtual void stop();                        /* +08 */
    virtual void skip();                        /* +0C */
    virtual void begin();                       /* +10 */
    virtual void aim();                         /* +14 */
    virtual void end();                         /* +18 */
    ControlState running;                       /* 04 */
    ControlState next;                          /* 0C */
    u8 f14;
    u8 changed;                                 /* 15: next is another one */
    s32 started;                                /* 18: 0 when made, here 2 from the start on */
    s32 racer;                                  /* 1C */
    s32 f20;
    u8 mapFollows;                              /* 24 */
    s32 bomb;                                   /* 28: its number */
    ShotRacer *target;                          /* 2C */
    s32 mapFollowed;                            /* 30: what the map had in its middle before */
};

struct SmokeRing : Particles {
    fx32 part;                                  /* C8: of the circle, where the next particle flies */
    fx32 step;                                  /* CC */
    s32 ticks;                                  /* D0 */
};

/* the bomb: hold, fly, chase; the control: end, aim, begin; the bomb: chase, explode, explode. All by their place in the
   table, so they are the same words for both */
extern const ActorState seekerStates[9];
extern u8 vtSeekerLaunch[];
extern u8 gameOptions;                           /* the volume of the music */
extern void *gScene;                        /* the present screen */

extern "C" {

void shotDraw(void *self, void *view);     /* any missile drawn */
BOOL racerHasShield(ShotRacer *racer);           /* protected */
BOOL aimAtOtherRacerAhead(void *racer, void *sight);
ShotRacer *aimFindRacer(void *self, void *test, void *sight);
void planeSet(Plane *plane, Vec *at, Vec *normal);
void aimFromAngles(Vec *way, fx32 rx, fx32 ry, fx32 rz);
void targetMarkSetKind(TargetMark *mark, s32 kind);
void stateMachineInit(SeekerControl *self);
void stateMachineBegin(SeekerControl *self, s32 racer);
void racerSetCarried(ShotRacer *racer, SeekerControl *control);
s32 racerAddAura(ShotRacer *racer, s32 kind);
void racerEndAura(ShotRacer *racer, s32 aura);
BOOL touchIsPressed(void);                       /* the button was pressed */
BOOL freezeHas(s32 a);
void *objectNew(u32 size);
void musicSetVolume(s32 volume, s32 frames);     /* the music */
void gameSceneFadeTo(void *screen, s32 a, s32 bright, s32 b);
s32 gameSceneGetFade(void *screen, s32 a);
void gameSceneSetFadeStep(void *screen, s32 speed);
s32 raceGetViewWanted(void *screen);            /* what the second screen shows: 0 the map, 1 the race */
void raceLockView(void *screen, s32 on);
/* the clock */
void *hudAddFor(s32 id, s32 a, s32 x, s32 y, s32 b, s32 c, s32 d, s32 e, s32 f);
void hudSend(s32 id, s32 what, s32 value);
void hudDrop(s32 id, s32 a);
void *hudFind(s32 id, s32 a);
void hudWidgetPlace(void *clock, s32 x, s32 y, s32 on);
void hudNumberSet(void *clock, s32 time);
/* the map */
u8 *mapGet(void);
MapIcon *mapFindMarker(void *map, void *thing, s32 layer, s32 a);
void mapFollow(void *map, s32 thing, s32 a);
void mapAddFixed(void *self, s32 icon, s32 icon2, s32 a, s32 b);
void mapRemoveFixed(void *self);

void seekerExplodeNow(HomingShot *self);
BOOL seekerLetGo(HomingShot *self);
void seekerPulse(HomingShot *self);
void seekerWander(HomingShot *self);
fx32 seekerSteer(HomingShot *self);
void seekerControlSetBomb(SeekerControl *self, s32 bomb);
void seekerControlStop(SeekerControl *self);

#define CLOCK 0x22
#define OVER_RACER 0x1CCD                       /* where it settles over its target */

static inline s32 seekerTimeLeft(HomingShot *self)
{
    return self->life - self->age;
}

/* the volume of the music, part of what the player has set */
static inline s32 seekerMusic(fx32 part)
{
    return FX_MulFunc(gameOptions << 12, part) >> 12;
}

/* @implements main:02024808 ds seekerStart */
void seekerStart(HomingShot *self)
{
    shotInitModel(self, 0x693);
    shotInitCollider(self);
    shotStartSmoke(self);
    soundPlaySimple(0x2F, soundGetVolumeFrom(0x1000, &self->pos, gCameras->camera), 3, 0);
    missileStartHum(self);
    objectSetState(self, seekerStates[1]);
    self->followsGround = 0;
    self->life = 300;
    self->u.bomb.pulse = 0x29;
    self->steer = 0;
    self->u.bomb.lastTarget = NULL;
    self->u.bomb.target = NULL;
    self->u.bomb.aura = -1;
    self->u.bomb.exploded = 0;
}

/* @implements main:02024890 ds seekerLaunch
   its owner gets the button, the sign for the target and the clock, and the music goes down; the others see it on the
   map. A racer who is not there would leave the button without a place. */
void seekerLaunch(HomingShot *self, s32 owner, fx32 rx, fx32 ry, fx32 rz, fx32 speed, bool followsGround, fx32 ahead,
                  bool isAnimated)
{
    shotLaunch(self, owner, rx, ry, rz, speed, followsGround, ahead, isAnimated);
    if (self->owner == playersGetLocal()) {
        SeekerControl *control;
        ShotRacer *racer;
        void *clock;
        void *screen;
        s32 i;

        control = (SeekerControl *) objectNew(sizeof(SeekerControl));
        if (control) {
            stateMachineInit(control);
            *(void **) control = vtSeekerLaunch;
        }
        stateMachineBegin(control, owner);
        seekerControlSetBomb(control, self->id);
        for (i = 0; i < 8; i++) {
            if (gRacers[i] && owner == gRacers[i]->id) {
                racer = gRacers[i];
                break;
            }
        }
        racerSetCarried(racer, control);
        self->u.bomb.mark = NULL;
        self->u.bomb.mark = (TargetMark *) objectListMakeOwn(gObjects, 0x150, 4, 0, 0, 0);
        screen = gScene;
        targetMarkSetKind(self->u.bomb.mark, raceGetViewWanted(screen));
        musicSetVolume(seekerMusic(0x333), 300);
        clock = hudAddFor(CLOCK, -1, 0x8A, 0x60, 1, 0, 1, 0, 0);
        hudSend(CLOCK, 3, 0);
        hudNumberSet(clock, self->life);
        switch (raceGetViewWanted(screen)) {
        case 0:
            mapAdd(self, 0x976, 0x1283, 3, 2);
            break;
        case 1: {
            MapIcon *icon;
            mapAddFixed(self, 0x976, 0x1283, 10, 0);
            icon = mapFindMarker(mapGet(), self, 1, 0);
            icon->width = FX_ONE;
            icon->height = FX_ONE;
            icon->layer = 3;
            icon->shown = 1;
            hudWidgetPlace(clock, -32, -32, 1);
            break;
        }
        }
    } else {
        mapAdd(self, 0x976, 0x1283, 3, 2);
    }
}

/* @implements main:02024A24 ds seekerUpdate */
void seekerUpdate(HomingShot *self)
{
    shotMoveSound(self);
    missileMoveHum(self);
    pathMissileFindPlace(self);
    (self->*self->state)();
    if (self->age++ > self->life && !self->u.bomb.exploded)
        seekerExplodeNow(self);
}

/* @implements main:02024A78 ds seekerFly
   state: before the button. The nearest racer in front becomes the target */
void seekerFly(HomingShot *self)
{
    Sight sight;

    planeSet(&sight.plane, &self->pos, &self->way);
    sight.range = 0x190000;
    sight.wide = 0x2400;
    sight.owner = self->owner;
    self->u.bomb.lastTarget = self->u.bomb.target;
    self->u.bomb.target = aimFindRacer(self, (void *) aimAtOtherRacerAhead, &sight);
    if (self->u.bomb.target != self->u.bomb.lastTarget) {
        if (self->u.bomb.lastTarget) {
            racerEndAura(self->u.bomb.lastTarget, self->u.bomb.aura);
            self->u.bomb.aura = -1;
        }
        if (self->u.bomb.target) {
            soundPlaySimple(0xCE, 0xC00, 3, 0);
            self->u.bomb.aura = racerAddAura(self->u.bomb.target, 5);
        }
    }
    if (self->u.bomb.mark)
        targetMarkSet(self->u.bomb.mark, self->u.bomb.target);
    if (self->u.bomb.target) {
        self->steer = fxStep(self->steer, 0x800, 0x52);
        seekerSteer(self);
    } else {
        self->steer = fxStep(self->steer, 0x4CD, 0x52);
        seekerWander(self);
    }
    shotFly(self);
    self->rot.y = actorHeading(&self->way);
    seekerPulse(self);
}

/* @implements main:02024BA0 ds seekerChase
   state: after the button, to the place over its target */
void seekerChase(HomingShot *self)
{
    if (seekerSteer(self) < 0x666) {
        if (self->targetId == playersGetLocal()) {
            s32 volume = seekerMusic(0x333);
            musicSetVolume(volume, seekerTimeLeft(self));
        }
        objectSetState(self, seekerStates[0]);
    }
    shotFly(self);
    hudSend(CLOCK, 0, seekerTimeLeft(self));
    self->rot.y = actorHeading(&self->way);
    seekerPulse(self);
}

/* @implements main:02024C44 ds seekerHold
   state: over its target, turned as he is */
void seekerHold(HomingShot *self)
{
    ShotRacer *target;
    fx32 rx, ry, rz;

    hudSend(CLOCK, 0, seekerTimeLeft(self));
    {
        Vec from = self->pos;
        Vec *to;
        target = self->u.bomb.target;
        to = &target->pos;
        self->pos.x = to->x;
        self->pos.y = to->y;
        self->pos.z = to->z;
        self->pos.y += OVER_RACER;
        placedGetRot(self->u.bomb.target, &rx, &ry, &rz);
        aimFromAngles(&self->way, rx, ry, rz);
        self->rot.y = actorHeading(&self->way);
        objectMakeMtx(self, &self->way, &self->matrix);
        shotCheckWalls(self, &from, &self->pos);
    }
    shotSetBox(self);
    shotMoveSmoke(self);
    seekerPulse(self);
}

/* @implements main:02024D0C ds seekerExplode
   state: the blast, unless it had one already, and the end of all that belongs to it; it stays until the flash is over */
void seekerExplode(HomingShot *self)
{
    if (objectIsNewState(self)) {
        s32 volume;
        if (!self->u.bomb.exploded)
            objectListMakeOwn(gObjects, 0x11A, 4, self->pos.x, self->pos.y, self->pos.z);
        volume = soundGetVolumeFrom(0x1000, &self->pos, gCameras->camera);
        if (volume)
            soundPlaySimple(0x1F, volume, 3, 0);
        musicSetVolume(gameOptions, 60);
        shotRemoveCollider(self);
        shotEndSmoke(self);
        mapRemove(self);
        mapRemoveFixed(self);
        if (self->u.bomb.target) {
            racerEndAura(self->u.bomb.target, self->u.bomb.aura);
            self->u.bomb.aura = -1;
        }
        if (self->u.bomb.mark)
            objectKill(self->u.bomb.mark);
        hudDrop(CLOCK, -1);
        missileStopHum(self);
        shotStopSound(self);
    }
    if (self->u.bomb.flashing) {
        if (self->u.bomb.flash == gameSceneGetFade(gScene, 0)) {
            gameSceneSetFadeStep(gScene, 0x7B);
            gameSceneFadeTo(gScene, 0, 0, 0);
            self->u.bomb.flashing = 0;
        }
    } else {
        objectKill(self);
    }
}

/* @implements main:02024E1C ds seekerGiveUp
   its owner has lost it: it goes off in a small way */
void seekerGiveUp(HomingShot *self)
{
    self->u.bomb.exploded = 0;
    objectSetState(self, seekerStates[8]);
}

static inline void seekerBlowUp(ShotRacer *racer)
{
    if (!racer->frozen)
        racer->blowUp(0);
}

/* @implements main:02024E38 ds seekerExplodeNow
   its time is up: all racers within three units are hit, and who plays here sees a flash, the brighter the nearer */
void seekerExplodeNow(HomingShot *self)
{
    s32 i;
    ShotRacer *me;
    fx32 distance;
    fx32 volume;

    for (i = 0; i < 8; i++) {
        if (gRacers[i] && vecDistanceSquared(&self->pos, &gRacers[i]->pos) < 0x24000 && gRacers[i]->hitTime <= 0
            && !gRacers[i]->frozen && !racerHasShield(gRacers[i]))
            seekerBlowUp(gRacers[i]);
    }
    objectListMakeOwn(gObjects, 0x11E, 4, self->pos.x, self->pos.y, self->pos.z);
    me = gRacers[playersGetLocal()];
    distance = vecDistanceSquared(&self->pos, &me->pos);
    volume = 0;
    if (self->owner == playersGetLocal())
        volume = 0x1000;
    self->u.bomb.flashing = 0;
    if (distance < 0x24000) {
        distance = FX_MulFunc(distance, 0x72);
        if (self->owner != playersGetLocal())
            volume = FX_MulFunc(0x1000 - distance, 0x1000);
        self->u.bomb.flash = 16 - (FX_MulFunc(distance, 0x10000) >> 12);
        gameSceneSetFadeStep(gScene, 0x4CD);
        gameSceneFadeTo(gScene, 0, self->u.bomb.flash, 0);
        self->u.bomb.flashing = 1;
        musicSetVolume(seekerMusic(distance), 0);
    }
    if (volume)
        soundPlaySimple(0x3D, volume, 3, 0);
    self->u.bomb.exploded = 1;
    objectSetState(self, seekerStates[7]);
}

static inline void seekerMessageInit(ActorMessage *m, s32 id, u8 target)
{
    m->head = 0x24;
    m->head |= 0x40;
    m->head |= 0x80;
    m->id = id;
    m->target = target;
}

/* @implements main:02024F9C ds seekerLetGo
   if it has a target it is after him now, and the other machines are told */
BOOL seekerLetGo(HomingShot *self)
{
    if (self->u.bomb.target) {
        if (playersAreMany()) {
            ActorMessage message;
            seekerMessageInit(&message, self->id, self->u.bomb.target->id);
            netMessagesPost(gNet, &message, sizeof(message), 0xFFFF);
        }
        objectSetState(self, seekerStates[6]);
        return TRUE;
    }
    return FALSE;
}

/* @implements main:02025008 ds seekerPulse
   it swells and shrinks, on the map too, faster and louder the less time is left */
void seekerPulse(HomingShot *self)
{
    fx32 near = FX_ONE - fxClamp(FX_MulFunc(seekerTimeLeft(self) << 12, 14), 0, FX_ONE);
    BOOL heard;
    MapIcon *first;
    MapIcon *icon;
    fx32 volume;

    self->u.bomb.pulse = FX_MulFunc(near, 0x30A) + 0x29;
    heard = FALSE;
    if (self->owner == playersGetLocal()) {
        hudSend(CLOCK, 0, seekerTimeLeft(self));
        heard = TRUE;
    }
    if (!heard && self->targetId == playersGetLocal())
        heard = TRUE;
    first = mapFindMarker(mapGet(), self, 1, 0);
    if (first) {
        void *clock = hudFind(CLOCK, -1);
        if (clock)
            hudWidgetPlace(clock, first->x + 4, first->y + 4, 1);
    }
    icon = mapFindMarker(mapGet(), self, 0, 0);
    if (icon == NULL)
        icon = first;
    volume = FX_MulFunc(0x800, near);
    if (self->u.bomb.shrinks) {
        icon->width = fxStep(icon->width, 0x1400, self->u.bomb.pulse);
        if (icon->width == 0x1400) {
            self->u.bomb.shrinks = 0;
            if (heard)
                soundPlaySimple(0xCF, volume + 0x800, 2, 0);
        }
    } else {
        icon->width = fxStep(icon->width, 0xD9A, self->u.bomb.pulse);
        if (icon->width == 0xD9A) {
            self->u.bomb.shrinks = 1;
            if (heard)
                soundPlaySimple(0xCF, volume + 0x800, 2, 0);
        }
    }
    icon->height = icon->width;
    vecFill(&self->scale, icon->width);
}

/* @implements main:0202514C ds seekerWander */
void seekerWander(HomingShot *self)
{
    self->u.bomb.wandered = 0x31000;
    pathMissileSteer(self);
}

/* @implements main:02025160 ds seekerSteer
   turns to the place over its target; returns how far that is */
fx32 seekerSteer(HomingShot *self)
{
    Vec to, way;
    fx32 distance;

    placedGetPos(self->u.bomb.target, &to.x, &to.y, &to.z);
    to.y += OVER_RACER;
    VEC_Subtract(&to, &self->pos, &way);
    distance = vecLengthSquared(&way);
    VEC_Normalize(&way, &way);
    VEC_MultAdd(0xB33, &way, &self->way, &self->way);
    VEC_Normalize(&self->way, &self->way);
    return distance;
}

/* @implements main:020251C4 ds seekerControlStart */
void seekerControlStart(SeekerControl *self)
{
    self->target = NULL;
    self->started = 2;
    self->next = *(const ControlState *) &seekerStates[5];
    self->changed = 1;
}

/* @implements main:020251E0 ds seekerControlSkip */
void seekerControlSkip(SeekerControl *self)
{
    self->changed = 1;
}

/* @implements main:020251E8 ds seekerControlSetBomb */
void seekerControlSetBomb(SeekerControl *self, s32 bomb)
{
    self->bomb = bomb;
}

/* @implements main:020251EC ds seekerControlBegin
   state: a map in the second screen follows the bomb from now on */
void seekerControlBegin(SeekerControl *self)
{
    void *screen = gScene;

    if (raceGetViewWanted(screen) == 0) {
        void *bomb = objectListFindId(gObjects, self->bomb);
        self->mapFollowed = *(s32 *) (*(u8 **) (mapGet() + 0xC0) + 8);
        mapFollow(mapGet(), (s32) bomb, 1);
        self->mapFollows = 1;
    }
    raceLockView(screen, 1);
    self->next = *(const ControlState *) &seekerStates[4];
}

/* @implements main:0202524C ds seekerControlAim
   state: waits for the button; with nobody in the sight there is only a sound */
void seekerControlAim(SeekerControl *self)
{
    HomingShot *bomb = (HomingShot *) objectListFindId(gObjects, self->bomb);

    if (bomb == NULL) {
        self->next = *(const ControlState *) &seekerStates[3];
        return;
    }
    if (self->target == NULL && touchIsPressed() && !freezeHas(2)) {
        if (seekerLetGo(bomb)) {
            soundPlaySimple(0x1A, 0x1000, 3, 0);
            self->target = bomb->u.bomb.target;
        } else {
            soundPlaySimple(0x1B, 0x1000, 3, 0);
        }
    }
}

/* @implements main:020252BC ds seekerControlEnd
   state: the bomb is gone */
void seekerControlEnd(SeekerControl *self)
{
    seekerControlStop(self);
}

/* @implements main:020252C4 ds seekerControlStop */
void seekerControlStop(SeekerControl *self)
{
    HomingShot *bomb;

    self->changed = 0;
    raceLockView(gScene, 0);
    if (self->mapFollows)
        mapFollow(mapGet(), self->mapFollowed, 1);
    bomb = (HomingShot *) objectListFindId(gObjects, self->bomb);
    if (bomb)
        seekerGiveUp(bomb);
}

/* @implements main:02025308 ds smokeRingStart
   up to 21 particles, fewer from far away, all at once */
void smokeRingStart(SmokeRing *self)
{
    fx32 many = FX_MulFunc(0x12000, drawBudgetPayObject(&gCameras->detail, &self->pos, self->id, 0x7FFFFFFF) + 0x333);
    s32 count = many >> 12;

    particlesCreate(self, PARTICLE_POS | PARTICLE_VELOCITY | PARTICLE_SIZE | PARTICLE_DEAD | PARTICLE_LIFE, count);
    particlesSetTexture(self, assetGet(0x9EE));
    FX_DivAsync(FX_ONE, many);
    particlesSetColour(self, 0x7FFF);
    solidObjectSetBox(self, &self->pos, 0xA000, 0xA000, 0xA000);
    self->part = 0;
    self->step = FX_GetDivResult();
    particlesEmit(self, count);
}

/* @implements main:020253A8 ds smokeRingUpdate */
void smokeRingUpdate(SmokeRing *self)
{
    self->ticks++;
    self->stepAll();
    if (self->count == 0)
        objectKill(self);
}

/* @implements main:020253D4 ds smokeRingSpawn */
void smokeRingSpawn(SmokeRing *self, u16 i)
{
    fx32 sine, x, z;

    particlesSetPos(self, i, self->pos.x, self->pos.y, self->pos.z);
    x = FX_MulFunc(0x1EC, fxSinCos(FX_MulFunc(self->part, 0xFF000), &sine));
    z = FX_MulFunc(0x1EC, sine);
    particlesSetVelocity(self, i, x, 0, z);
    self->life[i] = 31;
    self->size[i] = 0x4CD;
    self->part += self->step;
}

/* @implements main:02025458 ds smokeRingStep */
void smokeRingStep(SmokeRing *self, u16 i)
{
    particlesMove(self, i);
    particlesGrow(self, i, 0x10CD);
    if (self->ticks & 1) {
        s32 life = self->life[i] - 1;
        if (life <= 1)
            particlesKill(self, i);
        else
            self->life[i] = life;
        particlesFade(self, i);
    }
}

/* @implements main:020254A0 ds seekerReceive
   its owner's machine has let it go */
void seekerReceive(HomingShot *self, ActorMessage *message)
{
    if (MESSAGE_KIND(message) == 0x24) {
        self->u.bomb.target = (ShotRacer *) objectListFindId(gObjects, message->target);
        objectSetState(self, seekerStates[2]);
    } else {
        shotMessage(self, message);
    }
}

/* @implements main:020254D8 ds seekerDestroy */
HomingShot *seekerDestroy(HomingShot *self)
{
    missileDestroyBase(self);
    return self;
}

/* @implements main:020254E4 ds seekerDelete */
HomingShot *seekerDelete(HomingShot *self)
{
    missileDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:020254F8 ds smokeRingDestroy */
SmokeRing *smokeRingDestroy(SmokeRing *self)
{
    particlesDestroyBase(self);
    return self;
}

/* @implements main:02025504 ds smokeRingDelete */
SmokeRing *smokeRingDelete(SmokeRing *self)
{
    particlesDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:02025518 ds shotDrawFromList
   from the drawn part of any missile to the whole */
asm void shotDrawFromList(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =shotDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
