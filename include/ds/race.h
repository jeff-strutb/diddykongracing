/* race.h: a race, from the first look at the course to the results: the race itself, its racers as it sees them, its
   clock, the pictures before and after it, and the bar with the heads at the screen's edge. */
#ifndef DS_RACE_H
#define DS_RACE_H
#include "ds.h"
#include "nitro.h"

#define RACERS 8
#define RACE_LAPS 3
#define NOBODY (-1)
#define CHARACTER_TAJ 10

struct Race;
struct RaceRacer;

/* A sprite or a text on one of the screens. */
struct RaceSprite {
    virtual void v00(); virtual void v04(); virtual void v08();
    virtual void moveTo(fx32 x, fx32 y);        /* +0C */
    virtual void destroy();                     /* +10: and frees it */
    u8 pad04[0x18];
    s32 f1C;                                    /* 1C */
    u8 pad20[0x10];
    fx32 x, y;                                  /* 30 */
};
typedef struct { u8 f0[0xC]; } RaceSprites;

/* One record of the course's file of things. */
typedef struct {
    s16 kind, links, range, group;
    Vec pos;                                    /* 08 */
    s32 number;                                 /* 14: of a place at the start, its number */
    s32 heading;
} Placement;                                    /* 1C */
typedef struct { u8 f0[0x34]; } Placements;

/* An object of the course, as far as the race looks at it. */
struct RaceObject {
    virtual void v00(); virtual void v04(); virtual void v08(); virtual void v0C(); virtual void v10();
    virtual void v14(); virtual void v18(); virtual void v1C(); virtual void v20(); virtual void v24();
    virtual void drawFlat();                    /* +28: in place of the lower screen's picture */
    u8 pad04[0x1C];
    Vec pos;                                    /* 20 */
};

/* A race against the ghost: what the racer did, 60 times in a second. */
typedef struct { u32 f00; s32 character; u8 pad08[8]; s32 time; } GhostRecording;       /* 4FC bytes */

/* How a racer comes to the start. */
#define CONTROL_NONE 0
#define CONTROL_LOCAL 1
#define CONTROL_COMPUTER 2
#define CONTROL_REMOTE 3
/* how a racer drives */
typedef struct { u16 f00, f02, f04; s32 body, colourSet, engine; } RacerTuning;    /* 14 */
typedef struct {
    s16 kind, links, range, group;
    Vec pos;                                    /* 08 */
    s32 number, heading;
    u8 computer;                                /* 1C */
    u8 pad1D[7];
    s32 character;                              /* 24 */
    s32 buttons;  /* the setting of the buttons */
    s32 control;                                /* 2C: one of the four above */
    s32 f30;
    RacerTuning tuning;                         /* 34 */
} RacerSetup;                                   /* 48 */

typedef struct { s32 place; u32 total; u32 laps[RACE_LAPS]; s32 marks; s32 character; } RaceResult;       /* 1C */

