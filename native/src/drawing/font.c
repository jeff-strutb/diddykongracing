/* font.c: text. The fonts are one record and load their textures while somebody uses them. Text is
 * drawn at once, or put into one of the text windows, which are all drawn at the end of the frame.
 */
#include "font.h"
#include "dkr_touch.h"

#define FONT_COLOUR 0xFFFF00FF
#define UNIT_LINES 1                    /* textWindowMoveText: dy counts lines, or */
#define UNIT_PAGES 2                    /* windows full of lines */
#define UNIT_BACK 4                     /* to its own place */
#define POWERS 9

/* One rectangle of a window's rounded border. Its top and bottom are measured from the window's top,
 * or from its bottom when the mark before is set. The list ends with inset -1. */
typedef struct BorderRow {
    s8 inset;
    s8 topFromBottom;
    s8 top;
    s8 bottomFromBottom;
    s8 bottom;
} BorderRow;

extern s32 gFontCount;
extern Font *gFonts;
extern TextWindow *gTextWindows;
extern WindowText *gWindowTexts;
extern s32 gFontTight;                  /* characters one pixel closer */
extern Gfx gTextSetup[];
extern Gfx gTextMode[2];
extern Gfx gTextFillMode[2];
extern s32 gPowersOfTen[POWERS];        /* 1000000000 to 10 */
extern BorderRow gWindowBorder[];

static u32 windowTextSerial;            /* of the last line of text added to a window */
OUTSIDE_RACE static f32 sSize = 1.0f;   /* how large text is, fontSetSize */

/* fontSetSize
   WHAT IT DOES: text is drawn, measured and put into windows so many times as large
   HOW: until the next fontSelect. The menus' lines are larger for fingers (menuTouchText)
   entry: the size, 1 is the font's own; exit: nothing */
void fontSetSize(f32 size) {
    sSize = size;
}

/* a length of a font at the size that is set */
static s32 fontSized(s32 length) {
    return sSize == 1.0f ? length : (s32) (length * sSize + 0.5f);
}

/* @implements 0x800C3C00 us fontInit
   WHAT IT DOES: takes the fonts and makes the windows
   HOW: every window is the whole screen in white; fonts 0 and 1 are loaded for good
   WAITS: no
   entry: nothing; exit: the fonts, the windows and their free lines of text */
void fontInit(void) {
    FontFile *file;
    s32 i;

    file = packCopy(PACK_FONTS, 0, FONT_COLOUR, 0, NULL);
    gFontCount = file->count;
    gFonts = file->fonts;
    gTextWindows = memAllocSafe(TEXT_WINDOWS * sizeof(TextWindow) + WINDOW_TEXTS * sizeof(WindowText), FONT_COLOUR);
    gWindowTexts = (WindowText *) (gTextWindows + TEXT_WINDOWS);
    for (i = 0; i < TEXT_WINDOWS; i++) {
        gTextWindows[i].x = 0;
        gTextWindows[i].y = 0;
        gTextWindows[i].x1 = 0;
        gTextWindows[i].y1 = 0;
        gTextWindows[i].x2 = 319;
        gTextWindows[i].y2 = 239;
        gTextWindows[i].width = 320;
        gTextWindows[i].height = 240;
        gTextWindows[i].fillR = 255;
        gTextWindows[i].fillG = 255;
        gTextWindows[i].fillB = 255;
        gTextWindows[i].fillA = 0;
        gTextWindows[i].r = 255;
        gTextWindows[i].g = 255;
        gTextWindows[i].b = 255;
        gTextWindows[i].a = 0;
        gTextWindows[i].backR = 255;
        gTextWindows[i].backG = 255;
        gTextWindows[i].backB = 255;
        gTextWindows[i].backA = 0;
        gTextWindows[i].opacity = 255;
        gTextWindows[i].font = NO_FONT;
        if (i != 0) {
            gTextWindows[i].flags = WINDOW_SPRITES;
        } else {
            gTextWindows[i].flags = 0;
        }
        gTextWindows[i].scrollX = 0;
        gTextWindows[i].scrollY = 0;
        gTextWindows[i].texts = NULL;
    }
    for (i = 0; i < WINDOW_TEXTS; i++) {
        gWindowTexts[i].order = TEXT_FREE;
        gWindowTexts[i].text = NULL;
        gWindowTexts[i].r = 255;
        gWindowTexts[i].g = 255;
        gWindowTexts[i].b = 255;
        gWindowTexts[i].a = 0;
        gWindowTexts[i].backR = 255;
        gWindowTexts[i].backG = 255;
        gWindowTexts[i].backB = 255;
        gWindowTexts[i].backA = 0;
        gWindowTexts[i].next = NULL;
    }
    fontLoad(0);
    fontLoad(1);
    gFontTight = FALSE;
}

