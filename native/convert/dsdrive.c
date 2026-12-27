/* dsdrive.c: what the racers of the Nintendo DS cartridge drive with (dsdrive.h): the numbers of its program
 * that say how each of its racers drives, and the ground of its own tracks as its wheels and walls are
 * tried there. All of it is taken over as it stands, but for how far Taj and Wizpig turn (HeavyTurns). */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "ds.h"
#include "dsdrive.h"
#include "dsracers.h"
#include "dsshape.h"
#include "dstrack.h"
#include "racers.h"
#include "level.h"

/* tables of the program */
#define DRIVER_STATS 0x02097C08         /* gDriverStats: for each racer where his numbers are, and the next one's */
#define BOSS_STATS 0x02097ACC           /* gBossRaceStats */
#define BOOST_KINDS 0x02097FA4          /* gBoostKinds */
#define SURFACE_KINDS 0x02097CD4        /* surfaceKinds */
#define SQUASH_DOWN 0x0208CAC4          /* racerSquashDown */
#define SQUASH_BACK_HEIGHTS 0x0208CAD8  /* racerSquashBackHeights */
#define SQUASH_BACK_WIDTHS 0x0208CB00   /* racerSquashBackWidths */
#define CAR_WHEELS 0x02096D10           /* carWheelBones */
#define HOVER_WHEELS 0x0209715C         /* hovercraftWheelBones */
#define SINES 0x0208DE00                /* FX_SinCosTable_ */
#define ANGLES 0x02091E00               /* FX_AtanTable_ */
#define STATS_BYTES 0x34
#define BOOST_BYTES 0x1C
#define SURFACE_BYTES 0x18

#define MACHINE_DRIVER 3                /* whose numbers the computer's cars have there: Diddy's */
#define RACERS 14
#define NOBODY 0                        /* the row of one who is not in that game */

/* the racers of this game, in its order, by their numbers there: Krunch, Bumper, Tiptup, Conker, Timber,
 * Banjo, Drumstick, Pipsy, T.T., Diddy, Tiny, Dixie, Taj, Wizpig. Conker and Banjo are not in it */
static const s8 sDrivers[RACERS] = { 8, 5, 1, NOBODY, 6, NOBODY, 9, 2, 10, 3, 4, 7, 11, 12 };

/* a vehicle's body, its points the wheels are at, and how much lower than those they stand: in the
 * code there (getWheelHeight); all four hang as low as the first */
static const struct {
    s32 file;
    u32 points;                         /* 0: they are in the code too */
    s32 height;
} sWheels[DS_VEHICLES] = {
    { 0x513, CAR_WHEELS, 0x214 },
    { 0x56F, HOVER_WHEELS, 0x30A },
    { 0x56E, 0, 0x2B8 },
};
static const s8 sPlaneWheels[DS_WHEELS] = { 14, 15, 10, 11 };
#define MODEL_POINTS 0x28               /* where a model's file says where its points are */

static s32 Word(const u8 *at) {
    return (s32) le32(at);
}

static void StatsRead(const u8 *from, DsStats *to) {
    to->weight = Word(from);
    to->steerSlow = Word(from + 4);
    to->steerFast = Word(from + 8);
    to->steerRate = le16(from + 0xC);
    to->power = le16(from + 0xE);
    to->topSpeed = le16(from + 0x10);
    to->driftSpeed = le16(from + 0x12);
    to->planeTopSpeed = Word(from + 0x14);
    to->planeSteer = Word(from + 0x18);
    to->planeTurnRate = Word(from + 0x1C);
    to->planeLowerSpeed = Word(from + 0x20);
    to->hoverTopSpeed = Word(from + 0x24);
    to->hoverTurnStep = Word(from + 0x28);
    to->hoverTurnMost = Word(from + 0x2C);
    to->hoverPower = Word(from + 0x30);
}

static const u8 *StatsOf(s32 driver) {
    return ds_program(le32(ds_program(DRIVER_STATS + driver * 8, 4)), STATS_BYTES);
}

/* Taj and Wizpig turn there at full speed as they do at rest, and in the air and over water as the lightest do. A key or
 * a stick at its end would so turn the two heaviest sharper than anybody, with no need to slide. So their cars lose
 * at speed what everyone else's do, and their planes turn as Krunch's. Every hovercraft there turns its nose far faster
 * than those of this game, so theirs turn as Krunch's does here */
