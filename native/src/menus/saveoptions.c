/* saveoptions.c: the save options: two rows of pictures, what there is above and where it can go
 * below. Adventures, record times and ghosts are copied between the cartridge and a controller pak,
 * or erased.
 */
#include "menucalls.h"
#include "dkr_touch.h"

#define SAVE_FILES 3                    /* adventures in the cartridge */
#define SAVE_LOADED 3                   /* gMenuSaves[3]: an adventure read from a pak */
#define SAVE_LIST 80
#define PAK_FILES 16
#define ENTRY_SPACING 164
#define THING_TARGETS 200               /* to dkr_touch.h: the lower row; the upper one's are from 0 on */
#define THING_OK 400

#define KEY_SOURCES MENU_KEY_OWN        /* and the entry's number */
#define KEY_TARGETS (MENU_KEY_OWN + SAVE_LIST)

/* gMenuStage: what the screen does; with STAGE_MESSAGE a message waits for an answer */
#define STAGE_LEAVE 0
#define STAGE_WAIT 1                    /* a moment, so that the wait text is on the screen */
#define STAGE_LIST_SOURCES 2
#define STAGE_CHOOSE_SOURCE 3
#define STAGE_LIST_TARGETS 4
#define STAGE_CHOOSE_TARGET 5
#define STAGE_CONFIRM 6
#define STAGE_COPY 7
#define STAGE_MASK 7
#define STAGE_MESSAGE 8

/* results: the low byte is one of these or another, the top two bits the controller */
#define PAK_ERROR(code) ((code) & 0xFF)

/* gSavePakState, gSaveTargetPakState */
#define PAK_IGNORE 0
#define PAK_LOOK 1
#define PAK_LOOK_AGAIN -1               /* the player said the pak is in now */

#define SCENE_SECOND_ADVENTURE 4        /* of GameState.cutsceneFlags */
#define SPRITE_BALLOON 11
#define SPRITE_SECOND_BALLOON 12
#define SPRITE_DIGIT 2

extern SaveEntry *gSaveSources;
extern SaveEntry *gSaveTargets;
extern s32 gSaveSourceCount;
extern s32 gSaveTargetCount;
extern s32 gSaveSource;                 /* the chosen ones */
extern s32 gSaveTarget;
extern f32 gSaveSourceScroll;           /* follow the chosen ones, in entries */
extern f32 gSaveTargetScroll;
extern s32 gSavePakState;
extern s32 gSaveTargetPakState;
extern s32 gSavePakMissing;
extern s32 gSavePakWasMissing;
extern s32 gSavePakFirstLook;
extern s32 gSaveFilesFree[];            /* for each controller's pak */
extern char *gSaveNames;                /* room for the names of the files on a pak */
extern s16 gSaveOptionsTextures[];                /* textures and sprites of this screen, -1 */
extern s16 gSaveOptionsSprites[];
extern MenuTexture gSavePictureGame[2];       /* the pictures: a console, a clock, a ghost ... */
extern MenuTexture gSavePictureTimes[2];
extern MenuTexture gSavePictureGhosts[2];
extern MenuTexture gSavePictureOther[2];
extern MenuTexture gSavePictureFree[2];
extern MenuTexture gSavePictureErase[2];
extern s32 gPakColours[4];               /* the colour of each controller's pak */
extern char *gFileEmptyNames[3];
extern char *gSaveAdventureSuffix;                /* " (ADV." */
extern s32 gGhostController;                  /* the ghost screen's controller */
extern s32 gCodesOn;                  /* the magic codes switched on, and those known */
extern s32 gCodesKnown;

extern char **gMessageTexts[];          /* for each error: lines, 0, answers, 0 */
extern char *gMessageRumbleFound[];
extern char *gMessageInsertRumble[];
extern char *gMessageSecondAdventure[];
extern char **gMessageText;
extern s32 gMessageError;
extern s32 gMessageController;
extern s32 gMessageAnswerCount;
extern s32 gMessageAnswer;
extern WindowText *gMessageAnswerLines[];

/* @implements 0x80085270 us saveOptionsInit
   WHAT IT DOES: opens the save options
   HOW: the two lists of 80 entries are one piece of memory
   WAITS: no
   entry: nothing; exit: the lists empty, the screen about to look for what there is */
void saveOptionsInit(void) {
    gSavePakFirstLook = TRUE;
    gSavePakWasMissing = FALSE;
    gSavePakState = PAK_LOOK;
    gSaveTargetPakState = PAK_LOOK;
    gMenuCursor = 0;
    gMenuBlink = 0;
    gMenuDelay = 0;
    gMenuStage = STAGE_WAIT;
    gMenuCounter = 0;
    gSaveNames = memAllocSafe(2048, 0xFFFFFFFF);
    gSaveSources = memAllocSafe(SAVE_LIST * 2 * sizeof(SaveEntry), 0xFFFFFFFF);
    gSaveTargets = gSaveSources + SAVE_LIST;
    gSaveSourceCount = 0;
    gSaveSource = 0;
    gSaveSourceScroll = 0.0f;
    gSaveTargetCount = 0;
    gSaveTarget = 0;
    gSaveTargetScroll = 0.0f;
    menuTexturesLoad(gSaveOptionsTextures);
    menuSpritesLoad(gSaveOptionsSprites);
    menuPanelsAlloc(SAVE_LIST * 2);     /* as many as a wide window may show */
    fontLoad(2);
    gSavePictureGame[0].texture = gMenuTextures[71];
    gSavePictureTimes[0].texture = gMenuTextures[72];
    gSavePictureGhosts[0].texture = gMenuTextures[75];
    gSavePictureOther[0].texture = gMenuTextures[74];
    gSavePictureFree[0].texture = gMenuTextures[73];
    gSavePictureErase[0].texture = gMenuTextures[70];
    menuSetArrowTextures();
    saveRequestAllRead();
    transitionBegin(gFadeMenuIn);
}

