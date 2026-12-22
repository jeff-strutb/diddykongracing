/* magiccodes.c: the magic codes: the screen that takes the letters of one, the list of those known
 * with a switch for each, and the ROM's checksum, which a code shows.
 */
#include "menuselect.h"

s32 joypadNew(s32 player);

#define LETTER_ROWS 4
#define LETTER_COLUMNS 7
#define LETTER_DEL 5                    /* in the last row, after Z */
#define LETTER_OK 6
#define CODE_LENGTH 19
#define CODES 32

/* gMenuCursor of the code screen: a line of its menu, or */
#define CODES_ENTER 0
#define CODES_CLEAR 1
#define CODES_LIST 2
#define CODES_RETURN 3
#define CODES_RESULT 4                  /* tells whether the letters were a code */
#define CODES_TYPING 5
#define CODES_CLEARED 6

#define MESSAGE_FRAMES 240
#define SOUND_DELETE 174

#define ROM_PIECE 0x5000                /* how much of the ROM is added up at a time */
#define ROM_START 0x1000

#define WINDOW_CLEAR 6
#define WINDOW_CODES 7

extern s16 gCodeRow;                    /* the letter the cursor is on */
extern s16 gCodeColumn;
extern s16 gCodeLength;
extern s16 gCodeFound;                  /* twice the code's number, -1: none */
extern char gCodeTyped[];
extern s16 gCodeList[CODES];            /* the numbers of those known */
extern s32 gCodeListRows;               /* how many the screen shows */
extern u16 *gCodeTable;                 /* the codes: a word, then for each where its letters and its
                                           name start */
extern s32 gCodeCount;                  /* how many there are */
extern s32 gMenuUnusedValue;
extern s32 gCreditsByCode;
extern char *gMagicCodesLines[4];             /* the menu's lines */
extern s32 gRomChecksumDone;
extern u8 gRomFilesEnd[];                 /* the end of the ROM's files */

void romCopy(s32 from, void *to, s32 size);
void printSetBackground(s32 r, s32 g, s32 b, s32 a);
void printSetPosition(s32 x, s32 y);
int printText(const char *format, ...);

void magicCodesFree(void);
void magicListFree(void);
void romChecksumPrint(void);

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
    gMenuUnusedValue = 0;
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

/* @implements 0x800896A4 us magicCodesDraw
   WHAT IT DOES: draws the letters, the menu under them, what was typed or found, and the question
        whether to clear all codes
   HOW: the letters run from A in rows of seven; DEL and OK follow Z
   WAITS: no
   entry: frames since the last call; exit: the display list extended */
