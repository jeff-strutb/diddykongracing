/* cutscenestory.cpp: the cutscenes that tell the story: how it begins, Taj's welcome, the lighthouse, the head of the
   mountain that opens, and what follows when Wizpig is beaten. Each has its functions, and an object that makes it. */
#include "ds.h"
#include "cutscene.h"

extern "C" {

struct TimedScene : Cutscene {                       /* its lines run on by themselves */
    s32 lineFrames;                                 /* 4B4: this line has stood */
    s32 lineTimeCount;                              /* 4B8 */
};                                                  /* 4BC */
struct StoryScene : TimedScene {
    u8 standsStill;                                 /* 4BC: the seventh clip has begun */
};                                                  /* 4C0 */
struct TajStartScene : Cutscene {
    u32 startTime;                                  /* 4B4 */
};                                                  /* 4B8 */

extern u32 gTime;                              /* the time */
extern u8 vtCutsceneStory[], vtCutsceneStoryMaker[];
extern const LevelInfo cutsceneStoryInfo;
extern LevelMaker cutsceneStoryMaker;
extern LevelMakerStatics cutsceneStoryStatics;
extern NitroDtorLink cutsceneStoryLink;                /* the same place: the link of the destructor */
extern u8 vtCutsceneWizpigDefeated[], vtCutsceneWizpigDefeatedMaker[];
extern const LevelInfo cutsceneWizpigDefeatedInfo;
extern LevelMaker cutsceneWizpigDefeatedMaker;
extern LevelMakerStatics cutsceneWizpigDefeatedStatics;
extern NitroDtorLink cutsceneWizpigDefeatedLink;                /* the same place: the link of the destructor */
extern u8 vtCutsceneFinal[], vtCutsceneFinalMaker[];
extern const LevelInfo cutsceneFinalInfo;
extern LevelMaker cutsceneFinalMaker;
extern LevelMakerStatics cutsceneFinalStatics;
extern NitroDtorLink cutsceneFinalLink;                /* the same place: the link of the destructor */
extern u8 vtCutsceneBeforeSpace[], vtCutsceneBeforeSpaceMaker[];
extern const LevelInfo cutsceneBeforeSpaceInfo;
extern LevelMaker cutsceneBeforeSpaceMaker;
extern LevelMakerStatics cutsceneBeforeSpaceStatics;
extern NitroDtorLink cutsceneBeforeSpaceLink;                /* the same place: the link of the destructor */
extern u8 vtCutsceneTajStart[], vtCutsceneTajStartMaker[];
extern const LevelInfo cutsceneTajStartInfo;
extern LevelMaker cutsceneTajStartMaker;
extern LevelMakerStatics cutsceneTajStartStatics;
extern NitroDtorLink cutsceneTajStartLink;                /* the same place: the link of the destructor */
extern u8 vtCutsceneDrumstick[], vtCutsceneDrumstickMaker[];
extern const LevelInfo cutsceneDrumstickInfo;
extern LevelMaker cutsceneDrumstickMaker;
extern LevelMakerStatics cutsceneDrumstickStatics;
extern NitroDtorLink cutsceneDrumstickLink;                /* the same place: the link of the destructor */
extern u8 vtCutsceneLighthouse[], vtCutsceneLighthouseMaker[];
extern const LevelInfo cutsceneLighthouseInfo;
extern LevelMaker cutsceneLighthouseMaker;
extern LevelMakerStatics cutsceneLighthouseStatics;
extern NitroDtorLink cutsceneLighthouseLink;                /* the same place: the link of the destructor */
extern u8 vtCutsceneHeadOpens[], vtCutsceneHeadOpensMaker[];
extern const LevelInfo cutsceneHeadOpensInfo;
extern LevelMaker cutsceneHeadOpensMaker;
extern LevelMakerStatics cutsceneHeadOpensStatics;
extern NitroDtorLink cutsceneHeadOpensLink;                /* the same place: the link of the destructor */
extern const s32 cutsceneStoryClips[8];
extern const s16 cutsceneStoryLines[12];
extern const s32 cutsceneWizpigDefeatedClips[1];
extern const s16 cutsceneWizpigDefeatedFirstLines[3];
extern const s16 cutsceneWizpigDefeatedLines[1];
extern const s32 cutsceneFinalClips[2];
extern const s16 cutsceneFinalLines[2];
extern const s32 cutsceneBeforeSpaceClips[1];
extern const s16 cutsceneBeforeSpaceLines[3];
extern const s32 cutsceneTajStartClips[1];
extern const s16 cutsceneTajStartLines[1];
extern const s32 cutsceneDrumstickClips[1];
extern const s16 cutsceneDrumstickLines[1];
extern const s32 cutsceneLighthouseClips[1];
extern const s16 cutsceneLighthouseLines[1];
extern const s32 cutsceneHeadOpensClips[1];
extern const s16 cutsceneHeadOpensLines[1];
extern const s32 cutsceneBeforeSpaceLineTimes[3];
extern const s32 cutsceneStoryLineTimes[12];

/* @implements ov4:020E3D38 ds cutsceneWizpigDefeatedUpdate */
void cutsceneWizpigDefeatedUpdate(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneWizpigDefeatedClips, 1, &self->clipIndex)) {
        gVehicle = 0;
        gameSetNextScene(0x94);
    }
}

