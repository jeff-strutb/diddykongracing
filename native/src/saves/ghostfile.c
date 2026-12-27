/* ghostfile.c: the file of ghosts on a controller pak: time trial ghosts, each of its own course and vehicle, as many as
 * there are of those, one after the other. The file is handled as the bytes it has on the pak.
 */
#include "save.h"

#define COLOUR_LOAD 0xFF
#define NO_SLOT -1
#define MOST_NODES 360                  /* the most nodes of a ghost */

/* The file: the word FILE_ALL_GHOSTS, how many ghosts (2 bytes, and 2 of 0), then for each its level, its vehicle, 2 bytes
   of 0, and the ghost */
#define FILE_HEAD 8
#define FILE_COUNT(file) savedGet16((file) + 4)
#define PLACE_BYTES 4
#define PLACE_LEVEL(place) (place)[0]
#define PLACE_VEHICLE(place) (place)[1]
#define PLACE_GHOST(place) ((place) + PLACE_BYTES)
#define PLACE_SIZE(place) (PLACE_BYTES + GHOST_SIZE(PLACE_GHOST(place)))

/* a ghost: the checksum, the character, a byte of 0, the time, how many nodes, then those */
#define GHOST_CHECKSUM(ghost) ((s16) savedGet16(ghost))
#define GHOST_CHARACTER(ghost) (ghost)[2]
#define GHOST_TIME(ghost) ((s16) savedGet16((ghost) + 4))
#define GHOST_NODES(ghost) ((s16) savedGet16((ghost) + 6))
#define GHOST_HEAD_BYTES 8
#define NODE_BYTES 12
#define GHOST_SIZE(ghost) (GHOST_HEAD_BYTES + GHOST_NODES(ghost) * NODE_BYTES)

/* The cartridge's file, which is still read: the word FILE_GHOSTS, a table of six entries and an end mark, then the
   ghosts. An entry has 4 bytes: the level, the vehicle, and where the ghost begins from the file's start; the next
   entry's place is its end */
#define OLD_SLOTS 6
#define OLD_DATA_START 256
#define OLD_ENTRY(file, i) ((file) + 4 + (i) * 4)
#define OLD_OFFSET(file, i) ((s16) savedGet16(OLD_ENTRY(file, i) + 2))

/* @implements 0x80074A4C us ghostChecksum
   WHAT IT DOES: the checksum of a ghost
   HOW: the sum of its bytes after the checksum itself
   WAITS: no
   entry: the ghost; exit: the sum */
s16 ghostChecksum(const u8 *ghost) {
    s32 size;
    s32 i;
    s16 sum;

    sum = 0;
    size = GHOST_NODES(ghost) * NODE_BYTES + GHOST_HEAD_BYTES;
    for (i = 2; i < size; i++) {
        sum += ghost[i];
    }
    return sum;
}

/* whether a ghost with so much room has all its nodes and the right checksum */
static s32 ghostIsGood(const u8 *ghost, s32 room) {
    return room >= GHOST_HEAD_BYTES && GHOST_NODES(ghost) >= 0 && GHOST_NODES(ghost) <= MOST_NODES
           && GHOST_HEAD_BYTES + GHOST_NODES(ghost) * NODE_BYTES <= room
           && ghostChecksum(ghost) == GHOST_CHECKSUM(ghost);
}

/* @implements 0x80074AA8 us ghostPack
   WHAT IT DOES: puts a ghost together as the file has it
   HOW: header, nodes, then the checksum
   WAITS: no
   entry: where to, character, time, nodes; exit: the ghost */
void ghostPack(u8 *ghost, s16 character, s16 time, s16 nodeCount, const GhostNode *nodes) {
    u8 *to;
    s32 i;

    ghost[2] = character;
    ghost[3] = 0;
    savedPut16(ghost + 4, time);
    savedPut16(ghost + 6, nodeCount);
    for (i = 0, to = ghost + GHOST_HEAD_BYTES; i < nodeCount; i++, to += NODE_BYTES) {
        savedPut16(to, nodes[i].x);
        savedPut16(to + 2, nodes[i].y);
        savedPut16(to + 4, nodes[i].z);
        savedPut16(to + 6, nodes[i].roll);
        savedPut16(to + 8, nodes[i].pitch);
        savedPut16(to + 10, nodes[i].yaw);
    }
    savedPut16(ghost, ghostChecksum(ghost));
}

