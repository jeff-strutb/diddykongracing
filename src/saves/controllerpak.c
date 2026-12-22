/* controllerpak.c: the controller paks: getting at one, and its files read, written, listed,
 * copied and deleted. Names on a pak are in its own letters; the game's are plain text.
 */
#include "save.h"

#define COLOUR_LOAD 0xFF
#define ALL_CONTROLLERS 15
#define PAK_TRIES 5
#define MESSAGES_MOST 10
#define PAK_LETTERS 65
#define PAGE_BYTES 256
#define NAME_ROOM 18                    /* for one name in gPakNames */
#define EXT_ROOM 6
#define TV_PAL 0
#define LANGUAGE_JAPANESE 3

extern u8 gPakInitialized;              /* a bit for each pak found at the start */
extern u8 *gPakNames;                   /* the names pakListFiles gave out */
extern u8 gPakLetters[];                /* the pak's letters as plain text */

void memFree(void *data);
void *memAllocSafe(s32 size, u32 colour);
void *assetGet(s32 asset);
s32 joypadGetQueue(void);
s32 menuLanguage(void);
s32 osPfsIsPlug(OSMesgQueue *queue, u8 *plugged);
s32 osPfsInit(OSMesgQueue *queue, OSPfs *pfs, s32 channel);
s32 osPfsReadWriteFile(OSPfs *pfs, s32 file, u8 write, s32 offset, s32 size, u8 *data);
s32 osPfsFreeBlocks(OSPfs *pfs, s32 *bytesFree);
s32 osPfsChecker(OSPfs *pfs);
s32 osPfsReFormat(OSPfs *pfs, OSMesgQueue *queue, s32 channel);
s32 osPfsNumFiles(OSPfs *pfs, s32 *most, s32 *used);
s32 osPfsFileState(OSPfs *pfs, s32 file, OSPfsState *state);
s32 osPfsDeleteFile(OSPfs *pfs, u16 company, u32 game, u8 *name, u8 *extension);
s32 osPfsFindFile(OSPfs *pfs, u16 company, u32 game, u8 *name, u8 *extension, s32 *file);
s32 osPfsAllocateFile(OSPfs *pfs, u16 company, u32 game, u8 *name, u8 *extension, s32 size, s32 *file);
s32 rumbleFind(OSMesgQueue *queue, OSPfs *pfs, s32 channel);

s32 pakFinish(s32 controller);
s32 pakFindFile(s32 controller, char *name, char *extension, s32 *file);
s32 pakReadFile(s32 controller, s32 file, void *data, s32 size);
s32 pakWriteFile(s32 controller, s32 file, char *name, char *extension, void *data, s32 size);
char *pakToText(u8 *from, char *to, s32 length);
u8 *pakFromText(char *from, u8 *to, s32 length);
s32 pakFileType(s32 controller, s32 file);

/* @implements 0x800758DC us pakOpen
   WHAT IT DOES: gets a controller's pak ready; goes before everything done with it
   HOW: a rumble pak is told apart by starting it; takes waiting messages off the queue, then tries up to
   five times
   WAITS: for the pak
   entry: controller; exit: a PAK_ result */
