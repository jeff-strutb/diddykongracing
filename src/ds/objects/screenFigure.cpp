/* screenFigure.cpp: the figure that stands on a menu's screen. It arrives with one long animation and drags a trail
   behind it, then it stands and plays its idle animations: always the first one again, now and then another. It blinks
   by itself. Between them stands the drawing of its neighbour, a thing whose picture slides over it. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "worldobject.h"

/* walks through the frames of a picture and counts how often it went round */
typedef struct {
    u16 running;                                /* 00 */
    u16 f02;
    u16 rounds;                                 /* 04 */
    u16 count;                                  /* 06 */
    fx32 frame;                                 /* 08 */
    fx32 speed;                                 /* 0C */
} FrameWalker;

typedef struct {
    u8 pad00[0xCA];
    u8 active;                                  /* CA */
} FigureTrail;

enum { FIGURE_ARRIVES = 1, FIGURE_STANDS = 2 };

struct ScreenFigure : VisibleObject {
    ObjectModel model;                          /* 78 */
    u8 anim[0xB8];                              /* 9C */
    Mtx43 matrix;                               /* 154 */
    fx32 slide;                                 /* 184: of the neighbour's picture */
    s32 mode;                                   /* 188 */
    s32 lastMode;                               /* 18C */
    u8 pad190[4];
    s32 blinkWait;                              /* 194: frames until it blinks, below 0 */
    FrameWalker blink;                          /* 198 */
    s32 idle;                                   /* 1A8: the idle animation that plays */
    FigureTrail *trail;                         /* 1AC */
    Mtx43 before;                               /* 1B0: the matrix of the hand in the last frame */
};

/* what it does while it stands */
typedef struct {
    s16 file;                                   /* 0 */
    s32 how;                                    /* 4: 2 once, 3 again and again */
    fx32 speed;                                 /* 8 */
    u8 least, most;                             /* C: how often it plays before another one may come, and must */
} FigureIdle;

extern u8 vtScreenFigure[], vtScreenFigurePart[];
extern FigureIdle gFigureIdles[6];

s32 fxWrap(s32 value, s32 low, s32 high);        /* brought back to the other end when it runs over */
void animStateUpdate(FrameWalker *self, s32 frames, fx32 speed);
void animPlayerInit(void *anim);
void animPlayerSetData(void *anim, void *each, void *arg);
void animPlayerAddBone(void *anim, s32 joint);
void animPlayerStartFile(void *anim, s32 file, s32 blend, s32 a, s32 how, fx32 speed);
void animPlayerUpdateSame(void *anim);
s32 animPlayerGetLoops(void *anim);                          /* how often it has played */
void modelSlideTexture(ObjectModel *model, GXDLInfo *info, fx32 s, fx32 t);
void wheelTrailSetHot(FigureTrail *trail, BOOL on);
void modelObjectDraw(void);
void screenFigureLeaveTrail(void);

static inline u32 figureRandom(u32 limit)
{
    gRandom.x = gRandom.add + (s64) gRandom.mul * (s64) gRandom.x;
    return (s64) (gRandom.x >> 32) * limit >> 32;
}

/* @implements ov2:020EA8E8 ds screenFigureStart */
void screenFigureStart(ScreenFigure *self)
{
    modelLoad(&self->model, 0x5FB);
    animPlayerInit(self->anim);
    self->lastMode = 0;
    self->mode = 0;
    self->blinkWait = 0;
    self->idle = 0;
    self->trail = (FigureTrail *) objectListMakeOwn(gObjects, 0x113, 4, self->pos.x, self->pos.y, self->pos.z);
    self->trail->active = 0;
    wheelTrailSetHot(self->trail, FALSE);
    MTX_Identity43_(&self->before);
}

/* @implements ov2:020EA958 ds screenFigureShow
   lets it arrive, or puts it there at once */
void screenFigureShow(ScreenFigure *self, BOOL arrives)
{
    self->mode = arrives ? FIGURE_ARRIVES : FIGURE_STANDS;
    self->update();
}