#define STEER_LOST 16                   /* steerSlow to steerFast, of all the others */
#define HOVER_TURN (561 << 4)           /* the most Krunch's turns in a frame with the stick at its end (hoverUpdate), measured */

static void HeavyTurns(DsStats *stats) {
    s32 i;

    for (i = CHARACTER_TAJ; i <= CHARACTER_WIZPIG; i++) {
        stats[i].steerFast = stats[i].steerSlow / STEER_LOST;
        stats[i].hoverTurnMost = HOVER_TURN;
        stats[i].planeTurnRate = stats[CHARACTER_KRUNCH].planeTurnRate;
    }
}

static void WordsRead(u32 address, s32 *to, s32 count) {
    const u8 *from;
    s32 i;

    from = ds_program(address, count * 4);
    for (i = 0; i < count; i++) {
        to[i] = Word(from + i * 4);
    }
}

static void WheelsRead(s32 vehicle, DsVec *wheels) {
    DsFile file;
    const u8 *point;
    s32 number;
    s32 i;

    file = ds_file(sWheels[vehicle].file, DS_ANY_TYPE);
    for (i = 0; i < DS_WHEELS; i++) {
        number = sWheels[vehicle].points != 0 ? Word(ds_program(sWheels[vehicle].points + i * 4, 4)) : sPlaneWheels[i];
        point = ds_part(&file, le32(ds_part(&file, MODEL_POINTS, 1, 4)) + number * 6, 1, 6);
        wheels[i].x = (s16) le16(point);
        wheels[i].y = (s16) le16(point + 2) - sWheels[vehicle].height;
        wheels[i].z = (s16) le16(point + 4);
        wheels[i].y = wheels[0].y;
    }
}

void conv_dsdrive(void) {
    DsTables *tables;
    const u8 *from;
    s32 i;

    if (!ds_present()) {
        return;
    }
    dkr_pack_begin(PACK_ID(PACK_DS_DRIVE, 0));
    tables = dkr_pack_alloc(sizeof(DsTables));
    from = ds_program(SINES, sizeof(tables->sines));
    for (i = 0; i < 0x1000; i++) {
        tables->sines[i][0] = (s16) le16(from + i * 4);
        tables->sines[i][1] = (s16) le16(from + i * 4 + 2);
    }
    from = ds_program(ANGLES, sizeof(tables->angles));
    for (i = 0; i < 0x81; i++) {
        tables->angles[i] = (s16) le16(from + i * 2);
    }
    for (i = 0; i < RACERS; i++) {
        if (sDrivers[i] != NOBODY) {
            StatsRead(StatsOf(sDrivers[i]), &tables->stats[i]);
        }
    }
    HeavyTurns(tables->stats);
    StatsRead(ds_program(BOSS_STATS, STATS_BYTES), &tables->bossStats);
    StatsRead(StatsOf(MACHINE_DRIVER), &tables->machineStats);
    from = ds_program(BOOST_KINDS, DS_BOOST_KINDS * BOOST_BYTES);
    for (i = 0; i < DS_BOOST_KINDS; i++, from += BOOST_BYTES) {
        tables->boosts[i] = (DsBoost) { Word(from), Word(from + 4), Word(from + 8), Word(from + 12), Word(from + 16),
                                        Word(from + 20), Word(from + 24) };
    }
    from = ds_program(SURFACE_KINDS, 5 * SURFACE_BYTES);
    for (i = 0; i < 5; i++, from += SURFACE_BYTES) {
        tables->surfaces[i] = (DsSurfaceKind) { Word(from), Word(from + 4), Word(from + 8), Word(from + 12), Word(from + 16),
                                                Word(from + 20) };
    }
    WordsRead(SQUASH_DOWN, tables->squashDown, DS_SQUASH_DOWN);
    WordsRead(SQUASH_BACK_HEIGHTS, tables->squashBackHeights, DS_SQUASH_BACK);
    WordsRead(SQUASH_BACK_WIDTHS, tables->squashBackWidths, DS_SQUASH_BACK);
    for (i = 0; i < DS_VEHICLES; i++) {
        WheelsRead(i, tables->wheels[i]);
    }
    dkr_pack_end(tables);
}

