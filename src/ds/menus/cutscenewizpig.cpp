/* cutscenewizpig.cpp: Wizpig before the first race and before the one in space, after each of them, and his end in
   three parts. */
#include "ds.h"
#include "cutscene.h"

extern "C" {

extern u8 vtCutsceneWizpigBefore[], vtCutsceneWizpigBeforeMaker[];
extern const LevelInfo cutsceneWizpigBeforeInfo;
extern LevelMaker cutsceneWizpigBeforeMaker;
extern LevelMakerStatics cutsceneWizpigBeforeStatics;
extern NitroDtorLink cutsceneWizpigBeforeLink;                /* the same place: the link of the destructor */
extern u8 vtCutsceneSpaceBefore[], vtCutsceneSpaceBeforeMaker[];
extern const LevelInfo cutsceneSpaceBeforeInfo;
extern LevelMaker cutsceneSpaceBeforeMaker;
extern LevelMakerStatics cutsceneSpaceBeforeStatics;
extern NitroDtorLink cutsceneSpaceBeforeLink;                /* the same place: the link of the destructor */
extern u8 vtCutsceneSpaceWin[], vtCutsceneSpaceWinMaker[];
extern const LevelInfo cutsceneSpaceWinInfo;
extern LevelMaker cutsceneSpaceWinMaker;
extern LevelMakerStatics cutsceneSpaceWinStatics;
extern NitroDtorLink cutsceneSpaceWinLink;                /* the same place: the link of the destructor */
extern u8 vtCutsceneSpaceLose[], vtCutsceneSpaceLoseMaker[];
extern const LevelInfo cutsceneSpaceLoseInfo;
extern LevelMaker cutsceneSpaceLoseMaker;
extern LevelMakerStatics cutsceneSpaceLoseStatics;
extern NitroDtorLink cutsceneSpaceLoseLink;                /* the same place: the link of the destructor */
extern u8 vtCutsceneSpaceDefeated1[], vtCutsceneSpaceDefeated1Maker[];
extern const LevelInfo cutsceneSpaceDefeated1Info;
extern LevelMaker cutsceneSpaceDefeated1Maker;
extern LevelMakerStatics cutsceneSpaceDefeated1Statics;
extern NitroDtorLink cutsceneSpaceDefeated1Link;                /* the same place: the link of the destructor */
extern u8 vtCutsceneSpaceDefeated2[], vtCutsceneSpaceDefeated2Maker[];
extern const LevelInfo cutsceneSpaceDefeated2Info;
extern LevelMaker cutsceneSpaceDefeated2Maker;
extern LevelMakerStatics cutsceneSpaceDefeated2Statics;
extern NitroDtorLink cutsceneSpaceDefeated2Link;                /* the same place: the link of the destructor */
extern u8 vtCutsceneSpaceDefeated3[], vtCutsceneSpaceDefeated3Maker[];
extern const LevelInfo cutsceneSpaceDefeated3Info;
extern LevelMaker cutsceneSpaceDefeated3Maker;
extern LevelMakerStatics cutsceneSpaceDefeated3Statics;
extern NitroDtorLink cutsceneSpaceDefeated3Link;                /* the same place: the link of the destructor */
extern u8 vtCutsceneWizpigLose[], vtCutsceneWizpigLoseMaker[];
extern const LevelInfo cutsceneWizpigLoseInfo;
extern LevelMaker cutsceneWizpigLoseMaker;
extern LevelMakerStatics cutsceneWizpigLoseStatics;
extern NitroDtorLink cutsceneWizpigLoseLink;                /* the same place: the link of the destructor */
extern const s32 cutsceneWizpigBeforeClips[1];
extern const s16 cutsceneWizpigBeforeFirstLines[1];
extern const s16 cutsceneWizpigBeforeLines[1];
extern const s32 cutsceneSpaceBeforeClips[1];
extern const s16 cutsceneSpaceBeforeFirstLines[1];
extern const s16 cutsceneSpaceBeforeLines[1];
extern const s32 cutsceneSpaceWinClips[1];
extern const s16 cutsceneSpaceWinFirstLines[1];
extern const s16 cutsceneSpaceWinLines[1];
extern const s32 cutsceneSpaceLoseClips[1];
extern const s16 cutsceneSpaceLoseFirstLines[1];
extern const s16 cutsceneSpaceLoseLines[1];
extern const s32 cutsceneSpaceDefeated1Clips[1];
extern const s16 cutsceneSpaceDefeated1FirstLines[1];
extern const s16 cutsceneSpaceDefeated1Lines[1];
extern const s32 cutsceneSpaceDefeated2Clips[2];
extern const s16 cutsceneSpaceDefeated2Lines[3];
extern const s32 cutsceneSpaceDefeated3Clips[1];
extern const s16 cutsceneSpaceDefeated3FirstLines[3];
extern const s16 cutsceneSpaceDefeated3Lines[1];
extern const s32 cutsceneWizpigLoseClips[1];
extern const s16 cutsceneWizpigLoseFirstLines[1];
extern const s16 cutsceneWizpigLoseLines[1];

/* @implements ov4:020E5A20 ds cutsceneWizpigBeforeUpdate */
void cutsceneWizpigBeforeUpdate(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneWizpigBeforeClips, 1, &self->clipIndex)) {
        if (!progressHasStory(gameProgress, 0x100)) {
            progressSetStory(gameProgress, 0x100);
            gameState = 1;
        }
        gameSetNextScene(0x88);
    }
}

