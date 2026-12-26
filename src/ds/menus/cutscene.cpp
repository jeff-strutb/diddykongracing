/* cutscene.cpp: what all cutscenes share: their making and unmaking, a frame, the row of clips with its fades, and the
   lines of text on the lower screen. A clip is worked out by a thread of its own, which gets what the frame leaves
   over. The end of the file lists the files a cutscene needs before it can be loaded. */
#include "ds.h"
#include "cutscene.h"

extern "C" {

struct SceneProp {                                  /* something of the level that is made for a moment only */
    virtual void f00();
    virtual void f04();
    virtual void f08();
    virtual void free();                            /* +0C */
};
typedef struct {
    u8 pad0[0x10];
    s16 sky, skyPart, placed;                       /* 10 */
    u8 pad16[0xA];
    void *fog;                                      /* 20 */
} TrackInfo;
typedef struct {
    u8 pad0[0xC];
    s32 sky, skyPart, placed;                       /* C */
    u8 pad18[0x8];
    void *fog;                                      /* 20 */
} HubInfo;
typedef enum { LEVEL_FIRST = 1, LEVEL_END = 0xD1 } Level;
typedef struct { const void *vt; } FileList;
typedef struct { u8 pad0[0x24]; s32 character; } RacerStart;

extern u8 vtCutscene[];
extern u8 vtCutsceneFiles[];
extern s32 gNetRacerCount;
extern u8 gameOptions;                               /* the loudness of the music */
extern RacerStart gameChoices;
extern void *gCameras;
extern void *gObjects;                            /* the objects */
extern PlacedThings *gSetups;
extern void *gMainBack;                            /* the backgrounds of the lower screen */
extern void *gSubBack;                            /* the backgrounds of the upper screen */
extern void *gTrack;                            /* the sky */
extern u8 gMirroredTracks;                               /* the second adventure */
extern u8 gPad[];                             /* the buttons */

void drawSetMirrored(s32 mirrored);
fx32 fxSin(s32 angle);
fx32 fxCos(s32 angle);
void gameModeBeginPicture(void *scene);
void bgSetInit(SceneLayers *self);
void bgSetDestroy(SceneLayers *self);
void bgSetLoadNumber(SceneLayers *self, s32 file, s32 screen);
void bgSetScroll(SceneLayers *self, s32 x, s32 y);
void bgSetClear(SceneLayers *self);
void bgSetFlush(SceneLayers *self);
void trackPartsDestroy(void *sky);
void trackPartsSetFog(void *sky, void *fog);
void cameraControlInit(void *self);
void cameraControlDestroy(void *self);
void cameraGetMatrix(void *self, Mtx43 *out);
void *pointCameraInit(void *self, s32 key, PlacedThings *placed);
void assetListAdd(FileList *self, s32 file, s32 kind);
void assetListBuild(FileList *self);
void *assetGet(s32 file);
void objectKill(void *object);
void spawnerInit(PlacedThings *self);
void spawnerDestroy(PlacedThings *self);
void spawnerSetFile(PlacedThings *self, void *file);
void objectListInit(void *objects);
void objectListDestroy(void *objects);
void objectListUpdate(void *objects, s32 a);
void *objectListMakeOwn(void *objects, s32 kind, s32 flags, fx32 x, fx32 y, fx32 z);
void objectListEmpty(void *objects);
void spriteListRedraw(SceneSprites *self);
void objSwapLists(void);
void objListsInit(s32 both);
void objListsEnd(void);
void objListFinish(void);
void objListFinishSub(void);
BOOL objSharedScreens(void);
void objLoadMain(void);
void objLoadSub(void);
void objLoadSubOnMain(void);
void touchInit(void);
void touchRead(s32 *x, s32 *y);
BOOL touchIsPressed(void);
void vramInit(void);
void vramEnd(void);
void vramSetBanks(s32 use, s32 banks);
void vramMakeHeap(s32 use, s32 blocks);
void vramSetLayout(s32 plan);
void padAddUser(void *buttons, SceneButtons *who, s32 priority);
void padRemoveUser(void *buttons, SceneButtons *who);
void padReadUser(void *buttons, SceneButtons *who);
void drawBudgetNextFrame(void);
SceneView *tallSceneInit(void *self);
void tallSceneSetCentre(SceneView *self, s32 a, s32 b);
SceneView *mainSceneInit(void *self);
void colliderListInit(void *self);
SceneClip *frameModelInit(void *self, void *file, SceneView *view, Mtx43 *matrix);
void frameModelScaleSpeed(SceneClip *self, fx32 speed);
void frameModelDestroy(SceneClip *self);
void frameModelGetCamera(SceneClip *self, Mtx43 *camera, Vec *at);
s32 frameModelGetTimeLeft(SceneClip *self);
void frameModelUpdate(SceneClip *self);
void frameModelLoadThread(SceneClip *self);
void soundUpdate(void);
void soundRunDriver(void);
void musicStart(s32 music, s32 loudness, s32 frames);
void musicStop(s32 frames);
void musicUpdate(void);
BOOL musicIsOver(void);
void waterPlacesMake(void *self, PlacedThings *placed);
void waterPlacesDestroy(void *self);
void waterPlacesUpdate(void *self);
void waterPlacesStir(void *self);
u8 *stackAlloc(u32 size);
void stackFree(u8 *block);
void *heapMakeInPlain(void *start, u32 size);
BOOL sceneIsBoss(s32 level);
void gameSetCourse(SceneView *view);
void gameSetBodies(void *self);
void racerFilesAdd(FileList *self, s32 character, s32 vehicles, s32 a);
LevelInfo *sceneGetData(s32 level);
void *gameSceneInit(Cutscene *self);
void *gameSceneDestroyBase(Cutscene *self);
void gameSceneFade(Cutscene *self);
void racerFilesAddShared(FileList *self, s32 vehicles);
void racerFilesEnd(FileList *self);
void *trackInit(void *self, SceneView *view, void *file, s32 part, void *moving);
void trackScrollUpdate(void *sky);
void textBoxSetText(SceneText *self, s32 line);
void textBoxSetRect(SceneText *self, s32 left, s32 top, s32 right, s32 bottom);
void textBoxLockKeys(SceneText *self);
BOOL textBoxIsWritten(SceneText *self);

fx32 cutsceneClipSpeed(Cutscene *self, s16 clip);
BOOL cutsceneIsTall(Cutscene *self);
BOOL cutsceneIsMirrored(Cutscene *self);
BOOL cutsceneLineDone(Cutscene *self);
void cutsceneYield(Cutscene *self);
void cutsceneThread(void *arg);
void cutsceneListClear(SceneList *self);
void cutsceneListRemove(SceneList *self, SceneNode *node);
s32 cutsceneVehicle(FileList *self, s32 level);

/* @implements ov4:020E2200 ds cutsceneInit */
Cutscene *cutsceneInit(Cutscene *self)
{
    gameSceneInit(self);
    *(void **) self = vtCutscene;
    spriteListInit(&self->sprites);
    bgSetInit(&self->upperLayers);
    bgSetInit(&self->lowerLayers);
    objectListInit(self->objects);
    spawnerInit(&self->placed);
    self->buttons.next = NULL;
    self->buttons.prev = NULL;
    self->buttons.pressed = 0;
    self->buttons.held = 0;
    self->buttons.mask = 0x2FFF;
    colliderListInit(&self->bodies);
    cameraControlInit(self->cameraControl);
    gNetRacerCount = 0;
    vramInit();
    if (cutsceneIsTall(self)) {
        vramSetLayout(3);
        objListsInit(1);
    } else {
        vramSetBanks(0, 0xF);
        vramMakeHeap(0, 8);
        vramSetBanks(2, 0x40);
        vramMakeHeap(2, 0xA);
        vramSetBanks(4, 0x20);
        vramMakeHeap(4, 4);
        vramSetBanks(5, 0x100);
        vramMakeHeap(5, 4);
        vramSetBanks(1, 0x10);
        vramMakeHeap(1, 4);
        vramSetBanks(3, 0x80);
        vramMakeHeap(3, 0xA);
        objListsInit(0);
    }
    gSprites = &self->sprites;
    if (cutsceneIsMirrored(self)) {
        drawSetMirrored(gMirroredTracks);
    } else {
        drawSetMirrored(0);
    }
    GX_SetDispSelect(0x8000);
    GX_SetGraphicsMode(1, 4, 1);
    GX_SetVisiblePlane(0x11);
    G2_SetBGPriority(reg_G2_BG0CNT, 1);
    G2_SetBGPriority(reg_G2_BG3CNT, 2);
    GXS_SetGraphicsMode(5);
    GXS_SetVisiblePlane(0x13);
    G3X_AlphaBlend(TRUE);
    G3X_AntiAlias(TRUE);
    G3X_SetShading(0);
    G2_BlendNone();
    gameSceneSetFade(self, 0, -16, 1);
    gameSceneSetFade(self, 1, -16, 1);
    G3X_SetClearColor(0, 0, 0x7FFF, 0x3F, TRUE);
    G3_SwapBuffers(0, 1);
    G3_ViewPort(0, 0, 255, 191);
    musicStart(sceneGetData(gLevel)->music, gameOptions, 30);
    if (cutsceneIsTall(self)) {
        SceneView *view = (SceneView *) objectNew(0x128);

        if (view != NULL) {
            view = tallSceneInit(view);
        }
        tallSceneSetCentre(view, 0x80, 0x8D);
        self->view = view;
    } else {
        SceneView *view = (SceneView *) objectNew(sizeof(SceneView));

        if (view != NULL) {
            view = mainSceneInit(view);
        }
        self->view = view;
    }
    self->view->setMemory(heapMakeInPlain((void *) 0x21013A0, 0x43C00));
    self->view->useBoxes = 1;
    gameSetCourse(self->view);
    gObjects = self->objects;
    gSubBack = &self->upperLayers;
    gMainBack = &self->lowerLayers;
    gameSetBodies(&self->bodies);
    gCameras = self->cameraControl;
    self->stack = stackAlloc(0x400);
    self->state = 7;
    MTX_Identity43_(&self->matrix);
    self->loops = 0;
    self->maySkip = 0;
    self->leaving = 0;
    self->skipsAll = 0;
    self->noMoreClips = 0;
    self->lines = NULL;
    self->linesFollowClips = 0;
    self->buttons.mask = PAD_BUTTON_START | PAD_BUTTON_A;
    padAddUser(gPad, &self->buttons, 3);
    self->nextSign = spriteListAddAt(gSprites, 0x1373, 0x1374, 230, 175, 1);
    spriteSetFlags(self->nextSign, 0x40);
    touchInit();
    return self;
}

/* @implements ov4:020E2550 ds cutsceneClipSpeed
   one clip was made too slow */
fx32 cutsceneClipSpeed(Cutscene *self, s16 clip)
{
    if (clip == 0xF5A) {
        return 0x2000;
    }
    return 0x1000;
}

/* @implements ov4:020E2564 ds cutsceneIsTall
   the introduction and the credits show the world on both screens */
BOOL cutsceneIsTall(Cutscene *self)
{
    switch (gLevel) {
    case 0x90:
        return TRUE;
    case 0xB7:
        return TRUE;
    }
    return FALSE;
}

/* @implements ov4:020E2584 ds cutsceneIsMirrored
   the scenes that lie on the island or on a track are the other way round in the second adventure */
BOOL cutsceneIsMirrored(Cutscene *self)
{
    switch (gLevel) {
    case 0x92: case 0x93: case 0x95:
    case 0x9D: case 0x9E: case 0x9F: case 0xA0: case 0xA1: case 0xA2:
    case 0xA3: case 0xA4: case 0xA5: case 0xA6: case 0xA7: case 0xA8:
    case 0xB1: case 0xB2: case 0xB3: case 0xB4: case 0xB6: case 0xBB:
        return TRUE;
    }
    return FALSE;
}

/* @implements ov4:020E25FC ds cutsceneDestroy */
Cutscene *cutsceneDestroy(Cutscene *self)
{
    SceneClip *clip;
    void *sky;
    SceneView *view;

    *(void **) self = vtCutscene;
    padRemoveUser(gPad, &self->buttons);
    objectListEmpty(self->objects);
    if (!OS_IsThreadTerminated(&self->thread)) {
        OS_KillThread(&self->thread, NULL);
    }
    clip = self->clip;
    if (clip != NULL) {
        if (clip != NULL) {
            frameModelDestroy(clip);
            objectFree(clip);
        }
        self->clip = NULL;
    }
    sky = self->sky;
    if (sky != NULL) {
        if (sky != NULL) {
            trackPartsDestroy(sky);
            objectFree(sky);
        }
        self->sky = NULL;
    }
    view = self->view;
    if (view != NULL) {
        if (view != NULL) {
            view->free();
        }
        self->view = NULL;
    }
    stackFree(self->stack);
    spriteListRemoveAll(&self->sprites, 1);
    bgSetClear(&self->upperLayers);
    bgSetClear(&self->lowerLayers);
    vramEnd();
    objListsEnd();
    drawSetMirrored(0);
    cameraControlDestroy(self->cameraControl);
    cutsceneListClear(&self->bodies);
    waterPlacesDestroy(self->waterPlaces);
    spawnerDestroy(&self->placed);
    objectListDestroy(self->objects);
    bgSetDestroy(&self->lowerLayers);
    bgSetDestroy(&self->upperLayers);
    spriteListDestroy(&self->sprites);
    gameSceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E2704 ds cutsceneDelete */
Cutscene *cutsceneDelete(Cutscene *self)
{
    SceneClip *clip;
    void *sky;
    SceneView *view;

    *(void **) self = vtCutscene;
    padRemoveUser(gPad, &self->buttons);
    objectListEmpty(self->objects);
    if (!OS_IsThreadTerminated(&self->thread)) {
        OS_KillThread(&self->thread, NULL);
    }
    clip = self->clip;
    if (clip != NULL) {
        if (clip != NULL) {
            frameModelDestroy(clip);
            objectFree(clip);
        }
        self->clip = NULL;
    }
    sky = self->sky;
    if (sky != NULL) {
        if (sky != NULL) {
            trackPartsDestroy(sky);
            objectFree(sky);
        }
        self->sky = NULL;
    }
    view = self->view;
    if (view != NULL) {
        if (view != NULL) {
            view->free();
        }
        self->view = NULL;
    }
    stackFree(self->stack);
    spriteListRemoveAll(&self->sprites, 1);
    bgSetClear(&self->upperLayers);
    bgSetClear(&self->lowerLayers);
    vramEnd();
    objListsEnd();
    drawSetMirrored(0);
    cameraControlDestroy(self->cameraControl);
    cutsceneListClear(&self->bodies);
    waterPlacesDestroy(self->waterPlaces);
    spawnerDestroy(&self->placed);
    objectListDestroy(self->objects);
    bgSetDestroy(&self->lowerLayers);
    bgSetDestroy(&self->upperLayers);
    spriteListDestroy(&self->sprites);
    gameSceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E2814 ds cutsceneDestroyBase
   the same for the cutscenes made from this one */
Cutscene *cutsceneDestroyBase(Cutscene *self)
{
    SceneClip *clip;
    void *sky;
    SceneView *view;

    *(void **) self = vtCutscene;
    padRemoveUser(gPad, &self->buttons);
    objectListEmpty(self->objects);
    if (!OS_IsThreadTerminated(&self->thread)) {
        OS_KillThread(&self->thread, NULL);
    }
    clip = self->clip;
    if (clip != NULL) {
        if (clip != NULL) {
            frameModelDestroy(clip);
            objectFree(clip);
        }
        self->clip = NULL;
    }
    sky = self->sky;
    if (sky != NULL) {
        if (sky != NULL) {
            trackPartsDestroy(sky);
            objectFree(sky);
        }
        self->sky = NULL;
    }
    view = self->view;
    if (view != NULL) {
        if (view != NULL) {
            view->free();
        }
        self->view = NULL;
    }
    stackFree(self->stack);
    spriteListRemoveAll(&self->sprites, 1);
    bgSetClear(&self->upperLayers);
    bgSetClear(&self->lowerLayers);
    vramEnd();
    objListsEnd();
    drawSetMirrored(0);
    cameraControlDestroy(self->cameraControl);
    cutsceneListClear(&self->bodies);
    waterPlacesDestroy(self->waterPlaces);
    spawnerDestroy(&self->placed);
    objectListDestroy(self->objects);
    bgSetDestroy(&self->lowerLayers);
    bgSetDestroy(&self->upperLayers);
    spriteListDestroy(&self->sprites);
    gameSceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E291C ds cutsceneFrame
   two of the screen's frames, three when the count is odd; what is left of them goes to the thread */
void cutsceneFrame(Cutscene *self)
{
    s32 frames;

    if (self->frames & 1) {
        cutsceneYield(self);
    }
    cutsceneYield(self);
    frames = self->frames;
    if (!objSharedScreens()) {
        objLoadMain();
        objLoadSub();
    }
    gameSceneFade(self);
    soundUpdate();
    drawBudgetNextFrame();
    musicUpdate();
    self->update();
    objectListUpdate(self->objects, 0);
    if (self->clip != NULL) {
        frameModelUpdate(self->clip);
    }
    waterPlacesStir(self->waterPlaces);
    waterPlacesUpdate(self->waterPlaces);
    if (self->sky != NULL) {
        trackScrollUpdate(self->sky);
    }
    if (self->clip != NULL) {
        Mtx43 camera;
        Vec at;

        frameModelGetCamera(self->clip, &camera, &at);
        self->view->look(at.x, at.y, at.z, &camera);
    }
    if (objSharedScreens()) {
        spriteListRedraw(&self->sprites);
    }
    spriteListDraw(&self->sprites);
    objListFinish();
    objListFinishSub();
    if (objSharedScreens()) {
        objSwapLists();
    }
    soundRunDriver();
    if (self->frames == frames) {
        cutsceneYield(self);
    }
}

/* START, A or the pen */
static inline BOOL cutsceneIsButtonPressed(Cutscene *self)
{
    BOOL pressed = TRUE;

    if (!(self->buttons.pressed & (PAD_BUTTON_START | PAD_BUTTON_A)) && !touchIsPressed()) {
        pressed = FALSE;
    }
    return pressed;
}

/* @implements ov4:020E29F4 ds cutscenePlay
   plays the clips one after the other, with their lines; true when the last one is over. A button cuts a clip short,
   and with it the whole cutscene when skipsAll is set */
BOOL cutscenePlay(Cutscene *self, const s32 *clips, u32 count, u32 *index)
{
    BOOL last;

    touchRead(NULL, NULL);
    padReadUser(gPad, &self->buttons);

    BOOL button = cutsceneIsButtonPressed(self);

    if (!self->maySkip && self->loops && self->linesFollowClips) {
        self->maySkip = 1;
    }
    if ((self->text == NULL || self->linesFollowClips) && (self->maySkip || gameKind == 2) && button
        && !self->leaving && self->state != 7) {
        self->noMoreClips = self->skipsAll;
        self->leaving = 1;
        self->state = 4;
        self->skipped();
    }
    if (self->state == 7) {
        if (self->clip != NULL) {
            SceneClip *clip;

            OS_KillThread(&self->thread, NULL);
            clip = self->clip;
            if (clip != NULL) {
                frameModelDestroy(clip);
                objectFree(clip);
            }
            self->clip = NULL;
            self->leaving = 0;
            objectListUpdate(self->objects, 0);
        }
        if (*index < count && !self->noMoreClips) {
            SceneClip *clip = (SceneClip *) objectNew(sizeof(SceneClip));

            if (clip != NULL) {
                clip = frameModelInit(clip, assetGet(clips[*index]), self->view, &self->matrix);
            }
            self->clip = clip;
            self->clip->loops = self->loops;
            frameModelScaleSpeed(self->clip, cutsceneClipSpeed(self, clips[*index]));
            if (self->lines != NULL && self->linesFollowClips) {
                self->clipStarts();
                if (self->line < self->lineCount) {
                    cutsceneSay(self, self->lines[self->line]);
                    self->line++;
                }
            }
            (*index)++;
            self->state = 1;
            OS_CreateThread(&self->thread, cutsceneThread, self, self->stack + 0x400, 0x400, 1);
        } else {
            return TRUE;
        }
    }
    if (self->state == 3 && !self->loops && frameModelGetTimeLeft(self->clip) < 15) {
        self->state = 4;
    }
    last = *index == count;
    switch (self->state) {
    case 0:
        break;
    case 1:
        if (self->wait-- <= 0) {
            self->fadeSpeed = 0x111;
            gameSceneFadeInMain(self, 0);
            self->fadeSpeed = 0x111;
            gameSceneFadeInSub(self, 0);
            self->state = 2;
        }
        break;
    case 2:
        if (!gameSceneIsFading(self)) {
            self->state = 3;
        }
        break;
    case 3:
        break;
    case 4:
        self->fadeSpeed = 0x111;
        gameSceneFadeOutMain(self, 0);
        self->fadeSpeed = 0x111;
        gameSceneFadeOutSub(self, 0);
        self->state = 5;
        if (last) {
            musicStop(15);
        }
        break;
    case 5:
        if (last ? !gameSceneIsFading(self) && musicIsOver() : !gameSceneIsFading(self)) {
            self->state = 6;
            self->wait = 7;
        }
        break;
    case 6:
        if (self->wait-- <= 0) {
            self->state = 7;
            self->wait = 7;
        }
        break;
    case 7:
        break;
    }
    if (self->lines != NULL && !self->linesFollowClips) {
        if (self->text == NULL || button || (cutsceneLineDone(self) && button)) {
            if (self->text != NULL && !textBoxIsWritten(self->text)) {
                self->text->hurry = 1;
            } else if (self->line < self->lineCount) {
                cutsceneSay(self, self->lines[self->line]);
                self->line++;
            } else if (!self->leaving) {
                self->leaving = 1;
                self->state = 4;
            }
        }
        if (self->text != NULL && textBoxIsWritten(self->text)) {
            spriteClearFlags(self->nextSign, 0x40);
        } else {
            spriteSetFlags(self->nextSign, 0x40);
        }
    }
    if (self->lines != NULL && self->linesFollowClips && self->text != NULL && textBoxIsWritten(self->text)) {
        self->lineDone();
    }
    return FALSE;
}

/* @implements ov4:020E2DEC ds cutsceneSkipped */
void cutsceneSkipped(Cutscene *self)
{
}

/* @implements ov4:020E2DF0 ds cutsceneClipStarts */
void cutsceneClipStarts(Cutscene *self)
{
}

/* @implements ov4:020E2DF4 ds cutsceneLineStands */
void cutsceneLineStands(Cutscene *self)
{
}

/* @implements ov4:020E2DF8 ds cutsceneLoadSky
   takes the sky, the fog and the placed things of a track or a hub, for a world those of its first track, and lays the
   clips where a thing with the key 0x29A stands */
void cutsceneLoadSky(Cutscene *self, s32 level)
{
    s16 sky, part, placed;
    void *fog;
    void *p;
    SceneProp *prop;
    LevelMaker *maker;
    Mtx43 turn;
    fx32 cosine;

    if (sceneIsSilverCoins(level)) {
        level = trackGetScene(trackOfScene(level), 0);
    }
    maker = sceneMakerFind(level);
    if (sceneIsRace(level)) {
        const TrackInfo *info = (const TrackInfo *) maker->info;

        sky = info->sky;
        part = info->skyPart;
        fog = info->fog;
        placed = info->placed;
    } else if (sceneIsBoss(level)) {
        const HubInfo *info = (const HubInfo *) maker->info;

        sky = info->sky;
        part = info->skyPart;
        fog = info->fog;
        placed = info->placed;
    }
    spawnerSetFile(&self->placed, assetGet(placed));
    waterPlacesMake(self->waterPlaces, &self->placed);
    p = objectNew(0x2C);
    if (p != NULL) {
        p = trackInit(p, self->view, assetGet(sky), part, self->waterPlaces);
    }
    self->sky = p;
    if (fog != NULL) {
        trackPartsSetFog(self->sky, fog);
    }
    gTrack = self->sky;
    gSetups = &self->placed;
    prop = (SceneProp *) objectNew(0x90);
    if (prop != NULL) {
        prop = (SceneProp *) pointCameraInit(prop, 0x29A, &self->placed);
    }
    cameraGetMatrix(prop, &self->matrix);
    MTX_Inverse43(&self->matrix, &self->matrix);
    cosine = fxCos(0x80000);
    MTX_RotY43_(&turn, fxSin(0x80000), cosine);
    MTX_Concat43(&turn, &self->matrix, &self->matrix);
    if (prop != NULL) {
        prop->free();
    }
}

/* @implements ov4:020E2F40 ds cutsceneSetLower
   the picture of the lower screen */
void cutsceneSetLower(Cutscene *self, s32 file)
{
    GXS_DispOn();
    GXS_SetGraphicsMode(5);
    GXS_SetOBJVRamModeChar(0x10);
    GXS_SetVisiblePlane(0x11);
    GXS_SetVisibleWnd(0);
    bgSetLoadNumber(&self->lowerLayers, file, 1);
    bgSetScroll(&self->lowerLayers, 0, 0);
    bgSetFlush(&self->lowerLayers);
}

/* @implements ov4:020E2FB4 ds cutsceneSetCaptions
   lines that come and go with the clips */
void cutsceneSetCaptions(Cutscene *self, const s16 *lines, s32 count)
{
    self->lines = lines;
    self->line = 0;
    self->lineCount = count;
    self->linesFollowClips = 1;
}

/* @implements ov4:020E2FD4 ds cutsceneSetTalk
   lines that each wait for a button; the clip ends after the last */
void cutsceneSetTalk(Cutscene *self, const s16 *lines, s32 count)
{
    self->lines = lines;
    self->line = 0;
    self->lineCount = count;
    self->linesFollowClips = 0;
}

static inline void sceneTextCentre(SceneText *self)
{
    self->centreX = 1;
    self->centreY = 1;
}

/* @implements ov4:020E2FF4 ds cutsceneSay
   writes a line in place of the last one; -1 only takes the last one away */
void cutsceneSay(Cutscene *self, s32 line)
{
    if (self->text != NULL) {
        objectKill(self->text);
        self->text = NULL;
    }
    if (line != -1) {
        self->text = (SceneText *) objectListMakeOwn(gObjects, 0xEE, 1, 0, 0, 0);
        self->text->layers = &self->lowerLayers;
        self->text->screen = 1;
        textBoxSetText(self->text, line);
        textBoxSetRect(self->text, 0x30, 0x23, 0xD0, 0x9D);
        sceneTextCentre(self->text);
        self->text->letterDelay = 1;
        textBoxLockKeys(self->text);
    }
}

/* @implements ov4:020E3084 ds cutsceneLineDone */
BOOL cutsceneLineDone(Cutscene *self)
{
    if (self->text != NULL) {
        return textBoxIsWritten(self->text);
    }
    return TRUE;
}

/* @implements ov4:020E309C ds cutsceneYield
   lets the thread run until the next frame of the screen; without one, waits for it */
void cutsceneYield(Cutscene *self)
{
    if (!OS_IsThreadTerminated(&self->thread)) {
        OS_WakeupThreadDirect(&self->thread);
    } else {
        OS_WaitVBlankIntr();
    }
}

/* @implements ov4:020E30BC ds cutsceneFlip
   when the beam is back at the top: the other picture, and the thread has to stop */
void cutsceneFlip(Cutscene *self)
{
    if (objSharedScreens()) {
        u32 dma = GXi_DmaId;

        GX_SetDefaultDMA(-1);
        if (self->frames & 1) {
            objLoadMain();
        } else {
            objLoadSubOnMain();
        }
        GX_SetDefaultDMA(dma);
    }
    self->view->flip(self->frames);
    self->frames++;
    gameModeBeginPicture(self);
    if (OS_GetCurrentThread() == &self->thread) {
        OS_SleepThread(NULL);
        OS_RescheduleThread();
    }
}

/* @implements ov4:020E3120 ds cutsceneThread */
void cutsceneThread(void *arg)
{
    Cutscene *self = (Cutscene *) arg;

    if (self->clip != NULL) {
        frameModelLoadThread(self->clip);
    }
}

/* @implements ov4:020E3130 ds cutsceneListClear */
void cutsceneListClear(SceneList *self)
{
    while (self->head != NULL) {
        cutsceneListRemove(self, self->head);
    }
}

/* @implements ov4:020E3148 ds cutsceneListRemove */
void cutsceneListRemove(SceneList *self, SceneNode *node)
{
    if (self->head == self->tail) {
        self->head = NULL;
        self->tail = NULL;
    } else if (self->head == node) {
        self->head = node->next;
        self->head->prev = NULL;
    } else if (self->tail == node) {
        self->tail = node->prev;
        self->tail->next = NULL;
    } else {
        SceneNode *prev = node->prev;
        SceneNode *next = node->next;

        prev->next = next;
        next->prev = prev;
    }
    node->next = NULL;
    node->prev = NULL;
    self->count--;
}

/* @implements ov4:020E318C ds cutsceneFilesInit */
FileList *cutsceneFilesInit(FileList *self)
{
    self->vt = vtCutsceneFiles;
    assetListBuild(self);
    return self;
}

/* @implements ov4:020E31A0 ds cutsceneFilesCollect
   what the level to be loaded needs: the racers in its vehicle, for a lost or won race every other track's sky and
   things, for the story the pictures that only it has */
void cutsceneFilesCollect(FileList *self)
{
    s32 vehicles;

    if (gNextScene == 0x92 || gNextScene == 0xB6) {
        s32 track = 0x15;
        const TrackInfo *own;

        if (sceneIsRace(gLastScene)) {
            track = gLastScene;
        } else if (sceneIsSilverCoins(gLastScene)) {
            track = trackGetScene(trackOfScene(gLastScene), 0);
        }
        own = (const TrackInfo *) sceneMakerFind(track)->info;
        for (Level i = LEVEL_FIRST; i < LEVEL_END; i = (Level) (i + 1)) {
            if (sceneIsRace(i)) {
                const TrackInfo *info = (const TrackInfo *) sceneMakerFind(i)->info;

                if (info->sky != own->sky) {
                    assetListAdd(self, info->sky, 0);
                }
                if (info->skyPart != own->skyPart) {
                    assetListAdd(self, info->skyPart, 0);
                }
                if (info->placed != own->placed) {
                    assetListAdd(self, info->placed, 0);
                }
            }
        }
    }
    gVehicle = cutsceneVehicle(self, gNextScene);
    vehicles = ~(1 << gVehicle) & 7;
    racerFilesAddShared(self, vehicles);
    for (s32 i = 0; i < 13; i++) {
        if (i == gameChoices.character) {
            racerFilesAdd(self, i, vehicles, 0);
        } else {
            racerFilesAdd(self, i, 7, 0);
        }
    }
    if (gNextScene == 0x91) {
        assetListAdd(self, 0x4B2, 0);
        assetListAdd(self, 0x4B1, 0);
        assetListAdd(self, 0x4B4, 0);
        assetListAdd(self, 0x5DF, 0);
        assetListAdd(self, 0x5DE, 0);
        assetListAdd(self, 0x5E1, 0);
        assetListAdd(self, 0x4AB, 0);
        assetListAdd(self, 0x4AA, 0);
        assetListAdd(self, 0x4AD, 0);
        assetListAdd(self, 0x5F9, 0);
        assetListAdd(self, 0x5F8, 0);
        assetListAdd(self, 0x6E4, 0);
        assetListAdd(self, 0x4A4, 0);
        assetListAdd(self, 0x4A3, 0);
        assetListAdd(self, 0x4A6, 0);
        assetListAdd(self, 0x5E6, 0);
        assetListAdd(self, 0x5E5, 0);
        assetListAdd(self, 0x5E8, 0);
        assetListAdd(self, 0x64F, 0);
        assetListAdd(self, 0x5F6, 0);
        assetListAdd(self, 0x651, 0);
        assetListAdd(self, 0x5D8, 0);
        assetListAdd(self, 0x5D7, 0);
        assetListAdd(self, 0x5DA, 0);
        assetListAdd(self, 0x3DC, 0);
        assetListAdd(self, 0x3DA, 0);
        assetListAdd(self, 0x3D9, 0);
        assetListAdd(self, 0x3DD, 0);
        assetListAdd(self, 0x3DB, 0);
        assetListAdd(self, 0x3DE, 0);
    }
    racerFilesEnd(self);
}

/* @implements ov4:020E344C ds cutsceneVehicle
   what the racer sits in in this cutscene; where nothing is said, what it was */
s32 cutsceneVehicle(FileList *self, s32 level)
{
    switch (level) {
    case 0x9D: case 0x9E: case 0x9F:
        return 0;
    case 0xA6: case 0xA7: case 0xA8: case 0xB2: case 0xB3: case 0xB4: case 0xB8: case 0xB9: case 0xBA:
        return 2;
    case 0x88: case 0x93: case 0xA0: case 0xA1: case 0xA2: case 0xA3: case 0xA4: case 0xA5:
        return 1;
    case 0xB1: case 0xBB:
        if (gRaceKind == 3) {
            return 1;
        }
        return 0;
    }
    return gVehicle;
}

}