s32 pakOpen(s32 controller) {
    OSMesg message;
    s32 result;
    s32 bytesFree;
    s32 i;

    if (gPakQueue->validCount == 0) {
        if (rumbleFind(gPakQueue, &gPaks[controller], controller) == 0) {
            return PAK_IS_RUMBLE;
        }
    }
    i = 0;
    while (gPakQueue->validCount != 0 && i < MESSAGES_MOST) {
        osRecvMesg(gPakQueue, &message, OS_MESG_NOBLOCK);
        i++;
    }
    for (i = 0; i < PAK_TRIES; i++) {
        result = osPfsFreeBlocks(&gPaks[controller], &bytesFree);
        if (result == PFS_ERR_INVALID) {
            result = osPfsInit(gPakQueue, &gPaks[controller], controller);
        }
        if (result == PFS_ERR_ID_FATAL) {
            if (rumbleFind(gPakQueue, &gPaks[controller], controller) == 0) {
                return PAK_IS_RUMBLE;
            }
        }
        if (result == PFS_ERR_NEW_PACK) {
            if (osPfsInit(gPakQueue, &gPaks[controller], controller) == PFS_ERR_ID_FATAL) {
                if (rumbleFind(gPakQueue, &gPaks[controller], controller) == 0) {
                    return PAK_IS_RUMBLE;
                }
            }
            return PAK_NOT_FOUND;
        }
        if (result == PFS_ERR_NOPACK || result == PFS_ERR_DEVICE) {
            return PAK_MISSING;
        }
        if (result == 6) {
            return PAK_ERROR;
        }
        if (result == PFS_ERR_ID_FATAL) {
            return PAK_BAD_ID;
        }
        if (result == PFS_ERR_INCONSISTENT) {
            return PAK_INCONSISTENT;
        }
        if (result == 0) {
            return PAK_OK;
        }
    }
    return PAK_MISSING;
}

/* @implements 0x80075AEC us pakFinish
   WHAT IT DOES: ends the work with a pak
   HOW: asks for the controllers' buttons again, which use the same queue
   WAITS: no
   entry: controller, not used; exit: 0 */
s32 pakFinish(s32 controller) {
    osContStartReadData(gPakQueue);
    return 0;
}

/* @draft 0x80075B18 us pakInit
   WHAT IT DOES: finds the paks when the game starts
   HOW: one that has no valid id is tried as a rumble pak
   WAITS: for the serial interface
   entry: nothing; exit: gPaks, gRumbles and their bits */
void pakInit(void) {
    s32 i;
    s32 result;
    u8 bit;
    u8 plugged;

    gPakQueue = (OSMesgQueue *) joypadGetQueue();
    gRumbleKinds = assetGet(19);
    gRumbleActive = gRumbleMotorOn = ALL_CONTROLLERS;
    gRumbleOn = TRUE;
    gRumbleScanTimer = 0;
    gRumbleReset = 1;
    gPakInitialized = gRumblePaks = 0;
    osPfsIsPlug(gPakQueue, &plugged);
    for (i = 0, bit = 1; i < CONTROLLERS; i++, bit <<= 1) {
        gRumbles[i].duty = gRumbles[i].strength = 0;
        gRumbles[i].time = -1;
        gRumbles[i].kind = -1;
        if (plugged & bit) {
            result = osPfsInit(gPakQueue, &gPaks[i], i);
            if (result == PFS_ERR_NEW_PACK) {
                result = osPfsInit(gPakQueue, &gPaks[i], i);
            }
            if (result == 0) {
                gPakInitialized |= bit;
            } else if (result == PFS_ERR_ID_FATAL) {
                if (rumbleFind(gPakQueue, &gPaks[i], i) == 0) {
                    gRumblePaks |= bit;
                }
            }
        }
    }
    osContStartReadData(gPakQueue);
}

/* @implements 0x80075CE0 us pakTest
   WHAT IT DOES: says what is in a controller
   HOW: opens and finishes; a rumble pak is noted for the rumble code
   WAITS: for the pak
   entry: controller; exit: a PAK_ result (unreached) */
s32 pakTest(s32 controller) {
    s32 result;

    result = pakOpen(controller);
    pakFinish(controller);
    if (result == PAK_IS_RUMBLE) {
        gRumblePaks |= 1 << controller;
    }
    return result;
}

/* @implements 0x80075D38 us pakRepair
   WHAT IT DOES: repairs a pak's tables
   HOW: libultra's checker. A pak that cannot be opened counts as repaired
   WAITS: for the pak
   entry: controller; exit: a PAK_ result */
