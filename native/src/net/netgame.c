/* netgame.c: a game over the local network: who plays, how the lobby stands, and the inputs of a race.
 *
 * One machine is the host; the others send to him alone, and he passes on to each what the others hold.
 * Nothing that is sent is waited for. The host tells everybody again and again how the game stands, whole
 * (PACKET_LOBBY), and every player what he wants (PACKET_HERE), so a packet that is lost is made good by the
 * next. In a race each tick's packet carries all inputs the other side has not said it has (PACKET_RACE).
 *
 * The machines keep in step by their clocks: a player's machine works out where the host's race is by now
 * and lets its own ticks come a little sooner or later until both are at the same one. The host's clock
 * is nobody's but his own.
 */
#include "netplay.h"
#include "netpacket.h"
#include "racers.h"
#include "level.h"
#include <stdlib.h>

#define SECOND 1000000                  /* microseconds */
#define TICK (SECOND / 60.0f)
#define LOBBY_EVERY 6                   /* ticks from one PACKET_LOBBY or PACKET_HERE to the next */
#define JOIN_EVERY 20
#define JOIN_TIME (4 * SECOND)
#define SILENT_LOBBY (8 * SECOND)       /* one who is not heard of for so long is gone */
#define SILENT_LOADING (15 * SECOND)
#define SILENT_RACE (4 * SECOND)
#define SILENT_HOST (6 * SECOND)
#define AFTER_RACE (3 * SECOND)         /* the inputs are still sent to who has not seen the end */
#define INPUTS 60                       /* the most of a player in a packet */
#define KEEP_INPUTS 128                 /* that many of the last can still be sent (netrace.c) */
#define HASH_EVERY 30                   /* ticks from one comparison of the races to the next */
#define WAY_DOUBT (SECOND / 2)          /* nothing came by the way to the host for so long: the other is tried too */
#define WAY_SILENT SECOND               /* and for so long: the other is taken, if he is heard there */
#define WAY_KEEP (3 * SECOND)           /* the other way is used that often, or a link would be closed (near.c) */
#define NEARBY_KEEP (10 * SECOND)       /* the link stays that long without a game: the next may follow at once */
#define CHARACTER_ROOSTER 6             /* two that have to be found first: nobody is given one */
#define CHARACTER_CLOCK 8
#define NONE -1
#define PACKETS_MOST 500                /* in a tick: more than any game sends */
#define RACE_NORMAL 0                   /* what is run over the network */
#define RACE_BATTLE 64
#define RACE_BANANAS 65
#define RACE_EGGS 66
#define TICK_MOST 0x1000000             /* no race gets that far: such a number is a fault */

#define SHIFT_MOST 250                  /* microseconds a tick is moved by at most */
#define SHIFT_PART 0.02f
#define STEP_FAR 3.0f                   /* so many ticks off, whole ticks are run or left out */

typedef struct Peer {                   /* the other end: for the host each player, else the host */
    NetAddress at;
    u32 id;                             /* a number the player has made up */
    u64 heard;
    u32 stamp;                          /* its clock in the last packet of a race, and when that came */
    u64 stampAt;
    s32 trip;                           /* microseconds there and back; NONE */
    s32 has[NET_PLAYERS];               /* the first tick of each player whose input it does not have */
    u8 loaded;                          /* the race it has loaded, and the one it is done with */
    u8 over;
    u8 racer;                           /* its player in the race */
} Peer;

static s32 sState;
static s32 sWhy;
static s32 sHost;
static NetFound sJoin;                  /* the game that is asked for a place, and how often it was */
static u32 sJoinWay;
static u32 sGame;                       /* the host's number for it */
static u32 sId;
static Peer sPeers[NET_PLAYERS];        /* the host's: by player, his own is not used; else [0], the host */
static NetPlayer sPlayers[NET_PLAYERS];
static s32 sCount;
static s32 sLocal;
static s32 sLevel;
static s32 sComputers;
static s32 sRunning;                    /* the host: the race is on (all have loaded it) */
static u8 sRace;                        /* counts the races, from 1; 0: none yet */
static u8 sEnded;                       /* a race the host has broken off */
static NetRaceSetup sSetup;
static s32 sLoaded;                     /* the race that is loaded or was run here last */
static s32 sOver;                       /* it is over here */
static u64 sOverAt;
static s32 sWantCharacter;
static s32 sWantVehicle;
static s32 sWantReady;                  /* a player: ready for the next race, on the track that is set now */
static s32 sChosen;                     /* a vehicle was chosen for this track */
static u64 sSince;                      /* when sState began */
static u32 sFrame;
static f32 sAhead;                      /* the host's race: its tick less this clock's */
static s32 sAheadKnown;
static u64 sBase;
static s32 sEndRace;
static s32 sLeave;
static s32 sNearby = TRUE;              /* phones close by are reached without a network too */
static NetAddress sOtherWay;            /* another way to the host, for when that one is lost; port 0: none */
static u64 sOtherAsked;
static u64 sWayHeard;                   /* when the host was last heard by the way that is taken to him */

extern s8 gRacerCharacters[8];

/* ---- small things ---- */

static void stateSet(s32 state) {
    sState = state;
    sSince = MachineTime();
}

static s32 levelFits(s32 level) {
    s32 levels;
    s32 worlds;
    s32 type;

    levelGetCounts(&levels, &worlds);
    if (level < 0 || level >= levels || levelGetVehicles(level) == 0) {
        return FALSE;
    }
    type = levelGetRaceType(level);
    return type == RACE_NORMAL || type == RACE_BATTLE || type == RACE_BANANAS || type == RACE_EGGS;
}