/* the nodes of a ghost, as the game has them */
static void ghostUnpackNodes(const u8 *ghost, GhostNode *nodes) {
    const u8 *from;
    s32 i;

    for (i = 0, from = ghost + GHOST_HEAD_BYTES; i < GHOST_NODES(ghost); i++, from += NODE_BYTES) {
        nodes[i].x = savedGet16(from);
        nodes[i].y = savedGet16(from + 2);
        nodes[i].z = savedGet16(from + 4);
        nodes[i].roll = savedGet16(from + 6);
        nodes[i].pitch = savedGet16(from + 8);
        nodes[i].yaw = savedGet16(from + 10);
    }
}

/* @implements 0x80074B1C us ghostFileBytes
   WHAT IT DOES: the size a new ghost file may have
   HOW: with one ghost, as long as one can be
   WAITS: no
   entry: nothing; exit: bytes */
s32 ghostFileBytes(void) {
    return FILE_HEAD + PLACE_BYTES + GHOST_HEAD_BYTES + MOST_NODES * NODE_BYTES;
}

/* whether a ghost lies whole at this place, with so many bytes left in the file */
static s32 ghostIsWhole(const u8 *place, s32 left) {
    return left >= PLACE_BYTES + GHOST_HEAD_BYTES && GHOST_NODES(PLACE_GHOST(place)) >= 0
           && GHOST_NODES(PLACE_GHOST(place)) <= MOST_NODES && PLACE_SIZE(place) <= left;
}

/* the place of a ghost by its number, for the number behind the last one the file's end; NULL when what comes before it
   is not whole */
static u8 *ghostAt(u8 *file, s32 size, s32 number) {
    u8 *place;

    for (place = file + FILE_HEAD; number > 0; number--, place += PLACE_SIZE(place)) {
        if (!ghostIsWhole(place, file + size - place)) {
            return NULL;
        }
    }
    return place;
}

/* the number of the ghost of a course and vehicle, NO_SLOT when there is none */
static s32 ghostFind(u8 *file, s16 level, s16 vehicle) {
    u8 *place;
    s32 i;

    for (i = 0, place = file + FILE_HEAD; i < FILE_COUNT(file); i++, place += PLACE_SIZE(place)) {
        if (level == PLACE_LEVEL(place) && vehicle == PLACE_VEHICLE(place)) {
            return i;
        }
    }
    return NO_SLOT;
}

/* the cartridge's file as one of today's, to be freed; NULL when it is none. A ghost that is spoiled stays out */
static u8 *ghostFromOld(const u8 *old, s32 size) {
    u8 *file;
    u8 *place;
    const u8 *ghost;
    s32 count;
    s32 i;

    if (size < OLD_DATA_START || OLD_OFFSET(old, 0) < OLD_DATA_START || OLD_OFFSET(old, OLD_SLOTS) > size) {
        return NULL;
    }
    for (i = 0; i < OLD_SLOTS; i++) {
        if (OLD_OFFSET(old, i) > OLD_OFFSET(old, i + 1)) {
            return NULL;
        }
    }
    file = memAllocSafe(FILE_HEAD + OLD_SLOTS * PLACE_BYTES + size, COLOUR_LOAD);
    place = file + FILE_HEAD;
    count = 0;
    for (i = 0; i < OLD_SLOTS; i++) {
        ghost = old + OLD_OFFSET(old, i);
        if (OLD_ENTRY(old, i)[0] != GHOST_FREE && ghostIsGood(ghost, OLD_OFFSET(old, i + 1) - OLD_OFFSET(old, i))) {
            PLACE_LEVEL(place) = OLD_ENTRY(old, i)[0];
            PLACE_VEHICLE(place) = OLD_ENTRY(old, i)[1];
            memcpy(PLACE_GHOST(place), ghost, GHOST_SIZE(ghost));
            place += PLACE_SIZE(place);
            count++;
        }
    }
    savedPut32(file, FILE_ALL_GHOSTS);
    savedPut16(file + 4, count);
    return file;
}

/* the whole ghost file, to be freed, its number, and where its last ghost ends; NULL and the reason when it cannot be
   had */
