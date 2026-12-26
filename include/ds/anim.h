/* anim.h: the playing of a model's animations, up to three at once while one fades into the next. */
#ifndef ANIM_H
#define ANIM_H
#include "ds.h"

enum { ANIM_HOLD = 1, ANIM_ONCE = 2, ANIM_LOOP = 3, ANIM_BOUNCE = 4 };  /* mode */

/* flags: 1 runs backwards (bounce), 2 has come to its end (once) */
typedef struct {
    u16 mode;
    u16 flags;
    u16 loops;                                  /* how often it came to its end */
    u16 frames;
    fx32 pos;                                   /* in frames */
    fx32 speed;
} AnimState;                                    /* 0x10 */

/* the file of an animation; the table of its bones lies `bonesAt` behind its start */
typedef struct { u8 pad00[0xC]; s32 bones; s32 bonesAt; u8 pad14[8]; s32 frames; } AnimFile;

/* one animation of a model */
typedef struct {
    AnimState state;                            /* 00 */
    AnimFile *file;                             /* 10 */
    void *eachBone;                             /* 14: called for each bone with its matrix, NULL none */
    void *eachArg;                              /* 18: and what it is given besides */
    s32 bones;                                  /* 1C: a bit for every bone it moves by itself */
} AnimTrack;                                    /* 0x20 */

typedef struct {
    s64 fade;                                   /* 00: 0 to 1 << 24 */
    fx32 fadeStep;                              /* 08 */
    s32 delay;                                  /* 0C: frames before the fade begins */
    s32 mode;                                   /* 10 */
    fx32 speed;                                 /* 14 */
    AnimTrack track;                            /* 18 */
} AnimSlot;                                     /* 0x38 */

typedef struct {
    AnimSlot slot[3];                           /* 00: a ring */
    u16 bones;                                  /* A8 */
    s8 count;                                   /* AA: slots in use */
    s8 first;                                   /* AB */
    void *eachBone, *eachArg;                   /* AC, B0: given to every track */
    s32 mask;                                   /* B4 */
} AnimPlayer;                                   /* 0xB8 */

#endif