/* a vehicle that may be taken on the track */
static s32 vehicleFits(s32 vehicle) {
    if (vehicle < 0 || vehicle > 2 || !(levelGetVehicles(sLevel) & 1 << vehicle)) {
        return levelGetVehicle(sLevel);
    }
    return vehicle;
}

static s32 characterTaken(s32 character, s32 but) {
    s32 i;

    for (i = 0; i < sCount; i++) {
        if (i != but && sPlayers[i].character == character) {
            return TRUE;
        }
    }
    return FALSE;
}

static s32 characterFree(s32 wish, s32 player) {
    s32 i;

    if (wish >= 0 && wish < characterCount() && !characterTaken(wish, player)) {
        return wish;
    }
    for (i = OLD_RACERS - 1; i > 0 && (i == CHARACTER_ROOSTER || i == CHARACTER_CLOCK || characterTaken(i, player)); i--) {}
    return i;
}

/* ---- what is sent ---- */

static void sendRefuse(NetAddress to, u32 id, s32 why) {
    NetPacket packet;

    packetStart(&packet, PACKET_REFUSE);
    packetPut32(&packet, id);
    packetPut8(&packet, why);
    packetSend(&packet, to);
}

static void sendLeave(NetAddress to) {
    NetPacket packet;
    s32 i;

    packetStart(&packet, PACKET_LEAVE);
    packetPut32(&packet, sGame);
    packetPut32(&packet, sId);
    for (i = 0; i < 3; i++) {
        packetSend(&packet, to);
    }
}

/* where a player sends to: the host, by the way he was last heard, and when nothing comes by it any more by the
   other in turn */
static NetAddress wayOut(void) {
    static s32 turn;

    if (sOtherWay.port != 0 && MachineTime() - sWayHeard > WAY_DOUBT && (turn++ & 1)) {
        return sOtherWay;
    }
    return sPeers[0].at;
}

/* asks the host for a place, by each address he is known under in turn: not every one that a question
   reached him by has to go on working. The one he answers from is kept (takeLobby) */
static void sendJoin(void) {
    NetPacket packet;

    packetStart(&packet, PACKET_JOIN);
    packetPut32(&packet, sGame);
    packetPut32(&packet, sId);
    packetPut32(&packet, MachineNetBuild());
    packetPut8(&packet, sWantCharacter);
    packetSend(&packet, sJoin.at[sJoinWay++ % sJoin.ways]);
}

/* the host: how the game stands, to one player */
static void sendLobby(s32 player) {
    NetPacket packet;
    s32 i;

    packetStart(&packet, PACKET_LOBBY);
    packetPut32(&packet, sGame);
    packetPut32(&packet, sPeers[player].id);
    packetPut8(&packet, sState == NET_LOBBY ? NET_LOBBY : sRunning ? NET_RACING : NET_LOADING);
    packetPut8(&packet, player);
    packetPut8(&packet, sCount);
    packetPut8(&packet, sLevel);
    packetPut8(&packet, sComputers);
    packetPut8(&packet, sRace);
    packetPut8(&packet, sEnded);
    for (i = 0; i < NET_PLAYERS; i++) {
        packetPut8(&packet, sPlayers[i].character);
        packetPut8(&packet, sPlayers[i].vehicle);
        packetPut8(&packet, sPlayers[i].place);
        packetPut8(&packet, sPlayers[i].wins);
        packetPut8(&packet, sPlayers[i].gone);
        packetPut8(&packet, sPlayers[i].ready);
        packetPut16(&packet, sPlayers[i].ping);
    }
    packetPut8(&packet, sPeers[player].racer);
    packetPut8(&packet, sSetup.players);
    packetPut8(&packet, sSetup.level);
    packetPut8(&packet, sSetup.computers);
    packetPut32(&packet, sSetup.seed);
    for (i = 0; i < MAX_RACERS; i++) {
        packetPut8(&packet, sSetup.characters[i]);
    }
    for (i = 0; i < NET_PLAYERS; i++) {
        packetPut8(&packet, sSetup.vehicles[i]);
    }
    packetSend(&packet, sPeers[player].at);
}

static void sendHere(void) {
    NetPacket packet;

    packetStart(&packet, PACKET_HERE);
    packetPut32(&packet, sGame);
    packetPut32(&packet, sId);
    packetPut8(&packet, sWantCharacter);
    packetPut8(&packet, sWantVehicle);
    packetPut8(&packet, sWantReady);
    packetPut8(&packet, sLevel);
    packetPut8(&packet, sLoaded);
    packetPut8(&packet, sOver ? sLoaded : 0);
    packetSend(&packet, wayOut());
}

/* a player's inputs from the first the other side does not have */
static void putInputs(NetPacket *packet, s32 player, s32 from) {
    NetInput input;
    s32 known;
    s32 count;
    s32 i;

    known = netRaceKnown(player);
    if (from < known - KEEP_INPUTS) {
        from = known - KEEP_INPUTS;
    }
    if (from < 0) {
        from = 0;
    }
    count = known - from;
    if (count < 0) {
        count = 0;
    }
    if (count > INPUTS) {
        count = INPUTS;
    }
    packetPut8(packet, player);
    packetPut32(packet, from);
    packetPut8(packet, count);
    for (i = 0; i < count; i++) {
        netRaceGetInput(player, from + i, &input);
        packetPut16(packet, input.buttons);
        packetPut8(packet, input.x);
        packetPut8(packet, input.y);
    }
}