/* @implements 0x800C4164 us fontSetTight
   WHAT IT DOES: sets characters one pixel closer, or not
   HOW: gFontTight
   WAITS: no
   entry: on or off; exit: nothing */
void fontSetTight(s32 on) {
    gFontTight = on;
}

/* @implements 0x800C4170 us fontLoad
   WHAT IT DOES: a new user of a font
   HOW: the first one loads its textures
   WAITS: no
   entry: font; exit: its textures */
void fontLoad(s32 font) {
    s32 i;
    Font *data;

    if (font < gFontCount) {
        data = &gFonts[font];
        data->refCount++;
        if (data->refCount == 1) {
            i = 0;
            while (i < FONT_TEXTURES && data->textureIds[i] != -1) {
                data->textures[i] = textureLoad(data->textureIds[i]);
                i++;
            }
        }
    }
}

/* @implements 0x800C422C us fontFree
   WHAT IT DOES: a user of a font leaves
   HOW: the last one frees its textures
   WAITS: no
   entry: font; exit: its textures gone */
void fontFree(s32 font) {
    s32 i;
    Font *data;

    if (font < gFontCount) {
        data = &gFonts[font];
        if (data->refCount > 0) {
            data->refCount--;
            if (data->refCount == 0) {
                i = 0;
                while (i < FONT_TEXTURES && data->textureIds[i] != -1) {
                    textureFree(data->textures[i]);
                    data->textures[i] = NULL;
                    i++;
                }
            }
        }
    }
}

/* @implements 0x800C42EC us fontSelect
   WHAT IT DOES: chooses the font for text drawn at once
   HOW: that of window 0, at its own size
   WAITS: no
   entry: font; exit: nothing */
void fontSelect(s32 font) {
    sSize = 1.0f;
    if (font < gFontCount) {
        gTextWindows->font = font;
    }
}

/* @implements 0x800C4318 us fontLetterTexture
   WHAT IT DOES: the texture a character is in
   HOW: by the font's table
   WAITS: no
   entry: font, character; exit: the texture, or NULL (unreached) */
Texture *fontLetterTexture(s32 font, u8 letter) {
    Font *data;

    if (font < gFontCount) {
        data = &gFonts[font];
        if (data->refCount != 0) {
            letter -= ' ';
            if (letter < FONT_GLYPHS && data->glyphs[letter].texture != NO_GLYPH) {
                return data->textures[data->glyphs[letter].texture];
            }
        }
    }
    return NULL;
}

/* @implements 0x800C4384 us fontSetColour
   WHAT IT DOES: the colour of text drawn at once
   HOW: that of window 0
   WAITS: no
   entry: colour, how much of it, opacity; exit: nothing */
void fontSetColour(s32 r, s32 g, s32 b, s32 a, s32 opacity) {
    gTextWindows->r = r;
    gTextWindows->g = g;
    gTextWindows->b = b;
    gTextWindows->a = a;
    gTextWindows->opacity = opacity;
}

/* @implements 0x800C43CC us fontSetBackColour
   WHAT IT DOES: the colour behind text drawn at once
   HOW: that of window 0
   WAITS: no
   entry: colour, alpha: 0 for none; exit: nothing */
void fontSetBackColour(s32 r, s32 g, s32 b, s32 a) {
    gTextWindows->backR = r;
    gTextWindows->backG = g;
    gTextWindows->backB = b;
    gTextWindows->backA = a;
}

/* @implements 0x800C4404 us fontDrawNext
   WHAT IT DOES: draws text where the last text ended
   HOW: in window 0
   WAITS: no
   entry: the display list pointer, text, ALIGN_ flags; exit: the display list, moved on (unreached) */
void fontDrawNext(Gfx **dlist, const char *text, s32 align) {
    fontDrawText(dlist, gTextWindows, text, align, 1.0f);
}

/* @implements 0x800C4440 us fontDrawAt
   WHAT IT DOES: draws text at a place of the screen
   HOW: in window 0
   WAITS: no
   entry: the display list pointer, x, y, each may be TEXT_CENTRE, text, ALIGN_ flags; exit: the display
   list, moved on */
void fontDrawAt(Gfx **dlist, s32 x, s32 y, const char *text, s32 align) {
    TextWindow *window;

    window = gTextWindows;
    if (x == TEXT_CENTRE) {
        window->x = window->width >> 1;
    } else {
        window->x = x;
    }
    if (y == TEXT_CENTRE) {
        window->y = window->height >> 1;
    } else {
        window->y = y;
    }
    fontDrawText(dlist, window, text, align, 1.0f);
}

