/* trackeditor.h: the menu in which a player draws a track with the pen. The track is a closed line over a grid of
   hexagons; TrackEditor holds the line, the buttons beside it, and the step of the menu that runs. */
#ifndef DS_TRACKEDITOR_H
#define DS_TRACKEDITOR_H
#include "frontscreen.h"

#define TRACK_POINTS 86                         /* the first point comes again at the end */
#define TRACK_FULL 85
#define TRACK_BYTES 0x24
#define TRACK_HALF 0x14                         /* a track goes to the others in two messages */

typedef struct { s32 x, y; } GridPoint;

/* A track as it is kept and sent: the number of steps, the size, where it starts, and three bits for each step. */
typedef struct {
    u8 count;                                   /* 0 */
    u8 size;                                    /* 1 */
    u8 x, y;                                    /* 2 */
    u8 steps[0x20];                             /* 4: directions 0 to 5 */
} PackedTrack;                                  /* 24 */

/* A field of the screen that can be touched. */
struct TouchBox {
    virtual void v00();
    virtual void set(s32 left, s32 top, s32 right, s32 bottom);     /* +04 */
    u8 pad04[0x20];
};                                              /* 24 */

/* One dot of the line that a lesson shows. */
typedef struct {
    Sprite *sprite;                             /* 00: only at a corner */
    Vec pos;                                    /* 04 */
    u8 passed : 1;                              /* 10 */
    u8 corner : 1;
} GuideDot;                                     /* 14 */
#define GUIDE_DOTS 100

typedef struct { const GridPoint *points; s32 count; } GuideShape;

/* The box with advice on the upper screen. */
typedef struct {
    u8 pad00[0x98];
    Background *back;                           /* 98 */
    u8 pad9C[4];
    s32 screen;                                 /* A0 */
    u8 padA4[0xC];
    u8 style;                                   /* B0 */
    u8 padB1[0xC];
    u8 stays;                                   /* BD */
    u8 padBE[0xA];
    s16 text;                                   /* C8 */
} HintBox;

/* The list of saved tracks. */
struct FileChooser {
    virtual void v00();
    virtual void v04();
    virtual void v08();
    virtual BOOL update(s32 x, s32 y);          /* +0C: false when it wants to close */
    u8 pad04[0x130];
};                                              /* 134 */

/* What the editor draws the track on. */
typedef struct { u8 pad00[0x20]; u16 gauge[0x100]; } TrackCanvas;   /* 220 */

/* why a point was not taken */
enum { TRACK_IS_CLOSED = 1, TRACK_IS_FULL, TRACK_NO_PLACE };

/* A step of the menu: one of the functions editorStep..., run once in each frame. */
struct TrackEditor;
typedef void (TrackEditor::*EditorStep)();

enum { LESSON_NONE, LESSON_BEGIN, LESSON_FOLLOW, LESSON_WELL_DONE, LESSON_FOLLOW_2, LESSON_START, LESSON_END };

