/* wishshop.h: the genie's wish shop, where the vehicles are improved and painted and the player's icon, billboard and
   sounds are made, and the screen where the character is chosen: the two screens of overlay 7. */
#ifndef DS_WISHSHOP_H
#define DS_WISHSHOP_H
#include "ds.h"
#include "nitro.h"

#define KEY_A 0x01
#define KEY_B 0x02
#define KEY_UP 0x40
#define KEY_DOWN 0x80

/* What a menu does each frame: two words, the function and what to add to self. */
struct WishShop;
struct WishObject;
typedef void (WishShop::*MenuState)();
typedef void (WishObject::*ObjectState)();     /* the same for an object */

/* A sprite, a text or a picture on one of the screens. */
struct Sprite {
    virtual void v00();
    virtual void v04();
    virtual void v08();
    virtual void moveTo(fx32 x, fx32 y);        /* +0C */
    virtual void destroy();                     /* +10 */
    u8 pad04[0x2C];
    fx32 x;                                     /* 30 */
    fx32 y;                                     /* 34 */
};

/* A backdrop: up to four planes of one screen. */
typedef struct { u32 f0; void *planes[4]; s32 x, y; } Backdrop;         /* 0x1C */

/* What stands in the list of objects of a menu: a model, a text in a box, a drawing board. */
struct WishObject {
    virtual void v00();
    virtual void v04();
    virtual void v08();
    virtual void v0C();
    virtual void v10();
    virtual void v14();
    virtual void v18();
    virtual void v1C();
    virtual void close();                       /* +20: the sound recorder */
    virtual void v24();
    virtual void v28();
    virtual void v2C();
    virtual void v30();
    virtual void v34();
    virtual void v38();
    virtual void v3C();
    virtual void v40();
    virtual void v44();
    virtual void stateLeaves();                 /* +48: the genie, a vehicle: slides out */
    virtual void stateGone();                   /* +4C */
    virtual void v50();
    virtual void setColours(struct Vehicle *vehicle);   /* +54: a model of a vehicle */
    u8 pad04[0x14];
    ObjectState state;                          /* 18 */
    Vec pos;                                    /* 20 */
};

/* The genie and the three vehicles. */
struct WishModel : WishObject {
    u8 pad02C[0x158];
    s32 light;                                  /* 184 */
    s32 f188;
    s32 text;                                   /* 18C: message the genie says */
    u8 talking;                                 /* 190 */
    u8 pad191[3];
    fx32 targetX;                               /* 194: where it slides to */
    u8 gone;                                    /* 198: it has left the screen */
};

/* A text in a box. */
struct WishLabel : WishObject {
    u8 pad2C[0x70];
    fx32 *slide;                                /* 9C */
    Sprite *text;                               /* A0 */
    u8 padA4[8];
    Vec scale;                                  /* AC */
    s32 align;                                  /* B8 */
    u8 padBC[8];
    Sprite *frame;                              /* C4 */
    Vec frameScale;                             /* C8 */
    s32 width;                                  /* D4 */
};

/* The board the player draws an icon or a billboard on. */
struct DrawingBoard : WishObject {
    u8 pad2C[0x1C];
    u8 done;                                    /* 48 */
};

/* The recorder for the sounds of the player. */
struct SoundRecorder : WishObject {
    u8 pad2C[0xC8];
    u8 save;                                    /* F4: the sound is to be kept */
    u8 padF5[3];
    s32 sound;                                  /* F8: which one */
    u8 padFC[0x18];
    s32 busy;                                   /* 114 */
};

/* The list of the things that can be unlocked. */
struct UnlockList : WishObject {
    u8 pad02C[0x144];
    u8 done;                                    /* 170 */
    u8 pad171[0x37];
    s32 text;                                   /* 1A8: message for the genie */
};

