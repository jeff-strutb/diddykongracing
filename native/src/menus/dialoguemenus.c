/* dialoguemenus.c: the talks in the adventure: the genie's challenges and vehicles, TT's ghosts and
 * the state of the adventure, and the questions before a trophy race and after a lost boss race.
 */
#include "menuscreens.h"
#include "dkr_touch.h"

/* which talk, as dialogueLoop gets it */
#define TALK_TAJ 0
#define TALK_TT 2
#define TALK_TEXTBOX 3                  /* the text box of textbox.c */
#define TALK_TROPHY 4
#define TALK_BOSS_AGAIN 5

#define WINDOW_TALK 1
#define ALIGN_TOP 4                     /* in the middle across */

/* gDialoguePage with Taj; below 0 the page after which it is reached, and his line is spoken first */
#define TAJ_MAIN 1
#define TAJ_VEHICLES 2
#define TAJ_CHALLENGES 3
#define TAJ_RESULT 4
#define TAJ_RESULT_WAIT 5
#define TAJ_LEAVE 6
#define TAJ_LEAVE_2 7
#define TAJ_VEHICLE_CHOSEN 98           /* as the page it came from, but nothing can be chosen */
#define TAJ_CHALLENGE_CHOSEN 99

/* gDialoguePage with TT */
#define TT_MAIN 0
#define TT_MESSAGE 1
#define TT_STATUS 4
#define TT_INTRODUCTION 5
#define TT_PAK_PROBLEM 6
#define TT_SAVED 7
#define TT_SAVING 8
#define TT_LEAVE 10

/* what a talk answers */
#define TALK_LEAVE 3
#define TALK_LEAVE_LATER 4
#define TALK_CHALLENGE 0x40             /* with the challenge */
#define TALK_VEHICLE 0x80               /* with the vehicle */

#define SOUND_TALK_MOVE 178
#define SOUND_TAJ_VEHICLES 564
#define SOUND_TAJ_BACK 568
#define SOUND_TAJ_CHALLENGES 569
#define SOUND_TAJ_NO_CHALLENGE 570
#define SOUND_TT_STATUS 558
#define SOUND_TT_STATUS_END 559
#define SOUND_TT_OFF 560
#define SOUND_TT_ON 561

#define FLAG_TT_MET 2                   /* of GameState.cutsceneFlags */
#define FLAG_STATUS_PICTURE 4

#define TEXT_SAVE_GHOST_TT 27
#define TEXT_OPTIONS 36
#define TEXT_CHANGE_VEHICLE 37
#define TEXT_CHALLENGES 39
#define TEXT_CHOOSE_VEHICLE 40
#define TEXT_CAR 41
#define TEXT_HOVERCRAFT 42
#define TEXT_PLANE 43
#define TEXT_BACK 44
#define TEXT_CHOOSE_CHALLENGE 45
#define TEXT_CAR_CHALLENGE 46
#define TEXT_HOVERCRAFT_CHALLENGE 47
#define TEXT_PLANE_CHALLENGE 48
#define TEXT_BOSS_AGAIN 49
#define TEXT_BOSS_AGAIN_2 50
#define TEXT_LEAVE 51
#define TEXT_TT_INTRODUCTION 52
#define TEXT_PAK_TITLE 64
#define TEXT_TIME_TRIAL_ON 65
#define TEXT_TIME_TRIAL_OFF 66
#define TEXT_STATUS 71
#define TEXT_GHOST_1 159
#define TEXT_GHOST_2 160
#define TEXT_GHOST_SAVED 161
#define TEXT_GHOST_4 162
#define TEXT_ENTER_TROPHY 180

/* gMenuSprites of the state of the adventure */
#define STATUS_NUMBER 0
#define STATUS_PICTURE 8
#define STATUS_PICTURE_2 9
#define STATUS_BALLOON 10
#define STATUS_TROPHY 13
#define STATUS_KEY 14
#define STATUS_AMULET 15
#define STATUS_AMULET_2 16

