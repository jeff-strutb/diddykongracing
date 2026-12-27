/* menustate.c: the menus' camera, their input from the sticks, and what the rest of the game asks
 * them: who plays, with what character and vehicle, which level is next, which codes are on.
 */
#include "bigracer.h"
#include "menuscreens.h"
#include "netrace.h"

#define STICK_PUSHED 35                 /* further than this moves the cursor */
#define STICK_REPEAT tickCount(16)      /* ticks after which a held stick moves it again */

#define CODES_IN_ADVENTURE 0x1B400133   /* the codes that count there and with a cutscene's cast */
#define CODES_IN_CHALLENGE 0xFFF0677F   /* and those that count in a challenge */
#define CODE_MIRRORED 4                 /* the tracks turned over, as in the second adventure */

OUTSIDE_RACE s8 gMenuReadsStick = FALSE;  /* a menu or a talk has moved its cursor since the controllers were read */

extern s8 gStickXHeld[4];               /* how long each stick has been pushed the same way */
extern s8 gStickYHeld[4];
extern s8 gStickXLast[4];               /* where it was the tick before */
extern s8 gStickYLast[4];
extern s8 gRacerCharacters[8];
extern s8 gSelectTaken[4];              /* the character of each controller */
extern s8 gSelectJoined[4];
extern s8 gSelectPlayerPlace[8];        /* which player each controller is */
extern s32 gCodesOn;                    /* the magic codes */
extern s32 gCodesKnown;
extern s32 gIsSecondAdventure;
extern s32 gTwoPlayerAdventure;                  /* two players in the adventure */
extern s32 gTrackWorld;
extern s32 gFileCursor;                  /* the save file that is played */
extern s32 gTrackSelectStartOver;
extern s32 gTrackRaces;                  /* how many racers were chosen: 0 to 2 */

/* @implements 0x8009BD5C us menuSetCamera
   WHAT IT DOES: sets the matrices for the models of a menu: seen from (-32, -32, -32), straight on
   HOW: the first camera is changed, used and put back
   WAITS: no
   entry: nothing; exit: gMenuDlist, gMenuMtx */
void menuSetCamera(void) {
    Camera *camera;
    s16 yaw;
    s16 pitch;
    s16 roll;
    f32 x;
    f32 y;
    f32 z;

    cameraSetLayout(0);
    cameraSetActive(0);
    camera = cameraGet();
    yaw = camera->trans.yaw;
    pitch = camera->trans.pitch;
    roll = camera->trans.roll;
    x = camera->trans.x;
    y = camera->trans.y;
    z = camera->trans.z;
    camera->trans.roll = 0;
    camera->trans.pitch = 0;
    camera->trans.yaw = -0x8000;
    camera->trans.x = -32.0f;
    camera->trans.y = -32.0f;
    camera->trans.z = -32.0f;
    mirrorSetLight(0.0f, 0.0f, -1.0f);
    cameraDrawView(&gMenuDlist, &gMenuMtx);
    camera->trans.yaw = yaw;
    camera->trans.pitch = pitch;
    camera->trans.roll = roll;
    camera->trans.x = x;
    camera->trans.y = y;
    camera->trans.z = z;
}

/* @implements 0x8009BE54 us menuNothing
   WHAT IT DOES: nothing
   HOW: an empty function
   WAITS: no
   entry: nothing; exit: nothing */
void menuNothing(void) {
}

/* @implements 0x8009BE5C us menuInputStart
   WHAT IT DOES: forgets the sticks' positions
   HOW: for four controllers
   WAITS: no
   entry: nothing; exit: the sticks' state */
void menuInputStart(void) {
    s32 i;

    for (i = 0; i < 4; i++) {
        gMenuStickX[i] = 0;
        gMenuStickY[i] = 0;
        gStickXHeld[i] = 0;
        gStickYHeld[i] = 0;
        gStickXLast[i] = 0;
        gStickYLast[i] = 0;
    }
}

/* @implements 0x8009BF20 us menuInputUpdate
   WHAT IT DOES: turns the sticks into steps of a cursor
   HOW: a step when a stick passes 35 on its way out; after 16 of the console's frames there it is
        taken as let go, so the next tick gives another step
   WAITS: no
   entry: nothing; exit: gMenuStickX, gMenuStickY */
