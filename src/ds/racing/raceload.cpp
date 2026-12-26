/* raceload.cpp: the list of files a race needs, made before it starts so that all are read in one go: the characters with
   their vehicles, the pictures and models of the things that belong to each vehicle, the course's ghosts and its map. */
#include "ds.h"
#include "nitro.h"
#include "race.h"

typedef struct { void *vt; } FileList;

extern "C" {

extern u8 vtRaceFiles[];
extern s32 gNextScene;                          /* the track that is loaded */
extern s32 gNetGameKind;                          /* the language */
extern const u16 characterFiles[13][5];             /* files for each character, when there are several players */

FileList *assetListBuild(FileList *self);
void assetListAdd(FileList *self, s32 file, s32 later);        /* one file */
void assetListRemove(FileList *self, s32 file, s32 later);        /* one file that has a copy for each language */
BOOL sceneIsCoinRace(s32 track);
void racerFilesAddShared(FileList *self, s32 vehicles);
void racerFilesAdd(FileList *self, s32 character, s32 without, BOOL mine);
RaceLevel *sceneGetData(s32 track);
BOOL sceneIsRace(s32 track);
s32 trackOfScene(s32 track);
s32 trackGetScene(s32 course, s32 x);
void backdropFilesAdd(FileList *self, s32 file);
void racerFilesEnd(FileList *self);

/* @implements ov0:020E6F30 ds raceFilesInit */
FileList *raceFilesInit(FileList *self)
{
    self->vt = vtRaceFiles;
    assetListBuild(self);
    return self;
}

/* @implements ov0:020E6F44 ds raceFilesNeedCharacter
   does anyone drive with that character? Taj also when there are ghosts and in his own races */
BOOL raceFilesNeedCharacter(FileList *self, s32 character)
{
    if (character == CHARACTER_TAJ && (gTajRace || sceneIsTajRace(gNextScene)))
        return TRUE;
    for (u32 i = 0; i < RACERS; i++)
        if (character == gameChoices[i].character)
            return TRUE;
    return FALSE;
}

/* @implements ov0:020E6F8C ds raceFilesList */
void raceFilesList(FileList *self)
{
    s32 without = ~(1 << gVehicle) & 7;       /* the vehicles nobody drives here */
    BOOL all = sceneIsCoinRace(gNextScene);
    s32 mine = gameChoices[playersGetLocal()].character;
    racerFilesAddShared(self, without);
    for (s32 i = 0; i < 13; i++) {
        if (raceFilesNeedCharacter(self, i))
            racerFilesAdd(self, i, without, mine == i);
        else
            racerFilesAdd(self, i, 7, mine == i);
    }
    if (gNetGameKind == 1) {
        assetListRemove(self, 0xBA1, 0);
        assetListRemove(self, 0x7ED, 0);
        assetListRemove(self, 0xBA6, 0);
        assetListRemove(self, 0x7FC, 0);
        assetListRemove(self, 0xCCB, 0);
        assetListRemove(self, 0x956, 0);
        assetListRemove(self, 0xBA8, 0);
        assetListRemove(self, 0x7F8, 0);
    }
    if (all || (without & 1)) {
        assetListAdd(self, 0x3E9, 0);
        assetListAdd(self, 0x3E8, 0);
        assetListAdd(self, 0x3F5, 0);
        assetListAdd(self, 0x3F5, 0);
    }
    if (all || (without & 2)) {
        assetListAdd(self, 0x4DA, 0);
        assetListAdd(self, 0x4D9, 0);
        assetListAdd(self, 0x422, 0);
        assetListAdd(self, 0x41F, 0);
        assetListAdd(self, 0x420, 0);
        assetListAdd(self, 0x421, 0);
    }
    if (all || (without & 4)) {
        assetListAdd(self, 0x442, 0);
        assetListAdd(self, 0x441, 0);
    }
    if (all || ((without & 4) && (without & 1))) {
        assetListAdd(self, 0x4D1, 0);
        assetListAdd(self, 0x4D5, 0);
        assetListAdd(self, 0x4D6, 0);
        assetListAdd(self, 0x4D7, 0);
    }
    if (playersAreMany()) {
        for (s32 i = 0; i < 13; i++) {
            assetListAdd(self, characterFiles[i][0], 0);
            assetListAdd(self, characterFiles[i][1], 0);
            assetListAdd(self, characterFiles[i][2], 0);
            assetListAdd(self, characterFiles[i][3], 0);
            assetListAdd(self, characterFiles[i][4], 0);
        }
    }
    if (!gTajRace) {
        RaceLevel *level = sceneGetData(gNextScene);
        if (level->ghosts[0] > 0)
            assetListAdd(self, level->ghosts[0], 0);
        if (level->ghosts[1] > 0)
            assetListAdd(self, level->ghosts[1], 0);
        if (level->ghosts[2] > 0)
            assetListAdd(self, level->ghosts[2], 0);
    }
    if (gOverInternet) {
        s32 map = 0;
        s32 track = map;
        if (sceneIsRace(gNextScene)) {
            track = gNextScene;
        } else if (sceneIsCoinRace(gNextScene)) {
            s32 course = trackOfScene(gNextScene);
            if (course != -1)
                track = trackGetScene(course, 0);
        }
        if (track != 0) {
            RaceLevel *level = sceneGetData(track);
            if (level)
                map = level->view2;
        }
        if (map != 0)
            backdropFilesAdd(self, map);
    }
    racerFilesEnd(self);
}

}
