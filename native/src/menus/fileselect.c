/* fileselect.c: the choice of one of the three save files, with copying, erasing, and the name of a
 * new one.
 */
#include "menuselect.h"
#include "assets.h"
#include "dkr_touch.h"

#define FILES 3
#define NAME_LENGTH 3
#define PANELS 6

#define SPRITE_DIGIT 0
#define SPRITE_BALLOON 10
#define SPRITE_ADVENTURE 11             /* 12: the second adventure */

#define SOUND_WRONG_FILE 348

/* gMenuStage: where the cursor is */
#define ON_FILES 0
#define ON_COPY 1
#define ON_ERASE 2

extern FileInfo gFiles[FILES];
extern MenuBox gFilePanels[FILES];
extern struct {
    s16 nameX, nameY;           /* 0x00 */
    s16 adventureX, adventureY; /* 0x04 */
    s16 newX, newY;             /* 0x08 */
    s16 countX, countY;         /* 0x0C */
    s16 balloonX, balloonY;     /* 0x10 */
} gFileLayout;                          /* where the things are on a panel */
extern s32 gFileCursor;
extern s32 gFileCopying;
extern s32 gFileErasing;
extern s32 gFileStep;                   /* of copying or erasing: how many questions are answered */
extern s32 gFileFrom;                   /* the file to copy or erase */
extern s32 gFileTo;
extern s32 gFileNaming;                 /* the player writes the new file's name */
extern char *gFileEmptyNames[FILES];         /* what an empty file is called */
extern s16 gFileSelectTextures[];
extern s16 gFileSelectSprites[];
extern s32 gTwoPlayerAdventure;
extern s32 gNameEntryCount;
extern s32 gPostRaceTakeName;
extern s32 gFileNameLetter;

/* @implements 0x8008CAFC us fileSelectInit
   WHAT IT DOES: opens the choice of a save file
   HOW: the files themselves are read two of the console's frames later
   WAITS: no
   entry: nothing; exit: nothing */
void fileSelectInit(void) {
    s32 i;
    s32 levels;
    s32 worlds;

    levelGetCounts(&levels, &worlds);
    menuTexturesLoad(gFileSelectTextures);
    menuSpritesLoad(gFileSelectSprites);
    menuPanelsAlloc(PANELS);
    saveRequestAllRead();
    gMenuCounter = 1;
    gFileCursor = 0;
    gMenuDelay = 0;
    gMenuStage = ON_FILES;
    gMenuBlink = 0;
    gFileCopying = FALSE;
    gFileErasing = FALSE;
    gFileNaming = FALSE;
    transitionBegin(gFadeMenuIn);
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
}

/* @implements 0x8008CC28 us fileDrawSprite
   WHAT IT DOES: draws a sprite over its own shadow
   HOW: the shadow in the colour given, one pixel right and down; the sprite in the menu's colour,
        one left and up
   WAITS: no
   entry: the sprite's number, its place on the screen, the shadow's colour and opacity;
   exit: the display list extended */
void fileDrawSprite(s32 sprite, s32 x, s32 y, s32 r, s32 g, s32 b, s32 opacity) {
    s32 oldR;
    s32 oldG;
    s32 oldB;
    s32 oldOpacity;

    oldR = gMenuSpriteR;
    oldG = gMenuSpriteG;
    oldB = gMenuSpriteB;
    oldOpacity = gMenuSpriteOpacity;
    gMenuSpriteR = r;
    gMenuSpriteG = g;
    gMenuSpriteB = b;
    gMenuSpriteOpacity = opacity;
    gMenuSprites[sprite].trans.x = x - 159;
    gMenuSprites[sprite].trans.y = 119 - y;
    menuSpriteDraw(sprite);
    gMenuSpriteR = oldR;
    gMenuSpriteG = oldG;
    gMenuSpriteB = oldB;
    gMenuSpriteOpacity = oldOpacity;
    gMenuSprites[sprite].trans.x = x - 161;
    gMenuSprites[sprite].trans.y = 121 - y;
    menuSpriteDraw(sprite);
}