struct TrackEditor : Frontend {
    KeyListener keys;                           /* 03C4 */
    Background mainBack;                        /* 03D8 */
    Background subBack;                         /* 03F4 */
    u8 ground[0xA0];                            /* 0410 */
    TouchBox clearBox;                          /* 04B0 */
    TouchBox checkBox;                          /* 04D4 */
    TouchBox sizeBox;                           /* 04F8 */
    TouchBox exitBox;                           /* 051C */
    TouchBox loadBox;                           /* 0540 */
    fx32 clearScale;                            /* 0564: the pictures of the buttons swell and shrink */
    fx32 checkScale;                            /* 0568 */
    fx32 loadScale;                             /* 056C */
    fx32 pulse;                                 /* 0570 */
    Sprite *sizeKnob;                           /* 0574 */
    Sprite *sizeSlider;                         /* 0578 */
    Sprite *checkSign;                          /* 057C */
    Sprite *clearSign;                          /* 0580 */
    Sprite *loadSign;                           /* 0584 */
    u8 pad588[8];
    Sprite *startArrow;                         /* 0590 */
    Sprite *signal;                             /* 0594: how well the network is heard */
    Widget *question;                           /* 0598 */
    Widget *yes;                                /* 059C */
    Widget *no;                                 /* 05A0 */
    GuideDot dots[GUIDE_DOTS];                  /* 05A4 */
    s32 dotCount;                               /* 0D74 */
    s32 lastDot;                                /* 0D78: the last one the pen came to, -1 none */
    s32 lesson;                                 /* 0D7C */
    s32 lastLesson;                             /* 0D80 */
    s32 shape;                                  /* 0D84 */
    HintBox *hintBox;                           /* 0D88 */
    s16 hintText;                               /* 0D8C */
    u8 hintWaits;                               /* 0D8E: the box runs through its text by itself */
    u8 padD8F;
    Sprite *guide;                              /* 0D90: runs from dot to dot */
    Vec guideFrom;                              /* 0D94 */
    Vec guideTo;                                /* 0DA0 */
    fx32 guidePhase;                            /* 0DAC */
    fx32 inkWanted;                             /* 0DB0 */
    fx32 ink;                                   /* 0DB4 */
    fx32 inkDrawn;                              /* 0DB8 */
    EditorStep secondStep;                      /* 0DBC: runs beside the step and does nothing */
    EditorStep lastStep;                        /* 0DC4 */
    EditorStep step;                            /* 0DCC */
    u8 stepIsNew;                               /* 0DD4 */
    u8 secondStepIsNew;                         /* 0DD5 */
    s32 time;                                   /* 0DD8: of a step */
    u8 leaving;                                 /* 0DDC */
    u8 networkClosing;                          /* 0DDD */
    u8 wasHost;                                 /* 0DDE */
    u8 hasRoom;                                 /* 0DDF: fewer than 30 tracks are saved */
    GridPoint stroke;                           /* 0DE0: the pen, in dots of the screen */
    GridPoint lastStroke;                       /* 0DE8 */
    GridPoint touch;                            /* 0DF0 */
    u8 touching;                                /* 0DF8 */
    u8 padDF9;
    u8 toldFull;                                /* 0DFA */
    GridPoint lastPoint;                        /* 0DFC */
    GridPoint points[TRACK_POINTS];             /* 0E04 */
    s32 count;                                  /* 10B4 */
    GridPoint start;                            /* 10B8 */
    s16 drawn[TRACK_POINTS];                    /* 10C0: how far a point has been faded in */
    GridPoint wiped[TRACK_POINTS];              /* 116C: to be taken from the canvas */
    s32 wipedCount;                             /* 141C */
    u8 loaded;                                  /* 1420: saved already */
    u8 racing;                                  /* 1421 */
    u8 pad1422[2];
    fx32 size;                                  /* 1424: 0 to 1 */
    fx32 lastSize;                              /* 1428 */
    s16 soundWait;                              /* 142C */
    u8 redrawAll;                               /* 142E */
    s32 refusal;                                /* 1430 */
    u8 isLesson : 1;                            /* 1434 */
    u8 isChallenge : 1;
    TrackCanvas *canvas;                        /* 1438 */
    void *saveBuffer;                           /* 143C */
    s32 saveHandle;                             /* 1440 */
    u8 myTurn;                                  /* 1444: this console draws */
    u32 timer;                                  /* 1448: frames */
    Sprite *timerSprite;                        /* 144C */
    s32 partsHeard;                             /* 1450: bits 0 and 1, the halves of the track */
    u8 strokeBegins;                            /* 1454 */
    u8 queue[10][2];                            /* 1455: points for the others */
    u8 pad1469[3];
    s32 queued;                                 /* 146C */
    u32 strokeTime;                             /* 1470 */
    FileChooser *chooser;                       /* 1474 */
    s32 waited;                                 /* 1478 */
    s32 left;                                   /* 147C: the drawing stands further right in a lesson */
    u8 cancelled;                               /* 1480 */
    u8 hasSaves;                                /* 1481 */
    u8 dimmed;                                  /* 1482 */

    void editorStepLeave();
    void editorStepDone();
    void editorStepLoad();
    void editorStepNothing();
    void editorStepBegin();
    void editorStepDraw();
    void editorStepIdle();
    void editorStepAskExit();
    void editorStepNoRoom();
    void editorStepTakeTurns();
    void editorStepOutOfInk();
    void editorStepChooseStart();
    void editorStepAskSave();
};                                              /* 1484 */

/* messages to the other consoles; 0x40 and 0x80 in the kind are set for all that must arrive and in order */
enum { MSG_TRACK_HALF = 0x26, MSG_STROKE = 0x27, MSG_TURN = 0x28 };
typedef struct {
    u8 kind;                                    /* 00 */
    u8 begin : 4;                               /* 01: the race begins with this track */
    u8 part : 4;
    u8 data[TRACK_HALF];                        /* 02 */
} TrackMessage;                                 /* 16 */
typedef struct { u8 kind; u8 points[20]; } StrokeMessage;    /* 15; y FC to FF is an order, see editorQueue */
typedef struct { u8 kind; u8 player; } TurnMessage;

#define ALL_PLAYERS 0xFFFF

/* The steps stand in the data as pointers to members, a new one for each place of the code that names a step. In
   "self->step != &TrackEditor::stepDraw" the compiler reads the function through the beginning of a block of the data and
   the rest at the constant itself; hence "block" and "n" below. trackeditor.cpp defines the constants and compares plainly. */
typedef struct { s32 arena; Method steps[16]; } StepBlock;

