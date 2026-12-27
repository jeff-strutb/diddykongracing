/* nettest.c: races over the network without one, for finding faults: the other players are made up, their
 * inputs come late, and the race must come out the same (DKR_NETTEST, DKR_NETAUTO, DKR_NETHASH). And games
 * with one, that open and join each other by themselves (DKR_NETPLAY). */
#include "netplay.h"
#include "racepath.h"
#include "menuscreens.h"
#include "racers.h"
#include "menuselect.h"
#include <stdlib.h>

#define TEST_LAG 512

static s32 sTest;                       /* such a race runs */
static s32 sTestLag;                    /* ticks until an input of theirs arrives */
static s32 sTestFrame;
static s32 sTestLocal;
static s32 sTestPlayers;

static u32 testNoise(u32 x) {
    x ^= x >> 16;
    x *= 0x45D9F3Bu;
    x ^= x >> 16;
    x *= 0x45D9F3Bu;
    return x ^ x >> 16;
}

/* what a made up player holds: he drives, steers this way and that, uses his items and hops */
static NetInput testInput(s32 player, s32 tick) {
    NetInput input;
    u32 noise;

    noise = testNoise((tick / 9) * 4 + player + 77);
    input.buttons = 0x8000;
    if (noise % 11 == 0) {
        input.buttons |= 0x2000;
    }
    if (noise % 7 == 0) {
        input.buttons |= 0x0010;
    }
    if (noise % 23 == 0) {
        input.buttons = 0x4000;
    }
    if (noise % 41 == 0) {
        input.buttons |= 0x0008;
    }
    input.x = (s8) ((noise >> 8) % 121) - 60;
    input.y = (s8) ((noise >> 16) % 61) - 30;
    return input;
}

/* DKR_NETAUTO=1: the player here is driven too, for races that nobody plays: towards the next checkpoint */
s32 netAutoInput(s32 tick, NetInput *out) {
    NetInput input;
    Checkpoint *checkpoint;
    Object **racers;
    Object *obj;
    Racer *racer;
    s32 turn;
    s32 count;
    s32 i;

    if (getenv("DKR_NETAUTO") == NULL) {
        return FALSE;
    }
    memset(&input, 0, sizeof(input));
    racers = racersGet(&count);
    for (i = 0; i < count; i++) {
        obj = racers[i];
        racer = obj->data.racer;
        if (racer->racerIndex == netRaceLocal() && checkpointCount() != 0) {
            checkpoint = checkpointGet(racer->nextCheckpoint, racer->onBranch);
            turn = (s16) (mathAtan2f(obj->trans.x - checkpoint->obj->trans.x, obj->trans.z - checkpoint->obj->trans.z) -
                          racer->heading);
            turn = -turn / 80;
            input.x = turn > 70 ? 70 : turn < -70 ? -70 : turn;
            input.buttons = racer->forwardSpeed > -1.0f && tick % 600 > 520 ? 0x4000 : 0x8000;
            if (tick % 300 < 3) {
                input.buttons |= 0x2000;
            }
            if (racer->vehicle != 0) {
                turn = (checkpoint->obj->trans.y - obj->trans.y) / 4;
                input.y = turn > 50 ? -50 : turn < -50 ? 50 : -turn;
            }
        }
    }
    *out = input;
    return TRUE;
}

/* DKR_NETTEST=level,players,local[,lag[,computers[,vehicle]]]: such a race in the place of the company
   screens. FALSE without it */
s32 netTestStart(void) {
    const char *test;
    NetRaceSetup setup;
    s32 vehicle;
    s32 i;

    test = getenv("DKR_NETTEST");
    memset(&setup, 0, sizeof(setup));
    setup.computers = 1;
    vehicle = -1;
    if (test == NULL || sscanf(test, "%d,%d,%d,%d,%d,%d", &setup.level, &setup.players, &setup.local, &sTestLag,
                               &setup.computers, &vehicle) < 3) {
        return FALSE;
    }
    if (vehicle < 0) {
        vehicle = levelGetVehicle(setup.level);
    }
    setup.seed = 0x5EED1234;
    for (i = 0; i < MAX_RACERS; i++) {
        setup.characters[i] = gRacerCharacters[i];
    }
    for (i = 0; i < NET_PLAYERS; i++) {
        setup.vehicles[i] = vehicle;
    }
    sTest = TRUE;
    sTestFrame = 0;
    sTestLocal = setup.local;
    sTestPlayers = setup.players;
    netRaceBegin(&setup);
    netRaceStart();
    return TRUE;
}

/* the inputs that have arrived by now: each tick's a while after it, now and then one much later */
void netTestPoll(void) {
    s32 player;
    s32 tick;
    s32 lag;

    sTestFrame++;
    for (player = 0; player < sTestPlayers; player++) {
        if (player == sTestLocal) {
            continue;
        }
        for (;;) {
            tick = netRaceKnown(player);
            lag = sTestLag + (sTestLag > 0 ? testNoise(sTestFrame * 4 + player) % 3 : 0);
            if (tick + lag >= sTestFrame) {
                break;
            }
            netRaceTakeInput(player, tick, testInput(player, tick));
        }
    }
}

/* how it ended, on the error output */
void netTestTell(void) {
    const NetRaceResult *result;
    s32 i;

    result = netRaceGetResult();
    for (i = 0; i < result->racers; i++) {
        fprintf(stderr, "racer %d: character %d, place %d, time %d\n", i, result->characters[i], result->places[i],
                result->times[i]);
    }
    sTest = FALSE;
}

