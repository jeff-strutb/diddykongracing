/* objects.c: the kinds of objects with their headers, and the object maps of the levels. A map's
 * entries keep the cartridge's layout, only their numbers get the host's order: which fields those are
 * goes by the behaviour of the object's kind, whose entry types are in kinds.h and in the files that
 * read them. */
#include <stdlib.h>
#include "convert.h"
#include "ds.h"
#include "dsracers.h"
#include "dstrack.h"
#include "objectmap.h"
#include "racers.h"

#define FILE_MAP_OFFSETS 20
#define FILE_MAPS 21
#define FILE_HEADER_OFFSETS 33
#define FILE_HEADERS 34
#define FILE_KINDS 35
#define BEHAVIOUR_BATCH_MOVER 4
#define BEHAVIOUR_TEXTURE_MOVER 29
#define BEHAVIOUR_RING_IN_AIR 57        /* one goes faster through them */
#define BEHAVIOUR_RING_ON_WATER 93
#define RING_SIZE 9                     /* in their entries */
#define RING_TURN 10
/* what stands or lies on the ground of a level, and what hangs or flies there */
#define STANDS(behaviour) (1ull << (behaviour))
static const u64 sStanding[2] = {
    STANDS(2) | STANDS(3) | STANDS(11) | STANDS(14) | STANDS(16) | STANDS(17) | STANDS(31) | STANDS(32) | STANDS(36) | STANDS(39)
        | STANDS(62),
    /* from 64 on */
    STANDS(64 - 64) | STANDS(65 - 64) | STANDS(67 - 64) | STANDS(68 - 64) | STANDS(77 - 64) | STANDS(79 - 64) | STANDS(82 - 64)
        | STANDS(87 - 64) | STANDS(88 - 64) | STANDS(93 - 64) | STANDS(100 - 64) | STANDS(109 - 64) | STANDS(110 - 64) | STANDS(111 - 64)
};
static const u64 sHanging[2] = { STANDS(10) | STANDS(28) | STANDS(57) | STANDS(61), 0 };
#define LEVEL_MODEL 0x34                /* in a level's header */
#define LEVEL_SELECT 22                 /* where the characters are chosen */
#define LEVEL_FIRST_MAP 0x36
#define LEVEL_SECOND_MAP 0xBA
#define NO_KIND 512                     /* what the file says of a number that is free */

#define HEADER_BYTES 0x78
#define EMITTER_BYTES 8
#define MAP_HEADER_BYTES 16
#define HALVES 5                        /* the most numbers of 16 bits an entry has after its place */

/* An entry's length and where its 16 bit numbers lie behind the place; the rest is bytes */
typedef struct EntryShape {
    s8 behaviour;
    u8 size;
    u8 halves[HALVES];          /* 0 ends them */
} EntryShape;