static void sendRace(Peer *peer) {
    NetPacket packet;
    u64 now;
    s32 certain;
    u32 hash;
    s32 i;

    now = MachineTime();
    packetStart(&packet, PACKET_RACE);
    packetPut32(&packet, sGame);
    packetPut32(&packet, sHost ? peer->id : sId);
    packetPut8(&packet, sLoaded);
    packetPut32(&packet, sOver ? NONE : netRaceNextTick());
    packetPut32(&packet, (u32) now);
    packetPut32(&packet, peer->stamp);
    packetPut32(&packet, peer->stampAt != 0 ? (u32) (now - peer->stampAt) : 0xFFFFFFFF);
    certain = netRaceCertain() / HASH_EVERY * HASH_EVERY;
    if (sOver || !netRaceHashAt(certain, &hash)) {
        certain = NONE;
        hash = 0;
    }
    packetPut32(&packet, certain);
    packetPut32(&packet, hash);
    for (i = 0; i < NET_PLAYERS; i++) {
        packetPut32(&packet, i < sSetup.players ? netRaceKnown(i) : 0);
        packetPut32(&packet, i < sSetup.players ? netRaceLostAt(i) : NONE);
    }
    if (sHost) {
        packetPut8(&packet, sSetup.players - 1);
        for (i = 0; i < sSetup.players; i++) {
            if (i != peer->racer) {
                putInputs(&packet, i, peer->has[i]);
            }
        }
    } else {
        packetPut8(&packet, 1);
        putInputs(&packet, sSetup.local, peer->has[sSetup.local]);
    }
    packetSend(&packet, sHost ? peer->at : wayOut());
}

/* ---- who plays ---- */

/* the host: a player is out of the lobby; those after him move up */
static void playerRemove(s32 player) {
    s32 i;

    for (i = player; i < sCount - 1; i++) {
        sPlayers[i] = sPlayers[i + 1];
        sPeers[i] = sPeers[i + 1];
    }
    sCount--;
    memset(&sPlayers[sCount], 0, sizeof(sPlayers[sCount]));
}

/* the host: a player has left or is not heard of any more. In a race the computer goes on for him, on every
   machine from the first tick whose input the host does not have */
static void playerGone(s32 player) {
    if (sState == NET_LOBBY) {
        playerRemove(player);
        return;
    }
    if (!sPlayers[player].gone) {
        sPlayers[player].gone = TRUE;
        if (sLoaded == sRace && !sOver && player < sSetup.players) {
            netRaceLoses(player, netRaceKnown(player));
        }
    }
}

/* the game is over here, for a reason that is told */
static void gameClose(s32 why) {
    if (netRaceIsOn()) {
        netRaceEnd();
    }
    MachineKeepRunning(FALSE);
    MachineNetClose();
    sWhy = why;
    sCount = 0;
    stateSet(NET_OFF);
}

/* back in the lobby after a race. The host drops who has left */
static void raceLeave(s32 finished) {
    const NetRaceResult *result;
    s32 i;

    if (netRaceIsOn()) {
        netRaceEnd();
    }
    sOver = TRUE;
    sOverAt = MachineTime();
    stateSet(NET_LOBBY);
    if (!sHost) {
        return;
    }
    result = netRaceGetResult();
    for (i = 0; i < sCount; i++) {
        sPlayers[i].place = finished ? result->places[i] : 0;
    }
    /* who came first of the players has won, whatever the computer did */
    for (i = 1; finished && i <= MAX_RACERS; i++) {
        s32 j;

        for (j = 0; j < sCount && sPlayers[j].place != i; j++) {}
        if (j < sCount) {
            sPlayers[j].wins++;
            break;
        }
    }
    sRunning = FALSE;
    for (i = sCount - 1; i > 0; i--) {
        if (sPlayers[i].gone) {
            playerRemove(i);
        }
    }
}

/* ---- what comes ---- */

static s32 playerOf(u32 id) {
    s32 i;

    for (i = 1; i < sCount; i++) {
        if (sPeers[i].id == id) {
            return i;
        }
    }
    return NONE;
}

static void takeAsk(NetAddress from) {
    NetPacket packet;

    packetStart(&packet, PACKET_ANSWER);
    packetPut32(&packet, MachineNetBuild());
    packetPut32(&packet, sGame);
    packetPut8(&packet, sCount);
    packetPut8(&packet, sState != NET_LOBBY);
    packetPut8(&packet, sPlayers[0].character);
    packetPut8(&packet, sLevel);
    packetSend(&packet, from);
}

static void takeJoin(NetPacket *packet, NetAddress from, s32 version) {
    u32 game;
    u32 id;
    u32 build;
    s32 wish;
    s32 i;

    game = packetGet32(packet);
    id = packetGet32(packet);
    build = packetGet32(packet);
    wish = packetGet8(packet);
    if (packet->bad || game != sGame) {
        return;
    }
    if (version != NET_VERSION || build != MachineNetBuild()) {
        sendRefuse(from, id, NET_WHY_OTHER_GAME);
        return;
    }
    i = playerOf(id);
    if (i == NONE) {
        if (sState != NET_LOBBY) {
            sendRefuse(from, id, NET_WHY_RACING);
            return;
        }
        if (sCount == NET_PLAYERS) {
            sendRefuse(from, id, NET_WHY_FULL);
            return;
        }
        i = sCount;
        memset(&sPeers[i], 0, sizeof(sPeers[i]));
        memset(&sPlayers[i], 0, sizeof(sPlayers[i]));
        sPeers[i].id = id;
        sPeers[i].trip = NONE;
        sPeers[i].over = sRace;
        sPlayers[i].character = characterFree(wish, i);
        sPlayers[i].vehicle = levelGetVehicle(sLevel);
        sCount++;
    }
    sPeers[i].at = from;
    sPeers[i].heard = MachineTime();
    sendLobby(i);
}