/* @implements ov4:020E5A68 ds cutsceneWizpigBeforeDestroy */
Cutscene *cutsceneWizpigBeforeDestroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E5A74 ds cutsceneWizpigBeforeDelete */
Cutscene *cutsceneWizpigBeforeDelete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E5A88 ds cutsceneWizpigBeforeMakerDestroy */
void *cutsceneWizpigBeforeMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E5A94 ds cutsceneWizpigBeforeMake */
Cutscene *cutsceneWizpigBeforeMake(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneWizpigBefore;
        cutsceneSetLower(self, 0x5A);
        cutsceneLoadSky(self, 0x88);
        if (!progressHas(gameProgress, 0x4000)) {
            cutsceneSetTalk(self, cutsceneWizpigBeforeFirstLines, 1);
        } else {
            cutsceneSetTalk(self, cutsceneWizpigBeforeLines, 1);
        }
        gameSceneFadeInSub(self, 0);
        self->loops = 0;
        self->clipIndex = 0;
        self->line = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E5D24 ds cutsceneSpaceBeforeUpdate */
void cutsceneSpaceBeforeUpdate(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneSpaceBeforeClips, 1, &self->clipIndex)) {
        if (!progressHasStory(gameProgress, 0x200)) {
            progressSetStory(gameProgress, 0x200);
            gameState = 1;
        }
        gameSetNextScene(0x89);
    }
}

/* @implements ov4:020E5D6C ds cutsceneSpaceBeforeDestroy */
Cutscene *cutsceneSpaceBeforeDestroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E5D78 ds cutsceneSpaceBeforeDelete */
Cutscene *cutsceneSpaceBeforeDelete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E5D8C ds cutsceneSpaceBeforeMakerDestroy */
void *cutsceneSpaceBeforeMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E5D98 ds cutsceneSpaceBeforeMake */
Cutscene *cutsceneSpaceBeforeMake(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneSpaceBefore;
        cutsceneSetLower(self, 0x5A);
        cutsceneLoadSky(self, 0x89);
        if (!progressHas(gameProgress, 0x4000)) {
            cutsceneSetTalk(self, cutsceneSpaceBeforeFirstLines, 1);
        } else {
            cutsceneSetTalk(self, cutsceneSpaceBeforeLines, 1);
        }
        gameSceneFadeInSub(self, 0);
        self->loops = 0;
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E5E18 ds cutsceneSpaceWinUpdate */
void cutsceneSpaceWinUpdate(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneSpaceWinClips, 1, &self->clipIndex)) {
        gameSetNextScene(0x7D);
    }
}