/* A list of small pictures: the icons or the billboards. */
struct PictureList {
    virtual s32 cursorKind();                   /* +00 */
    virtual s32 emptyKind();                    /* +04 */
    virtual void v08();
    virtual BOOL update(s32 x, s32 y);          /* +0C: false when a picture has been touched */
    u8 pad004[0xE0];
    s32 picked;                                 /* 0E4: slot of the picture touched, -1 an empty place */
    u8 pad0E8[0x20];
    s32 scroll;                                 /* 108 */
    s32 section;                                /* 10C: 0 the player's own, 1 the game's */
    s32 f110;
    struct PictureCursor *cursor;               /* 114 */
    u8 pad118[0x1C];
};                                              /* 134 */
typedef struct PictureCursor { u8 pad00[0x14]; u8 shown; } PictureCursor;

/* One heading of such a list. */
typedef struct { u16 text; u8 count; u8 most; } PictureSection;
typedef struct {
    s32 left, right, top, bottom;               /* 00: what lies round the list */
    s32 kind;                                   /* 10: of the saved pictures */
    PictureSection *sections;                   /* 14 */
    Sprite *(*thumbnail)(struct PictureList *list, void *image);
    Sprite *(*mark)(struct PictureList *list);
    void (*setChosen)(struct PictureList *list, s32 slot);
    s32 (*getChosen)(struct PictureList *list);
    void (*touched)(struct PictureList *list, s32 slot, BOOL again);
    BOOL (*isBuiltIn)(struct PictureList *list, s32 slot);              /* 2C */
    void *owner;                                /* 30: given to the functions; NULL the list itself */
    u16 rows, columns, width, height;           /* 34 */
    u16 scroll;                                 /* 3C */
    u16 section;                                /* 3E: the one to show first */
    u16 sectionCount;                           /* 40 */
    u16 cursorGap;                              /* 42: the cursor's frame lies so far round the picture */
    u8 canAdd;                                  /* 44: a new picture may be drawn */
} PictureListSetup;                             /* 48 */

/* What listens to the buttons. */
typedef struct KeyListener {
    struct KeyListener *next, *prev;
    u16 pressed;                                /* 8 */
    u16 held;                                   /* A */
    u16 fC;
    u16 mask;                                   /* E: the buttons it wants */
} KeyListener;                                  /* 10 */
typedef struct { s32 state, count, limit, f0C; } KeyRepeat;             /* 10 */

/* The question what to do with a picture: edit, erase, or make it the one the others see. */
typedef struct {
    s32 id;                                     /* 00 */
    s32 x, y;                                   /* 04 */
    Sprite *text;                               /* 0C */
    Sprite *frame;                              /* 10 */
    s8 side;                                    /* 14: it comes in from the right 1 or the left -1 */
    u16 width;                                  /* 16: half the box */
} PictureMenuRow;                               /* 18 */
typedef struct {
    KeyListener keys;                           /* 00 */
    s32 f10;
    KeyRepeat up;                               /* 14 */
    KeyRepeat down;                             /* 24 */
    s32 state;                                  /* 34: 0 closed, 1 open, 2 comes in, 3 goes out */
    s32 nextState;                              /* 38 */
    PictureMenuRow rows[3];                     /* 3C */
    fx32 slide;                                 /* 84 */
    u8 done;                                    /* 88 */
    Sprite *arrow;                              /* 8C */
    s32 chosen;                                 /* 90: row */
    s32 count;                                  /* 94 */
    Sprite *picture;                            /* 98 */
    Sprite *pictureFrame;                       /* 9C */
    s32 pictureX, pictureY;                     /* A0 */
    u8 cancelled;                               /* A8 */
} PictureMenu;                                  /* AC */
#define PICTURE_EDIT 1
#define PICTURE_ERASE 2
#define PICTURE_FAVOURITE 3

