/* ghostfile.c: the file of ghosts on a controller pak: up to six time trial ghosts, each of its own
 * course and vehicle, packed one after the other behind a small table.
 */
#include "save.h"

#define COLOUR_LOAD 0xFF
#define NO_SLOT -1
#define MOST_NODES 360                  /* the most nodes of a ghost */
#define SLOT_IS_BETTER -2               /* the pak has a faster ghost already */

void memFree(void *data);
void *memAllocSafe(s32 size, u32 colour);
s32 pakOpen(s32 controller);
s32 pakFinish(s32 controller);
s32 pakFreeSpace(s32 controller, s32 *bytesFree, s32 *filesFree);
s32 pakFindFile(s32 controller, char *name, char *extension, s32 *file);
s32 pakReadFile(s32 controller, s32 file, void *data, s32 size);
s32 pakWriteFile(s32 controller, s32 file, char *name, char *extension, void *data, s32 size);
s32 pakFileSize(s32 controller, s32 file, s32 *size);
s32 osPfsInit(OSMesgQueue *queue, OSPfs *pfs, s32 channel);
s32 osPfsReadWriteFile(OSPfs *pfs, s32 file, u8 write, s32 offset, s32 size, u8 *data);

/* @implements 0x80074A4C us ghostChecksum
   WHAT IT DOES: the checksum of a ghost
   HOW: the sum of its bytes after the checksum itself
   WAITS: no
   entry: the ghost; exit: the sum */
s16 ghostChecksum(GhostHeader *ghost) {
    s16 size;
    s16 i;
    s16 sum;

    sum = 0;
    size = (s16) (ghost->nodeCount * sizeof(GhostNode)) + sizeof(GhostHeader);
    for (i = 2; i < size; i++) {
        sum += ((u8 *) ghost)[i];
    }
    return sum;
}

/* @implements 0x80074AA8 us ghostPack
   WHAT IT DOES: puts a ghost together as the file has it
   HOW: header, nodes, then the checksum
   WAITS: no
   entry: where to, character, time, nodes; exit: the ghost */
void ghostPack(GhostHeader *ghost, s16 character, s16 time, s16 nodeCount, u8 *nodes) {
    ghost->checksum = 0;
    ghost->character = character;
    ghost->unread = 0;
    ghost->time = time;
    ghost->nodeCount = nodeCount;
    bcopy(nodes, ghost + 1, nodeCount * sizeof(GhostNode));
    ghost->checksum = ghostChecksum(ghost);
}

/* @implements 0x80074B1C us ghostFileBytes
   WHAT IT DOES: the size of a new ghost file
   HOW: six ghosts and a page for the table
   WAITS: no
   entry: nothing; exit: bytes */
s32 ghostFileBytes(void) {
    s32 ghostBytes;

    ghostBytes = MOST_NODES * sizeof(GhostNode) + sizeof(GhostHeader);
    if (ghostBytes & 255) {
        ghostBytes = (ghostBytes & ~255) + 256;
    }
    return ghostBytes * GHOST_SLOTS + GHOST_DATA_START;
}

/* @implements 0x80074B34 us pakLoadGhost
   WHAT IT DOES: loads the ghost of a course and vehicle, or only says whether there is one
   HOW: reads the table's page, then the ghost; when there is no file, looks whether one would fit
   WAITS: for the pak
   entry: controller, level, vehicle, where to put the character (0: only look), the time, the
   number of nodes and the nodes; exit: those; a PAK_ result */