static void takeHere(NetPacket *packet, NetAddress from) {
    u32 id;
    s32 character;
    s32 vehicle;
    s32 ready;
    s32 level;
    s32 loaded;
    s32 over;
    s32 i;

    id = packetGet32(packet);
    character = packetGet8(packet);
    vehicle = packetGet8(packet);
    ready = packetGet8(packet);
    level = packetGet8(packet);
    loaded = packetGet8(packet);
    over = packetGet8(packet);
    i = playerOf(id);
    if (packet->bad || i == NONE) {
        return;
    }
    sPeers[i].at = from;
    sPeers[i].heard = MachineTime();
    sPeers[i].loaded = loaded;
    sPeers[i].over = over;
    if (sState == NET_LOBBY) {
        if (character < characterCount() && !characterTaken(character, i)) {
            sPlayers[i].character = character;
        }
        sPlayers[i].vehicle = vehicleFits(vehicle);
        sPlayers[i].ready = ready && level == sLevel;   /* (not when he has yet to hear of another track) */
    }
}

/* a player: the host was heard from there. The way to him is changed for a better one, or when nothing comes by it
   any more; he answers by the way he was last asked (takeHere) */
static void wayHeard(NetAddress from) {
    u64 now;

    now = MachineTime();
    if (from.ip != sPeers[0].at.ip || from.port != sPeers[0].at.port) {
        if (MachineNetRank(from) <= MachineNetRank(sPeers[0].at) && now - sWayHeard < WAY_SILENT) {
            sOtherWay = from;
            return;
        }
        sOtherWay = sPeers[0].at;
        sPeers[0].at = from;
        sFrame = 0;                     /* (he is told at once) */
    }
    sWayHeard = now;
}

/* a player: how the game stands, from the host */
static void takeLobby(NetPacket *packet, NetAddress from) {
    NetPlayer players[NET_PLAYERS];
    NetRaceSetup setup;
    s32 state;
    s32 local;
    s32 count;
    s32 level;
    s32 computers;
    s32 race;
    s32 ended;
    s32 i;

    if (packetGet32(packet) != sId) {
        return;
    }
    memset(&setup, 0, sizeof(setup));
    state = packetGet8(packet);
    local = packetGet8(packet);
    count = packetGet8(packet);
    level = packetGet8(packet);
    computers = packetGet8(packet);
    race = packetGet8(packet);
    ended = packetGet8(packet);
    for (i = 0; i < NET_PLAYERS; i++) {
        players[i].character = packetGet8(packet);
        players[i].vehicle = packetGet8(packet);
        players[i].place = packetGet8(packet);
        players[i].wins = packetGet8(packet);
        players[i].gone = packetGet8(packet);
        players[i].ready = packetGet8(packet);
        players[i].ping = packetGet16(packet);
        if (players[i].character >= characterCount() || players[i].vehicle > 2 || players[i].place > MAX_RACERS) {
            return;
        }
    }
    setup.local = packetGet8(packet);
    setup.players = packetGet8(packet);
    setup.level = packetGet8(packet);
    setup.computers = packetGet8(packet);
    setup.seed = packetGet32(packet);
    for (i = 0; i < MAX_RACERS; i++) {
        setup.characters[i] = packetGet8(packet);
        if (setup.characters[i] >= characterCount()) {
            return;
        }
    }
    for (i = 0; i < NET_PLAYERS; i++) {
        setup.vehicles[i] = packetGet8(packet);
        if (setup.vehicles[i] > 2) {
            return;
        }
    }
    if (packet->bad || count > NET_PLAYERS || local >= count || !levelFits(level)) {
        return;
    }
    wayHeard(from);
    sPeers[0].heard = MachineTime();
    if (sState == NET_JOINING) {
        sWantCharacter = players[local].character;
        sWantVehicle = players[local].vehicle;
        sLevel = level;
        sLoaded = race;                 /* (one that was before he came) */
        sOver = TRUE;
        stateSet(NET_LOBBY);
    }
    if (level != sLevel) {
        sLevel = level;
        sWantVehicle = levelGetVehicle(level);
        sWantReady = FALSE;
    }
    sLocal = local;
    sCount = count;
    sComputers = computers;
    for (i = 0; i < NET_PLAYERS; i++) {
        sPlayers[i] = players[i];
    }
    /* what is chosen here is newer than what the host has heard of it, and stands unless another has it */
    if (state == NET_LOBBY) {
        if (characterTaken(sWantCharacter, sLocal)) {
            sWantCharacter = players[local].character;
        }
        sPlayers[local].character = sWantCharacter;
        sPlayers[local].vehicle = vehicleFits(sWantVehicle);
        sPlayers[local].ready = sWantReady;
    }
    if (race != 0 && race == sLoaded && (sState == NET_RACING || sState == NET_LOADING)) {
        if (ended == race) {
            raceLeave(FALSE);
            return;
        }
        if (state == NET_RACING && sState == NET_LOADING) {
            netRaceStart();
            stateSet(NET_RACING);
        }
        if (state == NET_LOBBY && sOverAt == 0) {
            sOverAt = MachineTime();    /* (all others are through: it cannot take much longer) */
        }
        return;
    }
    if (state != NET_LOBBY && race != sLoaded && ended != race) {
        if (setup.players < 1 || setup.players > NET_PLAYERS || setup.local >= setup.players || !levelFits(setup.level)) {
            return;
        }
        if (sState == NET_RACING || sState == NET_LOADING) {
            raceLeave(FALSE);
        }
        if (sState == NET_LOBBY) {
            sSetup = setup;
            sRace = race;
            sWantReady = FALSE;         /* (it was for this one) */
            stateSet(NET_STARTING);
        }
    }
}

