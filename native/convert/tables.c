/* tables.c: the cartridge's tables: the small ones the game asks for by number (assets.h), the levels'
 * headers and names, how the computer drives, the texts, the lists of pictures, the particles and what
 * gives them off, and the courses' ghosts. */
#include "convert.h"
#include "assets.h"
#include "dsracers.h"
#include "dstrack.h"
#include "level.h"
#include "menu.h"
#include "particle.h"
#include "save.h"

#define FILE_AI 0
#define FILE_AI_OFFSETS 1
#define FILE_TEXTBOXES 6
#define FILE_TEXTBOX_OFFSETS 7
#define FILE_MENU_TEXTS 8
#define FILE_MENU_TEXT_TABLE 9
#define FILE_ASSETS 15
#define FILE_ASSET_OFFSETS 16
#define FILE_HUD_LIST 17
#define FILE_PICTURE_LIST 18
#define PICTURE_IS_TEXTURE 0xC000       /* in an entry of those two */
#define PICTURE_NUMBER 0x3FFF
#define FILE_WEATHER 19
#define FILE_LEVEL_OFFSETS 22
#define FILE_LEVELS 23
#define FILE_NAME_OFFSETS 24
#define FILE_NAMES 25
#define FILE_PARTICLE_OFFSETS 40
#define FILE_PARTICLES 41
#define FILE_EMITTER_OFFSETS 42
#define FILE_EMITTERS 43
#define FILE_PARTICLE_SPRITES 47
#define FILE_COURSE_GHOST_TABLE 48
#define FILE_COURSE_GHOSTS 49

/* sizes in the files */
#define AI_BYTES 24
#define BOOST_BYTES 128
#define BOOST_FLOATS 27
#define SHIELD_BYTES 16
#define CYCLE_BYTES 20
#define CYCLE_STEP_BYTES 8
#define LIGHT_BYTES 12
#define LIGHT_STEP_BYTES 4
#define LEVEL_BYTES 0xC4
#define PARTICLE_BYTES 24
#define EMITTER_BYTES 0xA0
#define GHOST_ENTRY_BYTES 8
#define GHOST_HEADER_BYTES 8
#define GHOST_NODE_BYTES 12

#define LANGUAGES 4
#define NONE 0xFFFFFFFF
#define TEXT_OFFSET 0x00FFFFFF          /* of a text box, in its index word */
#define TEXT_IS_SUBTITLES 0x80000000
#define BYTE_END 2                      /* the end of a message (textbox.c) */

/* a table of offsets and the file it cuts into parts */
typedef struct Parts {
    const char *what;
    const u8 *bytes;
    const u8 *offsets;
    u32 unit;                   /* what the offsets count: bytes or words */
    s32 count;
} Parts;

static s16 Half(const u8 *at) {
    return (s16) be16(at);
}

/* The last offset before the -1 is the end of the last part */
static Parts PartsOf(const char *what, s32 table, s32 file, u32 unit) {
    Parts parts;
    u32 table_size;
    u32 size;
    u32 offset;
    u32 before;
    s32 i;

    parts.what = what;
    parts.offsets = conv_file(table, &table_size);
    parts.bytes = conv_file(file, &size);
    parts.unit = unit;
    before = 0;
    for (i = 0; (u32) i * 4 + 4 <= table_size; i++) {
        offset = be32(parts.offsets + i * 4);
        if (offset == NONE) {
            if (i < 2) {
                conv_stop("the table of the %ss is empty", what);
            }
            parts.count = i - 1;
            return parts;
        }
        if (offset < before || offset > size / unit) {
            conv_stop("%s %d begins at 0x%X, after 0x%X, in 0x%X bytes", what, i, offset, before, size);
        }
        before = offset;
    }
    conv_stop("the table of the %ss has no end", what);
}

static const u8 *PartAt(const Parts *parts, s32 number, u32 *size) {
    u32 start;

    start = be32(parts->offsets + number * 4) * parts->unit;
    *size = be32(parts->offsets + number * 4 + 4) * parts->unit - start;
    return parts->bytes + start;
}

/* the same, of a size that is known */
static const u8 *PartOf(const Parts *parts, s32 number, u32 want) {
    const u8 *at;
    u32 size;

    at = PartAt(parts, number, &size);
    if (size != want) {
        conv_stop("%s %d has 0x%X bytes, not 0x%X", parts->what, number, size, want);
    }
    return at;
}

/* a text of the cartridge that ends before limit, as one of the pack's; after: what follows it */
static char *TextMake(const u8 *from, const u8 *limit, const u8 **after, const char *what, s32 number) {
    const u8 *end;
    char *text;

    end = from;
    while (end < limit && *end != 0) {
        end++;
    }
    if (end >= limit) {
        conv_stop("a text of %s %d has no end", what, number);
    }
    text = dkr_pack_alloc((size_t) (end - from) + 1);
    memcpy(text, from, (size_t) (end - from));
    if (after != NULL) {
        *after = end + 1;
    }
    return text;
}

/* ---- the small tables ------------------------------------------------------------------- */

typedef enum AssetKind { ASSET_IS_BYTES, ASSET_IS_HALVES, ASSET_IS_FLOATS, ASSET_IS_SHIELDS, ASSET_IS_BOOSTS,
                         ASSET_IS_STEPS, ASSET_IS_COLOURS, ASSET_IS_LIGHT, ASSET_IS_CODES } AssetKind;

