/* dstrack.c: the tracks of the Nintendo DS cartridge, made into records of this game's own kinds: the
 * textures, the model, the objects, the map in the race display and the level's header. They come behind
 * the cartridge's own and change none of those. docs/ds/FORMATS.md describes the files read here.
 *
 * A track's lengths are the same in both games: 4096 there are 64 here, which is one unit of its. */
#include "dsshape.h"
#include "objectmap.h"
#include "actor.h"
#include "kinds.h"
#include "dstrack.h"
#include "dsdrive.h"
#include "dsracers.h"

/* what both programs are told apart by here */
#define TEXTS_ENGLISH 778
#define TEXTS_FRENCH 779
#define TEXTS_GERMAN 780
#define FIRST_RACES 0x0208CDE4          /* recordsFirstTotals: three halves for each track */
#define FIRST_LAPS 0x0208CE8C           /* recordsFirstLaps */
#define TRACK_VEHICLES 0x0208CF7C       /* trackVehicles: two bytes for each track */
#define ENTRY_SIZES 0x0208DAB8          /* objectRecordSizes: a half for each kind of place */

typedef struct TrackSource {
    s16 shape;                          /* files of that cartridge */
    s16 places;
    s16 name;                           /* number of its text */
    s8 number;                          /* there, among its tracks */
    u32 record;                         /* of its race, in the program (scenes[0] of trackRows) */
} TrackSource;

/* their headers are made from this level's */
#define TRACK_LIKE 5
#define HEADER_TUNE 0x52

/* new ones go to the end: their saved times are found by their place here */
static const TrackSource sTracks[] = {
    { 3594, 3596, 3587, 20, 0x0208D2E8 },  /* Thunder Cove */
    { 3614, 3598, 3588, 21, 0x0208D474 },  /* Meandering Mount */
    { 3637, 3600, 3589, 22, 0x0208D6B4 },  /* Splashdown Pass */
    { 3670, 3602, 3590, 23, 0x0208D8D0 }, /* Strangled Shrine */
};
#define TRACKS ((s32) (sizeof(sTracks) / sizeof(sTracks[0])))

s32 dstrack_count(void) {
    return ds_present() ? TRACKS : 0;
}

static void Put16(u8 *to, s32 value) {
    to[0] = value >> 8;
    to[1] = value;
}

/* ---- the name ----------------------------------------------------------------------------- */

const char *dstrack_name(s32 track, s32 language) {
    static const s16 sTexts[] = { TEXTS_ENGLISH, TEXTS_GERMAN, TEXTS_FRENCH, TEXTS_ENGLISH };
    char *name;
    s32 i;

    name = ds_text(sTexts[language], sTracks[track].name);
    if (sTexts[language] != TEXTS_FRENCH) {     /* the French names alone are in capitals */
        for (i = 1; name[0] != 0 && name[i] != 0; i++) {
            if (name[i - 1] != ' ' && name[i] >= 'A' && name[i] <= 'Z') {
                name[i] += 'a' - 'A';
            }
        }
    }
    return name;
}

/* ---- the scenery: flat pictures turned to the view ------------------------------------------ */

#define MODEL_TEXTURES 0x20             /* where a model says where its pictures begin */
#define MODEL_PART 0x30
#define SCENERY_LIKE 48                 /* the header of a tree of this game */
#define SCENERY_FINER 2                 /* texels for one of the cartridge's */
#define SCENERY_REACH 0x19A             /* the cylinder a racer runs into, 64 to a unit (spinner.cpp) */
#define SCENERY_SHADOW 0x1800           /* half as wide */

/* a kind of place that is a plant, and its model */
static const struct {
    u16 place;
    u16 model;
    u8 isSolid;                         /* one can run into it, it stands on the ground and has a shadow */
} sScenery[] = {
    { 0xB1, 0xFC9, 1 },                 /* a palm */
    { 0x8C, 0x38B, 1 },                 /* a bush with berries */
    { 0x2F, 0x895, 0 },                 /* flowers */
    { 0x8D, 0x385, 1 },                 /* a high palm */
};
#define SCENERIES ((s32) (sizeof(sScenery) / sizeof(sScenery[0])))
static s32 sSkyHeader;                  /* of an object that is their sky */

s32 dstrack_object_count(void) {
    return ds_present() ? SCENERIES + 1 : 0;
}

/* One of them: the texture has square texels, as the game's pictures do, so the cartridge's is stretched
 * to the shape of the model it lies on */
static void SceneryMake(s32 number) {
    DsFile file;
    SpriteHeader *header;
    Texture *texture;
    DkrImage *image;
    const u8 *part;
    const u8 *vertices;
    u32 *from;
    f32 box[4];                         /* left, right, bottom, top */
    f32 unit;
    f32 sum[4];
    f32 share;
    f32 u;
    f32 v;
    u32 colour;
    s32 size;
    s32 width;
    s32 height;
    s32 wide;
    s32 high;
    s32 x;
    s32 y;
    s32 i;
    s32 j;
    s32 texel;

    file = ds_file(number, TYPE_PLAIN);
    part = ds_part(&file, MODEL_PART, 1, 16);
    size = le16(ds_part(&file, 2, 1, 2)) != 0 ? 8 : 6;
    vertices = ds_part(&file, MODEL_PART + le32(part + 4), le16(part), size);
    box[0] = box[2] = 32767.0f;
    box[1] = box[3] = -32768.0f;
    for (i = 0; i < le16(part); i++) {
        for (j = 0; j < 2; j++) {
            box[j * 2] = MIN(box[j * 2], (s16) le16(vertices + i * size + j * 2));
            box[j * 2 + 1] = MAX(box[j * 2 + 1], (s16) le16(vertices + i * size + j * 2));
        }
    }
    from = dsshape_texels(&file, le32(ds_part(&file, MODEL_TEXTURES, 1, 4)), &width, &height);
    high = height * SCENERY_FINER;
    unit = (box[3] - box[2]) / high;
    wide = Round((box[1] - box[0]) / unit);

    texel = packCount(PACK_TEXTURE_3D);
    dkr_pack_begin(PACK_ID(PACK_TEXTURE_3D, texel));
    texture = dkr_pack_alloc(sizeof(Texture));
    image = dkr_image_new(wide, high);
    for (y = 0; y < high; y++) {
        for (x = 0; x < wide; x++) {
            u = (x + 0.5f) * width / wide - 0.5f;
            v = (y + 0.5f) * height / high - 0.5f;
            memset(sum, 0, sizeof(sum));
            for (i = 0; i < 4; i++) {
                s32 s = (s32) floorf(u) + (i & 1);
                s32 t = (s32) floorf(v) + (i >> 1);

                if (s < 0 || t < 0 || s >= width || t >= height) {
                    continue;
                }
                share = (1.0f - fabsf(u - s)) * (1.0f - fabsf(v - t));
                colour = from[t * width + s];
                share *= dkr_rgba_a(colour) / 255.0f;
                sum[0] += share * dkr_rgba_r(colour);
                sum[1] += share * dkr_rgba_g(colour);
                sum[2] += share * dkr_rgba_b(colour);
                sum[3] += share;
            }
            image->rgba[y * wide + x] = sum[3] < 0.5f ? 0 : dkr_rgba(Round(sum[0] / sum[3]), Round(sum[1] / sum[3]),
                                                                     Round(sum[2] / sum[3]), 255);
        }
    }
    dsshape_edges(image);
    texture->width = wide;
    texture->height = high;
    texture->format = FORMAT_CUT;
    texture->flags = TEX_CUT_OUT | TEX_CLAMP_S | TEX_CLAMP_T;
    texture->frames = 1 << 8;
    texture->image = image;
    dkr_pack_end(texture);
    free(from);

    i = packCount(PACK_SPRITE);
    dkr_pack_begin(PACK_ID(PACK_SPRITE, i));
    header = dkr_pack_alloc(sizeof(SpriteHeader) + 2);
    header->baseTexture = texel;
    header->frames = 1;
    header->x = Round(-box[0] / unit);
    header->y = Round(box[3] / unit);
    header->starts[1] = 1;
    dkr_pack_end(header);
    conv_scenery(SCENERY_LIKE, i, unit, 1.0f);      /* the shadow is as its place says */
}

/* ---- the sky and the fog --------------------------------------------------------------------- */