/* The dialog with YES and NO. */
typedef struct {
    u8 pad00[0x24];
    s32 state;                                  /* 24: 0 closed, 1 open */
    u8 pad28[4];
    s32 answer;                                 /* 2C: 1 YES */
    u8 pad30[0x1C];
} YesNo;                                        /* 4C */

/* The screen where saved data is deleted. */
typedef struct { u8 pad00[0x5C]; u8 asking; u8 pad5D[0xBB]; } SaveManager;      /* 118 */

typedef struct { u16 *chars; } Message;

/* One vehicle of the player. */
typedef struct Vehicle {
    s16 colour[3];                              /* 00: red, green, blue, 0 to 1000 */
    s32 upgrade;                                /* 08 */
    u8 pad0C[0x94];
} Vehicle;                                      /* A0 */
typedef struct {
    u8 pad000[0xC];
    Vehicle vehicles[3];                        /* 00C: car, hovercraft, plane */
    u8 pad1EC[4];
    u8 character;                               /* 1F0 */
    u16 billboard;                              /* 1F2: slot of the picture, FFFF none */
    u16 icon;                                   /* 1F4 */
} PlayerProfile;

/* The base of the menus with a scene on the upper screen. */
struct FrontMenu {
    virtual void destroy();                     /* +00 */
    virtual void free();                        /* +04 */
    virtual void open();                        /* +08 */
    virtual void update();                      /* +0C */
    virtual void close();                       /* +10 */
    virtual void onVBlank();                    /* +14 */
    virtual void onVCount();                    /* +18 */
    virtual void onHBlank();                    /* +1C */
    virtual void setScreens();                  /* +20 */
    virtual void start();                       /* +24 */
    virtual void fadeIn();                      /* +28 */
    virtual void slideIn();                     /* +2C */
    virtual void run();                         /* +30 */
    virtual void draw();                        /* +34 */
    virtual void slideOut();                    /* +38 */
    virtual void fadeOut();                     /* +3C */
    virtual void startMode();                   /* +40 */
    virtual void modeIn();                      /* +44 */
    virtual void modeOut();                     /* +48: ends the mode, then the next one starts */
    u8 pad004[0x1A];
    s16 fadeSpeed;                              /* 01E */
    u8 pad020[0x14];
    WishLabel *title;                           /* 034 */
    WishLabel *title2;                          /* 038 */
    u8 objects[0x2A0];                          /* 03C */
    u16 pressed;                                /* 2DC */
    u8 pad2DE[0x72];
    s32 nextScreen;                             /* 350 */
    MenuState state;                            /* 354 */
    u8 pad35C[8];
    s32 firstFrame;                             /* 364: of the state */
    fx32 slide;                                 /* 368: how far the things of the page are out */
    fx32 slideTarget;                           /* 36C */
    WishObject *backButton;                     /* 370 */
    u8 pad374[0x50];
};                                              /* 3C4 */

typedef struct { u8 f0[0xA0]; } SceneAbove;     /* the scene of the upper screen */

/* The modes of the shop. */
#define MODE_PAGES 5
#define MODE_NAME 6
#define MODE_PAINT 7
#define MODE_BILLBOARD 8
#define MODE_SOUND 9
#define MODE_UNLOCK 10
#define MODE_ICON 20
#define MODE_ICON_LIST 21
#define MODE_BILLBOARD_LIST 22

/* The pages with a list. The car's seven are followed by the hovercraft's and the plane's. */
#define PAGE_ROOT 0
#define PAGE_VEHICLES 1
#define PAGE_CAR 2
#define PAGE_HOVERCRAFT 9
#define PAGE_PLANE 16
#define PAGE_BUY 0x17
#define PAGE_TOO_POOR 0x18
#define PAGE_PERSONALISE 0x19
#define PAGE_SOUNDS 0x1A

/* Who stands beside the list. */
#define SHOW_GENIE 1
#define SHOW_CAR 2
#define SHOW_HOVERCRAFT 3
#define SHOW_PLANE 4

