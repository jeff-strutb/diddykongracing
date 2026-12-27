/* tracksetup.c: how a chosen track is raced: the vehicles, race or time trial, how many races, and
 * the start of the screen shown before a track of the adventure (trackvehicle.c).
 * gMenuStage of the set-up is a SET_UP_ number.
 */
#include "menuselect.h"
#include "bigracer.h"
#include "assets.h"
#include "dkr_touch.h"

#define SET_UP_ADVENTURE -1             /* with every track open: the first or second adventure */
#define SET_UP_VEHICLES 0
#define SET_UP_KIND 1                   /* one player: race or time trial */
#define SET_UP_CONFIRM 2                /* two players: how many races */
#define SET_UP_CONFIRM_RACES 3

#define TEXT_RACES 136
#define TEXT_FIRST_ADVENTURE 146        /* the next is the second */

#define SOUND_VEHICLES_TAKEN 305
#define VOICE_RACE 306
#define VOICE_TIME_TRIAL_A 321
#define VOICE_TIME_TRIAL_B 327
#define TEXTBOX_CLOSE 10000             /* textboxShow */
#define TEXTBOX_CHALLENGE 60            /* the first world's; one for each */
#define NAMED_LEVELS 54                 /* gLevelNameSounds has so many */

#define THING_OK 10                     /* to dkr_touch.h */
#define THING_PICTURE 11                /* the chosen one's, large */

#define SPRITE_RACES 0
#define SPRITE_VERSUS 7
#define SPRITE_COINS 11                 /* 12: of the second adventure */

#define RACE_HUB 5

/* the box for how many races, and the places of the three numbers in it */
typedef struct RacesBox {
    MenuBox box;                /* 0x00 */
    s16 places[6];              /* 0x10  an x and a y each */
} RacesBox;

extern MenuTexture *gVehiclePictures[];     /* three to a vehicle: its picture, its line taken and not */
extern MenuTexture *gTimeTrialPictures[];   /* the same for race and time trial */
extern MenuTexture *gPlayerSigns[PLAYERS]; /* the players' signs */
extern s16 gPlayerSignPlaces[];                 /* their places by how many players */
extern s16 gVehicleSignPlaces[];                /* the x of the vehicles' lines by how many players */
extern RacesBox gTrackRacesBox;
extern MenuBox gTrackAdventureBox;              /* the box for the adventure */
extern s16 gTrackVehicleTextures[];                /* the textures and sprites of trackvehicle.c */
extern s16 gTrackVehicleSprites[];

/* @implements 0x80090ED8 us trackSetUpVoice
   WHAT IT DOES: says that a race is chosen
   HOW: once: the handle tells whether it was said
   WAITS: no
   entry: frames passed; exit: gTrackRaceVoice */
void trackSetUpVoice(s32 updateRate) {
    if (gMenuStage == SET_UP_KIND && gTrackTimeTrial == 0 && gTrackRaceVoice == NULL) {
        soundPlay(VOICE_RACE, &gTrackRaceVoice);
    }
}

/* setUpVehicleLine: which line of those a track allows a vehicle has */
s32 setUpVehicleLine(s32 vehicles, s32 vehicle) {
    s32 i;
    s32 line;

    line = 0;
    for (i = 0; i < vehicle; i++) {
        if (vehicles & (1 << i)) {
            line++;
        }
    }
    return line;
}

/* setUpTouch: a line's picture at x, y: a tap chooses it and takes it. When one is taken already, the
   others give it back first
   entry: the line's number for the touch, the line, the chosen one, whether it is asked for now, whether
   there is a choice; exit: nothing */
void setUpTouch(s32 id, s32 line, s32 chosen, s32 x, s32 y, s32 asked, s32 choice) {
    if (line == chosen || choice) {
        dkr_touch_pick_box(x - 4, y, x + 44, y + 22, id, line == chosen || asked ? DKR_THEN_A : DKR_THEN_BACK);
    }
}

/* trackVehiclesOpen: whether the track's vehicle may be chosen: once it was won, and on the DS cartridge's
   tracks, which are not raced in an adventure, at once
   Exit: 1 or 0 */
s32 trackVehiclesOpen(void) {
    return (gameStateGet()->courseFlags[gTrackLevel] & COURSE_WON) || levelIsBonus(gTrackLevel);
}

/* setUpVehicleIsAsked: whether a player has a vehicle to choose: Taj and Wizpig come with their own
   Exit: 1 or 0 */
static s32 setUpVehicleIsAsked(s32 player) {
    return !characterIsBig(gRacerCharacters[player]);
}

/* trackSetUpVehicles: on to the choice of the vehicles
   Who has none to choose is ready at once; when that is everybody, what comes after it is next
   Exit: gMenuStage, gTrackReady, gPlayersReady */
