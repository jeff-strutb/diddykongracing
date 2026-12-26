/* cutsceneboss.cpp: what the four bosses say before a race, when they are beaten and when they win. Before the race the
   lines are those of the first race, of the second or of one against others; what was seen is noted, so that it can be
   skipped the next time. */
#include "ds.h"
#include "cutscene.h"

extern "C" {

struct BubblerBeforeScene : Cutscene {
    s32 unread;                                       /* 4B4: put to 0 */
};                                                  /* 4B8 */

extern u8 vtCutsceneTrickyBefore[], vtCutsceneTrickyBeforeMaker[];
extern const LevelInfo cutsceneTrickyBeforeInfo;
extern LevelMaker cutsceneTrickyBeforeMaker;
extern LevelMakerStatics cutsceneTrickyBeforeStatics;
extern NitroDtorLink cutsceneTrickyBeforeLink;                /* the same place: the link of the destructor */
extern u8 vtCutsceneTrickyWin[], vtCutsceneTrickyWinMaker[];
extern const LevelInfo cutsceneTrickyWinInfo;
extern LevelMaker cutsceneTrickyWinMaker;
extern LevelMakerStatics cutsceneTrickyWinStatics;
extern NitroDtorLink cutsceneTrickyWinLink;                /* the same place: the link of the destructor */
extern u8 vtCutsceneTrickyLose[], vtCutsceneTrickyLoseMaker[];
extern const LevelInfo cutsceneTrickyLoseInfo;
extern LevelMaker cutsceneTrickyLoseMaker;
extern LevelMakerStatics cutsceneTrickyLoseStatics;
extern NitroDtorLink cutsceneTrickyLoseLink;                /* the same place: the link of the destructor */
extern u8 vtCutsceneWallyBefore[], vtCutsceneWallyBeforeMaker[];
extern const LevelInfo cutsceneWallyBeforeInfo;
extern LevelMaker cutsceneWallyBeforeMaker;
extern LevelMakerStatics cutsceneWallyBeforeStatics;
extern NitroDtorLink cutsceneWallyBeforeLink;                /* the same place: the link of the destructor */
extern u8 vtCutsceneWallyWin[], vtCutsceneWallyWinMaker[];
extern const LevelInfo cutsceneWallyWinInfo;
extern LevelMaker cutsceneWallyWinMaker;
extern LevelMakerStatics cutsceneWallyWinStatics;
extern NitroDtorLink cutsceneWallyWinLink;                /* the same place: the link of the destructor */
extern u8 vtCutsceneWallyLose[], vtCutsceneWallyLoseMaker[];
extern const LevelInfo cutsceneWallyLoseInfo;
extern LevelMaker cutsceneWallyLoseMaker;
extern LevelMakerStatics cutsceneWallyLoseStatics;
extern NitroDtorLink cutsceneWallyLoseLink;                /* the same place: the link of the destructor */
extern u8 vtCutsceneBubblerBefore[], vtCutsceneBubblerBeforeMaker[];
extern const LevelInfo cutsceneBubblerBeforeInfo;
extern LevelMaker cutsceneBubblerBeforeMaker;
extern LevelMakerStatics cutsceneBubblerBeforeStatics;
extern NitroDtorLink cutsceneBubblerBeforeLink;                /* the same place: the link of the destructor */
extern u8 vtCutsceneBubblerWin[], vtCutsceneBubblerWinMaker[];
extern const LevelInfo cutsceneBubblerWinInfo;
extern LevelMaker cutsceneBubblerWinMaker;
extern LevelMakerStatics cutsceneBubblerWinStatics;
extern NitroDtorLink cutsceneBubblerWinLink;                /* the same place: the link of the destructor */
extern u8 vtCutsceneBubblerLose[], vtCutsceneBubblerLoseMaker[];
extern const LevelInfo cutsceneBubblerLoseInfo;
extern LevelMaker cutsceneBubblerLoseMaker;
extern LevelMakerStatics cutsceneBubblerLoseStatics;
extern NitroDtorLink cutsceneBubblerLoseLink;                /* the same place: the link of the destructor */
extern u8 vtCutsceneSmokeyBefore[], vtCutsceneSmokeyBeforeMaker[];
extern const LevelInfo cutsceneSmokeyBeforeInfo;
extern LevelMaker cutsceneSmokeyBeforeMaker;
extern LevelMakerStatics cutsceneSmokeyBeforeStatics;
extern NitroDtorLink cutsceneSmokeyBeforeLink;                /* the same place: the link of the destructor */
extern u8 vtCutsceneSmokeyWin[], vtCutsceneSmokeyWinMaker[];
extern const LevelInfo cutsceneSmokeyWinInfo;
extern LevelMaker cutsceneSmokeyWinMaker;
extern LevelMakerStatics cutsceneSmokeyWinStatics;
extern NitroDtorLink cutsceneSmokeyWinLink;                /* the same place: the link of the destructor */
extern u8 vtCutsceneSmokeyLose[], vtCutsceneSmokeyLoseMaker[];
extern const LevelInfo cutsceneSmokeyLoseInfo;
extern LevelMaker cutsceneSmokeyLoseMaker;
extern LevelMakerStatics cutsceneSmokeyLoseStatics;
extern NitroDtorLink cutsceneSmokeyLoseLink;                /* the same place: the link of the destructor */
extern const s32 cutsceneTrickyBeforeClips[1];
extern const s16 cutsceneTrickyBeforeFirstLines[3];
extern const s16 cutsceneTrickyBeforeSecondLines[2];
extern const s16 cutsceneTrickyBeforeVersusLines[5];
extern const s32 cutsceneTrickyWinClips[1];
extern const s16 cutsceneTrickyWinFirstLines[1];
extern const s16 cutsceneTrickyWinSecondLines[1];
extern const s16 cutsceneTrickyWinVersusLines[1];
extern const s32 cutsceneTrickyLoseClips[1];
extern const s16 cutsceneTrickyLoseFirstLines[2];
extern const s16 cutsceneTrickyLoseSecondLines[2];
extern const s16 cutsceneTrickyLoseVersusLines[1];
extern const s32 cutsceneWallyBeforeClips[1];
extern const s16 cutsceneWallyBeforeFirstLines[4];
extern const s16 cutsceneWallyBeforeSecondLines[1];
extern const s16 cutsceneWallyBeforeVersusLines[3];
extern const s32 cutsceneWallyWinClips[1];
extern const s16 cutsceneWallyWinFirstLines[1];
extern const s16 cutsceneWallyWinSecondLines[1];
extern const s16 cutsceneWallyWinVersusLines[1];
extern const s32 cutsceneWallyLoseClips[1];
extern const s16 cutsceneWallyLoseFirstLines[2];
extern const s16 cutsceneWallyLoseSecondLines[2];
extern const s16 cutsceneWallyLoseVersusLines[1];
extern const s32 cutsceneBubblerBeforeClips[1];
extern const s16 cutsceneBubblerBeforeFirstLines[1];
extern const s16 cutsceneBubblerBeforeSecondLines[2];
extern const s16 cutsceneBubblerBeforeVersusLines[5];
extern const s32 cutsceneBubblerWinClips[1];
extern const s16 cutsceneBubblerWinFirstLines[1];
extern const s16 cutsceneBubblerWinSecondLines[1];
extern const s16 cutsceneBubblerWinVersusLines[1];
extern const s32 cutsceneBubblerLoseClips[1];
extern const s16 cutsceneBubblerLoseFirstLines[2];
extern const s16 cutsceneBubblerLoseSecondLines[2];
extern const s16 cutsceneBubblerLoseVersusLines[1];
extern const s32 cutsceneSmokeyBeforeClips[1];
extern const s16 cutsceneSmokeyBeforeFirstLines[1];
extern const s16 cutsceneSmokeyBeforeSecondLines[1];
extern const s16 cutsceneSmokeyBeforeVersusLines[4];
extern const s32 cutsceneSmokeyWinClips[1];
extern const s16 cutsceneSmokeyWinFirstLines[1];
extern const s16 cutsceneSmokeyWinSecondLines[1];
extern const s16 cutsceneSmokeyWinVersusLines[1];
extern const s32 cutsceneSmokeyLoseClips[1];
extern const s16 cutsceneSmokeyLoseFirstLines[2];
extern const s16 cutsceneSmokeyLoseSecondLines[2];
extern const s16 cutsceneSmokeyLoseVersusLines[1];

/* @implements ov4:020E4684 ds cutsceneTrickyBeforeUpdate */
void cutsceneTrickyBeforeUpdate(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneTrickyBeforeClips, 1, &self->clipIndex)) {
        if (progressHasStory(gameProgress, 0x1)) {
            if (progressHasStory(gameProgress, 0x10)) {
                progressSetStory(gameProgress, 0x400);
            } else {
                progressSetStory(gameProgress, 0x10);
            }
        } else {
            progressSetStory(gameProgress, 0x1);
        }
        gameState = 1;
        gameSetNextScene(0x84);
    }
}