void menuInputUpdate(void) {
    s32 i;
    s32 x;
    s32 y;

    gMenuReadsStick = TRUE;
    for (i = 0; i < 4; i++) {
        x = joypadStickX(i);
        y = joypadStickY(i);
        gMenuStickX[i] = 0;
        gMenuStickY[i] = 0;
        if (x < -STICK_PUSHED && gStickXLast[i] >= -STICK_PUSHED) {
            gMenuStickX[i] = -1;
            gStickXHeld[i] = 0;
        }
        if (x > STICK_PUSHED && gStickXLast[i] <= STICK_PUSHED) {
            gMenuStickX[i] = 1;
            gStickXHeld[i] = 0;
        }
        if (y < -STICK_PUSHED && gStickYLast[i] >= -STICK_PUSHED) {
            gMenuStickY[i] = -1;
            gStickYHeld[i] = 0;
        }
        if (y > STICK_PUSHED && gStickYLast[i] <= STICK_PUSHED) {
            gMenuStickY[i] = 1;
            gStickYHeld[i] = 0;
        }
        gStickYLast[i] = y;
        if (gStickYLast[i] < -STICK_PUSHED) {
            gStickYHeld[i]++;
        } else if (gStickYLast[i] > STICK_PUSHED) {
            gStickYHeld[i]++;
        } else {
            gStickYHeld[i] = 0;
        }
        if (gStickYHeld[i] >= STICK_REPEAT) {
            gStickYLast[i] = 0;
            gStickYHeld[i] = 0;
        }
        gStickXLast[i] = x;
        if (gStickXLast[i] < -STICK_PUSHED) {
            gStickXHeld[i]++;
        } else if (gStickXLast[i] > STICK_PUSHED) {
            gStickXHeld[i]++;
        } else {
            gStickXHeld[i] = 0;
        }
        if (gStickXHeld[i] >= STICK_REPEAT) {
            gStickXLast[i] = 0;
            gStickXHeld[i] = 0;
        }
    }
}

/* @implements 0x8009C154 us menuControllersReset
   WHAT IT DOES: puts the eight racers back in their first order
   HOW: each is its own number
   WAITS: no
   entry: nothing; exit: gRacerCharacters, gTrackWorld */
void menuControllersReset(void) {
    s32 i;

    gTrackWorld = 1;
    for (i = 0; i < 8; i++) {
        gRacerCharacters[i] = i;
    }
}

/* @implements 0x8009C1A0 us menuSaveSlot
   WHAT IT DOES: answers which save file is played
   HOW: gFileCursor
   WAITS: no
   entry: nothing; exit: its number */
s32 menuSaveSlot(void) {
    return gFileCursor;
}

/* @implements 0x8009C1B0 us menuNextLevel
   WHAT IT DOES: answers which level the game goes to from the menus
   HOW: in the adventure the one of the save file, 0 for a new game; else the one that was chosen
   WAITS: no
   entry: nothing; exit: the level; gMenuNextLevelSet is cleared when it was used */
s32 menuNextLevel(void) {
    GameState *state;

    state = gameStateGet();
    if (gTracksMode == 0 && gMenuNextLevelSet == 0) {
        if (state->newGame) {
            return 0;
        }
        return state->level;
    }
    gMenuNextLevelSet = 0;
    return gMenuNextLevel;
}

/* @implements 0x8009C228 us menuControllerOf
   WHAT IT DOES: answers a racer's entry of gRacerCharacters
   HOW: reads it
   WAITS: no
   entry: the racer; exit: the entry */
s8 menuControllerOf(s32 player) {
    return gRacerCharacters[player];
}

/* @implements 0x8009C23C us menuControllerOf2 (unreached)
   WHAT IT DOES: the same as the function before it
   HOW: reads it
   WAITS: no
   entry: the racer; exit: the entry */
s8 menuControllerOf2(s32 player) {
    return gRacerCharacters[player];
}

/* @implements 0x8009C250 us menuVehicleOf
   WHAT IT DOES: answers which vehicle a player chose
   HOW: reads gTrackVehicles
   WAITS: no
   entry: the player; exit: the vehicle */
s8 menuVehicleOf(s32 player) {
    return gTrackVehicles[player];
}

/* menuRecordVehicle: the vehicle whose records are the first player's: Taj's and Wizpig's are a plane's, whichever
   they chose
   entry: nothing; exit: the vehicle */
s32 menuRecordVehicle(void) {
    return characterVehicle(gRacerCharacters[0], gTrackVehicles[0]);
}

/* @implements 0x8009C264 us menuSetVehicleOf (unreached)
   WHAT IT DOES: chooses a player's vehicle
   HOW: writes gTrackVehicles
   WAITS: no
   entry: the player, the vehicle; exit: nothing */
void menuSetVehicleOf(s32 player, s32 vehicle) {
    gTrackVehicles[player] = vehicle;
}

/* @implements 0x8009C274 us menuCharacters
   WHAT IT DOES: answers where the chosen characters are kept
   HOW: their address
   WAITS: no
   entry: nothing; exit: gSelectTaken */
