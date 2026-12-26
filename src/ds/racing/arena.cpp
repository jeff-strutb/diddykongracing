/* arena.cpp: the scene of the games with other rules than a race: eggs, balloons, treasure and the races for coins. It is made
   from the level's file; its states are the words before the start, the game, the end with the places, and the way out. */
#include "ds.h"
#include "nitro.h"
#include "arena.h"

extern "C" {

#define ARENA_EGGS_TO_WIN 3
#define ARENA_COINS_TO_WIN 5
#define ARENA_TREASURE_TO_WIN 10
#define ARENA_END_FRAMES 450
enum { WIDGET_PLACE = 0xD, WIDGET_ITEM = 0xE, WIDGET_LIVES = 0x19, WIDGET_COINS = 0x18, WIDGET_RACER = 0x1C };

/* the parts of an egg that decide who was first */
struct ArenaEgg : PictureThing {
    u8 padA4[0x48];
    s32 player;                         /* 0EC */
    u8 padF0[0x2C];
    u32 laidTime;                       /* 11C */
};

typedef struct { u8 pad00[0x57]; u8 shown; } ArenaPicture;
typedef struct { u8 pad00[0xA0]; s32 lives; } ArenaRacerWidget;

extern MethodBlock arenaStatesBlock;
extern const Method arenaEggHatched0B, arenaLeave1, arenaWaitFade2, arenaFinish3, arenaRace4, arenaWaitFade5, arenaLeave6, arenaWaitFade7,
    arenaLeave8, arenaWaitFade9, arenaLeave10, arenaIntro11, arenaEggInNest12;
extern u8 vtArena[];
extern u8 arenaEmptyText[];
extern u8 gOverInternet;                                   /* memory is short */
extern void *gScreenObjects;                                /* the things of the screen */
extern void *gNodes;                                /* lights */
extern s32 gameSlots[ARENA_RACERS];
extern ArenaName gameNames[ARENA_RACERS];
extern ArenaResult gRaceTimes[ARENA_RACERS];
extern u8 gameOptions[2];                                /* loudness of music and sounds */
extern u8 gameProgress[];
extern u8 gCarEngineUsed[2];
extern u8 gGameRules;

void OS_WaitVBlankIntr(void);
void collidersRun(void *boxes);
void gameModeBeginPicture(Arena *self);
void bgSetInit(void *textures);
void trackPartsSetFog(void *track, s32 a);
void cameraControlInit(void *cameras);
void cameraControlChange(ArenaCameras *self, IntroCamera *camera, s32 how, fx32 speed, s32 a);
void cameraControlUpdate(ArenaCameras *self, fx32 *x, fx32 *y, fx32 *z, Mtx43 *matrix);
void cameraGetPlaces(void *camera, const Vec *eye, Vec *target);
IntroCamera *orbitCameraInit(void *self, ArenaRacer *racer, fx32 height, s32 angle, fx32 distance, fx32 a, void *ground);
BOOL netSessionAreAll(u16 players);
void netMessagesReceive(void *net);
void netBarrierSet(void *net, s32 a);
void netMessagesListen(void *net, s32 kind, void *function, void *arg);
BOOL assetFind(s32 file);
void *assetExtraGet(s32 file);
void spawnerInit(void *setups);
void spawnerSetFile(void *setups, void *file);
void spawnerWakeNear(void *setups, void *things);
void spawnerSleepFar(void *setups);
void spawnerWakeGroup(void *setups, void *things, s32 kind);
void objectListInit(void *things);
void objectListUpdate(void *things, void *setups);
void hitMeshesClear2(void);
void spriteListInit(void *sprites);
void spriteListDraw(void *sprites);
void spriteListClean(void *sprites);
void objListsInit(s32 a);
void objListFinish(void);
void objListFinishSub(void);
void objLoadMain(void);
void objLoadSub(void);
void *textGet(s32 text, s32 a);
void touchInit(void);
void touchAsk(void);
void touchRead(s32 a, s32 b);
void vramInit(void);
void vramSetLayout(s32 a);
void padAddUser(void *buttons, InputLink *link, s32 order);
void padRemoveUser(void *buttons, InputLink *link);
void padReadUser(void *buttons, InputLink *link);
void drawBudgetNextFrame(void);
void mainSceneInit(ArenaFrames *self);
void colliderListInit(void *boxes);
void soundUpdate(void);
void soundRunDriver(void);
void musicPlay(s32 music, s32 volume, s32 a, s32 frames);
void musicStart(s32 music, s32 volume, s32 a);
void musicStop(s32 frames);
void musicUpdate(void);
s32 musicIsOver(void);
BOOL musicIsRequested(void);
void musicSetTempo(fx32 speed);
void soundEffectsInit(void);
void soundEffectsUpdate(void);
void soundStop(s32 sound);
void soundStopAll(void);
void soundSetVolume(s32 sound, fx32 volume);
void soundSetEffectsVolume(fx32 volume, s32 frames);
BOOL soundGetEffectsVolume(void);
void soundSetListener(const Vec *ear, const Vec *ahead, s32 a);
void soundSetSample(void *file, s16 id, s32 a);
void waterPlacesMake(void *nodes);
void *heapMakeInPlain(void *address, u32 size);
void *objectNewTagged(u32 size, s32 group);
void trapsClear(void);
void trapsUpdate(void);
s32 racerGetItemNumber(ArenaRacer *self);
void racerDriveOut(ArenaRacer *self);
void gameFindName(s32 player);
void characterGetPicture(s32 character, s32 *picture, s32 *palette);
void gameSetCourse(ArenaFrames *frames);
void gameSetBodies(void *boxes);
void gameSetNextScene(s32 scene);
BOOL freezeIsOn(void);
void progressCountRace(void *self);
void progressCountWin(void *self);
s16 voiceGetSound(s32 voice);
u32 sceneGetClearColour(s32 level);
void playTimeStart(void *self, s32 what);
void playTimeStop(void *self, s32 what);
void playTimePause(void *self);
void playTimeResume(void *self);
void gameSceneInit(Arena *self);
void gameSceneStartWipe(Arena *self, s32 a, s32 b, s32 c, s32 d);
void gameSceneMoveWipe(Arena *self);
BOOL gameSceneIsWiping(Arena *self);
void gameSceneFade(Arena *self);
ArenaLevel *sceneGetData(s32 level);
void *trackInit(void *self, ArenaFrames *frames, void *file, s32 a, void *nodes);
void trackScrollUpdate(void *track);
void nameTagsInit(void);
void nameTagsAdd(ArenaName *name, ArenaRacer *racer, s32 picture, fx32 size);
void nameTagsUpdate(void);
void pauseMenuSetEnabled(void *thing, s32 a);
void pauseSetEnabled(s32 a);
void netRaceInit(ArenaStream *self);
void *netRaceNextLeft(ArenaStream *self);
void netRaceOpen(ArenaStream *self);
void netRaceRun(ArenaStream *self);
void coursePathInit(void *path);
void coursePathMake(void *path, void *setups);
void hudWidgetSetSpin(void *widget, s32 a);
BOOL hudExists(void);
void hudCreate(void);
void hudUpdate(void);
void *hudAdd(s32 widget, s32 x, s32 y, s32 a, s32 b, s32 c, s32 d, fx32 e);
ArenaRacerWidget *hudAddFor(s32 widget, s32 player, s32 x, u16 y, s32 a, s32 b, s32 c, s32 d, fx32 e);
void hudSetSlide(s32 a, s32 b, fx32 c);
ArenaPicture *hudFind(s32 widget, s32 player);
void hudTextSet(void *widget, void *image);
void hudRacerMeasure(ArenaRacerWidget *self);
void hudRacerSetFace(ArenaRacerWidget *self, s32 picture, s32 palette, BOOL own);
void hudRacerSetName(ArenaRacerWidget *self, ArenaName *name);
void hudRacerSetPointPicture(s32 picture, s32 palette);
void hudRacerSetPointStep(s32 a);
void *mapInit(void *self);
void mapUpdate(ArenaMap *self);
void mapStartById(ArenaMap *self, s32 file, s32 a, s32 b, void *setups);
void mapUpdateBackground(ArenaMap *self);
void mapSetScroll(ArenaMap *self, s32 a, s32 b);
void mapSetWhich(ArenaMap *self, s32 a);
s32 racerPictureFile(s32 player);
void nodeTableMake(void *lights);

void arenaFindBases(Arena *self);
void arenaRemoveEggs(Arena *self);
void arenaRunState(Arena *self);
void arenaMakeResults(Arena *self);
void arenaUpdateHud(Arena *self);
void arenaOnEggs(Arena *self, u8 *message);
void arenaOnBank(Arena *self, u8 *message);
void arenaOnOut(Arena *self, u8 *message);
void arenaOnNew(Arena *self, u8 *message);
void arenaOnNest(Arena *self, u8 *message);
void arenaOnDrop(Arena *self, u8 *message);
void arenaOnEnd(Arena *self, u8 *message);

#define ARENA_NEXT_DIFFERS(self, index, own) methodDiffers(&(self)->nextState, &arenaStatesBlock.state[index], &own)

static inline void arenaLoadVoice(s32 file, s32 voice)
{
    void *sound = assetExtraGet(file);

    soundSetSample(sound, voiceGetSound(voice), 0);
}

static inline BOOL arenaIsBalloons(void)
{
    BOOL is = TRUE;

    if (gLevel != LEVEL_BALLOONS2 && gLevel != LEVEL_BALLOONS) {
        is = FALSE;
    }
    return is;
}

/* @implements ov0:020EC98C ds arenaInit */
Arena *arenaInit(Arena *self)
{
    void *track;

    gameSceneInit(self);
    self->vt = vtArena;
    objectListInit(self->signs);
    objectListInit(self->things);
    nodeTableMake(self->lights);
    spawnerInit(self->setups);
    colliderListInit(self->boxes);
    mainSceneInit(&self->frames);
    spriteListInit(self->sprites);
    bgSetInit(self->textures);
    inputLinkInit(&self->input);
    cameraControlInit(self->cameras);
    netRaceInit(&self->stream);
    coursePathInit(self->path);
    self->level = sceneGetData(gLevel);
    self->nextScene = 3;
    if (gLevel == LEVEL_EGGS) {
        gVehicle = 2;
    }
    self->coinRace = 0;
    if (sceneIsCoinRace(gLevel)) {
        self->coinRace = 1;
    }
    vramInit();
    vramSetLayout(1);
    objListsInit(0);
    gObjects = self->things;
    gScreenObjects = self->signs;
    gSprites = self->sprites;
    gNodes = self->lights;
    if (!gOverInternet) {
        self->frames.begin(heapMakeInPlain((void *) 0x021013A0, 0x43C00));
    } else {
        self->frames.begin(NULL);
    }
    self->frames.active = 1;
    gameSetCourse(&self->frames);
    gameSetBodies(self->boxes);
    gCameras = (ArenaCameras *) self->cameras;
    gCoursePath = self->path;
    spawnerSetFile(self->setups, assetGet(self->level->things));
    gSetups = self->setups;
    waterPlacesMake(self->nodes);
    heapNameNext(0x21);
    track = objectNew(0x2C);
    if (track != NULL) {
        ArenaLevel *level = self->level;

        track = trackInit(track, &self->frames, assetGet(level->ground), level->sky, self->nodes);
    }
    self->track = track;
    gTrack = self->track;
    self->frame = 0;
    self->drawn = 0;
    gameSceneStartWipe(self, 1, 1, 0, 0);
    if (self->level->fog != 0) {
        trackPartsSetFog(self->track, self->level->fog);
    }
    GX_SetGraphicsMode(1, 4, 1);
    GX_SetVisiblePlane(0x11);
    G2_BlendNone();
    reg_G2_BG3CNT = (u16) ((reg_G2_BG3CNT & 0x43) | 0x4084);
    G3X_AlphaBlend(1);
    G3X_AntiAlias(1);
    G3X_SetShading(0);
    G3X_SetClearColor(sceneGetClearColour(gLevel), 0, 0x7FFF, 0x3F, 1);
    G3_ViewPort(0, 0, 255, 191);
    G3_SwapBuffers(0, 1);
    G2_SetBGPriority(reg_G2_BG0CNT, 1);
    G2_SetBGPriority(reg_G2_BG3CNT, 2);
    GXS_SetGraphicsMode(0);
    GXS_SetVisiblePlane(0x11);
    G2_SetBGPriority(reg_G2S_DB_BG0CNT, 3);
    musicStart(self->level->music, gameOptions[0], 0);
    touchInit();
    padAddUser(gPad, &self->input, 0xB);
    self->map = NULL;
    if (self->level->map != -1) {
        void *map;

        heapNameNext(0x1B);
        map = objectNew(0x184);
        if (map != NULL) {
            map = mapInit(map);
        }
        self->map = (ArenaMap *) map;
        mapStartById(self->map, self->level->map, 0, 1, self->setups);
        mapSetWhich(self->map, 1);
        switch (gLevel) {
        case LEVEL_EGGS:
            mapSetScroll(self->map, 0, 0);
            break;
        case LEVEL_BALLOONS:
        case LEVEL_BALLOONS2:
            mapSetScroll(self->map, 0, 0);
            break;
        case LEVEL_TREASURE:
            mapSetScroll(self->map, 0, 0);
            break;
        }
        gMainBack = self->map->font;
    }
    if (self->coinRace) {
        coursePathMake(self->path, self->setups);
    }
    spawnerWakeNear(self->setups, self->things);
    if (self->coinRace) {
        spawnerWakeGroup(self->setups, self->things, 0x65);
    }
    if (gGameRules || gLevel == LEVEL_BALLOONS || gLevel == LEVEL_BALLOONS2) {
        spawnerWakeGroup(self->setups, self->things, 0x67);
    }
    self->localPlayer = ARENA_NOBODY;
    arenaMakeRacers(self);
    arenaMakeHud(self);
    switch (self->level->number) {
    case LEVEL_TREASURE:
        arenaFindBases(self);
        break;
    case LEVEL_EGGS:
        arenaFindBases(self);
        arenaRemoveEggs(self);
        break;
    }
    if (self->coinRace) {
        self->coinPlaces = 0;
        for (ThingSetup *place = spawnerFindFirst(gSetups, 0x75); place != NULL; place = spawnerFindNext(gSetups)) {
            self->coinPlaces++;
        }
        self->lastCoinPlace = -1;
    }
    self->winSign = NULL;
    self->over = 0;
    self->watchCamera = NULL;
    self->watchFrom = 0;
    self->resultMusic = 0;
    netRaceOpen(&self->stream);
    if (gNet != NULL) {
        netBarrierSet(gNet, 0);
        netMessagesListen(gNet, 0x1D, (void *) arenaOnEggs, self);
        netMessagesListen(gNet, 0x1E, (void *) arenaOnBank, self);
        netMessagesListen(gNet, 0x1F, (void *) arenaOnOut, self);
        netMessagesListen(gNet, 0x1B, (void *) arenaOnNew, self);
        netMessagesListen(gNet, 0x1C, (void *) arenaOnNest, self);
        netMessagesListen(gNet, 0x1A, (void *) arenaOnDrop, self);
        netMessagesListen(gNet, 7, (void *) arenaOnEnd, self);
    }
    for (s32 i = 0; i < ARENA_RACERS; i++) {
        if (netSessionIsConnected(i)) {
            gameFindName(i);
        }
        gRaceTimes[i].place = -1;
    }
    self->leave = 0;
    objectListMakeOwn(self->signs, 0xEC, 2, 0, 0, 0);
    arenaSetNextScene(self, 0x13);
    for (s32 i = 0; i < 2; i++) {
        gCarEngineUsed[i] = 0;
    }
    arenaSetState(self, arenaIntro11);
    arenaRunState(self);
    trapsClear();
    soundEffectsInit();
    arenaLoadVoice(0x10FA, 0);
    arenaLoadVoice(0x10FB, 1);
    arenaLoadVoice(0x10FC, 2);
    arenaLoadVoice(0x10FD, 3);
    playTimeStart(gPlayTime, 6);
    switch (gVehicle) {
    case 0:
        playTimeStart(gPlayTime, 3);
        break;
    case 1:
        playTimeStart(gPlayTime, 4);
        break;
    case 2:
        playTimeStart(gPlayTime, 5);
        break;
    }
    pauseSetEnabled(0);
    return self;
}

/* @implements ov0:020ED050 ds arenaFindBases
   each nest or base by the number of the place at the start that it belongs to */
void arenaFindBases(Arena *self)
{
    s32 count = spawnerGetFirst(self->setups);

    for (ThingSetup *base = spawnerFindFirst(self->setups, 0x69); base != NULL; base = spawnerFindNext(self->setups)) {
        self->bases[pathNodeGetPrev(base, 0, count)->value] = base;
    }
}

/* @implements ov0:020ED098 ds arenaRemoveEggs
   the fewer racers, the fewer eggs */
void arenaRemoveEggs(Arena *self)
{
    s32 count;
    void *egg;

    switch (gNetRacerCount) {
    case 4:
        count = 1;
        break;
    case 2:
    case 3:
        count = 2;
        break;
    case 1:
        count = 3;
        break;
    default:
        count = 1;
        break;
    }
    egg = objectListFindKind(gObjects, 0x74);
    for (s32 i = 0; i < count; i++) {
        objectKill((Thing *) egg);
        egg = objectListFindNext(gObjects);
    }
}

/* @implements ov0:020ED0F4 ds arenaRemoveSigns */
void arenaRemoveSigns(Arena *self)
{
    if (self->intro != NULL) {
        ArenaIntro *intro = self->intro;

        if (intro != NULL) {
            arenaIntroDestroy(intro);
            objectFree(intro);
        }
        self->intro = NULL;
    }
    if (self->winSign != NULL) {
        self->winSign->destroy();
    }
}

/* @implements ov0:020ED12C ds arenaUpdate
   one picture: messages, sounds, the state, the things, the camera and the drawing */
void arenaUpdate(Arena *self)
{
    Mtx43 matrix;
    s32 frame;
    fx32 x, y, z;
    BOOL both, first;

    OS_WaitVBlankIntr();
    frame = self->frame;
    if (self->map != NULL) {
        mapUpdateBackground(self->map);
    }
    objListFinish();
    objListFinishSub();
    objLoadMain();
    objLoadSub();
    touchAsk();
    if (gNet != NULL) {
        netMessagesReceive(gNet);
    }
    drawBudgetNextFrame();
    hitMeshesClear2();
    soundUpdate();
    musicUpdate();
    soundEffectsUpdate();
    gameSceneMoveWipe(self);
    gameSceneFade(self);
    touchRead(0, 0);
    padReadUser(gPad, &self->input);
    netRaceRun(&self->stream);
    objectListUpdate(self->signs, NULL);
    both = FALSE;
    first = FALSE;
    if (!freezeHas(4) && ARENA_NEXT_DIFFERS(self, 10, arenaLeave10)) {
        first = TRUE;
    }
    if (first && ARENA_NEXT_DIFFERS(self, 9, arenaWaitFade9)) {
        both = TRUE;
    }
    if (both) {
        arenaRunState(self);
        arenaUpdateThings(self);
        if (self->level->things != 0) {
            spawnerWakeNear(self->setups, self->things);
            spawnerSleepFar(self->setups);
        }
        objectListUpdate(self->things, self->setups);
        if (self->map != NULL && !freezeIsOn()) {
            mapUpdate(self->map);
        }
        trapsUpdate();
        playTimeResume(gPlayTime);
    } else {
        playTimePause(gPlayTime);
        BOOL leaves = TRUE;

        if (ARENA_NEXT_DIFFERS(self, 8, arenaLeave8) && ARENA_NEXT_DIFFERS(self, 7, arenaWaitFade7)) {
            leaves = FALSE;
        }
        if (leaves) {
            arenaRunState(self);
        }
    }
    arenaUpdateHud(self);
    both = FALSE;
    first = FALSE;
    if (!freezeHas(2) && hudExists() && ARENA_NEXT_DIFFERS(self, 6, arenaLeave6)) {
        first = TRUE;
    }
    if (first && ARENA_NEXT_DIFFERS(self, 5, arenaWaitFade5)) {
        both = TRUE;
    }
    if (both) {
        hudUpdate();
    }
    if (freezeHas(~4)) {
        spriteListClean(self->sprites);
    } else {
        spriteListDraw(self->sprites);
    }
    if (!freezeHas(4)) {
        cameraControlUpdate(gCameras, &x, &y, &z, &matrix);
    } else {
        ArenaCameras *cameras = gCameras;

        matrix = ((ArenaCamera *) cameras->current)->matrix;
        Vec eye = cameras->eye;
        x = eye.x;
        y = eye.y;
        z = eye.z;
    }
    {
        Vec eye;
        Vec target;
        Vec ahead;

        eye.x = x;
        eye.y = y;
        eye.z = z;
        cameraGetPlaces(gCameras->current, &eye, &target);
        VEC_Subtract(&target, &eye, &ahead);
        soundSetListener(&eye, &ahead, 0);
    }
    trackScrollUpdate(self->track);
    gGround->draw(x, y, z, &matrix);
    self->drawn = 1;
    collidersRun(gColliders);
    soundRunDriver();
    if (self->frame == frame) {
        OS_WaitVBlankIntr();
    }
}

/* @implements ov0:020ED458 ds arenaRunState */
void arenaRunState(Arena *self)
{
    self->entered = 0;
    if (self->nextState != self->state) {
        self->entered = 1;
        self->state = self->nextState;
        self->ticks = 0;
    }
    (((Thing *) self)->*self->nextState)();
    self->ticks++;
}

/* @implements ov0:020ED4EC ds arenaIntroState
   state: the words before the start */
void arenaIntroState(Arena *self)
{
    if (self->entered) {
        void *intro = objectNewTagged(sizeof(ArenaIntro), 0x2A);

        if (intro != NULL) {
            intro = arenaIntroInit((ArenaIntro *) intro);
        }
        self->intro = (ArenaIntro *) intro;
    }
    arenaChooseSounds(self);
    if (self->coinRace) {
        arenaFollowCourse(self);
    }
    if (arenaIntroUpdate(self->intro, self)) {
        ArenaIntro *intro = self->intro;

        if (intro != NULL) {
            arenaIntroDestroy(intro);
            objectFree(intro);
        }
        self->intro = NULL;
        arenaSetState(self, arenaRace4);
    }
}

static inline void messageEggsMake(MessageEggs *self)
{
    self->head = 0x1D;
    self->head |= 0x40;
    self->head |= 0x80;
}
static inline void messageEggsAdd(MessageEggs *self, s32 player, s32 place, s32 score, s32 eggs)
{
    bitsWrite(self->bits, player * 6, place, 2);
    bitsWrite(self->bits, player * 6 + 2, score, 2);
    bitsWrite(self->bits, player * 6 + 4, eggs, 2);
}
static inline void messageBankMake(MessageBank *self, s32 player, s32 score, u32 time)
{
    self->head = 0x1E;
    self->head |= 0x40;
    self->head |= 0x80;
    bitsWrite(self->bits, 0, (u8) player, 3);
    bitsWrite(self->bits, 3, (u8) score, 5);
    bitsWrite(self->bits, 8, time, 0x20);
}

/* @implements ov0:020ED564 ds arenaRaceState
   state: the game goes on until the rule of the level says that it is over; the music is faster when somebody is near the end */
void arenaRaceState(Arena *self)
{
    BOOL hurry = FALSE;

    arenaChooseSounds(self);
    if (self->coinRace) {
        arenaFollowCourse(self);
    }
    switch (gLevel) {
    case LEVEL_EGGS:
        if (gRacers[playersGetLocal()]->score >= ARENA_EGGS_TO_WIN) {
            u32 third = 0;              /* when the player here, and the last of the others, laid the third egg */
            u32 otherThird = 0;
            u32 otherThirdBy = 0;
            u32 waiting = 0xFFFFFFFF;   /* the oldest egg in the nest of one with two */
            u32 waitingBy = 0;

            for (ArenaEgg *egg = (ArenaEgg *) objectListFindKind(gObjects, 0x74); egg != NULL;
                 egg = (ArenaEgg *) objectListFindNext(gObjects)) {
                s32 player = egg->player;

                if (player == ARENA_NOBODY) {
                    continue;
                }
                if (player == playersGetLocal() && STATE_IS(egg, arenaStatesBlock, 0, arenaEggHatched0B)
                    && egg->laidTime > third) {
                    third = egg->laidTime;
                    continue;
                }
                player = egg->player;
                if (player != playersGetLocal()) {
                    if (gRacers[egg->player]->score == 3 && STATE_IS(egg, arenaStatesBlock, 0, arenaEggHatched0B)
                        && egg->laidTime > otherThird) {
                        otherThird = egg->laidTime;
                        otherThirdBy = egg->player;
                    } else if (gRacers[egg->player]->score == 2 && STATE_IS(egg, arenaStatesBlock, 12, arenaEggInNest12)
                               && egg->laidTime < waiting) {
                        waiting = egg->laidTime;
                        waitingBy = egg->player;
                    }
                }
            }
            if (((third < otherThird || otherThird == 0) && third < waiting)
                || (third == otherThird && playersGetLocal() < otherThirdBy)
                || (third == waiting && playersGetLocal() < waitingBy)) {
                MessageEggs message;

                self->over = 1;
                self->placesShown = 0;
                self->overPlayers = 0xFFFF;
                arenaSortPlaces(self);
                messageEggsMake(&message);
                for (s32 i = 0; i < ARENA_RACERS; i++) {
                    ArenaRacer *racer = gRacers[i];

                    if (racer != NULL) {
                        s32 eggs = racer->eggsInNest;
                        s32 score = racer->score;

                        messageEggsAdd(&message, i, racer->place, score, eggs);
                    }
                }
                NET_SEND(message, NET_EVERYBODY);
                break;
            }
        }
        for (s32 i = 0; i < 4; i++) {
            if (gRacers[i] != NULL && gRacers[i]->score + gRacers[i]->eggsInNest >= ARENA_EGGS_TO_WIN) {
                hurry = TRUE;
                break;
            }
        }
        break;
    case LEVEL_BALLOONS:
    case LEVEL_BALLOONS2: {
        s32 left;
        BOOL lastBalloon;

        if (self->watchFrom != 0) {
            arenaWatchOthers(self);
        }
        left = 0;
        lastBalloon = FALSE;
        for (s32 i = 0; i < 4; i++) {
            if (gRacers[i] != NULL && gRacers[i]->score > 0) {
                left++;
                if (gRacers[i]->score == 1) {
                    lastBalloon = TRUE;
                }
                if (left > 1) {
                    break;
                }
            }
        }
        if (left <= 1) {
            s32 player = playersGetLocal();
            MessageOut message;

            u32 time = gRacers[player]->outTime;
            s32 score = gRacers[player]->score;

            messageOutMake(&message, player, score, 0, time, 0);
            NET_SEND(message, NET_EVERYBODY);
            self->over = 1;
            self->placesShown = 0;
            self->overPlayers |= 1 << player;
        }
        if (left <= 2 && lastBalloon) {
            hurry = TRUE;
        }
        break;
    }
    case LEVEL_TREASURE: {
        s32 player = playersGetLocal();

        if (gRacers[player] != NULL && gRacers[player]->coins != 0) {
            ThingSetup *base = self->bases[gameChoices[player].slot];

            fx32 z = gRacers[player]->pos.z - base->z;
            fx32 x = gRacers[player]->pos.x - base->x;
            fx32 radius = base->value;

            if (FX_MUL(x, x) + FX_MUL(z, z) < FX_MUL(radius, radius)) {
                MessageBank message;

                arenaBankCoins(self, player, gTime);
                messageBankMake(&message, player, gRacers[player]->score, gRacers[player]->bankTime);
                NET_SEND(message, NET_EVERYBODY);
            }
        }
        for (s32 i = 0; i < 4; i++) {
            if (gRacers[i] != NULL && gRacers[i]->score + gRacers[i]->coins >= ARENA_TREASURE_TO_WIN) {
                hurry = TRUE;
                break;
            }
        }
        break;
    }
    default:
        playersGetLocal();
        for (s32 i = 0; i < ARENA_RACERS; i++) {
            if (gRacers[i] != NULL) {
                if (gRacers[i]->coins >= ARENA_COINS_TO_WIN) {
                    self->over = 1;
                    self->placesShown = 0;
                    self->overPlayers |= 0xFFFF;
                }
                if (gRacers[i]->coins >= ARENA_COINS_TO_WIN - 1) {
                    hurry = TRUE;
                }
            }
        }
        break;
    }
    if (hurry) {
        musicSetTempo(0x1333);
    } else {
        musicSetTempo(0x1000);
    }
    if (self->over) {
        for (s32 i = 0; i < ARENA_RACERS; i++) {
            if (gRacers[i] != NULL) {
                gRacers[i]->finished = 1;
            }
        }
        arenaSetState(self, arenaFinish3);
    } else if ((gFrame & 0xF) == 0) {
        arenaSortPlaces(self);
    }
}

/* @implements ov0:020EDB50 ds arenaFinishState
   state: the camera goes round the first one; when all results are in, the places are shown; a button or fifteen seconds end it */
void arenaFinishState(Arena *self)
{
    if (self->entered) {
        ArenaRacer *racer;
        s32 angle;

        playTimeStop(gPlayTime, 1);
        arenaSortPlaces(self);
        for (s32 i = 0; i < ARENA_RACERS; i++) {
            if (gRacers[i] != NULL) {
                racerDriveOut(gRacers[i]);
            }
        }
        if (self->level->overMusic > 0) {
            musicPlay(self->level->overMusic, gameOptions[0], 0, 15);
        }
        self->cheer = soundPlaySimple(0xCD, 0x1000, 3, 1);
        angle = 0;
        if (gLevel == LEVEL_EGGS || gLevel == LEVEL_TREASURE) {
            racer = gRacers[playersGetLocal()];
            angle = FX_Atan2(gCameras->target.z - racer->pos.z, gCameras->target.x - racer->pos.x) + 0x4000;
        } else {
            racer = gRacers[gNetPlaces[0]];
        }
        if (self->watchCamera == NULL) {
            void *camera = objectNew(0xB8);

            if (camera != NULL) {
                camera = orbitCameraInit(camera, racer, 0x2800, angle, 0x32000, 0x1000, gGround->ground);
            }
            cameraControlChange(gCameras, (IntroCamera *) camera, 3, 0xCD, 0);
        } else {
            self->watchCamera->target = racer;
        }
        if (gNetPlaces[0] == playersGetLocal()) {
            soundPlaySimple(voiceGetSound(2), 0x1000, 4, 0);
        } else {
            soundPlaySimple(voiceGetSound(3), 0x1000, 4, 0);
        }
        padRemoveUser(gPad, &self->input);
        padAddUser(gPad, &self->input, 7);
    }
    arenaChooseSounds(self);
    if (netSessionAreAll(self->overPlayers) && !self->placesShown) {
        s32 place;

        self->placesShown = 1;
        arenaSortPlaces(self);
        for (s32 i = 0; i < ARENA_RACERS; i++) {
            if (gRacers[i] != NULL) {
                hudSendTo(WIDGET_RACER, i, 8, gRacers[i]->place + 1);
            }
        }
        place = gRacers[playersGetLocal()]->place;
        if (place == 0) {
            self->winSign = spriteListAddAt(gSprites, 0xCFE, 0xCFF, 0x70, 0x60, 0);
        } else {
            hudAdd(WIDGET_PLACE, 0x70, 0x60, 0, 0, 0, 0, 0);
            hudSend(WIDGET_PLACE, 0, place + 1);
            hudSend(WIDGET_PLACE, 3, 0);
        }
    }
    if (!self->resultMusic && !musicIsRequested() && musicIsOver()) {
        self->resultMusic = 1;
        if (self->level->resultMusic > 0) {
            musicPlay(self->level->resultMusic, gameOptions[0], 0, 15);
        }
    }
    if (self->cheer != 0) {
        fx32 volume = fxClamp(0x1000 - (self->ticks << 5), 0, 0x1000);

        if (volume == 0) {
            soundStop(self->cheer);
            self->cheer = 0;
        } else {
            soundSetVolume(self->cheer, volume);
        }
    }
    if (((self->input.pressed & 1) && self->ticks != 0) || self->ticks > ARENA_END_FRAMES || self->leave) {
        MessageEnd message;

        if (self->cheer != 0) {
            soundStop(self->cheer);
            self->cheer = 0;
        }
        message.head = 7;
        message.head |= 0x40;
        message.what = 5;
        NET_SEND(message, NET_EVERYBODY);
        arenaMakeResults(self);
        if (gRaceTimes[playersGetLocal()].place == 0) {
            progressCountRace(gameProgress);
        } else {
            progressCountWin(gameProgress);
        }
        arenaLeave(self);
    }
}

/* @implements ov0:020EDE70 ds arenaLeaveState
   state: music, sounds and picture fade */
void arenaLeaveState(Arena *self)
{
    void *menu;

    musicStop(30);
    soundSetEffectsVolume(0, 30);
    arenaStopRacers(self);
    gameSceneStartWipe(self, 1, 0, 0, 1);
    menu = objectListFindKind(self->signs, 0xEC);
    if (menu != NULL) {
        pauseMenuSetEnabled(menu, 0);
    }
    for (s32 i = 0; i < ARENA_RACERS; i++) {
        if (gRacers[i] != NULL) {
            gRaceTimes[i].place = gRacers[i]->place;
            gRaceTimes[i].total = -1;
        }
    }
    arenaSetState(self, arenaWaitFade2);
}

/* @implements ov0:020EDEE8 ds arenaWaitFadeState
   state: the next scene when all is dark and silent */
void arenaWaitFadeState(Arena *self)
{
    if (!gameSceneIsWiping(self) && musicIsOver() == 1 && !soundGetEffectsVolume()) {
        gameSetNextScene(self->nextScene);
        soundStopAll();
        soundSetEffectsVolume(FX_MulFunc(gameOptions[1] << 12, 0x20), 0);
    }
}

/* @implements ov0:020EDF2C ds arenaSetState */
void arenaSetState(Arena *self, Method next)
{
    self->nextState = next;
}

/* @implements ov0:020EDF44 ds arenaSetNextScene */
void arenaSetNextScene(Arena *self, s32 scene)
{
    self->nextScene = scene;
}

static inline void arenaSwap(s32 *a, s32 *b)
{
    s32 kept = *b;

    *b = *a;
    *a = kept;
}

/* @implements ov0:020EDF50 ds arenaMakeResults
   the places for the page of results, sorted once more by the rule of the level */
void arenaMakeResults(Arena *self)
{
    s32 order[ARENA_RACERS];
    s32 i;

    for (i = 0; i < ARENA_RACERS; i++) {
        ArenaRacer *racer = gRacers[i];

        if (racer != NULL) {
            gRaceTimes[i].place = racer->place;
            gRaceTimes[i].character = gameChoices[i].character;
            switch (gLevel) {
            case LEVEL_BALLOONS:
            case LEVEL_BALLOONS2:
                gRaceTimes[i].score = 0;
                break;
            case LEVEL_EGGS:
            case LEVEL_TREASURE:
                gRaceTimes[i].score = racer->score;
                break;
            default:
                gRaceTimes[i].score = gRacers[i]->coins;
                break;
            }
        } else {
            gRaceTimes[i].place = -1;
        }
        order[i] = i;
    }
    for (i = 0; i < ARENA_RACERS; i++) {
        s32 best = i;

        for (s32 j = i + 1; j < ARENA_RACERS; j++) {
            if (arenaIsBehind(order[best], order[j])) {
                best = j;
            }
        }
        arenaSwap(&order[i], &order[best]);
    }
    for (i = 0; i < ARENA_RACERS; i++) {
        s32 player = order[i];

        if (gRacers[player] != NULL) {
            gRaceTimes[player].place = i;
        } else {
            gRaceTimes[player].place = -1;
        }
    }
}

/* @implements ov0:020EE058 ds arenaLeave */
void arenaLeave(Arena *self)
{
    arenaSetState(self, arenaLeave1);
}

/* @implements ov0:020EE068 ds arenaDraw
   called at each picture of the screen */
void arenaDraw(Arena *self)
{
    if (self->drawn) {
        self->frames.frame(0);
        self->drawn = 0;
    }
    self->frame++;
    gameModeBeginPicture(self);
}

/* @implements ov0:020EE094 ds arenaMakeHud
   the numbers of the level's game, and a small field for each racer */
void arenaMakeHud(Arena *self)
{
    void *widget;
    s32 gap;
    BOOL own;
    s32 shown = 0;

    hudCreate();
    hudSetSlide(3, 0, 0xCD);
    hudWidgetSetSpin(hudAdd(WIDGET_ITEM, 0x1A, 0xA6, 0, 2, 3, 0, 0x333), 1);
    hudTextSet(hudAdd(0x16, 10, 0x32, 0, 1, 3, 0x3C, 0xCD), arenaEmptyText);
    widget = hudAdd(0x13, 10, 0x1E, 0, 4, 1, 0, 0xCD);
    hudTextSet(widget, textGet(0xFBE, 0));
    if (gLevel == LEVEL_TREASURE || self->coinRace) {
        hudAdd(WIDGET_COINS, 0x72, 7, 0, 3, 1, 0, 0xCD);
    } else if (gLevel == LEVEL_BALLOONS || gLevel == LEVEL_BALLOONS2) {
        hudAdd(WIDGET_LIVES, 0x72, 7, 0, 3, 1, 0, 0xCD);
        hudSend(WIDGET_LIVES, 0, 4);
        hudSend(WIDGET_LIVES, 3, 0);
    }
    if (gLevel == LEVEL_EGGS) {
        hudRacerSetPointPicture(0x87D, 0x87E);
        hudRacerSetPointStep(-1);
    } else if (gLevel == LEVEL_TREASURE || self->coinRace) {
        hudRacerSetPointPicture(0xE91, 0xE92);
        hudRacerSetPointStep(6);
    } else {
        hudRacerSetPointPicture(0xDF1, 0xDF2);
        hudRacerSetPointStep(-1);
    }
    gap = divideS32(0xC0 - gNetRacerCount * 0x18, gNetRacerCount + 1);
    for (s32 i = 0; i < ARENA_RACERS; i++) {
        if (gRacers[i] != NULL) {
            ArenaRacerWidget *field;
            s32 picture;
            s32 palette;

            field = hudAddFor(WIDGET_RACER, i, 0, gap + shown * (gap + 0x18), 1, 3, 3, 0, 0xCD);
            hudRacerSetName(field, &gameNames[i]);
            picture = racerPictureFile(i);
            own = FALSE;
            if ((gameSlots[i] == -1 && i != playersGetLocal()) || !netSessionIsConnected(i) || !assetFind(picture)) {
                characterGetPicture(gameChoices[i].character, &picture, &palette);
            } else {
                palette = 0x61E;
                own = TRUE;
            }
            hudRacerSetFace(field, picture, palette, own);
            if (gLevel == LEVEL_BALLOONS || gLevel == LEVEL_BALLOONS2) {
                field->lives = 4;
                hudRacerMeasure(field);
            }
            shown++;
        }
    }
    nameTagsInit();
    if (playersAreMany()) {
        for (s32 i = 0; i < ARENA_RACERS; i++) {
            if (gRacers[i] != NULL && i != playersGetLocal()) {
                nameTagsAdd(&gameNames[i], gRacers[i], racerPictureFile(i), 0x4CD);
            }
        }
    }
}

/* @implements ov0:020EE324 ds arenaUpdateHud
   the item of the player; the picture that another machine has sent */
void arenaUpdateHud(Arena *self)
{
    if (hudExists() && self->localPlayer >= 0) {
        s32 item = racerGetItemNumber(gRacers[self->localPlayer]);
        BOOL out;
        ArenaPicture *picture;

        if (item != self->item) {
            self->item = item;
            hudSend(WIDGET_ITEM, 0, item);
        }
        out = FALSE;
        if (arenaIsBalloons() && gRacers[self->localPlayer]->score == 0) {
            out = TRUE;
        }
        if (self->over || out) {
            hudSend(WIDGET_ITEM, 4, 0);
            hudSend(0x15, 4, 0);
        }
        picture = hudFind(0x16, -1);
        if (picture != NULL && !picture->shown) {
            void *image = netRaceNextLeft(&self->stream);

            if (image != NULL) {
                hudTextSet(picture, image);
                hudSend(0x16, 3, 0);
            }
        }
        nameTagsUpdate();
    }
}

}
