/* racerFiles.cpp: which files a race needs for its racers: the lists that are loaded before it begins. */
#include "ds.h"

extern "C" {

/* what is wanted of a racer */
#define RACER_LOADED 1                          /* anything at all */
#define RACER_CLOSE 2                           /* seen from near: the player's */
#define RACER_CAR 4                             /* its model with its pictures */

#define FILE_MODEL 0
#define FILE_SOUND 1

typedef struct { s32 cry[3]; s32 cheer[3]; } CharacterVoices;
typedef struct { u16 files[5]; } CharacterFiles;

/* the skies of the tracks, as they are described with the backdrop */
typedef struct { u8 flags; u8 pad01; s16 model, picture, moves; u8 pad08[8]; } BackdropPart;
typedef struct { u16 id; s16 file; BackdropPart parts[4]; } Backdrop;

extern const CharacterFiles characterFiles[13];

void assetListAdd(void *list, s32 file, s32 kind);
const Backdrop *backdropFind(s32 scene);
const CharacterVoices *characterGetVoices(s32 character);

/* @implements main:020418F8 ds racerFilesAddVoices
   1 the cries, 2 the cheers */
void racerFilesAddVoices(void *list, s32 character, s32 which) {
    if (which & 1) {
        assetListAdd(list, characterGetVoices(character)->cry[0], FILE_SOUND);
        assetListAdd(list, characterGetVoices(character)->cry[1], FILE_SOUND);
        assetListAdd(list, characterGetVoices(character)->cry[2], FILE_SOUND);
    }
    if (which & 2) {
        assetListAdd(list, characterGetVoices(character)->cheer[0], FILE_SOUND);
        assetListAdd(list, characterGetVoices(character)->cheer[1], FILE_SOUND);
        assetListAdd(list, characterGetVoices(character)->cheer[2], FILE_SOUND);
    }
}

/* @implements main:0204197C ds racerFilesAdd
   for one racer; it is quiet if it is said so and is not the player's */
void racerFilesAdd(void *list, s32 character, u32 want, BOOL quiet) {
    s32 loaded = want & RACER_LOADED;

    if (loaded && (want & RACER_CLOSE) && (want & RACER_CAR)) {
        racerFilesAddVoices(list, character, 3);
        assetListAdd(list, characterFiles[character].files[1], FILE_MODEL);
        assetListAdd(list, characterFiles[character].files[0], FILE_MODEL);
        assetListAdd(list, characterFiles[character].files[2], FILE_MODEL);
        assetListAdd(list, characterFiles[character].files[3], FILE_MODEL);
        assetListAdd(list, characterFiles[character].files[4], FILE_MODEL);
    } else if (!quiet) {
        racerFilesAddVoices(list, character, 2);
    }
    switch (character) {
    case 3:
        if (loaded && (want & RACER_CLOSE) && (want & RACER_CAR)) {
            assetListAdd(list, 0x7EE, FILE_MODEL);
            assetListAdd(list, 0xBA1, FILE_MODEL);
            assetListAdd(list, 0xE72, FILE_MODEL);
        }
        if (loaded && (want & RACER_CAR)) {
            assetListAdd(list, 0x56A, FILE_MODEL);
            assetListAdd(list, 0x567, FILE_MODEL);
            assetListAdd(list, 0x568, FILE_MODEL);
            assetListAdd(list, 0x56B, FILE_MODEL);
            assetListAdd(list, 0x579, FILE_MODEL);
            assetListAdd(list, 0x56C, FILE_MODEL);
            assetListAdd(list, 0x509, FILE_MODEL);
        }
        if (want & RACER_CLOSE) {
            assetListAdd(list, 0xEE2, FILE_MODEL);
            assetListAdd(list, 0xEDF, FILE_MODEL);
            assetListAdd(list, 0xEE0, FILE_MODEL);
            assetListAdd(list, 0xEE3, FILE_MODEL);
            assetListAdd(list, 0xEE5, FILE_MODEL);
            assetListAdd(list, 0xEE4, FILE_MODEL);
            assetListAdd(list, 0xD40, FILE_MODEL);
        }
        break;
    case 7:
        if (loaded && (want & RACER_CLOSE) && (want & RACER_CAR)) {
            assetListAdd(list, 0x7EF, FILE_MODEL);
            assetListAdd(list, 0x7F6, FILE_MODEL);
            assetListAdd(list, 0xBA2, FILE_MODEL);
            assetListAdd(list, 0xE75, FILE_MODEL);
        }
        if (loaded && (want & RACER_CAR)) {
            assetListAdd(list, 0x9D7, FILE_MODEL);
            assetListAdd(list, 0x9D4, FILE_MODEL);
            assetListAdd(list, 0x9D5, FILE_MODEL);
            assetListAdd(list, 0x9D8, FILE_MODEL);
            assetListAdd(list, 0x9DD, FILE_MODEL);
            assetListAdd(list, 0x9D9, FILE_MODEL);
            assetListAdd(list, 0x9DA, FILE_MODEL);
        }
        if (want & RACER_CLOSE) {
            assetListAdd(list, 0xEB2, FILE_MODEL);
            assetListAdd(list, 0xEAF, FILE_MODEL);
            assetListAdd(list, 0xEB0, FILE_MODEL);
            assetListAdd(list, 0xEB3, FILE_MODEL);
            assetListAdd(list, 0xEB5, FILE_MODEL);
            assetListAdd(list, 0xEB4, FILE_MODEL);
            assetListAdd(list, 0xD41, FILE_MODEL);
        }
        break;
    case 1:
        if (loaded && (want & RACER_CLOSE) && (want & RACER_CAR)) {
            assetListAdd(list, 0x7F3, FILE_MODEL);
            assetListAdd(list, 0x7FC, FILE_MODEL);
            assetListAdd(list, 0xBA6, FILE_MODEL);
            assetListAdd(list, 0xE7B, FILE_MODEL);
        }
        if (loaded && (want & RACER_CAR)) {
            assetListAdd(list, 0x558, FILE_MODEL);
            assetListAdd(list, 0x555, FILE_MODEL);
            assetListAdd(list, 0x556, FILE_MODEL);
            assetListAdd(list, 0x559, FILE_MODEL);
            assetListAdd(list, 0x57F, FILE_MODEL);
            assetListAdd(list, 0x55A, FILE_MODEL);
            assetListAdd(list, 0x535, FILE_MODEL);
        }
        if (want & RACER_CLOSE) {
            assetListAdd(list, 0xEEC, FILE_MODEL);
            assetListAdd(list, 0xEE6, FILE_MODEL);
            assetListAdd(list, 0xEEA, FILE_MODEL);
            assetListAdd(list, 0xEE7, FILE_MODEL);
            assetListAdd(list, 0xEE9, FILE_MODEL);
            assetListAdd(list, 0xEE8, FILE_MODEL);
            assetListAdd(list, 0xD43, FILE_MODEL);
        }
        break;
    case 10:
        if (loaded && (want & RACER_CLOSE) && (want & RACER_CAR)) {
            assetListAdd(list, 0xBA9, FILE_MODEL);
            assetListAdd(list, 0xE73, FILE_MODEL);
        }
        if (loaded && (want & RACER_CAR)) {
            assetListAdd(list, 0x55E, FILE_MODEL);
            assetListAdd(list, 0x55B, FILE_MODEL);
            assetListAdd(list, 0x55C, FILE_MODEL);
            assetListAdd(list, 0x55F, FILE_MODEL);
            assetListAdd(list, 0x57D, FILE_MODEL);
            assetListAdd(list, 0x560, FILE_MODEL);
            assetListAdd(list, 0x536, FILE_MODEL);
        }
        if (want & RACER_CLOSE) {
            assetListAdd(list, 0xFCE, FILE_MODEL);
            assetListAdd(list, 0xFCB, FILE_MODEL);
            assetListAdd(list, 0xFCC, FILE_MODEL);
            assetListAdd(list, 0xFCF, FILE_MODEL);
            assetListAdd(list, 0xFD1, FILE_MODEL);
            assetListAdd(list, 0xFD0, FILE_MODEL);
            assetListAdd(list, 0xD4C, FILE_MODEL);
        }
        break;
    case 8:
        if (loaded && (want & RACER_CLOSE) && (want & RACER_CAR)) {
            assetListAdd(list, 0x7F1, FILE_MODEL);
            assetListAdd(list, 0x7F9, FILE_MODEL);
            assetListAdd(list, 0xBA4, FILE_MODEL);
            assetListAdd(list, 0xE77, FILE_MODEL);
        }
        if (loaded && (want & RACER_CAR)) {
            assetListAdd(list, 0x54C, FILE_MODEL);
            assetListAdd(list, 0x549, FILE_MODEL);
            assetListAdd(list, 0x54A, FILE_MODEL);
            assetListAdd(list, 0x54D, FILE_MODEL);
            assetListAdd(list, 0x57B, FILE_MODEL);
            assetListAdd(list, 0x54E, FILE_MODEL);
            assetListAdd(list, 0x531, FILE_MODEL);
        }
        if (want & RACER_CLOSE) {
            assetListAdd(list, 0xEDB, FILE_MODEL);
            assetListAdd(list, 0xED8, FILE_MODEL);
            assetListAdd(list, 0xED9, FILE_MODEL);
            assetListAdd(list, 0xEDC, FILE_MODEL);
            assetListAdd(list, 0xEDE, FILE_MODEL);
            assetListAdd(list, 0xEDD, FILE_MODEL);
            assetListAdd(list, 0xD45, FILE_MODEL);
        }
        break;
    case 2:
        if (loaded && (want & RACER_CLOSE) && (want & RACER_CAR)) {
            assetListAdd(list, 0x7F5, FILE_MODEL);
            assetListAdd(list, 0x7F8, FILE_MODEL);
            assetListAdd(list, 0xBA8, FILE_MODEL);
            assetListAdd(list, 0xE78, FILE_MODEL);
        }
        if (loaded && (want & RACER_CAR)) {
            assetListAdd(list, 0x546, FILE_MODEL);
            assetListAdd(list, 0x543, FILE_MODEL);
            assetListAdd(list, 0x544, FILE_MODEL);
            assetListAdd(list, 0x547, FILE_MODEL);
            assetListAdd(list, 0x57A, FILE_MODEL);
            assetListAdd(list, 0x548, FILE_MODEL);
            assetListAdd(list, 0x533, FILE_MODEL);
        }
        if (want & RACER_CLOSE) {
            assetListAdd(list, 0xEBE, FILE_MODEL);
            assetListAdd(list, 0xEBB, FILE_MODEL);
            assetListAdd(list, 0xEBC, FILE_MODEL);
            assetListAdd(list, 0xEBF, FILE_MODEL);
            assetListAdd(list, 0xEC1, FILE_MODEL);
            assetListAdd(list, 0xEC0, FILE_MODEL);
            assetListAdd(list, 0xD47, FILE_MODEL);
        }
        break;
    case 4:
        if (loaded && (want & RACER_CLOSE) && (want & RACER_CAR)) {
            assetListAdd(list, 0x7F0, FILE_MODEL);
            assetListAdd(list, 0x7F7, FILE_MODEL);
            assetListAdd(list, 0xBA3, FILE_MODEL);
            assetListAdd(list, 0xE7A, FILE_MODEL);
        }
        if (loaded && (want & RACER_CAR)) {
            assetListAdd(list, 0x9A1, FILE_MODEL);
            assetListAdd(list, 0x99E, FILE_MODEL);
            assetListAdd(list, 0x99F, FILE_MODEL);
            assetListAdd(list, 0x9A3, FILE_MODEL);
            assetListAdd(list, 0x9DC, FILE_MODEL);
            assetListAdd(list, 0x9A4, FILE_MODEL);
            assetListAdd(list, 0x9A5, FILE_MODEL);
        }
        if (want & RACER_CLOSE) {
            assetListAdd(list, 0xF7C, FILE_MODEL);
            assetListAdd(list, 0xEA8, FILE_MODEL);
            assetListAdd(list, 0xEA9, FILE_MODEL);
            assetListAdd(list, 0xF7D, FILE_MODEL);
            assetListAdd(list, 0xEAE, FILE_MODEL);
            assetListAdd(list, 0xF7E, FILE_MODEL);
            assetListAdd(list, 0xD44, FILE_MODEL);
        }
        break;
    case 5:
        if (loaded && (want & RACER_CLOSE) && (want & RACER_CAR)) {
            assetListAdd(list, 0x7F4, FILE_MODEL);
            assetListAdd(list, 0xBA7, FILE_MODEL);
            assetListAdd(list, 0xE74, FILE_MODEL);
        }
        if (loaded && (want & RACER_CAR)) {
            assetListAdd(list, 0x564, FILE_MODEL);
            assetListAdd(list, 0x561, FILE_MODEL);
            assetListAdd(list, 0x562, FILE_MODEL);
            assetListAdd(list, 0x565, FILE_MODEL);
            assetListAdd(list, 0x57C, FILE_MODEL);
            assetListAdd(list, 0x566, FILE_MODEL);
            assetListAdd(list, 0x514, FILE_MODEL);
        }
        if (want & RACER_CLOSE) {
            assetListAdd(list, 0xED4, FILE_MODEL);
            assetListAdd(list, 0xED1, FILE_MODEL);
            assetListAdd(list, 0xED2, FILE_MODEL);
            assetListAdd(list, 0xED5, FILE_MODEL);
            assetListAdd(list, 0xED7, FILE_MODEL);
            assetListAdd(list, 0xED6, FILE_MODEL);
            assetListAdd(list, 0xD3F, FILE_MODEL);
        }
        break;
    case 9:
        if (loaded && (want & RACER_CLOSE) && (want & RACER_CAR)) {
            assetListAdd(list, 0x993, FILE_MODEL);
            assetListAdd(list, 0x996, FILE_MODEL);
            assetListAdd(list, 0xBAA, FILE_MODEL);
            assetListAdd(list, 0xE76, FILE_MODEL);
        }
        if (loaded && (want & RACER_CAR)) {
            assetListAdd(list, 0x53A, FILE_MODEL);
            assetListAdd(list, 0x537, FILE_MODEL);
            assetListAdd(list, 0x538, FILE_MODEL);
            assetListAdd(list, 0x53B, FILE_MODEL);
            assetListAdd(list, 0x578, FILE_MODEL);
            assetListAdd(list, 0x53C, FILE_MODEL);
            assetListAdd(list, 0x532, FILE_MODEL);
        }
        if (want & RACER_CLOSE) {
            assetListAdd(list, 0xEC6, FILE_MODEL);
            assetListAdd(list, 0xEC3, FILE_MODEL);
            assetListAdd(list, 0xEC4, FILE_MODEL);
            assetListAdd(list, 0xEC7, FILE_MODEL);
            assetListAdd(list, 0xEC9, FILE_MODEL);
            assetListAdd(list, 0xEC8, FILE_MODEL);
            assetListAdd(list, 0xD42, FILE_MODEL);
        }
        break;
    case 6:
        if (loaded && (want & RACER_CLOSE) && (want & RACER_CAR)) {
            assetListAdd(list, 0x7F2, FILE_MODEL);
            assetListAdd(list, 0x7FA, FILE_MODEL);
            assetListAdd(list, 0xBA5, FILE_MODEL);
            assetListAdd(list, 0xE79, FILE_MODEL);
        }
        if (loaded && (want & RACER_CAR)) {
            assetListAdd(list, 0x552, FILE_MODEL);
            assetListAdd(list, 0x54F, FILE_MODEL);
            assetListAdd(list, 0x550, FILE_MODEL);
            assetListAdd(list, 0x553, FILE_MODEL);
            assetListAdd(list, 0x57E, FILE_MODEL);
            assetListAdd(list, 0x554, FILE_MODEL);
            assetListAdd(list, 0x534, FILE_MODEL);
        }
        if (want & RACER_CLOSE) {
            assetListAdd(list, 0xECD, FILE_MODEL);
            assetListAdd(list, 0xECA, FILE_MODEL);
            assetListAdd(list, 0xECB, FILE_MODEL);
            assetListAdd(list, 0xECE, FILE_MODEL);
            assetListAdd(list, 0xED0, FILE_MODEL);
            assetListAdd(list, 0xECF, FILE_MODEL);
            assetListAdd(list, 0xD46, FILE_MODEL);
        }
        break;
    case 11:
        if (loaded && (want & RACER_CLOSE) && (want & RACER_CAR)) {
            assetListAdd(list, 0x1444, FILE_MODEL);
            assetListAdd(list, 0xCCB, FILE_MODEL);
        }
        if (loaded && (want & RACER_CAR)) {
            assetListAdd(list, 0xF3E, FILE_MODEL);
            assetListAdd(list, 0xF3B, FILE_MODEL);
            assetListAdd(list, 0xF3C, FILE_MODEL);
            assetListAdd(list, 0xF3F, FILE_MODEL);
            assetListAdd(list, 0xF41, FILE_MODEL);
            assetListAdd(list, 0xF40, FILE_MODEL);
            assetListAdd(list, 0xF24, FILE_MODEL);
        }
        if (want & RACER_CLOSE) {
            assetListAdd(list, 0xF2F, FILE_MODEL);
            assetListAdd(list, 0xF2C, FILE_MODEL);
            assetListAdd(list, 0xF2D, FILE_MODEL);
            assetListAdd(list, 0xF31, FILE_MODEL);
            assetListAdd(list, 0xF33, FILE_MODEL);
            assetListAdd(list, 0xF32, FILE_MODEL);
            assetListAdd(list, 0xF26, FILE_MODEL);
        }
        break;
    case 12:
        if (loaded && (want & RACER_CLOSE) && (want & RACER_CAR)) {
            assetListAdd(list, 0x1445, FILE_MODEL);
            assetListAdd(list, 0x11BE, FILE_MODEL);
            assetListAdd(list, 0xF50, FILE_MODEL);
            assetListAdd(list, 0x1345, FILE_MODEL);
        }
        if (loaded && (want & RACER_CAR)) {
            assetListAdd(list, 0xF45, FILE_MODEL);
            assetListAdd(list, 0xF42, FILE_MODEL);
            assetListAdd(list, 0xF43, FILE_MODEL);
            assetListAdd(list, 0xF46, FILE_MODEL);
            assetListAdd(list, 0xF48, FILE_MODEL);
            assetListAdd(list, 0xF47, FILE_MODEL);
            assetListAdd(list, 0xF25, FILE_MODEL);
        }
        if (want & RACER_CLOSE) {
            assetListAdd(list, 0xF37, FILE_MODEL);
            assetListAdd(list, 0xF34, FILE_MODEL);
            assetListAdd(list, 0xF35, FILE_MODEL);
            assetListAdd(list, 0xF38, FILE_MODEL);
            assetListAdd(list, 0xF3A, FILE_MODEL);
            assetListAdd(list, 0xF39, FILE_MODEL);
            assetListAdd(list, 0xF27, FILE_MODEL);
        }
        break;
    }
}

/* @implements main:02042750 ds racerFilesAddShared
   what all racers have in common */
void racerFilesAddShared(void *list, u32 want) {
    BOOL close = (want & RACER_CLOSE) ? TRUE : FALSE;
    BOOL car = (want & RACER_CAR) ? TRUE : FALSE;

    if (want & RACER_LOADED) {
        assetListAdd(list, 0x513, FILE_MODEL);
        assetListAdd(list, 0xC, FILE_SOUND);
        assetListAdd(list, 0xD, FILE_SOUND);
        assetListAdd(list, 0xE, FILE_SOUND);
        assetListAdd(list, 0xF, FILE_SOUND);
        assetListAdd(list, 0x10, FILE_SOUND);
        assetListAdd(list, 0x11, FILE_SOUND);
        assetListAdd(list, 0x12, FILE_SOUND);
        assetListAdd(list, 0x13, FILE_SOUND);
        assetListAdd(list, 0x14, FILE_SOUND);
        assetListAdd(list, 0x15, FILE_SOUND);
        assetListAdd(list, 0x16, FILE_SOUND);
        if (car)
            assetListAdd(list, 0x501, FILE_MODEL);
    }
    if (close) {
        assetListAdd(list, 0x56F, FILE_MODEL);
        assetListAdd(list, 0xD62, FILE_MODEL);
        assetListAdd(list, 0xDD, FILE_SOUND);
        assetListAdd(list, 0xDE, FILE_SOUND);
    }
    if (car) {
        assetListAdd(list, 0x56E, FILE_MODEL);
        assetListAdd(list, 0xDF4, FILE_MODEL);
        assetListAdd(list, 0xE0, FILE_SOUND);
    }
}

/* @implements main:02042860 ds backdropFilesAdd */
void backdropFilesAdd(void *list, s32 scene) {
    const Backdrop *backdrop = backdropFind(scene);
    s32 i;
    const BackdropPart *part;

    if (backdrop->file)
        assetListAdd(list, backdrop->file, FILE_MODEL);
    for (i = 0, part = backdrop->parts; i < 4; i++, part++) {
        if (part->flags & 1) {
            if (part->model)
                assetListAdd(list, part->model, FILE_MODEL);
            if (part->picture)
                assetListAdd(list, part->picture, FILE_MODEL);
            if (part->moves)
                assetListAdd(list, part->moves, FILE_MODEL);
        }
    }
}

/* @implements main:020428C4 ds racerFilesEnd */
void racerFilesEnd(void *list) {
}

}
