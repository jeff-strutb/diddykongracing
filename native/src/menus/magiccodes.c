/* magiccodes.c: the magic codes: the screen that takes the letters of one, the list of those known
 * with a switch for each, and the cartridge's checksum, which a code shows.
 */
#include "menuselect.h"
#include "assets.h"
#include "dkr_touch.h"

#define LETTER_ROWS 4
#define LETTER_COLUMNS 7
#define LETTER_DEL 5                    /* in the last row, after Z */
#define LETTER_OK 6
#define CODE_LENGTH 19
#define CODES 32
#define LIST_ROWS 10
#define LIST_ROWS_TOUCH 6
#define LIST_TEXT_TOUCH 1.25f           /* the longest name still ends before ON */

/* gMenuCursor of the code screen: a line of its menu, or */
#define CODES_ENTER 0
#define CODES_CLEAR 1
#define CODES_LIST 2
#define CODES_RETURN 3
#define CODES_RESULT 4                  /* tells whether the letters were a code */
#define CODES_TYPING 5
#define CODES_CLEARED 6

#define MESSAGE_TICKS 240
#define SOUND_DELETE 174

/* with touch the letters have the screen for themselves while they are typed, and the menu has it else */
#define TOUCH_LETTER_X 52
#define TOUCH_LETTER_STEP_X 36
#define TOUCH_LETTER_Y 66
#define TOUCH_LETTER_STEP_Y 28

#define WINDOW_CLEAR 6
#define WINDOW_CODES 7

extern s16 gCodeRow;                    /* the letter the cursor is on */
extern s16 gCodeColumn;
extern s16 gCodeLength;
extern s16 gCodeFound;                  /* twice the code's number, -1: none */
extern char gCodeTyped[];
extern s16 gCodeList[CODES];            /* the numbers of those known */
extern s32 gCodeListRows;               /* how many the screen shows */
extern s32 gCreditsByCode;
extern char *gMagicCodesLines[5];             /* the menu's lines; the last stays NULL */
/* the sum of the cartridge's bytes from 0x1000 to the end of its files, and where that is; the build's
   converter works them out */
CONVERTED u32 gCartridgeSum;
CONVERTED s32 gCartridgeEnd;

/* codeText: a code's letters (which 0) or its name (1) */
static const char *codeText(s32 code, s32 which) {
    return (const char *) gCodeTable + gCodeTable->starts[code][which];
}

/* @implements 0x800895DC us magicCodesInit
   WHAT IT DOES: opens the screen that takes magic codes
   HOW: no letters typed, no code found
   WAITS: no
   entry: nothing; exit: nothing */
void magicCodesInit(void) {
    gCodeRow = 0;
    gCodeColumn = 0;
    gMenuCursor = CODES_ENTER;
    gCodeLength = 0;
    gCodeFound = -1;
    gCodeTyped[0] = 0;
    gMenuBlink = 0;
    gMenuDelay = 0;
    gMenuCounter = 0;
    gMenuStage = 0;
    transitionBegin(gFadeMenuIn);
    textWindowSetBox(WINDOW_CODES, 50, 50, 270, 132);
    textWindowSetFill(WINDOW_CODES, 0, 0, 0, 128);
    textWindowClear(WINDOW_CODES);
    fontLoad(2);
}

/* magicLettersDraw: the letters, DEL and OK, the one under the cursor glowing
   entry: the first one's middle, the way to the next; exit: the display list extended */