static const EntryShape sShapes[] = {
    { 2, 12, { 0 } },                           /* SceneryEntry */
    { 3, 16, { 0x08 } },                        /* FishEntry */
    { 4, 12, { 0 } },                           /* AnimatorEntry */
    { 7, 26, { 0 } },                           /* ExitEntry */
    { 8, 18, { 0x08, 0x0A } },                  /* PointSoundEntry */
    { 9, 20, { 0x0A, 0x0E } },                  /* LineSoundEntry */
    { 10, 10, { 0 } },                          /* ByteEntry */
    { 11, 12, { 0 } },                          /* SetupPointEntry, StartEntry */
    { 12, 12, { 0 } },                          /* nothing but the place is read */
    { 13, 28, { 0 } },                          /* CheckpointEntry */
    { 14, 22, { 0 } },                          /* DoorEntry */
    { 15, 18, { 0x0C, 0x0E, 0x10 } },           /* FogChangerEntry */
    { 16, 16, { 0 } },                          /* NodeEntry */
    { 17, 12, { 0 } },                          /* WeaponBalloonEntry */
    { 19, 20, { 0x0A, 0x0E } },                 /* LineSoundEntry */
    { 27, 12, { 0 } },                          /* ReverbEntry */
    { 28, 12, { 0 } },                          /* TorchEntry */
    { 29, 12, { 0x08 } },                       /* TexScrollEntry */
    { 30, 12, { 0 } },                          /* GateEntry */
    { 31, 12, { 0 } },
    { 32, 8, { 0 } },
    { 36, 12, { 0 } },
    { 37, 20, { 0x08, 0x0A, 0x0C, 0x0E, 0x12 } }, /* WeatherEntry */
    { 38, 16, { 0 } },                          /* BridgeEntry */
    { 39, 10, { 0 } },                          /* SwitchEntry */
    { 43, 20, { 0x08, 0x0A } },                 /* FlareEntry */
    { 44, 20, { 0x08 } },                       /* FlareSwitchEntry, FlareBlockerEntry */
    { 46, 8, { 0 } },
    { 47, 16, { 0x08, 0x0A, 0x0C, 0x0E } },     /* FlagEntry */
    { 49, 50, { 0x0C, 0x0E, 0x24 } },           /* ActorKey, AnimationEntry, KeyEntry */
    { 55, 14, { 0 } },                          /* TriggerEntry */
    { 57, 12, { 0 } },                          /* SceneryEntry */
    { 59, 18, { 0x0A, 0x0C, 0x0E } },           /* SwellEntry */
    { 61, 12, { 0x08 } },                       /* ButterflyEntry */
    { 62, 8, { 0 } },
    { 64, 10, { 0 } },                          /* WorldKeyEntry */
    { 65, 8, { 0 } },
    { 66, 10, { 0 } },                          /* BananaThiefEntry */
    { 67, 12, { 0 } },                          /* LogEntry */
    { 68, 10, { 0 } },                          /* TimedEntry */
    { 71, 28, { 0 } },                          /* MusicFadeEntry */
    { 73, 16, { 0 } },                          /* EffectBoxEntry */
    { 74, 10, { 0 } },                          /* YawEntry */
    { 75, 16, { 0x0A } },                       /* BubblerEntry */
    { 77, 12, { 0 } },                          /* GoldenBalloonEntry */
    { 79, 14, { 0 } },                          /* LaserGunEntry */
    { 82, 12, { 0 } },                          /* SceneryEntry */
    { 83, 10, { 0 } },                          /* SwapEntry */
    { 87, 8, { 0 } },
    { 88, 8, { 0 } },
    { 89, 8, { 0 } },
    { 92, 10, { 0 } },                          /* EggPlaceEntry */
    { 93, 12, { 0 } },                          /* SceneryEntry */
    { 95, 8, { 0 } },
    { 98, 10, { 0 } },                          /* ByteEntry */
    { 99, 12, { 0 } },                          /* SceneryEntry */
    { 100, 12, { 0 } },                         /* SceneryEntry */
    { 105, 12, { 0x08, 0x0A } },                /* NearEmitterEntry */
    { 107, 12, { 0 } },                         /* DropPointEntry */
    { 109, 12, { 0x08 } },                      /* FrogEntry */
    { 110, 8, { 0 } },
    { 111, 16, { 0 } },                         /* TTDoorEntry */
    { 112, 30, { 0x08, 0x0A } },                /* MusicPointEntry */
    { 117, 10, { 0 } },                         /* LevelNameEntry */
    { 118, 12, { 0x08 } },                      /* MusicSetEntry */
};
#define SHAPES ((s32) (sizeof(sShapes) / sizeof(sShapes[0])))

#define BEHAVIOR_FLAG 47                /* a flag with a racer's portrait on it */

static s16 Half(const u8 *at) {
    return (s16) be16(at);
}

/* a table of offsets into a file of size bytes: how many records there are. The last offset before
 * the -1 is the end */
