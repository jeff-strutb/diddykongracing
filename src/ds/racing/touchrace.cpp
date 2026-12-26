/* touchrace.cpp: the balloon touch challenge: the scene with its states (fading in, the text and Ready and Go,
   the ride, the result, leaving), the row of balloons that counts what was popped, and the two cameras: one looks
   along the rail, the other can be turned with the pen. */
#include "ds.h"
#include "nitro.h"
#include "touchrace.h"

extern "C" {

extern u8 vtTouchRace[];
/* The states it is put into or compared with, one constant for each place that names one. */
extern const TouchState touchRaceToldLeave, touchRaceFadedIntro, touchRaceInitFadeIn, touchRacePlayedResult, touchRaceStartedPlay,
    touchRaceShownLeave, touchRaceIsLeaving, touchRaceIsResult;
const TouchState touchRaceIsLeaving = &TouchRace::touchRaceStateLeave;
const TouchState touchRaceShownLeave = &TouchRace::touchRaceStateLeave;
const TouchState touchRaceStartedPlay = &TouchRace::touchRaceStatePlay;
const TouchState touchRacePlayedResult = &TouchRace::touchRaceStateResult;
const TouchState touchRaceInitFadeIn = &TouchRace::touchRaceStateFadeIn;
const TouchState touchRaceFadedIntro = &TouchRace::touchRaceStateIntro;
const TouchState touchRaceToldLeave = &TouchRace::touchRaceStateLeave;
const TouchState touchRaceIsResult = &TouchRace::touchRaceStateResult;
extern const TouchBlend __ptmf_null;     /* none */
typedef struct { s32 y[5]; } TouchRowGaps;
/* the record of the finish line in the placement file */
typedef struct { u8 pad00[0x14]; fx32 heading, width; } FinishPlace;
extern const TouchRowGaps touchRowGaps;       /* 0 2 9 E 14: added to the height of each row of balloons */
extern s32 purseId;              /* the number of the purse, -1 before there is one */
extern u8 penObjectsOn;               /* balloons and coins answer to the pen */
extern fx32 touchCameraLastHeight;             /* how high the camera was */
extern u8 gMirroredTracks;

/* functions that touchrace.h does not know */
void drawSetMirrored(s32 a);
BOOL drawIsMirrored(void);               /* the picture is mirrored */
fx32 fxSinCos(fx32 angle, fx32 *c);        /* sine, and the cosine in c */
BOOL flatLinesCross(TouchPoint *a, TouchPoint *b, TouchPoint *from, TouchPoint *to, TouchPoint *where);
void bgSetLoadNumber(void *back, s32 file, s32 screen);
void bgSetScroll(void *back, s32 x, s32 y);
void bgSetUpdate(void *back);
void bgSetFlush(void *back);
void cameraControlUpdateOther(void *cameras, void *camera);
void cameraGetAngles(void *camera, Vec *at);
void *pathAheadCameraInit(void *self, s32 a, s32 b, fx32 speed, void *places);
void *pathFixedCameraInit(void *self, s32 a, s32 b, fx32 speed, void *places);
fx32 pathCameraGetPart(void *camera);       /* how much of the path is behind it */
void pathCameraSetPart(void *camera, fx32 part);
void cameraSetTarget(void *camera, fx32 x, fx32 y, fx32 z);
void *objectListFindNext(void *list);
void spriteSetFlags(void *sprite, u32 flags);
void spriteSetFrame(void *sprite, s32 frame);
void textFromAscii(const char *text, u16 *out);
s32 textWidth(u16 *text, s32 font); /* its width */
void musicSetTempo(fx32 volume);
s32 musicIsRequested(void);
void soundSetRange(fx32 distance);
void *arrayNewTagged(u32 size, s32 tag);
void arrayFree(void *p);
void progressAddBalloon(void *progress);
void progressAddCoins(void *progress, s32 coins);
void progressSetCoinsWon(void *progress, s32 race);
void progressSetPlace(void *progress, s32 adventure, s32 race, s32 medal);
void sceneMakerDestroy(void *maker);
BOOL gameSceneIsFading(void *self);         /* the screens grow dark or bright */
/* whether the pen moved since the last frame, and how far */
#define PEN_MOVED(dx, dy) ((BOOL (*)(s32 *, s32 *)) touchGetMove)(dx, dy)
BOOL hudGet(void);
void *hudFind(s32 part, s32 a);
s32 hudNumberGet(void *panel);
void *nodeTableMake(void *zones);
void *nodeTableUnmake(void *zones);
void *nodeChainClear(void *shapes);

/* touchobjects.cpp */
void carpetPlace(TouchCarpet *self, Mtx43 *mtx, Vec *pos);
BOOL touchCoinIsHeld(TouchCoin *self);
void touchCoinLetGo(TouchCoin *self);

void touchRaceStart(TouchRace *self);
void touchRaceFreeIcons(TouchRace *self);
void touchRaceDrawIcons(TouchRace *self);
void touchRaceUpdate(TouchRace *self);
void touchRaceSetState(TouchRace *self, TouchState state);
void touchRaceUseRailCamera(TouchRace *self);
void touchRaceUseFreeCamera(TouchRace *self);
TouchIntro *touchIntroInit(TouchIntro *self);
TouchIntro *touchIntroDestroy(TouchIntro *self);
BOOL touchIntroUpdate(TouchIntro *self, TouchRace *race);
TouchOutro *touchOutroInit(TouchOutro *self);
TouchOutro *touchOutroDestroy(TouchOutro *self);
BOOL touchOutroUpdate(TouchOutro *self, TouchRace *race);

/* @implements ov0:020EFFC0 ds touchRaceInit */
TouchRace *touchRaceInit(TouchRace *self)
{
    void *world;

    gameSceneInit(self);
    self->vt = vtTouchRace;
    objectListInit(self->screenObjects);
    objectListInit(self->objects);
    nodeTableMake(self->zones);
    spawnerInit(self->places);
    colliderListInit(self->shapes);
    mainSceneInit(&self->ground);
    spriteListInit(self->sprites);
    self->buttonsNext = 0;
    self->buttonsPrev = 0;
    self->buttonsHeld = 0;
    self->buttonsPressed = 0;
    self->buttonsMask = 0x2FFF;
    cameraControlInit(self->cameras);
    __cxa_vec_ctor(self->backs, 2, sizeof(self->backs[0]), bgSetInit, bgSetDestroy);
    triggerSetInit(self->areas);
    self->level = (TouchLevel *) sceneGetData(gLevel);
    gLastLevel = self->level->level;
    self->nextLevel = 3;

    vramInit();
    vramSetBanks(2, 1);
    vramMakeHeap(2, 5);
    vramSetBanks(4, 0x20);
    vramMakeHeap(4, 4);
    vramSetBanks(3, 4);
    vramMakeHeap(3, 5);
    vramSetBanks(5, 0x100);
    vramMakeHeap(5, 4);
    vramSetBanks(0, 0xA);
    vramMakeHeap(0, 8);
    vramSetBanks(1, 0x10);
    vramMakeHeap(1, 4);
    objListsInit(0);

    gObjects = self->objects;
    gScreenObjects = self->screenObjects;
    gSprites = self->sprites;
    gNodes = (HubNodes *) self->zones;
    drawSetMirrored(gMirroredTracks);
    self->ground.load(NULL);
    self->ground.useBoxes = 1;
    gameSetCourse(&self->ground);
    gameSetBodies(self->shapes);
    gCameras = (HubCameras *) self->cameras;
    gAreas = self->areas;
    spawnerSetFile(self->places, assetGet(self->level->places));
    gSetups = self->places;
    waterPlacesMake(self->textures, self->places);
    world = objectNewTagged(0x2C, 0x21);
    if (world != NULL) {
        TouchLevel *level = self->level;
        world = trackInit(world, &self->ground, assetGet(level->model), level->sky, self->textures);
    }
    self->world = world;
    gTrack = self->world;
    if (self->level->fog != NULL) {
        trackPartsSetFog(self->world, self->level->fog);
    }
    self->frame = 0;

    GX_SetDispSelect(0);
    GX_SetGraphicsMode(1, 3, 1);
    reg_G2_BG3CNT = (u16) ((reg_G2_BG3CNT & 0x43) | 0x4084);
    G3X_AlphaBlend(TRUE);
    G3X_AntiAlias(TRUE);
    G3X_SetShading(0);
    G3X_SetClearColor(0, 0, 0x7FFF, 0x3F, TRUE);
    G3_ViewPort(0, 0, 255, 191);
    G3_SwapBuffers(0, 1);
    bgSetLoadNumber(self->backs[0], 0x57, 0);
    bgSetScroll(self->backs[0], 0, 0);
    bgSetFlush(self->backs[0]);
    boxLoadChars(self->backs[0], 0x1F);
    G2_SetBGPriority(reg_G2_BG0CNT, 1);
    G2_SetBGPriority(reg_G2_BG3CNT, 2);
    G2_SetBGPriority(reg_G2_BG1CNT, 0);
    GXS_SetGraphicsMode(0);
    bgSetLoadNumber(self->backs[1], 0x56, 1);
    bgSetScroll(self->backs[1], 0, 0);
    bgSetFlush(self->backs[1]);
    touchInit();
    padAddUser(gPad, &self->buttonsPrev, 0xB);
    self->icons = NULL;
    spawnerWakeNear(self->places, self->objects);
    touchRaceStart(self);
    objectListMakeOwn(self->screenObjects, 0xEC, 2, 0, 0, 0);
    pauseSetEnabled(0);
    self->intro = NULL;
    self->outro = NULL;
    self->drum = 0;
    self->drumVolume = 0;
    self->isDrumRising = TRUE;
    musicStart(self->level->music, OPTION_MUSIC, 0);
    musicSetTempo(0x1333);
    musicAddZones(self->areas, self->places, 0, 0x5A);
    soundEffectsInit();
    soundSetRange(0x32000);
    touchRaceSetState(self, (TouchState) touchRaceInitFadeIn);
    touchRaceUpdate(self);
    return self;
}

/* @implements ov0:020F03B0 ds touchRaceStart
   the cameras, the carpet, the finish line, the balloons and coins, the purse, and on the lower screen the places for
   fifty balloons with a medal at those that win one */
void touchRaceStart(TouchRace *self)
{
    Vec eye;
    Mtx43 view;
    TouchRowGaps gaps;
    fx32 c;
    TouchCamera *camera;
    HubPlace *place;
    HubObject *object;
    fx32 s, half;
    u32 n;
    s32 medal, row;

    camera = (TouchCamera *) objectNewTagged(sizeof(TouchCamera), 0x18);
    if (camera != NULL) {
        camera = (TouchCamera *) pathAheadCameraInit(camera, 0, 0x19, 0x3D7, self->places);
    }
    self->railCamera = camera;
    camera = (TouchCamera *) objectNewTagged(sizeof(TouchCamera), 0x18);
    if (camera != NULL) {
        camera = (TouchCamera *) pathFixedCameraInit(camera, 0, 0x19, 0x3D7, self->places);
    }
    self->freeCamera = camera;
    self->isFree = 0;
    pathCameraSetPart(self->railCamera, 0xF5C);
    cameraControlChange(gCameras, self->railCamera, 0, 0, 0);
    cameraControlUpdate(gCameras, &eye.x, &eye.y, &eye.z, &view);
    self->carpet = (TouchCarpet *) objectListMakeOwn(gObjects, KIND_CARPET, 4, 0, 0, 0);
    triggerSetAddVisitor(gAreas, self->carpet);
    self->lastPos.x = eye.x;
    self->lastPos.z = eye.z;
    self->laps = 0;

    place = spawnerFindFirst(gSetups, 0xCE);
    s = fxSinCos(0x40000 - ((FinishPlace *) place)->heading, &c);
    half = ((FinishPlace *) place)->width >> 1;
    self->finishA.x = place->x + FX_MulFunc(c, half);
    self->finishA.z = place->z + FX_MulFunc(-s, half);
    self->finishB.x = place->x + FX_MulFunc(-c, half);
    self->finishB.z = place->z + FX_MulFunc(s, half);

    object = (HubObject *) objectListFindKind(self->objects, KIND_TOUCH_BALLOON);
    self->balloonsLeft = 0;
    while (object != NULL) {
        object->show(FALSE);
        object = (HubObject *) objectListFindNext(self->objects);
        self->balloonsLeft++;
    }
    object = (HubObject *) objectListFindKind(self->objects, KIND_TOUCH_COIN);
    self->coinsLeft = 0;
    while (object != NULL) {
        object->show(FALSE);
        object = (HubObject *) objectListFindNext(self->objects);
        self->coinsLeft++;
    }
    self->coins = self->coinsLeft;
    self->balloons = self->balloonsLeft;
    self->heldCoin = NULL;
    self->purse = (TouchPurse *) objectListMakeOwn(self->objects, KIND_PURSE, 4, 0xE8, 0xC0, 0);
    purseId = self->purse->id;
    penObjectsOn = FALSE;

    self->icons = (TouchIcon *) arrayNewTagged(self->balloons * sizeof(TouchIcon), 0x23);
    gaps = touchRowGaps;
    n = 0;
    for (s32 i = 0; i < 5; i++) {
        for (s32 j = 0; j < 10; j++) {
            if (n < self->balloons) {
                self->icons[n].x = 0x12 + j * 0x18;
                self->icons[n].y = 0x1E + i * 0x20 + gaps.y[i];
                self->icons[n].isShown = FALSE;
            }
            n++;
        }
    }
    self->balloonIcon = (TouchSprite *) spriteListAddAt(gSprites, 0x9BD, 0x9BE, -0x30, -0x30, 1);
    medal = progressGetPlace(PROGRESS, gameKind, trackOfScene(self->level->level));
    row = divideS32(self->level->silver - 1, 10);
    self->silverIcon = (TouchSprite *) spriteListAddAt(gSprites, 0x10B0, 0x10B3,
                                                     (self->level->silver - 1 - row * 10) * 0x18 + 8,
                                                     row * 0x20 + 0x14 + gaps.y[row], 1);
    if (medal >= 0) {
        spriteSetFlags(self->silverIcon, 4);
    }
    row = divideS32(self->level->gold - 1, 10);
    self->goldIcon = (TouchSprite *) spriteListAddAt(gSprites, 0x10B1, 0x10B4,
                                                   (self->level->gold - 1 - row * 10) * 0x18 + 8,
                                                   row * 0x20 + 0x14 + gaps.y[row], 1);
    if (medal >= 1) {
        spriteSetFlags(self->goldIcon, 4);
    }
    self->bestIcon = (TouchSprite *) spriteListAddAt(gSprites, 0x10B2, 0x10B5, 0xDF, 0xA7, 1);
    if (medal == 2) {
        spriteSetFlags(self->bestIcon, 4);
    }
    self->isPenUsed = TRUE;
}

/* @implements ov0:020F075C ds touchRaceFreeIcons */
void touchRaceFreeIcons(TouchRace *self)
{
    if (self->icons != NULL) {
        arrayFree(self->icons);
    }
}

/* @implements ov0:020F0770 ds touchRaceDrawIcons */
void touchRaceDrawIcons(TouchRace *self)
{
    for (u32 i = 0; i < self->balloons; i++) {
        TouchIcon *icon = &self->icons[i];

        if (icon->isShown == TRUE) {
            spriteDrawAt(self->balloonIcon, icon->x, icon->y, 0);
        }
    }
}

/* @implements ov0:020F07B0 ds touchRaceDraw
   one picture of the scene; while the game is paused only the camera, and a coin in the hand is let go */
void touchRaceDraw(TouchRace *self)
{
    s32 frame;
    Mtx43 view;
    fx32 x, y, z;
    TouchCamera *camera;

    if (self->frame & 1) {
        OS_WaitVBlankIntr();
    }
    OS_WaitVBlankIntr();
    bgSetFlush(self->backs[0]);
    bgSetFlush(self->backs[1]);
    frame = self->frame;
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
    touchRead(NULL, NULL);
    padReadUser(gPad, &self->buttonsPrev);
    objectListUpdate(self->screenObjects, NULL);

    if (!freezeIsOn()) {
        Vec eye, at, way;

        if (self->state != touchRaceIsResult) {
            G2S_SetBlendAlpha(0, 4, 6, 10);
        }
        touchRaceUpdate(self);
        if (self->level->places != 0) {
            spawnerWakeNear(self->places, self->objects);
            spawnerSleepFar(self->places);
        }
        objectListUpdate(self->objects, self->places);
        collidersRun(gColliders);
        waterPlacesStir(self->textures);
        waterPlacesUpdate(self->textures);
        trackScrollUpdate(self->world);
        cameraControlUpdate(gCameras, &x, &y, &z, &view);
        eye.x = x;
        eye.y = y;
        eye.z = z;
        cameraGetPlaces(gCameras->current, &eye, &at);
        VEC_Subtract(&at, &eye, &way);
        soundSetListener(&eye, &way, 0);
    } else {
        TouchCameras *cameras;

        if (self->heldCoin != NULL) {
            touchCoinLetGo(self->heldCoin);
            self->heldCoin = NULL;
        }
        if (self->state == touchRaceIsLeaving) {
            touchRaceUpdate(self);
        }
        cameras = TOUCH_CAMERAS;
        view = cameras->current->mtx;
        Vec eye = cameras->pos;
        x = eye.x;
        y = eye.y;
        z = eye.z;
    }
    switch (self->isFree) {             /* the carpet follows the rail whichever camera is used */
    case 0:
        camera = self->railCamera;
        break;
    default:
        camera = self->railCamera;
        break;
    }
    carpetPlace(self->carpet, &camera->rail, &camera->pos);
    triggerSetUpdate(self->areas);
    if (hudGet()) {
        hudUpdate();
    }
    gGround->draw(x, y, z, &view);
    bgSetUpdate(self->backs[0]);
    bgSetUpdate(self->backs[1]);
    if (freezeIsOn()) {
        spriteListClean(self->sprites);
    } else {
        spriteListDraw(self->sprites);
    }
    savingSignUpdate(gSavingSign, 0);
    soundRunDriver();
    if (self->frame == frame) {
        OS_WaitVBlankIntr();
    }
}

/* @implements ov0:020F0A34 ds touchRaceUpdate
   counts the laps by the finish line, then does what the state asks and moves Ready and Go */
void touchRaceUpdate(TouchRace *self)
{
    TouchPoint now;

    self->isEntered = FALSE;
    if (self->state != self->oldState) {
        self->isEntered = TRUE;
        self->oldState = self->state;
    }
    now.x = gCameras->pos.x;
    now.z = gCameras->pos.z;
    if (flatLinesCross(&self->finishA, &self->finishB, &self->lastPos, &now, NULL)) {
        self->laps++;
    }
    self->lastPos.x = now.x;
    self->lastPos.z = now.z;
    (self->*self->state)();
    if (self->intro != NULL && touchIntroUpdate(self->intro, self)) {
        TouchIntro *intro = self->intro;

        if (intro != NULL) {
            touchIntroDestroy(intro);
            objectFree(intro);
        }
        self->intro = NULL;
    }
}

/* @implements ov0:020F0B2C ds touchRaceStateFadeIn */
void touchRaceStateFadeIn(TouchRace *self)
{
    if (self->isEntered) {
        gameSceneStartWipe(self, 1, 1, 0, 0);
        gameSceneFadeInMain(self, 0);
        gameSceneFadeInSub(self, 0);
        GX_SetVisiblePlane(0x13);
        GXS_SetVisiblePlane(0x14);
    }
    if (!gameSceneIsFading(self)) {
        touchRaceSetState(self, (TouchState) touchRaceFadedIntro);
    }
}

static inline BOOL touchIntroHasStarted(TouchIntro *self)
{
    BOOL hasStarted = TRUE;

    if (self->state != INTRO_GO && self->state != INTRO_DONE) {
        hasStarted = FALSE;
    }
    return hasStarted;
}

/* @implements ov0:020F0BA0 ds touchRaceStateIntro
   from Go on balloons and coins can be touched, and the purse comes out */
void touchRaceStateIntro(TouchRace *self)
{
    if (self->isEntered) {
        TouchIntro *intro = (TouchIntro *) objectNewTagged(sizeof(TouchIntro), 0x2A);

        if (intro != NULL) {
            intro = touchIntroInit(intro);
        }
        self->intro = intro;
    }
    if (self->intro == NULL || touchIntroHasStarted(self->intro)) {
        self->purse->state = PURSE_COMES;
        for (TouchBalloon *balloon = (TouchBalloon *) objectListFindKind(self->objects, KIND_TOUCH_BALLOON);
             balloon != NULL; balloon = (TouchBalloon *) objectListFindNext(self->objects)) {
            balloon->isOn = TRUE;
        }
        for (TouchCoin *coin = (TouchCoin *) objectListFindKind(self->objects, KIND_TOUCH_COIN); coin != NULL;
             coin = (TouchCoin *) objectListFindNext(self->objects)) {
            coin->isOn = TRUE;
        }
        penObjectsOn = TRUE;
        touchRaceSetState(self, (TouchState) touchRaceStartedPlay);
    }
}

static inline BOOL touchRaceAnyPopped(TouchRace *self)
{
    TouchBalloon *balloon = (TouchBalloon *) objectListFindKind(self->objects, KIND_TOUCH_BALLOON);
    BOOL isPopping = FALSE;

    while (balloon != NULL) {
        if (balloon->isPopped) {
            isPopping = TRUE;
            break;
        }
        balloon = (TouchBalloon *) objectListFindNext(self->objects);
    }
    return isPopping;
}

static inline void touchCameraGoLevel(TouchCamera *self, TouchCamera *with)
{
    self->way = with->way;
}

/* @implements ov0:020F0C54 ds touchRaceStatePlay
   counts what is popped, until two laps are done or nothing is left; the faster the camera goes down the faster it
   flies; the pen turns the view, and half a second without it the camera looks ahead again */
void touchRaceStatePlay(TouchRace *self)
{
    Vec at;
    s32 dy, dx;
    bool isHeld;
    TouchCoin *coin;
    BOOL isPopping, isDragging;
    fx32 height, fall, speed;
    TouchCamera *camera;

    if (self->laps == 2 || (self->coinsLeft == 0 && self->balloonsLeft == 0)) {
        touchRaceSetState(self, (TouchState) touchRacePlayedResult);
    }
    coin = (TouchCoin *) objectListFindKind(self->objects, KIND_TOUCH_COIN);
    isHeld = FALSE;
    self->heldCoin = NULL;
    while (coin != NULL) {
        if (touchCoinIsHeld(coin)) {
            isHeld = TRUE;
            self->heldCoin = coin;
            break;
        }
        coin = (TouchCoin *) objectListFindNext(self->objects);
    }
    isPopping = touchRaceAnyPopped(self);
    if (!isPopping && self->isPopping) {
        u32 popped;

        self->icons[self->balloons - self->balloonsLeft].isShown = TRUE;
        self->balloonsLeft--;
        popped = TOUCH_BALLOONS - self->balloonsLeft;
        if (popped == self->level->silver || popped == self->level->gold || popped == TOUCH_BALLOONS) {
            soundPlaySimple(0x23, 0x1000, 3, 0);
            if (self->drum) {
                soundSetVolume(self->drum, self->drumVolume);
                self->isDrumRising = TRUE;
            } else {
                self->drumVolume = 0x19A;
                self->drum = soundPlaySimple(0xCD, self->drumVolume, 3, 1);
                self->isDrumRising = TRUE;
            }
        }
        self->isPenUsed = FALSE;
    }
    if (self->drum) {
        if (self->isDrumRising) {
            self->drumVolume = fxStep(self->drumVolume, 0xC00, 0x19A);
            soundSetVolume(self->drum, self->drumVolume);
            if (self->drumVolume == 0xC00) {
                self->isDrumRising = FALSE;
            }
        } else {
            self->drumVolume = fxStep(self->drumVolume, 0, 0x29);
            soundSetVolume(self->drum, self->drumVolume);
            if (self->drumVolume == 0) {
                soundStop(self->drum);
                self->drum = 0;
            }
        }
    }
    self->isPopping = isPopping;

    height = gCameras->pos.y;
    fall = touchCameraLastHeight - height;
    touchCameraLastHeight = height;
    speed = fxClamp(FX_MulFunc(fall, 0xA000), -0x800, 0x800) + 0x1000;
    if (gameKind == 2) {
        speed = FX_MulFunc(speed, 0x1333);
    }
    camera = TOUCH_CAMERAS->current;
    camera->speed = FX_MulFunc(0x3D7, speed);

    isDragging = PEN_MOVED(&dx, &dy);
    if (drawIsMirrored()) {
        dx = -dx;
    }
    if (!self->isPenUsed) {
        self->isPenUsed = touchIsPressed();
        isDragging = self->isPenUsed;
    }
    if (!isHeld && !isPopping) {
        if (isDragging) {
            self->idle = 0;
            if (self->isFree != 1) {
                touchRaceUseFreeCamera(self);
                self->isFree = 1;
            }
        } else {
            self->idle++;
            if (self->isFree == 1 && self->idle > 30) {
                touchRaceUseRailCamera(self);
                self->isFree = 0;
            }
        }
    }
    if (self->isFree == 1) {
        touchCameraGoLevel(self->railCamera, self->freeCamera);
        cameraControlUpdateOther(gCameras, self->railCamera);
        if (self->isPenUsed) {
            cameraGetAngles(self->railCamera, &at);
            Vec look = self->freeCamera->look;
            if (isDragging == TRUE && !isHeld && !isPopping) {
                dx <<= 10;
                dy <<= 10;
                look.x -= dy;
                look.y -= dx;
            }
            look.x = fxClamp(look.x, at.x - 0x20000, at.x + 0x20000);
            cameraSetTarget(camera, look.x, look.y, look.z);
        }
    }
    touchRaceDrawIcons(self);
}

/* @implements ov0:020F0F9C ds touchRaceStateResult
   shows what was reached; then the medal, the coins and the first silver medal's golden balloon go to the saved game */
void touchRaceStateResult(TouchRace *self)
{
    BOOL isPopping;

    if (self->isEntered) {
        TouchOutro *outro;
        TouchCoin *coin;

        if (self->drum) {
            soundStop(self->drum);
        }
        outro = (TouchOutro *) objectNewTagged(sizeof(TouchOutro), 0x2A);
        if (outro != NULL) {
            outro = touchOutroInit(outro);
        }
        self->outro = outro;
        touchRaceUseRailCamera(self);
        self->purse->state = PURSE_GOES;
        hudSend(PANEL_COINS, 4, 0);
        pauseSetEnabled(0);
        coin = (TouchCoin *) objectListFindKind(self->objects, KIND_TOUCH_COIN);
        self->heldCoin = NULL;
        while (coin != NULL) {
            coin->isOn = FALSE;
            if (touchCoinIsHeld(coin)) {
                touchCoinLetGo(coin);
            }
            coin = (TouchCoin *) objectListFindNext(self->objects);
        }
        for (TouchBalloon *balloon = (TouchBalloon *) objectListFindKind(self->objects, KIND_TOUCH_BALLOON);
             balloon != NULL; balloon = (TouchBalloon *) objectListFindNext(self->objects)) {
            balloon->isOn = FALSE;
        }
        penObjectsOn = FALSE;
    }
    isPopping = touchRaceAnyPopped(self);
    if (!isPopping && self->isPopping) {
        u32 popped;

        self->icons[self->balloons - self->balloonsLeft].isShown = TRUE;
        self->balloonsLeft--;
        popped = TOUCH_BALLOONS - self->balloonsLeft;
        if (popped == self->level->silver || popped == self->level->gold || popped == TOUCH_BALLOONS) {
            soundPlaySimple(0x23, 0x1000, 3, 0);
        }
    }
    self->isPopping = isPopping;
    touchRaceDrawIcons(self);
    if (touchOutroUpdate(self->outro, self) && !gameSceneIsFading(self)) {
        if (gameKind == 0 || gameKind == 2) {
            BOOL isNew = FALSE;
            u32 popped;

            self->nextLevel = trackGetWorld(trackOfScene(gLevel));
            popped = self->balloons - self->balloonsLeft;
            if (popped >= self->level->silver) {
                s32 race = trackOfScene(self->level->level);
                s32 medal, coins;

                if (!progressHasCoins(PROGRESS, race)) {
                    progressSetCoinsWon(PROGRESS, race);
                    progressAddBalloon(PROGRESS);
                    isNew = TRUE;
                    self->nextLevel = 0x92;
                }
                medal = 0;
                if (popped >= self->level->gold) {
                    medal = 1;
                    if (popped == TOUCH_BALLOONS) {
                        medal = 2;
                    }
                }
                if (medal > progressGetPlace(PROGRESS, gameKind, race)) {
                    progressSetPlace(PROGRESS, gameKind, race, medal);
                    isNew = TRUE;
                }
                coins = hudNumberGet(hudFind(PANEL_COINS, -1));
                if (coins != 0) {
                    progressAddCoins(PROGRESS, coins);
                    isNew = TRUE;
                }
            }
            if (!progressHas(PROGRESS, FLAG_TOUCH_EXPLAINED)) {
                progressSet(PROGRESS, FLAG_TOUCH_EXPLAINED);
                isNew = TRUE;
            }
            if (isNew) {
                saveGame();
            }
        }
        touchRaceSetState(self, (TouchState) touchRaceShownLeave);
    }
}

/* @implements ov0:020F1200 ds touchRaceStateLeave
   when the screens are dark and all is silent, on to the next level */
void touchRaceStateLeave(TouchRace *self)
{
    if (self->isEntered) {
        musicStop(30);
        soundSetEffectsVolume(0, 30);
        gameSceneStartWipe(self, 1, 0, 0, 1);
        pauseSetEnabled(0);
    }
    touchRaceDrawIcons(self);
    if (!gameSceneIsWiping(self) && musicIsOver() == 1 && soundGetEffectsVolume() == 0) {
        gameSetNextScene(self->nextLevel);
        soundStopAll();
        soundSetEffectsVolume(FX_MulFunc(OPTION_EFFECTS << 12, 0x20), 0);
    }
}

/* @implements ov0:020F1280 ds touchRaceSetState */
void touchRaceSetState(TouchRace *self, TouchState state)
{
    self->state = state;
}

/* @implements ov0:020F1298 ds touchRaceSetNextLevel */
void touchRaceSetNextLevel(TouchRace *self, s32 level)
{
    self->nextLevel = level;
}

/* @implements ov0:020F12A4 ds touchRaceLeave */
void touchRaceLeave(TouchRace *self)
{
    touchRaceSetState(self, (TouchState) touchRaceToldLeave);
}

/* @implements ov0:020F12B4 ds touchRaceVBlank */
void touchRaceVBlank(TouchRace *self)
{
    HubGround *ground = &self->ground;

    ground->update(self->frame);
    gameModeBeginPicture(self);
    self->frame++;
}

static inline void touchRaceEnd(TouchRace *self)
{
    TouchIntro *intro;
    TouchOutro *outro;
    void *world;

    self->vt = vtTouchRace;
    if (self->isFree == 1) {
        TouchCamera *camera = self->railCamera;

        if (camera != NULL) {
            camera->free();
        }
    } else {
        TouchCamera *camera = self->freeCamera;

        if (camera != NULL) {
            camera->free();
        }
    }
    cameraControlDrop(gCameras);
    intro = self->intro;
    if (intro != NULL) {
        if (intro != NULL) {
            touchIntroDestroy(intro);
            objectFree(intro);
        }
        self->intro = NULL;
    }
    outro = self->outro;
    if (outro != NULL) {
        if (outro != NULL) {
            touchOutroDestroy(outro);
            objectFree(outro);
        }
        self->outro = NULL;
    }
    touchRaceFreeIcons(self);
    bgSetClear(self->backs[0]);
    bgSetClear(self->backs[1]);
    triggerSetDeleteZones(self->areas);
    hudRemove();
    padRemoveUser(gPad, &self->buttonsPrev);
    world = self->world;
    if (world != NULL) {
        trackPartsDestroy(world);
        objectFree(world);
    }
    objectListEmpty(self->objects);
    objectListEmpty(self->screenObjects);
    spriteListRemoveAll(self->sprites, 1);
    objListsEnd();
    vramEnd();
    musicInit(0);
    reg_GX_POWCNT |= 0x8000;
    drawSetMirrored(0);
    triggerSetDestroy(self->areas);
    __cxa_vec_cleanup(self->backs, 2, sizeof(self->backs[0]), bgSetDestroy);
    cameraControlDestroy(self->cameras);
    spriteListDestroy(self->sprites);
    mainSceneDestroy(&self->ground);
    nodeChainClear(self->shapes);
    waterPlacesDestroy(self->textures);
    spawnerDestroy(self->places);
    nodeTableUnmake(self->zones);
    objectListDestroy(self->objects);
    objectListDestroy(self->screenObjects);
    gameSceneDestroyBase(self);
}

/* @implements ov0:020F12D8 ds touchRaceDestroy */
TouchRace *touchRaceDestroy(TouchRace *self)
{
    touchRaceEnd(self);
    return self;
}

/* @implements ov0:020F146C ds touchRaceDelete */
TouchRace *touchRaceDelete(TouchRace *self)
{
    touchRaceEnd(self);
    objectFree(self);
    return self;
}

/* @implements ov0:020F1608 ds touchRaceUseRailCamera */
void touchRaceUseRailCamera(TouchRace *self)
{
    if (self->isFree != 0) {
        self->isFree = 0;
        touchCameraGoLevel(self->railCamera, self->freeCamera);
        cameraControlChange(gCameras, self->railCamera, 2, 0x29, 14);
    }
}

/* @implements ov0:020F1648 ds touchRaceUseFreeCamera
   it goes on from where the other one looks */
void touchRaceUseFreeCamera(TouchRace *self)
{
    if (self->isFree != 1) {
        TouchCameras *cameras;

        self->isFree = 1;
        self->freeCamera->way = self->railCamera->way;
        cameraControlChange(gCameras, self->freeCamera, 1, 0, 8);
        cameras = TOUCH_CAMERAS;
        cameraSetTarget(self->freeCamera, cameras->look.x, cameras->look.y, cameras->look.z);
        TOUCH_CAMERAS->blend = __ptmf_null;
    }
}

/* @implements ov0:020F16B4 ds touchIntroInit
   the text is shown until it has been read once */
TouchIntro *touchIntroInit(TouchIntro *self)
{
    self->state = INTRO_READY;
    if (gameKind == 0 && !progressHas(PROGRESS, FLAG_TOUCH_EXPLAINED)) {
        self->state = INTRO_TEXT;
    }
    self->oldState = 0;
    return self;
}

/* @implements ov0:020F16E4 ds touchIntroDestroy */
TouchIntro *touchIntroDestroy(TouchIntro *self)
{
    if (self->sign != NULL) {
        self->sign->release();
        self->sign = NULL;
    }
    return self;
}

/* @implements ov0:020F16FC ds touchIntroUpdate
   Ready stands until the camera is close to the finish line, Go comes when it crosses it; TRUE when Go has left */
BOOL touchIntroUpdate(TouchIntro *self, TouchRace *race)
{
    BOOL isEntered;

    if (self->state == INTRO_DONE) {
        return TRUE;
    }
    isEntered = FALSE;
    if (self->state != self->oldState) {
        self->oldState = self->state;
        self->frames = 0;
        isEntered = TRUE;
    }
    switch (self->state) {
    case INTRO_TEXT:
        if (isEntered) {
            TouchCamera *camera = TOUCH_CAMERAS->current;

            pathCameraSetPart(camera, 0xF5C);
            camera->speed = 0;
            self->text = (TouchText *) objectListMakeOwn(gObjects, 0xEE, 4, 0, 0, 0);
            textBoxSetText(self->text, 0x110F);
            self->text->screen = 0;
            self->text->back = race->backs[0];
            self->text->style = 0x1F;
            G2_SetBlendAlpha(2, 1, 9, 7);
        }
        if (self->text->isRead) {
            objectKill(self->text);
            self->text = NULL;
            self->state = INTRO_READY;
        }
        break;
    case INTRO_READY: {
        TouchCamera *camera = TOUCH_CAMERAS->current;

        if (isEntered) {
            hudCreate();
            hudAdd(PANEL_COINS, 0xCA, 0xB2, 0, 3, 0, 0, 0x19A);
            pauseSetEnabled(1);
            pathCameraSetPart(camera, 0xF5C);
            camera->speed = 4;
        }
        camera->speed = fxStep(camera->speed, 0x3D7, 0x171);
        if (self->frames == 0 && pathCameraGetPart(camera) >= 0xFAE) {
            self->sign = (TouchSprite *) spriteListAddAt(gSprites, 0x8F6, 0x901, 0x78, 0x60, 0);
            soundPlaySimple(0x64, 0x1000, 0, 0);
            self->frames = 1;
        } else if (self->frames == 1 && race->laps == 1) {
            self->sign->release();
            self->sign = (TouchSprite *) spriteListAddAt(gSprites, 0x8F7, 0x902, 0x78, 0x60, 0);
            hudSend(PANEL_COINS, 3, 0);
            soundPlaySimple(0x63, 0x1000, 0, 0);
            self->state = INTRO_GO;
        }
        break;
    }
    case INTRO_GO:
        if (isEntered) {
            self->frames = 0;
        }
        if (self->sign != NULL) {
            fx32 x = self->sign->x;
            fx32 y = self->sign->y;

            if (x == 0x78000 && y == -0x28000) {
                self->sign->release();
                self->sign = NULL;
                self->state = INTRO_DONE;
            } else {
                x = fxStep(x, 0x78000, 0x5000);
                y = fxStep(y, -0x28000, 0x5000);
                self->sign->moveTo(x, y);
            }
        }
        break;
    }
    return FALSE;
}

/* @implements ov0:020F1924 ds touchOutroInit */
TouchOutro *touchOutroInit(TouchOutro *self)
{
    self->oldState = 0;
    self->medalLeft = NULL;
    self->medal = NULL;
    self->medalRight = NULL;
    self->balloon = NULL;
    self->balloonText = NULL;
    self->coin = NULL;
    self->coinText = NULL;
    self->sound = 0;
    self->volume = 0x1000;
    self->state = OUTRO_START;
    self->isLoud = FALSE;
    return self;
}

/* @implements ov0:020F194C ds touchOutroDestroy */
TouchOutro *touchOutroDestroy(TouchOutro *self)
{
    if (self->medalLeft != NULL) {
        self->medalLeft->release();
        self->medalLeft = NULL;
    }
    if (self->medal != NULL) {
        self->medal->release();
        self->medal = NULL;
    }
    if (self->medalRight != NULL) {
        self->medalRight->release();
        self->medalRight = NULL;
    }
    if (self->balloon != NULL) {
        self->balloon->release();
        self->balloon = NULL;
    }
    if (self->balloonText != NULL) {
        self->balloonText->release();
        self->balloonText = NULL;
    }
    if (self->coin != NULL) {
        self->coin->release();
        self->coin = NULL;
    }
    if (self->coinText != NULL) {
        self->coinText->release();
        self->coinText = NULL;
    }
    return self;
}

/* @implements ov0:020F19C4 ds touchOutroUpdate
   the medals come down, the one that was won in the middle, the numbers of balloons and coins from the sides; TRUE when
   the player goes on */
BOOL touchOutroUpdate(TouchOutro *self, TouchRace *race)
{
    u16 wide[7];
    char text[6];
    BOOL isEntered = FALSE;

    self->frames++;
    if (self->state != self->oldState) {
        self->oldState = self->state;
        self->frames = 0;
        isEntered = TRUE;
    }
    if (self->sound) {
        if (!self->isLoud) {
            self->volume = fxStep(self->volume, 0x1000, 0x7B);
            soundSetVolume(self->sound, self->volume);
            if (self->volume == 0x1000) {
                self->isLoud = TRUE;
            }
        } else {
            self->volume = fxStep(self->volume, 0, 0x1D);
            if (self->volume != 0) {
                soundSetVolume(self->sound, self->volume);
            } else {
                soundStop(self->sound);
                self->sound = 0;
            }
        }
    }
    switch (self->state) {
    case 0:
    case OUTRO_4:
        break;
    case OUTRO_START:
        if (isEntered) {
            if ((s32) (race->balloons - race->balloonsLeft) >= race->level->silver) {
                self->sound = soundPlaySimple(0xCD, 0x1000, 3, 1);
                self->volume = 0;
                soundSetVolume(self->sound, 0);
            } else {
                soundPlaySimple(0x68, 0x1000, 3, 0);
            }
            musicPlay(race->level->jingle, OPTION_MUSIC, 0, 15);
        }
        if (self->frames == 5) {
            gameSceneSetFadeStep(race, 0x19A);
            gameSceneFadeTo(race, 0, -6, 0);
            self->state = OUTRO_COUNT;
        }
        break;
    case OUTRO_COUNT: {
        BOOL balloonsThere, coinsThere, medalThere;

        if (isEntered) {
            s32 popped = race->balloons - race->balloonsLeft;
            s32 coins = hudNumberGet(hudFind(PANEL_COINS, -1));
            s32 allCoins = race->coins;
            TouchSprite *coin;

            if (popped < race->level->silver) {
                self->medal = (TouchSprite *) spriteListAddAt(gSprites, 0xB80, 0xB81, 0x80, -0x10, 0);
            } else {
                s32 colours, rightColours, leftFile, leftColours, file, rightFile;

                if (popped < race->level->gold) {
                    leftColours = 0x1259;
                    colours = 0x1258;
                    rightColours = 0x125A;
                    leftFile = 0x1370;
                    file = 0x1257;
                    rightFile = 0x1371;
                } else if (popped < TOUCH_BALLOONS) {
                    leftColours = 0x1258;
                    colours = 0x1259;
                    rightColours = 0x125A;
                    leftFile = 0x1257;
                    file = 0x1370;
                    rightFile = 0x1371;
                } else {
                    leftColours = 0x1258;
                    colours = 0x125A;
                    rightColours = 0x1259;
                    leftFile = 0x1257;
                    file = 0x1371;
                    rightFile = 0x1370;
                }
                self->medalLeft = (TouchSprite *) spriteListAddAt(gSprites, leftFile, leftColours, 0x68, -0x10, 0);
                self->medalRight = (TouchSprite *) spriteListAddAt(gSprites, rightFile, rightColours, 0x98, -0x10, 0);
                self->medal = (TouchSprite *) spriteListAddAt(gSprites, file, colours, 0x80, -0x10, 0);
                spriteSetSize(self->medalLeft, 0x800, 0x800, 0);
                spriteSetSize(self->medalRight, 0x800, 0x800, 0);
            }
            snprintf(text, sizeof(text), "%d/50", popped);
            textFromAscii(text, wide);
            self->balloonX = (0x80 - ((textWidth(wide, 2) + 0x1C) >> 1)) << 12;
            self->balloon = (TouchSprite *) spriteListAddAt(gSprites, 0x9BD, 0x9BE, 0x120, 0xAA, 0);
            self->balloonText = (TouchSprite *) spriteListAddTextAt(gSprites, wide, 2, 0x134, 0x9C, 0);
            snprintf(text, sizeof(text), "%d/%d", coins, allCoins);
            textFromAscii(text, wide);
            self->coinX = (0x80 - ((textWidth(wide, 2) + 0x1C) >> 1)) << 12;
            coin = (TouchSprite *) spriteListAddAt(gSprites, 0xBBC, 0xBBD, -0x50, 0x81, 0);
            self->coin = coin;
            spriteSetFrame(coin, 5);
            self->coinText = (TouchSprite *) spriteListAddTextAt(gSprites, wide, 2, -0x3C, 0x7C, 0);
        }
        balloonsThere = TRUE;
        coinsThere = TRUE;
        medalThere = TRUE;
        if (self->medal != NULL && self->medal->y != 0x40000) {
            fx32 y = fxStep(self->medal->y, 0x40000, 0x4000);

            self->medal->moveTo(0x80000, y);
            if (self->medalLeft != NULL) {
                self->medalLeft->moveTo(0x68000, y);
                self->medalRight->moveTo(0x98000, y);
            }
            medalThere = FALSE;
        }
        if (self->balloon->x != self->balloonX) {
            fx32 x = fxStep(self->balloon->x, self->balloonX, 0x8000);

            self->balloon->moveTo(x, 0xAA000);
            balloonsThere = FALSE;
            self->balloonText->moveTo(x + 0x14000, 0x9C000);
        }
        if (self->coin->x != self->coinX) {
            fx32 x = fxStep(self->coin->x, self->coinX, 0x8000);

            self->coin->moveTo(x, 0x81000);
            coinsThere = FALSE;
            self->coinText->moveTo(x + 0x14000, 0x7C000);
        }
        if (coinsThere && balloonsThere && medalThere) {
            self->state = OUTRO_WAIT;
        }
        break;
    }
    case OUTRO_WAIT:
        if (!musicIsRequested() && musicIsOver()) {
            musicPlay(race->level->resultMusic, OPTION_MUSIC, 0, 15);
        }
        if ((PAD_Read() & PAD_BUTTON_A) || touchIsPressed()) {
            self->state = OUTRO_DONE;
        }
        break;
    case OUTRO_DONE:
        return TRUE;
    }
    return FALSE;
}

/* @implements ov0:020F1DE8 ds touchMakerDestroy */
void *touchMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov0:020F1DF4 ds touchMakerMake */
TouchRace *touchMakerMake(void *self)
{
    TouchRace *race = (TouchRace *) objectNew(sizeof(TouchRace));

    if (race != NULL) {
        race = touchRaceInit(race);
    }
    return race;
}

}