s32 pakRepair(s32 controller) {
    s32 result;
    s32 error;

    error = pakOpen(controller);
    if (error == PAK_OK || error == PAK_INCONSISTENT) {
        error = osPfsChecker(&gPaks[controller]);
        if (error == 0) {
            result = PAK_OK;
        } else if (error == PFS_ERR_NEW_PACK) {
            result = PAK_NOT_FOUND;
        } else {
            result = PAK_INCONSISTENT;
        }
    } else {
        result = PAK_OK;
    }
    pakFinish(controller);
    return result;
}

/* @implements 0x80075DC4 us pakFormat
   WHAT IT DOES: makes a pak empty
   HOW: libultra's formatter. A pak that cannot be opened counts as done
   WAITS: for the pak
   entry: controller; exit: a PAK_ result */
s32 pakFormat(s32 controller) {
    s32 result;
    s32 error;

    error = pakOpen(controller);
    if (error == PAK_OK || error == PAK_INCONSISTENT || error == PAK_BAD_ID) {
        error = osPfsReFormat(&gPaks[controller], gPakQueue, controller);
        if (error == 0) {
            result = PAK_OK;
        } else if (error == PFS_ERR_NEW_PACK) {
            result = PAK_NOT_FOUND;
        } else {
            result = PAK_INCONSISTENT;
        }
    } else {
        result = PAK_OK;
    }
    pakFinish(controller);
    return result;
}

/* @implements 0x80075E60 us pakListFiles
   WHAT IT DOES: lists a pak's files
   HOW: the texts are in memory of its own, kept until pakFreeNames or the next list; this game's files
   are read to see what they are
   WAITS: for the pak
   entry: controller, how many at most, arrays of that length to fill; exit: a name of 0 where there is
   no file; a PAK_ result, mostly with the controller */
s32 pakListFiles(s32 controller, s32 most, char **names, char **extensions, s32 *sizes, u8 *types) {
    OSPfsState state;
    s32 result;
    s32 files;
    s32 bytes;
    s32 i;
    u32 gameCode;
    u8 *text;

    result = pakOpen(controller);
    if (result != PAK_OK) {
        pakFinish(controller);
        return PAK_RESULT(controller, result);
    }
    if (osPfsNumFiles(&gPaks[controller], &files, &bytes) != 0) {
        pakFinish(controller);
        return PAK_RESULT(controller, PAK_ERROR);
    }
    if (menuLanguage() == LANGUAGE_JAPANESE) {
        gameCode = GAME_CODE_JAPAN;
    } else if (osTvType == TV_PAL) {
        gameCode = GAME_CODE_EUROPE;
    } else {
        gameCode = GAME_CODE_USA;
    }
    if (most < files) {
        files = most;
    }
    if (gPakNames != NULL) {
        memFree(gPakNames);
    }
    bytes = files * (NAME_ROOM + EXT_ROOM);
    gPakNames = memAllocSafe(bytes, COLOUR_LOAD);
    bzero(gPakNames, bytes);
    for (i = 0, text = gPakNames; i < files; i++) {
        names[i] = (char *) text;
        text += NAME_ROOM;
        extensions[i] = (char *) text;
        text += EXT_ROOM;
        sizes[i] = 0;
        types[i] = 255;
    }
    while (i < most) {
        names[i] = extensions[i] = NULL;
        sizes[i] = 0;
        types[i] = 255;
        i++;
    }
    for (i = 0; i < files; i++) {
        result = osPfsFileState(&gPaks[controller], i, &state);
        if (result == PFS_ERR_INVALID) {
            names[i] = NULL;
            continue;
        }
        if (result != 0) {
            pakFinish(controller);
            return PAK_ERROR;
        }
        pakToText(state.game_name, names[i], PFS_NAME_LENGTH);
        pakToText(state.ext_name, extensions[i], PFS_EXT_LENGTH);
        sizes[i] = state.file_size;
        types[i] = PAK_FILE_OTHER;
        if (state.game_code == gameCode && state.company_code == COMPANY_CODE) {
            types[i] = pakFileType(controller, i);
        }
    }
    pakFinish(controller);
    return PAK_OK;
}

