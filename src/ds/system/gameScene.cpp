/* gameScene.cpp: what all scenes of the game share: the wipe across the picture and the fading of both screens to black
   or white and back; and the list of all kinds of scenes, in which a maker stands for each scene number. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "gamescene.h"

#define NEARLY_NOTHING ((fx32) -0x19A)
#define MORE_THAN_ALL 0x119A
#define WIPE_STEP 0xCD
#define REG_BLEND_MAIN 0x04000050
#define REG_BLEND_SUB 0x04001050
#define PLANES_BG 0xF
#define PLANE_OBJ 0x10
#define BLACK (-0x10)
#define WHITE 0x10

typedef struct SceneMaker SceneMaker;
struct SceneMaker {
    virtual GameScene *make();                  /* +00 */
    SceneMaker *prev, *next;                    /* 04, 08 */
    const s32 *scene;                           /* 0C: its number, then what the scene is built of */
};
typedef struct { SceneMaker *first, *last; s16 count; } SceneMakers;

extern u8 vtGameScene[], vtSceneMaker[];
extern SceneMakers sceneMakers;

s32 fxClamp(s32 x, s32 low, s32 high);
void wipeSetSwapping(u8 kind);
void wipeStart(fx32 at);
void wipeEnd(fx32 at);
void objectFree(void *p);
void racerDoNothing3(void);
fx32 fxStep(fx32 a, fx32 b, fx32 step);

void gameSceneEndWipe(GameScene *self);
void gameSceneFadeTo(GameScene *self, s32 screen, s32 amount, BOOL all);
void gameSceneShow(GameScene *self);
void gameSceneSetFade(GameScene *self, s32 screen, s32 amount, BOOL all);
void sceneMakerAdd(SceneMaker *self);
void sceneMakerRemove(SceneMaker *self);
void sceneMakersAdd(SceneMakers *self, SceneMaker *maker);
void sceneMakersRemove(SceneMakers *self, SceneMaker *maker);

/* @implements main:020412A4 ds gameSceneInit */
GameScene *gameSceneInit(GameScene *self) {
    *(void **) self = vtGameScene;
    self->fade[0] = 0;
    self->fade[1] = 0;
    self->fadeTo[0] = 0;
    self->fadeTo[1] = 0;
    self->fadeStep = 0x333;
    self->noneAtStart = -1;
    gameSceneEndWipe(self);
    racerDoNothing3();
    return self;
}

/* @implements main:020412D4 ds gameSceneDestroy */
GameScene *gameSceneDestroy(GameScene *self) {
    *(void **) self = vtGameScene;
    gameSceneEndWipe(self);
    return self;
}

/* @implements main:020412E8 ds gameSceneDelete */
GameScene *gameSceneDelete(GameScene *self) {
    *(void **) self = vtGameScene;
    gameSceneEndWipe(self);
    objectFree(self);
    return self;
}

/* @implements main:02041304 ds gameSceneDestroyBase
   for the scenes built on it */
GameScene *gameSceneDestroyBase(GameScene *self) {
    *(void **) self = vtGameScene;
    gameSceneEndWipe(self);
    return self;
}

/* @implements main:02041318 ds gameSceneStart */
void gameSceneStart(GameScene *self) {
}

/* @implements main:0204131C ds gameSceneEnd */
void gameSceneEnd(GameScene *self) {
}

#pragma thumb off

/* @implements main:02041320 ds gameSceneOnVCount */
void gameSceneOnVCount(GameScene *self) {
}

/* @implements main:02041324 ds gameSceneStartWipe
   in or out; the screens are made clear for it unless they are to stay as they are */
void gameSceneStartWipe(GameScene *self, s32 wiping, BOOL out, u8 kind, u8 keepFade) {
    self->wipe = out ? MORE_THAN_ALL : NEARLY_NOTHING;
    if (wiping == 1)
        wipeStart(self->wipe);
    wipeSetSwapping(kind);
    if (!keepFade)
        gameSceneShow(self);
    self->wiping = wiping;
    self->wipeWay = out ? -1 : 1;
}

/* @implements main:02041390 ds gameSceneMoveWipe */
void gameSceneMoveWipe(GameScene *self) {
    if ((self->wipeWay == 1 && self->wipe >= 0x1000) || (self->wipeWay == -1 && self->wipe <= 0))
        gameSceneEndWipe(self);
    else
        self->wipe = fxClamp(self->wipe + self->wipeWay * WIPE_STEP, NEARLY_NOTHING, 0x1000 - NEARLY_NOTHING);
}

