/* menu.h: what the menu screens share: the texts and textures they show, the elements a screen is
 * described by, the menu's state and its input. Offsets are the ROM's, read from the code.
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

/* One thing on a screen, and how it moves in and out: 32 bytes. The list ends with content 0. */
typedef struct MenuElement {
    s16 fromX, fromY;           /* 0x00  where it comes from */
    s16 x, y;                   /* 0x04  where it stays */
    s16 toX, toY;               /* 0x08  where it goes */
    u8 r, g, b;                 /* 0x0C */
    u8 a;                       /* 0x0F  text: how much of the colour; sprite: gMenuSpriteA */
    u8 opacity;                 /* 0x10 */
    u8 font;                    /* 0x11  sprite: the frame */
    u8 align;                   /* 0x12  text: flags of fontDrawAt; number: NUMBER_ flags */
    u8 type;                    /* 0x13 */
    union {
        char *text;
        u16 *time;
        s32 *number;
        struct MenuTexture *texture;
        s32 sprite;
        void *any;
    } content;                  /* 0x14 */
    s16 typeValue1;                /* 0x18  text: background r; texture: scale x; sprite: roll; panel: width */
    s16 typeValue2;                /* 0x1A  background g; scale y; pitch; height */
    s16 typeValue3;                /* 0x1C  background b; yaw; panel: border width */
    s16 typeValue4;                /* 0x1E  background a; sprite: scale; panel: border height */
} MenuElement;

/* A texture and where it is drawn from its place; lists end with texture 0 */
typedef struct MenuTexture {
    Texture *texture;           /* 0x00 */
    s16 x;                      /* 0x04 */
    s16 y;                      /* 0x06 */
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

/* A line of a menu to choose from: 16 bytes; the list ends with text 0 */
typedef struct MenuLine {
    s16 x, y;                   /* 0x00 */
    u8 r, g, b, a;              /* 0x04 */
    u8 opacity;                 /* 0x08 */
    u8 font;                    /* 0x09 */
    s16 align;                  /* 0x0A */
    char *text;                 /* 0x0C */
} MenuLine;

/* A bevelled panel: 20 vertices and 10 triangles in each of two buffers: 32 bytes */
typedef struct MenuPanel {
    Vertex *vertices[2];        /* 0x00 */
    Triangle *triangles[2];     /* 0x08 */
    Texture *texture[2];        /* 0x10 */
    s32 drawn[2];               /* 0x18  it was drawn when it was made */
} MenuPanel;

/* A line of text in a text window, as textWindowAdd returns it */
typedef struct WindowText {
    u8 wtx_0;                   /* 0x00 */
    u8 order;                   /* 0x01  drawn from the lowest; 255: free */
    u8 wtx_2[2];                /* 0x02 */
    char *text;                 /* 0x04 */
    s16 x, y;                   /* 0x08 */
    s16 movedX, movedY;           /* 0x0C */
    u8 r, g, b, a;              /* 0x10  a: how much of the colour */
    u8 backR, backG, backB, backA; /* 0x14 */
    u8 opacity;                 /* 0x18 */
    u8 font;                    /* 0x19 */
    u16 windowFlags;                 /* 0x1A */
    struct WindowText *next;    /* 0x1C */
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
    u8 type;                    /* 0x00 */
    u8 inUse;                   /* 0x01 */
    u8 balloons;                /* 0x02 */
    u8 second;                  /* 0x03  of the second adventure */
    s16 name;                   /* 0x04  the player's name, 5 bits a letter */
    u8 slot;                    /* 0x06  which save file, or which controller */
    u8 file;                    /* 0x07  its number on the pak */
    char *text;                 /* 0x08 */
    s32 size;                   /* 0x0C */
} SaveEntry;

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

extern u8 gMenuSpriteR;                 /* 0x800DF4A4  the colour menuSpriteDraw draws with */
extern u8 gMenuSpriteG;                 /* 0x800DF4A8 */
extern u8 gMenuSpriteB;                 /* 0x800DF4AC */
extern u8 gMenuSpriteA;                 /* 0x800DF4B0 */
extern s32 gMenuSpriteOpacity;          /* 0x800DF764 */

extern MenuTexture gTitleLogo[];        /* the game's name in pieces */
extern s16 gTitleLogoTextures[12];              /* their numbers in gMenuTextures, -1 */
extern MenuTexture gArrowUp[2];
extern MenuTexture gArrowRight[2];
extern MenuTexture gArrowDown[2];
extern MenuTexture gArrowLeft[2];

#endif