struct RaceRacer {
    virtual void v00(); virtual void v04(); virtual void v08(); virtual void v0C(); virtual void v10();
    virtual void v14(); virtual void v18(); virtual void v1C(); virtual void v20(); virtual void v24();
    virtual void v28(); virtual void v2C(); virtual void v30(); virtual void v34(); virtual void v38();
    virtual void lockControls(s32 a, s32 b);    /* +3C */
    virtual void setHelp(s32 help);             /* +40: how much the computer's racer is helped */
    virtual void v44(); virtual void v48();
    virtual void drawPlain();                   /* +4C: from now on, when it is far away */
    virtual void chooseEngine();                /* +50 */
    virtual void v54();
    virtual void takeCamera(s32 how);           /* +58: the picture follows it */
    virtual void v5C(); virtual void v60(); virtual void v64(); virtual void v68(); virtual void v6C();
    virtual void v70(); virtual void v74(); virtual void v78(); virtual void v7C(); virtual void v80();
    virtual void v84(); virtual void v88(); virtual void v8C(); virtual void v90(); virtual void v94();
    virtual void v98(); virtual void v9C(); virtual void vA0(); virtual void vA4(); virtual void vA8();
    virtual void vAC(); virtual void vB0(); virtual void vB4(); virtual void vB8(); virtual void vBC();
    virtual void vC0(); virtual void vC4(); virtual void vC8(); virtual void vCC(); virtual void vD0();
    virtual void updateSound();                 /* +D4 */
    u8 pad04[0xC];
    s32 player;                                 /* 10 */
    u8 pad14[0xC];
    Vec pos;                                    /* 20 */
    Vec scale;                                  /* 2C */
    Vec rot;                                    /* 38 */
    u8 pad44[0x34];
    s32 barIcon;                                /* 78 */
    u32 lapTimes[RACE_LAPS];                    /* 7C: while it drives one, when that lap began */
    s16 lap;                                    /* 88: from 1; 4 when done */
    u16 node;                                   /* 8A: of the path */
    s8 place;                                   /* 8C */
    s8 finalPlace;                              /* 8D */
    s16 linesBack;                              /* 8E: how often it crossed the line the wrong way */
    s32 wrongWay;                               /* 90: frames */
    s32 totalTime;                              /* 94 */
    fx32 lapPart;                               /* 98 */
    fx32 progress;                              /* 9C: laps and the part of this one */
    fx32 lastProgress;                          /* A0 */
    fx32 bestProgress;                          /* A4 */
    u8 finishTold;
    u8 finished;                                /* A9 */
    u8 padAA[0xA];
    struct { u8 pad00[0x10]; u16 topSpeed; } *stats; /* B4 */
    u8 padB8[4];
    RacerSetup *setup;                          /* BC */
    u8 fC0;
    u8 frozen;                                  /* C1 */
    u8 padC2[0xE];
    RaceRacer *slipTarget;                      /* D0: in whose wake it drives */
    fx32 slipStrength;                          /* D4 */
    Vec push;                                   /* D8 */
    u8 padE4[0x10];
    fx32 speed;                                 /* F4 */
    u8 padF8[0x60];
    Vec velocity;                               /* 158 */
    u8 pad164[0x64];
    u8 visible : 1;                             /* 1C8 */
    u8 isGhost : 1;
    u8 hasNoName : 1;
    u8 pad1C9[3];
    GhostRecording *ghost;                      /* 1CC */
    u8 pad1D0[0x64];
    s32 coins;                                  /* 234 */
    s32 silverCoins;                            /* 238 */
    u8 pad23C[0x5A8];
    u8 soundOn;                                 /* 7E4 */
    u8 pad7E5[0x1B];
    s32 f800;                                   /* 800 */
    u8 pad804[0x8C];
    u8 canUpgrade;  /* its item can be made stronger */
    u8 pad891[0x1B];
    u32 netSlot;                                /* 8AC */
};

/* What the level's list says about it: numbers of files, -1 or 0 for none. */
typedef struct {
    s32 id;
    u8 pad04[4];
    s16 music, f0A, finishMusic, watchMusic;  /* when the camera follows the racers after the finish */
    s16 ground;                                 /* 10 */
    s16 sky;
    s16 placements;                             /* 14 */
    s16 view;                                   /* 16: the picture on the touch screen */
    s16 view2;                                  /* 18 */
    s16 ghosts[3];                              /* 1A: of a car, a plane, a hovercraft */
    void *fog;
} RaceLevel;

struct RaceTrack {
    virtual void v00(); virtual void v04();
    virtual void load(void *memory);            /* +08 */
    virtual void draw(fx32 x, fx32 y, fx32 z, Mtx43 *m);        /* +0C */
    virtual void swap(s32 a);                   /* +10 */
    void *ground;                               /* 04 */
    u8 pad08[0x4C];
    u8 useBoxes;
    u8 pad55[0x4B];
};                                              /* A0 */

typedef struct {
    fx32 progress;                              /* 00: 0 to 1 */
    fx32 target;                                /* 04: where it goes to */
    s32 icon;                                   /* 08: -1 none */
    s32 palette;                                /* 0C */
    s16 order;                                  /* 10 */
    u8 pad12[2];
    RaceSprite *sprite;                         /* 14 */
} CourseBarHead;                                /* 18 */