#define RECORD_BYTES 0x24               /* of a race's record: files, and where its fog is */
#define RECORD_SHAPE 0x10
#define RECORD_SKY 0x12
#define RECORD_PLACES 0x14
#define RECORD_FOG 0x20
#define FOG_BYTES 36                    /* a fog: how dense at each step, where it begins, its colour */
#define FOG_START 32
#define FOG_COLOUR 34
#define FOG_SHIFT 7                     /* trackDrawSetFog: the steps are 0x400 >> this */
#define FOG_UNIT (512.0f / 4096.0f * 64.0f)     /* 512 of the depths there to one of the fog's; ours */
#define SKY_LIKE 196                    /* the header of a sky of this game */
#define SKY_SCALE 400.0f                /* skyDraw in ../src/ds/tracks/trackParts.cpp */

static const u8 *RecordOf(s32 track) {
    const u8 *record;

    record = ds_program(sTracks[track].record, RECORD_BYTES);
    if (le16(record + RECORD_SHAPE) != sTracks[track].shape || le16(record + RECORD_PLACES) != sTracks[track].places
        || le16(record + RECORD_SKY) != le16(ds_program(sTracks[0].record, RECORD_BYTES) + RECORD_SKY)) {
        conv_stop("the record of DS track %d is another one's", track);
    }
    return record;
}

/* the colour goes into the header, where a level of this game has its fog's too */
static void FogMake(s32 track, FogTable *table, u8 *header) {
    const u8 *fog;
    s32 colour;
    s32 dense;
    s32 i;

    fog = ds_program(le32(RecordOf(track) + RECORD_FOG), FOG_BYTES);
    table->step = (0x400 >> FOG_SHIFT) * FOG_UNIT;
    table->from = le16(fog + FOG_START) * FOG_UNIT + table->step;
    for (i = 0; i < FOG_SHARES; i++) {
        dense = fog[i] & 0x7F;
        table->share[i] = (dense == 127 ? 128 : dense) / 128.0f;
    }
    colour = le16(fog + FOG_COLOUR);
    for (i = 0; i < 3; i++) {
        Put16(header + 0x3E + i * 2, (colour >> (i * 5) & 31) * 255 / 31);
    }
    Put16(header + 0x3A, 1018);         /* none by near and far, as fogClear */
    Put16(header + 0x3C, 1023);
}

/* ---- the objects -------------------------------------------------------------------------- */

/* kinds of the places there */
enum {
    PLACE_POINT = 0x37,                 /* of the racers' way: a line across the road */
    PLACE_WATER = 0x43,                 /* round the water that rises and falls: how it does */
    PLACE_CAMERA = 0x6A,
    PLACE_DRIVER = 0x6D,                /* where a computer racer crosses it, */
    PLACE_FLIER = 0x70,                 /* and one in a plane */
    PLACE_SILVER_COIN = 0x68,
    PLACE_COIN = 0x75,
    PLACE_GROUND_ZIPPER = 0x88,
    PLACE_WATER_ZIPPER,
    PLACE_AIR_ZIPPER,
    PLACE_BALLOON_RED = 0x93,
    PLACE_BALLOON_BLUE = 0x9A,
    PLACE_BALLOON_RAINBOW,
    PLACE_BALLOON_YELLOW,
    PLACE_BALLOON_GREEN = 0xB6,
    PLACE_LID,
    PLACE_START = 0xC1
};
#define PLACE_BYTES 20
#define PLACE_UNIT 64                   /* of its coordinates, to one of ours */
#define WHOLE_TURN 0x100000

/* the numbers of the same objects here */
#define OBJECT_CAMERA 18
#define OBJECT_START 20
#define OBJECT_CHECKPOINT 24
#define OBJECT_BALLOON 28
#define OBJECT_SLIDE 64                 /* moves a texture of the level */
#define OBJECT_COIN 83
#define OBJECT_AIR_ZIPPER 111
#define OBJECT_GROUND_ZIPPER 204
#define OBJECT_WATER_ZIPPER 208
#define OBJECT_SILVER_COIN 265
#define YAW_TURN 64                     /* a checkpoint's and a zipper's yaw: a whole turn */
#define SCENERY_ABOVE (0x333 / 64.0f)   /* from where the ground under a plant is looked for (spinner.cpp) */
#define ANY_VEHICLE 0xFF
#define RANGE_NEVER 1                   /* a place's range: nothing is made of it (spawner.cpp) */

/* A kind of place that is a thing this game has too. It keeps the looks it has here, but is as large as there, stands
 * where it does there and is met from as far (racing/ds/dsthings.c) */
#define PICTURE 1                       /* it is flat, stands on its place and is measured by what is not clear */
#define FLIP 2                          /* its pictures are in a file of their own */
#define GROUND 4                        /* it lies on the ground, which is looked for from so far above */
#define TURNED 8                        /* its own first value is its heading */
#define FLOATS 16
#define GROUND_ABOVE (0x4CD / 64.0f)
static const struct {
    u16 place;
    u16 object;
    u8 how;
    u16 file;                           /* its model there, */
    u16 pictures;
    s16 look;                           /* and which of the models it has here */
    s16 reach;                          /* of its sphere, 64 to a unit */
    s16 above;                          /* the sphere's middle, above its place */
    s16 shadow;                         /* half as wide */
    s8 own[4];
} sThings[] = {
    /* itemBalloon.cpp and pickup.cpp */
    { PLACE_BALLOON_BLUE, OBJECT_BALLOON, PICTURE, 0x3CD, 0, 0, 0x4CD, 0x4CD, 0x99A, { 0, 0, 64, 0 } },
    { PLACE_BALLOON_RED, OBJECT_BALLOON, PICTURE, 0x3D0, 0, 1, 0x4CD, 0x4CD, 0x99A, { 0, 1, 64, 0 } },
    { PLACE_BALLOON_GREEN, OBJECT_BALLOON, PICTURE, 0x3CE, 0, 2, 0x4CD, 0x4CD, 0x99A, { 0, 2, 64, 0 } },
    { PLACE_BALLOON_YELLOW, OBJECT_BALLOON, PICTURE, 0x3CF, 0, 3, 0x4CD, 0x4CD, 0x99A, { 0, 3, 64, 0 } },
    { PLACE_BALLOON_RAINBOW, OBJECT_BALLOON, PICTURE, 0x432, 0, 4, 0x4CD, 0x4CD, 0x99A, { 0, 4, 64, 0 } },
    /* coin.cpp */
    { PLACE_SILVER_COIN, OBJECT_SILVER_COIN, PICTURE, 0x3B0, 0, 0, 0x333, 0x4CD, 0x99A, { 0 } },
    /* noisyProp.cpp; the last of its own: only for planes */
    { PLACE_GROUND_ZIPPER, OBJECT_GROUND_ZIPPER, GROUND | TURNED, 0x41B, 0, 0, 0x800, 0, 0, { 0, 64, 0, 1 } },
    { PLACE_WATER_ZIPPER, OBJECT_WATER_ZIPPER, TURNED, 0x3FD, 0, 0, 0xB33, 0, 0, { 0, 64, 0, 0 } },
    { PLACE_AIR_ZIPPER, OBJECT_AIR_ZIPPER, TURNED, 0x375, 0, 0, 0x99A, 0, 0, { 0, 64, 0, 1 } },
    /* flatprop.cpp: a torch's flame, sixteen pictures in as many frames; and a buoy */
    { 0x5B, 61, PICTURE | FLIP, 0x475, 0xB38, 0, 0, 0, 0, { 256 / 16 / 2, 64, 0, 0 } },
    { 0x8B, 108, PICTURE | FLOATS, 0x47A, 0, 0, 0, 0, 0, { 0, 64, 0, 1 } },
    /* turntable.cpp: a log */
    { 0xD8, 70, 0, 0x3A0, 0, 0, 0, 0, 0, { 0, 64, 0, 1 } },
};
#define THINGS ((s32) (sizeof(sThings) / sizeof(sThings[0])))
static struct {
    f32 scale;                          /* of its header's */
    f32 up;                             /* where its place is here above the place there */
    f32 width;                          /* there */
    f32 height;
} sSizes[THINGS];
#define CHECKPOINT_LAST 0xFF            /* cent_18 of all of them */

#define POINTS 62                       /* and one more: the game has room for 64 */
#define LANES 4
#define WAYS 3
#define LANE_FARTHEST 127
#define SCALE_MOST 255
#define SCALE_LEAST 64
#define APART 600.0f                    /* two ways that far from each other are not one road */

typedef struct Place {
    s32 kind;
    s32 range;                          /* how near the game must come for it to be there */
    f32 x;
    f32 y;
    f32 z;
    u32 at;                             /* of its record */
    u32 links;                          /* of its list, 0: none */
    const u8 *own;                      /* its own values */
} Place;

