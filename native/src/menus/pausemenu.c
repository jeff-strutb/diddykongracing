/* pausemenu.c: the menu shown while the game stands still, in the window of the player who stopped it. */
#include "menuscreens.h"
#include "dkr_touch.h"

/* what the loop tells the game */
#define PAUSE_STAY 0
#define PAUSE_CONTINUE 1
#define PAUSE_RESTART 2
#define PAUSE_LOBBY 3
#define PAUSE_QUIT 4
#define PAUSE_TRACKS 5
#define PAUSE_ABANDON 7
#define PAUSE_CHARACTERS 12

#define CLOSE_DELAY tickCount(3)        /* ticks from the choice to the answer */

extern char *gPauseOptions[10];
extern s32 gPauseOptionCount;
extern s32 gPausePlayer;                /* the controller that stopped the game */
extern u8 gPauseColours[4][4];          /* the window's by player: red, green, blue, opacity */
extern u8 gPauseTextColours[4][4];

/* pauseListMake: what the menu offers here: by the world, the kind of race and the mode; a trophy race can
   only be left
   entry: nothing; exit: gPauseOptions */
static void pauseListMake(void) {
    s32 raceType;
    GameState *state;

    state = gameStateGet();
    gPauseOptions[0] = gMenuText[TEXT_CONTINUE];
    gPauseOptionCount = 1;
    if (gTrophyWorld == 0) {
        raceType = levelGetRaceType(state->level);
        if (state->world == 0 && challengeGet()) {
            gPauseOptions[1] = gMenuText[TEXT_ABANDON_CHALLENGE];
            gPauseOptionCount = 2;
        } else if (state->world > 0 && raceType != RACE_BOSS) {
            if (raceType & RACE_CHALLENGE) {
                gPauseOptions[1] = gMenuText[TEXT_RESTART_CHALLENGE];
                if (gTracksMode == 0) {
                    gPauseOptions[2] = gMenuText[TEXT_RETURN_TO_LOBBY];
                } else {
                    gPauseOptions[2] = gMenuText[TEXT_SELECT_TRACK];
                }
                gPauseOptionCount = 3;
            } else if (raceType == 0) {
                gPauseOptions[1] = gMenuText[TEXT_RESTART_RACE];
                if (gTracksMode == 0) {
                    gPauseOptions[2] = gMenuText[TEXT_RETURN_TO_LOBBY];
                } else {
                    gPauseOptions[2] = gMenuText[TEXT_SELECT_TRACK];
                }
                gPauseOptionCount = 3;
            }
        } else if (gTracksMode == 0 && raceType == RACE_BOSS) {
            gPauseOptions[1] = gMenuText[TEXT_RESTART_RACE];
            gPauseOptions[2] = gMenuText[TEXT_RETURN_TO_LOBBY];
            gPauseOptionCount = 3;
        }
        if (gTracksMode == 1 && gMenuControllers == 1) {
            gPauseOptions[gPauseOptionCount++] = gMenuText[TEXT_SELECT_CHARACTER];
        }
        gPauseOptions[gPauseOptionCount++] = gMenuText[TEXT_QUIT_GAME];
    } else {
        gPauseOptions[gPauseOptionCount++] = gMenuText[TEXT_QUIT_TROPHY_RACE];
    }
}

/* pauseTrophyLeave: the trophy race is over; exit: what the game is to do */
static s32 pauseTrophyLeave(void) {
    gTrophyWorld = 0;
    return gTracksMode == 0 ? PAUSE_LOBBY : PAUSE_TRACKS;
}

