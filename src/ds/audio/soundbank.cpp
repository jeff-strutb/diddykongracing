/* soundbank.cpp: loads the sounds of a level into a heap of their own. The heap is built twice: first to learn its size,
   then in a block of just that size. Of the bank of instruments only those are kept that the level's effects use, and
   the sequences are changed to their new numbers. For a saved state, the words of the heap that hold addresses are
   found by comparing the two. */
#include "ds.h"
#include "nitro.h"
#include "sound.h"

extern "C" {

#define SOUND_TAG 0x11

typedef struct {
    s32 pass;                       /* 000: 0 marks the instruments, 1 writes their new numbers */
    u16 programs[0x200];            /* 004 */
    s32 visitedCount;               /* 404 */
    u16 visited[0x200];             /* 408: the places in the data that were gone through */
} SeqScan;

typedef struct {
    u8 f00[8];                      /* 00 */
    u32 fileSize;                   /* 08 */
    u16 headerSize;                 /* 0C */
    u8 f0E[6];                      /* 0E */
    u32 dataSize;                   /* 14 */
    u8 f18[0x20];                   /* 18 */
    u32 count;                      /* 38 */
    u32 instruments[1];             /* 3C: the place << 8 | the kind */
} BankFile;

typedef struct {
    u8 f00[0x18];                   /* 00 */
    u32 dataOffset;                 /* 18 */
    u32 count;                      /* 1C */
} SeqArcFile;

typedef struct { u32 offset; } SeqArcEntry;
typedef struct { u32 file; } SoundFileInfo;

extern u8 gInNetGame;                                   /* states of the game can be saved */

void netTransferSend(const void *data, u32 size, s32 kind);
BOOL assetListLacks(void *list, s32 id, s32 kind);
void *fileLoad(s32 file, s32 *size);
s32 readVarNumber(const u8 *data, u32 *value);          /* a number of 7 bits a byte; returns its length */
void *heapAllocFull(u32 size, s32 align, s32 tag, s32 end);
void *heapAllocLargest(u32 *size, s32 align, u32 reserve, s32 tag, s32 end);
void heapKeep(void *memory);
void heapLetGo(void *memory);
void arrayFree(void *memory);

void soundLoadFiles(NNSSndHeapHandle heap, const s16 *music, s32 musicCount, s32 seqArc, s32 bank, const s16 *sounds,
    u32 soundCount);
void soundSaveFindAddresses(SoundSave *save, u8 *memory, u32 size, BOOL second);
void soundSaveMoveAddresses(Sound *sound, SoundSave *save);
void soundLoadBankFor(NNSSndHeapHandle heap, s32 bank, s32 seqArc, const s16 *sounds, u32 soundCount);
void soundWriteNumber(u8 *out, u32 value, s32 length);
BOOL soundScanSeq(u8 *data, s32 at, SeqScan *scan);
void soundOnDisposeBank(void *memory, u32 size, u32 arc, u32 file);

/* @implements main:0201C390 ds soundFreeLevel */
void soundFreeLevel(void)
{
    if (gSoundWork.sound.mic != NULL) {
        heapFree(gSoundWork.sound.mic);
        gSoundWork.sound.mic = NULL;
    }
    if (gSoundWork.sound.heapMemory != NULL) {
        NNS_SndHeapDestroy(gSoundWork.sound.heap);
        heapLetGo(gSoundWork.sound.heapMemory);
        heapFree(gSoundWork.sound.heapMemory);
        gSoundWork.sound.heapMemory = NULL;
        soundForgetMusic();
    }
}

/* @implements main:0201C3D8 ds soundGetVolumeOfStep
   five steps to 127 */
u8 soundGetVolumeOfStep(s32 step)
{
    return (step * 0x19666 + 0x800) >> 12;
}

/* @implements main:0201C3F0 ds soundLoadLevel
   the file is the level's list of what it uses; the numbers of the effects are its second part */
void soundLoadLevel(s32 file, const s16 *music, s32 musicCount, s32 seqArc, s32 bank, void *wanted)
{
    u32 size;
    s16 *list = (s16 *) fileLoad(file, NULL);
    s16 *sounds = NULL;
    s16 *at = &list[list[0] + 1];
    s32 count = *at;
    s32 used;
    u8 *first;
    u8 *memory;

    if (count != 0) {
        sounds = (s16 *) heapAlloc(count * sizeof(s16), SOUND_TAG);
    }
    used = 0;
    for (s32 i = 0; i < count; i++) {
        if (wanted == NULL || assetListLacks(wanted, at[1], 1)) {
            sounds[used++] = at[1];
        }
        at++;
    }

    first = (u8 *) heapAllocLargest(&size, 0x20, 0x400, SOUND_TAG, gSoundWork.heapEnd);
    gSoundWork.sound.heapMemory = first;
    gSoundWork.sound.heap = NNS_SndHeapCreate(first, size);
    soundLoadFiles(gSoundWork.sound.heap, music, musicCount, seqArc, bank, sounds, used);
    size -= NNS_SndHeapGetFreeSize(gSoundWork.sound.heap);
    if (gInNetGame) {
        gSoundWork.sound.save = (SoundSave *) heapAlloc(sizeof(SoundSave), SOUND_TAG);
        soundSaveFindAddresses(gSoundWork.sound.save, first, size, FALSE);
    }
    NNS_SndHeapDestroy(gSoundWork.sound.heap);
    heapFree(gSoundWork.sound.heapMemory);

    memory = (u8 *) heapAllocFull(size + 0x20, 0x20, SOUND_TAG, gSoundWork.heapEnd);
    gSoundWork.sound.heapMemory = memory;
    gSoundWork.sound.heapSize = size;
    heapKeep(memory);
    if (memory == first) {
        memory += 0x20;                                 /* so that every address differs */
    }
    gSoundWork.sound.heap = NNS_SndHeapCreate(memory, size);
    gSoundWork.sound.loadedCount = 0;
    soundLoadFiles(gSoundWork.sound.heap, music, musicCount, seqArc, bank, sounds, used);
    if (gInNetGame) {
        soundSaveFindAddresses(gSoundWork.sound.save, memory, size, TRUE);
    }
    heapFree(list);
    if (sounds != NULL) {
        heapFree(sounds);
    }
    if (gInNetGame) {
        soundUsableStore(gSoundWork.sound.save->usable);
    }
}

/* @implements main:0201C570 ds soundLoadFiles */
void soundLoadFiles(NNSSndHeapHandle heap, const s16 *music, s32 musicCount, s32 seqArc, s32 bank, const s16 *sounds,
    u32 soundCount)
{
    NNS_SndArcInit(&gSoundWork.sound.arc, "sound_data.sdat", gSoundWork.sound.heap, FALSE);
    if (musicCount > 0) {
        for (s32 i = 0; i < musicCount; i++) {
            if (i == 0) {
                NNS_SndArcLoadSeq(*music, heap);
            } else {
                NNSi_SndArcLoadSeq(*music, 1, heap, TRUE, NULL);
            }
            gSound.loaded[gSoundWork.sound.loadedCount++] = *music;
            music++;
        }
    }
    if (seqArc != -1) {
        NNS_SndArcLoadSeqArc(seqArc, heap);
        soundLoadBankFor(heap, bank, seqArc, sounds, soundCount);
        gSoundWork.sound.seqArc = seqArc;
        gSoundWork.sound.bank = bank;
    }
}

/* @implements main:0201C61C ds soundSetHeapEnd */
void soundSetHeapEnd(s32 end)
{
    gSoundWork.heapEnd = end;
}

/* @implements main:0201C628 ds soundStateLoaded
   two parts of a saved state are the sounds': 4 the block with the addresses, 5 the heap. What plays now goes on */
void soundStateLoaded(s32 kind, u32 size, void *data)
{
    switch (kind) {
    case 4: {
        SoundSeq seqs[16];
        SoundWave waves[16];
        NNSSndHandle music = gSoundWork.sound.music;
        SoundSave *save = (SoundSave *) data;

        MIi_CpuCopy16(gSoundWork.sound.seqs, seqs, sizeof seqs);
        MIi_CpuCopy16(gSoundWork.sound.waves, waves, sizeof waves);
        gSoundWork.sound = save->sound;
        gSoundWork.sound.save = save;
        gSoundWork.sound.music = music;
        MIi_CpuCopy16(seqs, gSoundWork.sound.seqs, sizeof seqs);
        MIi_CpuCopy16(waves, gSoundWork.sound.waves, sizeof waves);
        NNS_SndArcSetCurrent(&gSoundWork.sound.arc);
        break;
    }
    case 5:
        heapKeep(data);
        gSoundWork.sound.heapMemory = (u8 *) data;
        soundSaveMoveAddresses(&gSoundWork.sound, gSoundWork.sound.save);
        NNS_SndPlayerSetPlayableSeqCount(0, 1);
        NNS_SndPlayerSetPlayableSeqCount(1, 16);
        soundUsableLoad(gSoundWork.sound.save->usable);
        heapFree(gSoundWork.sound.save);
        gSoundWork.sound.save = NULL;
        break;
    }
}

/* @implements main:0201C798 ds soundStateGetBuffer */
void *soundStateGetBuffer(s32 kind, u32 size)
{
    switch (kind) {
    case 4:
        return gSoundWork.sound.save = (SoundSave *) heapAlloc(sizeof(SoundSave), SOUND_TAG);
    case 5:
        gSoundWork.sound.heapMemory = (u8 *) heapAllocFull(size, 0x20, SOUND_TAG, gSoundWork.heapEnd);
        gSoundWork.sound.heap = NNS_SndHeapCreate(gSoundWork.sound.heapMemory, gSoundWork.sound.heapSize);
        return gSoundWork.sound.heapMemory;
    }
    return NULL;
}

/* @implements main:0201C7E4 ds soundStateSave */
void soundStateSave(s32 kind)
{
    switch (kind) {
    case 4:
        gSoundWork.sound.save->sound = gSoundWork.sound;
        netTransferSend(gSoundWork.sound.save, sizeof(SoundSave), kind);
        break;
    case 5:
        heapFree(gSoundWork.sound.save);
        gSoundWork.sound.save = NULL;
        netTransferSend(gSoundWork.sound.heap, gSoundWork.sound.heapSize, kind);
        break;
    }
}

/* the address behind a piece of memory */
static inline s32 addressBehind(u8 *memory, u32 size)
{
    memory += size;
    return (s32) memory;
}

/* @draft main:0201C8E4 ds soundSaveFindAddresses
   first lists the words that could be addresses in the heap, then keeps those that moved along with it */
void soundSaveFindAddresses(SoundSave *save, u8 *memory, u32 size, BOOL second)
{
    s32 *words = (s32 *) memory;
    SoundAddress *addresses;

    if (!second) {
        addresses = (SoundAddress *) __cxa_vec_new(2000, sizeof(SoundAddress), 0, NULL, NULL);
        gSoundWork.addresses = addresses;
        save->count = 0;
        save->base = memory;
        for (u32 i = 0; i < size >> 2; i++) {
            s32 word = words[i];

            if (word >= (s32) memory && word < addressBehind(memory, size)) {
                SoundAddress *address = &addresses[save->count++];

                address->index = i;
                address->value = word;
            }
        }
    } else {
        s32 moved = memory - save->base;
        s32 count = save->count;

        save->count = 0;
        save->base = memory;
        if (count > 0) {
            s32 i = 0;

            addresses = gSoundWork.addresses;
            do {
                if (moved == words[addresses[i].index] - addresses[i].value) {
                    save->words[save->count++] = addresses[i].index;
                }
                i++;
            } while (i < count);
        }
        arrayFree(gSoundWork.addresses);
        gSoundWork.addresses = NULL;
    }
}

/* @implements main:0201C998 ds soundSaveMoveAddresses
   to where the heap is now */
void soundSaveMoveAddresses(Sound *sound, SoundSave *save)
{
    s32 moved = sound->heapMemory - save->base;
    s32 *words;

    if (sound->arc.fat != NULL) {
        sound->arc.fat = (u8 *) sound->arc.fat + moved;
    }
    if (sound->arc.info != NULL) {
        sound->arc.info = (u8 *) sound->arc.info + moved;
    }
    if (sound->arc.symbol != NULL) {
        sound->arc.symbol = (u8 *) sound->arc.symbol + moved;
    }
    words = (s32 *) sound->heapMemory;
    for (s32 i = 0; i < save->count; i++) {
        words[save->words[i]] += moved;
    }
}

/* how a bank names an instrument: its place, already shifted by 8, and its kind */
static inline u32 bankEntry(u32 place, u32 kind)
{
    place |= kind;
    return place;
}

/* @implements main:0201CA00 ds soundLoadBankFor
   a bank with only the instruments these sounds use. Of a set of drums or a split instrument only the head is copied,
   and the size is rounded with the wrong mask, mistakes of the game that do not show with its own data */
void soundLoadBankFor(NNSSndHeapHandle heap, s32 bank, s32 seqArc, const s16 *sounds, u32 soundCount)
{
    SeqScan scan;
    u32 kept = 0;
    SeqArcFile *file =
        (SeqArcFile *) NNS_SndArcGetFileAddress(((const SoundFileInfo *) NNS_SndArcGetSeqArcInfo(seqArc))->file);
    u32 dataOffset = file->dataOffset;
    u32 lowest = 0x7FFFFFFF;

    for (u32 i = 0; i < file->count; i++) {
        const SeqArcEntry *entry = (const SeqArcEntry *) NNSi_SndSeqArcGetSeqInfo(file, i);

        if (lowest > entry->offset) {
            lowest = entry->offset;
        }
    }

    scan.pass = 0;
    scan.visitedCount = 0;
    MIi_CpuClearFast(0, scan.programs, sizeof scan.programs);
    soundUsableClear();
    for (u32 i = 0; i < soundCount; i++) {
        const SeqArcEntry *entry;

        soundUsableAdd(sounds[i]);
        entry = (const SeqArcEntry *) NNSi_SndSeqArcGetSeqInfo(file, sounds[i]);
        soundScanSeq((u8 *) file + dataOffset, entry->offset - lowest, &scan);
    }
    for (s32 i = 0; i < 0x200; i++) {
        if (scan.programs[i] == 0) {
            scan.programs[i] = 0xFFFF;
        } else {
            scan.programs[i] = kept++;
        }
    }
    scan.pass = 1;
    scan.visitedCount = 0;
    for (u32 i = 0; i < soundCount; i++) {
        const SeqArcEntry *entry = (const SeqArcEntry *) NNSi_SndSeqArcGetSeqInfo(file, *sounds);

        soundScanSeq((u8 *) file + dataOffset, entry->offset - lowest, &scan);
        sounds++;
    }

    const SoundFileInfo *info = (const SoundFileInfo *) NNS_SndArcGetBankInfo(bank);
    u32 size = (NNS_SndArcGetFileSize(info->file) + 0xBF) & ~0x20;
    BankFile *old = (BankFile *) heapAllocAligned(size, 0x20, SOUND_TAG);
    BankFile *cut = (BankFile *) heapAlloc(size, SOUND_TAG);
    NNS_SndArcReadFile(info->file, old, size, 0);
    DC_StoreRange(old, size);
    u32 at = 0;
    MI_CpuCopy8(old, cut, 0x3C);
    at += 0x3C;
    if (kept > old->count) {
        kept = old->count;
    }
    cut->count = kept;
    at += kept * 4;
    u32 out = 0;
    for (u32 i = 0; i < old->count; i++) {
        if (scan.programs[i] != 0xFFFF) {
            u32 place = at << 8;
            u32 instrument = old->instruments[i];

            cut->instruments[out] = bankEntry(place, instrument & 0xFF);

            u32 kind = instrument & 0xFF;
            s32 length = 10;
            u32 from = instrument >> 8;

            if (kind == 0x11) {
                length = 8;
            } else if (kind == 0x10) {
                length = 2;
            }
            MI_CpuCopy8((u8 *) old + from, (u8 *) cut + at, length);
            at += length;
            out++;
        }
    }
    cut->fileSize = at;
    cut->dataSize = at - cut->headerSize;

    void *memory = NNS_SndHeapAlloc(heap, at + 0x20, soundOnDisposeBank, (u32) NNS_SndArcGetCurrent(), info->file);
    MI_CpuCopy8(cut, memory, at);
    NNS_SndArcSetFileAddress(info->file, memory);
    DC_StoreAll();
    DC_WaitWriteBufferEmpty();
    NNSi_SndArcLoadBank(bank, 0xFD, heap, TRUE, NULL);
    heapFree(cut);
    heapFree(old);
}

/* @implements main:0201CC58 ds soundWriteNumber
   seven bits a byte, in just so many bytes */
void soundWriteNumber(u8 *out, u32 value, s32 length)
{
    u8 bytes[5];
    s32 i;

    for (i = 0; i < sizeof bytes; i++) {
        bytes[i] = 0;
    }
    i--;
    for (;;) {
        u32 rest = value >> 7;

        bytes[i] |= value & 0x7F;
        if (value < 0x80) {
            break;
        }
        if (rest > 0x7F) {
            bytes[--i] = 0x80;
        } else {
            bytes[--i] = rest | 0x80;
            break;
        }
        value = rest;
    }
    while (i > 0) {
        bytes[--i] = 0x80;
    }
    for (s32 k = sizeof bytes - length; k < sizeof bytes; k++) {
        *out++ = bytes[k];
    }
}

static inline u32 seqReadPlace(const u8 *from)
{
    return from[0] | from[1] << 8 | from[2] << 16;
}

/* @implements main:0201CCDC ds soundScanSeq
   goes through the commands of a sequence from one place on, and through the tracks and parts it starts; TRUE when it
   came to the end of the track */
BOOL soundScanSeq(u8 *data, s32 at, SeqScan *scan)
{
    for (s32 i = 0; i < scan->visitedCount; i++) {
        if (at == scan->visited[i]) {
            return FALSE;
        }
    }
    scan->visited[scan->visitedCount++] = at;
    for (;;) {
        u8 command = data[at++];

        if (command >= 0xC && command <= 0x7F) {        /* a note: its force and its length */
            at++;
            at += readVarNumber(&data[at], NULL);
            continue;
        }
        switch (command) {
        case 0x81: {                                    /* the instrument */
            u32 program;
            s32 length = readVarNumber(&data[at], &program);

            if (scan->pass == 0) {
                scan->programs[program] = 1;
            }
            if (scan->pass == 1) {
                soundWriteNumber(&data[at], scan->programs[program], length);
            }
            at += length;
            break;
        }
        case 0x80:                                      /* wait */
            at += readVarNumber(&data[at], NULL);
            break;
        case 0xC0: case 0xC1: case 0xC7: case 0xC8: case 0xCA: case 0xCB: case 0xCC:
        case 0xCE: case 0xCF: case 0xD0: case 0xD1: case 0xD2: case 0xD3: case 0xD4:
            at++;
            break;
        case 0xE1:
            at += 2;
            break;
        case 0xE3:
        case 0xFE:
            at += 2;
            break;
        case 0x94:                                      /* jump */
            return soundScanSeq(data, seqReadPlace(&data[at]), scan);
        case 0x95:                                      /* call */
            if (soundScanSeq(data, seqReadPlace(&data[at]), scan)) {
                return TRUE;
            }
            at += 3;
            break;
        case 0x93:                                      /* start a track; its number comes first */
            at++;
            soundScanSeq(data, seqReadPlace(&data[at]), scan);
            at += 3;
            break;
        case 0xFC:
            break;
        case 0xFD:                                      /* return */
            return FALSE;
        case 0xFF:                                      /* the end */
            return TRUE;
        }
    }
}

/* @implements main:0201CE80 ds soundOnDisposeBank */
void soundOnDisposeBank(void *memory, u32 size, u32 arc, u32 file)
{
    if (arc != 0) {
        u32 interrupts = OS_DisableInterrupts();
        NNSSndArc *current = NNS_SndArcSetCurrent((NNSSndArc *) arc);

        if (memory == NNS_SndArcGetFileAddress(file)) {
            NNS_SndArcSetFileAddress(file, NULL);
        }
        NNS_SndArcSetCurrent(current);
        OS_RestoreInterrupts(interrupts);
        SND_InvalidateBankData(memory, (u8 *) memory + size);
        SND_DestroyBank(memory);
    }
}

/* @implements main:0201CECC ds soundIsUsable */
BOOL soundIsUsable(s32 sound)
{
    return (gSoundUsable[sound >> 5] & (1 << (sound & 31))) ? TRUE : FALSE;
}

/* @implements main:0201CEEC ds soundUsableStore */
void soundUsableStore(u32 *to)
{
    MIi_CpuCopyFast(gSoundUsable, to, sizeof gSoundUsable);
}

/* @implements main:0201CF00 ds soundUsableLoad */
void soundUsableLoad(const u32 *from)
{
    MIi_CpuCopyFast(from, gSoundUsable, sizeof gSoundUsable);
}

/* @implements main:0201CF10 ds soundUsableAdd */
void soundUsableAdd(s32 sound)
{
    gSoundUsable[sound >> 5] |= 1 << (sound & 31);
}

/* @implements main:0201CF34 ds soundUsableClear */
void soundUsableClear(void)
{
    for (s32 i = 0; i < 16; i++) {
        gSoundUsable[i] = 0;
    }
}

}
