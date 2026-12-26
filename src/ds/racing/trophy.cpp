/* trophy.cpp: the trophy race of a world: four races one after the other. */
#include "ds.h"

extern "C" {

typedef struct {
    s32 cup;                        /* 0 */
    s32 medals;                     /* 4: four bits a cup, as they were last shown on the doors */
    s32 place;                      /* 8: where the player came from, he goes back there */
    s32 round;                      /* C */
} Trophy;

extern Trophy gTrophy;
extern const s32 trophyLevels[6][4];                      /* the levels of each cup */
extern const s32 trophyTracks[6][4];                      /* and their tracks */
extern s32 gVehicle;                                  /* the vehicle */

s32 trackGetFirstVehicle(s32 track);

s32 trophyCupOfPlace(s32 place);

/* @implements main:02046B10 ds trophyBegin
   Begins the cup that belongs to a place and gives the first level. */
s32 trophyBegin(s32 place)
{
    gTrophy.round = 0;
    gTrophy.place = place;
    gTrophy.cup = trophyCupOfPlace(place);
    gVehicle = trackGetFirstVehicle(trophyTracks[gTrophy.cup][0]);
    return trophyLevels[gTrophy.cup][0];
}

/* @implements main:02046B4C ds trophyCupOfPlace */
s32 trophyCupOfPlace(s32 place)
{
    switch (place) {
    case 0x79:
        return 0;
    case 0x7A:
        return 1;
    case 0x7B:
        return 2;
    case 0x7C:
        return 3;
    case 0x7D:
        return 4;
    case 0:
        return 5;
    }
    return 0;
}

/* @implements main:02046B8C ds trophyNext
   Goes on to the next race and gives its level; after the fourth, the place to go back to. */
s32 trophyNext(void)
{
    gTrophy.round++;
    if (gTrophy.round < 4) {
        return trophyLevels[gTrophy.cup][gTrophy.round];
    }
    if (gTrophy.round == 4) {
        return gTrophy.place;
    }
    return 0;
}

/* @implements main:02046BB8 ds trophyGetVehicle */
s32 trophyGetVehicle(void)
{
    return trackGetFirstVehicle(trophyTracks[gTrophy.cup][gTrophy.round]);
}

/* @implements main:02046BD8 ds trophyIsOver */
BOOL trophyIsOver(void)
{
    if (gTrophy.round >= 4) {
        return TRUE;
    }
    return FALSE;
}

/* @implements main:02046BEC ds trophyGetCup */
s32 trophyGetCup(void)
{
    return gTrophy.cup;
}

/* @implements main:02046BF8 ds trophyGetRound */
s32 trophyGetRound(void)
{
    return gTrophy.round;
}

/* @implements main:02046C04 ds trophyGetPlace */
s32 trophyGetPlace(void)
{
    return gTrophy.place;
}

/* @implements main:02046C10 ds trophySetMedals */
void trophySetMedals(s32 v)
{
    gTrophy.medals = v;
}

/* @implements main:02046C1C ds trophyGetMedals */
s32 trophyGetMedals(void)
{
    return gTrophy.medals;
}

/* @implements main:02046C28 ds trophyCupMask
   Four bits for each cup. The worlds are not kept in their order. */
s32 trophyCupMask(s32 cup)
{
    switch (cup) {
    case 0:
        return 0xF;
    case 1:
        return 0xF00;
    case 2:
        return 0xF0;
    case 3:
        return 0xF000;
    case 4:
        return 0xF0000;
    }
    return 0xF;
}

}
