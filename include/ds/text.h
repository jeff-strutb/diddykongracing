/* text.h: texts of 16 bit letters, the fonts, and what lays a text out letter by letter. */
#ifndef DS_TEXT_H
#define DS_TEXT_H
#include "ds.h"

/* Letters with a meaning of their own. */
#define LETTER_END 0
#define LETTER_LINE 0xA
#define LETTER_PAGE 0xC                 /* also ends a text for most purposes */
#define LETTER_SYMBOL 0xF001            /* the first of ten pictures in the text, buttons for example */
#define LETTER_IS_SYMBOL(c) ((c) >= LETTER_SYMBOL && (c) < LETTER_SYMBOL + 10)

/* A style: the font in the low byte. */
#define TEXT_CENTRE 0x200
#define TEXT_ALIGNED 0x600              /* one of the two: the other one is to the right */
#define TEXT_LETTER_BY_LETTER 0x800     /* not drawn at once */

typedef struct Glyph { u16 image, width; } Glyph;
typedef struct Font {
    u16 *codes;                     /* 0: sorted */
    Glyph *glyphs;                  /* 4 */
    u16 count;                      /* 8 */
    u16 imageFile;                  /* A */
    u16 palette;                    /* C: a file */
    u16 fallback;                   /* E: the letter for all it does not have */
    u8 width, height;               /* 10, 11 */
    u8 cells;                       /* 12: of 8 by 8 to a letter */
} Font;

typedef struct GameText { u16 *letters; } GameText;

struct TextFlow {
    virtual void drawLetter(const u16 *letter, Font *font);
    virtual void drawSymbol(s32 symbol);
    virtual void drawAll();
    virtual BOOL drawNext();
    GameText *text;                 /* 4 */
    u32 style;                      /* 8 */
    Font *font;                     /* C */
    s32 width;                      /* 10: of the widest line */
    s32 paperWidth;                 /* 14: the same with room for a whole letter at its end */
    s32 height;                     /* 18 */
    u16 lineWidth[24];              /* 1C */
    u16 *at;                        /* 4C: the next letter */
    u16 x, y;                       /* 50, 52 */
    u8 line;                        /* 54 */
    u8 delay;                       /* 55: frames between two letters */
    u8 wait;                        /* 56 */
    u8 unread;                      /* 57: put to 1 */
};                                  /* 0x58 */

extern "C" {
extern s32 textLastNumber;              /* the number of the text looked up last; -1 when there was none */

Font *fontGet(u32 style);
Glyph *fontGlyph(Font *self, u16 letter);
BOOL fontHas(u16 letter, Font *font);
GameText *gameTextInit(GameText *self, const u16 *letters);
GameText *gameTextDestroy(GameText *self);
TextFlow *textFlowInit(TextFlow *self);
TextFlow *textFlowDestroy(TextFlow *self);
void textFlowSetText(TextFlow *self, const u16 *letters, u32 style);
void textFlowDrawAll(TextFlow *self);
BOOL textFlowDrawNext(TextFlow *self);
void textCopy(const u16 *from, u16 *to);
s32 textLength(const u16 *text);
void textFromAscii(const char *from, u16 *to);
void textFromNumber(s32 number, u16 *to);
BOOL letterIsBreak(u16 letter);
s32 symbolWidth(s32 letter);
void textMeasure(const u16 *text, Font *font, s32 *width, s32 *height);
}
#endif