static void magicLettersDraw(s32 left, s32 top, s32 stepX, s32 stepY) {
    s32 row;
    s32 column;
    s32 x;
    s32 y;
    s32 pulse;
    char letter[4];
    u8 character;

    character = 'A';
    fontSelect(0);
    menuTouchText();
    fontSetColour(255, 255, 255, 0, 255);
    for (row = 0, y = top; row < LETTER_ROWS; row++, y += stepY) {
        for (column = 0, x = left; column != LETTER_COLUMNS; column++, x += stepX) {
            if (gMenuCursor == CODES_TYPING && column == gCodeColumn && row == gCodeRow) {
                pulse = gMenuBlink * 8;
                if (pulse >= 256) {
                    pulse = 511 - pulse;
                }
                pulse >>= 1;
                pulse += 128;
                fontSetColour(128, 255, 192, pulse, 255);
            }
            if (gMenuCursor == CODES_TYPING) {
                dkr_touch_pick_box(x - stepX / 2, y - stepY / 2, x + stepX / 2, y + stepY / 2, character, DKR_THEN_A);
            }
            if (character <= 'Z') {
                letter[0] = character;
                letter[1] = 0;
                fontDrawAt(&gMenuDlist, x, y, letter, 12);
            } else if (column == LETTER_DEL) {
                fontDrawAt(&gMenuDlist, x, y, "DEL", 12);
            } else {
                fontDrawAt(&gMenuDlist, x, y, "OK", 12);
            }
            if (gMenuCursor == CODES_TYPING && column == gCodeColumn && row == gCodeRow) {
                fontSetColour(255, 255, 255, 0, 255);
            }
            character++;
        }
    }
}

/* @implements 0x800896A4 us magicCodesDraw
   WHAT IT DOES: draws the letters, the menu under them, what was typed or found, and the question
        whether to clear all codes
   HOW: the letters run from A in rows of seven; DEL and OK follow Z
   WAITS: no
   entry: frames since the last call; exit: the display list extended */
void magicCodesDraw(s32 updateRate) {
    s32 row;
    s32 glow;
    s32 pulse;
    s32 lineHeight;
    s32 green;
    s32 lineY;
    s32 messageY;
    s32 touch;

    touch = dkr_touch_shown();
    fontSetBackColour(0, 0, 0, 0);
    if (!touch) {
        textWindowSetBox(WINDOW_CODES, 50, 50, 270, 132);
    } else {
        textWindowSetBox(WINDOW_CODES, 30, 48, 290, 168);
    }
    if (!touch || gMenuCursor == CODES_TYPING) {
        textWindowDraw(&gMenuDlist, NULL, NULL, WINDOW_CODES);
    }
    fontSelect(2);
    fontSetColour(0, 0, 0, 255, 128);
    fontDrawAt(&gMenuDlist, 161, 35, gMenuText[17], 12);
    fontSetColour(255, 255, 255, 0, 255);
    fontDrawAt(&gMenuDlist, 160, 32, gMenuText[17], 12);
    if (!touch) {
        magicLettersDraw(64, 60, 32, 22);
    } else if (gMenuCursor == CODES_TYPING) {
        magicLettersDraw(TOUCH_LETTER_X, TOUCH_LETTER_Y, TOUCH_LETTER_STEP_X, TOUCH_LETTER_STEP_Y);
    }
    pulse = gMenuBlink * 8;
    if (pulse >= 256) {
        pulse = 511 - pulse;
    }
    fontSelect(0);
    menuTouchText();
    row = 0;
    lineY = 164;
    lineHeight = 16;
    messageY = 144;
    if (touch) {
        lineY = 80;
        lineHeight = 32;
        messageY = gMenuCursor == CODES_TYPING ? 186 : 214;
    }
    while (gMagicCodesLines[row] != NULL && !(touch && gMenuCursor == CODES_TYPING)) {
        glow = 0;
        if (row == gMenuCursor && gMenuStage == 0) {
            glow = pulse;
        }
        fontSetColour(255, 255, 255, glow, 255);
        if (gMenuCursor <= CODES_RETURN) {
            dkr_touch_pick(row, DKR_THEN_A);
        }
        fontDrawAt(&gMenuDlist, TEXT_CENTRE, lineY, gMagicCodesLines[row], 12);
        row++;
        lineY += lineHeight;
    }
    fontSelect(0);
    fontSetColour(255, 255, 128, 128, 255);
    fontSetBackColour(0, 0, 128, 128);
    if (gMenuCursor == CODES_RESULT) {
        if (gCodeFound == -1) {
            fontDrawAt(&gMenuDlist, TEXT_CENTRE, messageY, gMenuText[18], 12);
        } else {
            fontDrawAt(&gMenuDlist, TEXT_CENTRE, messageY, (char *) codeText(gCodeFound >> 1, 1), 12);
        }
    } else if (gMenuCursor == CODES_TYPING) {
        dkr_touch_box(80, messageY - 10, 240, messageY + 8, 0, 0, 0, DKR_THEN_TYPE);
        fontDrawAt(&gMenuDlist, TEXT_CENTRE, messageY, gCodeTyped, 12);
    } else if (gMenuCursor == CODES_CLEARED) {
        fontDrawAt(&gMenuDlist, TEXT_CENTRE, messageY, gMenuText[19], 12);
    }
    if (gMenuStage != 0) {
        dkr_touch_clear();
        lineY = 120;
        textWindowClear(WINDOW_CLEAR);
        textWindowSetFont(WINDOW_CLEAR, 0);
        textWindowSetBox(WINDOW_CLEAR, 160 - menuGrown(84), lineY - menuGrown(28), menuGrown(84) + 160, lineY + menuGrown(28));
        textWindowSetFill(WINDOW_CLEAR, 0, 0, 0, touch ? 224 : 160);
        lineY = 4;
        menuTouchText();
        for (row = 0; row != 3; row++) {
            green = 255;
            glow = 0;
            if (row == 0) {
                green = 0;
                glow = 64;
            } else if (row == gMenuStage) {
                glow = pulse;
            }
            textWindowSetColour(WINDOW_CLEAR, 255, green, 255, glow, 255);
            if (row != 0) {
                dkr_touch_pick(row, DKR_THEN_A);
            }
            textWindowAdd(WINDOW_CLEAR, TEXT_CENTRE, lineY, gMenuText[row + 148], 1, 4);
            if (row != 0) {
                lineY += menuGrown(16);
            } else {
                lineY += menuGrown(20);
            }
        }
        textWindowDraw(&gMenuDlist, NULL, NULL, WINDOW_CLEAR);
    }
    if (menuActiveCodes() & CODE_ROM_CHECKSUM) {
        romChecksumPrint();
    }
}

