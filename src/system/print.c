/* print.c: text formatting, and the debug print: text gathered during a frame and drawn over the
 * picture at its end, in three small fonts of 32 characters each. Colours, places and digits of one
 * width are bytes above 0x80 in the text.
 */
#include "game.h"
#include "testprint.h"

#define FONTS 3
#define BUFFER_SIZE 0x900
#define BUFFER_FULL 2048
#define LINE_HEIGHT 10
#define SPACE_WIDTH 6
#define TAB_WIDTH 32
#define DIGIT_WIDTH 7                   /* of every character of a number */
#define G_IM_FMT_IA 3
#define G_IM_SIZ_8b 1
#define G_SETENVCOLOR 0xfb
#define CLAMP 2

/* commands in the text, with what follows them */
#define TEXT_COLOUR 0x81                /* r, g, b, a */
#define TEXT_PLACE 0x82                 /* x, y, two bytes each, the lower first */
#define TEXT_NUMBER_END 0x83
#define TEXT_NUMBER 0x84
#define TEXT_BACKGROUND 0x85            /* r, g, b, a */

typedef char *va_list;
#define va_start(list, last) (list = (char *) &last + sizeof(last))
#define va_word(list, type) (((type *) (list = (char *) ((((s32) list + 3) & -4) + 4)))[-1])
#define va_long(list, type) (((type *) (list = (char *) ((((s32) list + 7) & -8) + 8)))[-1])
/* the two low bits of the list can say that numbers were passed in registers; nothing sets them */
#define va_double(list)                                                                             \
    (((f64 *) (((s32) list & 1)   ? (list += 7, list - 22)                                          \
               : ((s32) list & 2) ? (list += 10, list - 40)                                         \
                                  : (list = (char *) ((((s32) list + 7) & -8) + 8))))[-1])

typedef struct {
    u8 start;                   /* first column in the font's picture */
    u8 end;
} Glyph;

typedef struct {
    Glyph glyph[32];
} FontGlyphs;

extern s32 gPrintMarkNumbers;           /* the formatter puts TEXT_NUMBER round numbers */
extern FontGlyphs gPrintGlyphs[FONTS];
extern Gfx gPrintDL[];
extern Texture *gPrintFont0;            /* characters 33 to 63 */
extern Texture *gPrintFont1;            /* 64 to 95 */
extern Texture *gPrintFont2;            /* 96 to 127 */
extern u16 gPrintX;
extern u16 gPrintY;
extern u16 gPrintBackLeft;              /* where the background of this piece begins */
extern u16 gPrintBackTop;
extern s32 gPrintInNumber;
extern s32 gPrintDrawText;              /* 0: the backgrounds, 1: the text */
extern s32 gPrintMarginLeft;
extern s32 gPrintMarginRight;
extern s32 gPrintMarginTop;
extern s32 gPrintMarginBottom;
extern s32 gPrintFontLoaded;
extern u16 gPrintWidth;
extern u16 gPrintHeight;
extern u8 gPrintBuffer[BUFFER_SIZE];
extern u8 *gPrintCursor;

u32 videoGetSize(void);
void rcpStartDrawing(Gfx **dlist);
Texture *textureLoad(s32 texture);

s32 printFormatList(char *s, const char *format, va_list args);
s32 printDrawPiece(Gfx **dlist, u8 *text);
void printDrawBackground(Gfx **dlist, u32 left, u32 top, u32 right, u32 bottom);
s32 printDrawCharacter(Gfx **dlist, s32 c);
void printSetMargins(void);
void printGoHome(void);
void printNewLine(void);

/* @implements 0x800B4940 us printDigits
   WHAT IT DOES: a number's digits
   HOW: from the last to the first, backwards from the given end; nothing for 0
   WAITS: no
   entry: value, end of the room, base, capitals or not; exit: the first digit */
char *printDigits(u64 value, char *end, u32 base, s32 capitals) {
    char *digits;
    char *s;

    digits = capitals ? "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ" : "0123456789abcdefghijklmnopqrstuvwxyz";
    s = end;
    while (value > 0) {
        *--s = digits[value % base];
        value /= base;
    }
    return s;
}

