/* objects.c: the kinds of objects with their headers, and the object maps of the levels. A map's
 * entries keep the cartridge's layout, only their numbers get the host's order: which fields those are
 * goes by the behaviour of the object's kind, whose entry types are in kinds.h and in the files that
 * read them. */
#include <stdlib.h>
#include "convert.h"
#include "objectmap.h"

#define FILE_MAP_OFFSETS 20
#define FILE_MAPS 21
#define FILE_HEADER_OFFSETS 33
#define FILE_HEADERS 34
#define FILE_KINDS 35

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

static void MapMake(const u8 *packed, u32 packed_size, const s8 *behaviours, s32 behaviour_count, s32 number) {
    ObjectMap *map;
    const u8 *from;
    u32 size;
    u32 entries;

    dkr_pack_begin(PACK_ID(PACK_OBJECT_MAP, number));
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
    map = dkr_pack_alloc(sizeof(ObjectMap) + entries);
    map->size = (s32) entries;
    memcpy(map->entries, from + MAP_HEADER_BYTES, entries);
    MapEntries(map, behaviours, behaviour_count, number);
    dkr_pack_end(map);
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
    dkr_pack_end(kinds);

    offsets = conv_file(FILE_MAP_OFFSETS, &offsets_size);
    file = conv_file(FILE_MAPS, &size);
    count = CountOffsets(offsets, offsets_size, size, "object maps");
    for (i = 0; i < count; i++) {
        MapMake(file + be32(offsets + i * 4), be32(offsets + i * 4 + 4) - be32(offsets + i * 4), behaviours,
                kinds->count, i);
    }
    free(behaviours);
}
