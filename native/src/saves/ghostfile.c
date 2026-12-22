/* ghostfile.c: the file of ghosts on a controller pak: up to six time trial ghosts, each of its own
 * course and vehicle, packed one after the other behind a small table. The file is handled as the
 * bytes it has on the pak.
 */
#include "save.h"

#define COLOUR_LOAD 0xFF
#define NO_SLOT -1
#define MOST_NODES 360                  /* the most nodes of a ghost */
#define SLOT_IS_BETTER -2               /* the pak has a faster ghost already */
#define PAGE_BYTES 256

/* an entry of the table, 4 bytes: the level, the vehicle, and where the ghost begins from the file's
   start; the next entry's place is its end */
#define ENTRY(file, i) ((file) + 4 + (i) * 4)
#define ENTRY_LEVEL(file, i) ENTRY(file, i)[0]
#define ENTRY_VEHICLE(file, i) ENTRY(file, i)[1]
#define ENTRY_OFFSET(file, i) ((s16) savedGet16(ENTRY(file, i) + 2))

/* a ghost: the checksum, the character, a byte of 0, the time, how many nodes, then those */
#define GHOST_CHECKSUM(ghost) ((s16) savedGet16(ghost))
#define GHOST_CHARACTER(ghost) (ghost)[2]
#define GHOST_TIME(ghost) ((s16) savedGet16((ghost) + 4))
#define GHOST_NODES(ghost) ((s16) savedGet16((ghost) + 6))
#define GHOST_HEAD_BYTES 8
#define NODE_BYTES 12

/* the room of one ghost, in whole pages */
#define GHOST_BYTES ((MOST_NODES * NODE_BYTES + GHOST_HEAD_BYTES + PAGE_BYTES - 1) & ~(PAGE_BYTES - 1))

/* sets an entry's place */
static void ghostSetOffset(u8 *file, s32 slot, s32 offset) {
    savedPut16(ENTRY(file, slot) + 2, offset);
}

/* whether the table's places lie in the file one behind the other */
static s32 ghostTableIsGood(const u8 *file, s32 size) {
    s32 i;

    if (size < GHOST_DATA_START || savedGet32(file) != FILE_GHOSTS || ENTRY_OFFSET(file, 0) < GHOST_DATA_START
        || ENTRY_OFFSET(file, GHOST_SLOTS) > size) {
        return FALSE;
    }
    for (i = 0; i < GHOST_SLOTS; i++) {
        if (ENTRY_OFFSET(file, i) > ENTRY_OFFSET(file, i + 1)) {
            return FALSE;
        }
    }
    return TRUE;
}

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
   WHAT IT DOES: the size of a new ghost file
   HOW: six ghosts and a page for the table
   WAITS: no
   entry: nothing; exit: bytes */
s32 ghostFileBytes(void) {
    return GHOST_BYTES * GHOST_SLOTS + GHOST_DATA_START;
}

/* the whole ghost file, to be freed, its number and size; NULL and the reason when it cannot be had */
static u8 *ghostReadFile(s32 controller, s32 *file, s32 *size, s32 *result) {
    u8 *data;

    *result = pakFindFile(controller, "DKRACING-GHOSTS", "", file);
    if (*result == PAK_OK) {
        *result = pakFileSize(controller, *file, size);
    }
    if (*result != PAK_OK) {
        return NULL;
    }
    data = memAllocSafe(*size, COLOUR_LOAD);
    *result = pakReadFile(controller, *file, data, *size);
    if (*result == PAK_OK && !ghostTableIsGood(data, *size)) {
        *result = PAK_ERROR;
    }
    if (*result != PAK_OK) {
        memFree(data);
        return NULL;
    }
    return data;
}

/* the entry of a course and vehicle, NO_SLOT when there is none */
static s32 ghostFindSlot(const u8 *data, s16 level, s16 vehicle) {
    s32 i;

    for (i = 0; i < GHOST_SLOTS; i++) {
        if (level == ENTRY_LEVEL(data, i) && vehicle == ENTRY_VEHICLE(data, i)) {
            return i;
        }
    }
    return NO_SLOT;
}

