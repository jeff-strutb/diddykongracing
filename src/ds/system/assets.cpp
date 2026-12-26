/* assets.cpp: the data files. All lie in one file, assets.bin, under numbers. A level names the ones it needs in a .lev
   file; they are read packed to the front of one piece of memory and then unpacked from the last to the first toward its
   end, with video memory to hold the one at work, so that no second piece is needed. The pack ALWAYS_LOADED stays for
   good. A few files that belong to no level list, up to fifteen, come from the archives of the menus (assetExtra...).
   In a race of consoles without a card the packs are sent from the host as they are. */
#include "ds.h"
#include "nitro.h"
#include "assets.h"

extern "C" {

#define ALIGN4(x) (((x) + 3) & ~3)
#define EXTRAS 15
#define ALWAYS_ROOM 0xA800
#define MEM_TAG 9

typedef struct {
    FSFile file;                                /* 00 */
    u32 count;                                  /* 48 */
    u16 *numbers;                               /* 4C: count numbers, then where each file lies and its size */
} AssetFile;

typedef struct { u32 at, size; } AssetPlace;

typedef struct {
    s32 reserve;                                /* 00: memory a level must leave free */
    AssetPack level;                            /* 04 */
    AssetPack always;                           /* 34 */
    u8 alwaysRoom[ALWAYS_ROOM];                 /* 64 */
} Assets;

/* the table of the extras: their numbers, where each came from, where it is; the data follows */
#define EXTRA_NUMBER 0
#define EXTRA_SOURCE EXTRAS
#define EXTRA_PLACE (EXTRAS * 2)
typedef struct {
    u16 count;                                  /* 0 */
    s32 *table;                                 /* 4 */
    u8 *end;                                    /* 8 */
} AssetExtras;

/* what a host sends to consoles without a card */
enum { SHARE_LEVEL_PACK, SHARE_ALWAYS_PACK, SHARE_LEVEL_DATA, SHARE_ALWAYS_DATA };

AssetFile gAssetFile;                           /* defined here: the ROM reads its fields as this file's own */
extern Assets gAssets;
extern AssetExtras gAssetExtras;
extern u8 vtAssetList[];

extern s32 searchU16(const u16 *table, s32 end, s32 value);
extern void *saveFileRead(s32 bank, s32 n, u32 *size);
extern void netTransferSend(void *data, u32 size, s32 what);
extern s32 sortedFind(const s32 *list, s32 count, s32 value);
extern void sortList(s32 *list, s32 count, s32 more);
extern void *heapAlloc(u32 size, s32 tag);
extern void *heapAllocAligned(u32 size, s32 align, s32 tag);
extern void *heapAllocFull(u32 size, s32 align, s32 tag, s32 reserve);
extern void heapFree(void *p);
extern void *heapResize(void *p, u32 size, void *heap);
extern void *heapAllocLargest(u32 *size, s32 align, s32 a, s32 tag, s32 reserve);
extern void heapKeep(void *p);
extern void heapLetGo(void *p);
extern void *arrayNew(u32 size);
extern void objectFree(void *p);
extern s32 saveFileUnpack(s32 bank, void *from, void *to, u32 size);
extern void FS_Init(s32 a);

void assetFileOpen(void);
BOOL assetFileRead(s16 number, void *to, u32 room, u32 *size);
void assetFileClose(void);
s32 fileGetSize(const char *path);
void *fileLoad(const char *path, u32 *size);
void assetExtrasForget(void);
void assetExtrasFree(void);
void *assetExtraGet(s16 number);

/* where the places and the sizes of the files begin in the data. A type of its own: with s32 the sums are made the other way round */
typedef enum { PACK_START } PackOffset;
static inline PackOffset assetPackPlacesAt(AssetPack *self) { return (PackOffset) ALIGN4(self->count * 2); }
static inline PackOffset assetPackTableSize(AssetPack *self) { return (PackOffset) (self->count * 4); }
static inline s32 assetPackSizesAt(AssetPack *self) { return assetPackPlacesAt(self) + assetPackTableSize(self); }
static inline s32 *assetPackPlaces(AssetPack *self) { return (s32 *) (self->data + assetPackPlacesAt(self)); }
static inline s32 *assetPackSizes(AssetPack *self) { return assetPackPlaces(self) + self->count; }

static inline void assetPackSetPlace(AssetPack *self, s32 i, s32 place) {
    ((s32 *) (self->data + assetPackPlacesAt(self)))[i] = place;
}
static inline void assetPackSetSize(AssetPack *self, long i, s32 size) {
    ((s32 *) ((u32) self->data + assetPackPlacesAt(self) + self->count * 4))[i] = size;
}

/* @implements main:0200D8C0 ds assetListDestroy */
AssetList *assetListDestroy(AssetList *self) {
    *(void **) self = vtAssetList;
    if (self->one)
        objectFree(self->one);
    if (self->two)
        objectFree(self->two);
    return self;
}

/* @implements main:0200D8E4 ds assetListLacks
   TRUE when the file is not in the list: it is to be loaded */
BOOL assetListLacks(AssetList *self, s32 number, s32 which) {
    s32 at = -1;
    if (which == ASSETS_ONE) {
        if (self->one)
            at = sortedFind(self->one, self->oneCount, number);
    } else {
        if (self->two)
            at = sortedFind(self->two, self->twoCount, number);
    }
    return at < 0;
}

/* @implements main:0200D920 ds assetListAdd
   while there is no memory yet it only counts */
void assetListAdd(AssetList *self, s32 number, s32 which) {
    if (which == ASSETS_ONE) {
        if (self->one)
            self->one[self->oneCount] = number;
        self->oneCount++;
    } else {
        if (self->two)
            self->two[self->twoCount] = number;
        self->twoCount++;
    }
}

/* @implements main:0200D94C ds assetListRemove
   the last takes the place of the one that goes */
void assetListRemove(AssetList *self, s32 number, s32 which) {
    BOOL out = TRUE;
    s32 *list = which ? self->two : self->one;
    u32 *count = which ? &self->twoCount : &self->oneCount;
    s32 *cut = which ? &self->twoCut : &self->oneCut;

    if (list) {
        s32 at = -1;
        for (u32 i = 0; i < *count; i++) {
            if (number == list[i]) {
                at = i;
                break;
            }
        }
        if (at != -1)
            list[at] = (list + *count)[-1];
        else
            out = FALSE;
    }
    if (out) {
        (*count)--;
        (*cut)++;
    }
}

/* @implements main:0200D9D4 ds assetListBuild
   gathers once to count and once to fill, then sorts */
void assetListBuild(AssetList *self) {
    self->one = NULL;
    self->two = NULL;
    self->oneCount = 0;
    self->twoCount = 0;
    self->oneCut = 0;
    self->twoCut = 0;
    self->gather();
    if (self->oneCount != 0)
        self->one = (s32 *) arrayNew((self->oneCount + self->oneCut) * sizeof(s32));
    if (self->twoCount != 0)
        self->two = (s32 *) arrayNew((self->twoCount + self->twoCut) * sizeof(s32));
    if (self->oneCount != 0 || self->twoCount != 0) {
        self->oneCount = 0;
        self->oneCut = 0;
        self->twoCount = 0;
        self->twoCut = 0;
        self->gather();
    }
    sortList(self->one, self->oneCount, 0);
    sortList(self->two, self->twoCount, 0);
}

/* @implements main:0200DA44 ds assetPackInit
   in the memory given, or in the largest piece there is, less the reserve */
void assetPackInit(AssetPack *self, void *memory, u32 size, s32 reserve) {
    self->vramSize = 0x41000;
    if (memory) {
        self->own = FALSE;
        self->data = (u8 *) memory;
        self->size = self->packedSize = self->unpackedSize = size;
    } else {
        u32 largest;
        void *own = heapAllocLargest(&largest, 0x20, 0, MEM_TAG, reserve);

        self->own = TRUE;
        self->unpackedSize = largest;
        self->packedSize = largest;
        self->size = largest;
        self->data = (u8 *) own;
    }
    self->vram = (void *) 0x06800000;
    self->progress = 0;
    self->isLoaded = FALSE;
    self->ready = FALSE;
}

/* @implements main:0200DACC ds assetPackOpen
   takes the list of the level; the table of the card's files is in memory as long as it loads */
void assetPackOpen(AssetPack *self, const char *name, AssetList *skip) {
    u32 size = FS_LoadTable(NULL, 0);
    self->fileTable = heapAllocAligned(size, 0x20, MEM_TAG);
    FS_LoadTable(self->fileTable, size);
    FS_ChangeDir("/game");
    self->list = (s16 *) fileLoad(name, NULL);
    self->count = self->list[0];
    self->skip = skip;
}

#pragma opt_strength_reduction off

/* @implements main:0200DB0C ds assetPackRead
   the files one behind the other, still packed. If they do not fit, it counts how much is missing for whoever looks
   with a debugger, and stops */
void assetPackRead(AssetPack *self) {
    s32 packed = assetPackSizesAt(self) + self->count * 4;
    s32 kept = 0;
    u8 *to = self->data + packed;
    s32 unpacked = packed;
    s32 room = self->size - packed;
    fx32 part = FX_Div(FX_ONE, self->count);
    s32 i;

    assetFileOpen();
    for (i = 0; i < self->count; i++) {
        s32 number = self->list[i + 1];
        if (!self->skip || assetListLacks(self->skip, number, ASSETS_ONE)) {
            u32 size, whole;

            ((u16 *) self->data)[kept] = number;
            assetPackSetPlace(self, kept, to - self->data + 8);
            self->progress = FX_MulFunc(i, part);
            assetFileRead(number, to, room, &size);
            size = ALIGN4(size);
            whole = ((u32 *) to)[1];
            if (whole == 0)
                whole = size;
            whole -= 8;
            if (whole < size)
                whole = size;
            room -= whole;
            unpacked += whole;
            packed += size;
            if (room < 0)
                goto full;
            to += size;
            assetPackSetSize(self, kept, size - 8);
            kept++;
        }
    }
    assetFileClose();
    self->loaded = kept;
    self->unpackedSize = unpacked;
    self->packedSize = packed;
    self->isLoaded = TRUE;
    return;

full:
    asm {
        nop
        nop
        bkpt 0
    }
    s32 missing = -room;
    for (i++; i < self->count; i++) {
        s32 number = self->list[i + 1];
        if (!self->skip || assetListLacks(self->skip, number, ASSETS_ONE)) {
            char name[12];

            OS_SPrintf(name, "%d.bin", number);
            missing += fileGetSize(name);
        }
    }
    asm {
        nop
        nop
        bkpt 0
    }
}

/* @implements main:0200DC6C ds assetPackUnpack
   from the last file to the first, each to where it stays */
void assetPackUnpack(AssetPack *self) {
    u8 *end = self->data + self->unpackedSize;
    self->progress = 0;
    fx32 part = FX_Div(FX_ONE, self->loaded);
    for (s32 i = self->loaded - 1; i >= 0; i--) {
        u8 *from = self->data + assetPackPlaces(self)[i];
        u32 packed = assetPackSizes(self)[i];
        u32 whole = ((u32 *) from)[-1];
        if (whole != 0)
            whole -= 8;
        else
            whole = packed;
        end -= whole;
        MIi_CpuCopyFast(from, self->vram, packed);
        u32 kind = *(u16 *) (from - 8);
        if (kind & 7) {
            if (kind & 2)
                MI_UncompressLZ8(self->vram, end);
            else if (kind & 1)
                MI_UncompressHuffman(self->vram, end);
            else if (kind & 4)
                MI_UncompressRL8(self->vram, end);
        } else {
            MIi_CpuCopyFast(self->vram, end, whole);
        }
        assetPackSetPlace(self, i, end - self->data);
        self->progress = FX_MulFunc(self->count - i, part);
    }
    self->progress = FX_ONE;
}

#pragma opt_strength_reduction on

/* @implements main:0200DD48 ds assetPackFinish
   gives back what only the loading needed, unless more is to be loaded */
void assetPackFinish(AssetPack *self, BOOL keepTables) {
    if (!keepTables) {
        FS_UnloadArchiveTables(FS_FindArchive("rom", 3));
        heapFree(self->fileTable);
        heapFree(self->list);
        self->list = NULL;
        self->vram = NULL;
        if (self->own) {
            u32 size = self->unpackedSize;
            self->data = (u8 *) heapResize(self->data, size, NULL);
            self->size = size;
        }
        DC_StoreAll();
        DC_WaitWriteBufferEmpty();
    }
    self->ready = TRUE;
}

/* @implements main:0200DDA4 ds assetPackGetProgress */
fx32 assetPackGetProgress(AssetPack *self) {
    return self->progress;
}

/* @implements main:0200DDA8 ds assetPackFind */
void *assetPackFind(AssetPack *self, s32 number) {
    if (self->ready && self->count != 0) {
        s32 at = searchU16((u16 *) self->data, self->loaded, number);
        if (at >= 0)
            return self->data + assetPackPlaces(self)[at];
    }
    return NULL;
}

/* @implements main:0200DDE4 ds assetPackFree */
void assetPackFree(AssetPack *self) {
    if (self->own) {
        heapFree(self->data);
        self->data = NULL;
    }
    self->count = 0;
}

/* @implements main:0200DE04 ds assetPackLock
   while locked the memory may not be given back */
void assetPackLock(AssetPack *self, BOOL on) {
    if (on)
        heapKeep(self->data);
    else
        heapLetGo(self->data);
}

/* @implements main:0200DE18 ds assetFileOpen
   and reads the table at its front */
void assetFileOpen(void) {
    FS_InitFile(&gAssetFile.file);
    if (FS_OpenFile(&gAssetFile.file, "assets.bin")) {
        FS_ReadFile(&gAssetFile.file, &gAssetFile.count, sizeof(gAssetFile.count));
        u32 size = gAssetFile.count * sizeof(u16);
        size += gAssetFile.count * sizeof(u32);
        size += gAssetFile.count * sizeof(u32);
        size = ALIGN4(size);
        gAssetFile.numbers = (u16 *) heapAlloc(size, MEM_TAG);
        FS_ReadFile(&gAssetFile.file, gAssetFile.numbers, size);
    }
}

/* @implements main:0200DE70 ds assetFileRead
   FALSE when there is no room for it; a number that is not there is not noticed */
BOOL assetFileRead(s16 number, void *to, u32 room, u32 *size) {
    s32 i = searchU16(gAssetFile.numbers, gAssetFile.count, number);
    AssetPlace *place = &((AssetPlace *) ((u32 *) gAssetFile.numbers + ((gAssetFile.count + 1) >> 1)))[i];
    u32 length = place->size;
    u32 at = place->at;
    if (length <= room) {
        if (size)
            *size = length;
        FS_SeekFile(&gAssetFile.file, at, 0);
        FS_ReadFile(&gAssetFile.file, to, length);
        return TRUE;
    }
    return FALSE;
}

/* @implements main:0200DEC8 ds assetFileClose */
void assetFileClose(void) {
    FS_CloseFile(&gAssetFile.file);
    heapFree(gAssetFile.numbers);
    gAssetFile.numbers = NULL;
}

/* @implements main:0200DEE8 ds assetsStartFiles
   starts the file system, without a channel of its own */
void assetsStartFiles(void) {
    FS_Init(-1);
}

/* @implements main:0200DEF4 ds fileRead
   FALSE when it is not there, does not fit or cannot be read */
BOOL fileRead(const char *path, void *to, u32 room, u32 *size) {
    FSFile file;

    FS_InitFile(&file);
    if (FS_OpenFile(&file, path)) {
        u32 length = FS_GetLength(&file);
        if (length <= room) {
            if (size)
                *size = length;
            if (length != FS_ReadFile(&file, to, length)) {
                FS_CloseFile(&file);
                return FALSE;
            }
            FS_CloseFile(&file);
            return TRUE;
        }
        return FALSE;
    }
    return FALSE;
}

/* @implements main:0200DF54 ds fileGetSize */
s32 fileGetSize(const char *path) {
    FSFile file;
    s32 size = 0;

    FS_InitFile(&file);
    if (FS_OpenFile(&file, path)) {
        size = FS_GetLength(&file);
        FS_CloseFile(&file);
    }
    return size;
}

/* @implements main:0200DF80 ds fileLoad
   into memory of its own */
void *fileLoad(const char *path, u32 *size) {
    u32 length = fileGetSize(path);
    if (size)
        *size = length;
    void *data = heapAlloc(length, MEM_TAG);
    if (!data)
        return NULL;
    if (fileRead(path, data, length, NULL))
        return data;
    heapFree(data);
    return NULL;
}

/* @implements main:0200DFC0 ds assetsLoadAlways */
void assetsLoadAlways(void) {
    assetPackInit(&gAssets.always, gAssets.alwaysRoom, ALWAYS_ROOM, 0);
    assetPackOpen(&gAssets.always, "ALWAYS_LOADED.lev", NULL);
    assetPackRead(&gAssets.always);
    assetPackUnpack(&gAssets.always);
    assetPackFinish(&gAssets.always, FALSE);
}

/* @implements main:0200DFFC ds assetsUnpackLevel */
void assetsUnpackLevel(void) {
    assetPackUnpack(&gAssets.level);
}

/* @implements main:0200E00C ds assetsInitLevel */
void assetsInitLevel(void) {
    assetPackInit(&gAssets.level, NULL, 0, gAssets.reserve);
}

/* @implements main:0200E028 ds assetsOpenLevel */
void assetsOpenLevel(const char *name, AssetList *skip) {
    assetPackOpen(&gAssets.level, name, skip);
}

/* @implements main:0200E03C ds assetsReadLevel */
void assetsReadLevel(void) {
    assetPackRead(&gAssets.level);
}

/* @implements main:0200E04C ds assetsGetLevelProgress */
fx32 assetsGetLevelProgress(void) {
    return assetPackGetProgress(&gAssets.level);
}

/* @implements main:0200E05C ds assetsSetReserve
   how much memory the level must leave */
void assetsSetReserve(s32 size) {
    gAssets.reserve = size;
}

/* @implements main:0200E068 ds assetsFinishLevel */
void assetsFinishLevel(BOOL keepTables) {
    assetPackFinish(&gAssets.level, keepTables);
    assetPackLock(&gAssets.level, TRUE);
}

/* @implements main:0200E080 ds assetsFreeLevel */
void assetsFreeLevel(void) {
    assetPackLock(&gAssets.level, FALSE);
    assetPackFree(&gAssets.level);
    assetExtrasFree();
}

/* @implements main:0200E09C ds assetFind
   wherever it is; nothing when it is not loaded */
void *assetFind(s32 number) {
    void *data = assetPackFind(&gAssets.level, number);
    if (!data) {
        data = assetPackFind(&gAssets.always, number);
        if (!data)
            data = assetExtraGet(number);
    }
    return data;
}

/* @implements main:0200E0CC ds assetGet */
void *assetGet(s32 number) {
    return assetFind(number);
}

/* @implements main:0200E0D4 ds assetsShare
   sends a part of the packs to the consoles without a card */
void assetsShare(u32 what) {
    switch (what) {
    case SHARE_LEVEL_PACK:
        netTransferSend(&gAssets.level, sizeof(AssetPack), what);
        break;
    case SHARE_ALWAYS_PACK:
        netTransferSend(&gAssets.always, sizeof(AssetPack), what);
        break;
    case SHARE_LEVEL_DATA:
        netTransferSend(gAssets.level.data, gAssets.level.packedSize, what);
        break;
    case SHARE_ALWAYS_DATA:
        netTransferSend(gAssets.always.data, gAssets.always.unpackedSize, what);
        break;
    }
}

/* @implements main:0200E128 ds assetsShareReceived
   on the console without a card: a part has come */
void assetsShareReceived(u32 what, u32 size, void *data) {
    switch (what) {
    case SHARE_LEVEL_PACK:
        gAssets.level.ready = FALSE;
        break;
    case SHARE_ALWAYS_PACK:
        break;
    case SHARE_LEVEL_DATA:
        gAssets.level.data = (u8 *) data;
        break;
    case SHARE_ALWAYS_DATA:
        break;
    }
}

/* @implements main:0200E15C ds assetsGetShareRoom
   where a part that comes is to be put */
void *assetsGetShareRoom(u32 what) {
    switch (what) {
    case SHARE_LEVEL_PACK:
        return &gAssets.level;
    case SHARE_ALWAYS_PACK:
        return &gAssets.always;
    case SHARE_LEVEL_DATA:
        return heapAllocFull(gAssets.level.unpackedSize, 0x20, MEM_TAG, gAssets.reserve);
    case SHARE_ALWAYS_DATA:
        return gAssets.alwaysRoom;
    }
    return NULL;
}

/* @implements main:0200E1A8 ds assetExtrasForget */
void assetExtrasForget(void) {
    gAssetExtras.count = 0;
}

/* @implements main:0200E1B4 ds assetExtrasFree */
void assetExtrasFree(void) {
    if (gAssetExtras.table) {
        heapLetGo(gAssetExtras.table);
        heapFree(gAssetExtras.table);
        gAssetExtras.table = NULL;
    }
}

/* @implements main:0200E1D8 ds assetExtrasBegin
   takes the largest piece of memory, less the reserve; what is not needed goes back at the end */
void assetExtrasBegin(s32 reserve) {
    assetExtrasForget();
    gAssetExtras.table = (s32 *) heapAllocLargest(NULL, 4, 0, 0x32, reserve);
    gAssetExtras.end = (u8 *) (gAssetExtras.table + EXTRAS * 3);
    MIi_CpuClear32(-1, gAssetExtras.table + EXTRA_SOURCE, EXTRAS * sizeof(s32));
}

/* @implements main:0200E210 ds assetExtrasAdd
   file n of a menu archive under an asset's number; one that is there already is not loaded twice */
void assetExtrasAdd(s32 bank, s32 n, s16 number) {
    s32 source = n | (u16) bank << 16;
    u32 size;
    void *data;
    BOOL known;

    s32 at = sortedFind(gAssetExtras.table + EXTRA_SOURCE, EXTRAS, source);
    if (at >= 0) {
        data = (void *) gAssetExtras.table[at + EXTRA_PLACE];
        known = TRUE;
    } else {
        data = saveFileRead(bank, n, &size);
        known = FALSE;
    }
    if (data) {
        s32 i = gAssetExtras.count;
        gAssetExtras.table[i + EXTRA_NUMBER] = number;
        gAssetExtras.table[i + EXTRA_SOURCE] = source;
        if (known) {
            gAssetExtras.table[i + EXTRA_PLACE] = (s32) data;
        } else {
            gAssetExtras.table[i + EXTRA_PLACE] = (s32) gAssetExtras.end;
            gAssetExtras.end += saveFileUnpack(bank, data, gAssetExtras.end, size);
        }
        gAssetExtras.count++;
    }
}

/* @implements main:0200E2B0 ds assetExtrasEnd
   sorted by number, and the memory cut to size */
void assetExtrasEnd(void *heap) {
    if (gAssetExtras.count == 0) {
        heapFree(gAssetExtras.table);
        gAssetExtras.table = NULL;
    } else {
        sortList(gAssetExtras.table, EXTRAS, 2);
        gAssetExtras.table = (s32 *) heapResize(gAssetExtras.table, gAssetExtras.end - (u8 *) gAssetExtras.table, heap);
        heapKeep(gAssetExtras.table);
    }
}

/* @implements main:0200E2F0 ds assetExtraGet */
void *assetExtraGet(s16 number) {
    if (gAssetExtras.count != 0) {
        s32 at = sortedFind(gAssetExtras.table, EXTRAS, number);
        if (at >= 0)
            return (void *) gAssetExtras.table[at + EXTRA_PLACE];
    }
    return NULL;
}

}
