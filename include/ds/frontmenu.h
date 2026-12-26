/* frontmenu.h: the menu that opens from the title screen, a screen of several pages (options, sending and receiving,
   saved games and others) in one object, and the functions its pages share with the track menu and the results. */
#ifndef DS_FRONTMENU_H
#define DS_FRONTMENU_H
#include "ds.h"
#include "nitro.h"
#include "menupage.h"

/* What a menu puts up through its object maker; the last argument but one of the maker is always 4 here. */
enum {
    MENU_ICON = 0x127,              /* MenuIcon */
    MENU_LABEL = 0x129,             /* MenuLabel */
    MENU_PLATE = 0x12A              /* MenuPlate */
};
/* Where a thing slides in from (Slide.direction). */
enum { SLIDE_BELOW = 1, SLIDE_ABOVE = 2, SLIDE_RIGHT = 3, SLIDE_LEFT = 4 };

#define MENU_KEY_A 0x01
#define MENU_KEY_B 0x02
#define MENU_KEY_RIGHT 0x10
#define MENU_KEY_LEFT 0x20
#define MENU_KEY_UP 0x40
#define MENU_KEY_DOWN 0x80

/* A picture that fills the background of one screen. */
typedef struct { u8 f0[0x1C]; } Backdrop;

/* A box, a question and buttons for what goes over the air to a friend; made by savedViewerInit, size 0x118. */
typedef struct {
    s32 state;                      /* 0: 1 busy, 6 and 7 the page may not be left */
    void *data;                     /* 4: a sound to be played, from the heap */
    s32 sound;                      /* 8 */
    u8 padC[0x50];
    u8 asking;                      /* 5C */
    u8 pad5D[0xBB];
} SharePanel;

/* A console that offers something, as the radio reports it: WMBssDesc of nitro.h with what this game sends along. */
typedef struct {
    u16 length;                     /* 0 */
    u16 strength;                   /* 2 */
    u8 address[6];                  /* 4 */
    u16 ssidLength;                 /* A */
    struct { u8 b[0x20]; } ssid;    /* C */
    u16 capaInfo, rateBasic, rateSupport, beaconPeriod, dtimPeriod, channel, cfpPeriod, cfpMaxDuration;        /* 2C */
    u16 gameInfoLength, otherElementCount;      /* 3C */
    struct {
        u32 f0[4];
        u16 name[11];               /* 50: of the player */
        u8 pad66[0x5A];
    } offer;                        /* 40 */
} HostInfo;

/* One line of the list of consoles; vtHostRow, size 0xF4. */
struct HostRow {
    virtual void destroy();                 /* +00 */
    virtual void free();                    /* +04 */
    HostInfo info;                  /* 4 */
    s32 number;                     /* C4: 1 to 3 from the top */
    TouchArea area;                 /* C8 */
    Sprite *silentMark;             /* EC: the console cannot be reached */
    MenuPlate *name;                /* F0 */
};

/* The corners that stand round what is chosen. */
typedef struct { u16 frame; u16 f2; Sprite *corners[4]; } CornerCursor;

/* What the page of saved games reads of one: all that was won, the times, and the state of the world. */
typedef struct {
    u8 pad0[0x1F6];
    u16 name[11];                   /* 1F6 */
} SaveMain;
typedef struct { u8 f0[0x28]; } SaveTimes;
typedef struct {
    u8 pad0[0x18];
    u32 frames;                     /* 18: how long it was played */
    u8 pad1C[0xD4];
} SaveWorld;

/* The menu itself; the pages here are 1 settings, 0xF things from
   friends, 0x10 saved games, 0x11 trading with a friend. */