/* @implements 0x800C44C0 us fontDrawInWindow
   WHAT IT DOES: draws text at once where a window's last text ended
   HOW: checks the window's number
   WAITS: no
   entry: the display list pointer, window, text, ALIGN_ flags; exit: the display list, moved on (unreached) */
void fontDrawInWindow(Gfx **dlist, s32 window, const char *text, s32 align) {
    TextWindow *box;

    if (window >= 0 && window < TEXT_WINDOWS) {
        box = &gTextWindows[window];
        fontDrawText(dlist, box, text, align, 1.0f);
    }
}

/* @implements 0x800C4510 us fontDrawInWindowAt
   WHAT IT DOES: draws text at once at a place of a window
   HOW: checks the window's number
   WAITS: no
   entry: the display list pointer, window, x, y, each may be TEXT_CENTRE, text, ALIGN_ flags; exit: the
   display list, moved on (unreached) */
void fontDrawInWindowAt(Gfx **dlist, s32 window, s32 x, s32 y, const char *text, s32 align) {
    TextWindow *box;

    if (window >= 0 && window < TEXT_WINDOWS) {
        box = &gTextWindows[window];
        if (x == TEXT_CENTRE) {
            box->x = box->width >> 1;
        } else {
            box->x = x;
        }
        if (y == TEXT_CENTRE) {
            box->y = box->height >> 1;
        } else {
            box->y = y;
        }
        fontDrawText(dlist, box, text, align, 1.0f);
    }
}

/* @implements 0x800C45A4 us fontDrawText
   WHAT IT DOES: draws text in a window from the window's place on
   HOW: a textured rectangle for each character; a character's texture is bound when it is not the last
   one's. Outside window 0 the drawing is cut to the window, its height scaled about its middle.
   Tabs, new lines (10), line feeds (11) and returns (13) move the place; other characters that are
   not in the font are spaces. Text stops below the window, in window 0 below what the screen's window
   shows; nothing is drawn while no font is chosen
   WAITS: no
   entry: the display list pointer, window, text, ALIGN_ flags, scale; exit: the window's place after the
   text */