/* @implements 0x800853D0 us saveOptionsDrawEntry
   WHAT IT DOES: draws one entry: a panel, a picture, where it is and what it is; an adventure has
        its balloons in two digits beside a balloon
   HOW: by the entry's type; what is on a pak has the colour of its controller
   WAITS: no
   entry: the entry, its top left place; exit: gMenuDlist, one more panel */
void saveOptionsDrawEntry(SaveEntry *entry, s32 x, s32 y) {
    s32 i;                      /* a place in the name, then the height of the balloon */
    s32 tens;
    s32 ones;
    s32 balloon;
    s32 colour;
    MenuTexture *picture;
    char *text;
    char *title;
    char name[16];
    Texture *texture;

    balloon = SPRITE_BALLOON;
    switch (entry->type) {
        case SAVE_GAME:
            picture = gSavePictureGame;
            texture = gMenuTextures[67];
            colour = 0xB0E0C0FF;
            if (!gMenuSaves[entry->slot]->newGame) {
                nameUnpack(gMenuSaves[entry->slot]->playerName, name, 3);
                nameTrim(name, name);
                text = name;
                tens = gMenuSaves[entry->slot]->balloons[0] / 10;
                ones = gMenuSaves[entry->slot]->balloons[0] - tens * 10;
                if (gMenuSaves[entry->slot]->cutsceneFlags & SCENE_SECOND_ADVENTURE) {
                    balloon = SPRITE_SECOND_BALLOON;
                }
            } else {
                text = gFileEmptyNames[entry->slot];
            }
            title = gMenuText[119];
            break;
        case SAVE_TIMES:
            picture = gSavePictureTimes;
            text = gMenuText[120];
            title = gMenuText[119];
            texture = gMenuTextures[67];
            colour = 0xB0E0C0FF;
            break;
        case SAVE_PAK_GAME:
            picture = gSavePictureGame;
            texture = gMenuTextures[68];
            colour = gPakColours[entry->slot];
            text = name;
            nameUnpack(entry->name, name, 3);
            i = 0;
            while (gSaveAdventureSuffix[i] != '\0') {
                name[i + 3] = gSaveAdventureSuffix[i];
                i++;
            }
            name[i + 3] = entry->text[0];
            name[i + 4] = ')';
            name[i + 5] = '\0';
            title = gMenuText[entry->slot + 86];
            tens = entry->balloons / 10;
            ones = entry->balloons % 10;
            if (entry->second) {
                balloon = SPRITE_SECOND_BALLOON;
            }
            break;
        case SAVE_PAK_TIMES:
            picture = gSavePictureTimes;
            texture = gMenuTextures[68];
            colour = gPakColours[entry->slot];
            text = entry->text;
            title = gMenuText[entry->slot + 86];
            break;
        case SAVE_PAK_GHOSTS:
            picture = gSavePictureGhosts;
            texture = gMenuTextures[68];
            colour = gPakColours[entry->slot];
            text = gMenuText[121];
            title = gMenuText[entry->slot + 86];
            break;
        case SAVE_PAK_OTHER:
            picture = gSavePictureOther;
            texture = gMenuTextures[68];
            colour = gPakColours[entry->slot];
            text = entry->text;
            title = gMenuText[entry->slot + 86];
            break;
        case SAVE_PAK_FREE:
            picture = gSavePictureFree;
            texture = gMenuTextures[68];
            colour = gPakColours[entry->slot];
            text = gMenuText[122];
            title = gMenuText[entry->slot + 86];
            break;
        case SAVE_GHOSTS:
            picture = gSavePictureGhosts;
            text = gMenuText[123];
            texture = gMenuTextures[69];
            colour = 0xFFFFFFFF;
            title = NULL;
            break;
        case SAVE_BONUSES:
            picture = gSavePictureGame;
            text = gMenuText[181];
            title = gMenuText[119];
            texture = gMenuTextures[67];
            colour = 0xB0E0C0FF;
            break;
        default:
            picture = gSavePictureErase;
            text = gMenuText[81];
            texture = gMenuTextures[69];
            colour = 0x808080FF;
            title = NULL;
            break;
    }
    menuPanelMake(&gMenuDlist, x - 160, 120 - y, 160, 64, 4, 4, colour, texture);
    if (entry->type == SAVE_PAK_GAME || (entry->type == SAVE_GAME && !gMenuSaves[entry->slot]->newGame)) {
        i = 120;
        spriteSetFrameDirect(TRUE);
        gMenuSprites[SPRITE_DIGIT].trans.y = i - y - 49;
        gMenuSprites[balloon].trans.y = i - y - 24;
        spriteSetMode(FALSE);
        gMenuSprites[SPRITE_DIGIT].trans.x = x - 133;
        gMenuSprites[SPRITE_DIGIT].frame = tens;
        menuSpriteDraw(SPRITE_DIGIT);
        gMenuSprites[SPRITE_DIGIT].trans.x = x - 125;
        gMenuSprites[SPRITE_DIGIT].frame = ones;
        menuSpriteDraw(SPRITE_DIGIT);
        spriteSetMode(TRUE);
        gMenuSprites[balloon].trans.x = x - 128;
        menuSpriteDraw(balloon);
        spriteSetFrameDirect(FALSE);
    }
    if (picture != NULL) {
        texturesDraw(&gMenuDlist, picture, x + 60, y + 6, 255, 255, 255, 255);
    }
    if (title != NULL) {
        fontSelect(0);
        fontSetColour(0, 0, 0, 255, 128);
        fontDrawAt(&gMenuDlist, x + 81, y + 1, title, 12);
        fontSetColour(255, 64, 255, 64, 255);
        fontDrawAt(&gMenuDlist, x + 79, y - 1, title, 12);
    }
    if (text != NULL) {
        fontSelect(1);
        fontSetColour(0, 0, 0, 255, 160);
        fontDrawAt(&gMenuDlist, x + 80, y + 48, text, 4);
        fontSetColour(255, 255, 255, 255, 255);
        fontDrawAt(&gMenuDlist, x + 79, y + 47, text, 4);
    }
}