/* @implements 0x80089CD8 us magicCodesLoop
   WHAT IT DOES: runs the code screen: its menu, the typing, and the question whether to clear all
   HOW: a finished word is compared with each code; the bit of the one found is set in the known
        codes and in those switched on
   WAITS: no
   entry: frames since the last call; exit: 0 */
s32 magicCodesLoop(s32 updateRate) {
    s32 i;
    s32 buttons;
    s32 stickX;
    s32 stickY;
    s32 deleted;
    s32 finished;
    s32 found;
    s32 leave;
    s32 back;
    s32 chosen;
    s32 moved;
    const char *code;
    s32 old;                    /* where the cursor was */
    s32 key;                    /* from the system's keyboard */

    deleted = FALSE;
    finished = FALSE;
    leave = 0;
    found = FALSE;
    back = FALSE;
    chosen = FALSE;
    moved = FALSE;
    if (gMenuCounter != 0) {
        gMenuCounter -= updateRate;
        if (gMenuCounter < 0) {
            gMenuCounter = 0;
        }
    }
    if (gMenuDelay != 0) {
        if (gMenuDelay > 0) {
            gMenuDelay += updateRate;
        } else {
            gMenuDelay -= updateRate;
        }
    }
    gMenuBlink = (gMenuBlink + updateRate) & 0x3F;
    if (gMenuDelay > -20 && gMenuDelay < 20) {
        magicCodesDraw(updateRate);
    }
    buttons = 0;
    stickX = 0;
    stickY = 0;
    if (gMenuIgnoreInput == 0 && gMenuDelay == 0) {
        for (i = 0; i < 4; i++) {
            buttons |= joypadNew(i);
            stickX += gMenuStickX[i];
            stickY += gMenuStickY[i];
        }
    }
    i = dkr_touch_picked();
    if (i >= 0 && gMenuDelay == 0) {
        if (gMenuCursor == CODES_TYPING && i >= 'A' && i < 'A' + LETTER_ROWS * LETTER_COLUMNS) {
            gCodeRow = (i - 'A') / LETTER_COLUMNS;
            gCodeColumn = (i - 'A') % LETTER_COLUMNS;
        } else if (gMenuStage != 0) {
            gMenuStage = i;
        } else if (gMenuCursor <= CODES_RETURN) {
            gMenuCursor = i;
        }
    }
    if (gMenuCursor == CODES_RESULT) {
        if (gMenuCounter == 0 || (buttons & BUTTONS_ACCEPT)) {
            gMenuCursor = CODES_ENTER;
        }
    } else if (gMenuCursor == CODES_TYPING) {
        old = ((gCodeColumn & 0xF) << 4) | gCodeRow;
        if (stickX < 0) {
            gCodeColumn--;
            if (gCodeColumn < 0) {
                gCodeColumn = LETTER_COLUMNS - 1;
            }
        }
        if (stickX > 0) {
            gCodeColumn++;
            if (gCodeColumn >= LETTER_COLUMNS) {
                gCodeColumn = 0;
            }
        }
        if (stickY < 0) {
            gCodeRow++;
            if (gCodeRow >= LETTER_ROWS) {
                gCodeRow = 0;
            }
        }
        if (stickY > 0) {
            gCodeRow--;
            if (gCodeRow < 0) {
                gCodeRow = LETTER_ROWS - 1;
            }
        }
        if (old != (((gCodeColumn & 0xF) << 4) | gCodeRow)) {
            moved = TRUE;
        }
        if (buttons & CONT_A) {
            if (gCodeRow == LETTER_ROWS - 1 && gCodeColumn == LETTER_DEL) {
                deleted = TRUE;
            } else if (gCodeRow == LETTER_ROWS - 1 && gCodeColumn == LETTER_OK) {
                finished = TRUE;
            } else if (gCodeLength < CODE_LENGTH) {
                chosen = TRUE;
                gCodeTyped[gCodeLength] = gCodeRow * LETTER_COLUMNS + gCodeColumn + 'A';
                gCodeLength++;
                gCodeTyped[gCodeLength] = 0;
            }
        }
        if (buttons & CONT_B) {
            if (gCodeLength > 0) {
                deleted = TRUE;
            } else {
                gMenuCursor = CODES_ENTER;
            }
        }
        if (buttons & CONT_START) {
            finished = TRUE;
        }
        dkr_text_ask(gCodeTyped);
        key = dkr_text_key();
        if (key == '\b') {
            deleted = TRUE;
        } else if (key == '\r') {
            finished = TRUE;
        } else if (key >= 'A' && key <= 'Z' && gCodeLength < CODE_LENGTH) {
            chosen = TRUE;
            gCodeTyped[gCodeLength] = key;
            gCodeLength++;
            gCodeTyped[gCodeLength] = 0;
        }
        if (deleted) {
            soundPlay(SOUND_DELETE, NULL);
            if (gCodeLength > 0) {
                gCodeLength--;
                gCodeTyped[gCodeLength] = 0;
            }
        }
        if (finished) {
            chosen = TRUE;
            if (gCodeLength == 0) {
                gMenuCursor = CODES_ENTER;
            } else {
                gCodeFound = 0;
                while (gCodeFound < gCodeCount * 2 && !found) {
                    code = codeText(gCodeFound >> 1, 0);
                    found = TRUE;
                    i = -1;
                    do {
                        i++;
                        if (code[i] != gCodeTyped[i]) {
                            found = FALSE;
                        }
                    } while (found && code[i] != 0 && gCodeTyped[i] != 0);
                    if (!found) {
                        gCodeFound += 2;
                    }
                }
                if (!found) {
                    gCodeFound = -1;
                } else {
                    gCodesKnown |= 1 << (gCodeFound >> 1);
                    gCodesOn |= 1 << (gCodeFound >> 1);
                }
                gMenuCursor = CODES_RESULT;
                gMenuCounter = MESSAGE_TICKS;
            }
        }
    } else if (gMenuCursor == CODES_CLEARED) {
        if (gMenuCounter == 0 || (buttons & BUTTONS_ACCEPT)) {
            gMenuCursor = CODES_CLEAR;
        }
    } else if (gMenuStage != 0) {
        if (buttons & BUTTONS_ACCEPT) {
            if (gMenuStage == 1) {
                chosen = TRUE;
                gCodesOn = 0;
                gMenuCursor = CODES_CLEARED;
                gCodesKnown &= 3;
                gMenuCounter = MESSAGE_TICKS;
            } else {
                back = TRUE;
            }
            gMenuStage = 0;
        } else if (buttons & CONT_B) {
            back = TRUE;
            gMenuStage = 0;
        } else if (stickY < 0 && gMenuStage == 1) {
            moved = TRUE;
            gMenuStage = 2;
        } else if (stickY > 0 && gMenuStage == 2) {
            moved = TRUE;
            gMenuStage = 1;
        }
    } else {
        old = gMenuCursor;
        if (stickY < 0) {
            gMenuCursor++;
            if (gMenuCursor > CODES_RETURN) {
                gMenuCursor = CODES_RETURN;
            }
        }
        if (stickY > 0) {
            gMenuCursor--;
            if (gMenuCursor < 0) {
                gMenuCursor = 0;
            }
        }
        if (old != gMenuCursor) {
            moved = TRUE;
        }
        if (buttons & BUTTONS_ACCEPT) {
            chosen = TRUE;
            if (gMenuCursor == CODES_RETURN) {
                leave = -1;
            } else if (gMenuCursor == CODES_ENTER) {
                gCodeRow = 0;
                gCodeColumn = 0;
                gCodeLength = 0;
                gCodeTyped[0] = 0;
                gMenuCursor = CODES_TYPING;
            } else if (gMenuCursor == CODES_CLEAR) {
                gMenuStage = 2;
            } else if (gMenuCursor == CODES_LIST) {
                leave = 1;
            }
        }
        if (buttons & CONT_B) {
            leave = -1;
        }
        if (leave != 0) {
            if (leave < 0) {
                back = TRUE;
            }
            gMenuDelay = leave;
            transitionBegin(gFadeMenuOut);
        }
    }
    if (back) {
        soundPlay(SOUND_BACK, NULL);
    } else if (chosen) {
        soundPlay(SOUND_SELECT, NULL);
    } else if (moved) {
        soundPlay(SOUND_MOVE, NULL);
    }
    gMenuIgnoreInput = 0;
    if (gMenuDelay < -30 || gMenuDelay > 30) {
        magicCodesFree();
        if (gMenuDelay < 0) {
            if (gCodesOn & CODE_CREDITS) {
                musicUnlock();
                gCreditsByCode = 1;
                menuOpen(MENU_CREDITS);
                gCodesOn &= ~CODE_CREDITS;
            } else {
                menuOpen(MENU_OPTIONS);
            }
        } else {
            menuOpen(MENU_MAGIC_CODES_LIST);
        }
    }
    return 0;
}

