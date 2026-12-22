/* menusystem.c: the menu system itself: its texts, which menu is open, and what each frame calls. */
#include "menucalls.h"

#define ROM_TEXT_TABLE 9
#define ROM_TEXTS 8
#define TEXT_SPACE 4096

GameState *gMenuSaves[4];               /* the three save files, then one to load a pak's into */
extern s32 *gMenuTextTable;             /* how many texts, then where each language's starts */
extern s32 gMenuSkipFade;
extern s32 gMenuFrames;                 /* counts for the blinking text */
extern u16 *gCodeTable;
extern s32 gCodeCount;
extern s32 gMenuUnused;
extern s8 gMenuUnusedByte;
void *gMenuVoices[4];                   /* handles of sounds; defined here, so its words share a lui */
extern s32 gMenuUnusedValue;

/* the screens' own text lists, filled in from gMenuText; defined here, so that a list has one address */
char *gAudioModes[3];
char *gMusicTestText;
MenuLine gAudioLines[7];
char *gMagicCodesLines[4];
MenuElement gPostRaceTimes[8];
MenuElement gPostRaceOrder[11];
MenuElement gPostRaceRecords[9];
char *gOptionsLines[7];
char *gFileEmptyNames[3];
char *gMessagePakMissing[6];
char *gMessagePakCorrupt[6];
char *gMessagePakDamaged[6];
char *gMessagePakFull[5];
char *gMessagePakChanged[7];
char *gMessageGhostsFull[6];
char *gMessagePakTryAgain[6];
char *gMessageRumbleFound[6];
char *gMessageInsertRumble[6];
char *gMessageSecondAdventure[10];
char *gTitleLines[3];
MenuElement gGameSelectTwo[7];
MenuElement gGameSelectThree[9];
char *gGhostMessageBadPak[5];
char *gGhostMessagePakFull[5];
char *gGhostMessageNoPak[5];
char *gGhostMessageCorrupt[6];
char *gGhostMessageInsertPak[4];
char *gGhostMessageInsertRumble[4];
MenuElement gCautionElements[14];

void magicCodesInit(void);
s32 magicCodesLoop(s32 updateRate);
void magicListInit(void);
s32 magicListLoop(s32 updateRate);
void selectInit(void);
s32 selectLoop(s32 updateRate);
void cautionInit(void);
s32 cautionLoop(s32 updateRate);
void gameSelectInit(void);
s32 gameSelectLoop(s32 updateRate);
void fileSelectInit(void);
s32 fileSelectLoop(s32 updateRate);
void trackSelectInit(void);
s32 trackSelectLoop(s32 updateRate);
void trackEntryInit(void);
s32 trackVehicleLoop(s32 updateRate);
void raceTallyInit(void);
s32 raceTallyLoop(s32 updateRate);
void trophyRoundInit(void);
s32 trophyRoundLoop(s32 updateRate);
void trophyRankingsInit(void);
s32 trophyRankingsLoop(s32 updateRate);
void ghostMenuInit(void);
s32 ghostMenuLoop(s32 updateRate);
void cutsceneMenuInit(void);
s32 cutsceneMenuLoop(s32 updateRate);
void creditsInit(void);
s32 creditsLoop(s32 updateRate);

/* @implements 0x8007F900 us menuLoadText
   WHAT IT DOES: reads every text of a language into gMenuText and gives the screens' lists theirs
   HOW: the file starts with an offset for each text, -1 for one the language has not
   WAITS: for the ROM
   entry: the language as menuLanguage gives it: 0 English; exit: gMenuText and the lists */
