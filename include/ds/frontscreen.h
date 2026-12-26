/* frontscreen.h: the menus with one scene on each screen, as their code sees them: sprites, widgets, the pages that run
   a menu, the scene of the game with other consoles (MpScreen), and the menu of the Nintendo WFC built on it. */
#ifndef DS_FRONTSCREEN_H
#define DS_FRONTSCREEN_H
#include "ds.h"

/* A picture, a text or a number on one of the screens. */
struct Sprite {
    virtual void v00();
    virtual void v04();
    virtual void v08();
    virtual void moveTo(fx32 x, fx32 y);        /* +0C */
    virtual void release();                     /* +10 */
    virtual void v14();
    virtual void v18();
    virtual void finish();                      /* +1C: a text shows all its letters at once */
    u8 pad04[0x18];
    s8 palette;                                 /* 1C */
    u8 pad1D[0x13];
    fx32 x;                                     /* 30 */
    fx32 y;                                     /* 34 */
    u8 pad38[0x1C];
    s32 width;                                  /* 54 */
    s32 f58;                                    /* 58 */
    s32 height;                                 /* 5C */
};
#define SPRITE_FLIP_X 0x1
#define SPRITE_FLIP_Y 0x2
#define SPRITE_F4 0x4
#define SPRITE_HIDDEN 0x40

/* How a widget comes in from the side: 1 below, 2 above, 3 the right, 4 the left. */
typedef struct { s32 side; fx32 start; fx32 speed; } Slide;

/* What can be touched: kind 0x127 is a picture, 0x129 a line of text, 0x12A a text in a box. */
typedef struct Widget {
    u8 pad00[0x20];
    Vec pos;                                    /* 20 */
    u8 pad2C[0x70];
    fx32 *progress;                             /* 9C: how far the page is out */
    Sprite *sprite;                             /* A0 */
    Slide pictureSlide;                         /* A4: of a picture; a text has its own 8 bytes further on */
    u8 padB0[0xC];
    s32 layer;                                  /* BC */
} Widget;

/* The same place in a line of text. */
typedef struct TextWidget {
    u8 pad00[0xA0];
    Sprite *sprite;                             /* A0 */
    u8 padA4[0x8];
    Slide slide;                                /* AC */
    s32 align;                                  /* B8 */
} TextWidget;

/* A text broken into lines. */
typedef struct { u16 *chars; } Message;

/* Who hears the buttons of the pad. */
typedef struct KeyListener {
    struct KeyListener *next, *prev;
    u16 pressed;                                /* 8: gone down in this frame */
    u16 held;                                   /* A */
    u16 fC;
    u16 mask;                                   /* E: the buttons it wants */
    u8 pad10[4];
} KeyListener;

typedef struct { u8 pad00[8]; u16 pressed; } KeyPad;
#define KEY_A 0x01
#define KEY_B 0x02
#define KEY_RIGHT 0x10
#define KEY_LEFT 0x20
#define KEY_UP 0x40
#define KEY_DOWN 0x80
#define KEY_X 0x400
#define KEYS_PAD 0xF0
#define KEYS_ALL 0x2FFF

/* The four planes of one screen. */
typedef struct Background { s32 screen; void *planes[4]; s32 x, y; } Background;    /* 1C */

typedef struct { u8 pad00[8]; s16 song; } LevelInfo;

/* A menu of the game: base of every page. */
struct Frontend {
    virtual void destroy();                     /* +00 */
    virtual void free();                        /* +04 */
    virtual void open();                        /* +08 */
    virtual void frame();                       /* +0C */
    virtual void close();                       /* +10 */
    virtual void vblank();                      /* +14 */
    virtual void v18();
    virtual void v1C();
    virtual void setScreens();                  /* +20 */
    virtual void start();                       /* +24 */
    u8 pad004[0x1A];
    s16 fadePlanes;                             /* 01E */
    u8 pad020[0x8];
    u8 sprites[0x14];                           /* 028 */
    u8 objects[0x2A0];                          /* 03C */
    u16 pressed;                                /* 2DC */
    u8 pad2DE[0x8A];
    fx32 out;                                   /* 368: how far the things of the page are out */
    fx32 outWanted;                             /* 36C */
    u8 pad370[0x50];
    LevelInfo *level;                           /* 3C0 */
};                                              /* 3C4 */

/* A pointer to a function of an object, as the compiler keeps it: with an odd "adjust" fn is an offset in the object's
   table of functions, and half of adjust is the distance to the object. */
typedef struct { void *fn; s32 adjust; } Method;

/* The objects that stand behind the two screens. */
struct ScreenScene {
    virtual void v00();
    virtual void v04();
    virtual void v08();
    virtual void close();                       /* +0C */
    u8 pad04[0x48];
};