static u8 *ghostReadFile(s32 controller, s32 *file, s32 *size, s32 *result) {
    u8 *data;
    u8 *old;

    *result = pakFindFile(controller, "DKRACING-GHOSTS", "", file);
    if (*result == PAK_OK) {
        *result = pakFileSize(controller, *file, size);
    }
    if (*result != PAK_OK) {
        return NULL;
    }
    data = memAllocSafe(*size, COLOUR_LOAD);
    *result = pakReadFile(controller, *file, data, *size);
    if (*result == PAK_OK && *size >= FILE_HEAD && savedGet32(data) == FILE_GHOSTS) {
        old = data;
        data = ghostFromOld(old, *size);
        *size += FILE_HEAD + OLD_SLOTS * PLACE_BYTES;
        memFree(old);
    }
    if (*result == PAK_OK && (data == NULL || *size < FILE_HEAD || savedGet32(data) != FILE_ALL_GHOSTS
                              || ghostAt(data, *size, FILE_COUNT(data)) == NULL)) {
        *result = PAK_ERROR;
    }
    if (*result != PAK_OK) {
        if (data != NULL) {
            memFree(data);
        }
        return NULL;
    }
    *size = ghostAt(data, *size, FILE_COUNT(data)) - data;
    return data;
}

/* @implements 0x80074B34 us pakLoadGhost
   WHAT IT DOES: loads the ghost of a course and vehicle, or only says whether there is one
   HOW: from the whole file; when there is no file, looks whether one would fit
   WAITS: no
   entry: controller, level, vehicle, where to put the character (NULL: only look), the time, the
   number of nodes and the nodes (room for 360); exit: those; a PAK_ result */
s32 pakLoadGhost(s32 controller, s16 level, s16 vehicle, s16 *character, s16 *time, s16 *nodeCount,
                 GhostNode *nodes) {
    u8 *data;
    u8 *ghost;
    s32 result;
    s32 file;
    s32 slot;
    s32 size;
    s32 bytesFree;
    s32 filesFree;

    result = pakOpen(controller);
    if (result != PAK_OK) {
        return result;
    }
    if (character != NULL) {
        *time = -1;
        *character = -1;
    }
    data = ghostReadFile(controller, &file, &size, &result);
    if (data != NULL) {
        slot = ghostFind(data, level, vehicle);
        if (slot == NO_SLOT) {
            result = FILE_COUNT(data) < GHOSTS ? PAK_GHOST_SLOT_FREE : PAK_NO_GHOST_SLOT;
        } else if (character != NULL) {
            ghost = PLACE_GHOST(ghostAt(data, size, slot));
            if (ghostIsGood(ghost, GHOST_SIZE(ghost))) {
                *character = GHOST_CHARACTER(ghost);
                *time = GHOST_TIME(ghost);
                *nodeCount = GHOST_NODES(ghost);
                ghostUnpackNodes(ghost, nodes);
            } else {
                result = PAK_ERROR;
            }
        }
        memFree(data);
    }
    if (result == PAK_NOT_FOUND) {
        if (pakFreeSpace(controller, &bytesFree, &filesFree) == PAK_OK) {
            if (bytesFree < ghostFileBytes() || filesFree == 0) {
                return PAK_FULL;
            }
        } else {
            return PAK_ERROR;
        }
    }
    return result;
}

/* @implements 0x80074EB8 us pakNewGhostFile
   WHAT IT DOES: writes a ghost behind others: the ghost file anew, or for the first time
   HOW: the others are copied as they are
   WAITS: no
   entry: controller, the file or -1, the others' file and its size without the end's rest (NULL, 0: none), level,
   vehicle, character, time, nodes; exit: a PAK_ result */
s32 pakNewGhostFile(s32 controller, s32 file, const u8 *others, s32 size, s16 level, s16 vehicle, s16 character,
                    s16 time, s16 nodeCount, const GhostNode *nodes) {
    u8 *data;
    u8 *place;
    s32 result;

    if (others == NULL) {
        size = FILE_HEAD;
    }
    data = memAllocSafe(size + ghostFileBytes(), COLOUR_LOAD);
    if (others != NULL) {
        memcpy(data, others, size);
    }
    savedPut32(data, FILE_ALL_GHOSTS);
    savedPut16(data + 4, FILE_COUNT(data) + 1);
    place = data + size;
    PLACE_LEVEL(place) = level;
    PLACE_VEHICLE(place) = vehicle;
    ghostPack(PLACE_GHOST(place), character, time, nodeCount, nodes);
    result = pakWriteFile(controller, file, "DKRACING-GHOSTS", "", data, size + PLACE_SIZE(place));
    memFree(data);
    return result;
}