/* ---- the ground of a track ---------------------------------------------------------------- */

#define FILE_AREAS 0x00
#define FILE_AREA_LIST 0x04
#define FILE_TEXTURE_FLAGS 0x08
#define FILE_TREE 0x20
#define FILE_LOWEST 0x2C
#define AREA_BYTES 0x6C
#define GROUP_BYTES 12
#define TRIANGLE_BYTES 20
#define CORNER_BYTES 6

static DsVec VecAt(const u8 *from) {
    return (DsVec) { Word(from), Word(from + 4), Word(from + 8) };
}

static void AreaRead(const DsFile *file, u32 at, DsArea *area, s32 *textures) {
    const u8 *head;
    const u8 *from;
    DsGroup *groups;
    DsTriangle *triangles;
    DsVec16 *corners;
    u32 *cells;
    u32 word;
    s32 count;
    s32 cornerCount;
    s32 i;
    s32 j;

    head = ds_part(file, at, 1, AREA_BYTES);
    area->flags = le32(head);
    area->groupCount = le16(head + 4);
    cornerCount = le16(head + 6);
    area->origin = VecAt(head + 0x24);
    area->min = VecAt(head + 0x3C);
    area->size = VecAt(head + 0x48);
    area->gridMin = VecAt(head + 0x54);
    area->gridSize = VecAt(head + 0x60);
    groups = dkr_pack_alloc(area->groupCount * sizeof(DsGroup));
    from = ds_part(file, at + AREA_BYTES, area->groupCount, GROUP_BYTES);
    count = 0;
    for (i = 0; i < area->groupCount; i++, from += GROUP_BYTES) {
        groups[i] = (DsGroup) { le16(from), le16(from + 2), le32(from + 4), le32(from + 8) };
        count = MAX(count, groups[i].first + groups[i].count);
    }
    triangles = dkr_pack_alloc(count * sizeof(DsTriangle));
    from = ds_part(file, at + le32(head + 0x0C), count, TRIANGLE_BYTES);
    for (i = 0; i < count; i++, from += TRIANGLE_BYTES) {
        triangles[i].texture = (s16) le16(from);
        triangles[i].normal = (DsVec16) { (s16) le16(from + 2), (s16) le16(from + 4), (s16) le16(from + 6) };
        word = le32(from + 8);
        for (j = 0; j < 3; j++) {
            triangles[i].corners[j] = word >> j * 10 & 0x3FF;
            if (triangles[i].corners[j] >= cornerCount) {
                conv_stop("file %d of the DS cartridge has a triangle with a corner it has not", file->number);
            }
        }
        triangles[i].axis = word >> 30;
        *textures = MAX(*textures, (triangles[i].texture >> 1) + 1);
    }
    cells = dkr_pack_alloc(count * sizeof(u32));
    from = ds_part(file, at + le32(head + 0x10), count, 4);
    for (i = 0; i < count; i++) {
        cells[i] = le32(from + i * 4);
    }
    corners = dkr_pack_alloc(cornerCount * sizeof(DsVec16));
    from = ds_part(file, at + le32(head + 0x14), cornerCount, CORNER_BYTES);
    for (i = 0; i < cornerCount; i++, from += CORNER_BYTES) {
        corners[i] = (DsVec16) { (s16) le16(from), (s16) le16(from + 2), (s16) le16(from + 4) };
    }
    area->groups = groups;
    area->triangles = triangles;
    area->cells = cells;
    area->corners = corners;
}

/* how long the list of halves is that begins there */
static s32 TreeLength(const DsFile *file, u32 at, s32 from) {
    s32 axis;
    s32 below;
    s32 above;

    axis = (s16) le16(ds_part(file, at + from * 2, 1, 2));
    if (axis < 0) {
        return from + 1 - axis;
    }
    above = from + 4 + (s16) le16(ds_part(file, at + from * 2 + 6, 1, 2));
    below = TreeLength(file, at, from + 4);
    above = TreeLength(file, at, above);
    return MAX(below, above);
}

/* ---- the same of a level of this cartridge ------------------------------------------------- */

