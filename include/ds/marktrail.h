/* marktrail.h: a band drawn over the ground through the last twenty places it was given: the marks of a wheel. */
#ifndef DS_MARKTRAIL_H
#define DS_MARKTRAIL_H
#include "ds.h"

#define MARK_POINTS 20

typedef struct {
    s16 left[3], right[3];                      /* 0, 6: the two edges */
    u32 begins : 1;                             /* C: no band from the point before to this one */
    u32 time : 31;                              /* the frame it was laid in */
    u16 colour;                                 /* 10 */
} MarkPoint;

typedef struct {
    u16 colour;                                 /* 0 */
    s16 fadeAfter;                              /* 2: frames */
    s16 fadeTime;                               /* 4 */
    s16 head;                                   /* 6: the next point to be filled */
    s16 tail;                                   /* 8: the oldest */
    s16 length;                                 /* A: points since the band began, -1 when it is cut */
    fx32 fadeRate;                              /* C */
    MarkPoint point[MARK_POINTS];               /* 10 */
} MarkTrail;                                    /* 1A0 bytes */

#endif
