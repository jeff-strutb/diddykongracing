/* swells.c: round waves that objects of the level make on the moving water, and the objects that
 * change how high all waves are.
 */
#include "waves.h"
#include "racer.h"

#define SWELL_LIST_SHIFT 3              /* a column has a list of SWELL_LIST numbers */
#define SWELL_ALONG_X 1
#define SWELL_ALONG_Z 2
#define SWELL_PASSES 2

/* The entry of an object that makes a swell */
typedef struct SwellEntry {
    ObjectEntry common;         /* 0x00 */
    u8 speed;                   /* 0x08  sixteenths */
    u8 angle;                   /* 0x09 */
    u16 radius;                 /* 0x0A */
    u16 height;                 /* 0x0C  sixteenths */
    u16 length;                 /* 0x0E */
    u8 alongX;                  /* 0x10 */
    u8 alongZ;                  /* 0x11 */
} SwellEntry;

/* The entry of an object that changes the power of the waves */
typedef struct WavePowerEntry {
    ObjectEntry common;         /* 0x00 */
    u16 radius;                 /* 0x08 */
    u16 power;                  /* 0x0A  256 is 1 */
    u16 time;                   /* 0x0C  frames it takes */
} WavePowerEntry;

Object **racersGet(s32 *count);
Swell *swellAdd(Object *obj, f32 x, f32 z, f32 radius, s32 angle, f32 speed, f32 length, f32 height,
                     s32 flags);

/* @implements 0x800BEFC4 us swellHeightAt
   WHAT IT DOES: adds up what all swells do to one corner of the water
   HOW: only those listed for the corner's column. Each is a sine of the way from its middle, less
        towards its radius. One that runs along z still takes its side from x
   WAITS: no
   entry: the patch, the column and row of the corner in it; exit: the height */
f32 swellHeightAt(s32 patch, s32 column, s32 row) {
    f32 x;
    f32 z;
    f32 dx;
    f32 dz;
    f32 distance;
    f32 height;
    f32 tileX;
    f32 tileZ;
    f32 fall;
    s32 tiles;
    s32 gridX;
    s32 gridZ;
    s32 i;
    s32 angle;
    u8 *list;
    Swell *swell;

    height = 0.0f;
    if (gSwellCount <= 0) {
        return 0.0f;
    }
    tileX = gWaveTileX;
    tiles = gWaves.tiles;
    tileZ = gWaveTileZ;
    if (gWaves.halved) {
        tileX *= 0.5f;
        tileZ *= 0.5f;
        tiles *= 2;
    }
    gridX = gWavePatches[patch].column * tiles + column;
    list = &gSwellLists[gridX << SWELL_LIST_SHIFT];
    if (list[0] != NO_SWELL) {
        gridZ = gWavePatches[patch].row * tiles + row;
        x = gWaveOriginX + gridX * tileX;
        z = gWaveOriginZ + gridZ * tileZ;
        i = 0;
        do {
            swell = &gSwells[list[i]];
            if (swell->zMin <= z && z <= swell->zMax) {
                dx = x - swell->x;
                dz = z - swell->z;
                distance = dx * dx + dz * dz;
                if (distance < swell->radiusSquared) {
                    distance = sqrtf(distance);
                    angle = swell->angle;
                    if (swell->alongX) {
                        if (dx < 0) {
                            angle -= (s32) (dx * swell->turn);
                        } else {
                            angle += (s32) (dx * swell->turn);
                        }
                    } else if (swell->alongZ) {
                        if (dx < 0) {
                            angle -= (s32) (dz * swell->turn);
                        } else {
                            angle += (s32) (dz * swell->turn);
                        }
                    } else {
                        angle += (s32) (distance * swell->turn);
                    }
                    fall = mathCosf((s32) (distance * 65536.0f / swell->radius));
                    height += swell->height * mathSinf(angle) * fall;
                }
            }
            i++;
        } while (i < SWELL_LIST && list[i] != NO_SWELL);
    }
    return height;
}

/* @implements 0x800BF3E4 us swellRemove
   WHAT IT DOES: takes away the swell of an object that goes
   HOW: finds its number among as many as there are, and takes it from all lists. Then it clears the
        owner with the number of the last column and not the swell's, so the place stays taken
   WAITS: no
   entry: the object; exit: nothing */