/* saveEntryTouch: an entry of one of the rows: a tap on the one that is not asked for now goes back */
static void saveEntryTouch(s32 i, s32 x, s32 y, s32 first, s32 stage) {
    if (gMenuStage == stage) {
        dkr_touch_pick_box(x, y, x + 160, y + 64, first + i, DKR_THEN_A);
    } else if (gMenuStage > stage && (gMenuStage == STAGE_CHOOSE_TARGET || gMenuStage == STAGE_CONFIRM)) {
        dkr_touch_box(x, y, x + 160, y + 64, first + i, 0, 0, DKR_THEN_BACK);
    }
}

static s32 sMessageTop;                 /* of the message's window */

/* @implements 0x80085B9C us saveOptionsDraw
   WHAT IT DOES: draws the save options by what they are doing
   HOW: the first entry's place is 80 less the scroll's part of an entry; the others go right from it
        to the edge of the window, then left
   WAITS: no
   entry: frames passed (not used); exit: gMenuDlist */
void saveOptionsDraw(s32 updateRate) {
    s32 i;                      /* first the height of an arrow */
    s32 leftEdge;               /* of the window */
    s32 topEdge;
    s32 rightEdge;
    s32 bottomEdge;
    s32 left;
    s32 x;
    s32 first;                  /* and the arrows drawn */
    s32 showSources;
    s32 showTargets;
    s32 showWait;
    s32 showOk;
    s32 showMessage;

    videoGetEdges(&leftEdge, &topEdge, &rightEdge, &bottomEdge);
    showSources = FALSE;
    showTargets = FALSE;
    showWait = FALSE;
    showOk = FALSE;
    showMessage = FALSE;
    switch (gMenuStage & STAGE_MASK) {
        case STAGE_LEAVE:
            break;
        case STAGE_WAIT:
        case STAGE_LIST_SOURCES:
            showWait = TRUE;
            break;
        case STAGE_CHOOSE_SOURCE:
        case STAGE_LIST_TARGETS:
            showSources = TRUE;
            break;
        case STAGE_CHOOSE_TARGET:
            showSources = TRUE;
            showTargets = TRUE;
            break;
        case STAGE_CONFIRM:
            showSources = TRUE;
            showTargets = TRUE;
            showOk = TRUE;
            break;
        case STAGE_COPY:
            showSources = TRUE;
            showTargets = TRUE;
            showWait = TRUE;
            break;
    }
    if (gMenuStage & STAGE_MESSAGE) {
        showMessage = TRUE;
    }
    cameraDrawFlat(&gMenuDlist, &gMenuMtx);
    fontSetBackColour(0, 0, 0, 0);
    fontSelect(2);
    fontSetColour(0, 0, 0, 255, 128);
    fontDrawAt(&gMenuDlist, 161, 35, gMenuText[165], 12);
    fontSetColour(255, 255, 255, 0, 255);
    fontDrawAt(&gMenuDlist, 160, 32, gMenuText[165], 12);
    if (showTargets) {
        i = 120;
        i += (gMenuBlink & 0x1F) >> 1;
        for (first = 0; first < 2; first++) {
            texturesDraw(&gMenuDlist, gArrowDown, 160, i, 255, 255, 255, 255);
            i += 16;
        }
    }
    if (showSources) {
        first = (s32) gSaveSourceScroll;
        left = 80 - (s32) ((gSaveSourceScroll - first) * 164.0f);
        x = left;
        i = first;
        while (x < rightEdge && i < gSaveSourceCount) {
            menuKey(gMenuDlist++, KEY_SOURCES + i);
            saveOptionsDrawEntry(&gSaveSources[i], x, 64);
            saveEntryTouch(i, x, 64, 0, STAGE_CHOOSE_SOURCE);
            x += ENTRY_SPACING;
            i++;
        }
        x = left;
        i = first;
        while (x > leftEdge && i > 0) {
            i--;
            x -= ENTRY_SPACING;
            menuKey(gMenuDlist++, KEY_SOURCES + i);
            saveOptionsDrawEntry(&gSaveSources[i], x, 64);
            saveEntryTouch(i, x, 64, 0, STAGE_CHOOSE_SOURCE);
        }
    }
    if (showTargets) {
        first = (s32) gSaveTargetScroll;
        left = 80 - (s32) ((gSaveTargetScroll - first) * 164.0f);
        x = left;
        i = first;
        while (x < rightEdge && i < gSaveTargetCount) {
            menuKey(gMenuDlist++, KEY_TARGETS + i);
            saveOptionsDrawEntry(&gSaveTargets[i], x, 144);
            saveEntryTouch(i, x, 144, THING_TARGETS, STAGE_CHOOSE_TARGET);
            x += ENTRY_SPACING;
            i++;
        }
        x = left;
        i = first;
        while (x > leftEdge && i > 0) {
            i--;
            x -= ENTRY_SPACING;
            menuKey(gMenuDlist++, KEY_TARGETS + i);
            saveOptionsDrawEntry(&gSaveTargets[i], x, 144);
            saveEntryTouch(i, x, 144, THING_TARGETS, STAGE_CHOOSE_TARGET);
        }
    }
    menuKey(gMenuDlist++, MENU_KEY_REST);
    fontSelect(2);
    fontSetColour(255, 255, 255, 0, 255);
    if (showOk) {
        menuDrawOk(160, 128, 94, THING_OK);  /* (GO BACK is under the lower row) */
    }
    if (showWait) {
        fontDrawAt(&gMenuDlist, 160, 128, gMenuText[124], 12);
    }
    if (showMessage) {
        textWindowDraw(&gMenuDlist, NULL, NULL, 7);
    }
    menuPanelsSwap();
}

/* @implements 0x800860A8 us saveOptionsAddFreeSpace
   WHAT IT DOES: adds an entry for a new file on a controller pak, when the pak has room for it
   HOW: the pak's free bytes go straight into the entry that may be added. After the player said
        the pak is not wanted, error 7 is no error. The last value is not used
   WAITS: for the controller pak
   entry: the controller, whether to look, the list and its count, the bytes needed
   exit: 0 or the error; only errors 2, 3, 7 and 9 are passed on */
