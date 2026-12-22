/* textbox.c: the messages of the characters, and the subtitles of the cutscenes. A message is bytes:
 * text lines that end with 0, and among them commands (3 to 12) with their values after them. Byte 1
 * ends a page, byte 2 the message. A subtitle file is a list of lines, each after 8 bytes that say
 * how it looks and how long it stays; up to two are shown together.
 */
#include "font.h"
#include "dkr_touch.h"

#define TEXTBOX_WINDOW 1
#define SUBTITLE_WINDOW 6

#define TEXTS_A_LANGUAGE 85

#define SUBTITLES 2
#define SUBTITLE_OPAQUE 256
#define SUBTITLE_HEADER 8

#define BYTE_PAGE 1
#define BYTE_END 2
#define COMMAND_FIRST 3
#define COMMAND_FONT 3
#define COMMAND_BOX 4
#define COMMAND_COLOUR 5
#define COMMAND_ALIGN 6
#define COMMAND_X 7
#define COMMAND_DOWN 8
#define COMMAND_LINE_HEIGHT 9
#define COMMAND_TIME 10
#define COMMAND_BUTTONS 11
#define COMMAND_12 12
#define COMMAND_END 13
#define IS_COMMAND(c) ((c) >= COMMAND_FIRST && (c) < COMMAND_END)

/* A subtitle line, bytes only: the text follows its 8 bytes */
typedef struct Subtitle {
    u8 kind;                    /* 0x00  0 ends the file */
    u8 r, g, b, a;              /* 0x01 */
    u8 font;                    /* 0x05 */
    u8 align;                   /* 0x06  1: right, 4: middle, else left */
    u8 time;                    /* 0x07  in tenths of a second */
    char text[1];               /* 0x08 */
} Subtitle;

/* How a message's text is written; its commands change it */
typedef struct TextboxStyle {
    s32 font;                   /* 0x00 */
    s32 x1, y1, x2, y2;         /* 0x04  the window */
    s32 r, g, b, a;             /* 0x14 */
    s32 align;                  /* 0x24  0: from x, else in the middle */
    s32 x, y;                   /* 0x28  the next line's place */
    s32 lineHeight;             /* 0x30 */
} TextboxStyle;

extern s8 gTextboxReady;
extern s16 gTextboxNumber;              /* written for '~' in a message */
extern s32 gTextboxDelay;               /* ticks until gTextboxDelayedText is shown */
extern s32 gTextboxDelayedText;
extern s32 gSubtitlesOn;                /* the player's choice */

extern s8 gTextboxNext;                 /* go on to the next page */
extern s8 gTextboxTicks;                /* the rest of the second */
extern s8 gTextboxSeconds;              /* until the next page; 0: only a button goes on */
extern s8 gTextboxButtons;              /* a button goes on */
extern s8 gTextboxCommand12;
extern u8 gTextboxShown;
extern u8 gTextboxIgnoreInput;          /* on its first frame */
extern s16 gTextboxPage;
extern s16 gTextboxCount;               /* texts there are */
extern u8 *gTextboxText;                /* the message, in the pack */

extern s16 gSubtitleOpacity;
extern s16 gSubtitleFadeSpeed;
extern s16 gSubtitleTime;
extern s16 gSubtitleX1;
extern s16 gSubtitleY1;
extern s16 gSubtitleX2;
extern s16 gSubtitleY2;
extern s16 gSubtitleShown;
extern s16 gSubtitleCount;
extern s16 gSubtitleKind;
extern Subtitle *gSubtitleLines[SUBTITLES];
extern u8 *gSubtitleNext;               /* where in the file */

/* @implements 0x800C29F0 us subtitlesInit
   WHAT IT DOES: sets the subtitles up
   HOW: none are shown, and their window is at the bottom
   WAITS: no
   entry: nothing; exit: the subtitles' variables */