void swellRemove(Object *obj) {
    s32 i;
    s32 found;
    s32 j;
    u8 *list;

    if (gSwells != NULL) {
        for (i = 0, found = 0; i < gSwellCount && !found; i++) {
            if (gSwellOwners[i] == obj) {
                found = -1;
            }
        }
        if (found) {
            i--;
            for (found = 0; found < gSwellColumns; found++) {
                for (j = 0, list = &gSwellLists[found << SWELL_LIST_SHIFT]; j < SWELL_LIST && list[j] != NO_SWELL; j++) {
                    if (list[j] == i) {
                        while (j < SWELL_LIST - 1) {
                            list[j] = list[j + 1];
                            j++;
                        }
                        list[j] = NO_SWELL;
                        j++;
                    }
                }
            }
            gSwellOwners[found] = NULL;
            gSwellCount--;
        }
    }
}

/* @implements 0x800BF524 us swellAddObject
   WHAT IT DOES: makes the swell an object of the level asks for
   HOW: the numbers of its entry
   WAITS: no
   entry: the object; exit: nothing */
void swellAddObject(Object *obj) {
    SwellEntry *entry;
    s32 flags;

    entry = (SwellEntry *) obj->entry;
    flags = 0;
    if (entry->alongX) {
        flags = SWELL_ALONG_X;
    }
    if (entry->alongZ) {
        flags |= SWELL_ALONG_Z;
    }
    swellAdd(obj, obj->trans.x, obj->trans.z, entry->radius, entry->angle << 8, (f32) entry->speed * 0.0625,
                  entry->length, (f32) entry->height * 0.0625, flags);
}

/* @implements 0x800BF634 us swellAdd
   WHAT IT DOES: makes a swell
   HOW: takes a free place, puts its number in the lists of all columns it reaches, and works out how
        fast it turns. When it lies outside the level the place stays taken with nothing in it
   WAITS: no
   entry: the object, x, z, the radius, the first angle, the speed, the length of the wave, its
        height, 1: it runs along x, 2: along z; exit: the swell, or NULL */
Swell *swellAdd(Object *obj, f32 x, f32 z, f32 radius, s32 angle, f32 speed, f32 length, f32 height, s32 flags) {
    s32 i;
    s32 j;
    s32 column;
    s32 last;
    s32 found;
    s32 k;
    f32 tileX;
    u8 *list;
    Swell *swell;

    swell = NULL;
    if (gSwells != NULL) {
        for (i = 0, found = 0; i < SWELLS_MAX && !found; i++) {
            if (gSwellOwners[i] == NULL) {
                found = -1;
            }
        }
        if (found) {
            i--;
            gSwellOwners[i] = obj;
            gSwellCount++;
            tileX = gWaveTileX;
            if (gWaves.halved) {
                tileX *= 0.5f;
            }
            column = (x - radius - gWaveOriginX) / tileX;
            if (column >= gSwellColumns) {
                return NULL;
            }
            last = (x + radius - gWaveOriginX) / tileX;
            if (last < 0) {
                return NULL;
            }
            if (column < 0) {
                column = 0;
            }
            if (last >= gSwellColumns) {
                last = gSwellColumns - 1;
            }
            for (k = column; k <= last; k++) {
                list = &gSwellLists[k << SWELL_LIST_SHIFT];
                if (list[SWELL_LIST - 1] == NO_SWELL) {
                    j = 0;
                    while (list[j] != NO_SWELL) {
                        j++;
                    }
                    list[j] = i;
                }
            }
            swell = &gSwells[i];
            swell->zMin = z - radius;
            swell->zMax = z + radius;
            swell->x = x;
            swell->z = z;
            swell->radius = radius;
            swell->radiusSquared = radius * radius;
            swell->index = i;
            swell->angle = angle;
            if (osTvType == OS_TV_PAL) {
                swell->step = speed * 20971.52;
            } else {
                swell->step = speed * 17476.27;
            }
            swell->turn = 65536.0f / length;
            swell->height = height;
            swell->speed = speed;
            swell->length = length;
            swell->alongX = flags & SWELL_ALONG_X;
            swell->alongZ = flags & SWELL_ALONG_Z;
        }
    }
    return swell;
}

/* @implements 0x800BF9F8 us swellMove
   WHAT IT DOES: moves a swell (unreached)
   HOW: takes its number out of the lists of its columns, moves it, and puts the number in the lists
        it reaches then
   WAITS: no
   entry: the swell or NULL, how far in x and z; exit: nothing */