/* what each table is and its bytes; 0 where its own count says it */
static const struct {
    u8 kind;
    u16 size;
} sAssets[ASSET_COUNT] = {
    [ASSET_ARROW_HEIGHTS] = { ASSET_IS_BYTES, 12 },
    [ASSET_RIVALS] = { ASSET_IS_BYTES, 100 },
    [ASSET_AGGRESSION] = { ASSET_IS_BYTES, 12 },
    [ASSET_RACER_COUNTS] = { ASSET_IS_BYTES, 12 },
    [ASSET_DISTANCE_SCALES] = { ASSET_IS_FLOATS, 40 },
    [ASSET_MODEL_DISTANCES] = { ASSET_IS_BYTES, 40 },
    [ASSET_MODEL_DISTANCES + 1] = { ASSET_IS_BYTES, 40 },
    [ASSET_MODEL_DISTANCES + 2] = { ASSET_IS_BYTES, 40 },
    [ASSET_BACKING_TURN] = { ASSET_IS_FLOATS, 40 },
    [ASSET_WEIGHTS] = { ASSET_IS_FLOATS, 40 },
    [ASSET_HANDLINGS] = { ASSET_IS_FLOATS, 40 },
    [ASSET_UNUSED_STATS] = { ASSET_IS_FLOATS, 40 },
    [ASSET_BALLOON_WEAPONS] = { ASSET_IS_BYTES, 52 },
    [ASSET_FOGS] = { ASSET_IS_BYTES, 36 },
    [ASSET_FADE_COLOURS] = { ASSET_IS_BYTES, 16 },
    [15] = { ASSET_IS_BYTES, 20 },
    [ASSET_WARDEN_BALLOONS] = { ASSET_IS_BYTES, 4 },
    [ASSET_CHALLENGE_SPEEDS] = { ASSET_IS_FLOATS, 12 },
    [ASSET_BOSS_SPEEDS] = { ASSET_IS_FLOATS, 40 },
    [ASSET_RUMBLES] = { ASSET_IS_HALVES, 76 },
    [ASSET_BOOSTS] = { ASSET_IS_BOOSTS, 1280 },
    [ASSET_SHIELDS] = { ASSET_IS_SHIELDS, 480 },
    [ASSET_MAGNETS] = { ASSET_IS_FLOATS, 60 },
    [ASSET_FIRST_TIMES] = { ASSET_IS_HALVES, 1152 },
    [ASSET_GHOST_TIMES] = { ASSET_IS_HALVES, 40 },
    [ASSET_CUTSCENES] = { ASSET_IS_BYTES, 44 },
    [ASSET_TROPHY_LEVELS] = { ASSET_IS_BYTES, 32 },
    [ASSET_WORLD_HUBS] = { ASSET_IS_BYTES, 8 },
    [ASSET_LEVEL_ORDER] = { ASSET_IS_BYTES, 24 },
    [ASSET_CHALLENGE_LEVELS] = { ASSET_IS_BYTES, 8 },
    [ASSET_BOSS_SCENES] = { ASSET_IS_BYTES, 12 },
    [ASSET_TROPHY_CUTSCENES] = { ASSET_IS_BYTES, 60 },
    [ASSET_STUCK_WHEELS] = { ASSET_IS_FLOATS, 20 },
    [ASSET_ACCELERATION ... ASSET_ACCELERATION_LAST] = { ASSET_IS_FLOATS, 64 },
    [ASSET_STEPS ... ASSET_STEPS_LAST] = { ASSET_IS_STEPS, 0 },
    [ASSET_WHEELS] = { ASSET_IS_FLOATS, 80 },
    [ASSET_WHEELS + 1 ... ASSET_WHEELS_LAST] = { ASSET_IS_FLOATS, 64 },
    [ASSET_VEHICLE_RADII] = { ASSET_IS_FLOATS, 56 },
    [ASSET_COLOUR_CYCLES ... ASSET_COLOUR_CYCLES_LAST] = { ASSET_IS_COLOURS, 0 },
    [ASSET_LIGHT_CYCLE] = { ASSET_IS_LIGHT, 0 },
    [ASSET_CODES] = { ASSET_IS_CODES, 960 },
    [ASSET_TITLE_DEMOS] = { ASSET_IS_BYTES, 40 },
    [ASSET_BOSS_LEVELS] = { ASSET_IS_BYTES, 20 },
    [ASSET_HUB_CUTSCENES] = { ASSET_IS_BYTES, 8 },
    [ASSET_CREDITS_SCENES] = { ASSET_IS_BYTES, 104 },
};

static void *HalvesMake(const u8 *from, u32 size) {
    s16 *halves;
    u32 i;

    halves = dkr_pack_alloc(size);
    for (i = 0; i < size / 2; i++) {
        halves[i] = Half(from + i * 2);
    }
    return halves;
}

static void *FloatsMake(const u8 *from, u32 size) {
    f32 *floats;
    u32 i;

    floats = dkr_pack_alloc(size);
    for (i = 0; i < size / 4; i++) {
        floats[i] = bef32(from + i * 4);
    }
    return floats;
}

static void *ShieldsMake(const u8 *from, u32 size) {
    ShieldPlace *places;
    u32 i;

    places = dkr_pack_alloc(size / SHIELD_BYTES * sizeof(ShieldPlace));
    for (i = 0; i < size / SHIELD_BYTES; i++, from += SHIELD_BYTES) {
        places[i].x = Half(from);
        places[i].y = Half(from + 2);
        places[i].z = Half(from + 4);
        places[i].bob = Half(from + 6);
        places[i].scale = bef32(from + 8);
        places[i].stretch = bef32(from + 12);
    }
    return places;
}

