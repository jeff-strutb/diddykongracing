/* font.h: the fonts, and the text windows that text is written into. A line of text in a window is
 * WindowText in menu.h. Text drawn at once uses window 0, which covers the whole screen.
 */
#ifndef FONT_H
#define FONT_H

#include "menu.h"

#define FONT_TEXTURES 32
#define FONT_GLYPHS 96                  /* characters 32 to 127 */
#define TEXT_WINDOWS 8
#define WINDOW_TEXTS 64                 /* lines of text for all windows together */
#define NO_FONT 255
#define NO_GLYPH 255
#define TEXT_FREE 255                   /* WindowText.order: not in use */
#define TEXT_NUMBER '~'                 /* in a window's text: replaced by WindowText.order as a number */

/* how text lies on its place */
#define ALIGN_RIGHT 1
#define ALIGN_BOTTOM 2
#define ALIGN_MIDDLE_X 4
#define ALIGN_MIDDLE_Y 8

/* TextWindow.flags */
#define WINDOW_SHOWN 0x8000
#define WINDOW_SPRITES 0x4000           /* dialogueDraw draws the menu's own things in it */
#define WINDOW_1 1

/* One character */
typedef struct FontGlyph {
    u8 texture;                 /* its number in Font.textures; 255: not in this font */
    u8 advance;                 /* to the next character, when the font has no fixed width */
    u8 x, y;                    /* where it is drawn from its place */
    u8 u, v;                    /* where it is in the texture */
    u8 width, height;
} FontGlyph;

typedef struct Font {
    u16 fixedWidth;             /* 0: each character has its own */
    u16 lineHeight;
    u16 spaceWidth;
    u16 tabWidth;
    s32 refCount;               /* 0 when its textures are not loaded, as in the pack */
    s16 textureIds[FONT_TEXTURES]; /* ends with -1 */
    Texture *textures[FONT_TEXTURES]; /* NULL when they are not loaded */
    FontGlyph glyphs[FONT_GLYPHS];
} Font;

/* PACK_FONTS: all of them */
typedef struct FontFile {
    s32 count;
    Font fonts[];
} FontFile;

/* A window for text */
typedef struct TextWindow {
    s16 x, y;                   /* where the next text goes, from its corner */
    s16 x1, y1, x2, y2;         /* its box on the screen */
    s16 width, height;
    u8 fillR, fillG, fillB, fillA; /* its background; none when the alpha is 0 */
    u8 r, g, b, a;              /* the text's colour; a: how much of it */
    u8 backR, backG, backB, backA; /* behind the text */
    u8 opacity;
    u8 font;
    u16 flags;
    s16 scrollX, scrollY;
    WindowText *texts;          /* the highest order first */
} TextWindow;

#endif
