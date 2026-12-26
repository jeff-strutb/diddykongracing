/* progress.cpp: what has been reached in a saved game: worlds, balloons, keys, amulets, tracks won, coins, purchases and
   the numbers of the statistics. With everything opened, the first adventure answers yes to every question and keeps
   nothing new. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "game.h"

#define ALL_WORLDS_OPEN 0x88888
#define ALL_BALLOONS 47
#define ALL_PARTS 4
#define MOST_COINS 9999
#define RACE_TRACKS 20

/* everything is open: nothing is looked up or kept */
#define IS_OPEN(self) (gameKind == 0 && (self)->complete)

typedef struct { u32 flags[4]; } WorldFlags;

extern const s32 progressWorlds[7];             /* the scenes 7E, 79 to 7D, 7F */
extern const WorldFlags progressWorldFlags;
extern s32 gLevel;                          /* the scene */

BOOL trackHasVehicle(s32 track, s32 vehicle);
void recordsInit(Records *self);
BOOL sceneIsMenu(s32 scene);

void progressInit(GameProgress *self);
void progressClear(GameProgress *self);
void progressClearAdventure(GameProgress *self);
BOOL progressHas(GameProgress *self, u32 flags);
BOOL progressHasCoins(GameProgress *self, s32 track);
s32 progressCountWorlds(GameProgress *self);

/* @implements main:0203F8D0 ds progressReset */
void progressReset(GameProgress *self) {
    progressInit(self);
    progressClear(self);
}

/* @implements main:0203F8E0 ds progressInit
   the part that all saved games share */
void progressInit(GameProgress *self) {
    MI_CpuFill8(&self->records, 0, sizeof(self->records));
    recordsInit(&self->records);
    for (s32 i = 0; i < 5; i++)
        gameProgress.records.numbers[i] = 0xFFFF;
}

/* @implements main:0203F920 ds progressClear
   a new saved game */
void progressClear(GameProgress *self) {
    MI_CpuFill8(&self->coins, 0, 0xF0);
    progressClearAdventure(self);
    for (s32 i = 0; i < 2; i++)
        self->detours[i].instead = 0;
}

/* @implements main:0203F944 ds progressClearAdventure */
void progressClearAdventure(GameProgress *self) {
    MI_CpuFill8(self, 0, 0x28);
}

/* @implements main:0203F950 ds progressAddBalloon */
void progressAddBalloon(GameProgress *self) {
    if (!IS_OPEN(self))
        self->balloons++;
}

/* @implements main:0203F974 ds progressGetBalloons */
s32 progressGetBalloons(GameProgress *self) {
    if (IS_OPEN(self))
        return ALL_BALLOONS;
    return self->balloons;
}

/* @implements main:0203F994 ds progressAddCoins */
void progressAddCoins(GameProgress *self, s32 count) {
    self->coins += count;
    if (self->coins > MOST_COINS)
        self->coins = MOST_COINS;
}

/* @implements main:0203F9A8 ds progressSpendCoins */
void progressSpendCoins(GameProgress *self, s32 count) {
    s32 left = self->coins - count;
    if (left < 0)
        left = 0;
    self->coins = left;
}

/* @implements main:0203F9B4 ds progressGetCoins */
u32 progressGetCoins(GameProgress *self) {
    return self->coins;
}

/* @implements main:0203F9B8 ds progressSetCoins */
void progressSetCoins(GameProgress *self, u32 count) {
    self->coins = count;
}

/* @implements main:0203F9BC ds progressAddKey */
void progressAddKey(GameProgress *self, u32 world) {
    if (!IS_OPEN(self))
        self->keys |= world;
}

/* @implements main:0203F9E0 ds progressHasKey */
BOOL progressHasKey(GameProgress *self, s32 world) {
    if (IS_OPEN(self))
        return TRUE;
    if ((self->keys & world) > 0)
        return TRUE;
    return FALSE;
}

/* @implements main:0203FA0C ds progressSetWorld
   a new state for one world: the bits say which of the five it is */