void subtitlesInit(void) {
    gSubtitleShown = FALSE;
    gSubtitleOpacity = 0;
    gSubtitleFadeSpeed = 32;
    gSubtitleKind = 0;
    gSubtitleX1 = 32;
    gSubtitleX2 = 288;
    gSubtitleY1 = 202;
    gSubtitleY2 = 222;
    textWindowHideSprites(SUBTITLE_WINDOW);
}

/* @implements 0x800C2AB4 us subtitlesFree
   WHAT IT DOES: ends the subtitles
   HOW: hides and clears their window
   WAITS: no
   entry: nothing; exit: nothing */
void subtitlesFree(void) {
    gSubtitleShown = FALSE;
    textWindowHide(SUBTITLE_WINDOW);
    textWindowClear(SUBTITLE_WINDOW);
}

/* @implements 0x800C2AF4 us subtitlesSet
   WHAT IT DOES: subtitles on or off
   HOW: gSubtitlesOn
   WAITS: no
   entry: on or off; exit: nothing */
void subtitlesSet(s32 on) {
    gSubtitlesOn = on;
}

/* @implements 0x800C2B00 us subtitlesDraw
   WHAT IT DOES: writes the subtitles into their window
   HOW: each line twice, first the colour and then black one pixel to the right and below; a window's
   list is drawn last added first, so the black comes first
   WAITS: no
   entry: the lines and the opacity; exit: the window */
void subtitlesDraw(void) {
    s32 i;
    s32 x;
    s32 y;
    s32 align;

    textWindowClear(SUBTITLE_WINDOW);
    textWindowSetBox(SUBTITLE_WINDOW, gSubtitleX1, gSubtitleY1, gSubtitleX2, gSubtitleY2);
    textWindowSetFill(SUBTITLE_WINDOW, 64, 96, 96, (gSubtitleOpacity * 160) >> 8);
    textWindowSetBackColour(SUBTITLE_WINDOW, 0, 0, 0, 0);
    y = gSubtitleY2 - gSubtitleY1 - gSubtitleCount * 12 - gSubtitleCount * 2 + 2;
    y >>= 1;
    for (i = 0; i < gSubtitleCount; i++) {
        textWindowSetFont(SUBTITLE_WINDOW, gSubtitleLines[i]->font);
        align = gSubtitleLines[i]->align;
        if (align == ALIGN_MIDDLE_X) {
            x = (gSubtitleX2 - gSubtitleX1) >> 1;
        } else if (align == ALIGN_RIGHT) {
            x = gSubtitleX2 - gSubtitleX1 - 8;
        } else {
            x = 8;
        }
        textWindowSetColour(SUBTITLE_WINDOW, gSubtitleLines[i]->r, gSubtitleLines[i]->g, gSubtitleLines[i]->b, 255,
                            (gSubtitleLines[i]->a * gSubtitleOpacity) >> 8);
        textWindowAdd(SUBTITLE_WINDOW, x, y, gSubtitleLines[i]->text, 1, align);
        textWindowSetColour(SUBTITLE_WINDOW, 0, 0, 0, 255, (gSubtitleOpacity * 255) >> 8);
        textWindowAdd(SUBTITLE_WINDOW, x + 1, y + 1, gSubtitleLines[i]->text, 1, align);
        y += 14;
    }
    textWindowShow(SUBTITLE_WINDOW);
}

/* @implements 0x800C2D6C us subtitlesNext
   WHAT IT DOES: takes the next one or two lines from the subtitle file
   HOW: a byte 10 after a line's end adds the next to it, 12 stops; characters from 128 are two bytes
   WAITS: no
   entry: gSubtitleNext; exit: the lines, their count and time; the count is 0 at the file's end */