/* what the player here holds: he is one of them. FALSE outside of such a race */
s32 netTestInput(s32 tick, NetInput *input) {
    if (!sTest) {
        return FALSE;
    }
    *input = testInput(sTestLocal, tick);
    return TRUE;
}

s32 netTestRuns(void) {
    return sTest;
}

/* DKR_NETHASH=FILE: the race's state before each tick as a number, once it is certain */
/* DKR_NETPLAY: how a race goes on, on the error output: who is lost, and where it is every so often */
static void testReport(void) {
    static s32 lost[NET_PLAYERS];
    static u32 frames;
    s32 i;

    if (getenv("DKR_NETPLAY") == NULL) {
        return;
    }
    for (i = 0; i < netGameCount(); i++) {
        if (netRaceLostAt(i) != lost[i] && netRaceLostAt(i) >= 0) {
            fprintf(stderr, "net: player %d is lost from tick %d on, here is %d\n", i + 1, netRaceLostAt(i), netRaceNextTick());
        }
        lost[i] = netRaceLostAt(i);
    }
    if (++frames % 2000 == 0) {
        fprintf(stderr, "net: frame %u of a race, tick %d, certain %d, waits for %d\n", frames, netRaceNextTick(), netRaceCertain(),
                netRaceWaitsFor() + 1);
    }
}

void netTestHashes(void) {
    static FILE *hashes;
    static s32 told;
    const char *name;
    u32 hash;

    testReport();
    name = getenv("DKR_NETHASH");
    if (name == NULL) {
        return;
    }
    if (hashes == NULL) {
        hashes = fopen(name, "w");
    }
    if (netRaceTick() + 1 < told) {
        told = 0;                       /* (another race) */
    }
    while (hashes != NULL && netRaceHashAt(told, &hash)) {
        fprintf(hashes, "%d %08X\n", told, hash);
        fflush(hashes);
        told++;
    }
}

/* DKR_NETPLAY=menu: the run begins with the network game's screen. host:PLAYERS[:LEVEL[:RACES]] opens a game
   there and begins a race whenever so many are in it and the last one's inputs are done with; join joins the
   first game that is found. After that many races (0: no end) the host closes the game, and all runs end */
s32 netTestMenu(void) {
    const char *play;

    play = getenv("DKR_NETPLAY");
    if (play == NULL) {
        return FALSE;
    }
    logosSetUpGame();
    gMenuControllers = 1;
    gameOpenMenu(MENU_NETWORK, 39, 0);
    return TRUE;
}

/* who the player here is: the first of DKR_CHARACTERS, else this one */
static s32 playCharacter(s32 other) {
    return getenv("DKR_CHARACTERS") != NULL ? gRacerCharacters[0] : other;
}

void netTestPlay(void) {
    static s32 state = -1;              /* 0: nothing; 1: host; 2: join; 3: done */
    static s32 players = 2;
    static s32 level = 5;
    static s32 races = 1;
    static s32 begun;
    static s32 wait;
    static s32 was;
    static s32 opened;
    const char *play;
    s32 now;
    s32 i;

    if (state == -1) {
        play = getenv("DKR_NETPLAY");
        state = 0;
        if (play != NULL && strncmp(play, "host", 4) == 0) {
            state = 1;
            sscanf(play, "host:%d:%d:%d", &players, &level, &races);
        } else if (play != NULL && strncmp(play, "join", 4) == 0) {
            state = 2;
        }
    }
    if (state == 0 || gMenuId != MENU_NETWORK || (state == 3 && ++wait < 120)) {
        return;
    }
    if (state == 3) {
        exitGame();
        return;
    }
    now = netGameState();
    if (now != was && now == NET_LOBBY && was > NET_LOBBY) {
        fprintf(stderr, "net: back in the lobby, race %d\n", begun);
        for (i = 0; i < netGameCount(); i++) {
            fprintf(stderr, "net: player %d%s: character %d, place %d, won %d, %d ms\n", i + 1, i == netGameLocal() ? " (here)" : "",
                    netGamePlayer(i)->character, netGamePlayer(i)->place, netGamePlayer(i)->wins, netGamePlayer(i)->ping);
        }
    }
    if (now != was) {
        fprintf(stderr, "net: state %d, why %d, tick %d\n", now, netGameWhy(), netRaceNextTick());
        if (was == NET_LOBBY && now == NET_STARTING) {
            begun++;
        }
        was = now;
    }
    if (now >= NET_STARTING) {
        return;
    }
    if (now == NET_OFF && opened) {
        state = 3;
        wait = 0;
        return;
    }
    if (++wait < 60) {
        return;
    }
    wait = 0;
    if (state == 1) {
        if (now == NET_OFF) {
            opened = netGameHost(playCharacter(CHARACTER_DIDDY), level);
            menuOpen(MENU_NETWORK);
        } else if (races != 0 && begun >= races) {
            if (netGameCanBegin()) {
                netGameLeave();
            }
        } else if (netGameCount() == players) {
            netGameBegin();
        }
    } else if (now == NET_OFF) {
        netGameSearch();
    } else if (now == NET_SEARCH && searchCount() > 0) {
        netGameJoin(searchGet(0), playCharacter(MachineNetRandom() % 6));
        opened = TRUE;
    } else if (now == NET_LOBBY && gMenuStage != 2) {
        menuOpen(MENU_NETWORK);
    } else if (now == NET_LOBBY) {
        netGameSetReady(TRUE);
    }
}