/* The bar along the screen's edge on which the racers' heads go from start to finish. */
struct CourseBar {
    virtual void drawLines();                   /* +00 */
    virtual void hide();                        /* +04 */
    virtual void show();                        /* +08 */
    virtual s32 add(fx32 progress, s32 icon, s32 palette);      /* +0C */
    virtual void remove(s32 head);              /* +10 */
    virtual void setProgress(s32 head, fx32 part);      /* +14 */
    virtual void setPlace(s32 head, s32 place); /* +18 */
    virtual void setOwn(s32 head);              /* +1C */
    virtual void update();                      /* +20 */
    virtual void reset();                       /* +24 */
    u8 f04;
    u8 hidden;                                  /* 05 */
    u8 pad06[2];
    CourseBarHead heads[RACERS];                /* 08 */
    RaceSprite *frame[8];                       /* C8 */
    u32 count;                                  /* E8: of the heads */
    s32 own;                                    /* EC */
    fx32 size;                                  /* F0: the own head grows and shrinks */
    u8 shrinks;                                 /* F4 */
    u8 padF5[3];
    RaceSprites sprites;                        /* F8 */
};                                              /* 104 */

struct RaceEnding { virtual void v00(); virtual void v04(); virtual void finish(); u8 pad04[0xA8]; };

typedef struct { u32 start, pausedAt, pausedTotal; u8 paused; u8 pad0D[3]; } RaceClock; /* 10 */
typedef struct { void *next, *prev; u16 pressed, held, fC, mask; } RaceKeys;            /* 10 */

/* What goes on before the start: the flight over the course, the title, the wait for the others, the countdown. */
#define INTRO_FLIGHT 1
#define INTRO_BEHIND 2
#define INTRO_WAIT 3
#define INTRO_COUNTDOWN 4
#define INTRO_LEAVE 5
#define INTRO_DONE 6
struct RaceIntro {
    s16 count;                                  /* 00: frames of this state */
    u8 pad02[2];
    u32 since;                                  /* 04 */
    s32 state;                                  /* 08 */
    s32 lastState;                              /* 0C */
    s32 starter;                                /* 10: the kind of the object that gives the start */
    s64 boost;                                  /* 14: gathered with the pedal before the start */
    RaceSprite *getReady;                       /* 1C */
    void *flight;                               /* 20: the camera's, NULL when over */
    s32 soundsOn;                               /* 24 */
    s32 engines[4];                             /* 28: -1 none */
    s32 engineVolumes[4];                       /* 38 */
    s32 crowd;                                  /* 48 */
    s32 crowdVolume;                            /* 4C */
    s32 horn;                                   /* 50 */
    s32 hornWait;                               /* 54 */
    RaceKeys keys;                              /* 58 */
    u8 pad68[4];
    RaceSprite *title, *cupTitle, *cupPlace;    /* 6C */
    s32 waitFrames;                             /* 78 */
    u8 started;                                 /* 7C */
    u8 pad7D[3];
};                                              /* 80 */

/* What goes on between the finish and the results. */
struct RaceOutro {
    s16 count;                                  /* 00 */
    u8 pad02[6];
    s32 state;                                  /* 08: 1 to 3 */
    s32 lastState;                              /* 0C */
    u8 pad10[4];
    void *camera;                               /* 14 */
    RaceKeys keys;                              /* 18 */
    u8 pad28[4];
    s32 follow;                                 /* 2C: the racer on the screen */
    u8 fromRacer;                               /* 30: the racer's own camera, else those at the track */
    u8 rumbleWasOn;
    u8 pad32[2];
    u32 since;                                  /* 34 */
    s32 cheer;                                  /* 38 */
    s32 cheerFrames;                            /* 3C */
    fx32 cheerVolume;                           /* 40 */
};                                              /* 44 */