/* @implements 0x800B4A08 us printMarkNumbers
   WHAT IT DOES: has numbers marked in formatted text, for the debug print
   HOW: sets the flag printFormatList looks at
   WAITS: no
   entry: on or off; exit: gPrintMarkNumbers */
void printMarkNumbers(s32 mark) {
    gPrintMarkNumbers = mark;
}

/* @implements 0x800B4A14 us printFormat
   WHAT IT DOES: formats text into memory
   HOW: printFormatList
   WAITS: no
   entry: where to, format, values; exit: the length (unreached) */
s32 printFormat(char *s, const char *format, ...) {
    va_list args;

    va_start(args, format);
    return printFormatList(s, format, args);
}

/* one character out */
#define OUT(c)         \
    {                  \
        done++;        \
        *s++ = (c);    \
    }

/* @implements 0x800B4A40 us printFormatList
   WHAT IT DOES: formats text into memory, with the values in a list
   HOW: the usual flags, width, precision and sizes; i d o u x X e E f c s p n. An L also goes for
   ll. %g writes nothing and does not take its value, so that all after it are wrong
   WAITS: no
   entry: where to, format, list; exit: the length */
s32 printFormatList(char *s, const char *format, va_list args) {
    const char *f;
    char *w;
    s32 done = 0;
    char isShort;
    char isLong;
    char isLongLong;
    char space;
    char showSign;
    char left;
    char alternative;
    char pad;
    s32 width;
    s32 prec;
    char isNegative;
    char fc;
    u32 base;
    u64 num;
    s64 signedNum;
    char *string;
    char work[128];
    char *workEnd;
    s32 length;                         /* of the whole %e; in %f 1 for a negative value */
    s32 i;                              /* a digit, or the digits before the point */
    f64 round;
    f64 tens;
    f64 place;
    union {
        f64 value;
        s8 sign;                        /* the first byte: below 0 for a negative value */
    } fpnum;                            /* of %e */
    s32 negative;                       /* 1 for a negative %e; in %f the whole length */
    s32 exp;
    s32 unused[3];

    f = format;
    while (*f != '\0') {
        if (*f != '%') {
            while (*f != '%' && *f != '\0') {
                OUT(*f);
                f++;
            }
            continue;
        }
        f++;
        if (*f == '%') {
            f++;
            OUT('%');
            continue;
        }
        alternative = 0;
        left = 0;
        showSign = 0;
        space = 0;
        pad = ' ';
        width = 0;
        prec = -1;
        isLongLong = 0;
        isLong = 0;
        isShort = 0;
        while (*f == ' ' || *f == '+' || *f == '-' || *f == '#' || *f == '0') {
            switch (*f++) {
                case ' ':
                    space = 1;
                    break;
                case '+':
                    showSign = 1;
                    break;
                case '-':
                    left = 1;
                    break;
                case '#':
                    alternative = 1;
                    break;
                case '0':
                    pad = '0';
                    break;
            }
        }
        if (left) {
            pad = ' ';
        }
        if (*f == '*') {
            width = va_word(args, s32);
            f++;
            if (width < 0) {
                width = -width;
                left = 1;
            }
        } else {
            while (*f >= '0' && *f <= '9') {
                width *= 10;
                width += *f++ - '0';
            }
        }
        if (*f == '.') {
            f++;
            if (*f == '*') {
                prec = va_word(args, s32);
                f++;
                if (prec < 0) {
                    prec = -1;
                }
            } else if (*f >= '0' && *f <= '9') {
                prec = 0;
                while (*f >= '0' && *f <= '9') {
                    prec *= 10;
                    prec += *f++ - '0';
                }
            }
        }
        while (*f == 'h' || *f == 'l' || *f == 'L' || *f == 'Z' || *f == 'q') {
            switch (*f++) {
                case 'h':
                    isShort = 1;
                    break;
                case 'l':
                    if (isLong) {
                        isLongLong = 1;
                    } else {
                        isLong = 1;
                    }
                    break;
                case 'L':
                    isLongLong = 1;
                    break;
                case 'Z':
                    isLong = 1;
                    break;
                case 'q':
                    isLongLong = 1;
                    break;
            }
        }
        fc = *f++;
        switch (fc) {
            case 'i':
            case 'd':
                base = 10;
                if (isLongLong) {
                    signedNum = va_long(args, s64);
                } else if (isLong) {
                    signedNum = va_word(args, long);
                } else if (!isShort) {
                    signedNum = va_word(args, s32);
                } else {
                    signedNum = (s16) va_word(args, s32);
                }
                isNegative = signedNum < 0;
                num = isNegative ? -signedNum : signedNum;
                goto number;
            case 'u':
                base = 10;
                goto unsignedNumber;
            case 'o':
                base = 8;
                goto unsignedNumber;
            case 'X':
                base = 16;
                goto unsignedNumber;
            case 'x':
                base = 16;
            unsignedNumber:
                showSign = 0;
                space = 0;
                isNegative = 0;
                if (isLongLong) {
                    num = va_long(args, u64);
                } else if (isLong) {
                    num = va_word(args, unsigned long);
                } else if (!isShort) {
                    num = va_word(args, u32);
                } else {
                    num = (u16) va_word(args, u32);
                }
            number:
                if (gPrintMarkNumbers) {
                    OUT(TEXT_NUMBER);
                }
                workEnd = &work[sizeof(work) - 1];
                if (prec >= 0) {
                    pad = ' ';
                }
                if (prec == -1) {
                    prec = 1;
                }
                w = printDigits(num, workEnd + 1, base, fc == 'X') - 1;
                width -= workEnd - w;
                prec -= workEnd - w;
                if (alternative && base == 8 && prec <= 0) {
                    *w-- = '0';
                    width--;
                }
                if (prec > 0) {
                    width -= prec;
                    while (prec-- > 0) {
                        *w-- = '0';
                    }
                }
                w++;
                if (alternative && base == 16) {
                    width -= 2;
                }
                if (isNegative || showSign || space) {
                    width--;
                }
                if (!left && pad == ' ') {
                    while (width-- > 0) {
                        OUT(' ');
                    }
                }
                if (isNegative) {
                    OUT('-');
                } else if (showSign) {
                    OUT('+');
                } else if (space) {
                    OUT(' ');
                }
                if (alternative && base == 16) {
                    OUT('0');
                    OUT(fc);
                }
                if (!left && pad == '0') {
                    while (width-- > 0) {
                        if (width != 0);        /* a test that left no code */
                        OUT('0');
                    }
                }
                while (w <= workEnd) {
                    OUT(*w++);
                }
                if (left) {
                    while (width-- > 0) {
                        OUT(' ');
                    }
                }
                break;
            case 'e':
            case 'E':
                negative = 0;
                if (gPrintMarkNumbers) {
                    OUT(TEXT_NUMBER);
                }
                if (prec < 0) {
                    prec = 6;
                }
                if (isShort) {
                    fpnum.value = va_word(args, f32);
                } else {
                    fpnum.value = va_double(args);
                }
                if (fpnum.sign < 0) {
                    negative = 1;
                    fpnum.value = -fpnum.value;
                }
                if (fpnum.value == 0.0) {
                    exp = 0;
                    tens = 1.0;
                } else if (fpnum.value < 1.0) {
                    exp = 0;
                    tens = 1.0;
                    while (fpnum.value < tens) {
                        tens /= 10.0;
                        exp--;
                    }
                }
                if (fpnum.value >= 1.0) {
                    exp = 0;
                    tens = 1.0;
                    place = 10.0;
                    while (fpnum.value >= place) {
                        tens = place;
                        place *= 10.0;
                        exp++;
                    }
                }
                round = tens * 0.5;
                for (i = prec; i > 0; i--) {
                    round /= 10.0;
                }
                fpnum.value += round;
                if (fpnum.value >= tens * 10.0) {
                    tens *= 10.0;
                    exp++;
                }
                length = (negative || showSign || space) + (prec > 0 || alternative) + prec + (exp >= 100) + 5;
                if (!left && pad == ' ') {
                    while (width-- > length) {
                        OUT(pad);
                    }
                }
                if (negative != 0) {
                    OUT('-');
                } else if (showSign) {
                    OUT('+');
                } else if (space) {
                    OUT(' ');
                }
                if (!left && pad == '0') {
                    while (width-- > length) {
                        OUT(pad);
                    }
                }
                i = '0';
                while (fpnum.value >= tens) {
                    fpnum.value -= tens;
                    i++;
                }
                OUT(i);
                tens /= 10.0;
                if (prec > 0 || alternative) {
                    OUT('.');
                }
                while (prec > 0) {
                    i = '0';
                    while (fpnum.value >= tens) {
                        fpnum.value -= tens;
                        i++;
                    }
                    OUT(i);
                    tens /= 10.0;
                    prec--;
                }
                OUT(fc);
                if (exp < 0) {
                    exp = -exp;
                    OUT('-');
                } else {
                    if (exp != 0);              /* a test that left no code */
                    OUT('+');
                }
                if (exp >= 100) {
                    i = exp / 100 + '0';
                    if (i > '9');               /* a test that left no code */
                    OUT(i);
                }
                OUT((exp / 10) % 10 + '0');
                OUT(exp % 10 + '0');
                if (left) {
                    while (width-- > length) {
                        OUT(' ');
                    }
                }
                break;
            case 'g':
            case 'G':
                break;
            case 'f': {
                f64 fixed;
                f64 round;
                f64 tens;
                f64 place;

                round = 1.0;
                length = 0;
                tens = 10.0;
                if (gPrintMarkNumbers) {
                    OUT(TEXT_NUMBER);
                }
                if (prec < 0) {
                    prec = 6;
                }
                for (i = 0; i < prec; i++) {
                    round /= 10.0;
                }
                if (isShort) {
                    fixed = va_word(args, f32);
                } else {
                    fixed = va_double(args);
                }
                if (fixed < 0.0) {
                    length = 1;
                    fixed = -fixed;
                }
                fixed += round * 0.5;
                i = 1;
                place = 1.0;
                while (fixed >= tens) {
                    place = tens;
                    tens *= 10.0;
                    i++;
                }
                negative = (length || showSign || space) + (prec > 0 || alternative) + i + prec;
                if (!left && pad == ' ') {
                    while (width-- > negative) {
                        OUT(pad);
                    }
                }
                if (length != 0) {
                    OUT('-');
                } else if (showSign) {
                    OUT('+');
                } else if (space) {
                    OUT(' ');
                }
                if (!left && pad == '0') {
                    while (width-- > negative) {
                        OUT(pad);
                    }
                }
                do {
                    i = '0';
                    while (fixed >= place) {
                        fixed -= place;
                        i++;
                    }
                    OUT(i);
                    place /= 10.0;
                } while (place >= 1.0);
                if (prec > 0 || alternative) {
                    OUT('.');
                }
                while (prec > 0) {
                    i = '0';
                    while (fixed >= place) {
                        fixed -= place;
                        i++;
                    }
                    OUT(i);
                    place /= 10.0;
                    prec--;
                }
                if (left) {
                    while (width-- > negative) {
                        OUT(' ');
                    }
                }
                break;
            }
            case 'c':
                num = va_word(args, s32);
                if (!left) {
                    while (--width > 0) {
                        OUT(pad);
                    }
                }
                OUT(num);
                if (left) {
                    while (--width > 0) {
                        OUT(' ');
                    }
                }
                break;
            case 's': {
                s32 count;

                string = va_word(args, char *);
                if (string == NULL) {
                    if (prec == -1 || prec >= 6) {
                        string = "(null)";
                        count = 6;
                    } else {
                        string = "";
                        count = 0;
                    }
                } else {
                    count = strlen(string);
                }
                if (prec != -1 && prec < count) {
                    count = prec;
                }
                width -= count;
                if (!left) {
                    while (width-- > 0) {
                        OUT(' ');
                    }
                }
                while (count-- > 0) {
                    OUT(*string++);
                }
                if (left) {
                    while (width-- > 0) {
                        OUT(' ');
                    }
                }
                break;
            }
            case 'p': {
                void *pointer;
                char *nil;

                pointer = va_word(args, void *);
                if (pointer != NULL) {
                    base = 16;
                    fc = 'x';
                    alternative = 1;
                    num = (u32) pointer;
                    isNegative = 0;
                    goto number;
                }
                width -= 5;
                if (!left) {
                    while (width-- > 0) {
                        OUT(' ');
                    }
                }
                nil = "(nil)";
                while (*nil != '\0') {
                    OUT(*nil);
                    nil++;
                }
                if (left) {
                    while (width-- > 0) {
                        OUT(' ');
                    }
                }
                break;
            }
            case 'n':
                if (isLongLong) {
                    s64 *count = va_word(args, s64 *);

                    *count = done;
                } else if (isLong) {
                    long *count = va_word(args, long *);

                    *count = done;
                } else if (!isShort) {
                    s32 *count = va_word(args, s32 *);

                    *count = done;
                } else {
                    s16 *count = va_word(args, s16 *);

                    *count = done;
                }
                break;
            default:
                break;
        }
        if (gPrintMarkNumbers) {
            OUT(TEXT_NUMBER_END);
        }
    }
    *s = '\0';
    return done;
}

