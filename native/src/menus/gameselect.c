/* gameselect.c: the caution screen one player sees once, and the choice between an adventure, the
 * second adventure and the tracks.
 */
#include "menuselect.h"
#include "dkr_touch.h"

#define CAUTION_TICKS 60
#define PANELS 3

extern MenuElement *gGameSelectElements; /* a panel and a text for each choice, from the third on */
extern MenuElement gGameSelectTwo[];        /* two choices */
extern MenuElement gGameSelectThree[];        /* three: the second adventure is open */
extern MenuElement gCautionElements[];        /* the caution */
extern s32 gElementsOffsetY;
extern s32 gElementsSpriteOffsetY;

/* @implements 0x8008C3B4 us cautionInit
   WHAT IT DOES: opens the caution screen
   HOW: no button is taken for a second
   WAITS: no
   entry: nothing; exit: it will not be shown again */
void cautionInit(void) {
    gMenuIgnoreInput = CAUTION_TICKS;
    gMenuDelay = 0;
    fontLoad(2);
    transitionBegin(gFadeMenuIn);
    gCautionShown = 1;
}

/* @implements 0x8008C3FC us cautionLoop
   WHAT IT DOES: runs the caution screen: A, B or START goes on to the game select
   HOW: only controller 1 is asked
   WAITS: no
   entry: frames since the last call; exit: 0 */
s32 cautionLoop(s32 updateRate) {
    if (gMenuDelay != 0) {
        gMenuDelay += updateRate;
    } else if (gMenuIgnoreInput <= 0) {
        if (joypadNew(0) & (CONT_A | CONT_B | CONT_START)) {
            soundPlay(SOUND_SELECT, NULL);
            gMenuDelay = 1;
            transitionBegin(gFadeMenuOut);
        }
    }
    if (gMenuDelay < 20) {
        menuElementsDraw(1, gCautionElements, 1.0f);
    }
    if (gMenuDelay > 30) {
        cautionFree();
        menuOpen(MENU_GAME_SELECT);
    }
    if (gMenuIgnoreInput > 0) {
        gMenuIgnoreInput -= updateRate;
    }
    return 0;
}

/* @implements 0x8008C4E8 us cautionFree
   WHAT IT DOES: gives back what the caution screen loaded
   HOW: the large letters
   WAITS: no
   entry: nothing; exit: nothing */
void cautionFree(void) {
    fontFree(2);
}

/* @implements 0x8008C508 us gameSelectInit
   WHAT IT DOES: opens the choice of the game
   HOW: three choices when the second adventure is open, else two; the music goes on with the
        character's part
   WAITS: no
   entry: nothing; exit: nothing */
void gameSelectInit(void) {
    s32 i;

    gMenuDelay = 0;
    gMenuBlink = 0;
    gMenuChoice = 0;
    gMenuStage = 2;
    transitionBegin(gFadeMenuIn);
    saveRequestAllRead();
    ghostForget();
    gMenuCounter = 1;
    menuTextureLoad(TEXTURE_PANEL);
    menuPanelsAlloc(PANELS);
    fontLoad(2);
    musicPlay(TUNE_SELECT);
    for (i = 0; i < CHARACTERS; i++) {
        if (i != gSelectTuneNow.character) {
            musicChannelOff(gCharacterChannels[i][0]);
            musicChannelOff(gCharacterChannels[i][1]);
        }
    }
    musicChannelOff(6);
    musicLock();
    if (menuSettingBit0()) {
        gGameSelectElements = gGameSelectThree;
        gMenuStage = 2;
    } else {
        gGameSelectElements = gGameSelectTwo;
        gMenuStage = 1;
    }
    for (i = 0; i <= gMenuStage; i++) {
        gGameSelectElements[(i << 1) + 2].content.any = gMenuTextures[TEXTURE_PANEL];
    }
}

/* gameSelectTouch: a choice's panel, which is placed by its upper left corner from the picture's middle */
static void gameSelectTouch(s32 choice, MenuElement *panel) {
    dkr_touch_pick_box(panel->x + 160, 120 - panel->y, panel->x + 160 + panel->typeValue1, 120 - panel->y + panel->typeValue2, choice,
                       DKR_THEN_A);
}

/* @implements 0x8008C698 us gameSelectDraw
   WHAT IT DOES: draws the choices, the chosen one glowing
   HOW: the glow is the text's colour share
   WAITS: no
   entry: frames since the last call; exit: the display list extended */
