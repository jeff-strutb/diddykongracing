/* netrace.cpp: what a race of several consoles needs beside the race itself: how often each racer tells the others
   where he is, what is done when a player drops out, the message when the connection is lost, and the packets that
   go straight to the object they are meant for. Before it the makers of the two modes that drive on a track. */
#include "ds.h"
#include "nitro.h"
#include "random.h"
#include "menuparts.h"

#define PLAYERS 8
#define LAPS 3
#define NOBODY -1
#define TIME_NONE -1

/* the kinds of packet, bits 0 to 5 of the first byte; bits 6 and 7 say how it is sent */
enum {
    PACKET_RACER_9 = 0x09, PACKET_RACER_A, PACKET_RACER_B, PACKET_RACER_C,
    PACKET_OBJECT_10 = 0x10, PACKET_RACER_11, PACKET_RACER_12, PACKET_RESULT, PACKET_TOUCH_PLATE, PACKET_OBJECT_15,
    PACKET_RACER_17 = 0x17, PACKET_BALLOON,
    PACKET_OBJECT_24 = 0x24, PACKET_TARGET, PACKET_OBJECT_2B = 0x2B, PACKET_RACER_2C, PACKET_OBJECT_2D
};

/* What the network code sees of a racer. */
struct NetRacer : Actor {
    virtual s32 getAreas(void *course, s16 **areas); /* +20: the parts of the course he is in */
    virtual void v24(); virtual void v28(); virtual void v2C();
    virtual void v30(); virtual void v34(); virtual void v38(); virtual void v3C();
    virtual void v40(); virtual void v44(); virtual void v48(); virtual void v4C();
    virtual void v50(); virtual void v54(); virtual void v58(); virtual void v5C();
    virtual void v60(); virtual void v64(); virtual void v68();
    virtual void sendState(s32 to, s32 toAll);  /* +6C */
    virtual void sendMove(s32 to, s32 toAll);   /* +70: the short one between two states */
    u8 pad48[0x34];
    s32 lapTimes[LAPS];                         /* 7C */
    s16 lap;                                    /* 88 */
    u8 pad8A[2];
    s8 place;                                   /* 8C */
    s8 finalPlace;                              /* 8D */
    u8 pad8E[6];
    s32 totalTime;                              /* 94 */
    u8 pad98[0x10];
    u8 finishTold;                              /* A8: its times came from its own machine */
    u8 finished;                                /* A9 */
    u8 padAA[0x11E];
    u8 visible : 1;                             /* 1C8 */
    u8 : 7;
    u8 retired;                                 /* 1C9: 1 or 2 */
    u8 pad1CA[0x56];
    s32 lives;                                  /* 220 */
    s32 outTime;                                /* 224: when the last one went */
    u8 pad228[0x628];
    s32 sentAt[PLAYERS];                        /* 850: frame of the last state sent to each console */
    u16 sendEvery[PLAYERS];                     /* 870: frames from one state to the next */
    u8 pad880[0x2C];
    s32 player;                                 /* 8AC: the console that drives him */
};
/* angle of an actor, where a racer keeps it */
#define ACTOR_ANGLE(actor) (*(s32 *) ((u8 *) (actor) + 0x3C))

struct NetRace {
    virtual void start();                       /* +00 */
    virtual void update();                      /* +04 */
    virtual void reset();                       /* +08 */
    s32 kind;                                   /* 04: 1 one console, 5 several */
    Sprite *signal;                             /* 08: how good the connection is */
    SpriteGroup sprites;                        /* 0C */
    Sprite *reason;                             /* 18 */
    Sprite *prompt;                             /* 1C */
    s32 message;                                /* 20: why it ended */
    u32 shownAt;                                /* 24 */
    u16 line[50];                               /* 28: "... has left" */
    u32 targets[PLAYERS];                       /* 8C: whom the racer of each console aims at */
};