void fontDrawText(Gfx **dlist, TextWindow *window, const char *text, s32 align, f32 scale) {
    s32 i;
    s32 x;
    s32 y;
    s32 half;
    s32 middle;
    s32 width;
    s32 loaded;
    s32 u;
    s32 v;
    s32 advance;
    s32 draw;
    s32 offsetX;
    s32 offsetY;
    s32 left;
    s32 step;                   /* in the texture, for each pixel: 1024 is one */
    f32 across;                 /* the place, with what is less than a pixel at another size */
    s32 glyphHeight;
    s32 top;
    s32 right;
    s32 bottom;
    s32 page;
    s32 lowest;
    u8 letter;
    Font *font;
    Texture *texture;

    loaded = -1;
    width = -1;
    if (text != NULL && window->font < gFontCount) {
        lowest = window->y2;
        if (window == gTextWindows) {
            videoGetEdges(&left, &top, &right, &bottom);
            lowest = bottom - 1;
        }
        x = window->x;
        y = window->y;
        font = &gFonts[window->font];
        gSPDisplayList((*dlist)++, gTextSetup);
        if (window != gTextWindows) {
            half = (f32) (window->y2 - window->y1 + 1) / 2 * scale;
            middle = (window->y1 + window->y2) >> 1;
            gDPSetScissor((*dlist)++, G_SC_NON_INTERLACE, window->x1, middle - half, window->x2, middle + half);
        }
        if (align & (ALIGN_RIGHT | ALIGN_MIDDLE_X)) {
            width = fontTextWidth(text, x, window->font);
            if (align & ALIGN_RIGHT) {
                x = x - width + 1;
            } else {
                x -= width >> 1;
            }
        }
        if (align & ALIGN_BOTTOM) {
            y = y - fontSized(font->lineHeight) + 1;
        }
        if (align & ALIGN_MIDDLE_Y) {
            y -= fontSized(font->lineHeight) >> 1;
        }
        if (dkr_touch_named()) {
            left = window == gTextWindows ? x : window->x1 + x;
            top = window == gTextWindows ? y : window->y1 + y;
            dkr_touch_text(left, top, left + fontTextWidth(text, x, window->font), top + fontSized(font->lineHeight));
        }
        if (window->backA) {
            gDPSetEnvColor((*dlist)++, window->backR, window->backG, window->backB, window->backA);
            if (width == -1) {
                width = fontTextWidth(text, x, window->font);
            }
            right = x + width;
            bottom = fontSized(font->lineHeight) + y - 1;
            gSPShortList((*dlist)++, gTextFillMode, 2);
            gDPFillRectangle((*dlist)++, window->x1 + x, y + window->y1, window->x1 + right - 1, bottom + window->y1);
        }
        gDPSetPrimColor((*dlist)++, 0, 0, 255, 255, 255, window->opacity);
        gDPSetEnvColor((*dlist)++, window->r, window->g, window->b, window->a);
        gSPShortList((*dlist)++, gTextMode, 2);
        x += window->scrollX;
        y += window->scrollY;
        across = x;
        step = 1024.0f / sSize + 0.5f;
        i = 0;
        while (text[i] != '\0' && y <= lowest) {
            letter = text[i];
            draw = FALSE;
            advance = 0;
            if (letter <= ' ' || letter >= 128) {
                switch (letter) {
                    case ' ':
                        across += font->spaceWidth * sSize;
                        break;
                    case '\n':
                        across = window->scrollX;
                        y += fontSized(font->lineHeight);
                        break;
                    case '\t':
                        across += font->tabWidth - ((s32) across - window->scrollX) % font->tabWidth;
                        break;
                    case '\v':
                        y += fontSized(font->lineHeight);
                        break;
                    case '\r':
                        across = window->scrollX;
                        break;
                    default:
                        across += font->spaceWidth * sSize;
                        break;
                }
            } else {
                letter -= ' ';
                page = font->glyphs[letter].texture;
                if (page != NO_GLYPH && font->textures[page] != NULL) {
                    draw = TRUE;
                    if (loaded != page) {
                        texture = font->textures[page];
                        gSPShortList((*dlist)++, texture->cmd, texture->cmdCount);
                        loaded = page;
                    }
                    offsetX = font->glyphs[letter].x;
                    offsetY = font->glyphs[letter].y;
                    u = font->glyphs[letter].u;
                    v = font->glyphs[letter].v;
                    width = font->glyphs[letter].width;
                    glyphHeight = font->glyphs[letter].height;
                    if (font->fixedWidth == 0) {
                        advance = font->glyphs[letter].advance;
                    } else {
                        advance = font->fixedWidth;
                    }
                }
            }
            if (draw) {
                left = (window->x1 + across + offsetX * sSize) * 4.0f;
                top = (window->y1 + y + offsetY * sSize) * 4.0f;
                right = (s32) (width * sSize * 4.0f) + left;
                bottom = (s32) (glyphHeight * sSize * 4.0f) + top;
                u <<= 5;
                v <<= 5;
                gSPTextureRectangle((*dlist)++, left, top, right, bottom, 0, u, v, step, step);
            }
            if (gFontTight && advance != 0) {
                advance--;
            }
            across += advance * sSize;
            i++;
        }
        window->x = (s32) across - window->scrollX;
        window->y = y - window->scrollY;
        if (window != gTextWindows) {
            cameraScissor(dlist);
        }
        drawReset(dlist);
    }
}

/* @implements 0x800C4DA0 us fontTextWidth
   WHAT IT DOES: how wide text is
   HOW: adds up its characters; a tab goes to the next multiple of the font's tab width
   WAITS: no
   entry: text, the x it starts at, font: below 0 for window 0's; exit: the width */
s32 fontTextWidth(const char *text, s32 x, s32 font) {
    s32 i;
    s32 end;
    s32 last;
    u8 letter;
    Font *data;

    if (text == NULL) {
        return 0;
    }
    end = x;
    if (font < 0) {
        font = gTextWindows->font;
    }
    if (font >= gFontCount) {
        return 0;
    }
    data = &gFonts[font];
    for (i = 0; text[i] != '\0'; i++) {
        last = end;
        letter = text[i];
        if (letter <= ' ' || letter >= 128) {
            if (letter == '\t') {
                end += data->tabWidth - end % data->tabWidth;
            } else {
                end += data->spaceWidth;
            }
        } else {
            letter -= ' ';
            if (data->glyphs[letter].texture != NO_GLYPH) {
                if (data->fixedWidth == 0) {
                    end += data->glyphs[letter].advance;
                } else {
                    end += data->fixedWidth;
                }
            }
        }
        if (gFontTight && end != last) {
            end--;
        }
    }
    return fontSized(end - x);
}

