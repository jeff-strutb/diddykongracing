/* paklist.c: the look at the controller pak when the game starts: the game's name, then a message
 * or, when it was asked for, the list of the pak's files. paklistinput.c runs the list.
 */
#include "menucalls.h"
#include "dkr_touch.h"

#define PAKS 1                          /* only the first controller's pak is looked at */
#define PAK_FILES 16
#define PAK_ROWS 7                      /* how many of them the screen shows */
#define PAK_ROWS_TOUCH 4
#define PAK_NAME_LENGTH 32
#define LIST_TOP -1                     /* gMenuChoice: on the line with the pak's free space */

/* gPakMessage */
#define MESSAGE_NONE 0
#define MESSAGE_DAMAGED 1
#define MESSAGE_FULL 2
#define MESSAGE_BAD 3

/* gPakCheckState */
#define CHECK_SHOW_NAME 0
#define CHECK_KEEP_NAME 1
#define CHECK_RUN 2

extern u8 gPakReady[PAKS];
extern u8 gPakDamaged[PAKS];            /* error 3 */
extern u8 gPakFull[PAKS];               /* no bytes or no files free */
extern u8 gPakBad[PAKS];                /* error 9 */
extern u8 gPakFullTold[PAKS];
extern s32 gPakController;              /* the one listed */
extern char *gPakFileText[PAK_FILES];
extern char *gPakFileNames[PAK_FILES];  /* as the pak has them */
extern char *gPakFileExtensions[PAK_FILES];
extern u8 gPakFileTypes[PAK_FILES];
extern u32 gPakFileSizes[PAK_FILES];    /* in pages of 256 bytes */
extern u32 gPakPagesFree;
extern s32 gPakListRows;
extern s32 gPakMessage;
extern s32 gPakDeleteDelay;             /* a file is about to be deleted: the wait text shows */
extern s32 gPakCheckTimer;
extern s32 gPakCheckState;
extern MenuElement gPakMessageElements[];
extern s32 gPakListWanted;                  /* start was held: show the list */
extern s32 gMenuChoice;
extern Transition gFadePakCheckOut[1];

/* @implements 0x80087F14 us pakListRead
   WHAT IT DOES: looks at the pak, then reads the names and sizes of its files
   HOW: written for more controllers than the one it looks at: from the last one it goes the way of
        the stick to the next that has a pak
   WAITS: for the controller pak
   entry: the controller listed, below 0 for any; the way to go; exit: the controller; 0, 1 when a
          message is wanted, or the error */
s32 pakListRead(s32 *controller, s32 direction) {
    s32 i;
    s32 j;
    s32 length;
    s32 damaged;
    s32 full;
    s32 result;
    u32 bytesFree;
    s32 filesFree;
    s32 ready;
    s32 error;
    s32 bad;

    damaged = 0;
    full = 0;
    bad = 0;
    ready = 0;
    for (i = 0; i < PAKS; i++) {
        gPakDamaged[i] = FALSE;
        gPakFull[i] = FALSE;
        gPakBad[i] = FALSE;
        result = pakFreeSpace(i, &bytesFree, &filesFree);
        if (result == 0) {
            gPakReady[i] = TRUE;
            if (bytesFree == 0 || filesFree == 0) {
                gPakFull[i] = TRUE;
                if (!gPakFullTold[i]) {
                    full++;
                }
            }
            ready++;
        } else {
            result &= 0xFF;
            gPakReady[i] = FALSE;
            if (result == 9) {
                gPakBad[i] = TRUE;
                bad++;
            }
            if (result == 2) {
                pakRepair(i);
            }
            if (result == 3) {
                gPakDamaged[i] = TRUE;
                damaged++;
            }
        }
    }
    if (ready == 0 || damaged != 0 || full != 0 || bad != 0) {
        return 1;
    }
    i = *controller;
    if (*controller < 0) {
        do {
            i++;
            if (i >= PAKS) {
                i--;
            }
        } while (!gPakReady[i]);
    } else if (!gPakReady[*controller] || direction > 0) {
        do {
            i++;
            if (i >= PAKS) {
                i--;
            }
        } while (!gPakReady[i]);
    } else if (direction < 0) {
        do {
            i--;
            if (i < 0) {
                i++;
            }
        } while (!gPakReady[i]);
    }
    *controller = i;
    result = pakListFiles(i, PAK_FILES, gPakFileNames, gPakFileExtensions, gPakFileSizes, gPakFileTypes);
    if (result == 0) {
        for (i = 0; i < PAK_FILES; i++) {
            gPakFileSizes[i] >>= 8;
            length = 0;
            if (gPakFileNames[i] != NULL) {
                j = 0;
                while (gPakFileNames[i][j] != '\0') {
                    gPakFileText[i][length] = gPakFileNames[i][j];
                    j++;
                    length++;
                }
                if (gPakFileExtensions[i] != NULL && gPakFileExtensions[i][0] != '\0') {
                    gPakFileText[i][length] = '.';
                    length++;
                    j = 0;
                    while (gPakFileExtensions[i][j] != '\0') {
                        gPakFileText[i][length] = gPakFileExtensions[i][j];
                        j++;
                        length++;
                    }
                }
            }
            if (length == 0) {
                gPakFileText[i][length] = '-';
                length++;
            }
            gPakFileText[i][length] = '\0';
        }
        pakFreeNames();
        pakFreeSpace(*controller, &gPakPagesFree, NULL);
        gPakPagesFree >>= 8;
    }
    return result;
}