void progressSetWorld(GameProgress *self, u32 state) {
    if (!IS_OPEN(self)) {
        if (state & 0xF)
            self->worlds &= ~0xF;
        else if (state & 0xF0)
            self->worlds &= ~0xF0;
        else if (state & 0xF00)
            self->worlds &= ~0xF00;
        else if (state & 0xF000)
            self->worlds &= ~0xF000;
        else if (state & 0xF0000)
            self->worlds &= ~0xF0000;
        self->worlds |= state;
    }
}

/* @implements main:0203FA88 ds progressWorldIs */
BOOL progressWorldIs(GameProgress *self, u32 state) {
    if (IS_OPEN(self))
        return TRUE;
    if (self->worlds & state)
        return TRUE;
    return FALSE;
}

/* @implements main:0203FAB0 ds progressGetWorlds */
u32 progressGetWorlds(GameProgress *self) {
    if (IS_OPEN(self))
        return ALL_WORLDS_OPEN;
    return self->worlds;
}

/* @implements main:0203FAD4 ds progressWorldIsDone
   0 to 3 the four worlds, 4 the fifth, 5 the tracks that are opened by other means */
BOOL progressWorldIsDone(GameProgress *self, u32 world) {
    if (gameProgress.complete && sceneIsMenu(gLevel) && world != 5)
        return TRUE;
    switch (world) {
    case 0:
        return progressHas(&gameProgress, 0x40);
    case 1:
        return progressHas(&gameProgress, 0x400);
    case 2:
        return progressHas(&gameProgress, 0x100);
    case 3:
        return progressHas(&gameProgress, 0x1000);
    case 4:
        if (progressHasCoins(&gameProgress, 16) && progressHasCoins(&gameProgress, 17) && progressHasCoins(&gameProgress, 18) &&
            progressHasCoins(&gameProgress, 19))
            return TRUE;
        break;
    case 5: {
        u32 flags = gameProgress.records.flags;
        if ((flags & 0x2000) == 0x2000 && (flags & 0x4000) == 0x4000 && (flags & 0x8000) == 0x8000 && (flags & 0x10000) == 0x10000)
            return TRUE;
        break;
    }
    }
    return FALSE;
}

/* @implements main:0203FBB8 ds progressAddTtAmulet */
void progressAddTtAmulet(GameProgress *self, u32 part) {
    if (!IS_OPEN(self))
        self->ttAmulet |= part;
}

/* @implements main:0203FBDC ds progressCountTtAmulet */
s32 progressCountTtAmulet(GameProgress *self) {
    if (IS_OPEN(self))
        return ALL_PARTS;
    return MATH_CountPopulation(self->ttAmulet);
}

/* @implements main:0203FC04 ds progressHasTtAmulet */
BOOL progressHasTtAmulet(GameProgress *self, u32 part) {
    if (IS_OPEN(self))
        return TRUE;
    if (self->ttAmulet & part)
        return TRUE;
    return FALSE;
}

/* @implements main:0203FC30 ds progressSetWizpigAmulet */
void progressSetWizpigAmulet(GameProgress *self, s32 parts) {
    if (!IS_OPEN(self))
        self->wizpigAmulet = parts;
}

/* @implements main:0203FC4C ds progressGetWizpigAmulet */
s32 progressGetWizpigAmulet(GameProgress *self) {
    if (IS_OPEN(self))
        return ALL_PARTS;
    return self->wizpigAmulet;
}

/* @implements main:0203FC6C ds progressSet */
void progressSet(GameProgress *self, u32 flags) {
    if (!IS_OPEN(self))
        self->flags |= flags;
}

/* @implements main:0203FC8C ds progressHas */
BOOL progressHas(GameProgress *self, u32 flags) {
    if (IS_OPEN(self))
        return TRUE;
    if (flags == (self->flags & flags))
        return TRUE;
    return FALSE;
}

/* @implements main:0203FCB8 ds progressSetInAdventure
   flags that each of the two adventures has for itself */
void progressSetInAdventure(GameProgress *self, u32 flags) {
    if (gameKind == 0)
        self->adventureFlags[0] |= flags;
    else if (gameKind == 2)
        self->adventureFlags[1] |= flags;
}

/* @implements main:0203FCE4 ds progressHasInAdventure
   outside the two adventures it gives back its first argument */