#define NO_ITEM 0xFF
#define NO_SLOT -1
#define NO_PICTURE 0xFFFF

/* The steps of the two lists of pictures. */
#define LIST_CHOOSE 1
#define LIST_MENU 3                             /* what to do with the picture */
#define LIST_LEAVE 4                            /* leave the drawing without saving it? */
#define LIST_FULL 5                             /* the card is full: look after the saved data? */
#define LIST_MANAGE 6
#define LIST_SAVE 7
#define LIST_SAVING 8
#define LIST_DELETE 9
#define LIST_DELETING 10
#define LIST_COPY 11
#define LIST_COPYING 12
#define LIST_NO_ROOM 13

struct WishShop : FrontMenu {
    s32 step;                                   /* 3C4: of the mode */
    u8 modeStarted;                             /* 3C8 */
    s32 mode;                                   /* 3CC */
    s32 nextMode;                               /* 3D0 */
    s32 f3D4;
    MenuState modeUpdate;                       /* 3D8 */
    MenuState modeEnd;                          /* 3E0 */
    u8 darken;                                  /* 3E8: the change of mode goes through black */
    Backdrop backMain;                          /* 3EC */
    Backdrop backSub;                           /* 408 */
    SceneAbove scene;                           /* 424 */
    u8 itemCount;                               /* 4C4 */
    WishModel *genie;                           /* 4C8 */
    WishModel *car;                             /* 4CC */
    WishModel *hovercraft;                      /* 4D0 */
    WishModel *plane;                           /* 4D4 */
    s32 wait;                                   /* 4D8 */
    s32 shown;                                  /* 4DC: SHOW_... */
    s32 wanted;                                 /* 4E0 */
    WishLabel *labels[5];                       /* 4E4 */
    WishLabel *extras[5];                       /* 4F8 */
    s32 page;                                   /* 50C */
    s32 nextPage;                               /* 510 */
    s32 lastPage;                               /* 514 */
    u8 chosen;                                  /* 518 */
    u8 cursor;                                  /* 519 */
    u8 lastChosen;                              /* 51A */
    u16 offset;                                 /* 51C: how far the rows are out, in dots */
    u8 fromRight;                               /* 51E */
    s32 help;                                   /* 520: message */
    u16 price;                                  /* 524 */
    u8 opened;                                  /* 526: a page has been open */
    Sprite *arrowLeft;                          /* 528 */
    Sprite *arrowRight;                         /* 52C */
    u8 pad530[0xC];
    s16 *colour;                                /* 53C: of the vehicle being painted */
    s32 f540;
    Sprite *bars[3];                            /* 544 */
    Sprite *sliders[3];                         /* 550 */
    s32 lastX[3];                               /* 55C */
    Sprite *okButton;                           /* 568 */
    Sprite *resetButton;                        /* 56C */
    s8 dragged;                                 /* 570: slider under the pen, -1 none */
    s16 startX[3];                              /* 572 */
    s32 drawing;                                /* 578 */
    s32 listStep;                               /* 57C: LIST_... */
    void *image;                                /* 580: drawn and not saved yet */
    s32 slot;                                   /* 584: where the picture is saved */
    s32 copiedSlot;                             /* 588 */
    s32 listScroll;                             /* 58C */
    WishLabel *yesLabel;                        /* 590 */
    WishLabel *noLabel;                         /* 594 */
    WishLabel *question;                        /* 598 */
    DrawingBoard *board;                        /* 59C */
    void *task;                                 /* 5A0: the deletion that runs */
    PictureList *list;                          /* 5A4 */
    SaveManager *manager;                       /* 5A8 */
    PictureMenu *menu;                          /* 5AC */
    YesNo *dialog;                              /* 5B0 */
    s32 soundStep;                              /* 5B4 */
    SoundRecorder *recorder;                    /* 5B8 */
    void *wave;                                 /* 5BC */
    Sprite *savingPicture;                      /* 5C0 */
    Sprite *savingText;                         /* 5C4 */
    UnlockList *unlocks;                        /* 5C8 */

