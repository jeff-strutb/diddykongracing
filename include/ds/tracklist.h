/* tracklist.h: the list of tracks that is moved with the pen or the pad, with the best times beside it. */
#ifndef DS_TRACKLIST_H
#define DS_TRACKLIST_H
#include "ds.h"

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

/* A pointer to a member function as the C++ compiler keeps it: the function, or the place in the table when bit 0 of adj is set. */
typedef struct { void *fn; s32 adj; } Method;

typedef struct Sprite Sprite;
typedef struct {
    void *other[3];
    void (*moveTo)(Sprite *self, fx32 x, fx32 y);
    void (*destroy)(Sprite *self);
} SpriteVt;
struct Sprite {
    const SpriteVt *vt;             /* 0 */
    u8 pad4[0x18];
    s8 group;                       /* 1C */
    u8 pad1D[0x13];
    fx32 x;                         /* 30 */
    fx32 y;                         /* 34 */
};

typedef struct Label {
    u8 pad0[0xA0];
    Sprite *sprite;                 /* A0 */
} Label;

typedef struct Text {
    u8 pad0[0xAC];
    Vec colour;                     /* AC */
} Text;

typedef struct Scroller {
    u8 pad0[0x62];
    _Bool dragging;                 /* 62 */
} Scroller;

typedef struct Menu {
    u8 pad0[0x2DC];
    u16 pressed;                    /* 2DC: buttons gone down in this frame */
    u8 pad2DE[0x72];
    s32 next;                       /* 350: the screen to open */
    u8 pad354[0x14];
    u8 layer;                       /* 368: the texts are drawn in it */
} Menu;

typedef struct TrackListItem {
    s32 x;                          /* 0: where the picture stands on the screen */
    s32 y;                          /* 4: in the list */
    s16 frame;                      /* 8 */
    s16 picture;                    /* A */
    s16 palette;                    /* C */
    s16 sound;                      /* E: said when the track is taken */
    s16 title;                      /* 10: text */
    u8 pad12[0x2];
    s32 raceScreen;                 /* 14: the screen that opens for a race */
    s32 trialScreen;                /* 18: and for a time trial */
    s32 arenaScreen;                /* 1C: and for the kind of game 4 of a game with others */
    u8 pad20[0x2];
    s16 lockedFrame;                /* 22 */
    s16 lockedPicture;              /* 24 */
    s16 lockedPalette;              /* 26 */
    s32 track;                      /* 28 */
} TrackListItem;

typedef struct { s32 count; const TrackListItem *items; } TrackListKind;

typedef struct TrackListRow {
    s32 y;                          /* 0 */
    Sprite *frame;                  /* 4 */
    Sprite *picture;                /* 8 */
    Sprite *vehicles[3];            /* C */
} TrackListRow;

typedef struct TrackList TrackList;
typedef struct { void (*choose)(TrackList *self); } TrackListVt;
struct TrackList {
    const TrackListVt *vt;          /* 0 */
    void *font;                     /* 4 */
    s32 kind;                       /* 8: which table of tracks: 0 races, 1 battles, 2 bosses */
    Text *title;                    /* C */
    Text *captions[2];              /* 10: the words over the times: race and lap */
    Text *times[3][2];              /* 18: for each vehicle: race and lap */
    Text *mirrorText;               /* 30 */
    s32 mirrorWidth;                /* 34 */
    Label *plate;                   /* 38: behind the times */
    Label *timeLabels[3][2];        /* 3C */
    Label *medals[3];               /* 54 */
    Label *trialLabel;              /* 60 */
    s32 scroll;                     /* 64: quarters of a dot */
    u16 touches;                    /* 68 */
    _Bool active;                   /* 6A */
    u8 pad6B;
    s32 screen;                     /* 6C: 0 top, 1 bottom */
    Menu *menu;                     /* 70 */
    _Bool locked[28];               /* 74 */
    char *names[3][2];              /* 90 */
    Sprite *nameSprites[3][2];      /* A8 */
    s32 selected;                   /* C0 */
    s32 deniedSound;                /* C4 */
    u16 letters[3];                 /* C8: of the other saved games, for the names of who holds a record */
    _Bool snap;                     /* CE: the list slides until the chosen track stands in the middle */
    _Bool showTimes;                /* CF */
    _Bool done;                     /* D0 */
    u8 padD1[0x3];
    TrackListRow rows[28];          /* D4 */
    Label *cursor;                  /* 374 */
    Scroller *scroller;             /* 378 */
};

#endif
