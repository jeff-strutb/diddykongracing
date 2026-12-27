/* dsways.c: what goes a way of its own through the levels that have the DS cartridge's shape (dslevels.c), where this
 * game's way would lead through that shape's rock.
 *
 * The great animals go the ways that game has for them: it has one for each of this game's, in the same places. They keep
 * the looks and the speed they have here. What that game does not have, the views, the scenes and the ship, keeps its way
 * but for the keys in sMoved: they are moved by about the least that brings it out of the rock again. */
#include <string.h>
#include "actor.h"
#include "dsshape.h"
#include "dstrack.h"
#include "objectmap.h"

#define ANY -1
#define BEHAVIOUR_KEY 49
#define HALF_ROUND 128                  /* in 1/256 */
#define WAY_NODES 32
#define WAY_KEYS 100                    /* the most an animal gets: a key's order is a signed byte */
#define WALK_STEP 150.0f                /* one that walks has a key on the ground so often */

/* an animal: this game's object map and the track of its keys there; that cartridge's file of places and the number of the
 * path in it */
static const struct {
    s16 map;
    s8 track;
    s8 walks;
    s16 places;
    s16 path;
} sAnimals[] = {
    { 71, -108, TRUE, 478, 102 },       /* Fossil Canyon */
    { 71, -107, FALSE, 478, 101 },
    { 71, -106, FALSE, 478, 100 },
    { 73, -108, TRUE, 866, 100 },       /* Ancient Lake */
    { 75, -108, FALSE, 484, 101 },      /* Hot Top Volcano */
    { 75, -107, FALSE, 484, 100 },
    { 75, -106, FALSE, 484, 103 },
    { 75, -105, TRUE, 484, 102 },
    { 78, -108, FALSE, 481, 100 },      /* Jungle Falls */
    { 78, -107, FALSE, 481, 101 },
};
#define ANIMALS ((s32) (sizeof(sAnimals) / sizeof(sAnimals[0])))

static const struct {
    s16 map;
    s8 cutscene;
    s16 track;
    s8 key;
    s16 x;
    s16 y;
    s16 z;
    s16 turn;                           /* in 1/256 of a round */
} sMoved[] = {
    { 5, 1, 0, 0, 0, 30, 0, 0 },        /* Ancient Lake, the flight round it: over the hills */
    { 5, 1, 0, 6, 0, 20, 0, 0 },
    { 5, 1, 0, 9, 0, 15, 0, 0 },
    { 5, 1, 0, 11, 0, 0, 0, -58 },      /* and along the road in the tunnel */
    { 73, 10, ANY, ANY, 0, 11, 0, 0 },  /* there, the balloon is won: up to the ground */
    { 72, 10, ANY, ANY, 0, -8, 0, 0 },  /* Pirate Lagoon, the same: under the edge of the rock */
    { 90, 10, ANY, ANY, 0, -35, 0, 0 }, /* Spacedust Alley, the same: down to the ground */
    { 90, 20, -108, 0, -348, 282, 0, 0 },/* and the ship: down before the wall, and out over the other */
    { 90, 20, -108, 4, 0, 265, -265, 0 },
    { 23, 0, 20, 1, 75, 0, 0, 0 },      /* Boulder Canyon, before the race: beside the rock */
    { 23, 0, 20, 2, 75, 0, 0, 0 },
    { 34, 1, -127, 0, -60, 60, -180, 0 },/* Star City, the flight round it */
    { 34, 1, -127, 11, -225, 60, 75, 0 },
    { 34, 1, -127, 12, -225, 0, 0, 0 },
    { 103, 20, -108, 0, 0, 24, 0, 0 },  /* and the ring on its ground */
    { 96, 1, 20, 8, 32, 0, -32, 0 },    /* Sherbet Island: down the middle of the tunnel */
    { 96, 1, 20, 9, 32, 0, -32, 0 },
    { 70, 5, 0, 0, -115, 0, 256, 0 },   /* Dragon Forest, a door opens: it begins past the statue */
    { 70, 5, 12, 0, -109, 13, 254, 0 },
    { 82, 5, 12, 0, 0, 32, 0, 0 },      /* Dino Domain, the same: the car on the ground */
    { 82, 5, 12, 2, 0, -17, 0, 0 },
    { 82, 5, 12, 3, 0, -19, 0, 0 },
    { 82, 5, 12, 4, 0, -15, 0, 0 },
    { 82, 5, 12, 5, 0, -7, 0, 0 },
};
#define MOVED ((s32) (sizeof(sMoved) / sizeof(sMoved[0])))