static void takeRace(NetPacket *packet, NetAddress from) {
    Peer *peer;
    NetInput input;
    u64 now;
    u32 id;
    u32 stamp;
    u32 echo;
    u32 held;
    u32 hash;
    u32 own;
    f32 ahead;
    s32 has[NET_PLAYERS];
    s32 lost[NET_PLAYERS];
    s32 race;
    s32 tick;
    s32 certain;
    s32 trip;
    s32 streams;
    s32 player;
    s32 first;
    s32 count;
    s32 i;

    now = MachineTime();
    id = packetGet32(packet);
    race = packetGet8(packet);
    tick = packetGet32(packet);
    stamp = packetGet32(packet);
    echo = packetGet32(packet);
    held = packetGet32(packet);
    certain = packetGet32(packet);
    hash = packetGet32(packet);
    for (i = 0; i < NET_PLAYERS; i++) {
        has[i] = packetGet32(packet);
        lost[i] = packetGet32(packet);
    }
    if (packet->bad || race != sLoaded || tick < NONE || tick > TICK_MOST) {
        return;
    }
    if (sHost) {
        i = playerOf(id);
        if (i == NONE) {
            return;
        }
        peer = &sPeers[i];
        if (sPlayers[i].gone) {
            return;
        }
    } else {
        if (id != sId) {
            return;
        }
        peer = &sPeers[0];
        if (sState == NET_LOADING) {    /* (the go has come this way first) */
            netRaceStart();
            stateSet(NET_RACING);
        }
    }
    if (sHost) {
        peer->at = from;
    } else {
        wayHeard(from);
    }
    peer->heard = now;
    if (sState != NET_RACING) {
        if (sOver) {                    /* (only what it still needs is of interest) */
            for (i = 0; i < NET_PLAYERS; i++) {
                if (has[i] > peer->has[i]) {
                    peer->has[i] = has[i];
                }
            }
        }
        return;
    }
    /* one that was overtaken by a later one says nothing new about the time */
    if (peer->stampAt == 0 || (s32) (stamp - peer->stamp) > 0) {
        peer->stamp = stamp;
        peer->stampAt = now;
        if (held != 0xFFFFFFFF) {
            trip = (s32) ((u32) now - echo - held);
            if (trip >= 0 && trip < 2 * SECOND) {
                peer->trip = peer->trip == NONE ? trip : peer->trip + (trip - peer->trip) / 8;
            }
        }
        if (!sHost && tick != NONE) {
            ahead = tick + (peer->trip == NONE ? 0 : peer->trip) / 2 / TICK - (now - sBase) / TICK;
            if (!sAheadKnown) {
                sAhead = ahead;
                sAheadKnown = TRUE;
            } else {                    /* (a packet may come late, but not early) */
                sAhead += (ahead - sAhead) * (ahead > sAhead ? 0.2f : 0.05f);
            }
        }
    }
    for (i = 0; i < NET_PLAYERS; i++) {
        if (has[i] > peer->has[i] && has[i] <= netRaceKnown(i)) {
            peer->has[i] = has[i];
        }
    }
    streams = packetGet8(packet);
    while (streams-- > 0) {
        player = packetGet8(packet);
        first = packetGet32(packet);
        count = packetGet8(packet);
        if (packet->bad || first < 0 || first > TICK_MOST) {
            return;
        }
        for (i = 0; i < count; i++) {
            input.buttons = packetGet16(packet);
            input.x = packetGet8(packet);
            input.y = packetGet8(packet);
            if (packet->bad) {
                return;
            }
            if (player < sSetup.players && player != sSetup.local && (!sHost || player == peer->racer)) {
                netRaceTakeInput(player, first + i, input);
            }
        }
    }
    if (!sHost) {
        for (i = 0; i < sSetup.players; i++) {
            if (lost[i] != NONE && i != sSetup.local) {
                netRaceLoses(i, lost[i]);
            }
        }
    }
    if (certain != NONE && netRaceHashAt(certain, &own) && own != hash) {
        fprintf(stderr, "dkr: the race here is not the one there: tick %d, %08X and %08X\n", certain, own, hash);
        sWhy = NET_WHY_APART;
        if (sHost) {
            sEndRace = TRUE;
        }
    }
}

static void takeRefuse(NetPacket *packet) {
    s32 why;

    if (packetGet32(packet) != sId || sState != NET_JOINING) {
        return;
    }
    why = packetGet8(packet);
    if (why == NET_WHY_RACING) {
        sWhy = why;
        sSince = MachineTime();         /* (he is there: go on asking) */
        return;
    }
    gameClose(why);
}

static void takeLeave(NetPacket *packet, u32 id) {
    s32 i;

    if (sHost) {
        i = playerOf(id);
        if (i != NONE) {
            playerGone(i);
        }
    } else {
        gameClose(NET_WHY_CLOSED);
    }
}

