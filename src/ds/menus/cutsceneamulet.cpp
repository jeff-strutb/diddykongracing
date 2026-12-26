/* cutsceneamulet.cpp: the eight cutscenes in which a part of an amulet is won: four of T.T.'s, four of Wizpig's. */
#include "ds.h"
#include "cutscene.h"

extern "C" {

extern u8 vtCutsceneTtAmulet1[], vtCutsceneTtAmulet1Maker[];
extern const LevelInfo cutsceneTtAmulet1Info;
extern LevelMaker cutsceneTtAmulet1Maker;
extern LevelMakerStatics cutsceneTtAmulet1Statics;
extern NitroDtorLink cutsceneTtAmulet1Link;                /* the same place: the link of the destructor */
extern u8 vtCutsceneTtAmulet2[], vtCutsceneTtAmulet2Maker[];
extern const LevelInfo cutsceneTtAmulet2Info;
extern LevelMaker cutsceneTtAmulet2Maker;
extern LevelMakerStatics cutsceneTtAmulet2Statics;
extern NitroDtorLink cutsceneTtAmulet2Link;                /* the same place: the link of the destructor */
extern u8 vtCutsceneTtAmulet3[], vtCutsceneTtAmulet3Maker[];
extern const LevelInfo cutsceneTtAmulet3Info;
extern LevelMaker cutsceneTtAmulet3Maker;
extern LevelMakerStatics cutsceneTtAmulet3Statics;
extern NitroDtorLink cutsceneTtAmulet3Link;                /* the same place: the link of the destructor */
extern u8 vtCutsceneTtAmulet4[], vtCutsceneTtAmulet4Maker[];
extern const LevelInfo cutsceneTtAmulet4Info;
extern LevelMaker cutsceneTtAmulet4Maker;
extern LevelMakerStatics cutsceneTtAmulet4Statics;
extern NitroDtorLink cutsceneTtAmulet4Link;                /* the same place: the link of the destructor */
extern u8 vtCutsceneWizpigAmulet1[], vtCutsceneWizpigAmulet1Maker[];
extern const LevelInfo cutsceneWizpigAmulet1Info;
extern LevelMaker cutsceneWizpigAmulet1Maker;
extern LevelMakerStatics cutsceneWizpigAmulet1Statics;
extern NitroDtorLink cutsceneWizpigAmulet1Link;                /* the same place: the link of the destructor */
extern u8 vtCutsceneWizpigAmulet2[], vtCutsceneWizpigAmulet2Maker[];
extern const LevelInfo cutsceneWizpigAmulet2Info;
extern LevelMaker cutsceneWizpigAmulet2Maker;
extern LevelMakerStatics cutsceneWizpigAmulet2Statics;
extern NitroDtorLink cutsceneWizpigAmulet2Link;                /* the same place: the link of the destructor */
extern u8 vtCutsceneWizpigAmulet3[], vtCutsceneWizpigAmulet3Maker[];
extern const LevelInfo cutsceneWizpigAmulet3Info;
extern LevelMaker cutsceneWizpigAmulet3Maker;
extern LevelMakerStatics cutsceneWizpigAmulet3Statics;
extern NitroDtorLink cutsceneWizpigAmulet3Link;                /* the same place: the link of the destructor */
extern u8 vtCutsceneWizpigAmulet4[], vtCutsceneWizpigAmulet4Maker[];
extern const LevelInfo cutsceneWizpigAmulet4Info;
extern LevelMaker cutsceneWizpigAmulet4Maker;
extern LevelMakerStatics cutsceneWizpigAmulet4Statics;
extern NitroDtorLink cutsceneWizpigAmulet4Link;                /* the same place: the link of the destructor */
extern const s32 cutsceneTtAmulet1Clips[1];
extern const s16 cutsceneTtAmulet1Lines[1];
extern const s32 cutsceneTtAmulet2Clips[1];
extern const s16 cutsceneTtAmulet2Lines[1];
extern const s32 cutsceneTtAmulet3Clips[1];
extern const s16 cutsceneTtAmulet3Lines[1];
extern const s32 cutsceneTtAmulet4Clips[1];
extern const s16 cutsceneTtAmulet4Lines[1];
extern const s32 cutsceneWizpigAmulet1Clips[1];
extern const s16 cutsceneWizpigAmulet1Lines[1];
extern const s32 cutsceneWizpigAmulet2Clips[1];
extern const s16 cutsceneWizpigAmulet2Lines[1];
extern const s32 cutsceneWizpigAmulet3Clips[1];
extern const s16 cutsceneWizpigAmulet3Lines[1];
extern const s32 cutsceneWizpigAmulet4Clips[1];
extern const s16 cutsceneWizpigAmulet4Lines[1];

/* @implements ov4:020E5480 ds cutsceneTtAmulet1Update */
void cutsceneTtAmulet1Update(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneTtAmulet1Clips, 1, &self->clipIndex)) {
        gameSetNextScene(progressGetLastWorld(gameProgress, gameKind));
    }
}