/* @implements ov4:020E3D64 ds cutsceneWizpigDefeatedDestroy */
Cutscene *cutsceneWizpigDefeatedDestroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E3D70 ds cutsceneWizpigDefeatedDelete */
Cutscene *cutsceneWizpigDefeatedDelete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E3D84 ds cutsceneWizpigDefeatedMakerDestroy */
void *cutsceneWizpigDefeatedMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E3D90 ds cutsceneWizpigDefeatedMake */
Cutscene *cutsceneWizpigDefeatedMake(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneWizpigDefeated;
        cutsceneSetLower(self, 0x5A);
        cutsceneLoadSky(self, 0x88);
        if (gFirstTime) {
            cutsceneSetTalk(self, cutsceneWizpigDefeatedFirstLines, 3);
        } else {
            cutsceneSetTalk(self, cutsceneWizpigDefeatedLines, 1);
        }
        gameSceneFadeInSub(self, 0);
        self->loops = 1;
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E3FB4 ds cutsceneFinalUpdate */
void cutsceneFinalUpdate(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneFinalClips, 2, &self->clipIndex)) {
        gameState = 1;
        gameSetNextScene(0xB7);
    }
}

/* @implements ov4:020E3FE0 ds cutsceneFinalDestroy */
Cutscene *cutsceneFinalDestroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E3FEC ds cutsceneFinalDelete */
Cutscene *cutsceneFinalDelete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E4000 ds cutsceneFinalMakerDestroy */
void *cutsceneFinalMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E400C ds cutsceneFinalMake */
Cutscene *cutsceneFinalMake(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneFinal;
        cutsceneSetLower(self, 0x5A);
        gameSceneFadeInSub(self, 0);
        cutsceneSetCaptions(self, cutsceneFinalLines, 2);
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E405C ds cutsceneBeforeSpaceLineDone
   goes on to the next line when this one has stood its time */
void cutsceneBeforeSpaceLineDone(TimedScene *self)
{
    s32 shown = self->line - 1;

    if (shown < self->lineTimeCount) {
        s32 time = cutsceneBeforeSpaceLineTimes[shown];

        if (time != -1) {
            self->lineFrames++;
            if (self->lineFrames >= time) {
                self->lineFrames = 0;
                if (self->line < self->lineCount) {
                    cutsceneSay(self, self->lines[self->line]);
                    self->line++;
                }
            }
        }
    }
}

/* @implements ov4:020E40C8 ds cutsceneBeforeSpaceUpdate */
void cutsceneBeforeSpaceUpdate(TimedScene *self)
{
    if (cutscenePlay(self, cutsceneBeforeSpaceClips, 1, &self->clipIndex)) {
        gVehicle = 0;
        gameSetNextScene(0x94);
    }
}

/* @implements ov4:020E40F4 ds cutsceneBeforeSpaceDestroy */
TimedScene *cutsceneBeforeSpaceDestroy(TimedScene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E4100 ds cutsceneBeforeSpaceDelete */
TimedScene *cutsceneBeforeSpaceDelete(TimedScene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E4114 ds cutsceneBeforeSpaceMakerDestroy */
void *cutsceneBeforeSpaceMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E4120 ds cutsceneBeforeSpaceMake */
TimedScene *cutsceneBeforeSpaceMake(void)
{
    TimedScene *self = (TimedScene *) objectNew(sizeof(TimedScene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneBeforeSpace;
        cutsceneSetLower(self, 0x5A);
        cutsceneLoadSky(self, 0x88);
        cutsceneSetCaptions(self, cutsceneBeforeSpaceLines, 3);
        gameSceneFadeInSub(self, 0);
        self->clipIndex = 0;
        self->lineFrames = 0;
        self->lineTimeCount = 3;
        self->update();
    }
    return self;
}

/* @implements ov4:020E4180 ds cutsceneTajStartUpdate
   for the first 980 ticks the line may not be closed */
void cutsceneTajStartUpdate(TajStartScene *self)
{
    if (self->text != NULL) {
        if (gTime - self->startTime < 980) {
            self->text->frozen = 1;
        } else {
            self->text->frozen = 0;
        }
    }
    if (cutscenePlay(self, cutsceneTajStartClips, 1, &self->clipIndex)) {
        gameSetNextScene(0x7E);
    }
}

/* @implements ov4:020E41D0 ds cutsceneTajStartDestroy */
TajStartScene *cutsceneTajStartDestroy(TajStartScene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E41DC ds cutsceneTajStartDelete */
TajStartScene *cutsceneTajStartDelete(TajStartScene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E41F0 ds cutsceneTajStartMakerDestroy */
void *cutsceneTajStartMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E41FC ds cutsceneTajStartMake */
TajStartScene *cutsceneTajStartMake(void)
{
    TajStartScene *self = (TajStartScene *) objectNew(sizeof(TajStartScene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneTajStart;
        cutsceneSetLower(self, 0x5A);
        cutsceneSetCaptions(self, cutsceneTajStartLines, 1);
        gameSceneFadeInSub(self, 0);
        self->clipIndex = 0;
        self->startTime = gTime;
        self->update();
    }
    return self;
}

/* @implements ov4:020E4548 ds cutsceneDrumstickUpdate */
void cutsceneDrumstickUpdate(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneDrumstickClips, 1, &self->clipIndex)) {
        gameSetNextScene(0x7E);
    }
}

/* @implements ov4:020E4568 ds cutsceneDrumstickDestroy */
Cutscene *cutsceneDrumstickDestroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E4574 ds cutsceneDrumstickDelete */
Cutscene *cutsceneDrumstickDelete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E4588 ds cutsceneDrumstickMakerDestroy */
void *cutsceneDrumstickMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E4594 ds cutsceneDrumstickMake */
Cutscene *cutsceneDrumstickMake(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneDrumstick;
        cutsceneSetLower(self, 0x5A);
        cutsceneSetCaptions(self, cutsceneDrumstickLines, 1);
        gameSceneFadeInSub(self, 0);
        self->loops = 0;
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E45E8 ds cutsceneLighthouseUpdate */
void cutsceneLighthouseUpdate(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneLighthouseClips, 1, &self->clipIndex)) {
        gameSetNextScene(0x7E);
    }
}

/* @implements ov4:020E4608 ds cutsceneLighthouseDestroy */
Cutscene *cutsceneLighthouseDestroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E4614 ds cutsceneLighthouseDelete */
Cutscene *cutsceneLighthouseDelete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E4628 ds cutsceneLighthouseMakerDestroy */
void *cutsceneLighthouseMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E4634 ds cutsceneLighthouseMake */
Cutscene *cutsceneLighthouseMake(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneLighthouse;
        cutsceneSetLower(self, 0x5A);
        cutsceneSetCaptions(self, cutsceneLighthouseLines, 1);
        gameSceneFadeInSub(self, 0);
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E5B18 ds cutsceneStoryLineDone
   goes on to the next line when this one has stood its time */
void cutsceneStoryLineDone(StoryScene *self)
{
    s32 shown = self->line - 1;

    if (shown < self->lineTimeCount) {
        s32 time = cutsceneStoryLineTimes[shown];

        if (time != -1) {
            self->lineFrames++;
            if (self->lineFrames >= time) {
                self->lineFrames = 0;
                if (self->line < self->lineCount) {
                    cutsceneSay(self, self->lines[self->line]);
                    self->line++;
                }
            }
        }
    }
}

/* @implements ov4:020E5B84 ds cutsceneStoryClipStarts
   each clip has its line, however many of the lines before it were seen */
void cutsceneStoryClipStarts(StoryScene *self)
{
    self->lineFrames = 0;
    switch (self->clipIndex) {
    case 0:
        break;
    case 1:
        if (self->line != 2) {
            self->line = 2;
        }
        break;
    case 2:
        if (self->line != 3) {
            self->line = 3;
        }
        break;
    case 3:
        if (self->line != 4) {
            self->line = 4;
        }
        break;
    case 4:
        if (self->line != 5) {
            self->line = 5;
        }
        break;
    case 5:
        if (self->line != 6) {
            self->line = 6;
        }
        break;
    case 6:
        if (self->line != 8) {
            self->line = 8;
        }
        self->standsStill = 1;
        break;
    case 7:
        if (self->line != 9) {
            self->line = 9;
        }
        break;
    }
}

/* @implements ov4:020E5C3C ds cutsceneStoryUpdate */
void cutsceneStoryUpdate(StoryScene *self)
{
    if (cutscenePlay(self, cutsceneStoryClips, 8, &self->clipIndex)) {
        progressSetWizpigAmulet(gameProgress, 1);
        gameState = 1;
        gameSetNextScene(0x96);
    }
    if (self->standsStill) {
        self->text->letterDelay = 0;
        self->text->everySecond = 1;
        self->standsStill = 0;
    }
}

/* @implements ov4:020E5C9C ds cutsceneStoryDestroy */
StoryScene *cutsceneStoryDestroy(StoryScene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E5CA8 ds cutsceneStoryDelete */
StoryScene *cutsceneStoryDelete(StoryScene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E5CBC ds cutsceneStoryMakerDestroy */
void *cutsceneStoryMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E5CC8 ds cutsceneStoryMake */
StoryScene *cutsceneStoryMake(void)
{
    StoryScene *self = (StoryScene *) objectNew(sizeof(StoryScene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneStory;
        cutsceneSetLower(self, 0x5A);
        gameSceneFadeInSub(self, 0);
        cutsceneSetCaptions(self, cutsceneStoryLines, 12);
        self->skipsAll = 1;
        self->clipIndex = 0;
        self->lineTimeCount = 12;
        self->update();
    }
    return self;
}

/* @implements ov4:020E5FB4 ds cutsceneHeadOpensUpdate
   the head of the mountain stands open from now on */
void cutsceneHeadOpensUpdate(Cutscene *self)
{
    if (cutscenePlay(self, cutsceneHeadOpensClips, 1, &self->clipIndex)) {
        progressSet(gameProgress, 0x10000);
        gameSetNextScene(0x7E);
        gameState = 1;
    }
}

/* @implements ov4:020E5FEC ds cutsceneHeadOpensDestroy */
Cutscene *cutsceneHeadOpensDestroy(Cutscene *self)
{
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E5FF8 ds cutsceneHeadOpensDelete */
Cutscene *cutsceneHeadOpensDelete(Cutscene *self)
{
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E600C ds cutsceneHeadOpensMakerDestroy */
void *cutsceneHeadOpensMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E6018 ds cutsceneHeadOpensMake */
Cutscene *cutsceneHeadOpensMake(void)
{
    Cutscene *self = (Cutscene *) objectNew(sizeof(Cutscene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneHeadOpens;
        cutsceneSetLower(self, 0x5A);
        cutsceneSetCaptions(self, cutsceneHeadOpensLines, 1);
        gameSceneFadeInSub(self, 0);
        self->clipIndex = 0;
        self->update();
    }
    return self;
}

/* @implements ov4:020E7948 ds cutsceneWizpigDefeatedRegister
   the maker of the level LEVEL_WIZPIG_DEFEATED.lev, made when the overlay is loaded */
void cutsceneWizpigDefeatedRegister(void)
{
    sceneMakerInit(&cutsceneWizpigDefeatedMaker, &cutsceneWizpigDefeatedInfo);
    cutsceneWizpigDefeatedStatics.maker.vt = vtCutsceneWizpigDefeatedMaker;
    __register_global_object(&cutsceneWizpigDefeatedMaker, cutsceneWizpigDefeatedMakerDestroy, &cutsceneWizpigDefeatedLink);
}

/* @implements ov4:020E797C ds cutsceneFinalRegister
   the maker of the level LEVEL_FINAL_CUTSCENE.lev, made when the overlay is loaded */
void cutsceneFinalRegister(void)
{
    sceneMakerInit(&cutsceneFinalMaker, &cutsceneFinalInfo);
    cutsceneFinalStatics.maker.vt = vtCutsceneFinalMaker;
    __register_global_object(&cutsceneFinalMaker, cutsceneFinalMakerDestroy, &cutsceneFinalLink);
}

/* @implements ov4:020E79B0 ds cutsceneBeforeSpaceRegister
   the maker of the level LEVEL_WIZPIGEND_BEFORESPACE.lev, made when the overlay is loaded */
void cutsceneBeforeSpaceRegister(void)
{
    sceneMakerInit(&cutsceneBeforeSpaceMaker, &cutsceneBeforeSpaceInfo);
    cutsceneBeforeSpaceStatics.maker.vt = vtCutsceneBeforeSpaceMaker;
    __register_global_object(&cutsceneBeforeSpaceMaker, cutsceneBeforeSpaceMakerDestroy, &cutsceneBeforeSpaceLink);
}

/* @implements ov4:020E79E4 ds cutsceneTajStartRegister
   the maker of the level LEVEL_TAJ_STARTGAME.lev, made when the overlay is loaded */
void cutsceneTajStartRegister(void)
{
    sceneMakerInit(&cutsceneTajStartMaker, &cutsceneTajStartInfo);
    cutsceneTajStartStatics.maker.vt = vtCutsceneTajStartMaker;
    __register_global_object(&cutsceneTajStartMaker, cutsceneTajStartMakerDestroy, &cutsceneTajStartLink);
}

/* @implements ov4:020E7AE8 ds cutsceneDrumstickRegister
   the maker of the level LEVEL_DRUMSTICK_UNLOCKED.lev, made when the overlay is loaded */
void cutsceneDrumstickRegister(void)
{
    sceneMakerInit(&cutsceneDrumstickMaker, &cutsceneDrumstickInfo);
    cutsceneDrumstickStatics.maker.vt = vtCutsceneDrumstickMaker;
    __register_global_object(&cutsceneDrumstickMaker, cutsceneDrumstickMakerDestroy, &cutsceneDrumstickLink);
}

/* @implements ov4:020E7B1C ds cutsceneLighthouseRegister
   the maker of the level LEVEL_LIGHTHOUSE_LAUNCH.lev, made when the overlay is loaded */
void cutsceneLighthouseRegister(void)
{
    sceneMakerInit(&cutsceneLighthouseMaker, &cutsceneLighthouseInfo);
    cutsceneLighthouseStatics.maker.vt = vtCutsceneLighthouseMaker;
    __register_global_object(&cutsceneLighthouseMaker, cutsceneLighthouseMakerDestroy, &cutsceneLighthouseLink);
}

/* @implements ov4:020E7F94 ds cutsceneStoryRegister
   the maker of the level LEVEL_STORY.lev, made when the overlay is loaded */
void cutsceneStoryRegister(void)
{
    sceneMakerInit(&cutsceneStoryMaker, &cutsceneStoryInfo);
    cutsceneStoryStatics.maker.vt = vtCutsceneStoryMaker;
    __register_global_object(&cutsceneStoryMaker, cutsceneStoryMakerDestroy, &cutsceneStoryLink);
}

/* @implements ov4:020E8064 ds cutsceneHeadOpensRegister
   the maker of the level LEVEL_WIZPIGHEADOPEN.lev, made when the overlay is loaded */
void cutsceneHeadOpensRegister(void)
{
    sceneMakerInit(&cutsceneHeadOpensMaker, &cutsceneHeadOpensInfo);
    cutsceneHeadOpensStatics.maker.vt = vtCutsceneHeadOpensMaker;
    __register_global_object(&cutsceneHeadOpensMaker, cutsceneHeadOpensMakerDestroy, &cutsceneHeadOpensLink);
}

}
