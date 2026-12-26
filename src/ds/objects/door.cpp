/* door.cpp: the doors of the island and its worlds: which model a door has and how it opens, which level lies behind it
   by what the player has reached, how many golden balloons it asks for (written on it), and the areas before and behind
   it: the first opens it or says why it stays shut, the second leads to the level. */
#include "ds.h"
#include "nitro.h"
#include "hub.h"

/* kinds of doors; D6 and D7 lead to races and carry a number of balloons */
enum {
    DOOR_LAST_BOSS = 0x29, DOOR_CHALLENGE = 0x62, DOOR_63 = 0x63, DOOR_WORLD = 0xAE, DOOR_CF = 0xCF, DOOR_WORLD_2 = 0xD0,
    DOOR_D1 = 0xD1, DOOR_BOSS = 0xD2, DOOR_CHALLENGE_2 = 0xD3, DOOR_LAST_BOSS_2 = 0xD4, DOOR_D5 = 0xD5,
    DOOR_RACE = 0xD6, DOOR_RACE_2 = 0xD7
};
enum { DOOR_OPENING, DOOR_CLOSING, DOOR_OPEN, DOOR_SHUT };
enum { DOOR_RISES, DOOR_TURNS, DOOR_TURNS_BACK };

#define ALL_BALLOONS 47
#define NUMBERS_FILE 0xDD4
#define NAME_DIGIT 0xE76D672F           /* the materials of the digits: one alone, the tens, the units */
#define NAME_TENS 0xE74B67AD
#define NAME_UNITS 0xE73A5FEC

struct Door : HubObject {
    void *numbers;                      /* 78: the file with the digits */
    HubObject *sign;                    /* 7C: the text that is shown */
    s32 text;                           /* 80: its number, -1 none */
    u8 model[0x188];                    /* 84 */
    Mtx43 mtx;                          /* 20C */
    s32 stage;                          /* 23C */
    s32 way;                            /* 240: how it opens */
    s32 side;                           /* 244 */
    fx32 part;                          /* 248: 0 shut, 1000 open */
    fx32 step;                          /* 24C */
    fx32 from, to;                      /* 250 */
    fx32 rest;                          /* 258: the height or turn of the shut door */
    s32 balloons;                       /* 25C: how many it asks for, -1 none */
    s32 level;                          /* 260: what lies behind it, 0 nothing yet */
    s32 sound;                          /* 264 */
};                                      /* 268 */

typedef struct {
    HubTrigger base;
    s32 door;                           /* 10: the number of the object */
    s32 f14;
} DoorTrigger;                          /* 18 */

/* conditions that a trigger asks */
typedef struct { void *vt; } TriggerNever;
typedef struct { void *vt; s32 balloons; } TriggerBalloons;