/* @implements ov4:020E5E38 ds cutsceneSpaceWinDestroy */
Cutscene *cutsceneSpaceWinDestroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E5E44 ds cutsceneSpaceWinDelete */
Cutscene *cutsceneSpaceWinDelete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E5E58 ds cutsceneSpaceWinMakerDestroy */
void *cutsceneSpaceWinMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E5E64 ds cutsceneSpaceWinMake */
Cutscene *cutsceneSpaceWinMake(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneSpaceWin;
        cutsceneSetLower(self, 0x5A);
        cutsceneLoadSky(self, 0x89);
        if (gFirstTime) {
            cutsceneSetTalk(self, cutsceneSpaceWinFirstLines, 1);
        } else {
            cutsceneSetTalk(self, cutsceneSpaceWinLines, 1);
        }
        gameSceneFadeInSub(self, 0);
        self->loops = 1;
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E5EE0 ds cutsceneSpaceLoseUpdate */
void cutsceneSpaceLoseUpdate(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneSpaceLoseClips, 1, &self->clipIndex)) {
        gameSetNextScene(0x7D);
    }
}

/* @implements ov4:020E5F00 ds cutsceneSpaceLoseDestroy */
Cutscene *cutsceneSpaceLoseDestroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E5F0C ds cutsceneSpaceLoseDelete */
Cutscene *cutsceneSpaceLoseDelete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E5F20 ds cutsceneSpaceLoseMakerDestroy */
void *cutsceneSpaceLoseMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E5F2C ds cutsceneSpaceLoseMake */
Cutscene *cutsceneSpaceLoseMake(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneSpaceLose;
        cutsceneSetLower(self, 0x5A);
        cutsceneLoadSky(self, 0x89);
        if (!progressHas(gameProgress, 0x4000)) {
            cutsceneSetTalk(self, cutsceneSpaceLoseFirstLines, 1);
        } else {
            cutsceneSetTalk(self, cutsceneSpaceLoseLines, 1);
        }
        gameSceneFadeInSub(self, 0);
        self->loops = 1;
        self->clipIndex = 0;
        self->line = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E6B60 ds cutsceneSpaceDefeated1Update */
void cutsceneSpaceDefeated1Update(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneSpaceDefeated1Clips, 1, &self->clipIndex)) {
        gVehicle = 0;
        gameSetNextScene(0xB9);
    }
}

/* @implements ov4:020E6B8C ds cutsceneSpaceDefeated1Destroy */
Cutscene *cutsceneSpaceDefeated1Destroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E6B98 ds cutsceneSpaceDefeated1Delete */
Cutscene *cutsceneSpaceDefeated1Delete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E6BAC ds cutsceneSpaceDefeated1MakerDestroy */
void *cutsceneSpaceDefeated1MakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E6BB8 ds cutsceneSpaceDefeated1Make */
Cutscene *cutsceneSpaceDefeated1Make(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneSpaceDefeated1;
        cutsceneSetLower(self, 0x5A);
        if (gFirstTime) {
            cutsceneSetTalk(self, cutsceneSpaceDefeated1FirstLines, 1);
        } else {
            cutsceneSetTalk(self, cutsceneSpaceDefeated1Lines, 1);
        }
        gameSceneFadeInSub(self, 0);
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E6C24 ds cutsceneSpaceDefeated2Update */
void cutsceneSpaceDefeated2Update(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneSpaceDefeated2Clips, 2, &self->clipIndex)) {
        gVehicle = 0;
        gameSetNextScene(0xB7);
    }
}