typedef struct Places {
    DsFile file;
    Place *place;
    s32 count;
} Places;

/* where a computer racer crosses a line, on each way */
typedef struct Crossing {
    s32 there;
    f32 x;
    f32 y;
    f32 z;
    f32 room;                           /* how far one may keep to a side */
    s32 choice;                         /* what comes after the way's end: 2 way 0, 3 way 1 */
} Crossing;

typedef struct RacePoint {
    const Place *place;
    f32 heading;                        /* radians, 0 towards -z, on to -x */
    Crossing ways[2][WAYS];             /* drivers', fliers' */
} RacePoint;

typedef struct MapWriter {
    u8 *bytes;
    s32 size;
    s32 room;
} MapWriter;

static Places PlacesRead(s32 number) {
    Places places;
    const u8 *from;
    u32 at;
    s32 i;

    places.file = ds_file(number, TYPE_PLAIN);
    places.count = le32(ds_part(&places.file, 0, 1, 4));
    if (places.count <= 0 || places.count > 0x1000) {
        conv_stop("file %d of the DS cartridge has %d places", number, places.count);
    }
    places.place = calloc(places.count, sizeof(Place));
    if (places.place == NULL) {
        conv_stop("out of memory");
    }
    at = 4;
    for (i = 0; i < places.count; i++) {
        from = ds_part(&places.file, at, 1, PLACE_BYTES);
        places.place[i].kind = le16(from);
        places.place[i].range = (s16) le16(from + 4);
        places.place[i].at = at;
        places.place[i].links = le16(from + 2) != 0 ? le16(from + 2) + 4 : 0;
        places.place[i].x = (f32) (s32) le32(from + 8) / PLACE_UNIT;
        places.place[i].y = (f32) (s32) le32(from + 12) / PLACE_UNIT;
        places.place[i].z = (f32) (s32) le32(from + 16) / PLACE_UNIT;
        places.place[i].own = from + PLACE_BYTES;
        at += (s16) le16(ds_program(ENTRY_SIZES + le16(from) * 2, 2));
        if (at > places.file.size) {
            conv_stop("file %d of the DS cartridge ends inside a place", number);
        }
    }
    return places;
}

/* the places that come after one, i counted from 0; NULL behind the last */
static const Place *PlaceAfter(const Places *places, const Place *place, s32 i) {
    const u8 *list;
    s32 before;
    s32 j;

    if (place->links == 0) {
        return NULL;
    }
    list = ds_part(&places->file, place->links, 1, 4);
    before = le16(list);
    if (i >= le16(list + 2)) {
        return NULL;
    }
    list = ds_part(&places->file, place->links + 4 + (before + i) * 4, 1, 4);
    for (j = 0; j < places->count; j++) {
        if (places->place[j].at == le32(list) + 4) {
            return &places->place[j];
        }
    }
    conv_stop("file %d of the DS cartridge has a place that leads nowhere", places->file.number);
}

/* The lines across the road in their order, from the start line on, and the crossings of each */
static s32 PointsRead(const Places *places, RacePoint *points) {
    const Place *place;
    const Place *next;
    Crossing *crossing;
    s32 count;
    s32 way;
    s32 i;

    place = NULL;
    for (i = 0; i < places->count; i++) {
        if (places->place[i].kind == PLACE_POINT && le32(places->place[i].own + 4) == 1) {
            place = &places->place[i];
        }
    }
    if (place == NULL) {
        conv_stop("file %d of the DS cartridge has no start line", places->file.number);
    }
    memset(points, 0, POINTS * sizeof(RacePoint));
    for (count = 0; place != NULL && (count == 0 || place != points[0].place); count++) {
        if (count == POINTS) {
            conv_stop("file %d of the DS cartridge has more than %d lines across its road", places->file.number, POINTS);
        }
        points[count].place = place;
        points[count].heading = (f32) (s32) le32(place->own) / WHOLE_TURN * 2.0f * (f32) M_PI;
        next = NULL;
        for (i = 0; PlaceAfter(places, place, i) != NULL; i++) {
            const Place *after = PlaceAfter(places, place, i);

            if (after->kind == PLACE_POINT && next == NULL) {
                next = after;
            }
            if (after->kind != PLACE_DRIVER && after->kind != PLACE_FLIER) {
                continue;
            }
            way = (s32) le32(after->own) % 100;
            if (way >= WAYS) {
                conv_stop("file %d of the DS cartridge has a way %d", places->file.number, way);
            }
            crossing = &points[count].ways[after->kind == PLACE_FLIER][way];
            crossing->there = TRUE;
            crossing->x = after->x;
            crossing->y = after->y;
            crossing->z = after->z;
            crossing->room = (f32) (s32) le32(after->own + 4) / PLACE_UNIT;
            crossing->choice = le32(after->own + 8);
        }
        if (!points[count].ways[0][0].there || !points[count].ways[1][0].there) {
            conv_stop("file %d of the DS cartridge has a line nobody crosses", places->file.number);
        }
        place = next;
    }
    if (place == NULL || count < 4) {
        conv_stop("file %d of the DS cartridge has a road that does not come back", places->file.number);
    }
    return count;
}

/* how far along a line to the right a crossing lies from way 0's */
static f32 CrossingSide(const RacePoint *point, s32 flies, s32 way) {
    const Crossing *ways;

    ways = point->ways[flies];
    return (ways[way].x - ways[0].x) * cosf(point->heading) - (ways[way].z - ways[0].z) * sinf(point->heading);
}

/* the way a racer of a way is on at a line: its own, or the one that it went over to where it ended */
static s32 WayAt(const RacePoint *points, s32 count, s32 at, s32 flies, s32 way) {
    s32 i;

    if (way == 0 || points[at].ways[flies][way].there) {
        return way;
    }
    for (i = 1; i < count; i++) {
        const Crossing *last = &points[(at + count - i) % count].ways[flies][way];

        if (last->there) {
            return last->choice == 3 && way > 1 ? WayAt(points, count, at, flies, 1) : 0;
        }
    }
    return 0;
}

/* That cartridge's drivers steer towards a crossing and pass it anywhere, so those of a side way need not
 * lie on the line the main one crosses. Here all lanes of a checkpoint do: a side way gets the place where
 * it meets that line, the nearest to its own */
#define WAY_REACH 4                     /* crossings before and after that it is looked for between */

static void WaysOntoLines(RacePoint *points, s32 count, s32 flies) {
    Crossing made[POINTS];
    const Crossing *line;
    const Crossing *own;
    const Crossing *from;
    const Crossing *to;
    f32 before;
    f32 after;
    f32 part;
    f32 x;
    f32 z;
    f32 off;
    f32 least;
    s32 way;
    s32 at;
    s32 i;
    s32 j;

    for (way = 1; way < WAYS; way++) {
        for (i = 0; i < count; i++) {
            line = &points[i].ways[flies][0];
            own = &points[i].ways[flies][way];
            made[i] = *own;
            least = -1.0f;
            for (j = -WAY_REACH; j < WAY_REACH && own->there; j++) {
                at = (i + j + count) % count;
                from = &points[at].ways[flies][WayAt(points, count, at, flies, way)];
                at = (at + 1) % count;
                to = &points[at].ways[flies][WayAt(points, count, at, flies, way)];
                before = (from->x - line->x) * sinf(points[i].heading) + (from->z - line->z) * cosf(points[i].heading);
                after = (to->x - line->x) * sinf(points[i].heading) + (to->z - line->z) * cosf(points[i].heading);
                if (before < 0.0f || after > 0.0f || before == after) {     /* a racer goes over it this way round */
                    continue;
                }
                part = before / (before - after);
                x = from->x + (to->x - from->x) * part;
                z = from->z + (to->z - from->z) * part;
                off = sqrtf((x - own->x) * (x - own->x) + (z - own->z) * (z - own->z));
                if (least < 0.0f || off < least) {
                    least = off;
                    made[i].x = x;
                    made[i].y = from->y + (to->y - from->y) * part;
                    made[i].z = z;
                }
            }
        }
        for (i = 0; i < count; i++) {
            points[i].ways[flies][way] = made[i];
        }
    }
}

/* Its drivers do not mind a crossing's height either, and some are far above the road. So each gets the
 * height of a ground there: of several, one over the other, those that make the way as level as can be */
#define LAYERS 6
#define LAYER_APART 40.0f
#define LAYER_OFF 0.25f                 /* what it counts to be off from the crossing's own height */
#define CROSSING_ABOVE 60.0f            /* so much is no mistake */