/* @implements ov4:020E46E8 ds cutsceneTrickyBeforeDestroy */
Cutscene *cutsceneTrickyBeforeDestroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E46F4 ds cutsceneTrickyBeforeDelete */
Cutscene *cutsceneTrickyBeforeDelete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E4708 ds cutsceneTrickyBeforeMakerDestroy */
void *cutsceneTrickyBeforeMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E4714 ds cutsceneTrickyBeforeMake */
Cutscene *cutsceneTrickyBeforeMake(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneTrickyBefore;
        cutsceneSetLower(self, 0x5A);
        cutsceneLoadSky(self, 0x84);
        gameSceneFadeInSub(self, 0);
        if (!progressHas(gameProgress, 0x20)) {
            cutsceneSetTalk(self, cutsceneTrickyBeforeFirstLines, 3);
        } else if (gRaceKind == 0) {
            cutsceneSetTalk(self, cutsceneTrickyBeforeSecondLines, 2);
        } else {
            cutsceneSetTalk(self, cutsceneTrickyBeforeVersusLines, 5);
        }
        self->loops = 1;
        self->maySkip = progressHas(gameProgress, 0x20);
        self->clipIndex = 0;
        self->line = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E47C4 ds cutsceneTrickyWinUpdate */
void cutsceneTrickyWinUpdate(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneTrickyWinClips, 1, &self->clipIndex)) {
        gVehicle = 0;
        gameSetNextScene(0x79);
    }
}