/* what play keeps in the rest of each is 0 on the cartridge */
static void *BoostsMake(const u8 *from, u32 size) {
    BoostEffect *boosts;
    f32 *floats;
    u32 i;
    s32 j;

    _Static_assert(sizeof(boosts->shapes) == BOOST_FLOATS * sizeof(f32), "a shape is nine floats");
    boosts = dkr_pack_alloc(size / BOOST_BYTES * sizeof(BoostEffect));
    for (i = 0; i < size / BOOST_BYTES; i++, from += BOOST_BYTES) {
        floats = &boosts[i].shapes[0].x;
        for (j = 0; j < BOOST_FLOATS; j++) {
            floats[j] = bef32(from + j * 4);
        }
        boosts[i].spriteId = Half(from + 0x6C);
        boosts[i].textureId = Half(from + 0x6E);
        for (j = 0x70; j < BOOST_BYTES; j++) {
            if (from[j] != 0) {
                conv_stop("boost %u has 0x%02X at 0x%X, where play keeps its own", i, from[j], j);
            }
        }
    }
    return boosts;
}

static void *StepsMake(const u8 *from, u32 size, s32 number) {
    StepList *steps;

    steps = dkr_pack_alloc(sizeof(StepList));
    if (size < 3 || size > sizeof(StepList) || from[0] > size - 3) {
        conv_stop("table %d says it has %d steps, in %u bytes", number, from[0], size);
    }
    memcpy(steps, from, size);
    return steps;
}

static void *ColoursMake(const u8 *from, u32 size, s32 number) {
    ColourCycle *cycle;
    s32 count;
    s32 i;

    count = size >= CYCLE_BYTES ? (s32) be32(from) : 0;
    if (count < 1 || (u32) count > size || CYCLE_BYTES + (u32) count * CYCLE_STEP_BYTES != size) {
        conv_stop("table %d says it has %d colours, in %u bytes", number, count, size);
    }
    cycle = dkr_pack_alloc(sizeof(ColourCycle) + (size_t) count * sizeof(cycle->steps[0]));
    cycle->count = count;
    cycle->index = (s32) be32(from + 4);
    cycle->time = (s32) be32(from + 8);
    cycle->length = (s32) be32(from + 12);
    cycle->r = from[16];
    cycle->g = from[17];
    cycle->b = from[18];
    cycle->a = from[19];
    from += CYCLE_BYTES;
    for (i = 0; i < count; i++, from += CYCLE_STEP_BYTES) {
        cycle->steps[i].r = from[0];
        cycle->steps[i].g = from[1];
        cycle->steps[i].b = from[2];
        cycle->steps[i].a = from[3];
        cycle->steps[i].time = (s32) be32(from + 4);
    }
    return cycle;
}

static void *LightMake(const u8 *from, u32 size, s32 number) {
    LightCycle *cycle;
    s32 count;
    s32 i;

    count = size >= LIGHT_BYTES ? be16(from) : 0;
    if (count < 1 || LIGHT_BYTES + (u32) count * LIGHT_STEP_BYTES != size) {
        conv_stop("table %d says it has %d brightnesses, in %u bytes", number, count, size);
    }
    cycle = dkr_pack_alloc(sizeof(LightCycle) + (size_t) count * sizeof(cycle->steps[0]));
    cycle->count = (u16) count;
    cycle->index = be16(from + 2);
    cycle->time = be16(from + 4);
    cycle->length = be16(from + 6);
    cycle->brightness = (s32) be32(from + 8);
    from += LIGHT_BYTES;
    for (i = 0; i < count; i++, from += LIGHT_STEP_BYTES) {
        cycle->steps[i].brightness = be16(from);
        cycle->steps[i].time = be16(from + 2);
    }
    return cycle;
}

/* The magic codes are scrambled on the cartridge: in each four bytes the pairs of bits are dealt out
 * again, then the two bits of a pair change places */
static void *CodesMake(const u8 *from, u32 size) {
    CodeTable *table;
    u8 *bytes;
    u8 *at;
    u32 word;
    u32 i;
    u32 end;
    s32 place;
    s32 code;
    s32 which;
    s32 shift;

    bytes = dkr_pack_alloc(size + 1);
    at = bytes;
    for (i = 0; i + 4 <= size; i += 4) {
        for (shift = 6; shift >= 0; shift -= 2) {
            word = 0;
            for (place = 0; place < 4; place++) {
                word = word << 2 | (from[i + (u32) place] >> shift & 3);
            }
            *at++ = (u8) ((word & 0xAA) >> 1 | (word & 0x55) << 1);
        }
    }
    table = (CodeTable *) bytes;
    table->count = be16(bytes);
    end = 2 + (u32) table->count * 4;
    if (table->count == 0 || end > size) {
        conv_stop("the magic codes say there are %d, in %u bytes", table->count, size);
    }
    for (code = 0; code < table->count; code++) {
        for (which = 0; which < 2; which++) {
            table->starts[code][which] = be16(bytes + 2 + code * 4 + which * 2);
            if (table->starts[code][which] < end || table->starts[code][which] >= size) {
                conv_stop("a text of magic code %d lies at 0x%X of 0x%X bytes", code, table->starts[code][which], size);
            }
        }
    }
    return table;
}