/* @implements 0x800C4EDC us textWindowSetBox
   WHAT IT DOES: places a window on the screen
   HOW: takes the corners in any order; its text starts at the top left again
   WAITS: no
   entry: window 1 to 7, two corners; exit: the window */
void textWindowSetBox(s32 window, s32 x1, s32 y1, s32 x2, s32 y2) {
    TextWindow *box;

    if (window > 0 && window < TEXT_WINDOWS) {
        box = &gTextWindows[window];
        box->x = 0;
        box->y = 0;
        if (x1 < x2) {
            box->x1 = x1;
            box->x2 = x2;
        } else {
            box->x2 = x1;
            box->x1 = x2;
        }
        if (y1 < y2) {
            box->y1 = y1;
            box->y2 = y2;
        } else {
            box->y2 = y1;
            box->y1 = y2;
        }
        box->width = box->x2 - box->x1 + 1;
        box->height = box->y2 - box->y1 + 1;
    }
}

/* @implements 0x800C4F7C us textWindowSetFont
   WHAT IT DOES: chooses a window's font
   HOW: only a font there is
   WAITS: no
   entry: window, font; exit: the window */
void textWindowSetFont(s32 window, s32 font) {
    TextWindow *box;

    if (window >= 0 && window < TEXT_WINDOWS) {
        box = &gTextWindows[window];
        if (font < gFontCount) {
            box->font = font;
        }
    }
}

/* @implements 0x800C4FBC us textWindowSetFill
   WHAT IT DOES: a window's background
   HOW: with alpha 0 there is none
   WAITS: no
   entry: window 1 to 7, colour, alpha; exit: the window */
void textWindowSetFill(s32 window, s32 r, s32 g, s32 b, s32 a) {
    TextWindow *box;

    if (window > 0 && window < TEXT_WINDOWS) {
        box = &gTextWindows[window];
        box->fillR = r;
        box->fillG = g;
        box->fillB = b;
        box->fillA = a;
    }
}

/* @implements 0x800C5000 us textWindowSetColour
   WHAT IT DOES: the colour of text added to a window from now on
   HOW: kept in the window
   WAITS: no
   entry: window 1 to 7, colour, how much of it, opacity; exit: the window */
void textWindowSetColour(s32 window, s32 r, s32 g, s32 b, s32 a, s32 opacity) {
    TextWindow *box;

    if (window > 0 && window < TEXT_WINDOWS) {
        box = &gTextWindows[window];
        box->r = r;
        box->g = g;
        box->b = b;
        box->a = a;
        box->opacity = opacity;
    }
}

/* @implements 0x800C5050 us textWindowSetBackColour
   WHAT IT DOES: the colour behind text added to a window from now on
   HOW: kept in the window
   WAITS: no
   entry: window 1 to 7, colour, alpha: 0 for none; exit: the window */
void textWindowSetBackColour(s32 window, s32 r, s32 g, s32 b, s32 a) {
    TextWindow *box;

    if (window > 0 && window < TEXT_WINDOWS) {
        box = &gTextWindows[window];
        box->backR = r;
        box->backG = g;
        box->backB = b;
        box->backA = a;
    }
}

/* @implements 0x800C5094 us textWindowScroll
   WHAT IT DOES: moves all of a window's text
   HOW: adds to its scroll
   WAITS: no
   entry: window 1 to 7, pixels right and down; exit: the window (unreached) */
void textWindowScroll(s32 window, s32 dx, s32 dy) {
    TextWindow *box;

    if (window > 0 && window < TEXT_WINDOWS) {
        box = &gTextWindows[window];
        box->scrollX += dx;
        box->scrollY += dy;
    }
}

/* @implements 0x800C50D8 us textWindowResetScroll
   WHAT IT DOES: puts a window's text back to its place
   HOW: scroll 0
   WAITS: no
   entry: window 1 to 7; exit: the window (unreached) */
void textWindowResetScroll(s32 window) {
    TextWindow *box;

    if (window > 0 && window < TEXT_WINDOWS) {
        box = &gTextWindows[window];
        box->scrollX = 0;
        box->scrollY = 0;
    }
}

/* @implements 0x800C510C us textWindowAddNext
   WHAT IT DOES: adds text to a window where its last text ended
   HOW: from the window's place
   WAITS: no
   entry: window, text, order, ALIGN_ flags; exit: the line of text or NULL (unreached) */
WindowText *textWindowAddNext(s32 window, const char *text, s32 order, s32 align) {
    return textWindowAdd(window, gTextWindows[window].x, gTextWindows[window].y, text, order, align);
}