void subtitlesNext(void) {
    s32 stop;
    s32 letter;

    gSubtitleCount = 0;
    gSubtitleTime = 0;
    stop = FALSE;
    while (*gSubtitleNext != 0 && !stop) {
        gSubtitleKind = *gSubtitleNext - 1;
        gSubtitleLines[gSubtitleCount] = (Subtitle *) gSubtitleNext;
        gSubtitleTime = ((Subtitle *) gSubtitleNext)->time * 6;
        gSubtitleNext += SUBTITLE_HEADER;
        letter = *gSubtitleNext;
        do {
            if (letter & 0x80) {
                gSubtitleNext += 2;
            } else {
                gSubtitleNext++;
            }
            letter = *gSubtitleNext;
        } while (letter != 0);
        gSubtitleCount++;
        if (gSubtitleCount >= SUBTITLES) {
            stop = TRUE;
        }
        gSubtitleNext++;
        letter = *gSubtitleNext;
        if (*gSubtitleNext == '\n') {
            gSubtitleNext++;
        } else if (letter == '\f') {
            gSubtitleNext++;
            stop = TRUE;
        }
    }
    if (gSubtitleCount > 0) {
        gSubtitleShown = TRUE;
    }
}

/* @implements 0x800C2F1C us subtitlesUpdate
   WHAT IT DOES: fades the subtitles in, goes on to the next, and fades them out at the end
   HOW: by the time left; it is 0 when the file is over
   WAITS: no
   entry: ticks; exit: the subtitles' window */
void subtitlesUpdate(s32 ticks) {
    if (!gSubtitlesOn) {
        gSubtitleShown = FALSE;
    }
    if (gSubtitleShown) {
        if (gSubtitleTime <= 0) {
            gSubtitleOpacity -= ticks * gSubtitleFadeSpeed;
            if (gSubtitleOpacity < 0) {
                gSubtitleOpacity = 0;
                gSubtitleShown = FALSE;
                textWindowHide(SUBTITLE_WINDOW);
                textWindowClear(SUBTITLE_WINDOW);
            }
        } else {
            gSubtitleOpacity += ticks * gSubtitleFadeSpeed;
            if (gSubtitleOpacity > SUBTITLE_OPAQUE) {
                gSubtitleOpacity = SUBTITLE_OPAQUE;
            }
            gSubtitleTime -= ticks;
            if (gSubtitleTime <= 0) {
                subtitlesNext();
            }
        }
    }
    if (gSubtitleShown) {
        subtitlesDraw();
    }
}

/* @implements 0x800C3048 us textboxInit
   WHAT IT DOES: sets the messages and the subtitles up
   HOW: the texts are records of the pack, one for each number
   WAITS: no
   entry: nothing; exit: gTextboxReady */
void textboxInit(void) {
    subtitlesInit();
    gTextboxCount = packCount(PACK_TEXTBOX);
    gTextboxReady = TRUE;
}

/* @implements 0x800C30CC us textboxFree
   WHAT IT DOES: ends the messages and the subtitles
   HOW: closes the menu's message window ten times over; once would do
   WAITS: no
   entry: nothing; exit: nothing */
void textboxFree(void) {
    s32 i;

    if (gTextboxReady) {
        gTextboxReady = FALSE;
        gTextboxShown = FALSE;
        for (i = 0; i < 10; i++) {
            dialogueEnd();
        }
        subtitlesFree();
    }
}

/* @implements 0x800C3140 us textboxSetNumber
   WHAT IT DOES: the number written for '~' in a message
   HOW: gTextboxNumber
   WAITS: no
   entry: number; exit: nothing */
void textboxSetNumber(s32 number) {
    gTextboxNumber = number;
}

/* @implements 0x800C314C us textboxCancelDelayed
   WHAT IT DOES: forgets the message that waits to be shown
   HOW: no delay left
   WAITS: no
   entry: nothing; exit: nothing */
void textboxCancelDelayed(void) {
    gTextboxDelay = 0;
}

/* @implements 0x800C3158 us textboxShowLater
   WHAT IT DOES: shows a message after some seconds
   HOW: 60 ticks a second
   WAITS: no
   entry: text, seconds; exit: nothing */
void textboxShowLater(s32 textId, f32 seconds) {
    gTextboxDelay = seconds * 60.0;
    gTextboxDelayedText = textId;
}

