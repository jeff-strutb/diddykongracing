/* textsprite.h: a sprite whose picture is a text drawn into memory. */
#ifndef DS_TEXTSPRITE_H
#define DS_TEXTSPRITE_H
#include "sprite.h"
#include "text.h"

/* A size of paper: which objects there are to put a text on. */
typedef struct TextPaper {
    u8 width, height;               /* 0: of one object */
    s16 file;                       /* 2: the sprite */
    s16 bytes;                      /* 4: of the whole picture */
    s16 usableWidth, usableHeight;  /* 6, 8 */
    u8 columns, rows;               /* A, B: objects */
} TextPaper;

typedef struct TextSymbol {
    Sprite *sprite;                 /* 0 */
    s32 file;                       /* 4 */
    s32 x, y;                       /* 8, C: in the text */
    s32 palette;                    /* 10 */
    s32 symbol;                     /* 14 */
} TextSymbol;

struct TextSprite : Sprite {
    virtual void drawLetter(const u16 *letter, Font *font);
    virtual void drawSymbol(s32 symbol);
    virtual void drawAll();
    virtual BOOL drawNext();
    TextFlow flow;                  /* 44 */
    const TextPaper *paper;         /* 9C */
    TextSymbol symbol;              /* A0: only one to a text */
    u32 *pixels;                    /* B8 */
};                                  /* 0xBC */

extern "C" {
TextSprite *textSpriteInit(TextSprite *self);
void textSpriteSetText(TextSprite *self, const u16 *text, u32 style);
}
#endif
