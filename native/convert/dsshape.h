/* dsshape.h: the shape of a track of the Nintendo DS cartridge: its textures, its faces and what is made
 * of them (dsshape.c). dstrack.c makes levels of the tracks only that cartridge has, dslevels.c puts the
 * shapes of those both have in the place of this one's. */
#ifndef DSSHAPE_H
#define DSSHAPE_H
#include <math.h>
#include <stdlib.h>
#include "ds.h"
#include "level.h"
#include "textures.h"

/* types of the files */
#define TYPE_PLAIN 0
#define TYPE_MODEL 0x18
#define TYPE_MOVES 0x2E
#define TYPE_TRACK 0x9A

static inline s32 Round(f32 value) {
    return (s32) floorf(value + 0.5f);
}

#define FORMAT_CUT TEX_RGBA16
#define FORMAT_GLASS TEX_RGBA32
typedef struct Picture {
    s32 number;                         /* of the texture made from it */
    s32 width;                          /* of the picture; a flipped side is twice as long in the texture */
    s32 height;
    s32 repeatS;                        /* texels after which it repeats, 0: it does not */
    s32 repeatT;
    u8 format;
    u8 clear;                           /* some of it can be looked through */
    u8 borders;                         /* TEX_CLAMP_S, TEX_CLAMP_T: its end does not go on into its beginning */
    u8 mean[3];                         /* the colour of what cannot be looked through */
} Picture;

#define BLOCKS 64                       /* the most a track has */
/* flags of a batch here */
#define BATCH_NO_WALLS 0x00000200       /* nothing meets it */
#define BATCH_WALL 0x00004000           /* no shadow falls on it */
#define BATCH_SHADE_SHIFT 19            /* three bits: how dark a racer is on it (tracks/shadows.c) */
#define BATCH_STILL_WATER (BATCH_WATER | BATCH_NO_WALLS | 5)
/* kinds of ground of walls that are not seen (tracks/collision.c) */
#define SURFACE_NOT_PLANES 17           /* a plane flies through it */
#define SURFACE_CARS_ONLY 18            /* and a hovercraft */
#define TRIANGLE_BOTH_SIDES 0x40
#define BATCH_VERTICES 24               /* what one batch may have: the drawer's room is 32 */
#define COORDINATE_ONE 32               /* of a texture: one texel */

typedef struct Face {
    Vertex corners[3];
    s16 uv[3][2];
    s32 texture;                        /* -1: none */
    u32 flags;                          /* here */
    s32 second;                         /* drawn after all that is solid to the eye */
    s32 solid;
    s32 ground;                         /* it can be stood or floated on */
    s32 passed;                         /* the kind of a wall some vehicles go through, 0: it stops all */
    u8 look;                            /* Triangle.vi.s.flags */
    u8 frame;                           /* its texture's first picture */
    s32 cell;                           /* of the grid of the moving water, -1: it has none */
    s32 batch;                          /* of the batch it is put in */
    u8 at[3];                           /* its corners there */
} Face;

typedef struct ShapeBlock {
    Face *faces;
    s32 count;
    BoundingBox box;
    u64 seen;                           /* a bit for each block, as that cartridge numbers them */
    s32 waves;                          /* it has moving water */
} ShapeBlock;

/* the ground seen from above: the triangles wheels stand on, and the water */
typedef struct Ground {
    Vertex (*corners)[3];
    s32 count;
} Ground;

#define NO_GROUND -30000.0f

/* A track's file, looked through and taken apart. The faces' textures are numbers of skins */
typedef struct Shape {
    DsFile file;
    s32 count;
    ShapeBlock blocks[BLOCKS];          /* as that cartridge numbers them */
    s32 pictureCount;
    Picture *pictures;
    s32 skinCount;
    LevelTexture skins[BATCH_NO_TEXTURE];   /* first one for each picture; its surface is the kind of ground there */
    s16 slides[BATCH_NO_TEXTURE];       /* how far each goes down in a tick, in quarters of a 32nd of a texel */
} Shape;

/* the file's number; free it with dsshape_free */
void dsshape_read(s32 number, Shape *shape);
void dsshape_free(Shape *shape);
/* faces that end where their picture does show nothing of its other end. */
void dsshape_borders(Shape *shape);
/* the sheets that cartridge draws its own waves on (dswater.c) count as water, but are not seen */
void dsshape_sheets(Shape *shape);
/* the walls that are not seen and stop only some vehicles get a texture of that kind */
void dsshape_passed(Shape *shape);
/* the part of a level's model that is of faces, in the pack's file that is open */
void dsshape_make(Shape *shape, LevelModel *level);
/* adds the faces one can stand or float on; free corners when done */
void dsshape_ground(const Shape *shape, Ground *ground);
f32 dsshape_ground_under(const Ground *ground, f32 x, f32 z, f32 top);

/* textures made of a list of pictures, with room for one more; one that is empty there, as its texels come
 * later, has the number -1. Free them */
Picture *dsshape_pictures(const DsFile *file, u32 at, s32 *count);
/* cut: what is half clear in them is there or is not, for faces that are drawn solid but for their holes */
Picture *dsshape_pictures_cut(const DsFile *file, u32 at, s32 cut, s32 *count);
u32 dsshape_picture_name(const DsFile *file, u32 at, s32 number);
/* a picture as the cartridge has it, for what is made larger; the list it is in begins at at */
u32 *dsshape_texels_of(const DsFile *file, u32 at, s32 number, s32 *width, s32 *height);
u32 *dsshape_texels(const DsFile *file, u32 at, s32 *width, s32 *height);
void dsshape_edges(DkrImage *image);

#define WAVE_CELL 900                   /* the side of a cell of the waves' grid */

#endif
