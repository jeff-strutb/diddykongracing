/* resultsscreen.h: the screen after a race as its own sources see it: rows of racers that come in one by one, buttons
   under them, a question before the player may leave, and a countdown when others wait. src/ds/menus/results.c has the
   beginning and the end of the same object under the older view of results.h. */
#ifndef DS_RESULTSSCREEN_H
#define DS_RESULTSSCREEN_H
#include "ds.h"
#include "nitro.h"
#include "frontmenu.h"

/* What the screen shows: the first race kinds are followed by a board, a menu or the next race. */
enum {
    RESULTS_NONE,
    RESULTS_TRACK,                  /* 1: a race of the adventure; 2 follows */
    RESULTS_TRACK_MENU,             /* 2 */
    RESULTS_RACE,                   /* 3: one race */
    RESULTS_TRIAL,                  /* 4: a time trial */
    RESULTS_TRIAL_MENU,             /* 5: a time trial that can be run again */
    RESULTS_OWN_TRACK,              /* 6: a track that was drawn; it can be saved */
    RESULTS_CUP,                    /* 7: a race of a trophy race; 12 follows */
    RESULTS_NET_CUP,                /* 8: the same with others; 13 follows */
    RESULTS_NET_RACE,               /* 9; 14 follows */
    RESULTS_BATTLE,                 /* 10 */
    RESULTS_TUSSLE,                 /* 11 */
    RESULTS_CUP_BOARD,              /* 12: the points of a trophy race */
    RESULTS_NET_CUP_BOARD,          /* 13 */
    RESULTS_NET_BOARD,              /* 14: the wins of all who play, and what to do next */
    RESULTS_TROPHY,                 /* 15: the trophy that was won */
    RESULTS_LEAVE                   /* 16: no further board */
};

/* What a button does, or what the consoles have agreed on. */
enum {
    RESULTS_CONTINUE = 1,
    RESULTS_AGAIN,
    RESULTS_SAVE_TRACK,
    RESULTS_OTHER_TRACK,
    RESULTS_OTHER_CUP,
    RESULTS_OTHER_RACER,
    RESULTS_QUIT,                   /* 7: also agreed on when the others are gone */
    RESULTS_YES,
    RESULTS_OK,
    RESULTS_NO
};

/* What is asked or told. */
enum {
    ASK_POWER_OFF = 1,              /* sure to quit? the power goes off */
    TELL_POWER_OFF,                 /* the game has closed */
    TELL_HOST_LOST,
    ASK_QUIT,
    ASK_QUIT_CUP,
    ASK_QUIT_CUP_POWER_OFF,
    TELL_ALL_LEFT
};

/* A list that is linked both ways; its nodes begin with prev and next. */
struct ResultsButton {
    ResultsButton *prev;            /* 0 */
    ResultsButton *next;            /* 4 */
    s32 what;                       /* 8: RESULTS_CONTINUE and on */
    Sprite *plate;                  /* C */
    Sprite *text;                   /* 10 */
    s32 x, y;                       /* 14, 18: of its middle */
    s32 width;                      /* 1C */
    u8 still;                       /* 20: it does not slide with the others */
    u8 disabled;                    /* 21 */
    u8 pad22[2];
};
typedef struct { ResultsButton *head, *tail; s16 count; } ResultsButtons;

/* One of the small pictures behind a racer of a battle, as many as he has lives or things left. */
struct ResultsMark {
    ResultsMark *prev;              /* 0 */
    ResultsMark *next;              /* 4 */
    s32 x, y;                       /* 8, C */
    s32 screen;                     /* 10 */
};
typedef struct { ResultsMark *head, *tail; s16 count; } ResultsMarks;

/* The line of one racer. */
typedef struct {
    s32 age;                        /* 0: frames since it came, -1 it has not */
    Sprite *place;                  /* 4 */
    Sprite *suffix;                 /* 8: st, nd, rd, th */
    Sprite *face;                   /* C */
    Sprite *name;                   /* 10 */
    Sprite *time;                   /* 14 */
    Sprite *points;                 /* 18 */
    u8 ownFace;                     /* 1C: the player's own drawing stands for the face */
    fx32 faceScale;                 /* 20 */
} ResultsRow;