/* @implements 0x800B5E88 us printInit
   WHAT IT DOES: loads the debug print's fonts and empties its text
   HOW: textures 0 to 2
   WAITS: for the DMA
   entry: nothing; exit: ready */
void printInit(void) {
    gPrintFont0 = textureLoad(0);
    gPrintFont1 = textureLoad(1);
    gPrintFont2 = textureLoad(2);
    gPrintCursor = gPrintBuffer;
}

/* @implements 0x800B5EDC us printText
   WHAT IT DOES: adds formatted text to the debug print
   HOW: drawn at the end of the frame; nothing more once 2048 bytes are full
   WAITS: no
   entry: format, values; exit: 0, -1 when full */
s32 printText(const char *format, ...) {
    va_list args;
    s32 length;

    va_start(args, format);
    if (gPrintCursor - gPrintBuffer > BUFFER_FULL) {
        testPrint("*** diPrintf Error *** ---> Out of string space. (Print less text!)\n");
        return -1;
    }
    printMarkNumbers(TRUE);
    length = printFormatList((char *) gPrintCursor, format, args);
    printMarkNumbers(FALSE);
    if (length > 0) {
        gPrintCursor += length + 1;
    }
    return 0;
}

/* @implements 0x800B5F78 us printDraw
   WHAT IT DOES: draws the debug print's text and empties it
   HOW: twice through all pieces: the backgrounds, then the characters
   WAITS: no
   entry: display list; exit: the list, longer */