/* an entry nothing is in, NO_SLOT when there is none */
static s32 ghostFindFree(const u8 *data) {
    s32 i;

    for (i = 0; i < GHOST_SLOTS; i++) {
        if (ENTRY_LEVEL(data, i) == GHOST_FREE) {
            return i;
        }
    }
    return NO_SLOT;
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
        slot = ghostFindSlot(data, level, vehicle);
        if (slot == NO_SLOT) {
            result = ghostFindFree(data) == NO_SLOT ? PAK_NO_GHOST_SLOT : PAK_GHOST_SLOT_FREE;
        } else if (character != NULL) {
            ghost = data + ENTRY_OFFSET(data, slot);
            if (ghostIsGood(ghost, ENTRY_OFFSET(data, slot + 1) - ENTRY_OFFSET(data, slot))) {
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
   WHAT IT DOES: makes the ghost file with its first ghost
   HOW: the other entries are free and all begin where the first ghost's room ends
   WAITS: no
   entry: controller, level, vehicle, character, time, nodes; exit: a PAK_ result */
s32 pakNewGhostFile(s32 controller, s16 level, s16 vehicle, s16 character, s16 time, s16 nodeCount,
                    const GhostNode *nodes) {
    u8 *data;
    s32 i;
    s32 result;

    data = memAllocSafe(ghostFileBytes(), COLOUR_LOAD);
    savedPut32(data, FILE_GHOSTS);
    ENTRY_LEVEL(data, 0) = level;
    ENTRY_VEHICLE(data, 0) = vehicle;
    ghostSetOffset(data, 0, GHOST_DATA_START);
    for (i = 1; i <= GHOST_SLOTS; i++) {
        ENTRY_LEVEL(data, i) = GHOST_FREE;
        ghostSetOffset(data, i, GHOST_DATA_START + GHOST_BYTES);
    }
    ghostPack(data + GHOST_DATA_START, character, time, nodeCount, nodes);
    result = pakWriteFile(controller, -1, "DKRACING-GHOSTS", "", data, ghostFileBytes());
    memFree(data);
    return result;
}

/* @implements 0x80075000 us pakSaveGhost
   WHAT IT DOES: saves a ghost in the ghost file
   HOW: over the ghost of the same course and vehicle unless that is faster, else in a free entry; the
   ghosts after it are moved to make room; without a file makes one
   WAITS: no
   entry: controller, level, vehicle, character, time, nodes; exit: a PAK_ result */
s32 pakSaveGhost(s32 controller, s16 level, s16 vehicle, s16 character, s16 time, s16 nodeCount,
                 const GhostNode *nodes) {
    u8 *data;
    u8 *newData;
    s32 result;
    s32 i;
    s32 slot;
    s32 shift;
    s32 size;
    s32 file;

    result = pakOpen(controller);
    if (result != PAK_OK) {
        return result;
    }
    data = ghostReadFile(controller, &file, &size, &result);
    if (result == PAK_NOT_FOUND) {
        return pakNewGhostFile(controller, level, vehicle, character, time, nodeCount, nodes);
    }
    if (data == NULL) {
        return result;
    }
    slot = ghostFindSlot(data, level, vehicle);
    if (slot == NO_SLOT) {
        slot = ghostFindFree(data);
    } else if (ENTRY_OFFSET(data, slot + 1) - ENTRY_OFFSET(data, slot) >= GHOST_HEAD_BYTES
               && GHOST_TIME(data + ENTRY_OFFSET(data, slot)) < time) {
        slot = SLOT_IS_BETTER;
    }
    if (slot == SLOT_IS_BETTER) {
        result = PAK_OK;
    } else if (slot == NO_SLOT) {
        result = PAK_NO_GHOST_SLOT;
    } else {
        shift = ENTRY_OFFSET(data, slot) + (GHOST_BYTES - ENTRY_OFFSET(data, slot + 1));
        if (ENTRY_OFFSET(data, GHOST_SLOTS) + shift > size) {
            memFree(data);
            return PAK_ERROR;
        }
        newData = memAllocSafe(size, COLOUR_LOAD);
        savedPut32(newData, FILE_GHOSTS);
        ENTRY_LEVEL(newData, GHOST_SLOTS) = GHOST_FREE;
        ghostSetOffset(newData, GHOST_SLOTS, ENTRY_OFFSET(data, GHOST_SLOTS) + shift);
        for (i = 0; i < GHOST_SLOTS; i++) {
            ENTRY_LEVEL(newData, i) = ENTRY_LEVEL(data, i);
            ENTRY_VEHICLE(newData, i) = ENTRY_VEHICLE(data, i);
            ghostSetOffset(newData, i, ENTRY_OFFSET(data, i) + (i <= slot ? 0 : shift));
            if (i != slot) {
                memcpy(newData + ENTRY_OFFSET(newData, i), data + ENTRY_OFFSET(data, i),
                       ENTRY_OFFSET(data, i + 1) - ENTRY_OFFSET(data, i));
            }
        }
        ghostPack(newData + ENTRY_OFFSET(newData, slot), character, time, nodeCount, nodes);
        ENTRY_LEVEL(newData, slot) = level;
        ENTRY_VEHICLE(newData, slot) = vehicle;
        result = pakWriteFile(controller, file, "DKRACING-GHOSTS", "", newData, size);
        memFree(newData);
    }
    memFree(data);
    return result;
}

/* @implements 0x800753D8 us pakDeleteGhost
   WHAT IT DOES: takes a ghost out of the ghost file
   HOW: moves the later ones down and writes the whole file again
   WAITS: no
   entry: controller, which of the six; exit: a PAK_ result */
s32 pakDeleteGhost(s32 controller, s32 slot) {
    u8 *data;
    u8 *newData;
    s32 result;
    s32 i;
    s32 shift;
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
    shift = ENTRY_OFFSET(data, slot) - ENTRY_OFFSET(data, slot + 1);
    newData = memAllocSafe(size, COLOUR_LOAD);
    memcpy(newData, data, ENTRY_OFFSET(data, slot));
    memcpy(newData + ENTRY_OFFSET(data, slot), data + ENTRY_OFFSET(data, slot + 1),
           ENTRY_OFFSET(data, GHOST_SLOTS) - ENTRY_OFFSET(data, slot + 1));
    for (i = slot; i < GHOST_SLOTS; i++) {
        ENTRY_LEVEL(newData, i) = ENTRY_LEVEL(data, i + 1);
        ENTRY_VEHICLE(newData, i) = ENTRY_VEHICLE(data, i + 1);
        ghostSetOffset(newData, i, ENTRY_OFFSET(data, i + 1) + shift);
    }
    ghostSetOffset(newData, GHOST_SLOTS, ENTRY_OFFSET(newData, GHOST_SLOTS - 1));
    result = pakWriteFile(controller, file, "DKRACING-GHOSTS", "", newData, size);
    memFree(newData);
    memFree(data);
    return result;
}

/* @implements 0x800756D4 us pakListGhosts
   WHAT IT DOES: says which ghosts the ghost file has
   HOW: reads the whole file; stops at a ghost with a wrong checksum
   WAITS: no
   entry: controller, six levels, vehicles, characters and times to fill; exit: those, a level of
   GHOST_FREE where there is none; a PAK_ result */
s32 pakListGhosts(s32 controller, u8 *levels, u8 *vehicles, u8 *characters, s16 *times) {
    u8 *data;
    u8 *ghost;
    s32 result;
    s32 i;
    s32 file;
    s32 size;

    result = pakOpen(controller);
    if (result != PAK_OK) {
        return result;
    }
    for (i = 0; i < GHOST_SLOTS; i++) {
        levels[i] = GHOST_FREE;
        vehicles[i] = characters[i] = times[i] = 0;
    }
    data = ghostReadFile(controller, &file, &size, &result);
    if (data == NULL) {
        return result;
    }
    for (i = 0; i < GHOST_SLOTS; i++) {
        if (ENTRY_LEVEL(data, i) != GHOST_FREE) {
            ghost = data + ENTRY_OFFSET(data, i);
            if (!ghostIsGood(ghost, ENTRY_OFFSET(data, i + 1) - ENTRY_OFFSET(data, i))) {
                result = PAK_ERROR;
                break;
            }
            levels[i] = ENTRY_LEVEL(data, i);
            vehicles[i] = ENTRY_VEHICLE(data, i);
            characters[i] = GHOST_CHARACTER(ghost);
            times[i] = GHOST_TIME(ghost);
        }
    }
    memFree(data);
    return result;
}