static s32 CountOffsets(const u8 *offsets, u32 table_size, u32 size, const char *what) {
    s32 count;
    u32 offset;
    u32 before;

    before = 0;
    for (count = 0; (u32) count * 4 + 4 <= table_size; count++) {
        offset = be32(offsets + count * 4);
        if (offset == 0xFFFFFFFF) {
            if (count < 2) {
                conv_stop("the table of the %s is empty", what);
            }
            return count - 1;
        }
        if (offset < before || offset > size) {
            conv_stop("%s %d begins at 0x%X, after 0x%X, in 0x%X bytes", what, count, offset, before, size);
        }
        before = offset;
    }
    conv_stop("the table of the %s has no end", what);
}

/* a list inside a header, which must lie in it */
static const u8 *HeaderPart(const u8 *header, u32 size, u32 offset, s32 count, u32 bytes, s32 number) {
    if (count < 0 || offset < HEADER_BYTES || offset > size || (u32) count * bytes > size - offset) {
        conv_stop("object header %d: a list of %d at 0x%X is not in its 0x%X bytes", number, count, offset, size);
    }
    return header + offset;
}

static s32 *HeaderNumbers(const u8 *from, s32 count) {
    s32 *numbers;
    s32 i;

    numbers = dkr_pack_alloc((size_t) (count > 0 ? count : 1) * sizeof(s32));
    for (i = 0; i < count; i++) {
        numbers[i] = (s32) be32(from + i * 4);
    }
    return numbers;
}

static void HeaderMake(const u8 *from, u32 size, s32 number) {
    ObjectHeader *header;
    s32 *numbers;
    s32 i;

    if (size < HEADER_BYTES) {
        conv_stop("object header %d has only 0x%X bytes", number, size);
    }
    dkr_pack_begin(PACK_ID(PACK_OBJECT_HEADER, number));
    header = dkr_pack_alloc(sizeof(ObjectHeader));
    header->waterEffectFrameStep = (s32) be32(from + 0x00);
    header->shadeAmbient = bef32(from + 0x04);
    header->waterEffectScale = bef32(from + 0x08);
    header->scale = bef32(from + 0x0C);
    header->ambientLight = bef32(from + 0x28);
    header->directLight = bef32(from + 0x2C);
    header->flags = be16(from + 0x30);
    header->shadowGroup = Half(from + 0x32);
    header->shadowTextureId = Half(from + 0x34);
    header->waterEffectGroup = Half(from + 0x36);
    header->waterTextureId = Half(from + 0x38);
    header->ownLightR = from[0x3A];
    header->ownLightG = from[0x3B];
    header->ownLightB = from[0x3C];
    header->neverLit = from[0x3D];
    header->directPitch = Half(from + 0x3E);
    header->directYaw = Half(from + 0x40);
    header->shadowLowest = Half(from + 0x42);
    header->shadowHighest = Half(from + 0x44);
    header->waterEffectLowest = Half(from + 0x46);
    header->waterEffectHighest = Half(from + 0x48);
    header->shadowFadeEnd = Half(from + 0x4A);
    header->shadowFadeStart = Half(from + 0x4C);
    header->hideDistance = Half(from + 0x4E);
    header->radius = Half(from + 0x50);
    header->spawnCount = (s8) from[0x52];
    header->modelType = (s8) from[0x53];
    header->behaviorId = (s8) from[0x54];
    header->numberOfModelIds = (s8) from[0x55];
    header->attachPointCount = (s8) from[0x56];
    header->particleCount = (s8) from[0x57];
    header->heldAttachPoint = (s8) from[0x58];
    header->hdr_59 = (s8) from[0x59];
    header->lightSourceCount = (s8) from[0x5A];
    header->stepListCount = from[0x5B];
    memcpy(header->stepList, from + 0x5C, sizeof(header->stepList));
    memcpy(header->internalName, from + 0x60, sizeof(header->internalName));
    header->hdr_70 = from[0x70];
    header->litFromSides = from[0x71];
    header->scrollTexture = from[0x72];
    header->scrollModel = from[0x73];
    header->scrollStepU = (s8) from[0x74];
    header->scrollStepV = (s8) from[0x75];
    memcpy(header->hdr_76, from + 0x76, sizeof(header->hdr_76));

    header->modelIds = HeaderNumbers(HeaderPart(from, size, be32(from + 0x10), header->numberOfModelIds, 4, number),
                                     header->numberOfModelIds);
    if (header->behaviorId == BEHAVIOR_FLAG && header->numberOfModelIds == OLD_RACERS && conv_portrait(0) >= 0) {
        /* a portrait for each racer, the new ones' too */
        numbers = dkr_pack_alloc(CHARACTERS * sizeof(s32));
        memcpy(numbers, header->modelIds, OLD_RACERS * sizeof(s32));
        for (i = 0; i < NEW_RACERS; i++) {
            numbers[OLD_RACERS + i] = conv_portrait(i);
        }
        header->modelIds = numbers;
        header->numberOfModelIds = CHARACTERS;
    }
    header->vehiclePartIds = HeaderNumbers(HeaderPart(from, size, be32(from + 0x14), header->attachPointCount, 4, number),
                                           header->attachPointCount);
    header->vehiclePartIndices = dkr_pack_alloc((size_t) header->attachPointCount + 1);
    memcpy(header->vehiclePartIndices, HeaderPart(from, size, be32(from + 0x18), header->attachPointCount, 1, number),
           (size_t) header->attachPointCount);
    header->particleEntries = HeaderNumbers(HeaderPart(from, size, be32(from + 0x1C), header->particleCount,
                                                       EMITTER_BYTES, number), header->particleCount * 2);
    if (header->lightSourceCount != 0) {
        conv_stop("object header %d has %d lights: none is known to have any", number, header->lightSourceCount);
    }
    dkr_pack_end(header);
}