void magicCodesDraw(s32 updateRate) {
    s32 row;
    s32 column;
    s32 x;
    s32 y;
    s32 glow;
    s32 pulse;
    s32 lineHeight;
    s32 green;
    char letter[4];
    u8 character;
    u16 *starts;
    s32 lineY;
    char *text;

    fontSetBackColour(0, 0, 0, 0);
    textWindowDraw(&gMenuDlist, NULL, NULL, WINDOW_CODES);
    fontSelect(2);
    fontSetColour(0, 0, 0, 255, 128);
    fontDrawAt(&gMenuDlist, 161, 35, gMenuText[17], 12);
    fontSetColour(255, 255, 255, 0, 255);
    fontDrawAt(&gMenuDlist, 160, 32, gMenuText[17], 12);
    character = 'A';
    fontSelect(0);
    fontSetColour(255, 255, 255, 0, 255);
    for (row = 0, y = 60; row < LETTER_ROWS; row++, y += 22) {
        for (column = 0, x = 64; column != LETTER_COLUMNS; column++, x += 32) {
            if (gMenuCursor == CODES_TYPING && column == gCodeColumn && row == gCodeRow) {
                pulse = gMenuBlink * 8;
                if (pulse >= 256) {
                    pulse = 511 - pulse;
                }
                pulse >>= 1;
                pulse += 128;
                fontSetColour(128, 255, 192, pulse, 255);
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
    pulse = gMenuBlink * 8;
    if (pulse >= 256) {
        pulse = 511 - pulse;
    }
    fontSelect(0);
    row = 0;
    lineY = 164;
    lineHeight = 16;
    if (osTvType == OS_TV_PAL) {
        lineHeight = 24;
    }
    while (gMagicCodesLines[row] != NULL) {
        glow = 0;
        if (row == gMenuCursor && gMenuStage == 0) {
            glow = pulse;
        }
        fontSetColour(255, 255, 255, glow, 255);
        fontDrawAt(&gMenuDlist, TEXT_CENTRE, lineY, gMagicCodesLines[row], 12);
        row++;
        lineY += lineHeight;
    }
    fontSelect(0);
    fontSetColour(255, 255, 128, 128, 255);
    fontSetBackColour(0, 0, 128, 128);
    if (gMenuCursor == CODES_RESULT) {
        if (gCodeFound == -1) {
            fontDrawAt(&gMenuDlist, TEXT_CENTRE, 144, gMenuText[18], 12);
        } else {
            starts = gCodeTable + 1;
            text = (char *) gCodeTable + starts[gCodeFound + 1];
            fontDrawAt(&gMenuDlist, TEXT_CENTRE, 144, text, 12);
        }
    } else if (gMenuCursor == CODES_TYPING) {
        fontDrawAt(&gMenuDlist, TEXT_CENTRE, 144, gCodeTyped, 12);
    } else if (gMenuCursor == CODES_CLEARED) {
        fontDrawAt(&gMenuDlist, TEXT_CENTRE, 144, gMenuText[19], 12);
    }
    if (gMenuStage != 0) {
        if (osTvType == OS_TV_PAL) {
            lineY = 134;
        } else {
            lineY = 120;
        }
        textWindowClear(WINDOW_CLEAR);
        textWindowSetFont(WINDOW_CLEAR, 0);
        textWindowSetBox(WINDOW_CLEAR, 76, lineY - 28, 244, lineY + 28);
        textWindowSetFill(WINDOW_CLEAR, 0, 0, 0, 160);
        lineY = 4;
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
            textWindowAdd(WINDOW_CLEAR, TEXT_CENTRE, lineY, gMenuText[row + 148], 1, 4);
            if (row != 0) {
                lineY += 16;
            } else {
                lineY += 20;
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
    char *code;
    u16 *starts;
    s32 old;                    /* where the cursor was */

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
                starts = gCodeTable + 1;
                gCodeFound = 0;
                while (gCodeFound < gCodeCount * 2 && !found) {
                    code = (char *) gCodeTable + starts[gCodeFound];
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
                gMenuCounter = MESSAGE_FRAMES;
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
                gMenuCounter = MESSAGE_FRAMES;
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
   HOW: 10 lines are shown, 11 on PAL
   WAITS: for the arrow's texture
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
    if (osTvType == OS_TV_PAL) {
        gCodeListRows = 11;
    } else {
        gCodeListRows = 10;
    }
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
    u16 *starts;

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
    fontSetColour(255, 255, 255, 0, 255);
    starts = gCodeTable + 1;
    for (i = gMenuStage; i < gMenuStage + gCodeListRows && i < count; i++) {
        if (i == gMenuCursor) {
            fontSetColour(255, 255, 255, pulse, 255);
        }
        fontDrawAt(&gMenuDlist, 48, y, (char *) gCodeTable + starts[gCodeList[i] * 2 + 1], 0);
        if ((1 << gCodeList[i]) & gCodesOn) {
            fontDrawAt(&gMenuDlist, 256, y, gMenuText[21], 0);
        } else {
            fontDrawAt(&gMenuDlist, 256, y, gMenuText[22], 0);
        }
        if (i == gMenuCursor) {
            fontSetColour(255, 255, 255, 0, 255);
        }
        y += 16;
    }
    if (i < gMenuStage + gCodeListRows) {
        if (count == gMenuCursor) {
            fontSetColour(255, 255, 255, pulse, 255);
        }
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
   WHAT IT DOES: prints the sum of the ROM's bytes on the screen
   HOW: adds them up once, 20 KB at a time, from the end of the boot code to the end of the files
   WAITS: for the ROM
   entry: nothing; exit: nothing */
void romChecksumPrint(void) {
    static s32 gRomChecksum = 0; /* at 0x800E1E14 */
    s32 i;
    s32 size;
    s32 left;
    s32 offset;
    u8 *buffer;

    if (gRomChecksumDone == 0) {
        offset = ROM_START;
        left = (s32) gRomFilesEnd - ROM_START;
        buffer = memAllocSafe(ROM_PIECE, 0xFF);
        while (left != 0) {
            size = left;
            if (left > ROM_PIECE) {
                size = ROM_PIECE;
            }
            romCopy(offset, buffer, size);
            left -= size;
            for (i = 0; i < size; i++) {
                gRomChecksum += buffer[i];
            }
            offset += size;
        }
        memFree(buffer);
        gRomChecksumDone = 1;
    }
    printSetBackground(0, 0, 0, 128);
    printSetPosition(32, 136);
    printText("ROM checksum %08X,%d\n", gRomChecksum, (s32) gRomFilesEnd);
}
