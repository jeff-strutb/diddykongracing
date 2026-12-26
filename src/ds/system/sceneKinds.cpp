/* sceneKinds.cpp: which kind of scene a number stands for, and the names and voices of the characters.
   Scenes: 9 to 14 menus, 15 to 28 races, 29 to 3C the same tracks with silver coins, 51 to 64 the races for coins,
   79 to 7F the worlds, 80 to 83 the arenas, 84 to 89 the bosses, 90 to BF and CD to D0 stories; the last four tracks have
   C0 to CB. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "random.h"
#include "game.h"

typedef struct { s32 cry[3]; s32 cheer[3]; } CharacterVoices;

extern const CharacterVoices characterVoices[13];
extern Random gRandom;

/* @implements main:0203E4CC ds characterGetName
   the number of the text */
s32 characterGetName(s32 character) {
    switch (character) {
    case 1:
        return 0xBDC;
    case 2:
        return 0xBDD;
    case 3:
        return 0xBDE;
    case 4:
        return 0xBDF;
    case 5:
        return 0xBE0;
    case 6:
        return 0xBE1;
    case 7:
        return 0xBE2;
    case 8:
        return 0xBE3;
    case 9:
        return 0xBE4;
    case 10:
        return 0xBE5;
    case 11:
        return 0xF51;
    case 12:
        return 0xF52;
    }
    return 0xBDE;
}

/* @implements main:0203E558 ds characterGetVoices */
const CharacterVoices *characterGetVoices(s32 character) {
    return &characterVoices[character];
}

/* @implements main:0203E568 ds characterRandomVoice
   one of three sounds: kind 1 a cry, else a cheer */
s32 characterRandomVoice(s32 character, s32 kind) {
    if (kind == 1)
        return characterVoices[character].cry[randomBelow(&gRandom, 3)];
    return characterVoices[character].cheer[randomBelow(&gRandom, 3)];
}

/* @implements main:0203E5E8 ds sceneIsWorld */
BOOL sceneIsWorld(s32 scene) {
    if (scene == 0x79 || scene == 0x7A || scene == 0x7B || scene == 0x7C ||
        scene == 0x7D || scene == 0x7E || scene == 0x7F)
        return TRUE;
    return FALSE;
}

/* @implements main:0203E5F8 ds sceneIsBoss */
BOOL sceneIsBoss(s32 scene) {
    if (scene == 0x84 || scene == 0x85 || scene == 0x86 || scene == 0x87 || scene == 0x88 || scene == 0x89)
        return TRUE;
    return FALSE;
}

/* @implements main:0203E608 ds sceneIsLateBoss
   two of the bosses, when the scene was asked for in a third way */
BOOL sceneIsLateBoss(s32 scene) {
    if (gameState.raceKind == 3) {
        if (scene == 0x87 || scene == 0x89)
            return TRUE;
        return FALSE;
    }
    return FALSE;
}

/* @implements main:0203E628 ds sceneIsArena */
BOOL sceneIsArena(s32 scene) {
    if (scene == 0x80 || scene == 0x81 || scene == 0x82 || scene == 0x83)
        return TRUE;
    return FALSE;
}

/* @implements main:0203E638 ds sceneIsCoinRace */
BOOL sceneIsCoinRace(s32 scene) {
    if ((scene >= 0x51 && scene <= 0x64) || scene == 0xC4 || scene == 0xC5 || scene == 0xC6 || scene == 0xC7)
        return TRUE;
    return FALSE;
}

/* @implements main:0203E650 ds sceneIsSilverCoins */
BOOL sceneIsSilverCoins(s32 scene) {
    if (scene >= 0x29 && scene <= 0x3C)
        return TRUE;
    return FALSE;
}

/* @implements main:0203E660 ds sceneIsMenu */
BOOL sceneIsMenu(s32 scene) {
    switch (scene) {
    case 0x9: case 0xA: case 0xB: case 0xC: case 0xD: case 0xE: case 0xF: case 0x10: case 0x11: case 0x12: case 0x13: case 0x14:
    case 0x8A:
    case 0xCC:
        return TRUE;
    }
    return FALSE;
}

/* @implements main:0203E6A0 ds sceneIsNetMenu */
BOOL sceneIsNetMenu(s32 scene) {
    switch (scene) {
    case 0xA:
    case 0xB:
    case 0xC:
    case 0xD:
        return TRUE;
    }
    return FALSE;
}

/* @implements main:0203E6C4 ds sceneIsStory */
BOOL sceneIsStory(s32 scene) {
    switch (scene) {
    case 0x90: case 0x91: case 0x92: case 0x93:
        return TRUE;
    case 0x94:
        return TRUE;
    case 0x95:
        return TRUE;
    case 0x96:
        return TRUE;
    case 0x97:
        return TRUE;
    case 0x9A:
        return TRUE;
    case 0x99:
        return TRUE;
    case 0x98:
        return TRUE;
    case 0x9B:
        return TRUE;
    case 0x9C:
        return TRUE;
    case 0x9D:
        return TRUE;
    case 0x9E:
        return TRUE;
    case 0x9F:
        return TRUE;
    case 0xA0:
        return TRUE;
    case 0xA1:
        return TRUE;
    case 0xA2:
        return TRUE;
    case 0xA3:
        return TRUE;
    case 0xA4:
        return TRUE;
    case 0xA5:
        return TRUE;
    case 0xA6:
        return TRUE;
    case 0xA7:
        return TRUE;
    case 0xA8:
        return TRUE;
    case 0xA9:
        return TRUE;
    case 0xAA:
        return TRUE;
    case 0xAB:
        return TRUE;
    case 0xAC:
        return TRUE;
    case 0xAD:
        return TRUE;
    case 0xAE:
        return TRUE;
    case 0xAF:
        return TRUE;
    case 0xB0:
        return TRUE;
    case 0xB1:
        return TRUE;
    case 0xB2:
        return TRUE;
    case 0xB3:
        return TRUE;
    case 0xB4:
        return TRUE;
    case 0xB5:
        return TRUE;
    case 0xB6:
        return TRUE;
    case 0xB7:
        return TRUE;
    case 0xB8:
        return TRUE;
    case 0xB9:
        return TRUE;
    case 0xBA:
        return TRUE;
    case 0xBB:
        return TRUE;
    case 0xBC:
        return TRUE;
    case 0xBD:
        return TRUE;
    case 0xBE:
        return TRUE;
    case 0xBF:
        return TRUE;
    case 0xCD:
        return TRUE;
    case 0xCE:
        return TRUE;
    case 0xCF:
        return TRUE;
    case 0xD0:
        return TRUE;
    }
    return FALSE;
}

}
