/* trackvehicle.c: the screen shown on entering a track from the hub: its name, the vehicle to take
 * and, in a time trial, the best times; before a silver coin race only the words that say so.
 */
#include "menuscreens.h"
#include "dkr_touch.h"

#define GEOMETRY_CULL_FRONT 0x1000

/* gMenuStage of this screen; below 0 it is not shown at all */
#define STAGE_CHOOSE 0
#define STAGE_CONFIRM 1

#define SOUND_VEHICLE 305
#define VOICE_CHALLENGE 10000           /* read by textboxShow */
#define RESULT_LEVEL 0x80               /* with the entry of LevelReturn: load it */
#define RESULT_BACK 259

extern MenuTexture *gVehiclePictures[];       /* three to a vehicle: its picture, its line chosen and not */
extern MenuTexture gVehicleSign[];
extern MenuTexture gStaffTimeSign[];        /* the sign of a time trial against the staff */
extern s16 gTrackVehicleTextures[];                /* the textures */

/* @implements 0x80092E94 us trackVehicleDraw
   WHAT IT DOES: draws the track's name, the vehicles it can be driven with and the best times
   HOW: the chosen line of gVehiclePictures lit; by gMenuStage the question OK?
   WAITS: no
   entry: frames passed; stage: 2 or more when the vehicle can be chosen; whether a silver coin race
   follows; exit: gMenuDlist */
