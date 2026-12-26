/* coursemap.h: the map of the course with a marker for each racer and thing on it. The map drawing now is courseMap. */
#ifndef COURSEMAP_H
#define COURSEMAP_H
#include "ds.h"

typedef struct { s32 x, y; } MapPoint;

/* a picture that several markers use */
typedef struct MapPicture MapPicture;
struct MapPicture {
    MapPicture *next;                           /* 00 */
    struct MapSprite *sprite;                   /* 04: made when it is first drawn */
    s32 image, palette;                         /* 08, 0C */
    s32 markers;                                /* 10: how many use it */
    s32 drawn;                                  /* 14: how often in this frame */
};                                              /* 18 */
typedef struct { MapPicture *head, *tail; } MapPictureList;

typedef struct { u8 pad00[0x20]; Vec pos, scale, rot; } MapObject;

enum { MARKER_FOLLOWED = 4, MARKER_AT_EDGE = 5, MARKER_FIXED = 6 };
enum { TURN_NONE, TURN_HEADING, TURN_HEADING_BACK, TURN_DEGREES, TURN_WHOLE };

typedef struct MapMarker MapMarker;
struct MapMarker {
    MapMarker *prev, *next;                     /* 00, 04 */
    MapObject *object;                          /* 08 */
    MapPicture *picture;                        /* 0C */
    u32 depth;                                  /* 10: the least is drawn first */
    u8 turns;                                   /* 14 */
    u8 moves;                                   /* 15 */
    u8 pad16[2];
    s32 kind;                                   /* 18 */
    s32 turnKind;                               /* 1C */
    s32 x, y;                                   /* 20, 24: on the screen */
    u16 angle;                                  /* 28 */
    u8 pad2A[2];
    fx32 scaleX, scaleY;                        /* 2C, 30 */
    s32 unread;                                 /* 34: set to 0x7FFFFFFF when it is made */
    u8 pulses;                                  /* 38 */
    u8 pad39[3];
};                                              /* 3C */
typedef struct { MapMarker *head, *tail; s16 count; } MapMarkerList;

/* the background a map is drawn on, and the layers that show it */
typedef struct {
    u8 flags;                                   /* 00: 1 used */
    u8 priority;                                /* 01 */
    void *screen;                               /* 04: the blocks of 4 x 4 characters */
    void *tiles;                                /* 08 */
    void *map;                                  /* 0C: which block lies where */
    fx32 speed;                                 /* 10: how far it moves when the screen moves by one */
    s16 x, y;                                   /* 14, 16 */
} BackdropLayer;                                /* 18 */
typedef struct { s32 id; void *palette; BackdropLayer layers[4]; } BackdropInfo;    /* 68 */
typedef struct { s32 id; void *layers[4]; s32 x, y; } BackdropView;             /* 1C */

/* how the world is turned and stretched to become one of the maps */
typedef struct {
    fx32 angle;                                 /* 00: radians */
    fx32 turns;                                 /* 04: the same, 4096 to a turn */
    fx16 sin, cos;                              /* 08, 0A */
    fx16 backSin, backCos;                      /* 0C, 0E */
    fx32 scaleX, scaleY;                        /* 10, 14 */
} MapFit;                                       /* 18 */

typedef struct CourseMap CourseMap;
#ifdef __cplusplus
typedef void (CourseMap::*MapDraw)();
#else
typedef struct { void (*fn)(CourseMap *self); s32 adj; } MapDraw;
#endif

struct CourseMap {
    struct { void *head, *tail; s16 count; } sprites;   /* 000 */
    s32 wholeId;                                /* 00C: background of the map 0, 0 none */
    s32 closeId;                                /* 010: background of the map 1 */
    s32 where;                                  /* 014: how the background is shown */
    u8 shown;                                   /* 018 */
    u8 pad019[3];
    BackdropInfo close;                         /* 01C */
    BackdropView view;                          /* 084 */
    MapMarkerList markers;                      /* 0A0 */
    MapMarkerList fixedMarkers;                 /* 0AC */
    MapPictureList pictures;                    /* 0B8 */
    MapMarker *followed;                        /* 0C0 */
    MapMarker *followedBefore;                  /* 0C4 */
    MapPoint at;                                /* 0C8: the point of the map in the middle */
    MapPoint wasAt;                             /* 0D0 */
    MapPoint scroll[2];                         /* 0D8 */
    MapPoint step[2];                           /* 0E8: how far it scrolled in this frame */
    MapPoint origin[2];                         /* 0F8: where the first of the two points of the course lies on each map */
    s32 worldX, worldZ;                         /* 108 */
    MapPoint corner[2];                         /* 110: and the second */
    s32 cornerX, cornerZ;                       /* 120 */
    MapFit fit[2];                              /* 128 */
    s32 which;                                  /* 158: the map shown */
    s32 whichBefore;                            /* 15C */
    u8 growing;                                 /* 160 */
    u8 pad161[3];
    fx32 pulse;                                 /* 164: the size of markers that pulse */
    fx32 pulseLeast, pulseMost;                 /* 168, 16C */
    u8 pad170[4];
    fx32 pulseStep;                             /* 174 */
    u8 markersShown;                            /* 178 */
    u8 pad179[3];
    MapDraw draw;                               /* 17C */
};                                              /* 184 */

#endif