static void AssetMake(const Parts *assets, s32 number) {
    const u8 *from;
    void *root;
    u32 size;

    from = PartAt(assets, number, &size);
    if (sAssets[number].size != 0 && sAssets[number].size != size) {
        conv_stop("table %d has %u bytes, not %d", number, size, sAssets[number].size);
    }
    dkr_pack_begin(PACK_ID(PACK_ASSET, number));
    root = NULL;
    switch ((AssetKind) sAssets[number].kind) {
        case ASSET_IS_BYTES:
            root = dkr_pack_alloc(size);
            memcpy(root, from, size);
            break;
        case ASSET_IS_HALVES:
            root = HalvesMake(from, size);
            break;
        case ASSET_IS_FLOATS:
            root = FloatsMake(from, size);
            break;
        case ASSET_IS_SHIELDS:
            root = ShieldsMake(from, size);
            break;
        case ASSET_IS_BOOSTS:
            root = BoostsMake(from, size);
            break;
        case ASSET_IS_STEPS:
            root = StepsMake(from, size, number);
            break;
        case ASSET_IS_COLOURS:
            root = ColoursMake(from, size, number);
            break;
        case ASSET_IS_LIGHT:
            root = LightMake(from, size, number);
            break;
        case ASSET_IS_CODES:
            root = CodesMake(from, size);
            break;
    }
    dkr_pack_end(root);
}

static void AssetsMake(void) {
    Parts assets;
    s32 i;

    assets = PartsOf("table", FILE_ASSET_OFFSETS, FILE_ASSETS, 4);
    if (assets.count != ASSET_COUNT) {
        conv_stop("there are %d small tables, not %d", assets.count, ASSET_COUNT);
    }
    for (i = 0; i < assets.count; i++) {
        AssetMake(&assets, i);
    }
}

/* ---- the levels ------------------------------------------------------------------------- */

void conv_level(const u8 *from, s32 number, const BonusLevel *bonus) {
    LevelHeader *level;
    s32 i;

    dkr_pack_begin(PACK_ID(PACK_LEVEL_HEADER, number));
    level = dkr_pack_alloc(sizeof(LevelHeader));
    level->world = (s8) from[0x00];
    level->lvl_1 = (s8) from[0x01];
    level->waterThrowsCars = (s8) from[0x02];
    level->drawn = (s8) from[0x03];
    memcpy(level->maxFrameStep, from + 0x04, sizeof(level->maxFrameStep));
    level->maxHeight = bef32(from + 0x08);
    memcpy(level->skill, from + 0x0C, sizeof(level->skill));
    memcpy(level->skillAdventure, from + 0x16, sizeof(level->skillAdventure));
    memcpy(level->aiFiles, from + 0x20, sizeof(level->aiFiles));
    memcpy(level->chances, from + 0x2A, sizeof(level->chances));
    memcpy(level->lvl_31, from + 0x31, sizeof(level->lvl_31));
    level->modelId = Half(from + 0x34);
    level->objectMapId = Half(from + 0x36);
    level->skyId = Half(from + 0x38);
    level->fogNear = Half(from + 0x3A);
    level->fogFar = Half(from + 0x3C);
    level->fogR = Half(from + 0x3E);
    level->fogG = Half(from + 0x40);
    level->fogB = Half(from + 0x42);
    if (bonus != NULL) {
        level->skyScale = bonus->skyScale;
        level->fogByTable = TRUE;
        level->fogTable = bonus->fogTable;
    }
    memcpy(level->lvl_44, from + 0x44, sizeof(level->lvl_44));
    level->skyDome = (s8) from[0x49];
    level->speedLimit = (s8) from[0x4A];
    level->laps = (s8) from[0x4B];
    level->raceType = (s8) from[0x4C];
    level->usualVehicle = (s8) from[0x4D];
    level->vehicleChoices = (s8) from[0x4E];
    memcpy(level->checkpointPaths, from + 0x4F, sizeof(level->checkpointPaths));
    level->music = from[0x52];
    level->lvl_53 = from[0x53];
    level->instruments = be16(from + 0x54);
    level->waveTiles = from[0x56];
    level->waveGridSize = from[0x57];
    level->waveCyclesA = from[0x58];
    level->wavePhaseA = from[0x59];
    level->waveHeightA = Half(from + 0x5A);
    level->waveCyclesB = from[0x5C];
    level->wavePhaseB = from[0x5D];
    level->waveHeightB = Half(from + 0x5E);
    level->waveSteps = Half(from + 0x60);
    level->wavePower = Half(from + 0x62);
    level->waveShorePower = Half(from + 0x64);
    level->waveDepthScale = Half(from + 0x66);
    level->waveTextureId = Half(from + 0x68);
    level->waveRepeatU = from[0x6A];
    level->waveRepeatV = from[0x6B];
    level->waveScrollU = (s8) from[0x6C];
    level->waveScrollV = (s8) from[0x6D];
    level->waveViewSize = Half(from + 0x6E);
    level->waveShaded = from[0x70];
    level->waveHalved = from[0x71];
    memcpy(level->lvl_72, from + 0x72, sizeof(level->lvl_72));
    for (i = 0; i < (s32) (sizeof(level->colourCycleIds) / sizeof(level->colourCycleIds[0])); i++) {
        level->colourCycleIds[i] = (s32) be32(from + 0x74 + i * 4);
        if (level->colourCycleIds[i] != -1
            && (level->colourCycleIds[i] < ASSET_COLOUR_CYCLES || level->colourCycleIds[i] > ASSET_COLOUR_CYCLES_LAST)) {
            conv_stop("level %d: its colours %d are table %d", number, i, level->colourCycleIds[i]);
        }
    }
    level->weatherOn = Half(from + 0x90);
    level->weatherKind = Half(from + 0x92);
    level->weatherIntensity = from[0x94];
    level->weatherOpacity = from[0x95];
    level->weatherVelX = Half(from + 0x96);
    level->weatherVelY = Half(from + 0x98);
    level->weatherVelZ = Half(from + 0x9A);
    level->cameraFov = (s8) from[0x9C];
    level->backgroundR = from[0x9D];
    level->backgroundG = from[0x9E];
    level->backgroundB = from[0x9F];
    level->skyRepeatU = from[0xA0];
    level->skyRepeatV = from[0xA1];
    level->skyScrollU = (s8) from[0xA2];
    level->skyScrollV = (s8) from[0xA3];
    level->skyTextureId = (s32) be32(from + 0xA4);
    level->skyU = Half(from + 0xA8);
    level->skyV = Half(from + 0xAA);
    level->lightCycleId = (s32) be32(from + 0xAC);
    if (level->lightCycleId != -1 && level->lightCycleId != ASSET_LIGHT_CYCLE) {
        conv_stop("level %d: its brightnesses are table %d", number, level->lightCycleId);
    }
    level->infoNumber = Half(from + 0xB0);
    level->lvl_B2 = from[0xB2];
    level->voiceLimit = from[0xB3];
    level->voidR = from[0xB4];
    level->voidG = from[0xB5];
    level->voidB = from[0xB6];
    level->hasVoid = from[0xB7];
    memcpy(level->bossIndex, from + 0xB8, sizeof(level->bossIndex));
    level->secondObjectMapId = Half(from + 0xBA);
    level->hudOff = from[0xBC];
    level->smoothEdges = (s8) from[0xBD];
    level->skyTopR = from[0xBE];
    level->skyTopG = from[0xBF];
    level->skyTopB = from[0xC0];
    level->skyBottomR = from[0xC1];
    level->skyBottomG = from[0xC2];
    level->skyBottomB = from[0xC3];
    if (bonus != NULL) {
        level->bonus = bonus->number;
        level->hasPits = TRUE;
        memcpy(level->firstRace, bonus->firstRace, sizeof(level->firstRace));
        memcpy(level->firstLap, bonus->firstLap, sizeof(level->firstLap));
    } else {
        conv_dslevel_header(Half(from + 0x34), level);
    }
    dkr_pack_end(level);
}