extern s8 gDialoguePage;
extern s8 gDialogueCursor;              /* the chosen line */
extern s8 gDialogueLines;               /* lines written so far */
extern s8 gDialogueNextY;               /* where the next goes */
extern s8 gDialogueChosen;              /* the answer of the chosen line */
extern s8 gDialogueDone;                /* the next line is written dark: it was done before */
extern s8 gDialogueGreeted;
extern s8 gDialogueResult;              /* a challenge's result, as the page Taj starts with */
extern s8 gDialogueOpen;
extern s8 gDialogueAsked[];             /* for each talk: it was started, this frame */
extern s8 gStatusShown;                 /* 1: textures just loaded; 2: drawn */
extern s32 gGhostSaveWait;              /* ticks PLEASE WAIT was shown */
extern s32 gGhostSavePage;              /* the page after it */
extern char **gGhostMessage;            /* lines about the controller pak */
extern char *gGhostMessageBadPak[];              /* the messages: any other trouble, */
extern char *gGhostMessagePakFull[];
extern char *gGhostMessageNoPak[];
extern char *gGhostMessageCorrupt[];
extern s16 gStatusTextures[];                /* textures of the state of the adventure */
extern s16 gStatusSprites[];                /* sprites */

/* @implements 0x8009CF68 us dialogueStart
   WHAT IT DOES: starts a talk, or keeps it on
   HOW: at its first page, but for the text box
   WAITS: no
   entry: which; exit: the talk's state */
void dialogueStart(s32 dialogue) {
    if (!gDialogueAsked[dialogue]) {
        if (dialogue != TALK_TEXTBOX) {
            gDialoguePage = 0;
            gDialogueCursor = 0;
        }
        gDialogueOpen = 1;
        gDialogueAsked[dialogue] = 1;
    }
}

/* @implements 0x8009CFB0 us dialogueEnd
   WHAT IT DOES: closes the talk's window
   HOW: when one is open
   WAITS: no
   entry: nothing; exit: gDialogueOpen */
void dialogueEnd(void) {
    if (gDialogueOpen) {
        gDialogueOpen = 0;
        textWindowHide(WINDOW_TALK);
        menuInputStart();
    }
}

/* @implements 0x8009CFEC us dialogueLoop
   WHAT IT DOES: runs a talk for a tick
   HOW: not in the tick it starts in, and not while the text box is used
   WAITS: for the controller pak
   entry: which; exit: 0, or what was chosen */
s32 dialogueLoop(s32 dialogue) {
    s32 result;

    gDialogueAsked[dialogue] = 0;
    if (textboxState() && dialogue != TALK_TEXTBOX) {
        return 0;
    }
    if (gDialogueOpen) {
        return 0;
    }
    if (dialogue != TALK_TEXTBOX) {
        gameHoldPause(1);
    }
    result = 0;
    menuInputUpdate();
    if (dkr_touch_picked() >= 0 && dialogue != TALK_TEXTBOX) {
        gDialogueCursor = dkr_touch_picked();   /* before the lines are written: they tell what is chosen */
    }
    fontSetSize(1.0f);
    textWindowClear(WINDOW_TALK);
    textWindowShow(WINDOW_TALK);
    textWindowSetFill(WINDOW_TALK, 0, 0, 0, 128);
    actorsHold();
    switch (dialogue) {
        case TALK_TAJ:
            result = dialogueTaj();
            break;
        case TALK_TT:
            result = dialogueTT();
            break;
        case TALK_TEXTBOX:
            result = textboxDraw();
            break;
        case TALK_TROPHY:
            result = dialogueTrophy();
            break;
        case TALK_BOSS_AGAIN:
            result = dialogueBossAgain();
            break;
    }
    fontSetSize(1.0f);
    if (dialogue != TALK_TEXTBOX && dialogue != TALK_TROPHY && gDialogueLines == 0) {
        dkr_touch_ask();
    }
    return result;
}

/* @implements 0x8009D118 us dialogueSetLineColour
   WHAT IT DOES: sets the colour of a line: light when it is chosen, blue else
   HOW: fainter when gDialogueDone, for one line
   WAITS: no
   entry: whether it is chosen; exit: gDialogueDone 0 */
void dialogueSetLineColour(s32 chosen) {
    if (!chosen) {
        textWindowSetColour(WINDOW_TALK, 0, 0, 127, 90, 255);
        if (gDialogueDone) {
            textWindowSetColour(WINDOW_TALK, 0, 0, 127, 90, 120);
        }
    } else {
        textWindowSetColour(WINDOW_TALK, 207, 207, 207, 90, 255);
    }
    gDialogueDone = 0;
}

/* @implements 0x8009D1B8 us dialogueAddLine
   WHAT IT DOES: writes a line that can be chosen
   HOW: below the one before
   WAITS: no
   entry: the text, its height, its answer; exit: gDialogueChosen when the cursor is on it */