/* There each triangle has a mark that says whether wheels stand on it. Here it goes by how steep it is, as
 * for this game's own racers: STEEP_Y in ../src/tracks/collision.c */
#define STEEP_Y 0.45f
#define FLAGS_DRIVE 0x401
#define FLAGS_WALL 0x5
#define FLAG_HIDDEN 0x8
#define FLAG_NOT_PLANES 0x40000         /* a plane flies through it */
#define FLAG_CARS_ONLY 0x80000          /* and a hovercraft */
#define AREA_ROOM 0x1000                /* triangles of a block */

/* the kind of ground there that a surface of this game is */
static u16 GroundOf(s32 surface) {
    switch (surface) {
    case 1:
        return DS_GROUND_GRASS;
    case 2:
        return DS_GROUND_SAND;
    case 13:
        return DS_GROUND_SNOW;
    case SURFACE_GRASS_ROAD:
        return DS_GROUND_ROAD | DS_GROUND_GRASS;
    case SURFACE_SAND_ROAD:
        return DS_GROUND_ROAD | DS_GROUND_SAND;
    }
    return DS_GROUND_ROAD;
}

/* a face as that game has it: its normal, the axis along which that is longest, and which way round the corners
 * go when seen along it; FALSE for one without an area */
static s32 FaceMake(const DsVec16 *corners, DsTriangle *face, f32 *up) {
    f64 a[3];
    f64 b[3];
    f64 n[3];
    f64 length;
    s32 axis;
    s32 turned;
    const DsVec16 *c[3];
    s32 i;

    for (i = 0; i < 3; i++) {
        c[i] = &corners[face->corners[i]];
    }
    a[0] = c[1]->x - c[0]->x;
    a[1] = c[1]->y - c[0]->y;
    a[2] = c[1]->z - c[0]->z;
    b[0] = c[2]->x - c[0]->x;
    b[1] = c[2]->y - c[0]->y;
    b[2] = c[2]->z - c[0]->z;
    n[0] = a[1] * b[2] - a[2] * b[1];
    n[1] = a[2] * b[0] - a[0] * b[2];
    n[2] = a[0] * b[1] - a[1] * b[0];
    length = sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (length == 0.0) {
        return FALSE;
    }
    axis = fabs(n[0]) >= fabs(n[1]) && fabs(n[0]) >= fabs(n[2]) ? 0 : fabs(n[1]) >= fabs(n[2]) ? 1 : 2;
    turned = axis == 1 ? n[1] > 0.0 : n[axis] < 0.0;
    face->normal = (DsVec16) { floor(n[0] / length * FX_ONE + 0.5), floor(n[1] / length * FX_ONE + 0.5),
                               floor(n[2] / length * FX_ONE + 0.5) };
    face->axis = axis;
    face->texture = face->texture * 2 + turned;
    *up = n[1] / length;
    return TRUE;
}