void gameSelectDraw(s32 updateRate) {
    s32 i;
    s32 glow;
    s32 pulse;

    if (gMenuDelay > -22 && gMenuDelay < 22) {
        pulse = gMenuBlink * 8;
        if (pulse >= 256) {
            pulse = 511 - pulse;
        }
        cameraDrawFlat(&gMenuDlist, &gMenuMtx);
        for (i = 0; i <= gMenuStage; i++) {
            glow = 0;
            if (i == gMenuChoice) {
                glow = pulse;
            }
            gGameSelectElements[(i << 1) + 3].a = glow;
            gameSelectTouch(i, &gGameSelectElements[(i << 1) + 2]);
        }
        gElementsOffsetY = 0;
        gElementsSpriteOffsetY = 0;
        menuElementsDraw(1, gGameSelectElements, 1.0f);
        menuPanelsDraw(&gMenuDlist);
    }
}

/* @implements 0x8008C7BC us gameSelectLoop
   WHAT IT DOES: runs the choice of the game
   HOW: the last choice is the tracks; the save files are joined on the third of the console's frames, when the screen
        is up
   WAITS: for the save files
   entry: frames since the last call; exit: 0 */
s32 gameSelectLoop(s32 updateRate) {
    s32 buttons;
    s32 stickY;
    s32 cutscene;

    selectFadeMusic(updateRate);
    gMenuBlink = (gMenuBlink + updateRate) & 0x3F;
    if (gMenuCounter != 0) {
        gMenuCounter++;
        if (gMenuCounter > tickCount(2)) {
            menuJoinSaves();
            gMenuCounter = 0;
        }
    }
    if (gMenuDelay != 0) {
        if (gMenuDelay < 0) {
            gMenuDelay -= updateRate;
        } else {
            gMenuDelay += updateRate;
        }
    }
    if (gMenuDelay > 30) {
        gameSelectFree();
        if (gMenuChoice == gMenuStage) {
            musicUnlock();
            gTracksMode = 1;
            gameStateSetRacers();
            menuChangeScene(-1, -1, 0);
            menuOpen(MENU_TRACK_SELECT);
            return 0;
        }
        gIsSecondAdventure = gMenuChoice;
        gTracksMode = 0;
        gTrackVehicles[0] = VEHICLE_CAR;
        gameSetVehicle(0);
        menuOpen(MENU_FILE_SELECT);
        return 0;
    }
    if (gMenuDelay < -30) {
        gameSelectFree();
        cutscene = 0;
        if (menuCodeBit1()) {
            cutscene = 1;
        }
        if (menuCodeBit0()) {
            cutscene ^= 3;
        }
        menuChangeScene(LEVEL_CHARACTER_SELECT, -1, cutscene);
        gameSetKind(0, NULL);
        menuOpen(MENU_CHARACTER_SELECT);
        return 0;
    }
    gameSelectDraw(updateRate);
    if (gMenuDelay == 0 && gMenuCounter == 0) {
        buttons = joypadNew(0);
        stickY = gMenuStickY[0];
        if (gMenuControllers == 2) {
            buttons |= joypadNew(1);
            stickY += gMenuStickY[1];
        }
        if (dkr_touch_picked() >= 0) {
            gMenuChoice = dkr_touch_picked();
        }
        if (buttons & BUTTONS_ACCEPT) {
            if (gMenuChoice == gMenuStage) {
                musicFade(-128);
            }
            transitionBegin(gFadeMenuOut);
            gMenuDelay = 1;
            soundPlay(SOUND_SELECT, NULL);
        } else if (buttons & CONT_B) {
            transitionBegin(gFadeMenuOut);
            gMenuDelay = -1;
        } else {
            if (stickY < 0 && gMenuChoice < gMenuStage) {
                gMenuChoice++;
                soundPlay(SOUND_MOVE, NULL);
            }
            if (stickY > 0 && gMenuChoice > 0) {
                gMenuChoice--;
                soundPlay(SOUND_MOVE, NULL);
            }
        }
    }
    gMenuIgnoreInput = 0;
    return 0;
}

/* @implements 0x8008CACC us gameSelectFree
   WHAT IT DOES: gives back what the choice of the game loaded
   HOW: the large letters, the panels and their texture
   WAITS: no
   entry: nothing; exit: nothing */
void gameSelectFree(void) {
    fontFree(2);
    menuPanelsFree();
    menuTextureFree(TEXTURE_PANEL);
}