void dialogueAddLine(char *text, s32 height, s32 answer) {
    dialogueSetLineColour(gDialogueCursor == gDialogueLines);
    if (gDialogueCursor == gDialogueLines) {
        gDialogueChosen = answer;
    }
    if (text == gMenuText[TEXT_TIME_TRIAL_ON] || text == gMenuText[TEXT_TIME_TRIAL_OFF]) {
        dkr_touch_pick(gDialogueLines, timeTrialIsChosen() ? DKR_THEN_LEFT : DKR_THEN_RIGHT);
    } else {
        dkr_touch_pick(gDialogueLines, DKR_THEN_A);
    }
    textWindowAdd(WINDOW_TALK, TEXT_CENTRE, menuGrown(gDialogueNextY), text, 1, ALIGN_TOP);
    gDialogueNextY += height;
    gDialogueLines++;
}

/* talkBox: the window of a talk's page. One with lines to choose is larger for a finger, its text as well
   entry: its right and lower edge, whether there are lines to choose; exit: the window, the text's size */
static void talkBox(s32 right, s32 bottom, s32 choose) {
    if (choose) {
        right = 24 + menuGrown(right - 24);
        bottom = 16 + menuGrown(bottom - 16);
        menuTouchText();
    }
    textWindowSetBox(WINDOW_TALK, 24, 16, right, bottom);
    textWindowSetFont(WINDOW_TALK, 0);
}

/* @implements 0x8009D26C us dialogueMoveCursor
   WHAT IT DOES: moves the cursor with the first controller's stick
   HOW: around at both ends
   WAITS: no
   entry: gDialogueLines; exit: gDialogueCursor */
void dialogueMoveCursor(void) {
    if (gMenuStickY[0] < 0) {
        gDialogueCursor++;
        soundPlay(SOUND_TALK_MOVE, NULL);
    } else if (gMenuStickY[0] > 0) {
        gDialogueCursor--;
        soundPlay(SOUND_TALK_MOVE, NULL);
    }
    if (gDialogueCursor < 0) {
        gDialogueCursor = gDialogueLines - 1;
    }
    if (gDialogueCursor >= gDialogueLines) {
        gDialogueCursor = 0;
    }
}

/* @implements 0x8009D324 us dialogueForgetGreeting (unreached)
   WHAT IT DOES: clears gDialogueGreeted
   HOW: writes 0
   WAITS: no
   entry: nothing; exit: nothing */
void dialogueForgetGreeting(void) {
    gDialogueGreeted = 0;
}

/* @implements 0x8009D330 us dialogueSetResult
   WHAT IT DOES: tells what Taj talks about next
   HOW: gDialogueResult
   WAITS: no
   entry: the number; exit: nothing */
void dialogueSetResult(s32 vehicle) {
    gDialogueResult = vehicle;
}

/* @implements 0x8009D33C us dialogueChangePage
   WHAT IT DOES: turns a page, if it is the one that shows
   HOW: gDialoguePage
   WAITS: no
   entry: the page, the one to show; exit: nothing */
void dialogueChangePage(s32 from, s32 to) {
    if (gDialoguePage == from) {
        gDialoguePage = to;
    }
}

/* @implements 0x8009D360 us dialogueTaj
   WHAT IT DOES: Taj's talk: another vehicle, a challenge, or go; after a challenge its result
   HOW: the lines of the page are written first, then the buttons answered
   WAITS: no
   entry: nothing; exit: 0, 3 or 4 to go, a vehicle with 0x80, a challenge with 0x40 */
