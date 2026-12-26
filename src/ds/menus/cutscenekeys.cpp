/* cutscenekeys.cpp: the four cutscenes in which a key is found on a track. Each leads back to its world. */
#include "ds.h"
#include "cutscene.h"

extern "C" {

extern u8 vtCutsceneDinoKey[], vtCutsceneDinoKeyMaker[];
extern const LevelInfo cutsceneDinoKeyInfo;
extern LevelMaker cutsceneDinoKeyMaker;
extern LevelMakerStatics cutsceneDinoKeyStatics;
extern NitroDtorLink cutsceneDinoKeyLink;                /* the same place: the link of the destructor */
extern u8 vtCutsceneBeachKey[], vtCutsceneBeachKeyMaker[];
extern const LevelInfo cutsceneBeachKeyInfo;
extern LevelMaker cutsceneBeachKeyMaker;
extern LevelMakerStatics cutsceneBeachKeyStatics;
extern NitroDtorLink cutsceneBeachKeyLink;                /* the same place: the link of the destructor */
extern u8 vtCutsceneIceKey[], vtCutsceneIceKeyMaker[];
extern const LevelInfo cutsceneIceKeyInfo;
extern LevelMaker cutsceneIceKeyMaker;
extern LevelMakerStatics cutsceneIceKeyStatics;
extern NitroDtorLink cutsceneIceKeyLink;                /* the same place: the link of the destructor */
extern u8 vtCutsceneDragonKey[], vtCutsceneDragonKeyMaker[];
extern const LevelInfo cutsceneDragonKeyInfo;
extern LevelMaker cutsceneDragonKeyMaker;
extern LevelMakerStatics cutsceneDragonKeyStatics;
extern NitroDtorLink cutsceneDragonKeyLink;                /* the same place: the link of the destructor */
extern const s32 cutsceneDinoKeyClips[1];
extern const s16 cutsceneDinoKeyLines[1];
extern const s32 cutsceneBeachKeyClips[1];
extern const s16 cutsceneBeachKeyLines[1];
extern const s32 cutsceneIceKeyClips[1];
extern const s16 cutsceneIceKeyLines[1];
extern const s32 cutsceneDragonKeyClips[1];
extern const s16 cutsceneDragonKeyLines[1];

/* @implements ov4:020E4258 ds cutsceneDinoKeyUpdate */
void cutsceneDinoKeyUpdate(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneDinoKeyClips, 1, &self->clipIndex)) {
        if (progressEndDetour(gameProgress, gLevel)) {
            gameState = 1;
        }
        gameSetNextScene(0x79);
    }
}

/* @implements ov4:020E4298 ds cutsceneDinoKeyDestroy */
Cutscene *cutsceneDinoKeyDestroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E42A4 ds cutsceneDinoKeyDelete */
Cutscene *cutsceneDinoKeyDelete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E42B8 ds cutsceneDinoKeyMakerDestroy */
void *cutsceneDinoKeyMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E42C4 ds cutsceneDinoKeyMake */
Cutscene *cutsceneDinoKeyMake(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneDinoKey;
        cutsceneSetLower(self, 0x5A);
        cutsceneSetCaptions(self, cutsceneDinoKeyLines, 1);
        gameSceneFadeInSub(self, 0);
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E4314 ds cutsceneBeachKeyUpdate */
void cutsceneBeachKeyUpdate(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneBeachKeyClips, 1, &self->clipIndex)) {
        if (progressEndDetour(gameProgress, gLevel)) {
            gameState = 1;
        }
        gameSetNextScene(0x7A);
    }
}

/* @implements ov4:020E4354 ds cutsceneBeachKeyDestroy */
Cutscene *cutsceneBeachKeyDestroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E4360 ds cutsceneBeachKeyDelete */
Cutscene *cutsceneBeachKeyDelete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E4374 ds cutsceneBeachKeyMakerDestroy */
void *cutsceneBeachKeyMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E4380 ds cutsceneBeachKeyMake */
Cutscene *cutsceneBeachKeyMake(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneBeachKey;
        cutsceneSetLower(self, 0x5A);
        cutsceneSetCaptions(self, cutsceneBeachKeyLines, 1);
        gameSceneFadeInSub(self, 0);
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E43D0 ds cutsceneIceKeyUpdate */
void cutsceneIceKeyUpdate(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneIceKeyClips, 1, &self->clipIndex)) {
        if (progressEndDetour(gameProgress, gLevel)) {
            gameState = 1;
        }
        gameSetNextScene(0x7B);
    }
}

