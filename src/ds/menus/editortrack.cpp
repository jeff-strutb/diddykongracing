/* editortrack.cpp: the line that a player draws in the track editor: its points on the grid of hexagons, how it is drawn,
   packed, and sent to the others; and the lesson, which shows a shape of dots to follow with the pen. */
#include "ds.h"
#include "nitro.h"
#include "trackeditor.h"

extern "C" {

extern const EditorStep stepDoneA, stepDrawA, stepBeginB, stepDoneB, stepIdleA;
extern EditorStep stepIdleE;
extern const GuideShape lessonShapes[4];

/* STEP_IS of trackeditor.h for a step that is tested alone: the step is read again before it is looked whether it is NULL */
static inline BOOL stepDiffersAlone(const TrackEditor *self, const Method *inBlock, const Method *step)
{
    const Method *now = (const Method *) &self->step;
    BOOL differs = TRUE;
    const Method *rest = step;

    if (now->fn == inBlock->fn && (now->adjust == rest->adjust || ((const Method *) &self->step)->fn == NULL)) {
        differs = FALSE;
    }
    return differs;
}
#define STEP_IS_ALONE(self, block, n, own) (!stepDiffersAlone(self, &(block).steps[n], (const Method *) &(own)))

typedef enum { PIECE_NONE = -1 } HexPiece;                 /* a piece of road: its picture times two, and which of the pair */

s32 hexDirection(const GridPoint *from, const GridPoint *to);  /* the direction, 0 to 5 */
s32 hexPiece(s32 out, s32 in);                             /* the piece of road between two directions */
BOOL hexPieceIsEven(s32 piece);                                  /* a race can start on it */
BOOL hexAreNeighbours(const GridPoint *a, const GridPoint *b);     /* they are neighbours */
BOOL hexUnpackCells(const u8 *track, GridPoint *points);
BOOL hexUnpackPieces(const u8 *track, s32 *pieces);
void bitsWrite(u8 *bits, s32 at, u32 value, s32 count);
TrackCanvas *hexCanvasInit(TrackCanvas *self, u16 *pixels, s32 width, s32 height, s32 w, s32 h, s32 left, s32 top);
void hexCanvasSetColour(TrackCanvas *self, s32 colour);
void hexCanvasPlace(TrackCanvas *self, s32 x, s32 y, s32 *atX, s32 *atY);
void hexCanvasDrawPiece(TrackCanvas *self, s32 x, s32 y, s32 picture, fx32 alpha);
void hexCanvasClearCell(TrackCanvas *self, s32 x, s32 y);
void hexCanvasFill(TrackCanvas *self, s32 colour);
void *hexCanvasMakeIcon(TrackCanvas *self, void **picture, u16 *palette);
void *arrayNewTagged(u32 size, s32 group);
void arrayFree(void *p);
void menuPageAfterVBlank(Frontend *self);
void menuPageVBlank(Frontend *self);
void *sceneMakerDestroy(void *self);
void vecScale(fx32 s, const Vec *v, Vec *out);
void vecLerp(const Vec *a, const Vec *b, Vec *out, fx32 t);
BOOL vecIsZero(const Vec *v);
void vecZero(Vec *v);                                     /* all 0 */
fx32 vecDistanceSquared(const Vec *a, const Vec *b);                 /* the square of the distance */
TrackEditor *editorInit(TrackEditor *self);

BOOL editorCanStartAt(TrackEditor *self, const GridPoint *point, s32 *piece);
void editorWipePoint(TrackEditor *self, const GridPoint *point);
s32 editorFindPoint(TrackEditor *self, const GridPoint *point);
void editorDropDots(TrackEditor *self);
void editorForgetDots(TrackEditor *self);
void editorMakeDots(TrackEditor *self, const GuideShape *shape);
BOOL editorFollowDots(TrackEditor *self);
void editorPulseGuide(TrackEditor *self);
void editorDrawGuide(TrackEditor *self);

#define DOT_NEAR 0x64000

/* @implements ov2:020F5D38 ds editorForgetDots
   the pen has come to none of them yet */
void editorForgetDots(TrackEditor *self)
{
    for (u32 i = 0; i < GUIDE_DOTS; i++) {
        self->dots[i].passed = 0;
    }
    self->lastDot = -1;
}

/* @implements ov2:020F5D64 ds editorDropDots */
void editorDropDots(TrackEditor *self)
{
    for (u32 i = 0; i < GUIDE_DOTS; i++) {
        if (self->dots[i].sprite != NULL) {
            self->dots[i].sprite->release();
            self->dots[i].sprite = NULL;
        }
    }
    if (self->guide != NULL) {
        self->guide->release();
        self->guide = NULL;
    }
}

/* @implements ov2:020F5DAC ds editorMakeDots
   a dot at each corner of the shape, and one every five points of the screen between them */
void editorMakeDots(TrackEditor *self, const GuideShape *shape)
{
    const GridPoint *points = shape->points;
    s32 count = shape->count;

    self->dotCount = 0;
    editorDropDots(self);
    for (s32 i = 0; i < count; i++) {
        Vec corner;
        fx32 gap;
        s32 next = i + 1;

        if (next >= count) {
            next -= count;
        }
        gap = FX_MulFunc(0xA000, 0x800);
        vecSet(&corner, points[i].x << 12, points[i].y << 12, 0);
        self->dots[self->dotCount].sprite = spriteListAdd(gSprites, 0x9E8, 0x995, 1);
        self->dots[self->dotCount].pos = corner;
        self->dots[self->dotCount].corner = 1;
        self->dots[self->dotCount].passed = 0;
        self->dots[self->dotCount].sprite->moveTo(corner.x, corner.y);
        self->dotCount++;
        if (i != count - 1) {
            Vec to;
            Vec way;
            Vec direction;
            fx32 length;

            vecSet(&to, points[next].x << 12, points[next].y << 12, 0);
            VEC_Subtract(&to, &corner, &way);
            length = VEC_Mag(&way);
            VEC_Normalize(&way, &direction);
            for (fx32 at = 0; at + gap < length;) {
                Vec dot;

                at += gap;
                vecScale(at, &direction, &dot);
                VEC_Add(&corner, &dot, &dot);
                self->dots[self->dotCount].pos = dot;
                self->dots[self->dotCount].corner = 0;
                self->dotCount++;
            }
        }
    }
    self->guide = spriteListAddAt(gSprites, 0x137A, 0x137B, -0x30, -0x30, 1);
}

/* @implements ov2:020F5F78 ds editorUpdateLesson
   follow a shape, be praised, in the first lesson follow a second one, choose the start, and go to the race */
void editorUpdateLesson(TrackEditor *self)
{
    BOOL isNew = FALSE;

    if (self->lesson != self->lastLesson) {
        self->lastLesson = self->lesson;
        isNew = TRUE;
    }
    switch (self->lesson) {
    case LESSON_NONE:
        break;
    case LESSON_BEGIN:
        editorMakeDots(self, &lessonShapes[self->shape]);
        editorSetStep(self, stepIdleA);
        if (self->shape == 0) {
            self->lesson = LESSON_FOLLOW;
        } else {
            self->lesson = LESSON_FOLLOW_2;
        }
        break;
    case LESSON_FOLLOW:
        if (isNew) {
            editorHint(self, 0xFC4, TRUE);
            vecZero(&self->guideFrom);
            self->keys.mask &= ~KEY_A;
        }
        editorPulseGuide(self);
        editorDrawGuide(self);
        if (editorFollowDots(self)) {
            self->lesson = LESSON_WELL_DONE;
        }
        break;
    case LESSON_WELL_DONE:
        if (isNew) {
            editorClearTrack(self);
            editorDropDots(self);
            editorHint(self, 0xFC1, TRUE);
            self->waited = 0;
        } else if (editorHintIsRead(self)) {
            self->waited++;
            if (self->waited > 60 || (self->keys.pressed & KEY_A)) {
                self->shape = 1;
                self->lesson = LESSON_BEGIN;
            }
        }
        self->touching = 0;
        break;
    case LESSON_FOLLOW_2:
        if (isNew) {
            editorClearTrack(self);
            editorHint(self, 0xFC3, TRUE);
            self->keys.mask &= ~KEY_A;
        } else {
            editorPulseGuide(self);
            editorDrawGuide(self);
            if (editorFollowDots(self)) {
                self->lesson = LESSON_START;
            }
        }
        break;
    case LESSON_START:
        if (isNew) {
            editorHint(self, 0x1063, TRUE);
            editorDropDots(self);
        } else if (STEP_IS_ALONE(self, editorArenaAndSteps, 8, stepDoneB)) {
            self->lesson = LESSON_END;
        }
        break;
    case LESSON_END:
        if (isNew) {
            editorHint(self, 0xFC5, TRUE);
            self->waited = 0;
            self->keys.mask &= ~KEY_A;
        } else if (editorHintIsRead(self)) {
            self->keys.mask |= KEY_A;
            self->waited++;
            if (self->waited > 60 || (self->keys.pressed & KEY_A)) {
                editorPackTrack(self, gDrawnTrack);
                editorGoRace(self);
            }
        }
        self->touching = 0;
        break;
    }
    for (s32 i = 0; i < self->dotCount; i++) {
        if (self->dots[i].sprite != NULL && self->dots[i].corner) {
            spriteSetFlags(self->dots[i].sprite, SPRITE_HIDDEN);
        }
    }
    for (s32 i = 0; i < self->dotCount; i++) {
        if (self->dots[i].sprite != NULL && self->dots[i].corner) {
            spriteClearFlags(self->dots[i].sprite, SPRITE_HIDDEN);
            self->guideTo = self->dots[i].pos;
            if (i > 0 && !self->dots[i].passed) {
                break;
            }
            self->guideFrom = self->dots[i].pos;
        }
    }
}

/* @implements ov2:020F6270 ds editorGoRace */
void editorGoRace(TrackEditor *self)
{
    if (!self->racing) {
        editorSetStep(self, stepBeginB);
        self->racing = 1;
    }
}

/* the pen has come past these */
static inline void editorPassDots(TrackEditor *self, long from, long to)
{
    for (s32 i = from; i <= to; i++) {
        self->dots[i].passed = 1;
    }
}

/* @implements ov2:020F6294 ds editorFollowDots
   draws from dot to dot as long as the pen stays near, no further than the next corner; true when it has come round */
BOOL editorFollowDots(TrackEditor *self)
{
    Vec pen;
    s32 i;

    if (self->lastDot == -1) {
        editorClearTrack(self);
    }
    if (editorTrackIsClosed(self)) {
        return TRUE;
    }
    if (!self->touching) {
        return FALSE;
    }
    vecSet(&pen, self->touch.x << 12, self->touch.y << 12, 0);
    i = self->lastDot;
    if (i == -1) {
        self->touching = 0;
        editorClearTrack(self);
        if (vecDistanceSquared(&pen, &self->dots[0].pos) < DOT_NEAR) {
            self->lastDot = 0;
        }
    } else if (STEP_IS_ALONE(self, editorArenaAndSteps, 6, stepDrawA)) {
        s32 reached = -1;

        do {
            i++;
            if (i >= self->dotCount) {
                i -= self->dotCount;
            }
            if (vecDistanceSquared(&pen, &self->dots[i].pos) < DOT_NEAR) {
                reached = i;
            }
        } while (!self->dots[i].corner);
        if (reached != -1) {
            s32 from = self->lastDot;
            s32 end;
            s32 last;

            i = from + 1;
            while (i < self->dotCount && (i <= reached || i == 0)) {
                lineWalk(self->dots[from].pos.x >> 12, self->dots[from].pos.y >> 12, self->dots[i].pos.x >> 12,
                              self->dots[i].pos.y >> 12, editorStrokeDot, self);
                i++;
                from++;
                if (i >= self->dotCount && reached == 0) {
                    i = 0;
                }
            }
            end = reached > self->lastDot ? reached - 1 : self->dotCount - 1;
            editorPassDots(self, self->lastDot, end);
            self->dots[reached].passed = 1;
            last = self->lastDot;
            self->lastDot = reached;
            if ((self->lastDot == 0 && last > 0) || self->lastDot == self->dotCount - 1) {
                return TRUE;
            }
        }
    }
    return FALSE;
}

/* @implements ov2:020F6474 ds editorPulseGuide */
void editorPulseGuide(TrackEditor *self)
{
    self->guidePhase = fxWrap(self->guidePhase + 0x19, 0, FX_ONE);
    if (self->guide != NULL) {
        objPaletteRotate(self->guide->palette, 1, 0xF, 1, 1);
    }
}

/* @implements ov2:020F64B0 ds editorDrawGuide
   arrows, one for every twenty points of the screen, run from the last corner to the next */
void editorDrawGuide(TrackEditor *self)
{
    if (!vecIsZero(&self->guideFrom)) {
        s32 count;
        s32 angle;

        s32 height = absS32(self->guideTo.y - self->guideFrom.y);
        s32 width = absS32(self->guideTo.x - self->guideFrom.x);

        count = height > width ? divideS32(height >> 12, 20) : divideS32(width >> 12, 20);
        if (count <= 2) {
            count = 2;
        }
        angle = FX_Atan2Idx(self->guideTo.y - self->guideFrom.y, self->guideTo.x - self->guideFrom.x);
        for (s32 i = 0; i < count; i++) {
            Vec at;
            fx32 way = fxWrap(self->guidePhase + i * divideS32(FX_ONE, count), 0, FX_ONE);

            way = FX_MulFunc(0xCCD, way);
            vecLerp(&self->guideFrom, &self->guideTo, &at, way + 0x19A);
            spriteDrawSizedAt(self->guide, at.x >> 12, at.y >> 12, FX_ONE, FX_ONE, angle, 4);
        }
    }
}

/* @implements ov2:020F65A4 ds editorAfterVBlank
   takes wiped points from the canvas and draws the pieces of road, four at most in one frame while they fade in. The
   memory of the canvas is taken from the screen for that time */
void editorAfterVBlank(TrackEditor *self)
{
    s32 drawn;
    s32 first;

    GX_SetBankForSubBG(0);
    GX_SetBankForLCDC(4);
    for (s32 i = 0; i < self->wipedCount; i++) {
        hexCanvasClearCell(self->canvas, self->wiped[i].x, self->wiped[i].y);
    }
    self->wipedCount = 0;
    if (self->redrawAll) {
        hexCanvasFill(self->canvas, 0);
        self->redrawAll = 0;
    }
    drawn = 0;
    if (editorTrackIsClosed(self)) {
        first = 1;
    } else {
        first = 2;
    }
    for (s32 i = self->count - 1; i >= first; i--) {
        if (self->drawn[i - 1] < FX_ONE) {
            s32 middle = fxWrap(i - 1, 0, self->count - 2);
            s32 before = fxWrap(i - 2, 0, self->count - 2);
            s32 piece = editorPieceBetween(&self->points[before], &self->points[middle], &self->points[i]);

            if (drawn >= 4) {
                self->drawn[i - 1] = FX_ONE;
            }
            hexCanvasDrawPiece(self->canvas, self->points[i - 1].x, self->points[i - 1].y, piece >> 1,
                          self->drawn[i - 1] < FX_ONE ? self->drawn[i - 1] : FX_ONE);
            self->drawn[i - 1] += 0xF6;
            drawn++;
        }
    }
    editorDrawInk(self);
    GX_SetBankForLCDC(0);
    GX_SetBankForSubBG(4);
    bgSetFlush(&self->mainBack);
    bgSetFlush(&self->subBack);
    menuPageAfterVBlank(self);
}

/* @implements ov2:020F6724 ds editorVBlank */
void editorVBlank(TrackEditor *self)
{
    menuPageVBlank(self);
}

/* @implements ov2:020F672C ds editorClearTrack */
void editorClearTrack(TrackEditor *self)
{
    self->loaded = 0;
    self->lastPoint.x = -1;
    self->lastPoint.y = -1;
    self->count = 0;
    self->start.x = -1;
    self->start.y = -1;
    self->refusal = 0;
    self->redrawAll = 1;
    if (self->startArrow != NULL) {
        self->startArrow->release();
        self->startArrow = NULL;
    }
    editorForgetDots(self);
}

/* @implements ov2:020F6784 ds editorFindPoint */
s32 editorFindPoint(TrackEditor *self, const GridPoint *point)
{
    for (s32 i = 0; i < self->count; i++) {
        if (point->x == self->points[i].x && point->y == self->points[i].y) {
            return i;
        }
    }
    return -1;
}

/* @implements ov2:020F67C8 ds editorTrackIsClosed */
BOOL editorTrackIsClosed(TrackEditor *self)
{
    if (self->count > 3 && vec2Equal(&self->points[0], &self->points[self->count - 1])) {
        return TRUE;
    }
    return FALSE;
}

/* @implements ov2:020F67F4 ds editorJoinEnds
   the line has come next to its second point: the first one moves to its end, and it is closed */
void editorJoinEnds(TrackEditor *self)
{
    if (self->count > 4 && hexAreNeighbours(&self->points[1], &self->points[self->count - 1])) {
        self->points[0] = self->points[self->count - 1];
        editorWipePoint(self, &self->points[1]);
        self->drawn[1] = 0;
    }
}

/* @implements ov2:020F6850 ds editorCanStartAt
   the race starts only on some of the pieces */
BOOL editorCanStartAt(TrackEditor *self, const GridPoint *point, s32 *piece)
{
    s32 i = editorFindPoint(self, point);

    if (i >= 0) {
        s32 next = fxWrap(i + 1, 0, self->count - 2);
        s32 last = fxWrap(i - 1, 0, self->count - 2);
        s32 in = hexDirection(&self->points[i], &self->points[last]);
        s32 found = hexPiece(in, hexDirection(&self->points[i], &self->points[next]));

        if (hexPieceIsEven(found)) {
            if (piece != NULL) {
                *piece = found;
            }
            return TRUE;
        }
    }
    return FALSE;
}

/* @implements ov2:020F68D0 ds editorAddPoint
   a line that comes back over itself is cut off there; only its beginning may be met again, when it is longer than three */
BOOL editorAddPoint(TrackEditor *self, const GridPoint *point)
{
    if (editorTrackIsClosed(self)) {
        self->refusal = TRACK_IS_CLOSED;
        return FALSE;
    }
    if (self->count == TRACK_FULL) {
        self->refusal = TRACK_IS_FULL;
        return FALSE;
    }
    if (point->x == -1 || point->y == -1) {
        self->refusal = TRACK_NO_PLACE;
        return FALSE;
    }
    for (s32 i = 0; i < self->count; i++) {
        if (vec2Equal(&self->points[i], point) && (i != 0 || self->count <= 3)) {
            if (i <= 3) {
                i = 0;
            }
            for (s32 j = i; j < self->count; j++) {
                editorWipePoint(self, &self->points[j]);
            }
            self->count = i;
            break;
        }
    }
    self->points[self->count] = *point;
    self->drawn[self->count] = 0;
    self->count++;
    return TRUE;
}

/* @implements ov2:020F69B4 ds editorWipePoint */
void editorWipePoint(TrackEditor *self, const GridPoint *point)
{
    self->wiped[self->wipedCount++] = *point;
}

/* @implements ov2:020F69DC ds editorPackTrack
   see PackedTrack; it begins where the race starts */
void editorPackTrack(TrackEditor *self, u8 *out)
{
    s32 first;
    s32 count = self->count - 1;
    s32 i;

    MI_CpuFill8(out, 0, TRACK_BYTES);
    out[0] = count;
    out[1] = fxClamp(self->size, 0, 0xFFF) >> 4;
    if (self->start.x == -1 || self->start.y == -1) {
        self->start = self->points[0];
    }
    first = editorFindPoint(self, &self->start);
    if (first < 0 || first >= count) {
        first = 0;
    }
    i = 0;
    if (i < count) {
        s32 last = count - 1;

        do {
            s32 from = fxWrap(i + first, 0, last);
            s32 to = fxWrap(from + 1, 0, last);

            if (i == 0) {
                out[2] = self->points[from].x;
                out[3] = self->points[from].y;
            }
            bitsWrite(out + 4, i * 3, hexDirection(&self->points[from], &self->points[to]), 3);
            i++;
        } while (i < count);
    }
}

/* @implements ov2:020F6ADC ds editorQueue
   a point of the pen for the others; they go out when there are ten. Instead of a point, by y: FE send now, FF a new
   drawing, FD the next point is the start, FC the size, x times 32 */
void editorQueue(TrackEditor *self, s32 x, s32 y)
{
    self->queue[self->queued][0] = x;
    self->queue[self->queued][1] = y;
    self->queued++;
    if (self->queued == 10 || y == 0xFE) {
        if (playersAreMany()) {
            StrokeMessage message;

            message.kind = MSG_STROKE;
            message.kind |= 0x40;
            message.kind |= 0x80;
            MI_CpuCopy8(self->queue, message.points, sizeof(message.points));
            netMessagesPost(gNet, &message, sizeof(message), ALL_PLAYERS);
        }
        self->queued = 0;
    }
}

/* @implements ov2:020F6B60 ds editorTouchStart
   the pen is at a dot of the screen: the race begins there, if the line has a fitting piece */
void editorTouchStart(TrackEditor *self, s32 x, s32 y)
{
    GridPoint point;
    s32 piece;

    hexCellAt(x - 0x18 - self->left, y - 0x18, FALSE, &self->lastPoint, &point);
    if (!vec2Equal(&self->lastPoint, &point)) {
        self->lastPoint = point;
        if (editorCanStartAt(self, &self->lastPoint, &piece)) {
            editorShowStart(self, &self->lastPoint, piece);
            soundPlaySimple(0x1A, FX_ONE, 0, 0);
            editorSetStep(self, stepDoneA);
        } else if (editorFindPoint(self, &self->lastPoint) != -1) {
            soundMenuDenied();
        }
    }
}

/* @implements ov2:020F6BF4 ds editorShowStart
   the arrow at the start, turned as the piece of road lies */
void editorShowStart(TrackEditor *self, const GridPoint *point, s32 piece)
{
    s32 x, y;

    self->start = *point;
    if (self->startArrow == NULL) {
        self->startArrow = spriteListAdd(gSprites, 0x109E, 0x109F, 1);
        spriteListSetOrder(gSprites, self->startArrow, 0x97, 0);
        spriteSetFlags(self->startArrow, SPRITE_F4);
        spriteSetSize(self->startArrow, 0x2000, 0x2000, 0);
    }
    hexCanvasPlace(self->canvas, self->start.x, self->start.y, &x, &y);
    x += 8;
    y += 5;
    self->startArrow->moveTo(x << 12, y << 12);
    spriteSetFrame(self->startArrow, piece >> 1);
}

/* @implements ov2:020F6CA4 ds editorHearTrack
   half of a track; with both it is shown, and raced if the message says so */
void editorHearTrack(TrackEditor *self, TrackMessage *message)
{
    MI_CpuCopy8(message->data, gDrawnTrack + (message->part == 0 ? 0 : TRACK_HALF),
                message->part == 0 ? TRACK_HALF : TRACK_BYTES - TRACK_HALF);
    self->partsHeard |= 1 << message->part;
    if (self->partsHeard == 3) {
        editorTakeTrack(self, gDrawnTrack);
        if (!message->begin) {
            self->partsHeard = 0;
        }
    }
}

/* @implements ov2:020F6D04 ds editorHearTurn */
void editorHearTurn(TrackEditor *self, TurnMessage *message)
{
    hexOwnerSet(message->player);
}

/* @implements ov2:020F6D10 ds editorHearStroke
   see editorQueue */
void editorHearStroke(TrackEditor *self, StrokeMessage *message)
{
    BOOL isStart = FALSE;

    for (s32 i = 0; i < 10; i++) {
        s32 y = message->points[i * 2 + 1];
        s32 x = message->points[i * 2];

        if (y == 0xFE) {
            break;
        }
        if (y == 0xFF) {
            editorSetStep(self, stepIdleE);
        } else if (y == 0xFD) {
            isStart = TRUE;
        } else if (y == 0xFC) {
            editorSetSize(self, x << 5);
        } else if (!isStart) {
            self->lastStroke = self->stroke;
            self->stroke.x = x;
            self->stroke.y = y;
            if (self->strokeBegins) {
                self->lastStroke = self->stroke;
                self->strokeBegins = 0;
            } else {
                lineWalk(self->lastStroke.x, self->lastStroke.y, self->stroke.x, self->stroke.y,
                              editorStrokeDot, self);
            }
        } else {
            editorTouchStart(self, x, y);
        }
    }
}

/* @implements ov2:020F6DDC ds trackMakeThumbnail
   a small picture of a packed track, and its palette */
void *trackMakeThumbnail(const u8 *track, void **picture, u16 *palette)
{
    s32 pieces[TRACK_FULL];
    GridPoint points[TRACK_FULL];
    u16 *pixels = (u16 *) arrayNewTagged(0xA8 * 0xA8 * sizeof(u16), 0x29);
    TrackCanvas *canvas = (TrackCanvas *) objectNewTagged(sizeof(TrackCanvas), 0x29);
    void *made;

    if (canvas != NULL) {
        canvas = hexCanvasInit(canvas, pixels, 0xA8, 0xA8, 0xA8, 0xA8, 0x10, 0xA);
    }
    hexCanvasFill(canvas, 0x2B26);
    hexCanvasSetColour(canvas, 0x7C00);
    hexUnpackPieces(track, pieces);
    hexUnpackCells(track, points);
    for (s32 i = 0; i < track[0]; i++) {
        HexPiece piece = (HexPiece) pieces[i];

        hexCanvasDrawPiece(canvas, points[i].x, points[i].y, piece >> 1, FX_ONE);
    }
    made = hexCanvasMakeIcon(canvas, picture, palette);
    objectFree(canvas);
    arrayFree(pixels);
    return made;
}

/* @implements ov2:020F6E94 ds editorMakerDestroy
   of the object that makes the editor when its mode begins */
void *editorMakerDestroy(void *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov2:020F6EA0 ds editorMake */
TrackEditor *editorMake(void)
{
    TrackEditor *editor = (TrackEditor *) objectNew(sizeof(TrackEditor));

    if (editor != NULL) {
        editor = editorInit(editor);
    }
    return editor;
}

}