/* @implements 0x800C5168 us textWindowAdd
   WHAT IT DOES: adds text to a window, to be drawn until it is removed
   HOW: takes a free line, works out its place from the alignment and puts it in the window's list, the
   highest order first; keeps the window's colours and font
   WAITS: no
   entry: window, x, y, each may be TEXT_CENTRE, text, order: also the number written for '~', ALIGN_
   flags; exit: the line of text, NULL when none is free */
WindowText *textWindowAdd(s32 window, s32 x, s32 y, const char *text, s32 order, s32 align) {
    s32 i;
    s32 width;
    char buffer[256];
    WindowText *line;
    WindowText *next;
    WindowText **link;
    TextWindow *box;
    Font *font;

    if (text == NULL) {
        return NULL;
    }
    for (i = 0, line = NULL; i < WINDOW_TEXTS && line == NULL; i++) {
        if (gWindowTexts[i].order == TEXT_FREE) {
            line = &gWindowTexts[i];
        }
    }
    if (line != NULL) {
        box = &gTextWindows[window];
        if (x == TEXT_CENTRE) {
            x = box->width >> 1;
        }
        if (y == TEXT_CENTRE) {
            y = box->height >> 1;
        }
        if (box->font != NO_FONT) {
            font = &gFonts[box->font];
            if (align & (ALIGN_RIGHT | ALIGN_MIDDLE_X)) {
                textPutNumber(text, buffer, order);
                width = fontTextWidth(buffer, x, box->font);
                if (align & ALIGN_RIGHT) {
                    x = x - width + 1;
                } else {
                    x -= width >> 1;
                }
            }
            if (align & ALIGN_BOTTOM) {
                y = y - fontSized(font->lineHeight) + 1;
            }
            if (align & ALIGN_MIDDLE_Y) {
                y -= fontSized(font->lineHeight) >> 1;
            }
            if (dkr_touch_named()) {
                textPutNumber(text, buffer, order);
                dkr_touch_text(box->x1 + x, box->y1 + y, box->x1 + x + fontTextWidth(buffer, x, box->font), box->y1 + y + fontSized(font->lineHeight));
            }
        }
        link = &box->texts;
        if (box->texts == NULL) {
            box->texts = line;
            line->next = NULL;
        } else {
            next = box->texts;
            while (next != NULL && order < next->order) {
                link = &next->next;
                next = next->next;
            }
            *link = line;
            line->next = next;
        }
        line->order = order;
        line->serial = ++windowTextSerial;
        line->text = text;
        line->x = x;
        line->y = y;
        line->size = sSize;
        line->movedX = 0;
        line->movedY = 0;
        line->r = box->r;
        line->g = box->g;
        line->b = box->b;
        line->a = box->a;
        line->backR = box->backR;
        line->backG = box->backG;
        line->backB = box->backB;
        line->backA = box->backA;
        line->opacity = box->opacity;
        line->font = box->font;
        line->windowFlags = box->flags;
    }
    return line;
}

/* @implements 0x800C5428 us textWindowRemove
   WHAT IT DOES: takes a line of text out of its window
   HOW: finds it in the window's list
   WAITS: no
   entry: window, the line of text; exit: the line is free (unreached) */
void textWindowRemove(s32 window, WindowText *text) {
    TextWindow *box;
    WindowText **link;
    WindowText *line;

    box = &gTextWindows[window];
    link = &box->texts;
    line = box->texts;
    while (line != NULL && line != text) {
        link = &line->next;
        line = line->next;
    }
    if (line != NULL) {
        *link = line->next;
        text->order = TEXT_FREE;
    }
}

/* @implements 0x800C5494 us textWindowClear
   WHAT IT DOES: takes all text out of a window
   HOW: frees each line and empties the list
   WAITS: no
   entry: window; exit: the window */
void textWindowClear(s32 window) {
    TextWindow *box;
    WindowText *line;

    box = &gTextWindows[window];
    if (box->texts != NULL) {
        for (line = box->texts; line != NULL; line = line->next) {
            line->order = TEXT_FREE;
        }
        box->texts = NULL;
    }
}

/* @implements 0x800C54E8 us textWindowMoveText
   WHAT IT DOES: moves one line of text from its place
   HOW: down in pixels, lines of its font or windows full of lines
   WAITS: no
   entry: window, the line of text, how far right and down, unit; exit: the line of text (unreached) */