void printDraw(Gfx **dlist) {
    u8 *text;
    u32 size;

    rcpStartDrawing(dlist);
    size = videoGetSize();
    gPrintHeight = size >> 16;
    gPrintWidth = size & 0xFFFF;
    gDPSetScissor((*dlist)++, G_SC_NON_INTERLACE, 0, 0, gPrintWidth, gPrintHeight);
    printSetMargins();
    gSPDisplayList((*dlist)++, gPrintDL);
    text = gPrintBuffer;
    printGoHome();
    gPrintFontLoaded = -1;
    gPrintInNumber = FALSE;
    gPrintBackLeft = gPrintX;
    gPrintBackTop = gPrintY;
    while (text != gPrintCursor) {
        gPrintDrawText = FALSE;
        text += printDrawPiece(dlist, text);
    }
    text = gPrintBuffer;
    printDrawBackground(dlist, gPrintBackLeft, gPrintBackTop, gPrintX, gPrintY + LINE_HEIGHT);
    printGoHome();
    gPrintFontLoaded = -1;
    gPrintInNumber = FALSE;
    while (text != gPrintCursor) {
        gPrintDrawText = TRUE;
        text += printDrawPiece(dlist, text);
    }
    gPrintCursor = gPrintBuffer;
}

/* @implements 0x800B61E0 us printClear
   WHAT IT DOES: forgets the debug print's text
   HOW: goes back to the start of the buffer and of the screen
   WAITS: no
   entry: nothing; exit: empty (unreached) */