typedef void (Race::*RaceState)();
/* The view of the course or the painting on the touch screen, 184 bytes. */
typedef struct { u8 pad00[0x158]; s32 which; } TouchView;

#define VIEW_COURSE 0
#define VIEW_FACES 1
#define FADE_START 0
#define FADE_IN 1
#define FADE_OUT 2
#define FADE_NONE 3

struct Race {
    virtual void destroy();                     /* +00 */
    virtual void free();                        /* +04 */
    virtual void v08();
    virtual void update();                      /* +0C */
    virtual void v10();
    virtual void vblank();                      /* +14 */
    virtual void v18(); virtual void v1C();
    virtual void updateEffects();               /* +20 */
    virtual void stateIntro();                  /* +24 */
    virtual void stateRacing();                 /* +28 */
    virtual void stateEnd();                    /* +2C */
    u8 pad04[0xC];
    s32 frame;                                  /* 10 */
    u8 drawn;                                   /* 14 */
    u8 pad15[9];
    s16 fadeSpeed;                              /* 1E */
    u8 pad20[8];
    u8 hudObjects[0x38];                        /* 28 */
    struct { void *ground, *placements; u8 view[0x68]; } tajCourse;     /* 60 */
    GhostRecording *ghost;                      /* D0: of this race */
    s32 time;                                   /* D4 */
    RaceLevel *level;                           /* D8 */
    void *ground;                               /* DC */
    RaceTrack track;                            /* E0 */
    u8 colliders[0x208];                        /* 180 */
    u8 objects[0x38];                           /* 388 */
    RaceSprites sprites;                        /* 3C0 */
    u8 nodes[0x21C];                            /* 3CC */
    TouchView *view;                            /* 5E8 */
    u8 triggers[0x14];
    u8 path[0xC];                               /* 600 */
    CourseBar bar;                              /* 60C */
    s32 lastPlaces[RACERS];                     /* 710 */
    s32 me;                                     /* 730: the racer the screen follows */
    s32 lapShown;                               /* 734: from here to 760, what the screen shows at present */
    s16 placeShown;                             /* 738 */
    s16 placeWait;                              /* 73A */
    s32 coinsShown;                             /* 73C */
    s32 silverCoinsShown;                       /* 740 */
    u8 pad744[4];
    s32 lapTimeBlink;                           /* 748 */
    u8 blinkOn;                                 /* 74C */
    u8 pad74D[3];
    s32 itemShown;                              /* 750 */
    u8 wrongWayShown;                           /* 754 */
    u8 pad755[3];
    s32 wrongWaySound;                          /* 758: which of the two was last */
    s32 forward;                                /* 75C: frames in the right direction */
    u8 balloonShown;
    u8 pad761[3];
    u8 waterPlaces[0x24];
    u8 camera[0x64];                            /* 788 */
    s32 next;                                   /* 7EC: the mode that comes after this one */
    RaceState state;                            /* 7F0 */
    u8 stateFresh;                              /* 7F8 */
    u8 pad7F9[3];
    s32 stateFrames;                            /* 7FC */
    RaceClock clock;                            /* 800 */
    RaceIntro *intro;                           /* 810 */
    RaceOutro *outro;                           /* 814 */
    RaceEnding ending;                          /* 818 */
    s32 firstFinish;                            /* 8C4: when the first racer was done, -1 before */
    s32 countShown;                             /* 8C8: when the seconds that are left were last shown, -1 */
    s32 allFinishedAt;
    u8 stopped : 1;                             /* 8D0: another console has told so */
    u8 balloonState;                            /* 8D1: when the race began */
    u8 pad8D2[2];
    s32 viewFade;                               /* 8D4 */
    s32 viewNow;                                /* 8D8: -1 none, VIEW_COURSE or VIEW_FACES */
    s32 viewWanted;                             /* 8DC */
    u8 viewLocked;                              /* 8E0 */
    u8 pad8E1[3];
    RaceKeys keys;                              /* 8E4 */
    u8 pad8F4[4];
    Placements placements;                      /* 8F8 */
};