s32 conv_level_count(void) {
    return PartsOf("level header", FILE_LEVEL_OFFSETS, FILE_LEVELS, 1).count;
}

const u8 *conv_level_header(s32 number) {
    Parts levels;
    const u8 *from;
    u32 size;

    levels = PartsOf("level header", FILE_LEVEL_OFFSETS, FILE_LEVELS, 1);
    from = PartAt(&levels, number, &size);
    if (size < LEVEL_BYTES) {
        conv_stop("level header %d has only 0x%X bytes", number, size);
    }
    return from;
}

static void LevelsMake(void) {
    Parts levels;
    Parts names;
    LevelNames *all;
    const u8 *from;
    const u8 *end;
    u32 size;
    s32 i;
    s32 language;
    s32 bonus;

    levels = PartsOf("level header", FILE_LEVEL_OFFSETS, FILE_LEVELS, 1);
    for (i = 0; i < levels.count; i++) {
        from = PartAt(&levels, i, &size);
        if (size < LEVEL_BYTES) {
            conv_stop("level header %d has only 0x%X bytes", i, size);
        }
        conv_level(from, i, NULL);
    }

    names = PartsOf("level name", FILE_NAME_OFFSETS, FILE_NAMES, 1);
    if (names.count != levels.count) {
        conv_stop("%d levels have %d names", levels.count, names.count);
    }
    dkr_pack_begin(PACK_ID(PACK_LEVEL_NAMES, 0));
    bonus = dstrack_count();
    all = dkr_pack_alloc(sizeof(LevelNames) + (size_t) (names.count + bonus) * sizeof(all->names[0]));
    all->count = names.count + bonus;
    for (i = 0; i < names.count; i++) {
        from = PartAt(&names, i, &size);
        end = from + size;
        for (language = 0; language < LANGUAGES; language++) {
            all->names[i][language] = TextMake(from, end, &from, "level name", i);
        }
    }
    for (i = 0; i < bonus; i++) {
        for (language = 0; language < LANGUAGES; language++) {
            all->names[names.count + i][language] = dstrack_name(i, language);
        }
    }
    dkr_pack_end(all);
}

static void AiMake(void) {
    Parts parts;
    AiTuning *tuning;
    const u8 *from;
    s32 i;

    parts = PartsOf("computer drivers' table", FILE_AI_OFFSETS, FILE_AI, 1);
    for (i = 0; i < parts.count; i++) {
        from = PartOf(&parts, i, AI_BYTES);
        dkr_pack_begin(PACK_ID(PACK_AI, i));
        tuning = dkr_pack_alloc(sizeof(AiTuning));
        _Static_assert(sizeof(AiTuning) == AI_BYTES, "two floats and bytes");
        tuning->speedLast = bef32(from);
        tuning->speedFirst = bef32(from + 4);
        memcpy(tuning->trick, from + 8, AI_BYTES - 8);
        dkr_pack_end(tuning);
    }
}

/* ---- the texts -------------------------------------------------------------------------- */

/* The table: how many texts there are, then where each language's block begins, and the end. A block
 * begins with an offset for each text, -1 for one it has not */
