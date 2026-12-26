/* cutscenetrophy.cpp: the signs of the four trophy races, and the cutscenes that show who or what can now be chosen. */
#include "ds.h"
#include "cutscene.h"

extern "C" {

extern s32 gSceneAfter;                              /* the scene behind the sign */
extern u8 vtCutsceneTrophySign1[], vtCutsceneTrophySign1Maker[];
extern const LevelInfo cutsceneTrophySign1Info;
extern LevelMaker cutsceneTrophySign1Maker;
extern LevelMakerStatics cutsceneTrophySign1Statics;
extern NitroDtorLink cutsceneTrophySign1Link;                /* the same place: the link of the destructor */
extern u8 vtCutsceneTrophySign2[], vtCutsceneTrophySign2Maker[];
extern const LevelInfo cutsceneTrophySign2Info;
extern LevelMaker cutsceneTrophySign2Maker;
extern LevelMakerStatics cutsceneTrophySign2Statics;
extern NitroDtorLink cutsceneTrophySign2Link;                /* the same place: the link of the destructor */
extern u8 vtCutsceneTrophySign3[], vtCutsceneTrophySign3Maker[];
extern const LevelInfo cutsceneTrophySign3Info;
extern LevelMaker cutsceneTrophySign3Maker;
extern LevelMakerStatics cutsceneTrophySign3Statics;
extern NitroDtorLink cutsceneTrophySign3Link;                /* the same place: the link of the destructor */
extern u8 vtCutsceneTrophySign4[], vtCutsceneTrophySign4Maker[];
extern const LevelInfo cutsceneTrophySign4Info;
extern LevelMaker cutsceneTrophySign4Maker;
extern LevelMakerStatics cutsceneTrophySign4Statics;
extern NitroDtorLink cutsceneTrophySign4Link;                /* the same place: the link of the destructor */
extern u8 vtCutsceneTtUnlocked[], vtCutsceneTtUnlockedMaker[];
extern const LevelInfo cutsceneTtUnlockedInfo;
extern LevelMaker cutsceneTtUnlockedMaker;
extern LevelMakerStatics cutsceneTtUnlockedStatics;
extern NitroDtorLink cutsceneTtUnlockedLink;                /* the same place: the link of the destructor */
extern u8 vtCutsceneTajUnlocked[], vtCutsceneTajUnlockedMaker[];
extern const LevelInfo cutsceneTajUnlockedInfo;
extern LevelMaker cutsceneTajUnlockedMaker;
extern LevelMakerStatics cutsceneTajUnlockedStatics;
extern NitroDtorLink cutsceneTajUnlockedLink;                /* the same place: the link of the destructor */
extern u8 vtCutsceneWizpigUnlocked[], vtCutsceneWizpigUnlockedMaker[];
extern const LevelInfo cutsceneWizpigUnlockedInfo;
extern LevelMaker cutsceneWizpigUnlockedMaker;
extern LevelMakerStatics cutsceneWizpigUnlockedStatics;
extern NitroDtorLink cutsceneWizpigUnlockedLink;                /* the same place: the link of the destructor */
extern u8 vtCutsceneCoinsUnlocked[], vtCutsceneCoinsUnlockedMaker[];
extern const LevelInfo cutsceneCoinsUnlockedInfo;
extern LevelMaker cutsceneCoinsUnlockedMaker;
extern LevelMakerStatics cutsceneCoinsUnlockedStatics;
extern NitroDtorLink cutsceneCoinsUnlockedLink;                /* the same place: the link of the destructor */
extern const s32 cutsceneTrophySign1Clips[1];
extern const s16 cutsceneTrophySign1Lines[1];
extern const s32 cutsceneTrophySign2Clips[1];
extern const s16 cutsceneTrophySign2Lines[1];
extern const s32 cutsceneTrophySign3Clips[1];
extern const s16 cutsceneTrophySign3Lines[1];
extern const s32 cutsceneTrophySign4Clips[1];
extern const s16 cutsceneTrophySign4Lines[1];
extern const s32 cutsceneTtUnlockedClips[1];
extern const s16 cutsceneTtUnlockedLines[1];
extern const s32 cutsceneTajUnlockedClips[1];
extern const s16 cutsceneTajUnlockedLines[1];
extern const s32 cutsceneWizpigUnlockedClips[1];
extern const s16 cutsceneWizpigUnlockedLines[1];
extern const s32 cutsceneCoinsUnlockedClips[1];
extern const s16 cutsceneCoinsUnlockedLines[1];
extern const s16 cutsceneCoinsUnlockedSecondLines[1];

/* @implements ov4:020E6E60 ds cutsceneTrophySign1Update */
void cutsceneTrophySign1Update(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneTrophySign1Clips, 1, &self->clipIndex)) {
        gameSetNextScene(gSceneAfter);
    }
}