void trackSetUpVehicles(void) {
    s32 i;

    gPlayersReady = 0;
    for (i = 0; i < gMenuControllers; i++) {
        gTrackReady[i] = !setUpVehicleIsAsked(i);
        gPlayersReady += gTrackReady[i];
    }
    gMenuStage = SET_UP_VEHICLES;
    if (gPlayersReady == gMenuControllers) {
        gMenuStage = gMenuControllers >= 2 ? SET_UP_CONFIRM : SET_UP_KIND;
    }
}

/* setUpVehiclesBack: a player goes back from the choice of the vehicles, or to it from what comes after
   Who chose his chooses anew. Who has none to choose takes the first other one's choice back. When there is
   none to take back, the set-up is left
   Entry: the player; exit: gMenuStage, gTrackReady, gPlayersReady, gMenuDelay */
static void setUpVehiclesBack(s32 player) {
    s32 i;

    for (i = 0; i < gMenuControllers && !setUpVehicleIsAsked(player); i++) {
        if (setUpVehicleIsAsked(i) && gTrackReady[i]) {
            player = i;
        }
    }
    if (setUpVehicleIsAsked(player) && gTrackReady[player]) {
        gTrackReady[player] = FALSE;
        gPlayersReady--;
        gMenuStage = SET_UP_VEHICLES;
        return;
    }
    for (i = 0; i < gMenuControllers; i++) {
        if (setUpVehicleIsAsked(i) && gTrackReady[i]) {
            return;
        }
    }
    if (menuSettingBit0()) {
        gMenuStage = SET_UP_ADVENTURE;
    } else {
        gMenuDelay = -1;
    }
}

/* @implements 0x80090F30 us trackSetUpDraw
   WHAT IT DOES: draws the set-up of a race over the running level
   HOW: the records at the top, below them the vehicles for each player, or what gMenuStage asks for
   WAITS: no
   entry: frames passed; exit: gMenuDlist */