void trackVehicleDraw(s32 updateRate, s32 stage, s32 silverCoins) {
    s32 i;
    s32 y;
    s32 glow;
    s32 opacity;
    char *title;
    s32 vehicles;
    s32 level;
    char name[4] = { 0 };       /* three letters and the end */
    GameState *state;

    state = gameStateGet();
    level = state->levelReturn->levels[gTrackLevel];
    gSPClearGeometryMode(gMenuDlist++, GEOMETRY_CULL_FRONT);
    menuSetCamera();
    cameraDrawFlat(&gMenuDlist, &gMenuMtx);
    if (gMenuDelay >= -20 && gMenuDelay <= 20) {
        vehicles = levelGetVehicles(level);
        title = (char *) levelGetName(level);
        fontSelect(2);
        fontSetBackColour(0, 0, 0, 0);
        fontSetColour(0, 0, 0, 255, 128);
        fontDrawAt(&gMenuDlist, 161, 46, title, ALIGN_CENTRE);
        fontSetColour(255, 255, 255, 0, 255);
        fontDrawAt(&gMenuDlist, 160, 43, title, ALIGN_CENTRE);
        if (!(levelGetRaceType(level) & RACE_CHALLENGE)) {
            if (!silverCoins) {
                if (timeTrialIsChosen()) {
                    if (trackFindBonus(level) >= 0) {
                        texturesDraw(&gMenuDlist, gStaffTimeSign, 204, 122, 255, 255, 255, gMenuSpriteOpacity);
                    }
                    fontSelect(0);
                    fontSetColour(255, 64, 64, 96, 255);
                    fontDrawAt(&gMenuDlist, 88, 72, gMenuText[TEXT_BEST_TIME], ALIGN_CENTRE);
                    fontDrawAt(&gMenuDlist, 88, 92, gMenuText[TEXT_BEST_LAP], ALIGN_CENTRE);
                    fontSetColour(255, 128, 255, 96, 255);
                    nameUnpack(state->recordsC[menuRecordVehicle()][level], name, 3);
                    fontDrawAt(&gMenuDlist, 258, 72, name, ALIGN_CENTRE);
                    nameUnpack(state->recordsA[menuRecordVehicle()][level], name, 3);
                    fontDrawAt(&gMenuDlist, 258, 92, name, ALIGN_CENTRE);
                    menuDrawTime(state->recordsD[menuRecordVehicle()][state->levelReturn->levels[gTrackLevel]], 26, 53, 128, 255, 255, 0);
                    menuDrawTime(state->recordsB[menuRecordVehicle()][state->levelReturn->levels[gTrackLevel]], 26, 33, 255, 192, 255, 0);
                }
                glow = gMenuBlink * 8;
                if (glow >= 256) {
                    glow = 511 - glow;
                }
                textWindowSetFill(WINDOW_MENU, 255, glow, 0, 255);
                textWindowSetBox(WINDOW_MENU, 134, 112, 186, 137);
                textWindowDraw(&gMenuDlist, NULL, NULL, WINDOW_MENU);
                texturesDraw(&gMenuDlist, gVehicleSign, 136, 114, 255, 255, 255, 255);
                y = 139;
                for (i = 0; i < 3; i++) {
                    if (stage < 2 && levelGetVehicle(level) != i) {
                        opacity = 128;
                    } else {
                        opacity = 255;
                    }
                    if ((1 << i) & vehicles) {
                        setUpTouch(i, setUpVehicleLine(vehicles, i), setUpVehicleLine(vehicles, gTrackVehicles[0]), 104, y, gMenuStage == STAGE_CHOOSE, stage >= 2);
                        if (i == gTrackVehicles[0]) {
                            texturesDraw(&gMenuDlist, gVehiclePictures[(i * 3) + 1], 104, y, 255, 255, 255, 255);
                        } else {
                            texturesDraw(&gMenuDlist, gVehiclePictures[(i * 3) + 2], 104, y, 255, 255, 255, opacity);
                        }
                        y += 24;
                    }
                }
                y = 139;
                if (gTrackVehicles[0] == VEHICLE_PLANE) {
                    y += 2;
                }
                texturesDraw(&gMenuDlist, gVehiclePictures[gTrackVehicles[0] * 3], 149, y, 255, 255, 255, 255);
                dkr_touch_box(149, y, 215, y + 64, 4, 0, 0, DKR_THEN_A);
                drawReset(&gMenuDlist);
                gMenuSprites[7].trans.x = 21.0f;
                gMenuSprites[7].trans.y = -52.0f;
                menuSpriteDraw(7);
                if (gMenuStage != STAGE_CHOOSE) {
                    fontSelect(2);
                    fontSetBackColour(0, 0, 0, 0);
                    fontSetColour(255, 255, 255, 0, 255);
                    if (dkr_touch_shown()) {    /* beside the picture, where both have room */
                        menuDrawOk(268, 160, 28, 3);
                    } else {
                        menuDrawOk(160, 172, 0, 3);
                    }
                }
            } else {
                fontSelect(2);
                fontSetBackColour(0, 0, 0, 0);
                fontSetColour(255, 255, 255, 0, 255);
                y = 176;
                if (menuLanguage() == 2) {
                    fontDrawAt(&gMenuDlist, 160, y, gMenuText[TEXT_CHALLENGE], ALIGN_CENTRE);
                    y += 32;
                }
                fontDrawAt(&gMenuDlist, 160, y, gMenuText[TEXT_SILVER_COIN], ALIGN_CENTRE);
                y += 32;
                if (menuLanguage() != 2) {
                    fontDrawAt(&gMenuDlist, 160, y, gMenuText[TEXT_CHALLENGE], ALIGN_CENTRE);
                }
            }
        }
    }
}

/* @implements 0x80093600 us trackVehicleLoop
   WHAT IT DOES: runs the vehicle choice: the stick picks one the track allows, A or START twice goes in
   HOW: a challenge and a silver coin race have no choice and no question; a race that was won once
        lets every vehicle be taken
   WAITS: no
   entry: frames passed; exit: 0 to stay, the entry of LevelReturn with 0x80, or 259 to go back */
