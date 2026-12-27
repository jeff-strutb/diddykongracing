/* film.h: the film that tells how the story begins, from the Nintendo DS cartridge (convert/dsfilm.c), and
 * what plays it (menus/story.c). The pack has it only when that cartridge was there.
 *
 * PACK_FILM: Film. A film is clips one after the other. In a clip bones move about a scene that stands
 * still; the camera is one of them, and each model that is seen has a row of them. */
#ifndef FILM_H
#define FILM_H
#include "game.h"

#define FILM_LINES 12                   /* what is said in all of it */
#define FILM_CLIPS 8
#define FILM_PARTS 15                   /* the most a clip has */
#define FILM_LANGUAGES 4                /* as menuLanguage numbers them */
#define FILM_BLINKS 4                   /* the pictures of an eye, from open to shut */
#define FILM_RATE 10                    /* pictures of a film a second; what lies between them is worked out */

/* triangles of one texture, whose vertices are loaded together. One more says where the last ends */
typedef struct FilmBatch {
    s16 texture;                        /* in the model's list, -1: none */
    s16 clear;                          /* drawn after all that is not */
    s32 vertex;                         /* the first */
    s32 triangle;
} FilmBatch;

typedef struct FilmModel {
    f32 unit;                           /* how many of its units make one of the bones' */
    s32 textureCount;
    s16 *textures;                      /* their numbers */
    s16 blinkTexture;                   /* which of them is the eyes, -1: it has none that shut */
    s16 blinks[FILM_BLINKS];            /* and the numbers of their pictures */
    s32 batchCount;
    FilmBatch *batches;
    s32 vertexCount;
    Vertex *vertices;                   /* as their bones lie at rest */
    u8 *bones;                          /* the bone of each, NULL: the model stands still */
    Triangle *triangles;
} FilmModel;

#define FILM_TURN 256.0f                /* of an angle */

/* where a bone is, in its parent */
typedef struct FilmPose {
    f32 place[3];
    f32 angle[3];                       /* in parts of FILM_TURN */
    f32 scale[3];
} FilmPose;

typedef struct FilmPart {
    FilmModel *model;
    s32 bone;                           /* the first of its row */
} FilmPart;

typedef struct FilmClip {
    s32 frames;
    s32 bones;
    s32 camera;                         /* the bone it is */
    s16 *parents;                       /* before their children; -1: none */
    FilmPose *poses;                    /* [frames][bones] */
    s32 partCount;
    FilmPart *parts;
    FilmModel *scene;
    s32 line;                           /* the first that is said in it */
} FilmClip;

typedef struct Film {
    FilmClip clips[FILM_CLIPS];
    u8 tune;                            /* for musicPlay */
    s16 waits[FILM_LINES];              /* ticks from a line's end to the next one, -1: that waits for its clip */
    char *lines[FILM_LANGUAGES][FILM_LINES];
} Film;

#endif