void trackSetUpDraw(s32 updateRate) {
    s32 i;                      /* also a width, and how bright a line is */
    s32 j;                      /* also the width of a box */
    s32 y;                      /* also how many signs */
    s32 lineY;
    s32 glow;                   /* first a sprite, then how bright the choice is */
    s32 offsetY;
    s32 vehicles;
    char name[4] = { 0 };       /* three letters and the end */
    s32 choosingRaces;
    GameState *state;
    s32 place;                  /* in a table; the shadow or the text */
    s32 higher;                 /* the panel of two lines, with touch */
    char *title;

    offsetY = 0;
    choosingRaces = FALSE;
    state = gameStateGet();
    if (gMenuControllers == 2 && gTrackColumn < COLUMN_TROPHY && gMenuStage >= SET_UP_CONFIRM) {
        choosingRaces = TRUE;
    }
    screenTurnOff(0, 1);
    menuSetCamera();
    cameraDrawFlat(&gMenuDlist, &gMenuMtx);
    if (gMenuDelay < 0) {
        if (gTrackShownColumn == COLUMN_TROPHY) {
            glow = SPRITE_TROPHY;
        } else if (gTrackShownColumn == COLUMN_CHALLENGE) {
            glow = SPRITE_CHALLENGE;
        } else {
            glow = SPRITE_TRACK;
        }
        gMenuSprites[glow].trans.x = 0.0f;
        gMenuSprites[glow].trans.y = 0.0f;
        gMenuModelStretch = gTrackModelStretch;
        menuKey(gMenuDlist++, MENU_KEY_OWN + 0x80);     /* past those of the grid's windows */
        menuSpriteDraw(glow);
        menuKey(gMenuDlist++, MENU_KEY_REST);
        gMenuModelStretch = 1.0f;
    }
    if (gMenuDelay >= -22 && gMenuDelay < 31) {
        if (gMenuDelay < 0) { gMenuSpriteOpacity = gMenuDelay * 16 + 255; } else {
            gMenuSpriteOpacity = 255;
        }
        if (gMenuSpriteOpacity < 0) {
            gMenuSpriteOpacity = 0;
        }
        vehicles = levelGetVehicles(gTrackLevel);
        title = (char *) levelGetName(gTrackLevel);
        fontSelect(2);
        fontSetColour(192, 192, 255, 0, gMenuSpriteOpacity);
        fontSetBackColour(0, 0, 0, 0);
        fontDrawAt(&gMenuDlist, TEXT_CENTRE, 43, title, ALIGN_CENTRE);
        glow = gMenuBlink * 8;
        if (glow > 255) {
            glow = 511 - glow;
        }
        textWindowSetFill(WINDOW_MENU, 255, glow, 0, gMenuSpriteOpacity);
        if (gMenuStage == SET_UP_ADVENTURE || (gMenuStage == SET_UP_CONFIRM && gTrackColumn == COLUMN_TROPHY && menuSettingBit0())) {
            fontSelect(0);
            menuTouchText();
            higher = dkr_touch_shown() ? TOUCH_STEP - 16 : 0;
            j = fontTextWidth(gMenuText[TEXT_FIRST_ADVENTURE], 0, 0);
            i = fontTextWidth(gMenuText[TEXT_FIRST_ADVENTURE + 1], 0, 0);
            if (j < i) {
                j = i;
            }
            if (j < gTrackAdventureBox.width) {
                j = gTrackAdventureBox.width;
            } else {
                j += 12;
            }
            menuPanelMake(&gMenuDlist, -(j >> 1), 120 - gTrackAdventureBox.y, j, gTrackAdventureBox.height + higher, gTrackAdventureBox.borderWidth,
                          gTrackAdventureBox.borderHeight, gMenuSpriteOpacity + 0xB0E0C000, gMenuTextures[TEXTURE_PANEL]);
            menuPanelsSwap();
            fontSelect(0);
            menuTouchText();
            y = gTrackAdventureBox.textY + gTrackAdventureBox.y + offsetY + 1;
            for (j = 0; j != 2; j++) {
                for (place = 0, lineY = y; place != 4; place += 2, lineY -= 2) {
                    if (place == 0) {
                        fontSetColour(0, 0, 0, 255, gMenuSpriteOpacity >> 1);
                    } else {
                        i = 0;
                        if (j == gTrackSecondAdventure) {
                            i = glow;
                        }
                        fontSetColour(255, 255, 255, i, gMenuSpriteOpacity);
                    }
                    if (place != 0 && gMenuStage == SET_UP_ADVENTURE) {
                        dkr_touch_pick(j, DKR_THEN_A);
                    }
                    fontDrawAt(&gMenuDlist, 161 - place, lineY, gMenuText[TEXT_FIRST_ADVENTURE + j], ALIGN_CENTRE);
                }
                y += 16 + higher;
            }
        }
        if (gTrackColumn < COLUMN_TROPHY) {
            fontSelect(0);
            fontSetColour(255, 64, 64, 96, gMenuSpriteOpacity);
            fontDrawAt(&gMenuDlist, 56, offsetY + 72, gMenuText[TEXT_BEST_TIME], 8);
            fontDrawAt(&gMenuDlist, 56, offsetY + 92, gMenuText[TEXT_BEST_LAP], 8);
            fontSetColour(255, 128, 255, 96, gMenuSpriteOpacity);
            nameUnpack(state->recordsC[menuRecordVehicle()][gTrackLevel], name, 3);
            fontDrawAt(&gMenuDlist, 250, offsetY + 72, name, ALIGN_CENTRE);
            nameUnpack(state->recordsA[menuRecordVehicle()][gTrackLevel], name, 3);
            fontDrawAt(&gMenuDlist, 250, offsetY + 92, name, ALIGN_CENTRE);
            menuDrawTime(state->recordsD[menuRecordVehicle()][gTrackLevel], 22, 53, 128, 255, 255, 0);
            menuDrawTime(state->recordsB[menuRecordVehicle()][gTrackLevel], 22, 33, 255, 192, 255, 0);
            if (gMenuStage != SET_UP_ADVENTURE) {
                if (gMenuControllers == 1) {
                    textWindowSetBox(WINDOW_MENU, 134, offsetY + 112, 186, offsetY + 137);
                    textWindowDraw(&gMenuDlist, NULL, NULL, WINDOW_MENU);
                    if (gMenuStage <= SET_UP_VEHICLES) {
                        texturesDraw(&gMenuDlist, gVehicleSign, 136, offsetY + 114, 255, 255, 255, gMenuSpriteOpacity);
                    } else {
                        texturesDraw(&gMenuDlist, gTimeTrialSign, 136, offsetY + 114, 255, 255, 255, gMenuSpriteOpacity);
                        y = offsetY + 151;
                        for (i = 0; i != 2; i++) {
                            if (i == gTrackTimeTrial) {
                                texturesDraw(&gMenuDlist, gTimeTrialPictures[i * 3 + 1], 104, y, 255, 255, 255, gMenuSpriteOpacity);
                            } else {
                                texturesDraw(&gMenuDlist, gTimeTrialPictures[i * 3 + 2], 104, y, 255, 255, 255, gMenuSpriteOpacity);
                            }
                            setUpTouch(i, i, gTrackTimeTrial, 104, y, gMenuStage == SET_UP_KIND, TRUE);
                            y += 24;
                        }
                    }
                } else if (!choosingRaces) {
                    place = (gMenuControllers - 1) * gMenuControllers;
                    y = gMenuControllers;
                    for (i = 0; i < y; i++, place += 2) {
                        if ((gMenuControllers == 1 && i == gMenuStage) || (gMenuControllers >= 2 && !gTrackReady[i])) {
                            textWindowSetBox(WINDOW_MENU, gPlayerSignPlaces[place] - 2, gPlayerSignPlaces[place + 1] + offsetY - 2,
                                             gPlayerSignPlaces[place] + 50, gPlayerSignPlaces[place + 1] + offsetY + 23);
                            textWindowDraw(&gMenuDlist, NULL, NULL, WINDOW_MENU);
                        }
                        texturesDraw(&gMenuDlist, gPlayerSigns[i], gPlayerSignPlaces[place], gPlayerSignPlaces[place + 1] + offsetY, 255, 255, 255,
                                     gMenuSpriteOpacity);
                    }
                }
                if ((gMenuControllers >= 2 || gMenuStage == SET_UP_VEHICLES) && !choosingRaces) {
                    place = (gMenuControllers - 1) * gMenuControllers;
                    place >>= 1;
                    y = offsetY + 139;
                    for (i = 0; i != VEHICLES; i++) {
                        if (vehicles & (1 << i)) {
                            if (setUpVehicleIsAsked(0)) {
                                setUpTouch(i, setUpVehicleLine(vehicles, i), setUpVehicleLine(vehicles, gTrackVehicles[0]), gVehicleSignPlaces[place], y,
                                           !gTrackReady[0], trackVehiclesOpen());
                            }
                            for (j = 0; j < gMenuControllers; j++) {
                                if (!setUpVehicleIsAsked(j)) {
                                    continue;
                                }
                                if (i == gTrackVehicles[j]) {
                                    texturesDraw(&gMenuDlist, gVehiclePictures[i * 3 + 1], gVehicleSignPlaces[place + j], y, 255, 255, 255, gMenuSpriteOpacity);
                                } else if (trackVehiclesOpen()) {
                                    texturesDraw(&gMenuDlist, gVehiclePictures[i * 3 + 2], gVehicleSignPlaces[place + j], y, 255, 255, 255, gMenuSpriteOpacity);
                                } else {
                                    texturesDraw(&gMenuDlist, gVehiclePictures[i * 3 + 2], gVehicleSignPlaces[place + j], y, 255, 255, 255, gMenuSpriteOpacity / 2);
                                }
                            }
                            y += 24;
                        }
                    }
                }
                lineY = offsetY + 139;
                y = lineY;
                if (gTrackVehicles[0] == VEHICLE_PLANE) {
                    y += 2;
                }
                if (gMenuControllers == 1) {
                    if (gMenuStage == SET_UP_VEHICLES) {
                        texturesDraw(&gMenuDlist, gVehiclePictures[gTrackVehicles[0] * 3], 149, y, 255, 255, 255, gMenuSpriteOpacity);
                        dkr_touch_box(149, y, 215, y + 64, THING_PICTURE, 0, 0, DKR_THEN_A);
                    } else {
                        texturesDraw(&gMenuDlist, gTimeTrialPictures[gTrackTimeTrial * 3], 149, lineY, 255, 255, 255, gMenuSpriteOpacity);
                        dkr_touch_box(149, lineY, 215, lineY + 64, THING_PICTURE, 0, 0, DKR_THEN_A);
                    }
                }
                if (gMenuControllers == 2 && !choosingRaces) {
                    if (setUpVehicleIsAsked(0)) {
                        texturesDraw(&gMenuDlist, gVehiclePictures[gTrackVehicles[0] * 3], 79, y, 255, 255, 255, gMenuSpriteOpacity);
                        dkr_touch_box(79, y, 145, y + 64, THING_PICTURE, 0, 0, DKR_THEN_A);
                    }
                    y = lineY;
                    if (gTrackVehicles[1] == VEHICLE_PLANE) {
                        y += 2;
                    }
                    if (setUpVehicleIsAsked(1)) {
                        texturesDraw(&gMenuDlist, gVehiclePictures[gTrackVehicles[1] * 3], 176, y, 255, 255, 255, gMenuSpriteOpacity);
                    }
                }
                drawReset(&gMenuDlist);
                if (gMenuControllers < 3 && !choosingRaces) {
                    gMenuSprites[SPRITE_VERSUS].trans.y = -52.0f;
                    if (gMenuControllers == 1) {
                        gMenuSprites[SPRITE_VERSUS].trans.x = 21.0f;
                        menuSpriteDraw(SPRITE_VERSUS);
                    } else {
                        for (i = 0; i < 2; i++) {
                            if (setUpVehicleIsAsked(i)) {
                                gMenuSprites[SPRITE_VERSUS].trans.x = i == 0 ? -48.0f : 48.0f;
                                menuSpriteDraw(SPRITE_VERSUS);
                            }
                        }
                    }
                }
                if (choosingRaces) {
                    j = fontTextWidth(gMenuText[TEXT_RACES], 0, 0);
                    if (gTrackRacesBox.box.width - 12 < j) {
                        j += 12;
                    } else {
                        j = gTrackRacesBox.box.width;
                    }
                    menuPanelMake(&gMenuDlist, -(j >> 1), 120 - gTrackRacesBox.box.y, j, gTrackRacesBox.box.height,
                                  gTrackRacesBox.box.borderWidth, gTrackRacesBox.box.borderHeight, 0xB0E0C0FF, gMenuTextures[TEXTURE_PANEL]);
                    menuPanelsSwap();
                    fontSelect(0);
                    fontSetColour(0, 0, 0, 255, 128);
                    fontDrawAt(&gMenuDlist, gTrackRacesBox.box.textX + gTrackRacesBox.box.x + 1, gTrackRacesBox.box.textY + gTrackRacesBox.box.y + offsetY + 1,
                                  gMenuText[TEXT_RACES], ALIGN_CENTRE);
                    fontSetColour(255, 255, 255, 0, 255);
                    fontDrawAt(&gMenuDlist, gTrackRacesBox.box.textX + gTrackRacesBox.box.x - 1, gTrackRacesBox.box.textY + gTrackRacesBox.box.y + offsetY - 1,
                                  gMenuText[TEXT_RACES], ALIGN_CENTRE);
                    spriteSetFrameDirect(TRUE);
                    spriteSetMode(FALSE);
                    for (j = 0; j != 3; j++) {
                        dkr_touch_pick_box(gTrackRacesBox.places[j << 1] + gTrackRacesBox.box.x - 16, gTrackRacesBox.places[(j << 1) + 1] + gTrackRacesBox.box.y - 16,
                                      gTrackRacesBox.places[j << 1] + gTrackRacesBox.box.x + 16, gTrackRacesBox.places[(j << 1) + 1] + gTrackRacesBox.box.y + 16,
                                      j, gMenuStage == SET_UP_CONFIRM ? DKR_THEN_A : DKR_THEN_BACK);
                        if (j == gTrackRaces) {
                            if (gMenuStage < SET_UP_CONFIRM_RACES) {
                                gMenuSpriteG = 255 - glow;
                                gMenuSpriteB = 255 - glow;
                            } else {
                                gMenuSpriteG = 0;
                                gMenuSpriteB = 0;
                            }
                        }
                        gMenuSprites[SPRITE_RACES].trans.x = gTrackRacesBox.places[j << 1] + gTrackRacesBox.box.x - 160;
                        gMenuSprites[SPRITE_RACES].trans.y = -gTrackRacesBox.places[(j << 1) + 1] - gTrackRacesBox.box.y + 120;
                        gMenuSprites[SPRITE_RACES].frame = (j << 1) + 2;
                        menuSpriteDraw(SPRITE_RACES);
                        gMenuSpriteG = 255;
                        gMenuSpriteB = 255;
                    }
                    spriteSetMode(TRUE);
                    spriteSetFrameDirect(FALSE);
                }
            }
        }
        if (gTrackColumn < COLUMN_TROPHY && !levelIsBonus(gTrackLevel)) {     /* those have no balloons */
            spriteSetMode(FALSE);
            i = SPRITE_COINS;
            if (gIsSecondAdventure) {
                i = SPRITE_COINS + 1;
            }
            gMenuSprites[i].trans.y = 42.0f;
            if ((state->courseFlags[gTrackLevel] & COURSE_WON) || menuSettingBit0()) {
                gMenuSprites[i].trans.x = -128.0f;
                menuSpriteDraw(i);
            }
            if ((state->courseFlags[gTrackLevel] & COURSE_SILVER_COINS) || menuSettingBit0()) {
                gMenuSprites[i].trans.x = 120.0f;
                menuSpriteDraw(i);
            }
            spriteSetMode(TRUE);
        }
        if (gMenuControllers == 1 && gMenuStage >= SET_UP_VEHICLES && trackFindBonus(gTrackLevel) >= 0) {
            texturesDraw(&gMenuDlist, gStaffTimeSign, 204, offsetY + 122, 255, 255, 255, gMenuSpriteOpacity);
            drawReset(&gMenuDlist);
        }
        if (gTrackColumn != COLUMN_CHALLENGE && ((gMenuStage == SET_UP_CONFIRM && !choosingRaces) ||
            (gMenuStage == SET_UP_CONFIRM_RACES && choosingRaces) || gMenuStage == 4)) {
            fontSelect(2);
            fontSetColour(255, 255, 255, 0, gMenuSpriteOpacity);
            if (gTrackColumn >= COLUMN_TROPHY) {
                offsetY += 24;
            }
            if (dkr_touch_shown() && gMenuControllers == 1 && gTrackColumn < COLUMN_TROPHY) {
                menuDrawOk(268, offsetY + 160, 28, THING_OK);   /* beside the picture, where both have room */
            } else {
                menuDrawOk(160, offsetY + 172, gTrackColumn < COLUMN_TROPHY ? 42 : 28, THING_OK);
            }
        }
        gMenuSpriteOpacity = 255;
    }
}