s32 trackVehicleLoop(s32 updateRate) {
    s32 vehicle;
    s32 vehicles;
    s32 old;
    s32 challenge;
    s32 level;
    s32 silverCoins;
    s32 stage;
    GameState *state;
    s32 flags;
    s32 i;

    if (gMenuStage < STAGE_CHOOSE) {
        return gTrackLevel | RESULT_LEVEL;
    }
    state = gameStateGet();
    level = state->levelReturn->levels[gTrackLevel];
    challenge = 0;
    flags = state->courseFlags[level];
    stage = 0;
    if (flags & 2) {
        stage = 1;
    }
    if (flags & 4) {
        stage = 2;
    }
    if (levelGetRaceType(level) & RACE_CHALLENGE) {
        challenge = 1;
    }
    silverCoins = 0;
    if (!timeTrialIsChosen() && stage == 1 && (state->world == 5 || (state->bosses & (1 << state->world)))) {
        silverCoins = 1;
    }
    gMenuBlink = (gMenuBlink + updateRate) & 0x3F;
    trackVehicleDraw(updateRate, stage, silverCoins);
    if (stage < 2) {
        gTrackVehicles[0] = levelGetVehicle(level);
    }
    vehicle = gTrackVehicles[0];
    vehicles = levelGetVehicles(level);
    old = vehicle;
    menuReadControllers();
    if (gMenuDelay == 0) {
        i = dkr_touch_picked();
        if (gMenuStage == STAGE_CHOOSE && stage >= 2 && i >= 0 && i < 3 && (vehicles & (1 << i))) {
            vehicle = i;
            old = i;
            gTrackVehicles[0] = i;
        }
        if (gMenuStage != STAGE_CHOOSE || silverCoins || challenge) {
            if (gMenuButtons[0] & BUTTONS_ACCEPT) {
                if (challenge) {
                    textboxShow(VOICE_CHALLENGE);
                }
                gMenuDelay = 1;
                transitionBegin(gFadeMenuOut);
                soundPlay(SOUND_SELECT, NULL);
            } else if (gMenuButtons[0] & CONT_B) {
                soundPlay(SOUND_BACK, NULL);
                if (silverCoins || challenge) {
                    if (challenge) {
                        textboxShow(VOICE_CHALLENGE);
                    }
                    transitionBegin(gFadeMenuOut);
                    gMenuDelay = -1;
                } else {
                    gMenuStage = STAGE_CHOOSE;
                }
            }
        } else if (gMenuButtons[0] & CONT_B) {
            soundPlay(SOUND_BACK, NULL);
            transitionBegin(gFadeMenuOut);
            gMenuDelay = -1;
        } else if (gMenuButtons[0] & BUTTONS_ACCEPT) {
            gMenuStage = STAGE_CONFIRM;
            soundPlay(SOUND_VEHICLE, NULL);
        } else if (stage >= 2) {
            if (gMenuStickNewY[0] > 0) {
                do {
                    vehicle--;
                } while (!((1 << vehicle) & vehicles) && vehicle >= 0);
            }
            if (gMenuStickNewY[0] < 0) {
                do {
                    vehicle++;
                } while (!((1 << vehicle) & vehicles) && vehicle < 3);
            }
            if (vehicle < 0 || vehicle >= 3) {
                vehicle = old;
            }
            if (vehicle != old) {
                soundPlay(SOUND_MOVE, NULL);
                gTrackVehicles[0] = vehicle;
            }
        }
    } else {
        if (gMenuDelay < 0) {
            gMenuDelay -= updateRate;
        } else {
            gMenuDelay += updateRate;
        }
        if (gMenuDelay > 30 || gMenuDelay < -30) {
            trackVehicleFree();
            if (gMenuDelay > 0) {
                return gTrackLevel | RESULT_LEVEL;
            }
            return RESULT_BACK;
        }
    }
    gMenuIgnoreInput = 0;
    return 0;
}

/* @implements 0x80093A0C us trackVehicleFree
   WHAT IT DOES: frees the vehicle choice's textures and its large font
   HOW: by the list gTrackVehicleTextures
   WAITS: no
   entry: nothing; exit: nothing */
void trackVehicleFree(void) {
    menuTexturesFree(gTrackVehicleTextures);
    fontFree(2);
    musicUnlock();
}
