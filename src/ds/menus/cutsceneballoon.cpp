/* cutsceneballoon.cpp: the end of a race: the balloon is won and counted, or the player has lost. They stand under the
   sky of the track that was raced on. */
#include "ds.h"
#include "cutscene.h"

extern "C" {

typedef struct BalloonCounter BalloonCounter;       /* the number of balloons beside their picture */

struct LoseScene : Cutscene {
    BalloonCounter *counter;                        /* 4B4 */
};                                                  /* 4B8 */
struct BalloonScene : LoseScene {
    s32 shown;                                      /* 4B8: the number the counter shows */
};                                                  /* 4BC */

s32 frameModelGetFrame(SceneClip *self);
BalloonCounter *statusPanelInit(void *self, SceneSprites *sprites, s32 screen);
void statusPanelDestroy(BalloonCounter *self);
void statusPanelSetCoins(BalloonCounter *self, s32 number);

extern u8 vtCutsceneBalloonWin[], vtCutsceneBalloonWinMaker[];
extern const LevelInfo cutsceneBalloonWinInfo;
extern LevelMaker cutsceneBalloonWinMaker;
extern LevelMakerStatics cutsceneBalloonWinStatics;
extern NitroDtorLink cutsceneBalloonWinLink;                /* the same place: the link of the destructor */
extern u8 vtCutscenePlayerLose[], vtCutscenePlayerLoseMaker[];
extern const LevelInfo cutscenePlayerLoseInfo;
extern LevelMaker cutscenePlayerLoseMaker;
extern LevelMakerStatics cutscenePlayerLoseStatics;
extern NitroDtorLink cutscenePlayerLoseLink;                /* the same place: the link of the destructor */
extern const s32 cutsceneBalloonWinClips[1];
extern const s32 cutscenePlayerLoseClips[1];

/* @implements ov4:020E34F0 ds cutsceneBalloonWinDelete */
BalloonScene *cutsceneBalloonWinDelete(BalloonScene *self)
{
    BalloonCounter *counter;

    *(void **) self = vtCutsceneBalloonWin;
    counter = self->counter;
    if (counter != NULL) {
        if (counter != NULL) {
            statusPanelDestroy(counter);
            objectFree(counter);
        }
    }
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E3528 ds cutsceneBalloonWinUpdate
   back to the world; the counter goes up once the balloon has arrived */
void cutsceneBalloonWinUpdate(BalloonScene *self)
{
    if (cutscenePlay(self, cutsceneBalloonWinClips, 1, &self->clipIndex)) {
        s32 level;

        gVehicle = 0;
        level = sceneGetWorld(gLastLevel);
        if (level == 0x7A) {
            gVehicle = 1;
        }
        gameSetNextScene(level);
    }
    if (self->clip != NULL && frameModelGetFrame(self->clip) > 156) {
        s32 balloons = progressGetBalloons(gameProgress);

        if (self->shown != balloons) {
            self->shown++;
            statusPanelSetCoins(self->counter, self->shown);
        }
    }
}

/* @implements ov4:020E359C ds cutsceneBalloonWinDestroy */
BalloonScene *cutsceneBalloonWinDestroy(BalloonScene *self)
{
    BalloonCounter *counter;

    *(void **) self = vtCutsceneBalloonWin;
    counter = self->counter;
    if (counter != NULL) {
        if (counter != NULL) {
            statusPanelDestroy(counter);
            objectFree(counter);
        }
    }
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E35CC ds cutsceneBalloonWinMakerDestroy */
void *cutsceneBalloonWinMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E35D8 ds cutsceneBalloonWinMake
   on the track that was raced on */
BalloonScene *cutsceneBalloonWinMake(void)
{
    BalloonScene *self = (BalloonScene *) objectNew(sizeof(BalloonScene));
    BalloonCounter *old, *counter;
    s32 track;

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneBalloonWin;
        cutsceneSetLower(self, 0x5A);
        track = 0x15;
        if (sceneIsRace(gLastScene) || sceneIsSilverCoins(gLastScene)) {
            track = gLastScene;
        }
        gameSceneSetFade(self, 0, -16, 1);
        gameSceneSetFade(self, 1, -16, 1);
        cutsceneLoadSky(self, track);
        old = self->counter;
        if (old != NULL) {
            if (old != NULL) {
                statusPanelDestroy(old);
                objectFree(old);
            }
            self->counter = NULL;
        }
        self->shown = progressGetBalloons(gameProgress) - 1;
        counter = (BalloonCounter *) objectNew(0x8C);
        if (counter != NULL) {
            counter = statusPanelInit(counter, &self->sprites, 1);
        }
        self->counter = counter;
        statusPanelSetCoins(self->counter, self->shown);
        self->clipIndex = 0;
        if (progressHas(gameProgress, 0x80000)) {
            self->maySkip = 1;
        } else {
            self->maySkip = 0;
            progressSet(gameProgress, 0x80000);
            saveGame();
        }
        self->update();
    }
    return self;
}

/* @implements ov4:020E6068 ds cutscenePlayerLoseDelete */
LoseScene *cutscenePlayerLoseDelete(LoseScene *self)
{
    BalloonCounter *counter;

    *(void **) self = vtCutscenePlayerLose;
    counter = self->counter;
    if (counter != NULL) {
        if (counter != NULL) {
            statusPanelDestroy(counter);
            objectFree(counter);
        }
    }
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E60A0 ds cutscenePlayerLoseUpdate
   back to the world */
void cutscenePlayerLoseUpdate(LoseScene *self)
{
    if (cutscenePlay(self, cutscenePlayerLoseClips, 1, &self->clipIndex)) {
        s32 level;

        gVehicle = 0;
        level = sceneGetWorld(gLastLevel);
        if (level == 0x7A) {
            gVehicle = 1;
        }
        gameSetNextScene(level);
    }
}

/* @implements ov4:020E60E0 ds cutscenePlayerLoseDestroy */
LoseScene *cutscenePlayerLoseDestroy(LoseScene *self)
{
    BalloonCounter *counter;

    *(void **) self = vtCutscenePlayerLose;
    counter = self->counter;
    if (counter != NULL) {
        if (counter != NULL) {
            statusPanelDestroy(counter);
            objectFree(counter);
        }
    }
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E6110 ds cutscenePlayerLoseMakerDestroy */
void *cutscenePlayerLoseMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E611C ds cutscenePlayerLoseMake
   on the track that was raced on */
LoseScene *cutscenePlayerLoseMake(void)
{
    LoseScene *self = (LoseScene *) objectNew(sizeof(LoseScene));
    BalloonCounter *old, *counter;
    s32 track;

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutscenePlayerLose;
        cutsceneSetLower(self, 0x5A);
        track = 0x15;
        if (sceneIsRace(gLastScene) || sceneIsSilverCoins(gLastScene)) {
            track = gLastScene;
        }
        cutsceneLoadSky(self, track);
        old = self->counter;
        if (old != NULL) {
            if (old != NULL) {
                statusPanelDestroy(old);
                objectFree(old);
            }
            self->counter = NULL;
        }
        counter = (BalloonCounter *) objectNew(0x8C);
        if (counter != NULL) {
            counter = statusPanelInit(counter, &self->sprites, 1);
        }
        self->counter = counter;
        self->clipIndex = 0;
        if (progressHas(gameProgress, 0x200000)) {
            self->maySkip = 1;
        } else {
            self->maySkip = 0;
            progressSet(gameProgress, 0x200000);
            saveGame();
        }
        self->update();
    }
    return self;
}

/* @implements ov4:020E78E0 ds cutsceneBalloonWinRegister
   the maker of the level LEVEL_BALLOON_WIN.lev, made when the overlay is loaded */
void cutsceneBalloonWinRegister(void)
{
    sceneMakerInit(&cutsceneBalloonWinMaker, &cutsceneBalloonWinInfo);
    cutsceneBalloonWinStatics.maker.vt = vtCutsceneBalloonWinMaker;
    __register_global_object(&cutsceneBalloonWinMaker, cutsceneBalloonWinMakerDestroy, &cutsceneBalloonWinLink);
}

/* @implements ov4:020E8098 ds cutscenePlayerLoseRegister
   the maker of the level LEVEL_PLAYERLOSE.lev, made when the overlay is loaded */
void cutscenePlayerLoseRegister(void)
{
    sceneMakerInit(&cutscenePlayerLoseMaker, &cutscenePlayerLoseInfo);
    cutscenePlayerLoseStatics.maker.vt = vtCutscenePlayerLoseMaker;
    __register_global_object(&cutscenePlayerLoseMaker, cutscenePlayerLoseMakerDestroy, &cutscenePlayerLoseLink);
}

}