struct FrontMenu : MenuPages {
    u8 pad3EC[0x130];
    Object *chosenTitle;            /* 51C: of the chosen icon */
    MenuLabel *help;                /* 520: the line that explains what is chosen */
    u8 helpChanged;                 /* 524 */
    u8 pad525[0x1B];
    u8 savePlaces;                  /* 540 */
    u8 pad541[0x13];
    Sprite *signal;                 /* 554: how well the others are heard */
    MenuIcon *filePictures[3];      /* 558 */
    u8 pad564[0x8];
    MenuIcon *fileCursor;           /* 56C */
    s32 file;                       /* 570 */
    u8 pad574[0x14];
    MenuIcon *arrows[2];            /* 588: left and right of the chosen option */
    u8 pad590[0x10];
    MenuLabel *optionNames[4];      /* 5A0 */
    MenuLabel *optionValues[4];     /* 5B0: on or off, the first two */
    MenuIcon *optionSliders[4];     /* 5C0: the last two */
    s32 option;                     /* 5D0 */
    s32 testSounds[2];              /* 5D4: run while the volume of the effects is chosen */
    u8 pad5DC[0x48];
    SharePanel *panel;              /* 624 */
    u8 pad628[0x4];
    HostRow *hosts[3];              /* 62C */
    s32 hostCount;                  /* 638 */
    s32 lobby;                      /* 63C: SHARE_ */
    s32 lobbyLast;                  /* 640 */
    s32 lobbyNext;                  /* 644 */
    s32 lobbySlide;                 /* 648: 0 it stands, 1 it comes, 2 it goes */
    MenuPlate *sendText;            /* 64C */
    MenuPlate *receiveText;         /* 650 */
    MenuLabel *waitText;            /* 654 */
    s32 chosenHost;                 /* 658 */
    s32 lobbyStep;                  /* 65C */
    s32 lobbyLastStep;              /* 660 */
    MenuLabel *lostText;            /* 664 */
    s32 lostFrames;                 /* 668: the text stands for so long */
    u8 receive;                     /* 66C: the lower of the two texts is chosen */
    u8 pad66D[0x3];
    s32 saveSlide;                  /* 670: as lobbySlide */
    s32 save;                       /* 674: what stands on the page of saved games */
    s32 saveNext;                   /* 678 */
    u8 pad67C[0x3C];
    u8 filesUsed;                   /* 6B8: a bit for each */
    u8 pad6B9[0x7];
    s32 moveSound;                  /* 6C0 */
    u8 readFiles;                   /* 6C4 */
    u8 fileCount;                   /* 6C5 */
    u8 showFiles;                   /* 6C6 */
    u8 pad6C7;
    SaveMain saveMains[3];          /* 6C8 */
    SaveTimes saveTimes[3];         /* CEC */
    SaveWorld saveWorlds[3];        /* D64 */
    MenuLabel *fileName;            /* 1034 */
    MenuLabel *fileTime;            /* 1038 */
    MenuLabel *resetButton;         /* 103C */
    MenuLabel *eraseButton;         /* 1040 */
    MenuLabel *yesButton;           /* 1044 */
    MenuLabel *noButton;            /* 1048 */
    MenuLabel *question;            /* 104C */
    MenuLabel *answer;              /* 1050: the one that is chosen */
    MenuLabel *emptyText;           /* 1054 */
    CornerCursor cursorFrame;       /* 1058 */
};

/* The steps of the page that sends to a friend or receives. */
enum {
    SHARE_NONE, SHARE_CHOOSE, SHARE_SEND, SHARE_RECEIVE, SHARE_JOIN, SHARE_MEET, SHARE_TRADE, SHARE_LEAVE
};