BOOL progressHasInAdventure(GameProgress *self, u32 flags) {
    if (gameKind == 0) {
        if (flags == (self->adventureFlags[0] & flags))
            return TRUE;
        return FALSE;
    }
    if (gameKind == 2) {
        if (flags == (self->adventureFlags[1] & flags))
            return TRUE;
        return FALSE;
    }
#ifdef DS_NO_ASM
    return (BOOL) self;
#endif
}

/* @implements main:0203FD20 ds progressMayChoose
   the second adventure and the choice of a vehicle are open */
BOOL progressMayChoose(void) {
    if (progressHas(&gameProgress, 0x4000) || gameProgress.complete)
        return TRUE;
    return FALSE;
}

/* @implements main:0203FD48 ds progressUnlock
   for all saved games */
void progressUnlock(GameProgress *self, u32 what) {
    self->records.flags |= what;
}

/* @implements main:0203FD58 ds progressIsUnlocked */
BOOL progressIsUnlocked(GameProgress *self, u32 what) {
    if (what == (self->records.flags & what))
        return TRUE;
    return FALSE;
}

/* @implements main:0203FD70 ds progressGetUnlocked */
u32 progressGetUnlocked(GameProgress *self) {
    return self->records.flags;
}

/* @implements main:0203FD7C ds progressSetUnlocked */
void progressSetUnlocked(GameProgress *self, u32 all) {
    self->records.flags = all;
}

/* @implements main:0203FD88 ds progressSeeWorld */
void progressSeeWorld(GameProgress *self, s32 scene) {
    self->worldsSeen |= 1 << (scene - 0x79);
}

/* @implements main:0203FDA0 ds progressHasSeenWorld */
BOOL progressHasSeenWorld(GameProgress *self, s32 scene) {
    return (self->worldsSeen & (1 << (scene - 0x79))) != 0;
}

/* @implements main:0203FDB8 ds progressSetPuzzleFlag */
void progressSetPuzzleFlag(GameProgress *self, u32 flags) {
    if (gameKind == 0)
        self->puzzleFlags[0] |= flags;
    else if (gameKind == 2)
        self->puzzleFlags[1] |= flags;
}

/* @implements main:0203FDE4 ds progressHasPuzzleFlag
   outside the two adventures it gives back its first argument */
BOOL progressHasPuzzleFlag(GameProgress *self, s32 flags) {
    if (gameKind == 0) {
        if ((self->puzzleFlags[0] & flags) > 0)
            return TRUE;
        return FALSE;
    }
    if (gameKind == 2) {
        if ((self->puzzleFlags[1] & flags) > 0)
            return TRUE;
        return FALSE;
    }
#ifdef DS_NO_ASM
    return (BOOL) self;
#endif
}

/* @implements main:0203FE20 ds progressSetWon */
void progressSetWon(GameProgress *self, s32 track) {
    if (!IS_OPEN(self))
        self->won |= 1 << track;
}

/* @implements main:0203FE44 ds progressHasWon */
BOOL progressHasWon(GameProgress *self, s32 track) {
    if (IS_OPEN(self))
        return TRUE;
    return (self->won & (1 << track)) != 0;
}

/* @implements main:0203FE70 ds progressSetCoinsWon
   the race for the silver coins of a track */
void progressSetCoinsWon(GameProgress *self, s32 track) {
    if (!IS_OPEN(self))
        self->coinsWon |= 1 << track;
}

/* @implements main:0203FE94 ds progressHasCoins */
BOOL progressHasCoins(GameProgress *self, s32 track) {
    if (IS_OPEN(self))
        return TRUE;
    return (self->coinsWon & (1 << track)) != 0;
}

/* @implements main:0203FEC0 ds progressSetPlace
   the best place on a track: 0 third, 1 second, 2 first; it takes the lesser ones away */
void progressSetPlace(GameProgress *self, s32 kind, s32 track, s32 place) {
    s32 which;
    u32 bit;

    if (kind == 0)
        which = 0;
    else if (kind == 2)
        which = 1;
    else
        which = 0;
    bit = 1 << track;
    for (s32 i = 0; i <= place; i++) {
        if (i < place)
            self->places[which][i] &= ~bit;
        else
            self->places[which][i] |= bit;
    }
}