void menuLoadText(s32 language) {
    s32 i;
    char **texts;
    s32 start;                  /* first the language's place in the table */
    s32 size;

    if (gMenuTextTable == NULL) {
        gMenuTextTable = romLoadFile(ROM_TEXT_TABLE);
    }
    switch (language) {
        default:
            start = 1;
            break;
        case 3:
            start = 4;
            break;
        case 1:
            start = 3;
            break;
        case 2:
            start = 2;
            break;
    }
    size = gMenuTextTable[start + 1];
    start = gMenuTextTable[start];
    size -= start;
    if (gMenuText != NULL) {
        romLoadPart(ROM_TEXTS, gMenuText, start, size);
        for (i = 0; i < gMenuTextTable[0]; i++) {
            if ((s32) gMenuText[i] == -1) {
                gMenuText[i] = NULL;
            } else {
                gMenuText[i] = (char *) ((s32) gMenuText[i] + (s32) gMenuText);
            }
        }
        texts = gMenuText;
        gAudioModes[0] = texts[0];
        gAudioModes[1] = texts[1];
        gAudioModes[2] = texts[2];
        gAudioLines[1].text = texts[3];
        gAudioLines[2].text = texts[4];
        gAudioLines[3].text = texts[5];
        gAudioLines[4].text = texts[6];
        gAudioLines[5].text = texts[6];
        gMusicTestText = texts[7];
        gMagicCodesLines[0] = texts[14];
        gMagicCodesLines[1] = texts[15];
        gMagicCodesLines[2] = texts[16];
        gMagicCodesLines[3] = texts[5];
        gPostRaceTimes[1].content.text = texts[29];
        gPostRaceTimes[2].content.text = texts[30];
        gPostRaceOrder[8].content.text = texts[31];
        gPostRaceOrder[9].content.text = texts[31];
        gPostRaceRecords[0].content.text = texts[32];
        gPostRaceRecords[1].content.text = texts[32];
        gPostRaceRecords[2].content.text = texts[9];
        gPostRaceRecords[5].content.text = texts[10];
        gOptionsLines[0] = texts[34];
        if (gMenuSettings & SETTING_SUBTITLES) {
            gOptionsLines[1] = texts[182];
        } else {
            gOptionsLines[1] = texts[183];
        }
        gOptionsLines[2] = texts[6];
        gOptionsLines[3] = texts[165];
        gOptionsLines[4] = texts[17];
        gOptionsLines[5] = texts[5];
        gFileEmptyNames[0] = texts[72];
        gFileEmptyNames[1] = texts[73];
        gFileEmptyNames[2] = texts[74];
        gMessagePakMissing[0] = texts[90];
        gMessagePakMissing[1] = texts[91];
        gMessagePakMissing[3] = texts[85];
        gMessagePakCorrupt[0] = texts[90];
        gMessagePakCorrupt[1] = texts[93];
        gMessagePakCorrupt[3] = texts[94];
        gMessagePakCorrupt[4] = texts[85];
        gMessagePakDamaged[0] = texts[90];
        gMessagePakDamaged[1] = texts[95];
        gMessagePakDamaged[3] = texts[96];
        gMessagePakDamaged[4] = texts[85];
        gMessagePakFull[0] = texts[90];
        gMessagePakFull[1] = texts[97];
        gMessagePakFull[3] = texts[98];
        gMessagePakChanged[0] = texts[90];
        gMessagePakChanged[1] = texts[99];
        gMessagePakChanged[2] = texts[100];
        gMessagePakChanged[4] = texts[85];
        gMessageGhostsFull[0] = texts[90];
        gMessageGhostsFull[1] = texts[102];
        gMessageGhostsFull[2] = texts[103];
        gMessageGhostsFull[4] = texts[98];
        gMessagePakTryAgain[0] = texts[90];
        gMessagePakTryAgain[1] = texts[184];
        gMessagePakTryAgain[3] = texts[23];
        gMessagePakTryAgain[4] = texts[85];
        gMessageRumbleFound[0] = texts[153];
        gMessageRumbleFound[1] = texts[154];
        gMessageRumbleFound[2] = texts[155];
        gMessageRumbleFound[4] = texts[98];
        gMessageInsertRumble[0] = texts[156];
        gMessageInsertRumble[1] = texts[157];
        gMessageInsertRumble[2] = texts[158];
        gMessageInsertRumble[4] = texts[98];
        gMessageSecondAdventure[0] = texts[104];
        gMessageSecondAdventure[1] = texts[105];
        gMessageSecondAdventure[2] = texts[106];
        gMessageSecondAdventure[3] = texts[107];
        gMessageSecondAdventure[4] = texts[108];
        gMessageSecondAdventure[5] = texts[109];
        gMessageSecondAdventure[7] = texts[98];
        gTitleLines[0] = texts[137];
        gTitleLines[1] = texts[36];
        gGameSelectTwo[0].content.text = texts[76];
        gGameSelectTwo[1].content.text = texts[76];
        gGameSelectTwo[3].content.text = texts[142];
        gGameSelectTwo[5].content.text = texts[144];
        gGameSelectThree[0].content.text = texts[76];
        gGameSelectThree[1].content.text = texts[76];
        gGameSelectThree[3].content.text = texts[142];
        gGameSelectThree[5].content.text = texts[143];
        gGameSelectThree[7].content.text = texts[144];
        gGhostMessageBadPak[0] = texts[69];
        gGhostMessagePakFull[0] = texts[68];
        gGhostMessageNoPak[0] = texts[67];
        gGhostMessageCorrupt[0] = texts[184];
        gGhostMessageCorrupt[4] = NULL;
        gGhostMessageCorrupt[5] = NULL;
        for (i = 0; i < 3; i++) {
            gGhostMessageBadPak[i + 1] = texts[i + 177];
            gGhostMessagePakFull[i + 1] = texts[i + 177];
            gGhostMessageNoPak[i + 1] = texts[i + 177];
            gGhostMessageCorrupt[i + 1] = texts[i + 177];
        }
        i = 0;
        while (gGhostMessageCorrupt[i] != NULL) {
            i++;
        }
        gGhostMessageCorrupt[i] = texts[185];
        gGhostMessageInsertPak[0] = texts[159];
        gGhostMessageInsertPak[1] = texts[160];
        gGhostMessageInsertPak[2] = texts[162];
        gGhostMessageInsertRumble[0] = texts[159];
        gGhostMessageInsertRumble[1] = texts[161];
        gGhostMessageInsertRumble[2] = texts[162];
        gCautionElements[0].content.text = texts[152];
        gCautionElements[1].content.text = texts[152];
        for (i = 0; i < 11; i++) {
            gCautionElements[i + 2].content.text = texts[i + 166];
        }
    }
}