/* What the two screens show while a game with others is made: base of the seven screens of the menu MpMenu. */
struct MpScreen {
    virtual void destroy();                     /* +00 */
    virtual void free();                        /* +04 */
    virtual void start(Frontend *menu);         /* +08 */
    virtual void update();                      /* +0C */
    virtual void stop();                        /* +10 */
    virtual void setScreens();                  /* +14 */
    s32 nextScreen;                             /* 04: MpMenu makes this one next, 0 none */
    s32 nextMode;                               /* 08: the menu ends and this mode of the game begins */
    Frontend *menu;                             /* 0C */
    Background *mainBack;                       /* 10 */
    Background *subBack;                        /* 14 */
    s32 title, bottomItem;                      /* 18: bottomItem: a text, or the button that starts the match */
    Widget *backButton;                         /* 20 */
    Widget *boxes[2];                           /* 24: the text on each screen */
    s32 boxTimes[2];                            /* 2C: frames it still stands, below 0 for ever */
    Sprite *signal;                             /* 34 */
    Sprite *waitSigns[2];                       /* 38: turns while something is under way */
    s32 screen;                                 /* 40: the texts go to this one, 0 or 1 */
    ScreenScene scene;                          /* 44 */
    u8 inFront;                                 /* 90 */
    u8 mainPlane0;                              /* 91: the first plane of the main screen is shown */
    u8 pad92[2];
    s32 countdown;                              /* 94: frames */
    s32 countShown;                             /* 98 */
    Sprite *countSprite;                        /* 9C */
    u8 hidesSignal;
    u8 connecting;
    u8 backPressed;                             /* A2 */
    u8 padA3[0x4865];
};                                              /* 4908 */

/* One line of a MenuList. */
typedef struct MenuListItem {
    Widget *text;                               /* 00 */
    Sprite *icon;                               /* 04 */
    s32 index;                                  /* 08 */
    s32 count;                                  /* 0C: of the lines in the list */
    s32 help;                                   /* 10: text for the other screen */
} MenuListItem;

/* Up to four lines one under the other, with a bar and four corners round the chosen one. */
typedef struct MenuList {
    Widget *bar;                                /* 00 */
    Sprite *corners[4];                         /* 04 */
    s32 selected;                               /* 14 */
    s32 count;                                  /* 18 */
    MenuListItem *items[4];                     /* 1C */
    KeyListener keys;                           /* 2C */
    s32 taken;                                  /* 40: the line that was pressed, -1 none */
    MpScreen *screen;                           /* 44 */
} MenuList;

/* A step of the menu of the Nintendo WFC. The fixed ones are never freed. */
struct WfcPage {
    virtual void destroy();                     /* +00 */
    virtual void free();                        /* +04 */
    virtual BOOL enter(WfcPage *from);          /* +08: true keeps the page before */
    virtual void update();                      /* +0C */
    virtual void leave();                       /* +10 */
    virtual BOOL isFixed();                     /* +14 */
    u8 fresh;                                   /* 04: its text is to be shown */
};

/* How one page goes over into the next; each has its opposite for the way back. */
enum {
    WFC_FADE_2 = 2, WFC_FADE_3, WFC_CLOSE_SUB, WFC_CLOSE_SUB_2, WFC_TURN, WFC_TURN_BACK, WFC_CUT, WFC_CUT_9, WFC_NONE, WFC_CUT_11
};

struct WfcScreen : MpScreen {
    WfcPage *page;                              /* 4908 */
    WfcPage *nextPage;                          /* 490C */
    s32 modeAfter;                              /* 4910: the menu ends after the fade */
    s32 screenAfter;                            /* 4914 */
    s32 fade;                                   /* 4918: WFC_NONE when the page runs */
    s32 lastFade;                               /* 491C */
    u8 turnPending;                             /* 4920 */
    u8 screensSet;                              /* 4921 */
    u8 pad4922[2];
    MenuList list;                              /* 4924 */
    u8 showsError;                              /* 496C */
    u8 pad496D[3];
};                                              /* 4970 */

/* A text with OK. */
struct WfcMessage : WfcPage {
    u16 text[0x201];                            /* 006 */
    WfcPage *next;                              /* 408 */
    u8 used;                                    /* 40C: it was entered, so the next page is not its own any more */
};

/* A text with YES and NO. */
struct WfcQuestion : WfcPage {
    Sprite *corners[4];                         /* 008 */
    u16 text[0x200];                            /* 018 */
    WfcPage *yesPage;                           /* 418 */
    WfcPage *noPage;                            /* 41C */
    Widget *yes;                                /* 420 */
    Widget *no;                                 /* 424 */
    Sprite *bar;                                /* 428 */
    s32 choice;                                 /* 42C: 1 yes */
    u8 used;                                    /* 430 */
};

