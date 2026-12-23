/* racetally.c: after a race of several players: how often each of them has come first to fourth,
 * and what to do next.
 */
#include "menuscreens.h"
#include "dkr_touch.h"

/* gMenuStage */
#define STAGE_HIDDEN -1
#define STAGE_SLIDE 0                   /* the table comes in */
#define STAGE_MENU 1

#define TALLY_PLACES 4
#define RESULT_LEVEL_AGAIN 258
#define RESULT_QUIT 260
#define MENU_TRACK_SELECT 15

/* what is blended from tick to tick by itself (menuKey) */
#define KEY_PORTRAIT (MENU_KEY_OWN + 1) /* and the player */
#define KEY_NAME (MENU_KEY_OWN + 0x10)  /* and the place */
#define KEY_COUNT (MENU_KEY_OWN + 0x20) /* and the place times 8 and the player */

#define TOUCH_STEP_TALLY 24             /* the menu is under the table */

extern char *gPlaceNames[];              /* 1ST to 8TH */

/* @implements 0x80096848 us raceTallyInit
   WHAT IT DOES: counts the places of the race just run and opens the table
   HOW: only the first four places are counted, in the racer's placeCounts
   WAITS: for the ROM
   entry: nothing; exit: the screen's state */
void raceTallyInit(void) {
    s32 i;
    GameState *state;

    state = gameStateGet();
    gPostRaceOptions[0] = gMenuText[TEXT_SELECT_TRACK];
    gPostRaceOptions[1] = gMenuText[TEXT_TRY_AGAIN];
    gPostRaceOptions[2] = gMenuText[TEXT_QUIT];
    gPostRaceOptionCount = 3;
    for (i = 0; i < gMenuControllers; i++) {
        if (state->racers[i].startPosition < TALLY_PLACES) {
            state->racers[i].placeCounts[state->racers[i].startPosition]++;
        }
    }
    gMenuStage = STAGE_HIDDEN;
    gMenuBlink = 0;
    gMenuCounter = 0;
    gMenuDelay = 0;
    gPakController = 0;
    gMenuIgnoreInput = 1;
    gMenuConfirm = CONFIRM_NONE;
    menuTexturesLoad(gPostRaceTextures);
    menuSpritesLoad(gPostRaceSprites);
    menuSetPortraits();
    fontLoad(2);
    transitionBegin(gFadeMenuIn);
    musicSetVoiceLimit(24);
    musicPlay(24);
    musicFade(128);
}

/* @implements 0x80096978 us raceTallyDraw
   WHAT IT DOES: draws the portraits, how often each came first to fourth, and the menu
   HOW: the portraits come from above and the table from the right, from the window's edges;
        numbers of up to three digits are drawn with sprite 0, each 12 to the right; the winner's portrait glows
   WAITS: no
   entry: ticks passed (not used), how far the table still is away, 0 to 1; exit: gMenuDlist */
