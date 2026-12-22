/* netrace.c: a race over the network, as it runs on each player's machine.
 *
 * Every machine runs the whole race by itself, from the same start and with the same inputs, so nothing
 * but the inputs goes over the network. A machine does not wait for the others': its own player's
 * input counts at once, and for the others it takes what they held last. When an input comes in that is
 * not what was taken for it, the race is put back to that tick and run again up to the present
 * (racestate.c), all within the time of one tick. So one's own racer always answers at once, and the
 * others are where they are, give or take the time a packet needs.
 *
 * For that a tick depends on the race's state and on nothing else: not on who plays here, on the window,
 * on what has been drawn or on what sounds. The race is run without a view of its own; to be drawn it is
 * turned into a race of one player, who is the one at this machine (raceTurn). Whatever that and the
 * drawing change in the race's state is put back before the next tick.
 *
 * The race also begins from the same state everywhere: a copy taken when the program started, before any
 * save was read (netRaceKeepStart). The menus' state and the player's own saves are put aside for the time
 * of the race and come back untouched.
 */
#include "netplay.h"
#include "level.h"
#include "audio.h"
#include <stdlib.h>

#define WINDOW 12                       /* ticks the race may be ahead of the last known input */
#define SAVES (WINDOW + 4)
#define KEPT 256                        /* ticks inputs are remembered for */
#define TELLS 64
#define TELL_SHIFT 15                   /* ticks a thing that is told may move by and stay the same */
#define NONE -1
#define WAIT_SHOWN 20                   /* frames it stands still before it says why */
#define AFTER_RACE 240                  /* ticks the race is still shown when it is decided */
#define HUD_AWAY 320                    /* racehud.c's way in */
#define HUD_SPEED 13
#define SMOOTH 0.86f                    /* of a jump of another racer's, so much is left a tick later */
#define SMOOTH_MOST 250.0f              /* one farther than that is shown at once */

typedef struct Told {
    s32 kind;
    s32 value;
    s32 tick;
} Told;

typedef struct Drawn {                  /* where a racer was shown, and what is left of his last jump */
    s32 on;
    f32 x;
    f32 y;
    f32 z;
    f32 offX;
    f32 offY;
    f32 offZ;
} Drawn;

static RaceState sStart;                /* the program's, before anything was loaded */
static RaceState sAside;                /* the menus', while the race runs */
static RaceState sSaves[SAVES];
static NetRaceSetup sSetup;
static NetRaceResult sResult;
static s32 sOn;
static s32 sTicking;
static s32 sAgain;
static s32 sShowing;
static s32 sRunning;                    /* the players are all there, the ticks run */
static s32 sTick;                       /* the next tick to be run */
static s32 sRunTick;                    /* the one that runs, or that is shown */
static s32 sWrong;                      /* the first tick that was run with a wrong input; NONE */
static s32 sOver;
static s32 sHeld;                      /* frames the race has stood still for another's input */
static NetInput sInputs[KEPT][NET_PLAYERS];     /* those that are known */
static NetInput sUsed[KEPT][NET_PLAYERS];       /* those a tick was run with */
static u32 sHashes[KEPT];               /* of the state before each tick */
static s32 sHashTicks[KEPT];
static s32 sKnown[NET_PLAYERS];         /* the first tick whose input is not known */
static s32 sLost[NET_PLAYERS];          /* the tick a player is gone from; NONE */
static Told sTold[TELLS];
static s32 sToldNext;
static Drawn sDrawn[MAX_RACERS];
static s32 sSelfTest;                   /* DKR_NETCHECK: ticks that are run again each tick, to see that nothing differs */

IN_RACE static s32 sHudAway = HUD_AWAY; /* the race's display comes in: here only counted, for the start waits for it */
IN_RACE static s32 sHudBounce = 0;
IN_RACE static s32 sHudBounces = 0;
IN_RACE static s32 sHudInPlace = 0;
IN_RACE static s32 sEndTick = -1;       /* the tick the race was decided in */