/* @implements main:0203FF14 ds progressGetPlace
   -1 none */
s32 progressGetPlace(GameProgress *self, s32 kind, s32 track) {
    s32 which;
    u32 bit;

    if (kind == 0)
        which = 0;
    else if (kind == 2)
        which = 1;
    else
        which = 0;
    bit = 1 << track;
    for (s32 i = 2; i >= 0; i--) {
        if (self->places[which][i] & bit)
            return i;
    }
    return -1;
}

/* @implements main:0203FF54 ds progressHasAnyPlace
   that place or a better one on any track */
BOOL progressHasAnyPlace(GameProgress *self, s32 kind, s32 place) {
    s32 which;

    if (kind == 0)
        which = 0;
    else if (kind == 2)
        which = 1;
    else
        which = 0;
    for (s32 i = place; i <= 2; i++) {
        if (self->places[which][i] & 0xFFFFF)
            return TRUE;
    }
    return FALSE;
}

/* @implements main:0203FF94 ds progressSetTimeBeaten
   the rival of a time trial */
void progressSetTimeBeaten(GameProgress *self, s32 track, s32 vehicle) {
    self->timesBeaten[vehicle] |= 1 << track;
}

/* @implements main:0203FFAC ds progressAllTimesBeaten
   on every track with every vehicle it can be driven with */
BOOL progressAllTimesBeaten(GameProgress *self) {
    for (s32 track = 0; track <= RACE_TRACKS - 1; track++) {
        for (s32 vehicle = 0; vehicle < 3; vehicle++) {
            if (trackHasVehicle(track, vehicle) && !(self->timesBeaten[vehicle] & (1 << track)))
                return FALSE;
        }
    }
    return TRUE;
}

/* @implements main:0203FFE4 ds progressHasTimeBeaten */
BOOL progressHasTimeBeaten(GameProgress *self, s32 track, s32 vehicle) {
    return (self->timesBeaten[vehicle] & (1 << track)) != 0;
}

/* @implements main:02040000 ds progressSetAllCoins */
void progressSetAllCoins(GameProgress *self, s32 track, s32 way) {
    self->allCoins[way] |= 1 << track;
}

/* @implements main:02040018 ds progressHasAllCoins */
BOOL progressHasAllCoins(GameProgress *self, s32 track, s32 way) {
    return (self->allCoins[way] & (1 << track)) != 0;
}

/* @implements main:02040034 ds progressAddPlayed0
   seconds, in the six parts of the game that playTime tells apart */
void progressAddPlayed0(GameProgress *self, s32 seconds) {
    self->played[0] += seconds;
}

/* @implements main:0204003C ds progressGetPlayed0 */
u32 progressGetPlayed0(GameProgress *self) {
    return self->played[0];
}

/* @implements main:02040040 ds progressAddPlayed1 */
void progressAddPlayed1(GameProgress *self, s32 seconds) {
    self->played[1] += seconds;
}

/* @implements main:02040048 ds progressGetPlayed1 */
u32 progressGetPlayed1(GameProgress *self) {
    return self->played[1];
}

/* @implements main:0204004C ds progressAddPlayed2 */
void progressAddPlayed2(GameProgress *self, s32 seconds) {
    self->played[2] += seconds;
}

/* @implements main:02040054 ds progressGetPlayed2 */
u32 progressGetPlayed2(GameProgress *self) {
    return self->played[2];
}

/* @implements main:02040058 ds progressAddPlayed3 */
void progressAddPlayed3(GameProgress *self, s32 seconds) {
    self->played[3] += seconds;
}

/* @implements main:02040060 ds progressGetPlayed3 */
u32 progressGetPlayed3(GameProgress *self) {
    return self->played[3];
}

/* @implements main:02040064 ds progressAddPlayed4 */
void progressAddPlayed4(GameProgress *self, s32 seconds) {
    self->played[4] += seconds;
}

/* @implements main:0204006C ds progressGetPlayed4 */
u32 progressGetPlayed4(GameProgress *self) {
    return self->played[4];
}