struct GameMode { u8 pad000[0x8CC]; s32 closedAt; };      /* when all were in or the time was up, -1 before */
typedef struct { u8 open; u8 pad01[3]; s32 left; } NetPlayers;
typedef struct { u8 pad00[0x1C]; u8 gone; u8 pad1D[0x2B]; } PlayerRecord;
typedef struct { fx32 distance; s32 every; } SendRate;
typedef struct { void *bits; s32 at; } BitReader;
typedef void (*PacketHandler)(NetRace *self, u8 *packet);
struct View { virtual void v00(); virtual void stop(); };

extern "C" {
extern u8 vtNetRace[];                        /* of NetRace */
extern NetRacer *gRacers[PLAYERS];           /* the racers */
extern Random gRandom;
extern void *gNet;                        /* the network */
extern void *gTrack;                        /* the course */
extern s32 gLevel;                          /* the kind of race */
extern s32 gVehicle;
extern struct View *gCourseBar;
extern s32 gFrame;                          /* frames since the start of the mode */
extern u32 gTime;                          /* frames since the console was switched on */
extern u8 gConnectionLost;                           /* the connection has failed */
extern u8 gIsDownloaded;                           /* the game was loaded from another console */
extern u8 gOverInternet;                           /* over the internet */
extern s32 gNetError;                          /* what ended the connection, 0 while it stands */
extern NetPlayers gNetPlayersLeft;
extern u16 gNetPlayerNames[PLAYERS][11];             /* the names */
extern PlayerRecord gameChoices[PLAYERS];
extern const SendRate netSendRates[3];
extern const u16 netNameSpace[];                  /* a space */

s32 vecDistanceSquared(const Vec *a, const Vec *b);
fx32 fxSinCos(s32 angle, fx32 *sine);
s32 sceneIsRace(s32 kind);
s32 trackDrawIsSeen(void *course, s32 from, s32 to);
void netSessionClose(void);
s32 netSessionUpdate(void);
void netSessionReset(void);
s32 netSessionIsHosting(void);
s32 netSessionIsJoined(void);
s32 netSessionCountOthers(void);
void netSessionGetName(s32 player, u16 *name);
s32 netSessionIsConnected(s32 player);
s32 netSessionGetStrength(void);
void wirelessShowErrors(s32 on);
void netMessagesPost(void *net, void *packet, s32 size, s32 to);
void netMessagesListen(void *net, s32 kind, PacketHandler handler, void *self);
void netMessagesUnlisten(void *net, s32 kind, PacketHandler handler);
Actor *objectListMake(void *actors, s32 kind, s32 where, fx32 x, fx32 y, fx32 z, s32 id);
Actor *objectListFindId(void *actors, s32 id);
fx32 bitStreamReadFx(BitReader *reader, s32 whole, s32 bits);
u32 bitsRead(void *bits, s32 at, s32 count, s32 isSigned);
void bitsWrite(void *bits, s32 at, s32 value, s32 count);
void bitStreamInit(BitReader *reader, void *bits);
void bitStreamSeek(BitReader *reader, s32 count);
void musicStop(s32 frames);
void soundStopAll(void);
void racerGiveToComputer(NetRacer *self, s32 a);
void racerHide(NetRacer *self);
s32 sceneIsArena(s32 kind);
s32 sceneIsCoinRace(s32 kind);
void gameLeaveNet(void);
void gameSetNextScene(s32 mode);
void freezeAdd(s32 a, s32 b);
s32 gameSceneGetFade(struct GameMode *self, s32 screen);
void sceneMakerDestroy(void *self);
void nameTagsHide(void);
struct Hud *hudGet(void);
void hudRemoveAll(struct Hud *self);
void hudSendTo(s32 kind, s32 owner, s32 what, s32 value);
s32 playersAreMany(void);
s32 playersGetLocal(void);
s32 playersGetLocalSlot(void);
void *raceInit(void *self);
s32 raceAnyFinished(struct GameMode *self, s32 a);
void raceHideTitle(struct GameMode *self);
void boostGatePlace(Actor *self, const Vec *speed, s32 a);
void arenaClearIntro(struct GameMode *self);
void *hubInit(void *self);

void netRaceSetRates(NetRace *self);
void netRaceDropPlayer(NetRace *self, u16 player);
void netRaceReceiveObject10(NetRace *self, u8 *packet);
void netRaceReceiveRacer11(NetRace *self, u8 *packet);
void netRaceReceiveRacer12(NetRace *self, u8 *packet);
void netRaceReceiveResult(NetRace *self, u8 *packet);
void netRaceReceiveTouchPlate(NetRace *self, u8 *packet);
void netRaceReceiveObject15(NetRace *self, u8 *packet);
void netRaceReceiveObject2B(NetRace *self, u8 *packet);
void netRaceReceiveRacer(NetRace *self, u8 *packet);
void netRaceReceiveRacer17(NetRace *self, u8 *packet);
void netRaceReceiveBalloon(NetRace *self, u8 *packet);
void netRaceReceiveObject24(NetRace *self, u8 *packet);
void netRaceReceiveObject2D(NetRace *self, u8 *packet);
void netRaceReceiveTarget(NetRace *self, u8 *packet);
void netRaceReceiveRacer2C(NetRace *self, u8 *packet);
void netRaceDeliver(u8 *packet, s32 id);

/* @implements main:02053B0C ds raceMakerDestroy */
void *raceMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements main:02053B18 ds hubMakerDestroy */
void *hubMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements main:02053B24 ds hubMakerMake
   the mode in which one drives about in the worlds between the races */
void *hubMakerMake(void)
{
    void *mode = objectNew(0x6A0);
    if (mode != NULL)
        mode = hubInit(mode);
    return mode;
}

/* @implements main:02053B38 ds raceMakerMake */
void *raceMakerMake(void)
{
    void *mode = objectNew(0x938);
    if (mode != NULL)
        mode = raceInit(mode);
    return mode;
}

/* @implements main:02053B50 ds netRaceInit */
NetRace *netRaceInit(NetRace *self)
{
    *(void **) self = vtNetRace;
    spriteListInit(&self->sprites);
    gNetError = 0;
    wirelessShowErrors(0);
    for (s32 i = 0; i < PLAYERS; i++)
        self->targets[i] = NOBODY;
    gNetPlayersLeft.open = 1;
    return self;
}

/* @implements main:02053B94 ds netRaceDestroy */
NetRace *netRaceDestroy(NetRace *self)
{
    *(void **) self = vtNetRace;
    if (gNet != NULL) {
        netMessagesUnlisten(gNet, PACKET_OBJECT_10, netRaceReceiveObject10);
        netMessagesUnlisten(gNet, PACKET_RACER_11, netRaceReceiveRacer11);
        netMessagesUnlisten(gNet, PACKET_RACER_12, netRaceReceiveRacer12);
        netMessagesUnlisten(gNet, PACKET_RESULT, netRaceReceiveResult);
        netMessagesUnlisten(gNet, PACKET_TOUCH_PLATE, netRaceReceiveTouchPlate);
        netMessagesUnlisten(gNet, PACKET_OBJECT_15, netRaceReceiveObject15);
        netMessagesUnlisten(gNet, PACKET_RACER_9, netRaceReceiveRacer);
        netMessagesUnlisten(gNet, PACKET_RACER_A, netRaceReceiveRacer);
        netMessagesUnlisten(gNet, PACKET_RACER_B, netRaceReceiveRacer);
        netMessagesUnlisten(gNet, PACKET_RACER_C, netRaceReceiveRacer);
        netMessagesUnlisten(gNet, PACKET_RACER_17, netRaceReceiveRacer17);
        netMessagesUnlisten(gNet, PACKET_BALLOON, netRaceReceiveBalloon);
        netMessagesUnlisten(gNet, PACKET_OBJECT_24, netRaceReceiveObject24);
        netMessagesUnlisten(gNet, PACKET_OBJECT_2D, netRaceReceiveObject2D);
        netMessagesUnlisten(gNet, PACKET_TARGET, netRaceReceiveTarget);
        netMessagesUnlisten(gNet, PACKET_OBJECT_2B, netRaceReceiveObject2B);
        netMessagesUnlisten(gNet, PACKET_RACER_2C, netRaceReceiveRacer2C);
        wirelessShowErrors(1);
    }
    spriteListDestroy(&self->sprites);
    return self;
}

/* @implements main:02053CC0 ds netRaceStart */
void netRaceStart(NetRace *self)
{
    netMessagesListen(gNet, PACKET_OBJECT_10, netRaceReceiveObject10, self);
    netMessagesListen(gNet, PACKET_RACER_11, netRaceReceiveRacer11, self);
    netMessagesListen(gNet, PACKET_RACER_12, netRaceReceiveRacer12, self);
    netMessagesListen(gNet, PACKET_RESULT, netRaceReceiveResult, self);
    netMessagesListen(gNet, PACKET_TOUCH_PLATE, netRaceReceiveTouchPlate, self);
    netMessagesListen(gNet, PACKET_OBJECT_15, netRaceReceiveObject15, self);
    netMessagesListen(gNet, PACKET_RACER_9, netRaceReceiveRacer, self);
    netMessagesListen(gNet, PACKET_RACER_A, netRaceReceiveRacer, self);
    netMessagesListen(gNet, PACKET_RACER_B, netRaceReceiveRacer, self);
    netMessagesListen(gNet, PACKET_RACER_C, netRaceReceiveRacer, self);
    netMessagesListen(gNet, PACKET_RACER_17, netRaceReceiveRacer17, self);
    netMessagesListen(gNet, PACKET_BALLOON, netRaceReceiveBalloon, self);
    netMessagesListen(gNet, PACKET_OBJECT_24, netRaceReceiveObject24, self);
    netMessagesListen(gNet, PACKET_OBJECT_2D, netRaceReceiveObject2D, self);
    netMessagesListen(gNet, PACKET_TARGET, netRaceReceiveTarget, self);
    netMessagesListen(gNet, PACKET_OBJECT_2B, netRaceReceiveObject2B, self);
    netMessagesListen(gNet, PACKET_RACER_2C, netRaceReceiveRacer2C, self);
    SPRITE_DROP(self->signal);
    SPRITE_DROP(self->reason);
    SPRITE_DROP(self->prompt);
}

/* the console that drives a racer */
static inline s32 netRacerGetPlayer(NetRacer *racer)
{
    return racer->player;
}

/* the result of a racer that this console drives, to all the others */
static inline void netRaceSendResult(s32 slot, s32 place, s32 total, s32 *laps, s32 retired)
{
    struct { u8 kind; u8 bits[14]; } packet;
    packet.kind = PACKET_RESULT;
    packet.kind |= 0x40;
    packet.kind |= 0x80;
    MI_CpuFill8(packet.bits, 0, sizeof(packet.bits));
    bitsWrite(packet.bits, 0, slot, 3);
    bitsWrite(packet.bits, 3, place, 3);
    bitsWrite(packet.bits, 6, total, 26);
    bitsWrite(packet.bits, 0x20, *laps++, 26);
    bitsWrite(packet.bits, 0x3A, *laps++, 26);
    bitsWrite(packet.bits, 0x54, *laps, 26);
    bitsWrite(packet.bits, 0x55, retired, 2);
    netMessagesPost(gNet, &packet, sizeof(packet), 0xFFFF);
}

/* @implements main:02053E20 ds netRaceUpdate
   each frame of a race of several consoles: sends the state of the racer driven here, closes his race, and drops the
   players who are no longer there */
void netRaceUpdate(NetRace *self)
{
    if (gOverInternet)
        netRaceSetRates(self);

    s32 last = NOBODY;                          /* of those who are in, unless one has no time */
    if (netSessionIsHosting() && gScene->closedAt != -1) {
        for (s32 i = 0; i < PLAYERS; i++) {
            if (gRacers[i] != NULL && netSessionIsConnected(i)) {
                if (gRacers[i]->totalTime == TIME_NONE) {
                    last = NOBODY;
                    break;
                }
                if (last == NOBODY || gRacers[i]->totalTime > gRacers[last]->totalTime)
                    last = i;
            }
        }
    }

    for (s32 i = 0; i < PLAYERS; i++) {
        if (gRacers[i] != NULL && playersGetLocalSlot() == netRacerGetPlayer(gRacers[i])) {
            if (gOverInternet) {
                for (s32 k = 0; k < PLAYERS; k++) {
                    if (gRacers[k] != NULL && playersGetLocalSlot() != netRacerGetPlayer(gRacers[k])) {
                        s32 age = gFrame - gRacers[i]->sentAt[k];
                        if (age >= gRacers[i]->sendEvery[k])
                            gRacers[i]->sendState(k, 0);
                        else if (age == gRacers[i]->sendEvery[k] >> 1)
                            gRacers[i]->sendMove(k, 0);
                    }
                }
            } else {
                s32 age = gFrame - gRacers[i]->sentAt[0];
                if (age >= 4)
                    gRacers[i]->sendState(0, 1);
                else if (age == 2)
                    gRacers[i]->sendMove(0, 1);
            }
            /* closes his race: with his own times after three laps; when the time is up with a time made up from that of
               the last one who came in and the places between them */
            BOOL done = FALSE;
            struct GameMode *mode = gScene;
            if (!sceneIsRace(gLevel))
                continue;
            if (!gRacers[i]->finished && gRacers[i]->lap > LAPS) {
                gRacers[i]->totalTime = 0;
                for (s32 k = 0; k < LAPS; k++)
                    gRacers[i]->totalTime += gRacers[i]->lapTimes[k];
                gRacers[i]->finalPlace = gRacers[i]->place;
                gRacers[i]->finished = 1;
                gRacers[i]->finishTold = 1;
                done = TRUE;
            } else if (mode->closedAt != -1 && !gRacers[i]->finished) {
                if (last != NOBODY) {
                    s32 behind = gRacers[i]->place - gRacers[last]->finalPlace;
                    gRacers[i]->totalTime = gRacers[last]->totalTime + behind * 300 + (s32) randomBelow(&gRandom, 150);
                } else {
                    gRacers[i]->totalTime = TIME_NONE;
                }
                gRacers[i]->finalPlace = gRacers[i]->place;
                gRacers[i]->finished = 1;
                gRacers[i]->finishTold = 1;
                for (s32 k = gRacers[i]->lap - 1; k < LAPS; k++) {
                    if (k >= 0)
                        gRacers[i]->lapTimes[k] = TIME_NONE;
                }
                done = TRUE;
            }
            if (done) {
                if (gRacers[i]->retired ? 1 : 0) {
                    gRacers[i]->totalTime = TIME_NONE;
                    gRacers[i]->finalPlace = -1;
                    for (s32 k = 0; k < LAPS; k++)
                        gRacers[i]->lapTimes[k] = TIME_NONE;
                }
                NetRacer *racer = gRacers[i];
                netRaceSendResult(i, racer->finalPlace, racer->totalTime, racer->lapTimes, racer->retired ? 1 : 0);
            }
        } else if (sceneIsRace(gLevel)) {
            if (i != playersGetLocal() && gRacers[i] != NULL && !netSessionIsConnected(i) &&
                !(gRacers[i]->retired ? 1 : 0) && !gameChoices[i].gone) {
                netRaceDropPlayer(self, i);
                gameChoices[i].gone = 1;
            }
        } else if (sceneIsArena(gLevel) || sceneIsCoinRace(gLevel)) {
            if (i != playersGetLocal() && gRacers[i] != NULL && !netSessionIsConnected(i) && gRacers[i]->visible)
                netRaceDropPlayer(self, i);
        }
    }
    spriteListDraw(&self->sprites);
}

/* @implements main:02054258 ds netRaceSetRates
   over the internet: how often each other console hears of the racer driven here. Every 6 frames when its racer aims
   at him or is near, less often with the distance, every 20 frames when that one cannot see him. */
void netRaceSetRates(NetRace *self)
{
    for (s32 i = 0; i < PLAYERS; i++) {
        if (gRacers[i] == NULL)
            continue;
        s32 player = gRacers[i]->player;
        if (player != playersGetLocal())
            continue;
        for (s32 k = 0; k < PLAYERS; k++) {
            if (gRacers[k] == NULL)
                continue;
            s32 other = gRacers[k]->player;
            if (other == playersGetLocal())
                continue;
            BOOL isBehind = FALSE;
            BOOL isHidden = TRUE;
            BOOL isTarget = FALSE;
            s32 rate = 0;
            if (i == self->targets[k])
                isTarget = TRUE;
            fx32 distance = vecDistanceSquared(&gRacers[k]->pos, &gRacers[i]->pos);
            if (!isTarget && distance > 16 * FX_ONE) {
                Vec ahead, way;
                ahead.y = 0;
                ahead.z = fxSinCos(ACTOR_ANGLE(gRacers[k]), &ahead.x);
                VEC_Subtract(&gRacers[k]->pos, &gRacers[i]->pos, &way);
                if (VEC_DotProduct(&way, &ahead) < 0)
                    isBehind = TRUE;
            }
            if (!isTarget && !isBehind) {
                s16 *mine, *his;
                s32 mineCount = gRacers[i]->getAreas(gTrack, &mine);
                s32 hisCount = gRacers[k]->getAreas(gTrack, &his);
                for (s32 a = 0; a < mineCount; a++) {
                    for (s32 b = 0; b < hisCount; b++) {
                        if (trackDrawIsSeen(gTrack, his[b], mine[a])) {
                            isHidden = FALSE;
                            break;
                        }
                    }
                }
            }
            if (!isTarget && !isBehind && !isHidden) {
                for (u32 a = 0; a < 3; a++) {
                    if (distance > netSendRates[a].distance)
                        rate = a;
                }
            }
            if (isTarget)
                gRacers[i]->sendEvery[k] = 6;
            else if (isBehind || isHidden)
                gRacers[i]->sendEvery[k] = 20;
            else
                gRacers[i]->sendEvery[k] = netSendRates[rate].every;
        }
    }
}

/* @implements main:02054444 ds netRaceReset */
void netRaceReset(NetRace *self)
{
    spriteListRemoveAll(&self->sprites, 1);
    self->signal = NULL;
}

/* @implements main:02054458 ds netRaceDropPlayer
   a player has left: in a race the computer drives on for him, elsewhere his racer is out */
void netRaceDropPlayer(NetRace *self, u16 player)
{
    if (gNetPlayersLeft.open) {
        gNetPlayersLeft.left |= 1 << player;
        if (sceneIsRace(gLevel)) {
            if (netSessionIsHosting()) {
                racerGiveToComputer(gRacers[player], 0);
                gRacers[player]->player = playersGetLocal();
            }
            if (gRacers[player]->place != 0 && raceAnyFinished(gScene, 0))
                gRacers[player]->retired = 2;
            else
                gRacers[player]->retired = 1;
        } else if (sceneIsArena(gLevel) || sceneIsCoinRace(gLevel)) {
            gRacers[player]->lives = 0;
            gRacers[player]->outTime = 0;
            hudSendTo(0x1C, player, 5, 0);
            racerHide(gRacers[player]);
        }
    }
}

/* @implements main:02054520 ds netRaceNextLeft
   the line for the next player who has left, none when all were told */
u16 *netRaceNextLeft(NetRace *self)
{
    if (gNetPlayersLeft.left == 0)
        return NULL;
    s32 player = libLowestBitIndex((u16) gNetPlayersLeft.left);
    gNetPlayersLeft.left &= ~(1 << player);
    textCopy(gNetPlayerNames[player], self->line);
    textAppend(netNameSpace, self->line, 100);
    textAppend(textGet(0xCAA, 0), self->line, 100);
    return self->line;
}

/* @implements main:0205458C ds netRaceOpen */
void netRaceOpen(NetRace *self)
{
    if (playersAreMany()) {
        self->kind = 5;
        self->start();
    } else {
        self->kind = 1;
        gNetPlayersLeft.left = 0;
    }
}

/* @implements main:020545B8 ds netRaceRun
   each frame of a mode with a track: the sign for the connection, and when that is lost the end of the race with a
   message that waits for the key A */
void netRaceRun(NetRace *self)
{
    BOOL isLost = FALSE;
    if (self->kind != 1) {
        if (playersAreMany() && !netSessionUpdate())
            isLost = TRUE;
        if (playersAreMany())
            self->update();
        if (self->signal == NULL) {
            if (gOverInternet)
                self->signal = spriteListAdd(&self->sprites, 0xD5A, 0xD5D, 0);
            else
                self->signal = spriteListAdd(&self->sprites, 0x832, 0x830, 0);
            spriteListSetOrder(&self->sprites, self->signal, 0x50, 0);
            self->signal->moveTo(246 << 12, 182 << 12);
        }
        if (self->signal != NULL)
            spriteSetFrame(self->signal, 3 - netSessionGetStrength());

        if (gNetError == 0 && gNetPlayersLeft.open) {
            if (isLost || gConnectionLost) {
                gNetError = 5;
                self->message = 0x918;
                return;
            }
            if (!netSessionIsJoined() && !netSessionIsHosting()) {
                gNetError = 3;
                self->message = 0x916;
                return;
            }
            if (netSessionIsHosting() && !netSessionCountOthers()) {
                gNetError = 4;
                self->message = 0x917;
                netSessionReset();
            }
            return;
        }
        if (gameSceneIsWiping(gScene) || !gNetPlayersLeft.open)
            return;

        freezeAdd(4, 1);
        if (gameSceneGetFade(gScene, 0) > -8)
            G2_SetBlendBrightness(9, -8);
        if (gameSceneGetFade(gScene, 1) > -8)
            G2S_SetBlendBrightness(0x1F, -8);
        if (self->reason == NULL) {
            if (sceneIsRace(gLevel))
                raceHideTitle(gScene);
            else if (sceneIsArena(gLevel) || sceneIsCoinRace(gLevel))
                arenaClearIntro(gScene);
            hudRemoveAll(hudGet());
            nameTagsHide();
            if (gCourseBar != NULL)
                gCourseBar->stop();
            spriteListClean(gSprites);
            musicStop(0);
            soundStopAll();
            self->reason = spriteListAddText(gSprites, textGet(self->message, 0), 2, 0);
            textSpriteCentreAt(self->reason, 128, 80);
            spriteListSetOrder(gSprites, self->reason, 0x50, 0);
            Message prompt;
            gameTextInit(&prompt, textGet(gIsDownloaded ? 0x1184 : 0xF01, 0));
            gameTextWrap(&prompt, 216, 2);
            self->prompt = spriteListAddText(gSprites, prompt.chars, 0x202, 0);
            textSpriteCentreAt(self->prompt, 128, 120);
            spriteListSetOrder(gSprites, self->prompt, 0x50, 0);
            self->shownAt = gTime;
            gameTextDestroy(&prompt);
        }
        BOOL goOn = gTime - self->shownAt > 60 && (gPad.pressed & KEY_A);
        if (goOn) {
            if (gOverInternet) {
                gameLeaveNet();
                gameSetNextScene(0xD);
            } else {
                netSessionClose();
            }
        }
        if (!playersAreMany() || (isLost && goOn)) {
            if (gIsDownloaded) {
                PM_ForceToPowerOff();
            } else {
                gameLeaveNet();
                gameSetNextScene(9);
            }
        }
    }
}

/* @implements main:020548A0 ds netRaceReadNames */
void netRaceReadNames(void)
{
    for (s32 i = 0; i < PLAYERS; i++) {
        if (netSessionIsConnected(i))
            netSessionGetName(i, gNetPlayerNames[i]);
    }
}

/* The packets: each holds the number of the object it is for, and that object reads the rest. */

/* @implements main:020548C8 ds netRaceReceiveObject10 */
void netRaceReceiveObject10(NetRace *self, u8 *packet)
{
    netRaceDeliver(packet, *(s32 *) (packet + 4));
}

/* @implements main:020548D4 ds netRaceReceiveRacer11 */
void netRaceReceiveRacer11(NetRace *self, u8 *packet)
{
    netRaceDeliver(packet, bitsRead(packet + 1, 0, 3, 0));
}

/* @implements main:020548F0 ds netRaceReceiveRacer12 */
void netRaceReceiveRacer12(NetRace *self, u8 *packet)
{
    netRaceDeliver(packet, bitsRead(packet + 1, 0, 3, 0));
}

/* @implements main:0205490C ds netRaceReceiveResult */
void netRaceReceiveResult(NetRace *self, u8 *packet)
{
    netRaceDeliver(packet, bitsRead(packet + 1, 0, 3, 0));
}

/* @implements main:02054928 ds netRaceReceiveTouchPlate */
void netRaceReceiveTouchPlate(NetRace *self, u8 *packet)
{
    netRaceDeliver(packet, bitsRead(packet + 1, 3, 12, 0));
}

/* @implements main:02054944 ds netRaceReceiveObject15 */
void netRaceReceiveObject15(NetRace *self, u8 *packet)
{
    netRaceDeliver(packet, bitsRead(packet + 1, 0, 10, 0));
}

/* @implements main:02054960 ds netRaceReceiveObject2B */
void netRaceReceiveObject2B(NetRace *self, u8 *packet)
{
    netRaceDeliver(packet, bitsRead(packet + 1, 0, 10, 0));
}

/* @implements main:0205497C ds netRaceReceiveRacer */
void netRaceReceiveRacer(NetRace *self, u8 *packet)
{
    netRaceDeliver(packet, bitsRead(packet + 1, 0, 3, 0));
}

/* @implements main:02054998 ds netRaceReceiveRacer17 */
void netRaceReceiveRacer17(NetRace *self, u8 *packet)
{
    u8 player = bitsRead(packet + 1, 0, 3, 0);
    netRaceDeliver(packet, player);
}

/* @implements main:020549B4 ds netRaceReceiveBalloon
   makes an object of kind 0x14E as another console has made it: number, place and speed */
void netRaceReceiveBalloon(NetRace *self, u8 *packet)
{
    Vec speed;
    BitReader where;
    bitStreamInit(&where, packet + 1);
    bitStreamSeek(&where, 32);
    fx32 x = bitStreamReadFx(&where, 9, 20);
    fx32 z = bitStreamReadFx(&where, 9, 20);
    fx32 y = bitStreamReadFx(&where, 9, 20);
    BitReader how;
    bitStreamInit(&how, packet + 1);
    bitStreamSeek(&how, 92);
    speed.x = bitStreamReadFx(&how, 9, 20);
    speed.z = bitStreamReadFx(&how, 9, 20);
    speed.y = bitStreamReadFx(&how, 9, 20);
    Actor *actor = objectListMake(gObjects, 0x14E, 4, x, y, z, bitsRead(packet + 1, 0, 32, 0));
    boostGatePlace(actor, &speed, gVehicle != 2 ? 1 : 0);
}

/* @implements main:02054A68 ds netRaceReceiveObject24 */
void netRaceReceiveObject24(NetRace *self, u8 *packet)
{
    netRaceDeliver(packet, *(s32 *) (packet + 4));
}

/* @implements main:02054A74 ds netRaceReceiveObject2D */
void netRaceReceiveObject2D(NetRace *self, u8 *packet)
{
    netRaceDeliver(packet, *(s32 *) (packet + 4));
}

/* @implements main:02054A80 ds netRaceReceiveTarget */
void netRaceReceiveTarget(NetRace *self, u8 *packet)
{
    self->targets[packet[1]] = (s8) packet[2];
}

/* @implements main:02054A90 ds netRaceDeliver */
void netRaceDeliver(u8 *packet, s32 id)
{
    Actor *actor = objectListFindId(gObjects, id);
    if (actor != NULL)
        actor->receive(packet);
}

/* @implements main:02054AB0 ds netRaceReceiveRacer2C */
void netRaceReceiveRacer2C(NetRace *self, u8 *packet)
{
    netRaceDeliver(packet, bitsRead(packet + 1, 0, 3, 0));
}
}
