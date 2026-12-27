/* ghostmenu.c: the ghosts saved on a controller pak: three on the screen, each can be erased. */
#include "menuscreens.h"
#include "assets.h"
#include "save.h"
#include "dkr_touch.h"

/* gMenuStage */
#define STAGE_CHOOSE 0
#define STAGE_ERASE 1                   /* asked, on ERASE GHOST */
#define STAGE_CANCEL 2                  /* asked, on CANCEL */

#define THING_GHOST 10                  /* to dkr_touch.h: and the ghost; the question's are the stages */

#define GHOST_NONE 255                  /* as the level of a file */
#define GHOST_ROWS 3
#define LIST_MOST 64                    /* the track list is not longer */
#define ROW_HEIGHT 54
#define NAME_LETTERS 63
#define MENU_SAVES 14

#define TEXT_GHOST_DATA 82
#define TEXT_NO_GHOSTS 83
#define TEXT_ERASE_GHOST 84

/* a panel's place for each of its things, from its corner: x and y in turn */
#define PLACE_NAME 0
#define PLACE_PORTRAIT 2
#define PLACE_VEHICLE 4
#define PLACE_CLOCK 6
#define PLACE_TIME 8

extern s32 gGhostController;            /* whose pak */
extern s32 gGhostCount;
extern s32 gGhostCursor;
u8 gGhostFileLevels[GHOSTS];            /* as they are on the pak */
u8 gGhostFileCharacters[GHOSTS];
u8 gGhostFileVehicles[GHOSTS];
u16 gGhostFileTimes[GHOSTS];
u8 gGhostOrder[GHOSTS];                 /* the numbers of the files, sorted by track and vehicle */
u8 gGhostLevels[GHOSTS];                /* sorted */
u8 gGhostCharacters[GHOSTS];
u8 gGhostVehicles[GHOSTS];
u16 gGhostTimes[GHOSTS];
extern s16 gGhostPlaces[10];
extern s8 gGhostOutline[8];             /* x and y of each: the name is written dark on four sides of itself */
extern MenuTexture *gGhostPanels[5];    /* a panel for each world: two rows of five pieces */
extern MenuTexture gGhostPanelWorld1[];
extern MenuTexture gGhostPanelWorld2[];
extern MenuTexture gGhostPanelWorld3[];
extern MenuTexture gGhostPanelWorld4[];
extern MenuTexture gGhostPanelWorld5[];
extern s16 gGhostMenuTextures[];                /* textures */
extern s16 gGhostMenuSprites[];                /* sprites */
extern MenuTexture gCarPicture[];        /* the small signs of the vehicles */
extern MenuTexture gHovercraftPicture[];
extern MenuTexture gPlanePicture[];

/* @implements 0x8009963C us ghostMenuSort
   WHAT IT DOES: sorts the ghosts of the pak by track, then vehicle
   HOW: a bubble sort by 8 times the place in the track list and the vehicle. The DS cartridge's tracks are not in that
        list and come after it, by their numbers
   WAITS: no
   entry: the arrays gGhostFile; exit: gGhostCount, gGhostOrder and the sorted arrays */
void ghostMenuSort(void) {
    s32 i;
    s32 j;
    u16 keys[GHOSTS];
    const u8 *order;
    u16 key;
    u8 swap;

    gGhostCount = 0;
    order = assetGet(ASSET_LEVEL_ORDER);
    for (i = 0; i < GHOSTS; i++) {
        if (gGhostFileLevels[i] != GHOST_NONE) {
            j = 0;
            while (order[j] != GHOST_NONE && order[j] != gGhostFileLevels[i]) {
                j++;
            }
            if (order[j] == GHOST_NONE && levelIsBonus(gGhostFileLevels[i])) {
                j = LIST_MOST + levelIsBonus(gGhostFileLevels[i]);
            } else if (order[j] == GHOST_NONE) {
                j = -1;                 /* no track this game has */
            }
            if (j >= 0) {
                gGhostOrder[gGhostCount] = i;
                keys[gGhostCount] = gGhostFileVehicles[i] + (j << 3);
                gGhostCount++;
            }
        }
    }
    for (i = gGhostCount - 1; i > 0; i--) {
        for (j = 0; j < i; j++) {
            if (keys[j + 1] < keys[j]) {
                key = keys[j];
                keys[j] = keys[j + 1];
                keys[j + 1] = key;
                swap = gGhostOrder[j];
                gGhostOrder[j] = gGhostOrder[j + 1];
                gGhostOrder[j + 1] = swap;
            }
        }
    }
    for (i = 0; i < gGhostCount; i++) {
        gGhostLevels[i] = gGhostFileLevels[gGhostOrder[i]];
        gGhostCharacters[i] = gGhostFileCharacters[gGhostOrder[i]];
        gGhostVehicles[i] = gGhostFileVehicles[gGhostOrder[i]];
        gGhostTimes[i] = gGhostFileTimes[gGhostOrder[i]];
    }
}

