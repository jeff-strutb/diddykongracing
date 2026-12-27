/* level.c: the list of levels, and loading and leaving one. The header of a level says which model,
 * objects, sky, fog and weather it has. A level can put another one before itself (a boss's or the
 * hub's cutscene): what was asked for then waits on a small stack.
 */
#include "game.h"
#include "assets.h"
#include "files.h"
#include "gamestate.h"

#define COLOUR_LEVEL 0xFFFF00FF
#define NONE -1
#define RACE_TYPES 16
#define NO_RECORD 3600

/* race types */
#define RACE_NORMAL 0
#define RACE_HUB 5
#define RACE_CUTSCENE 6
#define RACE_MENU 7
#define RACE_BOSS 8
#define RACE_CHALLENGE 0x40

#define CUTSCENE_NONE 100

/* What the lists of levels need to know */
typedef struct LevelInfo {
    s8 world;
    s8 raceType;
    u8 vehicles;                /* low 4 bits the usual one, high 4 a bit for each allowed */
    s16 infoNumber;
} LevelInfo;

extern s32 gLevelId;
extern LevelHeader *gLevelHeader;
extern const LevelNames *gLevelNames;
extern s32 gLevelCount;
extern s32 gWorldCount;
extern s8 *gWorldHubs;
extern LevelInfo *gLevelInfos;
extern s32 gRaceTypeCounts[RACE_TYPES];
extern AiTuning *gAiTable;
extern s16 gLevelStack[];
extern s8 gHubVehicle;                  /* what the hub was left with, -1: not yet */
extern s8 gLevelIsTimeTrial;
extern s32 gLevelIsRace;
extern s16 gLevelStackTop;
extern s16 gLevelPopped;
extern s8 gBossReplay;

/* @implements 0x8006A6B0 us levelListInit
   WHAT IT DOES: reads every level's header once and keeps the list of levels, hubs and names
   HOW: goes over them all
   WAITS: no
   entry: nothing; exit: gLevelInfos, gWorldHubs, gRaceTypeCounts, gLevelNames and the counts */
void levelListInit(void) {
    s32 i;
    const LevelHeader *header;

    for (i = 0; i < RACE_TYPES; i++) { gRaceTypeCounts[i] = 0; }
    gLevelCount = packCount(PACK_LEVEL_HEADER);
    gLevelInfos = memAllocSafe(gLevelCount * sizeof(LevelInfo), COLOUR_LEVEL);
    gWorldCount = -1;
    for (i = 0; i < gLevelCount; i++) {
        header = packFile(PACK_LEVEL_HEADER, i);
        if (gWorldCount < header->world) {
            gWorldCount = header->world;
        }
        if (header->raceType >= 0 && header->raceType < RACE_TYPES) {
            gRaceTypeCounts[header->raceType]++;
        }
        gLevelInfos[i].world = header->world;
        gLevelInfos[i].raceType = header->raceType;
        gLevelInfos[i].vehicles = (header->vehicleChoices & 0xF) << 4 | (header->usualVehicle & 0xF);
        gLevelInfos[i].infoNumber = header->infoNumber;
    }
    gWorldCount++;
    gWorldHubs = memAllocSafe(gWorldCount, COLOUR_LEVEL);
    for (i = 0; i < gWorldCount; i++) {
        gWorldHubs[i] = NONE;
    }
    for (i = 0; i < gLevelCount; i++) {
        if (gLevelInfos[i].raceType == RACE_HUB && gLevelInfos[i].world >= 0) {
            gWorldHubs[gLevelInfos[i].world] = i;
        }
    }
    gLevelNames = packFile(PACK_LEVEL_NAMES, 0);
}

/* @implements 0x8006ABB4 us levelGetInfo4
   WHAT IT DOES: a number of the level's header, 3600 when there is no such level
   HOW: from the list
   WAITS: no
   entry: the level; exit: the number (unreached) */