/* @implements 0x80076164 us pakFreeNames
   WHAT IT DOES: frees the texts of the last list
   HOW: gPakNames
   WAITS: no
   entry: gPakNames; exit: gPakNames 0 */
void pakFreeNames(void) {
    if (gPakNames != NULL) {
        memFree(gPakNames);
    }
    gPakNames = NULL;
}

/* @implements 0x80076194 us pakFreeSpace
   WHAT IT DOES: how much room a pak has
   HOW: a pak holds 16 files
   WAITS: for the pak
   entry: controller, where to put the bytes and the files, either may be 0; exit: those; a PAK_ result
   with the controller */
s32 pakFreeSpace(s32 controller, s32 *bytesFree, s32 *filesFree) {
    s32 result;
    s32 bytes;
    s32 files;
    s32 used;

    result = pakOpen(controller);
    if (result == PAK_OK) {
        if (bytesFree != NULL) {
            result = osPfsFreeBlocks(&gPaks[controller], &bytes);
            if (result != 0) {
                pakFinish(controller);
                return PAK_RESULT(controller, PAK_ERROR);
            }
            *bytesFree = bytes;
        }
        if (filesFree != NULL) {
            result = osPfsNumFiles(&gPaks[controller], &files, &used);
            if (result != 0) {
                pakFinish(controller);
                return PAK_RESULT(controller, PAK_ERROR);
            }
            if (used >= PFS_FILES) {
                *filesFree = 0;
            } else {
                *filesFree = PFS_FILES - used;
            }
        }
    } else {
        result |= controller << 30;
    }
    pakFinish(controller);
    return result;
}

/* @implements 0x800762C8 us pakDeleteFile
   WHAT IT DOES: deletes a file
   HOW: by the names its number has
   WAITS: for the pak
   entry: controller, file; exit: a PAK_ result with the controller */
s32 pakDeleteFile(s32 controller, s32 file) {
    OSPfsState state;
    s32 result;

    result = pakOpen(controller);
    if (result != PAK_OK) {
        pakFinish(controller);
        return PAK_RESULT(controller, result);
    }
    result = PAK_RESULT(controller, PAK_ERROR);
    if (osPfsFileState(&gPaks[controller], file, &state) == 0) {
        if (osPfsDeleteFile(&gPaks[controller], state.company_code, state.game_code, state.game_name,
                          state.ext_name) == 0) {
            result = PAK_OK;
        }
    }
    pakFinish(controller);
    return result;
}

/* @implements 0x80076388 us pakCopyFile
   WHAT IT DOES: copies a file to another controller's pak
   HOW: reads it whole, then writes it as a new file of the same names
   WAITS: for the paks
   entry: controller, file, the other controller; exit: a PAK_ result with the controller it is about */
s32 pakCopyFile(s32 controller, s32 file, s32 toController) {
    char name[20];
    char extension[8];
    OSPfsState state;
    s32 result;
    u8 *data;

    result = pakOpen(controller);
    if (result != PAK_OK) {
        pakFinish(controller);
        return PAK_RESULT(controller, result);
    }
    if (osPfsFileState(&gPaks[controller], file, &state) != 0) {
        pakFinish(controller);
        return PAK_RESULT(controller, PAK_ERROR);
    }
    data = memAllocSafe(state.file_size, COLOUR_LOAD);
    result = pakReadFile(controller, file, data, state.file_size);
    pakFinish(controller);
    if (result != PAK_OK) {
        memFree(data);
        return PAK_RESULT(controller, result);
    }
    pakToText(state.game_name, name, PFS_NAME_LENGTH);
    pakToText(state.ext_name, extension, PFS_EXT_LENGTH);
    result = pakWriteFile(toController, -1, name, extension, data, state.file_size);
    if (result != PAK_OK) {
        result |= toController << 30;
    }
    memFree(data);
    return result;
}

/* @implements 0x800764E8 us pakFindFile
   WHAT IT DOES: finds one of this game's files
   HOW: by both names; the game's code depends on the language and the television
   WAITS: for the pak
   entry: controller, name, extension; exit: the file's number; a PAK_ result */