/* @implements 0x80081218 us menuInit
   WHAT IT DOES: once at the start of the program, makes what the menus keep all the time
   HOW: four save states in one allocation, each followed by its level flags and balloon counts
   WAITS: for the ROM
   entry: nothing; exit: gMenuSaves, the English texts, no menu textures */
void menuInit(void) {
    s32 levels;
    s32 worlds;
    s32 i;
    s32 flagsSize;
    s32 j;
    s32 size;
    s32 offset;

    levelGetCounts(&levels, &worlds);
    flagsSize = levels * sizeof(s32);
    size = (flagsSize + worlds * sizeof(s16) + sizeof(GameState) + 3) & ~3;
    gMenuSaves[0] = memAllocSafe(size * 4, 0xFFFFFFFF);
    offset = 0;
    for (i = 0; i < 4; i++) {
        gMenuSaves[i] = (GameState *) ((u8 *) gMenuSaves[0] + offset);
        gMenuSaves[i]->courseFlags = (s32 *) ((u8 *) gMenuSaves[i] + sizeof(GameState));
        gMenuSaves[i]->balloons = (s16 *) ((u8 *) gMenuSaves[i]->courseFlags + flagsSize);
        offset += size;
    }
    gCodeTable = assetGet(65);
    gCodeCount = gCodeTable[0];
    gMenuText = memAllocSafe(TEXT_SPACE, 0xFFFFFFFF);
    menuLoadText(0);
    for (j = 0; j < MENU_TEXTURES; j++) { gMenuTextures[j] = NULL; }
}

/* @implements 0x800813C0 us menuSkipTitleFade
   WHAT IT DOES: makes the next title screen start with the demo instead of the name
   HOW: titleInit reads gMenuSkipFade and clears it
   WAITS: no
   entry: nothing; exit: gMenuSkipFade */
void menuSkipTitleFade(void) {
    gMenuSkipFade = TRUE;
}

/* @implements 0x800813D0 us menuOpen
   WHAT IT DOES: opens a menu
   HOW: clears the state every menu uses, then calls the menu's own start
   WAITS: as the menu does
   entry: the menu's number; exit: gMenuId */
void menuOpen(s32 menu) {
    s32 i;

    gMenuId = menu;
    menuInputStart();
    gMenuIgnoreInput = TRUE;
    gMenuBlink = 0;
    gMenuUnused = 0;
    gMenuUnusedByte = 0;
    for (i = 0; i < 4; i++) { gMenuVoices[i] = NULL; }
    musicStop();
    switch (gMenuId) {
        case MENU_LOGOS:
            logosInit();
            break;
        case MENU_TITLE:
            titleInit();
            break;
        case MENU_OPTIONS:
            optionsInit();
            break;
        case MENU_AUDIO_OPTIONS:
            audioOptionsInit();
            break;
        case MENU_SAVE_OPTIONS:
            saveOptionsInit();
            break;
        case MENU_MAGIC_CODES:
            magicCodesInit();
            break;
        case MENU_MAGIC_CODES_LIST:
            magicListInit();
            break;
        case MENU_CHARACTER_SELECT:
            selectInit();
            break;
        case 19:
            gameSelectInit();
            break;
        case 6:
            fileSelectInit();
            break;
        case 15:
            trackSelectInit();
            break;
        case 5:
            trackEntryInit();
            break;
        case 17:
            raceTallyInit();
            break;
        case 20:
            trophyRoundInit();
            break;
        case 21:
            trophyRankingsInit();
            break;
        case 23:
            cutsceneMenuInit();
            break;
        case 24:
            ghostMenuInit();
            break;
        case 25:
            creditsInit();
            break;
        case MENU_PAK_CHECK:
            pakCheckInit();
            break;
        case 28:
            cautionInit();
            break;
    }
    gMenuUnusedValue = 0xD000;
}