/* Waits until the card is written. */
struct WfcSaving : WfcPage {
    WfcPage *next;                              /* 8 */
};

/* What went wrong with the network. */
struct WfcError : WfcPage {
    s32 kind;                                   /* 008: 1 nothing, 7 only switching off helps */
    u16 text[0x200];                            /* 00C */
    WfcPage *next;                              /* 40C */
};                                              /* 414 with 4 to spare */

/* Connect, friends, settings. */
struct WfcMainMenu : WfcPage {
    WfcPage *cameFrom;                          /* 8 */
    s32 selected;                               /* C */
};

/* The two arrows beside a value. */
typedef struct ArrowPair {
    s32 leftTime, rightTime;                    /* 00, 04: frames an arrow looks pressed */
    Widget *left, *right;                       /* 08, 0C */
    u8 active;                                  /* 10 */
    u8 leftPressed, rightPressed;               /* 11, 12 */
    u8 leftOn, rightOn;                         /* 13, 14 */
} ArrowPair;

/* A text that is a button. */
typedef struct TextButton {
    Widget *widget;                             /* 0 */
    Sprite *text;                               /* 4 */
    u8 takesA;                                  /* 8: the button A presses it too */
} TextButton;

/* The menu that holds one MpScreen at a time. */
struct MpMenu : Frontend {
    Background mainBack;                        /* 3C4 */
    Background subBack;                         /* 3E0 */
    u8 ground[0xA0];                            /* 3FC */
    s32 kind;                                   /* 49C: which screen: 1 to 7 */
    s32 lastKind;                               /* 4A0 */
    MpScreen *screen;                           /* 4A4 */
    s32 f4A8;
};                                              /* 4AC */