void textWindowMoveText(s32 window, WindowText *text, s32 dx, s32 dy, s32 unit) {
    TextWindow *box;
    Font *font;

    box = &gTextWindows[window];
    if (text != NULL && text->font != NO_FONT) {
        font = &gFonts[text->font];
        if (unit != UNIT_BACK) {
            switch (unit) {
                case UNIT_LINES:
                    dy *= font->lineHeight;
                    break;
                case UNIT_PAGES:
                    dy *= (box->height / font->lineHeight) * font->lineHeight;
                    break;
            }
            text->movedX += dx;
            text->movedY += dy;
        } else {
            text->movedX = 0;
            text->movedY = 0;
        }
    }
}

/* @implements 0x800C55F4 us textWindowShow
   WHAT IT DOES: has a window drawn each frame
   HOW: sets its flag
   WAITS: no
   entry: window; exit: the window */
void textWindowShow(s32 window) {
    gTextWindows[window].flags |= WINDOW_SHOWN;
}

/* @implements 0x800C5620 us textWindowHide
   WHAT IT DOES: has a window no longer drawn
   HOW: clears its flag
   WAITS: no
   entry: window; exit: the window */
void textWindowHide(s32 window) {
    gTextWindows[window].flags &= ~WINDOW_SHOWN;
}

/* @implements 0x800C564C us textWindowSetFlag1
   WHAT IT DOES: sets a window's lowest flag, which nothing reads
   HOW: in its flags
   WAITS: no
   entry: window; exit: the window (unreached) */
void textWindowSetFlag1(s32 window) {
    gTextWindows[window].flags |= WINDOW_1;
}

/* @implements 0x800C5678 us textWindowClearFlag1
   WHAT IT DOES: clears a window's lowest flag, which nothing reads
   HOW: in its flags
   WAITS: no
   entry: window; exit: the window (unreached) */
void textWindowClearFlag1(s32 window) {
    gTextWindows[window].flags &= ~WINDOW_1;
}

/* @implements 0x800C56A4 us textWindowShowSprites
   WHAT IT DOES: lets the menu draw its own things in a window
   HOW: sets its flag
   WAITS: no
   entry: window; exit: the window (unreached) */
void textWindowShowSprites(s32 window) {
    gTextWindows[window].flags |= WINDOW_SPRITES;
}

/* @implements 0x800C56D0 us textWindowHideSprites
   WHAT IT DOES: a window with text only
   HOW: clears its flag
   WAITS: no
   entry: window; exit: the window */
void textWindowHideSprites(s32 window) {
    gTextWindows[window].flags &= ~WINDOW_SPRITES;
}

/* @implements 0x800C56FC us textWindowsDraw
   WHAT IT DOES: draws the windows that are shown
   HOW: windows 1 to 7
   WAITS: no
   entry: the display list, matrix and vertex pointers; exit: the same, moved on */
void textWindowsDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices) {
    s32 i;

    for (i = 1; i < TEXT_WINDOWS; i++) {
        if (gTextWindows[i].flags & WINDOW_SHOWN) {
            if (gTextWindows[i].flags & WINDOW_SPRITES) {
                textWindowDraw(dlist, mtx, vertices, i);
            } else {
                textWindowDraw(dlist, NULL, NULL, i);
            }
        }
    }
}

/* @implements 0x800C580C us textWriteNumber
   WHAT IT DOES: writes a number in digits
   HOW: by powers of ten, without zeros in front
   WAITS: no
   entry: a pointer to where it goes, the number; exit: the pointer, after the last digit; no end mark */
void textWriteNumber(char **out, s32 number) {
    s32 i;
    s32 started;
    s32 times;
    s32 power;
    char digit;
    char *to;

    to = *out;
    started = FALSE;
    if (number < 0) {
        *to = '-';
        to++;
        number = -number;
    }
    i = 0;
    while (i < POWERS) {
        power = gPowersOfTen[i];
        i++;
        digit = '0';
        if (number >= power) {
            started = TRUE;
            times = number / power;
            number -= times * power;
            digit = times + '0';
        }
        if (started) {
            *to = digit;
            to++;
        }
    }
    *to = number + '0';
    to++;
    *out = to;
}

/* @implements 0x800C5AA0 us textFillRect
   WHAT IT DOES: fills a rectangle
   HOW: not when it lies off what the window shows, nor when it starts left of that or above it
   WAITS: no
   entry: the display list pointer, corners; exit: the display list, moved on */
void textFillRect(Gfx **dlist, s32 x1, s32 y1, s32 x2, s32 y2) {
    s32 left;
    s32 top;
    s32 right;
    s32 bottom;

    videoGetEdges(&left, &top, &right, &bottom);
    if (x1 >= left && x1 < right && x2 >= left && y1 >= top && y1 < bottom && y2 >= top) {
        gDPFillRectangle((*dlist)++, x1, y1, x2, y2);
    }
}