/* filePanelTouch: a file's panel: what a tap on it does in what is going on */
static void filePanelTouch(s32 file) {
    MenuBox *panel;
    s32 right;
    s32 down;

    down = 0;
    if (gFileCopying) {
        if (gFileStep > 1) {
            return;
        }
        right = file - (gFileStep == 0 ? gFileFrom : gFileTo);
    } else if (gFileErasing) {
        if (gFileStep > 0) {
            return;
        }
        right = file - gFileFrom;
    } else if (gFileNaming) {
        return;
    } else {
        right = file - gFileCursor;
        if (gMenuStage != ON_FILES) {
            down = -1;
        }
    }
    panel = &gFilePanels[file];
    dkr_touch_box(panel->x, panel->y, panel->x + panel->width, panel->y + panel->height, file, right, down, DKR_THEN_A);
}

/* fileWordTouch: the next text is one of the two words under the files */
static void fileWordTouch(s32 word) {
    if (gMenuStage == ON_FILES) {
        dkr_touch_next(FILES + word, 0, 1, DKR_THEN_A);
    } else {
        dkr_touch_next(FILES + word, word - gMenuStage, 0, DKR_THEN_A);
    }
}

/* @draft 0x8008CD74 us fileSelectDraw
   WHAT IT DOES: draws the three files, the one chosen in a glowing frame, and the line below
   HOW: a file of the other adventure has a darker panel; the count of balloons is two digits
   WAITS: no
   entry: frames since the last call; exit: the display list extended */
void fileSelectDraw(s32 updateRate) {
    s32 i;
    s32 chosen;                 /* first a sprite, then whether the file is chosen */
    s32 pulse;
    char name[24];
    s32 y;
    s32 colour;
    char *text;

    y = 0;
    menuSetCamera();
    cameraDrawFlat(&gMenuDlist, &gMenuMtx);
    for (i = 0; i < FILES; i++) {
        if (gIsSecondAdventure == gFiles[i].second || !gFiles[i].used) {
            colour = 0xB0E0C0FF;
        } else {
            colour = 0x6A9073FF;
        }
        menuPanelMake(NULL, gFilePanels[i].x - 160, 120 - gFilePanels[i].y, gFilePanels[i].width, gFilePanels[i].height,
                      gFilePanels[i].borderWidth, gFilePanels[i].borderHeight, colour, gMenuTextures[TEXTURE_PANEL]);
    }
    menuPanelsDraw(&gMenuDlist);
    if (gMenuCounter == 0) {
        fontSelect(2);
        fontSetBackColour(0, 0, 0, 0);
        for (i = 0; i < FILES; i++) {
            if (gFiles[i].used) {
                spriteSetMode(0);
                chosen = SPRITE_ADVENTURE;
                if (gFiles[i].second) {
                    chosen = SPRITE_ADVENTURE + 1;
                }
                fileDrawSprite(chosen, gFileLayout.adventureX + gFilePanels[i].x, gFileLayout.adventureY + gFilePanels[i].y, 0, 0, 0, 128);
                spriteSetFrameDirect(1);
                gMenuSprites[SPRITE_DIGIT].frame = gFiles[i].balloons / 10;
                fileDrawSprite(SPRITE_DIGIT, gFileLayout.countX + gFilePanels[i].x - 6, gFileLayout.countY + gFilePanels[i].y, 0, 0, 0, 128);
                gMenuSprites[SPRITE_DIGIT].frame = gFiles[i].balloons % 10;
                fileDrawSprite(SPRITE_DIGIT, gFileLayout.countX + gFilePanels[i].x + 6, gFileLayout.countY + gFilePanels[i].y, 0, 0, 0, 128);
                spriteSetFrameDirect(0);
                gMenuSpriteG = 64;
                gMenuSpriteB = 64;
                fileDrawSprite(SPRITE_BALLOON, gFileLayout.balloonX + gFilePanels[i].x, gFileLayout.balloonY + gFilePanels[i].y, 0, 0, 0, 128);
                gMenuSpriteG = 255;
                gMenuSpriteB = 255;
                spriteSetMode(1);
            } else {
                fontSetColour(255, 255, 255, 64, 255);
                fontDrawAt(&gMenuDlist, gFileLayout.newX + gFilePanels[i].x, gFileLayout.newY + gFilePanels[i].y + y, gMenuText[75], 12);
            }
        }
    }
    pulse = gMenuBlink * 8;
    if (pulse >= 256) {
        pulse = 511 - pulse;
    }
    fontSelect(0);
    fontSetBackColour(0, 0, 0, 0);
    fontSetColour(255, 255, 255, 0, 255);
    for (i = 0; i != FILES; i++) {
        filePanelTouch(i);
        chosen = FALSE;
        if (gFileCopying) {
            if (gFileStep == 0 && i == gFileFrom) {
                chosen = TRUE;
            } else if (gFileStep > 0 && i == gFileTo) {
                chosen = TRUE;
            }
        } else if (gFileErasing) {
            if (i == gFileFrom) {
                chosen = TRUE;
            }
        } else if (gMenuStage == ON_FILES && i == gFileCursor) {
            chosen = TRUE;
        }
        if (chosen) {
            colour = pulse | 0xFFFFFF00;
            menuDrawBorder(&gMenuDlist, gFilePanels[i].x, gFilePanels[i].y + y, gFilePanels[i].width, gFilePanels[i].height,
                           gFilePanels[i].borderWidth, gFilePanels[i].borderHeight, colour, colour, colour, colour);
        }
        if (!gFileNaming || i != gFileCursor) {
            text = name;
            nameTrim(gFiles[i].name, text);
            if (!gFiles[i].used) {
                nameTrim(gFileEmptyNames[i], text);
            }
            if (text != NULL) {
                fontDrawAt(&gMenuDlist, gFileLayout.nameX + gFilePanels[i].x, gFileLayout.nameY + gFilePanels[i].y + y, text, 12);
            }
        }
    }
    fontSelect(2);
    fontSetColour(0, 0, 0, 255, 128);
    fontDrawAt(&gMenuDlist, 161, 19, gMenuText[76], 4);
    fontSetColour(255, 255, 255, 0, 255);
    fontDrawAt(&gMenuDlist, 160, 16, gMenuText[76], 4);
    fontSetColour(255, 255, 255, 0, 255);
    y += 187;
    if (gFileCopying) {
        if (gFileStep == 0) {
            fontSelect(0);
            fontDrawAt(&gMenuDlist, 160, y, gMenuText[77], 12);
        } else if (gFileStep == 1) {
            fontSelect(0);
            fontDrawAt(&gMenuDlist, 160, y, gMenuText[78], 12);
        } else {
            menuDrawOk(160, y, 28, FILES);
        }
    } else if (gFileErasing) {
        if (gFileStep == 0) {
            fontSelect(0);
            fontDrawAt(&gMenuDlist, 160, y, gMenuText[79], 12);
        } else {
            menuDrawOk(160, y, 28, FILES);
        }
    } else if (!gFileNaming) {
        if (gMenuStage == ON_COPY) {
            fontSetColour(255, 255, 255, pulse, 255);
        }
        fileWordTouch(ON_COPY);
        fontDrawAt(&gMenuDlist, 90, y, gMenuText[80], 12);
        if (gMenuStage == ON_ERASE) {
            fontSetColour(255, 255, 255, pulse, 255);
        } else {
            fontSetColour(255, 255, 255, 0, 255);
        }
        fileWordTouch(ON_ERASE);
        fontDrawAt(&gMenuDlist, 230, y, gMenuText[81], 12);
    }
}