extern s32 gMenuControllers;
extern s32 gViewportLayout;
extern Camera gCameras[8];
extern Object **gRacers;
extern Object **gRacersByIndex;
extern s32 gRacerCount;
extern Gfx *gGfx;
extern Mtx *gMtx;
extern Vertex *gVertices;
extern Triangle *gTriangles;
extern s8 gAfterRace;
extern s16 gExitTimer;
extern s32 gGameMode;
extern s32 gNextEntrance;
extern s32 gNextCutscene;
extern s8 gRacerCharacters[8];
extern s32 gTrackRaces;

/* ---- what the rest of the game asks ---- */

s32 netRaceIsOn(void) {
    return sOn;
}

s32 netRaceIsTicking(void) {
    return sTicking;
}

s32 netRaceIsAgain(void) {
    return sAgain;
}

s32 netRaceIsShowing(void) {
    return sShowing;
}

s32 netRaceLocal(void) {
    return sOn ? sSetup.local : 0;
}

/* Each player has the whole screen, and the race is as fine as one player's
   entry: the players less one; exit: the views less one */
s32 netRaceViews(s32 layout) {
    return sOn ? 0 : layout;
}

s32 netRaceTick(void) {
    return sRunTick;
}

/* whom the race waits for, when it has stood still for some time; -1: nobody */
s32 netRaceWaitsFor(void) {
    s32 i;

    for (i = 0; sHeld > WAIT_SHOWN && i < sSetup.players; i++) {
        if (i != sSetup.local && sLost[i] == NONE && sKnown[i] <= sTick - WINDOW) {
            return i;
        }
    }
    return NONE;
}

s32 netRaceIsRunning(void) {
    return sRunning;
}

s32 netRaceIsOver(void) {
    return sOver;
}

const NetRaceResult *netRaceGetResult(void) {
    return &sResult;
}

s32 netRaceHudIsInPlace(void) {
    return sHudInPlace;
}

/* netRaceTells
   WHAT IT DOES: whether something a tick tells the player is to be told now
   HOW: a tick that is run again tells only what was not told about then already
   entry: a TELLS_ kind, a number that says what; exit: 1 or 0. Always 1 outside of such a tick */
s32 netRaceTells(s32 kind, s32 value) {
    s32 apart;
    s32 i;

    if (!sTicking) {
        return TRUE;
    }
    if (sAgain) {
        for (i = 0; i < TELLS; i++) {
            apart = sTold[i].tick - sRunTick;
            if (sTold[i].kind == kind && sTold[i].value == value && apart <= TELL_SHIFT && apart >= -TELL_SHIFT) {
                return FALSE;
            }
        }
    }
    sTold[sToldNext].kind = kind;
    sTold[sToldNext].value = value;
    sTold[sToldNext].tick = sRunTick;
    sToldNext = (sToldNext + 1) % TELLS;
    return TRUE;
}

/* ---- the inputs ---- */

/* netRaceTakeInput
   WHAT IT DOES: a player's input for a tick has come
   HOW: only the next one that is missing is taken. When the tick was run with another, it is run again
   entry: the player, the tick, the input; exit: sInputs, sWrong */
void netRaceTakeInput(s32 player, s32 tick, NetInput input) {
    const NetInput *used;

    if (player < 0 || player >= sSetup.players || tick != sKnown[player] || tick >= sTick + KEPT / 2 ||
        (sLost[player] != NONE && tick >= sLost[player])) {
        return;
    }
    sInputs[tick % KEPT][player] = input;
    sKnown[player] = tick + 1;
    if (tick < sTick) {
        used = &sUsed[tick % KEPT][player];
        if ((used->buttons != input.buttons || used->x != input.x || used->y != input.y) &&
            (sWrong == NONE || tick < sWrong)) {
            sWrong = tick;
        }
    }
}

/* netRaceLoses
   WHAT IT DOES: a player is gone: from a tick on that all agree on the computer drives for him
   entry: the player, the tick: not before the first one whose input is not known here; exit: sLost */