s32 levelGetInfo4(s32 level) {
    if (level < 0) {
        return NO_RECORD;
    }
    if (level >= gLevelCount) {
        return NO_RECORD;
    }
    return gLevelInfos[level].infoNumber;
}

/* @implements 0x8006AC00 us levelFindNext
   WHAT IT DOES: the next level of a race type, of a world, or of both
   HOW: -1 leaves one of them open; race type 0x40 stands for every challenge
   WAITS: no
   entry: the level before (negative: from the first), race type, world; exit: the level or -1
   (unreached) */
s32 levelFindNext(s32 level, s8 raceType, s8 world) {
    if (level < 0) {
        level = 0;
    } else {
        level++;
    }
    if (raceType != RACE_CHALLENGE) {
        if (world == NONE) {
            for (; level < gLevelCount; level++) {
                if (raceType == gLevelInfos[level].raceType) {
                    return level;
                }
            }
        } else if (raceType == NONE) {
            for (; level < gLevelCount; level++) {
                if (world == gLevelInfos[level].world) {
                    return level;
                }
            }
        } else {
            for (; level < gLevelCount; level++) {
                if (raceType == gLevelInfos[level].raceType && world == gLevelInfos[level].world) {
                    return level;
                }
            }
        }
    } else {
        if (world == NONE) {
            for (; level < gLevelCount; level++) {
                if (gLevelInfos[level].raceType & RACE_CHALLENGE) {
                    return level;
                }
            }
        } else {
            for (; level < gLevelCount; level++) {
                if ((gLevelInfos[level].raceType & RACE_CHALLENGE) && world == gLevelInfos[level].world) {
                    return level;
                }
            }
        }
    }
    return NONE;
}

/* @implements 0x8006AE2C us levelFindPrevious
   WHAT IT DOES: the level before of a race type, of a world, or of both
   HOW: as levelFindNext, downwards
   WAITS: no
   entry: the level after, race type, world; exit: the level or -1 (unreached) */
s32 levelFindPrevious(s32 level, s8 raceType, s8 world) {
    if (level >= gLevelCount) {
        level = gLevelCount;
    }
    level--;
    if (raceType != RACE_CHALLENGE) {
        if (world == NONE) {
            for (; level >= 0; level--) {
                if (raceType == gLevelInfos[level].raceType) {
                    return level;
                }
            }
        } else if (raceType == NONE) {
            for (; level >= 0; level--) {
                if (world == gLevelInfos[level].world) {
                    return level;
                }
            }
        } else {
            for (; level >= 0; level--) {
                if (raceType == gLevelInfos[level].raceType && world == gLevelInfos[level].world) {
                    return level;
                }
            }
        }
    } else {
        if (world == NONE) {
            for (; level >= 0; level--) {
                if (gLevelInfos[level].raceType & RACE_CHALLENGE) {
                    return level;
                }
            }
        } else {
            for (; level >= 0; level--) {
                if ((gLevelInfos[level].raceType & RACE_CHALLENGE) && world == gLevelInfos[level].world) {
                    return level;
                }
            }
        }
    }
    return NONE;
}

/* @implements 0x8006B018 us levelCountOfType
   WHAT IT DOES: how many levels have a race type
   HOW: counted when the list was made
   WAITS: no
   entry: the race type; exit: the count (unreached) */
s32 levelCountOfType(s8 raceType) {
    if (raceType >= 0 && raceType < RACE_TYPES) {
        return gRaceTypeCounts[raceType];
    }
    return 0;
}

/* @implements 0x8006B054 us levelCountOfWorld
   WHAT IT DOES: how many levels a world has
   HOW: counts them
   WAITS: no
   entry: the world; exit: the count (unreached) */
s32 levelCountOfWorld(s8 world) {
    s32 i;
    s32 count;

    count = 0;
    for (i = 0; i < gLevelCount; i++) {
        if (world == gLevelInfos[i].world) {
            count++;
        }
    }
    return count;
}