/* @implements ov4:020E6E88 ds cutsceneTrophySign1Destroy */
Cutscene *cutsceneTrophySign1Destroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E6E94 ds cutsceneTrophySign1Delete */
Cutscene *cutsceneTrophySign1Delete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E6EA8 ds cutsceneTrophySign1MakerDestroy */
void *cutsceneTrophySign1MakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E6EB4 ds cutsceneTrophySign1Make */
Cutscene *cutsceneTrophySign1Make(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneTrophySign1;
        cutsceneSetLower(self, 0x5A);
        cutsceneSetCaptions(self, cutsceneTrophySign1Lines, 1);
        gameSceneFadeInSub(self, 0);
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E6F04 ds cutsceneTrophySign2Update */
void cutsceneTrophySign2Update(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneTrophySign2Clips, 1, &self->clipIndex)) {
        gameSetNextScene(gSceneAfter);
    }
}

/* @implements ov4:020E6F2C ds cutsceneTrophySign2Destroy */
Cutscene *cutsceneTrophySign2Destroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E6F38 ds cutsceneTrophySign2Delete */
Cutscene *cutsceneTrophySign2Delete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E6F4C ds cutsceneTrophySign2MakerDestroy */
void *cutsceneTrophySign2MakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E6F58 ds cutsceneTrophySign2Make */
Cutscene *cutsceneTrophySign2Make(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneTrophySign2;
        cutsceneSetLower(self, 0x5A);
        cutsceneSetCaptions(self, cutsceneTrophySign2Lines, 1);
        gameSceneFadeInSub(self, 0);
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E6FA8 ds cutsceneTrophySign3Update */
void cutsceneTrophySign3Update(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneTrophySign3Clips, 1, &self->clipIndex)) {
        gameSetNextScene(gSceneAfter);
    }
}

/* @implements ov4:020E6FD0 ds cutsceneTrophySign3Destroy */
Cutscene *cutsceneTrophySign3Destroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E6FDC ds cutsceneTrophySign3Delete */
Cutscene *cutsceneTrophySign3Delete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E6FF0 ds cutsceneTrophySign3MakerDestroy */
void *cutsceneTrophySign3MakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E6FFC ds cutsceneTrophySign3Make */
Cutscene *cutsceneTrophySign3Make(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneTrophySign3;
        cutsceneSetLower(self, 0x5A);
        cutsceneSetCaptions(self, cutsceneTrophySign3Lines, 1);
        gameSceneFadeInSub(self, 0);
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E704C ds cutsceneTrophySign4Update */
void cutsceneTrophySign4Update(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneTrophySign4Clips, 1, &self->clipIndex)) {
        gameSetNextScene(gSceneAfter);
    }
}

/* @implements ov4:020E7074 ds cutsceneTrophySign4Destroy */
Cutscene *cutsceneTrophySign4Destroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E7080 ds cutsceneTrophySign4Delete */
Cutscene *cutsceneTrophySign4Delete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E7094 ds cutsceneTrophySign4MakerDestroy */
void *cutsceneTrophySign4MakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E70A0 ds cutsceneTrophySign4Make */
Cutscene *cutsceneTrophySign4Make(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneTrophySign4;
        cutsceneSetLower(self, 0x5A);
        cutsceneSetCaptions(self, cutsceneTrophySign4Lines, 1);
        gameSceneFadeInSub(self, 0);
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E70F0 ds cutsceneTtUnlockedUpdate */
void cutsceneTtUnlockedUpdate(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneTtUnlockedClips, 1, &self->clipIndex)) {
        if (progressEndDetour(gameProgress, gLevel)) {
            gameState = 1;
        }
        gameSetNextScene(0x13);
    }
}