static void takeAll(void) {
    NetPacket packet;
    NetAddress from;
    u32 id;
    s32 version;
    s32 kind;
    s32 count;

    for (count = 0; count < PACKETS_MOST && sState != NET_OFF && (kind = packetReceive(&packet, &from, &version)) >= 0; count++) {
        if (kind == PACKET_ANSWER) {
            if (sState == NET_SEARCH) {
                searchTake(&packet, from, version);
            } else if (sState == NET_LOBBY && !sHost) {
                packetGet32(&packet);
                if (packetGet32(&packet) == sGame && !packet.bad) {
                    wayHeard(from);
                }
            }
            continue;
        }
        if (sState == NET_SEARCH) {
            continue;
        }
        if (kind == PACKET_ASK && sHost) {
            takeAsk(from);
        } else if (kind == PACKET_JOIN && sHost) {
            takeJoin(&packet, from, version);
        } else if (kind == PACKET_REFUSE && !sHost) {
            takeRefuse(&packet);
        } else if (version == NET_VERSION && packetGet32(&packet) == sGame) {
            if (kind == PACKET_LOBBY && !sHost) {
                takeLobby(&packet, from);
            } else if (kind == PACKET_HERE && sHost) {
                takeHere(&packet, from);
            } else if (kind == PACKET_RACE && sState != NET_JOINING) {
                takeRace(&packet, from);
            } else if (kind == PACKET_LEAVE) {
                id = packetGet32(&packet);
                if (!packet.bad) {
                    takeLeave(&packet, id);
                }
            }
        }
    }
}

/* ---- for the menus ---- */

s32 netGameState(void) {
    return sState;
}

s32 netGameWhy(void) {
    return sWhy;
}

s32 netGameIsHost(void) {
    return sHost;
}

s32 netGameCount(void) {
    return sCount;
}

s32 netGameLocal(void) {
    return sLocal;
}

s32 netGameLevel(void) {
    return sLevel;
}

s32 netGameComputers(void) {
    return sComputers;
}

const NetPlayer *netGamePlayer(s32 player) {
    return player >= 0 && player < sCount ? &sPlayers[player] : NULL;
}

/* a game over the network is open: in the lobby or in a race */
s32 netGameIsOpen(void) {
    return sState >= NET_LOBBY;
}

/* whether phones close by are reached without a network in common, too */
s32 netGameNearby(void) {
    return sNearby && MachineNearbyCan();
}

void netGameSetNearby(s32 on) {
    sNearby = on;
}

/* looks for games */
void netGameSearch(void) {
    sHost = FALSE;
    sWhy = NET_WHY_NOTHING;
    if (!MachineNetOpen(0)) {
        sWhy = NET_WHY_NO_NETWORK;
        stateSet(NET_OFF);
        return;
    }
    searchStart();
    stateSet(NET_SEARCH);
}

/* the last game's lobby is gone: what a new one begins with */
static void gameNew(s32 character) {
    memset(sPeers, 0, sizeof(sPeers));
    memset(sPlayers, 0, sizeof(sPlayers));
    memset(&sSetup, 0, sizeof(sSetup));
    sCount = 0;
    sLocal = 0;
    sRace = 0;
    sEnded = 0;
    sLoaded = 0;
    sOver = TRUE;
    sOverAt = 0;
    sRunning = FALSE;
    sEndRace = FALSE;
    sLeave = FALSE;
    sWhy = NET_WHY_NOTHING;
    sWantCharacter = character;
    sWantVehicle = 0;
    sWantReady = FALSE;
}

/* opens a game of one's own; exit: FALSE when that cannot be */
s32 netGameHost(s32 character, s32 level) {
    s32 i;

    for (i = 0; i < NET_PORTS && !MachineNetOpen(NET_PORT + i); i++) {}
    if (i == NET_PORTS) {
        sWhy = NET_WHY_NO_NETWORK;
        stateSet(NET_OFF);
        return FALSE;
    }
    gameNew(character);
    sHost = TRUE;
    sGame = MachineNetRandom();
    sId = 0;
    sLevel = level;
    sComputers = TRUE;
    sCount = 1;
    sPlayers[0].character = character;
    sPlayers[0].vehicle = levelGetVehicle(level);
    sWantVehicle = sPlayers[0].vehicle;
    MachineKeepRunning(TRUE);
    stateSet(NET_LOBBY);
    return TRUE;
}

/* asks for a place in a game that was found */
void netGameJoin(const NetFound *found, s32 character) {
    sJoin = *found;
    sJoinWay = 0;
    if (!MachineNetOpen(0)) {
        sWhy = NET_WHY_NO_NETWORK;
        stateSet(NET_OFF);
        return;
    }
    gameNew(character);
    sHost = FALSE;
    sGame = sJoin.game;
    sId = MachineNetRandom();
    sPeers[0].at = sJoin.at[0];
    sWayHeard = 0;
    memset(&sOtherWay, 0, sizeof(sOtherWay));
    if (sJoin.ways > 1) {
        sOtherWay = sJoin.at[1];
    }
    sPeers[0].trip = NONE;
    sPeers[0].heard = MachineTime();
    sFrame = 0;
    MachineKeepRunning(TRUE);
    stateSet(NET_JOINING);
}

/* leaves the game, or closes it: the others are told. In a race that is done before the next tick */
void netGameLeave(void) {
    s32 i;

    if (netRaceIsOn()) {
        sLeave = TRUE;
        return;
    }
    if (sState >= NET_JOINING) {
        for (i = sHost ? 1 : 0; i < (sHost ? sCount : 1); i++) {
            sendLeave(sPeers[i].at);
        }
    }
    gameClose(NET_WHY_NOTHING);
}

/* what the player here wants to be; the host's word counts */
void netGameWish(s32 character, s32 vehicle) {
    sWantCharacter = character;
    sWantVehicle = vehicleFits(vehicle);
    if (!characterTaken(character, sLocal)) {
        sPlayers[sLocal].character = character;
    }
    sPlayers[sLocal].vehicle = sWantVehicle;
    sFrame = 0;                         /* (it is told at once) */
}