void raceTallyDraw(s32 updateRate, f32 away) {
    s32 i;
    s32 y;
    s32 x;
    s32 value;                  /* a shade, then the place, then the glow */
    s32 columnX;
    s32 count;
    s32 hundreds;
    s32 tens;
    s32 step;
    s32 middle;                 /* of the menu */
    f32 shown;
    f32 wide;
    f32 tall;
    GameState *state;

    state = gameStateGet();
    MachineView(&wide, &tall);
    menuKey(gMenuDlist++, MENU_KEY_OWN);
    cameraDrawFlat(&gMenuDlist, &gMenuMtx);
    if (away < 0.0f) {
        away = 0.0f;
    }
    if (away > 1.0f) {
        away = 1.0f;
    }
    shown = 1 - away;
    gMenuSpriteOpacity = shown * 255.0f;
    fontSelect(2);
    fontSetBackColour(0, 0, 0, 0);
    fontSetColour(255, 255, 255, 0, gMenuSpriteOpacity);
    fontDrawAt(&gMenuDlist, TEXT_CENTRE, 34, gMenuText[TEXT_RANKINGS], ALIGN_CENTRE);
    gMenuSpriteOpacity = 255;
    x = 160 - ((gMenuControllers - 1) << 5);
    columnX = x;
    for (i = 0; i < gMenuControllers; i++) {
        if (state->racers[i].startPosition == 0) {
            if (gMenuBlink < 32) {
                value = (gMenuBlink * 4) + 128;
            } else {
                value = 383 - (gMenuBlink * 4);
            }
        } else {
            value = 255;
        }
        menuKey(gMenuDlist++, KEY_PORTRAIT + i);
        texturesDraw(&gMenuDlist, gPortraits[state->racers[i].character], columnX - 20,
                     54 - (s32) (240.0f * tall * away), value, value, value, 255);
        columnX += 64;
    }
    x = (s32) (320.0f * wide * away) + x;
    fontSelect(0);
    y = 104;
    for (value = 0; value < TALLY_PLACES; value++) {
        columnX = x;
        menuKey(gMenuDlist++, KEY_NAME + value);
        fontSetColour(0, 0, 0, 255, 255);
        fontDrawAt(&gMenuDlist, columnX - 32, y + 4, gPlaceNames[value], ALIGN_CENTRE);
        fontSetColour(255, 255, 192, 96, 255);
        fontDrawAt(&gMenuDlist, columnX - 34, y + 2, gPlaceNames[value], ALIGN_CENTRE);
        drawReset(&gMenuDlist);
        spriteSetFrameDirect(1);
        spriteSetMode(0);
        gMenuSpriteR = 255;
        gMenuSpriteG = 255 - (value * 64);
        gMenuSpriteB = 255;
        gMenuSpriteA = 255;
        for (i = 0; i < gMenuControllers; i++) {
            count = state->racers[i].placeCounts[value];
            if (count > 999) {
                count = 999;
            }
            hundreds = count / 100;
            count -= hundreds * 100;
            tens = count / 10;
            count -= tens * 10;
            menuKey(gMenuDlist++, KEY_COUNT + value * 8 + i);
            gMenuSprites[0].trans.y = 120 - y;
            if (hundreds > 0) {
                gMenuSprites[0].trans.x = columnX - 172;
                gMenuSprites[0].frame = hundreds;
                menuSpriteDraw(0);
                gMenuSprites[0].trans.x += 12.0f;
                gMenuSprites[0].frame = tens;
                menuSpriteDraw(0);
                gMenuSprites[0].trans.x += 12.0f;
            } else if (tens > 0) {
                gMenuSprites[0].trans.x = columnX - 166;
                gMenuSprites[0].frame = tens;
                menuSpriteDraw(0);
                gMenuSprites[0].trans.x += 12.0f;
            } else {
                gMenuSprites[0].trans.x = columnX - 160;
            }
            gMenuSprites[0].frame = count;
            menuSpriteDraw(0);
            columnX += 64;
        }
        y += 17;
        spriteSetFrameDirect(0);
        spriteSetMode(1);
        gMenuSpriteG = 255;
        gMenuSpriteA = 0;
    }
    menuKey(gMenuDlist++, MENU_KEY_REST);
    if (gMenuStage > STAGE_SLIDE) {
        step = dkr_touch_shown() ? TOUCH_STEP_TALLY : 16;
        y = (gMenuConfirm != CONFIRM_NONE && dkr_touch_shown() ? 3 : gPostRaceOptionCount) * step / 2;
        middle = dkr_touch_shown() ? 236 - y : 200;
        textWindowHideSprites(WINDOW_MENU);
        textWindowClear(WINDOW_MENU);
        textWindowSetBox(WINDOW_MENU, 160 - menuGrown(80), middle - 4 - y, 160 + menuGrown(80), y + middle + 4);
        menuTouchText();
        textWindowSetFill(WINDOW_MENU, 64, 64, 255, 0);
        textWindowSetFont(WINDOW_MENU, 0);
        textWindowSetBackColour(WINDOW_MENU, 0, 0, 0, 0);
        value = gMenuBlink * 8;
        if (value >= 256) {
            value = 511 - value;
        }
        if (gMenuConfirm != CONFIRM_NONE) {
            y -= menuGrown(24);
            textWindowAdd(WINDOW_MENU, TEXT_CENTRE, y + menuGrown(8), gMenuText[TEXT_QUIT_GAME_SURE], 1, ALIGN_CENTRE);
            if (gMenuConfirm == CONFIRM_OK) {
                textWindowSetColour(WINDOW_MENU, 255, 255, 255, value, 255);
            } else {
                textWindowSetColour(WINDOW_MENU, 255, 255, 255, 0, 255);
            }
            dkr_touch_pick(CONFIRM_OK, DKR_THEN_A);
            textWindowAdd(WINDOW_MENU, TEXT_CENTRE, y + menuGrown(26), gMenuText[TEXT_OK], 1, ALIGN_CENTRE);
            if (gMenuConfirm == CONFIRM_CANCEL) {
                textWindowSetColour(WINDOW_MENU, 255, 255, 255, value, 255);
            } else {
                textWindowSetColour(WINDOW_MENU, 255, 255, 255, 0, 255);
            }
            dkr_touch_pick(CONFIRM_CANCEL, DKR_THEN_A);
            textWindowAdd(WINDOW_MENU, TEXT_CENTRE, y + menuGrown(26) + step, gMenuText[TEXT_CANCEL], 1, ALIGN_CENTRE);
        } else {
            y = 12;
            for (i = 0; i < gPostRaceOptionCount; i++) {
                if (i == gPakController) {
                    textWindowSetColour(WINDOW_MENU, 255, 255, 255, value, 255);
                } else {
                    textWindowSetColour(WINDOW_MENU, 255, 255, 255, 0, 255);
                }
                dkr_touch_pick(i, DKR_THEN_A);
                textWindowAdd(WINDOW_MENU, menuGrown(80), y, gPostRaceOptions[i], 1, ALIGN_CENTRE);
                y += step;
            }
        }
        fontSetSize(1.0f);
        textWindowShow(WINDOW_MENU);
    }
}