/* @implements ov4:020E6C50 ds cutsceneSpaceDefeated2Destroy */
Cutscene *cutsceneSpaceDefeated2Destroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E6C5C ds cutsceneSpaceDefeated2Delete */
Cutscene *cutsceneSpaceDefeated2Delete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E6C70 ds cutsceneSpaceDefeated2MakerDestroy */
void *cutsceneSpaceDefeated2MakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E6C7C ds cutsceneSpaceDefeated2Make */
Cutscene *cutsceneSpaceDefeated2Make(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneSpaceDefeated2;
        cutsceneSetLower(self, 0x5A);
        gameSceneFadeInSub(self, 0);
        cutsceneSetCaptions(self, cutsceneSpaceDefeated2Lines, 3);
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E6CCC ds cutsceneSpaceDefeated3Update */
void cutsceneSpaceDefeated3Update(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneSpaceDefeated3Clips, 1, &self->clipIndex)) {
        gVehicle = 0;
        gameSetNextScene(0xB7);
    }
}

/* @implements ov4:020E6CF8 ds cutsceneSpaceDefeated3Destroy */
Cutscene *cutsceneSpaceDefeated3Destroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E6D04 ds cutsceneSpaceDefeated3Delete */
Cutscene *cutsceneSpaceDefeated3Delete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E6D18 ds cutsceneSpaceDefeated3MakerDestroy */
void *cutsceneSpaceDefeated3MakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E6D24 ds cutsceneSpaceDefeated3Make */
Cutscene *cutsceneSpaceDefeated3Make(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneSpaceDefeated3;
        cutsceneSetLower(self, 0x5A);
        if (gFirstTime) {
            cutsceneSetTalk(self, cutsceneSpaceDefeated3FirstLines, 3);
        } else {
            cutsceneSetTalk(self, cutsceneSpaceDefeated3Lines, 1);
        }
        gameSceneFadeInSub(self, 0);
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E6D90 ds cutsceneWizpigLoseUpdate */
void cutsceneWizpigLoseUpdate(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneWizpigLoseClips, 1, &self->clipIndex)) {
        gVehicle = 0;
        gameSetNextScene(0x7E);
    }
}