static void WaysOntoGround(RacePoint *points, s32 count, const Ground *ground) {
    f32 heights[POINTS][LAYERS];
    f32 costs[POINTS][LAYERS];
    s8 came[POINTS][LAYERS];
    s32 layers[POINTS];
    Crossing *crossing;
    f32 cost;
    f32 top;
    s32 way;
    s32 found;
    s32 best;
    s32 i;
    s32 j;
    s32 k;

    for (way = 0; way < WAYS; way++) {
        for (i = 0; i < count; i++) {
            found = WayAt(points, count, i, 0, way);
            crossing = &points[i].ways[0][found];
            layers[i] = 0;
            for (top = 30000.0f; layers[i] < LAYERS && found == way; layers[i]++) {
                top = dsshape_ground_under(ground, crossing->x, crossing->z, top);
                if (top == NO_GROUND) {
                    break;
                }
                heights[i][layers[i]] = top;
                top -= LAYER_APART;
            }
            if (layers[i] == 0) {           /* none there, or done with another way */
                heights[i][layers[i]++] = crossing->y;
            }
            for (j = 0; j < layers[i]; j++) {
                costs[i][j] = 0.0f;
                came[i][j] = 0;
                for (k = 0; i > 0 && k < layers[i - 1]; k++) {
                    cost = costs[i - 1][k] + fabsf(heights[i][j] - heights[i - 1][k]);
                    if (k == 0 || cost < costs[i][j]) {
                        costs[i][j] = cost;
                        came[i][j] = k;
                    }
                }
                costs[i][j] += LAYER_OFF * fabsf(heights[i][j] - crossing->y);
            }
        }
        best = 0;
        for (j = 1; j < layers[count - 1]; j++) {
            if (costs[count - 1][j] < costs[count - 1][best]) {
                best = j;
            }
        }
        for (i = count - 1; i >= 0; i--) {
            crossing = &points[i].ways[0][way];
            if (crossing->there && fabsf(heights[i][best] - crossing->y) > CROSSING_ABOVE) {
                crossing->y = heights[i][best];
            }
            best = came[i][best];
        }
    }
}

/* A checkpoint can tell its racers to pass so far to its sides and no farther. A way that leaves the
 * others by more is not taken: from where it leaves them to where it is back */
static void WaysCut(RacePoint *points, s32 count, s32 flies) {
    f32 most;
    s32 way;
    s32 i;
    s32 j;

    most = 2.0f * LANE_FARTHEST * SCALE_MOST * 2.0f / 64.0f;
    for (way = 1; way < WAYS; way++) {
        for (i = 0; i < count; i++) {
            if (!points[i].ways[flies][way].there || fabsf(CrossingSide(&points[i], flies, way)) < most) {
                continue;
            }
            for (j = i; points[j].ways[flies][way].there && fabsf(CrossingSide(&points[j], flies, way)) > APART;
                 j = (j + count - 1) % count) {
                if (j != i) {
                    points[j].ways[flies][way].there = FALSE;
                }
            }
            for (j = (i + 1) % count; points[j].ways[flies][way].there
                 && fabsf(CrossingSide(&points[j], flies, way)) > APART; j = (j + 1) % count) {
                points[j].ways[flies][way].there = FALSE;
            }
            points[i].ways[flies][way].there = FALSE;
        }
    }
}

static void *EntryAdd(MapWriter *map, s32 object, s32 size, f32 x, f32 y, f32 z) {
    ObjectEntry *entry;

    if (map->size + size > map->room) {
        conv_stop("a DS track has too many objects");
    }
    entry = (ObjectEntry *) (map->bytes + map->size);
    map->size += size;
    entry->objectId = object;
    entry->size = size | (object >> 8) << 7;
    entry->x = Round(x);
    entry->y = Round(y);
    entry->z = Round(z);
    return entry;
}

static u8 YawOf(f32 heading) {
    return Round(heading / (2.0f * (f32) M_PI) * YAW_TURN) & 0xFF;
}

/* A line across the road becomes a checkpoint: in the middle of its crossings, turned as the line is,
 * and wide enough for them. The four paths take the ways in turn; those on one way keep apart from
 * each other. at: the line; -1: the start line itself, which ends the lap, between the last and the
 * first crossings */
static CheckpointEntry *CheckpointAdd(MapWriter *map, const RacePoint *points, s32 count, s32 at, s32 flies) {
    CheckpointEntry *entry;
    const RacePoint *point;
    f32 side[LANES];
    f32 up[LANES];
    f32 least;
    f32 most;
    f32 x;
    f32 y;
    f32 z;
    f32 unit;
    f32 along;
    f32 from;
    f32 to;
    s32 ways[LANES];
    s32 before[LANES];
    s32 scale;
    s32 on;
    s32 rank;
    s32 i;
    s32 j;

    point = &points[MAX(at, 0)];
    x = 0.0f;
    y = 0.0f;
    z = 0.0f;
    for (i = 0; i < LANES; i++) {
        ways[i] = WayAt(points, count, MAX(at, 0), flies, i % WAYS);
    }
    for (i = 0; i < LANES; i++) {
        const Crossing *here = &point->ways[flies][ways[i]];
        f32 px = here->x;
        f32 py = here->y;
        f32 pz = here->z;

        if (at < 0) {                   /* where the way from the last crossing meets the line */
            const Crossing *last;

            before[i] = WayAt(points, count, count - 1, flies, i % WAYS);
            last = &points[count - 1].ways[flies][before[i]];
            from = (last->x - point->place->x) * sinf(point->heading) + (last->z - point->place->z) * cosf(point->heading);
            to = (px - point->place->x) * sinf(point->heading) + (pz - point->place->z) * cosf(point->heading);
            along = from - to != 0.0f ? from / (from - to) : 1.0f;
            px = last->x + (px - last->x) * along;
            py = last->y + (py - last->y) * along;
            pz = last->z + (pz - last->z) * along;
        }
        if (i == 0) {
            x = px;
            y = py;
            z = pz;
        }
        on = 0;
        rank = 0;
        for (j = 0; j < LANES; j++) {
            if (ways[j] == ways[i]) {
                on++;
                rank += j < i;
            }
        }
        side[i] = (px - x) * cosf(point->heading) - (pz - z) * sinf(point->heading);
        side[i] += (rank - (on - 1) * 0.5f) * here->room * 0.5f;
        up[i] = py - y;
    }
    least = MIN(MIN(side[0], side[1]), MIN(side[2], side[3]));
    most = MAX(MAX(side[0], side[1]), MAX(side[2], side[3]));
    unit = (least + most) * 0.5f;
    x += unit * cosf(point->heading);
    z -= unit * sinf(point->heading);
    for (i = 0; i < LANES; i++) {
        side[i] -= unit;
    }
    scale = Round((most - least) * 0.5f / 64.0f * 32.0f);     /* the farthest at 64 */
    scale = MAX(SCALE_LEAST, MIN(SCALE_MOST, scale));
    unit = scale * 2.0f / 64.0f;

    entry = EntryAdd(map, OBJECT_CHECKPOINT, sizeof(CheckpointEntry), x, y, z);
    entry->scale = scale;
    entry->number = at < 0 ? count : at;
    entry->yaw = YawOf(point->heading);
    for (i = 0; i < LANES; i++) {
        entry->offsetX[i] = MAX(-LANE_FARTHEST, MIN(LANE_FARTHEST, Round(side[i] / unit)));
        entry->offsetY[i] = MAX(-LANE_FARTHEST, MIN(LANE_FARTHEST, Round(up[i] / unit)));
    }
    entry->cent_18 = CHECKPOINT_LAST;
    entry->path = flies;
    return entry;
}

#define CURVE_STEPS 16
#define LANE_ABOVE 30.0f                /* the least a lane keeps above the ground */
#define LANE_UNDER 120.0f               /* ground so far above a lane is another road, over it */

static f32 CurveAt(const f32 *points, f32 t) {
    return points[1] + 0.5f * t * (points[2] - points[0]
                                   + t * (2.0f * points[0] - 5.0f * points[1] + 4.0f * points[2] - points[3]
                                          + t * (3.0f * (points[1] - points[2]) + points[3] - points[0])));
}

/* whether a lane is high enough where node i has a say: between two before it and the one after the next */
static s32 LaneIsClear(const f32 *up, f32 (*under)[CURVE_STEPS + 1], s32 count, s32 i) {
    f32 y[4];
    s32 at;
    s32 j;
    s32 k;
    s32 step;

    for (k = -2; k <= 1; k++) {
        at = (i + k + count) % count;
        for (j = 0; j < 4; j++) {
            y[j] = up[(at + count - 1 + j) % count];
        }
        for (step = 0; step <= CURVE_STEPS; step++) {
            if (under[at][step] != NO_GROUND && CurveAt(y, (f32) step / CURVE_STEPS) < under[at][step] + LANE_ABOVE - 1.0f) {
                return FALSE;
            }
        }
    }
    return TRUE;
}