/* @implements 0x8008D5F8 us fileSelectChoose
   WHAT IT DOES: the input while no question is open: moves between the files and the two words
        below them, and takes what the cursor is on
   HOW: a file of the other adventure is refused; with two players both may move
   WAITS: no
   entry: frames since the last call; exit: 1 a file was taken, -1 back, else 0 */
s32 fileSelectChoose(s32 updateRate) {
    s32 buttons;
    s32 stickX;
    s32 stickY;
    s32 before;

    buttons = joypadNew(0);
    stickX = gMenuStickX[0];
    stickY = gMenuStickY[0];
    if (gMenuControllers == 2) {
        buttons |= joypadNew(1);
        stickX += gMenuStickX[1];
        stickY += gMenuStickY[1];
    }
    if (buttons & BUTTONS_ACCEPT) {
        switch (gMenuStage) {
            case ON_FILES:
                if (gFiles[gFileCursor].used && gIsSecondAdventure != gFiles[gFileCursor].second) {
                    soundPlay(SOUND_WRONG_FILE, NULL);
                    break;
                }
                soundPlay(SOUND_SELECT, NULL);
                return 1;
            case ON_COPY:
                soundPlay(SOUND_SELECT, NULL);
                gFileFrom = gFileCursor;
                gFileCopying = TRUE;
                gFileStep = 0;
                return 0;
            case ON_ERASE:
                soundPlay(SOUND_SELECT, NULL);
                gFileFrom = gFileCursor;
                gFileErasing = TRUE;
                gFileStep = 0;
                return 0;
        }
    } else if (buttons & CONT_B) {
        return -1;
    }
    before = (gMenuStage << 8) | gFileCursor;
    if (gMenuStage == ON_FILES) {
        if (stickX < 0 && gFileCursor > 0) {
            gFileCursor--;
        }
        if (stickX > 0 && gFileCursor < FILES - 1) {
            gFileCursor++;
        }
        if (stickY < 0) {
            if (gFileCursor >= 2) {
                gMenuStage = ON_ERASE;
            } else {
                gMenuStage = ON_COPY;
            }
        }
    } else {
        if (stickX < 0 && gMenuStage == ON_ERASE) {
            gMenuStage = ON_COPY;
        }
        if (stickX > 0 && gMenuStage == ON_COPY) {
            gMenuStage = ON_ERASE;
        }
        if (stickY > 0) {
            if (gMenuStage == ON_COPY && gFileCursor >= 2) {
                gFileCursor = 0;
            }
            if (gMenuStage == ON_ERASE && gFileCursor <= 0) {
                gFileCursor = 2;
            }
            gMenuStage = ON_FILES;
        }
    }
    if (before != ((gMenuStage << 8) | gFileCursor)) {
        soundPlay(SOUND_MOVE, NULL);
    }
    return 0;
}

