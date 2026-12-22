/* netplay.h: what the files of src/net share: a race's state as a copy (racestate.c), the race that is
 * run ahead and run again (netrace.c), its sounds (netsound.c) and the players' connection (netgame.c).
 */
#ifndef NETPLAY_H
#define NETPLAY_H

#include "game.h"
#include "gamestate.h"
#include "netrace.h"

#include "netgame.h"

/* A copy of everything a race is made of */
typedef struct RaceState {
    u8 *bytes;
    size_t room;
    size_t stretch;             /* of the race's memory, bytes in the copy */
    s32 tick;                   /* the tick it is the state before; -1: there is none in it */
} RaceState;

void raceStateSave(RaceState *to);
void raceStateRestore(const RaceState *from);
void raceStateFree(RaceState *state);
void raceStateLetGo(void);
s32 raceStateCompare(const RaceState *with, const char *why);
u32 raceStateHash(void);

/* What a player holds in one tick */
typedef struct NetInput {
    u16 buttons;
    s8 x;
    s8 y;
} NetInput;

/* What every machine sets the race up from */
typedef struct NetRaceSetup {
    s32 players;
    s32 local;                  /* who of them plays here */
    s32 level;
    s32 computers;              /* the places that are left are taken by the computer's racers */
    u32 seed;
    u8 characters[MAX_RACERS];
    u8 vehicles[NET_PLAYERS];
} NetRaceSetup;

/* How each came in */
typedef struct NetRaceResult {
    s32 racers;
    s32 finished;               /* the race was run to its end */
    s8 places[MAX_RACERS];      /* by racer, from 1; the players come first */
    s8 characters[MAX_RACERS];
    s32 times[MAX_RACERS];      /* in sixtieths of a second; 0: not come in */
} NetRaceResult;

void netRaceBegin(const NetRaceSetup *setup);
void netRaceEnd(void);
void netRaceStart(void);
void netRaceTakeInput(s32 player, s32 tick, NetInput input);
void netRaceLoses(s32 player, s32 tick);
s32 netRaceKnown(s32 player);
s32 netRaceTick(void);
s32 netRaceNextTick(void);
s32 netRaceCertain(void);
s32 netRaceLostAt(s32 player);
s32 netRaceHashAt(s32 tick, u32 *hash);
s32 netRaceIsOver(void);
const NetRaceResult *netRaceGetResult(void);
s32 netRaceGetInput(s32 player, s32 tick, NetInput *input);

/* netgame.c, for netrace.c */
void netGamePoll(void);
s32 netGameTicks(s32 tick);
NetInput netGameOwnInput(s32 tick, NetInput held);
void netGameSend(void);

/* netsound.c, for netrace.c */
void netSoundsTick(void);
void netSoundsShow(void);
void netSoundsStop(void);

#endif