/* @implements 0x8006B0AC us levelGetVehicle
   WHAT IT DOES: the vehicle a level is usually raced with
   HOW: from the list; 0 for level 0 and for none
   WAITS: no
   entry: the level; exit: the vehicle */
s32 levelGetVehicle(s32 level) {
    if (level > 0 && level < gLevelCount) {
        return gLevelInfos[level].vehicles & 0xF;
    }
    return 0;
}

/* @implements 0x8006B0F8 us levelGetVehicles
   WHAT IT DOES: which vehicles a level can be raced with
   HOW: a bit for each; the car when nothing is said
   WAITS: no
   entry: the level; exit: the bits */
s32 levelGetVehicles(s32 level) {
    s32 vehicles;

    if (level > 0 && level < gLevelCount) {
        vehicles = gLevelInfos[level].vehicles;
        if (vehicles != 0) {
            return (vehicles >> 4) & 0xF;
        }
    }
    return 1;
}

/* @implements 0x8006B14C us levelGetRaceType
   WHAT IT DOES: a level's race type
   HOW: from the list
   WAITS: no
   entry: the level; exit: its race type, -1 when there is no such level */
s8 levelGetRaceType(s32 level) {
    if (level >= 0 && level < gLevelCount) {
        return gLevelInfos[level].raceType;
    }
    return NONE;
}

/* @implements 0x8006B190 us levelGetWorld
   WHAT IT DOES: the world a level is in
   HOW: from the list
   WAITS: no
   entry: the level; exit: the world, 0 when there is no such level */
s8 levelGetWorld(s32 level) {
    if (level >= 0 && level < gLevelCount) {
        return gLevelInfos[level].world;
    }
    return 0;
}

/* @implements 0x8006B1D4 us levelGetHub
   WHAT IT DOES: the hub of a world
   HOW: from a table; a wrong world gives the first one's
   WAITS: no
   entry: the world; exit: the level */
s8 levelGetHub(s32 world) {
    const s8 *hubs;

    if (world < 0 || world >= gWorldCount) {
        world = 0;
    }
    hubs = assetGet(ASSET_WORLD_HUBS);
    return hubs[world];
}

/* levelIsBonus: whether a level is a track of the DS cartridge
   Entry: the level; exit: its number among them, from 1, or 0 */
s32 levelIsBonus(s32 level) {
    if (level < 0 || level >= gLevelCount) {
        return 0;
    }
    return ((const LevelHeader *) packFile(PACK_LEVEL_HEADER, level))->bonus;
}

/* levelCountOwn: how many levels the cartridge itself has: the ones its save knows. The others come after */
s32 levelCountOwn(void) {
    s32 count;

    count = gLevelCount;
    while (count > 0 && levelIsBonus(count - 1)) {
        count--;
    }
    return count;
}

/* @implements 0x8006B224 us levelGetCounts
   WHAT IT DOES: how many levels and worlds there are
   HOW: copies them out
   WAITS: no
   entry: where to; exit: the two counts */
void levelGetCounts(s32 *levels, s32 *worlds) {
    *levels = gLevelCount;
    *worlds = gWorldCount;
}

/* @implements 0x8006B240 us levelIsRace
   WHAT IT DOES: whether the level that runs is a race or a boss race
   HOW: set when it was loaded
   WAITS: no
   entry: nothing; exit: 1 or 0 */
s32 levelIsRace(void) {
    return gLevelIsRace;
}

/* @implements 0x8006B250 us levelLoad
   WHAT IT DOES: loads a level with all that belongs to it
   HOW: a boss level not yet won, and a hub with something new to show, give way to their cutscene:
   what was asked for is put on the stack. Then the sound, the fog, the weather, the sky and the
   camera are set from the header
   WAITS: no
   entry: the level, players - 1 (-1: a level shown without players), entrance, vehicle, cutscene
   (-1: 0, 100: none); exit: gLevelHeader, gLevelId, the game state's world and level */
