/* hub.cpp: the scene of the island and its worlds: what it is made of, its states (fading in, running, leaving for
   another level), where the player's vehicle comes in and the exits that need no door, and the list of files that are
   loaded for it. */
#include "ds.h"
#include "nitro.h"
#include "hub.h"

extern "C" {

extern u8 vtHubNodes[];
extern u8 vtHub[];
extern u8 vtHubFiles[];
extern const Hub::State hubFadeInState; /* hubStateFadeIn */
extern const Hub::State hubLeaveState; /* hubStateLeave */
extern const Hub::State hubLeavingState; /* hubStateLeaving */
extern const Hub::State hubRunState; /* hubStateRun */

#define LEVEL_MODEL_AT ((void *) 0x021013A0)
#define LEVEL_MODEL_SIZE 0x43C00

void hubNodeListClear(HubNodeList *self);
void hubNodeListRemove(HubNodeList *self, HubNode *node);
void *hubNodeListInit(void *self);
void *hubNodeListDestroy(void *self);
void hubShapesClear(HubShapeList *self);
void hubShapesRemove(HubShapeList *self, HubShape *shape);
HubNodes *hubNodesInit(HubNodes *self);
HubNodes *hubNodesDestroy(HubNodes *self);

/* @implements ov1:020E2200 ds hubInit */
Hub *hubInit(Hub *self)
{
    HubGround *ground;
    HubPlace *place;
    s32 world;

    gameSceneInit(self);
    self->vt = vtHub;
    bgSetInit(self->backdrop);
    objectListInit(self->screenObjects);
    objectListInit(self->objects);
    hubNodesInit(&self->nodes);
    spawnerInit(self->places);
    triggerSetInit(self->areas);
    coursePathInit(self->path);
    mainSceneInit(&self->ground);
    colliderListInit(&self->shapes);
    spriteListInit(self->sprites);
    cameraControlInit(&self->cameras);
    gameSceneFadeInMain(self, 0);
    gameSceneFadeInSub(self, 0);
    gNetRacerCount = 0;
    self->level = sceneGetData(gLevel);

    vramInit();
    vramSetBanks(0, 0xE);
    vramMakeHeap(0, 7);
    vramSetBanks(4, 1);
    vramMakeHeap(4, 7);
    vramSetBanks(1, 0x30);
    vramMakeHeap(1, 4);
    vramSetBanks(7, 0x40);
    vramMakeHeap(7, 9);
    vramSetBanks(3, 0x80);
    vramMakeHeap(3, 5);
    vramSetBanks(5, 0x100);
    vramMakeHeap(5, 4);
    objListsInit(0);

    gObjects = self->objects;
    gScreenObjects = self->screenObjects;
    gSprites = self->sprites;
    gNodes = &self->nodes;
    ground = &self->ground;
    ground->load(heapMakeInPlain(LEVEL_MODEL_AT, LEVEL_MODEL_SIZE));
    self->ground.useBoxes = 1;
    gameSetCourse(&self->ground);
    gameSetBodies(&self->shapes);
    gCameras = &self->cameras;
    gAreas = self->areas;
    gCoursePath = self->path;
    self->scene = NULL;
    if (self->level->scene != -1) {
        void *scene = objectNew(0x184);
        if (scene != NULL) {
            scene = mapInit(scene);
        }
        self->scene = scene;
    }
    hubMakeCounters(self);
    if (self->level->places != -1) {
        spawnerSetFile(self->places, assetGet(self->level->places));
        gSetups = self->places;
    }
    waterPlacesMake(self->textures, self->places);
    heapNameNext(0x21);
    {
        void *world = objectNew(0x2C);
        if (world != NULL) {
            HubLevel *level = self->level;
            world = trackInit(world, &self->ground, assetGet(level->model), level->sky, self->textures);
        }
        self->world = world;
    }
    if (self->level->fog != NULL) {
        trackPartsSetFog(self->world, self->level->fog);
    }
    gTrack = self->world;
    self->frame = 0;

    GX_SetDispSelect(0);
    GX_SetGraphicsMode(1, 4, 1);
    GX_SetVisiblePlane(0x11);
    G2_SetBGPriority(reg_G2_BG0CNT, 1);
    G2_SetBGPriority(reg_G2_BG3CNT, 2);
    G2_BlendNone();
    gameSceneSetFade(self, 0, -16, TRUE);
    gameSceneSetFade(self, 1, -16, TRUE);
    GXS_SetGraphicsMode(0);
    GXS_SetVisiblePlane(0x15);
    G2S_BlendNone();
    G3X_AlphaBlend(TRUE);
    G3X_AntiAlias(TRUE);
    G3X_SetShading(0);
    G3X_SetClearColor(0, 0, 0x7FFF, 0x3F, TRUE);
    G3_SwapBuffers(0, 1);
    G3_ViewPort(0, 0, 255, 191);

    soundEffectsInit();
    musicStart(self->level->music, OPTION_MUSIC, 0);
    if (gLevel == LEVEL_ISLAND) {
        u16 tracks;

        musicFadeTracks(0xFFFF, 0, 0);
        tracks = 0xF;
        switch (gLastScene) {
        case 0x79:
            break;
        case 0x7A:
        case 0x7D:
            tracks |= 0x30;
            break;
        case 0x7B:
            tracks |= 0xC0;
            break;
        case 0x7C:
            break;
        case 0x7E:
        case 0x7F:
            break;
        }
        musicFadeTracks(tracks, 0x7F, 0);
    }
    touchInit();
    if (self->scene != NULL) {
        mapStartById(self->scene, 0, self->level->scene, 1, self->places);
        mapSetWhich(self->scene, 1);
        mapShow(self->scene);
        gSubScene = self->scene;
        gSubBack = (u8 *) self->scene + 0x84;
    }
    boxLoadChars(gSubBack, 0xF);

    if (self->level->places != 0) {
        if (gLevel == LEVEL_ISLAND) {
            gVehicle = progressGetLastVehicle(PROGRESS, gameKind);
        } else if (gLevel == LEVEL_WORLD_2) {
            gVehicle = 1;
        } else {
            gVehicle = 0;
        }
        hubPlacePlayer(self, gVehicle);
    }
    if (self->level->places != 0) {
        hubMakeExits(self);
        musicAddZones(self->areas, self->places, 1, 0x5A);
    }
    objectListMakeOwn(self->screenObjects, 0xEC, 2, 0, 0, 0);
    soundMicInit();
    soundMicListen(4000);
    self->puzzleOn = FALSE;

    if (self->level->level == LEVEL_ISLAND) {
        s32 count = progressGetNewBalloons(PROGRESS);

        if (count != 0) {
            s32 step = divideS32(0x100000, count);

            for (s32 i = 0; i < count; i++) {
                HubObject *object = (HubObject *) objectListMakeOwn(gObjects, 0x60, 4, 0x4C02, 0x439A, 0x13939);

                object->rot.y = i * step;
            }
        }
        place = spawnerFindFirst(gSetups, 0x85);
        if (progressHas(PROGRESS, 0x8000)) {
            objectListMakeOwn(gObjects, 0x10C, 4, place->x, place->y + 0x1000, place->z);
        } else {
            objectListMakeFrom(gObjects, place, objectNewId(0));
        }
        if (!progressHasInAdventure(PROGRESS, 0x10)) {
            u8 *object;

            place = spawnerFindFirst(gSetups, 0x61);
            object = (u8 *) objectListMakeFrom(gObjects, place, objectNewId(0));
            object[0x418] = 1;
        }
    }
    place = spawnerFindFirst(gSetups, 0xE0);
    world = progressWorldBit(gLevel);
    if (place != NULL && progressHasTtAmulet(PROGRESS, world)) {
        objectListMakeFrom(gObjects, place, objectNewId(playersGetLocal()));
    }

    self->fadeScreens = 0;
    self->nextLevel = 3;
    hubSetState(self, hubFadeInState);
    self->oldState = self->state;
    self->entered = TRUE;
    (self->*self->state)();
    playTimeStart(gPlayTime, 2);
    playTimeStart(gPlayTime, 6);
    return self;
}

/* @implements ov1:020E2844 ds hubUpdate
   one picture of the scene: every object, the ground, the camera; while the game is paused only the camera */
void hubUpdate(Hub *self)
{
    s32 frame;
    Mtx43 view;
    fx32 x, y, z;

    if (self->frame & 1) {
        OS_WaitVBlankIntr();
    }
    OS_WaitVBlankIntr();
    frame = self->frame;
    if (self->scene != NULL) {
        mapUpdateBackground(self->scene);
    }
    objListFinish();
    objListFinishSub();
    objLoadMain();
    objLoadSub();
    drawBudgetNextFrame();
    hitMeshesClear2();
    soundUpdate();
    musicUpdate();
    soundEffectsUpdate();
    gameSceneMoveWipe(self);
    gameSceneFade(self);
    touchRead(&self->stylus[0], &self->stylus[1]);
    objectListUpdate(self->screenObjects, NULL);

    if (!freezeIsOn()) {
        Vec eye, at, way;

        self->entered = FALSE;
        if (self->state != self->oldState) {
            self->oldState = self->state;
            self->entered = TRUE;
        }
        (self->*self->state)();
        if (self->level->places != 0) {
            spawnerWakeNear(self->places, self->objects);
            spawnerSleepFar(self->places);
        }
        hubUpdateTextures(self);
        objectListUpdate(self->objects, self->places);
        if (self->scene != NULL) {
            mapUpdate(self->scene);
        }
        hudUpdate();
        triggerSetUpdate(self->areas);
        collidersRun(gColliders);
        cameraControlUpdate(gCameras, &x, &y, &z, &view);
        trackScrollUpdate(self->world);
        eye.x = x;
        eye.y = y;
        eye.z = z;
        cameraGetPlaces(gCameras->current, &eye, &at);
        VEC_Subtract(&at, &eye, &way);
        soundSetListener(&eye, &way, 0);
        playTimeResume(gPlayTime);
    } else {
        HubCameras *cameras;

        mapForgetSprites(self->scene);
        mapShowMarkers(self->scene, 0);
        mapUpdate(self->scene);
        mapShowMarkers(self->scene, 1);
        cameras = gCameras;
        view = cameras->current->mtx;
        Vec eye = cameras->pos;
        x = eye.x;
        y = eye.y;
        z = eye.z;
        playTimePause(gPlayTime);
    }
    gGround->draw(x, y, z, &view);
    savingSignUpdate(gSavingSign, 1);
    if (!freezeIsOn()) {
        spriteListDraw(self->sprites);
    } else {
        spriteListClean(self->sprites);
    }
    soundRunDriver();
    if (self->frame == frame) {
        OS_WaitVBlankIntr();
    }
}

/* @implements ov1:020E2A98 ds hubStateFadeIn */
void hubStateFadeIn(Hub *self)
{
    gameSceneStartWipe(self, 1, 1, 0, 0);
    hubSetState(self, hubRunState);
}

/* @implements ov1:020E2ABC ds hubStateRun */
void hubStateRun(Hub *self)
{
    if (self->entered && progressGetBalloons(PROGRESS) > 0) {
        hudSend(0x1F, 3, 0);
    }
}

/* @implements ov1:020E2AE4 ds hubStateLeave
   stops the player's vehicle, then the fade begins */
void hubStateLeave(Hub *self)
{
    HubPlayer *player;

    pauseSetEnabled(0);
    musicStop(30);
    player = PLAYER;
    if (player != NULL) {
        racerSetSoundOn(player, FALSE);
        player->updateSound();
    }
    hubSetState(self, hubLeavingState);
}

/* @implements ov1:020E2B24 ds hubStateLeaving
   when the screens are dark and all is silent, on to the next level; the sound waits for the name that is being said */
void hubStateLeaving(Hub *self)
{
    if (self->entered) {
        void *menu;

        musicPlay(-1, 0, 0, 30);
        gameSceneStartWipe(self, 1, 0, 0, self->fadeScreens);
        menu = objectListFindKind(self->screenObjects, 0xEC);
        if (menu != NULL) {
            pauseMenuSetEnabled(menu, FALSE);
        }
        self->musicFading = FALSE;
        return;
    }
    gameSceneMoveWipe(self);
    if (!levelNameIsSaid() && !self->musicFading) {
        soundSetEffectsVolume(0, 30);
        self->musicFading = TRUE;
    }
    if (!gameSceneIsWiping(self) && musicIsOver() == 1 && soundGetEffectsVolume() == 0) {
        gameInitChoices();
        gameSetNextScene(self->nextLevel);
        soundStopAll();
        soundSetEffectsVolume(FX_MulFunc(OPTION_EFFECTS << 12, 0x20), 0);
    }
}

/* @implements ov1:020E2BE4 ds hubSetState */
void hubSetState(Hub *self, Hub::State state)
{
    self->state = state;
    self->entered = TRUE;
}

/* @implements ov1:020E2C00 ds hubSetNextLevel */
void hubSetNextLevel(Hub *self, s32 level)
{
    self->nextLevel = level;
}

/* @implements ov1:020E2C08 ds hubLeaveTo
   screens says which of the two go dark */
void hubLeaveTo(Hub *self, s32 level, u8 screens)
{
    self->fadeScreens = screens;
    hubSetNextLevel(self, level);
    hubSetState(self, hubLeaveState);
}

/* @implements ov1:020E2C28 ds hubMakeCounters
   the numbers of golden balloons and of coins at the edge of the screen */
void hubMakeCounters(Hub *self)
{
    s32 balloons;
    void *panel;

    hudCreate();
    hudSetSlide(3, 0, 0xCD);
    balloons = progressGetBalloons(PROGRESS);
    hudNumberSet(hudAdd(0x1F, 0xD2, 0xA0, 1, 3, 0, 0x78, 0xCD), balloons);
    panel = hudAdd(0xB, 0xF, 0xA0, 1, 1, 0, 0x1E, 0xCD);
    hudNumberSet(panel, progressGetCoins(PROGRESS));
}

/* @implements ov1:020E2C98 ds hubVBlank */
void hubVBlank(Hub *self)
{
    HubGround *ground = &self->ground;

    ground->update(self->frame);
    self->frame++;
    gameModeBeginPicture(self);
}

/* @implements ov1:020E2CB8 ds hubDestroy */
Hub *hubDestroy(Hub *self)
{
    void *world, *scene;

    self->vt = vtHub;
    bgSetClear(self->backdrop);
    cameraControlDrop(gCameras);
    world = self->world;
    if (world != NULL) {
        trackPartsDestroy(world);
        objectFree(world);
    }
    objectListEmpty(self->screenObjects);
    objectListEmpty(self->objects);
    scene = self->scene;
    if (scene != NULL) {
        if (scene != NULL) {
            mapDestroy(scene);
            objectFree(scene);
        }
    }
    hudRemove();
    triggerSetDeleteZones(self->areas);
    spriteListRemoveAll(self->sprites, 1);
    objListsEnd();
    soundMicStop();
    soundMicFree();
    vramEnd();
    musicInit(0);
    GX_SetDispSelect(0x8000);
    cameraControlDestroy(&self->cameras);
    spriteListDestroy(self->sprites);
    hubShapesClear(&self->shapes);
    mainSceneDestroy(&self->ground);
    coursePathDestroy(self->path);
    triggerSetDestroy(self->areas);
    spawnerDestroy(self->places);
    hubNodesDestroy(&self->nodes);
    objectListDestroy(self->objects);
    waterPlacesDestroy(self->textures);
    objectListDestroy(self->screenObjects);
    bgSetDestroy(self->backdrop);
    gameSceneDestroyBase(self);
    return self;
}

/* @implements ov1:020E2DD0 ds hubDelete */
Hub *hubDelete(Hub *self)
{
    void *world, *scene;

    self->vt = vtHub;
    bgSetClear(self->backdrop);
    cameraControlDrop(gCameras);
    world = self->world;
    if (world != NULL) {
        trackPartsDestroy(world);
        objectFree(world);
    }
    objectListEmpty(self->screenObjects);
    objectListEmpty(self->objects);
    scene = self->scene;
    if (scene != NULL) {
        if (scene != NULL) {
            mapDestroy(scene);
            objectFree(scene);
        }
    }
    hudRemove();
    triggerSetDeleteZones(self->areas);
    spriteListRemoveAll(self->sprites, 1);
    objListsEnd();
    soundMicStop();
    soundMicFree();
    vramEnd();
    musicInit(0);
    GX_SetDispSelect(0x8000);
    cameraControlDestroy(&self->cameras);
    spriteListDestroy(self->sprites);
    hubShapesClear(&self->shapes);
    mainSceneDestroy(&self->ground);
    coursePathDestroy(self->path);
    triggerSetDestroy(self->areas);
    spawnerDestroy(self->places);
    hubNodesDestroy(&self->nodes);
    objectListDestroy(self->objects);
    waterPlacesDestroy(self->textures);
    objectListDestroy(self->screenObjects);
    bgSetDestroy(self->backdrop);
    gameSceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020E2EF0 ds hubFindStart
   the place with a number where a vehicle can be put */
HubPlace *hubFindStart(Hub *self, s32 id)
{
    HubPlace *place = spawnerFindFirst(self->places, PLACE_START);

    while (place != NULL) {
        if (place->number == id) {
            break;
        }
        place = spawnerFindNext(self->places);
    }
    return place;
}

static inline HubPlace *hubFindStartOrFirst(Hub *self, s32 id)
{
    HubPlace *place = hubFindStart(self, id);

    if (place == NULL) {
        place = hubFindStart(self, 0);
    }
    return place;
}

/* @implements ov1:020E2F1C ds hubFindStartFrom
   the place in front of the door that leads to a level the player comes back from */
HubPlace *hubFindStartFrom(Hub *self, s32 from)
{
    u8 *base = spawnerGetFirst(self->places);
    HubPlace *place = spawnerFindFirst(self->places, PLACE_START);

    if (gTrophyRace) {
        return hubFindStartOrFirst(self, 500);
    }
    if ((from == LEVEL_WORLD_5 || gLastScene == 0x9C) && gLevel == LEVEL_ISLAND) {
        return hubFindStartOrFirst(self, 501);
    }
    if (from == LEVEL_BOSS_LAST) {
        return hubFindStartOrFirst(self, 502);
    }
    if (sceneIsTajRace(from) || gLastScene == LEVEL_CHALLENGE) {
        return hubFindStartOrFirst(self, 5);
    }
    while (place != NULL) {
        s32 count = pathNodeCountPrev(place, base);

        for (s32 i = 0; i < count; i++) {
            HubPlace *door = pathNodeGetPrev(place, 0, base);

            if (door->kind == PLACE_DOOR_LEVEL) {
                s32 race = trackRowGetTrack(door->row);

                if (race == -1) {
                    s32 level = trackRowGetScene(door->row, 0);

                    if (level == from) {
                        return place;
                    }
                } else if (sceneIsOfTrack(from, race)) {
                    return place;
                }
            }
        }
        place = spawnerFindNext(self->places);
    }
    return hubFindStart(self, 0);
}

/* @implements ov1:020E3068 ds hubMakeExit
   an area that leads to a level; places of kind 6D that belong to it say where the player comes back */
void hubMakeExit(Hub *self, s32 level, HubPlace *place)
{
    void *area;
    ExitTrigger *trigger;
    u8 *base;
    s32 count;

    switch (level) {
    case LEVEL_WORLD_5:
    case LEVEL_CAVE:
        area = objectNewTagged(0x30, 0x1C);
        if (area != NULL) {
            area = triggerCylinderInit(area);
        }
        triggerCylinderSetHeight(area, (fx32) 0x80000000, 0x7800);
        break;
    case LEVEL_BOSS_LAST:
        area = objectNewTagged(0x30, 0x1C);
        if (area != NULL) {
            area = triggerCylinderInit(area);
        }
        triggerCylinderSetHeight(area, 0x6000, 0xC000);
        break;
    default:
        area = objectNewTagged(0x28, 0x1C);
        if (area != NULL) {
            area = triggerZoneInit2(area);
        }
        break;
    }
    triggerZonePlace(area, place->x, place->z, place->size, 0);
    trigger = (ExitTrigger *) objectNewTagged(sizeof(ExitTrigger), 0x1C);
    if (trigger != NULL) {
        trigger = exitTriggerInit(trigger);
    }
    exitTriggerSetLevel(trigger, level);
    triggerZoneAddAction(area, trigger);
    triggerSetAddZone(self->areas, area);
    base = spawnerGetFirst(gSetups);
    count = pathNodeCountNext(place, base);
    for (s32 i = 0; i < count; i++) {
        HubPlace *start = pathNodeGetNext(place, i, base);

        if (start->kind == PLACE_EXIT_START) {
            exitTriggerSetStart(trigger, start);
        }
    }
}

/* @implements ov1:020E3158 ds hubMakeExits
   the exits that have no door; before four things are won the way back to the island only says a text */
void hubMakeExits(Hub *self)
{
    s32 level;
    HubPlace *place;

    if (self->level->level == LEVEL_ISLAND || self->level->level == LEVEL_CAVE) {
        for (place = spawnerFindFirst(self->places, PLACE_DOOR_LEVEL); place != NULL; place = spawnerFindNext(self->places)) {
            level = trackRowGetScene(place->row, 0);

            if (level == LEVEL_CAVE || level == LEVEL_ISLAND || level == LEVEL_WORLD_5 || level == LEVEL_BOSS_LAST) {
                if (level == LEVEL_ISLAND) {
                    if (progressGetWizpigAmulet(PROGRESS) < 4) {
                        TextArea *area = (TextArea *) objectNewTagged(0x34, 0x1C);

                        if (area != NULL) {
                            area = textAreaInit(area);
                        }
                        triggerZonePlace(area, place->x, place->z, place->size, 0);
                        textAreaSetText(area, 0xFFC);
                        triggerSetAddZone(gAreas, area);
                    } else {
                        hubMakeExit(self, level, place);
                    }
                } else if (level == LEVEL_BOSS_LAST) {
                    hubMakeExit(self, progressHasStory(PROGRESS, 0x100) ? LEVEL_BOSS_LAST : 0xB1, place);
                } else {
                    hubMakeExit(self, level, place);
                }
            }
        }
    }
}

/* @implements ov1:020E322C ds hubPlacePlayer */
void hubPlacePlayer(Hub *self, s32 vehicle)
{
    HubPlace *place = hubFindStartFrom(self, gLastLevel);
    HubPlayer *player;

    gameChoices.kind = place->kind;
    gameChoices.links = place->links;
    gameChoices.range = place->range;
    gameChoices.group = place->group;
    gameChoices.x = place->x;
    gameChoices.y = place->y;
    gameChoices.z = place->z;
    gameChoices.number = place->number;
    gameChoices.heading = place->heading;
    gameChoices.buttons = 3;
    gameChoices.control = 2;
    gameTakeTuning(vehicle, 0);
    switch (vehicle) {
    case 0:
        gameChoices.kind = 0xF7;
        playTimeStart(gPlayTime, 3);
        break;
    case 1:
        gameChoices.kind = 0xF8;
        playTimeStart(gPlayTime, 4);
        break;
    case 2:
        gameChoices.kind = 0xF9;
        playTimeStart(gPlayTime, 5);
        break;
    default:
        gameChoices.kind = 0xF7;
        break;
    }
    gameChoices.control = 1;
    gameChoices.isComputer = 0;
    player = (HubPlayer *) objectListMakeFrom(self->objects, &gameChoices, 0);
    PLAYER = player;
    player->chooseEngine();
    racerSetSoundOn(PLAYER, TRUE);
    if (gameChoices.control == 1) {
        triggerSetAddVisitor(self->areas, player);
    }
}

/* @implements ov1:020E3308 ds hubRemovePlayer */
void hubRemovePlayer(Hub *self)
{
    triggerSetRemoveVisitor(self->areas, PLAYER);
    gNetRacerCount--;
    racerRemove(PLAYER);
    PLAYER = NULL;
    switch (gVehicle) {
    case 0:
        playTimeStop(gPlayTime, 3);
        break;
    case 1:
        playTimeStop(gPlayTime, 4);
        break;
    case 2:
        playTimeStop(gPlayTime, 5);
        break;
    }
}

/* @implements ov1:020E3370 ds hubUpdateTextures */
void hubUpdateTextures(Hub *self)
{
    waterPlacesStir(self->textures);
    waterPlacesUpdate(self->textures);
}

/* @implements ov1:020E3384 ds hubNodesInit */
HubNodes *hubNodesInit(HubNodes *self)
{
    self->vt = vtHubNodes;
    __cxa_vec_ctor(self->lists, 64, sizeof(HubNodeList), hubNodeListInit, hubNodeListDestroy);
    self->size = 64;
    return self;
}

/* @implements ov1:020E33B8 ds hubNodesDestroy */
HubNodes *hubNodesDestroy(HubNodes *self)
{
    __cxa_vec_cleanup(self->lists, 64, sizeof(HubNodeList), hubNodeListDestroy);
    return self;
}

/* @implements ov1:020E33D0 ds hubNodeListInit */
void *hubNodeListInit(void *list)
{
    HubNodeList *self = (HubNodeList *) list;

    self->head = NULL;
    self->tail = NULL;
    return self;
}

/* @implements ov1:020E33D8 ds hubNodeListDestroy */
void *hubNodeListDestroy(void *self)
{
    hubNodeListClear((HubNodeList *) self);
    return self;
}

/* @implements ov1:020E33E4 ds hubNodeListClear */
void hubNodeListClear(HubNodeList *self)
{
    while (self->head != NULL) {
        hubNodeListRemove(self, self->head);
    }
}

/* @implements ov1:020E33FC ds hubShapesClear */
void hubShapesClear(HubShapeList *self)
{
    while (self->head != NULL) {
        hubShapesRemove(self, self->head);
    }
}

/* @implements ov1:020E3414 ds hubNodesSlot
   the list a key belongs to; the size is a power of two */
s32 hubNodesSlot(HubNodes *self, s32 key)
{
    return (self->size - 1) & key;
}

/* @implements ov1:020E3420 ds hubNodeListRemove */
void hubNodeListRemove(HubNodeList *self, HubNode *node)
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
        HubNode *at = self->head;

        while (at->next != node) {
            at = at->next;
        }
        at->next = node->next;
    }
    node->next = NULL;
}