/* What has been lifted goes down again as far as it can. Entry: the lane's heights, those it had, the
 * ground under it */
static void LaneLower(f32 *up, const f32 *was, f32 (*under)[CURVE_STEPS + 1], s32 count) {
    f32 by;
    f32 old;
    s32 changed;
    s32 round;
    s32 i;

    for (by = 32.0f; by >= 2.0f; by *= 0.5f) {
        changed = TRUE;
        for (round = 0; round < 32 && changed; round++) {
            changed = FALSE;
            for (i = 0; i < count; i++) {
                old = up[i];
                if (old - by < was[i]) {
                    continue;
                }
                up[i] = old - by;
                if (LaneIsClear(up, under, count, i)) {
                    changed = TRUE;
                } else {
                    up[i] = old;
                }
            }
        }
    }
}

/* A computer racer nobody sees glides along its lane's curve, and drives on from there when it comes
 * into view: so no part of the curve may lie in the ground. Each place that does lifts the lane at the
 * checkpoints before and after it, the nearer one more */
static void LanesLift(const Ground *ground, CheckpointEntry **entries, s32 count) {
    f32 x[4];
    f32 y[4];
    f32 z[4];
    f32 *up;
    f32 *was;
    f32 (*grounds)[CURVE_STEPS + 1];
    f32 yaw;
    f32 unit;
    f32 under;
    f32 low;
    f32 t;
    s32 lane;
    s32 pass;
    s32 i;
    s32 j;
    s32 step;

    up = calloc(count, sizeof(f32));
    was = calloc(count, sizeof(f32));
    grounds = calloc(count, sizeof(*grounds));
    if (up == NULL || was == NULL || grounds == NULL) {
        conv_stop("out of memory");
    }
    for (lane = 0; lane < LANES; lane++) {
        for (i = 0; i < count; i++) {
            up[i] = entries[i]->common.y + entries[i]->offsetY[lane] * (entries[i]->scale * 2.0f / 64.0f);
            was[i] = up[i];
        }
        for (pass = 0; pass < 8; pass++) {
            for (i = 0; i < count; i++) {
                for (j = 0; j < 4; j++) {
                    const CheckpointEntry *entry = entries[(i + count - 1 + j) % count];

                    yaw = entry->yaw * 2.0f * (f32) M_PI / YAW_TURN;
                    unit = entry->scale * 2.0f / 64.0f * entry->offsetX[lane];
                    x[j] = entry->common.x + unit * cosf(yaw);
                    y[j] = up[(i + count - 1 + j) % count];
                    z[j] = entry->common.z - unit * sinf(yaw);
                }
                for (step = 0; step <= CURVE_STEPS; step++) {
                    t = (f32) step / CURVE_STEPS;
                    y[1] = up[i];
                    y[2] = up[(i + 1) % count];
                    under = dsshape_ground_under(ground, CurveAt(x, t), CurveAt(z, t), CurveAt(y, t) + LANE_UNDER);
                    grounds[i][step] = under;
                    low = under + LANE_ABOVE - CurveAt(y, t);
                    if (under != NO_GROUND && low > 0.5f) {
                        low /= (1.0f - t) * (1.0f - t) + t * t;
                        up[i] += low * (1.0f - t);
                        up[(i + 1) % count] += low * t;
                    }
                }
            }
        }
        LaneLower(up, was, grounds, count);
        for (i = 0; i < count; i++) {
            unit = entries[i]->scale * 2.0f / 64.0f;
            entries[i]->offsetY[lane] = MAX(-LANE_FARTHEST, MIN(LANE_FARTHEST, Round((up[i] - entries[i]->common.y) / unit)));
        }
    }
    free(up);
    free(was);
    free(grounds);
}

/* what a model there reaches to */
static void ThingBox(s32 number, f32 *box) {
    DsFile file;
    const u8 *part;
    const u8 *vertex;
    s32 size;
    s32 axis;
    s32 i;
    s32 j;

    file = ds_file(number, DS_ANY_TYPE);
    part = ds_part(&file, MODEL_PART, 1, 16);
    size = le16(ds_part(&file, 2, 1, 2)) != 0 ? 8 : 6;
    vertex = ds_part(&file, MODEL_PART + le32(part + 4), le16(part), size);
    box[0] = box[2] = 32767.0f;
    box[1] = box[3] = -32768.0f;
    for (i = 0; i < le16(part); i++) {
        for (j = 0; j < 2; j++) {
            axis = j == 1 && (s16) le16(vertex + 4) != 0 && number == 0x41B ? 2 : j;    /* that one lies on the ground */
            box[j * 2] = MIN(box[j * 2], (s16) le16(vertex + i * size + axis * 2));
            box[j * 2 + 1] = MAX(box[j * 2 + 1], (s16) le16(vertex + i * size + axis * 2));
        }
    }
}

/* the part of its pictures that is not clear, as billboardDraw stands them on their place */
static void ThingSeen(s32 number, s32 pictures, s32 flips, f32 *box) {
    DsFile file;
    u32 *texels;
    f32 seen[4];
    f32 width;
    f32 height;
    u32 at;
    s32 count;
    s32 w;
    s32 h;
    s32 i;
    s32 x;
    s32 y;

    file = ds_file(flips ? pictures : number, DS_ANY_TYPE);
    at = flips ? 0 : le32(ds_part(&file, MODEL_TEXTURES, 1, 4));
    count = flips ? le16(ds_part(&file, 0, 1, 2)) : 1;
    seen[0] = seen[2] = 1.0f;
    seen[1] = seen[3] = 0.0f;
    for (i = 0; i < count; i++) {
        texels = dsshape_texels_of(&file, at, i, &w, &h);
        for (y = 0; y < h; y++) {
            for (x = 0; x < w; x++) {
                if (dkr_rgba_a(texels[y * w + x]) >= 128) {
                    seen[0] = MIN(seen[0], (f32) x / w);
                    seen[1] = MAX(seen[1], (f32) (x + 1) / w);
                    seen[2] = MIN(seen[2], (f32) y / h);
                    seen[3] = MAX(seen[3], (f32) (y + 1) / h);
                }
            }
        }
        free(texels);
    }
    width = box[1] - box[0];
    height = box[3] - box[2];
    box[0] = (seen[0] - 0.5f) * width;
    box[1] = (seen[1] - 0.5f) * width;
    box[2] = (1.0f - seen[3]) * height;
    box[3] = (1.0f - seen[2]) * height;
}

/* how large each thing must be here to be as large as there */
static void ThingsMeasure(void) {
    f32 there[4];
    f32 here[4];
    f32 scale;
    s32 header;
    s32 model;
    s32 count;
    s32 i;

    for (i = 0; i < THINGS; i++) {
        ThingBox(sThings[i].file, there);
        sSizes[i].width = there[1] - there[0];
        sSizes[i].height = there[3] - there[2];
        header = conv_kind_header(sThings[i].object);
        model = conv_header_model(header, sThings[i].look, &scale, &count);
        if (sThings[i].how & PICTURE) {
            ThingSeen(sThings[i].file, sThings[i].pictures, sThings[i].how & FLIP, there);
            conv_sprite_box(model, here);
            sSizes[i].scale = (there[3] - there[2]) / (here[3] - here[2]) / scale;
            sSizes[i].up = there[2] - here[2] * scale * sSizes[i].scale;
        } else if (sThings[i].how & GROUND) {
            sSizes[i].scale = 1.0f;     /* it is drawn as a shadow, as wide as that is */
        } else {
            conv_object_box(model, here);
            sSizes[i].scale = (there[1] - there[0]) / (here[1] - here[0]) / scale;
        }
    }
}