/* a player: whether he is ready for the race; the host begins it when all are */
void netGameSetReady(s32 ready) {
    if (sHost || sState != NET_LOBBY) {
        return;
    }
    sWantReady = ready;
    sPlayers[sLocal].ready = ready;
    sFrame = 0;
}

/* whether all players but the host have said that they are ready */
s32 netGameAllReady(void) {
    s32 i;

    for (i = 1; i < sCount; i++) {
        if (!sPlayers[i].ready) {
            return FALSE;
        }
    }
    return TRUE;
}

/* whether a character is another player's */
s32 netGameIsTaken(s32 character) {
    return characterTaken(character, sLocal);
}

/* the host: the track; everybody gets the vehicle it is made for, and says anew that he is ready */
void netGameSetLevel(s32 level) {
    s32 i;

    if (!sHost || !levelFits(level)) {
        return;
    }
    if (level != sLevel) {
        sLevel = level;
        for (i = 0; i < sCount; i++) {
            sPlayers[i].vehicle = levelGetVehicle(level);
            sPlayers[i].ready = FALSE;
        }
        sWantVehicle = levelGetVehicle(level);
        sFrame = 0;
    }
}

/* the host: whether the computer's racers fill the places that are left */
void netGameSetComputers(s32 on) {
    if (sHost) {
        sComputers = on;
        sFrame = 0;
    }
}

/* whether the host may begin a race: somebody is there, all are back from the last and ready for this one */
s32 netGameCanBegin(void) {
    s32 i;

    if (!sHost || sState != NET_LOBBY || sCount < 2 || !netGameAllReady()) {
        return FALSE;
    }
    for (i = 1; i < sCount; i++) {
        if (sRace != 0 && sPeers[i].over != sRace && MachineTime() - sOverAt < AFTER_RACE) {
            return FALSE;
        }
    }
    return TRUE;
}

/* the host: a race begins; every machine gets all it is set up from */
void netGameBegin(void) {
    s32 i;

    if (!netGameCanBegin()) {
        return;
    }
    sRace = sRace == 255 ? 1 : sRace + 1;
    memset(&sSetup, 0, sizeof(sSetup));
    sSetup.players = sCount;
    sSetup.level = sLevel;
    sSetup.computers = sComputers;
    sSetup.seed = MachineNetRandom();
    for (i = 0; i < sCount; i++) {
        sSetup.characters[i] = sPlayers[i].character;
        sSetup.vehicles[i] = sPlayers[i].vehicle;
        sPlayers[i].place = 0;
        sPlayers[i].ready = FALSE;
    }
    for (i = 0; i < sCount; i++) {
        gRacerCharacters[i] = sPlayers[i].character;
    }
    selectComputerRacers(sCount, FALSE);       /* (as in a race of the tracks) */
    for (i = sCount; i < MAX_RACERS; i++) {
        sSetup.characters[i] = gRacerCharacters[i];
        if (i < NET_PLAYERS) {
            sSetup.vehicles[i] = sSetup.vehicles[0];
        }
    }
    for (i = 1; i < sCount; i++) {
        sPeers[i].racer = i;
    }
    sRunning = FALSE;
    sFrame = 0;
    stateSet(NET_STARTING);
}

/* the menu has made room: the race is loaded before the next frame */
void netGameLoad(void) {
    s32 i;
    s32 j;

    if (sState != NET_STARTING) {
        return;
    }
    for (i = 0; i < NET_PLAYERS; i++) {
        for (j = 0; j < NET_PLAYERS; j++) {
            sPeers[i].has[j] = 0;
        }
        sPeers[i].stampAt = 0;
        sPeers[i].heard = MachineTime();
    }
    sLoaded = sRace;
    sOver = FALSE;
    sOverAt = 0;
    sAheadKnown = FALSE;
    sBase = MachineTime();
    sEndRace = FALSE;
    netRaceBegin(&sSetup);
    for (i = 1; sHost && i < sCount; i++) {
        if (sPlayers[i].gone) {
            netRaceLoses(i, 0);
        }
    }
    stateSet(NET_LOADING);
}

/* the host: everybody goes back to the lobby */
void netGameEndRace(void) {
    if (sHost) {
        sEndRace = TRUE;
    }
}

/* ---- every tick ---- */

/* nothing heard for too long */
static void checkSilence(void) {
    u64 now;
    s32 most;
    s32 i;

    now = MachineTime();
    most = sState == NET_RACING ? SILENT_RACE : sState == NET_LOBBY ? SILENT_LOBBY : SILENT_LOADING;
    if (sHost) {
        for (i = sCount - 1; i > 0; i--) {
            if (!sPlayers[i].gone && now - sPeers[i].heard > (u64) most) {
                playerGone(i);
            }
        }
    } else if (now - sPeers[0].heard > (u64) (most < SILENT_HOST ? SILENT_HOST : most)) {
        gameClose(NET_WHY_LOST);
    }
}

/* what the links to phones close by are to do now. All ways to a host are tried at once, and a player in the lobby
   goes on looking until he has the best: direct Wi-Fi takes some seconds more than Bluetooth. In a race nobody
   looks, for that takes the radio's time */
