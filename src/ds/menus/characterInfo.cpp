/* characterInfo.cpp: what the menus show of each character. */
#include "ds.h"

extern "C" {

typedef struct {
    u16 f00[4];                                 /* 00 */
    s32 f08[3];                                 /* 08 */
    s32 f14;                                    /* 14 */
    s32 voice;                                  /* 18: the sound when it is chosen */
    s32 f1C;                                    /* 1C */
    s32 f20[3];                                 /* 20 */
    s32 f2C, f30;                               /* 2C */
} CharacterInfo;                                /* 34 */

extern const CharacterInfo characterInfos[];

/* @implements main:02043098 ds characterGetInfo */
const CharacterInfo *characterGetInfo(s32 character) {
    return &characterInfos[character];
}

}