    /* the functions of these names as members, for the constants that point at them */
    void namePageControl();
    void namePageLeave();
    void wishBillboardDrawEnd();
    void wishBillboardDrawUpdate();
    void wishBillboardListEnd();
    void wishBillboardListUpdate();
    void wishIconDrawEnd();
    void wishIconDrawUpdate();
    void wishIconListEnd();
    void wishIconListUpdate();
    void wishPaintEnd();
    void wishPaintUpdate();
    void wishShopEndPages();
    void wishShopUpdatePages();
    void wishSoundEnd();
    void wishSoundUpdate();
    void wishUnlockEnd();
    void wishUnlockUpdate();
};                                              /* 5CC */

/* A picture on the card: 12 bytes, then its size and place, then the picture. */
typedef struct { u8 f0[4]; u16 pixels; } SavedPicture;
typedef struct { u32 f0, f4, f8; u8 f0C[0x14]; } CardFile;              /* 20 */
typedef struct { u32 f0, f4; u32 count; CardFile *files; } CardList;

extern "C" {
extern PlayerProfile gameOptions;                /* what the player has chosen */
extern u8 gameProgress[];                         /* what the player has reached */
extern u8 gSavingSign[];                         /* the sign that the game is saving */
extern s32 gLevel;                          /* the screen that runs */
extern void *gSprites;                        /* the sprites */
extern void *gObjects;                        /* the objects of the menus */
extern void *gScene;                        /* the menu */
extern Backdrop *gMainBack;                    /* backdrop of the lower screen */
extern Backdrop *gSubBack;                    /* and of the upper */

/* what the menus share */
void gameSceneSetFadeStep(void *menu, s32 music);
void gameSceneFadeInSub(void *menu, s32 a);
void gameSceneFadeOutSub(void *menu, s32 a);
void gameSceneFade(void *menu);
BOOL gameSceneIsFading(void *menu);
BOOL gameSceneIsWiping(void *menu);
void gameSceneMoveWipe(void *menu);
void gameSceneStartWipe(void *menu, s32 a, s32 b, s32 c, s32 d);
void menuPageDestroyBase(void *menu);
void menuPageStart(void *menu);
void menuPageSetState(void *menu, MenuState then);
void menuPageSlideIn(void *menu);
void menuPageSlideOut(void *menu);
void menuPagesSetPage(void *menu, MenuState update, MenuState end);
void menuPagesPageIn(void *menu);
void menuPagesControl(void *menu);
void menuPagesSlideOut(void *menu);
void menuPagesPageOut(void *menu);
void menuPagesTurn(void *menu);                 /* changes to the next mode */
void menuPageAddBack(void *menu, s32 kind);       /* makes the button that leads back */
BOOL menuPageGetTouch(void *menu, s32 *x, s32 *y);
BOOL menuPageIsBack(void *menu, s32 x, s32 y);   /* the button back or B */
void menuPageSetScene(void *menu, SceneAbove *scene);
WishLabel *menuPageAddLabel(void *menu, fx32 x, fx32 y, u16 *text, s32 font, s32 a, s32 b);
void menuLabelPointerRelease(WishLabel **p);              /* these three destroy and clear the pointer */
void menuPlatePointerRelease(WishLabel **p);
void spriteRemoveIn(Sprite **p);
void menuIconPointerRelease(WishObject **p);
void *sceneMakerInit(void *maker, const void *description);
void *sceneMakerDestroy(void *maker);

/* backdrops and the scene above */
void *mainSceneInit(SceneAbove *self);
void *mainSceneDestroy(SceneAbove *self);
void *bgSetInit(Backdrop *self);
void *bgSetDestroy(Backdrop *self);
void bgSetLoadNumber(Backdrop *self, s32 file, s32 screen);
void bgSetScroll(Backdrop *self, s32 x, s32 y);
void bgSetFlush(Backdrop *self);
void vramEnd(void);
void vramInit(void);
void vramSetBanks(s32 use, s32 banks);
void vramMakeHeap(s32 use, s32 a);
void objSetPriority(s32 on);
void objListsInit(s32 a);

/* objects, sprites and texts */
void *objectListMakeOwn(void *objects, s32 kind, s32 flags, fx32 x, fx32 y, fx32 z);
void objectKill(void *object);
void placedSetPos(void *self, fx32 x, fx32 y, fx32 z);
void placedSetRot(void *self, fx32 x, fx32 y, fx32 z);
void showItemSetText(WishModel *self, s32 talks);
void menuButtonSetProgress(WishLabel *self, fx32 *slide);
void slideSet(Vec *v, fx32 x, fx32 y, fx32 z);
void menuLabelSetText(WishLabel *self, const u16 *text, s32 font, s32 screen);
Sprite *spriteListAddAt(void *sprites, s32 frame, s32 palette, s32 x, s32 y, s32 screen);
Sprite *spriteListAddTextAt(void *sprites, const u16 *text, s32 font, s32 x, s32 y, s32 screen);
Sprite *spriteListAddFile(void *sprites, void *image, s32 palette, s32 x, s32 y, s32 screen);
Sprite *spriteListAdd(void *sprites, s32 frame, s32 palette, s32 screen);
void spriteSetFlags(Sprite *self, s32 flags);
void spriteSetPriority(Sprite *self, s32 on);
void spriteSetSize(Sprite *self, fx32 scaleX, fx32 scaleY, s32 turn);
void spritePlay(Sprite *self, fx32 step);    /* steps the animation */
u16 *textGet(s32 id, s32 quiet);          /* a message of the game */
s32 textWidth(const u16 *text, s32 font);   /* its width */
void textCopy(const u16 *from, u16 *to);
void textAppend(const u16 *add, u16 *to, s32 size);
void textFromNumber(s32 number, u16 *text);
void *spriteFileMake(s32 width, s32 height, s32 a, u8 **pixels);         /* a picture to be filled */
void imageMakeTiles(void *pixels, s32 width, s32 height, void **image);

/* memory, sound, touch */
void *objectNew(u32 size);
void *objectNewTagged(u32 size, s32 heap);
void *heapAlloc(u32 size, s32 heap);
void heapFree(void *p);
void objectFree(void *p);
s32 soundPlaySimple(s16 id, fx32 volume, s32 group, s32 pan);
void musicStop(s32 frames);
BOOL musicIsOver(void);
void soundMenuMove(void);                       /* the sounds of the menus: the cursor moves */
void soundMenuChoose(void);                       /* chosen */
void soundMenuBack(void);                       /* back */
void soundMenuDenied(void);                       /* not allowed */
void soundMenuOpen(void);
BOOL touchIsDown(void);                       /* the pen is down */
BOOL touchIsPressed(void);                       /* it has just come down */
BOOL isNearMiddle(s32 px, s32 py, s32 x, s32 y, s32 w, s32 h);

/* the money at the top of the screen, saved game, card */
BOOL hudExists(void);
void hudCreate(void);
void hudRemove(void);
void hudUpdate(void);
BOOL hudGet(void);
void hudSend(s32 number, s32 what, s32 value);
void hudAdd(s32 number, s32 a, s32 b, s32 c, s32 d, s32 e, s32 f, s32 g);
s32 progressGetWizpigAmulet(void *save);                  /* how far the game has been set up: 4 all */
void progressSetWizpigAmulet(void *save, s32 value);
BOOL progressIsUnlocked(void *save, s32 bits);
void progressSpendCoins(void *save, s32 price);
s32 progressGetCoins(void *save);                  /* the coins */
void gameSetNextScene(s32 screen);
void saveGame(void);                       /* saves the game */
BOOL saveIsBusy(void);                       /* the card is busy */
BOOL saveCommon(void);
void saveDoLater(void);
void saveGameLater(void);
void savingSignSetPos(void *sign, s32 x, s32 y);
void savingSignUpdate(void *sign, s32 screen);
s32 saveBeginFile(s32 kind, void *data, u32 size, u16 slot, s32 a);     /* writes; the slot, or -1 */
void *saveReadFile(s32 kind, s32 slot);                                /* reads */
void *saveFileRead(s32 kind, s32 slot, u32 *size);                     /* the same with the size */
void *saveDataGetFile(void *data);                                        /* the block behind it */
CardList *savesGetDir(s32 kind);
s32 saveDirFind(CardList *list, s32 slot);
void saveDirFree(CardList *list);
void *savesDelete(CardFile *file);            /* deletes */
BOOL savesStepDelete(void **task);
s32 saveChipGetState(void);

/* drawing board, lists of pictures, dialogs */
void iconPainterSetUp(DrawingBoard *self, s32 kind, s32 palette);
void iconPainterFinish(DrawingBoard *self);
BOOL iconPainterIsChanged(DrawingBoard *self);         /* something is drawn */
void iconPainterGetPixels(DrawingBoard *self, void *pixels, u32 size);
void iconPainterGetPicture(DrawingBoard *self, void *pixels, u32 size);
void iconPainterSetPixels(DrawingBoard *self, void *pixels, u32 size, s32 a);
void iconPainterSetPicture(DrawingBoard *self, void *pixels, u32 size, s32 a);
void *itemGridInitEmpty(PictureList *self);
void *itemGridInit(PictureList *self, PictureListSetup *setup);
void *itemGridDestroy(PictureList *self);
void itemGridSetup(PictureList *self, PictureListSetup *setup);
void itemGridClose(PictureList *self);          /* away with it */
void itemGridOpen(PictureList *self);          /* back again */
void itemGridSetMarked(PictureList *self, u16 *slots, s32 count);
BOOL itemGridIsSelectedMarked(PictureList *self);
s32 itemGridGetTabCount(PictureList *self, s32 section);                      /* the number of pictures */
BOOL itemGridIsClosed(PictureList *self);          /* it is away */
BOOL itemGridIsReady(PictureList *self);
void itemGridReload(PictureList *self);          /* reads the pictures again */
void saveReadLetters1(u16 *slots, s32 *count);
void saveReadLetters6(u16 *slots, s32 *count);
void *yesNoInit(YesNo *self);
void *yesNoDestroy(YesNo *self);
BOOL yesNoUpdate(YesNo *self);
void yesNoAnswerNo(YesNo *self);
void yesNoSetQuestion(YesNo *self, const u16 *text);
void yesNoMakeSingle(YesNo *self);                /* only OK */
void yesNoClose(YesNo *self);                /* closes it with NO */
void *savedViewerInit(SaveManager *self, s32 a, s32 b, fx32 *slide);
void *savedViewerDestroy(SaveManager *self);
void savedViewerUpdate(SaveManager *self, s32 x, s32 y);
BOOL savedViewerIsBusy(SaveManager *self);
void savedViewerSetAsking(SaveManager *self, s32 a);

/* the shop's own */
void wishShopUpdateModels(WishShop *self);
void wishShopRebuildPage(WishShop *self);
void wishShopControl(WishShop *self, s32 x, s32 y);
fx32 wishLabelX(WishLabel *label);
fx32 wishLabelY(WishLabel *label);
void wishShopBuildPage(WishShop *self);
void wishShopChoose(WishShop *self);
s32 wishShopVehiclePage(WishShop *self, s32 page);
void wishShopSetHelp(WishShop *self, s32 page, s32 item);
void wishShopPlaceRows(WishShop *self, s32 in);
void wishShopClearPage(WishShop *self);
void wishSoundStart(WishShop *self);
void wishIconDrawStart(WishShop *self);
void wishListSay(WishShop *self);
void wishListReset(WishShop *self);
void wishIconSetChosen(PictureList *list, s32 slot);
void wishIconListStart(WishShop *self);
void wishUnlockStart(WishShop *self);
void wishBillboardDrawStart(WishShop *self);
void wishBillboardSetChosen(PictureList *list, s32 slot);
void wishBillboardListStart(WishShop *self);
void wishPaintStart(WishShop *self);
PictureMenu *pictureMenuInit(PictureMenu *self, u32 choices, void *image, s32 kind);
PictureMenu *pictureMenuDestroy(PictureMenu *self);
BOOL pictureMenuUpdate(PictureMenu *self, s32 x, s32 y);
void pictureMenuCancel(PictureMenu *self);
s32 pictureMenuAnswer(PictureMenu *self);
}

