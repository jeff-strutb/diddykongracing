/* controllerpak.c: the controller paks: getting at one, and its files read, written, listed,
 * copied and deleted. Names on a pak are in its own letters; the game's are plain text.
 */
#include "save.h"
#include "assets.h"

#define COLOUR_LOAD 0xFF
#define ALL_CONTROLLERS 15
#define PAK_LETTERS 65
#define PAGE_BYTES 256
#define NAME_ROOM 18                    /* for one name in gPakNames */
#define EXT_ROOM 6
#define LANGUAGE_JAPANESE 3

extern u8 *gPakNames;                   /* the names pakListFiles gave out */
extern u8 gPakLetters[PAK_LETTERS + 1]; /* the pak's letters as plain text; the last, @, is never written */

/* what the machine says of a pak, as the menus know it */
static s32 pakResult(s32 error) {
    switch (error) {
        case 0:
            return PAK_OK;
        case MACHINE_PAK_NONE:
            return PAK_MISSING;
        case MACHINE_PAK_DAMAGED:
            return PAK_INCONSISTENT;
        case MACHINE_PAK_NO_ID:
            return PAK_BAD_ID;
        case MACHINE_PAK_INVALID:
            return PAK_NOT_FOUND;
        case MACHINE_PAK_NO_PAGES:
        case MACHINE_PAK_NO_NOTES:
            return PAK_FULL;
        default:
            return PAK_ERROR;
    }
}

/* the game's code in its files on a pak: another in Japanese */
static u32 pakGameCode(void) {
    return menuLanguage() == LANGUAGE_JAPANESE ? GAME_CODE_JAPAN : GAME_CODE_USA;
}

/* the codes and names by which a file of the game is known */
static PakFile pakNamed(char *name, char *extension, s32 size) {
    u8 pakName[PAK_NAME_LENGTH + 1];
    u8 pakExtension[PAK_EXT_LENGTH + 1];
    PakFile file;

    pakFromText(name, pakName, PAK_NAME_LENGTH);
    pakFromText(extension, pakExtension, PAK_EXT_LENGTH);
    file.file_size = size;
    file.game_code = pakGameCode();
    file.company_code = COMPANY_CODE;
    memcpy(file.game_name, pakName, PAK_NAME_LENGTH);
    memcpy(file.ext_name, pakExtension, PAK_EXT_LENGTH);
    return file;
}

/* @implements 0x800758DC us pakOpen
   WHAT IT DOES: gets a controller's pak ready; goes before everything done with it
   HOW: looks anew at what is there
   WAITS: no
   entry: controller; exit: a PAK_ result */
s32 pakOpen(s32 controller) {
    return pakResult(MachinePakOpen(controller));
}

/* @implements 0x80075B18 us pakInit
   WHAT IT DOES: sets the rumble up when the game starts
   HOW: every controller has a rumble pak and a controller pak; the paks are looked at when a menu asks
   WAITS: no
   entry: nothing; exit: gRumbles and their bits */
void pakInit(void) {
    s32 i;

    gRumbleKinds = assetGet(ASSET_RUMBLES);
    gRumbleActive = gRumbleMotorOn = ALL_CONTROLLERS;
    gRumbleOn = TRUE;
    gRumbleScanTimer = 0;
    gRumbleReset = tickCount(1);
    gRumblePaks = 0;
    for (i = 0; i < CONTROLLERS; i++) {
        gRumbles[i].duty = gRumbles[i].strength = 0;
        gRumbles[i].time = -1;
        gRumbles[i].kind = -1;
        if (MachineRumblePresent(i)) {
            gRumblePaks |= 1 << i;
        }
    }
}

/* @implements 0x80075D38 us pakRepair
   WHAT IT DOES: repairs a pak's tables
   HOW: the files that are whole stay. A pak that cannot be opened counts as repaired
   WAITS: no
   entry: controller; exit: a PAK_ result */