/* @implements 0x8008D8BC us fileSelectCopy
   WHAT IT DOES: the input while a file is copied: which one, where to, and yes
   HOW: the source is loaded into the game's state and written from there to the empty file
   WAITS: for the save files
   entry: frames since the last call; exit: nothing */
void fileSelectCopy(s32 updateRate) {
    s32 i;
    s32 buttons;
    s32 stickX;
    s32 before;
    GameState *state;

    state = gameStateGet();
    buttons = joypadNew(0);
    stickX = gMenuStickX[0];
    if (gMenuControllers == 2) {
        buttons |= joypadNew(1);
        stickX += gMenuStickX[1];
    }
    if (gFileStep == 0) {
        if (buttons & CONT_B) {
            soundPlay(SOUND_BACK, NULL);
            gFileCopying = FALSE;
        } else if (buttons & BUTTONS_ACCEPT) {
            if (gFiles[gFileFrom].used) {
                soundPlay(SOUND_SELECT, NULL);
                saveRequestGameRead(gFileFrom);
                gFileTo = gFileFrom;
                gFileStep = 1;
            } else {
                soundPlay(SOUND_BACK, NULL);
            }
        } else {
            before = gFileFrom;
            if (stickX < 0 && gFileFrom > 0) {
                gFileFrom--;
            }
            if (stickX > 0 && gFileFrom < FILES - 1) {
                gFileFrom++;
            }
            if (before != gFileFrom) {
                soundPlay(SOUND_MOVE, NULL);
            }
        }
    } else if (gFileStep == 1) {
        if (buttons & CONT_B) {
            soundPlay(SOUND_BACK, NULL);
            gFileFrom = gFileTo;
            gFileStep = 0;
        } else if (buttons & BUTTONS_ACCEPT) {
            if (!gFiles[gFileTo].used) {
                soundPlay(SOUND_SELECT, NULL);
                gFileStep = 2;
            } else {
                soundPlay(SOUND_BACK, NULL);
            }
        } else {
            before = gFileTo;
            if (stickX < 0 && gFileTo > 0) {
                gFileTo--;
            }
            if (stickX > 0 && gFileTo < FILES - 1) {
                gFileTo++;
            }
            if (before != gFileTo) {
                soundPlay(SOUND_MOVE, NULL);
            }
        }
    } else {
        if (buttons & BUTTONS_ACCEPT) {
            soundPlay(SOUND_SELECT, NULL);
            saveRequestGameWriteAlways(gFileTo);
            gFiles[gFileTo].second = FALSE;
            gFiles[gFileTo].used = TRUE;
            gFiles[gFileTo].balloons = state->balloons[0];
            if (state->cutsceneFlags & FLAG_SECOND_ADVENTURE) {
                gFiles[gFileTo].second = TRUE;
            }
            for (i = 0; gFiles[gFileFrom].name[i] != 0; i++) {
                gFiles[gFileTo].name[i] = gFiles[gFileFrom].name[i];
            }
            gFiles[gFileTo].name[i] = 0;
            gFileCursor = gFileTo;
            gMenuStage = ON_FILES;
            gFileCopying = FALSE;
        } else if (buttons & CONT_B) {
            soundPlay(SOUND_BACK, NULL);
            gFileStep = 1;
        }
    }
}