static void ThingAdd(MapWriter *map, const Place *place, s32 i, const Ground *ground, s32 number) {
    DsThingEntry *thing;
    f32 y;
    f32 under;

    y = place->y;
    if (sThings[i].how & GROUND) {
        under = dsshape_ground_under(ground, place->x, place->z, y + GROUND_ABOVE);
        y = under == NO_GROUND ? y + GROUND_ABOVE : under;
    }
    thing = EntryAdd(map, sThings[i].object, sizeof(DsThingEntry), place->x, y + sSizes[i].up, place->z);
    memcpy(thing->own, sThings[i].own, sizeof(thing->own));
    if (sThings[i].how & TURNED) {
        thing->own[2] = YawOf((f32) (s32) le32(place->own) / WHOLE_TURN * 2.0f * (f32) M_PI);
    }
    thing->scale = Round(sSizes[i].scale * 4096.0f);
    thing->reach = sThings[i].reach;
    thing->above = Round((y - thing->common.y) * PLACE_UNIT) + sThings[i].above;
    thing->shadow = sThings[i].shadow;
    if (sThings[i].how & GROUND) {
        thing->shadow = Round(sSizes[i].width * PLACE_UNIT / 2);
    }
    if (sThings[i].how & FLOATS) {
        thing->own[2] = number % 12;    /* they do not all look in the same frame */
        thing->reach = Round(sSizes[i].height * PLACE_UNIT);
        thing->above = Round(sSizes[i].up * PLACE_UNIT);
    }
}

#define FLIGHT_NODE 12                  /* the kind of a path's first place, and of those behind it */
#define FLIGHT_START 200                /* the path's number (racing/raceintro.cpp) */
#define FLIGHT_NODES 32
#define FLIGHT_KEYS 100                 /* the most a map gets: a key's order is a signed byte */
#define VIEW_ABOVE 130.0f               /* the road, for the flight round the track */
#define FLIGHT_LIKE 4                   /* a level that has both flights */
#define CUTSCENE_START 0
#define CUTSCENE_VIEW 1                 /* as the menu loads a level */

/* a key of the same flight, from a level that has them all: the first or a later one */
static const ActorKey *KeyLike(s32 cutscene, s32 first) {
    const u8 *header;
    const ObjectMap *map;
    const ObjectEntry *entry;
    const ActorKey *key;
    s32 at;

    header = conv_level_header(FLIGHT_LIKE);
    map = packFile(PACK_OBJECT_MAP, header[0xBA] << 8 | header[0xBB]);
    for (at = 0; at < map->size; at += mapEntrySize(entry)) {
        entry = (const ObjectEntry *) ((const u8 *) map->entries + at);
        key = (const ActorKey *) entry;
        if (mapEntrySize(entry) == sizeof(ActorKey) && key->cutscene == cutscene && (key->order == 0) == first) {
            return key;
        }
    }
    conv_stop("level %d has no camera's flight %d", FLIGHT_LIKE, cutscene);
    return NULL;
}

/* radians to a key's angle: 256 are a turn */
static u8 KeyAngle(f32 angle) {
    return Round(angle / (2.0f * (f32) M_PI) * 256.0f) & 0xFF;
}

static ActorKey *KeyAdd(MapWriter *map, const ActorKey *like, s32 order, f32 x, f32 y, f32 z) {
    ActorKey *key;

    key = EntryAdd(map, like->common.objectId, sizeof(ActorKey), x, y, z);
    memcpy((u8 *) key + sizeof(ObjectEntry), (const u8 *) like + sizeof(ObjectEntry),
           sizeof(ActorKey) - sizeof(ObjectEntry));
    key->common.size = like->common.size;       /* (with the number's ninth bit) */
    key->order = order;
    key->roll = 0;
    key->pitch = 0;
    return key;
}

/* the places of the path with a number, 64 to a unit; round: whether it ends where it begins */
static s32 PathRead(const Places *places, s32 path, DsVec *nodes, s32 most, s32 *round) {
    const Place *first;
    const Place *place;
    s32 count;
    s32 i;

    first = NULL;
    for (i = 0; i < places->count && first == NULL; i++) {
        if (places->place[i].kind == FLIGHT_NODE && le32(places->place[i].own) == (u32) path) {
            first = &places->place[i];
        }
    }
    place = first;
    for (count = 0; place != NULL && (count == 0 || place != first); count++, place = PlaceAfter(places, place, 0)) {
        if (count >= most) {
            conv_stop("file %d of the DS cartridge has a path %d without an end", places->file.number, path);
        }
        nodes[count] = (DsVec) { le32(place->own - 12), le32(place->own - 8), le32(place->own - 4) };
    }
    if (count < 4) {
        conv_stop("file %d of the DS cartridge has no path %d", places->file.number, path);
    }
    *round = place != NULL;
    return count;
}

/* what bends the camera's way to the start of a race, 64 to a unit (racing/ds/dscamera.c) */
static s32 FlightRead(const Places *places, s32 track, DsVec *nodes) {
    s32 round;
    s32 count;

    count = PathRead(places, FLIGHT_START, nodes, FLIGHT_NODES, &round);
    if (round) {
        conv_stop("DS track %d has a flight without an end", track);
    }
    return count;
}

s32 conv_ds_path(s32 file, s32 path, f32 (*nodes)[3], s32 most) {
    DsVec read[FLIGHT_NODES];
    Places places;
    s32 round;
    s32 count;
    s32 i;

    places = PlacesRead(file);
    count = PathRead(&places, path, read, MIN(most, FLIGHT_NODES), &round);
    if (!round) {
        conv_stop("the path %d in file %d of the DS cartridge does not go round", path, file);
    }
    for (i = 0; i < count; i++) {
        nodes[i][0] = read[i].x / (f32) PLACE_UNIT;
        nodes[i][1] = read[i].y / (f32) PLACE_UNIT;
        nodes[i][2] = read[i].z / (f32) PLACE_UNIT;
    }
    free(places.place);
    return count;
}

static void FlightsMake(const Places *places, const RacePoint *points, s32 count, s32 track, s32 number) {
    const Crossing *crossing;
    DsVec nodes[FLIGHT_NODES];
    ObjectMap *made;
    ActorKey *key;
    MapWriter map;
    f32 x;
    f32 y;
    f32 z;
    s32 i;

    map.room = (count + 1) * sizeof(ActorKey);
    map.size = 0;
    map.bytes = calloc(map.room, 1);
    if (map.bytes == NULL) {
        conv_stop("out of memory");
    }
    FlightRead(places, track, nodes);           /* the camera's object: it goes its own way */
    KeyAdd(&map, KeyLike(CUTSCENE_START, TRUE), 0, nodes[0].x / PLACE_UNIT, nodes[0].y / PLACE_UNIT, nodes[0].z / PLACE_UNIT);

    if (count > FLIGHT_KEYS) {
        conv_stop("DS track %d is too long for a flight", track);
    }
    for (i = 0; i < count; i++) {
        crossing = &points[i].ways[0][0];
        x = crossing->there ? crossing->x : points[i].place->x;
        y = crossing->there ? crossing->y : points[i].place->y;
        z = crossing->there ? crossing->z : points[i].place->z;
        key = KeyAdd(&map, KeyLike(CUTSCENE_VIEW, i == 0), i, x, y + VIEW_ABOVE, z);
        key->turnMode = TURN_ALONG_PATH;
        key->loopTo = i == count - 1 ? 0 : -1;
    }

    dkr_pack_begin(PACK_ID(PACK_OBJECT_MAP, number));
    made = dkr_pack_alloc(sizeof(ObjectMap) + map.size);
    made->size = map.size;
    memcpy(made->entries, map.bytes, map.size);
    dkr_pack_end(made);
    free(map.bytes);
}

/* ---- the textures that slide ---------------------------------------------------------------- */

#define SHAPE_PICTURES 0x1C             /* where a track's file says where its pictures begin */
#define SLIDE_UNIT 0x80                 /* of its slide, to the 32nd of a texel this game moves a texture by */
#define SLIDE_MOST 128                  /* what an object may move it by, in quarters of that and a tick */
#define SLIDES 32                       /* objects for all of them */

/* the textures that slide on that cartridge's tracks, by name, and how far down in each of its frames, which last two
 * of our ticks (trackScrollUpdate) */
static const struct {
    u32 name;
    s32 step;
} sSlides[] = {
    { 0xD2F4379C, -0x3800 },            /* falls */
    { 0x47EFE4DF, -0x2800 },            /* a stream */
};

static void SlidesFind(Shape *shape) {
    u32 at;
    u32 name;
    s32 i;
    s32 j;

    at = le32(ds_part(&shape->file, SHAPE_PICTURES, 1, 4));
    for (i = 0; i < shape->pictureCount; i++) {
        name = dsshape_picture_name(&shape->file, at, i);
        for (j = 0; j < (s32) (sizeof(sSlides) / sizeof(sSlides[0])); j++) {
            if (name == sSlides[j].name) {
                shape->slides[i] = sSlides[j].step * 4 / 2 / SLIDE_UNIT;
            }
        }
    }
}