static void nearbyTick(void) {
    if (!netGameNearby()) {
        MachineNearby(NET_NEAR_OFF);
    } else if (sState == NET_OFF) {
        if (MachineTime() - sSince > NEARBY_KEEP) {
            MachineNearby(NET_NEAR_OFF);
        }
    } else if (sHost) {
        MachineNearby(NET_NEAR_HOST);
    } else if (sState <= NET_JOINING || (sState == NET_LOBBY && MachineNetRank(sPeers[0].at) < 2)) {
        MachineNearby(NET_NEAR_FIND);
        if (sState == NET_LOBBY) {
            searchTick();
        }
    } else {
        MachineNearby(NET_NEAR_KEEP);
    }
    if (!sHost && sState >= NET_LOBBY && sOtherWay.port != 0 && MachineTime() - sOtherAsked > WAY_KEEP) {
        sOtherAsked = MachineTime();
        searchAsk(sOtherWay);
    }
}

/* netGameTick
   WHAT IT DOES: a sixtieth of a second of the connection: takes what came, sends what is due
   HOW: called before each tick, in the menus as in a race; in a race netGameSend sends the inputs
   entry: nothing; exit: sState */
void netGameTick(void) {
    s32 i;
    s32 all;

    nearbyTick();
    if (sState == NET_OFF) {
        return;
    }
    takeAll();
    if (sState == NET_OFF) {
        return;
    }
    if (sState == NET_SEARCH) {
        searchTick();
        return;
    }
    if (sState == NET_JOINING) {
        if (sFrame++ % JOIN_EVERY == 0) {
            sendJoin();
        }
        if (MachineTime() - sSince > JOIN_TIME) {
            gameClose(NET_WHY_LOST);
        }
        return;
    }
    checkSilence();
    if (sState == NET_OFF) {
        return;
    }
    if (sHost && sState == NET_LOADING) {
        all = TRUE;
        for (i = 1; i < sCount; i++) {
            if (!sPlayers[i].gone && sPeers[i].loaded != sRace) {
                all = FALSE;
            }
        }
        if (all) {
            sRunning = TRUE;
            netRaceStart();
            stateSet(NET_RACING);
            sFrame = 0;
        }
    }
    if (sHost) {
        for (i = 1; i < sCount; i++) {
            sPlayers[i].ping = sPeers[i].trip == NONE ? 0 : (sPeers[i].trip + 500) / 1000;
        }
    }
    if (sFrame++ % LOBBY_EVERY == 0) {
        if (sHost) {
            for (i = 1; i < sCount; i++) {
                if (!sPlayers[i].gone) {
                    sendLobby(i);
                }
            }
        } else {
            sendHere();
        }
    }
    /* the race is over here, but others may still need its last inputs */
    if (sLoaded != 0 && sOver && sOverAt != 0 && sState == NET_LOBBY && MachineTime() - sOverAt < AFTER_RACE &&
        sEnded != sLoaded) {
        netGameSend();
    }
}

/* ---- for netrace.c ---- */

void netGamePoll(void) {
    if (netTestRuns()) {
        netTestPoll();
        return;
    }
    if (sLeave) {
        netRaceEnd();
        netGameLeave();
        return;
    }
    if (sEndRace) {
        sEndRace = FALSE;
        sEnded = sLoaded;
        raceLeave(FALSE);
        return;
    }
    if (sOverAt != 0 && !sHost && MachineTime() - sOverAt > AFTER_RACE) {
        raceLeave(FALSE);
    }
}

/* netGameTicks
   WHAT IT DOES: how many ticks of the race are due in this frame, so that all machines are at the same one
   HOW: small differences are made good by moving the clock, which nobody sees; only one that is far off
   leaves a tick out or runs several
   entry: the next tick; exit: 0 or more */
s32 netGameTicks(s32 tick) {
    f32 off;
    s32 shift;

    if (sHost || !sAheadKnown || netTestRuns()) {
        return 1;
    }
    off = tick - ((MachineTime() - sBase) / TICK + sAhead);
    shift = off * TICK * SHIFT_PART;
    if (shift > SHIFT_MOST) {
        shift = SHIFT_MOST;
    }
    if (shift < -SHIFT_MOST) {
        shift = -SHIFT_MOST;
    }
    if (off > 0.25f || off < -0.25f) {
        MachineClockShift(shift);
    }
    if (off > STEP_FAR) {
        return sFrame % 3 != 0;
    }
    if (off < -4.0f * STEP_FAR) {
        return 5;
    }
    if (off < -STEP_FAR) {
        return 2;
    }
    return 1;
}

NetInput netGameOwnInput(s32 tick, NetInput held) {
    NetInput input;

    if (netAutoInput(tick, &input) || netTestInput(tick, &input)) {
        return input;
    }
    return netOverlayInput(held);
}

void netGameSend(void) {
    s32 i;

    if (netTestRuns() || sLoaded == 0) {
        return;
    }
    if (!sHost) {
        sendRace(&sPeers[0]);
        return;
    }
    for (i = 1; i < sCount; i++) {
        if (!sPlayers[i].gone && sPeers[i].racer < sSetup.players && sPeers[i].loaded == sLoaded &&
            sPeers[i].over != sLoaded) {
            sendRace(&sPeers[i]);
        }
    }
}

/* a sixtieth of a second of a race over the network, and what follows when it is over */
void netGameRace(void) {
    if (netRaceFrame()) {
        if (netTestRuns()) {
            netRaceEnd();
            netTestTell();
        } else if (netRaceIsOn()) {
            raceLeave(TRUE);
        }
        return;
    }
    netTestHashes();
}

/* before each frame: a race is loaded here, where nothing of the frame has begun */
void netGameFrame(void) {
    netTestPlay();
    netGameTick();
    if (sState == NET_STARTING && netMenuIsAway()) {
        netGameLoad();
    }
}