s32 pakRepair(s32 controller) {
    s32 result;

    result = pakOpen(controller);
    if ((result == PAK_OK || result == PAK_INCONSISTENT) && MachinePakRepair(controller) != 0) {
        return PAK_INCONSISTENT;
    }
    return PAK_OK;
}

/* @implements 0x80075DC4 us pakFormat
   WHAT IT DOES: makes a pak empty
   HOW: all that is on it goes. A pak that cannot be opened counts as done
   WAITS: no
   entry: controller; exit: a PAK_ result */
s32 pakFormat(s32 controller) {
    s32 result;

    result = pakOpen(controller);
    if ((result == PAK_OK || result == PAK_INCONSISTENT || result == PAK_BAD_ID)
        && MachinePakFormat(controller) != 0) {
        return PAK_INCONSISTENT;
    }
    return PAK_OK;
}

/* @implements 0x80075E60 us pakListFiles
   WHAT IT DOES: lists a pak's files
   HOW: the texts are in memory of its own, kept until pakFreeNames or the next list; this game's files
   are read to see what they are
   WAITS: no
   entry: controller, how many at most, arrays of that length to fill; exit: a name of 0 where there is
   no file; a PAK_ result, mostly with the controller */
s32 pakListFiles(s32 controller, s32 most, char **names, char **extensions, s32 *sizes, u8 *types) {
    PakFile state;
    s32 result;
    s32 files;
    s32 bytes;
    s32 i;
    u8 *text;

    result = pakOpen(controller);
    if (result != PAK_OK) {
        return PAK_RESULT(controller, result);
    }
    if (MachinePakNotes(controller, &files, &bytes) != 0) {
        return PAK_RESULT(controller, PAK_ERROR);
    }
    if (most < files) {
        files = most;
    }
    if (gPakNames != NULL) {
        memFree(gPakNames);
    }
    bytes = files * (NAME_ROOM + EXT_ROOM);
    gPakNames = memAllocSafe(bytes, COLOUR_LOAD);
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
        result = MachinePakState(controller, i, &state);
        if (result == MACHINE_PAK_INVALID) {
            names[i] = NULL;
            continue;
        }
        if (result != 0) {
            return PAK_ERROR;
        }
        pakToText(state.game_name, names[i], PAK_NAME_LENGTH);
        pakToText(state.ext_name, extensions[i], PAK_EXT_LENGTH);
        sizes[i] = state.file_size;
        types[i] = PAK_FILE_OTHER;
        if (state.game_code == pakGameCode() && state.company_code == COMPANY_CODE) {
            types[i] = pakFileType(controller, i);
        }
    }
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
   WAITS: no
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
            result = MachinePakSpace(controller, &bytes);
            if (result != 0) {
                return PAK_RESULT(controller, PAK_ERROR);
            }
            *bytesFree = bytes;
        }
        if (filesFree != NULL) {
            result = MachinePakNotes(controller, &files, &used);
            if (result != 0) {
                return PAK_RESULT(controller, PAK_ERROR);
            }
            if (used >= PAK_FILES) {
                *filesFree = 0;
            } else {
                *filesFree = PAK_FILES - used;
            }
        }
    } else {
        result |= controller << 30;
    }
    return result;
}

/* @implements 0x800762C8 us pakDeleteFile
   WHAT IT DOES: deletes a file
   HOW: by the names its number has
   WAITS: no
   entry: controller, file; exit: a PAK_ result with the controller */
s32 pakDeleteFile(s32 controller, s32 file) {
    PakFile state;
    s32 result;

    result = pakOpen(controller);
    if (result != PAK_OK) {
        return PAK_RESULT(controller, result);
    }
    result = PAK_RESULT(controller, PAK_ERROR);
    if (MachinePakState(controller, file, &state) == 0) {
        if (MachinePakErase(controller, &state) == 0) {
            result = PAK_OK;
        }
    }
    return result;
}

/* @implements 0x80076388 us pakCopyFile
   WHAT IT DOES: copies a file to another controller's pak
   HOW: reads it whole, then writes it as a new file of the same names
   WAITS: no
   entry: controller, file, the other controller; exit: a PAK_ result with the controller it is about */
