/* menupanel.c: the bevelled panels of the menus. A panel is a middle with four sloped borders; its
 * vertices and triangles are built by the processor into one of two buffers each frame.
 */
#include "menucalls.h"
#include "level.h"

#define PANEL_VERTICES 20
#define PANEL_TRIANGLES 10
#define PANEL_DRAW_BOTH_SIDES 0x40

/* the display lists' own address of something; for a symbol it is worked out when linking */
#define PHYSICAL(x) ((u32) ((u8 *) (x) + 0x80000000))

Vertex *gPanelVertices[2];              /* one for each frame of two, for all panels */
Triangle *gPanelTriangles[2];           /* the first is the start of the one allocation */
extern MenuPanel *gPanels;
extern s32 gPanelBuffer;                /* 0 or 1: which buffers this frame builds */
extern s32 gPanelCount;                 /* made so far this frame */
extern s32 gPanelMax;
extern s32 gPanelRepeatU;               /* texture coordinates for a pixel: 32 is one texel */
extern s32 gPanelRepeatV;

extern Gfx gPanelSetup[];
extern Gfx gPanelPlainMode[2];
extern Gfx gPanelTexturedMode[2];
extern Gfx gBorderMode[2];
extern u8 gPanelTriangleVertices[];     /* three for each triangle */
extern u8 gPanelTriangleUvs[];          /* six for each triangle: u and v of each corner, 0 to 3 */
extern s8 gPanelVertexPlaces[PANEL_VERTICES][4];    /* times width, border width, height, border height */
extern s16 gPanelShades[];              /* four each for the middle and four borders: how bright, 256 is all */
extern s16 gBorderSteps[];              /* four for each side: how the side's rectangle moves: ulx, uly, lrx, lry */

/* @implements 0x8007FF88 us menuPanelsFree
   WHAT IT DOES: frees the memory of the panels
   HOW: it is all one piece, which starts at the first triangle buffer
   WAITS: no
   entry: nothing; exit: every pointer and count 0 */
void menuPanelsFree(void) {
    if (gPanelTriangles[0] != NULL) {
        memFree(gPanelTriangles[0]);
        gPanelTriangles[0] = NULL;
    }
    gPanelTriangles[1] = NULL;
    gPanels = NULL;
    gPanelVertices[0] = NULL;
    gPanelVertices[1] = NULL;
    gPanelCount = 0;
    gPanelMax = 0;
}

/* @implements 0x8007FFEC us menuPanelsAlloc
   WHAT IT DOES: makes room for a number of panels and fills in what never changes
   HOW: one allocation: two triangle buffers, the panels, two vertex buffers
   WAITS: no
   entry: how many panels a frame may make; exit: gPanels and the buffers */