s32 saveOptionsAddFreeSpace(s32 controller, s32 *pakState, SaveEntry *entries, s32 *count, s32 size, s32 slot) {
    s32 result;

    result = 0;
    if (*pakState != PAK_IGNORE) {
        result = pakFreeSpace(controller, &entries[*count].size, &gSaveFilesFree[controller]);
        if (result == 0) {
            if (entries[*count].size >= size && gSaveFilesFree[controller] > 0) {
                entries[*count].type = SAVE_PAK_FREE;
                entries[*count].slot = controller;
                (*count)++;
            }
        } else if (*pakState < 0 && PAK_ERROR(result) == 7) {
            *pakState = PAK_IGNORE;
            result = 0;
        } else if (PAK_ERROR(result) != 3 && PAK_ERROR(result) != 2 && PAK_ERROR(result) != 9) {
            result = 0;
        }
    }
    return result;
}

/* @implements 0x800861C8 us saveOptionsAddNewGames
   WHAT IT DOES: adds an entry for each adventure of the cartridge that is not begun
   HOW: gMenuSaves has all three
   WAITS: no
   entry: the list, its count; exit: both */
void saveOptionsAddNewGames(SaveEntry *entries, s32 *count) {
    s32 i;

    for (i = 0; i < SAVE_FILES; i++) {
        if (gMenuSaves[i]->newGame) {
            entries[*count].type = SAVE_GAME;
            entries[*count].inUse = 0;
            entries[*count].balloons = 0;
            entries[*count].slot = i;
            entries[*count].size = pakGameBytes();
            (*count)++;
        }
    }
}

/* @implements 0x800862C4 us saveOptionsListSources
   WHAT IT DOES: lists what can be copied or erased: adventures begun, the times, the bonuses, and
        the files on the first controller's pak
   HOW: an adventure on a pak is read into gMenuSaves[3] for its balloons and name; one that cannot be
        read is left out. The pak is tried up to twice on error 5.
        With gSavePakState 0 the pak is not looked at
   WAITS: for the controller pak
   entry: gMenuSaves, gSavePakState; exit: gSaveSources; 0 or the pak's error */
s32 saveOptionsListSources(void) {
    s32 i;
    s32 j;
    s32 tries;
    s32 result;
    GameState *loaded;
    char *names[PAK_FILES];
    char *extensions[PAK_FILES];
    u8 types[PAK_FILES];
    char *name;
    s32 sizes[PAK_FILES];
    s32 slot;

    loaded = gMenuSaves[SAVE_LOADED];
    result = 0;
    gSaveSourceCount = 0;
    gSaveSource = 0;
    gSaveSourceScroll = 0.0f;
    for (slot = 0; slot < SAVE_FILES; slot++) {
        if (!gMenuSaves[slot]->newGame) {
            gSaveSources[gSaveSourceCount].type = SAVE_GAME;
            gSaveSources[gSaveSourceCount].inUse = 1;
            gSaveSources[gSaveSourceCount].balloons = gMenuSaves[slot]->balloons[0];
            gSaveSources[gSaveSourceCount].slot = slot;
            gSaveSources[gSaveSourceCount].size = pakGameBytes();
            gSaveSourceCount++;
        }
    }
    gSaveSources[gSaveSourceCount].type = SAVE_TIMES;
    gSaveSources[gSaveSourceCount].inUse = 1;
    gSaveSources[gSaveSourceCount].size = pakTimesBytes();
    gSaveSourceCount++;
    gSaveSources[gSaveSourceCount].type = SAVE_BONUSES;
    gSaveSourceCount++;
    name = gSaveNames;
    do {
        tries = 1;
        if (gSavePakState != PAK_IGNORE) {
            gSavePakMissing = FALSE;
            do {
                result = pakListFiles(0, PAK_FILES, names, extensions, sizes, types);
                tries++;
            } while (PAK_ERROR(result) == 5 && tries < 3);
            if (result == 0) {
                for (i = 0; i < PAK_FILES; i++) {
                    if (types[i] >= SAVE_PAK_GAME && types[i] < SAVE_ERASE) {
                        gSaveFilesFree[0]--;
                        gSaveSources[gSaveSourceCount].type = types[i];
                        gSaveSources[gSaveSourceCount].slot = 0;
                        gSaveSources[gSaveSourceCount].file = i;
                        gSaveSources[gSaveSourceCount].size = sizes[i];
                        if (types[i] == SAVE_PAK_GAME) {
                            if (pakLoadGame(0, extensions[i], loaded) == 0) {
                                gSaveSources[gSaveSourceCount].text = name;
                                *name++ = extensions[i][0];
                                *name++ = '\0';
                                gSaveSources[gSaveSourceCount].balloons = loaded->balloons[0];
                                gSaveSources[gSaveSourceCount].second = (loaded->cutsceneFlags & SCENE_SECOND_ADVENTURE) != 0;
                                gSaveSources[gSaveSourceCount].name = loaded->playerName;
                            } else {
                                gSaveSourceCount--;
                            }
                        } else if (types[i] == SAVE_PAK_OTHER || types[i] == SAVE_PAK_TIMES) {
                            j = 0;
                            if (types[i] == SAVE_PAK_TIMES) {
                                j = 9;
                            }
                            gSaveSources[gSaveSourceCount].text = name;
                            while (names[i][j] != '\0') {
                                *name++ = names[i][j];
                                j++;
                            }
                            if (extensions[i] != NULL && extensions[i][0] != '\0') {
                                *name++ = '.';
                                j = 0;
                                while (extensions[i][j] != '\0') {
                                    *name++ = extensions[i][j];
                                    j++;
                                }
                            }
                            *name++ = '\0';
                        }
                        gSaveSourceCount++;
                    }
                }
                pakFreeNames();
            } else if (PAK_ERROR(result) == 7) {
                gSavePakMissing = TRUE;
                if (gSavePakState < 0) {
                    result = 0;
                }
                if (gSavePakFirstLook) {
                    gSavePakWasMissing = TRUE;
                    gSavePakFirstLook = FALSE;
                }
            } else if (PAK_ERROR(result) == 1) {
                result = 0;
            } else if (gSavePakState < 0 && PAK_ERROR(result) == 5) {
                tries = 0;
            }
        }
    } while (tries == 0);
    return result;
}