/* @implements ov4:020E7130 ds cutsceneTtUnlockedDestroy */
Cutscene *cutsceneTtUnlockedDestroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E713C ds cutsceneTtUnlockedDelete */
Cutscene *cutsceneTtUnlockedDelete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E7150 ds cutsceneTtUnlockedMakerDestroy */
void *cutsceneTtUnlockedMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E715C ds cutsceneTtUnlockedMake */
Cutscene *cutsceneTtUnlockedMake(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneTtUnlocked;
        cutsceneSetLower(self, 0x5A);
        cutsceneSetCaptions(self, cutsceneTtUnlockedLines, 1);
        gameSceneFadeInSub(self, 0);
        self->loops = 0;
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E71B0 ds cutsceneTajUnlockedUpdate */
void cutsceneTajUnlockedUpdate(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneTajUnlockedClips, 1, &self->clipIndex)) {
        gameSetNextScene(0x7E);
    }
}

/* @implements ov4:020E71D0 ds cutsceneTajUnlockedDestroy */
Cutscene *cutsceneTajUnlockedDestroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E71DC ds cutsceneTajUnlockedDelete */
Cutscene *cutsceneTajUnlockedDelete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E71F0 ds cutsceneTajUnlockedMakerDestroy */
void *cutsceneTajUnlockedMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E71FC ds cutsceneTajUnlockedMake */
Cutscene *cutsceneTajUnlockedMake(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneTajUnlocked;
        cutsceneSetLower(self, 0x5A);
        cutsceneSetCaptions(self, cutsceneTajUnlockedLines, 1);
        gameSceneFadeInSub(self, 0);
        self->loops = 0;
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E7250 ds cutsceneWizpigUnlockedUpdate */
void cutsceneWizpigUnlockedUpdate(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneWizpigUnlockedClips, 1, &self->clipIndex)) {
        gameSetNextScene(0x7E);
    }
}

/* @implements ov4:020E7270 ds cutsceneWizpigUnlockedDestroy */
Cutscene *cutsceneWizpigUnlockedDestroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E727C ds cutsceneWizpigUnlockedDelete */
Cutscene *cutsceneWizpigUnlockedDelete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E7290 ds cutsceneWizpigUnlockedMakerDestroy */
void *cutsceneWizpigUnlockedMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E729C ds cutsceneWizpigUnlockedMake */
Cutscene *cutsceneWizpigUnlockedMake(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneWizpigUnlocked;
        cutsceneSetLower(self, 0x5A);
        cutsceneSetCaptions(self, cutsceneWizpigUnlockedLines, 1);
        gameSceneFadeInSub(self, 0);
        self->loops = 0;
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E73C0 ds cutsceneCoinsUnlockedUpdate */
void cutsceneCoinsUnlockedUpdate(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneCoinsUnlockedClips, 1, &self->clipIndex)) {
        gameSetNextScene(progressGetLastWorld(gameProgress, gameKind));
    }
}

