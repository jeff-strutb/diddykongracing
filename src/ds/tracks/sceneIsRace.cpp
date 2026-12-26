/* sceneIsRace.cpp: which numbers of scenes are races. A track has a scene for each way to drive it (see trackTable.cpp);
   the last four tracks have theirs from C0 on. More of this kind in system/sceneKinds.cpp. */
#include "ds.h"

extern "C" {

BOOL sceneIsTajRace(s32 scene);

/* @implements itcm:01FFF5FC ds sceneIsRace
   a race with weapons: the plain ones, those of sceneIsTrackThird and those against Taj, but not the ones for coins */
BOOL sceneIsRace(s32 scene) {
    if ((scene >= 0x15 && scene <= 0x28) || (u32) (scene - 0xC0) <= 3
        || sceneIsTajRace(scene) || (scene >= 0x3D && scene <= 0x50)
        || (scene == 0xC8 || scene == 0xC9 || scene == 0xCA || scene == 0xCB))
        return TRUE;
    return FALSE;
}

/* @implements itcm:01FFF630 ds sceneIsTrackThird
   the third scene of a track */
BOOL sceneIsTrackThird(s32 scene) {
    if ((scene >= 0x3D && scene <= 0x50) || (scene == 0xC8 || scene == 0xC9 || scene == 0xCA || scene == 0xCB))
        return TRUE;
    return FALSE;
}

/* @implements itcm:01FFF648 ds sceneIsTajRace */
BOOL sceneIsTajRace(s32 scene) {
    switch (scene) {
    case 0x8B:
    case 0x8C:
    case 0x8D:
    case 0x8E:
        return TRUE;
    }
    return FALSE;
}

}
