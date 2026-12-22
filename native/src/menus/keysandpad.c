/* keysandpad.c: what the cartridge has no need of: Keys and Pad, a screen of the options that shows which
 * keys and which buttons of a game controller are the console pad's, and changes them; and Exit Game,
 * a line of the title and of the pause menu that ends the program. In a scripted run there is neither, so
 * its screens are the cartridge's.
 */
#include "menucalls.h"
#include "dkr_keys.h"
#include "plat.h"
#include "dkr_touch.h"

/* the lines of the screen by gMenuCursor */
#define LINE_PLAYER 0                   /* whose keys are shown */
#define LINE_INPUTS 1                   /* from here on, one for each */
#define LINE_DEFAULTS (LINE_INPUTS + DKR_INPUTS)
#define LINE_RETURN (LINE_DEFAULTS + 1)
#define LINES (LINE_RETURN + 1)

#define ROWS 10                         /* lines the screen shows */
#define ROW_FIRST_Y 64
#define ROW_STEP 16
#define NAME_X 28
#define KEYS_X 122
#define PAD_X 250

#define FONT_PLAIN 0
#define FONT_SMALL 1                    /* has every sign a key can have */
#define FONT_LARGE 2

#define PRESS_NONE 0
#define PRESS_MOVE 1
#define PRESS_SELECT 2
#define PRESS_BACK 3

static char sKeysText[] = "KEYS AND PAD";
static char sExitText[] = "EXIT GAME";
static char sExitQuestion[] = "EXIT GAME?";

/* in the order of DKR_IN_ */
static char *sInputNames[DKR_INPUTS] = {
    "A", "B", "Z", "START", "L", "R", "C UP", "C DOWN", "C LEFT", "C RIGHT",
    "CROSS UP", "CROSS DOWN", "CROSS LEFT", "CROSS RIGHT",
    "STICK UP", "STICK DOWN", "STICK LEFT", "STICK RIGHT",
};

static s16 sKeysTextures[] = { 61, 63, -1 };    /* the arrows up and down */
static s32 sKeysPlayer;                 /* whose keys: 0 or 1 */

/* keysText: the options' line that opens the screen, NULL when there is none */
char *keysText(void) {
    return dkr_scripted() ? NULL : sKeysText;
}

/* exitGameText: the line that ends the program, NULL when there is none */
char *exitGameText(void) {
    return dkr_scripted() || !dkr_can_quit() ? NULL : sExitText;
}

/* exitGameQuestion: what the pause menu asks before it does */
char *exitGameQuestion(void) {
    return sExitQuestion;
}

/* exitGame: asks the run to come to its end; the game's loop sees it (MachineRunEnds) */
void exitGame(void) {
    dkr_os_end();
}

/* keysInit: opens the screen; the options' music plays on */
void keysInit(void) {
    gMenuDelay = 0;
    gMenuStage = 0;
    gMenuCursor = 0;
    sKeysPlayer = 0;
    fontLoad(FONT_LARGE);
    menuTexturesLoad(sKeysTextures);
    menuSetArrowTextures();
    transitionBegin(gFadeMenuIn);
}

/* keysFree: gives back what the screen loaded */
void keysFree(void) {
    menuTexturesFree(sKeysTextures);
    fontFree(FONT_LARGE);
}

/* keysDraw: the title, then the lines from gMenuStage on; an arrow blinks where there are more
   entry: nothing; exit: the display list extended */
