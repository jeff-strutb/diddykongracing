/* menu.h: what the menu screens share: the texts and textures they show, the elements a screen is
 * described by, the menu's state and its input.
 * The adventure's progress (balloons, keys, flags) is GameState in gamestate.h.
 */
#ifndef MENU_H
#define MENU_H

#include "game.h"
#include "gamestate.h"

/* menu numbers, as gMenuId and menuOpen have them */
#define MENU_TITLE 0
#define MENU_LOGOS 1
#define MENU_CHARACTER_SELECT 3
#define MENU_MAGIC_CODES 10
#define MENU_MAGIC_CODES_LIST 11
#define MENU_OPTIONS 12
#define MENU_AUDIO_OPTIONS 13
#define MENU_SAVE_OPTIONS 14
#define MENU_PAK_CHECK 26
#define MENU_CUTSCENE 23
#define MENU_NETWORK 30                 /* the port's own: the network game (netmenu.c) */
#define MENU_STORY 31                   /* and the film a new game begins with (story.c) */

#define MENU_TEXTURES 128
#define TEXT_CENTRE -32768              /* as an x or y: in the middle of the window */

/* sound numbers of the menus (soundPlay) */
#define SOUND_MOVE 235
#define SOUND_SELECT 239
#define SOUND_BACK 577
#define SOUND_WHOOSH 22

#define BUTTONS_ACCEPT (CONT_A | CONT_START)

/* what an element is */
#define ELEMENT_TEXT 0
#define ELEMENT_TIME 1                  /* a race time, content.time */
#define ELEMENT_NUMBER 2
#define ELEMENT_TEXTURE 3
#define ELEMENT_SCALED_TEXTURE 4
#define ELEMENT_SPRITE 5                /* a sprite or model of gMenuSprites */
#define ELEMENT_BORDER 6                /* a frame of filled rectangles */
#define ELEMENT_PANEL 7                 /* a bevelled panel, textured or plain */

/* One thing on a screen, and how it moves in and out. The list ends with content 0.
   Of the content the cartridge's lists have only pointers; a sprite's number is put there by the code */
typedef struct MenuElement {
    s16 fromX, fromY;           /* where it comes from */
    s16 x, y;                   /* where it stays */
    s16 toX, toY;               /* where it goes */
    u8 r, g, b;
    u8 a;                       /* text: how much of the colour; sprite: gMenuSpriteA */
    u8 opacity;
    u8 font;                    /* sprite: the frame */
    u8 align;                   /* text: flags of fontDrawAt; number: NUMBER_ flags */
    u8 type;
    union {
        char *text;
        u16 *time;
        s32 *number;
        struct MenuTexture *texture;
        s32 sprite;
        void *any;
    } content;
    s16 typeValue1;                /* text: background r; texture: scale x; sprite: roll; panel: width */
    s16 typeValue2;                /* background g; scale y; pitch; height */
    s16 typeValue3;                /* background b; yaw; panel: border width */
    s16 typeValue4;                /* background a; sprite: scale; panel: border height */
} MenuElement;

/* A texture and where it is drawn from its place; lists end with texture 0 */
typedef struct MenuTexture {
    Texture *texture;
    s16 x;
    s16 y;
} MenuTexture;

/* A sprite or model of a menu: 32 bytes; menuSpriteDraw draws one by its number */
typedef struct MenuSprite {
    Transform trans;            /* 0x00  flags: the number of its picture in gMenuTextures */
    s16 frame;                  /* 0x18 */
    s8 random1;                  /* 0x1A  three random numbers */
    s8 random2;                  /* 0x1B */
    s8 random3;                  /* 0x1C */
    s8 animFrame;                  /* 0x1D  a model's frame of animation */
    s8 spr_1E[2];               /* 0x1E */
} MenuSprite;

/* A line of a menu to choose from; the list ends with text 0 */
typedef struct MenuLine {
    s16 x, y;
    u8 r, g, b, a;
    u8 opacity;
    u8 font;
    s16 align;
    char *text;
} MenuLine;

/* A bevelled panel: 20 vertices and 10 triangles in each of two buffers */
typedef struct MenuPanel {
    Vertex *vertices[2];
    Triangle *triangles[2];
    Texture *texture[2];
    s32 drawn[2];               /* it was drawn when it was made */
} MenuPanel;

/* All that menupanel.c keeps of its panels (menuPanelsExchange) */
typedef struct PanelSet {
    MenuPanel *panels;
    Vertex *vertices[2];
    Triangle *triangles[2];
    s32 buffer, count, most;
    s32 repeatU, repeatV;
} PanelSet;

/* the menus for a player who has touch (menuGrown, menuTouchText): so much larger is what he taps, and so far
 * apart are the middles of two lines, in the picture's 240 */
#define TOUCH_GROWS 1.5f
#define TOUCH_STEP 26
#define TOUCH_QUESTION 118              /* the height of a question with its two answers */

/* A line of text in a text window, as textWindowAdd returns it */
typedef struct WindowText {
    u8 order;                   /* drawn from the lowest; 255: free */
    u32 serial;                 /* no other line of the run has it: gxKey */
    const char *text;
    s16 x, y;
    s16 movedX, movedY;
    u8 r, g, b, a;              /* a: how much of the colour */
    u8 backR, backG, backB, backA;
    u8 opacity;
    u8 font;
    u16 windowFlags;
    f32 size;                   /* fontSetSize's, as it was added */
    struct WindowText *next;
} WindowText;