/* one object cannot move a texture as fast as some of them go: several do it together */
static void SlidesAdd(MapWriter *map, const s16 *slides) {
    TexScrollEntry *entry;
    s32 left;
    s32 part;
    s32 i;

    for (i = 0; i < BATCH_NO_TEXTURE; i++) {
        for (left = slides[i]; left != 0; left -= part) {
            part = MAX(-SLIDE_MOST, MIN(SLIDE_MOST - 1, left));
            entry = EntryAdd(map, OBJECT_SLIDE, sizeof(TexScrollEntry), 0.0f, 0.0f, 0.0f);
            entry->texture = i;
            entry->speedV = part;
        }
    }
}

static void ObjectsMake(const Places *places, const s16 *slides, RacePoint *points, s32 count, const Ground *ground, s32 number) {
    CheckpointEntry *lanes[POINTS + 1];
    const Place *place;
    ObjectMap *made;
    MapWriter map;
    u8 *own;
    s32 cameras;
    s32 flies;
    s32 i;
    s32 j;

    map.room = (places->count + 2 * POINTS + 4 + SLIDES) * 32;
    map.size = 0;
    map.bytes = calloc(map.room, 1);
    if (map.bytes == NULL) {
        conv_stop("out of memory");
    }
    cameras = 0;
    for (i = 0; i < places->count; i++) {
        place = &places->place[i];
        switch (place->kind) {
        case PLACE_START:
            own = (u8 *) EntryAdd(&map, OBJECT_START, 12, place->x, place->y, place->z) + sizeof(ObjectEntry);
            own[0] = le32(place->own);
            own[2] = YawOf(points[0].heading);
            own[3] = ANY_VEHICLE;
            break;
        case PLACE_CAMERA:
            own = (u8 *) EntryAdd(&map, OBJECT_CAMERA, 10, place->x, place->y, place->z) + sizeof(ObjectEntry);
            own[0] = cameras++;
            break;
        }
        if (place->range == RANGE_NEVER) {
            continue;                   /* the coins: only a race for them has them */
        }
        for (j = 0; j < THINGS; j++) {
            if (sThings[j].place == place->kind) {
                ThingAdd(&map, place, j, ground, i);
            }
        }
        for (j = 0; j < SCENERIES; j++) {
            if (sScenery[j].place == place->kind) {
                DsThingEntry *thing;
                f32 y;

                y = NO_GROUND;
                if (sScenery[j].isSolid) {
                    y = dsshape_ground_under(ground, place->x, place->z, place->y + SCENERY_ABOVE);
                }
                thing = EntryAdd(&map, DSTRACK_SCENERY + j, sizeof(DsThingEntry), place->x, y == NO_GROUND ? place->y : y,
                                 place->z);
                thing->own[1] = 64;
                thing->scale = 4096;
                thing->reach = sScenery[j].isSolid ? SCENERY_REACH : 0;
                thing->shadow = sScenery[j].isSolid ? SCENERY_SHADOW : 0;
            }
        }
    }
    SlidesAdd(&map, slides);
    for (flies = 0; flies < 2; flies++) {
        WaysOntoLines(points, count, flies);
        if (!flies) {
            WaysOntoGround(points, count, ground);
        }
        WaysCut(points, count, flies);
        for (i = 0; i < count; i++) {
            lanes[i] = CheckpointAdd(&map, points, count, i, flies);
        }
        lanes[count] = CheckpointAdd(&map, points, count, -1, flies);
        LanesLift(ground, lanes, count + 1);
    }

    dkr_pack_begin(PACK_ID(PACK_OBJECT_MAP, number));
    made = dkr_pack_alloc(sizeof(ObjectMap) + map.size);
    made->size = map.size;
    memcpy(made->entries, map.bytes, map.size);
    dkr_pack_end(made);
    free(map.bytes);
}

/* ---- the map in the race display ------------------------------------------------------------ */

#define ROAD_HALF 2.7f                  /* of the line, in its pixels: as in the middle of this game's own 31 maps */

/* how far a place lies from the way between two others */
static f32 LineDistance(f32 x, f32 y, f32 x1, f32 y1, f32 x2, f32 y2) {
    f32 length;
    f32 at;

    length = (x2 - x1) * (x2 - x1) + (y2 - y1) * (y2 - y1);
    at = length > 0.0f ? ((x - x1) * (x2 - x1) + (y - y1) * (y2 - y1)) / length : 0.0f;
    at = MAX(0.0f, MIN(1.0f, at));
    x -= x1 + (x2 - x1) * at;
    y -= y1 + (y2 - y1) * at;
    return sqrtf(x * x + y * y);
}

/* The road as a white line: the ways of the drivers, seen from above, over the whole box of the level.
 * Entry: the numbers of the sprite and of its texture */
static void MapPictureMake(const RacePoint *points, s32 count, const BoundingBox *box, s32 sprite, s32 number) {
    SpriteHeader *header;
    Texture *texture;
    DkrImage *image;
    const Crossing *from;
    const Crossing *to;
    f32 scaleX;
    f32 scaleZ;
    f32 least;
    s32 way;
    s32 x;
    s32 y;
    s32 i;

    scaleX = (f32) (MAP_WIDTH - 1) / (box->x2 - box->x1);
    scaleZ = (f32) (MAP_HEIGHT - 1) / (box->z2 - box->z1);
    dkr_pack_begin(PACK_ID(PACK_TEXTURE_3D, number));
    texture = dkr_pack_alloc(sizeof(Texture));
    image = dkr_image_new(MAP_WIDTH, MAP_HEIGHT);
    for (y = 0; y < MAP_HEIGHT; y++) {
        for (x = 0; x < MAP_WIDTH; x++) {
            least = 1000.0f;
            for (i = 0; i < count; i++) {
                for (way = 0; way < WAYS; way++) {
                    from = &points[i].ways[0][WayAt(points, count, i, 0, way)];
                    to = &points[(i + 1) % count].ways[0][WayAt(points, count, (i + 1) % count, 0, way)];
                    least = MIN(least, LineDistance(x, y, (from->x - box->x1) * scaleX, (from->z - box->z1) * scaleZ,
                                                    (to->x - box->x1) * scaleX, (to->z - box->z1) * scaleZ));
                }
            }
            least = MAX(0.0f, MIN(1.0f, ROAD_HALF + 0.5f - least));
            image->rgba[y * MAP_WIDTH + x] = dkr_rgba(255, 255, 255, Round(least * 255.0f));
        }
    }
    texture->width = MAP_WIDTH;
    texture->height = MAP_HEIGHT;
    texture->format = TEX_IA8;
    texture->flags = TEX_CLAMP_S | TEX_CLAMP_T;
    texture->frames = 1 << 8;
    texture->image = image;
    dkr_pack_end(texture);

    dkr_pack_begin(PACK_ID(PACK_SPRITE, sprite));
    header = dkr_pack_alloc(sizeof(SpriteHeader) + 2);
    header->baseTexture = number;
    header->frames = 1;
    header->x = MAP_WIDTH + MAP_MARGIN;
    header->y = MAP_HEIGHT;
    header->starts[1] = 1;
    dkr_pack_end(header);
}

/* ---- the level ------------------------------------------------------------------------------ */

#define HEADER_CEILING 0x08             /* above it a plane sinks */
#define NO_CEILING 1.0e6f               /* the boxes of the track have it: DsGround.lids */
#define HEADER_BACKGROUND 0x9D

/* what is driven on, by the top bits of a texture's flags there */
s32 dstrack_surface(s32 kind, s32 track) {
    switch (kind) {
    case 0x0:                           /* road, rock, wood */
    case 0x1:
    case 0x10:
        return 0;
    case 0x2:                           /* grass beside the road: slow, there as here */
        return 1;
    case 0x3:                           /* the bit of the road is in it too: as fast as that */
        return SURFACE_GRASS_ROAD;
    case 0x5:                           /* sand */
        return SURFACE_SAND_ROAD;
    case 0x9:                           /* snow */
        return 13;
    }
    conv_stop("DS track %d has a ground of kind 0x%X", track, kind);
}

/* What wheels cannot stand on is a wall there, however much it leans. Here a face that leans so far would
 * be driven up, so it is told apart. What lies almost level stays as it is: one can come down on it */
