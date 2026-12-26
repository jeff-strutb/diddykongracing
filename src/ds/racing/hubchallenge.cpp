/* hubchallenge.cpp: what the challenges of Taj in the open world share: ready and go, the way through won or lost, and
   how the player is given back to the island. The races, the candles and the tokens fill in the rest. */
#include "ds.h"
#include "nitro.h"
#define THING_THINKS void candleOut(); void challengeIdle(); void challengeCountdown(); void challengeRun(); void challengeWon(); \
    void challengeLost(); void challengeEnded();
#include "hubobjects.h"
#include "hubrace.h"

extern "C" {
extern u8 vtChallenge[];
extern u8 gameOptions;                           /* the volume of the music */
/* The states of all the challenges, one constant for each place that names one; the candles, Taj's races and the tokens use them
   too. The first three are what a candle does that is out, and what the island does while it is left. */
extern const Think challengeCandleOut, tokenStateGivenUp, tokenStateRace, tokenStateLost, tokenStateWon;
extern const WorldThink challengeHubLeaving, challengeHubLeave;
const Think challengeThinkCountdown = &Thing::challengeCountdown;
const Think challengeThinkRun = &Thing::challengeRun;
const Think challengeThinkEnded = &Thing::challengeEnded;
const Think challengeThinkEnded2 = &Thing::challengeEnded;
const Think challengeThinkLost = &Thing::challengeLost;
const Think challengeThinkWon = &Thing::challengeWon;
const Think challengeThinkLost2 = &Thing::challengeLost;
const Think challengeThinkWon2 = &Thing::challengeWon;
const Think challengeThinkLost3 = &Thing::challengeLost;
const Think tokenStateWon = &Thing::challengeWon;
const Think tokenStateLost = &Thing::challengeLost;
const Think tokenStateRace = &Thing::challengeRun;
const Think tokenStateGivenUp = &Thing::challengeLost;
const WorldThink challengeHubLeave = &World::hubStateLeave;
const WorldThink challengeHubLeaving = &World::hubStateLeaving;
const Think challengeCandleOut = &Thing::candleOut;
const Think challengeThinkIdle = &Thing::challengeIdle;

void triggerSetAddVisitor(void *triggers, Player *player);
void triggerSetRemoveVisitor(void *triggers, Player *player);
void triggerSetSwitchOff(void *triggers, s32 id);
void triggerSetSwitchOn(void *triggers, s32 id);
void musicPlay(s32 music, s32 volume, s32 a, s32 frames);
BOOL musicIsRequested(void);                       /* the music is being loaded */
void musicFadeTracks(u16 tracks, s32 volume, s32 frames);
void startBoostInit(StartBoost *boost, Player *player);
void startBoostCount(StartBoost *boost, s32 framesLeft);
void startBoostGive(StartBoost *boost);
void startBoostCountLate(StartBoost *boost, s32 frames);
void startBoostDestroy(StartBoost *boost);
fx32 vecLengthSquared(const Vec *v);               /* the square of the length */
void tajRacerSetChallenge(s32 which);              /* loads what the rival needs */

/* The scene is converted to the island and kept in a local: only then does the compiler hold it as the ROM does. */
#define SCENE_AS_WORLD ((World *) (void *) gScene)

static inline BOOL worldIsLeft(World *world)
{
    return world->think == challengeHubLeave || world->think == challengeHubLeaving;
}

/* @implements ov1:020ED804 ds challengeInit */
void challengeInit(Challenge *self)
{
    self->line = (CrossLine *) objectListFindKind(gObjects, 0x5D);
    self->player = gRacers;
    self->frames = 0;
    self->sound = 0;
    self->makeHud();
    objectSetState(self, (Think) challengeThinkIdle);
}

/* @implements ov1:020ED844 ds challengeUpdate */
void challengeUpdate(Challenge *self)
{
    self->lastThink = self->think;
    (self->*self->think)();
    self->frames++;
    if (self->lastThink != thingThink(self))
        self->frames = 0;
}

/* @implements ov1:020ED8A4 ds challengeStart
   the player goes to the start, a rival comes in unless candles are to be put out */
void challengeStart(Challenge *self)
{
    s32 id = 0x64;
    if (self->which == CHALLENGE_HOVER)
        id = 0x66;
    triggerSetSwitchOff(gScene->paths, 1);
    Placement *start = hubFindStart(gScene, id);
    Player *player = self->player;
    racerPlace(player, start->pos.x, start->pos.y, start->pos.z, -(start->start.angle & 0xFFFFF));
    if (self->which != CHALLENGE_CANDLES) {
        tajRacerSetChallenge(self->which);
        self->rival = (Rival *) objectListMakeOwn(gObjects, 0x5E, 4, 0, 0, 0);
    } else {
        self->rival = NULL;
    }
    padAddUser(gPad, &self->input, 9);
    self->input.mask = 0x2FFF;
    DRIVER(player)->stop();
    objectSetState(self, (Think) challengeThinkCountdown);
}

/* @implements ov1:020ED94C ds challengeLineIsCrossed */
BOOL challengeLineIsCrossed(Challenge *self)
{
    Vec velocity = self->player->velocity;
    velocity.x >>= 4;
    velocity.y >>= 4;
    velocity.z >>= 4;
    return crossLineIsCrossed(self->line, &self->player->pos, &velocity, FX_ONE);
}

/* @implements ov1:020ED98C ds challengeDestroy */
Challenge *challengeDestroy(Challenge *self)
{
    *(void **) self = vtChallenge;
    if (self->sound)
        soundStop(self->sound);
    self->which = -1;
    self->title = NULL;
    if (gScene)
        triggerSetSwitchOn(gScene->paths, 1);
    self->removeHud();
    if (padHasUser(gPad, &self->input))
        padRemoveUser(gPad, &self->input);
    u8 *map = (u8 *) pauseGetMenu();
    if (map)
        map[0xBA] = 0;
    startBoostDestroy(&self->boost);
    objectDestroy2(self);
    return self;
}

/* @implements ov1:020EDA0C ds challengeDelete */
Challenge *challengeDelete(Challenge *self)
{
    *(void **) self = vtChallenge;
    if (self->sound)
        soundStop(self->sound);
    self->which = -1;
    self->title = NULL;
    if (gScene)
        triggerSetSwitchOn(gScene->paths, 1);
    self->removeHud();
    if (padHasUser(gPad, &self->input))
        padRemoveUser(gPad, &self->input);
    u8 *map = (u8 *) pauseGetMenu();
    if (map)
        map[0xBA] = 0;
    startBoostDestroy(&self->boost);
    objectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020EDA94 ds challengeEnd
   the same again, for the ends of the five kinds */
Challenge *challengeEnd(Challenge *self)
{
    *(void **) self = vtChallenge;
    if (self->sound)
        soundStop(self->sound);
    self->which = -1;
    self->title = NULL;
    if (gScene)
        triggerSetSwitchOn(gScene->paths, 1);
    self->removeHud();
    if (padHasUser(gPad, &self->input))
        padRemoveUser(gPad, &self->input);
    u8 *map = (u8 *) pauseGetMenu();
    if (map)
        map[0xBA] = 0;
    startBoostDestroy(&self->boost);
    objectDestroy2(self);
    return self;
}

/* @implements ov1:020EDB14 ds challengeIdle */
void challengeIdle(Challenge *self)
{
}

/* @implements ov1:020EDB18 ds challengeCountdown
   the screens light up; ready after 40 frames, go after 120 */
void challengeCountdown(Challenge *self)
{
    if (objectIsNewState(self)) {
        self->light = -0xF000;
        G2x_SetBlendBrightness_(BLEND_MAIN, 0x1F, (s32) ((f32) self->light / 4096.0f));
        G2x_SetBlendBrightness_(BLEND_SUB, 0x1F, (s32) ((f32) self->light / 4096.0f));
        World *world = SCENE_AS_WORLD;
        if (!worldIsLeft(world))
            musicPlay(0x44, gameOptions, 0xF, 0xF);
        startBoostInit(&self->boost, gRacers);
        triggerSetRemoveVisitor(gAreas, gRacers);
    }
    if (self->light < 0) {
        self->light += 0xB33;
        if (self->light > 0)
            self->light = 0;
        G2x_ChangeBlendBrightness_(BLEND_MAIN, (s32) ((f32) self->light / 4096.0f));
        G2x_ChangeBlendBrightness_(BLEND_SUB, (s32) ((f32) self->light / 4096.0f));
    }
    startBoostCount(&self->boost, 0x78 - self->frames);
    if (self->frames == 0x28) {
        self->title = spriteListAddAt(gSprites, 0x8F6, 0x901, 0x78, 0x60, 0);
        spriteSetFlags(self->title, 4);
        soundPlaySimple(0x64, FX_ONE, 3, 0);
    }
    if (self->frames == 0x78) {
        self->title->destroy();
        self->title = spriteListAddAt(gSprites, 0x8F7, 0x902, 0x78, 0x60, 0);
        spriteSetFlags(self->title, 4);
        soundPlaySimple(0x63, FX_ONE, 3, 0);
        if (self->rival)
            self->rival->racing = 1;
        padRemoveUser(gPad, &self->input);
        startBoostGive(&self->boost);
        self->showHud();
        objectSetState(self, (Think) challengeThinkRun);
    }
}

/* @implements ov1:020EDD18 ds challengeRun
   the word go leaves to the right */
void challengeRun(Challenge *self)
{
    Player *player = self->player;
    if (objectIsNewState(self)) {
        racerSetControl(player, 3);
        u8 *map = (u8 *) pauseGetMenu();
        if (map)
            map[0xBA] = 1;
    }
    if (self->title) {
        fx32 x = self->title->x;
        fx32 y = self->title->y;
        if (x == 0x12C000 && y == 0x60000) {
            self->title->destroy();
            self->title = NULL;
        } else {
            x = fxStep(x, 0x12C000, 0x5000);
            y = fxStep(y, 0x60000, 0x5000);
            self->title->moveTo(x, y);
        }
    }
    startBoostCountLate(&self->boost, self->frames);
    self->run();
}

/* @implements ov1:020EDDA0 ds challengeWon
   the player is slowed down until he stands, at most a second and a half */
void challengeWon(Challenge *self)
{
    if (objectIsNewState(self)) {
        World *world = SCENE_AS_WORLD;
        self->musicPending = 0;
        if (!worldIsLeft(world)) {
            musicPlay(world->record->kind, gameOptions, 0xF, 0xF);
            self->musicPending = 1;
        }
        self->volume = FX_ONE;
        self->sound = soundPlaySimple(0xCD, self->volume, 3, 0);
        padAddUser(gPad, &self->input, 9);
        self->input.mask = 0x2FFF;
        if (gRacers)
            DRIVER(gRacers)->setState(5);
        u8 *map = (u8 *) pauseGetMenu();
        if (map)
            map[0xBA] = 0;
        pauseSetEnabled(FALSE);
        triggerSetAddVisitor(gAreas, gRacers);
    }
    Vec *velocity = &gRacers->velocity;
    vecScale(0xF33, velocity, velocity);
    if (gVehicle == 2) {
        Player *player = gRacers;
        DRIVER(player)->setSpeed(FX_MulFunc(DRIVER(player)->getSpeed(), 0xD9A));
        if (player->wheelsOnGround == 0 && player->wheelsOnWater == 0)
            velocity->y -= 0x800;
    }
    if (self->musicPending && !musicIsRequested()) {
        musicFadeTracks(0xFFFF, 0, 0);
        musicFadeTracks(0xF, 0x7F, 0);
        self->musicPending = 0;
    }
    if (self->frames == 0)
        soundPlaySimple(0x68, FX_ONE, 3, 0);
    if (!self->musicPending || self->frames == 0x5A) {
        if (vecLengthSquared(velocity) < 0x19A || (self->which == CHALLENGE_TOKENS && self->frames == 0xF)
            || self->frames >= 0x5A)
            objectSetState(self, (Think) challengeThinkEnded);
        if (gVehicle == 2 && self->frames >= 0x5A) {
            DRIVER(gRacers)->stop();
            objectSetState(self, (Think) challengeThinkEnded2);
        }
    }
}

/* @implements ov1:020EDFC8 ds challengeLost
   says so, then Taj stands where his racer was and the object goes */
void challengeLost(Challenge *self)
{
    if (self->frames == 0) {
        self->musicPending = 0;
        World *world = SCENE_AS_WORLD;
        if (!worldIsLeft(world)) {
            musicPlay(world->record->kind, gameOptions, 0xF, 0xF);
            self->musicPending = 1;
        }
        hudSend(0xC, 4, 0);
        if (self->title)
            self->title->destroy();
        self->title = spriteListAddAt(gSprites, 0xB80, 0xB81, 0x78, 0x60, 0);
        spriteSetFlags(self->title, 4);
        u8 *map = (u8 *) pauseGetMenu();
        if (map)
            map[0xBA] = 0;
        triggerSetAddVisitor(gAreas, gRacers);
    }
    if (self->frames == 0x1E)
        self->hideHud();
    if (self->frames > 0x1E && self->title) {
        fx32 x = self->title->x;
        fx32 y = self->title->y;
        if (x == 0x12C000 && y == 0x60000) {
            self->title->destroy();
            self->title = NULL;
            Thing *taj = objectListFindKind(gObjects, 0x73);
            if (self->rival) {
                placedSetPos(taj, self->rival->pos.x, self->rival->pos.y, self->rival->pos.z);
                tajBodyToPlace(taj);
            }
            tajEndChallenge(taj, FALSE);
            gScene->busy = 0;
            if (self->rival) {
                objectKill(self->rival);
                self->rival = NULL;
            }
            self->removeHud();
        } else {
            x = fxStep(x, 0x12C000, 0x5000);
            y = fxStep(y, 0x60000, 0x5000);
            self->title->moveTo(x, y);
        }
    }
    if (self->musicPending && !musicIsRequested()) {
        musicFadeTracks(0xFFFF, 0, 0);
        musicFadeTracks(0xF, 0x7F, 0);
        self->musicPending = 0;
    }
    if (self->title == NULL && !self->musicPending)
        objectKill(self);
}

/* @implements ov1:020EE1C4 ds challengeEnded
   the applause fades out while the end of this kind runs */
void challengeEnded(Challenge *self)
{
    BOOL first = FALSE;
    if (objectIsNewState(self)) {
        World *world = SCENE_AS_WORLD;
        if (!worldIsLeft(world))
            self->won();
        self->hideHud();
        first = TRUE;
    }
    if (self->sound) {
        self->volume -= 0x14;
        if (self->volume > 0) {
            soundSetVolume(self->sound, self->volume);
        } else {
            soundStop(self->sound);
            self->sound = 0;
        }
    }
    if (self->outro(first)) {
        padRemoveUser(gPad, &self->input);
        if (gRacers)
            DRIVER(gRacers)->setState(0);
        objectKill(self);
    }
}

/* @implements ov1:020EE2C4 ds challengeMakeHud */
void challengeMakeHud(Challenge *self)
{
}

/* @implements ov1:020EE2C8 ds challengeShowHud */
void challengeShowHud(Challenge *self)
{
}

/* @implements ov1:020EE2CC ds challengeHideHud */
void challengeHideHud(Challenge *self)
{
}

/* @implements ov1:020EE2D0 ds challengeRemoveHud */
void challengeRemoveHud(Challenge *self)
{
}
}