static void AreaMake(const LevelModel *level, s32 number, DsArea *area) {
    static DsTriangle sFaces[AREA_ROOM];
    const LevelBlock *block;
    const TriangleBatch *batch;
    DsGroup *groups;
    DsTriangle *triangles;
    DsTriangle face;
    DsVec16 *corners;
    DsVec16 low;
    DsVec16 high;
    DsBox box;
    u32 *cells;
    u32 flags;
    f32 up;
    s32 surface;
    s32 walls;
    s32 count;
    s32 first;
    s32 i;
    s32 j;
    s32 k;

    block = &level->blocks[number];
    if (block->triangleCount > AREA_ROOM || block->vertexCount == 0) {
        conv_stop("a block of a level has %d triangles", block->triangleCount);
    }
    corners = dkr_pack_alloc(block->vertexCount * sizeof(DsVec16));
    low = high = (DsVec16) { block->vertices[0].x, block->vertices[0].y, block->vertices[0].z };
    for (i = 0; i < block->vertexCount; i++) {
        corners[i] = (DsVec16) { block->vertices[i].x, block->vertices[i].y, block->vertices[i].z };
        low = (DsVec16) { MIN(low.x, corners[i].x), MIN(low.y, corners[i].y), MIN(low.z, corners[i].z) };
        high = (DsVec16) { MAX(high.x, corners[i].x), MAX(high.y, corners[i].y), MAX(high.z, corners[i].z) };
    }
    area->corners = corners;
    area->min = (DsVec) { low.x * 64, low.y * 64, low.z * 64 };
    area->size = (DsVec) { (high.x - low.x) * 64, (high.y - low.y) * 64, (high.z - low.z) * 64 };
    area->gridMin = area->min;
    area->gridSize = area->size;
    groups = dkr_pack_alloc((block->batchCount * 2 + 1) * sizeof(DsGroup));
    count = 0;
    for (i = 0; i < block->batchCount; i++) {
        batch = &block->batches[i];
        surface = batch->textureIndex == BATCH_NO_TEXTURE ? 0 : level->textures[batch->textureIndex].surface;
        if ((batch->flags & (0x200 | BATCH_WATER)) || surface == SURFACE_WATER || surface == SURFACE_WATER_BLOCK) {
            continue;
        }
        for (walls = 0; walls < 2; walls++) {
            first = count;
            for (j = batch->triangleStart; j < batch[1].triangleStart; j++) {
                face.texture = batch->textureIndex == BATCH_NO_TEXTURE ? DS_NO_TEXTURE : batch->textureIndex;
                for (k = 0; k < 3; k++) {
                    face.corners[k] = batch->vertexStart + block->triangles[j].vi.v[k + 1];
                }
                if (FaceMake(corners, &face, &up) && walls == ((batch->flags & BATCH_CLIFF) || up < STEEP_Y)) {
                    sFaces[count++] = face;
                }
            }
            if (count == first) {
                continue;
            }
            flags = walls ? FLAGS_WALL : FLAGS_DRIVE;
            if (batch->flags & BATCH_HIDDEN) {
                flags |= FLAG_HIDDEN;
            }
            if (surface == 17) {
                flags |= FLAG_NOT_PLANES;
            }
            if (surface == 18) {
                flags |= FLAG_CARS_ONLY;
            }
            area->flags |= flags;
            groups[area->groupCount++] = (DsGroup) { first, count - first, flags, 0 };
        }
    }
    triangles = dkr_pack_alloc((count + 1) * sizeof(DsTriangle));
    memcpy(triangles, sFaces, count * sizeof(DsTriangle));
    area->triangles = triangles;
    cells = dkr_pack_alloc((count + 1) * sizeof(u32));
    for (i = 0; i < area->groupCount; i++) {
        for (j = groups[i].first; j < groups[i].first + groups[i].count; j++) {
            box.min = box.max = (DsVec) { corners[triangles[j].corners[0]].x * 64, corners[triangles[j].corners[0]].y * 64,
                                          corners[triangles[j].corners[0]].z * 64 };
            for (k = 1; k < 3; k++) {
                low = corners[triangles[j].corners[k]];
                box.min = (DsVec) { MIN(box.min.x, low.x * 64), MIN(box.min.y, low.y * 64), MIN(box.min.z, low.z * 64) };
                box.max = (DsVec) { MAX(box.max.x, low.x * 64), MAX(box.max.y, low.y * 64), MAX(box.max.z, low.z * 64) };
            }
            cells[j] = dsAreaCells(area, &box);
            groups[i].cells |= cells[j];
        }
    }
    area->cells = cells;
    area->groups = groups;
}

void conv_dsground_like(s32 number, const LevelModel *level) {
    DsGround *ground;
    DsArea *areas;
    u16 *flags;
    s8 *surfaces;
    s32 i;

    if (!ds_present()) {
        return;
    }
    dkr_pack_begin(PACK_ID(PACK_DS_GROUND, number));
    ground = dkr_pack_alloc(sizeof(DsGround));
    ground->areaCount = level->blockCount;
    areas = dkr_pack_alloc(level->blockCount * sizeof(DsArea));
    for (i = 0; i < level->blockCount; i++) {
        AreaMake(level, i, &areas[i]);
    }
    ground->areas = areas;
    ground->textureCount = level->textureCount;
    flags = dkr_pack_alloc((level->textureCount + 1) * sizeof(u16));
    surfaces = dkr_pack_alloc(level->textureCount + 1);
    for (i = 0; i < level->textureCount; i++) {
        surfaces[i] = level->textures[i].surface;
        flags[i] = GroundOf(surfaces[i]);
    }
    ground->textureFlags = flags;
    ground->surfaces = surfaces;
    dkr_pack_end(ground);
}