/* @implements 0x800C31EC us textboxShow
   WHAT IT DOES: shows a text, as a message or as subtitles
   HOW: its record says which it is; the other languages' texts come after the first's; a number that is
   not one goes on to the next page of the message there is
   WAITS: no
   entry: text; exit: the message or the subtitles started */
void textboxShow(s32 textId) {
    const TextboxFile *file;

    if (gTextboxReady && !netRaceIsOn() && textId >= 0 && textId < gTextboxCount) {
        switch (menuLanguage()) {
            case 1:
                textId += TEXTS_A_LANGUAGE;
                break;
            case 2:
                textId += TEXTS_A_LANGUAGE * 2;
                break;
            case 3:
                textId += TEXTS_A_LANGUAGE * 3;
                break;
        }
        file = packFile(PACK_TEXTBOX, textId);
        if (file == NULL) {
            return;
        }
        if (file->subtitles) {
            gSubtitleNext = file->data;
            subtitlesNext();
        } else {
            gTextboxText = file->data;
            gTextboxCommand12 = 0;
            gTextboxSeconds = 0;
            gTextboxNext = FALSE;
            gTextboxButtons = TRUE;
            if (!gTextboxShown) {
                gTextboxPage = 0;
                gTextboxIgnoreInput = TRUE;
                gTextboxShown = TRUE;
            }
        }
    } else {
        gTextboxNext = TRUE;
    }
}

/* @implements 0x800C3400 us textboxState
   WHAT IT DOES: whether a message is shown
   HOW: 2 when the message has said so with its command 12
   WAITS: no
   entry: nothing; exit: 0, 1 or 2 */
s32 textboxState(void) {
    s32 state;

    state = 0;
    if (gTextboxReady && gTextboxShown) {
        state = 1;
        if (gTextboxCommand12) {
            state = 2;
        }
    }
    return state;
}

/* @implements 0x800C3440 us textboxUpdate
   WHAT IT DOES: the messages' and subtitles' part of a frame
   HOW: counts the delayed message down while the game is not paused, runs the subtitles, then the
   message's own time, and has the menu draw it
   WAITS: no
   entry: ticks; exit: nothing */
void textboxUpdate(s32 ticks) {
    if (gTextboxReady) {
        if (gameIsPaused() == 0 && gTextboxDelay > 0) {
            gTextboxDelay -= ticks;
            if (gTextboxDelay <= 0) {
                textboxShow(gTextboxDelayedText);
                gTextboxDelay = 0;
            }
        }
        subtitlesUpdate(ticks);
        if (gTextboxShown) {
            racersHold();
            if (gTextboxSeconds) {
                gTextboxTicks -= ticks;
                while (gTextboxTicks < 0) {
                    gTextboxTicks += 60;
                    gTextboxSeconds--;
                }
                if (gTextboxSeconds <= 0) {
                    gTextboxNext = TRUE;
                }
            }
            dialogueLoop(3);
        }
    }
}

/* @implements 0x800C3564 us textboxDraw
   WHAT IT DOES: writes the message's page into its window and goes on when a button is pressed
   HOW: runs the commands of the pages before, so that the style is right, then writes line after line up
   to the page's end
   WAITS: no
   entry: the message; exit: 1 always */