void netRaceLoses(s32 player, s32 tick) {
    if (player < 0 || player >= sSetup.players || sLost[player] != NONE || tick < sKnown[player]) {
        return;
    }
    sLost[player] = tick;
    if (tick < sTick && (sWrong == NONE || tick < sWrong)) {
        sWrong = tick;
    }
}

/* the first tick a player's input is not known for */
s32 netRaceKnown(s32 player) {
    return sKnown[player];
}

/* the tick a player is gone from; -1: he is there */
s32 netRaceLostAt(s32 player) {
    return sLost[player];
}

/* the next tick to be run */
s32 netRaceNextTick(void) {
    return sTick;
}

/* an input that is known; exit: 1 when it is */
s32 netRaceGetInput(s32 player, s32 tick, NetInput *input) {
    if (tick < 0 || tick >= sKnown[player] || tick < sKnown[player] - KEPT / 2) {
        memset(input, 0, sizeof(*input));
        return FALSE;
    }
    *input = sInputs[tick % KEPT][player];
    return TRUE;
}

/* the first tick that is not certain yet: all before it were run with the inputs as they are */
s32 netRaceCertain(void) {
    s32 certain;
    s32 known;
    s32 i;

    certain = sTick;
    for (i = 0; i < sSetup.players; i++) {
        known = sLost[i] != NONE && sKnown[i] >= sLost[i] ? sTick : sKnown[i];
        if (known < certain) {
            certain = known;
        }
    }
    return certain;
}

/* the state before a tick, as a number to compare with the others'; exit: 0 when it is not certain, or
   not remembered */
s32 netRaceHashAt(s32 tick, u32 *hash) {
    if (tick < 0 || tick > netRaceCertain() || sWrong != NONE || sHashTicks[tick % KEPT] != tick) {
        return FALSE;
    }
    *hash = sHashes[tick % KEPT];
    return TRUE;
}

static NetInput inputOf(s32 player, s32 tick) {
    static const NetInput none;

    if (sLost[player] != NONE && tick >= sLost[player]) {
        return none;
    }
    if (tick < sKnown[player]) {
        return sInputs[tick % KEPT][player];
    }
    if (sKnown[player] > 0) {
        return sInputs[(sKnown[player] - 1) % KEPT][player];
    }
    return none;
}

/* ---- a tick ---- */

/* The race's display slides in and bounces before the start's count goes on (hudDrawView) */
static void hudTick(void) {
    if (sHudInPlace || cameraInCutscene()) {
        return;
    }
    if (sHudAway > 0) {
        sHudAway -= HUD_SPEED;
        return;
    }
    sHudBounce += 1 << 11;
    if (sHudBounce >= 0x8000) {
        sHudBounce = 0;
        if (++sHudBounces == 4) {
            sHudInPlace = 1;
        }
    }
}

/* raceTick
   WHAT IT DOES: runs one tick of the race
   HOW: everything of raceUpdate that is not drawing. Pausing and leaving are no part of it
   entry: the tick; exit: the race one tick on */
static void raceTick(s32 tick) {
    NetInput input;
    Racer *racer;
    s32 i;
    s32 j;

    sRunTick = tick;
    sTicking = TRUE;
    gTickWhole = (tick & 1) == 0;
    for (i = 0; i < NET_PLAYERS; i++) {
        memset(&input, 0, sizeof(input));
        if (i < sSetup.players) {
            input = inputOf(i, tick);
            sUsed[tick % KEPT][i] = input;
        }
        joypadSet(i, input.buttons, input.x, input.y);
        if (i < sSetup.players && sLost[i] != NONE && tick >= sLost[i]) {
            for (j = 0; j < gRacerCount; j++) {
                racer = gRacers[j]->data.racer;
                if (racer->racerIndex == i) {
                    racer->playerIndex = NONE;
                }
            }
        }
    }
    objectsTick(1);
    objectsFlushFreed();
    nodesInit();
    trackAdvance(NET_PLAYERS, 1);
    hudTick();
    netSoundsTick();
    gExitTimer = 0;
    if (sEndTick < 0 && gAfterRace) {
        sEndTick = tick;
    }
    memTickFreesRace();
    cameraEndCutscene();
    sTicking = FALSE;
}