/* a scene that is turned half round about a place, so that it comes in over the water and not through the rock: on Pirate
 * Lagoon the balloon is won in the mouth of a cave. The place is close to the winner's, who stays where the track has it */
static const struct {
    s16 map;
    s8 cutscene;
    s16 x;
    s16 z;
} sTurned[] = {
    { 72, 10, -1376, 924 },
};
#define TURNED ((s32) (sizeof(sTurned) / sizeof(sTurned[0])))

/* what has a place and no keys. The plants of the shore of Ancient Lake would stand in the tunnel there: they go where the
 * other cartridge has plants on that track and this game none near by. The palm on the dinosaur's new way through Fossil
 * Canyon goes where it stands on that cartridge. Fish would swim through rock: they go to the
 * nearest place with water all round */
static const struct {
    s16 map;
    s16 x;
    s16 z;
    s8 stands;                          /* on the ground; else it keeps its height */
    s16 toX;
    s16 toY;
    s16 toZ;
} sPlaced[] = {
    { 3, 1668, 3643, TRUE, 1818, 41, 3700 },        /* Fossil Canyon */
    { 5, -4169, -3562, TRUE, -4408, 38, -8068 },     /* Ancient Lake */
    { 5, -3184, -3683, TRUE, -4624, 44, -8033 },
    { 5, -2626, -3118, TRUE, -1221, 97, -9222 },
    { 5, -2377, -3125, TRUE, -853, 74, -7562 },
    { 5, -1104, -4327, TRUE, -1871, 110, -8212 },
    { 73, -2583, -4420, FALSE, -2403, 0, -4420 },
    { 73, -2903, -4745, FALSE, -3243, 0, -4745 },
    { 72, -2273, -2102, FALSE, -2259, 0, -2088 },   /* Pirate Lagoon */
    { 72, -1964, -1866, FALSE, -2002, 0, -1774 },
    { 4, -878, 1416, FALSE, -878, 0, 1276 },        /* there, a buoy: off the wall */
};
#define PLACED ((s32) (sizeof(sPlaced) / sizeof(sPlaced[0])))

s32 conv_dsways_place(s32 number, s32 model, s16 *place) {
    f32 height;
    s32 i;

    for (i = 0; ds_present() && i < PLACED; i++) {
        if (sPlaced[i].map != number || sPlaced[i].x != place[0] || sPlaced[i].z != place[2]) {
            continue;
        }
        if (sPlaced[i].stands) {
            if (!conv_dslevel_ground(model, sPlaced[i].toX, sPlaced[i].toY, sPlaced[i].toZ, &height)) {
                conv_stop("a plant of level model %d stands where no ground is", model);
            }
            place[1] = (s16) Round(height);
        }
        place[0] = sPlaced[i].toX;
        place[2] = sPlaced[i].toZ;
        return TRUE;
    }
    return FALSE;
}

/* what a map with animals gets more room for */
u32 conv_dsways_room(s32 number) {
    u32 room;
    s32 i;

    room = 0;
    for (i = 0; ds_present() && i < ANIMALS; i++) {
        room += sAnimals[i].map == number ? WAY_KEYS * sizeof(ActorKey) : 0;
    }
    return room;
}

/* the entry's key, NULL: it is none */
static ActorKey *KeyOf(ObjectEntry *entry, const s8 *behaviours) {
    return behaviours[mapEntryObject(entry)] == BEHAVIOUR_KEY ? (ActorKey *) entry : NULL;
}

static f32 Between(f32 a, f32 b, f32 c, f32 d, f32 t) {
    return 0.5f * (2.0f * b + (c - a) * t + (2.0f * a - 5.0f * b + 4.0f * c - d) * t * t
                   + (3.0f * b - a - 3.0f * c + d) * t * t * t);
}

