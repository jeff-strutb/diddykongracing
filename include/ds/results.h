/* results.h: the screen after a race, with the places, the points and what to do next. */
#ifndef DS_RESULTS_H
#define DS_RESULTS_H
#include "ds.h"

typedef struct { u8 words[0x1C]; } Backdrop;         /* one layer picture, on the top or the bottom screen */
typedef struct { void *head; } ResultsList;

/* The same object as ResultsScreen of resultsscreen.h, with the same names. */
typedef struct Results {
    const void *vt;                 /* 0 */
    u8 pad4[0x24];
    u8 sprites[0xC];                /* 28: the list of its sprites */
    u8 pad34[0x318];
    u8 smoothFade;                  /* 34C */
    u8 pad34D[0x17];
    s32 entered;                    /* 364: the state is new */
    u8 pad368[0x5C];
    Backdrop backdropA;             /* 3C4 */
    Backdrop backdropB;             /* 3E0 */
    u8 backdropsShown;              /* 3FC */
    u8 pad3FD[0x3];
    u8 particleScene[0xA0];         /* 400 */
    u8 pad4A0[0xC];
    s32 kind;                       /* 4AC: what is shown: 3 to 11 */
    s32 nextKind;                   /* 4B0 */
    s32 track;                      /* 4B4: among the records */
    s32 order[8];                   /* 4B8: the racers from first to last */
    s32 lastPlace;                  /* 4D8: the highest place given, counted from 1 */
    s32 count;                      /* 4DC */
    u8 pad4E0[0x1A8];
    s32 nextLevel;                  /* 688 */
    void *markPictures[2];          /* 68C: what a racer of a battle has left, one for each screen */
    ResultsList marks;              /* 694 */
    u8 pad698[0x8];
    ResultsList buttons;            /* 6A0 */
    u8 pad6A4[0x8];
    ResultsList answers;            /* 6AC: under a question */
    u8 pad6B0[0x8];
    s32 buttonsX;                   /* 6B8 */
    u8 buttonsGo;                   /* 6BC */
    u8 pad6BD[0x3];
    s32 pressed;                    /* 6C0 */
    s32 question;                   /* 6C4 */
    u8 pad6C8[0x1C];
    void *arrows[2];                /* 6E4: left and right of the chosen button */
    u8 pad6EC[0x4];
    void *selected;                 /* 6F0: the button */
    u8 pad6F4[0x8];
    s32 agreed;                     /* 6FC: what all consoles do next */
    s32 end;                        /* 700: 1 the connection is closed, 2 the power goes off too */
    u8 pad704[0x4];
    u32 sentAt;                     /* 708 */
    s32 jingle;                     /* 70C */
    fx32 jingleVolume;              /* 710 */
    u8 saveAfter;                   /* 714 */
    u8 pad715[0x3];
    s32 vehicle;                    /* 718 */
    s32 players;                    /* 71C: a bit for each */
    u8 pad720[0xC];
    void *trackCopy;                /* 72C: what is being saved */
    u8 trackSaved;                  /* 730 */
    u8 pad731[0x3];
    s32 colours[8];                 /* 734: of each racer after his new wins */
} Results;

/* What the race left of each racer. */
typedef struct RaceResult {
    s32 place;                      /* 0: from 0, or -1 */
    s32 time;                       /* 4: 0 or -1 for one who did not finish */
    u8 pad8[0x14];
} RaceResult;

/* The player's record against each of the others he has met. */
typedef struct { s32 won[5], lost[5]; u8 pad28[0x18]; } RivalRecord;
typedef struct { u8 pad0[0x1D8]; RivalRecord rivals[8]; } RivalRecords;

#endif