void levelLoad(s32 level, s32 players, s32 entrance, s32 vehicle, s32 cutscene) {
    s32 i;
    const s8 *table;
    s32 isHubBoss;
    s32 isShow;
    s32 firstLevel;
    GameState *state;

    rumbleStopAll();
    if (cutscene == -1) {
        cutscene = 0;
    }
    if (players == -1) {
        isShow = TRUE;
        players = 0;
    } else {
        isShow = FALSE;
    }
    state = gameStateGet();
    if (level < 0 || level >= packCount(PACK_LEVEL_HEADER)) {
        level = 0;
    }
    gLevelHeader = packCopy(PACK_LEVEL_HEADER, level, COLOUR_LEVEL, 0, NULL);
    firstLevel = level;
    gBossReplay = 0;
    if (gLevelHeader->raceType == RACE_NORMAL) {
        levelStackClear();
    }
    if (levelStackDepth() == 0 && gLevelPopped == 0) {
        if (gLevelHeader->raceType == RACE_BOSS) {
            i = state->courseFlags[level];
            isHubBoss = FALSE;
            if (gLevelHeader->world == 0 || gLevelHeader->world == 5) {
                isHubBoss = TRUE;
            }
            if (!(i & 1) || isHubBoss) {
                levelPush(level, entrance, vehicle, cutscene);
                if (state->bosses & (1 << state->world)) {
                    cutscene = 7;
                } else {
                    cutscene = 3;
                }
                if (isHubBoss) {
                    cutscene = 0;
                    if (i & 1) {
                        gBossReplay = 2;
                    }
                }
                table = assetGet(ASSET_BOSS_LEVELS);
                for (i = 0; level != table[i]; i += 2) {}
                level = table[i + 1];
                entrance = cutscene;
            }
        }
        if (gLevelHeader->raceType == RACE_HUB) {
            if (gLevelHeader->world > 0 && gLevelHeader->world < 5) {
                i = gLevelHeader->world;
                if ((state->keys & (1 << i)) && !(state->cutsceneFlags & (0x4000 << (i - 1)))) {
                    levelPush(level, entrance, vehicle, cutscene);
                    state->cutsceneFlags |= 0x4000 << (i - 1);
                    table = assetGet(ASSET_HUB_CUTSCENES);
                    level = table[i - 1];
                    entrance = 0;
                    cutscene = 5;
                }
            }
        }
        if (gLevelHeader->raceType == RACE_HUB && gLevelHeader->world == 0) {
            if (!(state->cutsceneFlags & 0x2000) && state->bossAmuletPieces >= 4) {
                levelPush(level, entrance, vehicle, cutscene);
                state->cutsceneFlags |= 0x2000;
                table = assetGet(ASSET_HUB_CUTSCENES);
                level = table[4];
                entrance = 0;
                cutscene = 0;
            }
        }
    }
    gLevelPopped = 0;
    if (firstLevel != level) {
        memFree(gLevelHeader);
        gLevelHeader = packCopy(PACK_LEVEL_HEADER, level, COLOUR_LEVEL, 0, NULL);
    }
    levelLoadAi(gLevelHeader->aiFiles);
    doorsClear();
    gLevelId = level;
    for (i = 0; i < 7; i++) {
        if (gLevelHeader->colourCycleIds[i] != NONE) {
            gLevelHeader->colourCycles[i] = assetOwn(gLevelHeader->colourCycleIds[i]);
            colourCycleInit(gLevelHeader->colourCycles[i]);
        }
    }
    if (cutscene == CUTSCENE_NONE) {
        if (trophyRaceWorld()) {
            if (gLevelHeader->raceType == RACE_NORMAL) {
                cutscene = 0;
            }
        } else if (menuIsTracksMode() == 1 && gLevelHeader->raceType == RACE_NORMAL) {
            cutscene = 0;
        }
    }
    if (gLevelHeader->raceType == RACE_NORMAL || gLevelHeader->raceType == RACE_BOSS) {
        gLevelIsRace = TRUE;
    } else {
        gLevelIsRace = FALSE;
    }
    if (isShow && gLevelHeader->raceType != RACE_MENU) {
        gLevelHeader->raceType = RACE_CUTSCENE;
    }
    musicFadeCancel();
    lightsInit(32);
    i = 0;
    if (vehicle >= 0 && vehicle < VEHICLES) {
        i = gLevelHeader->checkpointPaths[vehicle];
    }
    checkpointSetPath(i);
    i = state->world;
    if (gLevelHeader->world != NONE) {
        state->world = gLevelHeader->world;
    }
    state->level = level;
    if (i == 0 && state->world > 0) {
        gHubVehicle = gameGetVehicle();
    }
    if (state->world == 0 && i > 0 && gHubVehicle != NONE) {
        vehicle = gHubVehicle;
    }
    gameSetLoadedVehicle(vehicle);
    if (gLevelHeader->raceType == RACE_HUB) {
        if (state->world > 0) {
            i = 8 << (state->world - 1);
            if (state->world == 5) {
                if (state->balloons[0] >= 47 && state->ttAmuletPieces >= 4 && !(state->cutsceneFlags & i)) {
                    state->cutsceneFlags |= i;
                    cutscene = 5;
                }
            } else {
                if (state->balloons[state->world] >= 4 && !(state->cutsceneFlags & i)) {
                    state->cutsceneFlags |= i;
                    cutscene = 5;
                }
                i <<= 5;
                if (state->balloons[state->world] >= 8 && !(state->cutsceneFlags & i)) {
                    state->cutsceneFlags |= i;
                    cutscene = 5;
                }
            }
        }
    }
    if (players != 0 && gLevelHeader->raceType == RACE_NORMAL) {
        cutscene = CUTSCENE_NONE;
    }
    if ((gLevelHeader->raceType == RACE_NORMAL || (gLevelHeader->raceType & RACE_CHALLENGE)) && menuIsTwoPlayerAdventure()) {
        gLevelIsTimeTrial = TRUE;
        cutscene = CUTSCENE_NONE;
    } else {
        gLevelIsTimeTrial = FALSE;
    }
    if (gLevelHeader->raceType == RACE_NORMAL && !isShow && timeTrialIsChosen()) {
        cutscene = CUTSCENE_NONE;
    }
    cutsceneSetFirstId(cutscene);
    trackInit(gLevelHeader->modelId, gLevelHeader->skyId, players, vehicle, entrance, gLevelHeader->objectMapId, gLevelHeader->secondObjectMapId);
    if (gLevelHeader->fogNear == 0 && gLevelHeader->fogFar == 0 && gLevelHeader->fogR == 0 && gLevelHeader->fogG == 0 && gLevelHeader->fogB == 0) {
        for (i = 0; i < 4; i++) {
            fogClear(i);
        }
    } else {
        for (i = 0; i < 4; i++) {
            fogSet(i, gLevelHeader->fogNear, gLevelHeader->fogFar, gLevelHeader->fogR, gLevelHeader->fogG, gLevelHeader->fogB);
        }
    }
    state = gameStateGet();
    if (gLevelHeader->world != NONE) {
        state->world = gLevelHeader->world;
    }
    state->level = level;
    if (gLevelHeader->weatherOn > 0) {
        weatherStart(gLevelHeader->weatherKind, gLevelHeader->weatherOn, gLevelHeader->weatherVelX << 8, gLevelHeader->weatherVelY << 8, gLevelHeader->weatherVelZ << 8, gLevelHeader->weatherIntensity * 257, gLevelHeader->weatherOpacity * 257);
        weatherSetDepth(-1, -512);
    }
    if (gLevelHeader->skyDome == NONE) {
        gLevelHeader->skyTexture = textureLoad(gLevelHeader->skyTextureId);
        gLevelHeader->skyU = 0;
        gLevelHeader->skyV = 0;
    }
    if (gLevelHeader->lightCycleId != NONE) {
        gLevelHeader->lightCycle = assetOwn(gLevelHeader->lightCycleId);
        lightCycleInit(gLevelHeader->lightCycle);
    }
    cameraSetFov(gLevelHeader->cameraFov);
    backgroundSetBorder(gLevelHeader->backgroundR, gLevelHeader->backgroundG, gLevelHeader->backgroundB);
}

