/* cutscenetitles.cpp: the introduction and the credits. Both show the same three cards, which come and go by blending,
   over a sky that turns; the last one gets the title laid over it. The credits roll their lines up between them. */
#include "ds.h"
#include "cutscene.h"

extern "C" {

#define CREDITS_SLOTS 14

typedef struct { u16 *s; } SceneString;

typedef enum {
    TITLE_NONE, TITLE_1, TITLE_2, TITLE_3, TITLE_4, TITLE_5, TITLE_6, TITLE_7, TITLE_8, TITLE_9
} TitleStep;

struct IntroScene : Cutscene {
    s32 storyFrames;                                /* 4B4: put to 0, never read; the story's count for a line */
    TitleStep step, lastStep;                       /* 4B8 */
    s32 stepFrames;                                 /* 4C0 */
    s32 stepWait;                                   /* 4C4 */
    s32 skyTurnA, skyTurnB;                         /* 4C8 */
    SceneSprite *card;                              /* 4D0 */
    SceneSprite *title;                             /* 4D4 */
    fx32 blend;                                     /* 4D8: how much of the card is seen */
};                                                  /* 4DC */
struct CreditsScene : Cutscene {
    s32 storyFrames;                                /* 4B4: put to 0, never read; the story's count for a line */
    TitleStep step, lastStep;                       /* 4B8 */
    s32 stepFrames;                                 /* 4C0 */
    s32 stepWait;                                   /* 4C4 */
    s32 lineFrames;                                 /* 4C8: since the last line came */
    s32 skyTurnA, skyTurnB;                         /* 4CC */
    s32 nextSlot;                                   /* 4D4 */
    s32 nextLine;                                   /* 4D8 */
    s32 creditLines;                                /* 4DC */
    SceneSprite *card;                              /* 4E0 */
    SceneSprite *title;                             /* 4E4 */
    SceneSprite *slots[CREDITS_SLOTS];              /* 4E8 */
    SceneSprites lineSprites;                       /* 520 */
    fx32 blend;                                     /* 52C */
};                                                  /* 530 */

extern s32 gTitlesBackScene;                              /* the scene to come back to, 0 none */
extern u8 vtCutsceneIntro[], vtCutsceneIntroMaker[];
extern const LevelInfo cutsceneIntroInfo;
extern LevelMaker cutsceneIntroMaker;
extern LevelMakerStatics cutsceneIntroStatics;
extern NitroDtorLink cutsceneIntroLink;                /* the same place: the link of the destructor */
extern u8 vtCutsceneCredits[], vtCutsceneCreditsMaker[];
extern const LevelInfo cutsceneCreditsInfo;
extern LevelMaker cutsceneCreditsMaker;
extern LevelMakerStatics cutsceneCreditsStatics;
extern NitroDtorLink cutsceneCreditsLink;                /* the same place: the link of the destructor */
extern const s32 cutsceneIntroClips[1];
extern const s32 cutsceneCreditsClips[1];
extern const s16 creditsLines[228];

void spriteGetPlace(SceneSprite *self, s32 *x, s32 *y);
SceneSprite *spriteListAddTextAt(SceneSprites *sprites, u16 *text, s32 font, s32 x, s32 y, s32 screen);
void textSpriteCentreAt(SceneSprite *self, s32 x, s32 y);
SceneString *gameTextInit(void *self, u16 *text);
void gameTextDestroy(SceneString *self);
u16 *textGet(s32 id, s32 quiet);

/* the card comes in 15 frames and goes in the last 15 of its time */
static inline void introFade(IntroScene *self, s32 frame, s32 time)
{
    if (!gameSceneIsFading(self) && !self->leaving) {
        s32 seen;

        self->blend = FX_ONE;
        if (frame < 15) {
            self->blend = FX_Div(frame, 15);
        } else if (frame >= time - 15) {
            self->blend = FX_Div(time - frame, 15);
        }
        self->blend = fxClamp(self->blend, 0, FX_ONE);
        seen = FX_MulFunc(16, self->blend);
        G2_SetBlendAlpha(0, 0xF, seen, 16 - seen);
    }
}

/* the card comes in 15 frames and goes in the last 15 of its time */
static inline void creditsFade(CreditsScene *self, s32 frame, s32 time)
{
    if (!gameSceneIsFading(self) && !self->leaving) {
        s32 seen;

        self->blend = FX_ONE;
        if (frame < 15) {
            self->blend = FX_Div(frame, 15);
        } else if (frame >= time - 15) {
            self->blend = FX_Div(time - frame, 15);
        }
        self->blend = fxClamp(self->blend, 0, FX_ONE);
        seen = FX_MulFunc(16, self->blend);
        G2_SetBlendAlpha(0, 0xF, seen, 16 - seen);
    }
}

/* moves the lines up by one; true when none is left */
static inline BOOL creditsRoll(CreditsScene *self)
{
    BOOL empty = TRUE;

    for (s32 i = 0; i < CREDITS_SLOTS; i++) {
        if (self->slots[i] != NULL) {
            s32 x, y;

            empty = FALSE;
            spriteGetPlace(self->slots[i], &x, &y);
            y--;
            if (y < -9) {
                if (self->slots[i] != NULL) {
                    self->slots[i]->destroy();
                    self->slots[i] = NULL;
                }
            } else {
                self->slots[i]->moveTo(x << 12, y << 12);
                spriteSetFlags(self->slots[i], 0x4000);
            }
        }
    }
    return empty;
}

/* @implements ov4:020E36D8 ds cutsceneIntroDelete */
IntroScene *cutsceneIntroDelete(IntroScene *self)
{
    *(void **) self = vtCutsceneIntro;
    if (self->card != NULL) {
        self->card->destroy();
        self->card = NULL;
    }
    if (self->title != NULL) {
        self->title->destroy();
        self->title = NULL;
    }
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E3724 ds cutsceneIntroUpdate
   the three cards before the title, one after the other, over the turning stars; the title stays until it is left */
void cutsceneIntroUpdate(IntroScene *self)
{
    if (cutscenePlay(self, cutsceneIntroClips, 1, &self->clipIndex)) {
        gameSetNextScene(9);
        return;
    }
    if (self->state < 6) {
        if (self->stepWait != 0) {
            self->stepWait--;
        } else {
            BOOL changed = self->step != self->lastStep;

            self->lastStep = self->step;
            if (changed) {
                self->stepFrames = 0;
            }
            switch (self->step) {
            case TITLE_NONE:
                break;
            case TITLE_1:
                self->stepFrames++;
                if (self->stepFrames >= 90) {
                    self->step = TITLE_2;
                }
                break;
            case TITLE_2:
                if (changed) {
                    if (self->card != NULL) {
                        self->card->destroy();
                        self->card = NULL;
                    }
                    self->card = spriteListAddAt(gSprites, 0x11DE, 0x11E2, 128, 96, 1);
                    spriteSetFlags(self->card, 4);
                    self->card->moveTo(0x80000, 0x60000);
                }
                introFade(self, self->stepFrames, 90);
                self->stepFrames++;
                if (self->stepFrames > 90 && !self->leaving) {
                    self->step = TITLE_3;
                    self->stepWait = 30;
                }
                break;
            case TITLE_3:
                if (changed) {
                    if (self->card != NULL) {
                        self->card->destroy();
                        self->card = NULL;
                    }
                    self->card = spriteListAddAt(gSprites, 0x11DF, 0x11E3, 128, 96, 1);
                    spriteSetFlags(self->card, 4);
                    self->card->moveTo(0x80000, 0x60000);
                    self->maySkip = 1;
                }
                introFade(self, self->stepFrames, 90);
                self->stepFrames++;
                if (self->stepFrames > 90 && !self->leaving) {
                    self->step = TITLE_4;
                    self->stepWait = 30;
                }
                break;
            case TITLE_4:
                if (changed) {
                    if (self->card != NULL) {
                        self->card->destroy();
                        self->card = NULL;
                    }
                    self->card = spriteListAddAt(gSprites, 0x11DD, 0x11E1, 510, 96, 1);
                    spriteSetFlags(self->card, 0x100004);
                    self->card->moveTo(0x88000, 0x60000);
                    introFade(self, self->stepFrames, FX32_MAX);
                }
                self->stepFrames++;
                if (self->stepFrames > 1) {
                    self->step = TITLE_5;
                }
                break;
            case TITLE_5:
                if (changed) {
                    self->title = spriteListAddAt(gSprites, 0x1511, 0x11E1, 136, 96, 1);
                    spriteSetFlags(self->title, 4);
                    self->card->moveTo(0x88000, 0x60000);
                    self->title->moveTo(0x88000, 0x60000);
                }
                introFade(self, self->stepFrames, FX32_MAX);
                self->stepFrames++;
                if (self->stepFrames > 240 && !self->leaving) {
                    self->step = TITLE_6;
                }
                break;
            case TITLE_6:
                gameSetNextScene(9);
                break;
            }
        }
        self->skyTurnA = (self->skyTurnA - 0x3800) & 0x3FFFF;
        textureSlide(0xFFEB3434, 0, 0, self->skyTurnB);
        self->skyTurnB = (self->skyTurnB - 0x3800) & 0x3FFFF;
    }
}

/* @implements ov4:020E3C0C ds cutsceneIntroSkipped
   the cards go out of sight if they are not fully there, so that the fade to the next scene can have the blending */
void cutsceneIntroSkipped(IntroScene *self)
{
    if (self->blend < FX_ONE) {
        if (self->card != NULL) {
            self->card->moveTo(0x1FE000, 0x60000);
        }
        if (self->title != NULL) {
            self->title->moveTo(0x1FE000, 0x60000);
        }
        GX_SetVisiblePlane(0xF);
    }
}

/* @implements ov4:020E3C68 ds cutsceneIntroDestroy */
IntroScene *cutsceneIntroDestroy(IntroScene *self)
{
    *(void **) self = vtCutsceneIntro;
    if (self->card != NULL) {
        self->card->destroy();
        self->card = NULL;
    }
    if (self->title != NULL) {
        self->title->destroy();
        self->title = NULL;
    }
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E3CB0 ds cutsceneIntroMakerDestroy */
void *cutsceneIntroMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E3CBC ds cutsceneIntroMake */
IntroScene *cutsceneIntroMake(void)
{
    IntroScene *self = (IntroScene *) objectNew(sizeof(IntroScene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneIntro;
        gameSceneFadeInSub(self, 0);
        gameSceneFadeInMain(self, 0);
        self->loops = 0;
        self->clipIndex = 0;
        self->storyFrames = 0;
        self->stepWait = 0;
        self->lastStep = TITLE_NONE;
        self->step = TITLE_1;
        self->loops = 1;
        self->skyTurnA = 0;
        self->skyTurnB = 0;
        self->card = NULL;
        self->title = NULL;
        self->blend = FX_ONE;
    }
    return self;
}

/* @implements ov4:020E61E4 ds cutsceneCreditsDelete */
CreditsScene *cutsceneCreditsDelete(CreditsScene *self)
{
    *(void **) self = vtCutsceneCredits;
    if (self->card != NULL) {
        self->card->destroy();
        self->card = NULL;
    }
    if (self->title != NULL) {
        self->title->destroy();
        self->title = NULL;
    }
    spriteListRemoveAll(&self->lineSprites, 1);
    spriteListDestroy(&self->lineSprites);
    cutsceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov4:020E6248 ds cutsceneCreditsUpdate
   the lines roll up, then the three cards of the beginning are shown, then the last lines follow; a button leads
   back to where the credits were asked for */
void cutsceneCreditsUpdate(CreditsScene *self)
{
    if (cutscenePlay(self, cutsceneCreditsClips, 1, &self->clipIndex)) {
        if (gTitlesBackScene != 0) {
            gameSetNextScene(gTitlesBackScene);
            gTitlesBackScene = 0;
        } else if (gLastScene == 0x11) {
            gameSetNextScene(0x11);
        } else {
            gameSetNextScene(0x7E);
        }
        return;
    }
    if (self->stepWait != 0) {
        self->stepWait--;
    } else {
        BOOL changed = self->step != self->lastStep;

        self->lastStep = self->step;
        if (changed) {
            self->stepFrames = 0;
        }
        switch (self->step) {
        case TITLE_NONE:
            break;
        case TITLE_1: {
            BOOL more = self->nextLine < self->creditLines;
            BOOL empty;

            if (changed) {
                if (self->card != NULL) {
                    self->card->destroy();
                    self->card = NULL;
                }
                if (self->title != NULL) {
                    self->title->destroy();
                    self->title = NULL;
                }
                self->lineFrames = 0;
            }
            if (more && self->lineFrames >= 16 && self->slots[self->nextSlot] == NULL) {
                self->lineFrames = 0;
                if (creditsLines[self->nextLine] != -1) {
                    if (creditsLines[self->nextLine] == -2) {
                        self->lineFrames = 4;
                    } else if (creditsLines[self->nextLine] == -3) {
                        self->step = TITLE_2;
                    } else {
                        SceneString *text = (SceneString *) objectNew(sizeof(SceneString));

                        if (text != NULL) {
                            text = gameTextInit(text, textGet(creditsLines[self->nextLine], 0));
                        }
                        self->slots[self->nextSlot] = spriteListAddTextAt(&self->lineSprites, text->s, 0x202, 0, 35, 1);
                        if (text != NULL) {
                            gameTextDestroy(text);
                            objectFree(text);
                        }
                        textSpriteCentreAt(self->slots[self->nextSlot], 128, 200);
                        self->slots[self->nextSlot]->show();
                        self->nextSlot++;
                        if (self->nextSlot >= CREDITS_SLOTS) {
                            self->nextSlot = 0;
                        }
                    }
                }
                self->nextLine++;
            }
            empty = creditsRoll(self);
            if (!more && empty) {
                self->step = TITLE_8;
            }
            self->lineFrames++;
            spriteListDraw(&self->lineSprites);
            break;
        }
        case TITLE_2:
            if (creditsRoll(self)) {
                spriteListRemoveAll(&self->lineSprites, 1);
                self->step = TITLE_3;
            } else {
                spriteListDraw(&self->lineSprites);
            }
            break;
        case TITLE_3:
            self->stepFrames++;
            if (self->stepFrames >= 30) {
                self->step = TITLE_4;
            }
            break;
        case TITLE_4:
            if (changed) {
                if (self->card != NULL) {
                    self->card->destroy();
                    self->card = NULL;
                }
                self->card = spriteListAddAt(gSprites, 0x11DE, 0x11E2, 128, 96, 1);
                spriteSetFlags(self->card, 4);
                self->card->moveTo(0x80000, 0x60000);
            }
            creditsFade(self, self->stepFrames, 90);
            self->stepFrames++;
            if (self->stepFrames > 90 && !self->leaving) {
                self->step = TITLE_5;
                self->stepWait = 30;
            }
            break;
        case TITLE_5:
            if (changed) {
                if (self->card != NULL) {
                    self->card->destroy();
                    self->card = NULL;
                }
                self->card = spriteListAddAt(gSprites, 0x11DF, 0x11E3, 128, 96, 1);
                spriteSetFlags(self->card, 4);
                self->card->moveTo(0x80000, 0x60000);
            }
            creditsFade(self, self->stepFrames, 90);
            self->stepFrames++;
            if (self->stepFrames > 90 && !self->leaving) {
                self->step = TITLE_6;
                self->stepWait = 30;
            }
            break;
        case TITLE_6:
            if (changed) {
                if (self->card != NULL) {
                    self->card->destroy();
                    self->card = NULL;
                }
                self->card = spriteListAddAt(gSprites, 0x11DD, 0x11E1, 510, 96, 1);
                spriteSetFlags(self->card, 0x100004);
                self->card->moveTo(0x88000, 0x60000);
                creditsFade(self, self->stepFrames, 150);
            }
            self->stepFrames++;
            if (self->stepFrames > 1) {
                self->step = TITLE_7;
            }
            break;
        case TITLE_7:
            if (changed) {
                self->title = spriteListAddAt(gSprites, 0x1511, 0x11E1, 136, 96, 1);
                spriteSetFlags(self->title, 4);
                self->title->moveTo(0x88000, 0x60000);
                self->card->moveTo(0x88000, 0x60000);
            }
            creditsFade(self, self->stepFrames, 150);
            self->stepFrames++;
            if (self->stepFrames > 150 && !self->leaving) {
                self->step = TITLE_1;
            }
            break;
        case TITLE_8:
            self->stepFrames++;
            if (self->stepFrames >= 30) {
                self->step = TITLE_9;
            }
            break;
        case TITLE_9:
            if (changed) {
                self->state = 4;
            }
            self->stepFrames++;
            if (self->stepFrames >= 60) {
                if (gTitlesBackScene != 0) {
                    gameSetNextScene(gTitlesBackScene);
                    gTitlesBackScene = 0;
                } else if (gLastScene == 0x11) {
                    gameSetNextScene(0x11);
                } else {
                    gameSetNextScene(0x7E);
                }
            }
            break;
        }
    }
    self->skyTurnA = (self->skyTurnA - 0x3800) & 0x3FFFF;
    textureSlide(0xFFEB3434, 0, 0, self->skyTurnB);
    self->skyTurnB = (self->skyTurnB - 0x3800) & 0x3FFFF;
}

/* @implements ov4:020E69F4 ds cutsceneCreditsSkipped
   the cards go out of sight if they are not fully there, so that the fade to the next scene can have the blending */
void cutsceneCreditsSkipped(CreditsScene *self)
{
    if (self->blend < FX_ONE) {
        if (self->card != NULL) {
            self->card->moveTo(0x1FE000, 0x60000);
        }
        if (self->title != NULL) {
            self->title->moveTo(0x1FE000, 0x60000);
        }
        GX_SetVisiblePlane(0xF);
    }
}

/* @implements ov4:020E6A50 ds cutsceneCreditsDestroy */
CreditsScene *cutsceneCreditsDestroy(CreditsScene *self)
{
    *(void **) self = vtCutsceneCredits;
    if (self->card != NULL) {
        self->card->destroy();
        self->card = NULL;
    }
    if (self->title != NULL) {
        self->title->destroy();
        self->title = NULL;
    }
    spriteListRemoveAll(&self->lineSprites, 1);
    spriteListDestroy(&self->lineSprites);
    cutsceneDestroyBase(self);
    return self;
}

/* @implements ov4:020E6AAC ds cutsceneCreditsMakerDestroy */
void *cutsceneCreditsMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov4:020E6AB8 ds cutsceneCreditsMake */
CreditsScene *cutsceneCreditsMake(void)
{
    CreditsScene *self = (CreditsScene *) objectNew(sizeof(CreditsScene));

    if (self != NULL) {
        cutsceneInit(self);
        *(void **) self = vtCutsceneCredits;
        spriteListInit(&self->lineSprites);
        gameSceneFadeInSub(self, 0);
        gameSceneFadeInMain(self, 0);
        self->loops = 0;
        self->clipIndex = 0;
        self->storyFrames = 0;
        self->stepWait = 0;
        self->lastStep = TITLE_NONE;
        self->step = TITLE_1;
        self->loops = 1;
        self->skyTurnA = 0;
        self->skyTurnB = 0;
        self->maySkip = 1;
        self->nextSlot = 0;
        self->nextLine = 0;
        self->creditLines = 228;
        self->card = NULL;
        self->title = NULL;
        self->blend = FX_ONE;
        MI_CpuFill8(self->slots, 0, sizeof(self->slots));
    }
    return self;
}

/* @implements ov4:020E7914 ds cutsceneIntroRegister
   the maker of the level LEVEL_INTRO.lev, made when the overlay is loaded */
void cutsceneIntroRegister(void)
{
    sceneMakerInit(&cutsceneIntroMaker, &cutsceneIntroInfo);
    cutsceneIntroStatics.maker.vt = vtCutsceneIntroMaker;
    __register_global_object(&cutsceneIntroMaker, cutsceneIntroMakerDestroy, &cutsceneIntroLink);
}

/* @implements ov4:020E80CC ds cutsceneCreditsRegister
   the maker of the level LEVEL_credits.lev, made when the overlay is loaded */
void cutsceneCreditsRegister(void)
{
    sceneMakerInit(&cutsceneCreditsMaker, &cutsceneCreditsInfo);
    cutsceneCreditsStatics.maker.vt = vtCutsceneCreditsMaker;
    __register_global_object(&cutsceneCreditsMaker, cutsceneCreditsMakerDestroy, &cutsceneCreditsLink);
}

}