/* @implements 0x800998E0 us ghostMenuErase
   WHAT IT DOES: erases a ghost from the pak and from the list
   HOW: the later ones move up, and the files after it are one number lower
   WAITS: for the controller pak
   entry: its place in the list; exit: 0, or what went wrong */
s32 ghostMenuErase(s32 index) {
    s32 result;
    s32 file;
    s32 i;

    result = 0;
    if (index >= 0 && index < gGhostCount) {
        soundPlay(SOUND_SELECT, NULL);
        file = gGhostOrder[index];
        result = pakDeleteGhost(gGhostController, file);
        if (result == 0) {
            gGhostFileLevels[file] = GHOST_NONE;
            gGhostCount--;
            for (i = index; i < gGhostCount; i++) {
                gGhostOrder[i] = gGhostOrder[i + 1];
                gGhostLevels[i] = gGhostLevels[i + 1];
                gGhostCharacters[i] = gGhostCharacters[i + 1];
                gGhostVehicles[i] = gGhostVehicles[i + 1];
                gGhostTimes[i] = gGhostTimes[i + 1];
            }
            for (i = 0; i < gGhostCount; i++) {
                if (file < gGhostOrder[i]) {
                    gGhostOrder[i]--;
                }
            }
        }
    }
    return result;
}

/* @implements 0x80099A5C us ghostMenuInit
   WHAT IT DOES: reads the ghosts of the pak and sets the screen up
   HOW: two of the five panels have their halves crossed from piece to piece; when the pak cannot be
        read the screen leaves at once
   WAITS: for the controller pak
   entry: gGhostController; exit: the screen's state */
void ghostMenuInit(void) {
    s32 i;
    s32 error;

    error = pakListGhosts(gGhostController, gGhostFileLevels, gGhostFileVehicles, gGhostFileCharacters, gGhostFileTimes);
    if (error == 0) {
        ghostMenuSort();
    }
    menuTexturesLoad(gGhostMenuTextures);
    menuSpritesLoad(gGhostMenuSprites);
    fontLoad(2);
    for (i = 0; i < 5; i++) {
        gGhostPanelWorld1[i].texture = gMenuTextures[14];
        gGhostPanelWorld1[i + 5].texture = gMenuTextures[15];
        gGhostPanelWorld2[i + ((i & 1) * 5)].texture = gMenuTextures[16];
        gGhostPanelWorld2[i + (((i & 1) ^ 1) * 5)].texture = gMenuTextures[17];
        gGhostPanelWorld3[i].texture = gMenuTextures[18];
        gGhostPanelWorld3[i + 5].texture = gMenuTextures[19];
        gGhostPanelWorld4[i].texture = gMenuTextures[20];
        gGhostPanelWorld4[i + 5].texture = gMenuTextures[21];
        gGhostPanelWorld5[i + ((i & 1) * 5)].texture = gMenuTextures[22];
        gGhostPanelWorld5[i + (((i & 1) ^ 1) * 5)].texture = gMenuTextures[23];
    }
    menuSetPairTextures();
    menuSetPortraits();
    menuSetArrowTextures();
    gMenuBlink = 0;
    gMenuStage = STAGE_CHOOSE;
    gMenuCounter = 0;
    gMenuDelay = 0;
    gGhostCursor = 0;
    if (error == 0) {
        transitionBegin(gFadeMenuIn);
    } else {
        gMenuDelay = 30;
    }
}