extern "C" {
extern s32 editorArena;                         /* the arena of a battle for one, 0 to 3; -1 at first */
extern StepBlock editorArenaAndSteps;           /* the same place: the number of the arena and the steps behind it */
extern const StepBlock editorStepsB, editorStepsC;

extern struct NetSession *gNet;
extern u8 gDrawnTrack[TRACK_BYTES];              /* the track that is raced */

static inline s32 absS32(s32 x)
{
    s32 sign = x >> 31;

    return (x ^ sign) - sign;
}

static inline void vecSet(Vec *v, fx32 x, fx32 y, fx32 z)
{
    v->x = x;
    v->y = y;
    v->z = z;
}

static inline BOOL stepDiffers(const TrackEditor *self, const Method *inBlock, const Method *step)
{
    const Method *now = (const Method *) &self->step;
    BOOL differs = TRUE;
    const Method *rest = step;

    if (now->fn == inBlock->fn && (now->adjust == rest->adjust || now->fn == NULL)) {
        differs = FALSE;
    }
    return differs;
}
#define STEP_IS_NOT(self, block, n, own) stepDiffers(self, &(block).steps[n], (const Method *) &(own))
#define STEP_IS(self, block, n, own) (!STEP_IS_NOT(self, block, n, own))

BOOL netMessagesPost(struct NetSession *net, const void *message, s32 size, u32 to);
BOOL hexOwnerIs(s32 player);                 /* is it this one's turn to draw */
s32 hexOwnerGet(void);                        /* whose turn it is, -1 nobody's */
void hexOwnerSet(s32 player);
BOOL netSessionIsHosting(void);                       /* this console keeps the game together */
BOOL netSessionIsIdle(void);
BOOL netSessionIsConnected(s32 player);
s32 netSessionGetFirst(void);
void *objectNewTagged(u32 size, s32 group);
void *heapAlloc(u32 size, s32 group);
void heapFree(void *p);
BOOL touchHasArea(TouchBox *box);              /* is it on */
void touchAddArea(TouchBox *box);              /* on */
void touchRemoveArea(TouchBox *box);              /* off */
void padSetUserOrder(KeyPad *self, KeyListener *listener, s32 order);
void musicStop(s32 frames);
s32 fxWrap(s32 value, s32 low, s32 high);        /* goes round */
s32 fxClamp(s32 value, s32 low, s32 high);        /* stops at the ends */
s32 divideS32(s32 a, s32 b);
fx32 fxLerp(fx32 a, fx32 b, fx32 t);
fx32 fxStep(fx32 now, fx32 want, fx32 step);
BOOL vec2Equal(const void *a, const void *b);
/* calls the function for every dot of a line */
void lineWalk(s32 x0, s32 y0, s32 x1, s32 y1, void (*dot)(s32 x, s32 y, TrackEditor *self), TrackEditor *self);
BOOL hexCellAt(s32 x, s32 y, s32 near, const GridPoint *last, GridPoint *out);     /* the hexagon at a dot */

/* trackeditor.cpp */
void editorSetStep(TrackEditor *self, EditorStep next);
void editorSetSecondStep(TrackEditor *self, EditorStep next);
void editorShowButtons(TrackEditor *self);
void editorDimSub(TrackEditor *self, BOOL off);
void editorLeave(TrackEditor *self);
void editorDrawInk(TrackEditor *self);
BOOL editorCanLoad(TrackEditor *self);
void editorSetSize(TrackEditor *self, fx32 size);
void editorHint(TrackEditor *self, s32 text, BOOL waits);
void editorUpdateHint(TrackEditor *self);
BOOL editorHintIsRead(TrackEditor *self);
void editorDropHint(TrackEditor *self);
BOOL editorIsOnCanvas(TrackEditor *self, s32 x, s32 y);
s32 editorPieceBetween(const GridPoint *from, const GridPoint *point, const GridPoint *to);

/* editorsteps.cpp */
void editorTakeTrack(TrackEditor *self, const u8 *track);
void editorStrokeDot(s32 x, s32 y, TrackEditor *self);

/* editortrack.cpp */
void editorUpdateLesson(TrackEditor *self);
void editorGoRace(TrackEditor *self);
void editorClearTrack(TrackEditor *self);
BOOL editorTrackIsClosed(TrackEditor *self);
void editorJoinEnds(TrackEditor *self);
BOOL editorAddPoint(TrackEditor *self, const GridPoint *point);
void editorPackTrack(TrackEditor *self, u8 *out);
void editorQueue(TrackEditor *self, s32 x, s32 y);
void editorTouchStart(TrackEditor *self, s32 x, s32 y);
void editorShowStart(TrackEditor *self, const GridPoint *point, s32 piece);
void editorHearTrack(TrackEditor *self, TrackMessage *message);
void editorHearTurn(TrackEditor *self, TurnMessage *message);
void editorHearStroke(TrackEditor *self, StrokeMessage *message);
}

#endif