/* @implements ov4:020E47F0 ds cutsceneTrickyWinDestroy */
Cutscene *cutsceneTrickyWinDestroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E47FC ds cutsceneTrickyWinDelete */
Cutscene *cutsceneTrickyWinDelete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E4810 ds cutsceneTrickyWinMakerDestroy */
void *cutsceneTrickyWinMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E481C ds cutsceneTrickyWinMake */
Cutscene *cutsceneTrickyWinMake(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneTrickyWin;
        cutsceneSetLower(self, 0x5A);
        cutsceneLoadSky(self, 0x84);
        switch (gBossRound) {
        case 1:
            cutsceneSetTalk(self, cutsceneTrickyWinFirstLines, 1);
            break;
        case 2:
            cutsceneSetTalk(self, cutsceneTrickyWinSecondLines, 1);
            break;
        case 3:
            cutsceneSetTalk(self, cutsceneTrickyWinVersusLines, 1);
            break;
        }
        gameSceneFadeInSub(self, 0);
        self->loops = 1;
        self->clipIndex = 0;
        self->maySkip = !gFirstTime;
        gFirstTime = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E48CC ds cutsceneTrickyLoseUpdate */
void cutsceneTrickyLoseUpdate(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneTrickyLoseClips, 1, &self->clipIndex)) {
        gVehicle = 0;
        if (progressHas(gameProgress, 0x40) && gBossRound != 3) {
            gameSetNextScene(progressGetWorldStory(gameProgress));
        } else {
            gameSetNextScene(0x79);
        }
    }
}

/* @implements ov4:020E4920 ds cutsceneTrickyLoseDestroy */
Cutscene *cutsceneTrickyLoseDestroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E492C ds cutsceneTrickyLoseDelete */
Cutscene *cutsceneTrickyLoseDelete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E4940 ds cutsceneTrickyLoseMakerDestroy */
void *cutsceneTrickyLoseMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E494C ds cutsceneTrickyLoseMake */
Cutscene *cutsceneTrickyLoseMake(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneTrickyLose;
        cutsceneSetLower(self, 0x5A);
        cutsceneLoadSky(self, 0x84);
        gameSceneFadeInSub(self, 0);
        if (!progressHas(gameProgress, 0x40)) {
            cutsceneSetTalk(self, cutsceneTrickyLoseFirstLines, 2);
        } else if (gBossRound != 3) {
            cutsceneSetTalk(self, cutsceneTrickyLoseSecondLines, 2);
        } else {
            cutsceneSetTalk(self, cutsceneTrickyLoseVersusLines, 1);
        }
        self->maySkip = !gFirstTime;
        gFirstTime = 0;
        self->loops = 1;
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E4A00 ds cutsceneWallyBeforeUpdate */
void cutsceneWallyBeforeUpdate(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneWallyBeforeClips, 1, &self->clipIndex)) {
        if (progressHasStory(gameProgress, 0x2)) {
            if (progressHasStory(gameProgress, 0x20)) {
                progressSetStory(gameProgress, 0x800);
            } else {
                progressSetStory(gameProgress, 0x20);
            }
        } else {
            progressSetStory(gameProgress, 0x2);
        }
        gameState = 1;
        gameSetNextScene(0x85);
    }
}