s32 textboxDraw(void) {
    s32 i;
    s32 x;
    s32 pages;
    s32 more;
    s32 buttons;
    TextboxStyle style;

    style.font = 0;
    style.x1 = 10; style.y1 = 15; style.x2 = 180; style.y2 = 125;
    style.align = 4;
    style.r = 0; style.g = 0; style.b = 0; style.a = 0;
    style.x = 5; style.y = 10; style.lineHeight = 15;
    textWindowSetBox(TEXTBOX_WINDOW, style.x1, style.y1, style.x2, style.y2);
    textWindowSetFont(TEXTBOX_WINDOW, style.font);
    textWindowSetFill(TEXTBOX_WINDOW, 0, 16, 16, 128);
    textWindowSetColour(TEXTBOX_WINDOW, style.r, style.g, style.b, style.a, 255);
    i = 0;
    for (pages = 0; pages != gTextboxPage && gTextboxText[i] != BYTE_END; i++) {
        if (IS_COMMAND(gTextboxText[i])) {
            i = textboxCommand(i, &style);
        }
        if (gTextboxText[i] == BYTE_PAGE) {
            pages++;
        }
    }
    if (IS_COMMAND(gTextboxText[i])) {
        i = textboxCommand(i, &style);
    }
    more = TRUE;
    do {
        if (style.align == 0) {
            x = style.x;
        } else {
            x = style.x2 - style.x1;
            x >>= 1;
        }
        textWindowAdd(TEXTBOX_WINDOW, x, style.y, dkr_touch_words((char *) &gTextboxText[i]), gTextboxNumber, style.align);
        style.y += style.lineHeight;
        while (gTextboxText[i] > 0) {
            i++;
        }
        while (gTextboxText[i] == 0) {
            i++;
        }
        if (gTextboxText[i] < COMMAND_FIRST) {
            more = FALSE;
        }
        if (IS_COMMAND(gTextboxText[i])) {
            i = textboxCommand(i, &style);
        }
    } while (more);
    buttons = joypadNew(0);
    if (!gTextboxButtons) {
        buttons = 0;
    } else {
        dkr_touch_ask();
    }
    if (!gTextboxIgnoreInput) {
        if ((buttons & CONT_A) || gTextboxNext) {
            if (gTextboxText[i] == BYTE_PAGE) {
                gTextboxPage++;
            } else {
                gTextboxShown = FALSE;
                dialogueStart(3);
            }
            gTextboxNext = FALSE;
            gTextboxSeconds = 0;
        }
    }
    gTextboxIgnoreInput = FALSE;
    return TRUE;
}

/* @implements 0x800C38B4 us textboxCommand
   WHAT IT DOES: runs a message's commands up to the next text
   HOW: each is a byte with its values after it
   WAITS: no
   entry: where in the message, the style; exit: where the text goes on */
s32 textboxCommand(s32 at, TextboxStyle *style) {
    while (IS_COMMAND(gTextboxText[at])) {
        switch (gTextboxText[at]) {
            case COMMAND_FONT:
                style->font = gTextboxText[at + 1];
                at += 2;
                textWindowSetFont(TEXTBOX_WINDOW, style->font);
                break;
            case COMMAND_BOX:
                style->x1 = gTextboxText[at + 1];
                style->y1 = gTextboxText[at + 2];
                style->x2 = gTextboxText[at + 3] + 65;
                style->y2 = gTextboxText[at + 4];
                at += 5;
                textWindowSetBox(TEXTBOX_WINDOW, style->x1, style->y1, style->x2, style->y2);
                break;
            case COMMAND_COLOUR:
                style->r = gTextboxText[at + 1];
                style->g = gTextboxText[at + 2];
                style->b = gTextboxText[at + 3];
                style->a = gTextboxText[at + 4];
                at += 5;
                textWindowSetColour(TEXTBOX_WINDOW, style->r, style->g, style->b, style->a, 255);
                break;
            case COMMAND_ALIGN:
                if (gTextboxText[at + 1] == 0) {
                    style->align = 4;
                } else {
                    style->align = 0;
                }
                at += 2;
                break;
            case COMMAND_X:
                style->x = gTextboxText[at + 1];
                at += 2;
                break;
            case COMMAND_DOWN:
                style->y += gTextboxText[at + 1];
                at += 2;
                break;
            case COMMAND_LINE_HEIGHT:
                style->lineHeight = gTextboxText[at + 1];
                at += 2;
                break;
            case COMMAND_TIME:
                if (gTextboxSeconds == 0) {
                    gTextboxSeconds = gTextboxText[at + 1];
                    gTextboxTicks = 60;
                }
                at += 2;
                break;
            case COMMAND_BUTTONS:
                gTextboxButtons = gTextboxText[at + 1];
                at += 2;
                break;
            case COMMAND_12:
                gTextboxCommand12 = gTextboxText[at + 1];
                at += 2;
                break;
        }
    }
    return at;
}