/* @implements main:02040070 ds progressAddPlayed5 */
void progressAddPlayed5(GameProgress *self, s32 seconds) {
    self->played[5] += seconds;
}

/* @implements main:02040078 ds progressGetPlayed5 */
u32 progressGetPlayed5(GameProgress *self) {
    return self->played[5];
}

/* @implements main:0204007C ds progressAddCharacterTime */
void progressAddCharacterTime(GameProgress *self, s32 character, s32 seconds) {
    self->characterTime[character] += seconds;
}

/* @implements main:02040088 ds progressGetFavourite
   the character played longest */
s32 progressGetFavourite(GameProgress *self) {
    u32 most = 1;
    s32 best = 3;

    for (s32 i = 0; i < 13; i++) {
        u32 time = self->characterTime[i];
        if (time > most) {
            most = time;
            best = i;
        }
    }
    if (best == 0)
        best = 3;
    return best;
}

/* @implements main:020400B0 ds progressCountItem */
void progressCountItem(GameProgress *self, s32 item) {
    self->itemsUsed[item]++;
}

/* @implements main:020400BC ds progressGetFavouriteItem */
s32 progressGetFavouriteItem(GameProgress *self) {
    u32 most = 0;
    s32 best = 0;

    for (s32 i = 0; i < 21; i++) {
        u32 count = self->itemsUsed[i];
        if (count > most) {
            most = count;
            best = i;
        }
    }
    return best;
}

/* @implements main:020400E0 ds progressCountRace */
void progressCountRace(GameProgress *self) {
    self->races++;
}

/* @implements main:020400F0 ds progressGetRaces */
u16 progressGetRaces(GameProgress *self) {
    return self->races;
}

/* @implements main:020400F8 ds progressCountWin */
void progressCountWin(GameProgress *self) {
    self->racesWon++;
}

/* @implements main:02040108 ds progressGetWins */
u16 progressGetWins(GameProgress *self) {
    return self->racesWon;
}

/* @implements main:02040110 ds progressBuyCarParts */
void progressBuyCarParts(GameProgress *self, u32 parts) {
    self->partsBought[0] |= parts;
}

/* @implements main:02040118 ds progressHasCarParts */
BOOL progressHasCarParts(GameProgress *self, u32 parts) {
    if (self->partsBought[0] & parts)
        return TRUE;
    return FALSE;
}

/* @implements main:02040128 ds progressBuyHoverParts */
void progressBuyHoverParts(GameProgress *self, u32 parts) {
    self->partsBought[1] |= parts;
}

/* @implements main:02040130 ds progressHasHoverParts */
BOOL progressHasHoverParts(GameProgress *self, u32 parts) {
    if (self->partsBought[1] & parts)
        return TRUE;
    return FALSE;
}

/* @implements main:02040140 ds progressBuyPlaneParts */
void progressBuyPlaneParts(GameProgress *self, u32 parts) {
    self->partsBought[2] |= parts;
}

/* @implements main:02040148 ds progressHasPlaneParts */
BOOL progressHasPlaneParts(GameProgress *self, u32 parts) {
    if (self->partsBought[2] & parts)
        return TRUE;
    return FALSE;
}

/* @implements main:02040158 ds progressGetNewBalloons
   golden balloons lying about in the open that are still to be caught */
s32 progressGetNewBalloons(GameProgress *self) {
    if (IS_OPEN(self))
        return 0;
    return self->newBalloons;
}

/* @implements main:02040178 ds progressAddNewBalloon */
void progressAddNewBalloon(GameProgress *self) {
    if (!IS_OPEN(self))
        self->newBalloons++;
}

/* @implements main:0204019C ds progressTakeNewBalloon */
void progressTakeNewBalloon(GameProgress *self) {
    if (!IS_OPEN(self))
        self->newBalloons--;
}

/* @implements main:020401C0 ds progressOpenAll */
void progressOpenAll(GameProgress *self) {
    self->complete = TRUE;
}

/* @implements main:020401C8 ds progressIsComplete */
u8 progressIsComplete(GameProgress *self) {
    return self->complete;
}