/* @implements 0x8008832C us pakListPickMessage
   WHAT IT DOES: chooses the message for what pakListRead found and fills in its lines
   HOW: a full pak is told of only once
   WAITS: no
   entry: the flags of pakListRead; exit: gPakMessage, returned too: 0 for none */
s32 pakListPickMessage(void) {
    s32 i;
    s32 found;

    found = FALSE;
    gPakMessage = MESSAGE_NONE;
    for (i = 0; i < PAKS && !found; i++) {
        if (gPakDamaged[i]) {
            gPakMessageElements[0].content.text = gMenuText[64];
            gPakMessageElements[1].content.text = gMenuText[64];
            gPakMessageElements[2].content.text = gMenuText[i + 86];
            gPakMessageElements[3].content.text = gMenuText[95];
            gPakMessageElements[4].content.text = gMenuText[163];
            gPakMessageElements[5].content.text = gMenuText[164];
            found = TRUE;
            gPakMessage = MESSAGE_DAMAGED;
        } else if (gPakFull[i] && !gPakFullTold[i]) {
            gPakMessageElements[0].content.text = gMenuText[152];
            gPakMessageElements[1].content.text = gMenuText[152];
            gPakMessageElements[2].content.text = gMenuText[i + 86];
            gPakMessageElements[3].content.text = gMenuText[68];
            gPakMessageElements[4].content.text = gMenuText[98];
            gPakMessageElements[5].content.text = NULL;
            found = TRUE;
            gPakFullTold[i] = TRUE;
            gPakMessage = MESSAGE_FULL;
        } else if (gPakBad[i]) {
            gPakMessageElements[0].content.text = gMenuText[152];
            gPakMessageElements[1].content.text = gMenuText[152];
            gPakMessageElements[2].content.text = gMenuText[i + 86];
            gPakMessageElements[3].content.text = gMenuText[184];
            gPakMessageElements[4].content.text = gMenuText[185];
            gPakMessageElements[5].content.text = NULL;
            found = TRUE;
            gPakMessage = MESSAGE_BAD;
        }
    }
    return gPakMessage;
}

/* @draft 0x800884F4 us pakCheckInit
   WHAT IT DOES: starts the look at the pak by showing the game's name
   HOW: loads the title's pictures
   WAITS: no
   entry: nothing; exit: gPakCheckState, gPakCheckTimer 0 */
void pakCheckInit(void) {
    s32 i;

    transitionBegin(gFadeMenuIn);
    backgroundSetBorder(0, 0, 0);
    menuTexturesLoad(gTitleLogoTextures);
    for (i = 0; i < 11; i++) {
        gTitleLogo[i].texture = gMenuTextures[gTitleLogoTextures[i]];
    }
    gPakCheckState = CHECK_SHOW_NAME;
    gPakCheckTimer = 0;
}

/* @implements 0x8008860C us pakCheckLoop
   WHAT IT DOES: shows the game's name for 32 ticks, looks at the pak, shows it up to tick 140,
        then runs the pak's list
   HOW: the name is not drawn when its place is below the screen, at 300
   WAITS: for the controller pak
   entry: frames passed; exit: what the list returns */
