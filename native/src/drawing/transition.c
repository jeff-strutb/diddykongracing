/* transition.c: the transitions between screens. One runs at a time: a fade, a shape that closes
 * over the screen or opens from it, or a change from the last colour to a new one. A shape is a flat
 * net of coloured vertices, and its vertices move from one set of places to another. The places are
 * those of a window of 4:3; the net is stretched with the window, so that it covers all of it.
 */
#include "game.h"
#include "netrace.h"

#define TRANSITION_COLOUR 0xFFFF00FF
#define TRANSITION_OUT 0x80             /* uncovers the screen; else covers it */
#define TRANSITION_RETURN 0x40          /* a fade that goes back when its hold is over */
#define TRANSITION_KIND 0x3F

#define KIND_FADE 0
#define KIND_SIDES 1                    /* closes from the left and the right */
#define KIND_ENDS 2                     /* closes from the top and the bottom */
#define KIND_IRIS 3                     /* an ellipse */
#define KIND_WAVES 4                    /* a ragged edge */
#define KIND_SLANT 5                    /* from both sides with slanted edges */
#define KIND_COLOUR 6                   /* from the last colour to this one, all opaque */

#define STATE_OFF 0
#define STATE_ON 1
#define STATE_ENDED -1

#define HOLD_FOREVER 0xFFFF
#define SHAPE_DEPTH -16
#define DRAW_BOTH_SIDES 0x40

#define IRIS_STEPS 9                    /* points of a half ellipse */
#define IRIS_ROW (IRIS_STEPS * 2)       /* vertices of a half ring: inner and outer in turn */
#define IRIS_VERTICES (IRIS_ROW * 4)
#define IRIS_TRIANGLES 64
#define IRIS_ANGLE 0x1000
#define IRIS_WIDTH 240.0f
#define IRIS_HEIGHT 180.0f
#define IRIS_EDGE 1.2f                  /* how far out the soft edge ends */
#define FLAT_HEIGHT 1.2f                /* the net is drawn a little taller than its places */

#define WIDTH 320
#define HEIGHT 240
#define COMBINE_PRIMITIVE_0 0xFFFFFF    /* the colour is the primitive's */
#define COMBINE_PRIMITIVE_1 0xFFFDF6FB

extern s32 gTransitionsOff;
extern s32 gTransitionDelay;            /* ticks before one that uncovers starts to move */
extern s32 gTransitionReturns;
extern s32 gTransitionState;
extern u16 gTransitionTicks;            /* left to run */
extern u16 gTransitionHold;             /* left to stay after that */
extern u16 gTransitionDuration;
extern s8 gTransitionCovers;
extern Gfx gTransitionFlatMode[];
extern Gfx gTransitionShapeMode[];

/* The shapes: places (x, y), then byte lists: for each vertex the number of its first and last place
 * (counted in single coordinates) and its first and last alpha; then three vertices a triangle */
extern s16 gTransitionSidesPlaces[];
extern s16 gTransitionEndsPlaces[];
extern u8 gTransitionBarsOpen[];
extern u8 gTransitionBarsClosed[];
extern u8 gTransitionBarsCorners[];
extern u8 gTransitionBarsAlpha[];
extern s16 gTransitionSlantPlaces[];
extern u8 gTransitionSlantOpen[];
extern u8 gTransitionSlantClosed[];
extern u8 gTransitionSlantCorners[];
extern u8 gTransitionSlantAlpha[];
extern s16 gTransitionWavesPlaces[];
extern u8 gTransitionWavesClosed[];
extern u8 gTransitionWavesOpen[];
extern u8 gTransitionWavesAlpha[];
extern u8 gTransitionWavesCorners[];