/* @implements 0x800815A4 us menuUpdate
   WHAT IT DOES: runs and draws the open menu for one frame
   HOW: copies the caller's list pointers into globals and back; reads the sticks first
   WAITS: no
   entry: the lists, frames passed; exit: what the menu returned: 0 to stay in the menus. A number
          with no menu returns whatever was on the stack */
s32 menuUpdate(Gfx **dlist, Mtx **mtx, Vertex **vertices, Triangle **triangles, s32 updateRate) {
    s32 result;

    gMenuDlist = *dlist;
    gMenuMtx = *mtx;
    gMenuVertices = *vertices;
    gMenuTriangles = *triangles;
    menuInputUpdate();
    switch (gMenuId) {
        case MENU_LOGOS:
            result = logosLoop(updateRate);
            break;
        case MENU_TITLE:
            result = titleLoop(updateRate);
            break;
        case MENU_OPTIONS:
            result = optionsLoop(updateRate);
            break;
        case MENU_AUDIO_OPTIONS:
            result = audioOptionsLoop(updateRate);
            break;
        case MENU_SAVE_OPTIONS:
            result = saveOptionsLoop(updateRate);
            break;
        case MENU_MAGIC_CODES:
            result = magicCodesLoop(updateRate);
            break;
        case MENU_MAGIC_CODES_LIST:
            result = magicListLoop(updateRate);
            break;
        case MENU_CHARACTER_SELECT:
            result = selectLoop(updateRate);
            break;
        case 6:
            result = fileSelectLoop(updateRate);
            break;
        case 19:
            result = gameSelectLoop(updateRate);
            break;
        case 15:
            result = trackSelectLoop(updateRate);
            break;
        case 5:
            result = trackVehicleLoop(updateRate);
            break;
        case 17:
            result = raceTallyLoop(updateRate);
            break;
        case 20:
            result = trophyRoundLoop(updateRate);
            break;
        case 21:
            result = trophyRankingsLoop(updateRate);
            break;
        case 23:
            result = cutsceneMenuLoop(updateRate);
            break;
        case 24:
            result = ghostMenuLoop(updateRate);
            break;
        case 25:
            result = creditsLoop(updateRate);
            break;
        case MENU_PAK_CHECK:
            result = pakCheckLoop(updateRate);
            break;
        case 28:
            result = cautionLoop(updateRate);
            break;
    }
    *dlist = gMenuDlist;
    *mtx = gMenuMtx;
    *vertices = gMenuVertices;
    *triangles = gMenuTriangles;
    return result;
}

/* @implements 0x800828B8 us menuJoinSaves
   WHAT IT DOES: gives the running game everything the three save files have won together
   HOW: or of their flags
   WAITS: no
   entry: gMenuSaves; exit: the running game's flags, keys, bosses, trophies, scenes */
void menuJoinSaves(void) {
    s32 i;
    s32 j;
    s32 levels;
    GameState *state;

    state = gameStateGet();
    levelGetCounts(&levels, &j);
    for (i = 0; i < levels; i++) {
        state->courseFlags[i] = 0;
        for (j = 0; j < 3; j++) {
            state->courseFlags[i] |= gMenuSaves[j]->courseFlags[i];
        }
    }
    state->trophies = 0;
    state->keys = 0;
    state->bosses = 0;
    state->cutsceneFlags = 0;
    for (i = 0; i < 3; i++) {
        state->trophies |= gMenuSaves[i]->trophies;
        state->keys |= gMenuSaves[i]->keys;
        state->bosses |= gMenuSaves[i]->bosses;
        state->cutsceneFlags |= gMenuSaves[i]->cutsceneFlags;
    }
}

/* @implements 0x800829F8 us menuDrawBlinkingText
   WHAT IT DOES: shows text 151 near the bottom of the screen, 16 frames on and 16 off
   HOW: reads all the texts again each time it draws
   WAITS: for the ROM while it shows
   entry: the display list, frames passed; exit: the list */
void menuDrawBlinkingText(Gfx **dlist, s32 updateRate) {
    s32 y;

    gMenuFrames += updateRate;
    if (gMenuFrames & 0x10) {
        menuLoadText(menuLanguage());
        fontSelect(0);
        fontSetColour(255, 255, 255, 0, 255);
        fontSetBackColour(0, 0, 0, 0);
        y = 208;
        if (osTvType == OS_TV_PAL) {
            y = 234;
        }
        fontDrawAt(dlist, TEXT_CENTRE, y, gMenuText[151], 12);
    }
}