/* @implements ov1:020E3470 ds hubShapesRemove */
void hubShapesRemove(HubShapeList *self, HubShape *shape)
{
    if (self->head == self->tail) {
        self->head = NULL;
        self->tail = NULL;
    } else if (self->head == shape) {
        self->head = shape->next;
        self->head->prev = NULL;
    } else if (self->tail == shape) {
        HubShape *prev = shape->prev;

        self->tail = prev;
        prev->next = NULL;
    } else {
        HubShape *prev = shape->prev;
        HubShape *next = shape->next;

        prev->next = next;
        next->prev = prev;
    }
    shape->next = NULL;
    shape->prev = NULL;
    self->count--;
}

typedef struct { void *vt; } HubFiles;

/* @implements ov1:020E34B4 ds hubFilesDestroy */
HubFiles *hubFilesDestroy(HubFiles *self)
{
    self->vt = vtHubFiles;
    assetListBuild(self);
    return self;
}

/* @implements ov1:020E34C8 ds hubFilesIsPlayer */
BOOL hubFilesIsPlayer(HubFiles *self, s32 character)
{
    if (character == gameChoices.character) {
        return TRUE;
    }
    return FALSE;
}

/* @implements ov1:020E34DC ds hubFilesChoose
   what need not be loaded: the characters that nobody plays, and of the two sets of five pictures all but the one
   that shows how far the player has come */