extern s32 gTransitionKind;
extern u8 gTransitionR;
extern u8 gTransitionG;
extern u8 gTransitionB;
extern u8 gTransitionA;
extern s32 gTransitionFixedR;           /* the changing colour, 16 bits of fraction */
extern s32 gTransitionFixedG;
extern s32 gTransitionFixedB;
extern s32 gTransitionStepR;
extern s32 gTransitionStepG;
extern s32 gTransitionStepB;
extern f32 gTransitionAlpha;
extern f32 gTransitionAlphaStep;
extern f32 gIrisWidth;
extern f32 gIrisHeight;
extern f32 gIrisWidthStep;
extern f32 gIrisHeightStep;
extern f32 gIrisWidthEnd;
extern f32 gIrisHeightEnd;
extern Vec3f *gTransitionPlaces;        /* where each vertex is; z is its alpha */
extern Vec3f *gTransitionSteps;
extern Vec3f *gTransitionPlacesEnd;
extern s32 gTransitionVertexCount;
extern MtxF gFlatMatrix;

/* the net of the shape that runs, NULL when there is none */
static Vertex *gTransitionNet;
static Triangle *gTransitionNetTriangles;
static u32 gTransitionSerial;           /* one more for each: a new one is not blended with the last */

/* @implements 0x800C01D8 us transitionBegin
   WHAT IT DOES: starts a transition in place of the one that runs
   HOW: keeps the last colour for the colour change, then lets the kind set itself up; one that
   uncovers the screen waits two of the console's frames first
   WAITS: no
   entry: the transition, or NULL to end only; exit: the state, 0 when none was started */
s32 transitionBegin(const Transition *transition) {
    if (transition != NULL && !netRaceTells(TELLS_FADE, transition->type | transition->duration << 8)) {
        return 0;
    }
    if (gTransitionsOff) {
        return 0;
    }
    transitionEnd();
    if (transition == NULL) {
        return 0;
    }
    gTransitionSerial++;
    gTransitionTicks = transition->duration;
    gTransitionDuration = transition->duration;
    gTransitionHold = transition->hold;
    gTransitionCovers = !(transition->type & TRANSITION_OUT);
    gTransitionKind = transition->type & TRANSITION_KIND;
    gTransitionReturns = transition->type & TRANSITION_RETURN;
    gTransitionDelay = 0;
    if (!gTransitionCovers) {
        gTransitionDelay += tickCount(2);
    }
    if (gTransitionTicks > 0) {
        gTransitionFixedR = gTransitionR;
        gTransitionFixedG = gTransitionG;
        gTransitionFixedB = gTransitionB;
        gTransitionR = transition->r;
        gTransitionG = transition->g;
        gTransitionB = transition->b;
        switch (gTransitionKind) {
            case KIND_FADE:
                transitionFadeBegin();
                break;
            case KIND_SIDES:
                transitionShapeBegin(12, 8, gTransitionSidesPlaces, gTransitionBarsOpen, gTransitionBarsClosed,
                                     gTransitionBarsAlpha, gTransitionBarsAlpha, gTransitionBarsCorners);
                break;
            case KIND_ENDS:
                transitionShapeBegin(12, 8, gTransitionEndsPlaces, gTransitionBarsOpen, gTransitionBarsClosed,
                                     gTransitionBarsAlpha, gTransitionBarsAlpha, gTransitionBarsCorners);
                break;
            case KIND_IRIS:
                transitionIrisBegin();
                break;
            case KIND_WAVES:
                transitionShapeBegin(92, 80, gTransitionWavesPlaces, gTransitionWavesOpen, gTransitionWavesClosed,
                                     gTransitionWavesAlpha, gTransitionWavesAlpha, gTransitionWavesCorners);
                break;
            case KIND_SLANT:
                transitionShapeBegin(10, 6, gTransitionSlantPlaces, gTransitionSlantOpen, gTransitionSlantClosed,
                                     gTransitionSlantAlpha, gTransitionSlantAlpha, gTransitionSlantCorners);
                break;
            case KIND_COLOUR:
                transitionColourBegin();
                break;
        }
    }
    return gTransitionState;
}

/* @implements 0x800C0494 us transitionUpdate
   WHAT IT DOES: moves the transition on by a tick
   HOW: at most 5 ticks; when time and hold are both over it ends, else its kind moves it
   WAITS: no
   entry: ticks passed; exit: the state: 0 none, 1 runs, -1 its time is over */