/* @implements ov4:020E54B0 ds cutsceneTtAmulet1Destroy */
Cutscene *cutsceneTtAmulet1Destroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E54BC ds cutsceneTtAmulet1Delete */
Cutscene *cutsceneTtAmulet1Delete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E54D0 ds cutsceneTtAmulet1MakerDestroy */
void *cutsceneTtAmulet1MakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E54DC ds cutsceneTtAmulet1Make */
Cutscene *cutsceneTtAmulet1Make(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneTtAmulet1;
        cutsceneSetLower(self, 0x5A);
        cutsceneSetTalk(self, cutsceneTtAmulet1Lines, 1);
        gameSceneFadeInSub(self, 0);
        self->loops = 1;
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E5534 ds cutsceneTtAmulet2Update */
void cutsceneTtAmulet2Update(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneTtAmulet2Clips, 1, &self->clipIndex)) {
        gameSetNextScene(progressGetLastWorld(gameProgress, gameKind));
    }
}

/* @implements ov4:020E5564 ds cutsceneTtAmulet2Destroy */
Cutscene *cutsceneTtAmulet2Destroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E5570 ds cutsceneTtAmulet2Delete */
Cutscene *cutsceneTtAmulet2Delete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E5584 ds cutsceneTtAmulet2MakerDestroy */
void *cutsceneTtAmulet2MakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E5590 ds cutsceneTtAmulet2Make */
Cutscene *cutsceneTtAmulet2Make(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneTtAmulet2;
        cutsceneSetLower(self, 0x5A);
        cutsceneSetTalk(self, cutsceneTtAmulet2Lines, 1);
        gameSceneFadeInSub(self, 0);
        self->loops = 1;
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E55E8 ds cutsceneTtAmulet3Update */
void cutsceneTtAmulet3Update(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneTtAmulet3Clips, 1, &self->clipIndex)) {
        gameSetNextScene(progressGetLastWorld(gameProgress, gameKind));
    }
}

/* @implements ov4:020E5618 ds cutsceneTtAmulet3Destroy */
Cutscene *cutsceneTtAmulet3Destroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E5624 ds cutsceneTtAmulet3Delete */
Cutscene *cutsceneTtAmulet3Delete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E5638 ds cutsceneTtAmulet3MakerDestroy */
void *cutsceneTtAmulet3MakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E5644 ds cutsceneTtAmulet3Make */
Cutscene *cutsceneTtAmulet3Make(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneTtAmulet3;
        cutsceneSetLower(self, 0x5A);
        cutsceneSetTalk(self, cutsceneTtAmulet3Lines, 1);
        gameSceneFadeInSub(self, 0);
        self->loops = 1;
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E569C ds cutsceneTtAmulet4Update */
void cutsceneTtAmulet4Update(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneTtAmulet4Clips, 1, &self->clipIndex)) {
        gameSetNextScene(progressGetLastWorld(gameProgress, gameKind));
    }
}

/* @implements ov4:020E56CC ds cutsceneTtAmulet4Destroy */
Cutscene *cutsceneTtAmulet4Destroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E56D8 ds cutsceneTtAmulet4Delete */
Cutscene *cutsceneTtAmulet4Delete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E56EC ds cutsceneTtAmulet4MakerDestroy */
void *cutsceneTtAmulet4MakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E56F8 ds cutsceneTtAmulet4Make */
Cutscene *cutsceneTtAmulet4Make(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneTtAmulet4;
        cutsceneSetLower(self, 0x5A);
        cutsceneSetTalk(self, cutsceneTtAmulet4Lines, 1);
        gameSceneFadeInSub(self, 0);
        self->loops = 1;
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E5750 ds cutsceneWizpigAmulet1Update */
void cutsceneWizpigAmulet1Update(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneWizpigAmulet1Clips, 1, &self->clipIndex)) {
        gameSetNextScene(progressGetLastWorld(gameProgress, gameKind));
    }
}