/* ---- the water that rises and falls ---- */

#define AREA_RISES 0x80                 /* in the flags of an area and of a group */
#define WATER_PICTURES 0x8CE            /* waterPlacesMake: a track's own, 0xC29, is in no list of these tracks' files */
#define WATER_STEP 77                   /* from one point to the next, 64 to a unit */
#define UNIT 64

/* a corner's number, toward 0: only every so many of them is a point */
static s32 PointOf(s32 at) {
    return at - at % WATER_STEP;
}

static void PatchMake(const DsArea *area, DsVec move, const DsGroup *group, s32 number, fx32 height, DsPatch *patch) {
    const DsVec16 *corner;
    s32 i;
    s32 j;

    patch->area = number;
    patch->x1 = patch->z1 = 0x7FFFFFFF;
    patch->x2 = patch->z2 = -0x7FFFFFFF;
    for (i = 0; i < group->count; i++) {
        for (j = 0; j < 3; j++) {
            corner = &area->corners[area->triangles[group->first + i].corners[j]];
            if (i == 0 && j == 0) {
                patch->top = (((s64) (corner->y + move.y) * UNIT * (1LL << 32)) / height + 0x80000) >> 20;
            }
            patch->x1 = MIN(patch->x1, corner->x);
            patch->z1 = MIN(patch->z1, corner->z);
            patch->x2 = MAX(patch->x2, corner->x);
            patch->z2 = MAX(patch->z2, corner->z);
        }
    }
    patch->x1 = PointOf(patch->x1 + move.x);
    patch->z1 = PointOf(patch->z1 + move.z);
    patch->x2 = PointOf(patch->x2 + move.x);
    patch->z2 = PointOf(patch->z2 + move.z);
    patch->width = (patch->x2 - patch->x1) / WATER_STEP + 1;
    patch->depth = (patch->z2 - patch->z1) / WATER_STEP + 1;
}

/* how many patches an area has */
static s32 PatchCount(const DsArea *area) {
    s32 count;
    s32 i;

    count = 0;
    for (i = 0; i < area->groupCount && (area->flags & AREA_RISES); i++) {
        count += (area->groups[i].flags & AREA_RISES) != 0;
    }
    return count;
}

/* its pictures, which go to and fro */
static void WaterPictures(s32 track, DsWater *water) {
    DsFile file;
    Picture *pictures;
    s32 i;

    file = ds_file(WATER_PICTURES, DS_ANY_TYPE);
    pictures = dsshape_pictures(&file, 0, &water->pictureCount);
    water->pictures = pictures[0].number;
    water->pictureSide = pictures[0].width;
    for (i = 0; i < water->pictureCount; i++) {
        if (water->pictureCount > DS_WATER_PICTURES || pictures[i].number != water->pictures + i
            || pictures[i].width != water->pictureSide || pictures[i].height != water->pictureSide) {
            conv_stop("DS track %d has pictures of its water that do not belong together", track);
        }
    }
    free(pictures);
}

/* like: what is known of it; place: the record of its kind among the things of the track, which holds all patches */
static const DsWater *WaterMake(const DsGround *ground, const DsVec *moves, const DsWater *like, const u8 *place, s32 track) {
    DsWater *water;
    DsPatch *patches;
    s32 count;
    s32 i;
    s32 j;

    count = 0;
    for (i = 0; i < ground->areaCount; i++) {
        count += PatchCount(&ground->areas[i]);
    }
    if ((place != NULL) != (count != 0) || count > DS_WATER_PATCHES) {
        conv_stop("DS track %d has %d patches of water that rise and fall, and%s a word about them", track, count,
                  place != NULL ? "" : " not");
    }
    if (count == 0) {
        return NULL;
    }
    water = dkr_pack_alloc(sizeof(DsWater));
    *water = *like;
    water->time = (s16) le16(place + 0x14);
    water->speed = (s16) le16(place + 0x16);
    water->damping = (s16) le16(place + 0x18);
    water->width = place[0x1A] * 4;
    water->depth = place[0x1B] * 4;
    water->height = Word(place + 0x30);
    water->pictureTime = place[0x37];
    if (water->width > DS_WATER_SIDE || water->depth > DS_WATER_SIDE) {
        conv_stop("DS track %d has a field of waves %d by %d", track, water->width, water->depth);
    }
    patches = dkr_pack_alloc(count * sizeof(DsPatch));
    for (i = 0; i < ground->areaCount; i++) {
        for (j = 0; j < ground->areas[i].groupCount && (ground->areas[i].flags & AREA_RISES); j++) {
            if (ground->areas[i].groups[j].flags & AREA_RISES) {
                PatchMake(&ground->areas[i], moves[i], &ground->areas[i].groups[j], i, water->height, &patches[water->patchCount]);
                if (patches[water->patchCount].width > DS_WATER_POINTS || patches[water->patchCount].depth > DS_WATER_POINTS) {
                    conv_stop("DS track %d has too large a patch of water", track);
                }
                water->patchCount++;
            }
        }
    }
    water->patches = patches;
    return water;
}