/* @implements ov4:020E73F0 ds cutsceneCoinsUnlockedDestroy */
Cutscene *cutsceneCoinsUnlockedDestroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E73FC ds cutsceneCoinsUnlockedDelete */
Cutscene *cutsceneCoinsUnlockedDelete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E7410 ds cutsceneCoinsUnlockedMakerDestroy */
void *cutsceneCoinsUnlockedMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E741C ds cutsceneCoinsUnlockedMake */
Cutscene *cutsceneCoinsUnlockedMake(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneCoinsUnlocked;
        cutsceneSetLower(self, 0x5A);
        if (gameKind == 0) {
            cutsceneSetTalk(self, cutsceneCoinsUnlockedLines, 1);
        } else if (gameKind == 2) {
            cutsceneSetTalk(self, cutsceneCoinsUnlockedSecondLines, 1);
        }
        gameSceneFadeInSub(self, 0);
        self->loops = 1;
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E81D0 ds cutsceneTrophySign1Register
   the maker of the level LEVEL_TROPHYSIGN1.lev, made when the overlay is loaded */
void cutsceneTrophySign1Register(void)
{
    sceneMakerInit(&cutsceneTrophySign1Maker, &cutsceneTrophySign1Info);
    cutsceneTrophySign1Statics.maker.vt = vtCutsceneTrophySign1Maker;
    __register_global_object(&cutsceneTrophySign1Maker, cutsceneTrophySign1MakerDestroy, &cutsceneTrophySign1Link);
}

/* @implements ov4:020E8204 ds cutsceneTrophySign2Register
   the maker of the level LEVEL_TROPHYSIGN2.lev, made when the overlay is loaded */
void cutsceneTrophySign2Register(void)
{
    sceneMakerInit(&cutsceneTrophySign2Maker, &cutsceneTrophySign2Info);
    cutsceneTrophySign2Statics.maker.vt = vtCutsceneTrophySign2Maker;
    __register_global_object(&cutsceneTrophySign2Maker, cutsceneTrophySign2MakerDestroy, &cutsceneTrophySign2Link);
}

/* @implements ov4:020E8238 ds cutsceneTrophySign3Register
   the maker of the level LEVEL_TROPHYSIGN3.lev, made when the overlay is loaded */
void cutsceneTrophySign3Register(void)
{
    sceneMakerInit(&cutsceneTrophySign3Maker, &cutsceneTrophySign3Info);
    cutsceneTrophySign3Statics.maker.vt = vtCutsceneTrophySign3Maker;
    __register_global_object(&cutsceneTrophySign3Maker, cutsceneTrophySign3MakerDestroy, &cutsceneTrophySign3Link);
}

/* @implements ov4:020E826C ds cutsceneTrophySign4Register
   the maker of the level LEVEL_TROPHYSIGN4.lev, made when the overlay is loaded */
void cutsceneTrophySign4Register(void)
{
    sceneMakerInit(&cutsceneTrophySign4Maker, &cutsceneTrophySign4Info);
    cutsceneTrophySign4Statics.maker.vt = vtCutsceneTrophySign4Maker;
    __register_global_object(&cutsceneTrophySign4Maker, cutsceneTrophySign4MakerDestroy, &cutsceneTrophySign4Link);
}

/* @implements ov4:020E82A0 ds cutsceneTtUnlockedRegister
   the maker of the level LEVEL_TT_UNLOCKED.lev, made when the overlay is loaded */
void cutsceneTtUnlockedRegister(void)
{
    sceneMakerInit(&cutsceneTtUnlockedMaker, &cutsceneTtUnlockedInfo);
    cutsceneTtUnlockedStatics.maker.vt = vtCutsceneTtUnlockedMaker;
    __register_global_object(&cutsceneTtUnlockedMaker, cutsceneTtUnlockedMakerDestroy, &cutsceneTtUnlockedLink);
}

/* @implements ov4:020E82D4 ds cutsceneTajUnlockedRegister
   the maker of the level LEVEL_TAJ_UNLOCKED.lev, made when the overlay is loaded */
void cutsceneTajUnlockedRegister(void)
{
    sceneMakerInit(&cutsceneTajUnlockedMaker, &cutsceneTajUnlockedInfo);
    cutsceneTajUnlockedStatics.maker.vt = vtCutsceneTajUnlockedMaker;
    __register_global_object(&cutsceneTajUnlockedMaker, cutsceneTajUnlockedMakerDestroy, &cutsceneTajUnlockedLink);
}

/* @implements ov4:020E8308 ds cutsceneWizpigUnlockedRegister
   the maker of the level LEVEL_WIZPIG_UNLOCKED.lev, made when the overlay is loaded */
void cutsceneWizpigUnlockedRegister(void)
{
    sceneMakerInit(&cutsceneWizpigUnlockedMaker, &cutsceneWizpigUnlockedInfo);
    cutsceneWizpigUnlockedStatics.maker.vt = vtCutsceneWizpigUnlockedMaker;
    __register_global_object(&cutsceneWizpigUnlockedMaker, cutsceneWizpigUnlockedMakerDestroy, &cutsceneWizpigUnlockedLink);
}

/* @implements ov4:020E833C ds cutsceneCoinsUnlockedRegister
   the maker of the level LEVEL_SILVERCOIN_UNLOCKED.lev, made when the overlay is loaded */
void cutsceneCoinsUnlockedRegister(void)
{
    sceneMakerInit(&cutsceneCoinsUnlockedMaker, &cutsceneCoinsUnlockedInfo);
    cutsceneCoinsUnlockedStatics.maker.vt = vtCutsceneCoinsUnlockedMaker;
    __register_global_object(&cutsceneCoinsUnlockedMaker, cutsceneCoinsUnlockedMakerDestroy, &cutsceneCoinsUnlockedLink);
}

}