/* ---- the copies ---- */

/* the copy of a tick; NULL: there is none */
static RaceState *saveOf(s32 tick) {
    s32 i;

    for (i = 0; i < SAVES; i++) {
        if (sSaves[i].tick == tick) {
            return &sSaves[i];
        }
    }
    return NULL;
}

/* raceSave
   WHAT IT DOES: takes a copy of the race as it is before a tick
   HOW: in the place of the oldest one, but never of the newest that is certain: an input that is still to
   come can put the race back that far, and between that copy and the present there may be no other. Those
   that are needed are at most that one and one for each tick of the window
   entry: the tick; exit: sSaves, its number for the comparison */
static void raceSave(s32 tick) {
    RaceState *save;
    s32 certain;
    s32 keep;
    s32 i;

    save = saveOf(tick);
    if (save == NULL) {
        certain = netRaceCertain();
        keep = NONE;
        for (i = 0; i < SAVES; i++) {
            if (sSaves[i].tick <= certain && sSaves[i].tick > keep) {
                keep = sSaves[i].tick;
            }
        }
        for (i = 0; i < SAVES; i++) {
            if ((sSaves[i].tick == NONE || sSaves[i].tick != keep) && (save == NULL || sSaves[i].tick < save->tick)) {
                save = &sSaves[i];
            }
        }
    }
    raceStateSave(save);
    save->tick = tick;
    sHashes[tick % KEPT] = raceStateHash();
    sHashTicks[tick % KEPT] = tick;
}

/* the race as it was before a tick, or before the last one that there is a copy of; exit: that tick */
static s32 raceBack(s32 tick) {
    RaceState *save;
    s32 i;

    save = NULL;
    for (i = 0; i < SAVES; i++) {
        if (sSaves[i].tick != NONE && sSaves[i].tick <= tick && (save == NULL || sSaves[i].tick > save->tick)) {
            save = &sSaves[i];
        }
    }
    if (save == NULL) {
        fprintf(stderr, "dkr: no copy of the race left to go back to\n");
        abort();
    }
    raceStateRestore(save);
    return save->tick;
}

/* raceRunAgain
   WHAT IT DOES: runs the race again from a tick up to the present
   HOW: the copies after that tick are of a race that did not happen; new ones are taken where the inputs
   stop being certain, for nothing goes back beyond that, and of the present
   entry: the tick; exit: the present */
static void raceRunAgain(s32 from) {
    s32 certain;
    s32 tick;

    certain = netRaceCertain();
    from = raceBack(from);
    for (tick = 0; tick < SAVES; tick++) {
        if (sSaves[tick].tick > from) {
            sSaves[tick].tick = NONE;
        }
    }
    sAgain = TRUE;
    for (tick = from; tick < sTick; tick++) {
        if (tick != from) {
            if (tick == certain) {
                raceSave(tick);
            } else {
                sHashes[tick % KEPT] = raceStateHash();
                sHashTicks[tick % KEPT] = tick;
            }
        }
        raceTick(tick);
    }
    sAgain = FALSE;
    raceSave(sTick);
}

/* ---- what is drawn ---- */

/* raceSmooth
   WHAT IT DOES: lets the other racers glide where a corrected input has moved them
   HOW: what a racer jumped by against where he would have come by himself is taken off again and dies away
   in a few ticks. Only the picture is moved
   entry: whether the race was run again before this tick; exit: the racers' places, until the race is put back */