void printClear(void) {
    gPrintCursor = gPrintBuffer;
    printGoHome();
}

/* @implements 0x800B620C us printSetColour
   WHAT IT DOES: the colour of the text that follows
   HOW: a command in the text
   WAITS: no
   entry: red, green, blue, opacity; exit: the text */
void printSetColour(u8 r, u8 g, u8 b, u8 a) {
    *gPrintCursor = TEXT_COLOUR;
    gPrintCursor++;
    *gPrintCursor = r;
    gPrintCursor++;
    *gPrintCursor = g;
    gPrintCursor++;
    *gPrintCursor = b;
    gPrintCursor++;
    *gPrintCursor = a;
    gPrintCursor++;
    *gPrintCursor = '\0';
    gPrintCursor++;
}

/* @implements 0x800B62B4 us printSetBackground
   WHAT IT DOES: the colour behind the text that follows
   HOW: a command in the text
   WAITS: no
   entry: red, green, blue, opacity; exit: the text */
void printSetBackground(u8 r, u8 g, u8 b, u8 a) {
    *gPrintCursor = TEXT_BACKGROUND;
    gPrintCursor++;
    *gPrintCursor = r;
    gPrintCursor++;
    *gPrintCursor = g;
    gPrintCursor++;
    *gPrintCursor = b;
    gPrintCursor++;
    *gPrintCursor = a;
    gPrintCursor++;
    *gPrintCursor = '\0';
    gPrintCursor++;
}