s32 transitionUpdate(s32 ticks) {
    if (gTransitionDelay) {
        gTransitionDelay--;
        ticks = 0;
    } else if (ticks > 5) {
        ticks = 5;
    }
    if (gTransitionState) {
        if (gTransitionTicks == 0) {
            gTransitionState = STATE_ENDED;
        }
        if (gTransitionTicks == 0 && gTransitionHold == 0) {
            transitionEnd();
        } else {
            switch (gTransitionKind) {
                case KIND_FADE:
                    transitionFadeUpdate(ticks);
                    break;
                case KIND_SIDES:
                case KIND_ENDS:
                case KIND_WAVES:
                case KIND_SLANT:
                    transitionShapeUpdate(ticks);
                    break;
                case KIND_IRIS:
                    transitionIrisUpdate(ticks);
                    break;
                case KIND_COLOUR:
                    transitionColourUpdate(ticks);
                    break;
            }
        }
    }
    return gTransitionState;
}

/* @implements 0x800C05C8 us transitionDraw
   WHAT IT DOES: draws the transition over the finished picture
   HOW: with the flat camera, stretched as the window is wider or taller than 4:3
   WAITS: no
   entry: the display list, matrix and vertex pointers; exit: the same, moved on */
void transitionDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices) {
    f32 wide;
    f32 tall;

    if (gTransitionState) {
        MachineView(&wide, &tall);
        gxKey((*dlist)++, &gTransitionSerial, gTransitionSerial, 0);
        cameraSetFlatHeight(FLAT_HEIGHT * tall);
        gFlatMatrix[0][0] = wide;
        cameraDrawFlat(dlist, mtx);
        gFlatMatrix[0][0] = 1.0f;
        cameraSetFlatHeight(1.0f);
        switch (gTransitionKind) {
            case KIND_FADE:
                transitionFadeDraw(dlist, mtx, vertices);
                break;
            case KIND_SIDES:
                transitionSidesDraw(dlist, mtx, vertices);
                break;
            case KIND_ENDS:
                transitionEndsDraw(dlist, mtx, vertices);
                break;
            case KIND_IRIS:
                transitionIrisDraw(dlist, mtx, vertices);
                break;
            case KIND_WAVES:
                transitionWavesDraw(dlist, mtx, vertices);
                break;
            case KIND_SLANT:
                transitionSlantDraw(dlist, mtx, vertices);
                break;
            case KIND_COLOUR:
                transitionColourDraw(dlist, mtx, vertices);
                break;
        }
        cameraDrawView(dlist, mtx);
    }
}

/* @implements 0x800C0724 us transitionEnd
   WHAT IT DOES: ends the transition and frees its shape
   HOW: the net and the places are pieces of memory of their own; the iris has no places
   WAITS: no
   entry: nothing; exit: the state 0 */
void transitionEnd(void) {
    if (gTransitionNet != NULL) {
        memFree(gTransitionNet);
        memFree(gTransitionNetTriangles);
        gTransitionNet = NULL;
        gTransitionNetTriangles = NULL;
    }
    if (gTransitionPlaces != NULL) {
        memFree(gTransitionPlaces);
        gTransitionPlaces = NULL;
    }
    gTransitionState = STATE_OFF;
}

/* @implements 0x800C0780 us transitionFadeBegin
   WHAT IT DOES: sets up a fade
   HOW: alpha from 255 down when it uncovers, from 0 up when it covers
   WAITS: no
   entry: gTransitionCovers; exit: gTransitionAlpha and its step for a tick */
void transitionFadeBegin(void) {
    if (!gTransitionCovers) {
        gTransitionAlpha = 255.0f;
        gTransitionAlphaStep = -255.0f / gTransitionTicks;
    } else {
        gTransitionAlpha = 0.0f;
        gTransitionAlphaStep = 255.0f / gTransitionTicks;
    }
    gTransitionState = STATE_ON;
}

