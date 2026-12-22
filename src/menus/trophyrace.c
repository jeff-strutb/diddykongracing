/* trophyrace.c: a trophy race: the four tracks of a world one after the other. This is the screen that
 * names the next of them.
 */
#include "menuscreens.h"

#define TROPHY_TRACK(table, round) ((table)[((gTrophyWorld - 1) * 6) + (round)])

extern s32 gTrackVoiceTimer;       /* frames until the track's name is said */

/* @implements 0x80098208 us trophyRaceStart
   WHAT IT DOES: begins the trophy race of the world the player is in
   HOW: the way back is made to lead to where he stands
   WAITS: no
   entry: nothing; exit: gTrophyWorld, gTrophyRound */
void trophyRaceStart(void) {
    GameState *state;

    state = gameStateGet();
    gTrophyWorld = state->world;
    gTrophyRound = 0;
    state->levelReturn->level = state->level;
    state->levelReturn->entrance = 0;
    state->levelReturn->choice = 0;
    gTrophyFromLobby = 1;
    timeTrialSet(0);
}

/* @implements 0x8009826C us trophyRoundInit
   WHAT IT DOES: loads the round's track to show it, with the vehicle it is driven with
   HOW: in the first round all points are cleared; a missing entry becomes level 0
   WAITS: for the ROM
   entry: nothing; exit: the screen's state */
void trophyRoundInit(void) {
    s32 level;
    s32 i;
    GameState *state;
    s8 *table;

    state = gameStateGet();
    table = assetGet(TROPHY_TABLE);
    if (gTrophyRound == 0) {
        for (level = 0; level < MAX_RACERS; level++) {
            state->racers[level].points = 0;
        }
    }
    do {
        level = TROPHY_TRACK(table, gTrophyRound);
        if (level == -1) {
            level++;
            level &= 3;
        }
    } while (level == -1);
    for (i = 0; i < gMenuControllers; i++) {
        gTrackVehicles[i] = levelGetVehicle(level);
    }
    gameSetVehicle(levelGetVehicle(level));
    menuChangeScene(level, -1, 1);
    gMenuDelay = 0;
    gTrackVoiceTimer = 10;
    fontLoad(2);
    musicSetVoiceLimit(24);
    musicPlay(24);
    musicFade(256);
}

/* @implements 0x800983C0 us trophyRoundDraw
   WHAT IT DOES: writes the world, the words trophy race, the round and the track
   HOW: large font, the first two with a shadow
   WAITS: no
   entry: frames passed (not used); exit: gMenuDlist */
void trophyRoundDraw(s32 updateRate) {
    s32 offsetY;
    char *worldName;
    char *trackName;
    s8 *table;

    table = assetGet(TROPHY_TABLE);
    if (osTvType == 0) {
        offsetY = 18;
    } else {
        offsetY = 0;
    }
    worldName = levelGetName(levelGetHub(gTrophyWorld));
    trackName = levelGetName(TROPHY_TRACK(table, gTrophyRound));
    fontSetBackColour(0, 0, 0, 0);
    fontSelect(2);
    fontSetColour(0, 0, 0, 255, 128);
    fontDrawAt(&gMenuDlist, 161, 35, worldName, ALIGN_CENTRE);
    fontDrawAt(&gMenuDlist, 161, 67, gMenuText[TEXT_TROPHY_RACE], ALIGN_CENTRE);
    fontSetColour(255, 255, 255, 0, 255);
    fontDrawAt(&gMenuDlist, 160, 32, worldName, ALIGN_CENTRE);
    fontDrawAt(&gMenuDlist, 160, 64, gMenuText[TEXT_TROPHY_RACE], ALIGN_CENTRE);
    fontDrawAt(&gMenuDlist, 160, offsetY + 176, gMenuText[TEXT_ROUND_ONE + gTrophyRound], ALIGN_CENTRE);
    fontDrawAt(&gMenuDlist, 160, offsetY + 208, trackName, ALIGN_CENTRE);
}

/* @implements 0x8009859C us trophyRoundLoop
   WHAT IT DOES: says the track's name, waits for A or START and starts the round
   HOW: the voice comes after gTrackVoiceTimer
   WAITS: no
   entry: frames passed; exit: 0 to stay, else the number of players */
s32 trophyRoundLoop(s32 updateRate) {
    s8 *table;
    s32 level;

    table = assetGet(TROPHY_TABLE);
    if (gTrackVoiceTimer != 0) {
        gTrackVoiceTimer -= updateRate;
        if (gTrackVoiceTimer <= 0) {
            level = TROPHY_TRACK(table, gTrophyRound);
            if (gLevelNameSounds[level] != -1) {
                soundPlay(gLevelNameSounds[level], NULL);
            }
            gTrackVoiceTimer = 0;
        }
    }
    if (gMenuDelay != 0) {
        gMenuDelay += updateRate;
    }
    if (gMenuDelay < 22) {
        trophyRoundDraw(updateRate);
    }
    if (!gMenuIgnoreInput && gMenuDelay == 0) {
        menuReadControllers();
        if (gMenuButtonsAll[0] & BUTTONS_ACCEPT) {
            transitionBegin(gFadeMenuOut);
            gMenuDelay = 1;
            musicFade(-128);
        }
    }
    if (gMenuDelay > 30) {
        trophyRoundFree();
        gMenuNextLevel = TROPHY_TRACK(table, gTrophyRound);
        gMenuNextLevelSet = 1;
        return gMenuControllers;
    }
    gMenuIgnoreInput = 0;
    return 0;
}

/* @implements 0x80098754 us trophyRoundFree
   WHAT IT DOES: frees the large font of the screen
   HOW: font 2
   WAITS: no
   entry: nothing; exit: nothing */
void trophyRoundFree(void) {
    fontFree(2);
}