/* @implements 0x800867D4 us saveOptionsListTargets
   WHAT IT DOES: lists where the chosen source can go; the bin is always the last
   HOW: from the cartridge to the first pak, from the first pak to the cartridge or the second pak
   WAITS: for the controller pak
   entry: gSaveSource; exit: gSaveTargets; 0 or the pak's error */
s32 saveOptionsListTargets(void) {
    s32 result;

    result = 0;
    gSaveTargetCount = 0;
    switch (gSaveSources[gSaveSource].type) {
        case SAVE_GAME:
            saveRequestGameRead(gSaveSources[gSaveSource].slot);
            saveOptionsAddNewGames(gSaveTargets, &gSaveTargetCount);
            result = saveOptionsAddFreeSpace(0, &gSavePakState, gSaveTargets, &gSaveTargetCount, pakGameBytes(), -1);
            break;
        case SAVE_TIMES:
            result = saveOptionsAddFreeSpace(0, &gSavePakState, gSaveTargets, &gSaveTargetCount, pakTimesBytes(), -1);
            break;
        case SAVE_PAK_GAME:
            saveOptionsAddNewGames(gSaveTargets, &gSaveTargetCount);
            result = saveOptionsAddFreeSpace(1, &gSaveTargetPakState, gSaveTargets, &gSaveTargetCount, pakGameBytes(), gSaveSources[gSaveSource].slot);
            break;
        case SAVE_PAK_TIMES:
            gSaveTargets[gSaveTargetCount].type = SAVE_TIMES;
            gSaveTargetCount++;
            result = saveOptionsAddFreeSpace(1, &gSaveTargetPakState, gSaveTargets, &gSaveTargetCount, pakTimesBytes(), gSaveSources[gSaveSource].slot);
            break;
        case SAVE_PAK_GHOSTS:
            gSaveTargets[gSaveTargetCount].type = SAVE_GHOSTS;
            gSaveTargetCount++;
            result = saveOptionsAddFreeSpace(1, &gSaveTargetPakState, gSaveTargets, &gSaveTargetCount, gSaveSources[gSaveSource].size, gSaveSources[gSaveSource].slot);
            break;
    }
    gSaveTargets[gSaveTargetCount].type = SAVE_ERASE;
    gSaveTargetCount++;
    return result;
}

/* @implements 0x80086A48 us saveOptionsScroll
   WHAT IT DOES: brings both rows a tenth of the way to the chosen entry for each tick passed
   HOW: once for each tick
   WAITS: no
   entry: frames passed; exit: the two scroll places */
void saveOptionsScroll(s32 updateRate) {
    f32 source;
    f32 target;
    f32 left;

    source = gSaveSource;
    target = gSaveTarget;
    while (updateRate > 0) {
        if (gSaveSourceCount > 0) {
            left = source - gSaveSourceScroll;
            gSaveSourceScroll += 0.1f * left;
        }
        if (gMenuStage > 0 && gSaveTargetCount > 0) {
            left = target - gSaveTargetScroll;
            gSaveTargetScroll += 0.1f * left;
        }
        updateRate--;
    }
}

/* @implements 0x80086AFC us saveOptionsCopy
   WHAT IT DOES: does what was chosen: copies the source to the target, or erases it
   HOW: by both types. Ghosts have a screen of their own, which gMenuDelay 1 leads to.
   WAITS: for the cartridge's save memory or the controller pak
   entry: gSaveSource, gSaveTarget; exit: 0 or the error; 10: the second adventure is not open yet */