/* @implements 0x8006BD10 us levelStartMusic
   WHAT IT DOES: starts the level's music
   HOW: tune, volume and instruments; nothing when the level has none
   WAITS: no
   entry: the volume; exit: nothing */
void levelStartMusic(f32 volume) {
    if (gLevelHeader->music != 0) {
        musicChannelsReset();
        musicPlay(gLevelHeader->music);
        musicScaleTempo(volume);
        musicSetChannels(gLevelHeader->instruments);
    }
}

/* @implements 0x8006BD88 us levelGetId
   WHAT IT DOES: the number of the level that runs
   HOW: reads it
   WAITS: no
   entry: nothing; exit: the level */
s32 levelGetId(void) {
    return gLevelId;
}

/* @implements 0x8006BD98 us levelGetType
   WHAT IT DOES: the race type of the level that runs
   HOW: from its header, without a sign
   WAITS: no
   entry: nothing; exit: the race type */
u8 levelGetType(void) {
    return gLevelHeader->raceType;
}

/* @implements 0x8006BDB0 us levelGetHeader
   WHAT IT DOES: the header of the level that runs
   HOW: its address
   WAITS: no
   entry: nothing; exit: the header */
LevelHeader *levelGetHeader(void) {
    return gLevelHeader;
}

/* @implements 0x8006BDC0 us levelGetLast
   WHAT IT DOES: the last level's number
   HOW: one less than there are, in 8 bits
   WAITS: no
   entry: nothing; exit: the level (unreached) */