/* @implements ov4:020E5780 ds cutsceneWizpigAmulet1Destroy */
Cutscene *cutsceneWizpigAmulet1Destroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E578C ds cutsceneWizpigAmulet1Delete */
Cutscene *cutsceneWizpigAmulet1Delete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E57A0 ds cutsceneWizpigAmulet1MakerDestroy */
void *cutsceneWizpigAmulet1MakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E57AC ds cutsceneWizpigAmulet1Make */
Cutscene *cutsceneWizpigAmulet1Make(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneWizpigAmulet1;
        cutsceneSetLower(self, 0x5A);
        cutsceneSetTalk(self, cutsceneWizpigAmulet1Lines, 1);
        gameSceneFadeInSub(self, 0);
        self->loops = 1;
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E5804 ds cutsceneWizpigAmulet2Update */
void cutsceneWizpigAmulet2Update(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneWizpigAmulet2Clips, 1, &self->clipIndex)) {
        gameSetNextScene(progressGetLastWorld(gameProgress, gameKind));
    }
}

/* @implements ov4:020E5834 ds cutsceneWizpigAmulet2Destroy */
Cutscene *cutsceneWizpigAmulet2Destroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E5840 ds cutsceneWizpigAmulet2Delete */
Cutscene *cutsceneWizpigAmulet2Delete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E5854 ds cutsceneWizpigAmulet2MakerDestroy */
void *cutsceneWizpigAmulet2MakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E5860 ds cutsceneWizpigAmulet2Make */
Cutscene *cutsceneWizpigAmulet2Make(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneWizpigAmulet2;
        cutsceneSetLower(self, 0x5A);
        cutsceneSetTalk(self, cutsceneWizpigAmulet2Lines, 1);
        gameSceneFadeInSub(self, 0);
        self->loops = 1;
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E58B8 ds cutsceneWizpigAmulet3Update */
void cutsceneWizpigAmulet3Update(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneWizpigAmulet3Clips, 1, &self->clipIndex)) {
        gameSetNextScene(progressGetLastWorld(gameProgress, gameKind));
    }
}

/* @implements ov4:020E58E8 ds cutsceneWizpigAmulet3Destroy */
Cutscene *cutsceneWizpigAmulet3Destroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E58F4 ds cutsceneWizpigAmulet3Delete */
Cutscene *cutsceneWizpigAmulet3Delete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E5908 ds cutsceneWizpigAmulet3MakerDestroy */
void *cutsceneWizpigAmulet3MakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E5914 ds cutsceneWizpigAmulet3Make */
Cutscene *cutsceneWizpigAmulet3Make(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneWizpigAmulet3;
        cutsceneSetLower(self, 0x5A);
        cutsceneSetTalk(self, cutsceneWizpigAmulet3Lines, 1);
        gameSceneFadeInSub(self, 0);
        self->loops = 1;
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E596C ds cutsceneWizpigAmulet4Update */
void cutsceneWizpigAmulet4Update(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneWizpigAmulet4Clips, 1, &self->clipIndex)) {
        gameSetNextScene(progressGetLastWorld(gameProgress, gameKind));
    }
}