/* takes a ghost out of the file's bytes: the later ones move down; exit: where the last one ends now */
static s32 ghostTakeOut(u8 *data, s32 size, s32 slot) {
    u8 *place;
    s32 taken;

    place = ghostAt(data, size, slot);
    taken = PLACE_SIZE(place);
    memmove(place, place + taken, data + size - (place + taken));
    memset(data + size - taken, 0, taken);
    savedPut16(data + 4, FILE_COUNT(data) - 1);
    return size - taken;
}

/* @implements 0x80075000 us pakSaveGhost
   WHAT IT DOES: saves a ghost in the ghost file
   HOW: in the place of the ghost of the same course and vehicle unless that is faster; without a file makes one
   WAITS: no
   entry: controller, level, vehicle, character, time, nodes; exit: a PAK_ result */
s32 pakSaveGhost(s32 controller, s16 level, s16 vehicle, s16 character, s16 time, s16 nodeCount,
                 const GhostNode *nodes) {
    u8 *data;
    s32 result;
    s32 slot;
    s32 size;
    s32 file;

    result = pakOpen(controller);
    if (result != PAK_OK) {
        return result;
    }
    data = ghostReadFile(controller, &file, &size, &result);
    if (result == PAK_NOT_FOUND) {
        return pakNewGhostFile(controller, -1, NULL, 0, level, vehicle, character, time, nodeCount, nodes);
    }
    if (data == NULL) {
        return result;
    }
    slot = ghostFind(data, level, vehicle);
    if (slot != NO_SLOT && GHOST_TIME(PLACE_GHOST(ghostAt(data, size, slot))) < time) {
        result = PAK_OK;
    } else if (slot == NO_SLOT && FILE_COUNT(data) >= GHOSTS) {
        result = PAK_NO_GHOST_SLOT;
    } else {
        if (slot != NO_SLOT) {
            size = ghostTakeOut(data, size, slot);
        }
        result = pakNewGhostFile(controller, file, data, size, level, vehicle, character, time, nodeCount, nodes);
    }
    memFree(data);
    return result;
}

/* @implements 0x800753D8 us pakDeleteGhost
   WHAT IT DOES: takes a ghost out of the ghost file
   HOW: moves the later ones down and writes the whole file again
   WAITS: no
   entry: controller, its number in the file; exit: a PAK_ result */
s32 pakDeleteGhost(s32 controller, s32 slot) {
    u8 *data;
    s32 result;
    s32 file;
    s32 size;

    result = pakOpen(controller);
    if (result != PAK_OK) {
        return result;
    }
    data = ghostReadFile(controller, &file, &size, &result);
    if (data == NULL) {
        return result;
    }
    if (slot < 0 || slot >= FILE_COUNT(data)) {
        result = PAK_ERROR;
    } else {
        size = ghostTakeOut(data, size, slot);
        result = pakWriteFile(controller, file, "DKRACING-GHOSTS", "", data, size);
    }
    memFree(data);
    return result;
}

/* @implements 0x800756D4 us pakListGhosts
   WHAT IT DOES: says which ghosts the ghost file has
   HOW: reads the whole file; stops at a ghost with a wrong checksum
   WAITS: no
   entry: controller, room for the levels, vehicles, characters and times of GHOSTS; exit: those, a level of
   GHOST_FREE where there is none; a PAK_ result */
s32 pakListGhosts(s32 controller, u8 *levels, u8 *vehicles, u8 *characters, s16 *times) {
    u8 *data;
    u8 *place;
    u8 *ghost;
    s32 result;
    s32 i;
    s32 file;
    s32 size;

    result = pakOpen(controller);
    if (result != PAK_OK) {
        return result;
    }
    for (i = 0; i < GHOSTS; i++) {
        levels[i] = GHOST_FREE;
        vehicles[i] = characters[i] = times[i] = 0;
    }
    data = ghostReadFile(controller, &file, &size, &result);
    if (data == NULL) {
        return result;
    }
    for (i = 0, place = data + FILE_HEAD; i < FILE_COUNT(data) && i < GHOSTS; i++, place += PLACE_SIZE(place)) {
        ghost = PLACE_GHOST(place);
        if (!ghostIsGood(ghost, GHOST_SIZE(ghost))) {
            result = PAK_ERROR;
            break;
        }
        levels[i] = PLACE_LEVEL(place);
        vehicles[i] = PLACE_VEHICLE(place);
        characters[i] = GHOST_CHARACTER(ghost);
        times[i] = GHOST_TIME(ghost);
    }
    memFree(data);
    return result;
}
