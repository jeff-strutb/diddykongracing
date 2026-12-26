/* menufiles.cpp: the files that are loaded ahead for the screen after a race: first all that any driver, vehicle or
   prize could need, then those that this race does need are taken out of the list again. */
#include "ds.h"
#include "nitro.h"

extern "C" {

/* A list of files; vtMenuFiles, size 0x1C. */
typedef struct { const void *vt; } FileList;

typedef struct { u8 pad0[0x18]; s32 character; } RacePlayer;

/* A row of the table of tracks. */
typedef struct {
    u8 pad0[0x8];
    s16 frame;                      /* 8 */
    s16 picture;                    /* A */
    s16 palette;                    /* C */
    u8 padE[0x6];
    s32 track;                      /* 14 */
    u8 pad18[0x14];
} TrackRow;

extern const void *const vtMenuFiles[];
extern const TrackRow courseItems[28];
extern RacePlayer gRaceTimes[8];
extern s32 gSceneAfter;                                  /* the track */
extern u8 gInNetGame;                                   /* against others over the air */
extern u8 gTrophyRace;                                   /* a tournament */
extern s32 gVehicle;                                  /* the vehicle */

BOOL netSessionIsConnected(s32 player);
void assetListAdd(FileList *self, s32 file, s32 on);
void assetListRemove(FileList *self, s32 file, s32 on);
void assetListBuild(FileList *self);
void racerFilesEnd(FileList *self);
s32 playersGetLocal(void);
BOOL trophyIsOver(void);
s32 trophyGetCup(void);

/* @implements main:02045A20 ds menuFilesInit */
FileList *menuFilesInit(FileList *self)
{
    self->vt = vtMenuFiles;
    assetListBuild(self);
    return self;
}

/* @implements main:02045A34 ds menuFilesAddAll */
void menuFilesAddAll(FileList *self)
{
    assetListAdd(self, 0x513, 0);
    assetListAdd(self, 0x501, 0);
    assetListAdd(self, 0x56C, 0);
    assetListAdd(self, 0x9D9, 0);
    assetListAdd(self, 0x55A, 0);
    assetListAdd(self, 0x560, 0);
    assetListAdd(self, 0x54E, 0);
    assetListAdd(self, 0x548, 0);
    assetListAdd(self, 0x9A4, 0);
    assetListAdd(self, 0x566, 0);
    assetListAdd(self, 0x53C, 0);
    assetListAdd(self, 0x554, 0);
    assetListAdd(self, 0x509, 0);
    assetListAdd(self, 0x514, 0);
    assetListAdd(self, 0x531, 0);
    assetListAdd(self, 0x532, 0);
    assetListAdd(self, 0x533, 0);
    assetListAdd(self, 0x534, 0);
    assetListAdd(self, 0x535, 0);
    assetListAdd(self, 0x536, 0);
    assetListAdd(self, 0x9A5, 0);
    assetListAdd(self, 0x9DA, 0);
    assetListAdd(self, 0x56F, 0);
    assetListAdd(self, 0xD62, 0);
    assetListAdd(self, 0xD43, 0);
    assetListAdd(self, 0xD47, 0);
    assetListAdd(self, 0xD40, 0);
    assetListAdd(self, 0xD44, 0);
    assetListAdd(self, 0xD3F, 0);
    assetListAdd(self, 0xD46, 0);
    assetListAdd(self, 0xD41, 0);
    assetListAdd(self, 0xD45, 0);
    assetListAdd(self, 0xD42, 0);
    assetListAdd(self, 0xD4C, 0);
    assetListAdd(self, 0xEE8, 0);
    assetListAdd(self, 0xEC0, 0);
    assetListAdd(self, 0xEE4, 0);
    assetListAdd(self, 0xF7E, 0);
    assetListAdd(self, 0xED6, 0);
    assetListAdd(self, 0xECF, 0);
    assetListAdd(self, 0xEB4, 0);
    assetListAdd(self, 0xEDD, 0);
    assetListAdd(self, 0xEC8, 0);
    assetListAdd(self, 0xFD0, 0);
    assetListAdd(self, 0xF32, 0);
    assetListAdd(self, 0xF39, 0);
    assetListAdd(self, 0x681, 0);
    assetListAdd(self, 0x67F, 0);
    assetListAdd(self, 0x682, 0);
    assetListAdd(self, 0x680, 0);
    assetListAdd(self, 0x683, 0);
    assetListAdd(self, 0x135B, 0);
    assetListAdd(self, 0x685, 0);
    assetListAdd(self, 0x686, 0);
    assetListAdd(self, 0x684, 0);
    assetListAdd(self, 0x687, 0);
    assetListAdd(self, 0x72A, 0);
    assetListAdd(self, 0x72C, 0);
    assetListAdd(self, 0x72B, 0);
    assetListAdd(self, 0x72D, 0);
    assetListAdd(self, 0x72E, 0);
    assetListAdd(self, 0x72F, 0);
    assetListAdd(self, 0x730, 0);
    assetListAdd(self, 0x731, 0);
    assetListAdd(self, 0x732, 0);
    assetListAdd(self, 0x733, 0);
    assetListAdd(self, 0x734, 0);
    assetListAdd(self, 0x735, 0);
    assetListAdd(self, 0x736, 0);
    assetListAdd(self, 0x737, 0);
    assetListAdd(self, 0x738, 0);
    assetListAdd(self, 0x73A, 0);
    assetListAdd(self, 0x73B, 0);
    assetListAdd(self, 0x73C, 0);
    assetListAdd(self, 0x73D, 0);
    assetListAdd(self, 0x1159, 0);
    assetListAdd(self, 0x1153, 0);
    assetListAdd(self, 0x1155, 0);
    assetListAdd(self, 0x1157, 0);
    assetListAdd(self, 0x115D, 0);
    assetListAdd(self, 0x115F, 0);
    assetListAdd(self, 0x1161, 0);
    assetListAdd(self, 0x1163, 0);
    assetListAdd(self, 0x1165, 0);
    assetListAdd(self, 0x1167, 0);
    assetListAdd(self, 0x122D, 0);
    assetListAdd(self, 0x122F, 0);
    assetListAdd(self, 0x1231, 0);
    assetListAdd(self, 0x122B, 0);
    assetListAdd(self, 0x933, 0);
    assetListAdd(self, 0x935, 0);
    assetListAdd(self, 0x934, 0);
    assetListAdd(self, 0x936, 0);
    assetListAdd(self, 0x937, 0);
    assetListAdd(self, 0x938, 0);
    assetListAdd(self, 0x939, 0);
    assetListAdd(self, 0x93A, 0);
    assetListAdd(self, 0x93B, 0);
    assetListAdd(self, 0x93C, 0);
    assetListAdd(self, 0x93D, 0);
    assetListAdd(self, 0x93E, 0);
    assetListAdd(self, 0x93F, 0);
    assetListAdd(self, 0x940, 0);
    assetListAdd(self, 0x941, 0);
    assetListAdd(self, 0x942, 0);
    assetListAdd(self, 0x943, 0);
    assetListAdd(self, 0x944, 0);
    assetListAdd(self, 0x945, 0);
    assetListAdd(self, 0x946, 0);
    assetListAdd(self, 0x115A, 0);
    assetListAdd(self, 0x1154, 0);
    assetListAdd(self, 0x1156, 0);
    assetListAdd(self, 0x1158, 0);
    assetListAdd(self, 0x115E, 0);
    assetListAdd(self, 0x1160, 0);
    assetListAdd(self, 0x1162, 0);
    assetListAdd(self, 0x1164, 0);
    assetListAdd(self, 0x1166, 0);
    assetListAdd(self, 0x1168, 0);
    assetListAdd(self, 0x122E, 0);
    assetListAdd(self, 0x1230, 0);
    assetListAdd(self, 0x1232, 0);
    assetListAdd(self, 0x122C, 0);
    assetListAdd(self, 0x92C, 0);
    assetListAdd(self, 0x92D, 0);
    assetListAdd(self, 0x92E, 0);
    assetListAdd(self, 0x930, 0);
    assetListAdd(self, 0x97E, 0);
    assetListAdd(self, 0xBCE, 0);
    assetListAdd(self, 0xBCF, 0);
    assetListAdd(self, 0xBD0, 0);
    assetListAdd(self, 0x115B, 0);
    assetListAdd(self, 0x115C, 0);
    assetListAdd(self, 0x143A, 0);
    assetListAdd(self, 0x1228, 0);
    assetListAdd(self, 0x1229, 0);
    assetListAdd(self, 0x122A, 0);
    assetListAdd(self, 0x1227, 0);    racerFilesEnd(self);
}

/* @implements main:020461BC ds menuFilesRemoveCharacter
   The two files of a driver, which differ for vehicle 1. */
void menuFilesRemoveCharacter(FileList *self, s32 character, s32 vehicle)
{
    switch (character) {
    case 1:
        if (vehicle == 1) {
            assetListRemove(self, 0xD43, 0);
            assetListRemove(self, 0xEE8, 0);
        } else {
            assetListRemove(self, 0x535, 0);
            assetListRemove(self, 0x55A, 0);
        }
        break;
    case 2:
        if (vehicle == 1) {
            assetListRemove(self, 0xD47, 0);
            assetListRemove(self, 0xEC0, 0);
        } else {
            assetListRemove(self, 0x533, 0);
            assetListRemove(self, 0x548, 0);
        }
        break;
    case 3:
        if (vehicle == 1) {
            assetListRemove(self, 0xD40, 0);
            assetListRemove(self, 0xEE4, 0);
        } else {
            assetListRemove(self, 0x509, 0);
            assetListRemove(self, 0x56C, 0);
        }
        break;
    case 4:
        if (vehicle == 1) {
            assetListRemove(self, 0xD44, 0);
            assetListRemove(self, 0xF7E, 0);
        } else {
            assetListRemove(self, 0x9A5, 0);
            assetListRemove(self, 0x9A4, 0);
        }
        break;
    case 5:
        if (vehicle == 1) {
            assetListRemove(self, 0xD3F, 0);
            assetListRemove(self, 0xED6, 0);
        } else {
            assetListRemove(self, 0x514, 0);
            assetListRemove(self, 0x566, 0);
        }
        break;
    case 6:
        if (vehicle == 1) {
            assetListRemove(self, 0xD46, 0);
            assetListRemove(self, 0xECF, 0);
        } else {
            assetListRemove(self, 0x534, 0);
            assetListRemove(self, 0x554, 0);
        }
        break;
    case 7:
        if (vehicle == 1) {
            assetListRemove(self, 0xD41, 0);
            assetListRemove(self, 0xEB4, 0);
        } else {
            assetListRemove(self, 0x9DA, 0);
            assetListRemove(self, 0x9D9, 0);
        }
        break;
    case 8:
        if (vehicle == 1) {
            assetListRemove(self, 0xD45, 0);
            assetListRemove(self, 0xEDD, 0);
        } else {
            assetListRemove(self, 0x531, 0);
            assetListRemove(self, 0x54E, 0);
        }
        break;
    case 9:
        if (vehicle == 1) {
            assetListRemove(self, 0xD42, 0);
            assetListRemove(self, 0xEC8, 0);
        } else {
            assetListRemove(self, 0x532, 0);
            assetListRemove(self, 0x53C, 0);
        }
        break;
    case 10:
        if (vehicle == 1) {
            assetListRemove(self, 0xD4C, 0);
            assetListRemove(self, 0xFD0, 0);
        } else {
            assetListRemove(self, 0x536, 0);
            assetListRemove(self, 0x560, 0);
        }
        break;
    case 11:
        if (vehicle == 1) {
            assetListRemove(self, 0xF26, 0);
            assetListRemove(self, 0xF32, 0);
        } else {
            assetListRemove(self, 0xF24, 0);
            assetListRemove(self, 0xF40, 0);
        }
        break;
    case 12:
        if (vehicle == 1) {
            assetListRemove(self, 0xF27, 0);
            assetListRemove(self, 0xF39, 0);
        } else {
            assetListRemove(self, 0xF25, 0);
            assetListRemove(self, 0xF47, 0);
        }
        break;
    }
}

/* @implements main:020464B4 ds menuFilesRemoveVehicle */
void menuFilesRemoveVehicle(FileList *self, s32 vehicle)
{
    switch (vehicle) {
    case 0:
        assetListRemove(self, 0x513, 0);
        assetListRemove(self, 0x501, 0);
        break;
    case 1:
        assetListRemove(self, 0x56F, 0);
        assetListRemove(self, 0xD62, 0);
        break;
    case 2:
        assetListRemove(self, 0x56E, 0);
        assetListRemove(self, 0xDF4, 0);
        assetListRemove(self, 0x501, 0);
        break;
    }
}

/* @implements main:02046524 ds menuFilesFill */
void menuFilesFill(FileList *self)
{
    menuFilesAddAll(self);
    menuFilesRemoveVehicle(self, gVehicle);
    if (gInNetGame) {
        for (s32 i = 0; i < 8; i++) {
            if (netSessionIsConnected(i)) {
                menuFilesRemoveCharacter(self, gRaceTimes[i].character, gVehicle);
            }
        }
    } else {
        menuFilesRemoveCharacter(self, gRaceTimes[playersGetLocal()].character, gVehicle);
    }
    if (gTrophyRace) {
        if (trophyIsOver()) {
            switch (trophyGetCup()) {
            case 0:
                assetListRemove(self, 0x681, 0);
                break;
            case 1:
                assetListRemove(self, 0x67F, 0);
                break;
            case 2:
                assetListRemove(self, 0x682, 0);
                break;
            case 3:
                assetListRemove(self, 0x680, 0);
                break;
            case 4:
                assetListRemove(self, 0x683, 0);
                break;
            case 5:
                assetListRemove(self, 0x135B, 0);
                break;
            }
            assetListRemove(self, 0x685, 0);
            assetListRemove(self, 0x686, 0);
            assetListRemove(self, 0x684, 0);
            assetListRemove(self, 0x687, 0);
        } else {
            s32 row;

            for (row = 0; row < 28; row++) {
                if (gSceneAfter == courseItems[row].track) {
                    break;
                }
            }
            assetListRemove(self, courseItems[row].frame, 0);
            assetListRemove(self, courseItems[row].picture, 0);
            assetListRemove(self, courseItems[row].palette, 0);
        }
    }
}

}