/* @implements 0x8008DC7C us fileSelectErase
   WHAT IT DOES: the input while a file is erased: which one, and yes
   HOW: the file is empty afterwards and called DKR
   WAITS: for the save files
   entry: frames since the last call; exit: nothing */
void fileSelectErase(s32 updateRate) {
    s32 buttons;
    s32 stickX;
    s32 before;

    buttons = joypadNew(0);
    stickX = gMenuStickX[0];
    if (gMenuControllers == 2) {
        buttons |= joypadNew(1);
        stickX += gMenuStickX[1];
    }
    if (gFileStep == 0) {
        if (buttons & CONT_B) {
            soundPlay(SOUND_BACK, NULL);
            gFileErasing = FALSE;
        } else if (buttons & BUTTONS_ACCEPT) {
            if (gFiles[gFileFrom].used) {
                soundPlay(SOUND_SELECT, NULL);
                gFileStep = 1;
            } else {
                soundPlay(SOUND_BACK, NULL);
            }
        } else {
            before = gFileFrom;
            if (stickX < 0 && gFileFrom > 0) {
                gFileFrom--;
            }
            if (stickX > 0 && gFileFrom < FILES - 1) {
                gFileFrom++;
            }
            if (before != gFileFrom) {
                soundPlay(SOUND_MOVE, NULL);
            }
        }
    } else {
        if (buttons & BUTTONS_ACCEPT) {
            soundPlay(SOUND_SELECT, NULL);
            saveRequestGameErase(gFileFrom);
            gFiles[gFileFrom].second = FALSE;
            gFiles[gFileFrom].used = FALSE;
            gFiles[gFileFrom].balloons = 0;
            gFiles[gFileFrom].name[0] = 'D';
            gFiles[gFileFrom].name[1] = 'K';
            gFiles[gFileFrom].name[2] = 'R';
            gFiles[gFileFrom].name[3] = 0;
            gFileCursor = gFileFrom;
            gMenuStage = ON_FILES;
            gFileErasing = FALSE;
        } else if (buttons & CONT_B) {
            soundPlay(SOUND_BACK, NULL);
            gFileStep = 0;
        }
    }
}

/* @implements 0x8008DE70 us fileSelectLoop
   WHAT IT DOES: runs the choice of a save file and starts the game with it
   HOW: a new file starts with the cutscene of the adventure, a used one at once. When the
        naming is broken off with B the file is called DKR again; the cartridge's code names it by a
        counter that has no value then, here it is the cursor
   WAITS: for the save files
   entry: frames since the last call; exit: 0, or how many players the game that starts has */