void menuPanelsAlloc(s32 count) {
    s32 i;
    s32 j;
    s32 k;
    s32 vertex;
    s32 triangle;
    s32 panelsSize;
    s32 verticesSize;
    s32 trianglesSize;

    if (gPanels != NULL) {
        menuPanelsFree();
    }
    gPanelRepeatU = 32;
    gPanelRepeatV = 32;
    panelsSize = count * sizeof(MenuPanel);
    verticesSize = count * PANEL_VERTICES * sizeof(Vertex);
    trianglesSize = count * PANEL_TRIANGLES * sizeof(Triangle);
    gPanelTriangles[0] = memAllocSafe((verticesSize + trianglesSize) * 2 + panelsSize, 0xFFFFFFFF);
    gPanelTriangles[1] = (Triangle *) ((u8 *) gPanelTriangles[0] + trianglesSize);
    gPanels = (MenuPanel *) ((u8 *) gPanelTriangles[1] + trianglesSize);
    gPanelVertices[0] = (Vertex *) ((u8 *) gPanels + panelsSize);
    gPanelVertices[1] = (Vertex *) ((u8 *) gPanelVertices[0] + verticesSize);
    vertex = 0;
    triangle = 0;
    for (i = 0; i < count; i++) {
        gPanels[i].vertices[0] = &gPanelVertices[0][vertex];
        gPanels[i].vertices[1] = &gPanelVertices[1][vertex];
        gPanels[i].triangles[0] = &gPanelTriangles[0][triangle];
        gPanels[i].triangles[1] = &gPanelTriangles[1][triangle];
        gPanels[i].texture[0] = NULL;
        gPanels[i].texture[1] = NULL;
        gPanels[i].drawn[0] = FALSE;
        gPanels[i].drawn[1] = FALSE;
        vertex += PANEL_VERTICES;
        triangle += PANEL_TRIANGLES;
    }
    triangle = 0;
    for (i = 0; i < count; i++) {
        vertex = 0;
        for (j = 0; j < PANEL_TRIANGLES; j++) {
            for (k = 0; k < 2; k++) {
                gPanelTriangles[k][triangle].vi.s.flags = PANEL_DRAW_BOTH_SIDES;
                gPanelTriangles[k][triangle].vi.s.vi0 = gPanelTriangleVertices[vertex];
                gPanelTriangles[k][triangle].vi.s.vi1 = gPanelTriangleVertices[vertex + 1];
                gPanelTriangles[k][triangle].vi.s.vi2 = gPanelTriangleVertices[vertex + 2];
                gPanelTriangles[k][triangle].u0 = 0;
                gPanelTriangles[k][triangle].v0 = 0;
                gPanelTriangles[k][triangle].u1 = 0;
                gPanelTriangles[k][triangle].v1 = 0;
                gPanelTriangles[k][triangle].u2 = 0;
                gPanelTriangles[k][triangle].v2 = 0;
            }
            triangle++;
            vertex += 3;
        }
    }
    gPanelBuffer = 0;
    gPanelCount = 0;
    gPanelMax = count;
}

/* @implements 0x80080518 us menuPanelSetRepeat
   WHAT IT DOES: sets how many texels of its texture a panel has for each pixel (unreached)
   HOW: texture coordinates have five bits below one
   WAITS: no
   entry: texels for a pixel across and down; exit: gPanelRepeatU, gPanelRepeatV */
void menuPanelSetRepeat(f32 u, f32 v) {
    gPanelRepeatU = u * 32.0f;
    gPanelRepeatV = v * 32.0f;
}

/* @implements 0x80080580 us menuPanelMake
   WHAT IT DOES: builds one bevelled panel, and draws it at once when given a display list
   HOW: 20 vertices from a table of places; the middle and the four borders are shaded differently.
        A panel made without a list waits for menuPanelsDraw. Nothing checks gPanelMax.
   WAITS: no
   entry: the list or 0, the top left place, sizes, the colour as rgba, the texture or 0
   exit: one more panel */