static void raceSmooth(void) {
    Object *obj;
    Racer *racer;
    Drawn *drawn;
    f32 dx;
    f32 dy;
    f32 dz;
    s32 i;

    for (i = 0; i < gRacerCount; i++) {
        obj = gRacers[i];
        racer = obj->data.racer;
        if (racer->racerIndex < 0 || racer->racerIndex >= MAX_RACERS) {
            continue;
        }
        drawn = &sDrawn[racer->racerIndex];
        if (!drawn->on || racer->racerIndex == sSetup.local) {
            drawn->offX = 0.0f;
            drawn->offY = 0.0f;
            drawn->offZ = 0.0f;
            drawn->on = TRUE;
        }
        dx = drawn->offX * SMOOTH;
        dy = drawn->offY * SMOOTH;
        dz = drawn->offZ * SMOOTH;
        if (dx * dx + dy * dy + dz * dz < 0.01f) {
            dx = 0.0f;
            dy = 0.0f;
            dz = 0.0f;
        }
        drawn->offX = dx;
        drawn->offY = dy;
        drawn->offZ = dz;
        obj->trans.x += dx;
        obj->trans.y += dy;
        obj->trans.z += dz;
    }
}

/* Where the racers are before the race is run again, and after: the difference is the jump to be smoothed
   entry: 0 before, 1 after; exit: sDrawn */
static void raceMeasure(s32 after) {
    Object *obj;
    Racer *racer;
    Drawn *drawn;
    f32 dx;
    f32 dy;
    f32 dz;
    s32 i;

    for (i = 0; i < gRacerCount; i++) {
        obj = gRacers[i];
        racer = obj->data.racer;
        if (racer->racerIndex < 0 || racer->racerIndex >= MAX_RACERS) {
            continue;
        }
        drawn = &sDrawn[racer->racerIndex];
        if (!after) {
            drawn->x = obj->trans.x;
            drawn->y = obj->trans.y;
            drawn->z = obj->trans.z;
            continue;
        }
        dx = drawn->offX + drawn->x - obj->trans.x;
        dy = drawn->offY + drawn->y - obj->trans.y;
        dz = drawn->offZ + drawn->z - obj->trans.z;
        if (dx * dx + dy * dy + dz * dz > SMOOTH_MOST * SMOOTH_MOST) {
            dx = 0.0f;
            dy = 0.0f;
            dz = 0.0f;
        }
        drawn->offX = dx;
        drawn->offY = dy;
        drawn->offZ = dz;
    }
}

/* raceTurn
   WHAT IT DOES: makes the race that of one player: the one at this machine
   HOW: he becomes player 0, with his camera, buttons, fog and place at the start, and all others are the
   computer's. For drawing alone: the next tick begins with the race put back
   entry: nothing; exit: the race's state */
static void raceTurn(void) {
    GameState *state;
    RacerSetup place;
    Racer *racer;
    Object *own;
    s32 local;
    s32 i;
    s32 j;

    local = sSetup.local;
    state = gameStateGet();
    if (local != 0) {
        gCameras[0] = gCameras[local];
        gCameras[4] = gCameras[4 + local];
        place = state->racers[0];
        state->racers[0] = state->racers[local];
        state->racers[local] = place;
        joypadTurn(local);
        fogTurn(local);
    }
    own = NULL;
    for (i = 0; i < gRacerCount; i++) {
        racer = gRacers[i]->data.racer;
        if (racer->racerIndex == local) {
            racer->playerIndex = 0;
        } else {
            racer->playerIndex = NONE;
        }
    }
    for (i = 0; i < gRacerCount; i++) {
        if (gRacersByIndex[i]->data.racer->racerIndex == local) {
            own = gRacersByIndex[i];
            for (j = i; j > 0; j--) {
                gRacersByIndex[j] = gRacersByIndex[j - 1];
            }
            gRacersByIndex[0] = own;
            break;
        }
    }
    gMenuControllers = 1;
    gViewportLayout = 0;
    cameraSetLayout(0);
    cameraSetActive(0);
}

/* ---- the race's beginning and end ---- */

