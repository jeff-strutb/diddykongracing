/* arenaRace.cpp: the racers of the arena's games: where they start, who is heard, their order, the coins they bring home, the coins of
   the races for coins, and what the other machines tell of them. */
#include "ds.h"
#include "nitro.h"
#include "arena.h"

extern "C" {

#define ARENA_NEAR 2                    /* so many others are heard */
#define ARENA_NEAR_DISTANCE 0x100000    /* and not from farther than this, squared */
#define ARENA_TREASURE_TO_WIN 10
#define ARENA_COINS_MADE 40
#define BALLOONS_AT_START 4

typedef struct { s32 player; fx32 distance; } ArenaNear;

extern u8 vtArena[];

void bgSetDestroy(void *textures);
void trackPartsDestroy(void *track);
void cameraControlDrop(ArenaCameras *self);
void cameraControlDestroy(void *cameras);
void cameraControlChange(ArenaCameras *self, IntroCamera *camera, s32 how, fx32 speed, s32 a);
IntroCamera *orbitCameraInit(void *self, ArenaRacer *racer, fx32 height, s32 angle, fx32 distance, fx32 a, void *ground);
void netSessionCountOthers(void);
void netMessagesUnlisten(void *net, s32 kind, void *function);
void spawnerDestroy(void *setups);
void objectListDestroy(void *things);
void objectListEmpty(void *things);
void spriteListDestroy(void *sprites);
void spriteListRemoveAll(void *sprites, s32 a);
void objListsEnd(void);
void boxClear(void *font);
void vramEnd(void);
void padRemoveUser(void *buttons, InputLink *link);
void mainSceneDestroy(ArenaFrames *self);
void musicInit(s32 a);
void waterPlacesDestroy(void *nodes);
void waterPlacesUpdate(void *nodes);
void waterPlacesStir(void *nodes);
void racerPullCargo(ArenaRacer *self, Follower *balloon);
s32 racerGetObjectKind(s32 vehicle, s32 control);
void racerSetSoundOn(ArenaRacer *self, BOOL heard);
BOOL racerGetSoundOn(ArenaRacer *self);
void gameTakeTuning(s32 vehicle, s32 player);
void gameSceneDestroyBase(Arena *self);
void sceneMakerDestroy(void *self);
void nameTagsDestroy(void);
void netRaceDestroy(ArenaStream *self);
void coursePathDestroy(void *path);
s32 coursePathSide(void *path, s32 node, const Vec *at);
s32 coursePathNext(void *path, s32 node);
s32 coursePathPrevious(void *path, s32 node);
BOOL hudExists(void);
void hudRemove(void);
void mapDestroy(ArenaMap *self);
void mapHide(ArenaMap *self);
void nodeTableUnmake(void *lights);
void nodeChainClear(void *boxes);

Arena *arenaInit(Arena *self);
ThingSetup *arenaFindStart(Arena *self, s32 number);
void arenaOnEggs(Arena *self, u8 *message);
void arenaOnBank(Arena *self, u8 *message);
void arenaOnOut(Arena *self, u8 *message);
void arenaOnNew(Arena *self, u8 *message);
void arenaOnNest(Arena *self, u8 *message);
void arenaOnDrop(Arena *self, u8 *message);
void arenaOnEnd(Arena *self, u8 *message);

/* @implements ov0:020EE3F4 ds arenaFollowCourse
   the node of the course that each racer is at: the next one when it is past it, the one before when it has gone back */
void arenaFollowCourse(Arena *self)
{
    for (s32 i = 0; i < ARENA_RACERS; i++) {
        if (gRacers[i] != NULL) {
            s32 node = gRacers[i]->node;
            s32 next = coursePathNext(gCoursePath, node);
            s32 beforeNext = coursePathSide(gCoursePath, next, &gRacers[i]->pos);
            s32 beforeNode = coursePathSide(gCoursePath, node, &gRacers[i]->pos);

            if (beforeNext != 1) {
                gRacers[i]->node = next;
            } else if (beforeNode == 1) {
                gRacers[i]->node = coursePathPrevious(gCoursePath, node);
            }
        }
    }
}

/* @implements ov0:020EE464 ds arenaChooseSounds
   the player's own engine is heard and those of the two others that are nearest */
void arenaChooseSounds(Arena *self)
{
    s32 local = playersGetLocal();
    ArenaNear near[ARENA_NEAR];
    const Vec *ear;

    if (local == ARENA_RACERS) {
        return;
    }
    for (s32 i = 0; i < ARENA_RACERS; i++) {
        if (local == gNetPlaces[i]) {
            break;
        }
    }
    for (s32 i = 0; i < ARENA_NEAR; i++) {
        near[i].player = -1;
        near[i].distance = ARENA_NEAR_DISTANCE;
    }
    ear = &gRacers[local]->pos;
    for (s32 i = 0; i < (u32) gNetRacerCount; i++) {
        s32 player = gNetPlaces[i];
        ArenaRacer *racer = gRacers[player];

        if (racer != NULL) {
            const Vec *at = &racer->pos;
            Vec way;
            fx32 distance;

            if (player == local) {
                continue;
            }
            VEC_Subtract(at, ear, &way);
            distance = vecLengthSquared(&way);
            for (s32 j = 0; j < ARENA_NEAR; j++) {
                if (distance < near[j].distance) {
                    if (j == 0) {
                        near[1] = near[j];
                    }
                    near[j].player = player;
                    near[j].distance = distance;
                    break;
                }
            }
        }
    }
    for (s32 i = 0; i < ARENA_RACERS; i++) {
        if (gRacers[i] != NULL) {
            s32 id = gRacers[i]->id;

            if (id == playersGetLocal()) {
                if (!racerGetSoundOn(gRacers[i])) {
                    gRacers[i]->chooseEngine();
                    racerSetSoundOn(gRacers[i], TRUE);
                }
            } else {
                s32 j;

                for (j = 0; j < ARENA_NEAR; j++) {
                    if (i == near[j].player) {
                        break;
                    }
                }
                if (j == ARENA_NEAR && racerGetSoundOn(gRacers[i])) {
                    gRacers[i]->soundOff();
                    racerSetSoundOn(gRacers[i], FALSE);
                }
            }
        }
    }
    for (s32 i = 0; i < ARENA_NEAR; i++) {
        if (near[i].player != -1 && !racerGetSoundOn(gRacers[near[i].player])) {
            gRacers[near[i].player]->chooseEngine();
            racerSetSoundOn(gRacers[near[i].player], TRUE);
        }
    }
}

static inline void racerStop(ArenaRacer *self)
{
    racerSetSoundOn(self, FALSE);
    self->updateSound();
}

/* @implements ov0:020EE5CC ds arenaStopRacers */
void arenaStopRacers(Arena *self)
{
    for (s32 i = 0; i < ARENA_RACERS; i++) {
        if (gRacers[i] != NULL) {
            racerStop(gRacers[i]);
        }
    }
}

/* @implements ov0:020EE5FC ds arenaSortPlaces */
void arenaSortPlaces(Arena *self)
{
    for (u32 i = 0; i < gNetRacerCount - 1; i++) {
        for (u32 j = 0; j < gNetRacerCount - 1; j++) {
            if (!arenaIsBehind(gNetPlaces[j + 1], gNetPlaces[j])) {
                s32 kept = gNetPlaces[j];

                gNetPlaces[j] = gNetPlaces[j + 1];
                gNetPlaces[j + 1] = kept;
            }
        }
    }
    for (u32 i = 0; i < gNetRacerCount; i++) {
        gRacers[gNetPlaces[i]]->place = i;
    }
    arenaShowPlaces(self);
}

/* @implements ov0:020EE66C ds arenaShowPlaces
   the fields on the screen change places in pairs until each racer's is where it belongs */
void arenaShowPlaces(Arena *self)
{
    for (s32 i = 0; i < ARENA_RACERS - 1; i++) {
        if (gRacers[i] != NULL) {
            s32 other;
            s32 place;

            while (self->places[i] != (place = gRacers[i]->place)) {
                s32 kept;

                for (other = i + 1; other < ARENA_RACERS; other++) {
                    if (gRacers[other] != NULL && place == self->places[other]) {
                        break;
                    }
                }
                hudSendTo(0x1C, i, 10, other);
                kept = self->places[i];
                self->places[i] = place;
                self->places[other] = kept;
            }
        }
    }
}

static inline void arenaPlayerSetStart(ArenaPlayer *self, const ThingSetup *start)
{
    self->start.kind = start->kind;
    self->start.unread = start->unread;
    self->start.range = start->range;
    self->start.group = start->group;
    self->start.x = start->x;
    self->start.y = start->y;
    self->start.z = start->z;
    self->start.value = start->value;
    self->start.size = start->size;
}

/* @implements ov0:020EE714 ds arenaMakeRacers
   one for each player that is there, with four balloons in the games for balloons */
void arenaMakeRacers(Arena *self)
{
    s32 kind, otherKind;
    s32 count;

    gNetRacerCount = 0;
    kind = (s16) racerGetObjectKind(gVehicle, 1);
    otherKind = (s16) racerGetObjectKind(gVehicle, 3);
    if (gLevel == LEVEL_EGGS) {
        kind = 0xF9;
        otherKind = 0xFC;
    } else if (gLevel == LEVEL_BALLOONS) {
        kind = 0xF8;
        otherKind = 0xFB;
    } else if (gLevel == LEVEL_TREASURE) {
        kind = 0xF7;
        otherKind = 0xFA;
    } else if (gLevel == LEVEL_BALLOONS2) {
        kind = 0xF7;
        otherKind = 0xFA;
    }
    netSessionCountOthers();
    count = 0;
    for (s32 i = 0; i < ARENA_RACERS; i++) {
        gameChoices[i].control = 0;
        gameChoices[i].buttons = 3;
        if (playersAreMany() && netSessionIsConnected(i)) {
            if (i == playersGetLocalSlot()) {
                gameChoices[i].control = 1;
                self->localPlayer = i;
            } else {
                gameChoices[i].control = 3;
            }
        }
        if (gameChoices[i].control != 0) {
            if (playersAreMany() && !self->coinRace) {
                arenaPlayerSetStart(&gameChoices[i], arenaFindStart(self, gameChoices[i].slot));
            } else {
                arenaPlayerSetStart(&gameChoices[i], arenaFindStart(self, count));
            }
            gameTakeTuning(gVehicle, i);
            gameChoices[i].start.kind = kind;
            if (gameChoices[i].control == 3) {
                gameChoices[i].start.kind = otherKind;
            }
            gRacers[i] = (ArenaRacer *) objectListMakeFrom(self->things, &gameChoices[i].start, i);
            racerSetControl(gRacers[i], 1);
            self->places[i] = count;
            if (gLevel == LEVEL_BALLOONS || gLevel == LEVEL_BALLOONS2) {
                gRacers[i]->score = BALLOONS_AT_START;
                for (s32 j = 0; j < BALLOONS_AT_START; j++) {
                    LifeBalloon *balloon = (LifeBalloon *) objectListMake(gObjects, 0x151, 4, 0, 0, 0, j + (100 + i * 4));

                    balloon->player = i;
                    racerPullCargo(gRacers[i], balloon);
                }
            }
            count++;
        } else {
            gRacers[i] = NULL;
            if (i < ARENA_RACERS) {
                self->places[i] = -1;
            }
        }
    }
    gameChoices[playersGetLocal()].control = 1;
}

/* @implements ov0:020EE92C ds arenaFindStart */
ThingSetup *arenaFindStart(Arena *self, s32 number)
{
    ThingSetup *start;

    for (start = spawnerFindFirst(self->setups, 0xC1); start != NULL; start = spawnerFindNext(self->setups)) {
        if (start->value == number) {
            break;
        }
    }
    return start;
}

/* @implements ov0:020EE958 ds arenaMakeCoin
   the next coin of a race for coins, at any place but the last one's */
void arenaMakeCoin(Arena *self)
{
    s32 place;

    do {
        place = randomBelow(&gRandom, self->coinPlaces);
    } while (place == self->lastCoinPlace);
    self->coinsMade++;
    if (self->coinsMade <= ARENA_COINS_MADE) {
        s32 id = objectNewId(playersGetLocal());
        MessageNew message;

        arenaPutCoin(self, place, id);
        messageNewMake(&message, place, id);
        NET_SEND(message, NET_EVERYBODY);
    }
}

/* @implements ov0:020EEA14 ds arenaPutCoin */
void arenaPutCoin(Arena *self, s32 place, s32 id)
{
    ThingSetup *setup;
    Thing *coin;

    setup = spawnerFindFirst(gSetups, 0x75);
    while (setup != NULL && setup->value != place) {
        setup = spawnerFindNext(gSetups);
    }
    coin = (Thing *) objectListFindId(gObjects, id);
    if (coin != NULL) {
        coin->setup = setup;
        arenaCoinReset((CoinThing *) coin);
    } else {
        objectListMakeFrom(gObjects, setup, id);
    }
    self->lastCoinPlace = place;
}

/* @implements ov0:020EEA74 ds arenaWatchLater
   a player who is out watches the others after so many frames */
void arenaWatchLater(Arena *self, s32 frames)
{
    self->watchFrom = frames + gFrame;
    self->input.mask = 0xC0;
}

static inline void messageWatchMake(MessageWatch *self, u8 player, s8 watched)
{
    self->head = 0x25;
    self->head |= 0x40;
    self->head |= 0x80;
    self->player = player;
    self->watched = watched;
}

/* @implements ov0:020EEA94 ds arenaWatchOthers
   up and down go from one to the next who is still in the game; the one watched is told */
void arenaWatchOthers(Arena *self)
{
    if (gFrame > self->watchFrom) {
        s32 step;

        if (self->watchCamera == NULL) {
            void *camera;

            heapNameNext(0x18);
            camera = objectNew(0xB8);
            if (camera != NULL) {
                camera = orbitCameraInit(camera, gRacers[gNetPlaces[0]], 0x2800, 0, 0x32000, 0x1000, gGround->ground);
            }
            self->watchCamera = (IntroCamera *) camera;
            cameraControlChange(gCameras, self->watchCamera, 0, 0, 6);
        }
        step = 0;
        if ((self->input.pressed & 0x40) || !gRacers[self->watched]->inGame) {
            step = -1;
        } else if (self->input.pressed & 0x80) {
            step = 1;
        }
        if (step != 0) {
            s32 before = self->watched;
            s32 tries = 0;

            do {
                self->watched += step;
                self->watched = fxWrap(self->watched, 0, ARENA_RACERS - 1);
                tries++;
                if (tries > ARENA_RACERS) {
                    self->watched = playersGetLocal();
                    break;
                }
            } while (gRacers[self->watched] == NULL || !gRacers[self->watched]->inGame);
            self->watchCamera->target = gRacers[self->watched];
            if (self->watched != before) {
                MessageWatch leaves;
                MessageWatch comes;

                messageWatchMake(&leaves, playersGetLocalSlot(), -1);
                NET_SEND(leaves, 1 << before);
                messageWatchMake(&comes, playersGetLocalSlot(), self->watched);
                NET_SEND(comes, 1 << self->watched);
            }
        }
    }
}

/* takes down all that arenaInit has made, in the other order */
static inline void arenaTakeDown(Arena *self)
{
    self->vt = vtArena;
    self->stream.stop();
    arenaRemoveSigns(self);
    objectListEmpty(self->signs);
    objectListEmpty(self->things);
    spriteListRemoveAll(self->sprites, 1);
    if (hudExists()) {
        hudRemove();
    }
    nameTagsDestroy();
    padRemoveUser(gPad, &self->input);
    cameraControlDrop(gCameras);
    if (self->track != NULL) {
        void *track = self->track;

        trackPartsDestroy(track);
        objectFree(track);
    }
    if (self->map != NULL) {
        ArenaMap *map;

        mapHide(self->map);
        map = self->map;
        if (map != NULL) {
            mapDestroy(map);
            objectFree(map);
        }
        self->map = NULL;
    }
    objListsEnd();
    musicInit(0);
    if (gNet != NULL) {
        netMessagesUnlisten(gNet, 0x1D, (void *) arenaOnEggs);
        netMessagesUnlisten(gNet, 0x1E, (void *) arenaOnBank);
        netMessagesUnlisten(gNet, 0x1F, (void *) arenaOnOut);
        netMessagesUnlisten(gNet, 0x1B, (void *) arenaOnNew);
        netMessagesUnlisten(gNet, 0x1C, (void *) arenaOnNest);
        netMessagesUnlisten(gNet, 0x1A, (void *) arenaOnDrop);
        netMessagesUnlisten(gNet, 7, (void *) arenaOnEnd);
    }
    vramEnd();
    coursePathDestroy(self->path);
    netRaceDestroy(&self->stream);
    cameraControlDestroy(self->cameras);
    bgSetDestroy(self->textures);
    spriteListDestroy(self->sprites);
    mainSceneDestroy(&self->frames);
    nodeChainClear(self->boxes);
    spawnerDestroy(self->setups);
    nodeTableUnmake(self->lights);
    objectListDestroy(self->things);
    objectListDestroy(self->signs);
    waterPlacesDestroy(self->nodes);
    gameSceneDestroyBase(self);
}

/* @implements ov0:020EEC34 ds arenaDestroy */
Arena *arenaDestroy(Arena *self)
{
    arenaTakeDown(self);
    return self;
}

/* @implements ov0:020EEDE8 ds arenaDelete */
Arena *arenaDelete(Arena *self)
{
    arenaTakeDown(self);
    objectFree(self);
    return self;
}

/* @implements ov0:020EEFA4 ds arenaBankCoins
   the coins fly from the racer to its base and count; ten end the game */
void arenaBankCoins(Arena *self, u8 player, u32 time)
{
    s32 total;

    followerTrailBringHome(gRacers[player]->trail, self->bases[gameChoices[player].slot]);
    if (player == playersGetLocal()) {
        soundPlaySimple(0xE6, 0x1000, 3, 0);
    }
    gRacers[player]->bankTime = time;
    total = gRacers[player]->score + gRacers[player]->coins;
    if (total > ARENA_TREASURE_TO_WIN) {
        total = ARENA_TREASURE_TO_WIN;
    }
    gRacers[player]->score = total;
    hudSendTo(0x1C, player, 5, total);
    if (player == playersGetLocal()) {
        hudSend(0x18, 0, 0);
        hudSend(0x18, 4, 0);
    }
    gRacers[player]->coins = 0;
    if (total >= ARENA_TREASURE_TO_WIN && !self->over) {
        s32 local = playersGetLocal();
        MessageOut message;

        u32 gotTime = gRacers[local]->gotTime;
        u32 bankTime = gRacers[local]->bankTime;
        s32 coins = gRacers[local]->coins;
        s32 score = gRacers[local]->score;

        messageOutMake(&message, local, score, coins, bankTime, gotTime);
        NET_SEND(message, NET_EVERYBODY);
        self->over = 1;
        self->placesShown = 0;
        self->overPlayers |= 1 << local;
    }
}

/* @implements ov0:020EF10C ds arenaOnEggs
   the end of the game for eggs, with all places and numbers */
void arenaOnEggs(Arena *self, u8 *message)
{
    self->over = 1;
    self->placesShown = 0;
    self->overPlayers = 0xFFFF;
    for (s32 i = 0; i < ARENA_RACERS; i++) {
        if (gRacers[i] != NULL) {
            s32 place = bitsRead(((MessageEggs *) message)->bits, i * 6, 2, FALSE);
            s32 score = bitsRead(((MessageEggs *) message)->bits, i * 6 + 2, 2, FALSE);
            s32 eggs = bitsRead(((MessageEggs *) message)->bits, i * 6 + 4, 2, FALSE);

            gRacers[i]->place = place;
            gRacers[i]->score = score;
            gRacers[i]->eggsInNest = eggs;
            hudSendTo(0x1C, i, 6, gRacers[i]->eggsInNest);
            hudSendTo(0x1C, i, 5, gRacers[i]->score);
        }
    }
    arenaShowPlaces(self);
}

static inline s32 messageBankPlayer(const MessageBank *self)
{
    return bitsRead(self->bits, 0, 3, FALSE);
}

/* @implements ov0:020EF1CC ds arenaOnBank
   one has brought its coins home; in the games for balloons the message is the racer's own */
void arenaOnBank(Arena *self, u8 *message)
{
    if (gLevel == LEVEL_BALLOONS || gLevel == LEVEL_BALLOONS2) {
        gRacers[(u8) messageBankPlayer((MessageBank *) message)]->message(message);
    } else if (gLevel == LEVEL_TREASURE) {
        u32 time = bitsRead(((MessageBank *) message)->bits, 8, 0x20, FALSE);

        u8 player = bitsRead(((MessageBank *) message)->bits, 0, 3, FALSE);

        arenaBankCoins(self, player, time);
    }
}

/* @implements ov0:020EF230 ds arenaOnOut
   how it ended for one racer */
void arenaOnOut(Arena *self, u8 *message)
{
    BitStream in;
    u8 player, score, coins;
    u32 time, gotTime;

    bitStreamInit(&in, ((MessageOut *) message)->bits);
    player = bitStreamRead(&in, 2, FALSE);
    score = bitStreamRead(&in, 4, FALSE);
    coins = bitStreamRead(&in, 2, FALSE);
    time = bitStreamRead(&in, 0x20, FALSE);
    gotTime = bitStreamRead(&in, 0x20, FALSE);
    gRacers[player]->score = score;
    gRacers[player]->coins = coins;
    gRacers[player]->gotTime = gotTime;
    gRacers[player]->bankTime = time;
    gRacers[player]->outTime = time;
    if (gLevel == LEVEL_BALLOONS || gLevel == LEVEL_BALLOONS2) {
        hudSendTo(0x1C, player, 5, score);
        if (score == 0) {
            hudSendTo(0x1C, player, 9, 1);
        }
    }
    self->overPlayers |= 1 << player;
}

/* @implements ov0:020EF308 ds arenaOnNew
   a new coin, or a new egg out of an old one */
void arenaOnNew(Arena *self, u8 *message)
{
    if (gNetGameKind == 4) {
        s32 id = bitsRead(((MessageNew *) message)->bits, 0x20, 0x20, FALSE);

        arenaPutCoin(self, bitsRead(((MessageNew *) message)->bits, 0, 0x20, FALSE), id);
    } else {
        arenaSendToThing(message, bitsRead(((MessageNew *) message)->bits, 0, 0x20, FALSE));
    }
}

/* @implements ov0:020EF358 ds arenaOnNest */
void arenaOnNest(Arena *self, u8 *message)
{
    arenaSendToThing(message, ((MessageNest *) message)->id);
}

/* @implements ov0:020EF364 ds arenaOnDrop */
void arenaOnDrop(Arena *self, u8 *message)
{
    arenaSendToThing(message, bitsRead(((MessageDrop *) message)->bits, 0, 0x20, FALSE));
}

/* @implements ov0:020EF380 ds arenaOnEnd */
void arenaOnEnd(Arena *self, u8 *message)
{
    if (((MessageEnd *) message)->what == 5) {
        self->leave = 1;
    }
}

/* @implements ov0:020EF394 ds arenaSendToThing */
void arenaSendToThing(u8 *message, u32 id)
{
    Thing *thing = (Thing *) objectListFindId(gObjects, id);

    if (thing != NULL) {
        thing->message(message);
    }
}

/* @implements ov0:020EF3B4 ds arenaClearIntro
   takes the words before the start away at once */
void arenaClearIntro(Arena *self)
{
    if (self->intro != NULL) {
        if (self->intro->sign != NULL) {
            self->intro->sign->destroy();
            self->intro->sign = NULL;
        }
        if (self->intro->title != NULL) {
            self->intro->title->destroy();
            self->intro->title = NULL;
        }
        if (self->intro->text != NULL) {
            boxClear(self->intro->text->font);
        }
        if (self->intro->text != NULL) {
            objectKill(self->intro->text);
            self->intro->text = NULL;
        }
    }
}

/* @implements ov0:020EF41C ds arenaUpdateThings */
void arenaUpdateThings(Arena *self)
{
    waterPlacesStir(self->nodes);
    waterPlacesUpdate(self->nodes);
}

/* @implements ov0:020EFF9C ds arenaModeInit */
void *arenaModeInit(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov0:020EFFA8 ds arenaCreate */
Arena *arenaCreate(void)
{
    Arena *self = (Arena *) objectNew(sizeof(Arena));

    if (self != NULL) {
        self = arenaInit(self);
    }
    return self;
}

}