/* the bytes of one of the cartridge's headers */
static const u8 *HeaderBytes(s32 number, u32 *size) {
    const u8 *offsets;
    const u8 *headers;
    u32 all;

    offsets = conv_file(FILE_HEADER_OFFSETS, &all);
    headers = conv_file(FILE_HEADERS, &all);
    *size = be32(offsets + number * 4 + 4) - be32(offsets + number * 4);
    return headers + be32(offsets + number * 4);
}

s32 conv_header_model(s32 header, s32 which, f32 *scale, s32 *count) {
    const u8 *from;
    u32 size;

    from = HeaderBytes(header, &size);
    *scale = bef32(from + 0x0C);
    *count = from[0x55];
    return which < *count ? (s32) be32(from + be32(from + 0x10) + which * 4) : -1;
}

s32 conv_kind_header(s32 object) {
    u32 size;

    return Half(conv_file(FILE_KINDS, &size) + object * 2);
}

static void Put32(u8 *to, u32 value) {
    to[0] = value >> 24;
    to[1] = value >> 16;
    to[2] = value >> 8;
    to[3] = value;
}

static void PutF32(u8 *to, f32 value) {
    u32 bits;

    memcpy(&bits, &value, sizeof(bits));
    Put32(to, bits);
}

void conv_scenery(s32 like, s32 sprite, f32 scale, f32 shadow) {
    const u8 *from;
    u8 *header;
    u32 size;

    from = HeaderBytes(like, &size);
    header = malloc(size);
    if (header == NULL) {
        conv_stop("out of memory");
    }
    memcpy(header, from, size);
    PutF32(header + 0x04, shadow);
    PutF32(header + 0x0C, scale);
    Put32(header + be32(header + 0x10), sprite);
    header[0x55] = 1;                   /* models */
    HeaderMake(header, size, packCount(PACK_OBJECT_HEADER));
    free(header);
}

void conv_header_like(s32 like, s32 model, s32 models, f32 scale) {
    const u8 *from;
    u8 *header;
    u32 size;
    s32 i;

    from = HeaderBytes(like, &size);
    if (models > from[0x55]) {
        conv_stop("object header %d has only %d models", like, from[0x55]);
    }
    header = malloc(size);
    if (header == NULL) {
        conv_stop("out of memory");
    }
    memcpy(header, from, size);
    PutF32(header + 0x0C, scale);
    for (i = 0; i < models; i++) {
        Put32(header + be32(header + 0x10) + i * 4, model);
    }
    header[0x55] = models;
    HeaderMake(header, size, packCount(PACK_OBJECT_HEADER));
    free(header);
}