s32 pakCopyFile(s32 controller, s32 file, s32 toController) {
    char name[20];
    char extension[8];
    PakFile state;
    s32 result;
    u8 *data;

    result = pakOpen(controller);
    if (result != PAK_OK) {
        return PAK_RESULT(controller, result);
    }
    if (MachinePakState(controller, file, &state) != 0) {
        return PAK_RESULT(controller, PAK_ERROR);
    }
    data = memAllocSafe(state.file_size, COLOUR_LOAD);
    result = pakReadFile(controller, file, data, state.file_size);
    if (result != PAK_OK) {
        memFree(data);
        return PAK_RESULT(controller, result);
    }
    pakToText(state.game_name, name, PAK_NAME_LENGTH);
    pakToText(state.ext_name, extension, PAK_EXT_LENGTH);
    result = pakWriteFile(toController, -1, name, extension, data, state.file_size);
    if (result != PAK_OK) {
        result |= toController << 30;
    }
    memFree(data);
    return result;
}

/* @implements 0x800764E8 us pakFindFile
   WHAT IT DOES: finds one of this game's files
   HOW: by both names; the game's code depends on the language
   WAITS: no
   entry: controller, name, extension; exit: the file's number; a PAK_ result */
s32 pakFindFile(s32 controller, char *name, char *extension, s32 *file) {
    PakFile named = pakNamed(name, extension, 0);

    return pakResult(MachinePakFind(controller, &named, file));
}

/* @implements 0x80076610 us pakReadFile
   WHAT IT DOES: reads a file from its start
   HOW: the machine's errors changed to the game's
   WAITS: no
   entry: controller, file, where to, bytes; exit: the data; a PAK_ result */
s32 pakReadFile(s32 controller, s32 file, void *data, s32 size) {
    return pakResult(MachinePakRead(controller, file, 0, size, data));
}

/* @implements 0x800766D4 us pakWriteFile
   WHAT IT DOES: writes a file, a new one or over an old one
   HOW: the size goes up to whole pages. A new file (-1) may take the place of one with the same names;
   an old one must have the number given
   WAITS: no
   entry: controller, file or -1, name, extension, data, bytes; exit: a PAK_ result */
s32 pakWriteFile(s32 controller, s32 file, char *name, char *extension, void *data, s32 size) {
    PakFile named = pakNamed(name, extension, (size + PAGE_BYTES - 1) & ~(PAGE_BYTES - 1));
    s32 result;
    s32 found;

    result = pakOpen(controller);
    if (result != PAK_OK) {
        return result;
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
            result = pakResult(MachinePakMake(controller, &named, &found));
            if (result != PAK_OK && result != PAK_FULL) {
                result = PAK_ERROR;
            }
        }
    }
    if (result == PAK_OK) {
        result = pakResult(MachinePakWrite(controller, found, 0, size, data));
        if (result == PAK_NOT_FOUND) {
            result = PAK_ERROR;
        }
    }
    return result;
}

/* @implements 0x80076924 us pakFileSize
   WHAT IT DOES: the size of a file
   HOW: from its state
   WAITS: no
   entry: controller, file; exit: bytes, 0 when it fails; a PAK_ result */
s32 pakFileSize(s32 controller, s32 file, s32 *size) {
    PakFile state;

    *size = 0;
    if (MachinePakState(controller, file, &state) == 0) {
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
            *to = gPakLetters[*from];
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
   WAITS: no
   entry: controller, file; exit: a PAK_FILE_ number */
s32 pakFileType(s32 controller, s32 file) {
    u8 *data;
    s32 type;

    type = PAK_FILE_OTHER;
    data = memAllocSafe(PAGE_BYTES, COLOUR_LOAD);
    if (pakReadFile(controller, file, data, PAGE_BYTES) == PAK_OK) {
        switch (savedGet32(data)) {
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