extern "C" {

extern u8 vtTriggerBalloons[];
extern u8 vtTriggerNever[];
extern u8 vtDoorTrigger[];
extern u8 vtDoor[];
extern u8 vtDoorPart[];
extern u8 vtWorldExit[];

void bossRacesDone(s32 boss, u8 *done);
s32 doorFindLevel(Door *self, HubPlace *behind);
void doorMakeTriggers(Door *self, HubPlace *before, HubPlace *behind);
void doorSetModel(Door *self, s32 file);
DoorTrigger *doorTriggerInit(DoorTrigger *self);
void doorTriggerSetDoor(DoorTrigger *self, s32 door);
void doorDraw(Door *self, HubCamera *view);

static inline void *areaNew(void)
{
    void *area = objectNewTagged(0x28, 0x1C);

    if (area != NULL) {
        area = triggerZoneInit2(area);
    }
    return area;
}

/* an area with a lowest and a highest height */
static inline void *areaNewBetween(void)
{
    void *area = objectNewTagged(0x30, 0x1C);

    if (area != NULL) {
        area = triggerCylinderInit(area);
    }
    return area;
}

static inline ExitTrigger *exitNew(void)
{
    ExitTrigger *trigger = (ExitTrigger *) objectNewTagged(sizeof(ExitTrigger), 0x1C);

    if (trigger != NULL) {
        trigger = exitTriggerInit(trigger);
    }
    return trigger;
}

/* an exit that asks first how the level is to be played */
static inline ExitTrigger *worldExitNew(void)
{
    ExitTrigger *trigger = (ExitTrigger *) objectNewTagged(sizeof(ExitTrigger), 0x1C);

    if (trigger != NULL) {
        exitTriggerInit2(trigger);
        trigger->base.vt = vtWorldExit;
    }
    return trigger;
}

static inline TriggerNever *triggerNeverNew(void)
{
    TriggerNever *condition = (TriggerNever *) objectNewTagged(sizeof(TriggerNever), 0x1C);

    if (condition != NULL) {
        condition->vt = vtTriggerNever;
    }
    return condition;
}

static inline TriggerBalloons *triggerBalloonsNew(void)
{
    TriggerBalloons *condition = (TriggerBalloons *) objectNewTagged(sizeof(TriggerBalloons), 0x1C);

    if (condition != NULL) {
        condition->vt = vtTriggerBalloons;
    }
    return condition;
}

/* @implements ov1:020E3C34 ds doorInit */
Door *doorInit(Door *self)
{
    solidObjectInit(self);
    *(void **) self = vtDoor;
    self->vt2 = vtDoorPart;
    hitMeshSetFresh(self->model);
    self->stage = DOOR_SHUT;
    self->way = DOOR_RISES;
    self->side = 0;
    self->step = 0xF6;
    self->to = 0;
    self->from = 0;
    self->part = 0;
    self->rest = 0;
    self->sign = NULL;
    self->text = -1;
    self->sound = 0;
    return self;
}

/* @implements ov1:020E3C9C ds doorDestroy */
Door *doorDestroy(Door *self)
{
    *(void **) self = vtDoor;
    self->vt2 = vtDoorPart;
    hitMeshDestroy(self->model);
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov1:020E3CC4 ds doorDelete */
Door *doorDelete(Door *self)
{
    *(void **) self = vtDoor;
    self->vt2 = vtDoorPart;
    hitMeshDestroy(self->model);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020E3CF0 ds worldRacesDone
   whether all four races of a world are won, and whether all with the silver coins */
void worldRacesDone(s32 world, u8 *allWon, u8 *allSilver)
{
    s32 races[4];
    u8 won, silver;

    worldGetTracks(world, races);
    won = 0;
    silver = 0;
    for (s32 i = 0; i < 4; i++) {
        if (progressHasWon(PROGRESS, races[i])) {
            won++;
        }
        if (progressHasCoins(PROGRESS, races[i])) {
            silver++;
        }
    }
    *allWon = won == 4;
    *allSilver = silver == 4;
}

/* @implements ov1:020E3D58 ds raceBossDone
   bossRacesDone for the boss of the world a race belongs to */
void raceBossDone(s32 race, u8 *done)
{
    bossRacesDone(trackGetBoss(race), done);
}

/* @implements ov1:020E3D68 ds bossRacesDone
   which of the two races against a boss are won */
void bossRacesDone(s32 boss, u8 *done)
{
    switch (boss) {
    case 0x84:
        done[0] = progressHas(PROGRESS, 0x20);
        done[1] = progressHas(PROGRESS, 0x40);
        break;
    case 0x85:
        done[0] = progressHas(PROGRESS, 0x80);
        done[1] = progressHas(PROGRESS, 0x100);
        break;
    case 0x86:
        done[0] = progressHas(PROGRESS, 0x200);
        done[1] = progressHas(PROGRESS, 0x400);
        break;
    case 0x87:
        done[0] = progressHas(PROGRESS, 0x800);
        done[1] = progressHas(PROGRESS, 0x1000);
        break;
    default:
        done[0] = 0;
        done[1] = 0;
        break;
    }
}

/* @implements ov1:020E3DF4 ds doorStart */
void doorStart(Door *self)
{
    s32 file = -1;
    BOOL large = FALSE;
    fx32 size;
    HubPlace *behind, *before;
    u8 *base;
    s32 count;
    s32 angle;

    self->order = 3;
    self->balloons = -1;
    base = spawnerGetFirst(gSetups);
    behind = NULL;
    before = NULL;
    count = pathNodeCountPrev(self->place, base);
    for (s32 i = 0; i < count; i++) {
        HubPlace *place = pathNodeGetPrev(self->place, i, base);

        switch (place->kind) {
        case PLACE_DOOR_LEVEL:
            behind = place;
            break;
        case PLACE_DOOR_AREA:
            before = place;
            break;
        }
    }
    self->level = doorFindLevel(self, behind);

    switch (self->kind) {
    case DOOR_RACE:
    case DOOR_RACE_2: {
        s32 forRace, forSilver;
        HubPlace *place;

        place = self->place;
        size = place->size;
        angle = place->angle;
        forRace = place->isFirst;
        forSilver = place->isSecond;
        file = 0xBC5;
        self->way = DOOR_RISES;
        self->text = 0x127F;
        if (self->level == 0) {
            switch (progressGetPlace(PROGRESS, gameKind, trackRowGetTrack(behind->row))) {
            case -1:
            case 0:
                file = 0x12E8;
                break;
            case 1:
                file = 0x12E9;
                break;
            case 2:
                file = 0xF98;
                break;
            }
            self->balloons = 0;
            self->text = -1;
        } else {
            s32 race = trackOfScene(self->level);
            BOOL second = sceneIsSilverCoins(self->level);

            if (!second) {
                if (!progressHasWon(PROGRESS, race)) {
                    self->balloons = forRace;
                }
            } else if (!progressHasCoins(PROGRESS, race)) {
                self->balloons = forSilver;
            }
            if (self->balloons == -1) {
                u8 allWon, allSilver;

                self->level = 0;
                worldRacesDone(trackGetWorld(race), &allWon, &allSilver);
                self->text = 0x1280;
                if (second) {
                    if (allSilver) {
                        self->text = 0x1281;
                    }
                    switch (progressGetPlace(PROGRESS, gameKind, race)) {
                    case -1:
                    case 0:
                        file = 0x12E8;
                        break;
                    case 1:
                        file = 0x12E9;
                        break;
                    case 2:
                        file = 0xF98;
                        break;
                    }
                } else {
                    if (allWon) {
                        self->text = 0x1281;
                    }
                    file = 0xF97;
                }
            }
        }
        break;
    }
    case DOOR_BOSS: {
        u8 done[2] = { 0, 0 };

        bossRacesDone(trackRowGetScene(behind->row, 0), done);
        angle = self->place->angle;
        size = self->place->size;
        file = 0x4DE;
        self->way = DOOR_TURNS;
        self->text = done[0] ? 0x132E : 0x5A4;
        large = TRUE;
        if (self->place->balloons != 0) {
            self->way = DOOR_TURNS_BACK;
            self->text = -1;
        }
        break;
    }
    case DOOR_CHALLENGE_2:
        angle = self->place->angle;
        size = self->place->size;
        file = 0x4E1;
        self->way = DOOR_TURNS;
        if (progressHasTtAmulet(PROGRESS, progressWorldBit(gLevel))) {
            self->text = 0x13B7;
        } else {
            self->text = 0x5A3;
        }
        break;
    case DOOR_CHALLENGE:
        angle = self->place->angle;
        size = self->place->size;
        file = 0x4E0;
        self->way = DOOR_TURNS_BACK;
        self->text = -1;
        break;
    case DOOR_WORLD:
        large = TRUE;
        size = self->place->size;
        angle = self->place->angle;
        self->balloons = self->place->balloons;
        self->way = DOOR_TURNS_BACK;
        file = 0xBD1;
        self->text = self->balloons == 1 ? 0x12F7 : 0x127F;
        if (self->balloons < 10) {
            file = 0xBBA;
        }
        break;
    case DOOR_WORLD_2:
        size = self->place->size;
        angle = self->place->angle;
        self->balloons = self->place->balloons;
        file = 0xBD2;
        large = TRUE;
        self->way = DOOR_TURNS;
        self->text = -1;
        if (self->balloons < 10) {
            file = 0xBBB;
        }
        break;
    case DOOR_D1: {
        u32 won;

        angle = self->place->angle;
        size = self->place->size;
        large = TRUE;
        self->way = DOOR_TURNS_BACK;
        self->text = 0x1372;
        won = progressCountTtAmulet(PROGRESS);
        if (self->place->balloons != 0) {
            self->way = DOOR_TURNS;
            self->text = -1;
            switch (won) {
            case 0:
                file = 0x4DB;
                break;
            case 1:
                file = 0x4DB;
                break;
            case 2:
                file = 0x4DC;
                break;
            case 3:
                file = 0x4DC;
                break;
            case 4:
                file = 0x4DD;
                break;
            }
        } else {
            switch (won) {
            case 0:
                file = 0x4DB;
                break;
            case 1:
                file = 0x4DC;
                break;
            case 2:
                file = 0x4DC;
                break;
            case 3:
                file = 0x4DD;
                break;
            case 4:
                file = 0x4DD;
                break;
            }
        }
        break;
    }
    case DOOR_63:
        angle = self->place->angle;
        size = self->place->size;
        large = TRUE;
        self->way = DOOR_TURNS;
        file = 0xBBA;
        break;
    case DOOR_CF:
        angle = self->place->angle;
        size = self->place->size;
        file = 0xBBB;
        self->way = DOOR_TURNS_BACK;
        large = TRUE;
        break;
    case DOOR_LAST_BOSS_2:
        angle = self->place->angle;
        size = self->place->size;
        large = TRUE;
        self->way = DOOR_TURNS;
        file = 0x4E3;
        self->balloons = -1;
        self->text = -1;
        if (gLevel != LEVEL_ISLAND) {
            self->balloons = ALL_BALLOONS;
        }
        break;
    case DOOR_LAST_BOSS:
        angle = self->place->angle;
        size = self->place->size;
        self->way = DOOR_TURNS_BACK;
        large = TRUE;
        file = 0x4E2;
        self->balloons = -1;
        self->text = -1;
        if (gLevel != LEVEL_ISLAND) {
            self->balloons = ALL_BALLOONS;
            self->text = 0x14E1;
        }
        break;
    case DOOR_D5:
        return;
    default:
        return;
    }

    self->rot.y = angle;
    self->scale.x = size;
    self->scale.y = size;
    self->scale.z = size;
    switch (self->way) {
    case DOOR_RISES:
        self->rest = self->pos.y;
        self->from = 0;
        self->to = 0x3800;
        self->step = 0xF6;
        break;
    case DOOR_TURNS:
    case DOOR_TURNS_BACK:
        self->rest = self->rot.y;
        self->from = 0;
        self->to = 0x39000;
        self->step = 0xCD;
        if (self->kind == DOOR_LAST_BOSS || self->kind == DOOR_LAST_BOSS_2) {
            self->to = 0x4599A;
        }
        break;
    }
    if (large) {
        solidObjectSetBox(self, &self->pos, 0xA000, 0x10000, 0xA000);
    } else {
        solidObjectSetBox(self, &self->pos, 0x6000, 0x5000, 0x6000);
    }
    doorSetModel(self, file);
    doorMakeTriggers(self, before, behind);
}

/* @implements ov1:020E4368 ds doorFindLevel
   what lies behind a door now: a race, later the same with silver coins, a boss the first or second time; 0 nothing */
s32 doorFindLevel(Door *self, HubPlace *behind)
{
    s32 level = 0;

    switch (self->kind) {
    case DOOR_RACE:
    case DOOR_RACE_2:
        if (gLevel != LEVEL_WORLD_5) {
            u8 done[2];
            s32 race = trackRowGetTrack(behind->row);

            raceBossDone(race, done);
            if (!done[0]) {
                level = trackGetScene(race, 0);
            } else if (!done[1]) {
                level = trackGetScene(race, 1);
            } else {
                level = 0;
            }
        } else {
            u8 allWon, allSilver;
            s32 race;

            worldRacesDone(LEVEL_WORLD_5, &allWon, &allSilver);
            race = trackRowGetTrack(behind->row);
            if (allWon) {
                if (!allSilver) {
                    level = trackGetScene(race, 1);
                }
            } else {
                level = trackGetScene(race, 0);
            }
        }
        break;
    case DOOR_BOSS: {
        u8 done[2];
        u8 allWon, allSilver;
        s32 boss = trackRowGetScene(behind->row, 0);
        u32 first, second;
        s32 scene;

        worldRacesDone(sceneGetWorld(boss), &allWon, &allSilver);
        bossRacesDone(boss, done);
        first = 0;
        second = 0;
        scene = 0;
        switch (boss) {
        case 0x84:
            first = 1;
            second = 0x10;
            scene = 0x9D;
            break;
        case 0x85:
            first = 2;
            second = 0x20;
            scene = 0xA0;
            break;
        case 0x86:
            first = 4;
            second = 0x40;
            scene = 0xA3;
            break;
        case 0x87:
            first = 8;
            second = 0x80;
            scene = 0xA6;
            break;
        case 0x88:
            first = 0x100;
            second = 0x100;
            scene = 0xB1;
            break;
        case 0x89:
            first = 0x200;
            second = 0x200;
            scene = 0xB2;
            break;
        }
        if (allWon) {
            if (allSilver) {
                if (!done[1]) {
                    if (!progressHasStory(PROGRESS, second)) {
                        level = scene;
                    } else {
                        level = boss;
                    }
                } else {
                    level = 0;
                }
            } else if (!done[0]) {
                if (!progressHasStory(PROGRESS, first)) {
                    level = scene;
                } else {
                    level = boss;
                }
            }
        }
        break;
    }
    case DOOR_D1:
        level = 0;
        break;
    case DOOR_CHALLENGE:
    case DOOR_CHALLENGE_2: {
        s32 world = progressWorldBit(gLevel);
        u32 keys;

        switch (gLevel) {
        case 0x79:
            keys = 1;
            break;
        case 0x7A:
            keys = 8;
            break;
        case 0x7B:
            keys = 4;
            break;
        case 0x7C:
            keys = 2;
            break;
        }
        if (progressHasKey(PROGRESS, keys) && !progressHasTtAmulet(PROGRESS, world)) {
            level = LEVEL_CHALLENGE;
        }
        break;
    }
    case DOOR_LAST_BOSS:
    case DOOR_LAST_BOSS_2:
        if (gLevel == LEVEL_ISLAND) {
            level = 0x88;
        } else if (!progressHasStory(PROGRESS, 0x200)) {
            level = 0xB2;
        } else {
            level = 0x89;
        }
        break;
    case DOOR_WORLD:
    case DOOR_WORLD_2:
        level = trackRowGetScene(behind->row, 0);
        break;
    case DOOR_63:
    case DOOR_CF:
        level = LEVEL_ISLAND;
        break;
    case DOOR_D5:
        break;
    }
    return level;
}

/* @implements ov1:020E4588 ds doorMakeTriggers
   the areas before and behind the door; two halves of a door share them */
void doorMakeTriggers(Door *self, HubPlace *before, HubPlace *behind)
{
    fx32 radius;
    u8 *base;
    s32 count;
    void *area;
    void *areaBehind = NULL;
    DoorTrigger *opener = NULL;
    ExitTrigger *exit = NULL;

    if (before != NULL) {
        radius = before->radius;
        if (self->kind == DOOR_D1 && progressCountTtAmulet(PROGRESS) != 4) {
            radius = 0x6000;
        }
        area = triggerSetFindZone(gAreas, before->x, before->z, radius);
        if (area == NULL) {
            switch (self->level) {
            case LEVEL_WORLD_3:
                area = objectNewTagged(0x30, 0x1C);
                if (area != NULL) {
                    area = triggerCylinderInit(area);
                }
                triggerCylinderSetHeight(area, 0x6800, 0xC000);
                break;
            case LEVEL_WORLD_2:
                area = objectNewTagged(0x30, 0x1C);
                if (area != NULL) {
                    area = triggerCylinderInit(area);
                }
                triggerCylinderSetHeight(area, (fx32) 0x80000000, 0);
                break;
            default:
                area = objectNewTagged(0x28, 0x1C);
                if (area != NULL) {
                    area = triggerZoneInit2(area);
                }
                break;
            }
            triggerZonePlace(area, before->x, before->z, radius, 0);
            triggerSetAddZone(gAreas, area);
        }
        opener = (DoorTrigger *) objectNewTagged(sizeof(DoorTrigger), 0x1C);
        if (opener != NULL) {
            opener = doorTriggerInit(opener);
        }
        doorTriggerSetDoor(opener, self->id);
        triggerZoneAddAction(area, opener);
    }

    if (behind != NULL) {
        areaBehind = triggerSetFindZone(gAreas, behind->x, behind->z, behind->size);
        if (areaBehind == NULL) {
            switch (self->kind) {
            case DOOR_RACE:
            case DOOR_RACE_2:
                if (self->level == 0) {
                    s32 race = trackRowGetTrack(behind->row);
                    BOOL done;

                    if (gLevel == LEVEL_WORLD_5) {
                        u8 allWon, allSilver;

                        worldRacesDone(LEVEL_WORLD_5, &allWon, &allSilver);
                        done = allWon && allSilver;
                    } else {
                        u8 bossDone[2];

                        raceBossDone(race, bossDone);
                        done = bossDone[0] && bossDone[1];
                    }
                    if (done) {
                        areaBehind = areaNew();
                        exit = worldExitNew();
                        self->level = trackGetScene(race, 0);
                    }
                } else {
                    areaBehind = areaNew();
                    exit = exitNew();
                }
                break;
            case DOOR_BOSS:
                if (self->level == 0) {
                    u8 bossDone[2];
                    s32 boss = worldGetBoss(gLevel);

                    bossRacesDone(boss, bossDone);
                    if (bossDone[0] && bossDone[1]) {
                        areaBehind = areaNew();
                        exit = worldExitNew();
                        self->level = boss;
                    }
                } else {
                    areaBehind = areaNew();
                    exit = exitNew();
                }
                break;
            default:
                if (self->level != 0) {
                    switch (self->level) {
                    case LEVEL_WORLD_2:
                        areaBehind = areaNewBetween();
                        triggerCylinderSetHeight(areaBehind, (fx32) 0x80000000, 0);
                        break;
                    default:
                        areaBehind = areaNew();
                        break;
                    }
                    exit = exitNew();
                }
                break;
            }
            if (areaBehind != NULL && exit != NULL) {
                triggerZonePlace(areaBehind, behind->x, behind->z, behind->size, 0);
                exitTriggerSetLevel(exit, self->level);
                triggerZoneAddAction(areaBehind, exit);
                triggerSetAddZone(gAreas, areaBehind);
                base = spawnerGetFirst(gSetups);
                count = pathNodeCountNext(behind, base);
                for (s32 i = 0; i < count; i++) {
                    HubPlace *start = pathNodeGetNext(behind, i, base);

                    if (start->kind == PLACE_EXIT_START) {
                        exitTriggerSetStart(exit, start);
                    }
                }
            }
        } else {
            exit = (ExitTrigger *) triggerZoneGetAction(areaBehind, 0);
        }
    }

    if (opener != NULL) {
        if (areaBehind == NULL) {
            if (self->kind == DOOR_D1) {
                if (progressCountTtAmulet(PROGRESS) != 4) {
                    triggerActionSetCondition(opener, triggerNeverNew());
                }
            } else {
                triggerActionSetCondition(opener, triggerNeverNew());
            }
        } else {
            switch (self->kind) {
            case DOOR_WORLD:
            case DOOR_WORLD_2:
            case DOOR_RACE:
            case DOOR_RACE_2:
                if (self->balloons > 0) {
                    TriggerBalloons *condition = triggerBalloonsNew();

                    condition->balloons = self->balloons;
                    triggerActionSetCondition(opener, condition);
                    condition = triggerBalloonsNew();
                    condition->balloons = self->balloons;
                    triggerActionSetCondition(exit, condition);
                }
                break;
            case DOOR_LAST_BOSS:
            case DOOR_LAST_BOSS_2:
                if (gLevel != LEVEL_ISLAND
                    && (!progressWorldIs(PROGRESS, 0x80000) || progressGetBalloons(PROGRESS) != ALL_BALLOONS)) {
                    triggerActionSetCondition(opener, triggerNeverNew());
                    triggerActionSetCondition(exit, triggerNeverNew());
                }
                break;
            }
        }
    }
}

/* @implements ov1:020E49F0 ds doorSetModel
   the model, with the number of balloons written on it: two digits, or on a pair of doors one on each */
void doorSetModel(Door *self, s32 file)
{
    s32 tens, units;

    hitMeshLoad(self->model, file);
    switch (self->kind) {
    case DOOR_CHALLENGE:
    case DOOR_63:
    case DOOR_CF:
    case DOOR_D1:
    case DOOR_BOSS:
    case DOOR_CHALLENGE_2:
    case DOOR_LAST_BOSS_2:
    case DOOR_D5:
        break;
    case DOOR_RACE:
    case DOOR_RACE_2:
        if (self->balloons > 0) {
            self->numbers = assetGet(NUMBERS_FILE);
            modelAddTextures(self->model, self->numbers);
            if (self->balloons < 10) {
                modelHidePart(self->model, 0);
                modelHidePart(self->model, 1);
                modelChangeTexture(self->model, NAME_DIGIT, self->numbers, self->balloons);
            } else {
                modelHidePart(self->model, 2);
                tens = divideS32(self->balloons, 10);
                units = self->balloons - tens * 10;
                modelChangeTexture(self->model, NAME_TENS, self->numbers, tens);
                modelChangeTexture(self->model, NAME_UNITS, self->numbers, units);
            }
            self->list = -1;
        }
        break;
    case DOOR_WORLD:
    case DOOR_WORLD_2:
        self->numbers = assetGet(NUMBERS_FILE);
        modelAddTextures(self->model, self->numbers);
        tens = divideS32(self->balloons, 10);
        units = self->balloons - tens * 10;
        if (self->kind == DOOR_WORLD_2) {
            if (tens != 0) {
                modelChangeTexture(self->model, NAME_TENS, self->numbers, tens);
            } else {
                modelChangeTexture(self->model, NAME_TENS, self->numbers, units);
            }
        } else {
            modelChangeTexture(self->model, NAME_TENS, self->numbers, units);
        }
        break;
    }
}

/* @implements ov1:020E4B44 ds doorUpdate */
void doorUpdate(Door *self)
{
    fx32 way;

    switch (self->stage) {
    case DOOR_OPEN:
    case DOOR_SHUT:
        if (self->sound != 0) {
            soundStop(self->sound);
            self->sound = 0;
        }
        break;
    case DOOR_OPENING:
        self->part += self->step;
        break;
    case DOOR_CLOSING:
        self->part -= self->step;
        break;
    }
    if (self->part >= FX_ONE && self->stage != DOOR_OPEN) {
        self->stage = DOOR_OPEN;
        soundPlaySimple(0x3D, FX_ONE, 3, 0);
    }
    if (self->part <= 0 && self->stage != DOOR_SHUT) {
        self->stage = DOOR_SHUT;
        soundPlaySimple(0x3D, FX_ONE, 3, 0);
    }
    way = fxLerp(self->from, self->to, self->part);
    switch (self->way) {
    case DOOR_RISES:
        self->pos.y = self->rest + way;
        break;
    case DOOR_TURNS_BACK:
        if (self->side == 0) {
            self->rot.y = self->rest - way;
        } else {
            self->rot.y = self->rest + way;
        }
        break;
    case DOOR_TURNS:
        if (self->side == 0) {
            self->rot.y = self->rest + way;
        } else {
            self->rot.y = self->rest - way;
        }
        break;
    }
    hitMeshPlace(self->model, &self->scale, &self->rot, &self->pos);
    placedGetMtx(self, &self->mtx);
}

/* @implements ov1:020E4C78 ds doorDraw */
void doorDraw(Door *self, HubCamera *view)
{
    GXDLInfo list;

    drawListBegin(&list);
    modelBegin(self->model, &view->eye, &self->mtx, &list);
    drawListEnd(&list);
    if (self->list == -1) {
        keptListBegin(*(s32 *) &self->model[0x10], &self->list, &list);
        modelFinish(self->model, &list);
        keptListEnd(self->list, &list);
    }
    keptListDraw(self->list);
}

/* @implements ov1:020E4CDC ds doorOpen */
void doorOpen(Door *self)
{
    if (self->stage != DOOR_OPEN) {
        if (self->stage != DOOR_OPENING && self->sound == 0) {
            self->sound = soundPlaySimple(0x18, FX_ONE, 2, 0);
        }
        self->stage = DOOR_OPENING;
    }
}

/* @implements ov1:020E4D14 ds doorClose */
void doorClose(Door *self)
{
    if (self->stage != DOOR_SHUT) {
        if (self->stage != DOOR_CLOSING && self->sound == 0) {
            self->sound = soundPlaySimple(0x18, FX_ONE, 2, 0);
        }
        self->stage = DOOR_CLOSING;
    }
}

/* @implements ov1:020E4D4C ds doorShowText
   says why the door stays shut; 127F has the number of balloons in it */
void doorShowText(Door *self)
{
    if (self->text != -1 && self->sign == NULL) {
        self->sign = (HubObject *) objectListMakeOwn(gObjects, 0xEE, 1, 0, 0, 0);
        ((u8 *) self->sign)[0xB0] = 15;
        textBoxSetText(self->sign, self->text);
        textBoxLockKeys(self->sign);
        textBoxSetQuick(self->sign);
        switch (self->text) {
        case 0x127F: {
            u16 number[10];

            textFromNumber(self->balloons, number);
            textBoxSetInsert(self->sign, number);
            soundMenuDenied();
            break;
        }
        case 0x5A3:
        case 0x5A4:
        case 0x1280:
        case 0x1281:
        case 0x132E:
            soundMenuDenied();
            break;
        case 0x13B7:
            break;
        }
        G2S_SetBlendAlpha(1, 0x14, 10, 6);
    }
}

/* @implements ov1:020E4E28 ds doorHideText */
void doorHideText(Door *self)
{
    if (self->sign != NULL) {
        objectKill(self->sign);
        self->sign = NULL;
    }
}

/* @implements ov1:020E4E3C ds doorTriggerInit */
DoorTrigger *doorTriggerInit(DoorTrigger *self)
{
    triggerActionInit(self);
    self->base.vt = vtDoorTrigger;
    self->door = -1;
    return self;
}

/* @implements ov1:020E4E58 ds doorTriggerSetDoor */
void doorTriggerSetDoor(DoorTrigger *self, s32 door)
{
    self->door = door;
}

/* @implements ov1:020E4E5C ds doorTriggerEnter */
void doorTriggerEnter(DoorTrigger *self)
{
    doorOpen((Door *) objectListFindId(gObjects, self->door));
}

/* @implements ov1:020E4E74 ds doorTriggerRefuse
   comes in although the condition is not met */
void doorTriggerRefuse(DoorTrigger *self)
{
    doorShowText((Door *) objectListFindId(gObjects, self->door));
}

/* @implements ov1:020E4E8C ds doorTriggerLeave */
void doorTriggerLeave(DoorTrigger *self)
{
    Door *door = (Door *) objectListFindId(gObjects, self->door);

    doorClose(door);
    doorHideText(door);
}

/* @implements ov1:020E4EAC ds triggerBalloonsTest */
BOOL triggerBalloonsTest(TriggerBalloons *self)
{
    if (self->balloons <= progressGetBalloons(PROGRESS)) {
        return TRUE;
    }
    return FALSE;
}

/* @implements ov1:020E4EC8 ds triggerNeverTest */
BOOL triggerNeverTest(TriggerNever *self)
{
    return FALSE;
}

/* @implements ov1:020E4ECC ds doorTriggerDestroy */
DoorTrigger *doorTriggerDestroy(DoorTrigger *self)
{
    triggerActionDestroy2(self);
    return self;
}

/* @implements ov1:020E4ED8 ds doorTriggerDelete */
DoorTrigger *doorTriggerDelete(DoorTrigger *self)
{
    triggerActionDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020E4EEC ds doorDrawThunk */
asm void doorDrawThunk(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =doorDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