/* @implements ov4:020E599C ds cutsceneWizpigAmulet4Destroy */
Cutscene *cutsceneWizpigAmulet4Destroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E59A8 ds cutsceneWizpigAmulet4Delete */
Cutscene *cutsceneWizpigAmulet4Delete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E59BC ds cutsceneWizpigAmulet4MakerDestroy */
void *cutsceneWizpigAmulet4MakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E59C8 ds cutsceneWizpigAmulet4Make */
Cutscene *cutsceneWizpigAmulet4Make(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneWizpigAmulet4;
        cutsceneSetLower(self, 0x5A);
        cutsceneSetTalk(self, cutsceneWizpigAmulet4Lines, 1);
        gameSceneFadeInSub(self, 0);
        self->loops = 1;
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E7DC0 ds cutsceneTtAmulet1Register
   the maker of the level LEVEL_TT_AMULET_PART1.lev, made when the overlay is loaded */
void cutsceneTtAmulet1Register(void)
{
    sceneMakerInit(&cutsceneTtAmulet1Maker, &cutsceneTtAmulet1Info);
    cutsceneTtAmulet1Statics.maker.vt = vtCutsceneTtAmulet1Maker;
    __register_global_object(&cutsceneTtAmulet1Maker, cutsceneTtAmulet1MakerDestroy, &cutsceneTtAmulet1Link);
}

/* @implements ov4:020E7DF4 ds cutsceneTtAmulet2Register
   the maker of the level LEVEL_TT_AMULET_PART2.lev, made when the overlay is loaded */
void cutsceneTtAmulet2Register(void)
{
    sceneMakerInit(&cutsceneTtAmulet2Maker, &cutsceneTtAmulet2Info);
    cutsceneTtAmulet2Statics.maker.vt = vtCutsceneTtAmulet2Maker;
    __register_global_object(&cutsceneTtAmulet2Maker, cutsceneTtAmulet2MakerDestroy, &cutsceneTtAmulet2Link);
}

/* @implements ov4:020E7E28 ds cutsceneTtAmulet3Register
   the maker of the level LEVEL_TT_AMULET_PART3.lev, made when the overlay is loaded */
void cutsceneTtAmulet3Register(void)
{
    sceneMakerInit(&cutsceneTtAmulet3Maker, &cutsceneTtAmulet3Info);
    cutsceneTtAmulet3Statics.maker.vt = vtCutsceneTtAmulet3Maker;
    __register_global_object(&cutsceneTtAmulet3Maker, cutsceneTtAmulet3MakerDestroy, &cutsceneTtAmulet3Link);
}

/* @implements ov4:020E7E5C ds cutsceneTtAmulet4Register
   the maker of the level LEVEL_TT_AMULET_PART4.lev, made when the overlay is loaded */
void cutsceneTtAmulet4Register(void)
{
    sceneMakerInit(&cutsceneTtAmulet4Maker, &cutsceneTtAmulet4Info);
    cutsceneTtAmulet4Statics.maker.vt = vtCutsceneTtAmulet4Maker;
    __register_global_object(&cutsceneTtAmulet4Maker, cutsceneTtAmulet4MakerDestroy, &cutsceneTtAmulet4Link);
}

/* @implements ov4:020E7E90 ds cutsceneWizpigAmulet1Register
   the maker of the level LEVEL_WIZPIG_AMULET_PART1.lev, made when the overlay is loaded */
void cutsceneWizpigAmulet1Register(void)
{
    sceneMakerInit(&cutsceneWizpigAmulet1Maker, &cutsceneWizpigAmulet1Info);
    cutsceneWizpigAmulet1Statics.maker.vt = vtCutsceneWizpigAmulet1Maker;
    __register_global_object(&cutsceneWizpigAmulet1Maker, cutsceneWizpigAmulet1MakerDestroy, &cutsceneWizpigAmulet1Link);
}

/* @implements ov4:020E7EC4 ds cutsceneWizpigAmulet2Register
   the maker of the level LEVEL_WIZPIG_AMULET_PART2.lev, made when the overlay is loaded */
void cutsceneWizpigAmulet2Register(void)
{
    sceneMakerInit(&cutsceneWizpigAmulet2Maker, &cutsceneWizpigAmulet2Info);
    cutsceneWizpigAmulet2Statics.maker.vt = vtCutsceneWizpigAmulet2Maker;
    __register_global_object(&cutsceneWizpigAmulet2Maker, cutsceneWizpigAmulet2MakerDestroy, &cutsceneWizpigAmulet2Link);
}

/* @implements ov4:020E7EF8 ds cutsceneWizpigAmulet3Register
   the maker of the level LEVEL_WIZPIG_AMULET_PART3.lev, made when the overlay is loaded */
void cutsceneWizpigAmulet3Register(void)
{
    sceneMakerInit(&cutsceneWizpigAmulet3Maker, &cutsceneWizpigAmulet3Info);
    cutsceneWizpigAmulet3Statics.maker.vt = vtCutsceneWizpigAmulet3Maker;
    __register_global_object(&cutsceneWizpigAmulet3Maker, cutsceneWizpigAmulet3MakerDestroy, &cutsceneWizpigAmulet3Link);
}

/* @implements ov4:020E7F2C ds cutsceneWizpigAmulet4Register
   the maker of the level LEVEL_WIZPIG_AMULET_PART4.lev, made when the overlay is loaded */
void cutsceneWizpigAmulet4Register(void)
{
    sceneMakerInit(&cutsceneWizpigAmulet4Maker, &cutsceneWizpigAmulet4Info);
    cutsceneWizpigAmulet4Statics.maker.vt = vtCutsceneWizpigAmulet4Maker;
    __register_global_object(&cutsceneWizpigAmulet4Maker, cutsceneWizpigAmulet4MakerDestroy, &cutsceneWizpigAmulet4Link);
}

}