/* @implements 0x80092188 us trackSetUpInput
   WHAT IT DOES: runs the set-up: the adventure, the vehicles, race or time trial, the start
   HOW: gMenuStage says what is chosen; a trophy race and a challenge have no vehicles to choose. On
   the way back the level's view shrinks into its window again
   WAITS: no
   entry: frames passed; exit: the choices, gMenuDelay, the next part of the screen */
void trackSetUpInput(s32 updateRate) {
    s32 old;
    s32 vehicles;
    s32 step;
    s32 i;
    s32 back;
    s32 chosen;
    s32 moved;
    s32 delay;
    s32 picked;                 /* what a tap is for: the stage's own number for it */
    GameState *state;

    delay = gMenuDelay;
    state = gameStateGet();
    if (gTrackVoiceTimer != 0) {
        gTrackVoiceTimer += updateRate;
    }
    if (gTrackColumn == COLUMN_CHALLENGE && gMenuStage != SET_UP_CONFIRM) {
        gMenuStage = SET_UP_CONFIRM;
        if (gTrackColumn == COLUMN_CHALLENGE) {
            textboxShow(gTrackRow + TEXTBOX_CHALLENGE);
        }
    }
    if (gTrackColumn == COLUMN_TROPHY && gMenuStage != SET_UP_ADVENTURE && gMenuStage != SET_UP_CONFIRM) {
        gMenuStage = SET_UP_CONFIRM;
    }
    if (levelNameSound(gTrackLevel) != -1 && gTrackVoiceTimer >= 7) {
        soundPlay(levelNameSound(gTrackLevel), NULL);
        gTrackVoiceTimer = 0;
    }
    if (gMenuDelay < 0) {
        step = gMenuDelay + 25;
        if (step > 20) {
            step = 20;
        }
        if (step < 0) {
            step = 0;
        }
        trackViewSet(gScreenHalfWidth, gScreenHalfHeight, step);
    }
    if (gMenuDelay > 0) {
        gTitleVolume -= updateRate * 4;
    }
    if (gMenuDelay > 40) {
        trackSetScreen(TRACKS_DONE);
    } else if (gMenuDelay < -30) {
        gMenuCounter = 0;
        trackSetScreen(TRACKS_CHOOSE);
        trackViewSet(gScreenHalfWidth, gScreenHalfHeight, 0);
    }
    screenTurnOn(0, 1);
    if (delay == 0) {
        vehicles = levelGetVehicles(gTrackLevel);
        back = FALSE;
        chosen = FALSE;
        moved = FALSE;
        picked = dkr_touch_picked();
        switch (gMenuStage) {
            case SET_UP_ADVENTURE:
                if (picked == 0 || picked == 1) {
                    gTrackSecondAdventure = picked;
                }
                if (gMenuButtons[ALL_PLAYERS] & BUTTONS_ACCEPT) {
                    if (gTrackColumn == COLUMN_TROPHY) {
                        gMenuStage = SET_UP_CONFIRM;
                    } else {
                        trackSetUpVehicles();
                    }
                    chosen = TRUE;
                } else if (gMenuButtons[ALL_PLAYERS] & CONT_B) {
                    gMenuDelay = -1;
                    back = TRUE;
                } else if (gMenuStickNewY[ALL_PLAYERS] > 0 && gTrackSecondAdventure) {
                    gTrackSecondAdventure = 0;
                    moved = TRUE;
                } else if (gMenuStickNewY[ALL_PLAYERS] < 0 && !gTrackSecondAdventure) {
                    gTrackSecondAdventure = 1;
                    moved = TRUE;
                }
                break;
            case SET_UP_VEHICLES:
                if (picked >= 0 && picked < VEHICLES && !gTrackReady[0] && (vehicles & (1 << picked)) &&
                    trackVehiclesOpen()) {
                    gTrackVehicles[0] = picked;
                }
                for (i = 0; i < gMenuControllers; i++) {
                    if (gMenuButtons[i] & CONT_B) {
                        back = TRUE;
                        setUpVehiclesBack(i);
                    } else if (gMenuButtons[i] & BUTTONS_ACCEPT) {
                        if (!gTrackReady[i]) {
                            gTrackReady[i] = TRUE;
                            gPlayersReady++;
                            chosen = TRUE;
                        }
                    } else if (!gTrackReady[i] && trackVehiclesOpen()) {
                        old = gTrackVehicles[i];
                        if (gMenuStickNewY[i] > 0) {
                            do {
                                gTrackVehicles[i]--;
                            } while (!((1 << gTrackVehicles[i]) & vehicles) && gTrackVehicles[i] >= 0);
                        }
                        if (gMenuStickNewY[i] < 0) {
                            do {
                                gTrackVehicles[i]++;
                            } while (!((1 << gTrackVehicles[i]) & vehicles) && gTrackVehicles[i] < VEHICLES);
                        }
                        if (old != gTrackVehicles[i]) {
                            if (gTrackVehicles[i] < 0 || gTrackVehicles[i] >= VEHICLES) {
                                gTrackVehicles[i] = old;
                            } else {
                                moved = TRUE;
                            }
                        }
                    }
                }
                if (gPlayersReady == gMenuControllers) {
                    back = FALSE;
                    chosen = FALSE;
                    moved = FALSE;
                    if (gMenuControllers >= 2) {
                        gMenuStage = SET_UP_CONFIRM;
                    } else {
                        gMenuStage = SET_UP_KIND;
                    }
                    soundPlay(SOUND_VEHICLES_TAKEN, NULL);
                }
                break;
            case SET_UP_KIND:
                step = gMenuStickNewY[0];
                if ((picked == 0 || picked == 1) && picked != gTrackTimeTrial) {
                    step = gTrackTimeTrial - picked;    /* (as the stick would, for its voice) */
                }
                if (gMenuButtons[0] & BUTTONS_ACCEPT) {
                    gMenuStage = SET_UP_CONFIRM;
                    chosen = TRUE;
                } else if (gMenuButtons[0] & CONT_B) {
                    setUpVehiclesBack(0);
                    back = TRUE;
                }
                if (step > 0 && gTrackTimeTrial > 0) {
                    if (gTrackTimeTrialVoice != NULL) {
                        soundStop(gTrackTimeTrialVoice);
                    }
                    gTrackTimeTrial--;
                    moved = TRUE;
                }
                if (step < 0 && gTrackTimeTrial <= 0) {
                    moved = TRUE;
                    if (gTrackRaceVoice != NULL) {
                        soundStop(gTrackRaceVoice);
                    }
                    if (randomRange(0, 255) >= 128) {
                        soundPlay(VOICE_TIME_TRIAL_A, &gTrackTimeTrialVoice);
                    } else {
                        soundPlay(VOICE_TIME_TRIAL_B, &gTrackTimeTrialVoice);
                    }
                    gTrackTimeTrial++;
                }
                break;
            case SET_UP_CONFIRM:
            case SET_UP_CONFIRM_RACES:
                if (gMenuStage == SET_UP_CONFIRM && gMenuControllers == 2 && gTrackColumn < COLUMN_TROPHY) {
                    if (picked >= 0 && picked < 3) {
                        gTrackRaces = picked;
                    }
                    if (gMenuButtons[ALL_PLAYERS] & BUTTONS_ACCEPT) {
                        gMenuStage = SET_UP_CONFIRM_RACES;
                        chosen = TRUE;
                    } else if (gMenuButtons[ALL_PLAYERS] & CONT_B) {
                        setUpVehiclesBack(gMenuButtons[0] & CONT_B ? 0 : 1);
                        back = TRUE;
                    } else if (gMenuStickNewX[ALL_PLAYERS] < 0 && gTrackRaces > 0) {
                        moved = TRUE;
                        gTrackRaces--;
                    } else if (gMenuStickNewX[ALL_PLAYERS] > 0 && gTrackRaces < 2) {
                        moved = TRUE;
                        gTrackRaces++;
                    }
                } else if (gMenuButtons[ALL_PLAYERS] & BUTTONS_ACCEPT) {
                    gMenuDelay = 1;
                    backgroundSetDraw(NULL);
                    gTrackDrawnBehind = FALSE;
                    transitionsEnable();
                    transitionBegin(gFadeMenuOut);
                    if (gTrackColumn == COLUMN_CHALLENGE) {
                        textboxShow(TEXTBOX_CLOSE);
                    }
                    chosen = TRUE;
                } else if (gTrackColumn >= COLUMN_TROPHY) {
                    if (gMenuButtons[ALL_PLAYERS] & CONT_B) {
                        back = TRUE;
                        if (gTrackColumn == COLUMN_TROPHY && menuSettingBit0()) {
                            gMenuStage = SET_UP_ADVENTURE;
                        } else {
                            gMenuDelay = -1;
                        }
                        if (gTrackColumn == COLUMN_CHALLENGE) {
                            textboxShow(TEXTBOX_CLOSE);
                        }
                    }
                } else if (gMenuControllers == 1) {
                    if (gMenuButtons[0] & CONT_B) {
                        gMenuStage = SET_UP_KIND;
                        back = TRUE;
                    }
                } else if (gMenuControllers == 2) {
                    if (gMenuButtons[ALL_PLAYERS] & CONT_B) {
                        gMenuStage = SET_UP_CONFIRM;
                        back = TRUE;
                    }
                } else {
                    for (i = 0; i < gMenuControllers; i++) {
                        if (gMenuButtons[i] & CONT_B) {
                            setUpVehiclesBack(i);
                            back = TRUE;
                        }
                    }
                }
                break;
        }
        if (back) {
            soundPlay(SOUND_BACK, NULL);
        } else if (chosen) {
            soundPlay(SOUND_SELECT, NULL);
        } else if (moved) {
            soundPlay(SOUND_MOVE, NULL);
        }
        gameSetVehicle(gTrackVehicles[0]);
        if (gMenuControllers >= 2 || gTrackColumn >= COLUMN_TROPHY) {
            timeTrialSet(0);
        } else {
            timeTrialSet(gTrackTimeTrial);
        }
        gIsSecondAdventure = gTrackSecondAdventure;
    }
}