/* the keys of a way: the path's own places, and for one that walks more of them between, all on the ground */
static s32 WayMake(const f32 (*nodes)[3], s32 count, s32 walks, s32 model, f32 (*way)[3]) {
    const f32 *at[4];
    f32 height;
    f32 length;
    s32 parts;
    s32 made;
    s32 i;
    s32 j;
    s32 n;

    made = 0;
    for (i = 0; i < count; i++) {
        for (j = 0; j < 4; j++) {
            at[j] = nodes[(i + j) % count];     /* that game begins at the second */
        }
        length = sqrtf((at[2][0] - at[1][0]) * (at[2][0] - at[1][0]) + (at[2][2] - at[1][2]) * (at[2][2] - at[1][2]));
        parts = walks ? (s32) (length / WALK_STEP) + 1 : 1;
        for (j = 0; j < parts; j++, made++) {
            if (made == WAY_KEYS) {
                conv_stop("an animal's way over level model %d is too long", model);
            }
            for (n = 0; n < 3; n++) {
                way[made][n] = Between(at[0][n], at[1][n], at[2][n], at[3][n], (f32) j / parts);
            }
            if (walks) {
                if (!conv_dslevel_ground(model, way[made][0], way[made][1], way[made][2], &height)) {
                    conv_stop("an animal of level model %d walks where no ground is", model);
                }
                way[made][1] = height;
            }
        }
    }
    return made;
}

/* takes a track's keys out of the map and puts others behind the rest, made after its first two */
static void AnimalMake(ObjectMap *map, const s8 *behaviours, s32 which, s32 model) {
    f32 nodes[WAY_NODES][3];
    f32 way[WAY_KEYS][3];
    ActorKey like[2];
    ActorKey *key;
    u8 *at;
    u8 *end;
    s32 size;
    s32 found;
    s32 last;
    s32 count;
    s32 i;

    found = 0;
    last = -1;
    at = (u8 *) map->entries;
    end = at + map->size;
    while (at < end) {
        key = KeyOf((ObjectEntry *) at, behaviours);
        size = mapEntrySize((ObjectEntry *) at);
        if (key == NULL || key->cutscene != KEY_ANY_CUTSCENE || key->track != sAnimals[which].track) {
            at += size;
            continue;
        }
        if (key->order == 0 || key->order == 1) {
            like[key->order] = *key;
            found |= 1 << key->order;
        }
        last = MAX(last, key->loopTo);
        memmove(at, at + size, end - at - size);
        end -= size;
    }
    if (found != 3 || last != 0) {
        conv_stop("object map %d has no animal with the track %d that goes round", sAnimals[which].map,
                  sAnimals[which].track);
    }
    count = conv_ds_path(sAnimals[which].places, sAnimals[which].path, nodes, WAY_NODES);
    count = WayMake(nodes, count, sAnimals[which].walks, model, way);
    for (i = 0; i < count; i++) {
        key = (ActorKey *) end;
        *key = like[i == 0 ? 0 : 1];
        key->common.x = (s16) Round(way[i][0]);
        key->common.y = (s16) Round(way[i][1]);
        key->common.z = (s16) Round(way[i][2]);
        key->scale = like[0].scale;
        key->order = i;
        key->loopTo = i == count - 1 ? 0 : -1;
        end += mapEntrySize(&key->common);
    }
    map->size = (s32) (end - (u8 *) map->entries);
}

void conv_dsways(ObjectMap *map, const s8 *behaviours, s32 number, s32 model) {
    ObjectEntry *entry;
    ActorKey *key;
    u8 *at;
    s32 i;

    if (!ds_present()) {
        return;
    }
    for (i = 0; i < ANIMALS; i++) {
        if (sAnimals[i].map == number) {
            AnimalMake(map, behaviours, i, model);
        }
    }
    for (at = (u8 *) map->entries; at < (u8 *) map->entries + map->size; at += mapEntrySize(entry)) {
        entry = (ObjectEntry *) at;
        key = KeyOf(entry, behaviours);
        for (i = 0; key != NULL && i < MOVED; i++) {
            if (sMoved[i].map == number && sMoved[i].cutscene == key->cutscene
                && (sMoved[i].track == ANY || sMoved[i].track == key->track)
                && (sMoved[i].key == ANY || sMoved[i].key == key->order)) {
                entry->x += sMoved[i].x;
                entry->y += sMoved[i].y;
                entry->z += sMoved[i].z;
                key->yaw = (u8) (key->yaw + sMoved[i].turn);
            }
        }
        for (i = 0; key != NULL && i < TURNED; i++) {
            if (sTurned[i].map == number && sTurned[i].cutscene == key->cutscene) {
                entry->x = 2 * sTurned[i].x - entry->x;
                entry->z = 2 * sTurned[i].z - entry->z;
                key->yaw = (u8) (key->yaw + HALF_ROUND);
            }
        }
    }
}