s32 fileSelectLoop(s32 updateRate) {
    s32 i;
    s32 result;
    GameState *state;

    state = gameStateGet();
    selectFadeMusic(updateRate);
    if (gMenuCounter != 0) {
        gMenuCounter++;
        if (gMenuCounter > tickCount(2)) {
            for (i = 0; i != FILES; i++) {
                gFiles[i].second = FALSE;
                if (gMenuSaves[i]->newGame) {
                    gFiles[i].used = FALSE;
                    gFiles[i].balloons = 0;
                    gFiles[i].name[0] = 'D';
                    gFiles[i].name[1] = 'K';
                    gFiles[i].name[2] = 'R';
                    gFiles[i].name[3] = 0;
                } else {
                    if (gMenuSaves[i]->cutsceneFlags & FLAG_SECOND_ADVENTURE) {
                        gFiles[i].second = TRUE;
                    }
                    gFiles[i].used = TRUE;
                    gFiles[i].balloons = gMenuSaves[i]->balloons[0];
                    nameUnpack(gMenuSaves[i]->playerName, gFiles[i].name, NAME_LENGTH);
                }
            }
            gMenuCounter = 0;
        }
    }
    gMenuBlink = (gMenuBlink + updateRate) & 0x3F;
    if (gMenuDelay != 0) {
        if (gMenuDelay > 0) {
            gMenuDelay += updateRate;
        } else {
            gMenuDelay -= updateRate;
        }
    }
    if (gMenuDelay >= -20 && gMenuDelay <= 20) {
        fileSelectDraw(updateRate);
    }
    if (gMenuDelay == 0 && gMenuCounter == 0) {
        if (gFileCopying) {
            fileSelectCopy(updateRate);
        } else if (gFileErasing) {
            fileSelectErase(updateRate);
        } else if (gFileNaming) {
            if ((joypadNew(0) & CONT_B) && gNameEntryCount == 0) {
                nameEntryFree();
                gFileNaming = FALSE;
                gFiles[gFileCursor].name[0] = 'D';
                gFiles[gFileCursor].name[1] = 'K';
                gFiles[gFileCursor].name[2] = 'R';
                gFiles[gFileCursor].name[3] = 0;
            } else if (nameEntryLoop(updateRate)) {
                nameEntryFree();
                gFileNaming = FALSE;
                gFiles[gFileCursor].second = FALSE;
                if (gIsSecondAdventure) {
                    gFiles[gFileCursor].second = TRUE;
                }
                gFiles[gFileCursor].used = TRUE;
                gFiles[gFileCursor].balloons = 0;
                state->playerName = namePack(gFiles[gFileCursor].name, NAME_LENGTH);
                saveRequestGameRead(gFileCursor);
                musicFade(-128);
                transitionBegin(gFadeMenuOut);
                gMenuDelay = 1;
            }
        } else {
            result = fileSelectChoose(updateRate);
            if (result != 0) {
                if (result > 0) {
                    if (gFiles[gFileCursor].used) {
                        soundPlay(SOUND_SELECT, NULL);
                        saveRequestGameRead(gFileCursor);
                        musicFade(-128);
                    } else {
                        gFileNaming = TRUE;
                        gFileNameLetter = 0;
                        nameEntryStart(187, gFileLayout.nameX + (gFilePanels + gFileCursor)->x,
                                      gFileLayout.nameY + (gFilePanels + gFileCursor)->y, 0, &gFileNameLetter,
                                      gFiles[gFileCursor].name, NAME_LENGTH);
                        result = 0;
                    }
                }
                if (result != 0) {
                    transitionBegin(gFadeMenuOut);
                    gMenuDelay = result;
                }
            }
        }
    }
    if (gMenuDelay > 35) {
        if (gCodesOn & CODE_EXTRA_BALLOON) {
            gCodesOn &= ~CODE_EXTRA_BALLOON;
            gCodesKnown &= ~CODE_EXTRA_BALLOON;
            state->balloons[0]++;
        }
        gTwoPlayerAdventure = gMenuControllers == 2;
        if (gTwoPlayerAdventure) {
            sharedTurnReset();
        }
        gMenuControllers = 1;
        gPostRaceTakeName = 1;
        fileSelectFree();
        musicUnlock();
        gameStateSetRacers();
        gTrophyWorld = 0;
        if (state->newGame) {
            if (gIsSecondAdventure) {
                state->cutsceneFlags |= FLAG_SECOND_ADVENTURE;
            }
            cutsceneMenuSetList(assetGet(ASSET_CUTSCENES), 0, gMenuControllers, 0, 0, 0);
            menuOpen(MENU_CUTSCENE);
            return 0;
        } else {
            if (state->cutsceneFlags & FLAG_SECOND_ADVENTURE) {
                gIsSecondAdventure = 1;
            } else {
                gIsSecondAdventure = 0;
            }
            return gMenuControllers;
        }
    } else if (gMenuDelay < -35) {
        fileSelectFree();
        menuOpen(MENU_GAME_SELECT);
        return 0;
    }
    return 0;
}

/* @implements 0x8008E428 us fileSelectFree
   WHAT IT DOES: gives back what the choice of a save file loaded
   HOW: the textures, the panels and the large letters
   WAITS: no
   entry: nothing; exit: nothing */
void fileSelectFree(void) {
    if (gFileNaming) {                  /* (only when the pause menu leaves from there) */
        nameEntryFree();
        gFileNaming = FALSE;
    }
    menuTexturesFree(gFileSelectTextures);
    menuPanelsFree();
    fontFree(2);
}