void swellMove(Swell *swell, f32 dx, f32 dz) {
    s32 pass;
    s32 first;
    s32 inside;
    s32 column;
    s32 last;
    s32 j;
    s32 index;
    f32 tileX;
    u8 *list;

    if (swell != NULL) {
        tileX = gWaveTileX;
        if (gWaves.halved) {
            tileX *= 0.5f;
        }
        for (pass = 0, index = swell->index; pass < SWELL_PASSES; pass++) {
            inside = 1;
            first = (swell->x - swell->radius - gWaveOriginX) / tileX;
            if (first >= gSwellColumns) {
                inside = 0;
            } else if (first < 0) {
                first = 0;
            }
            if (inside) {
                last = (swell->x + swell->radius - gWaveOriginX) / tileX;
                if (last < 0) {
                    inside = 0;
                } else if (last >= gSwellColumns) {
                    last = gSwellColumns - 1;
                }
            }
            if (inside) {
                for (column = first; column <= last; column++) {
                    list = &gSwellLists[column << SWELL_LIST_SHIFT];
                    j = 0;
                    if (pass != 0) {
                        if (list[SWELL_LIST - 1] == NO_SWELL) {
                            while (*list != NO_SWELL) {
                                list++;
                            }
                            *list = index;
                        }
                    } else {
                        for (; j < SWELL_LIST; j++) {
                            if (list[j] == index) {
                                while (j < SWELL_LIST - 1) {
                                    list[j] = list[j + 1];
                                    j++;
                                }
                                list[j] = NO_SWELL;
                                j++;
                            }
                        }
                    }
                }
            }
            if (pass == 0) {
                swell->x += dx;
                swell->z += dz;
                swell->zMin += dz;
                swell->zMax += dz;
            }
        }
    }
}

/* @implements 0x800BFC54 us swellChange
   WHAT IT DOES: makes a swell larger, faster, longer or higher (unreached)
   HOW: adds to each and works out what follows from it; the lists and the square of the radius stay
        as they were
   WAITS: no
   entry: the swell or NULL, what to add to the radius, speed, length and height; exit: nothing */
void swellChange(Swell *swell, f32 radius, f32 speed, f32 length, f32 height) {
    if (swell != NULL) {
        swell->radius += radius;
        if (swell->radius < 1.0) {
            swell->radius = 1.0f;
        }
        swell->zMin = swell->z - swell->radius;
        swell->zMax = swell->z + swell->radius;
        swell->speed += speed;
        if (osTvType == OS_TV_PAL) {
            swell->step = swell->speed * 20971.52;
        } else {
            swell->step = swell->speed * 17476.27;
        }
        swell->length += length;
        if (swell->length < 1.0) {
            swell->length = 1.0f;
        }
        swell->turn = 65536.0f / swell->length;
        swell->height += height;
    }
}

/* @implements 0x800BFE98 us swellsUpdate
   WHAT IT DOES: turns all swells
   HOW: the angle's step is in sixteenths
   WAITS: no
   entry: frames passed; exit: nothing */
void swellsUpdate(s32 updateRate) {
    s32 i;
    u32 step;

    for (i = 0; i < SWELLS_MAX; i++) {
        if (gSwellOwners[i] != NULL) {
            step = gSwells[i].step * updateRate;
            gSwells[i].angle += step >> 4;
        }
    }
}

/* @implements 0x800BFFDC us wavePowerUpdate
   WHAT IT DOES: an object that makes the waves higher or lower when the first player comes near
   HOW: sets the power to go to and how fast; the same object does not do it twice in a row
   WAITS: no
   entry: the object; exit: gWavePowerEnd, gWavePowerStep, gWavePowerTime */
void wavePowerUpdate(Object *obj) {
    s32 i;
    s32 count;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 radius;
    Object **racers;
    Object *player;
    Racer *racer;
    WavePowerEntry *entry;

    if (obj != gWavePowerObject) {
        racers = racersGet(&count);
        if (count > 0) {
            player = NULL;
            for (i = 0; i < count && player == NULL; i++) {
                racer = racers[i]->data.racer;
                if (racer->playerIndex == 0) {
                    player = racers[i];
                }
            }
            if (player != NULL) {
                entry = (WavePowerEntry *) obj->entry;
                radius = entry->radius;
                dx = player->trans.x - obj->trans.x;
                dy = player->trans.y - obj->trans.y;
                dz = player->trans.z - obj->trans.z;
                radius *= radius;
                if (dx * dx + dy * dy + dz * dz < radius) {
                    gWavePowerEnd = (f32) entry->power / 256.0f;
                    gWavePowerStep = (gWavePowerEnd - gWaves.power) / (f32) entry->time;
                    gWavePowerTime = entry->time;
                    gWavePowerObject = obj;
                }
            }
        }
    }
}