void menuPanelMake(Gfx **dlist, s32 x, s32 y, s32 width, s32 height, s32 borderWidth, s32 borderHeight, s32 colour, Texture *texture) {
    s32 u[4];
    s32 v[4];
    s32 i;                      /* at last whether the panel is textured */
    s32 j;                      /* first the place in the table of texture corners */
    s32 place;
    s32 red, green, blue, alpha;
    s32 r, g, b, a;
    Triangle *triangle;
    Vertex *vertex;
    s32 shade;

    gPanels[gPanelCount].texture[gPanelBuffer] = texture;
    if (texture != NULL) {
        u[0] = 0;
        u[1] = gPanelRepeatU * borderWidth;
        u[2] = (width - borderWidth) * gPanelRepeatU;
        u[3] = gPanelRepeatU * width;
        v[0] = 0;
        v[1] = gPanelRepeatV * borderHeight;
        v[2] = (height - borderHeight) * gPanelRepeatV;
        v[3] = gPanelRepeatV * height;
        triangle = gPanels[gPanelCount].triangles[gPanelBuffer];
        j = 0;
        for (i = 0; i < PANEL_TRIANGLES; i++) {
            triangle->u0 = u[gPanelTriangleUvs[j++]];
            triangle->v0 = v[gPanelTriangleUvs[j++]];
            triangle->u1 = u[gPanelTriangleUvs[j++]];
            triangle->v1 = v[gPanelTriangleUvs[j++]];
            triangle->u2 = u[gPanelTriangleUvs[j++]];
            triangle->v2 = v[gPanelTriangleUvs[j++]];
            triangle++;
        }
    }
    red = colour >> 24;
    red &= 0xFF;
    green = colour >> 16;
    green &= 0xFF;
    blue = colour >> 8;
    blue &= 0xFF;
    alpha = colour & 0xFF;
    vertex = gPanels[gPanelCount].vertices[gPanelBuffer];
    place = 0;
    shade = 0;
    for (i = 0; i < 5; i++) {
        r = gPanelShades[shade++] * red;
        r >>= 8;
        g = gPanelShades[shade++] * green;
        g >>= 8;
        b = gPanelShades[shade++] * blue;
        b >>= 8;
        a = gPanelShades[shade++] * alpha;
        a >>= 8;
        for (j = 0; j < 4; j++) {
            vertex->x = x;
            vertex->x += gPanelVertexPlaces[place][0] * width;
            vertex->x += gPanelVertexPlaces[place][1] * borderWidth;
            vertex->y = y;
            vertex->y += gPanelVertexPlaces[place][2] * height;
            vertex->y += gPanelVertexPlaces[place][3] * borderHeight;
            vertex->z = 0;
            vertex->r = r;
            vertex->g = g;
            vertex->b = b;
            vertex->a = a;
            place++;
            vertex++;
        }
    }
    if (dlist != NULL) {
        gPanels[gPanelCount].drawn[gPanelBuffer] = TRUE;
        gSPDisplayList((*dlist)++, gPanelSetup);
        if (texture != NULL) {
            gDma1p((*dlist)++, G_DMADL, PHYSICAL(gPanelTexturedMode), 16, 2);
            gDma1p((*dlist)++, G_DMADL, PHYSICAL(texture->cmd), texture->cmdCount * 8, texture->cmdCount);
            i = TRUE;
        } else {
            gDma1p((*dlist)++, G_DMADL, PHYSICAL(gPanelPlainMode), 16, 2);
            i = FALSE;
        }
        gDPPipeSync((*dlist)++);
        gSPVertices((*dlist)++, PHYSICAL(gPanels[gPanelCount].vertices[gPanelBuffer]), PANEL_VERTICES);
        gSPTriangles((*dlist)++, PHYSICAL(gPanels[gPanelCount].triangles[gPanelBuffer]), PANEL_TRIANGLES, i);
        drawReset(dlist);
    } else {
        gPanels[gPanelCount].drawn[gPanelBuffer] = FALSE;
    }
    gPanelCount++;
}

/* @implements 0x80080BC8 us menuPanelsDraw
   WHAT IT DOES: draws the panels made without a display list, then changes to the other buffers
   HOW: sets the mode or the texture only when it is another than the last panel's
   WAITS: no
   entry: the display list; exit: no panels, the other buffer */
