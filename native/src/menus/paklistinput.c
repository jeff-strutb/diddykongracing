/* paklistinput.c: what the player does in the list of a controller pak's files: move the cursor,
 * choose a file and delete it. paklist.c reads the pak and draws the list.
 */
#include "menucalls.h"
#include "dkr_touch.h"

#define PAK_FILES 16
#define PAK_LIST_TOP -1                 /* the cursor on the line above the files */

#define LEVEL_TITLE 21

extern s32 gPakController;                  /* the controller whose pak is shown */
extern s32 gPakMessage;                  /* a message is shown; 1: only its screen can close it */
extern s32 gPakListWanted;                  /* the pak could be read */
extern s32 gPakDeleteDelay;                  /* ticks until the file is deleted */
extern s32 gMenuChoice;                  /* the file the cursor is on */
extern u8 gPakFileTypes[PAK_FILES];        /* each file's kind */
extern s32 gPakListRows;                  /* how many files fit on the screen */
extern char *gPakFileText[];              /* the files' names, in one piece of memory */

/* @draft 0x800890AC us pakListLoop
   WHAT IT DOES: runs the list of a controller pak's files
   HOW: all four controllers together move the cursor; a file is deleted three of the console's frames after yes,
        so that the message is on the screen meanwhile
   WAITS: for the controller pak
   entry: frames since the last call; exit: 0 */
s32 pakListLoop(s32 updateRate) {
    s32 i;
    s32 buttons;
    s32 stickX;
    s32 stickY;
    s32 moved;
    s32 back;
    s32 chosen;
    s32 error;
    s32 result;

    moved = FALSE;
    back = FALSE;
    chosen = FALSE;
    gMenuBlink = (gMenuBlink + updateRate) & 0x3F;
    if (gMenuDelay < 20) {
        pakListDraw(updateRate);
    }
    if (gMenuDelay == 0) {
        buttons = 0;
        stickX = 0;
        stickY = 0;
        for (i = 0; i < 4; i++) {
            buttons |= joypadNew(i);
            stickX += gMenuStickX[i];
            stickY += gMenuStickY[i];
        }
        i = dkr_touch_picked();
        if (i >= 0 && gPakMessage == 0) {
            if (gMenuStage != 0) {
                gMenuStage = i;
            } else if (i <= PAK_FILES) {
                gMenuChoice = i;
            }
        }
        if (gPakMessage != 0) {
            if (gPakMessage != 1 && (buttons & BUTTONS_ACCEPT)) {
                soundPlay(SOUND_SELECT, NULL);
                result = pakListRead(&gPakController, 0);
                if (result == 0) {
                    gPakMessage = 0;
                } else if (pakListPickMessage() == 0) {
                    gPakListWanted = 0;
                }
                if (gPakMessage == 0 && gPakListWanted == 0) {
                    back = TRUE;
                    gMenuDelay = 1;
                    transitionBegin(gFadeMenuOut);
                }
            }
        } else if (gMenuStage != 0) {
            if (gPakDeleteDelay != 0) {
                gPakDeleteDelay--;
                if (gPakDeleteDelay == 0) {
                    error = pakDeleteFile(gPakController, gMenuChoice);
                    if (error != 0) {
                        back = TRUE;
                        gMenuDelay = 1;
                        transitionBegin(gFadeMenuOut);
                    } else {
                        chosen = TRUE;
                        result = pakListRead(&gPakController, stickX);
                        if (result != 0) {
                            back = TRUE;
                            gMenuDelay = 1;
                            transitionBegin(gFadeMenuOut);
                        }
                    }
                    gMenuStage = 0;
                }
            } else if (buttons & CONT_B) {
                back = TRUE;
                gMenuStage = 0;
            } else if (buttons & BUTTONS_ACCEPT) {
                if (gMenuStage == 1) {
                    gPakDeleteDelay = tickCount(3);
                } else {
                    back = TRUE;
                    gMenuStage = 0;
                }
            } else if (stickY > 0 && gMenuStage >= 2) {
                gMenuStage = 1;
                moved = TRUE;
            } else if (stickY < 0 && gMenuStage < 2) {
                gMenuStage = 2;
                moved = TRUE;
            }
        } else if ((buttons & CONT_B) || (gMenuChoice == PAK_FILES && (buttons & BUTTONS_ACCEPT))) {
            back = TRUE;
            gMenuDelay = 1;
            transitionBegin(gFadeMenuOut);
        } else {
            switch (gMenuChoice) {
                case PAK_LIST_TOP:
                    if (stickY < 0) {
                        gMenuChoice = 0;
                        moved = TRUE;
                    }
                    break;
                case PAK_FILES:
                    if (stickY > 0) {
                        gMenuChoice = PAK_FILES - 1;
                        moved = TRUE;
                    }
                    break;
                default:
                    if (buttons & BUTTONS_ACCEPT) {
                        if (gPakFileTypes[gMenuChoice] >= 3 && gPakFileTypes[gMenuChoice] < 7) {
                            gPakDeleteDelay = 0;
                            gMenuStage = 2;
                            chosen = TRUE;
                        } else {
                            back = TRUE;
                        }
                    } else if (stickY > 0) {
                        gMenuChoice--;
                        if (gMenuChoice < 0) {
                            gMenuChoice = 0;
                        } else {
                            moved = TRUE;
                        }
                    } else if (stickY < 0) {
                        gMenuChoice++;
                        moved = TRUE;
                    }
                    if (gMenuChoice >= gMenuCounter + gPakListRows) {
                        gMenuCounter = gMenuChoice - gPakListRows + 1;
                    }
                    if (gMenuChoice < gMenuCounter) {
                        gMenuCounter = gMenuChoice;
                    }
                    if (PAK_FILES - gPakListRows < gMenuCounter) {
                        gMenuCounter = PAK_FILES - gPakListRows;
                    }
                    if (gMenuCounter < 0) {
                        gMenuCounter = 0;
                    }
                    break;
            }
        }
        if (back) {
            soundPlay(SOUND_BACK, NULL);
        } else if (chosen) {
            soundPlay(SOUND_SELECT, NULL);
        } else if (moved) {
            soundPlay(SOUND_MOVE, NULL);
        }
    } else {
        gMenuDelay += updateRate;
        if (gMenuDelay >= 36) {
            pakListFree();
            menuOpen(MENU_LOGOS);
            menuChangeScene(LEVEL_TITLE, -1, 0);
        }
    }
    return 0;
}

/* @implements 0x800895A4 us pakListFree
   WHAT IT DOES: gives back what the pak list loaded
   HOW: the arrow's texture, the names and the large letters
   WAITS: no
   entry: nothing; exit: nothing */
void pakListFree(void) {
    menuTextureFree(63);
    memFree(gPakFileText[0]);
    fontFree(2);
}
