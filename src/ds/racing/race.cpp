/* race.cpp: the mode of the game that is a race. It loads the course, places the racers, and then goes through three
   states: the intro, the race itself, the end with the way to the next mode. Each frame moves the objects and draws the
   picture; while a menu lies over the race only the picture is drawn. */
#include "ds.h"
#include "nitro.h"
#include "race.h"

extern "C" {

extern u8 vtRace[], vtCourseBar[], vtCourseBarBase[];
extern const s32 raceGroundedKinds[5];
/* the states a race is compared with or put into, one constant for each place that names one */
extern const RaceState raceStateIsEnd1, raceToEnd, raceToRacing, raceToIntro, raceStateIsEnd2;
const RaceState raceToIntro = &Race::stateIntro;
const RaceState raceToRacing = &Race::stateRacing;
const RaceState raceToEnd = &Race::stateEnd;
const RaceState raceStateIsEnd1 = &Race::stateEnd;
const RaceState raceStateIsEnd2 = &Race::stateEnd;

void gameSceneInit(Race *self);
void gameSceneDestroyBase(Race *self);
void objectListInit(void *objects);
void objectListDestroy(void *objects);
void objectListEmpty(void *objects);
void objectListUpdate(void *objects, void *placements);
void mainSceneInit(RaceTrack *self);
void mainSceneDestroy(RaceTrack *self);
void colliderListInit(void *self);
void nodeChainClear(void *self);
void triggerSetInit(void *self);
void triggerSetDestroy(void *self);
void triggerSetDeleteZones(void *self);
void triggerSetUpdate(void *self);
void coursePathInit(void *self);
void coursePathDestroy(void *self);
void coursePathMake(void *self, Placements *placements);
void cameraControlInit(void *self);
void cameraControlDestroy(void *self);
void cameraControlDrop(void *self);
void netRaceInit(void *self);
void netRaceDestroy(void *self);
void netRaceOpen(void *self);
void netRaceRun(void *self);
void spawnerInit(Placements *self);
void spawnerDestroy(Placements *self);
void spawnerSetFile(Placements *self, void *file);
void spawnerWakeNear(Placements *self, void *objects);
void spawnerSleepFar(Placements *self);
void spawnerWakeGroup(Placements *self, void *objects, s32 set);
Placement *spawnerFindFirst(Placements *self, s32 kind);
Placement *spawnerFindNext(Placements *self);
RaceLevel *sceneGetData(s32 track);
void gameSceneFadeInMain(Race *self, s32 on);
void gameSceneFadeInSub(Race *self, s32 on);
BOOL gameSceneIsFading(Race *self);
BOOL gameSceneIsWiping(Race *self);
void gameSceneFade(Race *self);
void gameModeBeginPicture(Race *self);
void vramInit(void);
void vramEnd(void);
void vramSetBanks(s32 kind, s32 size);
void vramMakeHeap(s32 kind, s32 count);
void objListsInit(s32 x);
void objListsEnd(void);
void drawSetMirrored(s32 x);
void *heapMakeInPlain(void *start, s32 size);
void gameSetCourse(RaceTrack *track);
void gameSetBodies(void *colliders);
void wishTrackMake(void *file, void *course);
void wishTrackFree(void *course);
void waterPlacesMake(void *self, Placements *placements);
void waterPlacesDestroy(void *self);
void *trackInit(void *self, RaceTrack *track, void *file, s16 file2, void *x);
void trackScrollUpdate(void *ground);
void trackPartsDestroy(void *ground);
void trackPartsSetFog(void *ground, void *x);
u32 sceneGetClearColour(s32 track);
void savingSignUpdate(void *self, s32 x);
void touchInit(void);
TouchView *mapInit(TouchView *self);
TouchView *mapDestroy(TouchView *self);
void mapStart(TouchView *self, s16 file, void *course, s16 file2, s32 a, Placements *placements);
void mapSetWhich(TouchView *self, s32 view);
void mapShow(TouchView *self);
void mapUpdateBackground(TouchView *self);
void mapForgetSprites(TouchView *self);
void mapShowMarkers(TouchView *self, s32 on);
void mapUpdate(TouchView *self);
void mapChoose(s32 view);
void trapsClear(void);
void trapsUpdate(void);
void soundEffectsInit(void);
s32 voiceGetSound(s32 which);
void soundSetSample(void *file, s32 group, s32 x);
void musicAddZones(void *self, Placements *placements, s32 a, s32 b);
s32 progressGetCoins(void *save);
void progressSetCoins(void *save, s32 coins);
bool progressHasKey(void *save, s32 world);
s32 sceneGetWorld(s32 level);
s32 trackOfScene(s32 track);
s32 trackGetWorld(s32 course);
void racerShowGhostName(RaceRacer *racer, s32 number);
void gameFindName(s32 number);
void netMessagesReceive(void *net);
void netBarrierSet(void *net, s32 x);
void netMessagesListen(void *net, s32 a, void (*receive)(Race *, u8 *), Race *race);
void netMessagesUnlisten(void *net, s32 a, void (*receive)(Race *, u8 *));
void touchRead(s32 a, s32 b);
void touchAsk(void);
BOOL touchIsPressed(void);
void playTimeStart(void *stats, s32 which);
void playTimeStop(void *stats, s32 which);
void playTimePause(void *stats);
void playTimeResume(void *stats);
void objListFinish(void);
void objListFinishSub(void);
void objLoadMain(void);
void objLoadSub(void);
void drawBudgetNextFrame(void);
void hitMeshesClear2(void);
void soundUpdate(void);
void soundRunDriver(void);
void soundEffectsUpdate(void);
void musicUpdate(void);
void padReadUser(void *pads, RaceKeys *keys);
void collidersRun(void *colliders);
void cameraControlUpdate(RaceCamera *camera, fx32 *x, fx32 *y, fx32 *z, Mtx43 *m);
void cameraGetPlaces(void *view, Vec *pos, Vec *at);
void soundSetListener(Vec *pos, Vec *way, s32 x);
void *hudGet(void);
void hudHideScreen(void *hud, s32 x);
void hudUpdate(void);
void hudRemove(void);
void nameTagsDestroy(void);
s32 trophyNext(void);
s32 progressCountTtAmulet(void *save);
s32 progressGetLastWorld(void *save, s32 mode);
s32 progressWorldBit(s32 x);
void progressCountRace(void *save);
void progressCountWin(void *save);
void progressSetAllCoins(void *save, s32 track, u8 x);
void saveGame(void);
void saveCommon(void);
s32 saveIsBusy(void);
void gameKeepRecords(void);
void racerLetGo(RaceRacer *racer);
void racerDropItem(RaceRacer *racer);
BOOL racerFinishGhost(RaceRacer *racer);
void driveSave(GhostRecording *ghost);
BOOL progressHasTimeBeaten(void *save, s32 track, s32 vehicle);
void progressSetTimeBeaten(void *save, s32 track, s32 vehicle);
BOOL progressAllTimesBeaten(void *save);
void progressUnlock(void *save, s32 x);
void progressAddDetour(void *save, s32 level, s32 scene);
BOOL progressHasTtAmulet(void *save, s32 x);
void progressAddTtAmulet(void *save, s32 x);
BOOL progressHasWon(void *save, s32 course);
void progressSetWon(void *save, s32 course);
void progressAddBalloon(void *save);
void musicStop(s32 frames);
void soundSetEffectsVolume(s32 volume, s32 frames);
s32 musicIsOver(void);
s32 soundGetEffectsVolume(void);
void soundStopAll(void);
void gameSetNextScene(s32 mode);
void musicInit(s32 x);
void racerSetControl(RaceRacer *racer, s32 x);
void areaTreeFindGround(void *ground, const Vec *from, Vec *out, Vec *normal, s32 *light, void *hits);

static inline void raceLoadSounds(s32 file, s32 which)
{
    void *sounds = assetExtraGet(file);
    soundSetSample(sounds, voiceGetSound(which), 0);
}

static inline void raceInitBar(CourseBar *bar)
{
    *(void **) bar = vtCourseBarBase;
    *(void **) bar = vtCourseBar;
    spriteListInit(&bar->sprites);
}

static inline void raceLoadTrack(RaceTrack *track, void *room) { track->load(room); }

/* @implements ov0:020E2200 ds raceInit
   loads the course and everything on it, sets both screens up, places the racers and starts with the intro */
Race *raceInit(Race *self)
{
    gameSceneInit(self);
    *(void **) self = vtRace;
    objectListInit(self->hudObjects);
    mainSceneInit(&self->track);
    colliderListInit(self->colliders);
    objectListInit(self->objects);
    spriteListInit(&self->sprites);
    nodeTableMake(self->nodes);
    triggerSetInit(self->triggers);
    coursePathInit(self->path);
    CourseBar *courseBar = &self->bar;
    raceInitBar(courseBar);
    cameraControlInit(self->camera);
    raceClockInit(&self->clock);
    netRaceInit(&self->ending);
    self->keys.prev = NULL;
    self->keys.next = NULL;
    self->keys.pressed = 0;
    self->keys.held = 0;
    self->keys.mask = 0x2FFF;
    spawnerInit(&self->placements);
    self->me = NOBODY;
    gNetRacerCount = 0;
    MI_CpuFill8(gRacers, 0, sizeof(gRacers));
    self->level = sceneGetData(gLevel);
    if (gameKind == 0 || gameKind == 2)
        gLastLevel = self->level->id;
    gameSceneFadeInMain(self, 0);
    gameSceneFadeInSub(self, 0);

    vramInit();
    vramSetBanks(0, 0xF);
    vramMakeHeap(0, 7);
    vramSetBanks(4, 0x60);
    vramMakeHeap(4, 4);
    vramSetBanks(1, 0x10);
    vramMakeHeap(1, 4);
    vramSetBanks(3, 0x80);
    vramMakeHeap(3, 5);
    vramSetBanks(5, 0x100);
    vramMakeHeap(5, 4);
    objListsInit(0);
    gObjects = self->objects;
    gScreenObjects = self->hudObjects;
    gSprites = &self->sprites;
    drawSetMirrored(gMirroredTracks);
    if (!gOverInternet)
        raceLoadTrack(&self->track, heapMakeInPlain((void *) 0x21013A0, 0x43C00));
    else
        raceLoadTrack(&self->track, NULL);
    self->track.useBoxes = 1;
    gameSetCourse(&self->track);
    gameSetBodies(self->colliders);
    gCameras = (RaceCamera *) self->camera;
    gNodes = self->nodes;
    gAreas = self->triggers;
    gCoursePath = self->path;
    gCourseBar = &self->bar;

    s32 placements = 0;
    void *ground;
    if (sceneIsTajRace(gLevel)) {
        wishTrackMake(gDrawnTrack, &self->tajCourse);
        ground = self->tajCourse.ground;
        placements = (s32) self->tajCourse.placements;
    } else {
        ground = (void *) assetGet(self->level->ground);
        if (self->level->placements)
            placements = assetGet(self->level->placements);
    }
    spawnerSetFile(&self->placements, (void *) placements);
    gSetups = &self->placements;
    waterPlacesMake(self->waterPlaces, &self->placements);
    void *made = objectNewTagged(0x2C, 0x21);
    if (made)
        made = trackInit(made, &self->track, ground, self->level->sky, self->waterPlaces);
    self->ground = made;
    gTrack = self->ground;
    self->frame = 0;
    self->drawn = 0;
    gameSceneStartWipe(self, 1, 1, 0, 0);
    if (self->level->fog)
        trackPartsSetFog(self->ground, self->level->fog);

    GX_SetGraphicsMode(1, 4, 1);
    reg_G2_BG3CNT = (u16) ((reg_G2_BG3CNT & 0x43) | 0x4084);
    G2_SetBGPriority(reg_G2_BG0CNT, 1);
    G2_SetBGPriority(reg_G2_BG3CNT, 2);
    G3X_AlphaBlend(TRUE);
    G3X_AntiAlias(TRUE);
    G3X_SetShading(0);
    G2_SetBlendAlpha(0, 0xF, 9, 7);
    G3X_SetClearColor(sceneGetClearColour(gLevel), 0, 0x7FFF, 0x3F, TRUE);
    G3_SwapBuffers(0, 1);
    G3_ViewPort(0, 0, 255, 191);
    GXS_SetGraphicsMode(0);
    if (sceneIsTajRace(gLevel))
        GXS_SetVisiblePlane(0x1E);
    else
        GXS_SetVisiblePlane(0x14);
    G2_SetBlendAlpha(0, 4, 9, 7);
    G2S_SetBlendAlpha(0, 4, 9, 7);
    padAddUser(gPad, &self->keys, 0xB);
    touchInit();

    self->viewNow = -1;
    self->viewWanted = -1;
    self->viewFade = FADE_NONE;
    self->viewLocked = 0;
    self->view = NULL;
    if (self->level->view != -1 || self->level->view2 != -1) {
        TouchView *view = (TouchView *) objectNewTagged(sizeof(TouchView) + 0x28, 0x1B);
        if (view)
            view = mapInit(view);
        self->view = view;
        s16 file2;
        if (gOverInternet || sceneIsTajRace(gLevel))
            file2 = 0;
        else
            file2 = self->level->view2;
        mapStart(self->view, self->level->view, sceneIsTajRace(gLevel) ? self->tajCourse.view : NULL, file2, 1,
                      &self->placements);
        if (gOverInternet || sceneIsTajRace(gLevel))
            mapSetWhich(self->view, VIEW_FACES);
    }
    CourseBar *bar = &self->bar;
    bar->reset();
    trapsClear();
    self->time = 0;
    soundEffectsInit();
    raceLoadSounds(0x10FA, 0);
    raceLoadSounds(0x10FB, 1);
    raceLoadSounds(0x10FC, 2);
    raceLoadSounds(0x10FD, 3);
    raceLoadSounds(0x10FE, 4);

    if (self->level->placements) {
        musicAddZones(self->triggers, &self->placements, 0, 0x5A);
        coursePathMake(self->path, &self->placements);
        spawnerWakeNear(&self->placements, self->objects);
        if (playersAreMany())
            spawnerWakeGroup(&self->placements, self->objects, 2);
        else
            spawnerWakeGroup(&self->placements, self->objects, 1);
        s32 set = 0;
        switch (gVehicle) {
        case 0: set = 200; break;
        case 1: set = 201; break;
        case 2: set = 202; break;
        }
        spawnerWakeGroup(&self->placements, self->objects, set);
        if (playersAreMany() ? gGameRules[0] : !gTajRace) {
            spawnerWakeGroup(&self->placements, self->objects, 0x67);
            spawnerWakeGroup(&self->placements, self->objects, 7);
        }
        if ((gameKind == 0 || gameKind == 2) && !playersAreMany())
            spawnerWakeGroup(&self->placements, self->objects, 5);
        if (gCoinRace == 1)
            spawnerWakeGroup(&self->placements, self->objects, 6);
        raceUpgradeComputers(self);
        raceMakeRacers(self);
    }

    /* the hub has its things in the air: put them on the ground */
    if (sceneIsTajRace(gLevel)) {
        for (u32 i = 0; i < 5; i++) {
            for (RaceObject *object = objectListFindKind(gObjects, raceGroundedKinds[i]); object;
                 object = objectListFindNext(gObjects)) {
                Vec *pos = &object->pos;
                pos->y += FX_ONE;
                areaTreeFindGround(gGround->ground, pos, pos, NULL, NULL, NULL);
                pos->y += 0x266;
            }
        }
    }
    if ((gameKind == 0 || gameKind == 2) && !playersAreMany()) {
        gRacers[0]->coins = progressGetCoins(gameProgress);
        switch (sceneGetWorld(self->level->id)) {
        case 0x79: self->balloonState = progressHasKey(gameProgress, 1); break;
        case 0x7A: self->balloonState = progressHasKey(gameProgress, 8); break;
        case 0x7B: self->balloonState = progressHasKey(gameProgress, 4); break;
        case 0x7C: self->balloonState = progressHasKey(gameProgress, 2); break;
        default: self->balloonState = 0; break;
        }
    }
    objectListMakeOwn(self->hudObjects, 0xEC, 2, 0, 0, 0);
    for (s32 i = 0; i < RACERS; i++) {
        if (gRacers[i]) {
            if (gRacers[i]->isGhost)
                racerShowGhostName(gRacers[i], i);
            else
                gameFindName(i);
        }
        gRaceTimes[i].place = NOBODY;
    }
    raceHudInit(self);
    netRaceOpen(&self->ending);
    if (playersAreMany()) {
        netBarrierSet(gNet, 0);
        netMessagesListen(gNet, 7, raceReceive, self);
    }
    self->firstFinish = -1;
    self->allFinishedAt = -1;
    self->countShown = -1;
    self->stopped = 0;
    gGhostBeaten = 0;
    for (s32 i = 0; i < 2; i++)
        gCarEngineUsed[i] = 0;
    raceSetState(self, (RaceState) raceToIntro);
    touchRead(0, 0);
    (self->*self->state)();
    switch (gVehicle) {
    case 0: playTimeStart(gPlayTime, 3); break;
    case 1: playTimeStart(gPlayTime, 4); break;
    case 2: playTimeStart(gPlayTime, 5); break;
    }
    playTimeStart(gPlayTime, 6);
    return self;
}

static inline void raceDrawView(Race *self)
{
    mapForgetSprites(self->view);
    mapShowMarkers(self->view, 0);
    mapUpdate(self->view);
    mapShowMarkers(self->view, 1);
}

static inline void raceDrawStarter(Race *self)
{
    if (self->intro) {
        RaceObject *starter = objectListFindKind(gObjects, self->intro->starter);
        if (starter)
            starter->drawFlat();
    }
}

/* @implements ov0:020E2B28 ds raceUpdate
   one frame: the state, the objects, the picture; under an open menu only the picture */
void raceUpdate(Race *self)
{
    Mtx43 matrix;
    Vec pos, at, way;
    fx32 x, y, z;

    OS_WaitVBlankIntr();
    s32 frame = self->frame;
    if (self->view)
        mapUpdateBackground(self->view);
    objListFinish();
    objListFinishSub();
    objLoadMain();
    objLoadSub();
    touchAsk();
    if (gNet)
        netMessagesReceive(gNet);
    drawBudgetNextFrame();
    hitMeshesClear2();
    soundUpdate();
    soundEffectsUpdate();
    musicUpdate();
    gameSceneMoveWipe(self);
    gameSceneFade(self);
    padReadUser(gPad, &self->keys);
    touchRead(0, 0);
    netRaceRun(&self->ending);
    objectListUpdate(self->hudObjects, NULL);

    BOOL running = FALSE;
    if (!freezeIsOn() || freezeHas(2))
        if (self->state != raceStateIsEnd2)
            running = TRUE;
    if (running) {
        (self->*self->state)();
        self->stateFrames++;
        if (self->level->placements) {
            spawnerWakeNear(&self->placements, self->objects);
            spawnerSleepFar(&self->placements);
        }
        raceClockResume(&self->clock);
        self->updateEffects();
        raceUpdateSlipstream(self);
        objectListUpdate(self->objects, &self->placements);
        trapsUpdate();
        triggerSetUpdate(self->triggers);
        collidersRun(gColliders);
        cameraControlUpdate(gCameras, &x, &y, &z, &matrix);
        pos.x = x;
        pos.y = y;
        pos.z = z;
        cameraGetPlaces(gCameras->view, &pos, &at);
        VEC_Subtract(&at, &pos, &way);
        soundSetListener(&pos, &way, 0);
        playTimeResume(gPlayTime);
        if (freezeHas(2)) {
            hudHideScreen(hudGet(), 1);
            if (self->view)
                raceDrawView(self);
            raceDrawStarter(self);
        } else {
            CourseBar *bar = &self->bar;
            bar->update();
            raceFadeView(self);
            mapUpdate(self->view);
            hudUpdate();
        }
    } else {
        hudHideScreen(hudGet(), 1);
        if (self->view && !freezeHas(4))
            raceDrawView(self);
        raceDrawStarter(self);
        if (self->state == raceStateIsEnd1) {
            (self->*self->state)();
            self->stateFrames++;
            CourseBar *bar = &self->bar;
            bar->hide();
        }
        RaceCamera *camera = gCameras;
        matrix = camera->view->matrix;
        Vec eye = camera->pos;
        x = eye.x;
        y = eye.y;
        z = eye.z;
        raceClockPause(&self->clock);
        playTimePause(gPlayTime);
    }
    trackScrollUpdate(self->ground);
    gGround->draw(x, y, z, &matrix);
    self->drawn = 1;
    savingSignUpdate(gSavingSign, 0);
    if (freezeHas(~4))
        spriteListClean(&self->sprites);
    else
        spriteListDraw(&self->sprites);
    soundRunDriver();
    if (self->frame == frame)
        OS_WaitVBlankIntr();
    self->time++;
}

/* @implements ov0:020E2ED0 ds raceSetView
   what the touch screen shows, at once */
void raceSetView(Race *self, s32 view)
{
    mapSetWhich(self->view, view);
    mapShow(self->view);
    self->viewNow = view;
    self->viewWanted = view;
}

/* @implements ov0:020E2EF8 ds raceGetViewWanted */
s32 raceGetViewWanted(Race *self)
{
    return self->viewWanted;
}

/* @implements ov0:020E2F04 ds raceLockView */
void raceLockView(Race *self, u8 locked)
{
    self->viewLocked = locked;
}

/* @implements ov0:020E2F0C ds raceWantView
   fades the touch screen out to change what it shows; back again when it was only on its way out */
void raceWantView(Race *self, s32 view)
{
    if (!self->viewLocked && view != self->viewWanted) {
        self->viewWanted = view;
        if (self->viewNow == view && self->viewFade == FADE_OUT) {
            gameSceneSetFadeStep(self, 0x4CD);
            gameSceneFadeTo(self, 1, 0, 1);
            self->viewFade = FADE_IN;
        } else {
            gameSceneSetFadeStep(self, 0x4CD);
            gameSceneFadeTo(self, 1, -16, 1);
            self->viewFade = FADE_OUT;
            if (self->viewWanted == VIEW_FACES) {
                CourseBar *bar = &gScene->bar;
                bar->hide();
            } else {
                raceHideFaces(self);
            }
        }
    }
}

/* @implements ov0:020E2FA0 ds raceFadeView
   out, then the other view, then in again */
void raceFadeView(Race *self)
{
    if (self->viewFade == FADE_NONE)
        return;
    BOOL busy = gameSceneIsFading(self);
    switch (self->viewFade) {
    case FADE_OUT:
        if (!busy) {
            mapChoose(self->viewWanted);
            self->viewNow = self->viewWanted;
            self->viewFade = FADE_START;
        }
        break;
    case FADE_START:
        self->viewFade = FADE_IN;
        self->fadeSpeed = 0x4CD;
        gameSceneFadeInSub(self, 0);
        break;
    case FADE_IN:
        if (!busy) {
            self->viewFade = FADE_NONE;
            if (self->viewNow == VIEW_FACES) {
                raceShowFaces(self);
            } else if (self->viewNow == VIEW_COURSE) {
                CourseBar *bar = &self->bar;
                bar->show();
                CourseBar *bar2 = &self->bar;
                bar2->update();
            }
        }
        break;
    }
}

/* @implements ov0:020E3030 ds raceTouchView
   a touch changes the view between the course and the racers' faces */
void raceTouchView(Race *self)
{
    if (!freezeIsOn() && touchIsPressed() && self->viewFade == FADE_NONE && !gOverInternet && !sceneIsTajRace(gLevel)) {
        if (self->viewWanted == VIEW_COURSE)
            raceWantView(self, VIEW_FACES);
        else
            raceWantView(self, VIEW_COURSE);
    }
}

/* @implements ov0:020E308C ds raceShowFaces
   lets the racers' faces in, each at its place */
void raceShowFaces(Race *self)
{
    for (s32 i = 0; i < RACERS; i++)
        if (gRacers[i])
            hudSendTo(0x1B, i, 3, 0);
    raceSwapFaces(self);
    for (s32 i = 0; i < RACERS; i++)
        if (gRacers[i])
            hudSendTo(0x1B, i, 0xB, 0);
    if (!freezeHas(2))
        G2S_SetBlendAlpha(0, 4, 9, 7);
}

/* @implements ov0:020E3104 ds raceHideFaces */
void raceHideFaces(Race *self)
{
    for (s32 i = 0; i < RACERS; i++)
        if (gRacers[i])
            hudSendTo(0x1B, i, 4, 0);
}

/* @implements ov0:020E3130 ds raceSetState */
void raceSetState(Race *self, RaceState state)
{
    self->state = state;
    self->stateFrames = 0;
    self->stateFresh = 1;
}

/* @implements ov0:020E3154 ds raceChooseNext
   the mode after the results, and in the adventure the scene or the place in the hub that comes first; result is what
   raceSaveResult gave */
void raceChooseNext(Race *self, s32 result)
{
    if (gTrophyRace)
        gSceneAfter = trophyNext();
    else if (playersAreMany())
        gSceneAfter = 10;
    else if (gameKind == 3)
        gSceneAfter = 0x8A;
    else
        gSceneAfter = gLastScene;

    self->next = 0x13;
    if (sceneIsTajRace(gLevel) && !playersAreMany() && gameKind != 3) {
        switch (result) {
        case 1:
            switch (progressCountTtAmulet(gameProgress)) {
            case 1: self->next = 0xA9; break;
            case 2: self->next = 0xAA; break;
            case 3: self->next = 0xAB; break;
            case 4: self->next = 0xAC; break;
            default: self->next = progressGetLastWorld(gameProgress, gameKind); break;
            }
            break;
        case 0:
        case 2:
        case 3:
        case 4:
            self->next = progressGetLastWorld(gameProgress, gameKind);
            break;
        }
    } else if ((gameKind == 0 || gameKind == 2) && !gTrophyRace && !playersAreMany()) {
        switch (result) {
        case 1:
            self->next = 0x92;
            break;
        case 0:
            self->next = 0xB6;
            break;
        case 2:
        case 3:
        case 4:
            self->next = trackGetWorld(trackOfScene(self->level->id));
            break;
        }
    }
}

/* @implements ov0:020E32A4 ds raceEnd
   leaves for the next mode */
void raceEnd(Race *self)
{
    raceSetState(self, (RaceState) raceToEnd);
}

/* @implements ov0:020E32B4 ds raceSetNext */
void raceSetNext(Race *self, s32 mode)
{
    self->next = mode;
}

/* @implements ov0:020E32C0 ds raceStateIntro */
void raceStateIntro(Race *self)
{
    if (!self->intro) {
        RaceIntro *intro = (RaceIntro *) objectNewTagged(sizeof(RaceIntro), 0x2A);
        if (intro)
            intro = raceIntroInit(intro);
        self->intro = intro;
    }
    raceUpdateStandings(self);
    raceHudUpdate(self, FALSE);
    if (raceIntroUpdate(self->intro, self)) {
        RaceIntro *intro = self->intro;
        if (intro) {
            raceIntroDestroy(intro);
            objectFree(intro);
        }
        self->intro = NULL;
        raceSetState(self, (RaceState) raceToRacing);
    }
}

/* @implements ov0:020E3330 ds raceStateRacing
   until the local racer is through, or half a minute after the first of several players; then the outro */
void raceStateRacing(Race *self)
{
    raceUpdateStandings(self);
    if (self->intro) {
        raceHudUpdate(self, FALSE);
        if (raceIntroUpdate(self->intro, self)) {
            RaceIntro *intro = self->intro;
            if (intro) {
                raceIntroDestroy(intro);
                objectFree(intro);
            }
            self->intro = NULL;
        }
    }
    if (self->outro) {
        if (raceOutroUpdate(self->outro, self)) {
            raceRankResults(self);
            if (!gTajRace) {
                if (gRaceTimes[playersGetLocal()].place == 0)
                    progressCountRace(gameProgress);
                else
                    progressCountWin(gameProgress);
            }
            if (gCoinRace) {
                gSilverCoins = gRacers[self->me]->silverCoins;
                if (gSilverCoins == 8 && gRaceTimes[playersGetLocal()].place == 0) {
                    progressSetAllCoins(gameProgress, gRaceTrack, gMirroredTracks);
                    saveGame();
                }
            }
            gameKeepRecords();
            if (!gIsDownloaded)
                saveCommon();
            raceEnd(self);
        }
        raceHudUpdate(self, TRUE);
        raceTouchView(self);
        return;
    }
    raceHudUpdate(self, FALSE);
    raceTouchView(self);
    if (playersAreMany() && self->firstFinish == -1 && raceAnyFinished(self, FALSE))
        self->firstFinish = gTime;

    BOOL over = FALSE;
    if (gRacers[playersGetLocal()]->finished) {
        over = TRUE;
    } else if (playersAreMany() && self->firstFinish != -1 && gTime - self->firstFinish > 30 * 60) {
        over = TRUE;
    } else if (gTajRace) {
        for (u32 i = 0; i < RACERS; i++)
            if (gRacers[i] && gRacers[i]->finished && gRacers[i]->isGhost)
                racerLetGo(gRacers[i]);
    }
    if (over) {
        playTimeStop(gPlayTime, 1);
        raceChooseNext(self, raceSaveResult(self, TRUE));
        if (gTajRace) {
            for (u32 i = 0; i < RACERS; i++)
                if (gRacers[i])
                    racerLetGo(gRacers[i]);
        } else {
            racerDropItem(gRacers[playersGetLocal()]);
            racerLetGo(gRacers[playersGetLocal()]);
            if (sceneIsTajRace(gLevel))
                gRacers[playersGetLocal()]->lockControls(0, 1);
        }
        raceWantView(self, VIEW_FACES);
        RaceOutro *outro = (RaceOutro *) objectNewTagged(sizeof(RaceOutro), 0x2A);
        if (outro)
            outro = raceOutroInit(outro, self);
        self->outro = outro;
        raceIsOver = 1;
        raceShowCountdown(self, 0);
    }
}

/* @implements ov0:020E35B8 ds raceSaveResult
   writes down what the race has won: the ghost, the time that beats the course's own, coins, balloons, the course itself.
   Gives 0 lost a course not won before, 1 won something new, 2 won again, 3 nothing to win, 4 given up, 5 a time, 6 a time
   that beats the course's ghost */
s32 raceSaveResult(Race *self, s32 finished)
{
    s32 result = 3;
    if (gTajRace) {
        if (finished) {
            result = 5;
            s32 time = gRacers[playersGetLocal()]->totalTime;
            if (racerFinishGhost(gRacers[playersGetLocal()])) {
                GhostRecording *best = (GhostRecording *) assetFind(0x1118);
                if (!best || best->time >= time) {
                    self->ghost->time = time;
                    driveSave(self->ghost);
                    self->ghost = NULL;
                }
            }
            gGhostBeaten = 0;
            if (gRacers[2]) {
                if (gRacers[2]->ghost->time >= time) {
                    gGhostBeaten = 1;
                    result = 6;
                }
            } else {
                gGhostBeaten = 1;
                result = 6;
            }
            if (gGhostBeaten && !progressHasTimeBeaten(gameProgress, gRaceTrack, gVehicle)) {
                progressSetTimeBeaten(gameProgress, gRaceTrack, gVehicle);
                if (progressAllTimesBeaten(gameProgress) && gRaceTrack <= 19) {
                    progressUnlock(gameProgress, 0x100);
                    progressAddDetour(gameProgress, 0x13, 0xCD);
                    saveCommon();
                }
                gTimeTrialNews = 1;
                saveGame();
            }
        } else {
            result = 4;
        }
    } else if ((gameKind == 0 || gameKind == 2) && !playersAreMany()) {
        bool changed = false;
        bool balloonState = false;
        s32 world = sceneGetWorld(self->level->id);
        s32 scene = 0;
        switch (world) {
        case 0x79:
            balloonState = progressHasKey(gameProgress, 1);
            scene = 0x97;
            break;
        case 0x7A:
            balloonState = progressHasKey(gameProgress, 8);
            scene = 0x9A;
            break;
        case 0x7B:
            balloonState = progressHasKey(gameProgress, 4);
            scene = 0x99;
            break;
        case 0x7C:
            balloonState = progressHasKey(gameProgress, 2);
            scene = 0x98;
            break;
        }
        if (balloonState != self->balloonState) {
            progressAddDetour(gameProgress, world, scene);
            changed = true;
        }
        if (finished) {
            if (gRacers[playersGetLocal()]->place == 0) {
                s32 saved = progressGetCoins(gameProgress);
                s32 coins = gRacers[0]->coins;
                if (saved != coins) {
                    progressSetCoins(gameProgress, coins);
                    changed = true;
                }
            }
            if (!gTrophyRace && !gTajRace) {
                if (gRacers[playersGetLocal()]->place == 0) {
                    result = 2;
                    if (sceneIsTajRace(gLevel)) {
                        s32 prize = progressWorldBit(progressGetLastWorld(gameProgress, gameKind));
                        if (prize && !progressHasTtAmulet(gameProgress, prize)) {
                            progressAddTtAmulet(gameProgress, prize);
                            changed = true;
                            result = 1;
                        }
                    } else {
                        s32 course = trackOfScene(gLevel);
                        if (!progressHasWon(gameProgress, course)) {
                            progressSetWon(gameProgress, course);
                            progressAddBalloon(gameProgress);
                            changed = true;
                            result = 1;
                        }
                    }
                } else if (!progressHasWon(gameProgress, trackOfScene(gLevel))) {
                    result = 0;
                }
            }
        } else {
            result = 4;
        }
        if (changed)
            saveGame();
    }
    return result;
}

/* @implements ov0:020E3840 ds raceStateEnd
   fades out, waits until the sound and the saving are done, and goes to the next mode */
void raceStateEnd(Race *self)
{
    if (self->stateFresh) {
        self->stateFresh = 0;
        musicStop(15);
        soundSetEffectsVolume(0, 15);
        gameSceneStartWipe(self, 1, 0, 0, 1);
        raceShowCountdown(self, 0);
        raceStopRacers(self);
    } else {
        gameSceneMoveWipe(self);
        if (!gameSceneIsWiping(self) && musicIsOver() == 1 && !saveIsBusy() && !soundGetEffectsVolume()) {
            gameSetNextScene(self->next);
            soundStopAll();
            soundSetEffectsVolume(FX_MulFunc(gameOptions.volume << 12, 0x20), 0);
        }
    }
}

/* @implements ov0:020E38D4 ds raceVBlank */
void raceVBlank(Race *self)
{
    if (self->drawn) {
        RaceTrack *track = &self->track;
        track->swap(0);
        self->drawn = 0;
    }
    self->frame++;
    gameModeBeginPicture(self);
}

static inline void raceTearDown(Race *self)
{
    *(void **) self = vtRace;
    switch (self->next) {
    case 0x79:
    case 0x7B:
    case 0x7C:
    case 0x7D:
    case 0x7E:
        gVehicle = 0;
        break;
    case 0x7A:
        gVehicle = 1;
        break;
    }
    RaceEnding *ending = &self->ending;
    ending->finish();
    if (gNet)
        netMessagesUnlisten(gNet, 7, raceReceive);
    padRemoveUser(gPad, &self->keys);
    RaceIntro *intro = self->intro;
    if (intro) {
        if (intro) {
            raceIntroDestroy(intro);
            objectFree(intro);
        }
        self->intro = NULL;
    }
    RaceOutro *outro = self->outro;
    if (outro) {
        if (outro) {
            raceOutroDestroy(outro);
            objectFree(outro);
        }
        self->outro = NULL;
        raceIsOver = 0;
    }
    objectListEmpty(self->hudObjects);
    objectListEmpty(self->objects);
    cameraControlDrop(gCameras);
    if (sceneIsTajRace(gLevel))
        wishTrackFree(&self->tajCourse);
    void *ground = self->ground;
    if (ground) {
        trackPartsDestroy(ground);
        objectFree(ground);
    }
    spriteListRemoveAll(&self->sprites, 1);
    TouchView *view = self->view;
    if (view) {
        if (view) {
            mapDestroy(view);
            objectFree(view);
        }
        self->view = NULL;
    }
    if (self->ghost) {
        heapFree(self->ghost);
        self->ghost = NULL;
    }
    hudRemove();
    nameTagsDestroy();
    triggerSetDeleteZones(self->triggers);
    objListsEnd();
    vramEnd();
    musicInit(0);
    drawSetMirrored(0);
    spawnerDestroy(&self->placements);
    netRaceDestroy(&self->ending);
    cameraControlDestroy(self->camera);
    waterPlacesDestroy(self->waterPlaces);
    spriteListDestroy(&self->bar.sprites);
    coursePathDestroy(self->path);
    triggerSetDestroy(self->triggers);
    nodeTableUnmake(self->nodes);
    spriteListDestroy(&self->sprites);
    objectListDestroy(self->objects);
    nodeChainClear(self->colliders);
    mainSceneDestroy(&self->track);
    objectListDestroy(self->hudObjects);
    gameSceneDestroyBase(self);
}

/* @implements ov0:020E38FC ds raceDestroy
   the vehicle is a car again when the race leads back to one of the worlds, in the snow a hovercraft */
Race *raceDestroy(Race *self)
{
    raceTearDown(self);
    return self;
}

/* @implements ov0:020E3B04 ds raceDelete */
Race *raceDelete(Race *self)
{
    raceTearDown(self);
    objectFree(self);
    return self;
}

/* @implements ov0:020E3D10 ds raceFindStart
   the place on the grid with that number */
Placement *raceFindStart(Race *self, s32 number)
{
    Placement *place = spawnerFindFirst(&self->placements, 0xC1);
    while (place) {
        if (place->number == number)
            break;
        place = spawnerFindNext(&self->placements);
    }
    return place;
}

static inline RaceRacer *raceGetRacer(u32 i) { return gRacers[i]; }

/* @implements ov0:020E3D3C ds raceTellRacers
   where the start is: 1 before it, 3 it has begun */
void raceTellRacers(Race *self, s32 x)
{
    for (s32 i = 0; i < RACERS; i++)
        if (raceGetRacer(i))
            racerSetControl(raceGetRacer(i), x);
}

}