u8 levelGetLast(void) {
    return gLevelCount - 1;
}

/* @implements 0x8006BDDC us levelGetName
   WHAT IT DOES: a level's name in the language that is set
   HOW: from the list of names
   WAITS: no
   entry: the level; exit: the name, NULL when there is no such level */
const char *levelGetName(s32 level) {
    if (level < 0 || level >= gLevelNames->count) {
        return NULL;
    }
    return gLevelNames->names[level][menuLanguage()];
}

/* @implements 0x8006BEFC us levelFree
   WHAT IT DOES: gives back everything the level holds
   HOW: one thing after the other, the header last
   WAITS: no
   entry: nothing; exit: nothing loaded */
void levelFree(void) {
    levelFreeAi();
    backgroundSetBorder(0, 0, 0);
    soundStopLooped();
    musicStop();
    jingleStop();
    musicChannelsReset();
    lightsFree();
    trackFree();
    audioLinesReset();
    audioSetMuteMode(0);
    if (gLevelHeader->weatherOn > 0) {
        weatherFree();
    }
    if (gLevelHeader->skyDome == NONE) {
        textureFree(gLevelHeader->skyTexture);
    }
    memFree(gLevelHeader);
}

/* @implements 0x8006BFC8 us levelLoadAi
   WHAT IT DOES: loads the table the computer's racers drive by
   HOW: which one is in the header, by what has been won here and how the game is played
   WAITS: no
   entry: the header's ten numbers; exit: gAiTable */
