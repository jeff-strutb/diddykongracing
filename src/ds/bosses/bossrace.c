/* bossrace.c: the race against a boss: how far the boss has come, the start with its signs and the boost of a well timed
   shout, the sign at the end, and what is loaded for it all. */
/* @flags -lang c++ -Cpp_exceptions off -RTTI off */
#include "ds.h"
#include "nitro.h"
#include "bossrace.h"

extern "C" {

#define REG_KEYINPUT (*(volatile u16 *) 0x4000130)
#define REG_POWCNT1 (*(volatile u16 *) 0x4000304)
#define REG_DISPCNT_SUB (*(volatile u32 *) 0x4001000)
#define KEYS_XY (*(volatile u16 *) 0x27FFFA8)

extern const void *const vtNodeTable[];
extern const void *const vtBossRace[];
extern const void *const vtBossRaceFiles[];
extern s32 gRaceKind;                                  /* the way to play: 3 against others */
extern s32 gNextScene;                                  /* the level to load */
extern u8 gameOptions;                                   /* the way of blending the sky */
extern struct { u8 pad0[0x24]; s32 character; u8 pad28[0x20]; } gameChoices[8];    /* what each player has chosen */
extern void **gCameras;                               /* the cameras, the present one first */
extern u32 gTime;                                  /* the time in frames */
extern void *gSprites;                                /* the sprites */
extern void *gObjects;                                /* the objects of the track */
extern void *gSetups;
extern s32 gLevel;                                  /* the level */
extern s32 gVehicle;                                  /* the vehicle */
extern void *gCoursePath;                                /* the path of the course */
extern Racer *gRacers[8];
extern u8 gPad[];

s32 playersGetLocal(void);
fx32 fxStep(fx32 v, fx32 to, fx32 part);
void drawSetMirrored(s32 mirror);
void trackPartsDestroy(void *track);
void cameraControlDrop(void *cameras);
void cameraControlDestroy(void *self);
void cameraControlDropCamera(void *cameras, void *camera);
void cameraControlChange(void *cameras, void *camera, s32 slow, s32 frames, s32 how);
fx32 pathCameraGetPart(IntroCamera *self);
IntroCamera *pathObjectCameraInit(void *self, s32 a, s32 b, s32 path, void *paths, Racer *racer);
void assetListAdd(void *self, s32 file, s32 on);
void assetListRemove(void *self, s32 file, s32 on);
void assetListBuild(void *self);
void objectKill(void *object);
void spawnerDestroy(void *self);
void objectListDestroy(void *self);
void *objectListMakeOwn(void *objects, s32 kind, s32 flags, fx32 x, fx32 y, fx32 z);
void objectListEmpty(void *self);
void *objectListFindKind(void *objects, s32 kind);
s32 fxClamp(s32 v, s32 low, s32 high);
void spriteSetFlags(Sprite *self, s32 flags);
void spriteListDestroy(void *self);
void spriteListRemoveAll(void *self, s32 all);
Sprite *spriteListAddAt(void *sprites, s32 frame, s32 palette, s32 x, s32 y, s32 screen);
void objListsEnd(void);
BOOL touchIsPressed(void);
void vramEnd(void);
void padRemoveUser(void *self, void *of);
void mainSceneDestroy(void *self);
void triggerSetDestroy(void *self);
void musicInit(s32 a);
void musicPlay(s32 sky, s32 blend, s32 at, s32 frames);
void musicSetVolume(s32 blend, s32 frames);
void musicSetTempo(fx32 volume);
s32 soundPlaySimple(s16 id, fx32 volume, s32 group, s32 pan);
fx32 soundGetVolumeFrom(fx32 volume, Vec *from, void *camera);
void waterPlacesDestroy(void *self);
void heapNameNext(s32 tag);
void *objectNew(u32 size);
void objectFree(void *p);
void startPlayBegin(void *crowd);
s32 startPlayGetLevel(void *crowd);
void racerStartBoost(Racer *self, s32 boost);
void racerStartGhostBoost(Racer *self, fx32 push);
void racerSetControl(Racer *self, s32 a);
BOOL freezeHas(s32 what);
void gameSceneDestroyBase(void *self);
void gameSceneFadeTo(BossRace *self, s32 screen, s32 to, s32 how);
BOOL gameSceneIsFading(BossRace *self);
void gameSceneSetFadeStep(BossRace *self, fx32 speed);
void racerFilesAdd(void *self, s32 character, s32 vehicles, s32 how);
void racerFilesAddShared(void *self, s32 vehicles);
void racerFilesEnd(void *self);
void pauseMenuSetFade(void *object, s32 a, fx32 speed, s32 b);
void coursePathDestroy(void *self);
s32 coursePathSide(void *path, s32 node, Vec *at);
s32 coursePathNext(void *path, s32 node);
fx32 coursePathDistance(void *path, Vec *at, s32 node);
void hudRemove(void);
void hudSend(s32 part, s32 how, s32 value);
void hudPlace(s32 part, s32 x, s32 y);
void mapDestroy(void *self);
void bossRaceStartEffects(BossRace *self);
void bossRaceBlank(BossRace *self, BOOL top, BOOL bottom);
void bossRaceSetPlayerControl(BossRace *self, s32 how);
void bossRaceSetTimer(BossRace *self, s32 on);
void bossRaceShowHud(BossRace *self, s32 parts);
void bossRaceHideHud(BossOutro *self, s32 parts);

BossIntro *bossIntroDestroy(BossIntro *self);
BossOutro *bossOutroDestroy(BossOutro *self);
NodeTable *nodeTableDestroy(NodeTable *self);
BossList *nodeListInit(BossList *self);
BossList *nodeListDestroy(BossList *self);
void nodeListClear(BossList *self);
void nodeListRemove(BossList *self, BossNode *node);
void nodeList2Clear(BossList2 *self);
void nodeList2Remove(BossList2 *self, BossNode2 *node);
void bossTell(Boss *self, s32 what);

static inline u16 keysHeld(void)
{
    return ((REG_KEYINPUT | KEYS_XY) ^ 0x2FFF) & 0x2FFF;
}

/* @implements ov3:020E3CDC ds bossRaceTrackBoss
   the next point of the course the boss makes for, its laps with their times, and its head on the bar of the course */
void bossRaceTrackBoss(BossRace *self)
{
    s32 node = self->boss->node;
    s32 next = coursePathNext(gCoursePath, node);
    s32 side = coursePathSide(gCoursePath, next, &self->boss->pos);
    fx32 way;

    coursePathSide(gCoursePath, node, &self->boss->pos);
    if (side != 1) {
        self->boss->node = next;
        if (next == 0 || next == self->lastNode) {
            s32 now, last;

            if (self->boss->lap < self->laps + 1) {
                self->boss->lap++;
            }
            last = self->boss->lap - 2;
            now = self->boss->lap - 1;
            if (last >= 0) {
                self->boss->lapTimes[last] = gTime - self->startTime - self->boss->lapTimes[last];
            }
            if (now < self->laps) {
                self->boss->lapTimes[now] = gTime - self->startTime;
            }
        }
    }
    way = coursePathDistance(&self->path, &self->boss->pos, self->boss->node);
    self->boss->lapPart = FX_Div(way > self->lapLength ? self->lapLength : way, self->lapLength);
    self->boss->progress = self->boss->lapPart + (self->boss->lap << 12);
    if (self->boss->progress > self->boss->best) {
        self->boss->best = self->boss->progress;
    }
    self->bar.place(self->boss->barIcon,
                    fxClamp(FX_MulFunc(self->boss->best - 0x1000, self->lapShare), 0, 0x1000));
}

/* @implements ov3:020E3E28 ds bossRaceDestroy */
BossRace *bossRaceDestroy(BossRace *self)
{
    BossIntro *intro;
    BossOutro *outro;
    void *p;

    self->vt = vtBossRace;
    intro = self->intro;
    if (intro != NULL) {
        if (intro != NULL) {
            bossIntroDestroy(intro);
            objectFree(intro);
        }
        self->intro = NULL;
    }
    outro = self->outro;
    if (outro != NULL) {
        if (outro != NULL) {
            bossOutroDestroy(outro);
            objectFree(outro);
        }
        self->outro = NULL;
    }
    hudRemove();
    padRemoveUser(gPad, &self->keys);
    objectListEmpty(&self->objects28);
    objectListEmpty(&self->objects74);
    cameraControlDrop(gCameras);
    p = self->track;
    if (p != NULL) {
        trackPartsDestroy(p);
        objectFree(p);
    }
    objectListEmpty(&self->objects74);
    spriteListRemoveAll(&self->sprites5B4, 1);
    if (self->control != NULL) {
        objectKill(self->control);
        self->control = NULL;
    }
    p = self->map;
    if (p != NULL) {
        if (p != NULL) {
            mapDestroy(p);
            objectFree(p);
        }
        self->map = NULL;
    }
    objListsEnd();
    vramEnd();
    musicInit(0);
    REG_POWCNT1 |= 0x8000;
    drawSetMirrored(0);
    coursePathDestroy(&self->path);
    triggerSetDestroy(&self->triggers);
    waterPlacesDestroy(&self->waterPlaces);
    cameraControlDestroy(&self->cameras);
    spriteListDestroy(&self->sprites5B4);
    mainSceneDestroy(&self->scene);
    nodeList2Clear(&self->colliders);
    spawnerDestroy(&self->places);
    nodeTableDestroy(&self->nodes);
    objectListDestroy(&self->objects74);
    objectListDestroy(&self->objects28);
    gameSceneDestroyBase(self);
    return self;
}

/* @implements ov3:020E3FA0 ds bossRaceDelete */
BossRace *bossRaceDelete(BossRace *self)
{
    BossIntro *intro;
    BossOutro *outro;
    void *p;

    self->vt = vtBossRace;
    intro = self->intro;
    if (intro != NULL) {
        if (intro != NULL) {
            bossIntroDestroy(intro);
            objectFree(intro);
        }
        self->intro = NULL;
    }
    outro = self->outro;
    if (outro != NULL) {
        if (outro != NULL) {
            bossOutroDestroy(outro);
            objectFree(outro);
        }
        self->outro = NULL;
    }
    hudRemove();
    padRemoveUser(gPad, &self->keys);
    objectListEmpty(&self->objects28);
    objectListEmpty(&self->objects74);
    cameraControlDrop(gCameras);
    p = self->track;
    if (p != NULL) {
        trackPartsDestroy(p);
        objectFree(p);
    }
    objectListEmpty(&self->objects74);
    spriteListRemoveAll(&self->sprites5B4, 1);
    if (self->control != NULL) {
        objectKill(self->control);
        self->control = NULL;
    }
    p = self->map;
    if (p != NULL) {
        if (p != NULL) {
            mapDestroy(p);
            objectFree(p);
        }
        self->map = NULL;
    }
    objListsEnd();
    vramEnd();
    musicInit(0);
    REG_POWCNT1 |= 0x8000;
    drawSetMirrored(0);
    coursePathDestroy(&self->path);
    triggerSetDestroy(&self->triggers);
    waterPlacesDestroy(&self->waterPlaces);
    cameraControlDestroy(&self->cameras);
    spriteListDestroy(&self->sprites5B4);
    mainSceneDestroy(&self->scene);
    nodeList2Clear(&self->colliders);
    spawnerDestroy(&self->places);
    nodeTableDestroy(&self->nodes);
    objectListDestroy(&self->objects74);
    objectListDestroy(&self->objects28);
    gameSceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov3:020E4120 ds bossIntroInit */
BossIntro *bossIntroInit(BossIntro *self)
{
    self->falseStart = FALSE;
    self->boost = 0;
    self->lastState = 0;
    self->state = 1;
    return self;
}

/* @implements ov3:020E4134 ds bossIntroDestroy */
BossIntro *bossIntroDestroy(BossIntro *self)
{
    self->state = 5;
    if (self->sign != NULL) {
        self->sign->vt->destroy(self->sign);
        self->sign = NULL;
    }
    if (self->camera != NULL) {
        cameraControlChange(gCameras, self->raceCamera, 0, 0, 8);
        cameraControlDropCamera(gCameras, self->camera);
        self->camera = NULL;
    }
    return self;
}

/* @implements ov3:020E4180 ds bossIntroUpdate
   the start: 1 the camera flies along the course, 2 it stays before the boss, 3 READY and GO, 4 the sign flies off and the
   race's sound comes up, 5 over. A loud shout just before GO gives a push; in a race against others the boost comes from the
   moment the button goes down. */
BOOL bossIntroUpdate(BossIntro *self, BossRace *race)
{
    BOOL first;

    if (race->mode == 2) {
        race->bar.start();
    }
    if (self->state == 5) {
        return TRUE;
    }
    first = FALSE;
    if (self->state != self->lastState) {
        self->lastState = self->state;
        self->frames = 0;
        self->since = gTime;
        first = TRUE;
    }
    switch (self->state) {
    case 1:
        if (first) {
            IntroCamera *camera;

            bossRaceSetPlayerControl(race, 1);
            bossTell(race->boss, 1);
            if (race->mode != 2) {
                BOOL fromMenu;

                switch (gVehicle) {
                case 0:
                    self->music = 0x101;
                    break;
                case 1:
                    self->music = 0x103;
                    break;
                case 2:
                    self->music = 0x102;
                    break;
                }
                fromMenu = gRaceKind == 3 && gLevel == 0x85;
                bossRaceBlank(race, fromMenu, !fromMenu);
                heapNameNext(0x7B);
                objectListMakeOwn(gObjects, self->music, 4, 0, 0, 0);
                gameSceneFadeTo(race, 1, -8, 1);
            }
            heapNameNext(0x18);
            camera = (IntroCamera *) objectNew(0xD0);
            if (camera != NULL) {
                Racer *racer = gRacers[playersGetLocal()];

                camera = pathObjectCameraInit(camera, 0xA, 0xF, 0x1C3, gSetups, racer);
            }
            self->camera = camera;
            self->raceCamera = *gCameras;
            cameraControlChange(gCameras, self->camera, 0, 0, 0xE);
            self->camera->path = 0x1C3;
        }
        if (pathCameraGetPart(self->camera) >= 0x1000) {
            self->state = 2;
        } else if ((keysHeld() & 1) || touchIsPressed()) {
            self->state = 3;
            cameraControlChange(gCameras, self->raceCamera, 0, 0, 8);
            if (self->camera != NULL) {
                cameraControlDropCamera(gCameras, self->camera);
                self->camera = NULL;
            }
        }
        break;
    case 2:
        if (first && self->camera != NULL) {
            cameraControlChange(gCameras, self->raceCamera, 1, 0x52, 8);
            cameraControlDropCamera(gCameras, self->camera);
            self->camera = NULL;
        }
        if (self->frames >= 0x31) {
            self->state = 3;
        } else if ((keysHeld() & 1) || touchIsPressed()) {
            self->state = 3;
            if (self->raceCamera != NULL) {
                cameraControlChange(gCameras, self->raceCamera, 0, 0, 8);
            }
        }
        self->frames++;
        break;
    case 3: {
        u32 time = gTime - self->since;

        if (race->mode != 2) {
            void *crowd = objectListFindKind(gObjects, self->music);

            if (first) {
                self->level = 0;
                self->frames = 0;
                startPlayBegin(crowd);
            }
            if (time >= 0xAA && time < 0xBE) {
                self->level += startPlayGetLevel(crowd);
            }
        }
        if (time >= 0x28 && self->sign == NULL && !freezeHas(4)) {
            self->sign = spriteListAddAt(gSprites, 0x8F6, 0x901, 0x78, 0x60, 0);
            spriteSetFlags(self->sign, 4);
            if (race->control != NULL) {
                race->control->vt->show(race->control);
            }
            bossTell(race->boss, 2);
            soundPlaySimple(0x64, 0x1000, 4, 0);
        }
        if (gTime - self->since >= 0xC8 && !freezeHas(4)) {
            self->sign->vt->destroy(self->sign);
            self->sign = spriteListAddAt(gSprites, 0x8F7, 0x902, 0x78, 0x60, 0);
            spriteSetFlags(self->sign, 4);
            if (race->hud & 2) {
                hudSend(8, 3, 0);
            }
            if (race->hud & 8) {
                hudSend(0xA, 3, 0);
            }
            if (race->hud & 0x10) {
                hudSend(0xD, 3, 0);
            }
            if (race->hud & 4) {
                hudSend(9, 3, 0);
            }
            if (race->hud & 0x200) {
                hudSend(0x10, 3, 0);
            }
            soundPlaySimple(0x63, 0x1000, 4, 0);
            if (race->level->skyB != -1) {
                musicPlay(race->level->skyA, gameOptions, 0, 0xF);
            } else {
                musicSetVolume(gameOptions, 0x1E);
            }
            if (race->mode == 2 && self->boost != 0) {
                Racer *racer = gRacers[playersGetLocal()];

                racerStartBoost(racer, self->boost);
            }
            bossRaceSetPlayerControl(race, 3);
            bossTell(race->boss, 3);
            if (race->control != NULL) {
                race->control->vt->showHorn(race->control);
            }
            if (race->mode != 2) {
                Racer *racer;

                self->level = FX_MUL(self->level, 0xCD);
                self->level = fxClamp(self->level, 0, 0x1000);
                racer = gRacers[playersGetLocal()];
                if (self->level != 0) {
                    s32 sound = 0x2E;

                    if (self->level > 0xE66) {
                        sound = 0x38;
                    }
                    soundPlaySimple(sound, soundGetVolumeFrom(0x1000, &racer->pos, *gCameras), 3, 0);
                    racerStartGhostBoost(racer, self->level);
                }
            }
            self->state = 4;
        }
        if (race->mode == 2) {
            BOOL pressed = FALSE;
            MapObject *tapped;

            playersGetLocal();
            tapped = race->control->vt->takeTapped(race->control);
            if (tapped != NULL && (tapped->kind == 0xFD || tapped->kind == 0xFE || tapped->kind == 0x155)) {
                pressed = TRUE;
            }
            if (pressed && !self->falseStart && self->boost == 0) {
                u32 at = gTime - self->since;

                if (at >= 0x96 && at < 0xBE) {
                    self->boost = 11;
                    if (at >= 0xAA) {
                        self->boost = 12;
                    }
                } else {
                    self->falseStart = TRUE;
                }
            }
        }
        self->frames++;
        break;
    }
    case 4:
        if (first) {
            if (race->mode != 2) {
                gameSceneSetFadeStep(race, 0x333);
                gameSceneFadeTo(race, 1, -0x10, !freezeHas(2));
            }
            self->frames = 0;
            self->zoom = 0x800;
        }
        if (self->sign != NULL) {
            fx32 x = self->sign->x;
            fx32 y = self->sign->y;

            if (x == 0x12C000 && y == 0x60000) {
                self->sign->vt->destroy(self->sign);
                self->sign = NULL;
            } else {
                x = fxStep(x, 0x12C000, 0x5000);
                y = fxStep(y, 0x60000, 0x5000);
                self->sign->vt->moveTo(self->sign, x, y);
            }
        }
        self->zoom = fxStep(self->zoom, 0x1000, 0x333);
        musicSetTempo(self->zoom);
        if (race->mode != 2) {
            if (self->frames == 0) {
                if (!gameSceneIsFading(race)) {
                    objectKill(objectListFindKind(gObjects, self->music));
                    self->frames++;
                }
            } else if (self->frames == 1) {
                bossRaceStartEffects(race);
                self->frames++;
            } else if (self->frames == 2) {
                REG_DISPCNT_SUB = (REG_DISPCNT_SUB & ~0x1F00) | 0x1400;
                if (freezeHas(2)) {
                    gameSceneSetFadeStep(race, 0x333);
                    gameSceneFadeTo(race, 1, -0xA, 0);
                    pauseMenuSetFade(objectListFindKind(&race->objects28, 0xEC), 0, 0x333, 1);
                } else {
                    gameSceneSetFadeStep(race, 0x333);
                    gameSceneFadeTo(race, 1, 0, 1);
                }
                race->fade = 1;
                self->frames++;
            }
        } else {
            self->frames = 3;
        }
        if (self->sign == NULL && self->zoom == 0x1000 && self->frames == 3) {
            self->state = 5;
        }
        break;
    }
    return FALSE;
}

/* @implements ov3:020E482C ds bossOutroInit */
BossOutro *bossOutroInit(BossOutro *self)
{
    self->lastState = 0;
    self->state = 1;
    return self;
}

/* @implements ov3:020E4838 ds bossOutroDestroy */
BossOutro *bossOutroDestroy(BossOutro *self)
{
    if (self->sign != NULL) {
        self->sign->vt->destroy(self->sign);
        self->sign = NULL;
    }
    return self;
}

/* @implements ov3:020E4850 ds bossOutroUpdate
   the end: the sign for a lost race, or the last lap counted up for one that was won */
BOOL bossOutroUpdate(BossOutro *self, BossRace *race)
{
    s32 end;

    if (self->state == 3) {
        return TRUE;
    }
    if (self->state != self->lastState) {
        self->lastState = self->state;
        self->frames = 0;
        bossRaceSetTimer(race, 0);
        musicPlay(race->level->skyEnd, gameOptions, 0, 0x1E);
        if (race->result == 1) {
            bossRaceShowHud(race, 0x10);
            hudSend(0xD, 0, gRacers[playersGetLocal()]->lapsDone + 1);
            soundPlaySimple(0x68, 0x1000, 0, 0);
            gRacers[playersGetLocal()]->lap = 4;
            race->hud &= ~0x10;
        } else {
            if (self->sign != NULL) {
                self->sign->vt->destroy(self->sign);
            }
            self->sign = spriteListAddAt(gSprites, 0xB80, 0xB81, 0x78, 0x60, 0);
            spriteSetFlags(self->sign, 4);
        }
        bossRaceHideHud(self, race->hud);
    }
    if (race->result == 1) {
        u16 y;

        end = 0x96;
        y = self->frames + 0xE;
        if (y >= 0x4C) {
            y = 0x4C;
        }
        hudPlace(0xD, 0x6E, y);
    } else {
        end = 0x64;
    }
    if (self->frames >= end || (self->frames >= 0x32 && (keysHeld() & 1))) {
        self->state = 3;
    }
    self->frames++;
    return FALSE;
}

/* @implements ov3:020E4984 ds bossLevelVehicle
   car, hovercraft or plane */
s32 bossLevelVehicle(s32 level)
{
    switch (level) {
    case 0x84:
        return 0;
    case 0x87:
    case 0x89:
        return 2;
    case 0x85:
    case 0x86:
        return 1;
    case 0x88:
        if (gRaceKind == 3) {
            return 1;
        }
        return 0;
    }
    return 0;
}

/* @implements ov3:020E49C8 ds nodeTableInit */
NodeTable *nodeTableInit(NodeTable *self)
{
    self->vt = vtNodeTable;
    __cxa_vec_ctor(self->lists, 64, sizeof(BossList), (NitroCtor) nodeListInit, (NitroDtor) nodeListDestroy);
    self->size = 64;
    return self;
}

/* @implements ov3:020E49FC ds nodeTableDestroy */
NodeTable *nodeTableDestroy(NodeTable *self)
{
    __cxa_vec_cleanup(self->lists, 64, sizeof(BossList), (NitroDtor) nodeListDestroy);
    return self;
}

/* @implements ov3:020E4A14 ds nodeListInit */
BossList *nodeListInit(BossList *self)
{
    self->head = NULL;
    self->tail = NULL;
    return self;
}

/* @implements ov3:020E4A1C ds nodeListDestroy */
BossList *nodeListDestroy(BossList *self)
{
    nodeListClear(self);
    return self;
}

/* @implements ov3:020E4A28 ds nodeListClear */
void nodeListClear(BossList *self)
{
    while (self->head != NULL) {
        nodeListRemove(self, self->head);
    }
}

/* @implements ov3:020E4A40 ds nodeList2Clear */
void nodeList2Clear(BossList2 *self)
{
    while (self->head != NULL) {
        nodeList2Remove(self, self->head);
    }
}

/* @implements ov3:020E4A58 ds nodeTableSlot
   the list a key belongs to; the size is a power of two */
s32 nodeTableSlot(NodeTable *self, s32 key)
{
    return (self->size - 1) & key;
}

/* @implements ov3:020E4A64 ds nodeListRemove */
void nodeListRemove(BossList *self, BossNode *node)
{
    if (self->head == self->tail) {
        self->head = NULL;
        self->tail = NULL;
    } else if (self->head == node) {
        self->head = node->next;
    } else if (self->tail == node) {
        self->tail = self->head;
        while (self->tail->next != node) {
            self->tail = self->tail->next;
        }
        self->tail->next = NULL;
    } else {
        BossNode *at = self->head;

        while (at->next != node) {
            at = at->next;
        }
        at->next = node->next;
    }
    node->next = NULL;
}

/* @implements ov3:020E4AB4 ds nodeList2Remove */
void nodeList2Remove(BossList2 *self, BossNode2 *node)
{
    if (self->head == self->tail) {
        self->head = NULL;
        self->tail = NULL;
    } else if (self->head == node) {
        self->head = node->next;
        self->head->prev = NULL;
    } else if (self->tail == node) {
        BossNode2 *prev = node->prev;

        self->tail = prev;
        prev->next = NULL;
    } else {
        BossNode2 *prev = node->prev;
        BossNode2 *next = node->next;

        prev->next = next;
        next->prev = prev;
    }
    node->next = NULL;
    node->prev = NULL;
    self->count--;
}

typedef struct { const void *vt; } BossRaceFiles;

/* @implements ov3:020E4AF8 ds bossRaceFilesInit */
BossRaceFiles *bossRaceFilesInit(BossRaceFiles *self)
{
    self->vt = vtBossRaceFiles;
    assetListBuild(self);
    return self;
}

/* @implements ov3:020E4B0C ds bossRaceIsPlayer
   the character this machine plays */
BOOL bossRaceIsPlayer(BossRaceFiles *self, s32 character)
{
    if (character == gameChoices[playersGetLocal()].character) {
        return TRUE;
    }
    return FALSE;
}

/* @implements ov3:020E4B2C ds bossRaceFilesLoad
   the files of the level: everything is asked for but what belongs to the two other vehicles */
void bossRaceFilesLoad(BossRaceFiles *self)
{
    s32 others;

    gVehicle = bossLevelVehicle(gNextScene);
    others = ~(1 << gVehicle) & 7;
    racerFilesAddShared(self, others);
    for (s32 i = 0; i < 13; i++) {
        if (bossRaceIsPlayer(self, i)) {
            racerFilesAdd(self, i, others, 1);
        } else {
            racerFilesAdd(self, i, 7, 0);
        }
    }
    if (gNextScene == 0x88 || gNextScene == 0x89) {
        assetListRemove(self, 0x1445, 0);
        assetListRemove(self, 0x11BE, 0);
        assetListRemove(self, 0xFA, 1);
        assetListRemove(self, 0xFB, 1);
        assetListRemove(self, 0xFC, 1);
        assetListRemove(self, 0xF7, 1);
        assetListRemove(self, 0xF8, 1);
        assetListRemove(self, 0xF9, 1);
    }
    if (others & 1) {
        assetListAdd(self, 0x3E9, 0);
        assetListAdd(self, 0x3E8, 0);
        assetListAdd(self, 0x3F5, 0);
        assetListAdd(self, 0x3F5, 0);
    }
    if (others & 2) {
        assetListAdd(self, 0x4DA, 0);
        assetListAdd(self, 0x4D9, 0);
        assetListAdd(self, 0x422, 0);
        assetListAdd(self, 0x41F, 0);
        assetListAdd(self, 0x420, 0);
        assetListAdd(self, 0x421, 0);
    }
    if (others & 4) {
        assetListAdd(self, 0x442, 0);
        assetListAdd(self, 0x441, 0);
    }
    if ((others & 4) && (others & 1)) {
        assetListAdd(self, 0x4D1, 0);
        assetListAdd(self, 0x4D5, 0);
        assetListAdd(self, 0x4D6, 0);
        assetListAdd(self, 0x4D7, 0);
    }
    assetListRemove(self, 0xBA1, 0);
    assetListRemove(self, 0x7ED, 0);
    assetListRemove(self, 0xBA2, 0);
    assetListRemove(self, 0x7FC, 0);
    racerFilesEnd(self);
}

}