s32 pakCheckLoop(s32 updateRate) {
    s32 result;
    s32 y;

    result = 0;
    y = 120;
    switch (gPakCheckState) {
        case CHECK_SHOW_NAME:
            if (gPakCheckTimer < 32) {
                gPakCheckTimer += updateRate;
                if (gPakCheckTimer > 32) {
                    gPakCheckTimer = 32;
                }
            } else {
                pakListInit();
                gPakCheckState = CHECK_KEEP_NAME;
            }
            break;
        case CHECK_KEEP_NAME:
            if (gPakCheckTimer < 140) {
                gPakCheckTimer += updateRate;
                if (gPakCheckTimer > 140) {
                    gPakCheckTimer = 140;
                }
            } else {
                pakCheckFree();
                gPakCheckState = CHECK_RUN;
            }
            if (gPakCheckTimer > 128) {
                y = 300;
            }
            break;
        case CHECK_RUN:
            if (gMenuDelay != 0 && transitionActive() == 0) {
                transitionBegin(gFadePakCheckOut);
            }
            y = 300;
            result = pakListLoop(updateRate);
            break;
    }
    if (y < 300) {
        texturesDraw(&gMenuDlist, gTitleLogo, 160, y, 255, 255, 255, 255);
        drawReset(&gMenuDlist);
    }
    return result;
}

/* @implements 0x800887C4 us pakCheckFree
   WHAT IT DOES: frees the pictures of the game's name
   HOW: by their list
   WAITS: no
   entry: nothing; exit: nothing */
void pakCheckFree(void) {
    menuTexturesFree(gTitleLogoTextures);
}

/* @implements 0x800887E8 us pakListInit
   WHAT IT DOES: reads the pak and decides between a message, the list and going on at once
   HOW: gMenuDelay 20 lets the list end before it is ever drawn
   WAITS: for the controller pak
   entry: gPakListWanted; exit: gPakMessage, gMenuDelay, the list's state */
void pakListInit(void) {
    s32 i;

    gPakFileText[0] = memAllocSafe(PAK_FILES * PAK_NAME_LENGTH, 0xFFFFFFFF);
    for (i = 1; i < PAK_FILES; i++) {
        gPakFileText[i] = gPakFileText[0] + i * PAK_NAME_LENGTH;
    }
    for (i = 0; i < PAKS; i++) {
        gPakFullTold[i] = FALSE;
    }
    gPakDeleteDelay = 0;
    gMenuStage = 0;
    gMenuBlink = 0;
    gPakController = -1;
    menuLoadText(menuLanguage());
    if (pakListRead(&gPakController, 0) == 0) {
        gMenuDelay = 0;
    } else if (pakListPickMessage() == 0) {
        gMenuDelay = 20;
    }
    if (gPakMessage == MESSAGE_NONE && gPakListWanted == 0) {
        gMenuDelay = 20;
    }
    gMenuChoice = 0;
    gMenuCounter = 0;
    menuTextureLoad(63);
    menuSetArrowTextures();
    gPakListRows = PAK_ROWS;
    fontLoad(2);
}

/* @implements 0x80088938 us pakListDraw
   WHAT IT DOES: draws the message, or the list of the pak's files with the question whether to
        delete one
   HOW: each line is text window 6, set up anew and drawn; gMenuCounter is the first file shown
   WAITS: no
   entry: frames passed (not used); exit: gMenuDlist */