extern "C" {
/* the menus */
void menuButtonSetProgress(void *thing, Glide *out);            /* the thing slides with it */
void menuIconSetPicture(MenuIcon *self, s32 frame, s32 palette, s32 screen);
void menuIconPointerRelease(MenuIcon **self);                    /* to be removed, and the pointer cleared */
void menuLabelSetText(MenuLabel *self, const u16 *text, s32 font, s32 screen);
s32 menuLabelGetWidth(MenuLabel *self);                     /* width */
s32 menuLabelGetHeight(MenuLabel *self);                     /* height */
void menuPlatePointerRelease(MenuPlate **self);
void menuLabelPointerRelease(MenuLabel **self);
void menuPlateSetPicture(MenuPlate *self, s32 frame, s32 palette, s32 screen);
void slideSet(Slide *self, s32 direction, fx32 start, s32 speed);
BOOL glideStep(Glide *self);                        /* arrived */
MenuPage *menuPageInit(void *self);                    /* the constructor */
void menuPageDestroyBase(MenuPage *self);                     /* and the destructor */
void menuPageAddBack(MenuPage *self, s32 screen);         /* the button that goes back */
BOOL menuPageGetTouch(MenuPage *self, s32 *x, s32 *y);     /* the pen is down */
BOOL menuPageIsBack(MenuPage *self, s32 x, s32 y);       /* back */
void menuPageSetState(MenuPage *self, MenuState state);
void menuPageStart(MenuPage *self);
void menuPagesAddTitle(MenuPages *self);                    /* the title of the page */
void gameSceneFade(MenuPage *self);
BOOL gameSceneIsFading(MenuPage *self);                     /* the screens are still fading */
void bgSetInit(Backdrop *self);
void bgSetDestroy(Backdrop *self);
void bgSetLoadNumber(Backdrop *self, s32 file, s32 screen);
void bgSetScroll(Backdrop *self, s32 x, s32 y);
void bgSetClear(Backdrop *self);
void bgSetFlush(Backdrop *self);
void soundMenuMove(void);                               /* the sounds of the menus: moved */
void soundMenuChoose(void);                               /* chosen */
void soundMenuBack(void);                               /* back */
void soundMenuDenied(void);                               /* no */
void soundMenuOpen(void);
#ifndef DS_FRONT_PAGES                          /* frontMenu.cpp defines them for FrontPages, the same object */
void frontMenuLeavePage(FrontMenu *self);                /* to the first page */
void frontMenuMakeHelp(FrontMenu *self);
#endif
void cornerCursorInit(CornerCursor *self, s32 screen);
void cornerCursorDestroy(CornerCursor *self);
void cornerCursorHide(CornerCursor *self);             /* hide */
void cornerCursorShow(CornerCursor *self);             /* show */
void cornerCursorUpdate(CornerCursor *self, s32 x, s32 y, s32 width, s32 height);

/* objects */
void *objectListMakeOwn(void *objects, s32 kind, s32 flags, fx32 x, fx32 y, fx32 z);
void objectKill(void *self);                         /* to be removed */
void placedSetPos(void *self, fx32 x, fx32 y, fx32 z);

/* sprites */
Sprite *spriteListAdd(void *sprites, s32 frame, s32 palette, s32 screen);
Sprite *spriteListAddAt(void *sprites, s32 frame, s32 palette, s32 x, s32 y, s32 screen);
void spriteRemoveIn(Sprite **self);
void spriteSetFlags(Sprite *self, s32 flags);            /* set */
void spriteClearFlags(Sprite *self, s32 flags);            /* clear */
void spriteSetFrame(Sprite *self, s32 frame);

/* texts */
u16 *textGet(s32 id, void *insert);

/* the pen */
BOOL touchIsPressed(void);                               /* it has just gone down */
BOOL isNearMiddle(s32 px, s32 py, s32 x, s32 y, s32 halfWidth, s32 halfHeight);

/* sounds */
void musicSetVolume(s32 volume, s32 frames);             /* of the music */
void soundSetEffectsVolume(fx32 volume, s32 frames);            /* of the effects */
s32 soundPlaySimple(s16 sound, fx32 volume, s32 group, s32 pan);
s32 soundPlay(s16 sound, fx32 volume, s32 group, s32 a, s32 b, fx32 pitch, s32 c, s32 d);
BOOL soundIsPlaying(s32 sound);
void soundStop(s32 sound);
void soundSetVolume(s32 sound, fx32 volume);

/* memory */
void *objectNew(u32 size);
void objectFree(void *p);
void heapFree(void *p);

BOOL playersAreMany(void);
s32 playersGetLocal(void);
}

/* The upper screen of the console may be fed by either half of the display hardware. */
static inline BOOL screensAreSwapped(void) { return (reg_GX_POWCNT & 0x8000) >> 15 == 1 ? TRUE : FALSE; }

#endif