s32 dialogueTaj(void) {
    s32 result;
    s32 buttons;
    GameState *state;

    state = gameStateGet();
    if (gDialogueResult && gDialoguePage == 0) {
        gDialoguePage = -gDialogueResult;
    }
    if (gDialoguePage == 0) {
        gDialoguePage = TAJ_MAIN;
    }
    if (gDialoguePage > 0 && gDialoguePage < TAJ_RESULT) {
        talkBox(184, 124, TRUE);
    }
    result = 0;
    buttons = joypadNew(0);
    gDialogueLines = 0;
    switch (gDialoguePage) {
        case TAJ_VEHICLES:
        case TAJ_VEHICLE_CHOSEN:
            textWindowAdd(WINDOW_TALK, TEXT_CENTRE, menuGrown(6), gMenuText[TEXT_CHOOSE_VEHICLE], 1, ALIGN_TOP);
            gDialogueNextY = 30;
            dialogueAddLine(gMenuText[TEXT_CAR], 20, 0);
            dialogueAddLine(gMenuText[TEXT_HOVERCRAFT], 20, 1);
            dialogueAddLine(gMenuText[TEXT_PLANE], 20, 2);
            dialogueAddLine(gMenuText[TEXT_BACK], 20, 3);
            break;
        case TAJ_CHALLENGES:
        case TAJ_CHALLENGE_CHOSEN:
            textWindowAdd(WINDOW_TALK, TEXT_CENTRE, menuGrown(6), gMenuText[TEXT_CHOOSE_CHALLENGE], 1, ALIGN_TOP);
            gDialogueNextY = 30;
            if (state->challengeFlags & 1) {
                gDialogueDone = state->challengeFlags & 8;
                dialogueAddLine(gMenuText[TEXT_CAR_CHALLENGE], 20, 0);
            }
            if (state->challengeFlags & 2) {
                gDialogueDone = state->challengeFlags & 0x10;
                dialogueAddLine(gMenuText[TEXT_HOVERCRAFT_CHALLENGE], 20, 1);
            }
            if (state->challengeFlags & 4) {
                gDialogueDone = state->challengeFlags & 0x20;
                dialogueAddLine(gMenuText[TEXT_PLANE_CHALLENGE], 20, 2);
            }
            dialogueAddLine(gMenuText[TEXT_BACK], 20, 3);
            break;
    }
    switch (gDialoguePage) {
        case 0:
            textboxShow(7);
            gDialoguePage = TAJ_MAIN;
            gDialogueGreeted = 1;
            break;
        case TAJ_MAIN:
            gDialogueResult = 0;
            textWindowAdd(WINDOW_TALK, TEXT_CENTRE, menuGrown(6), gMenuText[TEXT_OPTIONS], 1, ALIGN_TOP);
            gDialogueNextY = 30;
            dialogueAddLine(gMenuText[TEXT_CHANGE_VEHICLE], 20, 0);
            if (state->challengeFlags & 7) {
                dialogueAddLine(gMenuText[TEXT_CHALLENGES], 20, 1);
            }
            dialogueAddLine(gMenuText[TEXT_RETURN], 20, 2);
            dialogueMoveCursor();
            if (buttons & CONT_B) {
                result = TALK_LEAVE;
                soundPlay(SOUND_BACK, NULL);
            } else if (buttons & CONT_A) {
                soundPlay(SOUND_SELECT, NULL);
                switch (gDialogueChosen) {
                    case 1:
                        gDialoguePage = TAJ_CHALLENGES;
                        gDialogueCursor = 0;
                        wardenSpeak(SOUND_TAJ_CHALLENGES, 1);
                        break;
                    case 2:
                        result = TALK_LEAVE;
                        break;
                    case 0:
                        gDialoguePage = TAJ_VEHICLES;
                        gDialogueCursor = 0;
                        wardenSpeak(SOUND_TAJ_VEHICLES, 1);
                        break;
                }
            }
            break;
        case TAJ_VEHICLES:
            dialogueMoveCursor();
            if (buttons & CONT_B) {
                soundPlay(SOUND_BACK, NULL);
                wardenSpeak(SOUND_TAJ_BACK, 1);
                gDialoguePage = TAJ_MAIN;
                gDialogueCursor = 0;
            } else if (buttons & CONT_A) {
                if (gDialogueChosen != 3) {
                    result = gDialogueChosen | TALK_VEHICLE;
                    gDialoguePage = TAJ_VEHICLE_CHOSEN;
                } else {
                    gDialoguePage = TAJ_MAIN;
                    gDialogueCursor = 0;
                    wardenSpeak(SOUND_TAJ_BACK, 1);
                }
            }
            break;
        case TAJ_CHALLENGES:
            dialogueMoveCursor();
            if ((buttons & CONT_B) || ((buttons & CONT_A) && gDialogueChosen == 3)) {
                soundPlay(SOUND_BACK, NULL);
                wardenSpeak(SOUND_TAJ_NO_CHALLENGE, 1);
                gDialoguePage = TAJ_MAIN;
                gDialogueCursor = 3;
            } else if (buttons & CONT_A) {
                result = gDialogueChosen | TALK_CHALLENGE;
                soundPlay(SOUND_SELECT, NULL);
                gDialoguePage = TAJ_CHALLENGE_CHOSEN;
            }
            break;
        case -3:
        case -2:
        case -1:
            textboxShow(8 - gDialoguePage);
            gDialoguePage = TAJ_RESULT;
            break;
        case -4:
            textboxShow(17);
            gDialogueResult = 0;
            gDialoguePage = TAJ_MAIN;
            gDialogueCursor = 3;
            break;
        case -5:
            textboxShow(21);
            gDialogueResult = 0;
            gDialoguePage = TAJ_LEAVE_2;
            gDialogueCursor = 0;
            break;
        case -8:
        case -7:
        case -6:
            textboxShow(12 - gDialoguePage);
            gDialoguePage = TAJ_LEAVE;
            gDialogueCursor = 0;
            break;
        case TAJ_RESULT:
            result = (gDialogueResult - 1) | TALK_CHALLENGE;
            gDialoguePage = TAJ_RESULT_WAIT;
            textWindowHide(WINDOW_TALK);
            break;
        case TAJ_RESULT_WAIT:
            gDialogueResult = 0;
            textWindowHide(WINDOW_TALK);
            break;
        case TAJ_LEAVE:
        case TAJ_LEAVE_2:
            result = TALK_LEAVE_LATER;
            if (gDialoguePage == TAJ_LEAVE_2) {
                result = TALK_LEAVE;
            }
            gDialogueOpen = 0;
            textWindowHide(WINDOW_TALK);
            gDialogueResult = 0;
            gDialoguePage = 0;
            break;
    }
    return result;
}