/* pauseAnswer: what the game is to do for a line that was chosen, other than the ones that ask first */
static s32 pauseAnswer(char *option) {
    if (option == gMenuText[TEXT_CONTINUE]) {
        audioSetMuteMode(0);
        return PAUSE_CONTINUE;
    }
    if (option == gMenuText[TEXT_RESTART_RACE] || option == gMenuText[TEXT_RESTART_CHALLENGE]) {
        if (gTracksMode == 0 && levelNameSound(gameGetLevel()) != -1) {
            soundPlayDelayed(levelNameSound(gameGetLevel()), NULL, 1.0f);
        }
        return PAUSE_RESTART;
    }
    if (option == gMenuText[TEXT_RETURN_TO_LOBBY]) {
        return PAUSE_LOBBY;
    }
    if (option == gMenuText[TEXT_SELECT_TRACK]) {
        return PAUSE_TRACKS;
    }
    if (option == gMenuText[TEXT_SELECT_CHARACTER]) {
        return PAUSE_CHARACTERS;
    }
    if (option == gMenuText[TEXT_ABANDON_CHALLENGE]) {
        audioSetMuteMode(0);
        return PAUSE_ABANDON;
    }
    return PAUSE_CONTINUE;
}

/* @implements 0x80093A40 us pauseMenuInit
   WHAT IT DOES: finds who stopped the game and lists what the menu offers there
   HOW: by the world, the kind of race and the mode; a trophy race can only be left
   WAITS: no
   entry: nothing; exit: gPauseOptions */
void pauseMenuInit(void) {
    s32 i;

    rumbleEnable(0);
    gPausePlayer = -1;
    for (i = 0; i < menuRacingPlayerCount() && gPausePlayer < 0; i++) {
        if (joypadHeld(i) & CONT_START) {
            gPausePlayer = i;
        }
    }
    if (gPausePlayer < 0) {
        gPausePlayer = 0;
    }
    pauseListMake();
    gPakController = 0;
    gMenuBlink = 0;
    gMenuDelay = 0;
    gMenuIgnoreInput = 1;
    gMenuConfirm = CONFIRM_NONE;
    menuInputStart();
}

/* @implements 0x80093D40 us pauseMenuDraw
   WHAT IT DOES: lays out the pause menu, or its question whether to quit, in text window 7
   HOW: the window is as wide as the widest line; the chosen line glows by gMenuBlink
   WAITS: no
   entry: frames passed (not used); exit: the window */