s32 pakLoadGhost(s32 controller, s16 level, s16 vehicle, u16 *character, s16 *time, s16 *nodeCount,
                 u8 *nodes) {
    GhostEntry *entries;
    s32 *data;
    s32 result;
    s32 file;
    s32 i;
    s32 offset;
    s32 size;
    s32 bytesFree;
    s32 filesFree;

    offset = 0;
    result = pakOpen(controller);
    if (result != PAK_OK) {
        pakFinish(controller);
        return result;
    }
    if (character != NULL) {
        *time = -1;
        *character = -1;
    }
    result = pakFindFile(controller, "DKRACING-GHOSTS", "", &file);
    if (result == PAK_OK) {
        data = memAllocSafe(GHOST_DATA_START, COLOUR_LOAD);
        if (!(gPaks[controller].status & PFS_INITIALIZED)) {
            osPfsInit(gPakQueue, &gPaks[controller], controller);
        }
        result = pakReadFile(controller, file, data, GHOST_DATA_START);
        if (result == PAK_OK) {
            if (*data == FILE_GHOSTS) {
                entries = (GhostEntry *) (data + 1);
                for (i = 0; i < GHOST_SLOTS; i++) {
                    if (level == entries[i].level && vehicle == entries[i].vehicle) {
                        offset = entries[i].offset;
                        size = entries[i + 1].offset - offset;
                        break;
                    }
                }
                if (offset == 0) {
                    result = PAK_NO_GHOST_SLOT;
                    for (i = 0; i < GHOST_SLOTS; i++) {
                        if (entries[i].level == GHOST_FREE) {
                            result = PAK_GHOST_SLOT_FREE;
                        }
                    }
                }
            } else {
                result = PAK_ERROR;
            }
        }
        memFree(data);
        if (offset != 0 && character != NULL) {
            data = memAllocSafe(size + 256, COLOUR_LOAD);
            if (osPfsReadWriteFile(&gPaks[controller], file, PFS_READ, offset, size, (u8 *) data) == 0) {
                if (ghostChecksum((GhostHeader *) data) == ((GhostHeader *) data)->checksum) {
                    *character = ((GhostHeader *) data)->character;
                    *time = ((GhostHeader *) data)->time;
                    *nodeCount = ((GhostHeader *) data)->nodeCount;
                    bcopy((GhostHeader *) data + 1, nodes, *nodeCount * sizeof(GhostNode));
                    result = PAK_OK;
                } else {
                    result = PAK_ERROR;
                }
            } else {
                result = PAK_ERROR;
            }
            memFree(data);
        }
        if (offset != 0 && character == NULL) {
            result = PAK_OK;
        }
    }
    pakFinish(controller);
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
   WAITS: for the pak
   entry: controller, level, vehicle, character, time, nodes; exit: a PAK_ result */
s32 pakNewGhostFile(s32 controller, s16 level, s16 vehicle, s16 character, s16 time, s16 nodeCount,
                    u8 *nodes) {
    GhostEntry *entries;
    s32 *data;
    s32 i;
    s32 ghostBytes;
    s32 unused;
    s32 result;

    ghostBytes = MOST_NODES * sizeof(GhostNode) + sizeof(GhostHeader);
    if (ghostBytes & 255) {
        ghostBytes = (ghostBytes & ~255) + 256;
    }
    data = memAllocSafe(ghostBytes * GHOST_SLOTS + GHOST_DATA_START + 256, COLOUR_LOAD);
    *data = FILE_GHOSTS;
    entries = (GhostEntry *) (data + 1);
    entries[0].level = level;
    entries[0].vehicle = vehicle;
    entries[0].offset = GHOST_DATA_START;
    entries[1].offset = entries[0].offset + ghostBytes;
    for (i = 1; i <= GHOST_SLOTS; i++) {
        entries[i].level = GHOST_FREE;
        entries[i].offset = entries[1].offset;
    }
    ghostPack((GhostHeader *) (entries[0].offset + (u8 *) data), character, time, nodeCount, nodes);
    result = pakWriteFile(controller, -1, "DKRACING-GHOSTS", "", data,
                           ghostBytes * GHOST_SLOTS + GHOST_DATA_START);
    memFree(data);
    return result;
}

/* @implements 0x80075000 us pakSaveGhost
   WHAT IT DOES: saves a ghost in the ghost file
   HOW: over the ghost of the same course and vehicle unless that is faster, else in a free entry; the
   ghosts after it are moved to make room; without a file makes one
   WAITS: for the pak
   entry: controller, level, vehicle, character, time, nodes; exit: a PAK_ result */
s32 pakSaveGhost(s32 controller, s16 level, s16 vehicle, s16 character, s16 time, s16 nodeCount,
                 u8 *nodes) {
    GhostEntry *entries;
    GhostEntry *newEntries;
    s32 *data;
    s32 *newData;
    s32 result;
    s32 i;
    s32 slot;
    s32 shift;
    s32 size;
    s32 ghostBytes;
    s32 file;

    result = pakOpen(controller);
    if (result != PAK_OK) {
        pakFinish(controller);
        return result;
    }
    ghostBytes = MOST_NODES * sizeof(GhostNode) + sizeof(GhostHeader);
    if (ghostBytes & 255) {
        ghostBytes = (ghostBytes & ~255) + 256;
    }
    result = pakFindFile(controller, "DKRACING-GHOSTS", "", &file);
    if (result == PAK_NOT_FOUND) {
        pakFinish(controller);
        return pakNewGhostFile(controller, level, vehicle, character, time, nodeCount, nodes);
    }
    if (result != PAK_OK) {
        pakFinish(controller);
        return result;
    }
    result = pakFileSize(controller, file, &size);
    if (result != PAK_OK) {
        pakFinish(controller);
        return result;
    }
    data = memAllocSafe(size + 256, COLOUR_LOAD);
    result = pakReadFile(controller, file, data, size);
    pakFinish(controller);
    if (result != PAK_OK) {
        memFree(data);
        return result;
    }
    if (*data == FILE_GHOSTS) {
        entries = (GhostEntry *) (data + 1);
        for (i = 0, slot = NO_SLOT; i < GHOST_SLOTS; i++) {
            if (level == entries[i].level && vehicle == entries[i].vehicle) {
                slot = i;
                break;
            }
        }
        if (slot != NO_SLOT) {
            i = entries[slot].offset + (s32) data; /* where the old ghost lies, then its time */
            i = ((GhostHeader *) i)->time;
            if (i < time) {
                slot = SLOT_IS_BETTER;
            }
        }
        if (slot == NO_SLOT) {
            for (i = 0; i < GHOST_SLOTS; i++) {
                if (entries[i].level == GHOST_FREE) {
                    slot = i;
                    break;
                }
            }
        }
        if (slot == SLOT_IS_BETTER) {
            result = PAK_OK;
        } else if (slot == NO_SLOT) {
            result = PAK_NO_GHOST_SLOT;
        } else {
            shift = entries[slot].offset + (ghostBytes - entries[slot + 1].offset);
            newData = memAllocSafe(size + 256, COLOUR_LOAD);
            *newData = FILE_GHOSTS;
            newEntries = (GhostEntry *) (newData + 1);
            newEntries[GHOST_SLOTS].level = GHOST_FREE;
            newEntries[GHOST_SLOTS].offset = entries[GHOST_SLOTS].offset + shift;
            for (i = 0; i < GHOST_SLOTS; i++) {
                newEntries[i].level = entries[i].level;
                newEntries[i].vehicle = entries[i].vehicle;
                if (i <= slot) {
                    newEntries[i].offset = entries[i].offset;
                } else {
                    newEntries[i].offset = entries[i].offset + shift;
                }
                bcopy(entries[i].offset + (u8 *) data, newEntries[i].offset + (u8 *) newData,
                      entries[i + 1].offset - entries[i].offset);
            }
            ghostPack((GhostHeader *) (newEntries[slot].offset + (u8 *) newData), character, time, nodeCount,
                      nodes);
            newEntries[slot].level = level;
            newEntries[slot].vehicle = vehicle;
            result = pakWriteFile(controller, file, "DKRACING-GHOSTS", "", newData, size);
            memFree(newData);
        }
    } else {
        result = PAK_ERROR;
    }
    memFree(data);
    return result;
}

/* @implements 0x800753D8 us pakDeleteGhost
   WHAT IT DOES: takes a ghost out of the ghost file
   HOW: moves the later ones down and writes the whole file again. Bug kept: when the file's first
   word is wrong, memory is freed at an address that was never set
   WAITS: for the pak
   entry: controller, which of the six; exit: a PAK_ result */
s32 pakDeleteGhost(s32 controller, s32 slot) {
    GhostEntry *entries;
    s32 *data;
    s32 *newData;
    s32 result;
    s32 i;
    s32 shift;
    s32 file;
    s32 size;

    result = pakOpen(controller);
    if (result != PAK_OK) {
        pakFinish(controller);
        return result;
    }
    result = pakFindFile(controller, "DKRACING-GHOSTS", "", &file);
    if (result == PAK_OK) {
        result = pakFileSize(controller, file, &size);
        if (result != PAK_OK) {
            pakFinish(controller);
            return result;
        }
        data = memAllocSafe(size + 256, COLOUR_LOAD);
        result = pakReadFile(controller, file, data, size);
        pakFinish(controller);
        if (result == PAK_OK) {
            if (*data == FILE_GHOSTS) {
                entries = (GhostEntry *) (data + 1);
                shift = entries[slot].offset - entries[slot + 1].offset;
                newData = memAllocSafe(size + 256, COLOUR_LOAD);
                bcopy(data, newData, entries[slot].offset);
                if (slot != GHOST_SLOTS - 1) {
                    bcopy(entries[slot + 1].offset + (u8 *) data,
                          entries[slot + 1].offset + (u8 *) newData + shift,
                          entries[GHOST_SLOTS].offset - entries[slot + 1].offset);
                }
                entries = (GhostEntry *) (newData + 1);
                for (i = slot; i < GHOST_SLOTS; i++) {
                    entries[i].level = entries[i + 1].level;
                    entries[i].vehicle = entries[i + 1].vehicle;
                    entries[i].offset = entries[i + 1].offset + shift;
                }
                entries[GHOST_SLOTS].offset = entries[GHOST_SLOTS - 1].offset;
                result = pakWriteFile(controller, file, "DKRACING-GHOSTS", "", newData, size);
            } else {
                result = PAK_ERROR;
            }
            memFree(newData);
        }
        memFree(data);
    } else {
        pakFinish(controller);
    }
    return result;
}

/* @implements 0x800756D4 us pakListGhosts
   WHAT IT DOES: says which ghosts the ghost file has
   HOW: reads the whole file; stops at a ghost with a wrong checksum
   WAITS: for the pak
   entry: controller, six levels, vehicles, characters and times to fill; exit: those, a level of
   GHOST_FREE where there is none; a PAK_ result */
s32 pakListGhosts(s32 controller, u8 *levels, u8 *vehicles, u8 *characters, s16 *times) {
    GhostEntry *entries;
    s32 *data;
    s32 result;
    s32 i;
    s32 file;
    s32 size;

    result = pakOpen(controller);
    if (result != PAK_OK) {
        pakFinish(controller);
        return result;
    }
    for (i = 0; i < GHOST_SLOTS; i++) {
        levels[i] = GHOST_FREE;
        vehicles[i] = characters[i] = times[i] = 0;
    }
    result = pakFindFile(controller, "DKRACING-GHOSTS", "", &file);
    if (result == PAK_OK) {
        result = pakFileSize(controller, file, &size);
        if (result == PAK_OK) {
            data = memAllocSafe(size + 256, COLOUR_LOAD);
            result = pakReadFile(controller, file, data, size);
            if (result == PAK_OK) {
                entries = (GhostEntry *) (data + 1);
                for (i = 0; i < GHOST_SLOTS; i++) {
                    if (entries[i].level != GHOST_FREE) {
                        if (ghostChecksum((GhostHeader *) (entries[i].offset + (u8 *) data))
                            != ((GhostHeader *) (entries[i].offset + (u8 *) data))->checksum) {
                            result = PAK_ERROR;
                            break;
                        }
                        levels[i] = entries[i].level;
                        vehicles[i] = entries[i].vehicle;
                        characters[i] = ((GhostHeader *) (entries[i].offset + (u8 *) data))->character;
                        times[i] = ((GhostHeader *) (entries[i].offset + (u8 *) data))->time;
                    }
                }
            }
            memFree(data);
        }
    }
    pakFinish(controller);
    return result;
}