void levelLoadAi(s8 *indices) {
    s32 flags;                  /* of the course */
    s8 index;
    GameState *state;

    index = 0;
    if (!menuIsTracksMode()) {
        state = gameStateGet();
        flags = state->courseFlags[state->level];
        if (flags & 2) {
            index = 1;
        }
        if (flags & 4) {
            index = 2;
        }
    } else {
        index = 3;
    }
    if (trophyRaceWorld()) {
        index = 4;
    }
    if (menuIsAdventureTwo()) {
        index += 5;
    }
    index = indices[index];
    if (menuActiveCodes() & 0x2000000) {
        index = 9;
    }
    if (gameGetMode() == 1) {
        index = 5;
    }
    if (index < 0 || index >= packCount(PACK_AI)) {
        index = 0;
    }
    gAiTable = packCopy(PACK_AI, index, COLOUR_LEVEL, 0, NULL);
}

/* @implements 0x8006C164 us levelFreeAi
   WHAT IT DOES: gives back the table of the computer's racers
   HOW: frees it
   WAITS: no
   entry: nothing; exit: nothing */
void levelFreeAi(void) {
    memFree(gAiTable);
}

/* @implements 0x8006C18C us levelGetAi
   WHAT IT DOES: the table of the computer's racers
   HOW: its address
   WAITS: no
   entry: nothing; exit: the table */
AiTuning *levelGetAi(void) {
    return gAiTable;
}

/* @implements 0x8006C19C us levelIsTimeTrial
   WHAT IT DOES: whether the level was loaded as a time trial
   HOW: set when it was loaded
   WAITS: no
   entry: nothing; exit: 1 or 0 */
s8 levelIsTimeTrial(void) {
    return gLevelIsTimeTrial;
}

/* @implements 0x8006C1AC us levelPush
   WHAT IT DOES: puts a level aside to be played after the one that comes first
   HOW: four numbers on the stack; nothing checks that they fit
   WAITS: no
   entry: level, entrance, vehicle, cutscene; exit: the stack */
void levelPush(s32 level, s32 entrance, s32 vehicle, s32 cutscene) {
    gLevelStack[gLevelStackTop] = level;
    gLevelStackTop++;
    gLevelStack[gLevelStackTop] = entrance;
    gLevelStackTop++;
    gLevelStack[gLevelStackTop] = vehicle;
    gLevelStackTop++;
    gLevelStack[gLevelStackTop] = cutscene;
    gLevelStackTop++;
}

/* @implements 0x8006C22C us levelPop
   WHAT IT DOES: takes back the level put aside last
   HOW: the vehicle stays as it is when none was given
   WAITS: no
   entry: where to; exit: level, entrance, vehicle, cutscene; gLevelPopped */
void levelPop(s32 *level, s32 *entrance, s32 *vehicle, s32 *cutscene) {
    s16 pushedVehicle;

    gLevelStackTop--;
    *cutscene = gLevelStack[gLevelStackTop];
    gLevelStackTop--;
    pushedVehicle = gLevelStack[gLevelStackTop];
    gLevelStackTop--;
    *entrance = gLevelStack[gLevelStackTop];
    gLevelStackTop--;
    *level = gLevelStack[gLevelStackTop];
    if (pushedVehicle != NONE) {
        *vehicle = pushedVehicle;
    }
    gLevelPopped = 1;
}

/* @implements 0x8006C2E4 us levelStackClear
   WHAT IT DOES: forgets the levels put aside
   HOW: the top goes to 0
   WAITS: no
   entry: nothing; exit: gLevelStackTop */
void levelStackClear(void) {
    gLevelStackTop = 0;
}

/* @implements 0x8006C2F0 us levelStackDepth
   WHAT IT DOES: whether levels are put aside
   HOW: four for each
   WAITS: no
   entry: nothing; exit: how many numbers are on the stack */
s16 levelStackDepth(void) {
    return gLevelStackTop;
}

/* @implements 0x8006C300 us levelBossReplay
   WHAT IT DOES: whether the boss's cutscene can be cut short: one that was seen before
   HOW: the first call after loading says no
   WAITS: no
   entry: nothing; exit: 1 or 0 */
s8 levelBossReplay(void) {
    if (gBossReplay >= 2) {
        gBossReplay = 1;
        return 0;
    }
    return gBossReplay;
}
