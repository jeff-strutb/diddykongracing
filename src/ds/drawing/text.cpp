/* text.cpp: fonts, texts of 16 bit letters and their layout: line breaks, widths, numbers and times as text, the language files,
   and the box a text stands in. */
#include "ds.h"
#include "nitro.h"
#include "text.h"

extern "C" {

typedef struct DrawnBg { u8 pad00[4]; u8 flags; } DrawnBg;         /* bit 5: 256 colours; bit 7: the one boxes are drawn on */
typedef struct TextFile { s32 count; s32 ids[1]; } TextFile;    /* the numbers, sorted, then the texts' offsets */

extern Font *gFonts[];
extern const u8 boxCharBits[0x18];                               /* the three characters of a box, a bit for each point */
extern u8 vtTextFlow[];
extern u16 *textMissing;                                         /* "???" */
extern s32 gTextFiles[];                                        /* the text files of the languages */
extern s32 gameLanguage;                                          /* the language */

void DC_StoreRange(const void *start, u32 size);
DrawnBg *bgSetGet(void *set, s32 index);
void drawnBgSetChar(DrawnBg *bg, s32 x, s32 y, u16 value);
void drawnBgSetChars(DrawnBg *bg, void *chars, s32 count);
void drawnBgClear(DrawnBg *bg);
void *assetFind(s32 file);
s32 sortedFind(const s32 *table, s32 count, s32 value);      /* the place in a sorted table; below 0 it is not in it */
s32 divideTo11(s32 a, s32 b);                                /* a / b as long as that is below 10 */
s32 divideTo59(s32 a, s32 b);                                /* and below 64 */
s32 divideS32(s32 a, s32 b);
s32 searchU16(const u16 *table, s32 end, s32 value);
void *heapAlloc(u32 size, s32 tag);
void heapFree(void *p);
void *objectNew(u32 size);
void objectFree(void *p);

DrawnBg *boxBackground(void *set);
s32 textFlowLineStart(TextFlow *self, s32 line, u32 style);
void textFlowReplaceUnknown(TextFlow *self);
void textFlowMeasure(TextFlow *self);
BOOL textFlowStep(TextFlow *self);

static inline Glyph *glyphOrFallback(Font *font, u16 letter)
{
    Glyph *glyph = fontGlyph(font, letter);

    if (glyph == NULL)
        glyph = fontGlyph(font, font->fallback);
    return glyph;
}

/* @implements main:02015578 ds fontGet */
Font *fontGet(u32 style)
{
    return gFonts[(u8) style];
}

/* @implements main:02015588 ds fontGlyph */
Glyph *fontGlyph(Font *self, u16 letter)
{
    s32 index = searchU16(self->codes, self->count, letter);

    if (index >= 0)
        return &self->glyphs[index];
    return NULL;
}

/* @implements main:020155A8 ds fontHas
   or needs no picture for it */
BOOL fontHas(u16 letter, Font *font)
{
    if (letter == ' ' || letter == LETTER_END || letter == 9 || letter == LETTER_LINE || letter == LETTER_PAGE || letter == 0xD)
        return TRUE;
    if (fontGlyph(font, letter) != NULL)
        return TRUE;
    return FALSE;
}

/* @implements main:020155E4 ds boxLoadChars
   an empty character, a full one and a round corner, in one colour */
void boxLoadChars(void *set, s32 colour)
{
    DrawnBg *bg = boxBackground(set);
    u8 *chars;

    if (bg->flags & 0x20) {
        chars = (u8 *) heapAlloc(0xC0, 0x1E);
        for (s32 i = 0; i < 0xC0; i++) {
            if (boxCharBits[i >> 3] & (0x80 >> (i & 7)))
                chars[i] = colour;
        }
        DC_StoreRange(chars, 0xC0);
    } else {
        chars = (u8 *) heapAlloc(0x60, 0x1E);
        for (s32 i = 0; i < 0xC0; i++) {
            if (boxCharBits[i >> 3] & (0x80 >> (i & 7)))
                chars[i >> 1] |= colour << ((i & 1) << 2);
        }
        DC_StoreRange(chars, 0x60);
    }
    DC_WaitWriteBufferEmpty();
    drawnBgSetChars(bg, chars, 3);
    heapFree(chars);
}

/* @implements main:02015688 ds boxDraw
   a rectangle with round corners, given in points */
void boxDraw(s32 left, s32 top, s32 right, s32 bottom, void *set, u16 palette)
{
    DrawnBg *bg = boxBackground(set);
    s32 x, y;

    left >>= 3;
    top >>= 3;
    right >>= 3;
    bottom >>= 3;
    palette <<= 12;
    for (y = top; y < bottom; y++) {
        for (x = left; x < right; x++)
            drawnBgSetChar(bg, x, y, (u16) (palette | 1));
    }
    drawnBgSetChar(bg, left, top, (u16) (palette | 2));
    drawnBgSetChar(bg, right - 1, top, (u16) (palette | 0x402));
    drawnBgSetChar(bg, left, bottom - 1, (u16) (palette | 0x802));
    drawnBgSetChar(bg, right - 1, bottom - 1, (u16) (palette | 0xC02));
}

/* @implements main:02015758 ds boxClear */
void boxClear(void *set)
{
    drawnBgClear(boxBackground(set));
}

/* @implements main:02015764 ds boxBackground */
DrawnBg *boxBackground(void *set)
{
    DrawnBg *bg;

    for (s32 i = 0; i < 4; i++) {
        bg = bgSetGet(set, i);
        if (bg != NULL && (bg->flags & 0x80))
            break;
    }
    return bg;
}

/* @implements main:02015788 ds gameTextInit */
GameText *gameTextInit(GameText *self, const u16 *letters)
{
    self->letters = (u16 *) heapAlloc((textLength(letters) + 1) * sizeof(u16), 0x12);
    textCopy(letters, self->letters);
    return self;
}

/* five X's in a row begin there, and the text is long enough for them */
static inline BOOL textIsMark(const u16 *letters, s32 at, s32 length)
{
    BOOL found = FALSE;

    if (letters[at] == 'X' && at + 5 <= length) {
        found = TRUE;
        for (s32 i = 1; i < 5; i++) {
            if (letters[at + i] != 'X') {
                found = FALSE;
                break;
            }
        }
    }
    return found;
}

/* @implements main:020157AC ds gameTextInitInsert
   puts a word in place of every XXXXX. The X's are looked for at the place written to, not the one read from: right only as long
   as the word has five letters or stands at the end, the game's mistake */
GameText *gameTextInitInsert(GameText *self, const u16 *letters, const u16 *insert)
{
    s32 length = textLength(letters);
    s32 to, from;

    self->letters = (u16 *) heapAlloc((length + 1) * sizeof(u16), 0x12);
    to = 0;
    from = 0;
    while (letters[to] != LETTER_END && letters[to] != LETTER_PAGE) {
        if (textIsMark(letters, to, length)) {
            for (s32 i = 0; insert[i] != LETTER_END && insert[i] != LETTER_PAGE; i++) {
                self->letters[to] = insert[i];
                to++;
            }
            from += 5;
        } else {
            self->letters[to] = letters[from];
            to++;
            from++;
        }
    }
    self->letters[to] = LETTER_END;
    return self;
}

/* @implements main:02015840 ds gameTextDestroy */
GameText *gameTextDestroy(GameText *self)
{
    heapFree(self->letters);
    self->letters = NULL;
    return self;
}

/* @implements main:02015854 ds gameTextWrap
   breaks the lines at spaces so that none is wider than that */
void gameTextWrap(GameText *self, s32 width, u32 style)
{
    s32 at = 0;
    s32 x = 0;
    s32 extra = 0;
    Font *font = fontGet(style);
    BOOL done = FALSE;
    u16 letter;
    const u16 *from;
    u16 *to;
    u16 before[0x200];
    u16 after[0x200];

    textCopy(self->letters, before);
    from = before;
    to = after;
    do {
        letter = *from;
        if (letter >= 0x20u) {
            Glyph *glyph = glyphOrFallback(font, letter);

            x += glyph->width;
            extra = font->width - glyph->width;
        }
        if ((letter == ' ' || letter == LETTER_END || letter == LETTER_PAGE || letter == LETTER_LINE) && x + extra > width) {
            s32 back = at - 1;

            x = 0;
            while (after[back] != ' ') {
                Glyph *glyph = glyphOrFallback(font, after[back]);

                x += glyph->width;
                extra = font->width - glyph->width;
                back--;
            }
            after[back] = LETTER_LINE;
        }
        *to = letter;
        if (letter == LETTER_END || letter == LETTER_PAGE) {
            done = TRUE;
        } else {
            from++;
            to++;
            at++;
        }
        if (letter == LETTER_LINE)
            x = 0;
    } while (!done);
    after[at] = LETTER_END;
    textLength(self->letters);
    textCopy(after, self->letters);
}

/* @implements main:02015978 ds gameTextCut
   shortens a line to that width at a space; the rest may be kept. TRUE when it was too long */
BOOL gameTextCut(GameText *self, s32 width, u32 style, u16 *rest)
{
    s32 at = 0;
    s32 x = 0;
    Font *font = fontGet(style);

    for (;;) {
        u16 letter = self->letters[at];

        x += glyphOrFallback(font, letter)->width;
        if (letter == ' ' || letter == LETTER_PAGE || letter == LETTER_END) {
            if (x > width) {
                at--;
                while (self->letters[at] != ' ')
                    at--;
                if (rest != NULL)
                    textCopy(&self->letters[at + 1], rest);
                self->letters[at] = LETTER_END;
                return TRUE;
            }
            if (letter == LETTER_END)
                return FALSE;
        }
        at++;
    }
}

/* @implements main:02015A10 ds gameTextLength */
s32 gameTextLength(GameText *self)
{
    return textLength(self->letters);
}

/* @implements main:02015A1C ds textFlowInit */
TextFlow *textFlowInit(TextFlow *self)
{
    *(void **) self = vtTextFlow;
    self->delay = 2;
    self->wait = 0;
    self->text = NULL;
    self->unread = 1;
    return self;
}

/* @implements main:02015A40 ds textFlowDestroy */
TextFlow *textFlowDestroy(TextFlow *self)
{
    GameText *text;

    *(void **) self = vtTextFlow;
    text = self->text;
    if (text != NULL) {
        gameTextDestroy(text);
        objectFree(text);
    }
    self->text = NULL;
    return self;
}

/* @implements main:02015A68 ds textFlowSetText */
void textFlowSetText(TextFlow *self, const u16 *letters, u32 style)
{
    GameText *text = (GameText *) objectNew(sizeof(GameText));

    if (text != NULL)
        text = gameTextInit(text, letters);
    self->text = text;
    self->font = fontGet(style);
    self->style = style;
    textFlowReplaceUnknown(self);
    textFlowMeasure(self);
    self->at = self->text->letters;
    self->x = textFlowLineStart(self, 0, self->style);
    self->y = 0;
    self->line = 0;
}

static inline u16 letterAt(const u16 *text) { return *text; }

/* @implements main:02015ABC ds textFlowReplaceUnknown
   letters the font does not have */
void textFlowReplaceUnknown(TextFlow *self)
{
    if (self->text != NULL) {
        for (u16 *p = self->text->letters; letterAt(p) != LETTER_END; p++) {
            if (!fontHas(*p, self->font) && !letterIsBreak(*p) && !LETTER_IS_SYMBOL(*p))
                *p = self->font->fallback;
        }
    }
}

static inline BOOL atEnd(TextFlow *self)
{
    BOOL end = TRUE;

    if (*self->at != LETTER_END && *self->at != LETTER_PAGE)
        end = FALSE;
    return end;
}

/* @implements main:02015B08 ds textFlowAtEnd */
BOOL textFlowAtEnd(TextFlow *self)
{
    return atEnd(self);
}

/* @implements main:02015B1C ds textFlowStep
   draws one letter; TRUE when there is none left */
BOOL textFlowStep(TextFlow *self)
{
    u16 letter = *self->at;

    if (atEnd(self))
        return TRUE;
    if (letter == LETTER_LINE) {
        self->line++;
        self->y += self->font->height;
        self->x = textFlowLineStart(self, self->line, self->style);
    } else if (LETTER_IS_SYMBOL(letter)) {
        self->drawSymbol(letter - LETTER_SYMBOL);
    } else {
        self->drawLetter(self->at, self->font);
    }
    self->at++;
    return FALSE;
}

/* @implements main:02015BA4 ds textFlowDrawAll */
void textFlowDrawAll(TextFlow *self)
{
    while (!textFlowStep(self))
        ;
}

/* @implements main:02015BB4 ds textFlowDrawNext
   for once a frame; TRUE when all is there */
BOOL textFlowDrawNext(TextFlow *self)
{
    if (self->wait == 0) {
        if (textFlowStep(self))
            return TRUE;
        self->wait = self->delay;
        return FALSE;
    }
    self->wait--;
    return FALSE;
}

/* @implements main:02015BEC ds textFlowMeasure */
void textFlowMeasure(TextFlow *self)
{
    const u16 *p = self->text->letters;
    u16 width = 0;
    Font *font = self->font;
    u16 line = 0;
    s32 last = 0;
    s32 widest = 0;
    s32 height = 0;

    for (;; p++) {
        if (*p == LETTER_END || *p == LETTER_PAGE || *p == LETTER_LINE) {
            height += font->height;
            if (width > widest) {
                widest = width;
                self->paperWidth = width + (font->width - last);
            }
            self->lineWidth[line] = width;
            line++;
            width = 0;
            if (*p != LETTER_END)
                continue;
            break;
        } else if (LETTER_IS_SYMBOL(*p)) {
            width += symbolWidth(*p);
        } else {
            last = fontGlyph(font, *p)->width;
            width += last;
        }
    }
    self->width = widest;
    self->height = height;
}

/* @implements main:02015C88 ds textFlowLineStart */
s32 textFlowLineStart(TextFlow *self, s32 line, u32 style)
{
    if (!(style & TEXT_ALIGNED))
        return 0;
    if (style & TEXT_CENTRE)
        return (self->width - self->lineWidth[line]) >> 1;
    return self->width - self->lineWidth[line];
}

/* @implements main:02015CB4 ds textCopy */
void textCopy(const u16 *from, u16 *to)
{
    s32 i;

    for (i = 0; from[i] != LETTER_END && from[i] != LETTER_PAGE; i++)
        to[i] = from[i];
    to[i] = LETTER_END;
}

/* @implements main:02015CD8 ds textLength */
s32 textLength(const u16 *text)
{
    s32 length = 0;

    while (*text != LETTER_END) {
        text++;
        length++;
    }
    return length;
}

/* @implements main:02015CF0 ds textAppend
   if there is room for both in that many bytes */
void textAppend(const u16 *from, u16 *to, u32 size)
{
    s32 length = textLength(from);
    s32 at = textLength(to);

    if (size >= (length + at + 1) * sizeof(u16))
        textCopy(from, to + at);
}

/* @implements main:02015D1C ds textFromAscii */
void textFromAscii(const char *from, u16 *to)
{
    s32 i;

    for (i = 0; from[i] != 0; i++)
        to[i] = from[i];
    to[i] = LETTER_END;
}

/* @implements main:02015D40 ds textFromNumber */
void textFromNumber(s32 number, u16 *to)
{
    s32 powers[9];
    s32 power, count;

    if (number < 0) {
        *to++ = '-';
        number = -number;
    }
    power = 10;
    count = 0;
    while (power <= number) {
        powers[count] = power;
        power *= 10;
        count++;
    }
    while (--count >= 0) {
        s32 digit = divideTo11(number, powers[count]);

        number -= digit * powers[count];
        *to++ = digit + '0';
    }
    to[0] = number + '0';
    to[1] = LETTER_END;
}

/* @implements main:02015D9C ds textFromNumber64 */
void textFromNumber64(u64 number, u16 *to)
{
    u64 powers[20];
    u64 power = 10;
    s32 count = 0;

    while (number >= power) {
        powers[count] = power;
        power *= 10;
        count++;
    }
    while (--count >= 0) {
        reg_CP_DIVCNT = 2;
        *(u64 *) 0x04000290 = number;
        *(u64 *) 0x04000298 = powers[count];
        while (reg_CP_DIVCNT & 0x8000)
            ;
        u16 digit = *(volatile s8 *) 0x040002A0;
        number -= digit * powers[count];
        *to++ = digit + '0';
    }
    to[0] = number + '0';
    to[1] = LETTER_END;
}

/* @implements main:02015E64 ds textGet
   a text of the language chosen, by its number; without it "???", or nothing if asked quietly */
u16 *textGet(s32 id, BOOL quiet)
{
    TextFile *file;
    s32 *offsets;
    s32 index;

    textLastNumber = -1;
    file = (TextFile *) assetFind(gTextFiles[gameLanguage]);
    if (file != NULL) {
        s32 offset;

        offsets = &file->ids[file->count];
        index = sortedFind(file->ids, file->count, id);
        if (index < 0) {
            if (quiet)
                return NULL;
            return textMissing;
        }
        offset = offsets[index];
        textLastNumber = id;
        return (u16 *) ((u8 *) file + offset);
    }
    return NULL;
}

/* @implements main:02015EC4 ds timeToAscii
   minutes, seconds and frames, 00:00:00 to 59:59:59 */
void timeToAscii(s32 time, char *out)
{
    s32 minutes, seconds, rest, tens;

    if (time > 0x34BBF)
        time = 0x34BBF;
    minutes = divideTo59(time, 3600);
    time -= minutes * 3600;
    seconds = divideTo59(time, 60);
    rest = FX_MulFunc(time - seconds * 60, FX_ONE);
    tens = divideTo11(minutes, 10);
    minutes -= tens * 10;
    out[0] = tens + '0';
    out[1] = minutes + '0';
    out[2] = ':';
    tens = divideTo11(seconds, 10);
    out[3] = tens + '0';
    out[4] = seconds - tens * 10 + '0';
    out[5] = ':';
    tens = divideTo11(rest, 10);
    out[6] = tens + '0';
    out[7] = rest - tens * 10 + '0';
    out[8] = 0;
}

/* @implements main:02015F58 ds longTimeToAscii
   the same with up to 999 minutes */
void longTimeToAscii(u32 time, char *out)
{
    u32 minutes, seconds;
    s32 tens, ones;

    if (time > 0x36EE7F)
        time = 0x36EE7F;
    minutes = divideS32(time, 3600);
    time -= minutes * 3600;
    seconds = divideTo59(time, 60);
    time -= seconds * 60;
    if (minutes > 99) {
        s32 hundreds = divideTo11(minutes, 100);

        tens = divideTo11(minutes - hundreds * 100, 10);
        ones = minutes - tens * 10 - hundreds * 100;
        *out++ = hundreds + '0';
    } else {
        tens = divideTo11(minutes, 10);
        ones = minutes - tens * 10;
    }
    out[0] = tens + '0';
    out[1] = ones + '0';
    out[2] = ':';
    tens = divideTo11(seconds, 10);
    out[3] = tens + '0';
    out[4] = seconds - tens * 10 + '0';
    out[5] = ':';
    tens = divideTo11(time, 10);
    out[6] = tens + '0';
    out[7] = time - tens * 10 + '0';
    out[8] = 0;
}

/* @implements main:02016018 ds letterIsBreak */
BOOL letterIsBreak(u16 letter)
{
    if (letter == LETTER_PAGE || letter == LETTER_LINE)
        return TRUE;
    return FALSE;
}

/* @implements main:02016028 ds textWidth */
s32 textWidth(const u16 *text, u32 style)
{
    Font *font = fontGet(style);
    s32 width = 0;

    textMeasure(text, font, &width, NULL);
    return width;
}

/* @implements main:02016048 ds textHeight */
s32 textHeight(const u16 *text, u32 style)
{
    Font *font = fontGet(style);
    s32 height = 0;

    textMeasure(text, font, NULL, &height);
    return height;
}

/* @implements main:02016068 ds textMeasure
   either result may be left out */
void textMeasure(const u16 *text, Font *font, s32 *widthOut, s32 *heightOut)
{
    s32 widest = 0;
    s32 width = 0;
    s32 height = font->height;

    for (; *text != LETTER_END && *text != LETTER_PAGE; text++) {
        if (*text == LETTER_LINE) {
            if (width > widest)
                widest = width;
            width = 0;
            height += font->height;
        } else if (LETTER_IS_SYMBOL(*text)) {
            width += symbolWidth(*text);
        } else {
            width += glyphOrFallback(font, *text)->width;
        }
    }
    if (width > widest)
        widest = width;
    if (widthOut != NULL)
        *widthOut = widest;
    if (heightOut != NULL)
        *heightOut = height;
}

/* @implements main:020160EC ds textCountBreaks */
s32 textCountBreaks(u16 *text)
{
    s32 count = 0;

    for (; letterAt(text) != LETTER_END; text++) {
        if (*text == LETTER_PAGE || *text == LETTER_LINE)
            count++;
    }
    return count;
}

/* @implements main:0201610C ds textAfterBreak
   the place behind the nth line or page break; -1 when there are fewer */
s32 textAfterBreak(u16 *text, s32 n)
{
    s32 i = 0;
    s32 count = 0;

    for (; letterAt(text) != LETTER_END; text++, i++) {
        if (*text == LETTER_PAGE || *text == LETTER_LINE) {
            count++;
            if (count == n)
                return i + 1;
        }
    }
    return -1;
}

/* @implements main:02016140 ds letterUpper */
u16 letterUpper(u16 letter)
{
    if (letter >= 'a' && letter <= 'z') {
        u16 index = letter - 'a';

        letter = index + 'A';
    }
    return letter;
}

}