/* @implements 0x800B635C us printSetPosition
   WHAT IT DOES: the place of the text that follows
   HOW: a command in the text; a coordinate with a low byte of any value is fine, the reader skips
   the four bytes
   WAITS: no
   entry: x, y in pixels; exit: the text */
void printSetPosition(u16 x, u16 y) {
    *gPrintCursor = TEXT_PLACE;
    gPrintCursor++;
    *gPrintCursor = x & 0xFF;
    gPrintCursor++;
    *gPrintCursor = (x >> 8) & 0xFF;
    gPrintCursor++;
    *gPrintCursor = y & 0xFF;
    gPrintCursor++;
    *gPrintCursor = (y >> 8) & 0xFF;
    gPrintCursor++;
    *gPrintCursor = '\0';
    gPrintCursor++;
}

/* @implements 0x800B63F4 us printTextWidth
   WHAT IT DOES: how wide formatted text would be
   HOW: adds up the characters' widths; new lines are not looked at. The marks round numbers are
   taken for characters of the last font
   WAITS: no
   entry: format, values, at most 255 characters; exit: pixels (unreached) */
s32 printTextWidth(const char *format, ...) {
    char *s;
    va_list args;
    s32 width;
    char text[256];
    s32 start;

    va_start(args, format);
    width = 0;
    printMarkNumbers(TRUE);
    printFormatList(text, format, args);
    printMarkNumbers(FALSE);
    for (s = text; *s != '\0'; s++) {
        switch (*s) {
            case '\n':
                break;
            case ' ':
                width += SPACE_WIDTH;
                break;
            default:
                if (*s < 64) {
                    gPrintFontLoaded = 0;
                    *s -= 33;
                } else if (*s < 96) {
                    gPrintFontLoaded = 1;
                    *s -= 64;
                } else if (*s < 128) {
                    gPrintFontLoaded = 2;
                    *s -= 96;
                }
                start = gPrintGlyphs[gPrintFontLoaded].glyph[*s].start;
                width += gPrintGlyphs[gPrintFontLoaded].glyph[*s].end - start;
                width++;
                break;
        }
    }
    return width;
}

/* @implements 0x800B653C us printDrawPiece
   WHAT IT DOES: draws one piece of the debug print's text, or its backgrounds
   HOW: follows the commands in it; a background is drawn when a line or piece ends
   WAITS: no
   entry: display list, text; exit: the piece's length with its end */