/* @implements main:020401D0 ds progressSetLastWorld */
void progressSetLastWorld(GameProgress *self, s32 kind, s32 scene) {
    u8 i;

    for (i = 0; i < 7; i++) {
        if (scene == progressWorlds[i])
            break;
    }
    switch (kind) {
    case 0:
        self->world[0] = i;
        break;
    case 2:
        self->world[1] = i;
        break;
    }
}

/* @implements main:02040210 ds progressGetLastWorld */
s32 progressGetLastWorld(GameProgress *self, s32 kind) {
    switch (kind) {
    case 0:
        return progressWorlds[self->world[0]];
    case 2:
        return progressWorlds[self->world[1]];
    }
    return 0;
}

/* @implements main:02040240 ds progressSetLastVehicle */
void progressSetLastVehicle(GameProgress *self, s32 kind, s32 value) {
    switch (kind) {
    case 0:
        self->lastVehicle[0] = value;
        break;
    case 2:
        self->lastVehicle[1] = value;
        break;
    }
}

/* @implements main:02040260 ds progressGetLastVehicle */
s32 progressGetLastVehicle(GameProgress *self, s32 kind) {
    switch (kind) {
    case 0:
        return self->lastVehicle[0];
    case 2:
        return self->lastVehicle[1];
    }
    return 0;
}

/* @implements main:02040284 ds progressAddDetour
   a story to be shown before a scene; there is room for two */
void progressAddDetour(GameProgress *self, s32 scene, s32 instead) {
    if (!IS_OPEN(self)) {
        s32 place = -1;
        for (s32 i = 0; i < 2; i++) {
            if (scene == self->detours[i].scene && instead == self->detours[i].instead)
                return;
            if (place == -1 && self->detours[i].scene == 0)
                place = i;
        }
        if (place != -1) {
            self->detours[place].scene = scene;
            self->detours[place].instead = instead;
        }
    }
}

/* @implements main:020402E0 ds progressGetDetour
   0 none */
s32 progressGetDetour(GameProgress *self, s32 scene) {
    if (IS_OPEN(self))
        return 0;
    for (s32 i = 0; i < 2; i++) {
        if (scene == self->detours[i].scene)
            return self->detours[i].instead;
    }
    return 0;
}

/* @implements main:02040320 ds progressEndDetour
   the story has been shown */
BOOL progressEndDetour(GameProgress *self, s32 instead) {
    BOOL found;

    if (IS_OPEN(self))
        return FALSE;
    found = FALSE;
    for (s32 i = 0; i < 2; i++) {
        if (instead == self->detours[i].instead) {
            self->detours[i].scene = 0;
            self->detours[i].instead = 0;
            found = TRUE;
        }
    }
    return found;
}

/* @implements main:02040360 ds progressSetStory */
void progressSetStory(GameProgress *self, u32 stories) {
    if (!IS_OPEN(self))
        self->stories |= stories;
}

/* @implements main:02040380 ds progressHasStory */
BOOL progressHasStory(GameProgress *self, u32 stories) {
    if (IS_OPEN(self))
        return TRUE;
    if (self->stories & stories)
        return TRUE;
    return FALSE;
}

/* @implements main:020403A8 ds progressWorldBit
   of the keys and the TT amulet */
s32 progressWorldBit(s32 scene) {
    switch (scene) {
    case 0x79:
        return 1;
    case 0x7A:
        return 4;
    case 0x7B:
        return 8;
    case 0x7C:
        return 2;
    }
    return 0;
}

/* @implements main:020403D8 ds progressCountWorlds
   how many of the four worlds are done */
s32 progressCountWorlds(GameProgress *self) {
    WorldFlags worlds = progressWorldFlags;
    s32 count = 0;

    for (u32 i = 0; i < 4; i++) {
        if (progressHas(self, worlds.flags[i]))
            count++;
    }
    return count;
}

/* @implements main:02040410 ds progressGetWorldStory
   the scene that shows it */
s32 progressGetWorldStory(GameProgress *self) {
    switch (progressCountWorlds(self)) {
    case 1:
        return 0xAD;
    case 2:
        return 0xAE;
    case 3:
        return 0xAF;
    case 4:
        return 0xB0;
    }
    return 0;
}

}
