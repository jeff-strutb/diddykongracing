/* waterplaces.cpp: the patches of water of a level that rise and fall: made from the places of their kind, updated all
   together, and stirred at a random point now and then. */
#include "ds.h"
#include "nitro.h"

extern "C" {

#define WATER_KIND 0x43
#define WATER_PICTURE 0x8CE
#define WATER_PICTURE_OWN 0xC29                         /* the level's own, if it has one */

typedef struct {
    s16 kind;                       /* 00 */
    u8 f02[6];
    Vec pos;                        /* 08 */
    u8 f14[0xC];
    fx32 height;                    /* 20 */
    fx32 width;                     /* 24 */
    fx32 depth;                     /* 28 */
} WaterPlace;

typedef struct { u8 f00[0x1A]; u8 columns; u8 rows; } WaterGrid;
typedef struct { u8 f00[0x2C]; WaterGrid *grid; u8 f30[0x10]; } Water;          /* 0x40 bytes */

typedef struct {
    s16 count;                      /* 00 */
    s16 timer;                      /* 02 */
    Random random;                  /* 04 */
    Water **waters;                 /* 1C */
    void *places;                   /* 20 */
} WaterPlaces;

/* What is asked about: a middle in units of 64, and a size. */
typedef struct { u8 f00[0x30]; Vec middle; u8 f3C[0xC]; Vec size; } WaterVisitor;

s32 divideS32(s32 a, s32 b);
BOOL assetFind(s32 file);
WaterPlace *spawnerFindFirst(void *list, s32 kind);
WaterPlace *spawnerFindNext(void *list);
s32 randomBetween(Random *random, s32 min, s32 max);
Water *wavesInit(Water *self, WaterPlace *place, s32 picture);
Water *wavesDelete(Water *self);
void wavesStep(Water *self);
void wavesPush(Water *self, s32 column, s32 row, s32 depth);
void heapNameNext(s32 tag);
void *objectNew(u32 size);
void *arrayNew(u32 size);
void objectFree(void *memory);
void arrayFree(void *memory);

void waterPlacesSeed(WaterPlaces *self);
BOOL waterPlacesIsInside(WaterPlaces *self, const WaterVisitor *visitor, const WaterPlace *place);

/* @implements main:0201EE44 ds waterPlacesMake */
void waterPlacesMake(WaterPlaces *self, void *places)
{
    WaterPlace *place;
    s32 picture;

    self->places = places;
    self->count = 0;
    place = spawnerFindFirst(places, WATER_KIND);
    while (place != NULL) {
        self->count++;
        place = spawnerFindNext(self->places);
    }
    picture = WATER_PICTURE;
    if (assetFind(WATER_PICTURE_OWN)) {
        picture = WATER_PICTURE_OWN;
    }
    if (self->count > 0) {
        s32 i;

        heapNameNext(0x22);
        self->waters = (Water **) arrayNew(self->count * sizeof(Water *));
        place = spawnerFindFirst(places, WATER_KIND);
        for (i = 0; place != NULL; i++) {
            Water *water;

            heapNameNext(0x22);
            water = (Water *) objectNew(sizeof(Water));
            if (water != NULL) {
                water = wavesInit(water, place, picture);
            }
            self->waters[i] = water;
            place = spawnerFindNext(self->places);
        }
    }
    waterPlacesSeed(self);
}

/* @implements main:0201EEE0 ds waterPlacesSeed */
void waterPlacesSeed(WaterPlaces *self)
{
    self->random.x = 0x03F1A78B2F45D307ULL;
    self->random.mul = 0x5D588B656C078965ULL;
    self->random.add = 0x269EC3ULL;
}

/* @implements main:0201EF10 ds waterPlacesDestroy */
WaterPlaces *waterPlacesDestroy(WaterPlaces *self)
{
    if (self->waters != NULL) {
        for (s32 i = 0; i < self->count; i++) {
            Water *water = self->waters[i];

            if (water != NULL) {
                wavesDelete(water);
                objectFree(water);
            }
            self->waters[i] = NULL;
        }
        arrayFree(self->waters);
        self->waters = NULL;
    }
    self->count = 0;
    return self;
}

/* @implements main:0201EF5C ds waterPlacesFind
   the water something is wholly over */
Water *waterPlacesFind(WaterPlaces *self, const WaterVisitor *visitor, WaterPlace **outPlace)
{
    WaterPlace *place = spawnerFindFirst(self->places, WATER_KIND);
    u32 i = 0;

    while (place != NULL) {
        if (waterPlacesIsInside(self, visitor, place)) {
            if (outPlace != NULL) {
                *outPlace = place;
            }
            return self->waters[i];
        }
        place = spawnerFindNext(self->places);
        i++;
    }
    return NULL;
}

/* @implements main:0201EFA8 ds waterPlacesIsInside */
BOOL waterPlacesIsInside(WaterPlaces *self, const WaterVisitor *visitor, const WaterPlace *place)
{
    fx32 half;
    fx32 middle;
    fx32 low;
    fx32 high;
    fx32 from;
    fx32 to;

    divideS32(place->height, 2);
    half = divideS32(place->width, 2);
    low = place->pos.x - half;
    high = place->pos.x + half;
    half = divideS32(visitor->size.x, 2);
    middle = FX_MulFunc(visitor->middle.x, 64 * FX_ONE);
    from = middle - half;
    to = middle + half;
    if (from < low || from > high || to < low || to > high) {
        return FALSE;
    }
    half = divideS32(place->depth, 2);
    low = place->pos.z - half;
    high = place->pos.z + half;
    half = divideS32(visitor->size.z, 2);
    middle = FX_MulFunc(visitor->middle.z, 64 * FX_ONE);
    from = middle - half;
    to = middle + half;
    if (from < low || from > high || to < low || to > high) {
        return FALSE;
    }
    return TRUE;
}

/* @implements main:0201F034 ds waterPlacesUpdate */
void waterPlacesUpdate(WaterPlaces *self)
{
    for (s32 i = 0; i < self->count; i++) {
        wavesStep(self->waters[i]);
    }
}

/* @implements main:0201F058 ds waterPlacesStir
   every 40 frames */
void waterPlacesStir(WaterPlaces *self)
{
    self->timer++;
    if (self->timer >= 40) {
        self->timer = 0;
        for (s32 i = 0; i < self->count; i++) {
            WaterGrid *grid = self->waters[i]->grid;
            s32 column = randomBetween(&self->random, 0, grid->columns - 1);
            s32 row = randomBetween(&self->random, 0, grid->rows - 1);

            wavesPush(self->waters[i], column, row, 40);
        }
    }
}

}
