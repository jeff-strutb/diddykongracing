/* rcp.c: begins a tick's display list, clears or fills the screen, and draws textures as rectangles.
 */
#include "game.h"
#include "menu.h"
#include "textures.h"

#define FLIP_X 0x1000
#define FLIP_Y 0x2000
#define G_RM_OPAQUE 0x0C080000
#define G_RM_OPAQUE2 0x03024000

extern u8 gCheckerRed1;
extern u8 gCheckerGreen1;
extern u8 gCheckerBlue1;
extern u8 gCheckerAlpha1;
extern u8 gCheckerRed2;
extern u8 gCheckerGreen2;
extern u8 gCheckerBlue2;
extern u8 gCheckerAlpha2;
extern s32 gCheckerWidth;
extern s32 gCheckerHeight;
extern u8 gBorderRed;                   /* round the players' views, or all when nothing fills them */
extern u8 gBorderGreen;
extern u8 gBorderBlue;
extern u32 gFillColour;                 /* 16 bits, twice */
extern s32 gBackgroundStep;             /* how far each row of a texture background is moved on */
extern Texture *gBackgroundTexture1;
extern Texture *gBackgroundTexture2;
extern s32 gCheckerOn;
extern void (*gBackgroundDraw)(Gfx **dlist, void *arg);
extern Gfx gRcpResetDL[];
extern Gfx gRcpDrawingDL[];
extern Gfx gBackgroundTexturesDL[];
extern Gfx gBackgroundCheckerDL[];
extern Gfx gTexturesDL[];
extern Gfx gTexturesScaledDL[];
extern Gfx gTexturesScaledModesOpaque[];                /* two render modes by kind, for opaque colours */
extern Gfx gTexturesScaledModesClear[];                 /* and for others */

/* a texture's own display list binds it */
#define BIND_TEXTURE(tex) gSPShortList((*dlist)++, (tex)->cmd, (tex)->cmdCount)

/* @implements 0x80077B34 us backgroundSetBorder
   WHAT IT DOES: the colour round the players' views
   HOW: also of the whole screen when nothing else fills it
   WAITS: no
   entry: red, green, blue; exit: gBorderRed and so on */
void backgroundSetBorder(u8 r, u8 g, u8 b) {
    gBorderRed = r;
    gBorderGreen = g;
    gBorderBlue = b;
}

/* @implements 0x80077B5C us backgroundSetFill
   WHAT IT DOES: the colour a view is cleared to
   HOW: packed to 16 bits
   WAITS: no
   entry: red, green, blue; exit: gFillColour */
void backgroundSetFill(s32 r, s32 g, s32 b) {
    gFillColour = GPACK_RGBA5551(r, g, b, 1);
    gFillColour |= gFillColour << 16;
}

/* @implements 0x80077B9C us backgroundClear
   WHAT IT DOES: clears the depth buffer and draws what lies behind everything
   HOW: checks, textures, a function of the game's or one colour, in this order of choice; then
   the border round the first view when it has one. What covers the 320 by 240 covers the window
   WAITS: no
   entry: display list, passed on to the function, 0 to use the border's colour; exit: the list, longer */