/* @implements 0x80092BE0 us trackFindBonus
   WHAT IT DOES: finds a level among those with a staff time and tells whether it was beaten
   HOW: table 28 lists the levels to -1; from bit 4 of gMenuSettings on there is a bit for each
   WAITS: no
   entry: the level; exit: its place in the table, -1 when it is not there or its bit is off */
s32 trackFindBonus(s32 level) {
    s32 i;
    s32 found;
    const s8 *levels;

    levels = assetGet(ASSET_LEVEL_ORDER);
    i = 0;
    found = -1;
    while (levels[i] != -1 && found < 0) {
        if (level == levels[i]) {
            found = i;
        }
        i++;
    }
    if (found >= 0 && !(gMenuSettings & (0x10 << found))) {
        found = -1;
    }
    return found;
}

/* levelNameSound: the sound that says a level's name
   The table ends before the last eleven levels, bosses' races among them. The console read on there,
   into the numbers of the next table, and played those sounds. This gives the same
   Entry: the level; exit: the sound, -1 when it has none */
s16 levelNameSound(s32 level) {
    static const s16 behind[] = { 5, 6, 7, 61, 60, 63, 62, 8, 9, 10, 11 };

    if (levelIsBonus(level)) {
        return -1;                      /* nobody ever spoke it */
    }
    return level < NAMED_LEVELS ? gLevelNameSounds[level] : behind[level - NAMED_LEVELS];
}

