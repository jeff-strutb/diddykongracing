/* raceintro.cpp: what goes on before the start of a race. The camera flies over the course (or the racer waits), the
   consoles wait for each other, then Get Ready and Go come over the starting lights. The pedal held at the right moment
   is gathered as a boost; the computer's racers get theirs by lot. The engines and the crowd are heard all the while. */
#include "ds.h"
#include "nitro.h"
#include "random.h"
#include "race.h"

#define GO_AT 100                               /* frames of the countdown */
#define PLACE_COUNTDOWN 0xEC

/* A camera that flies along a path, as this file sees it. */
typedef struct { u8 pad00[0xC8]; fx32 speed; u8 padCC[4]; } FlightCamera;  /* D0 */
/* A text on the heap, broken into lines. */
typedef struct { u16 *chars; } BrokenText;

extern "C" {

void *objectNew(u32 size);
void heapNameNext(s32 tag);
FlightCamera *pathObjectCameraInit(FlightCamera *self, s32 a, s32 b, s32 c, Placements *placements, RaceRacer *racer);
fx32 pathCameraGetPart(void *camera);
void cameraControlChange(RaceCamera *self, void *camera, s32 a, s32 b, s32 c);
void padReadUser(void *pads, RaceKeys *keys);
BOOL touchIsPressed(void);
void netBarrierArrive(void *net);
BOOL netBarrierPass(void *net, s32 x);
void startPlayBegin(RaceObject *starter);
s32 startPlayGetLevel(RaceObject *starter);
void spriteSetFlags(RaceSprite *sprite, s32 flags);
RaceSprite *spriteListAddText(RaceSprites *self, const u16 *text, s32 font, s32 screen);
void textSpriteCentreAt(RaceSprite *self, s32 x, s32 y);
void musicStart(s16 tune, u8 volume, s32 x);
s32 trackOfScene(s32 track);
void musicFadeTracks(u16 channels, s32 volume, s32 frames);
s32 fxClamp(s32 x, s32 low, s32 high);
s32 progressGetBalloons(void *save);
s32 soundGetVolumeFrom(fx32 volume, const Vec *pos, void *view);
void racerStartGhostBoost(RaceRacer *racer, fx32 boost);
void playTimeStart(void *stats, s32 which);
BOOL gameSceneIsFading(Race *self);
fx32 fxStep(fx32 x, fx32 to, fx32 step);
void objectKill(RaceObject *self);
void wishGateShowOnMap(RaceObject *self);
void pauseMenuSetFade(RaceObject *self, fx32 level, fx32 speed, s32 on);
s32 trackGetName(s32 track);
BrokenText *gameTextInit(BrokenText *self, const u16 *text);
void gameTextDestroy(BrokenText *self);
void gameTextWrap(BrokenText *self, s32 width, s32 font);
s32 trophyGetCup(void);
s32 trophyGetRound(void);
void textCopy(const u16 *text, u16 *to);
void textAppend(const u16 *text, u16 *to, u32 size);
s32 textWidth(const u16 *text, s32 font);
s32 randomBetween(Random *random, s32 low, s32 high);
s32 soundPlay(s16 sound, s32 volume, s32 priority, s32 pitch, u16 pan, s32 a, s32 b, s32 c);

void raceIntroMakeTitles(RaceIntro *self);
void raceIntroUpdateSounds(RaceIntro *self);

static inline void introRemoveTitles(RaceIntro *self)
{
    if (self->title) {
        self->title->destroy();
        self->title = NULL;
    }
    if (self->cupTitle) {
        self->cupTitle->destroy();
        self->cupTitle = NULL;
    }
    if (self->cupPlace) {
        self->cupPlace->destroy();
        self->cupPlace = NULL;
    }
}

static inline RaceRacer *introGetRacer(u32 i) { return gRacers[i]; }

/* @implements ov0:020E573C ds raceIntroInit */
RaceIntro *raceIntroInit(RaceIntro *self)
{
    self->keys.prev = NULL;
    self->keys.next = NULL;
    self->keys.pressed = 0;
    self->keys.held = 0;
    self->keys.mask = 0x2FFF;
    self->keys.mask = 0x3FB;
    padAddUser(gPad, &self->keys, 6);
    self->state = INTRO_FLIGHT;
    self->lastState = 0;
    for (u32 i = 0; i < 4; i++)
        self->engines[i] = -1;
    self->horn = -1;
    self->crowd = -1;
    self->title = NULL;
    self->cupTitle = NULL;
    self->cupPlace = NULL;
    self->started = 1;
    return self;
}

/* @implements ov0:020E57A8 ds raceIntroDestroy */
RaceIntro *raceIntroDestroy(RaceIntro *self)
{
    if (padHasUser(gPad, &self->keys))
        padRemoveUser(gPad, &self->keys);
    self->state = INTRO_DONE;
    raceIntroUpdateSounds(self);
    if (self->getReady) {
        self->getReady->destroy();
        self->getReady = NULL;
    }
    if (self->flight) {
        gRacers[playersGetLocal()]->takeCamera(1);
        self->flight = NULL;
    }
    introRemoveTitles(self);
    return self;
}

/* @implements ov0:020E5838 ds raceIntroUpdate
   one frame of the state it is in; TRUE when all is over */
BOOL raceIntroUpdate(RaceIntro *self, Race *race)
{
    raceIntroUpdateSounds(self);
    if (self->state == INTRO_DONE)
        return TRUE;
    BOOL fresh = FALSE;
    if (self->state != self->lastState) {
        self->lastState = self->state;
        self->count = 0;
        self->since = gTime;
        fresh = TRUE;
    }
    switch (self->state) {
    case INTRO_FLIGHT: {
        if (fresh) {
            raceTellRacers(race, 1);
            s32 local = playersGetLocal();
            switch (gVehicle) {
            case 0: self->starter = 0x101; break;
            case 1: self->starter = 0x103; break;
            case 2: self->starter = 0x102; break;
            }
            gameSceneSetFade(race, 1, -16, 1);
            heapNameNext(0x7B);
            objectListMakeOwn(gObjects, self->starter, 4, 0, 0, 0);
            gameSceneFadeTo(race, 1, -8, 1);
            if (gTajRace || sceneIsTajRace(gLevel)) {
                self->started = 0;
                self->state = INTRO_BEHIND;
                break;
            }
            FlightCamera *flight = (FlightCamera *) objectNewTagged(sizeof(FlightCamera), 0x18);
            if (flight)
                flight = pathObjectCameraInit(flight, 200, 15, 0x1C3, gSetups, gRacers[local]);
            self->flight = flight;
            cameraControlChange(gCameras, self->flight, 0, 0, 6);
            ((FlightCamera *) self->flight)->speed = 0x1C3;
            if (gTrophyRace)
                raceIntroMakeTitles(self);
        }
        padReadUser(gPad, &self->keys);
        BOOL skip = TRUE;
        if (!(self->keys.pressed & 1) && (freezeIsOn() || !touchIsPressed()))
            skip = FALSE;
        if (pathCameraGetPart(self->flight) > 0xF5C) {
            self->state = INTRO_BEHIND;
            break;
        }
        if (!skip || gTajRace)
            break;
        self->state = playersAreMany() ? INTRO_WAIT : INTRO_COUNTDOWN;
        if (gTrophyRace)
            introRemoveTitles(self);
        gRacers[playersGetLocal()]->takeCamera(0);
        self->flight = NULL;
        break;
    }
    case INTRO_BEHIND: {
        if (fresh) {
            if (gTrophyRace)
                introRemoveTitles(self);
            if (self->flight) {
                raceTellRacers(race, 1);
                gRacers[playersGetLocal()]->takeCamera(self->started);
                self->flight = NULL;
            }
        }
        BOOL go = FALSE;
        BOOL skip = TRUE;
        if (!(PAD_Read() & 1) && !(freezeIsOn() && touchIsPressed()))
            skip = FALSE;
        if (skip && !gTajRace)
            go = TRUE;
        if (self->count >= 49) {
            self->state = playersAreMany() ? INTRO_WAIT : INTRO_COUNTDOWN;
        } else if (go) {
            self->state = playersAreMany() ? INTRO_WAIT : INTRO_COUNTDOWN;
            gRacers[playersGetLocal()]->takeCamera(0);
            self->flight = NULL;
        }
        self->count++;
        break;
    }
    case INTRO_WAIT:
        if (fresh) {
            if (playersAreMany())
                netBarrierArrive(gNet);
            self->waitFrames = 0;
        }
        if (self->waitFrames != -1 && ++self->waitFrames > 30) {
            hudSend(0x13, 3, 0);
            self->waitFrames = -1;
        }
        if (!playersAreMany() || !netBarrierPass(gNet, 1))
            break;
        hudSend(0x13, 4, 0);
        self->state = INTRO_COUNTDOWN;
        break;
    case INTRO_COUNTDOWN: {
        RaceObject *starter = objectListFindKind(gObjects, self->starter);
        if (fresh) {
            self->boost = 0;
            self->count = 0;
            startPlayBegin(starter);
        }
        if (self->count >= 85 && self->count < 95)
            self->boost += startPlayGetLevel(starter);
        if (self->count >= 20 && self->getReady == NULL && !freezeHas(4)) {
            self->getReady = spriteListAddAt(gSprites, 0x8F6, 0x901, 120, 96, 0);
            spriteSetFlags(self->getReady, 4);
            soundPlaySimple(0x64, 0x1000, 4, 0);
        }
        if (self->count >= GO_AT && !freezeHas(4)) {
            self->getReady->destroy();
            self->getReady = spriteListAddAt(gSprites, 0x8F7, 0x902, 120, 96, 0);
            spriteSetFlags(self->getReady, 4);
            hudSend(0x08, 3, 0);
            hudSend(0x0A, 3, 0);
            hudSend(0x0D, 3, 0);
            hudSend(0x09, 3, 0);
            if (gCoinRace)
                hudSend(0x0F, 3, 0);
            soundPlaySimple(0x63, 0x1000, 4, 0);
            musicStart(race->level->music, gameOptions.musicVolume, 0);
            if (trackOfScene(gLevel) == 14) {
                musicFadeTracks(0xFFFF, 0, 0);
                musicFadeTracks(0x3EB, 0x7F, 0);
            }
            padRemoveUser(gPad, &self->keys);
            self->boost = FX_MUL(self->boost, 0x19A);
            self->boost = fxClamp(self->boost, 0, FX_ONE);
            fx32 share = FX_Div(progressGetBalloons(gameProgress), 47);
            fx32 least;
            for (s32 i = 0; i < RACERS; i++) {
                RaceRacer *racer = introGetRacer(i);
                if (i == playersGetLocal()) {
                    if (self->boost != 0) {
                        s32 sound = 0x2E;
                        if (self->boost > 0xE66)
                            sound = 0x38;
                        soundPlaySimple(sound, soundGetVolumeFrom(FX_ONE, &racer->pos, gCameras->view), 3, 0);
                        racerStartGhostBoost(racer, self->boost);
                    }
                } else if (gameChoices[i].control == CONTROL_COMPUTER) {
                    fx32 chance, more, range;
                    if (racer->place < 4) {
                        more = 0x333;
                        range = more;
                        chance = 0xCCD;
                        least = chance;
                    } else {
                        range = 0x800;
                        chance = 0x666;
                        more = 0x334;
                        least = 0x800;
                    }
                    fx32 limit = FX_MulFunc(more, share);
                    limit += chance;
                    if ((s32) randomBelow(&gRandom, FX_ONE) < limit) {
                        fx32 boost = 0;
                        if (range != 0)
                            boost = randomBelow(&gRandom, range);
                        boost += least;
                        if (sceneIsTajRace(gLevel))
                            boost = 0;
                        racerStartGhostBoost(racer, boost);
                    }
                }
            }
            raceTellRacers(race, 3);
            raceClockStart(&race->clock);
            playTimeStart(gPlayTime, 1);
            self->state = INTRO_LEAVE;
        }
        self->count++;
        break;
    }
    case INTRO_LEAVE:
        if (fresh) {
            gameSceneSetFadeStep(race, 0x333);
            BOOL flag = !freezeHas(2);
            gameSceneFadeTo(race, 1, -16, flag);
            self->count = 0;
        }
        if (self->getReady) {
            fx32 x = self->getReady->x;
            fx32 y = self->getReady->y;
            if (x == 300 << 12 && y == 96 << 12) {
                self->getReady->destroy();
                self->getReady = NULL;
            } else {
                x = fxStep(x, 300 << 12, 5 << 12);
                y = fxStep(y, 96 << 12, 5 << 12);
                self->getReady->moveTo(x, y);
            }
        }
        if (self->count == 0) {
            if (gameSceneIsFading(race))
                break;
            objectKill(objectListFindKind(gObjects, self->starter));
            self->count++;
        } else if (self->count == 1) {
            if (playersAreMany() || gOverInternet || sceneIsTajRace(gLevel))
                raceSetView(race, VIEW_FACES);
            else
                raceSetView(race, VIEW_COURSE);
            self->count++;
        } else if (self->count == 2) {
            if (sceneIsTajRace(gLevel)) {
                GXS_SetVisiblePlane(0x1E);
                RaceObject *map = objectListFindKind(gObjects, 0x15E);
                if (map)
                    wishGateShowOnMap(map);
            } else {
                GXS_SetVisiblePlane(0x14);
            }
            if (freezeHas(2)) {
                gameSceneSetFadeStep(race, 0x333);
                gameSceneFadeTo(race, 1, -10, 0);
                pauseMenuSetFade(objectListFindKind(race->hudObjects, PLACE_COUNTDOWN), 0, 0x333, 1);
            } else {
                gameSceneSetFadeStep(race, 0x333);
                gameSceneFadeTo(race, 1, 0, 1);
            }
            race->viewFade = FADE_IN;
            self->count++;
        } else if (self->getReady == NULL && !gameSceneIsFading(race)) {
            self->state = INTRO_DONE;
        }
        break;
    }
    return FALSE;
}

/* @implements ov0:020E6094 ds raceIntroMakeTitles
   in a cup: the course's name below, above it the cup's; and which race of which cup, on two lines when one is too short */
void raceIntroMakeTitles(RaceIntro *self)
{
    BrokenText *name = (BrokenText *) objectNew(sizeof(BrokenText));
    if (name)
        name = gameTextInit(name, textGet(trackGetName(gRaceTrack), 0));
    gameTextWrap(name, 236, 4);
    self->title = spriteListAddText(gSprites, name->chars, 0x204, 0);
    textSpriteCentreAt(self->title, 128, 150);
    if (name) {
        gameTextDestroy(name);
        objectFree(name);
    }
    self->cupTitle = spriteListAddText(gSprites, textGet(0xBC7, 0), 4, 0);
    textSpriteCentreAt(self->cupTitle, 128, 24);

    s32 cup;
    switch (trophyGetCup()) {
    case 0: cup = 0xEF3; break;
    case 1: cup = 0xEF4; break;
    case 2: cup = 0xEF5; break;
    case 3: cup = 0xEF6; break;
    case 4: cup = 0xEF7; break;
    case 5: cup = 0x1043; break;
    default: cup = 0xEF3; break;
    }
    s32 race;
    switch (trophyGetRound()) {
    case 0: race = 0xEEF; break;
    case 1: race = 0xEF0; break;
    case 2: race = 0xEF1; break;
    case 3: race = 0xEF2; break;
    default: race = 0xEF2; break;
    }
    const u16 *cupText = textGet(cup, 0);
    const u16 *raceText = textGet(race, 0);
    u16 text[40];
    textCopy(cupText, text);
    textAppend((const u16 *) L" ", text, sizeof(text));
    textAppend(raceText, text, sizeof(text));
    s32 y = 0;
    if (textWidth(text, 2) > 240) {
        textCopy(cupText, text);
        textAppend((const u16 *) L"\n", text, sizeof(text));
        textAppend(raceText, text, sizeof(text));
        y = 6;
    }
    self->cupPlace = spriteListAddText(gSprites, text, 0x202, 0);
    textSpriteCentreAt(self->cupPlace, 128, y + 48);
}

/* @implements ov0:020E6230 ds raceIntroUpdateSounds
   the crowd, and before the start of cars four engines that run and now and then a horn; all fade once the race is on */
void raceIntroUpdateSounds(RaceIntro *self)
{
    if (self->state == INTRO_LEAVE || self->state == INTRO_DONE) {
        if (gVehicle == 0) {
            for (u32 i = 0; i < 4; i++) {
                if (self->engines[i] != -1) {
                    self->engineVolumes[i] = fxStep(self->engineVolumes[i], 0, 0x3000);
                    if (self->engineVolumes[i] == 0 || self->state == INTRO_DONE) {
                        soundStop(self->engines[i]);
                        self->engines[i] = -1;
                    } else {
                        soundSetVolume(self->engines[i], FX_MulFunc(self->engineVolumes[i] & ~0xFFF, 0x20));
                    }
                }
            }
        }
        if (self->crowd != -1) {
            self->crowdVolume = fxStep(self->crowdVolume, 0, 0x3000);
            if (self->crowdVolume == 0 || self->state == INTRO_DONE) {
                soundStop(self->crowd);
                self->crowd = -1;
            } else {
                soundSetVolume(self->crowd, FX_MulFunc(self->crowdVolume & ~0xFFF, 0x20));
            }
        }
        return;
    }
    if (!self->soundsOn) {
        self->crowd = soundPlaySimple(0xCD, 0x469, 3, 1);
        if (gVehicle == 0) {
            for (u32 i = 0; i < 4; i++) {
                s32 volume = randomBetween(&gRandom, 40, 50);
                s32 pitch = randomBetween(&gRandom, -0x100, 0x100);
                s32 pan = (s32) i * 42;
                s32 offset = randomBelow(&gRandom, 16);
                if (i == 3)
                    offset = -offset;
                else if (i != 0)
                    offset -= 8;
                pan += offset;
                self->engines[i] = soundPlay(0x12, FX_MulFunc(volume << 12, 0x20), 3, pitch, pan, FX_ONE, 0, 0);
                self->engineVolumes[i] = volume << 12;
                self->hornWait = 0;
            }
        }
        self->soundsOn = 1;
    }
    if (gVehicle == 0) {
        if (self->hornWait) {
            self->hornWait--;
        } else {
            self->hornWait = randomBetween(&gRandom, 20, 35);
            s32 volume = FX_MulFunc(randomBetween(&gRandom, 25, 40) << 12, 0x20);
            s32 pitch = randomBetween(&gRandom, 0x400, 0x400);
            s32 pan = randomBetween(&gRandom, 8, 120);
            self->horn = soundPlay(0x14, volume, 3, pitch, pan, FX_ONE, 0, 0);
        }
    }
}

}
