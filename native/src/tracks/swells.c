/* swells.c: round waves that objects of the level make on the moving water, and the objects that
 * change how high all waves are.
 */
#include "waves.h"
#include "tick.h"
#include "racer.h"
#include "kinds.h"

#define SWELL_LIST_SHIFT 3              /* a column has a list of SWELL_LIST numbers */
#define SWELL_ALONG_X 1
#define SWELL_ALONG_Z 2

/* swellHeightAt
   WHAT IT DOES: adds up what all swells do to one corner of the water
   HOW: only those listed for the corner's column. Each is a sine of the way from its middle, less
        towards its radius. One that runs along z still takes its side from x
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

/* swellRemove
   WHAT IT DOES: takes away the swell of an object that goes
   HOW: finds its number among as many as there are, and takes it from all lists. Then it clears the
        owner with the number of the last column and not the swell's, so the place stays taken. The
        lists lie behind the 32 owners: a larger number clears four entries there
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
            if (found < SWELLS_MAX) {
                gSwellOwners[found] = NULL;
            } else {
                list = &gSwellLists[(found - SWELLS_MAX) * 4];
                for (j = 0; j < 4; j++) {
                    list[j] = 0;
                }
            }
            gSwellCount--;
        }
    }
}

/* swellAddObject
   WHAT IT DOES: makes the swell an object of the level asks for
   HOW: the numbers of its entry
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

/* swellAdd
   WHAT IT DOES: makes a swell
   HOW: takes a free place, puts its number in the lists of all columns it reaches, and works out how
        fast it turns. When it lies outside the level the place stays taken with nothing in it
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
            swell->step = speed * 17476.27;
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

/* swellsUpdate
   WHAT IT DOES: turns all swells
   HOW: the angle's step for a retrace is in sixteenths. What two retraces make is cut to a whole angle
        and shared by two ticks
   entry: retraces passed; exit: nothing */
void swellsUpdate(s32 updateRate) {
    s32 i;

    if (updateRate <= 0) {
        return;
    }
    for (i = 0; i < SWELLS_MAX; i++) {
        if (gSwellOwners[i] != NULL) {
            if (updateRate == 1) {
                gSwells[i].angle += tickSplit((gSwells[i].step * 2) >> 4);
            } else {
                gSwells[i].angle += (gSwells[i].step * updateRate) >> 4;
            }
        }
    }
}

/* wavePowerUpdate
   WHAT IT DOES: an object that makes the waves higher or lower when the first player comes near
   HOW: sets the power to go to and how fast; the same object does not do it twice in a row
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