s32 saveOptionsCopy(void) {
    s32 i;
    s32 result;
    char extension[4];
    GameState *state;

    result = 0;
    state = gameStateGet();
    switch (gSaveSources[gSaveSource].type) {
        case SAVE_GAME:
            switch (gSaveTargets[gSaveTarget].type) {
                case SAVE_GAME:
                    saveRequestGameWriteAlways(gSaveTargets[gSaveTarget].slot);
                    gMenuSaves[gSaveTargets[gSaveTarget].slot]->cutsceneFlags = state->cutsceneFlags;
                    gMenuSaves[gSaveTargets[gSaveTarget].slot]->newGame = FALSE;
                    gMenuSaves[gSaveTargets[gSaveTarget].slot]->balloons[0] = state->balloons[0];
                    gMenuSaves[gSaveTargets[gSaveTarget].slot]->playerName = state->playerName;
                    break;
                case SAVE_PAK_FREE:
                    result = pakSaveGame(gSaveTargets[gSaveTarget].slot, state);
                    break;
                case SAVE_ERASE:
                    saveRequestGameErase(gSaveSources[gSaveSource].slot);
                    gMenuSaves[gSaveSources[gSaveSource].slot]->newGame = TRUE;
                    break;
            }
            break;
        case SAVE_TIMES:
            switch (gSaveTargets[gSaveTarget].type) {
                case SAVE_PAK_FREE:
                    result = pakSaveTimes(gSaveTargets[gSaveTarget].slot, state);
                    break;
                case SAVE_ERASE:
                    gameStateLoadTimes(state, 3);
                    saveRequestBothWrite();
                    menuSettingsClear(SETTING_BONUSES);
                    break;
            }
            break;
        case SAVE_PAK_GAME:
            switch (gSaveTargets[gSaveTarget].type) {
                case SAVE_GAME:
                    result = pakLoadGame(gSaveSources[gSaveSource].slot, gSaveSources[gSaveSource].text, state);
                    if ((state->cutsceneFlags & SCENE_SECOND_ADVENTURE) && menuSettingBit0() == 0) {
                        result = 10;
                    }
                    if (result == 0) {
                        saveRequestGameWriteAlways(gSaveTargets[gSaveTarget].slot);
                        gMenuSaves[gSaveTargets[gSaveTarget].slot]->cutsceneFlags = state->cutsceneFlags;
                        gMenuSaves[gSaveTargets[gSaveTarget].slot]->newGame = FALSE;
                        gMenuSaves[gSaveTargets[gSaveTarget].slot]->balloons[0] = state->balloons[0];
                        gMenuSaves[gSaveTargets[gSaveTarget].slot]->playerName = state->playerName;
                    }
                    break;
                case SAVE_PAK_FREE:
                    result = pakLoadGame(gSaveSources[gSaveSource].slot, gSaveSources[gSaveSource].text, gMenuSaves[SAVE_LOADED]);
                    if (result == 0) {
                        result = pakSaveGame(gSaveTargets[gSaveTarget].slot, gMenuSaves[SAVE_LOADED]);
                    }
                    break;
                case SAVE_ERASE:
                    result = pakDeleteFile(gSaveSources[gSaveSource].slot, gSaveSources[gSaveSource].file);
                    break;
            }
            break;
        case SAVE_PAK_TIMES:
            i = 0;
            while (gSaveSources[gSaveSource].text[i] != '\0') {
                i++;
            }
            if (i > 0) {
                extension[0] = gSaveSources[gSaveSource].text[i - 1];
            } else {
                extension[0] = 'A';
            }
            extension[1] = '\0';
            switch (gSaveTargets[gSaveTarget].type) {
                case SAVE_TIMES:
                    result = pakLoadTimes(gSaveSources[gSaveSource].slot, extension, state);
                    break;
                case SAVE_PAK_FREE:
                    result = pakLoadTimes(gSaveSources[gSaveSource].slot, extension, state);
                    if (result == 0) {
                        result = pakSaveTimes(gSaveTargets[gSaveTarget].slot, state);
                    }
                    saveRequestBothRead();
                    break;
                case SAVE_ERASE:
                    result = pakDeleteFile(gSaveSources[gSaveSource].slot, gSaveSources[gSaveSource].file);
                    break;
            }
            break;
        case SAVE_PAK_GHOSTS:
            switch (gSaveTargets[gSaveTarget].type) {
                case SAVE_GHOSTS:
                    gMenuDelay = 1;
                    gGhostController = gSaveSources[gSaveSource].slot;
                    break;
                case SAVE_PAK_FREE:
                    result = pakCopyFile(gSaveSources[gSaveSource].slot, gSaveSources[gSaveSource].file, gSaveTargets[gSaveTarget].slot);
                    break;
                case SAVE_ERASE:
                    result = pakDeleteFile(gSaveSources[gSaveSource].slot, gSaveSources[gSaveSource].file);
                    break;
            }
            break;
        case SAVE_PAK_OTHER:
            if (gSaveTargets[gSaveTarget].type == SAVE_ERASE) {
                result = pakDeleteFile(gSaveSources[gSaveSource].slot, gSaveSources[gSaveSource].file);
            }
            break;
        case SAVE_BONUSES:
            if (gSaveTargets[gSaveTarget].type == SAVE_ERASE) {
                menuSettingsClear(SETTING_BONUSES | SETTING_ADVENTURE_TWO | SETTING_BONUS_TRACKS | 3);
                gCodesOn &= ~3;
                gCodesKnown &= ~3;
            }
            break;
        default:
            result = 0;
            break;
    }
    return result;
}

/* @implements 0x800871D8 us saveOptionsOpenMessage
   WHAT IT DOES: opens the message for an error, with its answers
   HOW: text window 7, as high as the message has lines
   WAITS: no
   entry: the error, the controller in its top two bits; exit: gMenuStage waits for an answer */
void saveOptionsOpenMessage(s32 error) {
    s32 i;
    s32 j;
    s32 answer;
    s32 y;
    s32 height;
    char *title;

    gMessageController = (error >> 30) & 3;
    error &= 0x3FFFFFFF;
    gMessageText = gMessageTexts[error];
    gMessageError = error;
    gMessageAnswerCount = 0;
    i = 0;
    while (gMessageText[i] != NULL) {
        i++;
    }
    i++;
    while (gMessageText[i] != NULL) {
        gMessageAnswerCount++;
        i++;
    }
    gMessageAnswer = gMessageAnswerCount - 1;
    textWindowClear(7);
    height = i * 16 + 44;
    if (dkr_touch_shown()) {
        height += gMessageAnswerCount * (TOUCH_STEP - 16) + 4;
    }
    height >>= 1;
    textWindowSetBox(7, 40, 120 - height, 280, height + 120);
    sMessageTop = 120 - height;
    textWindowSetFill(7, 0, 0, 0, 160);
    textWindowSetBackColour(7, 0, 0, 0, 0);
    textWindowSetFont(7, 2);
    textWindowSetColour(7, 255, 255, 255, 0, 255);
    title = gMenuText[64];
    if (gMessageText == gMessageRumbleFound || gMessageText == gMessageInsertRumble) {
        title = gMenuText[152];
    } else if (gMessageText == gMessageSecondAdventure) {
        title = gMenuText[125];
    }
    textWindowAdd(7, TEXT_CENTRE, 20, title, 1, 12);
    y = 52;
    j = 0;
    textWindowSetFont(7, 0);
    while (gMessageText[j] != NULL) {
        textWindowAdd(7, TEXT_CENTRE, y, gMessageText[j], gMessageController + 1, 12);
        j++;
        y += 16;
    }
    j++;
    y += dkr_touch_shown() ? 20 : 16;
    answer = 0;
    menuTouchText();
    while (gMessageText[j] != NULL) {
        gMessageAnswerLines[answer] = textWindowAdd(7, TEXT_CENTRE, y, gMessageText[j], 1, 12);
        answer++;
        j++;
        y += dkr_touch_shown() ? TOUCH_STEP : 16;
    }
    fontSetSize(1.0f);
    gMenuStage |= STAGE_MESSAGE;
}

/* @implements 0x800874D0 us saveOptionsChooseSource
   WHAT IT DOES: moves the choice in the upper row, takes it or leaves the screen
   HOW: when a pak was put in or taken out since the first look, message 8 comes before leaving
   WAITS: no
   entry: the buttons, the sticks to the side; exit: the new gMenuDelay: -1 to leave */