/* The racer or the trophy that turns under the text; only what the results use. */
struct ResultsModel : Object {
    virtual void v20(); virtual void v24(); virtual void v28(); virtual void v2C(); virtual void v30(); virtual void v34();
    virtual void v38(); virtual void v3C(); virtual void v40(); virtual void v44(); virtual void v48(); virtual void v4C();
    virtual void setDriver(s32 character);  /* +50: 0 the one of the player at this machine */
    virtual void setLook(void *look);       /* +54: the parts of the vehicle, 0x14 bytes */
    u8 part[0x13C];                 /* 48: what is drawn */
    s32 light;                      /* 184 */
    u8 pad188[0xC];
    fx32 targetX;                   /* 194: where it slides to */
};

/* vtResults, size 0x758 */
struct ResultsScreen : MenuPage {
    Backdrop pictures[2];           /* 3C4 */
    u8 picturesShown;               /* 3FC */
    u8 pad3FD[0x3];
    u8 particleScene[0xA0];         /* 400 */
    s32 frames;                     /* 4A0 */
    s32 lastRowFrame;               /* 4A4 */
    s32 lastRow;                    /* 4A8: the last line that has come in, -1 none */
    s32 kind;                       /* 4AC */
    s32 nextKind;                   /* 4B0 */
    s32 track;                      /* 4B4: among the records */
    s32 order[8];                   /* 4B8: the racers from first to last */
    s32 lastPlace;                  /* 4D8 */
    s32 count;                      /* 4DC */
    ResultsRow rows[8];             /* 4E0: by racer */
    s32 boardPlace[8];              /* 600: by racer, the same for equal points */
    u8 waiting;                     /* 620: for the others */
    u8 timed;                       /* 621: the countdown runs */
    u8 pad622[2];
    Sprite *laps[3];                /* 624 */
    Sprite *raceTime;               /* 630 */
    Sprite *bestLap;                /* 634 */
    Sprite *bestRace;               /* 638 */
    Sprite *bestRaceFace;           /* 63C */
    Sprite *bestLapFace;            /* 640 */
    Sprite *coinFrame;              /* 644: the silver coins of the race on one pile */
    Sprite *coinBottom;             /* 648 */
    Sprite *coinTop;                /* 64C */
    Sprite *coins[8];               /* 650: from [2] on */
    Sprite *ghostText;              /* 670: T.T. is beaten or not */
    u8 newLap[3];                   /* 674: this lap is the player's new record */
    u8 newRace;                     /* 677: the race is */
    u8 lapRecord;                   /* 678: somebody made one */
    u8 raceRecord;                  /* 679 */
    u8 trophyWon;                   /* 67A: one that was not there before */
    u8 pad67B;
    s32 trophyModel;                /* 67C: files */
    s32 cupModel;                   /* 680 */
    s32 trophies;                   /* 684: gold ones with the new one */
    s32 nextLevel;                  /* 688 */
    Sprite *markPictures[2];        /* 68C: one for each screen */
    ResultsMarks marks;             /* 694 */
    ResultsButtons buttons;         /* 6A0 */
    ResultsButtons answers;         /* 6AC: under a question */
    s32 buttonsX;                   /* 6B8 */
    u8 buttonsGo;                   /* 6BC */
    u8 pad6BD[3];
    s32 pressed;                    /* 6C0 */
    s32 question;                   /* 6C4 */
    u8 mayCancel;                   /* 6C8 */
    u8 onlyOk;                      /* 6C9 */
    u8 pad6CA[2];
    Sprite *questionText;           /* 6CC */
    u8 asked;                       /* 6D0 */
    u8 pad6D1[3];
    ResultsButton *yes;             /* 6D4 */
    ResultsButton *no;              /* 6D8 */
    Sprite *coursePicture;          /* 6DC */
    Sprite *courseName;             /* 6E0 */
    Sprite *arrows[2];              /* 6E4: left and right of the chosen button */
    Sprite *signal;                 /* 6EC: how well the others are heard */
    ResultsButton *selected;        /* 6F0 */
    ResultsModel *models[2];        /* 6F4 */
    s32 agreed;                     /* 6FC: what all consoles do next */
    s32 end;                        /* 700: 1 the connection is closed, 2 the power goes off too */
    s32 closeStep;                  /* 704 */
    u32 sentAt;                     /* 708 */
    s32 jingle;                     /* 70C */
    fx32 jingleVolume;              /* 710 */
    u8 save;                        /* 714 */
    u8 pad715[3];
    s32 vehicle;                    /* 718: 0 car, 1 hovercraft, 2 plane */
    s32 players;                    /* 71C: a bit for each */
    s32 timeLeft;                   /* 720: frames */
    s32 secondsShown;               /* 724 */
    Sprite *seconds;                /* 728 */
    void *trackCopy;                /* 72C: what is being saved */
    u8 trackSaved;                  /* 730 */
    u8 pad731[3];
    u32 colours[8];                 /* 734: what each racer won in the trophy race */
    s32 boardPlaceShown;            /* 754 */
};

