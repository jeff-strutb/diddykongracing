/* coursepath.h: the line of points down the middle of a course. From point to point it runs straight or in a bend. */
#ifndef DS_COURSEPATH_H
#define DS_COURSEPATH_H
#include "ds.h"

typedef struct { Vec normal; fx32 distance; } Plane;

/* Something that lies on the stretch behind a point. */
typedef struct PathItem {
    struct PathItem *next;                      /* 00 */
    Vec pos;                                    /* 04 */
    s32 id;                                     /* 10: of the way it belongs to */
    s32 size;                                   /* 14: how high the way is */
    s32 choice;                                 /* 18 */
    u8 hovercraftSpeed;                         /* 1C: 16 is the full one, 255 no limit */
    u8 carSpeed;                                /* 1D */
    u8 planeSpeed;                              /* 1E */
    u8 pad1F;
} PathItem;
typedef struct { PathItem *head, *tail; } PathItemList;

typedef struct {
    Plane plane;                                /* 00: across the course, through the point */
    Vec pos;                                    /* 10 */
    Vec pivot;                                  /* 1C: round which the bend goes */
    Vec along;                                  /* 28: from the pivot to the point */
    fx32 cosine;                                /* 34: of the bend's angle */
    fx32 cosineRest;                            /* 38: 1 - cosine */
    fx32 length;                                /* 3C: to the next point */
    fx32 start;                                 /* 40: length of all before it */
    struct LevelObject *object;                 /* 44 */
    s32 index;                                  /* 48 */
    s32 isStraight;                             /* 4C */
    PathItemList items;                         /* 50 */
    s32 itemCount;                              /* 58 */
} PathNode;

typedef struct {
    PathNode *nodes;
    s32 count;
    fx32 length;                                /* of the whole round */
} CoursePath;

#endif