static void MenuTextsMake(void) {
    static const u8 sLanguages[LANGUAGES] = { 0, 2, 1, 3 };     /* in the order of the blocks */
    const u8 *table;
    const u8 *file;
    u32 table_size;
    u32 size;
    u32 start;
    u32 end;
    u32 offset;
    s32 count;
    s32 block;
    s32 i;
    MenuTexts *texts;

    table = conv_file(FILE_MENU_TEXT_TABLE, &table_size);
    file = conv_file(FILE_MENU_TEXTS, &size);
    if (table_size < (LANGUAGES + 3) * 4 || be32(table + (LANGUAGES + 2) * 4) != NONE) {
        conv_stop("the menus' texts are not in %d languages", LANGUAGES);
    }
    count = (s32) be32(table);
    for (block = 0; block < LANGUAGES; block++) {
        start = be32(table + 4 + block * 4);
        end = be32(table + 8 + block * 4);
        if (end > size || start > end || count < 1 || (u32) count > (end - start) / 4) {
            conv_stop("block %d of the menus' texts lies at 0x%X to 0x%X, for %d texts", block, start, end, count);
        }
        dkr_pack_begin(PACK_ID(PACK_MENU_TEXT, sLanguages[block]));
        texts = dkr_pack_alloc(sizeof(MenuTexts));
        texts->count = count;
        texts->text = dkr_pack_alloc((size_t) count * sizeof(char *));
        for (i = 0; i < count; i++) {
            offset = be32(file + start + i * 4);
            if (offset == NONE) {
                continue;
            }
            if (offset < (u32) count * 4 || offset >= end - start) {
                conv_stop("text %d of the menus' block %d lies at 0x%X", i, block, offset);
            }
            texts->text[i] = TextMake(file + start + offset, file + end, NULL, "the menus' block", block);
        }
        dkr_pack_end(texts);
    }
}

/* The index has the text's place with the kind above it; the next one's place is the end */
static void TextboxesMake(void) {
    const u8 *index;
    const u8 *file;
    u32 index_size;
    u32 size;
    u32 word;
    u32 start;
    u32 end;
    TextboxFile *box;
    s32 i;

    index = conv_file(FILE_TEXTBOX_OFFSETS, &index_size);
    file = conv_file(FILE_TEXTBOXES, &size);
    for (i = 0; (u32) i * 4 + 8 <= index_size && be32(index + i * 4 + 4) != NONE; i++) {
        word = be32(index + i * 4);
        start = word & TEXT_OFFSET;
        end = be32(index + i * 4 + 4) & TEXT_OFFSET;
        if ((word & ~TEXT_OFFSET & ~TEXT_IS_SUBTITLES) != 0 || start > end || end > size) {
            conv_stop("text box %d is 0x%08X, up to 0x%X of 0x%X bytes", i, word, end, size);
        }
        dkr_pack_begin(PACK_ID(PACK_TEXTBOX, i));
        box = dkr_pack_alloc(sizeof(TextboxFile));
        box->subtitles = (word & TEXT_IS_SUBTITLES) != 0;
        box->size = (s32) (end - start);
        box->data = dkr_pack_alloc((size_t) box->size + 1);
        memcpy(box->data, file + start, (size_t) box->size);
        box->data[box->size] = box->subtitles ? 0 : BYTE_END;
        dkr_pack_end(box);
    }
    if (i == 0 || (u32) i * 4 + 8 > index_size) {
        conv_stop("the index of the text boxes has no end");
    }
}

/* ---- the lists -------------------------------------------------------------------------- */

/* how many numbers of size bytes stand before the -1 */
static s32 ListCount(s32 file, u32 size, const u8 **bytes) {
    u32 all;
    s32 count;

    *bytes = conv_file(file, &all);
    for (count = 0; ((u32) count + 1) * size <= all; count++) {
        if (size == 2 ? be16(*bytes + count * 2) == 0xFFFF : be32(*bytes + count * 4) == NONE) {
            return count;
        }
    }
    conv_stop("the list in file %d has no end", file);
}

/* a list of pictures with the portraits of the new racers behind them, if there are any; the count comes back */
static s16 *PicturesMake(s32 file, s32 *count) {
    const u8 *from;
    s16 *pictures;
    s32 i;

    *count = ListCount(file, 2, &from);
    pictures = dkr_pack_alloc((*count + NEW_RACERS + 1) * sizeof(s16));
    for (i = 0; i < *count; i++) {
        pictures[i] = Half(from + i * 2);
    }
    for (i = 0; i < NEW_RACERS && conv_portrait(i) >= 0; i++) {
        if (conv_portrait(i) > PICTURE_NUMBER) {
            conv_stop("a portrait is texture %d, too many for a list", conv_portrait(i));
        }
        pictures[(*count)++] = (s16) (PICTURE_IS_TEXTURE | conv_portrait(i));
    }
    pictures[*count] = -1;
    return pictures;
}

s32 conv_menu_picture(s32 picture) {
    const u8 *from;
    s32 entry;

    if (picture >= ListCount(FILE_PICTURE_LIST, 2, &from)) {
        conv_stop("the menus have no picture %d", picture);
    }
    entry = be16(from + picture * 2);
    if ((entry & PICTURE_IS_TEXTURE) != PICTURE_IS_TEXTURE) {
        conv_stop("the menus' picture %d is no texture", picture);
    }
    return entry & PICTURE_NUMBER;
}

