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

/* One character: 8 bytes */
typedef struct FontGlyph {
    u8 texture;                 /* 0x00  its number in Font.textures; 255: not in this font */
    u8 advance;                 /* 0x01  to the next character, when the font has no fixed width */
    u8 x, y;                    /* 0x02  where it is drawn from its place */
    u8 u, v;                    /* 0x04  where it is in the texture */
    u8 width, height;           /* 0x06 */
} FontGlyph;

/* A font as its file has it: 0x400 bytes */
typedef struct Font {
    u8 fnt_0[32];               /* 0x000 */
    u16 fixedWidth;             /* 0x020  0: each character has its own */
    u16 lineHeight;             /* 0x022 */
    u16 spaceWidth;             /* 0x024 */
    u16 tabWidth;               /* 0x026 */
    u8 refCount;                /* 0x028  0 when its textures are not loaded */
    u8 fnt_29[23];              /* 0x029 */
    s16 textureIds[FONT_TEXTURES]; /* 0x040  ends with -1 */
    Texture *textures[FONT_TEXTURES]; /* 0x080 */
    FontGlyph glyphs[FONT_GLYPHS]; /* 0x100 */
} Font;

/* A window for text: 40 bytes */
typedef struct TextWindow {
    s16 x, y;                   /* 0x00  where the next text goes, from its corner */
    s16 x1, y1, x2, y2;         /* 0x04  its box on the screen */
    s16 width, height;          /* 0x0C */
    u8 fillR, fillG, fillB, fillA; /* 0x10  its background; none when the alpha is 0 */
    u8 r, g, b, a;              /* 0x14  the text's colour; a: how much of it */
    u8 backR, backG, backB, backA; /* 0x18  behind the text */
    u8 opacity;                 /* 0x1C */
    u8 font;                    /* 0x1D */
    u16 flags;                  /* 0x1E */
    s16 scrollX, scrollY;       /* 0x20 */
    WindowText *texts;          /* 0x24  the highest order first */
} TextWindow;

void fontInit(void);
void fontSetTight(s32 on);
void fontLoad(s32 font);
void fontFree(s32 font);
void fontSelect(s32 font);
void fontSetColour(s32 r, s32 g, s32 b, s32 a, s32 opacity);
void fontSetBackColour(s32 r, s32 g, s32 b, s32 a);
void fontDrawNext(Gfx **dlist, char *text, s32 align);
void fontDrawAt(Gfx **dlist, s32 x, s32 y, char *text, s32 align);
void fontDrawInWindow(Gfx **dlist, s32 window, char *text, s32 align);
void fontDrawInWindowAt(Gfx **dlist, s32 window, s32 x, s32 y, char *text, s32 align);
void fontDrawText(Gfx **dlist, TextWindow *window, char *text, s32 align, f32 scale);
s32 fontTextWidth(char *text, s32 x, s32 font);

void textWindowSetBox(s32 window, s32 x1, s32 y1, s32 x2, s32 y2);
void textWindowSetFont(s32 window, s32 font);
void textWindowSetFill(s32 window, s32 r, s32 g, s32 b, s32 a);
void textWindowSetColour(s32 window, s32 r, s32 g, s32 b, s32 a, s32 opacity);
void textWindowSetBackColour(s32 window, s32 r, s32 g, s32 b, s32 a);
void textWindowScroll(s32 window, s32 dx, s32 dy);
void textWindowResetScroll(s32 window);
WindowText *textWindowAddNext(s32 window, char *text, s32 order, s32 align);
WindowText *textWindowAdd(s32 window, s32 x, s32 y, char *text, s32 order, s32 align);
void textWindowRemove(s32 window, WindowText *text);
void textWindowClear(s32 window);
void textWindowMoveText(s32 window, WindowText *text, s32 dx, s32 dy, s32 unit);
void textWindowShow(s32 window);
void textWindowHide(s32 window);
void textWindowSetFlag1(s32 window);
void textWindowClearFlag1(s32 window);
void textWindowShowSprites(s32 window);
void textWindowHideSprites(s32 window);
void textWindowsDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices);
void textWindowDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices, s32 window);

#endif