/* @draft 0x80099E8C us ghostMenuDraw
   WHAT IT DOES: draws up to three ghosts from gMenuCounter on: the track's name in capitals, who
        drove, in what, and the time; then the question, and arrows where the list goes on
   HOW: the chosen one has a glowing frame
   WAITS: no
   entry: frames passed (not used); exit: gMenuDlist */
void ghostMenuDraw(s32 updateRate) {
    s32 world;
    s32 rows;
    s32 index;
    s32 j;
    s32 x;
    s32 glow;
    s32 y;
    const char *levelName;
    MenuTexture *vehicle;
    char name[NAME_LETTERS + 1];

    cameraDrawFlat(&gMenuDlist, &gMenuMtx);
    index = gMenuCounter;
    fontSelect(2);
    fontSetBackColour(0, 0, 0, 0);
    fontSetColour(0, 0, 0, 255, 128);
    fontDrawAt(&gMenuDlist, 161, 35, gMenuText[TEXT_GHOST_DATA], ALIGN_CENTRE);
    fontSetColour(255, 255, 255, 0, 255);
    fontDrawAt(&gMenuDlist, 160, 32, gMenuText[TEXT_GHOST_DATA], ALIGN_CENTRE);
    if (gGhostCount <= 0) {
        fontSetColour(255, 255, 255, 0, 255);
        fontDrawAt(&gMenuDlist, 160, 120, gMenuText[TEXT_NO_GHOSTS], ALIGN_CENTRE);
    } else {
        x = 40;
        y = 56;
        rows = GHOST_ROWS;
        glow = gMenuBlink * 8;
        if (glow >= 256) {
            glow = 511 - glow;
        }
        glow |= 0xFFFFFF00;
        fontSelect(1);
        while (index < gGhostCount && rows > 0) {
            world = levelGetWorld(gGhostLevels[index]) - 1;
            if (world < 0 || world >= 5) {
                world = 0;
            }
            levelName = levelGetName(gGhostLevels[index]);
            for (j = 0; levelName[j] != '\0' && j < NAME_LETTERS; j++) {
                name[j] = levelName[j];
                if (name[j] >= 'a' && name[j] <= 'z') {
                    name[j] ^= 0x20;
                }
            }
            name[j] = '\0';
            menuKey(gMenuDlist++, MENU_KEY_OWN + (gGhostLevels[index] << 3) + gGhostVehicles[index]);
            texturesDrawScaled(&gMenuDlist, gGhostPanels[world], x, y, 0.75f, 0.8125f, 0xFFFFFFFF, 0);
            menuDrawBorder(&gMenuDlist, x, y, 240, 52, 4, 4, 32, 80, 176, 128);
            dkr_touch_pick_box(x, y, x + 240, y + 52, THING_GHOST + index, DKR_THEN_A);
            if (index == gGhostCursor) {
                menuDrawBorder(&gMenuDlist, x, y, 240, 52, 4, 4, glow, glow, glow, glow);
            }
            fontSetColour(0, 0, 0, 255, 255);
            for (j = 0; j < 4; j++) {
                fontDrawAt(&gMenuDlist, x + gGhostPlaces[PLACE_NAME] + gGhostOutline[j << 1], y + gGhostPlaces[PLACE_NAME + 1] + gGhostOutline[(j << 1) + 1], name, ALIGN_CENTRE);
            }
            fontSetColour(200, 228, 80, 255, 255);
            fontDrawAt(&gMenuDlist, gGhostPlaces[PLACE_NAME] + x, gGhostPlaces[PLACE_NAME + 1] + y, name, ALIGN_CENTRE);
            texturesDraw(&gMenuDlist, characterPortrait(gGhostCharacters[index]), gGhostPlaces[PLACE_PORTRAIT] + x, gGhostPlaces[PLACE_PORTRAIT + 1] + y, 255, 255, 255, 255);
            switch (gGhostVehicles[index]) {
                default:
                    vehicle = gCarPicture;
                    break;
                case VEHICLE_HOVERCRAFT:
                    vehicle = gHovercraftPicture;
                    break;
                case VEHICLE_PLANE:
                    vehicle = gPlanePicture;
                    break;
            }
            texturesDrawScaled(&gMenuDlist, vehicle, gGhostPlaces[PLACE_VEHICLE] + x, gGhostPlaces[PLACE_VEHICLE + 1] + y, 0.625f, 0.625f, 0xFFFFFFFF, 0);
            drawReset(&gMenuDlist);
            gMenuSprites[7].trans.x = gGhostPlaces[PLACE_CLOCK] + x - 160;
            gMenuSprites[7].trans.y = -gGhostPlaces[PLACE_CLOCK + 1] - y + 120;
            gMenuSprites[7].trans.scale = 0.075f;
            menuSpriteDraw(7);
            gMenuSpriteOpacity = 128;
            menuDrawTime(gGhostTimes[index], gGhostPlaces[PLACE_TIME] + x - 159, -gGhostPlaces[PLACE_TIME + 1] - y + 119, 0, 0, 0, 0);
            gMenuSpriteOpacity = 255;
            menuDrawTime(gGhostTimes[index], gGhostPlaces[PLACE_TIME] + x - 161, -gGhostPlaces[PLACE_TIME + 1] - y + 121, 255, 192, 255, 0);
            y += ROW_HEIGHT;
            index++;
            rows--;
        }
        menuKey(gMenuDlist++, MENU_KEY_REST);
        glow &= 0xFF;
        if (gMenuStage > STAGE_CHOOSE) {
            dkr_touch_clear();
            textWindowHideSprites(WINDOW_MENU);
            textWindowClear(WINDOW_MENU);
            textWindowSetBox(WINDOW_MENU, 160 - menuGrown(56), 120 - menuGrown(18), 160 + menuGrown(56), 120 + menuGrown(18));
            textWindowSetFill(WINDOW_MENU, 0, 0, 0, dkr_touch_shown() ? 224 : 192);
            menuTouchText();
            textWindowSetFont(WINDOW_MENU, 0);
            textWindowSetBackColour(WINDOW_MENU, 0, 0, 0, 0);
            if (gMenuStage == STAGE_ERASE) {
                textWindowSetColour(WINDOW_MENU, 255, 255, 255, glow, 255);
            } else {
                textWindowSetColour(WINDOW_MENU, 255, 255, 255, 0, 255);
            }
            dkr_touch_pick(STAGE_ERASE, DKR_THEN_A);
            textWindowAdd(WINDOW_MENU, TEXT_CENTRE, dkr_touch_shown() ? 14 : 12, gMenuText[TEXT_ERASE_GHOST], 1, ALIGN_CENTRE);
            if (gMenuStage == STAGE_CANCEL) {
                textWindowSetColour(WINDOW_MENU, 255, 255, 255, glow, 255);
            } else {
                textWindowSetColour(WINDOW_MENU, 255, 255, 255, 0, 255);
            }
            dkr_touch_pick(STAGE_CANCEL, DKR_THEN_A);
            textWindowAdd(WINDOW_MENU, TEXT_CENTRE, dkr_touch_shown() ? 14 + TOUCH_STEP : 28, gMenuText[TEXT_CANCEL], 1, ALIGN_CENTRE);
            fontSetSize(1.0f);
            textWindowDraw(&gMenuDlist, NULL, NULL, WINDOW_MENU);
        }
        if (gMenuBlink & 0x10) {
            if (gMenuCounter + GHOST_ROWS < gGhostCount) {
                texturesDraw(&gMenuDlist, gArrowDown, 161, y + 3, 0, 0, 0, 128);
                texturesDraw(&gMenuDlist, gArrowDown, 159, y + 1, 255, 255, 255, 255);
            }
            if (gMenuCounter > 0) {
                texturesDraw(&gMenuDlist, gArrowUp, 161, 54, 0, 0, 0, 128);
                texturesDraw(&gMenuDlist, gArrowUp, 159, 52, 255, 255, 255, 255);
            }
            drawReset(&gMenuDlist);
        }
    }
}