extern "C" {
extern void *gSprites;                        /* the sprites of the mode that runs */
extern void *gObjects;                        /* its objects */
extern KeyPad gPad;

BOOL playersAreMany(void);
s32 playersGetLocal(void);

/* memory */
void *objectNew(u32 size);                  /* new */
void objectFree(void *p);                    /* delete */

/* objects, widgets */
Widget *objectListMakeOwn(void *objects, s32 kind, s32 where, fx32 x, fx32 y, fx32 z);
void objectListEmpty(void *objects);              /* remove all */
void objectKill(void *object);
void placedSetPos(void *object, fx32 x, fx32 y, fx32 z);
BOOL menuButtonTakePress(Widget *self);               /* was it pressed */
void menuButtonSetProgress(Widget *self, fx32 *progress);
void menuIconPointerRelease(Widget **p);
void menuLabelPointerRelease(Widget **p);
void menuIconPlace(Widget *self);
void menuIconSetPicture(Widget *self, s32 cell, s32 palette, s32 screen);
void menuIconSetAreaTo(Widget *self, s32 left, s32 top, s32 right, s32 bottom);
void menuLabelPlace(Widget *self);
void menuLabelSetText(Widget *self, const u16 *text, s32 font, s32 screen);
void menuLabelSetAreaTo(Widget *self, s32 left, s32 top, s32 right, s32 bottom);
void menuPlateSetPicture(Widget *self, s32 cell, s32 palette, s32 screen);
s32 menuLabelGetWidth(Widget *self);                /* its width */
s32 plateFrameForWidth(s32 width, s32 kind);         /* the cell that is wide enough */
void slideSet(Slide *self, s32 side, fx32 start, fx32 speed);

/* sprites */
void spriteSetFlags(Sprite *self, s32 flags);    /* set */
void spriteClearFlags(Sprite *self, s32 flags);    /* clear */
void spriteSetPriority(Sprite *self, s32 priority);
void spriteSetSize(Sprite *self, fx32 scaleX, fx32 scaleY, s32 turn);
void spriteSetFrame(Sprite *self, s32 frame);
void spriteDrawSizedAt(Sprite *self, s32 x, s32 y, fx32 scaleX, fx32 scaleY, s32 turn, s32 a);
void spriteRemoveIn(Sprite **p);
void textSymbolRemove(Sprite **p);
void textSpriteCentreAt(Sprite *self, s32 x, s32 y);
void spriteListRemoveAll(void *sprites, s32 destroy);
void spriteListSetOrder(void *sprites, Sprite *sprite, s32 order, s32 priority);
Sprite *spriteListAdd(void *sprites, s32 cell, s32 palette, s32 screen);
Sprite *spriteListAddFile(void *sprites, void *picture, s32 a, s32 b, s32 c, s32 screen);
Sprite *spriteListAddAt(void *sprites, s32 cell, s32 palette, s32 x, s32 y, s32 screen);
Sprite *spriteListAddText(void *sprites, const u16 *text, s32 font, s32 screen);
Sprite *spriteListAddNumber(void *sprites, s32 number, s32 font, s32 screen);
void objPaletteRotate(s32 palette, s32 a, s32 colour, s32 count, s32 screen);
s32 objGetPriority(void);

/* texts */
const u16 *textGet(s32 id, s32 a);
Message *gameTextInit(Message *self, const u16 *text);
void gameTextDestroy(Message *self);
void gameTextWrap(Message *self, s32 width, s32 font);

/* backgrounds */
Background *bgSetInit(Background *self);
void bgSetDestroy(Background *self);
void bgSetLoadNumber(Background *self, s32 file, s32 screen);
void bgSetScroll(Background *self, s32 x, s32 y);
void bgSetClear(Background *self);
void bgSetUpdate(Background *self);
void bgSetFlush(Background *self);
void *bgSetGet(Background *self, s32 plane);
void bgSetOffset(void *plane, s32 x, s32 y);
void boxLoadChars(Background *self, s32 a);

/* video memory: a use and the banks for it */
void vramInit(void);
void vramEnd(void);
void vramSetBanks(s32 use, s32 banks);
void vramMakeHeap(s32 use, s32 a);
void objSetPriority(s32 a);
void objListsInit(s32 a);

/* the pad and the pen */
void padAddUser(KeyPad *self, KeyListener *listener, s32 order);
void padRemoveUser(KeyPad *self, KeyListener *listener);
void padSetUserOrder(KeyPad *self, KeyListener *listener, s32 order);
void padReadUser(KeyPad *self, KeyListener *listener);
BOOL touchRead(s32 *x, s32 *y);
BOOL touchIsPressed(void);                       /* the pen came down in this frame */
BOOL isNearMiddle(s32 x, s32 y, s32 centreX, s32 centreY, s32 halfWidth, s32 halfHeight);

/* sounds */
s32 soundPlaySimple(s32 sound, fx32 volume, s32 group, s32 pan);
void soundMenuMove(void);                       /* move */
void soundMenuChoose(void);                       /* accept */
void soundMenuBack(void);                       /* back */
void soundMenuDenied(void);                       /* refused */
void soundMenuOpen(void);

/* the menu */
void menuPageStart(Frontend *self);
void menuPageSetState(Frontend *self, Method state);
void menuPageDestroyBase(Frontend *self);
void menuPageInit(Frontend *self);
void menuPageSetScene(Frontend *self, void *ground);
void menuPageAddBack(Frontend *self, BOOL show);
BOOL menuPageGetTouch(Frontend *self, s32 *x, s32 *y);
BOOL menuPageIsBack(Frontend *self, s32 x, s32 y);       /* the button that goes back */
void mainSceneInit(void *ground);
void mainSceneDestroy(void *ground);
void gameSetNextScene(s32 mode);                   /* the mode of the game that runs next */
BOOL saveIsBusy(void);                       /* the card is being written */

/* fades of the two screens */
void gameSceneFadeInSub(Frontend *self, s32 screen);
void gameSceneFadeOutSub(Frontend *self, s32 screen);
void gameSceneFadeInMain(Frontend *self, s32 screen);
void gameSceneFadeOutMain(Frontend *self, s32 screen);
BOOL gameSceneIsFading(Frontend *self);             /* one runs */

/* the scene of a game with others: mpscreen.cpp */
void mpScreenSay(MpScreen *self, s32 text, s32 time, bool wait);
void mpScreenShowText(MpScreen *self, const u16 *text, s32 time, bool wait);
void mpScreenShowBack(MpScreen *self);
void mpScreenHideBack(MpScreen *self);
void mpScreenSetBacks(MpScreen *self, Background *mainBack, Background *subBack);
void mpScreenSetVideo(MpScreen *self, BOOL swapped, BOOL plane0);
void mpScreenLoadBacks(MpScreen *self, s32 flags);

/* the menu of the Nintendo WFC: wfcscreen.cpp */
extern WfcScreen *gWfcScreen;               /* the one that runs */
void wfcScreenStartFade(WfcScreen *self, s32 fade);
s32 wfcScreenFadeIn(WfcScreen *self);
void wfcScreenGoToMode(WfcScreen *self, s32 fade, s32 mode);
void wfcScreenGoToScreen(WfcScreen *self, s32 fade, s32 screen);
void wfcScreenGoToPage(WfcScreen *self, s32 fade, WfcPage *page);
void wfcScreenShowRow(WfcScreen *self, s32 row, s32 a);

/* its lists and buttons: menulist.cpp */
MenuList *menuListInit(MenuList *self, MpScreen *screen);
MenuList *menuListDestroy(MenuList *self);
void menuListUpdate(MenuList *self, BOOL active);
void menuListAdd(MenuList *self, s32 text, s32 help, s32 icon, s32 palette);
void menuListClear(MenuList *self);
void menuListSelect(MenuList *self, s32 i);
s32 menuListTake(MenuList *self);
}

#endif