/* The page that comes when the mode changes back to the lists. */
static inline void wishShopSetPage(WishShop *self, s32 page)
{
    self->page = page;
    self->nextPage = self->page;
}

/* Asks for the mode that follows; darken: the change goes through black. */
static inline void wishShopSetNextMode(WishShop *self, s32 mode, u8 darken)
{
    self->darken = darken;
    self->nextMode = mode;
}

/* The question that a list of pictures asks: opened, answered with the button back, closed. */
static inline void wishDialogOpen(WishShop *self, s32 text)
{
    YesNo *dialog = (YesNo *) objectNewTagged(sizeof(YesNo), 0x2E);
    if (dialog)
        dialog = (YesNo *) yesNoInit(dialog);
    self->dialog = dialog;
    yesNoSetQuestion(self->dialog, textGet(text, 0));
}

static inline void wishDialogTryBack(WishShop *self, s32 x, s32 y)
{
    if (menuPageIsBack(self, x, y) && self->dialog->state == 1) {
        yesNoClose(self->dialog);
        soundMenuBack();
    }
}

static inline void wishDialogDelete(WishShop *self)
{
    YesNo *dialog = self->dialog;
    if (dialog) {
        yesNoDestroy(dialog);
        objectFree(dialog);
    }
    self->dialog = NULL;
}

