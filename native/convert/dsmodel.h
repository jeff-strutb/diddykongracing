/* dsmodel.h: the models of the Nintendo DS cartridge and how their bones move (dsmodel.c). The film is
 * made of them (dsfilm.c), and the racers only that cartridge has (dsracers.c). */
#ifndef DSMODEL_H
#define DSMODEL_H
#include "dsshape.h"

#define UNIT_BONES 4096.0f              /* a model's units in one, when its bones make it large, */
#define UNIT_OWN 64.0f                  /* and when they do not */
#define MODEL_BONES 1                   /* of its flags */
#define MODEL_FLAGS(file) le16((file)->bytes)
#define MODEL_JOINTS(file) le16((file)->bytes + 2)
#define MODEL_PARTS(file) le16((file)->bytes + 4)

/* of a part's flags */
#define PART_CLEAR 0x02

/* one corner of a face: a vertex and its bone */
typedef struct Corner {
    Vertex vertex;
    s16 u;
    s16 v;
    u8 bone;
} Corner;

typedef struct ModelFace {
    Corner corners[3];
    s16 texture;                        /* -1: none */
    s16 clear;
    s16 part;
    s16 partFlags;
    s32 batch;                          /* of the batch it is put in, -1 before */
    u8 at[3];                           /* its corners there */
} ModelFace;

/* a model's file with its textures, which are made here: not while a record of the pack is open. An eye
 * that blinks is a texture that is empty in the model's list; a list of its pictures stands apart */
typedef struct ModelSource {
    DsFile file;
    Picture *pictures;
    s32 pictureCount;
    s32 blinkTexture;                   /* -1: none */
    s32 blinkCount;
    Picture *blinks;                    /* the first is in pictures too */
} ModelSource;

/* one frame of a bone, or of all: rows of three, the last is where it stands */
typedef f32 BoneMatrix[4][3];

/* memory of the converter's own, empty */
void *dsmodel_room(size_t count, size_t bytes);
/* cut: see dsshape_pictures_cut. Free pictures and blinks when done */
void dsmodel_read(s32 number, s32 cut, ModelSource *source);
/* the faces of all parts; free them */
ModelFace *dsmodel_faces(const ModelSource *source, s32 *count);

/* the colour of a corner, red, green, blue and 255, without that cartridge's light */
void dsmodel_colour(const Vertex *vertex, u8 *colour);

/* a file of how bones move, and how many frames and bones it has */
DsFile dsmodel_moves(s32 number, s32 *frames, s32 *bones);
/* the matrices of all bones at a place between two frames. A bone comes after the one it hangs on */
void dsmodel_pose(const DsFile *file, f32 frame, BoneMatrix *bones);
/* whether a bone is another one or hangs on it */
s32 dsmodel_hangs(const DsFile *file, s32 bone, s32 on);

#endif