void conv_header_big(s32 like, s32 body, const s32 *models, s32 count, f32 scale) {
    const u8 *from;
    const u8 *own;
    u8 *header;
    u32 ownSize;
    u32 size;
    s32 i;

    from = HeaderBytes(like, &size);
    header = malloc(size);
    if (header == NULL) {
        conv_stop("out of memory");
    }
    memcpy(header, from, size);
    PutF32(header + 0x0C, scale);
    own = HeaderBytes(body, &ownSize);
    memcpy(header + 0x32, own + 0x32, 8);   /* the shadow and what it makes on water are the body's */
    memcpy(header + 0x42, own + 0x42, 12);
    for (i = 0; i < count; i++) {
        Put32(header + be32(header + 0x10) + i * 4, models[i]);
    }
    header[0x50] = BIG_RADIUS >> 8;
    header[0x51] = BIG_RADIUS & 0xFF;
    header[0x55] = count;               /* models */
    header[0x56] = 0;                   /* parts */
    header[0x58] = 0xFF;                /* nothing is held at a point of his model */
    HeaderMake(header, size, packCount(PACK_OBJECT_HEADER));
    free(header);
}

static const EntryShape *ShapeOf(s32 behaviour) {
    s32 i;

    for (i = 0; i < SHAPES; i++) {
        if (sShapes[i].behaviour == behaviour) {
            return &sShapes[i];
        }
    }
    return NULL;
}

/* a map's entries, each made for the host where it lies */
static void MapEntries(ObjectMap *map, const s8 *behaviours, s32 behaviour_count, s32 number) {
    u8 *at;
    u8 *end;
    const EntryShape *shape;
    ObjectEntry *entry;
    s32 object;
    s32 i;

    end = (u8 *) map->entries + map->size;
    for (at = (u8 *) map->entries; at < end; at += shape->size) {
        entry = (ObjectEntry *) at;
        if (end - at < (s32) sizeof(ObjectEntry)) {
            conv_stop("object map %d ends inside an entry", number);
        }
        object = mapEntryObject(entry);
        if (object >= behaviour_count) {
            conv_stop("object map %d has object %d of %d", number, object, behaviour_count);
        }
        shape = ShapeOf(behaviours[object]);
        if (shape == NULL || shape->size != mapEntrySize(entry) || shape->size > end - at || (entry->size & 0x40)) {
            conv_stop("object map %d: an entry of object %d, behaviour %d, has size 0x%02X", number, object,
                      behaviours[object], entry->size);
        }
        entry->x = Half(at + 2);
        entry->y = Half(at + 4);
        entry->z = Half(at + 6);
        for (i = 0; i < HALVES && shape->halves[i] != 0; i++) {
            *(s16 *) (at + shape->halves[i]) = Half(at + shape->halves[i]);
        }
    }
}

/* In a level with the shape of the DS cartridge the ground is not quite where it was, and the batches have
 * other numbers: what moves one of them gets the number of the texture it has there in place of the batch's */
static void MapMovers(ObjectMap *map, const s8 *behaviours, s32 number) {
    ObjectEntry *entry;
    const u8 *header;
    u8 *at;
    s32 model;
    s32 texture;
    s32 behaviour;
    s32 ring;
    s32 i;

    model = -1;
    for (i = 0; i < conv_level_count(); i++) {
        header = conv_level_header(i);
        if (Half(header + LEVEL_FIRST_MAP) == number || Half(header + LEVEL_SECOND_MAP) == number) {
            model = Half(header + LEVEL_MODEL);
        }
    }
    for (at = (u8 *) map->entries; at < (u8 *) map->entries + map->size; at += mapEntrySize(entry)) {
        entry = (ObjectEntry *) at;
        behaviour = behaviours[mapEntryObject(entry)];
        if (behaviour >= 0 && behaviour < 128 && ((sStanding[behaviour / 64] | sHanging[behaviour / 64]) >> behaviour % 64 & 1)) {
            if (!conv_dsways_place(number, model, &entry->x)) {
                ring = behaviour == BEHAVIOUR_RING_IN_AIR || behaviour == BEHAVIOUR_RING_ON_WATER;
                conv_dslevel_place(model, sHanging[behaviour / 64] >> behaviour % 64 & 1, ring ? at[RING_SIZE] : 0,
                                   ring ? at[RING_TURN] : 0, &entry->x);
            }
        }
        if (behaviour != BEHAVIOUR_BATCH_MOVER) {
            continue;
        }
        texture = conv_dslevel_moved(model, &(LevelMover) { entry->x, entry->y, entry->z, (s8) at[8] });
        if (texture >= 0) {
            at[8] = (u8) (-1 - texture);
        }
    }
    conv_dsways(map, behaviours, number, model);
}