/* @implements ov4:020E4A64 ds cutsceneWallyBeforeDestroy */
Cutscene *cutsceneWallyBeforeDestroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E4A70 ds cutsceneWallyBeforeDelete */
Cutscene *cutsceneWallyBeforeDelete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E4A84 ds cutsceneWallyBeforeMakerDestroy */
void *cutsceneWallyBeforeMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E4A90 ds cutsceneWallyBeforeMake */
Cutscene *cutsceneWallyBeforeMake(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneWallyBefore;
        cutsceneSetLower(self, 0x5A);
        cutsceneLoadSky(self, 0x85);
        gameSceneFadeInSub(self, 0);
        if (!progressHas(gameProgress, 0x80)) {
            cutsceneSetTalk(self, cutsceneWallyBeforeFirstLines, 4);
        } else if (gRaceKind == 0) {
            cutsceneSetTalk(self, cutsceneWallyBeforeSecondLines, 1);
        } else {
            cutsceneSetTalk(self, cutsceneWallyBeforeVersusLines, 3);
        }
        self->loops = 1;
        self->maySkip = progressHas(gameProgress, 0x80);
        self->clipIndex = 0;
        self->line = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E4B40 ds cutsceneWallyWinUpdate */
void cutsceneWallyWinUpdate(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneWallyWinClips, 1, &self->clipIndex)) {
        gVehicle = 0;
        gameSetNextScene(0x7B);
    }
}

/* @implements ov4:020E4B6C ds cutsceneWallyWinDestroy */
Cutscene *cutsceneWallyWinDestroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E4B78 ds cutsceneWallyWinDelete */
Cutscene *cutsceneWallyWinDelete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E4B8C ds cutsceneWallyWinMakerDestroy */
void *cutsceneWallyWinMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E4B98 ds cutsceneWallyWinMake */
Cutscene *cutsceneWallyWinMake(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneWallyWin;
        cutsceneSetLower(self, 0x5A);
        cutsceneLoadSky(self, 0x85);
        gameSceneFadeInSub(self, 0);
        switch (gBossRound) {
        case 1:
            cutsceneSetTalk(self, cutsceneWallyWinFirstLines, 1);
            break;
        case 2:
            cutsceneSetTalk(self, cutsceneWallyWinSecondLines, 1);
            break;
        case 3:
            cutsceneSetTalk(self, cutsceneWallyWinVersusLines, 1);
            break;
        }
        self->maySkip = !gFirstTime;
        gFirstTime = 0;
        self->loops = 1;
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E4C48 ds cutsceneWallyLoseUpdate */
void cutsceneWallyLoseUpdate(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneWallyLoseClips, 1, &self->clipIndex)) {
        gVehicle = 0;
        if (progressHas(gameProgress, 0x100) && gBossRound != 3) {
            gameSetNextScene(progressGetWorldStory(gameProgress));
        } else {
            gameSetNextScene(0x7B);
        }
    }
}

