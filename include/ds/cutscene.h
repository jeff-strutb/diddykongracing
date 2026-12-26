/* cutscene.h: the scenes that tell the story. A cutscene plays a row of clips (a model with its camera, one after the
   other), fades between them, and shows lines of text on the lower screen. */
#ifndef DS_CUTSCENE_H
#define DS_CUTSCENE_H
#include "ds.h"
extern "C" {
#include "nitro.h"

/* A picture on the screen; the lines of the credits are pictures too. */
struct SceneSprite {
    virtual void f00();                             /* +00 */
    virtual void f04();                             /* +04 */
    virtual void f08();                             /* +08 */
    virtual void moveTo(fx32 x, fx32 y);            /* +0C */
    virtual void destroy();                         /* +10: takes it off its list and frees it */
    virtual void f14();                             /* +14 */
    virtual void f18();                             /* +18 */
    virtual void show();                            /* +1C */
};
typedef struct { SceneSprite *head, *tail; s32 count; } SceneSprites;

/* What draws the world: one for a single picture, one that spreads over both screens. */
struct SceneView {
    virtual void destroy();                         /* +00 */
    virtual void free();                            /* +04 */
    virtual void setMemory(void *block);            /* +08 */
    virtual void look(fx32 x, fx32 y, fx32 z, Mtx43 *camera);   /* +0C */
    virtual void flip(s32 frame);                   /* +10 */
    u8 pad4[0x50];
    u8 useBoxes;                                    /* 54 */
    u8 pad55[0x4B];
};                                                  /* A0 */

typedef struct {
    u8 pad0[0x50];
    u8 f50_0 : 1, loops : 1;                        /* 50 */
    u8 pad51[0x43];
} SceneClip;                                        /* 94 */

typedef struct {
    u8 pad0[0x98];
    void *layers;                                   /* 98 */
    u8 pad9C[0x4];
    s32 screen;                                     /* A0: 1 the lower */
    u8 padA4[0xE];
    u8 letterDelay;                                 /* B2 */
    u8 padB3[0x2];
    u8 hurry;                                       /* B5: write out the rest at once */
    u8 writing;                                     /* B6 */
    u8 everySecond;                                 /* B7: a sound for every second letter only */
    u8 padB8[0x1];
    u8 frozen;                                      /* B9 */
    u8 padBA[0x6];
    u8 centreX, centreY;                            /* C0 */
} SceneText;

/* One that wants to know of the buttons; the list is in order of the priority. */
typedef struct SceneButtons {
    struct SceneButtons *prev, *next;               /* 0 */
    u16 pressed, held;                              /* 8: as far as nobody before it in the list took them */
    u16 priority;                                   /* C */
    u16 mask;                                       /* E */
} SceneButtons;

typedef struct SceneNode { s32 f0; struct SceneNode *prev, *next; } SceneNode;
typedef struct { SceneNode *head, *tail; s16 count; } SceneList;

typedef struct { u8 f0[0x1C]; } SceneLayers;        /* the four backgrounds of one screen */
typedef struct { u8 f0[0x40]; } PlacedThings;       /* what stands in the level's file */

struct Cutscene {
    virtual void destroy();                         /* +00 */
    virtual void free();                            /* +04 */
    virtual void f08();                             /* +08 */
    virtual void frame();                           /* +0C */
    virtual void f10();                             /* +10 */
    virtual void flip();                            /* +14 */
    virtual void f18();                             /* +18 */
    virtual void f1C();                             /* +1C */
    virtual void update();                          /* +20 */
    virtual void clipStarts();                      /* +24: before the line that goes with a clip */
    virtual void lineDone();                        /* +28: every frame while a line stands complete */
    virtual void skipped();                         /* +2C */
    s32 f4;                                         /* 4 */
    u8 pad8[0x8];
    s32 frames;                                     /* 10 */
    u8 pad14[0xA];
    s16 fadeSpeed;                                  /* 1E */
    u8 pad20[0x8];
    u8 noMoreClips;                                 /* 28 */
    u8 pad29[0x3];
    u8 *stack;                                      /* 2C: of the thread, 0x400 bytes */
    SceneClip *clip;                                /* 30 */
    SceneView *view;                                /* 34 */
    void *sky;                                      /* 38 */
    SceneSprites sprites;                           /* 3C */
    OSThread thread;                                /* 48: works the clip out ahead of the picture */
    SceneLayers upperLayers;                        /* 108 */
    SceneLayers lowerLayers;                        /* 124 */
    u8 objects[0x38];                               /* 140 */
    PlacedThings placed;                            /* 178 */
    u8 waterPlaces[0x24];                           /* 1B8: the moving parts of the level */
    SceneButtons buttons;                           /* 1DC */
    u8 pad1EC[0x4];
    SceneList bodies;                               /* 1F0: what can be run into */
    u8 pad1FC[0x1FC];
    u8 cameraControl[0x64];                         /* 3F8 */
    Mtx43 matrix;                                   /* 45C: from the clip's space to the level's */
    SceneSprite *nextSign;                          /* 48C: shown when a line waits for the button */
    s32 state;                                      /* 490: 1 wait, 2 comes in, 3 plays, 4, 5 goes, 6 wait, 7 next */
    s32 wait;                                       /* 494 */
    u8 loops;                                       /* 498: the clip begins again until its lines are done */
    u8 maySkip;                                     /* 499 */
    u8 leaving;                                     /* 49A: this clip was cut short */
    u8 skipsAll;                                    /* 49B: a button ends the whole cutscene, not one clip */
    u8 linesFollowClips;                            /* 49C */
    const s16 *lines;                               /* 4A0 */
    SceneText *text;                                /* 4A4 */
    s32 line;                                       /* 4A8: the one that comes next */
    s32 lineCount;                                  /* 4AC */
    u32 clipIndex;                                  /* 4B0 */
};                                                  /* 4B4 */

/* What makes a level: one global object for each, in a list the game looks the level up in. */
typedef struct {
    s32 level;                                      /* 0 */
    const char *file;                               /* 4 */
    s16 music;                                      /* 8 */
    s16 fA;
    s32 fC, f10;
} LevelInfo;
typedef struct LevelMaker {
    const void *vt;                                 /* 0: its only function makes the level */
    struct LevelMaker *prev, *next;                 /* 4 */
    const LevelInfo *info;                          /* C */
} LevelMaker;
typedef struct { NitroDtorLink link; LevelMaker maker; } LevelMakerStatics;

extern u8 gameState;                               /* something was won that has to be saved */
extern s32 gLastLevel;                              /* where the player last was, -1 nowhere */
extern s32 gLastScene;                              /* the scene before this one */
extern s32 gRaceKind;                              /* the way to play: 0 the first race against a boss, 3 against others */
extern s32 gameKind;                              /* the kind of game */
extern s32 gNextScene;                              /* the level that is loaded */
extern u8 gameProgress[];                             /* what the player has reached */
extern u8 gFirstTime;                               /* the scene is seen for the first time */
extern s32 gBossRound;                              /* the race against the boss: 1 the first, 2 the second, 3 against others */
extern void *gSprites;                            /* the sprites */
extern s32 gLevel;                              /* this level */
extern s32 gVehicle;                              /* the vehicle: 0 car, 1 hovercraft, 2 plane */

void *objectNew(u32 size);
void objectFree(void *p);
BOOL sceneIsRace(s32 level);
s32 fxClamp(s32 v, s32 low, s32 high);
SceneSprite *spriteListAddAt(void *sprites, s32 frame, s32 palette, s32 x, s32 y, s32 screen);
void spriteSetFlags(SceneSprite *self, s32 flags);
void spriteClearFlags(SceneSprite *self, s32 flags);
void spriteListInit(SceneSprites *self);
void spriteListDestroy(SceneSprites *self);
void spriteListDraw(SceneSprites *self);
void spriteListRemoveAll(SceneSprites *self, s32 now);
void textureSlide(u32 colour, s32 a, s32 b, s32 turn);
BOOL sceneIsSilverCoins(s32 level);
void gameSetNextScene(s32 level);                      /* the level to go to next */
s32 progressGetBalloons(void *progress);
void progressSetWizpigAmulet(void *progress, s32 on);
void progressSet(void *progress, s32 bits);
BOOL progressHas(void *progress, s32 bits);
s32 progressGetLastWorld(void *progress, s32 game);
BOOL progressEndDetour(void *progress, s32 level);
void progressSetStory(void *progress, s32 bits);
BOOL progressHasStory(void *progress, s32 bits);
s32 progressGetWorldStory(void *progress);
void saveGame(void);
s32 trackGetScene(s32 world, s32 i);
s32 trackOfScene(s32 level);
s32 sceneGetWorld(s32 level);
BOOL gameSceneIsFading(void *scene);
void gameSceneSetFade(void *scene, s32 screen, s32 brightness, s32 objects);
void gameSceneFadeInSub(void *scene, s32 white);
void gameSceneFadeOutSub(void *scene, s32 white);
void gameSceneFadeInMain(void *scene, s32 white);
void gameSceneFadeOutMain(void *scene, s32 white);
void *sceneMakerInit(LevelMaker *self, const LevelInfo *info);
void *sceneMakerDestroy(void *self);
LevelMaker *sceneMakerFind(s32 level);

Cutscene *cutsceneInit(Cutscene *self);
Cutscene *cutsceneDestroyBase(Cutscene *self);
BOOL cutscenePlay(Cutscene *self, const s32 *clips, u32 count, u32 *index);
void cutsceneLoadSky(Cutscene *self, s32 level);
void cutsceneSetLower(Cutscene *self, s32 file);
void cutsceneSetCaptions(Cutscene *self, const s16 *lines, s32 count);
void cutsceneSetTalk(Cutscene *self, const s16 *lines, s32 count);
void cutsceneSay(Cutscene *self, s32 line);

}
#endif