/* @implements 0x8008A4C8 us magicCodesFree
   WHAT IT DOES: gives back what the code screen loaded
   HOW: the large letters
   WAITS: no
   entry: nothing; exit: nothing */
void magicCodesFree(void) {
    fontFree(2);
}

/* @implements 0x8008A4E8 us magicListInit
   WHAT IT DOES: opens the list of the known codes
   HOW: 10 lines are shown
   WAITS: no
   entry: nothing; exit: nothing */
void magicListInit(void) {
    gMenuBlink = 0;
    gMenuDelay = 0;
    gMenuStage = 0;
    gMenuCursor = 0;
    fontLoad(2);
    menuTextureLoad(63);
    menuSetArrowTextures();
    transitionBegin(gFadeMenuIn);
    gCodeListRows = LIST_ROWS;
}

/* @implements 0x8008A56C us magicListDraw
   WHAT IT DOES: draws the known codes, each with ON or OFF, and the way back under them
   HOW: from line gMenuStage on; an arrow blinks when there is more below
   WAITS: no
   entry: frames since the last call; exit: the display list extended */
void magicListDraw(s32 updateRate) {
    s32 i;
    s32 count;
    s32 y;
    s32 pulse;
    s32 bit;
    s32 step;

    gCodeListRows = dkr_touch_shown() ? LIST_ROWS_TOUCH : LIST_ROWS;
    step = dkr_touch_shown() ? TOUCH_STEP : 16;
    fontSetBackColour(0, 0, 0, 0);
    fontSelect(2);
    fontSetColour(0, 0, 0, 255, 128);
    fontDrawAt(&gMenuDlist, 161, 35, gMenuText[20], 12);
    fontSetColour(255, 255, 255, 0, 255);
    fontDrawAt(&gMenuDlist, 160, 32, gMenuText[20], 12);
    for (i = 0, bit = 1, count = 0; i < CODES; i++) {
        if (bit & gCodesKnown) {
            gCodeList[count] = i;
            count++;
        }
        bit <<= 1;
    }
    y = 54;
    pulse = gMenuBlink * 8;
    if (pulse >= 256) {
        pulse = 511 - pulse;
    }
    fontSelect(0);
    if (dkr_touch_shown()) {
        fontSetSize(LIST_TEXT_TOUCH);
    }
    fontSetColour(255, 255, 255, 0, 255);
    for (i = gMenuStage; i < gMenuStage + gCodeListRows && i < count; i++) {
        menuKey(gMenuDlist++, MENU_KEY_LINE + gCodeList[i]);
        if (i == gMenuCursor) {
            fontSetColour(255, 255, 255, pulse, 255);
        }
        dkr_touch_pick_box(40, y, 280, y + step - 2, i, DKR_THEN_RIGHT);
        fontDrawAt(&gMenuDlist, 48, y, (char *) codeText(gCodeList[i], 1), 0);
        if ((1 << gCodeList[i]) & gCodesOn) {
            fontDrawAt(&gMenuDlist, 256, y, gMenuText[21], 0);
        } else {
            fontDrawAt(&gMenuDlist, 256, y, gMenuText[22], 0);
        }
        if (i == gMenuCursor) {
            fontSetColour(255, 255, 255, 0, 255);
        }
        y += step;
    }
    menuKey(gMenuDlist++, MENU_KEY_REST);
    if (i < gMenuStage + gCodeListRows) {
        if (count == gMenuCursor) {
            fontSetColour(255, 255, 255, pulse, 255);
        }
        dkr_touch_pick(count, DKR_THEN_A);
        fontDrawAt(&gMenuDlist, TEXT_CENTRE, y, gMenuText[5], 4);
    } else if (gMenuBlink & 8) {
        texturesDraw(&gMenuDlist, gArrowDown, 160, y + 8, 255, 255, 255, 255);
    }
}