static void CliffsMark(Shape *shape) {
    Face *face;
    f32 a[3];
    f32 b[3];
    f32 x;
    f32 y;
    f32 z;
    s32 i;
    s32 j;

    for (i = 0; i < shape->count; i++) {
        for (j = 0; j < shape->blocks[i].count; j++) {
            face = &shape->blocks[i].faces[j];
            if (!face->solid || !(face->flags & BATCH_WALL)) {
                continue;
            }
            a[0] = face->corners[1].x - face->corners[0].x;
            a[1] = face->corners[1].y - face->corners[0].y;
            a[2] = face->corners[1].z - face->corners[0].z;
            b[0] = face->corners[2].x - face->corners[0].x;
            b[1] = face->corners[2].y - face->corners[0].y;
            b[2] = face->corners[2].z - face->corners[0].z;
            x = a[1] * b[2] - a[2] * b[1];
            y = a[2] * b[0] - a[0] * b[2];
            z = a[0] * b[1] - a[1] * b[0];
            if (y * y < x * x + z * z) {
                face->flags |= BATCH_CLIFF;
            }
        }
    }
}

/* what this game's racers take for water: a texture is so everywhere or nowhere, so one that is on land too gets
 * a second skin */
static void WaterSkins(Shape *shape) {
    Face *face;
    s32 water;
    s32 land;
    s32 number;
    s32 count;
    s32 i;
    s32 j;

    count = shape->skinCount;
    for (number = 0; number < count; number++) {
        water = 0;
        land = 0;
        for (i = 0; i < shape->count; i++) {
            for (j = 0; j < shape->blocks[i].count; j++) {
                face = &shape->blocks[i].faces[j];
                if (face->texture == number) {
                    water += (face->flags & BATCH_WATER) != 0;
                    land += !(face->flags & BATCH_WATER);
                }
            }
        }
        if (water == 0) {
            continue;
        }
        if (land != 0) {
            if (shape->skinCount >= BATCH_NO_TEXTURE) {
                conv_stop("file %d of the DS cartridge needs too many textures", shape->file.number);
            }
            shape->skins[shape->skinCount] = shape->skins[number];
            shape->slides[shape->skinCount] = shape->slides[number];
            for (i = 0; i < shape->count; i++) {
                for (j = 0; j < shape->blocks[i].count; j++) {
                    face = &shape->blocks[i].faces[j];
                    if (face->texture == number && (face->flags & BATCH_WATER)) {
                        face->texture = shape->skinCount;
                    }
                }
            }
            shape->skins[shape->skinCount++].surface = SURFACE_WATER;
        } else {
            shape->skins[number].surface = SURFACE_WATER;
        }
    }
}

/* Entry: the track, the model's number and its map's; exit: the box round it all, its ground, its textures that slide */
static BoundingBox ShapeMake(s32 track, s32 number, s32 map, Ground *ground, s16 *slides) {
    static Shape sShape;
    LevelModel *level;
    BoundingBox all;
    s32 i;

    dsshape_read(sTracks[track].shape, &sShape);
    dsshape_ground(&sShape, ground);
    for (i = 0; i < sShape.skinCount; i++) {
        sShape.skins[i].surface = dstrack_surface(sShape.skins[i].surface, track);
    }
    dsshape_sheets(&sShape);
    SlidesFind(&sShape);
    dsshape_borders(&sShape);
    CliffsMark(&sShape);
    WaterSkins(&sShape);

    dkr_pack_begin(PACK_ID(PACK_LEVEL_MODEL, number));
    level = dkr_pack_alloc(sizeof(LevelModel));
    dsshape_make(&sShape, level);
    memcpy(slides, sShape.slides, sizeof(sShape.slides));
    dsshape_free(&sShape);
    all = (BoundingBox) { level->xMin, level->yMin, level->zMin, level->xMax, level->yMax, level->zMax };
    level->minimapId = map;
    level->minimapScaleX = (f32) (MAP_WIDTH - 1) / MAP_UNIT / ((f32) (all.x2 - all.x1) / (all.z2 - all.z1));
    level->minimapScaleZ = (f32) (MAP_HEIGHT - 1) / MAP_UNIT;
    level->minimapX = MAP_WIDTH + MAP_MARGIN;
    level->minimapColour = 0xFFFFFF;
    dkr_pack_end(level);
    return all;
}

#define LEVEL_BYTES 0xC4
#define LIDS 16

static void PutFloat(u8 *to, f32 value) {
    u32 bits;

    memcpy(&bits, &value, sizeof(bits));
    Put16(to, bits >> 16);
    Put16(to + 2, bits & 0xFFFF);
}

/* the ground of that game's own racers */
static void DriveMake(s32 track, const Places *places, s32 model) {
    DsLid lids[LIDS];
    DsVec flight[FLIGHT_NODES];
    const u8 *from;
    const u8 *water;
    s32 count;
    s32 i;

    count = 0;
    water = NULL;
    for (i = 0; i < places->count; i++) {
        if (places->place[i].kind == PLACE_WATER) {
            if (water != NULL) {
                conv_stop("DS track %d has two waters that rise and fall", track);
            }
            water = places->place[i].own - PLACE_BYTES;
        }
        if (places->place[i].kind != PLACE_LID) {
            continue;
        }
        if (count == LIDS) {
            conv_stop("DS track %d has more than %d lids", track, LIDS);
        }
        from = places->place[i].own;
        lids[count].middle = (DsVec) { le32(from - 12), le32(from - 8), le32(from - 4) };
        lids[count].size = (DsVec) { le32(from), le32(from + 4), le32(from + 8) };
        count++;
    }
    conv_dsground(model, sTracks[track].shape, track, lids, count, water, flight, FlightRead(places, track, flight));
}

/* One track. The header is a level's of this game, with its own numbers put in: they lie where
 * conv_level reads them */
static void TrackMake(s32 track) {
    Places places;
    RacePoint points[POINTS];
    BoundingBox box;
    Ground ground;
    s16 slides[BATCH_NO_TEXTURE];
    BonusLevel bonus;
    u8 header[LEVEL_BYTES];
    const u8 *vehicles;
    s32 count;
    s32 i;
    s32 model;
    s32 map;
    s32 sprite;

    model = packCount(PACK_LEVEL_MODEL);
    map = packCount(PACK_OBJECT_MAP);
    sprite = packCount(PACK_SPRITE);
    vehicles = ds_program(TRACK_VEHICLES + sTracks[track].number * 2, 2);
    places = PlacesRead(sTracks[track].places);
    count = PointsRead(&places, points);
    memset(&ground, 0, sizeof(ground));
    box = ShapeMake(track, model, sprite, &ground, slides);
    ObjectsMake(&places, slides, points, count, &ground, map);
    FlightsMake(&places, points, count, track, map + 1);
    MapPictureMake(points, count, &box, sprite, packCount(PACK_TEXTURE_3D));

    memcpy(header, conv_level_header(TRACK_LIKE), LEVEL_BYTES);
    header[HEADER_TUNE] = (u8) (conv_tune_count() + track);     /* dstunes.c makes them in this order */
    Put16(header + 0x34, model);
    Put16(header + 0x36, map);
    header[0x4C] = 0;                   /* a race */
    header[0x4D] = vehicles[0];         /* the usual one */
    header[0x4E] = vehicles[1];         /* a bit for each that is allowed */
    header[0x4F] = 0;                   /* the checkpoints' path for each vehicle */
    header[0x50] = 0;
    header[0x51] = 1;
    PutFloat(header + HEADER_CEILING, NO_CEILING);
    memset(header + HEADER_BACKGROUND, 0, 3);   /* trackGetClearColour: black */
    Put16(header + 0x38, sSkyHeader);
    header[0x49] = 0;                   /* it goes along with the camera */
    header[0xB7] = 0;                   /* the track is closed: nothing hides its edges */
    Put16(header + 0xBA, map + 1);
    memset(&bonus, 0, sizeof(bonus));
    bonus.number = track + 1;
    bonus.skyScale = SKY_SCALE;
    FogMake(track, &bonus.fogTable, header);
    for (i = 0; i < 3; i++) {
        bonus.firstRace[i] = le16(ds_program(FIRST_RACES + (sTracks[track].number * 3 + i) * 2, 2));
        bonus.firstLap[i] = le16(ds_program(FIRST_LAPS + (sTracks[track].number * 3 + i) * 2, 2));
    }
    DriveMake(track, &places, model);
    conv_level(header, packCount(PACK_LEVEL_HEADER), &bonus);
    free(places.place);
    free(ground.corners);
}

void conv_dstracks(void) {
    s32 i;

    if (ds_present()) {                 /* in the order of the objects' numbers */
        for (i = 0; i < SCENERIES; i++) {
            SceneryMake(sScenery[i].model);
        }
        ThingsMeasure();
        sSkyHeader = conv_dssky(le16(RecordOf(0) + RECORD_SKY), SKY_LIKE);
    }
    for (i = 0; i < dstrack_count(); i++) {
        TrackMake(i);
    }
}