/* netRaceKeepStart
   WHAT IT DOES: takes the copy every race over the network begins from
   HOW: called once, when the game is set up and nothing of the player's has been read
   entry: nothing; exit: sStart */
void netRaceKeepStart(void) {
    raceStateSave(&sStart);
}

/* netRaceBegin
   WHAT IT DOES: sets a race up, the same on every machine, and loads it
   HOW: the menus' state is put aside, without a sound that knows of it. The ticks begin with netRaceStart,
   when all are ready; until then the race is shown as it stands
   entry: the race; exit: sOn */
void netRaceBegin(const NetRaceSetup *setup) {
    s32 i;

    sSetup = *setup;
    memset(&sResult, 0, sizeof(sResult));
    soundStopEvery();
    musicStop();
    raceStateSave(&sAside);
    raceStateLetGo();
    raceStateRestore(&sStart);
    sOn = TRUE;
    sTicking = TRUE;
    sAgain = FALSE;
    sShowing = FALSE;
    sRunning = FALSE;
    sTick = 0;
    sRunTick = 0;
    sWrong = NONE;
    sOver = FALSE;
    sHeld = 0;
    memset(sInputs, 0, sizeof(sInputs));
    memset(sUsed, 0, sizeof(sUsed));
    memset(sDrawn, 0, sizeof(sDrawn));
    memset(sTold, 0xFF, sizeof(sTold));
    for (i = 0; i < KEPT; i++) {
        sHashTicks[i] = NONE;
    }
    for (i = 0; i < SAVES; i++) {
        sSaves[i].tick = NONE;
    }
    for (i = 0; i < NET_PLAYERS; i++) {
        sKnown[i] = 0;
        sLost[i] = NONE;
    }
    sSelfTest = getenv("DKR_NETCHECK") != NULL ? atoi(getenv("DKR_NETCHECK")) : 0;
    randomSetSeed(setup->seed);
    gTickWhole = 1;
    gameStateReset();
    gGameMode = 0;
    gNextEntrance = 0;
    gNextCutscene = NONE;
    gMenuControllers = setup->players;
    menuSetTracksMode(TRUE);
    gTrackRaces = setup->computers ? 3 : 0;     /* (menuRacerCount) */
    for (i = 0; i < MAX_RACERS; i++) {
        gRacerCharacters[i] = setup->characters[i];
    }
    for (i = 0; i < NET_PLAYERS; i++) {
        menuSetVehicleOf(i, setup->vehicles[i]);
    }
    gameSetVehicle(setup->vehicles[0]);
    gameStateSetRacers();
    gameStateGet()->newGame = FALSE;
    netOverlayStart();
    gameStartLevel(setup->players, setup->level, setup->vehicles[0]);
    sTicking = FALSE;
    raceSave(0);
}

/* The number of racers of a race over the network: the players, and the computer's in the places left */
s32 netRaceRacers(void) {
    return sSetup.computers ? MAX_RACERS : sSetup.players;
}

/* All are ready: the ticks begin */
void netRaceStart(void) {
    sRunning = TRUE;
}

static s32 racerTotalTime(const Racer *racer) {
    s32 total;
    s32 i;

    total = 0;
    for (i = 0; i < levelGetHeader()->laps && i < 6; i++) {
        total += racer->lapTimes[i];
    }
    return total;
}

/* how each came in, from the race's state */
static void raceTakeResult(void) {
    Racer *racer;
    s32 count;
    s32 i;
    s32 j;

    sResult.racers = gRacerCount;
    sResult.finished = TRUE;
    for (i = 0; i < gRacerCount; i++) {
        racer = racersGetByPlace(&count)[i]->data.racer;
        j = racer->racerIndex;
        if (j >= 0 && j < MAX_RACERS) {
            sResult.places[j] = racer->finished && racer->finishPlace > 0 ? racer->finishPlace : i + 1;   /* (an arena keeps no order) */
            sResult.characters[j] = racer->characterId;
            sResult.times[j] = racer->finished ? racerTotalTime(racer) : 0;
        }
    }
}

