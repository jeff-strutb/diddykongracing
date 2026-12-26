/* frontpages.h: the front menu as its choices see it: sheets of up to five icons in a ring, of which a choice leads to
   another sheet, to one of the pages of frontmenu.h, or to another mode of the game. The object is the FrontMenu of
   frontmenu.h; here are the fields that belong to the sheets. */
#ifndef DS_FRONTPAGES_H
#define DS_FRONTPAGES_H
#include "ds.h"
#include "nitro.h"
#include "frontmenu.h"

/* The sheets, in the order of the table. */
enum {
    SHEET_GAMES,                    /* the three saved games */
    SHEET_MAIN,                     /* single player, multiplayer, options */
    SHEET_SINGLE,                   /* adventure, single race, adventure 2, wish race */
    SHEET_RACE,                     /* single race, coin challenge, and both mirrored */
    SHEET_MULTI,                    /* multi-card, single-card, Nintendo WFC */
    SHEET_JOIN,                     /* join a game, create one */
    SHEET_CREATE,                   /* the kind of multi-card game */
    SHEET_DOWNLOAD,                 /* the kind of single-card game */
    SHEET_OPTIONS,                  /* manage the card, settings, multiplayer options */
    SHEET_CARD,                     /* saved data, erase, share */
    SHEET_COUNT
};
#define SHEET_ICONS 5
#define SHEET_NONE -1

typedef struct {
    u8 count;                       /* 0: icons */
    s8 first;                       /* 1: the icon the cursor starts on */
    s32 back;                       /* 4: the sheet before it */
    s32 next[SHEET_ICONS];          /* 8: where each icon leads, -1 out of the sheets */
    s16 titles[SHEET_ICONS];        /* 1C: texts */
    s32 icons[SHEET_ICONS];         /* 28: see frontMenuMakeIcon */
    s32 badges[SHEET_ICONS];        /* 3C: a sign behind the title: 0 none, 1 one card, 2 several */
    s16 helps[SHEET_ICONS];         /* 50: texts */
} FrontSheet;                       /* 0x5C */
extern "C" extern const FrontSheet frontSheets[SHEET_COUNT];

/* The pages of MenuPages.page. */
enum { PAGE_SHEETS = 0, PAGE_SETTINGS = 1, PAGE_RACE_OPTIONS = 4, PAGE_MANAGE = 0xF, PAGE_FILES = 0x10, PAGE_SHARE = 0x11 };

/* While the page is the sheets, MenuPages.cursor counts the steps of a change of sheet. */
enum { STEP_MAKE, STEP_FADE_IN, STEP_CHOOSE, STEP_FADE_OUT };

/* The screens that a choice opens (MenuPage.next). */
enum {
    SCREEN_WIRELESS = 0xA, SCREEN_DOWNLOAD = 0xB, SCREEN_WFC = 0xD, SCREEN_CHARACTERS = 0xE,
    SCREEN_WORLD_FIRST = 0x79, SCREEN_WORLD_SEA, SCREEN_WORLD_3, SCREEN_WORLD_4, SCREEN_HUB = 0x7E
};

typedef struct { u8 f0[0x14]; } SaveRecord;
typedef struct {
    u8 pad0[0xC];
    SaveRecord records[3][8];       /* C, AC, 14C */
    u8 pad1EC[0x20];
} FrontSave;                        /* 0x20C */

/* vtFrontMenu, size 0x106C */
struct FrontPages : MenuPages {
    u8 view[0x128];                 /* 3EC: the scene that both screens show together */
    void *glass;                    /* 514: what stands before the scene while a page is open */
    u8 pad518[4];
    MenuLabel *title;               /* 51C: of the chosen icon */
    MenuLabel *help;                /* 520 */
    u8 pad524[4];
    s32 sheet;                      /* 528 */
    s32 nextSheet;                  /* 52C */
    s32 chosen;                     /* 530 */
    void *figure;                   /* 534: the one who stands on the screen */
    u8 unused538;                   /* 538: put to 0, never read */
    u8 pad539[3];
    s32 sound;                      /* 53C */
    u8 iconCount;                   /* 540 */
    u8 pad541[3];
    fx32 light;                     /* 544: of the scene, dark while a page is open */
    fx32 lightWanted;               /* 548 */
    u8 leaving;                     /* 54C: a choice was made and is being carried out */
    u8 wasLeaving;                  /* 54D: so it was in the last frame */
    u8 pad54E[2];
    Sprite *badge;                  /* 550 */
    u8 pad554[4];
    MenuIcon *icons[SHEET_ICONS];   /* 558 */
    MenuIcon *ring;                 /* 56C: round the icon the cursor is on */
    s32 at;                         /* 570: that icon */
    fx32 alpha;                     /* 574: of the icons */
    s32 iconsMade;                  /* 578 */
    s32 iconWait;                   /* 57C */
    u8 pad580[0x148];
    FrontSave saves[3];             /* 6C8 */
    u8 padCEC[0x380];
};
#endif