void backgroundClear(Gfx **dlist, void *arg, s32 fill) {
    s32 size;
    s32 width;
    s32 height;
    s32 left;
    s32 top;
    s32 right;
    s32 bottom;

    size = videoGetSize();
    width = size & 0xFFFF;
    height = size >> 16;
    gxKey((*dlist)++, &gBackgroundTexture1, 0, 0);
    gDPSetScissor((*dlist)++, G_SC_NON_INTERLACE, 0, 0, width, height);
    gDPSetCycleType((*dlist)++, G_CYC_FILL);
    gxClearDepth((*dlist)++, 0, 0, width, height);
    if (fill) {
        if (screenIsOn(0)) {
            if (gCheckerOn) {
                backgroundDrawChecker(dlist);
            } else if (gBackgroundTexture1 != NULL) {
                backgroundDrawTextures(dlist);
            } else if (gBackgroundDraw != NULL) {
                gBackgroundDraw(dlist, arg);
            } else {
                gDPSetFillColor((*dlist)++, gFillColour);
                gDPFillRectangle((*dlist)++, 0, 0, width - 1, height - 1);
            }
            if (screenGetScissor(0, &left, &top, &right, &bottom)) {
                gDPSetCycleType((*dlist)++, G_CYC_1CYCLE);
                gDPSetPrimColor((*dlist)++, 0, 0, gBorderRed, gBorderGreen, gBorderBlue, 255);
                gDPSetCombine((*dlist)++, 0xFFFFFF, 0xFFFDF6FB);
                gDPSetRenderMode((*dlist)++, G_RM_OPAQUE, G_RM_OPAQUE2);
                gDPFillRectangle((*dlist)++, left, top, right, bottom);
            }
        } else {
            if (gCheckerOn) {
                backgroundDrawChecker(dlist);
            } else if (gBackgroundTexture1 != NULL) {
                backgroundDrawTextures(dlist);
            } else if (gBackgroundDraw != NULL) {
                gBackgroundDraw(dlist, arg);
            } else {
                gDPSetFillColor((*dlist)++, (GPACK_RGBA5551(gBorderRed, gBorderGreen, gBorderBlue, 1) << 16) |
                                                GPACK_RGBA5551(gBorderRed, gBorderGreen, gBorderBlue, 1));
                gDPFillRectangle((*dlist)++, 0, 0, width - 1, height - 1);
            }
        }
    }
    cameraScissor(dlist);
}

/* @implements 0x80078054 us rcpStartDrawing
   WHAT IT DOES: sets the usual drawing state in a display list
   HOW: a ready made list
   WAITS: no
   entry: display list; exit: the list, longer */
void rcpStartDrawing(Gfx **dlist) {
    gSPDisplayList((*dlist)++, gRcpDrawingDL);
}

/* @implements 0x800780DC us rcpResetState
   WHAT IT DOES: puts the geometry's state back to the game's usual one
   HOW: a ready made list
   WAITS: no
   entry: display list; exit: the list, longer */
void rcpResetState(Gfx **dlist) {
    gSPDisplayList((*dlist)++, gRcpResetDL);
}

/* @implements 0x80078170 us backgroundSetTextures
   WHAT IT DOES: has the background drawn with one texture or rows of two by turns
   HOW: for backgroundDrawTextures
   WAITS: no
   entry: textures or NULL, pixels each row is moved on; exit: gBackgroundTexture1 and so on */
void backgroundSetTextures(Texture *texture1, Texture *texture2, s32 step) {
    gBackgroundTexture1 = texture1;
    gBackgroundTexture2 = texture2;
    gBackgroundStep = step << 2;
}

/* a / b rounded down, b above 0 */
static s32 floorDivide(s32 a, s32 b) {
    return a >= 0 ? a / b : -((b - 1 - a) / b);
}

/* Rows of one texture all over the window, counted in quarter pixels: row n begins at first + n * step
 * and is moved n * gBackgroundStep to the left. Row 0 is the first of the 320 by 240. */
static void backgroundDrawRows(Gfx **dlist, Texture *texture, s32 width, s32 first, s32 step) {
    s32 left;
    s32 top;
    s32 right;
    s32 bottom;
    s32 height;
    s32 row;
    s32 x;
    s32 y;

    videoGetEdges(&left, &top, &right, &bottom);
    left <<= 2;
    top <<= 2;
    right <<= 2;
    bottom <<= 2;
    height = texture->height << 2;
    BIND_TEXTURE(texture);
    row = floorDivide(top - first, step);
    for (y = first + row * step; y < bottom; y += step, row++) {
        x = -((row * gBackgroundStep) & (width - 1));
        for (x += floorDivide(left - x, width) * width; x < right; x += width) {
            gSPTextureRectangle((*dlist)++, x, y, x + width, y + height, 0, 0, 0, 1024, 1024);
        }
    }
}

