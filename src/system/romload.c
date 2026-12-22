/* romload.c: files from the ROM. A table at the ROM's 0xECB60 holds how many files there are and
 * where each begins, counted from 0xECC30; it stays in memory.
 */
#include "game.h"

#define PI_PRIORITY 150
#define PI_MESSAGES 16
#define DMA_PIECE 0x5000
#define COLOUR_GREY 0x7F7F7FFF
#define COLOUR_WHITE 0xFFFFFFFF
#define PACK_HEADER 8

extern OSIoMesg gRomRequest;
extern OSMesg gRomDoneMsgs[1];
extern OSMesgQueue gRomDoneQueue;
extern OSMesg gRomPiMsgs[PI_MESSAGES];
extern OSMesgQueue gRomPiQueue;
extern u32 *gRomTable;                  /* count, then the start of each file and the last's end */
extern u8 gRomTableStart[];                 /* the ROM's: the table */
extern u8 gRomFilesStart[];                 /* the ROM's: the first file */

void piCreateManager(OSPri priority, OSMesgQueue *queue, OSMesg *messages, s32 count);
void *memAllocSafe(s32 size, u32 colour);
void memFree(void *data);
s32 memLock(void *data);
s32 inflateSize(u8 *packed);
u8 *inflate(u8 *packed, u8 *out);

void romCopy(u32 rom, u32 ram, s32 size);

/* @implements 0x80076BA0 us romInit
   WHAT IT DOES: starts the cartridge interface and loads the table of files
   HOW: the table's memory is locked
   WAITS: for the DMA
   entry: nothing; exit: gRomTable */
void romInit(void) {
    u32 size;

    osCreateMesgQueue(&gRomPiQueue, gRomPiMsgs, PI_MESSAGES);
    osCreateMesgQueue(&gRomDoneQueue, gRomDoneMsgs, 1);
    piCreateManager(PI_PRIORITY, &gRomPiQueue, gRomPiMsgs, PI_MESSAGES);
    size = gRomFilesStart - gRomTableStart;
    gRomTable = memAllocSafe(size, COLOUR_GREY);
    memLock(gRomTable);
    romCopy((u32) gRomTableStart, (u32) gRomTable, size);
}

/* @implements 0x80076C58 us romLoadFile
   WHAT IT DOES: loads a file into memory of its own
   HOW: its size is up to the next one's start
   WAITS: for the DMA
   entry: file number; exit: the memory, NULL past the last file */
void *romLoadFile(u32 file) {
    u32 *entry;
    u8 *data;
    s32 size;
    u32 start;

    if (gRomTable[0] < file) {
        return NULL;
    }
    file++;
    entry = &gRomTable[file];
    start = entry[0];
    size = entry[1] - start;
    data = memAllocSafe(size, COLOUR_GREY);
    if (data == NULL) {
        return NULL;
    }
    romCopy(start + (u32) gRomFilesStart, (u32) data, size);
    return data;
}

/* @implements 0x80076CF0 us romLoadPacked
   WHAT IT DOES: loads a packed file and unpacks it
   HOW: the packed bytes are read to the end of the memory and unpacked towards them; the room
   asked for is added twice
   WAITS: for the DMA
   entry: file number, extra room in bytes; exit: the memory, NULL past the last file (unreached) */
u8 *romLoadPacked(u32 file, s32 extra) {
    s32 size;
    u32 start;
    s32 fullSize;
    u8 *header;
    u32 *data;                          /* the entry of the table, then the file */

    if (gRomTable[0] < file) {
        return NULL;
    }
    file++;
    data = &gRomTable[file];
    start = data[0];
    size = data[1] - start;
    header = memAllocSafe(PACK_HEADER, COLOUR_WHITE);
    romCopy(start + (u32) gRomFilesStart, (u32) header, PACK_HEADER);
    fullSize = inflateSize(header) + extra;
    memFree(header);
    data = memAllocSafe(fullSize + extra, COLOUR_GREY);
    if (data == NULL) {
        return NULL;
    }
    romCopy(start + (u32) gRomFilesStart, (u32) data + fullSize - size, size);
    inflate((u8 *) ((u32) data + fullSize - size), (u8 *) data);
    return (u8 *) data;
}

/* @implements 0x80076DFC us romLoadFileTo
   WHAT IT DOES: loads a file to a given place
   HOW: the whole of it
   WAITS: for the DMA
   entry: file number, the place; exit: its size, 0 past the last file (unreached) */
s32 romLoadFileTo(u32 file, void *data) {
    u32 *entry;
    s32 size;

    if (gRomTable[0] < file) {
        return 0;
    }
    file++;
    entry = &gRomTable[file];
    size = entry[1] - entry[0];
    romCopy(entry[0] + (u32) gRomFilesStart, (u32) data, size);
    return size;
}

/* @implements 0x80076E68 us romLoadPart
   WHAT IT DOES: loads a part of a file to a given place
   HOW: does not look whether the part lies inside the file
   WAITS: for the DMA
   entry: file number, the place, where the part begins, its size; exit: the size, 0 for nothing */
s32 romLoadPart(u32 file, void *data, s32 offset, s32 size) {
    u32 *entry;
    u32 start;

    if (size == 0 || gRomTable[0] < file) {
        return 0;
    }
    file++;
    entry = &gRomTable[file];
    start = entry[0] + offset;
    romCopy(start + (u32) gRomFilesStart, (u32) data, size);
    return size;
}

/* @implements 0x80076EE8 us romFileAddress
   WHAT IT DOES: where in the ROM a place in a file is
   HOW: from the table
   WAITS: no
   entry: file number, offset in it; exit: the ROM address, 0 past the last file */
u32 romFileAddress(u32 file, u32 offset) {
    u32 *entry;
    u32 start;

    if (gRomTable[0] < file) {
        return 0;
    }
    file++;
    entry = &gRomTable[file];
    start = entry[0] + offset;
    return start + (u32) gRomFilesStart;
}

/* @implements 0x80076F30 us romFileSize
   WHAT IT DOES: how large a file is
   HOW: up to the next one's start
   WAITS: no
   entry: file number; exit: bytes, 0 past the last file */
s32 romFileSize(u32 file) {
    u32 *entry;

    if (gRomTable[0] < file) {
        return 0;
    }
    file++;
    entry = &gRomTable[file];
    return entry[1] - entry[0];
}

/* @implements 0x80076F78 us romCopy
   WHAT IT DOES: copies from the ROM to memory
   HOW: in pieces of 0x5000 bytes, so that sound can have the cartridge in between
   WAITS: for the DMA
   entry: ROM address, memory, size; exit: the memory */
void romCopy(u32 rom, u32 ram, s32 size) {
    OSMesg msg;
    s32 piece;

    osInvalDCache((void *) ram, size);
    piece = DMA_PIECE;
    while (size > 0) {
        if (size < piece) {
            piece = size;
        }
        osPiStartDma(&gRomRequest, OS_MESG_PRI_NORMAL, OS_READ, rom, (void *) ram, piece, &gRomDoneQueue);
        osRecvMesg(&gRomDoneQueue, &msg, OS_MESG_BLOCK);
        size -= piece;
        rom += piece;
        ram += piece;
    }
}