void pauseMenuDraw(s32 updateRate) {
    s32 i;                      /* between the two loops the height of the window */
    s32 y;
    s32 lineWidth;
    s32 width;
    s32 glow;
    s32 step;
    u8 *colour;
    u32 top;                    /* of the question */

    fontSetSize(1.0f);
    menuTouchText();
    step = dkr_touch_shown() ? TOUCH_STEP : 16;
    for (i = 0, width = menuGrown(160); i < gPauseOptionCount; i++) {
        lineWidth = fontTextWidth(gPauseOptions[i], 0, 0) + 8;
        if (width < lineWidth) {
            width = lineWidth;
        }
    }
    i = (gPauseOptionCount * step) + menuGrown(28);
    if (dkr_touch_shown() && i < TOUCH_QUESTION) {
        i = TOUCH_QUESTION;
    }
    y = 120;
    textWindowHideSprites(WINDOW_MENU);
    textWindowClear(WINDOW_MENU);
    textWindowSetBox(WINDOW_MENU, 160 - (width >> 1), y - (i >> 1), (width >> 1) + 160, (i >> 1) + y);
    colour = gPauseColours[joypadPlug(gPausePlayer)];
    textWindowSetFill(WINDOW_MENU, colour[0], colour[1], colour[2], colour[3]);
    textWindowSetFont(WINDOW_MENU, 0);
    textWindowSetBackColour(WINDOW_MENU, 128, 128, 255, 0);
    colour = gPauseTextColours[joypadPlug(gPausePlayer)];
    textWindowSetColour(WINDOW_MENU, colour[0], colour[1], colour[2], colour[3], 255);
    glow = gMenuBlink * 8;
    if (glow >= 256) {
        glow = 511 - glow;
    }
    if (gMenuConfirm != CONFIRM_NONE) {
        if (gTrophyWorld != 0) {
            top = (i >> 1) - menuGrown(26);
            textWindowAdd(WINDOW_MENU, TEXT_CENTRE, top + menuGrown(8), gMenuText[TEXT_QUIT_TROPHY_RACE_SURE], 1, ALIGN_CENTRE);
        } else {
            top = (i >> 1) - menuGrown(26);
            textWindowAdd(WINDOW_MENU, TEXT_CENTRE, top + menuGrown(8), gMenuText[TEXT_QUIT_GAME_SURE], 1, ALIGN_CENTRE);
        }
        if (gMenuConfirm == CONFIRM_OK) {
            textWindowSetColour(WINDOW_MENU, 255, 255, 255, glow, 255);
        } else {
            textWindowSetColour(WINDOW_MENU, 255, 255, 255, 0, 255);
        }
        dkr_touch_pick(CONFIRM_OK, DKR_THEN_A);
        textWindowAdd(WINDOW_MENU, TEXT_CENTRE, top + menuGrown(28), gMenuText[TEXT_OK], 1, ALIGN_CENTRE);
        if (gMenuConfirm == CONFIRM_CANCEL) {
            textWindowSetColour(WINDOW_MENU, 255, 255, 255, glow, 255);
        } else {
            textWindowSetColour(WINDOW_MENU, 255, 255, 255, 0, 255);
        }
        dkr_touch_pick(CONFIRM_CANCEL, DKR_THEN_A);
        textWindowAdd(WINDOW_MENU, TEXT_CENTRE, top + menuGrown(28) + step, gMenuText[TEXT_CANCEL], 1, ALIGN_CENTRE);
    } else {
        textWindowAdd(WINDOW_MENU, TEXT_CENTRE, menuGrown(12), gMenuText[TEXT_PAUSE_OPTIONS], gPausePlayer + 1, ALIGN_CENTRE);
        for (i = 0, y = menuGrown(32); i < gPauseOptionCount; i++) {
            if (i == gPakController) {
                textWindowSetColour(WINDOW_MENU, 255, 255, 255, glow, 255);
            } else {
                textWindowSetColour(WINDOW_MENU, 255, 255, 255, 0, 255);
            }
            dkr_touch_pick(i, DKR_THEN_A);
            textWindowAdd(WINDOW_MENU, TEXT_CENTRE, y, gPauseOptions[i], 1, ALIGN_CENTRE);
            y += step;
        }
    }
    fontSetSize(1.0f);
    textWindowShow(WINDOW_MENU);
}

/* @implements 0x80094170 us pauseMenuLoop
   WHAT IT DOES: runs the pause menu and answers what was chosen, a few frames later
   HOW: quitting asks first; only the player who stopped the game is listened to
   WAITS: no
   entry: the display list (not used), frames passed; exit: a PAUSE_ number, 0 to stay */