/* @implements 0x800972A8 us raceTallyLoop
   WHAT IT DOES: brings the table in after a third of a second, then runs its menu
   HOW: gMenuCounter to 60; another track goes straight to that menu
   WAITS: no
   entry: ticks passed; exit: 0 to stay, 258 the same race again, 260 to quit */
s32 raceTallyLoop(s32 updateRate) {
    s32 back;
    s32 accept;
    s32 moved;
    s32 old;

    back = 0;
    accept = 0;
    moved = 0;
    gMenuBlink = (gMenuBlink + updateRate) & 0x3F;
    menuReadControllers();
    if (gMenuStage <= STAGE_SLIDE) {
        gMenuCounter += updateRate;
        if (gMenuCounter >= 60) {
            gMenuStage = STAGE_MENU;
        } else if (gMenuStage < STAGE_SLIDE && gMenuCounter > 20) {
            gMenuStage = STAGE_SLIDE;
            soundPlay(SOUND_WHOOSH, NULL);
        }
    }
    if (gMenuDelay < 20) {
        if (gMenuStage <= STAGE_SLIDE) {
            if (gMenuCounter >= 20) {
                raceTallyDraw(updateRate, 1.0f - ((gMenuCounter - 20) / 40.0f));
            }
        } else {
            raceTallyDraw(updateRate, 0.0f);
        }
    }
    if (gMenuDelay == 0) {
        if (dkr_touch_picked() >= 0 && gMenuStage > STAGE_SLIDE) {
            if (gMenuConfirm != CONFIRM_NONE) {
                gMenuConfirm = dkr_touch_picked();
            } else {
                gPakController = dkr_touch_picked();
            }
        }
        if (gMenuStage == STAGE_SLIDE) {
            if (gMenuButtonsAll[0] & BUTTONS_ACCEPT) {
                gMenuStage = STAGE_MENU;
            }
        } else if (gMenuConfirm != CONFIRM_NONE) {
            if (gMenuButtonsAll[0] & BUTTONS_ACCEPT) {
                if (gMenuConfirm == CONFIRM_OK) {
                    accept = 1;
                    musicFade(-128);
                    transitionBegin(gFadeMenuOut);
                    gMenuDelay = 1;
                } else {
                    back = 1;
                    gMenuConfirm = CONFIRM_NONE;
                }
            } else if (gMenuButtonsAll[0] & CONT_B) {
                back = 1;
                gMenuConfirm = CONFIRM_NONE;
            } else {
                old = gMenuConfirm;
                if (gMenuStickNewYAll[0] > 0 && gMenuConfirm == CONFIRM_CANCEL) {
                    gMenuConfirm = CONFIRM_OK;
                }
                if (gMenuStickNewYAll[0] < 0 && gMenuConfirm == CONFIRM_OK) {
                    gMenuConfirm = CONFIRM_CANCEL;
                }
                if (old != gMenuConfirm) {
                    moved = 1;
                }
            }
        } else if (gMenuButtonsAll[0] & BUTTONS_ACCEPT) {
            accept = 1;
            if (gPostRaceOptions[gPakController] == gMenuText[TEXT_QUIT]) {
                gMenuConfirm = CONFIRM_CANCEL;
            } else {
                gMenuDelay = 1;
                transitionBegin(gFadeMenuOut);
                musicFade(-128);
            }
        } else {
            old = gPakController;
            if (gMenuStickNewYAll[0] < 0 && gPakController < gPostRaceOptionCount - 1) {
                gPakController++;
            }
            if (gMenuStickNewYAll[0] > 0 && gPakController > 0) {
                gPakController--;
            }
            if (old != gPakController) {
                moved = 1;
            }
        }
        if (back) {
            soundPlay(SOUND_BACK, NULL);
        } else if (accept) {
            soundPlay(SOUND_SELECT, NULL);
        } else if (moved) {
            soundPlay(SOUND_MOVE, NULL);
        }
    } else {
        gMenuDelay += updateRate;
        if (gMenuDelay > 30) {
            raceTallyFree();
            textWindowHide(WINDOW_MENU);
            textWindowClear(WINDOW_MENU);
            if (gPostRaceOptions[gPakController] == gMenuText[TEXT_TRY_AGAIN]) {
                return RESULT_LEVEL_AGAIN;
            }
            if (gPostRaceOptions[gPakController] == gMenuText[TEXT_SELECT_TRACK]) {
                menuChangeScene(-1, -1, 0);
                menuOpen(MENU_TRACK_SELECT);
                return 0;
            }
            return RESULT_QUIT;
        }
    }
    gMenuIgnoreInput = 0;
    return 0;
}

/* @implements 0x800976CC us raceTallyFree
   WHAT IT DOES: frees the table's textures and its large font
   HOW: by the list gPostRaceTextures
   WAITS: no
   entry: nothing; exit: nothing */
void raceTallyFree(void) {
    menuTexturesFree(gPostRaceTextures);
    fontFree(2);
}