static s32 SelectMap(void) {
    return Half(conv_level_header(LEVEL_SELECT) + LEVEL_FIRST_MAP);
}

/* entry: where it lies on the cartridge, the behaviours of all objects, its number, how many there are, the number it
 * gets. The scene of Player Select has the new racers in it, and lies behind all others once more as the cartridge has it,
 * for an adventure */
static void MapMake(const u8 *packed, u32 packed_size, const s8 *behaviours, s32 behaviour_count, s32 number,
                    s32 count, s32 made) {
    ObjectMap *map;
    const u8 *from;
    u32 size;
    u32 entries;
    s32 select;

    dkr_pack_begin(PACK_ID(PACK_OBJECT_MAP, made));
    if (packed_size == 0) {
        dkr_pack_end(dkr_pack_alloc(sizeof(ObjectMap)));        /* a level without objects */
        return;
    }
    from = conv_unpack(packed, packed_size, &size);
    if (size < MAP_HEADER_BYTES) {
        conv_stop("object map %d has only 0x%X bytes", number, size);
    }
    entries = be32(from);
    if (entries > size - MAP_HEADER_BYTES || be32(from + 4) != 0 || be32(from + 8) != 0 || be32(from + 12) != 0) {
        conv_stop("object map %d of 0x%X bytes says it has 0x%X", number, size, entries);
    }
    select = ds_present() && number == SelectMap() && made == number;
    map = dkr_pack_alloc(sizeof(ObjectMap) + entries + (select ? CONV_SELECT_MORE(entries) : 0) + conv_dsways_room(number));
    map->size = (s32) entries;
    memcpy(map->entries, from + MAP_HEADER_BYTES, entries);
    MapEntries(map, behaviours, behaviour_count, number);
    if (select) {
        conv_select_places(map);
        map->adventure = count;
    }
    MapMovers(map, behaviours, number);
    dkr_pack_end(map);
}

s32 conv_moved(s32 model, u8 *moved, s32 count, LevelMover *movers) {
    const u8 *header;
    const u8 *offsets;
    const u8 *maps;
    const u8 *kinds;
    const u8 *from;
    const u8 *at;
    const u8 *own;
    u32 size;
    u32 bytes;
    s32 map;
    s32 object;
    s32 made;
    s32 i;
    s32 j;

    made = 0;
    offsets = conv_file(FILE_MAP_OFFSETS, &size);
    maps = conv_file(FILE_MAPS, &size);
    kinds = conv_file(FILE_KINDS, &size);
    memset(moved, 0, count);
    for (i = 0; i < conv_level_count(); i++) {
        header = conv_level_header(i);
        for (j = 0; j < 2 && Half(header + LEVEL_MODEL) == model; j++) {
            map = Half(header + (j == 0 ? LEVEL_FIRST_MAP : LEVEL_SECOND_MAP));
            if (map < 0 || be32(offsets + map * 4 + 4) == be32(offsets + map * 4)) {
                continue;
            }
            from = conv_unpack(maps + be32(offsets + map * 4), be32(offsets + map * 4 + 4) - be32(offsets + map * 4), &size);
            for (at = from + MAP_HEADER_BYTES; at < from + MAP_HEADER_BYTES + be32(from); at += at[1] & MAP_ENTRY_SIZE) {
                object = at[0] | (at[1] & 0x80) << 1;
                own = HeaderBytes(be16(kinds + object * 2) < NO_KIND ? be16(kinds + object * 2) : 0, &bytes);
                if (own[0x54] == BEHAVIOUR_TEXTURE_MOVER && be16(at + 8) < count) {
                    moved[be16(at + 8)] = TRUE;
                }
                if (own[0x54] == BEHAVIOUR_BATCH_MOVER) {
                    if (made == MOVERS) {
                        conv_stop("level model %d has more than %d batches that are moved", model, MOVERS);
                    }
                    movers[made++] = (LevelMover) { Half(at + 2), Half(at + 4), Half(at + 6), (s8) at[8] };
                }
            }
        }
    }
    return made;
}

