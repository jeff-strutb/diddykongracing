/* trackTable.cpp: the tracks and the scenes they are driven in. A track has up to five: the race, the race for silver
   coins, a third, the time trial and the race for coins; the worlds and the bosses stand in the same table without a
   track's number. */
#include "ds.h"

extern "C" {

#define TRACK_ROWS 37
#define TRACK_SCENES 5

typedef struct {
    s32 track;                                  /* 00: -1 none */
    s32 world;                                  /* 04: the scene of the world it lies in */
    s32 scenes[TRACK_SCENES];                   /* 08 */
} TrackRow;                                     /* 1C */

typedef struct { u8 first; u8 vehicles; } TrackVehicles;   /* the one it is driven with unless chosen, and a bit for each */

extern const s16 trackNames[];
extern const TrackVehicles trackVehicles[];
extern const TrackRow trackRows[TRACK_ROWS];
extern const s32 driverHeads1[14], driverHeads2[14];
extern const s32 driverHeads0[14];

s32 trackOfScene(s32 scene);
s32 trackGetWorld(s32 track);
s32 worldGetBoss(s32 world);
s32 trackGetClearColour(s32 track);

/* @implements main:02040E24 ds trackGetName
   the number of the text */
s32 trackGetName(s32 track) {
    return trackNames[track];
}

/* @implements main:02040E30 ds trackGetScene
   0 without such a track */
s32 trackGetScene(s32 track, s32 which) {
    for (s32 i = 0; i < TRACK_ROWS; i++) {
        if (track == trackRows[i].track)
            return trackRows[i].scenes[which];
    }
    return 0;
}

/* @implements main:02040E64 ds trackOfScene
   -1 for scenes that are no track */
s32 trackOfScene(s32 scene) {
    for (s32 i = 0; i < TRACK_ROWS; i++) {
        for (s32 j = 0; j < TRACK_SCENES; j++) {
            if (scene == trackRows[i].scenes[j])
                return trackRows[i].track;
        }
    }
    return -1;
}

/* @implements main:02040EA0 ds worldGetTracks
   the four tracks of a world */
void worldGetTracks(s32 world, s32 *tracks) {
    s32 count = 0;

    for (s32 i = 0; i < TRACK_ROWS; i++) {
        if (world == trackRows[i].world) {
            *tracks++ = trackRows[i].track;
            if (++count == 4)
                break;
        }
    }
}

/* @implements main:02040EC8 ds sceneGetWorld */
s32 sceneGetWorld(s32 scene) {
    for (s32 i = 0; i < TRACK_ROWS; i++) {
        for (s32 j = 0; j < TRACK_SCENES; j++) {
            if (scene == trackRows[i].scenes[j])
                return trackRows[i].world;
        }
    }
    return 0;
}

/* @implements main:02040F08 ds trackGetWorld */
s32 trackGetWorld(s32 track) {
    for (s32 i = 0; i < TRACK_ROWS; i++) {
        if (track == trackRows[i].track)
            return trackRows[i].world;
    }
    return 0;
}

/* @implements main:02040F34 ds trackGetBoss */
s32 trackGetBoss(s32 track) {
    return worldGetBoss(trackGetWorld(track));
}

/* @implements main:02040F40 ds worldGetBoss
   the scene of its boss */
s32 worldGetBoss(s32 world) {
    switch (world) {
    case 0x79:
        return 0x84;
    case 0x7A:
        return 0x86;
    case 0x7B:
        return 0x85;
    case 0x7C:
        return 0x87;
    }
    return 0;
}

/* @implements main:02040F70 ds sceneIsOfTrack */
BOOL sceneIsOfTrack(s32 scene, s32 track) {
    for (s32 i = 0; i < TRACK_SCENES; i++) {
        if (scene == trackGetScene(track, i))
            return TRUE;
    }
    return FALSE;
}

/* @implements main:02040F94 ds trackRowGetTrack */
s32 trackRowGetTrack(s32 row) {
    return trackRows[row].track;
}

/* @implements main:02040FA4 ds trackRowGetScene */
s32 trackRowGetScene(s32 row, s32 which) {
    return trackRows[row].scenes[which];
}

/* @implements main:02040FB8 ds trackGetClearColour
   the colour behind everything: only track 1 has one of its own */
s32 trackGetClearColour(s32 track) {
    if (track == 1)
        return 0x19F;
    return 0;
}

/* @implements main:02040FC8 ds sceneGetClearColour */
s32 sceneGetClearColour(s32 scene) {
    return trackGetClearColour(trackOfScene(scene));
}

/* @implements main:02041224 ds trackHasVehicle */
BOOL trackHasVehicle(s32 track, s32 vehicle) {
    return (trackVehicles[track].vehicles & (1 << vehicle)) != 0;
}

/* @implements main:02041240 ds trackGetFirstVehicle */
s32 trackGetFirstVehicle(s32 track) {
    return trackVehicles[track].first;
}

/* @implements main:0204124C ds driverGetHead
   the frame of a driver's head in each vehicle, -1 none */
s32 driverGetHead(s32 vehicle, s32 character) {
    switch (vehicle) {
    case 0:
        return driverHeads0[character];
    case 1:
        return driverHeads1[character];
    case 2:
        return driverHeads2[character];
    }
    return -1;
}

}