/* @implements 0x8009D9F4 us dialogueBossAgain
   WHAT IT DOES: asks whether to race a boss again
   HOW: two lines
   WAITS: no
   entry: nothing; exit: 0, 1 to try again, 2 to leave */
s32 dialogueBossAgain(void) {
    s32 result;
    s32 buttons;

    talkBox(184, 135, TRUE);
    result = 0;
    buttons = joypadNew(0);
    gDialogueLines = 0;
    gDialogueResult = 0;
    textWindowAdd(WINDOW_TALK, TEXT_CENTRE, menuGrown(6), gMenuText[TEXT_BOSS_AGAIN], 1, ALIGN_TOP);
    textWindowAdd(WINDOW_TALK, TEXT_CENTRE, menuGrown(20), gMenuText[TEXT_BOSS_AGAIN_2], 1, ALIGN_TOP);
    gDialogueNextY = 50;
    dialogueAddLine(gMenuText[TEXT_TRY_AGAIN], 20, 0);
    dialogueAddLine(gMenuText[TEXT_LEAVE], 20, 1);
    dialogueMoveCursor();
    if (buttons & CONT_A) {
        soundPlay(SOUND_SELECT, NULL);
        switch (gDialogueChosen) {
            case 0:
                result = 1;
                break;
            case 1:
                result = 2;
                break;
        }
    }
    return result;
}

/* @implements 0x8009DB3C us dialogueTT
   WHAT IT DOES: TT's talk: the state of the adventure, the time trial on or off, the ghost of the
        last race saved on a controller pak
   HOW: the ghost is only written after PLEASE WAIT was shown for five of the console's frames
   WAITS: for the controller pak
   entry: nothing; exit: 0, 3 to go */