void conv_objects(void) {
    const u8 *offsets;
    const u8 *headers;
    const u8 *file;
    u32 offsets_size;
    u32 size;
    ObjectKinds *kinds;
    s8 *behaviours;
    s32 header_count;
    s32 count;
    s32 kind;
    s32 i;

    offsets = conv_file(FILE_HEADER_OFFSETS, &offsets_size);
    headers = conv_file(FILE_HEADERS, &size);
    header_count = CountOffsets(offsets, offsets_size, size, "object headers");
    for (i = 0; i < header_count; i++) {
        HeaderMake(headers + be32(offsets + i * 4), be32(offsets + i * 4 + 4) - be32(offsets + i * 4), i);
    }

    file = conv_file(FILE_KINDS, &size);
    behaviours = calloc(size / 2 + 1, 1);
    if (behaviours == NULL) {
        conv_stop("no memory for the behaviours of %u objects", size / 2);
    }
    dkr_pack_begin(PACK_ID(PACK_OBJECT_KINDS, 0));
    kinds = dkr_pack_alloc(sizeof(ObjectKinds) + size);
    kinds->count = (s32) (size / 2);
    for (i = 0; i < kinds->count; i++) {
        kinds->kinds[i] = Half(file + i * 2);
        if (kinds->kinds[i] < 0) {
            conv_stop("object %d is of kind %d", i, kinds->kinds[i]);
        }
        /* a number there is no kind for is made as the first (objectSpawn); objectIdExists says it is none */
        kind = kinds->kinds[i] < header_count ? kinds->kinds[i] : 0;
        behaviours[i] = (s8) headers[be32(offsets + kind * 4) + 0x54];
    }
    for (i = 0; i < dstrack_object_count(); i++) {
        if (kinds->kinds[DSTRACK_SCENERY + i] < NO_KIND) {
            conv_stop("object %d is not free for the scenery of the DS tracks", DSTRACK_SCENERY + i);
        }
        kinds->kinds[DSTRACK_SCENERY + i] = header_count + i;
    }
    if (ds_present()) {
        for (i = 0; i < NEW_OBJECTS; i++) {
            if (kinds->kinds[OBJECT_NEW_RACERS + i] < NO_KIND || DSTRACK_SCENERY + dstrack_object_count() > OBJECT_NEW_RACERS) {
                conv_stop("object %d is not free for a racer of the DS cartridge", OBJECT_NEW_RACERS + i);
            }
            kinds->kinds[OBJECT_NEW_RACERS + i] = header_count + dstrack_object_count() + i;
        }
    }
    dkr_pack_end(kinds);

    offsets = conv_file(FILE_MAP_OFFSETS, &offsets_size);
    file = conv_file(FILE_MAPS, &size);
    count = CountOffsets(offsets, offsets_size, size, "object maps");
    for (i = 0; i < count; i++) {
        MapMake(file + be32(offsets + i * 4), be32(offsets + i * 4 + 4) - be32(offsets + i * 4), behaviours,
                kinds->count, i, count, i);
    }
    if (ds_present()) {
        i = SelectMap();
        MapMake(file + be32(offsets + i * 4), be32(offsets + i * 4 + 4) - be32(offsets + i * 4), behaviours,
                kinds->count, i, count, count);
    }
    free(behaviours);
}