static void ListsMake(void) {
    const u8 *from;
    PictureList *pictures;
    s32 *weather;
    s32 count;
    s32 i;

    dkr_pack_begin(PACK_ID(PACK_HUD_LIST, 0));
    dkr_pack_end(PicturesMake(FILE_HUD_LIST, &count));

    count = ListCount(FILE_PARTICLE_SPRITES, 2, &from);
    dkr_pack_begin(PACK_ID(PACK_PARTICLE_SPRITES, 0));
    dkr_pack_end(HalvesMake(from, (u32) (count + 1) * 2));

    dkr_pack_begin(PACK_ID(PACK_PICTURE_LIST, 0));
    pictures = dkr_pack_alloc(sizeof(PictureList));
    pictures->pictures = PicturesMake(FILE_PICTURE_LIST, &count);
    pictures->count = count;
    if (count > MENU_TEXTURES) {
        conv_stop("the menus have %d pictures, more than %d", count, MENU_TEXTURES);
    }
    dkr_pack_end(pictures);

    count = ListCount(FILE_WEATHER, 4, &from);
    dkr_pack_begin(PACK_ID(PACK_WEATHER, 0));
    weather = dkr_pack_alloc((size_t) (count + 1) * sizeof(s32));
    for (i = 0; i <= count; i++) {
        weather[i] = (s32) be32(from + i * 4);
    }
    dkr_pack_end(weather);
}

/* ---- the particles ---------------------------------------------------------------------- */

static void ParticleMake(const u8 *from, s32 number) {
    ParticleDesc *particle;

    dkr_pack_begin(PACK_ID(PACK_PARTICLE, number));
    particle = dkr_pack_alloc(sizeof(ParticleDesc));
    particle->kind = from[0x00];
    particle->movement = from[0x01];
    particle->flags = be16(from + 0x02);
    particle->textureId = Half(from + 0x04);
    particle->frameStep = Half(from + 0x06);
    particle->lifetime = Half(from + 0x08);
    switch (particle->kind) {
        case PARTICLE_LINE:
        case PARTICLE_TRAIL:
            particle->u.line.type = be16(from + 0x0A) >> 10;
            particle->u.line.dsc_A = be16(from + 0x0A) >> 4 & 0x3F;
            particle->u.line.pad = be16(from + 0x0A) & 0xF;
            break;
        case PARTICLE_TRIANGLE:
        case PARTICLE_QUAD:
        case PARTICLE_SPRITE:
            particle->u.lifetimeRandom = Half(from + 0x0A);
            break;
        default:
            conv_stop("particle %d is of kind %d", number, particle->kind);
    }
    particle->opacity = from[0x0C];
    particle->opacityTarget = from[0x0D];
    particle->opacityTimer = Half(from + 0x0E);
    particle->scale = bef32(from + 0x10);
    particle->r = from[0x14];
    particle->g = from[0x15];
    particle->b = from[0x16];
    particle->a = from[0x17];
    dkr_pack_end(particle);
}

static void EmitterMake(const u8 *from, s32 number) {
    EmitterDesc *emitter;
    u32 colours;

    dkr_pack_begin(PACK_ID(PACK_EMITTER, number));
    emitter = dkr_pack_alloc(sizeof(EmitterDesc));
    emitter->flags = (s32) be32(from + 0x00);
    emitter->x = bef32(from + 0x04);
    emitter->y = bef32(from + 0x08);
    emitter->z = bef32(from + 0x0C);
    emitter->distance = bef32(from + 0x10);
    emitter->sourceYaw = Half(from + 0x14);
    emitter->sourcePitch = Half(from + 0x16);
    emitter->sourceRoll = Half(from + 0x18);
    emitter->sourcePeriod = Half(from + 0x1A);
    emitter->sourceYawStep = Half(from + 0x1C);
    emitter->sourcePitchStep = Half(from + 0x1E);
    emitter->emd_20 = Half(from + 0x20);
    emitter->speedYaw = Half(from + 0x22);
    emitter->speedPitch = Half(from + 0x24);
    emitter->speedRoll = Half(from + 0x26);
    emitter->speedPeriod = Half(from + 0x28);
    emitter->speedYawStep = Half(from + 0x2A);
    emitter->speedPitchStep = Half(from + 0x2C);
    emitter->speedRollStep = Half(from + 0x2E);
    emitter->velX = bef32(from + 0x30);
    emitter->velY = bef32(from + 0x34);
    emitter->velZ = bef32(from + 0x38);
    emitter->speed = bef32(from + 0x3C);
    emitter->interval = Half(from + 0x40);
    emitter->count = Half(from + 0x42);
    emitter->yaw = Half(from + 0x44);
    emitter->pitch = Half(from + 0x46);
    emitter->roll = Half(from + 0x48);
    emitter->spinYaw = Half(from + 0x4A);
    emitter->spinPitch = Half(from + 0x4C);
    emitter->spinRoll = Half(from + 0x4E);
    emitter->scale = bef32(from + 0x50);
    emitter->scaleVel = bef32(from + 0x54);
    emitter->forwardSpeed = bef32(from + 0x58);
    emitter->randomFlags = (s32) be32(from + 0x5C);
    emitter->distanceRandom = (s32) be32(from + 0x60);
    emitter->sourceYawRandom = Half(from + 0x64);
    emitter->sourcePitchRandom = Half(from + 0x66);
    emitter->emd_68 = Half(from + 0x68);
    emitter->speedYawRandom = Half(from + 0x6A);
    emitter->speedPitchRandom = Half(from + 0x6C);
    emitter->emd_6E = Half(from + 0x6E);
    emitter->speedRandom = (s32) be32(from + 0x70);
    emitter->velXRandom = (s32) be32(from + 0x74);
    emitter->velYRandom = (s32) be32(from + 0x78);
    emitter->velZRandom = (s32) be32(from + 0x7C);
    emitter->yawRandom = Half(from + 0x80);
    emitter->pitchRandom = Half(from + 0x82);
    emitter->rollRandom = Half(from + 0x84);
    emitter->spinYawRandom = Half(from + 0x86);
    emitter->spinPitchRandom = Half(from + 0x88);
    emitter->spinRollRandom = Half(from + 0x8A);
    emitter->scaleRandom = (s32) be32(from + 0x8C);
    emitter->scaleVelRandom = (s32) be32(from + 0x90);
    emitter->forwardSpeedRandom = (s32) be32(from + 0x94);
    emitter->rRandom = from[0x98];
    emitter->gRandom = from[0x99];
    emitter->bRandom = from[0x9A];
    emitter->aRandom = from[0x9B];
    colours = be32(from + 0x9C);
    if (colours != NONE) {
        if (colours < ASSET_COLOUR_CYCLES || colours > ASSET_COLOUR_CYCLES_LAST) {
            conv_stop("emitter %d: its colours are table %u", number, colours);
        }
        emitter->colours = (ColourCycle *) packFile(PACK_ASSET, (s32) colours);
    }
    dkr_pack_end(emitter);
}