s32 dialogueTT(void) {
    s32 result;
    s32 buttons;
    s32 i;
    s32 y;
    s32 answer;
    GameState *state;

    state = gameStateGet();
    if (menuIsTwoPlayerAdventure()) {
        state->cutsceneFlags |= FLAG_TT_MET;
    }
    if (!(state->cutsceneFlags & FLAG_TT_MET)) {
        gDialoguePage = TT_INTRODUCTION;
    }
    if (gDialoguePage != TT_STATUS && gDialoguePage != TT_INTRODUCTION) {
        result = 120;
        if (ghostCanBeSaved()) {
            result = 136;
        }
        talkBox(192, result, gDialoguePage == TT_MAIN || gDialoguePage == TT_LEAVE);
    } else {
        talkBox(184, 220, FALSE);
    }
    result = 0;
    buttons = joypadNew(0);
    gDialogueLines = 0;
    gDialogueNextY = 32;
    switch (gDialoguePage) {
        case TT_MAIN:
        case TT_LEAVE:
            textWindowAdd(WINDOW_TALK, TEXT_CENTRE, menuGrown(6), gMenuText[TEXT_OPTIONS], 1, ALIGN_TOP);
            dialogueAddLine(gMenuText[TEXT_STATUS], 20, 3);
            if (!menuIsTwoPlayerAdventure()) {
                if (timeTrialIsChosen()) {
                    dialogueAddLine(gMenuText[TEXT_TIME_TRIAL_ON], 20, 0);
                } else {
                    dialogueAddLine(gMenuText[TEXT_TIME_TRIAL_OFF], 20, 0);
                }
                if (ghostCanBeSaved()) {
                    dialogueAddLine(gMenuText[TEXT_SAVE_GHOST_TT], 20, 1);
                }
            }
            dialogueAddLine(gMenuText[TEXT_RETURN], 20, 2);
            dialogueMoveCursor();
            if (gDialogueChosen == 0) {
                if (gMenuStickX[0] > 0) {
                    if (!timeTrialIsChosen()) {
                        timekeeperSpeak(SOUND_TT_ON, 1);
                    }
                    timeTrialSet(1);
                } else if (gMenuStickX[0] < 0) {
                    if (timeTrialIsChosen() == 1) {
                        timekeeperSpeak(SOUND_TT_OFF, 1);
                    }
                    timeTrialSet(0);
                }
            }
            if ((buttons & CONT_A) && gDialoguePage != TT_LEAVE) {
                switch (gDialogueChosen) {
                    case 1:
                        soundPlay(SOUND_SELECT, NULL);
                        gGhostSaveWait = 0;
                        gGhostSavePage = 0;
                        gDialoguePage = TT_SAVING;
                        break;
                    case 3:
                        soundPlay(SOUND_SELECT, NULL);
                        timekeeperSpeak(SOUND_TT_STATUS, 1);
                        menuTexturesLoad(gStatusTextures);
                        menuSpritesLoad(gStatusSprites);
                        gStatusShown = 1;
                        gDialoguePage = TT_STATUS;
                        break;
                }
                result = gDialogueChosen + 1;
            } else if (buttons & CONT_B) {
                soundPlay(SOUND_BACK, NULL);
                result = TALK_LEAVE;
            }
            if (gDialoguePage == TT_STATUS) {
                result = 0;
            }
            if (result == TALK_LEAVE) {
                gDialoguePage = TT_LEAVE;
            }
            if (gDialoguePage == TT_LEAVE) {
                result = TALK_LEAVE;
            }
            break;
        case TT_MESSAGE:
            i = 0;
            while (gGhostMessage[i] != NULL) {
                i++;
            }
            if (i > 0) {
                y = 58 - ((i - 1) << 3);
                i = 0;
                while (gGhostMessage[i] != NULL) {
                    textWindowAdd(WINDOW_TALK, TEXT_CENTRE, y, gGhostMessage[i], 1, ALIGN_TOP);
                    y += 16;
                    i++;
                }
            }
            if (buttons & (CONT_A | CONT_B)) {
                gDialoguePage = TT_MAIN;
            }
            break;
        case TT_STATUS:
            if (buttons & (CONT_A | CONT_B)) {
                gDialoguePage = TT_MAIN;
                gStatusShown = 0;
                menuTexturesFree(gStatusTextures);
                timekeeperSpeak(SOUND_TT_STATUS_END, 1);
            }
            break;
        case TT_INTRODUCTION:
            i = TEXT_TT_INTRODUCTION;
            while (gMenuText[i] != NULL) {
                textWindowAdd(WINDOW_TALK, TEXT_CENTRE, ((i - TEXT_TT_INTRODUCTION) * 16) + 6, gMenuText[i], 1, ALIGN_TOP);
                i++;
            }
            if (buttons & (CONT_A | CONT_B)) {
                state->cutsceneFlags |= FLAG_TT_MET;
                gDialoguePage = TT_MAIN;
            }
            break;
        case TT_PAK_PROBLEM:
            textWindowAdd(WINDOW_TALK, TEXT_CENTRE, 34, gMenuText[TEXT_GHOST_1], 1, ALIGN_TOP);
            textWindowAdd(WINDOW_TALK, TEXT_CENTRE, 50, gMenuText[TEXT_GHOST_2], 1, ALIGN_TOP);
            textWindowAdd(WINDOW_TALK, TEXT_CENTRE, 66, gMenuText[TEXT_GHOST_4], 1, ALIGN_TOP);
            if (buttons & BUTTONS_ACCEPT) {
                soundPlay(SOUND_SELECT, NULL);
                gGhostSaveWait = 0;
                gGhostSavePage = TT_SAVED;
                gDialoguePage = TT_SAVING;
            } else if (buttons & CONT_B) {
                soundPlay(SOUND_BACK, NULL);
                gDialoguePage = TT_MAIN;
            }
            break;
        case TT_SAVED:
            textWindowAdd(WINDOW_TALK, TEXT_CENTRE, 34, gMenuText[TEXT_GHOST_1], 1, ALIGN_TOP);
            textWindowAdd(WINDOW_TALK, TEXT_CENTRE, 50, gMenuText[TEXT_GHOST_SAVED], 1, ALIGN_TOP);
            textWindowAdd(WINDOW_TALK, TEXT_CENTRE, 66, gMenuText[TEXT_GHOST_4], 1, ALIGN_TOP);
            if (buttons & (BUTTONS_ACCEPT | CONT_B)) {
                gDialoguePage = TT_MAIN;
            }
            break;
        case TT_SAVING:
            textWindowAdd(WINDOW_TALK, TEXT_CENTRE, 50, gMenuText[TEXT_PLEASE_WAIT], 1, ALIGN_TOP);
            gGhostSaveWait++;
            if (gGhostSaveWait >= tickCount(5)) {
                answer = ghostSave(0) & 0xFF;
                if (answer == 5) {
                    answer = ghostSave(0) & 0xFF;
                }
                switch (answer) {
                    case 0:
                        gDialoguePage = gGhostSavePage;
                        break;
                    case 7:
                        gDialoguePage = TT_PAK_PROBLEM;
                        break;
                    case 1:
                        gGhostMessage = gGhostMessageNoPak;
                        gDialoguePage = TT_MESSAGE;
                        break;
                    case 4:
                    case 6:
                        gGhostMessage = gGhostMessagePakFull;
                        gDialoguePage = TT_MESSAGE;
                        break;
                    case 9:
                        gGhostMessage = gGhostMessageCorrupt;
                        gDialoguePage = TT_MESSAGE;
                        break;
                    default:
                        gGhostMessage = gGhostMessageBadPak;
                        gDialoguePage = TT_MESSAGE;
                        break;
                }
            }
            break;
    }
    if (gDialoguePage == TT_MESSAGE || gDialoguePage == 2 || gDialoguePage == 3) {
        textWindowAdd(WINDOW_TALK, TEXT_CENTRE, 6, gMenuText[TEXT_PAK_TITLE], 1, ALIGN_TOP);
    }
    return result;
}