void menuPanelsDraw(Gfx **dlist) {
    s32 i;
    s32 textured;
    Texture *texture;
    Texture *last;

    gSPDisplayList((*dlist)++, gPanelSetup);
    textured = -1;
    last = NULL;
    for (i = 0; i < gPanelCount; i++) {
        if (!gPanels[i].drawn[gPanelBuffer]) {
            texture = gPanels[i].texture[gPanelBuffer];
            if (texture != NULL) {
                if (textured != TRUE) {
                    gDma1p((*dlist)++, G_DMADL, PHYSICAL(gPanelTexturedMode), 16, 2);
                    textured = TRUE;
                }
                if (last != texture) {
                    gDma1p((*dlist)++, G_DMADL, PHYSICAL(texture->cmd), texture->cmdCount * 8, texture->cmdCount);
                    last = texture;
                }
            } else if (textured) {
                gDma1p((*dlist)++, G_DMADL, PHYSICAL(gPanelPlainMode), 16, 2);
                textured = FALSE;
            }
            gDPPipeSync((*dlist)++);
            gSPVertices((*dlist)++, PHYSICAL(gPanels[i].vertices[gPanelBuffer]), PANEL_VERTICES);
            gSPTriangles((*dlist)++, PHYSICAL(gPanels[i].triangles[gPanelBuffer]), PANEL_TRIANGLES, textured);
        }
    }
    gPanelCount = 0;
    gPanelBuffer = 1 - gPanelBuffer;
    drawReset(dlist);
}

/* @implements 0x80080E6C us menuPanelsSwap
   WHAT IT DOES: changes to the other buffers when every panel was drawn as it was made
   HOW: as the end of menuPanelsDraw
   WAITS: no
   entry: nothing; exit: no panels, the other buffer */
void menuPanelsSwap(void) {
    gPanelCount = 0;
    gPanelBuffer = 1 - gPanelBuffer;
}

/* @implements 0x80080E90 us menuDrawBorder
   WHAT IT DOES: draws a frame of four sides, each a pile of rectangles one pixel thick
   HOW: gBorderSteps moves each side's next rectangle inwards; what is off the screen is cut
   WAITS: no
   entry: the display list, place, size, how thick at the sides and at the top, four rgba colours
   exit: the list with the rectangles, the primitive colour white again */
void menuDrawBorder(Gfx **dlist, s32 x, s32 y, s32 width, s32 height, s32 borderWidth, s32 borderHeight, s32 topColour, s32 rightColour, s32 bottomColour, s32 leftColour) {
    s32 side;
    s32 i;
    s32 count;
    s32 colour;
    s32 ulx, uly, lrx, lry;
    s32 stepUlx, stepUly, stepLrx, stepLry;
    s32 left, top;
    s16 *step;

    gSPDisplayList((*dlist)++, gPanelSetup);
    gDma1p((*dlist)++, G_DMADL, PHYSICAL(gBorderMode), 16, 2);
    side = 0;
    while (side < 4) {
        ulx = x;
        uly = y;
        lrx = x;
        lry = y;
        step = &gBorderSteps[side << 2];
        stepUlx = step[0];
        stepUly = step[1];
        stepLrx = step[2];
        stepLry = step[3];
        switch (side) {
            case 0:
                colour = topColour;
                lrx += width;
                lry++;
                count = borderHeight;
                break;
            case 1:
                ulx += width;
                ulx--;
                colour = rightColour;
                uly++;
                lrx += width;
                lry = lry + height - 1;
                count = borderWidth;
                break;
            case 2:
                colour = bottomColour;
                uly = uly + height - 1;
                lrx += width;
                lry += height;
                count = borderHeight;
                break;
            default:
                colour = leftColour;
                uly++;
                lrx++;
                lry = lry + height - 1;
                count = borderWidth;
                break;
        }
        gDPSetPrimColor((*dlist)++, 0, 0, colour >> 24, colour >> 16, colour >> 8, colour);
        for (i = 0; i < count; i++) {
            if (lrx >= 0 && lry >= 0) {
                if (ulx < 0) {
                    left = 0;
                } else {
                    left = ulx;
                }
                if (uly < 0) {
                    top = 0;
                } else {
                    top = uly;
                }
                gDPFillRectangle((*dlist)++, left, top, lrx, lry);
            }
            ulx += stepUlx;
            uly += stepUly;
            lrx += stepLrx;
            lry += stepLry;
        }
        side++;
    }
    gDPPipeSync((*dlist)++);
    gDPSetPrimColor((*dlist)++, 0, 0, 255, 255, 255, 255);
    drawReset(dlist);
}