/* @implements 0x800C0834 us transitionFadeUpdate
   WHAT IT DOES: moves a fade on, holds it, and turns it back when it is one that returns
   HOW: ticks left over from one part go into the next
   WAITS: no
   entry: ticks; exit: gTransitionA */
void transitionFadeUpdate(s32 ticks) {
    s32 done;

    do {
        done = TRUE;
        if (gTransitionTicks > 0) {
            if (ticks < gTransitionTicks) {
                gTransitionAlpha += gTransitionAlphaStep * ticks;
                gTransitionTicks -= ticks;
            } else {
                if (gTransitionAlphaStep < 0.0f) {
                    gTransitionAlpha = 0.0f;
                } else {
                    gTransitionAlpha = 255.0f;
                }
                ticks -= gTransitionTicks;
                gTransitionTicks = 0;
                done = FALSE;
            }
            if (gTransitionAlpha < 0.0f) {
                gTransitionAlpha = 0.0f;
            } else if (gTransitionAlpha > 255.0f) {
                gTransitionAlpha = 255.0f;
            }
            gTransitionA = gTransitionAlpha;
        } else if (gTransitionHold != HOLD_FOREVER) {
            if (ticks < gTransitionHold) {
                gTransitionHold -= ticks;
            } else {
                ticks -= gTransitionHold;
                gTransitionHold = 0;
                if (gTransitionReturns) {
                    gTransitionReturns = FALSE;
                    gTransitionTicks = gTransitionDuration;
                    gTransitionAlphaStep = -gTransitionAlphaStep;
                    done = FALSE;
                }
            }
        }
    } while (!done && ticks > 0);
}

/* @implements 0x800C0A08 us transitionFadeDraw
   WHAT IT DOES: draws a fade
   HOW: one rectangle over the whole screen in the colour and alpha
   WAITS: no
   entry: the display list, matrix and vertex pointers; exit: the display list, moved on */
void transitionFadeDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices) {
    gSPDisplayList((*dlist)++, gTransitionFlatMode);
    gDPSetPrimColor((*dlist)++, 0, 0, gTransitionR, gTransitionG, gTransitionB, gTransitionA);
    gDPSetCombine((*dlist)++, COMBINE_PRIMITIVE_0, COMBINE_PRIMITIVE_1);
    gDPFillRectangle((*dlist)++, 0, 0, WIDTH, HEIGHT);
    drawReset(dlist);
}

/* @implements 0x800C0B00 us transitionShapeBegin
   WHAT IT DOES: sets up a shape whose vertices move
   HOW: a net of vertices and triangles, and for each vertex its first place, its step and its last
   place; one that uncovers goes from last to first
   WAITS: no
   entry: the counts and the shape's tables; exit: the net filled but for the places, which each update
   writes */