/* @implements 0x8009E3D0 us dialogueDrawStatus
   WHAT IT DOES: draws the state of the adventure: the balloons, the two amulets, the trophies and
        the keys
   HOW: gMenuSprites placed one after the other; not in the first frame, the textures were loaded in it
   WAITS: no
   entry: nothing; exit: gMenuDlist */
void dialogueDrawStatus(void) {
    s32 i;
    s32 x;
    s32 count;
    s32 y;
    s32 mask;
    GameState *state;
    s32 row;
    s32 column;

    if (gStatusShown == 1) {
        gStatusShown++;
    } else {
        state = gameStateGet();
        spriteSetFrameDirect(1);
        y = 20;
        count = STATUS_PICTURE;
        if (state->cutsceneFlags & FLAG_STATUS_PICTURE) {
            count = STATUS_PICTURE_2;
        }
        x = 50;
        gMenuSprites[count].trans.x = x - 124;
        gMenuSprites[count].trans.y = 65 - y;
        menuSpriteDraw(count);
        spriteSetMode(0);
        x = 95;
        gMenuSprites[STATUS_NUMBER].trans.x = x - 124;
        gMenuSprites[STATUS_NUMBER].trans.y = 98 - y;
        gMenuSprites[STATUS_NUMBER].trans.x -= 6.0f;
        mask = state->balloons[0] / 10;
        if (mask) {
            gMenuSprites[STATUS_NUMBER].frame = mask;
            menuSpriteDraw(STATUS_NUMBER);
            gMenuSprites[STATUS_NUMBER].trans.x += 12.0f;
        }
        gMenuSprites[STATUS_NUMBER].frame = state->balloons[0] % 10;
        menuSpriteDraw(STATUS_NUMBER);
        x = 75;
        gMenuSprites[STATUS_BALLOON].trans.x = x - 124;
        gMenuSprites[STATUS_BALLOON].trans.y = 98 - y;
        menuSpriteDraw(STATUS_BALLOON);
        spriteSetMode(1);
        y += 50;
        x = 35;
        gMenuSprites[STATUS_AMULET].trans.x = x - 124;
        gMenuSprites[STATUS_AMULET].trans.y = 95 - y;
        gMenuSprites[STATUS_AMULET].frame = state->bossAmuletPieces;
        menuSpriteDraw(STATUS_AMULET);
        x = 95;
        gMenuSprites[STATUS_AMULET_2].trans.x = x - 124;
        gMenuSprites[STATUS_AMULET_2].trans.y = 95 - y;
        gMenuSprites[STATUS_AMULET_2].frame = state->ttAmuletPieces;
        menuSpriteDraw(STATUS_AMULET_2);
        mask = 3;
        count = 0;
        for (i = 0; i < 16; i++) {
            if (mask == (state->trophies & mask)) {
                count++;
            }
            mask <<= 2;
        }
        y += 50;
        x = 20;
        for (i = 0; i < 4; i++) {
            gMenuSprites[STATUS_TROPHY].trans.x = x - 124;
            gMenuSprites[STATUS_TROPHY].trans.y = 95 - y;
            if (i < count) {
                gMenuSprites[STATUS_TROPHY].frame = 1;
            } else {
                gMenuSprites[STATUS_TROPHY].frame = 0;
            }
            menuSpriteDraw(STATUS_TROPHY);
            x += 30;
        }
        count = 0;
        mask = 1;
        for (i = 0; i < 16; i++) {
            if (mask == (state->keys & mask)) {
                count++;
            }
            mask <<= 1;
        }
        y += 45;
        x = 20;
        for (i = 0; i < 4; i++) {
            gMenuSprites[STATUS_KEY].trans.x = x - 124;
            gMenuSprites[STATUS_KEY].trans.y = 95 - y;
            if (i < count) {
                gMenuSprites[STATUS_KEY].frame = 1;
            } else {
                gMenuSprites[STATUS_KEY].frame = 0;
            }
            menuSpriteDraw(STATUS_KEY);
            x += 30;
        }
        spriteSetFrameDirect(0);
    }
}