/* What the save options screen lists: a save file, a file on a controller pak, or a place for one */
#define SAVE_GAME 1                     /* an adventure in the cartridge */
#define SAVE_TIMES 2                    /* the record times in the cartridge */
#define SAVE_PAK_GAME 3
#define SAVE_PAK_TIMES 4
#define SAVE_PAK_GHOSTS 5
#define SAVE_PAK_OTHER 6                /* another game's file */
#define SAVE_ERASE 7                    /* the waste bin */
#define SAVE_PAK_FREE 8
#define SAVE_GHOSTS 9
#define SAVE_BONUSES 10                 /* what the magic codes and the adventure have opened */

typedef struct SaveEntry {
    u8 type;
    u8 inUse;
    u8 balloons;
    u8 second;                  /* of the second adventure */
    s16 name;                   /* the player's name, 5 bits a letter */
    u8 slot;                    /* which save file, or which controller */
    u8 file;                    /* its number on the pak */
    char *text;
    s32 size;
} SaveEntry;

/* PACK_MENU_TEXT, n: a language as menuLanguage gives it: every text by its number, NULL for one the
 * language has not. The menus' lists point at them; nothing writes to them */
typedef struct MenuTexts {
    s32 count;
    char **text;
} MenuTexts;

/* PACK_TEXTBOX, n: a text of the cartridge's index, each language's 85 after the one before's. A message's
 * bytes with one BYTE_END (2) more behind them, or a file of subtitles; both are bytes only, as the
 * cartridge has them */
typedef struct TextboxFile {
    s32 subtitles;              /* 1: subtitles, 0: a message */
    s32 size;
    u8 *data;
} TextboxFile;

/* PACK_PICTURE_LIST, 0: the kind and number of each picture of the menus (menuassets.c), without the
 * cartridge's -1 at the end */
typedef struct PictureList {
    s32 count;
    s16 *pictures;
} PictureList;

extern char **gMenuText;                /* 0x800DF4A0  every text in the chosen language */
extern Texture *gMenuTextures[MENU_TEXTURES]; /* 0x80126550  by number; 0 when not loaded */
extern MenuSprite *gMenuSprites;        /* 0x800DF75C */
extern GameState *gMenuSaves[4];        /* 0x80126530  the three save files, then one to load a pak's into */

extern Gfx *gMenuDlist;                 /* 0x801263A0 */
extern Mtx *gMenuMtx;                   /* 0x801263A8 */
extern Vertex *gMenuVertices;           /* 0x801263AC */
extern Triangle *gMenuTriangles;        /* 0x801263B0 */

extern s32 gMenuId;                     /* 0x800DF470 */
extern s32 gMenuDelay;                  /* 0x800DF47C  0: stays; above: goes on; below: goes back */
extern s32 gMenuBlink;                  /* 0x801263BC  0 to 63, makes the chosen line glow */
extern s32 gMenuIgnoreInput;            /* 0x801263C4 */
extern s32 gMenuStage;                  /* 0x801263E0  each screen's own */
extern s32 gMenuCounter;                /* 0x801263D8  each screen's own */
extern s16 gMenuCursor;                 /* 0x80126C46 */
extern s32 gMenuControllers;            /* 0x800DF4BC  how many are listened to */
extern s8 gMenuStickX[4];               /* 0x8012645C  -1, 0 or 1 when the stick moves the cursor */
extern s8 gMenuStickY[4];               /* 0x80126464  1: up */
extern u64 gMenuSettings;               /* 0x80126448  options and progress kept in the cartridge */
#define SETTING_BONUSES 0xFFFFF0ULL
#define SETTING_SUBTITLES 0x2000000ULL
#define SETTING_ADVENTURE_ONE 1ULL      /* the first adventure is won: the second is open, and Taj */
#define SETTING_ADVENTURE_TWO 0x4000000ULL      /* the second is won too, which the cartridge does not keep: Wizpig is open */
#define SETTING_BONUS_TRACK 0x8000000ULL        /* the first of the DS cartridge's tracks is open (bonustracks.c); the next bits the others */
#define SETTING_BONUS_TRACKS (SETTING_BONUS_TRACK * 15)

extern u8 gMenuSpriteR;                 /* 0x800DF4A4  the colour menuSpriteDraw draws with */
extern u8 gMenuSpriteG;                 /* 0x800DF4A8 */
extern u8 gMenuSpriteB;                 /* 0x800DF4AC */
extern u8 gMenuSpriteA;                 /* 0x800DF4B0 */
extern s32 gMenuSpriteOpacity;          /* 0x800DF764 */

/* the transitions every menu uses: to black in 18 ticks, and from black */
extern Transition gFadeMenuOut[1];
extern Transition gFadeMenuIn[1];

/* Before a thing of a menu that moves or changes colour, so that the pictures between two ticks blend it:
 * n tells the things of one screen apart. The serial changes when a screen opens or its elements start
 * anew: what was elsewhere the tick before is not blended with it */
extern u32 gMenuKeySerial;              /* menusystem.c */
#define menuKey(pkt, n) gxKey(pkt, &gMenuId, gMenuKeySerial, n)
#define MENU_KEY_REST 0                 /* what stands still */
#define MENU_KEY_ELEMENT 0x100          /* and the element's place in its list */
#define MENU_KEY_LINE 0x200             /* a line of a list */
#define MENU_KEY_PANEL 0x300
#define MENU_KEY_OWN 0x400              /* from here on each screen's own */

/* the magic codes (assets.h), and how many there are */
extern const struct CodeTable *gCodeTable;
extern s32 gCodeCount;

extern MenuTexture gElementHidden[1];   /* as an element's content: nothing is drawn */
extern MenuTexture gTitleLogo[];        /* the game's name in pieces */
extern s16 gTitleLogoTextures[12];              /* their numbers in gMenuTextures, -1 */
extern MenuTexture gArrowUp[2];
extern MenuTexture gArrowRight[2];
extern MenuTexture gArrowDown[2];
extern MenuTexture gArrowLeft[2];

#endif