typedef struct {
    struct { u8 pad00[0x34]; Mtx43 matrix; } *view;
    u8 pad04[0x24];
    Vec pos;                                    /* 28 */
} RaceCamera;

/* A part of the picture that stands before the race. */
struct HudPart {
    virtual void v00(); virtual void v04(); virtual void v08(); virtual void v0C(); virtual void v10();
    virtual void v14(); virtual void v18(); virtual void v1C(); virtual void v20(); virtual void v24();
    virtual void setNumbers(s32 low, s32 high); /* +28 */
    u8 pad04[0x18];
    s32 screen;                                 /* 1C */
    u8 pad20[0x37];
    u8 unread;                                  /* 57 */
    u8 pad58[0x18];
    s32 playSpeed;                              /* 70 */
};
typedef u16 HudText;

typedef struct { u8 musicVolume, volume; u8 pad02[0x12]; s32 upgrades[3][RACERS][5]; } RaceOptions;     /* 14: for each vehicle */

extern "C" {

extern RaceRacer *gRacers[RACERS];           /* the racers */
extern u32 gNetRacerCount;                          /* their count */
extern s32 gNetPlaces[RACERS];                  /* their numbers, the first in the race first */
extern RacerSetup gameChoices[RACERS];
extern RaceResult gRaceTimes[RACERS];
extern u16 gameNames[RACERS][11];              /* their names */
extern u8 gTajRace;                           /* a race against the clock, with ghosts */
extern u8 gTrophyRace;                           /* a race of a cup */
extern u8 gOverInternet;                           /* through the internet */
extern u8 gCoinRace;                           /* the race for silver coins */
extern s32 gameKind;                          /* 0 the adventure, 1, 2 the second adventure, 3 */
extern s32 gRaceTrack;                          /* the track that was chosen */
extern s32 gLastScene, gSceneAfter, gLastLevel, gRacerCount;
extern u8 gSilverCoins, gGhostBeaten, gTimeTrialNews, gCarEngineUsed[2], gGameRules[2];
extern u8 gMirroredTracks, gIsDownloaded;
extern s32 gVehicle;                          /* 0 a car, 1 a hovercraft, 2 a plane */
extern s32 gLevel;                          /* the track */
extern u32 gTime;                          /* the time in frames */
extern u32 gFrame;                          /* the frame counter */
extern u8 gameProgress[];                         /* the saved game */
extern u8 gPlayTime[];                         /* what the player has done, in numbers */
extern RaceOptions gameOptions;
extern u8 gSavingSign[], gDrawnTrack[];
extern s32 gameSlots[RACERS];
extern void *gNet;                        /* the other consoles, NULL when alone */
extern u8 gPad[];                         /* the buttons */
extern Placements *gSetups;
extern void *gObjects;                        /* all objects of the course */
extern void *gScreenObjects;                        /* all objects before the picture */
extern RaceSprites *gSprites;
extern RaceCamera *gCameras;
extern void *gNodes, *gAreas, *gCoursePath, *gTrack, *gColliders;
extern CourseBar *gCourseBar;
extern RaceTrack *gGround;
extern Race *gScene;                        /* the race */
extern Random gRandom;
extern u8 raceIsOver;                           /* the local racer is done */

BOOL playersAreMany(void);
s32 playersGetLocal(void);
s32 playersGetLocalSlot(void);
BOOL sceneIsTajRace(s32 track);                  /* a race against Taj in the hub */
s32 freezeIsOn(void);
s32 freezeHas(s32 bits);                    /* which of the menus and pauses are open */

/* memory and files */
void *objectNewTagged(u32 size, s32 tag);
void objectFree(void *p);
void *heapAlloc(u32 size, s32 tag);
void heapFree(void *p);
s32 assetGet(s32 file);
void *assetFind(s32 file);
void *assetExtraGet(s32 file);

/* objects, sprites, the hud */
RaceObject *objectListFindKind(void *objects, s32 kind);
RaceObject *objectListFindNext(void *objects);
RaceObject *objectListMakeOwn(void *objects, s32 kind, s32 a, fx32 x, fx32 y, fx32 z);
void *spriteListInit(RaceSprites *self);
void spriteListDestroy(RaceSprites *self);
void spriteListDraw(RaceSprites *self);
void spriteListClean(RaceSprites *self);
void spriteListRemoveAll(RaceSprites *self, s32 destroy);
RaceSprite *spriteListAddAt(RaceSprites *self, s32 file, s32 palette, s32 x, s32 y, s32 screen);
void hudSend(s32 part, s32 what, s32 value);
void hudSendTo(s32 part, s32 which, s32 what, s32 value);
HudPart *hudFind(s32 part, s32 which);
void hudTextSet(HudPart *part, const HudText *text);
const HudText *textGet(s32 message, s32 a);

/* sound */
s32 soundPlaySimple(s16 sound, s32 volume, s32 priority, s32 x);
s32 divideS32(s32 a, s32 b);
s32 remainderS32(s32 a, s32 b);
void soundStop(s32 sound);
BOOL soundIsPlaying(s32 sound);
void soundSetVolume(s32 sound, s32 volume);

/* the buttons */
void padAddUser(void *pads, RaceKeys *keys, s32 priority);
void padRemoveUser(void *pads, RaceKeys *keys);
BOOL padHasUser(void *pads, RaceKeys *keys);

/* the screens' fades, inherited by the race */
void gameSceneStartWipe(Race *self, s32 a, s32 b, s32 c, s32 d);
void gameSceneFadeTo(Race *self, s32 screen, s16 level, s32 flag);
void gameSceneSetFade(Race *self, s32 screen, s16 level, s32 flag);
void gameSceneSetFadeStep(Race *self, s32 speed);
void gameSceneMoveWipe(Race *self);

/* the race */
Race *raceInit(Race *self);
void raceSetView(Race *self, s32 view);
s32 raceGetViewWanted(Race *self);
void raceLockView(Race *self, u8 locked);
void raceWantView(Race *self, s32 view);
void raceFadeView(Race *self);
void raceTouchView(Race *self);
void raceShowFaces(Race *self);
void raceHideFaces(Race *self);
void raceSetState(Race *self, RaceState state);
void raceChooseNext(Race *self, s32 result);
void raceEnd(Race *self);
void raceSetNext(Race *self, s32 mode);
s32 raceSaveResult(Race *self, s32 finished);
Placement *raceFindStart(Race *self, s32 number);
void raceTellRacers(Race *self, s32 x);

void raceUpdateStandings(Race *self);
void raceSwapFaces(Race *self);
void raceStopRacers(Race *self);
void raceReceive(Race *self, u8 *message);
BOOL raceAllFinished(Race *self, BOOL computersToo);
BOOL raceAnyFinished(Race *self, BOOL computersToo);
void raceHudInit(Race *self);
void raceHudUpdate(Race *self, BOOL over);
void raceUpgradeComputers(Race *self);
void raceMakeRacers(Race *self);
void raceFinishRest(Race *self);
void raceRankResults(Race *self);
void raceShowCountdown(Race *self, s32 on);
void raceUpdateSlipstream(Race *self);
BOOL raceResultIsBetter(s32 a, s32 b);
BOOL raceIsAhead(s32 a, s32 b);

RaceClock *raceClockInit(RaceClock *self);
void raceClockStart(RaceClock *self);
void raceClockPause(RaceClock *self);
void raceClockResume(RaceClock *self);
u32 raceClockGet(RaceClock *self);

RaceIntro *raceIntroInit(RaceIntro *self);
RaceIntro *raceIntroDestroy(RaceIntro *self);
BOOL raceIntroUpdate(RaceIntro *self, Race *race);
RaceOutro *raceOutroInit(RaceOutro *self, Race *race);
RaceOutro *raceOutroDestroy(RaceOutro *self);
BOOL raceOutroUpdate(RaceOutro *self, Race *race);
void *nodeTableMake(void *self);
void *nodeTableUnmake(void *self);

}

#endif