/* @implements ov4:020E4C9C ds cutsceneWallyLoseDestroy */
Cutscene *cutsceneWallyLoseDestroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E4CA8 ds cutsceneWallyLoseDelete */
Cutscene *cutsceneWallyLoseDelete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E4CBC ds cutsceneWallyLoseMakerDestroy */
void *cutsceneWallyLoseMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E4CC8 ds cutsceneWallyLoseMake */
Cutscene *cutsceneWallyLoseMake(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneWallyLose;
        cutsceneSetLower(self, 0x5A);
        cutsceneLoadSky(self, 0x85);
        gameSceneFadeInSub(self, 0);
        if (!progressHas(gameProgress, 0x100)) {
            cutsceneSetTalk(self, cutsceneWallyLoseFirstLines, 2);
        } else if (gBossRound != 3) {
            cutsceneSetTalk(self, cutsceneWallyLoseSecondLines, 2);
        } else {
            cutsceneSetTalk(self, cutsceneWallyLoseVersusLines, 1);
        }
        self->maySkip = !gFirstTime;
        gFirstTime = 0;
        self->loops = 1;
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E4D80 ds cutsceneBubblerBeforeUpdate */
void cutsceneBubblerBeforeUpdate(BubblerBeforeScene *self)
{
    if (cutscenePlay(self, cutsceneBubblerBeforeClips, 1, &self->clipIndex)) {
        if (progressHasStory(gameProgress, 0x4)) {
            if (progressHasStory(gameProgress, 0x40)) {
                progressSetStory(gameProgress, 0x1000);
            } else {
                progressSetStory(gameProgress, 0x40);
            }
        } else {
            progressSetStory(gameProgress, 0x4);
        }
        gameState = 1;
        gameSetNextScene(0x86);
    }
}

/* @implements ov4:020E4DE4 ds cutsceneBubblerBeforeDestroy */
BubblerBeforeScene *cutsceneBubblerBeforeDestroy(BubblerBeforeScene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E4DF0 ds cutsceneBubblerBeforeDelete */
BubblerBeforeScene *cutsceneBubblerBeforeDelete(BubblerBeforeScene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E4E04 ds cutsceneBubblerBeforeMakerDestroy */
void *cutsceneBubblerBeforeMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E4E10 ds cutsceneBubblerBeforeMake */
BubblerBeforeScene *cutsceneBubblerBeforeMake(void)
{
    BubblerBeforeScene *self = (BubblerBeforeScene *) objectNew(sizeof(BubblerBeforeScene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneBubblerBefore;
        cutsceneSetLower(self, 0x5A);
        cutsceneLoadSky(self, 0x86);
        gameSceneFadeInSub(self, 0);
        if (!progressHas(gameProgress, 0x200)) {
            cutsceneSetTalk(self, cutsceneBubblerBeforeFirstLines, 1);
        } else if (gRaceKind == 0) {
            cutsceneSetTalk(self, cutsceneBubblerBeforeSecondLines, 2);
        } else {
            cutsceneSetTalk(self, cutsceneBubblerBeforeVersusLines, 5);
        }
        self->loops = 1;
        self->maySkip = progressHas(gameProgress, 0x200);
        self->clipIndex = 0;
        self->unread = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E4EC4 ds cutsceneBubblerWinUpdate */
void cutsceneBubblerWinUpdate(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneBubblerWinClips, 1, &self->clipIndex)) {
        gVehicle = 1;
        gameSetNextScene(0x7A);
    }
}

/* @implements ov4:020E4EF0 ds cutsceneBubblerWinDestroy */
Cutscene *cutsceneBubblerWinDestroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E4EFC ds cutsceneBubblerWinDelete */
Cutscene *cutsceneBubblerWinDelete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E4F10 ds cutsceneBubblerWinMakerDestroy */
void *cutsceneBubblerWinMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E4F1C ds cutsceneBubblerWinMake */
Cutscene *cutsceneBubblerWinMake(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneBubblerWin;
        cutsceneSetLower(self, 0x5A);
        cutsceneLoadSky(self, 0x86);
        gameSceneFadeInSub(self, 0);
        switch (gBossRound) {
        case 1:
            cutsceneSetTalk(self, cutsceneBubblerWinFirstLines, 1);
            break;
        case 2:
            cutsceneSetTalk(self, cutsceneBubblerWinSecondLines, 1);
            break;
        case 3:
            cutsceneSetTalk(self, cutsceneBubblerWinVersusLines, 1);
            break;
        }
        self->maySkip = !gFirstTime;
        gFirstTime = 0;
        self->loops = 1;
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E4FCC ds cutsceneBubblerLoseUpdate */
void cutsceneBubblerLoseUpdate(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneBubblerLoseClips, 1, &self->clipIndex)) {
        gVehicle = 1;
        if (progressHas(gameProgress, 0x400) && gBossRound != 3) {
            gameSetNextScene(progressGetWorldStory(gameProgress));
        } else {
            gameSetNextScene(0x7A);
        }
    }
}

/* @implements ov4:020E5020 ds cutsceneBubblerLoseDestroy */
Cutscene *cutsceneBubblerLoseDestroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E502C ds cutsceneBubblerLoseDelete */
Cutscene *cutsceneBubblerLoseDelete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E5040 ds cutsceneBubblerLoseMakerDestroy */
void *cutsceneBubblerLoseMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E504C ds cutsceneBubblerLoseMake */
Cutscene *cutsceneBubblerLoseMake(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneBubblerLose;
        cutsceneSetLower(self, 0x5A);
        cutsceneLoadSky(self, 0x86);
        gameSceneFadeInSub(self, 0);
        if (!progressHas(gameProgress, 0x400)) {
            cutsceneSetTalk(self, cutsceneBubblerLoseFirstLines, 2);
        } else if (gBossRound != 3) {
            cutsceneSetTalk(self, cutsceneBubblerLoseSecondLines, 2);
        } else {
            cutsceneSetTalk(self, cutsceneBubblerLoseVersusLines, 1);
        }
        self->maySkip = !gFirstTime;
        gFirstTime = 0;
        self->loops = 1;
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E5104 ds cutsceneSmokeyBeforeUpdate */
void cutsceneSmokeyBeforeUpdate(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneSmokeyBeforeClips, 1, &self->clipIndex)) {
        if (progressHasStory(gameProgress, 0x8)) {
            if (progressHasStory(gameProgress, 0x80)) {
                progressSetStory(gameProgress, 0x2000);
            } else {
                progressSetStory(gameProgress, 0x80);
            }
        } else {
            progressSetStory(gameProgress, 0x8);
        }
        gameState = 1;
        gameSetNextScene(0x87);
    }
}

/* @implements ov4:020E5168 ds cutsceneSmokeyBeforeDestroy */
Cutscene *cutsceneSmokeyBeforeDestroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E5174 ds cutsceneSmokeyBeforeDelete */
Cutscene *cutsceneSmokeyBeforeDelete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E5188 ds cutsceneSmokeyBeforeMakerDestroy */
void *cutsceneSmokeyBeforeMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E5194 ds cutsceneSmokeyBeforeMake */
Cutscene *cutsceneSmokeyBeforeMake(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneSmokeyBefore;
        cutsceneSetLower(self, 0x5A);
        cutsceneLoadSky(self, 0x87);
        gameSceneFadeInSub(self, 0);
        if (!progressHas(gameProgress, 0x800)) {
            cutsceneSetTalk(self, cutsceneSmokeyBeforeFirstLines, 1);
        } else if (gRaceKind == 0) {
            cutsceneSetTalk(self, cutsceneSmokeyBeforeSecondLines, 1);
        } else {
            cutsceneSetTalk(self, cutsceneSmokeyBeforeVersusLines, 4);
        }
        self->loops = 1;
        self->maySkip = progressHas(gameProgress, 0x800);
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E5240 ds cutsceneSmokeyWinUpdate */
void cutsceneSmokeyWinUpdate(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneSmokeyWinClips, 1, &self->clipIndex)) {
        gVehicle = 0;
        gameSetNextScene(0x7C);
    }
}

/* @implements ov4:020E526C ds cutsceneSmokeyWinDestroy */
Cutscene *cutsceneSmokeyWinDestroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E5278 ds cutsceneSmokeyWinDelete */
Cutscene *cutsceneSmokeyWinDelete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E528C ds cutsceneSmokeyWinMakerDestroy */
void *cutsceneSmokeyWinMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E5298 ds cutsceneSmokeyWinMake */
Cutscene *cutsceneSmokeyWinMake(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneSmokeyWin;
        cutsceneSetLower(self, 0x5A);
        cutsceneLoadSky(self, 0x87);
        gameSceneFadeInSub(self, 0);
        switch (gBossRound) {
        case 1:
            cutsceneSetTalk(self, cutsceneSmokeyWinFirstLines, 1);
            break;
        case 2:
            cutsceneSetTalk(self, cutsceneSmokeyWinSecondLines, 1);
            break;
        case 3:
            cutsceneSetTalk(self, cutsceneSmokeyWinVersusLines, 1);
            break;
        }
        self->maySkip = !gFirstTime;
        gFirstTime = 0;
        self->loops = 1;
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E5348 ds cutsceneSmokeyLoseUpdate */
void cutsceneSmokeyLoseUpdate(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneSmokeyLoseClips, 1, &self->clipIndex)) {
        gVehicle = 0;
        if (progressHas(gameProgress, 0x1000) && gBossRound != 3) {
            gameSetNextScene(progressGetWorldStory(gameProgress));
        } else {
            gameSetNextScene(0x7C);
        }
    }
}