s32 pauseMenuLoop(Gfx **dlist, s32 updateRate) {
    s32 buttons;
    s8 old;
    char *option;
    s32 player;
    s32 stick;

    if (gPauseOptionCount == 0) {
        audioSetMuteMode(0);
        return PAUSE_STAY;
    }
    audioSetMuteMode(1);
    gMenuBlink = (gMenuBlink + updateRate) & 0x3F;
    menuInputUpdate();
    buttons = 0;
    if (!gMenuIgnoreInput) {
        player = gPausePlayer;
        buttons = joypadNew(player);
    }
    if (dkr_touch_picked() >= 0 && gMenuDelay == 0) {
        if (gMenuConfirm != CONFIRM_NONE) {
            gMenuConfirm = dkr_touch_picked();
        } else {
            gPakController = dkr_touch_picked();
        }
    }
    if (gMenuDelay == 0) {
        if (gMenuConfirm != CONFIRM_NONE) {
            if (buttons & BUTTONS_ACCEPT) {
                soundPlay(SOUND_SELECT, NULL);
                if (gMenuConfirm == CONFIRM_OK) {
                    gMenuDelay = 1;
                } else {
                    gMenuConfirm = CONFIRM_NONE;
                }
            } else if (buttons & CONT_B) {
                soundPlay(SOUND_SELECT, NULL);
                gMenuConfirm = CONFIRM_NONE;
            } else {
                old = gMenuConfirm;
                player = gPausePlayer;
                if (gMenuStickY[player] != 0) {
                    gMenuConfirm = 3 - gMenuConfirm;
                }
                if (old != gMenuConfirm) {
                    soundPlay(SOUND_MOVE, NULL);
                }
            }
        } else if (buttons & BUTTONS_ACCEPT) {
            soundPlay(SOUND_SELECT, NULL);
            option = gPauseOptions[gPakController];
            if (option == gMenuText[TEXT_QUIT_GAME] || (gTrophyWorld != 0 && option == gMenuText[TEXT_QUIT_TROPHY_RACE])) {
                gMenuConfirm = CONFIRM_CANCEL;
            } else {
                gMenuDelay = 1;
            }
        } else {
            old = gPakController;
            player = gPausePlayer;
            stick = gMenuStickY[player];
            if (stick < 0) {
                gPakController++;
            }
            if (stick > 0) {
                gPakController--;
            }
            if (gPakController < 0) {
                gPakController = gPauseOptionCount - 1;
            }
            if (gPakController >= gPauseOptionCount) {
                gPakController = 0;
            }
            if (old != gPakController) {
                soundPlay(SOUND_MOVE, NULL);
            }
        }
    } else {
        gMenuDelay++;
        if (gMenuDelay > CLOSE_DELAY) {
            option = gPauseOptions[gPakController];
            pauseMenuClose();
            if (gMenuConfirm == CONFIRM_OK) {
                if (gTrophyWorld != 0) {
                    return pauseTrophyLeave();
                }
                return PAUSE_QUIT;
            }
            return pauseAnswer(option);
        }
    }
    pauseMenuDraw(updateRate);
    gMenuIgnoreInput = 0;
    return PAUSE_STAY;
}

/* @implements 0x800945B0 us pauseMenuClose
   WHAT IT DOES: closes the pause menu's window
   HOW: no options: no menu
   WAITS: no
   entry: nothing; exit: nothing */
void pauseMenuClose(void) {
    rumbleEnable(1);
    textWindowHide(WINDOW_MENU);
    textWindowClear(WINDOW_MENU);
    gPauseOptionCount = 0;
}

/* @implements 0x800945E4 us pauseMenuCancel
   WHAT IT DOES: closes the pause menu for the game
   HOW: as pauseMenuClose
   WAITS: no
   entry: nothing; exit: nothing */
void pauseMenuCancel(void) {
    pauseMenuClose();
}

/* wayLine: the menu's line that starts the race again, or the one that leaves it
   entry: whether it is to leave; exit: the line, NULL when there is none here */
static char *wayLine(s32 leaves) {
    char *line;
    char *option;
    s32 i;

    pauseListMake();
    line = NULL;
    for (i = 0; i < gPauseOptionCount; i++) {
        option = gPauseOptions[i];
        if (leaves ? option == gMenuText[TEXT_RETURN_TO_LOBBY] || option == gMenuText[TEXT_SELECT_TRACK]
                         || option == gMenuText[TEXT_ABANDON_CHALLENGE] || option == gMenuText[TEXT_QUIT_TROPHY_RACE]
                   : option == gMenuText[TEXT_RESTART_RACE] || option == gMenuText[TEXT_RESTART_CHALLENGE]) {
            line = option;
        }
    }
    gPauseOptionCount = 0;              /* (this menu is not open) */
    return line;
}

/* pauseMenuHasWay: whether this menu would offer to start the race again, or to leave it, for the menu
   that takes its place (pausescreen.c) */
s32 pauseMenuHasWay(s32 leaves) {
    return wayLine(leaves) != NULL;
}

/* pauseMenuTakeWay: that was chosen; exit: a PAUSE_ number, as pauseMenuLoop's, 0 when it is not there */
s32 pauseMenuTakeWay(s32 leaves) {
    char *line;

    line = wayLine(leaves);
    if (line == NULL) {
        return PAUSE_STAY;
    }
    return line == gMenuText[TEXT_QUIT_TROPHY_RACE] ? pauseTrophyLeave() : pauseAnswer(line);
}
