/* caption.c: a line that is told in the subtitles' window, over whatever is on: in the film (story.c) and when a
 * track of the DS cartridge opens (bonustracks.c). It is broken into rows here, and stands there whether the
 * player has the cutscenes' subtitles on or not.
 */
#include "menuscreens.h"
#include "font.h"

#define LINE_WINDOW 6
#define LINE_FONT 1
#define LINE_LEFT 32
#define LINE_RIGHT 288
#define LINE_BOTTOM 222
#define LINE_HEIGHT 14
#define LINE_ROOM 6                     /* above and below them */
#define LINE_ROWS 4

static char sRows[LINE_ROWS][64];
static s32 sRowCount;

/* captionSet: breaks a text into rows as wide as the box */
void captionSet(const char *from) {
    s32 length;
    s32 i;

    sRowCount = 0;
    while (*from != 0 && sRowCount < LINE_ROWS) {
        length = 0;
        for (i = 1; i < (s32) sizeof(sRows[0]) && from[i - 1] != 0; i++) {
            if (from[i] == ' ' || from[i] == 0) {
                memcpy(sRows[sRowCount], from, i);
                sRows[sRowCount][i] = 0;
                if (length != 0 && fontTextWidth(sRows[sRowCount], 0, LINE_FONT) > LINE_RIGHT - LINE_LEFT - 16) {
                    break;
                }
                length = i;
            }
        }
        if (length == 0) {
            break;
        }
        sRows[sRowCount++][length] = 0;
        from += length;
        while (*from == ' ') {
            from++;
        }
    }
}

/* captionDraw: writes it into the subtitles' window, each row in white and black behind it
   entry: how much of it is seen, of 256; exit: the window */
void captionDraw(s32 opacity) {
    s32 height;
    s32 y;
    s32 i;

    height = sRowCount * LINE_HEIGHT + LINE_ROOM;
    textWindowClear(LINE_WINDOW);
    textWindowSetBox(LINE_WINDOW, LINE_LEFT, LINE_BOTTOM - height, LINE_RIGHT, LINE_BOTTOM);
    textWindowSetFill(LINE_WINDOW, 64, 96, 96, opacity * 160 >> 8);
    textWindowSetBackColour(LINE_WINDOW, 0, 0, 0, 0);
    textWindowSetFont(LINE_WINDOW, LINE_FONT);
    y = LINE_ROOM / 2 + 1;
    for (i = 0; i < sRowCount; i++) {
        textWindowSetColour(LINE_WINDOW, 255, 255, 255, 255, opacity * 255 >> 8);
        textWindowAdd(LINE_WINDOW, (LINE_RIGHT - LINE_LEFT) / 2, y, sRows[i], 1, ALIGN_MIDDLE_X);
        textWindowSetColour(LINE_WINDOW, 0, 0, 0, 255, opacity * 255 >> 8);
        textWindowAdd(LINE_WINDOW, (LINE_RIGHT - LINE_LEFT) / 2 + 1, y + 1, sRows[i], 1, ALIGN_MIDDLE_X);
        y += LINE_HEIGHT;
    }
    textWindowShow(LINE_WINDOW);
}

/* captionHide: takes it away */
void captionHide(void) {
    textWindowHide(LINE_WINDOW);
    textWindowClear(LINE_WINDOW);
}