s32 pakFindFile(s32 controller, char *name, char *extension, s32 *file) {
    u8 pakName[20];
    u8 pakExtension[8];
    u32 gameCode;
    s32 error;

    pakFromText(name, pakName, PFS_NAME_LENGTH);
    pakFromText(extension, pakExtension, PFS_EXT_LENGTH);
    if (menuLanguage() == LANGUAGE_JAPANESE) {
        gameCode = GAME_CODE_JAPAN;
    } else if (osTvType == TV_PAL) {
        gameCode = GAME_CODE_EUROPE;
    } else {
        gameCode = GAME_CODE_USA;
    }
    error = osPfsFindFile(&gPaks[controller], COMPANY_CODE, gameCode, pakName, pakExtension, file);
    if (error == 0) {
        return PAK_OK;
    }
    if (error == PFS_ERR_NOPACK || error == PFS_ERR_DEVICE) {
        return PAK_MISSING;
    }
    if (error == PFS_ERR_INCONSISTENT) {
        return PAK_INCONSISTENT;
    }
    if (error == PFS_ERR_ID_FATAL) {
        return PAK_BAD_ID;
    }
    if (error == PFS_ERR_INVALID) {
        return PAK_NOT_FOUND;
    }
    return PAK_ERROR;
}

/* @implements 0x80076610 us pakReadFile
   WHAT IT DOES: reads a file from its start
   HOW: libultra's call, its errors changed to the game's
   WAITS: for the pak
   entry: controller, file, where to, bytes; exit: the data; a PAK_ result */
s32 pakReadFile(s32 controller, s32 file, void *data, s32 size) {
    s32 error;

    error = osPfsReadWriteFile(&gPaks[controller], file, PFS_READ, 0, size, data);
    if (error == 0) {
        return PAK_OK;
    }
    if (error == PFS_ERR_NOPACK || error == PFS_ERR_DEVICE) {
        return PAK_MISSING;
    }
    if (error == PFS_ERR_INCONSISTENT) {
        return PAK_INCONSISTENT;
    }
    if (error == PFS_ERR_ID_FATAL) {
        return PAK_BAD_ID;
    }
    if (error == PFS_ERR_INVALID) {
        return PAK_NOT_FOUND;
    }
    return PAK_ERROR;
}

/* @implements 0x800766D4 us pakWriteFile
   WHAT IT DOES: writes a file, a new one or over an old one
   HOW: the size goes up to whole pages. A new file (-1) may take the place of one with the same names;
   an old one must have the number given
   WAITS: for the pak
   entry: controller, file or -1, name, extension, data, bytes; exit: a PAK_ result */
s32 pakWriteFile(s32 controller, s32 file, char *name, char *extension, void *data, s32 size) {
    u8 pakName[20];
    u8 pakExtension[8];
    s32 result;
    s32 found;
    s32 bytes;
    u32 gameCode;

    result = pakOpen(controller);
    if (result != PAK_OK) {
        pakFinish(controller);
        return result;
    }
    bytes = size;
    if (size & (PAGE_BYTES - 1)) {
        bytes = size - (size & (PAGE_BYTES - 1)) + PAGE_BYTES;
    }
    pakFromText(name, pakName, PFS_NAME_LENGTH);
    pakFromText(extension, pakExtension, PFS_EXT_LENGTH);
    if (menuLanguage() == LANGUAGE_JAPANESE) {
        gameCode = GAME_CODE_JAPAN;
    } else if (osTvType == TV_PAL) {
        gameCode = GAME_CODE_EUROPE;
    } else {
        gameCode = GAME_CODE_USA;
    }
    result = pakFindFile(controller, name, extension, &found);
    if (result == PAK_OK) {
        if (file != -1 && file != found) {
            result = PAK_ERROR;
        }
    } else if (result == PAK_NOT_FOUND) {
        if (file != -1) {
            result = PAK_ERROR;
        } else {
            result = osPfsAllocateFile(&gPaks[controller], COMPANY_CODE, gameCode, pakName, pakExtension, bytes,
                                  &found);
            if (result == 0) {
                result = PAK_OK;
            } else if (result == PFS_DATA_FULL || result == PFS_DIR_FULL) {
                result = PAK_FULL;
            } else {
                result = PAK_ERROR;
            }
        }
    }
    if (result == PAK_OK) {
        result = osPfsReadWriteFile(&gPaks[controller], found, PFS_WRITE, 0, bytes, data);
        if (result == 0) {
            result = PAK_OK;
        } else if (result == PFS_ERR_NOPACK || result == PFS_ERR_DEVICE) {
            result = PAK_MISSING;
        } else if (result == PFS_ERR_INCONSISTENT) {
            result = PAK_INCONSISTENT;
        } else if (result == PFS_ERR_ID_FATAL) {
            result = PAK_BAD_ID;
        } else {
            result = PAK_ERROR;
        }
    }
    pakFinish(controller);
    return result;
}