/* @implements 0x80078190 us backgroundDrawTextures
   WHAT IT DOES: fills the screen with one texture, or rows of two by turns
   HOW: each row begins gBackgroundStep further left. The second texture is taken to be as wide as
   the first
   WAITS: no
   entry: display list; exit: the list, longer */
void backgroundDrawTextures(Gfx **dlist) {
    s32 width;
    s32 height;
    s32 step;

    gSPDisplayList((*dlist)++, gBackgroundTexturesDL);
    width = gBackgroundTexture1->width << 2;
    height = gBackgroundTexture1->height << 2;
    step = height;
    if (gBackgroundTexture2 != NULL) {
        step += gBackgroundTexture2->height << 2;
        backgroundDrawRows(dlist, gBackgroundTexture2, width, height, step);
    }
    backgroundDrawRows(dlist, gBackgroundTexture1, width, 0, step);
}

/* @implements 0x80078778 us backgroundSetChecker
   WHAT IT DOES: has the background drawn as a board of checks
   HOW: for backgroundDrawChecker
   WAITS: no
   entry: two colours with opacity, width and height of a field; exit: gCheckerOn (unreached) */
void backgroundSetChecker(s32 colour1, s32 colour2, s32 width, s32 height) {
    gCheckerRed1 = (colour1 >> 24) & 0xFF;
    gCheckerGreen1 = (colour1 >> 16) & 0xFF;
    gCheckerBlue1 = (colour1 >> 8) & 0xFF;
    gCheckerAlpha1 = colour1 & 0xFF;
    gCheckerRed2 = (colour2 >> 24) & 0xFF;
    gCheckerGreen2 = (colour2 >> 16) & 0xFF;
    gCheckerBlue2 = (colour2 >> 8) & 0xFF;
    gCheckerAlpha2 = colour2 & 0xFF;
    gCheckerWidth = width;
    gCheckerHeight = height;
    gCheckerOn = TRUE;
}

/* @implements 0x800787F0 us backgroundStopChecker
   WHAT IT DOES: no more checks behind everything
   HOW: clears the flag
   WAITS: no
   entry: nothing; exit: gCheckerOn (unreached) */
void backgroundStopChecker(void) {
    gCheckerOn = FALSE;
}

/* The fields of one colour all over the window; odd: which they are. The field at the upper left of
 * the 320 by 240 is even. */
static void backgroundDrawFields(Gfx **dlist, s32 odd) {
    s32 left;
    s32 top;
    s32 right;
    s32 bottom;
    s32 row;
    s32 column;

    videoGetEdges(&left, &top, &right, &bottom);
    for (row = floorDivide(top, gCheckerHeight); row * gCheckerHeight < bottom; row++) {
        column = floorDivide(left, gCheckerWidth);
        column += (column + row + odd) & 1;
        for (; column * gCheckerWidth < right; column += 2) {
            gDPFillRectangle((*dlist)++, column * gCheckerWidth, row * gCheckerHeight, (column + 1) * gCheckerWidth,
                             (row + 1) * gCheckerHeight);
        }
    }
}

/* @implements 0x800787FC us backgroundDrawChecker
   WHAT IT DOES: fills the screen with checks
   HOW: all fields of the first colour, then all of the second
   WAITS: no
   entry: display list; exit: the list, longer */
void backgroundDrawChecker(Gfx **dlist) {
    gSPDisplayList((*dlist)++, gBackgroundCheckerDL);
    gDPSetPrimColor((*dlist)++, 0, 0, gCheckerRed1, gCheckerGreen1, gCheckerBlue1, gCheckerAlpha1);
    backgroundDrawFields(dlist, 0);
    gDPSetPrimColor((*dlist)++, 0, 0, gCheckerRed2, gCheckerGreen2, gCheckerBlue2, gCheckerAlpha2);
    backgroundDrawFields(dlist, 1);
}