s32 saveOptionsChooseSource(s32 buttons, s32 stickX) {
    s32 delay;

    delay = 0;
    if (dkr_touch_picked() >= 0 && dkr_touch_picked() < gSaveSourceCount) {
        gSaveSource = dkr_touch_picked();
    }
    if (buttons & CONT_B) {
        gMenuStage = STAGE_LEAVE;
        if (gSavePakWasMissing != gSavePakMissing) {
            saveOptionsOpenMessage(8);
        } else {
            soundPlay(SOUND_BACK, NULL);
            delay = -1;
        }
    } else if (buttons & BUTTONS_ACCEPT) {
        soundPlay(SOUND_SELECT, NULL);
        gMenuStage = STAGE_LIST_TARGETS;
    } else if (stickX < 0 && gSaveSource > 0) {
        soundPlay(SOUND_MOVE, NULL);
        gSaveSource--;
    } else if (stickX > 0 && gSaveSource < gSaveSourceCount - 1) {
        soundPlay(SOUND_MOVE, NULL);
        gSaveSource++;
    }
    return delay;
}

/* @implements 0x800875E4 us saveOptionsChooseTarget
   WHAT IT DOES: moves the choice in the lower row, takes it or goes back to the upper row
   HOW: by gMenuStage
   WAITS: no
   entry: the buttons, the sticks to the side; exit: 0, the new gMenuDelay */
s32 saveOptionsChooseTarget(s32 buttons, s32 stickX) {
    if (dkr_touch_picked() >= THING_TARGETS && dkr_touch_picked() < THING_TARGETS + gSaveTargetCount) {
        gSaveTarget = dkr_touch_picked() - THING_TARGETS;
    }
    if (buttons & CONT_B) {
        soundPlay(SOUND_BACK, NULL);
        gMenuStage = STAGE_CHOOSE_SOURCE;
    } else if (buttons & BUTTONS_ACCEPT) {
        soundPlay(SOUND_SELECT, NULL);
        gMenuStage = STAGE_CONFIRM;
    } else if (stickX < 0 && gSaveTarget > 0) {
        soundPlay(SOUND_MOVE, NULL);
        gSaveTarget--;
    } else if (stickX > 0 && gSaveTarget < gSaveTargetCount - 1) {
        soundPlay(SOUND_MOVE, NULL);
        gSaveTarget++;
    }
    return 0;
}

/* @implements 0x800876CC us saveOptionsConfirm
   WHAT IT DOES: takes the answer to OK: copies, or goes back to the lower row
   HOW: by gMenuStage
   WAITS: no
   entry: the buttons, the sticks (not used); exit: 0, the new gMenuDelay */
s32 saveOptionsConfirm(s32 buttons, s32 stickX) {
    if (buttons & CONT_B) {
        soundPlay(SOUND_BACK, NULL);
        gMenuStage = STAGE_CHOOSE_TARGET;
    } else if (buttons & BUTTONS_ACCEPT) {
        soundPlay(SOUND_SELECT, NULL);
        gMenuStage = STAGE_COPY;
        gMenuCounter = 0;
    }
    return 0;
}

/* @implements 0x80087734 us saveOptionsAnswerMessage
   WHAT IT DOES: moves the choice among a message's answers, and acts on the answer
   HOW: the last answer is always no, as B is. What follows depends on the error and on what the
        screen was doing: look at the pak again, mend it, go on without it
   WAITS: for the controller pak when it is mended
   entry: the buttons, the sticks upwards; exit: 0, the new gMenuDelay */
s32 saveOptionsAnswerMessage(s32 buttons, s32 stickY) {
    s32 i;
    s32 glow;
    s32 stage;

    glow = gMenuBlink * 8;
    if (glow >= 256) {
        glow = 511 - glow;
    }
    stage = gMenuStage;
    stage &= STAGE_MASK;
    if (dkr_touch_picked() >= 0 && dkr_touch_picked() < gMessageAnswerCount) {
        gMessageAnswer = dkr_touch_picked();
    }
    dkr_touch_clear();
    for (i = 0; i < gMessageAnswerCount; i++) {
        if (i == gMessageAnswer) {
            gMessageAnswerLines[i]->a = glow;
        } else {
            gMessageAnswerLines[i]->a = 0;
        }
        dkr_touch_pick_box(60, sMessageTop + gMessageAnswerLines[i]->y, 260, sMessageTop + gMessageAnswerLines[i]->y + menuGrown(14), i, DKR_THEN_A);
    }
    if ((buttons & CONT_B) || ((buttons & BUTTONS_ACCEPT) && gMessageAnswer == gMessageAnswerCount - 1)) {
        soundPlay(SOUND_BACK, NULL);
        gMenuStage &= ~STAGE_MESSAGE;
        switch (stage) {
            case STAGE_LEAVE:
                if (!(buttons & BUTTONS_ACCEPT)) {
                    gMenuCounter = tickCount(6);
                    gMenuStage = STAGE_WAIT;
                }
                break;
            case STAGE_LIST_SOURCES:
                switch (gMessageError) {
                    case 5:
                        gMenuCounter = tickCount(5);
                        gMenuStage = STAGE_WAIT;
                        break;
                    case 1:
                    case 2:
                    case 3:
                    case 9:
                        gSavePakState = PAK_IGNORE;
                        break;
                    case 7:
                        gSavePakState = PAK_LOOK_AGAIN;
                        break;
                    default:
                        gSavePakState = PAK_LOOK;
                        break;
                }
                break;
            case STAGE_LIST_TARGETS:
                switch (gMessageError) {
                    case 1:
                    case 5:
                        gMenuCounter = tickCount(5);
                        gMenuStage = STAGE_WAIT;
                        break;
                    case 2:
                    case 3:
                    case 9:
                        gSaveTargetPakState = PAK_IGNORE;
                        break;
                    case 7:
                        gSaveTargetPakState = PAK_LOOK_AGAIN;
                        break;
                    default:
                        gSaveTargetPakState = PAK_LOOK;
                        break;
                }
                break;
            case STAGE_COPY:
                switch (gMessageError) {
                    case 1:
                    case 2:
                    case 3:
                    case 5:
                    case 7:
                        gMenuCounter = tickCount(5);
                        gMenuStage = STAGE_WAIT;
                        break;
                    case 9:
                    case 10:
                        gMenuStage = STAGE_LIST_TARGETS;
                        break;
                }
                break;
        }
    } else if (buttons & BUTTONS_ACCEPT) {
        soundPlay(SOUND_SELECT, NULL);
        gMenuStage &= ~STAGE_MESSAGE;
        switch (gMessageError) {
            case 3:
                pakFormat(gMessageController);
                if (stage == STAGE_LIST_TARGETS) {
                    gSaveTargetPakState = PAK_IGNORE;
                } else if (stage == STAGE_COPY) {
                    gSavePakState = PAK_IGNORE;
                }
                break;
            case 2:
            case 9:
                pakRepair(gMessageController);
                if (stage == STAGE_LIST_TARGETS) {
                    gSaveTargetPakState = PAK_LOOK;
                } else if (stage == STAGE_LIST_SOURCES) {
                    gSavePakState = PAK_LOOK;
                }
                break;
            case 7:
                if (stage == STAGE_LIST_TARGETS) {
                    gSaveTargetPakState = PAK_LOOK_AGAIN;
                } else {
                    gSavePakState = PAK_LOOK_AGAIN;
                }
                break;
        }
    } else if (stickY < 0 && gMessageAnswer < gMessageAnswerCount - 1) {
        soundPlay(SOUND_MOVE, NULL);
        gMessageAnswer++;
    } else if (stickY > 0 && gMessageAnswer > 0) {
        soundPlay(SOUND_MOVE, NULL);
        gMessageAnswer--;
    }
    return 0;
}