/* @implements 0x80076924 us pakFileSize
   WHAT IT DOES: the size of a file
   HOW: from its state
   WAITS: for the pak
   entry: controller, file; exit: bytes, 0 when it fails; a PAK_ result */
s32 pakFileSize(s32 controller, s32 file, s32 *size) {
    OSPfsState state;

    *size = 0;
    if (osPfsFileState(&gPaks[controller], file, &state) == 0) {
        *size = state.file_size;
        return PAK_OK;
    }
    return PAK_ERROR;
}

/* @implements 0x8007698C us pakToText
   WHAT IT DOES: makes plain text of a pak's letters
   HOW: gPakLetters; what is not in it becomes a dash; the rest is filled with 0
   WAITS: no
   entry: the letters, room for one byte more than length; exit: the text */
char *pakToText(u8 *from, char *to, s32 length) {
    char *text;

    text = to;
    while (*from != 0 && length != 0) {
        if (*from <= PAK_LETTERS) {
            *to = gPakLetters[(s32) *from];
            to++;
        } else {
            *to = '-';
            to++;
        }
        from++;
        length--;
    }
    while (length != 0) {
        *to = '\0';
        to++;
        length--;
    }
    *to = '\0';
    return text;
}

/* @implements 0x80076A38 us pakFromText
   WHAT IT DOES: makes a pak's letters of plain text
   HOW: looks each up in gPakLetters; one that is not there is left out; the rest is filled with 0
   WAITS: no
   entry: the text, room for one byte more than length; exit: the letters */
u8 *pakFromText(char *from, u8 *to, s32 length) {
    u8 *letters;
    s32 i;
    s32 letter;

    letters = to;
    while (*from != 0 && length != 0) {
        *to = 0;
        for (i = 0, letter = *from; i < PAK_LETTERS; i++) {
            if (letter == gPakLetters[i]) {
                *to = i;
                to++;
                break;
            }
        }
        from++;
        length--;
    }
    while (length != 0) {
        *to = 0;
        to++;
        length--;
    }
    *to = 0;
    return letters;
}

/* @implements 0x80076AF4 us pakFileType
   WHAT IT DOES: what one of this game's files holds
   HOW: by the first word of its first page
   WAITS: for the pak
   entry: controller, file; exit: a PAK_FILE_ number */
s32 pakFileType(s32 controller, s32 file) {
    s32 *data;
    s32 unused;
    s32 type;

    type = PAK_FILE_OTHER;
    data = memAllocSafe(PAGE_BYTES, COLOUR_LOAD);
    if (pakReadFile(controller, file, data, PAGE_BYTES) == PAK_OK) {
        switch (*data) {
            case FILE_GAME:
                type = PAK_FILE_GAME;
                break;
            case FILE_TIMES:
                type = PAK_FILE_TIMES;
                break;
            case FILE_GHOSTS:
                type = PAK_FILE_GHOSTS;
                break;
        }
    }
    memFree(data);
    return type;
}