/* @implements 0x8009A7D4 us ghostMenuLoop
   WHAT IT DOES: runs the list of ghosts: moves the choice, asks before one is erased, goes back
   HOW: all four controllers together; the question starts on CANCEL
   WAITS: for the controller pak
   entry: frames passed; exit: 0, to stay in the menus */
s32 ghostMenuLoop(s32 updateRate) {
    s32 i;
    s32 buttons;
    s32 stickX;
    s32 stickY;
    s32 old;
    s32 error;

    gMenuBlink = (gMenuBlink + updateRate) & 0x3F;
    if (gMenuDelay > -20 && gMenuDelay < 20) {
        ghostMenuDraw(updateRate);
    }
    if (gMenuDelay != 0) {
        if (gMenuDelay < 0) {
            gMenuDelay -= updateRate;
        } else {
            gMenuDelay += updateRate;
        }
    }
    buttons = 0;
    stickX = 0;
    stickY = 0;
    if (!gMenuIgnoreInput && gMenuDelay == 0) {
        for (i = 0; i < 4; i++) {
            buttons |= joypadNew(i);
            stickX += gMenuStickX[i];
            stickY += gMenuStickY[i];
        }
        i = dkr_touch_picked();
        if (gMenuStage != STAGE_CHOOSE && (i == STAGE_ERASE || i == STAGE_CANCEL)) {
            gMenuStage = i;
        } else if (gMenuStage == STAGE_CHOOSE && i >= THING_GHOST && i < THING_GHOST + gGhostCount) {
            gGhostCursor = i - THING_GHOST;
        }
    }
    switch (gMenuStage) {
        case STAGE_CHOOSE:
            if ((buttons & BUTTONS_ACCEPT) && gGhostCount > 0) {
                gMenuStage = STAGE_CANCEL;
                soundPlay(SOUND_SELECT, NULL);
            } else if ((buttons & CONT_B) || ((buttons & BUTTONS_ACCEPT) && gGhostCount == 0)) {
                gMenuDelay = 1;
                transitionBegin(gFadeMenuOut);
                soundPlay(SOUND_BACK, NULL);
            } else {
                old = gGhostCursor;
                if (stickY < 0 && gGhostCursor < gGhostCount - 1) {
                    gGhostCursor++;
                    if (gGhostCursor >= gMenuCounter + GHOST_ROWS) {
                        gMenuCounter = gGhostCursor - 2;
                    }
                }
                if (stickY > 0 && gGhostCursor > 0) {
                    gGhostCursor--;
                    if (gGhostCursor < gMenuCounter) {
                        gMenuCounter = gGhostCursor;
                    }
                }
                if (old != gGhostCursor) {
                    soundPlay(SOUND_MOVE, NULL);
                }
            }
            break;
        case STAGE_ERASE:
            if (buttons & CONT_B) {
                gMenuStage = STAGE_CHOOSE;
                soundPlay(SOUND_BACK, NULL);
            } else if (buttons & BUTTONS_ACCEPT) {
                error = ghostMenuErase(gGhostCursor);
                if (error == 0) {
                    if (gGhostCursor >= gGhostCount) {
                        gGhostCursor = gGhostCount - 1;
                    }
                    if (gGhostCursor < 0) {
                        gGhostCursor = 0;
                    }
                    if (gGhostCursor < gMenuCounter) {
                        gMenuCounter = gGhostCursor;
                    }
                    soundPlay(SOUND_SELECT, NULL);
                } else {
                    gMenuDelay = 1;
                    transitionBegin(gFadeMenuOut);
                    soundPlay(SOUND_BACK, NULL);
                }
                gMenuStage = STAGE_CHOOSE;
            } else if (stickY < 0) {
                gMenuStage = STAGE_CANCEL;
                soundPlay(SOUND_MOVE, NULL);
            }
            break;
        case STAGE_CANCEL:
            if (buttons & (BUTTONS_ACCEPT | CONT_B)) {
                gMenuStage = STAGE_CHOOSE;
                soundPlay(SOUND_BACK, NULL);
            } else if (stickY > 0) {
                gMenuStage = STAGE_ERASE;
                soundPlay(SOUND_MOVE, NULL);
            }
            break;
    }
    gMenuIgnoreInput = 0;
    if (gMenuDelay > 30) {
        ghostMenuFree();
        menuOpen(MENU_SAVES);
    }
    return 0;
}

/* @implements 0x8009ABAC us ghostMenuFree
   WHAT IT DOES: frees the textures of the ghosts' screen and the large font
   HOW: by the list gGhostMenuTextures
   WAITS: no
   entry: nothing; exit: nothing */
void ghostMenuFree(void) {
    menuTexturesFree(gGhostMenuTextures);
    fontFree(2);
}