/* @implements ov4:020E6DBC ds cutsceneWizpigLoseDestroy */
Cutscene *cutsceneWizpigLoseDestroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E6DC8 ds cutsceneWizpigLoseDelete */
Cutscene *cutsceneWizpigLoseDelete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E6DDC ds cutsceneWizpigLoseMakerDestroy */
void *cutsceneWizpigLoseMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E6DE8 ds cutsceneWizpigLoseMake */
Cutscene *cutsceneWizpigLoseMake(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneWizpigLose;
        cutsceneSetLower(self, 0x5A);
        cutsceneLoadSky(self, 0x88);
        if (gFirstTime) {
            cutsceneSetTalk(self, cutsceneWizpigLoseFirstLines, 1);
        } else {
            cutsceneSetTalk(self, cutsceneWizpigLoseLines, 1);
        }
        gameSceneFadeInSub(self, 0);
        self->loops = 0;
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E7F60 ds cutsceneWizpigBeforeRegister
   the maker of the level LEVEL_WIZPIG_PRERACE.lev, made when the overlay is loaded */
void cutsceneWizpigBeforeRegister(void)
{
    sceneMakerInit(&cutsceneWizpigBeforeMaker, &cutsceneWizpigBeforeInfo);
    cutsceneWizpigBeforeStatics.maker.vt = vtCutsceneWizpigBeforeMaker;
    __register_global_object(&cutsceneWizpigBeforeMaker, cutsceneWizpigBeforeMakerDestroy, &cutsceneWizpigBeforeLink);
}

/* @implements ov4:020E7FC8 ds cutsceneSpaceBeforeRegister
   the maker of the level LEVEL_WIZPIG2_PRERACE.lev, made when the overlay is loaded */
void cutsceneSpaceBeforeRegister(void)
{
    sceneMakerInit(&cutsceneSpaceBeforeMaker, &cutsceneSpaceBeforeInfo);
    cutsceneSpaceBeforeStatics.maker.vt = vtCutsceneSpaceBeforeMaker;
    __register_global_object(&cutsceneSpaceBeforeMaker, cutsceneSpaceBeforeMakerDestroy, &cutsceneSpaceBeforeLink);
}

/* @implements ov4:020E7FFC ds cutsceneSpaceWinRegister
   the maker of the level LEVEL_WIZPIG2_WIN.lev, made when the overlay is loaded */
void cutsceneSpaceWinRegister(void)
{
    sceneMakerInit(&cutsceneSpaceWinMaker, &cutsceneSpaceWinInfo);
    cutsceneSpaceWinStatics.maker.vt = vtCutsceneSpaceWinMaker;
    __register_global_object(&cutsceneSpaceWinMaker, cutsceneSpaceWinMakerDestroy, &cutsceneSpaceWinLink);
}

/* @implements ov4:020E8030 ds cutsceneSpaceLoseRegister
   the maker of the level LEVEL_WIZPIG2_LOSE.lev, made when the overlay is loaded */
void cutsceneSpaceLoseRegister(void)
{
    sceneMakerInit(&cutsceneSpaceLoseMaker, &cutsceneSpaceLoseInfo);
    cutsceneSpaceLoseStatics.maker.vt = vtCutsceneSpaceLoseMaker;
    __register_global_object(&cutsceneSpaceLoseMaker, cutsceneSpaceLoseMakerDestroy, &cutsceneSpaceLoseLink);
}

/* @implements ov4:020E8100 ds cutsceneSpaceDefeated1Register
   the maker of the level LEVEL_WIZPIG2DEFEATED.lev, made when the overlay is loaded */
void cutsceneSpaceDefeated1Register(void)
{
    sceneMakerInit(&cutsceneSpaceDefeated1Maker, &cutsceneSpaceDefeated1Info);
    cutsceneSpaceDefeated1Statics.maker.vt = vtCutsceneSpaceDefeated1Maker;
    __register_global_object(&cutsceneSpaceDefeated1Maker, cutsceneSpaceDefeated1MakerDestroy, &cutsceneSpaceDefeated1Link);
}

/* @implements ov4:020E8134 ds cutsceneSpaceDefeated2Register
   the maker of the level LEVEL_WIZPIG2DEFEATEDPART2.lev, made when the overlay is loaded */
void cutsceneSpaceDefeated2Register(void)
{
    sceneMakerInit(&cutsceneSpaceDefeated2Maker, &cutsceneSpaceDefeated2Info);
    cutsceneSpaceDefeated2Statics.maker.vt = vtCutsceneSpaceDefeated2Maker;
    __register_global_object(&cutsceneSpaceDefeated2Maker, cutsceneSpaceDefeated2MakerDestroy, &cutsceneSpaceDefeated2Link);
}

/* @implements ov4:020E8168 ds cutsceneSpaceDefeated3Register
   the maker of the level LEVEL_WIZPIG2DEFEATEDPART3.lev, made when the overlay is loaded */
void cutsceneSpaceDefeated3Register(void)
{
    sceneMakerInit(&cutsceneSpaceDefeated3Maker, &cutsceneSpaceDefeated3Info);
    cutsceneSpaceDefeated3Statics.maker.vt = vtCutsceneSpaceDefeated3Maker;
    __register_global_object(&cutsceneSpaceDefeated3Maker, cutsceneSpaceDefeated3MakerDestroy, &cutsceneSpaceDefeated3Link);
}

/* @implements ov4:020E819C ds cutsceneWizpigLoseRegister
   the maker of the level LEVEL_WIZPIGBOSS_LOSE.lev, made when the overlay is loaded */
void cutsceneWizpigLoseRegister(void)
{
    sceneMakerInit(&cutsceneWizpigLoseMaker, &cutsceneWizpigLoseInfo);
    cutsceneWizpigLoseStatics.maker.vt = vtCutsceneWizpigLoseMaker;
    __register_global_object(&cutsceneWizpigLoseMaker, cutsceneWizpigLoseMakerDestroy, &cutsceneWizpigLoseLink);
}

}