static inline void wishManagerDelete(WishShop *self)
{
    SaveManager *manager = self->manager;
    if (manager) {
        savedViewerDestroy(manager);
        objectFree(manager);
    }
    self->manager = NULL;
}

static inline void wishListDelete(WishShop *self)
{
    PictureList *list = self->list;
    if (list) {
        itemGridDestroy(list);
        objectFree(list);
    }
    self->list = NULL;
}

static inline void wishPictureMenuDelete(WishShop *self)
{
    PictureMenu *menu = self->menu;
    if (menu) {
        pictureMenuDestroy(menu);
        objectFree(menu);
    }
    self->menu = NULL;
}

static inline void wishImageFree(WishShop *self)
{
    if (self->image) {
        heapFree(self->image);
        self->image = NULL;
    }
}

/* "Saving. Do not power off!" with the turning picture beside it. */
static inline void wishSavingShow(WishShop *self)
{
    s32 width = textWidth(textGet(0xCC7, 0), 2);
    self->savingText = spriteListAddTextAt(gSprites, textGet(0xCC7, 0), 2, 0xE0 - width, 0xAE, 1);
    self->savingPicture = spriteListAddAt(gSprites, 0xD60, 0xD61, 0xF6, 0xB6, 1);
}

static inline void wishSavingHide(WishShop *self)
{
    self->savingPicture->destroy();
    self->savingPicture = NULL;
    self->savingText->destroy();
    self->savingText = NULL;
}

static inline BOOL wishLabelTouched(WishLabel *label, s32 x, s32 y)
{
    return isNearMiddle(x, y, label->pos.x >> 12, label->pos.y >> 12, 0x10, 0xC);
}

#endif