/* @implements ov4:020E4410 ds cutsceneIceKeyDestroy */
Cutscene *cutsceneIceKeyDestroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E441C ds cutsceneIceKeyDelete */
Cutscene *cutsceneIceKeyDelete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E4430 ds cutsceneIceKeyMakerDestroy */
void *cutsceneIceKeyMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E443C ds cutsceneIceKeyMake */
Cutscene *cutsceneIceKeyMake(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneIceKey;
        cutsceneSetLower(self, 0x5A);
        cutsceneSetCaptions(self, cutsceneIceKeyLines, 1);
        gameSceneFadeInSub(self, 0);
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E448C ds cutsceneDragonKeyUpdate */
void cutsceneDragonKeyUpdate(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneDragonKeyClips, 1, &self->clipIndex)) {
        if (progressEndDetour(gameProgress, gLevel)) {
            gameState = 1;
        }
        gameSetNextScene(0x7C);
    }
}

/* @implements ov4:020E44CC ds cutsceneDragonKeyDestroy */
Cutscene *cutsceneDragonKeyDestroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E44D8 ds cutsceneDragonKeyDelete */
Cutscene *cutsceneDragonKeyDelete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E44EC ds cutsceneDragonKeyMakerDestroy */
void *cutsceneDragonKeyMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E44F8 ds cutsceneDragonKeyMake */
Cutscene *cutsceneDragonKeyMake(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneDragonKey;
        cutsceneSetLower(self, 0x5A);
        cutsceneSetCaptions(self, cutsceneDragonKeyLines, 1);
        gameSceneFadeInSub(self, 0);
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E7A18 ds cutsceneDinoKeyRegister
   the maker of the level LEVEL_DINOKEY.lev, made when the overlay is loaded */
void cutsceneDinoKeyRegister(void)
{
    sceneMakerInit(&cutsceneDinoKeyMaker, &cutsceneDinoKeyInfo);
    cutsceneDinoKeyStatics.maker.vt = vtCutsceneDinoKeyMaker;
    __register_global_object(&cutsceneDinoKeyMaker, cutsceneDinoKeyMakerDestroy, &cutsceneDinoKeyLink);
}

/* @implements ov4:020E7A4C ds cutsceneBeachKeyRegister
   the maker of the level LEVEL_BEACHKEY.lev, made when the overlay is loaded */
void cutsceneBeachKeyRegister(void)
{
    sceneMakerInit(&cutsceneBeachKeyMaker, &cutsceneBeachKeyInfo);
    cutsceneBeachKeyStatics.maker.vt = vtCutsceneBeachKeyMaker;
    __register_global_object(&cutsceneBeachKeyMaker, cutsceneBeachKeyMakerDestroy, &cutsceneBeachKeyLink);
}

/* @implements ov4:020E7A80 ds cutsceneIceKeyRegister
   the maker of the level LEVEL_ICEKEY.lev, made when the overlay is loaded */
void cutsceneIceKeyRegister(void)
{
    sceneMakerInit(&cutsceneIceKeyMaker, &cutsceneIceKeyInfo);
    cutsceneIceKeyStatics.maker.vt = vtCutsceneIceKeyMaker;
    __register_global_object(&cutsceneIceKeyMaker, cutsceneIceKeyMakerDestroy, &cutsceneIceKeyLink);
}

/* @implements ov4:020E7AB4 ds cutsceneDragonKeyRegister
   the maker of the level LEVEL_DRAGONKEY.lev, made when the overlay is loaded */
void cutsceneDragonKeyRegister(void)
{
    sceneMakerInit(&cutsceneDragonKeyMaker, &cutsceneDragonKeyInfo);
    cutsceneDragonKeyStatics.maker.vt = vtCutsceneDragonKeyMaker;
    __register_global_object(&cutsceneDragonKeyMaker, cutsceneDragonKeyMakerDestroy, &cutsceneDragonKeyLink);
}

}