/* the metals of a trophy: one digit of each number for each piece */
#define METAL_NONE 0x11111
#define METAL_BRONZE 0x22222
#define METAL_SILVER 0x44444
#define METAL_GOLD 0x88888

/* What the race left of each racer. */
typedef struct {
    s32 place;                      /* 0: from 0, or -1 */
    s32 time;                       /* 4: 0 or -1 for one who did not finish */
    s32 laps[3];                    /* 8 */
    s32 marks;                      /* 14 */
    s32 driver;                     /* 18 */
} RacerResult;

extern "C" {
/* resultsscreen.cpp */
void resultsBuild(ResultsScreen *self);
void resultsShowCourse(ResultsScreen *self);
void resultsClear(ResultsScreen *self);
void resultsReadRecords(ResultsScreen *self);
void resultsDrawMarks(ResultsScreen *self);
void resultsDropMarks(ResultsScreen *self);
void resultsBlinkRecords(ResultsScreen *self);
void resultsSort(ResultsScreen *self, s32 how);
void resultsSetScreens(ResultsScreen *self);
void resultsSwapScreens(s32 swapped);
void resultsClose(ResultsScreen *self);
void resultsBringRows(ResultsScreen *self);
void resultsControl(ResultsScreen *self);

/* resultsrows.cpp */
void resultsAsk(ResultsScreen *self);
void resultsNextBoard(ResultsScreen *self);
void resultsDisconnect(ResultsScreen *self);
void resultsFadeJingle(ResultsScreen *self);
void resultsShowSignal(ResultsScreen *self);
void resultsStartCountdown(ResultsScreen *self, s32 seconds);
void resultsCountDown(ResultsScreen *self);
void resultsHideBoard(ResultsScreen *self);
void resultsUnhideBoard(ResultsScreen *self);
BOOL resultsGrowFaces(ResultsScreen *self);
void resultsClearRows(ResultsScreen *self);
void resultsPutPlace(ResultsScreen *self, s32 place, s32 x, s32 y, Sprite **number, Sprite **suffix, s32 screen);
void resultsPutRow(ResultsScreen *self, s32 racer, bool big, s32 x, s32 y, s32 screen);
void resultsGiveTrophy(ResultsScreen *self, BOOL net);

/* resultsbuttons.cpp */
ResultsButton *resultsAddButton(ResultsScreen *self, ResultsButtons *list, s32 what, s32 row);
void resultsMakeArrows(ResultsScreen *self);
void resultsSlideButtons(ResultsScreen *self);
void resultsPressButtons(ResultsScreen *self, ResultsButtons *list, s32 penX, s32 penY);
void resultsDropButtons(ResultsScreen *self, ResultsButtons *list);
void resultsSelect(ResultsScreen *self, ResultsButton *button);
void resultsSaveTrack(ResultsScreen *self);
ResultsButton *resultsButtonInit(ResultsButton *self, s32 what);
ResultsButton *resultsButtonDestroy(ResultsButton *self);
void resultsButtonMove(ResultsButton *self, s32 x, s32 y);
void resultsButtonDisable(ResultsButton *self);
void resultsButtonSetText(ResultsButton *self, s32 text);
void resultsHear(ResultsScreen *self, u8 *message);
void resultsButtonsRemove(ResultsButtons *self, ResultsButton *button);
void resultsMarksRemove(ResultsMarks *self, ResultsMark *mark);

/* what the results share with others */
extern RacerResult gRaceTimes[8];
extern s32 gameGetWins[8];                       /* wins of each racer */
extern s32 gameSlots[8];                       /* who each racer is among the rivals, -1 nobody */
extern s32 gameGetPoints[8];                       /* points of each racer in the trophy race */
extern s32 gLastTrack;
extern s32 gLastScene;                          /* the level just raced */
extern s32 gameData;                          /* the racer who made the record of the race, -1 nobody */
extern s32 newRecordLapBy;                          /* and that of the lap */
extern s32 newRecordLap;                          /* in this lap */
extern u8 gameProgress[];                         /* the progress of the saved game */
extern s32 gSceneAfter;                          /* the next level */
extern s32 gNetGameKind;                          /* the kind of game with others */
extern u8 gTimeTrialNews;                           /* the text about T.T. is news */
extern u8 gTrackIsSaved;                           /* the drawn track is saved already */
extern u8 gGhostBeaten;                           /* T.T. is beaten */
extern u8 gIsDownloaded;                           /* the others came by download play */
extern u8 gOverInternet;                           /* they play over the internet */
extern u32 gFrame;                          /* the frames of the game */
extern u32 gTime;
extern void *gSprites;                        /* sprites */
extern void *gObjects;                        /* objects */
extern u8 *gNet;                          /* the connection */
extern s32 gVehicle;                          /* the vehicle */

/* the states, one constant for each place that names one */
typedef struct { MenuState state[23]; } ResultsStates;
extern const MenuState resultsShownControl, resultsAgainFade, resultsRacerFade, resultsLeaveFade, resultsNextBoardBuild;
extern const MenuState resultsLostAsk, resultsAloneAsk, resultsQuitAsk, resultsQuitCupAsk, resultsQuitNetCupAsk, resultsQuitNetAsk;

/* a text cut into lines */
typedef struct { u16 *chars; } LinedText;
LinedText *gameTextInit(LinedText *self, const u16 *text);
LinedText *gameTextDestroy(LinedText *self);
void gameTextWrap(LinedText *self, s32 width, s32 font);

/* sprites */
Sprite *spriteListAddText(void *sprites, const u16 *text, s32 flags, s32 screen);
Sprite *spriteListAddAscii(void *sprites, const char *text, s32 flags, s32 screen);
Sprite *spriteListAddNumber(void *sprites, s32 number, s32 flags, s32 screen);
Sprite *spriteListAddTextAt(void *sprites, const u16 *text, s32 flags, s32 x, s32 y, s32 screen);
Sprite *spriteListAddAsciiAt(void *sprites, const char *text, s32 flags, s32 x, s32 y, s32 screen);
Sprite *spriteListAddNumberAt(void *sprites, s32 number, s32 flags, s32 x, s32 y, s32 screen);
void textSpriteCentreAt(Sprite *self, s32 x, s32 y);         /* its middle there */
void spriteSetPriority(Sprite *self, s32 priority);
void spriteSetSize(Sprite *self, fx32 scaleX, fx32 scaleY, s32 turn);
void spriteBlink(Sprite *self, s32 on, s32 off);      /* it blinks */
void spriteDrawAt(Sprite *self, s32 x, s32 y, s32 corner);     /* once more there */
void spriteListRemoveAll(void *sprites, s32 a);               /* drops all */
void spriteListSetOrder(void *sprites, Sprite *sprite, s32 depth, s32 priority);
void spriteListHideScreen(void *sprites, s32 screen);          /* hides all */
void spriteListShowScreen(void *sprites, s32 screen);
void objSetPriority(s32 a);
void objListsInit(s32 a);
s32 objGetPriority(void);
void vramInit(void);
void vramSetBanks(s32 use, s32 bank);
void vramMakeHeap(s32 use, s32 bank);
void sceneItemHide(void *drawn, BOOL hidden);

/* texts */
void textCopy(const u16 *from, u16 *to);
void textAppend(const u16 *from, u16 *to, s32 size); /* appends */
void textFromNumber(s32 number, u16 *to);
void timeToAscii(s32 time, char *to);

/* files, objects */
BOOL assetFind(s32 file);                           /* it is there */
void objectListEmpty(void *objects);
void placedSetRot(void *self, fx32 x, fx32 y, fx32 z);
void placedSetScale(void *self, fx32 x, fx32 y, fx32 z);

/* the others */
void netSessionClose(void);                               /* closes the connection */
void netSessionUpdate(void);
void netSessionReset(void);
BOOL netSessionIsIdle(void);                               /* it is closed */
BOOL netSessionIsHosting(void);                               /* this console leads */
BOOL netSessionIsJoined(void);                               /* it follows */
s32 netSessionGetConnected(void);
s32 netSessionCountOthers(void);                                /* how many follow */
BOOL netSessionIsConnected(s32 racer);                          /* a player who is still there */
s32 netSessionGetStrength(void);                                /* 0 to 3 */

/* the trophy race */
void gameLeaveNet(void);
s32 trophyBegin(s32 a);
s32 trophyGetVehicle(void);                                /* the vehicle */
BOOL trophyIsOver(void);                               /* it is over */
s32 trophyGetCup(void);                                /* which */
s32 trophyGetPlace(void);
u32 trophyCupMask(s32 cup);                             /* its digit in the progress */
}

/* the button's own constants */
#define BUTTON_STEP 0x20                                /* between two buttons */
#define BUTTONS_OUT -0x80

static inline void resultsRelease(Sprite **sprite) {
    if (*sprite) {
        (*sprite)->release();
        *sprite = NULL;
    }
}

#endif