/* textShade: makes a part of the picture darker, for text to be read on it
   entry: the display list pointer, corners, how dark, of 255; exit: the display list, moved on */
void textShade(Gfx **dlist, s32 x1, s32 y1, s32 x2, s32 y2, s32 opacity) {
    s32 left;
    s32 top;
    s32 right;
    s32 bottom;

    videoGetEdges(&left, &top, &right, &bottom);
    gSPDisplayList((*dlist)++, gTextSetup);
    gSPShortList((*dlist)++, gTextFillMode, 2);
    gDPSetEnvColor((*dlist)++, 0, 0, 0, opacity);
    textFillRect(dlist, MAX(x1, left), MAX(y1, top), x2, y2);
}

/* @implements 0x800C5B58 us textWindowDraw
   WHAT IT DOES: draws a window: its background with a dark border, the menu's own things, its text
   HOW: a window too small for a border is one dark rectangle; the corners of the background are rounded
   by a table of rectangles
   WAITS: no
   entry: the display list, matrix and vertex pointers, NULL for a window with text only, window; exit:
   the same, moved on */
void textWindowDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices, s32 window) {
    TextWindow *box;
    WindowText *line;
    s32 i;
    s32 x1;
    s32 x2;
    char buffer[256];
    s32 y1;
    s32 y2;
    f32 size;

    box = &gTextWindows[window];
    gxKey((*dlist)++, box, 0, 0);
    if (box->fillA != 0) {
        gSPDisplayList((*dlist)++, gTextSetup);
        gSPShortList((*dlist)++, gTextFillMode, 2);
        gDPSetEnvColor((*dlist)++, 0, 0, 0, 0);
        if (box->x2 - box->x1 < 10 || box->y2 - box->y1 < 10) {
            textFillRect(dlist, box->x1 - 2, box->y1 - 2, box->x2 + 2, box->y2 + 2);
        } else {
            textFillRect(dlist, box->x1 - 2, box->y1 + 2, box->x1 + 2, box->y2 - 2);
            textFillRect(dlist, box->x1 - 2, box->y1 - 2, box->x2 + 2, box->y1 + 2);
            textFillRect(dlist, box->x2 - 2, box->y1 + 2, box->x2 + 2, box->y2 - 2);
            textFillRect(dlist, box->x1 - 2, box->y2 - 2, box->x2 + 2, box->y2 + 2);
        }
        gDPSetEnvColor((*dlist)++, box->fillR, box->fillG, box->fillB, box->fillA);
        for (i = 0; gWindowBorder[i].inset >= 0; i++) {
            x1 = gWindowBorder[i].inset + box->x1;
            if (gWindowBorder[i].topFromBottom) {
                y1 = gWindowBorder[i].top + box->y2;
            } else {
                y1 = gWindowBorder[i].top + box->y1;
            }
            x2 = box->x2 - gWindowBorder[i].inset;
            if (gWindowBorder[i].bottomFromBottom) {
                y2 = gWindowBorder[i].bottom + box->y2;
            } else {
                y2 = gWindowBorder[i].bottom + box->y1;
            }
            textFillRect(dlist, x1, y1, x2, y2);
        }
    }
    if (mtx != NULL && vertices != NULL) {
        dialogueDraw(window, dlist, mtx, vertices);
    }
    size = sSize;
    for (line = box->texts; line != NULL; line = line->next) {
        sSize = line->size;
        box->x = line->x + line->movedX;
        box->y = line->y + line->movedY;
        box->r = line->r;
        box->g = line->g;
        box->b = line->b;
        box->a = line->a;
        box->backR = line->backR;
        box->backG = line->backG;
        box->backB = line->backB;
        box->backA = line->backA;
        box->opacity = line->opacity;
        box->font = line->font;
        textPutNumber(line->text, buffer, line->order);
        gxKey((*dlist)++, line, line->serial, 0);
        fontDrawText(dlist, box, buffer, 0, 1.0f);
    }
    sSize = size;
}

/* @implements 0x800C5F60 us textPutNumber
   WHAT IT DOES: copies text with a number written in for each '~'
   HOW: character by character
   WAITS: no
   entry: text, where the copy goes, number; exit: the copy */
void textPutNumber(const char *from, char *to, s32 number) {
    s32 letter;

    while (*from != '\0') {
        if (*from == TEXT_NUMBER) {
            textWriteNumber(&to, number);
            from++;
        } else {
            letter = *from;
            *to = letter;
            from++;
            to++;
        }
    }
    *to = '\0';
}