s8 *menuCharacters(void) {
    return gSelectTaken;
}

/* @implements 0x8009C280 us menuCharacterOf
   WHAT IT DOES: answers which player a controller is
   HOW: gSelectPlayerPlace, when it has joined
   WAITS: no
   entry: the controller; exit: the player, -1 when it does not play */
s32 menuCharacterOf(s32 player) {
    if (player < 0 || player >= 4) {
        return -1;
    }
    if (gSelectJoined[player] == 0) {
        return -1;
    }
    return gSelectPlayerPlace[player];
}

/* @implements 0x8009C2C4 us menuSetTracksMode (unreached)
   WHAT IT DOES: chooses the tracks mode or the adventure
   HOW: writes gTracksMode
   WAITS: no
   entry: 1 for the tracks mode; exit: nothing */
void menuSetTracksMode(s32 on) {
    gTracksMode = on;
}

/* @implements 0x8009C2D0 us menuIsTracksMode
   WHAT IT DOES: answers whether the tracks mode is on
   HOW: gTracksMode
   WAITS: no
   entry: nothing; exit: 1, or 0 in the adventure */
s32 menuIsTracksMode(void) {
    return gTracksMode;
}

/* @implements 0x8009C2E0 us menuUnlockCodes
   WHAT IT DOES: makes magic codes known and turns them on
   HOW: a bit each
   WAITS: no
   entry: the codes; exit: gCodesOn, gCodesKnown */
void menuUnlockCodes(s32 flags) {
    gCodesOn |= flags;
    gCodesKnown |= flags;
}

/* @implements 0x8009C30C us menuActiveCodes
   WHAT IT DOES: answers which magic codes count now
   HOW: some do not in the adventure, others not in a challenge; the second adventure has its tracks
        turned over as by a code
   WAITS: no
   entry: nothing; exit: the codes */
s32 menuActiveCodes(void) {
    s32 codes;

    codes = gCodesOn;
    if (gTracksMode == 0 || timeTrialIsChosen()) {
        codes &= CODES_IN_ADVENTURE;
    }
    if (levelIsRace() == 0) {
        codes &= ~CODE_MIRRORED;
    }
    if (levelGetRaceType(gameStateGet()->level) & RACE_CHALLENGE) {
        codes &= CODES_IN_CHALLENGE;
    }
    if (gIsSecondAdventure && levelIsRace()) {
        codes |= CODE_MIRRORED;
    }
    return codes;
}

/* @implements 0x8009C3C8 us menuPlayerCount
   WHAT IT DOES: answers how many controllers play
   HOW: gMenuControllers
   WAITS: no
   entry: nothing; exit: the number */
s32 menuPlayerCount(void) {
    return gMenuControllers;
}

/* How many share this machine's picture: what is left out of a race for the sake of many views goes by it
   entry: nothing; exit: the players here; 1 in a race over the network */
s32 menuViewerCount(void) {
    return netRaceIsOn() ? 1 : gMenuControllers;
}

/* @implements 0x8009C3D8 us menuRacingPlayerCount
   WHAT IT DOES: answers how many players are in the level that runs
   HOW: two in an adventure of two when it is a race or a challenge, else gMenuControllers
   WAITS: no
   entry: nothing; exit: the number */
s32 menuRacingPlayerCount(void) {
    LevelHeader *header;

    header = levelGetHeader();
    if (gTwoPlayerAdventure && gTracksMode == 0 && (header->raceType == 0 || (header->raceType & RACE_CHALLENGE))) {
        return 2;
    }
    return gMenuControllers;
}

/* @implements 0x8009C440 us menuRacerCount
   WHAT IT DOES: answers how many racers a race of two players has
   HOW: six in the adventure and in a trophy race, else what was chosen
   WAITS: no
   entry: nothing; exit: 2, 4 or 6 */
s32 menuRacerCount(void) {
    if (gTracksMode == 0) {
        return 6;
    }
    if (gTrophyWorld != 0) {
        return 6;
    }
    return (gTrackRaces + 1) << 1;
}

/* @implements 0x8009C490 us menuSaveFiles
   WHAT IT DOES: answers where the save files are kept while the menus run
   HOW: their address
   WAITS: no
   entry: nothing; exit: gMenuSaves */
GameState **menuSaveFiles(void) {
    return gMenuSaves;
}

/* @implements 0x8009C49C us menuKeepTrackChoice (unreached)
   WHAT IT DOES: clears gTrackSelectStartOver
   HOW: writes 0
   WAITS: no
   entry: nothing; exit: nothing */
void menuKeepTrackChoice(void) {
    gTrackSelectStartOver = 0;
}