/* @implements 0x8009E7E8 us dialogueTrophy
   WHAT IT DOES: asks whether to enter a trophy race
   HOW: two lines, the cursor stays at the ends
   WAITS: no
   entry: nothing; exit: 0, 1 to enter, 2 to leave */
s32 dialogueTrophy(void) {
    s32 result;
    s32 buttons;

    talkBox(184, 120, TRUE);
    result = 0;
    buttons = joypadNew(0);
    textWindowAdd(WINDOW_TALK, TEXT_CENTRE, menuGrown(6), gMenuText[TEXT_TROPHY_RACE], 1, ALIGN_TOP);
    if (gMenuStickY[0] < 0) {
        gDialogueCursor++;
    } else if (gMenuStickY[0] > 0) {
        gDialogueCursor--;
    }
    if (gDialogueCursor < 0) {
        gDialogueCursor = 0;
    }
    if (gDialogueCursor >= 2) {
        gDialogueCursor = 1;
    }
    dialogueSetLineColour(gDialogueCursor == 0);
    dkr_touch_pick(0, DKR_THEN_A);
    textWindowAdd(WINDOW_TALK, TEXT_CENTRE, menuGrown(30), gMenuText[TEXT_ENTER_TROPHY], 1, ALIGN_TOP);
    dialogueSetLineColour(gDialogueCursor == 1);
    dkr_touch_pick(1, DKR_THEN_A);
    textWindowAdd(WINDOW_TALK, TEXT_CENTRE, menuGrown(50), gMenuText[TEXT_LEAVE], 1, ALIGN_TOP);
    if (buttons & CONT_A) {
        result = gDialogueCursor + 1;
    }
    if (buttons & CONT_B) {
        result = 2;
    }
    return result;
}

/* @implements 0x8009E9B0 us dialogueDraw
   WHAT IT DOES: draws the pictures that stand in a talk's window
   HOW: with the caller's lists instead of the menus'
   WAITS: no
   entry: the window (not used), the lists; exit: 1.0, the lists moved on */
f32 dialogueDraw(s32 window, Gfx **dlist, Mtx **mtx, Vertex **vertices) {
    gMenuDlist = *dlist;
    gMenuMtx = *mtx;
    gMenuVertices = *vertices;
    cameraDrawFlat(&gMenuDlist, &gMenuMtx);
    if (gStatusShown && gDialoguePage == TT_STATUS) {
        dialogueDrawStatus();
    }
    *dlist = gMenuDlist;
    *mtx = gMenuMtx;
    *vertices = gMenuVertices;
    return 1.0f;
}