void conv_dsground(s32 number, s32 shape, s32 track, const DsLid *lids, s32 lidCount, const u8 *water, const DsVec *flight,
                   s32 flightCount) {
    DsFile file;
    DsGround *ground;
    DsArea *areas;
    u16 *flags;
    s16 *tree;
    s8 *surfaces;
    DsLid *own;
    DsVec *moves;
    DsVec *way;
    DsWater like;
    const u8 *from;
    u32 at;
    s32 i;

    file = ds_file(shape, DS_ANY_TYPE);
    memset(&like, 0, sizeof(like));
    if (water != NULL) {
        WaterPictures(track, &like);
    }
    dkr_pack_begin(PACK_ID(PACK_DS_GROUND, number));
    ground = dkr_pack_alloc(sizeof(DsGround));
    ground->areaCount = le32(ds_part(&file, FILE_AREAS, 1, 4));
    areas = dkr_pack_alloc(ground->areaCount * sizeof(DsArea));
    at = le32(ds_part(&file, FILE_AREA_LIST, 1, 4));
    from = ds_part(&file, at, ground->areaCount, 4);
    moves = calloc(ground->areaCount, sizeof(DsVec));
    if (moves == NULL) {
        conv_stop("out of memory");
    }
    for (i = 0; i < ground->areaCount; i++) {
        moves[i] = VecAt(ds_part(&file, at + le32(from + i * 4) + 0x30, 1, 12));
        AreaRead(&file, at + le32(from + i * 4), &areas[i], &ground->textureCount);
    }
    ground->areas = areas;
    flags = dkr_pack_alloc(ground->textureCount * sizeof(u16));
    surfaces = dkr_pack_alloc(ground->textureCount);
    from = ds_part(&file, le32(ds_part(&file, FILE_TEXTURE_FLAGS, 1, 4)), ground->textureCount, 2);
    for (i = 0; i < ground->textureCount; i++) {
        flags[i] = le16(from + i * 2);
        surfaces[i] = dstrack_surface(flags[i] >> 11, track);
    }
    ground->textureFlags = flags;
    ground->surfaces = surfaces;
    at = le32(ds_part(&file, FILE_TREE, 1, 4));
    ground->treeLength = TreeLength(&file, at, 0);
    tree = dkr_pack_alloc(ground->treeLength * sizeof(s16));
    from = ds_part(&file, at, ground->treeLength, 2);
    for (i = 0; i < ground->treeLength; i++) {
        tree[i] = (s16) le16(from + i * 2);
    }
    ground->tree = tree;
    ground->lowest = Word(ds_part(&file, FILE_LOWEST, 1, 4));
    own = dkr_pack_alloc(lidCount * sizeof(DsLid));
    memcpy(own, lids, lidCount * sizeof(DsLid));
    ground->lids = own;
    ground->lidCount = lidCount;
    way = dkr_pack_alloc(flightCount * sizeof(DsVec));
    memcpy(way, flight, flightCount * sizeof(DsVec));
    ground->flight = way;
    ground->flightCount = flightCount;
    ground->water = WaterMake(ground, moves, &like, water, track);
    free(moves);
    dkr_pack_end(ground);
}