/* netRaceEnd
   WHAT IT DOES: takes the race down and brings the menus' state back
   HOW: what lies outside of the race's memory is freed the usual way, the rest goes with the state
   entry: nothing; exit: the program as it was before netRaceBegin; the result is kept */
void netRaceEnd(void) {
    s32 i;

    if (!sOn) {
        return;
    }
    raceBack(sTick);
    netSoundsStop();
    linesHeardStop();
    soundStopEvery();
    musicStop();
    sTicking = TRUE;
    gameFreeLevel();
    sTicking = FALSE;
    vehicleSoundsFreeAll();
    raceStateLetGo();
    sOn = FALSE;
    sShowing = FALSE;
    raceStateRestore(&sAside);
    raceStateFree(&sAside);
    for (i = 0; i < SAVES; i++) {
        raceStateFree(&sSaves[i]);
        sSaves[i].tick = NONE;
    }
    memFreeShown();
}

/* ---- a frame ---- */

/* Runs the last ticks again with nothing changed: what comes out must be what was there */
static void raceCheck(void) {
    static RaceState now;
    s32 from;
    s32 tick;

    if (sTick < sSelfTest) {
        return;
    }
    raceStateSave(&now);
    from = raceBack(sTick - sSelfTest);
    sAgain = TRUE;
    for (tick = from; tick < sTick; tick++) {
        raceTick(tick);
    }
    sAgain = FALSE;
    if (raceStateCompare(&now, "run again") != 0) {
        fprintf(stderr, "dkr: at tick %d\n", sTick);
        exit(3);
    }
}

/* netRaceFrame
   WHAT IT DOES: a sixtieth of a second of the race, in the place of raceUpdate
   HOW: puts back what drawing changed, takes the inputs that came, runs the race again where they were
   not as foreseen, runs the present tick with the player's own input at once, and draws
   entry: joypadRead was called; exit: the display list; 1: the race is over and to be left */
s32 netRaceFrame(void) {
    NetInput own;
    NetInput now;
    s32 due;
    s32 ticks;

    joypadRaw(0, &own.buttons, &own.x, &own.y);
    netOverlayTick(own);
    netGamePoll();
    if (!sOn) {
        return TRUE;                    /* (given up by the others) */
    }
    if (sWrong != NONE && sWrong < sTick) {
        raceBack(sTick);
        raceMeasure(FALSE);
        raceRunAgain(sWrong);
        raceMeasure(TRUE);
    } else {
        raceBack(sTick);
    }
    sWrong = NONE;
    due = sRunning ? netGameTicks(sTick) : 0;
    for (ticks = 0; ticks < due && sTick - netRaceCertain() < WINDOW; ticks++) {
        now = netGameOwnInput(sTick, own);
        netRaceTakeInput(sSetup.local, sTick, now);
        raceTick(sTick);
        sTick++;
        raceSave(sTick);
        if (sSelfTest > 0) {
            raceCheck();
        }
    }
    sHeld = sRunning && ticks == 0 ? sHeld + 1 : 0;
    netGameSend();
    if (sEndTick >= 0 && !sOver && netRaceCertain() > sEndTick + AFTER_RACE) {
        raceTakeResult();
        sOver = TRUE;
    }
    sShowing = TRUE;
    raceTurn();
    raceSmooth();
    if (ticks != 0) {
        netSoundsShow();
    }
    trackDraw(&gGfx, &gMtx, &gVertices, &gTriangles, ticks);
    textboxUpdate(ticks);
    rcpStartDrawing(&gGfx);
    viewDrawBars(&gGfx);
    hudDrawAll(&gGfx, &gMtx, &gVertices, ticks);
    viewDrawWideBars(&gGfx);
    netOverlayDraw(&gGfx, &gMtx, &gVertices);
    return sOver;
}

/* The frame's drawing is done, also what lies over the race */
void netRaceShown(void) {
    sShowing = FALSE;
}