/* @implements 0x80092C84 us trackEntryInit
   WHAT IT DOES: opens the screen shown before a track of the adventure
   HOW: the level's name is spoken; only a track that was won, or a challenge, is shown with its
   records and vehicles, otherwise gMenuStage is -1 and the race starts at once
   WAITS: no
   entry: the state's LevelReturn; exit: gMenuStage, gTrackVehicles[0] */
void trackEntryInit(void) {
    GameState *state;
    s32 level;
    s32 raceType;

    state = gameStateGet();
    gTrackLevel = 0;
    gMenuBlink = 0;
    gMenuDelay = 0;
    level = state->levelReturn->levels[0];
    gTrackVehicles[0] = levelGetVehicle(level);
    raceType = levelGetRaceType(level);
    if (raceType == RACE_HUB || raceType == RACE_BOSS || (!(raceType & RACE_CHALLENGE) && !(state->courseFlags[level] & COURSE_WON))) {
        if (levelNameSound(level) != -1) {
            soundPlayDelayed(levelNameSound(level), NULL, 1.0f);
        }
        gMenuStage = -1;
    } else {
        if (levelNameSound(level) != -1) {
            soundPlayDelayed(levelNameSound(level), NULL, 0.5f);
        }
        musicPlay(TUNE_TRACKS);
        musicLock();
        gMenuStage = 0;
        menuTexturesLoad(gTrackVehicleTextures);
        menuSpritesLoad(gTrackVehicleSprites);
        menuSetPairTextures();
        gCarSignChosen[0].texture = gMenuTextures[31];
        gCarSign[0].texture = gMenuTextures[30];
        gHovercraftSignChosen[0].texture = gMenuTextures[33];
        gHovercraftSign[0].texture = gMenuTextures[32];
        gPlaneSignChosen[0].texture = gMenuTextures[35];
        gPlaneSign[0].texture = gMenuTextures[34];
        gVehicleSign[0].texture = gMenuTextures[48];
        gStaffTimeSign[0].texture = gMenuTextures[94];
        transitionBegin(gFadeMenuIn);
        gMenuBlink = 0;
        gMenuDelay = 0;
        gTrackVoiceTimer = 30;
        fontLoad(2);
        menuChangeScene(level, -1, 1);
    }
    textWindowClear(WINDOW_MENU);
    if (levelGetRaceType(level) & RACE_CHALLENGE) {
        textboxShow(levelGetWorld(level) + 59);
    }
}