void pakListDraw(s32 updateRate) {
    s32 i;
    s32 y;
    s32 glow;
    char *number;
    char *name;
    char *size;
    s32 pages;
    s32 step;
    s32 lineY;

    fontSetBackColour(0, 0, 0, 0);
    glow = gMenuBlink * 8;
    if (glow >= 256) {
        glow = 511 - glow;
    }
    if (gPakMessage != MESSAGE_NONE) {
        menuElementsDraw(1, gPakMessageElements, 1.0f);
    } else if (gPakListWanted != 0) {
        y = 30;
        fontSelect(2);
        fontSetColour(0, 0, 0, 255, 128);
        fontDrawAt(&gMenuDlist, 161, y + 3, gMenuText[35], 12);
        fontSetColour(255, 255, 255, 0, 255);
        fontDrawAt(&gMenuDlist, 160, y, gMenuText[35], 12);
        y += 18;
        textWindowClear(6);
        textWindowSetBox(6, 58, y, 262, y + 30);
        if (gMenuChoice == LIST_TOP) {
            textWindowSetFill(6, 255, 255, 255, (glow >> 1) + 128);
        } else {
            textWindowSetFill(6, 96, 192, 92, 224);
        }
        textWindowSetFont(6, 0);
        textWindowSetColour(6, 255, 255, 255, 0, 255);
        textWindowSetBackColour(6, 0, 0, 0, 0);
        textWindowAdd(6, TEXT_CENTRE, 2, gMenuText[gPakController + 86], 1, 4);
        textWindowAdd(6, TEXT_CENTRE, 16, gMenuText[114], gPakPagesFree, 4);
        textWindowDraw(&gMenuDlist, NULL, NULL, 6);
        y += 34;
        gPakListRows = dkr_touch_shown() ? PAK_ROWS_TOUCH : PAK_ROWS;
        step = dkr_touch_shown() ? TOUCH_STEP : 16;
        textWindowSetFont(6, 1);
        textWindowSetBackColour(6, 0, 0, 0, 0);
        for (i = -1; i < gPakListRows; i++) {
            textWindowClear(6);
            textWindowSetBox(6, 28, y, 292, y + (i < 0 ? 14 : step - 2));
            if (i < 0) {
                textWindowSetFill(6, 224, 48, 48, 224);
                textWindowSetColour(6, 224, 224, 48, 255, 255);
                number = gMenuText[115];
                name = gMenuText[116];
                size = gMenuText[117];
                pages = 1;
            } else {
                number = "~";
                if (gMenuChoice == i + gMenuCounter) {
                    textWindowSetFill(6, 255, 255, 255, (glow >> 1) + 128);
                } else {
                    textWindowSetFill(6, 224, 224, 48, 224);
                }
                textWindowSetColour(6, 16, 16, 160, 255, 255);
                name = gPakFileText[gMenuCounter + i];
                pages = gPakFileSizes[gMenuCounter + i];
                size = number;
            }
            if (i >= 0) {
                dkr_touch_pick_box(28, y, 292, y + step - 2, gMenuCounter + i, DKR_THEN_A);
            }
            lineY = i < 0 ? 2 : (step - 12) / 2;
            textWindowAdd(6, 26, lineY, number, gMenuCounter + i + 1, 4);
            textWindowAdd(6, 56, lineY, name, 1, 0);
            textWindowAdd(6, 240, lineY, size, pages, 4);
            textWindowDraw(&gMenuDlist, NULL, NULL, 6);
            y += i < 0 ? 16 : step;
        }
        if (gMenuCounter < PAK_FILES - gPakListRows) {
            if (gMenuBlink & 8) {
                texturesDraw(&gMenuDlist, gArrowDown, 160, y + 8, 255, 255, 255, 255);
                drawReset(&gMenuDlist);
            }
        } else {
            fontSelect(0);
            menuTouchText();
            if (gMenuChoice == PAK_FILES) {
                fontSetColour(255, 255, 255, glow, 255);
            } else {
                fontSetColour(255, 255, 255, 0, 255);
            }
            dkr_touch_pick(PAK_FILES, DKR_THEN_A);
            fontDrawAt(&gMenuDlist, TEXT_CENTRE, y, gMenuText[51], 4);
        }
        if (gMenuStage != 0 && gPakDeleteDelay == 0) {
            dkr_touch_clear();
            y = 120;
            textWindowClear(6);
            textWindowSetFont(6, 0);
            textWindowSetBox(6, 160 - menuGrown(84), y - menuGrown(28), 160 + menuGrown(84), y + menuGrown(28));
            textWindowSetFill(6, 0, 0, 0, dkr_touch_shown() ? 224 : 160);
            y = 4;
            menuTouchText();
            for (i = 0; i < 3; i++) {
                if (i == 0) {
                    textWindowSetColour(6, 255, 0, 255, 64, 255);
                } else if (i == gMenuStage) {
                    textWindowSetColour(6, 255, 255, 255, glow, 255);
                } else {
                    textWindowSetColour(6, 255, 255, 255, 0, 255);
                }
                if (i != 0) {
                    dkr_touch_pick(i, DKR_THEN_A);
                }
                textWindowAdd(6, TEXT_CENTRE, y, gMenuText[i + 111], gMenuChoice + 1, 4);
                if (i != 0) {
                    y += menuGrown(16);
                } else {
                    y += menuGrown(20);
                }
            }
            fontSetSize(1.0f);
            textWindowDraw(&gMenuDlist, NULL, NULL, 6);
        }
        if (gPakDeleteDelay != 0) {
            fontSetColour(255, 255, 255, 0, 255);
            fontSelect(2);
            fontDrawAt(&gMenuDlist, 160, 128, gMenuText[124], 12);
        }
    }
}