/* @implements 0x80087B60 us saveOptionsLoop
   WHAT IT DOES: runs the save options
   HOW: gMenuStage goes through looking, choosing above, choosing below, confirming and copying; an
        error opens a message, and after its answer the same stage is tried again
   WAITS: for the controller pak
   entry: frames passed; exit: 0, to stay in the menus */
s32 saveOptionsLoop(s32 updateRate) {
    s32 i;
    s32 buttons;
    s32 stickX;
    s32 stickY;
    s32 result;

    gMenuBlink = (gMenuBlink + updateRate) & 0x3F;
    if (gMenuDelay != 0) {
        if (gMenuDelay > 0) {
            gMenuDelay += updateRate;
        } else {
            gMenuDelay -= updateRate;
        }
    }
    if ((gMenuStage & STAGE_MASK) >= STAGE_LIST_SOURCES) {
        saveOptionsScroll(updateRate);
    }
    if (gMenuDelay > -20 && gMenuDelay < 20) {
        saveOptionsDraw(updateRate);
    }
    if (gMenuDelay != 0) {
        if (gMenuDelay > 30) {
            saveOptionsFree();
            menuOpen(24);
            return 0;
        }
        if (gMenuDelay < -30) {
            saveOptionsFree();
            menuOpen(MENU_OPTIONS);
        }
        return 0;
    }
    buttons = 0;
    stickX = 0;
    stickY = 0;
    if (!gMenuIgnoreInput) {
        for (i = 0; i < 4; i++) {
            stickX += gMenuStickX[i];
            stickY += gMenuStickY[i];
            buttons |= joypadNew(i);
        }
    }
    if (gMenuStage & STAGE_MESSAGE) {
        gMenuDelay = saveOptionsAnswerMessage(buttons, stickY);
    } else {
        switch (gMenuStage) {
            case STAGE_LEAVE:
                gMenuDelay = -1;
                break;
            case STAGE_WAIT:
                gMenuCounter++;
                if (gMenuCounter > tickCount(10)) {
                    gMenuStage = STAGE_LIST_SOURCES;
                }
                break;
            case STAGE_LIST_SOURCES:
                gSaveSource = 0;
                gSaveSourceScroll = 0.0f;
                result = saveOptionsListSources();
                if (result != 0) {
                    saveOptionsOpenMessage(result);
                } else {
                    gMenuStage = STAGE_CHOOSE_SOURCE;
                }
                break;
            case STAGE_CHOOSE_SOURCE:
                gMenuDelay = saveOptionsChooseSource(buttons, stickX);
                break;
            case STAGE_LIST_TARGETS:
                gSaveTarget = 0;
                gSaveTargetScroll = 0.0f;
                result = saveOptionsListTargets();
                if (result != 0) {
                    saveOptionsOpenMessage(result);
                } else {
                    gMenuStage = STAGE_CHOOSE_TARGET;
                }
                break;
            case STAGE_CHOOSE_TARGET:
                gMenuDelay = saveOptionsChooseTarget(buttons, stickX);
                break;
            case STAGE_CONFIRM:
                gMenuDelay = saveOptionsConfirm(buttons, stickX);
                break;
            case STAGE_COPY:
                gMenuCounter++;
                if (gMenuCounter > tickCount(3)) {
                    result = saveOptionsCopy();
                    if (result != 0) {
                        saveOptionsOpenMessage(result);
                    } else {
                        gMenuCounter = tickCount(6);
                        gMenuStage = STAGE_WAIT;
                    }
                }
                break;
        }
        if (gMenuDelay != 0) {
            transitionBegin(gFadeMenuOut);
        }
    }
    gMenuIgnoreInput = FALSE;
    return 0;
}

/* @implements 0x80087EB8 us saveOptionsFree
   WHAT IT DOES: closes the save options
   HOW: frees what saveOptionsInit made, but not the sprites
   WAITS: no
   entry: nothing; exit: nothing */
void saveOptionsFree(void) {
    fontFree(2);
    menuPanelsFree();
    menuTexturesFree(gSaveOptionsTextures);
    textWindowClear(7);
    memFree(gSaveSources);
    memFree(gSaveNames);
}