void transitionShapeBegin(s32 vertexCount, s32 triangleCount, s16 *places, u8 *from, u8 *to, u8 *alphaFrom,
                          u8 *alphaTo, u8 *corners) {
    s32 i;
    u8 *swap;

    gTransitionNet = memAllocOutside(vertexCount * sizeof(Vertex), TRANSITION_COLOUR);
    gTransitionNetTriangles = memAllocOutside(triangleCount * sizeof(Triangle), TRANSITION_COLOUR);
    gTransitionPlaces = memAllocOutside(vertexCount * 3 * sizeof(Vec3f), TRANSITION_COLOUR);
    gTransitionSteps = gTransitionPlaces + vertexCount;
    gTransitionPlacesEnd = gTransitionSteps + vertexCount;
    if (!gTransitionCovers) {
        swap = from;
        from = to;
        to = swap;
        swap = alphaFrom;
        alphaFrom = alphaTo;
        alphaTo = swap;
    }
    for (i = 0; i < vertexCount; i++) {
        gTransitionPlaces[i].x = places[from[i]];
        gTransitionPlaces[i].y = places[from[i] + 1];
        gTransitionPlaces[i].z = alphaFrom[i];
        gTransitionPlacesEnd[i].x = places[to[i]];
        gTransitionPlacesEnd[i].y = places[to[i] + 1];
        gTransitionPlacesEnd[i].z = alphaTo[i];
        gTransitionSteps[i].x = (gTransitionPlacesEnd[i].x - gTransitionPlaces[i].x) / gTransitionTicks;
        gTransitionSteps[i].y = (gTransitionPlacesEnd[i].y - gTransitionPlaces[i].y) / gTransitionTicks;
        gTransitionSteps[i].z = (gTransitionPlacesEnd[i].z - gTransitionPlaces[i].z) / gTransitionTicks;
        gTransitionNet[i].z = SHAPE_DEPTH;
        gTransitionNet[i].r = gTransitionR;
        gTransitionNet[i].g = gTransitionG;
        gTransitionNet[i].b = gTransitionB;
    }
    for (i = 0; i < triangleCount; i++) {
        gTransitionNetTriangles[i].vi.s.flags = DRAW_BOTH_SIDES;
        gTransitionNetTriangles[i].vi.s.vi0 = corners[i * 3];
        gTransitionNetTriangles[i].vi.s.vi1 = corners[i * 3 + 1];
        gTransitionNetTriangles[i].vi.s.vi2 = corners[i * 3 + 2];
    }
    gTransitionState = STATE_ON;
    gTransitionVertexCount = vertexCount;
}

/* @implements 0x800C1130 us transitionShapeUpdate
   WHAT IT DOES: moves a shape's vertices on
   HOW: by their steps while there is time; then they are put on their last places
   WAITS: no
   entry: ticks; exit: the net's vertices */
void transitionShapeUpdate(s32 ticks) {
    s32 i;
    f32 scale;

    scale = ticks;
    if (gTransitionTicks > 0) {
        if (ticks < gTransitionTicks) {
            for (i = 0; i < gTransitionVertexCount; i++) {
                gTransitionPlaces[i].x += scale * gTransitionSteps[i].x;
                gTransitionPlaces[i].y += scale * gTransitionSteps[i].y;
                gTransitionPlaces[i].z += scale * gTransitionSteps[i].z;
            }
            gTransitionTicks -= ticks;
        } else {
            for (i = 0; i < gTransitionVertexCount; i++) {
                gTransitionPlaces[i].x = gTransitionPlacesEnd[i].x;
                gTransitionPlaces[i].y = gTransitionPlacesEnd[i].y;
                gTransitionPlaces[i].z = gTransitionPlacesEnd[i].z;
            }
            gTransitionTicks = 0;
        }
        for (i = 0; i < gTransitionVertexCount; i++) {
            gTransitionNet[i].x = gTransitionPlaces[i].x;
            gTransitionNet[i].y = gTransitionPlaces[i].y;
            gTransitionNet[i].a = (s32) gTransitionPlaces[i].z;
        }
    } else if (gTransitionHold != HOLD_FOREVER) {
        if (ticks < gTransitionHold) {
            gTransitionHold -= ticks;
        } else {
            gTransitionHold = 0;
        }
    }
}

/* @implements 0x800C13E4 us transitionSidesDraw
   WHAT IT DOES: draws the shape that closes from the sides
   HOW: 12 vertices, 8 triangles
   WAITS: no
   entry: the display list, matrix and vertex pointers; exit: the display list, moved on */
void transitionSidesDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices) {
    drawReset(dlist);
    gSPDisplayList((*dlist)++, gTransitionShapeMode);
    gSPVertices((*dlist)++, gTransitionNet, 12);
    gSPTriangles((*dlist)++, gTransitionNetTriangles, 8, 0);
    drawReset(dlist);
}

/* @implements 0x800C14DC us transitionEndsDraw
   WHAT IT DOES: draws the shape that closes from the top and the bottom
   HOW: 12 vertices, 8 triangles
   WAITS: no
   entry: the display list, matrix and vertex pointers; exit: the display list, moved on */
void transitionEndsDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices) {
    drawReset(dlist);
    gSPDisplayList((*dlist)++, gTransitionShapeMode);
    gSPVertices((*dlist)++, gTransitionNet, 12);
    gSPTriangles((*dlist)++, gTransitionNetTriangles, 8, 0);
    drawReset(dlist);
}

/* @implements 0x800C15D4 us transitionIrisBegin
   WHAT IT DOES: sets up the iris: an ellipse with a soft edge, opaque outside
   HOW: four rows of 18 vertices, two for each half: from the fixed outer ellipse to the moving one, all
   opaque, then the soft edge from there inwards to clear
   WAITS: no
   entry: gTransitionCovers; exit: the net and the ellipse's size and steps */
void transitionIrisBegin(void) {
    s32 i;
    s32 j;
    s16 angle;
    s16 x;
    s16 y;
    Triangle *triangle;

    gTransitionNet = memAllocOutside(IRIS_VERTICES * sizeof(Vertex), TRANSITION_COLOUR);
    gTransitionNetTriangles = memAllocOutside(IRIS_TRIANGLES * sizeof(Triangle), TRANSITION_COLOUR);
    for (i = 0; i < IRIS_VERTICES; i++) {
        gTransitionNet[i].z = SHAPE_DEPTH;
        gTransitionNet[i].r = gTransitionR;
        gTransitionNet[i].g = gTransitionG;
        gTransitionNet[i].b = gTransitionB;
        gTransitionNet[i].a = 255;
    }
    for (i = 0; i < IRIS_STEPS; i++) {
        gTransitionNet[i * 2 + IRIS_ROW + 1].a = 0;
        gTransitionNet[i * 2 + IRIS_ROW * 3 + 1].a = 0;
        angle = i * IRIS_ANGLE;
        x = mathSinf(angle) * IRIS_WIDTH;
        y = mathCosf(angle) * IRIS_HEIGHT;
        gTransitionNet[i * 2].x = x;
        gTransitionNet[i * 2].y = y;
        gTransitionNet[i * 2 + IRIS_ROW * 2].x = -x;
        gTransitionNet[i * 2 + IRIS_ROW * 2].y = y;
    }
    if (!gTransitionCovers) {
        gIrisWidth = 0.0f;
        gIrisHeight = 0.0f;
        gIrisWidthStep = IRIS_WIDTH / gTransitionTicks;
        gIrisHeightStep = IRIS_HEIGHT / gTransitionTicks;
        gIrisWidthEnd = IRIS_WIDTH;
        gIrisHeightEnd = IRIS_HEIGHT;
    } else {
        gIrisWidth = IRIS_WIDTH;
        gIrisHeight = IRIS_HEIGHT;
        gIrisWidthStep = -IRIS_WIDTH / gTransitionTicks;
        gIrisHeightStep = -IRIS_HEIGHT / gTransitionTicks;
        gIrisWidthEnd = 0.0f;
        gIrisHeightEnd = 0.0f;
    }
    triangle = gTransitionNetTriangles;
    for (j = 0; j < 4; j++) {
        for (i = 0; i < IRIS_STEPS - 1; i++) {
            triangle[0].vi.s.flags = DRAW_BOTH_SIDES;
            triangle[0].vi.s.vi0 = i * 2;
            triangle[0].vi.s.vi1 = i * 2 + 1;
            triangle[0].vi.s.vi2 = i * 2 + 3;
            triangle[1].vi.s.flags = DRAW_BOTH_SIDES;
            triangle[1].vi.s.vi0 = i * 2;
            triangle[1].vi.s.vi1 = i * 2 + 3;
            triangle[1].vi.s.vi2 = i * 2 + 2;
            triangle += 2;
        }
    }
    gTransitionState = STATE_ON;
}

/* @implements 0x800C1EE8 us transitionIrisUpdate
   WHAT IT DOES: makes the ellipse larger or smaller
   HOW: the soft edge runs from the ellipse to one 1.2 times its size
   WAITS: no
   entry: ticks; exit: the net's vertices */