/* @implements ov4:020E539C ds cutsceneSmokeyLoseDestroy */
Cutscene *cutsceneSmokeyLoseDestroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E53A8 ds cutsceneSmokeyLoseDelete */
Cutscene *cutsceneSmokeyLoseDelete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E53BC ds cutsceneSmokeyLoseMakerDestroy */
void *cutsceneSmokeyLoseMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E53C8 ds cutsceneSmokeyLoseMake */
Cutscene *cutsceneSmokeyLoseMake(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneSmokeyLose;
        cutsceneSetLower(self, 0x5A);
        cutsceneLoadSky(self, 0x87);
        gameSceneFadeInSub(self, 0);
        if (!progressHas(gameProgress, 0x1000)) {
            cutsceneSetTalk(self, cutsceneSmokeyLoseFirstLines, 2);
        } else if (gBossRound != 3) {
            cutsceneSetTalk(self, cutsceneSmokeyLoseSecondLines, 2);
        } else {
            cutsceneSetTalk(self, cutsceneSmokeyLoseVersusLines, 1);
        }
        self->maySkip = !gFirstTime;
        gFirstTime = 0;
        self->loops = 1;
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E7B50 ds cutsceneTrickyBeforeRegister
   the maker of the level LEVEL_TRICKYBOSS_BEFORERACE.lev, made when the overlay is loaded */
void cutsceneTrickyBeforeRegister(void)
{
    sceneMakerInit(&cutsceneTrickyBeforeMaker, &cutsceneTrickyBeforeInfo);
    cutsceneTrickyBeforeStatics.maker.vt = vtCutsceneTrickyBeforeMaker;
    __register_global_object(&cutsceneTrickyBeforeMaker, cutsceneTrickyBeforeMakerDestroy, &cutsceneTrickyBeforeLink);
}

/* @implements ov4:020E7B84 ds cutsceneTrickyWinRegister
   the maker of the level LEVEL_TRICKYBOSS_WIN.lev, made when the overlay is loaded */
void cutsceneTrickyWinRegister(void)
{
    sceneMakerInit(&cutsceneTrickyWinMaker, &cutsceneTrickyWinInfo);
    cutsceneTrickyWinStatics.maker.vt = vtCutsceneTrickyWinMaker;
    __register_global_object(&cutsceneTrickyWinMaker, cutsceneTrickyWinMakerDestroy, &cutsceneTrickyWinLink);
}

/* @implements ov4:020E7BB8 ds cutsceneTrickyLoseRegister
   the maker of the level LEVEL_TRICKYBOSS_LOSE.lev, made when the overlay is loaded */
void cutsceneTrickyLoseRegister(void)
{
    sceneMakerInit(&cutsceneTrickyLoseMaker, &cutsceneTrickyLoseInfo);
    cutsceneTrickyLoseStatics.maker.vt = vtCutsceneTrickyLoseMaker;
    __register_global_object(&cutsceneTrickyLoseMaker, cutsceneTrickyLoseMakerDestroy, &cutsceneTrickyLoseLink);
}

/* @implements ov4:020E7BEC ds cutsceneWallyBeforeRegister
   the maker of the level LEVEL_WALLYBOSS_BEFORERACE.lev, made when the overlay is loaded */
void cutsceneWallyBeforeRegister(void)
{
    sceneMakerInit(&cutsceneWallyBeforeMaker, &cutsceneWallyBeforeInfo);
    cutsceneWallyBeforeStatics.maker.vt = vtCutsceneWallyBeforeMaker;
    __register_global_object(&cutsceneWallyBeforeMaker, cutsceneWallyBeforeMakerDestroy, &cutsceneWallyBeforeLink);
}

/* @implements ov4:020E7C20 ds cutsceneWallyWinRegister
   the maker of the level LEVEL_WALLYBOSS_WIN.lev, made when the overlay is loaded */
void cutsceneWallyWinRegister(void)
{
    sceneMakerInit(&cutsceneWallyWinMaker, &cutsceneWallyWinInfo);
    cutsceneWallyWinStatics.maker.vt = vtCutsceneWallyWinMaker;
    __register_global_object(&cutsceneWallyWinMaker, cutsceneWallyWinMakerDestroy, &cutsceneWallyWinLink);
}

/* @implements ov4:020E7C54 ds cutsceneWallyLoseRegister
   the maker of the level LEVEL_WALLYBOSS_LOSE.lev, made when the overlay is loaded */
void cutsceneWallyLoseRegister(void)
{
    sceneMakerInit(&cutsceneWallyLoseMaker, &cutsceneWallyLoseInfo);
    cutsceneWallyLoseStatics.maker.vt = vtCutsceneWallyLoseMaker;
    __register_global_object(&cutsceneWallyLoseMaker, cutsceneWallyLoseMakerDestroy, &cutsceneWallyLoseLink);
}

/* @implements ov4:020E7C88 ds cutsceneBubblerBeforeRegister
   the maker of the level LEVEL_BUBBLERBOSS_BEFORERACE.lev, made when the overlay is loaded */
void cutsceneBubblerBeforeRegister(void)
{
    sceneMakerInit(&cutsceneBubblerBeforeMaker, &cutsceneBubblerBeforeInfo);
    cutsceneBubblerBeforeStatics.maker.vt = vtCutsceneBubblerBeforeMaker;
    __register_global_object(&cutsceneBubblerBeforeMaker, cutsceneBubblerBeforeMakerDestroy, &cutsceneBubblerBeforeLink);
}

/* @implements ov4:020E7CBC ds cutsceneBubblerWinRegister
   the maker of the level LEVEL_BUBBLERBOSS_WIN.lev, made when the overlay is loaded */
void cutsceneBubblerWinRegister(void)
{
    sceneMakerInit(&cutsceneBubblerWinMaker, &cutsceneBubblerWinInfo);
    cutsceneBubblerWinStatics.maker.vt = vtCutsceneBubblerWinMaker;
    __register_global_object(&cutsceneBubblerWinMaker, cutsceneBubblerWinMakerDestroy, &cutsceneBubblerWinLink);
}

/* @implements ov4:020E7CF0 ds cutsceneBubblerLoseRegister
   the maker of the level LEVEL_BUBBLERBOSS_LOSE.lev, made when the overlay is loaded */
void cutsceneBubblerLoseRegister(void)
{
    sceneMakerInit(&cutsceneBubblerLoseMaker, &cutsceneBubblerLoseInfo);
    cutsceneBubblerLoseStatics.maker.vt = vtCutsceneBubblerLoseMaker;
    __register_global_object(&cutsceneBubblerLoseMaker, cutsceneBubblerLoseMakerDestroy, &cutsceneBubblerLoseLink);
}

/* @implements ov4:020E7D24 ds cutsceneSmokeyBeforeRegister
   the maker of the level LEVEL_SMOKEYBOSS_BEFORERACE.lev, made when the overlay is loaded */
void cutsceneSmokeyBeforeRegister(void)
{
    sceneMakerInit(&cutsceneSmokeyBeforeMaker, &cutsceneSmokeyBeforeInfo);
    cutsceneSmokeyBeforeStatics.maker.vt = vtCutsceneSmokeyBeforeMaker;
    __register_global_object(&cutsceneSmokeyBeforeMaker, cutsceneSmokeyBeforeMakerDestroy, &cutsceneSmokeyBeforeLink);
}

/* @implements ov4:020E7D58 ds cutsceneSmokeyWinRegister
   the maker of the level LEVEL_SMOKEYBOSS_WIN.lev, made when the overlay is loaded */
void cutsceneSmokeyWinRegister(void)
{
    sceneMakerInit(&cutsceneSmokeyWinMaker, &cutsceneSmokeyWinInfo);
    cutsceneSmokeyWinStatics.maker.vt = vtCutsceneSmokeyWinMaker;
    __register_global_object(&cutsceneSmokeyWinMaker, cutsceneSmokeyWinMakerDestroy, &cutsceneSmokeyWinLink);
}

/* @implements ov4:020E7D8C ds cutsceneSmokeyLoseRegister
   the maker of the level LEVEL_SMOKEYBOSS_LOSE.lev, made when the overlay is loaded */
void cutsceneSmokeyLoseRegister(void)
{
    sceneMakerInit(&cutsceneSmokeyLoseMaker, &cutsceneSmokeyLoseInfo);
    cutsceneSmokeyLoseStatics.maker.vt = vtCutsceneSmokeyLoseMaker;
    __register_global_object(&cutsceneSmokeyLoseMaker, cutsceneSmokeyLoseMakerDestroy, &cutsceneSmokeyLoseLink);
}

}