static void ParticlesMake(void) {
    Parts parts;
    s32 i;

    parts = PartsOf("particle", FILE_PARTICLE_OFFSETS, FILE_PARTICLES, 1);
    for (i = 0; i < parts.count; i++) {
        ParticleMake(PartOf(&parts, i, PARTICLE_BYTES), i);
    }
    parts = PartsOf("emitter", FILE_EMITTER_OFFSETS, FILE_EMITTERS, 1);
    for (i = 0; i < parts.count; i++) {
        EmitterMake(PartOf(&parts, i, EMITTER_BYTES), i);
    }
}

/* ---- the courses' ghosts ---------------------------------------------------------------- */

/* A ghost begins with the level and the vehicle its entry has, the character and a byte nobody reads */
static void GhostMake(const u8 *from, u32 size, const u8 *entry, s32 number) {
    CourseGhostRecord *ghost;
    GhostNode *node;
    s32 count;
    s32 i;

    count = size >= GHOST_HEADER_BYTES ? Half(from + 6) : 0;
    if (count < 1 || GHOST_HEADER_BYTES + (u32) count * GHOST_NODE_BYTES > size || from[0] != entry[0]
        || from[1] != entry[1]) {
        conv_stop("ghost %d, of level %d and vehicle %d, has %d places in 0x%X bytes", number, entry[0], entry[1], count,
                  size);
    }
    dkr_pack_begin(PACK_ID(PACK_GHOST, number));
    ghost = dkr_pack_alloc(sizeof(CourseGhostRecord) + (size_t) count * sizeof(GhostNode));
    ghost->time = Half(from + 4);
    ghost->nodeCount = (s16) count;
    from += GHOST_HEADER_BYTES;
    for (i = 0; i < count; i++, from += GHOST_NODE_BYTES) {
        node = &ghost->nodes[i];
        node->x = Half(from);
        node->y = Half(from + 2);
        node->z = Half(from + 4);
        node->roll = Half(from + 6);
        node->pitch = Half(from + 8);
        node->yaw = Half(from + 10);
    }
    dkr_pack_end(ghost);
}

static void GhostsMake(void) {
    const u8 *table;
    const u8 *file;
    const u8 *entry;
    u32 table_size;
    u32 size;
    u32 start;
    u32 end;
    CourseGhost *courses;
    s32 count;
    s32 i;

    table = conv_file(FILE_COURSE_GHOST_TABLE, &table_size);
    file = conv_file(FILE_COURSE_GHOSTS, &size);
    for (count = 0; table[count * GHOST_ENTRY_BYTES] != GHOST_FREE; count++) {
        if ((u32) (count + 2) * GHOST_ENTRY_BYTES > table_size) {
            conv_stop("the table of the courses' ghosts has no end");
        }
    }
    for (i = 0; i < count; i++) {
        entry = table + i * GHOST_ENTRY_BYTES;
        start = be32(entry + 4);
        end = be32(entry + GHOST_ENTRY_BYTES + 4);
        if (start > end || end > size) {
            conv_stop("ghost %d lies at 0x%X to 0x%X of 0x%X bytes", i, start, end, size);
        }
        GhostMake(file + start, end - start, entry, i);
    }
    dkr_pack_begin(PACK_ID(PACK_GHOST_COURSES, 0));
    courses = dkr_pack_alloc((size_t) (count + 1) * sizeof(CourseGhost));
    for (i = 0; i < count; i++) {
        courses[i].level = table[i * GHOST_ENTRY_BYTES];
        courses[i].vehicle = table[i * GHOST_ENTRY_BYTES + 1];
        courses[i].ghost = (s16) i;
    }
    courses[count].level = GHOST_FREE;
    courses[count].vehicle = GHOST_FREE;
    courses[count].ghost = -1;
    dkr_pack_end(courses);
}

void conv_tables(void) {
    AssetsMake();
    LevelsMake();
    AiMake();
    MenuTextsMake();
    TextboxesMake();
    ListsMake();
    ParticlesMake();
    GhostsMake();
}