s32 printDrawPiece(Gfx **dlist, u8 *text) {
    u8 *start = text;
    s32 advance;
    s32 c;
    u8 r;
    u8 g;
    u8 b;
    u8 a;

    while ((c = *text++) != '\0') {
        advance = 0;
        switch (c) {
            case TEXT_NUMBER_END:
                gPrintInNumber = FALSE;
                break;
            case TEXT_NUMBER:
                gPrintInNumber = TRUE;
                break;
            case TEXT_COLOUR:
                r = text[0];
                g = text[1];
                b = text[2];
                a = text[3];
                text += 4;
                if (gPrintDrawText) {
                    gDPSetColor((*dlist)++, G_SETENVCOLOR,
                                _SHIFTL(r, 24, 8) | _SHIFTL(g, 16, 8) | _SHIFTL(b, 8, 8) | _SHIFTL(a, 0, 8));
                }
                break;
            case TEXT_BACKGROUND:
                r = text[0];
                g = text[1];
                b = text[2];
                a = text[3];
                text += 4;
                if (!gPrintDrawText) {
                    gDPSetPrimColor((*dlist)++, 0, 0, r, g, b, a);
                }
                break;
            case TEXT_PLACE:
                if (!gPrintDrawText) {
                    printDrawBackground(dlist, gPrintBackLeft, gPrintBackTop, gPrintX, gPrintY + LINE_HEIGHT);
                }
                gPrintX = text[0];
                gPrintX |= text[1] << 8;
                gPrintY = text[2];
                gPrintY |= text[3] << 8;
                text += 4;
                gPrintBackLeft = gPrintX;
                gPrintBackTop = gPrintY;
                break;
            case ' ':
                advance = SPACE_WIDTH;
                break;
            case '\n':
                if (!gPrintDrawText) {
                    printDrawBackground(dlist, gPrintBackLeft, gPrintBackTop, gPrintX, gPrintY + LINE_HEIGHT);
                }
                printNewLine();
                gPrintBackLeft = gPrintX;
                gPrintBackTop = gPrintY;
                break;
            case '\t':
                if (gPrintX % TAB_WIDTH == 0) {
                    advance = TAB_WIDTH;
                } else {
                    advance = TAB_WIDTH - gPrintX % TAB_WIDTH;
                }
                break;
            default:
                advance = printDrawCharacter(dlist, c);
                break;
        }
        if (gPrintInNumber && c >= 32 && c < 128) {
            advance = DIGIT_WIDTH;
        }
        gPrintX += advance;
        if (gPrintWidth - 16 < gPrintX) {
            if (!gPrintDrawText) {
                printDrawBackground(dlist, gPrintBackLeft, gPrintBackTop, gPrintX, gPrintY + LINE_HEIGHT);
            }
            printNewLine();
            gPrintBackLeft = gPrintX;
            gPrintBackTop = gPrintY;
        }
    }
    return text - start;
}

/* @implements 0x800B695C us printDrawBackground
   WHAT IT DOES: a rectangle in the background colour
   HOW: two pixels wider on both sides; nothing when it is empty
   WAITS: no
   entry: display list, the four sides; exit: the list, longer */
void printDrawBackground(Gfx **dlist, u32 left, u32 top, u32 right, u32 bottom) {
    if (!((left == right) | (top == bottom))) {
        if (left > 1) {
            left -= 2;
        }
        right += 2;
        gDPSetCombine((*dlist)++, 0xFFFFFF, 0xFFFDF6FB);
        gDPFillRectangle((*dlist)++, left, top, right, bottom);
    }
}

#define LOAD_FONT(font, texels, step, width8, right)                                                  \
    {                                                                                                 \
        gDPSetTextureImage((*dlist)++, G_IM_FMT_IA, G_IM_SIZ_16b, 1, OS_K0_TO_PHYSICAL((font) + 1));  \
        gDPSetTile((*dlist)++, G_IM_FMT_IA, G_IM_SIZ_16b, 0, 0, 7, 0, CLAMP, 0, 0, CLAMP, 0, 0);      \
        gDPLoadSync((*dlist)++);                                                                      \
        gDPLoadBlock((*dlist)++, 7, 0, 0, texels, step);                                              \
        gDPPipeSync((*dlist)++);                                                                      \
        gDPSetTile((*dlist)++, G_IM_FMT_IA, G_IM_SIZ_8b, width8, 0, 0, 0, CLAMP, 0, 0, CLAMP, 0, 0);  \
        gDPSetTileSize((*dlist)++, 0, 0, 0, (right) << 2, LINE_HEIGHT << 2);                          \
    }