/* @implements 0x80078AAC us backgroundSetDraw
   WHAT IT DOES: has a function draw the background
   HOW: called by backgroundClear
   WAITS: no
   entry: the function or NULL; exit: gBackgroundDraw */
void backgroundSetDraw(void (*draw)(Gfx **dlist, void *arg)) {
    gBackgroundDraw = draw;
}

/* @implements 0x80078AB8 us texturesDraw
   WHAT IT DOES: draws a list of textures in their own size
   HOW: one rectangle each; the drawer cuts what is off the window
   WAITS: no
   entry: display list, textures with their places, place in pixels, colour; exit: the list, longer */
void texturesDraw(Gfx **dlist, MenuTexture *elements, s32 x, s32 y, u8 r, u8 g, u8 b, u8 a) {
    Texture *texture;
    s32 i;
    s32 left;
    s32 top;

    gSPDisplayList((*dlist)++, gTexturesDL);
    gDPSetPrimColor((*dlist)++, 0, 0, r, g, b, a);
    for (i = 0; (texture = elements[i].texture) != NULL; i++) {
        left = (elements[i].x + x) << 2;
        top = (elements[i].y + y) << 2;
        BIND_TEXTURE(texture);
        gSPTextureRectangle((*dlist)++, left, top, left + (texture->width << 2), top + (texture->height << 2), 0, 0, 0, 1024,
                            1024);
    }
    gDPSetPrimColor((*dlist)++, 0, 0, 255, 255, 255, 255);
}

/* @implements 0x80078D00 us texturesDrawScaled
   WHAT IT DOES: draws a list of textures in any size, mirrored if asked
   HOW: one rectangle each, left out when it has no size; the drawer cuts what is off the window
   WAITS: no
   entry: display list, textures with their places, place in pixels, scales, colour with opacity,
   render mode with FLIP_ bits; exit: the list, longer */
void texturesDrawScaled(Gfx **dlist, MenuTexture *elements, f32 x, f32 y, f32 scaleX, f32 scaleY, u32 colour,
                        s32 flags) {
    s32 originX;
    s32 originY;
    s32 i;
    Gfx *mode;
    Texture *texture;
    s32 left;
    s32 top;
    s32 width;
    s32 height;
    s32 s;
    s32 t;
    s32 stepS;
    s32 stepT;

    if ((colour & 0xFF) == 255) {
        mode = &gTexturesScaledModesOpaque[(flags & 0xFF) * 2];
    } else {
        mode = &gTexturesScaledModesClear[(flags & 0xFF) * 2];
    }
    gSPDisplayList((*dlist)++, gTexturesScaledDL);
    gSPShortList((*dlist)++, mode, 2);
    gDPSetPrimColor((*dlist)++, 0, 0, colour >> 24, colour >> 16, colour >> 8, colour);
    originX = x * 4.0f;
    originY = y * 4.0f;
    scaleX *= 4.0f;
    scaleY *= 4.0f;
    for (i = 0; (texture = elements[i].texture) != NULL; i++) {
        width = texture->width * scaleX;
        height = texture->height * scaleY;
        if (width <= 0 || height <= 0) {
            continue;
        }
        stepS = ((texture->width - 1) << 12) / width;
        stepT = ((texture->height - 1) << 12) / height;
        left = originX + (s32) (elements[i].x * scaleX);
        top = originY + (s32) (elements[i].y * scaleY);
        s = 0;
        t = 0;
        if (flags & FLIP_X) {
            left = originX - (s32) (elements[i].x * scaleX) - width;
            s = (texture->width - 1) << 5;
            stepS = -stepS;
        }
        if (flags & FLIP_Y) {
            top = originY - (s32) (elements[i].y * scaleY) - height;
            t = (texture->height - 1) << 5;
            stepT = -stepT;
        }
        BIND_TEXTURE(texture);
        gSPTextureRectangle((*dlist)++, left, top, left + width, top + height, 0, s, t, stepS, stepT);
    }
    gDPSetPrimColor((*dlist)++, 0, 0, 255, 255, 255, 255);
}