/* @implements main:020413F8 ds gameSceneIsWiping */
BOOL gameSceneIsWiping(GameScene *self) {
    return self->wipeWay != 0 ? TRUE : FALSE;
}

/* @implements main:0204140C ds gameSceneEndWipe */
void gameSceneEndWipe(GameScene *self) {
    if (self->wiping) {
        OS_DisableIrqMask(2);
        GX_HBlankIntr(FALSE);
        self->wiping = 0;
        self->wipeWay = 0;
        wipeEnd(self->wipe);
    }
}

/* @implements main:02041448 ds gameSceneFadeTo
   -16 black, 16 white, 0 clear */
void gameSceneFadeTo(GameScene *self, s32 screen, s32 amount, BOOL all) {
    self->fadeTo[screen] = FX_MUL(amount << 12, 0x100);
    self->fadeAll[screen] = all;
}

/* @implements main:02041484 ds gameSceneStopFade
   it stays as it is now */
void gameSceneStopFade(GameScene *self, s32 screen) {
    self->fadeTo[screen] = self->fade[screen];
}

/* @implements main:02041494 ds gameSceneIsFading */
BOOL gameSceneIsFading(GameScene *self) {
    return self->fade[0] != self->fadeTo[0] || self->fade[1] != self->fadeTo[1] ? TRUE : FALSE;
}

/* @implements main:020414B8 ds gameSceneFade
   both screens go on by one step */
void gameSceneFade(GameScene *self) {
    s32 planes = PLANES_BG;

    if (self->fadeAll[0])
        planes |= PLANE_OBJ;
    if (self->fade[0] != self->fadeTo[0]) {
        self->fade[0] = fxStep(self->fade[0], self->fadeTo[0], self->fadeStep);
        G2x_SetBlendBrightness_(REG_BLEND_MAIN, planes, FX_MUL(self->fade[0], 0x10000) >> 12);
    }
    if (self->fadeAll[1])
        planes |= PLANE_OBJ;
    else
        planes = PLANES_BG;
    if (self->fade[1] != self->fadeTo[1]) {
        self->fade[1] = fxStep(self->fade[1], self->fadeTo[1], self->fadeStep);
        G2x_SetBlendBrightness_(REG_BLEND_SUB, planes, FX_MUL(self->fade[1], 0x10000) >> 12);
    }
}

/* @implements main:0204158C ds gameSceneShow
   both screens clear at once */
void gameSceneShow(GameScene *self) {
    gameSceneSetFade(self, 0, 0, TRUE);
    gameSceneSetFade(self, 1, 0, TRUE);
}

/* @implements main:020415BC ds gameSceneSetFade */
void gameSceneSetFade(GameScene *self, s32 screen, s32 amount, BOOL all) {
    s32 planes = PLANES_BG;

    if (all)
        planes |= PLANE_OBJ;
    switch (screen) {
    case 0:
        G2x_SetBlendBrightness_(REG_BLEND_MAIN, planes, amount);
        break;
    case 1:
        G2x_SetBlendBrightness_(REG_BLEND_SUB, planes, amount);
        break;
    }
    self->fade[screen] = FX_MUL(amount << 12, 0x100);
    self->fadeTo[screen] = self->fade[screen];
}

/* @implements main:02041648 ds gameSceneGetFade */
s32 gameSceneGetFade(GameScene *self, s32 screen) {
    return FX_MUL(self->fade[screen], 0x10000) >> 12;
}

/* @implements main:02041678 ds gameSceneGetFadeTo */
s32 gameSceneGetFadeTo(GameScene *self, s32 screen) {
    return FX_MUL(self->fadeTo[screen], 0x10000) >> 12;
}

/* @implements main:020416A8 ds gameSceneGetFadeStep */
s32 gameSceneGetFadeStep(GameScene *self) {
    return self->fadeStep;
}

/* @implements main:020416B0 ds gameSceneSetFadeStep */
void gameSceneSetFadeStep(GameScene *self, s32 step) {
    self->fadeStep = step;
}

/* @implements main:020416B8 ds gameSceneFadeInSub
   from white or black */
void gameSceneFadeInSub(GameScene *self, BOOL white) {
    if (white)
        gameSceneSetFade(self, 1, WHITE, TRUE);
    else
        gameSceneSetFade(self, 1, BLACK, TRUE);
    gameSceneFadeTo(self, 1, 0, TRUE);
}