/* @implements 0x8008A8F8 us magicCodeExclude
   WHAT IT DOES: switches off the codes that cannot be on together with one just switched on
   HOW: only when that code is one of a group and is on now
   WAITS: no
   entry: the code's bit, the group's bits, the bits to switch off; exit: nothing */
void magicCodeExclude(s32 code, s32 group, s32 others) {
    if ((code & group) && (code & gCodesOn)) {
        gCodesOn &= ~others;
    }
}

/* @implements 0x8008A928 us magicListLoop
   WHAT IT DOES: runs the list of known codes: left or right switches the one under the cursor
   HOW: a code switched on switches off those it does not go with
   WAITS: no
   entry: frames since the last call; exit: 0 */
s32 magicListLoop(s32 updateRate) {
    s32 buttons;
    s32 stickX;
    s32 stickY;
    s32 leave;
    s32 i;
    s32 before;
    s32 count;
    s32 bit;

    leave = 0;
    if (gMenuDelay != 0) {
        if (gMenuDelay > 0) {
            gMenuDelay += updateRate;
        } else {
            gMenuDelay -= updateRate;
        }
    }
    gMenuBlink = (gMenuBlink + updateRate) & 0x3F;
    if (gMenuDelay > -20 && gMenuDelay < 20) {
        magicListDraw(updateRate);
    }
    buttons = 0;
    stickX = 0;
    stickY = 0;
    if (gMenuIgnoreInput == 0 && gMenuDelay == 0) {
        for (i = 0; i < 4; i++) {
            buttons |= joypadNew(i);
            stickX += gMenuStickX[i];
            stickY += gMenuStickY[i];
        }
    }
    for (i = 0, bit = 1, count = 0; i < CODES; i++) {
        if (bit & gCodesKnown) {
            gCodeList[count] = i;
            count++;
        }
        bit <<= 1;
    }
    if (dkr_touch_picked() >= 0 && dkr_touch_picked() <= count && gMenuDelay == 0) {
        gMenuCursor = dkr_touch_picked();
    }
    if ((stickX < 0 || stickX > 0) && count != gMenuCursor) {
        soundPlay(SOUND_SELECT, NULL);
        bit = 1 << gCodeList[gMenuCursor];
        gCodesOn ^= bit;
        magicCodeExclude(bit, 0x10, 0x20);
        magicCodeExclude(bit, 0x20, 0x10);
        magicCodeExclude(bit, 0x1000, 0x6080);
        magicCodeExclude(bit, 0x6080, 0x1000);
        magicCodeExclude(bit, 0x800, 0x1F8000);
        magicCodeExclude(bit, 0x1F8000, 0x800);
        magicCodeExclude(bit, 0x8000, 0xF0000);
        magicCodeExclude(bit, 0x10000, 0xE8000);
        magicCodeExclude(bit, 0x20000, 0xD8000);
        magicCodeExclude(bit, 0x40000, 0xB8000);
        magicCodeExclude(bit, 0x80000, 0x78000);
    }
    before = gMenuCursor;
    if (stickY < 0) {
        gMenuCursor++;
        if (count < gMenuCursor) {
            gMenuCursor = count;
        }
    }
    if (stickY > 0) {
        gMenuCursor--;
        if (gMenuCursor < 0) {
            gMenuCursor = 0;
        }
    }
    if (gMenuCursor < gMenuStage) {
        gMenuStage = gMenuCursor;
    } else if (gMenuCursor >= gMenuStage + gCodeListRows) {
        gMenuStage = gMenuCursor - gCodeListRows + 1;
    }
    if (before != gMenuCursor) {
        soundPlay(SOUND_MOVE, NULL);
    }
    if ((buttons & BUTTONS_ACCEPT) && count == gMenuCursor) {
        leave = -1;
    }
    if (buttons & CONT_B) {
        leave = -1;
    }
    if (leave != 0) {
        gMenuDelay = leave;
        transitionBegin(gFadeMenuOut);
        soundPlay(SOUND_BACK, NULL);
    }
    if (gMenuDelay < -30) {
        magicListFree();
        menuOpen(MENU_MAGIC_CODES);
        return 0;
    }
    gMenuIgnoreInput = 0;
    return 0;
}

/* @implements 0x8008AD1C us magicListFree
   WHAT IT DOES: gives back what the list of codes loaded
   HOW: the arrow's texture and the large letters
   WAITS: no
   entry: nothing; exit: nothing */
void magicListFree(void) {
    menuTextureFree(63);
    fontFree(2);
}

/* @implements 0x8008AD44 us romChecksumPrint
   WHAT IT DOES: prints the sum of the cartridge's bytes on the screen
   HOW: as the build found it: from the end of the boot code to the end of the files
   WAITS: no
   entry: nothing; exit: nothing */
void romChecksumPrint(void) {
    printSetBackground(0, 0, 0, 128);
    printSetPosition(32, 136);
    printText("ROM checksum %08X,%d\n", gCartridgeSum, gCartridgeEnd);
}