/* @implements 0x800B69FC us printDrawCharacter
   WHAT IT DOES: draws one character
   HOW: loads its font first when another is loaded; only the width while backgrounds are drawn
   WAITS: no
   entry: display list, character; exit: its width */
s32 printDrawCharacter(Gfx **dlist, s32 c) {
    s32 start;
    s32 width;

    if (c < 64) {
        if (gPrintFontLoaded != 0) {
            if (gPrintDrawText) {
                LOAD_FONT(gPrintFont0, 1055, 86, 24, 191);
            }
            gPrintFontLoaded = 0;
        }
        c -= 33;
    } else if (c < 96) {
        if (gPrintFontLoaded != 1) {
            if (gPrintDrawText) {
                LOAD_FONT(gPrintFont1, 1363, 67, 31, 247);
            }
            gPrintFontLoaded = 1;
        }
        c -= 64;
    } else if (c < 128) {
        if (gPrintFontLoaded != 2) {
            if (gPrintDrawText) {
                LOAD_FONT(gPrintFont2, 1055, 86, 24, 191);
            }
            gPrintFontLoaded = 2;
        }
        c -= 96;
    }
    start = gPrintGlyphs[gPrintFontLoaded].glyph[c].start;
    width = gPrintGlyphs[gPrintFontLoaded].glyph[c].end - start + 1;
    if (gPrintDrawText) {
        gDPSetCombine((*dlist)++, 0xFFFFFF, 0xFFFEF379);
        gSPTextureRectangle((*dlist)++, gPrintX << 2, gPrintY << 2, (gPrintX + width) << 2,
                            (gPrintY + LINE_HEIGHT) << 2, 0, start << 5, 0, 1 << 10, 1 << 10);
    }
    return width;
}

/* @implements 0x800B6E50 us printSetMargins
   WHAT IT DOES: the debug print's margins for the size of the picture
   HOW: 16 pixels on a small picture, 32 on a large one
   WAITS: no
   entry: the size; exit: the margins */
void printSetMargins(void) {
    if (gPrintWidth <= 320) {
        gPrintMarginLeft = 16;
        gPrintMarginRight = gPrintWidth - 16;
    } else {
        gPrintMarginLeft = 32;
        gPrintMarginRight = gPrintWidth - 32;
    }
    if (gPrintHeight <= 240) {
        gPrintMarginTop = 16;
        gPrintMarginBottom = gPrintHeight - 16;
    } else {
        gPrintMarginTop = 32;
        gPrintMarginBottom = gPrintHeight - 32;
    }
}

/* @implements 0x800B6EE0 us printGoHome
   WHAT IT DOES: goes to the start of the first line
   HOW: at the margins
   WAITS: no
   entry: nothing; exit: gPrintX, gPrintY */
void printGoHome(void) {
    gPrintX = gPrintMarginLeft;
    gPrintY = gPrintMarginTop;
}

/* @implements 0x800B6F04 us printNewLine
   WHAT IT DOES: goes to the start of the next line
   HOW: 11 pixels down
   WAITS: no
   entry: nothing; exit: gPrintX, gPrintY */
void printNewLine(void) {
    gPrintX = gPrintMarginLeft;
    gPrintY += LINE_HEIGHT + 1;
}

/* @implements 0x800B6F30 us printEmpty1
   WHAT IT DOES: nothing
   HOW: empty
   WAITS: no
   entry: three values; exit: nothing (unreached) */
void printEmpty1(s32 a, s32 b, s32 c) {
}

/* @implements 0x800B6F40 us printEmpty2
   WHAT IT DOES: nothing
   HOW: empty
   WAITS: no
   entry: three values; exit: nothing (unreached) */
void printEmpty2(s32 a, s32 b, s32 c) {
}