/* @implements main:020416FC ds gameSceneFadeOutSub */
void gameSceneFadeOutSub(GameScene *self, BOOL white) {
    gameSceneSetFade(self, 1, 0, TRUE);
    if (white)
        gameSceneFadeTo(self, 1, WHITE, TRUE);
    else
        gameSceneFadeTo(self, 1, BLACK, TRUE);
}

/* @implements main:02041748 ds gameSceneFadeInMain */
void gameSceneFadeInMain(GameScene *self, BOOL white) {
    if (white)
        gameSceneSetFade(self, 0, WHITE, TRUE);
    else
        gameSceneSetFade(self, 0, BLACK, TRUE);
    gameSceneFadeTo(self, 0, 0, TRUE);
}

/* @implements main:0204178C ds gameSceneFadeOutMain */
void gameSceneFadeOutMain(GameScene *self, BOOL white) {
    gameSceneSetFade(self, 0, 0, TRUE);
    if (white)
        gameSceneFadeTo(self, 0, WHITE, TRUE);
    else
        gameSceneFadeTo(self, 0, BLACK, TRUE);
}

#pragma thumb on

/* @implements main:020417D4 ds sceneMakerInit
   the makers are made before the game starts and add themselves */
SceneMaker *sceneMakerInit(SceneMaker *self, const s32 *scene) {
    self->next = NULL;
    self->prev = NULL;
    *(void **) self = vtSceneMaker;
    self->scene = scene;
    sceneMakerAdd(self);
    return self;
}

/* @implements main:020417F0 ds sceneMakerDestroy */
SceneMaker *sceneMakerDestroy(SceneMaker *self) {
    *(void **) self = vtSceneMaker;
    sceneMakerRemove(self);
    return self;
}

/* @implements main:02041804 ds sceneMakerAdd */
void sceneMakerAdd(SceneMaker *self) {
    sceneMakersAdd(&sceneMakers, self);
}

/* @implements main:02041814 ds sceneMakerRemove */
void sceneMakerRemove(SceneMaker *self) {
    sceneMakersRemove(&sceneMakers, self);
}

/* @implements main:02041824 ds sceneMakerFind */
SceneMaker *sceneMakerFind(s32 scene) {
    for (SceneMaker *maker = sceneMakers.first; maker; maker = maker->next) {
        if (*maker->scene == scene)
            return maker;
    }
    return NULL;
}

/* @implements main:02041848 ds sceneGetData
   what a scene is built of */
const s32 *sceneGetData(s32 scene) {
    SceneMaker *maker = sceneMakerFind(scene);
    if (maker)
        return maker->scene;
    return NULL;
}

/* @implements main:0204185C ds sceneMake */
GameScene *sceneMake(s32 scene) {
    SceneMaker *maker = sceneMakerFind(scene);
    if (maker)
        return maker->make();
    return NULL;
}

/* @implements main:02041874 ds sceneMakersAdd
   in front */
void sceneMakersAdd(SceneMakers *self, SceneMaker *maker) {
    if (self->first) {
        maker->next = self->first;
        self->first->prev = maker;
    } else {
        self->last = maker;
    }
    self->first = maker;
    self->count++;
}

/* @implements main:02041890 ds sceneMakersRemove */
void sceneMakersRemove(SceneMakers *self, SceneMaker *maker) {
    if (self->first == self->last) {
        self->first = NULL;
        self->last = NULL;
    } else if (self->first == maker) {
        self->first = maker->next;
        self->first->prev = NULL;
    } else if (self->last == maker) {
        SceneMaker *prev = maker->prev;
        self->last = prev;
        prev->next = NULL;
    } else {
        SceneMaker *prev = maker->prev;
        SceneMaker *next = maker->next;
        prev->next = next;
        next->prev = prev;
    }
    maker->next = NULL;
    maker->prev = NULL;
    self->count--;
}

void sceneMakersClear(SceneMakers *self);

/* @implements main:020418D4 ds sceneMakersDestroy */
SceneMakers *sceneMakersDestroy(SceneMakers *self) {
    sceneMakersClear(self);
    return self;
}

/* @implements main:020418E0 ds sceneMakersClear */
void sceneMakersClear(SceneMakers *self) {
    while (self->first)
        sceneMakersRemove(self, self->first);
}

}