void keysDraw(void) {
    char keys[64];
    char pad[32];
    s32 line;
    s32 y;
    s32 glow;
    s32 waiting;

    waiting = dkr_keys_capturing() >= 0;
    fontSetBackColour(0, 0, 0, 0);
    fontSelect(FONT_LARGE);
    fontSetColour(0, 0, 0, 255, 128);
    fontDrawAt(&gMenuDlist, 161, 31, sKeysText, 12);
    fontSetColour(255, 255, 255, 0, 255);
    fontDrawAt(&gMenuDlist, 160, 28, sKeysText, 12);
    fontSelect(FONT_SMALL);
    fontSetColour(255, 255, 128, 128, 255);
    if (waiting) {
        fontDrawAt(&gMenuDlist, TEXT_CENTRE, 50,
                   dkr_touch_there() ? "A TOUCH LEAVES IT AS IT WAS" : "ESCAPE LEAVES IT AS IT WAS", 12);
    } else {
        fontDrawAt(&gMenuDlist, KEYS_X, 50, "KEYBOARD", 8);
        fontDrawAt(&gMenuDlist, PAD_X, 50, "PAD", 8);
    }
    for (line = gMenuStage, y = ROW_FIRST_Y; line < gMenuStage + ROWS && line < LINES; line++, y += ROW_STEP) {
        glow = 0;
        if (line == gMenuCursor) {
            glow = gMenuBlink * 8;
            if (glow >= 256) {
                glow = 511 - glow;
            }
        }
        menuKey(gMenuDlist++, MENU_KEY_LINE + line);
        if (!waiting) {
            dkr_touch_box(NAME_X, y - 7, 300, y + 7, line, 0, line - gMenuCursor, line == LINE_PLAYER ? DKR_THEN_SIDE : DKR_THEN_A);
        }
        fontSelect(FONT_PLAIN);
        fontSetColour(255, 255, 255, glow, 255);
        if (line == LINE_RETURN) {
            fontDrawAt(&gMenuDlist, TEXT_CENTRE, y, gMenuText[5], 12);
        } else if (line == LINE_DEFAULTS) {
            fontDrawAt(&gMenuDlist, TEXT_CENTRE, y, "RESTORE DEFAULTS", 12);
        } else if (line == LINE_PLAYER) {
            fontDrawAt(&gMenuDlist, NAME_X, y, "PLAYER", 8);
            fontDrawAt(&gMenuDlist, KEYS_X, y, sKeysPlayer == 0 ? "1" : "2", 8);
        } else {
            fontDrawAt(&gMenuDlist, NAME_X, y, sInputNames[line - LINE_INPUTS], 8);
            if (waiting && line == gMenuCursor) {
                fontDrawAt(&gMenuDlist, KEYS_X, y, "PRESS A KEY OR BUTTON", 8);
            } else {
                dkr_keys_labels(sKeysPlayer, line - LINE_INPUTS, keys, sizeof keys, pad, sizeof pad);
                fontSelect(FONT_SMALL);
                fontDrawAt(&gMenuDlist, KEYS_X, y, keys, 8);
                fontDrawAt(&gMenuDlist, PAD_X, y, pad, 8);
            }
        }
    }
    menuKey(gMenuDlist++, MENU_KEY_REST);
    if (gMenuBlink & 8) {
        if (gMenuStage > 0) {
            texturesDraw(&gMenuDlist, gArrowUp, 14, ROW_FIRST_Y, 255, 255, 255, 255);
        }
        if (gMenuStage + ROWS < LINES) {
            texturesDraw(&gMenuDlist, gArrowDown, 14, ROW_FIRST_Y + (ROWS - 1) * ROW_STEP, 255, 255, 255, 255);
        }
        drawReset(&gMenuDlist);
    }
}

/* keysLoop: runs the screen: A on an input waits for its new key or button
   entry: ticks since the last call; exit: 0, to stay in the menus */
s32 keysLoop(s32 updateRate) {
    s32 i;
    s32 buttons;
    s32 stickX;
    s32 stickY;
    s32 press;

    press = PRESS_NONE;
    gMenuBlink = (gMenuBlink + updateRate) & 0x3F;
    if (gMenuDelay != 0) {
        gMenuDelay -= updateRate;
    }
    if (gMenuDelay > -20) {
        keysDraw();
    }
    buttons = 0;
    stickX = 0;
    stickY = 0;
    if (!gMenuIgnoreInput && gMenuDelay == 0 && dkr_keys_capturing() < 0) {
        for (i = 0; i < 4; i++) {
            buttons |= joypadNew(i);
            stickX += gMenuStickX[i];
            stickY += gMenuStickY[i];
        }
    }
    if ((buttons & CONT_B) || ((buttons & BUTTONS_ACCEPT) && gMenuCursor == LINE_RETURN)) {
        gMenuDelay = -1;
        transitionBegin(gFadeMenuOut);
        press = PRESS_BACK;
    } else if (gMenuCursor == LINE_PLAYER && (stickX != 0 || (buttons & BUTTONS_ACCEPT))) {
        sKeysPlayer = 1 - sKeysPlayer;
        press = PRESS_MOVE;
    } else if (buttons & BUTTONS_ACCEPT) {
        if (gMenuCursor == LINE_DEFAULTS) {
            dkr_keys_reset();
        } else {
            dkr_keys_capture(sKeysPlayer, gMenuCursor - LINE_INPUTS);
        }
        press = PRESS_SELECT;
    } else if (stickY < 0 && gMenuCursor < LINES - 1) {
        gMenuCursor++;
        press = PRESS_MOVE;
    } else if (stickY > 0 && gMenuCursor > 0) {
        gMenuCursor--;
        press = PRESS_MOVE;
    }
    if (gMenuCursor < gMenuStage) {
        gMenuStage = gMenuCursor;
    } else if (gMenuCursor >= gMenuStage + ROWS) {
        gMenuStage = gMenuCursor - ROWS + 1;
    }
    if (press == PRESS_BACK) {
        soundPlay(SOUND_BACK, NULL);
    } else if (press == PRESS_SELECT) {
        soundPlay(SOUND_SELECT, NULL);
    } else if (press == PRESS_MOVE) {
        soundPlay(SOUND_MOVE, NULL);
    }
    if (gMenuDelay < -30) {
        keysFree();
        menuOpen(MENU_OPTIONS);
        return 0;
    }
    gMenuIgnoreInput = FALSE;
    return 0;
}