/* @implements ov2:020EA974 ds screenFigureUpdate */
void screenFigureUpdate(ScreenFigure *self)
{
    BOOL fresh = FALSE;

    if (self->mode != self->lastMode) {
        self->lastMode = self->mode;
        fresh = TRUE;
    }
    switch (self->mode) {
    case FIGURE_ARRIVES:
        if (fresh) {
            animPlayerStartFile(self->anim, 0x601, 10, 0, 2, 0x3666);
        }
        if (animPlayerGetLoops(self->anim) > 0) {
            self->mode = FIGURE_STANDS;
        }
        break;
    case FIGURE_STANDS: {
        BOOL next = FALSE;

        if (fresh) {
            next = TRUE;
            self->idle = 0;
        } else {
            s32 played = animPlayerGetLoops(self->anim);

            if ((played >= gFigureIdles[self->idle].least && figureRandom(100) > 60)
                || played >= gFigureIdles[self->idle].most) {
                next = TRUE;
                if (figureRandom(100) > 30) {
                    self->idle = 0;
                } else {
                    self->idle += figureRandom(5);
                    self->idle = fxWrap(self->idle, 0, 5);
                }
            }
        }
        if (next) {
            animPlayerStartFile(self->anim, gFigureIdles[self->idle].file, 15, 0, gFigureIdles[self->idle].how,
                          gFigureIdles[self->idle].speed);
        }
        break;
    }
    }
    if (self->blinkWait < 0) {
        self->blinkWait++;
    } else {
        animStateUpdate(&self->blink, 4, 0xB33);
        if ((s32) self->blink.rounds >= 2) {
            self->blink.rounds = 0;
            self->blinkWait = -figureRandom(110);
        }
    }
    animPlayerUpdateSame(self->anim);
    animPlayerSetData(self->anim, (void *) screenFigureLeaveTrail, self);
    animPlayerAddBone(self->anim, 0);
    placedGetMtx(self, &self->matrix);
}

/* @implements ov2:020EAB88 ds screenFigureDestroy */
ScreenFigure *screenFigureDestroy(ScreenFigure *self)
{
    *(void **) self = vtScreenFigure;
    self->vtDrawable = vtScreenFigurePart;
    modelDestroy(&self->model);
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov2:020EABB0 ds screenFigureDelete */
ScreenFigure *screenFigureDelete(ScreenFigure *self)
{
    *(void **) self = vtScreenFigure;
    self->vtDrawable = vtScreenFigurePart;
    modelDestroy(&self->model);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov2:020EABDC ds screenFigureTold
   its page tells it a flag of the present choice; it does nothing with it */
void screenFigureTold(ScreenFigure *self, BOOL flag)
{
}

/* @implements ov2:020EABE0 ds screenFigureHasArrived */
BOOL screenFigureHasArrived(ScreenFigure *self)
{
    if (self->mode == FIGURE_STANDS || animPlayerGetLoops(self->anim) == 1) {
        return TRUE;
    }
    return FALSE;
}

/* @implements ov2:020EAC00 ds slidingFigureDraw
   the neighbour of another kind: its picture slides sideways, its body is kept as a display list */
void slidingFigureDraw(ScreenFigure *self, ViewCamera *view)
{
    GXDLInfo list;

    drawListBegin(&list);
    modelSlideTexture(&self->model, &list, self->slide, 0);
    self->slide = (self->slide - 0x333) & 0x1FFFF;
    modelBegin(&self->model, (u8 *) view + 0xC, &self->matrix, &list);
    drawListEnd(&list);
    if (self->list == -1) {
        keptListBegin(self->model.listSize, &self->list, &list);
        modelFinish(&self->model, &list);
        keptListEnd(self->list, &list);
    }
    keptListDraw(self->list);
}

/* @implements ov2:020EAC8C ds slidingFigurePartDraw
   from the part at 0x48 to the whole: the compiler's step */
asm void slidingFigurePartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =slidingFigureDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements ov2:020EACA8 ds screenFigurePartDraw */
asm void screenFigurePartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =modelObjectDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