void transitionIrisUpdate(s32 ticks) {
    s32 i;
    s32 outerX;
    s32 outerY;
    s32 innerX;
    s32 innerY;
    s16 angle;
    s32 turn;
    f32 x;
    f32 y;
    f32 scale;

    scale = ticks;
    if (gTransitionTicks > 0) {
        if (ticks < gTransitionTicks) {
            gIrisWidth += scale * gIrisWidthStep;
            gIrisHeight += scale * gIrisHeightStep;
            gTransitionTicks -= ticks;
        } else {
            gIrisWidth = gIrisWidthEnd;
            gIrisHeight = gIrisHeightEnd;
            gTransitionTicks = 0;
        }
        for (turn = 0, i = 0; i < IRIS_STEPS; i++, turn += IRIS_ANGLE) {
            angle = turn;
            x = mathSinf(angle) * gIrisWidth;
            y = mathCosf(angle) * gIrisHeight;
            outerX = x * IRIS_EDGE;
            outerY = y * IRIS_EDGE;
            innerX = x;
            innerY = y;
            gTransitionNet[(i << 1) + 1].x = outerX;
            gTransitionNet[(i << 1) + 1].y = outerY;
            gTransitionNet[(i << 1) + IRIS_ROW * 2 + 1].x = -(s16) outerX;
            gTransitionNet[(i << 1) + IRIS_ROW * 2 + 1].y = outerY;
            gTransitionNet[(i << 1) + IRIS_ROW].x = outerX;
            gTransitionNet[(i << 1) + IRIS_ROW].y = outerY;
            gTransitionNet[(i << 1) + IRIS_ROW * 3].x = -(s16) outerX;
            gTransitionNet[(i << 1) + IRIS_ROW * 3].y = outerY;
            gTransitionNet[(i << 1) + IRIS_ROW + 1].x = innerX;
            gTransitionNet[(i << 1) + IRIS_ROW + 1].y = innerY;
            gTransitionNet[(i << 1) + IRIS_ROW * 3 + 1].x = -(s16) innerX;
            gTransitionNet[(i << 1) + IRIS_ROW * 3 + 1].y = innerY;
        }
    } else if (gTransitionHold != HOLD_FOREVER) {
        if (ticks < gTransitionHold) {
            gTransitionHold -= ticks;
        } else {
            gTransitionHold = 0;
        }
    }
}

/* @implements 0x800C2274 us transitionIrisDraw
   WHAT IT DOES: draws the iris
   HOW: four half rings of 18 vertices and 16 triangles
   WAITS: no
   entry: the display list, matrix and vertex pointers; exit: the display list, moved on */
void transitionIrisDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices) {
    Gfx *gfx;
    Vertex *vertex;
    Triangle *triangle;
    s32 i;

    drawReset(dlist);
    gfx = *dlist;
    vertex = gTransitionNet;
    triangle = gTransitionNetTriangles;
    gSPDisplayList(gfx++, gTransitionShapeMode);
    for (i = 0; i < 4; i++) {
        gSPVertices(gfx++, vertex, IRIS_ROW);
        gSPTriangles(gfx++, triangle, 16, 0);
        vertex += IRIS_ROW;
        triangle += 16;
    }
    *dlist = gfx;
    drawReset(dlist);
}

/* @implements 0x800C23F8 us transitionWavesDraw
   WHAT IT DOES: draws the ragged shape
   HOW: six strips; the middle one of each half is a step shorter
   WAITS: no
   entry: the display list, matrix and vertex pointers; exit: the display list, moved on */
void transitionWavesDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices) {
    Gfx *gfx;
    Vertex *vertex;
    Triangle *triangle;
    s32 i;

    drawReset(dlist);
    gfx = *dlist;
    vertex = gTransitionNet;
    triangle = gTransitionNetTriangles;
    gSPDisplayList(gfx++, gTransitionShapeMode);
    for (i = 0; i < 6; i++) {
        if (i == 1 || i == 4) {
            gSPVertices(gfx++, vertex, 14);
            gSPTriangles(gfx++, triangle, 12, 0);
            vertex += 14;
            triangle += 12;
        } else {
            gSPVertices(gfx++, vertex, 16);
            gSPTriangles(gfx++, triangle, 14, 0);
            vertex += 16;
            triangle += 14;
        }
    }
    *dlist = gfx;
    drawReset(dlist);
}

/* @implements 0x800C2548 us transitionSlantDraw
   WHAT IT DOES: draws the shape with slanted edges
   HOW: 10 vertices, 6 triangles
   WAITS: no
   entry: the display list, matrix and vertex pointers; exit: the display list, moved on */
void transitionSlantDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices) {
    drawReset(dlist);
    gSPDisplayList((*dlist)++, gTransitionShapeMode);
    gSPVertices((*dlist)++, gTransitionNet, 10);
    gSPTriangles((*dlist)++, gTransitionNetTriangles, 6, 0);
    drawReset(dlist);
}

/* @implements 0x800C2640 us transitionColourBegin
   WHAT IT DOES: sets up a change from the last transition's colour to the new one
   HOW: 16 bits of fraction for each part
   WAITS: no
   entry: nothing; exit: the fixed colour and its steps */
void transitionColourBegin(void) {
    gTransitionFixedR <<= 16;
    gTransitionFixedG <<= 16;
    gTransitionFixedB <<= 16;
    gTransitionA = 255;
    gTransitionAlpha = 255.0f;
    gTransitionAlphaStep = 0.0f;
    gTransitionStepR = ((gTransitionR << 16) - gTransitionFixedR) / gTransitionTicks;
    gTransitionStepG = ((gTransitionG << 16) - gTransitionFixedG) / gTransitionTicks;
    gTransitionStepB = ((gTransitionB << 16) - gTransitionFixedB) / gTransitionTicks;
    gTransitionState = STATE_ON;
}

/* @implements 0x800C27A0 us transitionColourUpdate
   WHAT IT DOES: moves the colour on, then holds it
   HOW: the hold is unsigned, so one that is not a multiple of the ticks wraps and goes on
   WAITS: no
   entry: ticks; exit: the fixed colour */
void transitionColourUpdate(s32 ticks) {
    s32 done;

    do {
        done = TRUE;
        if (gTransitionTicks > 0) {
            gTransitionFixedR += gTransitionStepR * ticks;
            gTransitionFixedG += gTransitionStepG * ticks;
            gTransitionFixedB += gTransitionStepB * ticks;
            if (ticks >= gTransitionTicks) {
                gTransitionFixedR = gTransitionR << 16;
                gTransitionFixedG = gTransitionG << 16;
                gTransitionFixedB = gTransitionB << 16;
                ticks -= gTransitionTicks;
                gTransitionTicks = 0;
            } else {
                gTransitionTicks -= ticks;
            }
        } else if (gTransitionHold != HOLD_FOREVER) {
            gTransitionHold -= ticks;
            if (gTransitionHold <= 0) {
                gTransitionHold = 0;
            }
        }
    } while (!done);
}

/* @implements 0x800C28E8 us transitionColourDraw
   WHAT IT DOES: draws the changing colour
   HOW: one opaque rectangle over the whole screen
   WAITS: no
   entry: the display list, matrix and vertex pointers; exit: the display list, moved on */
void transitionColourDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices) {
    gSPDisplayList((*dlist)++, gTransitionFlatMode);
    gDPSetPrimColor((*dlist)++, 0, 0, gTransitionFixedR >> 16, gTransitionFixedG >> 16, gTransitionFixedB >> 16, 255);
    gDPSetCombine((*dlist)++, COMBINE_PRIMITIVE_0, COMBINE_PRIMITIVE_1);
    gDPFillRectangle((*dlist)++, 0, 0, WIDTH, HEIGHT);
    drawReset(dlist);
}