void hubFilesChoose(HubFiles *self)
{
    u32 count;

    for (s32 character = 1; character < 13; character++) {
        if (!hubFilesIsPlayer(self, character)) {
            racerFilesAdd(self, character, 7, 1);
        }
    }
    assetListRemove(self, 0x98, TRUE);

    count = 0;
    if (progressWorldIs(PROGRESS, 0x8)) {
        count++;
    }
    if (progressWorldIs(PROGRESS, 0x800)) {
        count++;
    }
    if (progressWorldIs(PROGRESS, 0x80)) {
        count++;
    }
    if (progressWorldIs(PROGRESS, 0x8000)) {
        count++;
    }
    switch (count) {
    case 0:
        assetListAdd(self, 0x719, FALSE);
        assetListAdd(self, 0x71A, FALSE);
        assetListAdd(self, 0x71B, FALSE);
        assetListAdd(self, 0x71C, FALSE);
        break;
    case 1:
        assetListAdd(self, 0x717, FALSE);
        assetListAdd(self, 0x71A, FALSE);
        assetListAdd(self, 0x71B, FALSE);
        assetListAdd(self, 0x71C, FALSE);
        break;
    case 2:
        assetListAdd(self, 0x717, FALSE);
        assetListAdd(self, 0x719, FALSE);
        assetListAdd(self, 0x71B, FALSE);
        assetListAdd(self, 0x71C, FALSE);
        break;
    case 3:
        assetListAdd(self, 0x717, FALSE);
        assetListAdd(self, 0x719, FALSE);
        assetListAdd(self, 0x71A, FALSE);
        assetListAdd(self, 0x71C, FALSE);
        break;
    case 4:
        assetListAdd(self, 0x717, FALSE);
        assetListAdd(self, 0x719, FALSE);
        assetListAdd(self, 0x71A, FALSE);
        assetListAdd(self, 0x71B, FALSE);
        break;
    }

    count = 0;
    if (progressHas(PROGRESS, 0x40)) {
        count++;
    }
    if (progressHas(PROGRESS, 0x400)) {
        count++;
    }
    if (progressHas(PROGRESS, 0x1000)) {
        count++;
    }
    if (progressHas(PROGRESS, 0x100)) {
        count++;
    }
    switch (count) {
    case 0:
        assetListAdd(self, 0x1031, FALSE);
        assetListAdd(self, 0x1032, FALSE);
        assetListAdd(self, 0x1033, FALSE);
        assetListAdd(self, 0x1034, FALSE);
        break;
    case 1:
        assetListAdd(self, 0x71F, FALSE);
        assetListAdd(self, 0x1032, FALSE);
        assetListAdd(self, 0x1033, FALSE);
        assetListAdd(self, 0x1034, FALSE);
        break;
    case 2:
        assetListAdd(self, 0x71F, FALSE);
        assetListAdd(self, 0x1031, FALSE);
        assetListAdd(self, 0x1033, FALSE);
        assetListAdd(self, 0x1034, FALSE);
        break;
    case 3:
        assetListAdd(self, 0x71F, FALSE);
        assetListAdd(self, 0x1031, FALSE);
        assetListAdd(self, 0x1032, FALSE);
        assetListAdd(self, 0x1034, FALSE);
        break;
    case 4:
        assetListAdd(self, 0x71F, FALSE);
        assetListAdd(self, 0x1031, FALSE);
        assetListAdd(self, 0x1032, FALSE);
        assetListAdd(self, 0x1033, FALSE);
        break;
    }
    if (progressHas(PROGRESS, 0x10000)) {
        assetListRemove(self, 0x1034, FALSE);
    }
    racerFilesEnd(self);
}

}
