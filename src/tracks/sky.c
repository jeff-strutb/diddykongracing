/* sky.c: the level's moving textures and its three kinds of sky: an object around the camera, a plane
 * with a texture that moves, or two colours.
 */
#include "level.h"

#define SKY_SIZE 1280.0f
#define SKY_POINTS 9
#define SKY_TRIANGLES 8
#define NO_CYCLE ((ColourCycle *) -1)

extern s32 osTvType;                  /* the console's television: 0 is PAL */
extern u8 gSkyPlaneTriangles[];         /* three corners for each triangle */
extern Gfx *gTrackDL;
extern Mtx *gTrackMtx;
extern Vertex *gTrackVtx;
extern Triangle *gTrackTri;
extern Object *gSkyObject;
extern s32 gSkyObjectOn;
extern s32 gSkyFrame;

void textureAnimate(Texture *texture, u32 *flags, s32 *frame, s32 updateRate);
void racerCheckCode(void);
Object *objectSpawn(ObjectEntry *entry, s32 mode);
Camera *cameraGet(void);
f32 mathSinf(s16 angle);
f32 mathCosf(s16 angle);
void matrixDrawWorld(Gfx **dList, Mtx **mtx);
void drawColoured(Gfx **dList, s32 mode, u32 primColour, u32 envColour);
Texture *textureFrame(Texture *texture, s32 frame);
void drawReset(Gfx **dList);
void textureSet(Gfx **dList, Texture *texture, s32 flags);
s32 cameraGetLayout(void);
void objectDraw(Gfx **dList, Mtx **mtx, Vertex **vtx, Object *obj);

/* @implements 0x80027E24 us trackAnimateTextures
   WHAT IT DOES: moves the frames of all the level's animated textures on
   HOW: each batch keeps its own frame; those with the top flag also keep a fraction of 64ths
   WAITS: no
   entry: frames passed; exit: nothing */
void trackAnimateTextures(s32 updateRate) {
    s32 i;
    LevelBlock *blocks;
    TriangleBatch *batches;
    Texture *texture;
    s32 j;
    s32 frame;

    blocks = gLevelModel->blocks;
    for (i = 0; i < gLevelModel->blockCount; i++) {
        batches = blocks[i].batches;
        for (j = 0; j < blocks[i].batchCount; j++) {
            if (batches[j].flags & BATCH_ANIMATED) {
                if (batches[j].textureIndex != BATCH_NO_TEXTURE) {
                    texture = gLevelModel->textures[batches[j].textureIndex].texture;
                    if (texture->frames != 256 && texture->frameStep != 0) {
                        frame = batches[j].frame << 6;
                        if (batches[j].flags & 0x80000000) {
                            frame |= batches[j].frameFraction;
                            textureAnimate(texture, &batches[j].flags, &frame, updateRate);
                            batches[j].frameFraction = frame & 0x3F;
                        } else {
                            textureAnimate(texture, &batches[j].flags, &frame, updateRate);
                        }
                        batches[j].frame = (frame >> 6) & 0xFF;
                    }
                }
            }
        }
    }
}

/* @implements 0x80027FC4 us skyCreate
   WHAT IT DOES: makes the sky's object
   HOW: from an entry made up here, which the object must then forget
   WAITS: no
   entry: the object's number, -1 for none; exit: gSkyObject set */
void skyCreate(s32 objectId) {
    ObjectEntry entry;

    racerCheckCode();
    if (objectId == -1) {
        gSkyObject = NULL;
    } else {
        entry.x = 0;
        entry.y = 0;
        entry.z = 0;
        entry.size = sizeof(ObjectEntry);
        entry.objectId = objectId;
        gSkyObject = objectSpawn(&entry, 2);
        if (gSkyObject != NULL) {
            gSkyObject->entry = NULL;
            gSkyObject->objectId = -1;
        }
    }
}

/* @implements 0x80028044 us skySetObjectOn
   WHAT IT DOES: turns the drawing of the sky's object on or off for this frame
   HOW: one store
   WAITS: no
   entry: 0 or 1; exit: nothing */
void skySetObjectOn(s32 on) {
    gSkyObjectOn = on;
}

/* @implements 0x80028050 us skyDrawPlane
   WHAT IT DOES: draws the sky as a plane 192 above the camera
   HOW: a square and four more points beyond it, transparent at the far edge, turned with the camera;
        the texture stays in place while the camera moves over it
   WAITS: no
   entry: nothing; exit: commands added */
void skyDrawPlane(void) {
    s32 i;
    s32 widthMask;
    s32 heightMask;
    s32 u;
    s32 v;
    u32 primColour;
    u32 envColour;
    s16 us[SKY_POINTS];
    s16 vs[SKY_POINTS];
    f32 size;
    f32 sine;
    f32 cosine;
    f32 across;
    f32 along;
    f32 xs[SKY_POINTS];
    f32 zs[SKY_POINTS];
    f32 uAcross;                        /* the same two steps, once for u and once for v */
    f32 uAlong;
    f32 vAcross;
    f32 vAlong;
    f32 uBeyond;                        /* the step along again, for the four points beyond the square */
    f32 vBeyond;
    s16 y;
    Vertex *vertex;
    Triangle *triangle;
    u8 *corners;
    Camera *camera;
    Texture *frame;
    s32 wide;                           /* of the whole sky, in texels */
    s32 high;
    ColourCycle *cycle;
    ColourCycle *second;
    Texture *texture;
    f32 beyond;                         /* how far the outer points lie from the camera */
    f32 uTwice;                         /* the same for u */
    s32 unused[2];                      /* the frame is 344 bytes */

    vertex = gTrackVtx;
    triangle = gTrackTri;
    camera = cameraGet();
    texture = gTrackHeader->skyTexture;
    widthMask = (texture->width << 5) - 1;
    heightMask = (texture->height << 5) - 1;
    sine = mathSinf(-camera->trans.yaw);
    cosine = mathCosf(-camera->trans.yaw);
    size = SKY_SIZE;
    across = cosine * size;
    along = sine * size;
    beyond = along + along;
    xs[0] = -across - along;
    zs[0] = -across + along;
    xs[1] = across - along;
    zs[1] = -across - along;
    xs[2] = across + along;
    zs[2] = across - along;
    xs[3] = -across + along;
    zs[3] = across + along;
    xs[4] = 0.0f;
    zs[4] = 0.0f;
    xs[5] = -across - beyond;
    zs[5] = -(across + across) + along;
    xs[6] = across - beyond;
    zs[6] = -(across + across) - along;
    xs[7] = across + beyond;
    zs[7] = (across + across) - along;
    xs[8] = -across + beyond;
    zs[8] = (across + across) + along;
    wide = (texture->width << 4) * gTrackHeader->skyRepeatU;
    high = (texture->height << 4) * gTrackHeader->skyRepeatV;
    u = ((s32) (camera->trans.x * ((size * 0.25f) / wide)) + (gTrackHeader->skyU >> 4)) & widthMask;
    v = ((s32) (camera->trans.z * ((size * 0.25f) / high)) + (gTrackHeader->skyV >> 4)) & heightMask;
    uAcross = wide * cosine;
    vAcross = wide * cosine;
    uAlong = high * sine;
    vAlong = high * sine;
    uBeyond = high * sine;
    vBeyond = high * sine;
    us[4] = u;
    vs[4] = v;
    us[0] = (s16) (-uAcross - uAlong) + u;
    vs[0] = (s16) (vAlong - vAcross) + v;
    us[1] = (s16) (uAcross - uAlong) + u;
    vs[1] = (s16) (-vAcross - vAlong) + v;
    us[2] = (s16) (uAcross + uAlong) + u;
    vs[2] = (s16) (vAcross - vAlong) + v;
    us[3] = (s16) (uAlong - uAcross) + u;
    vs[3] = (s16) (vAcross + vAlong) + v;
    uTwice = uBeyond + uBeyond;
    us[5] = (s16) (-uAcross - uTwice) + u;
    vs[5] = (s16) (vBeyond - (vAcross + vAcross)) + v;
    us[6] = (s16) (uAcross - uTwice) + u;
    vs[6] = (s16) (-(vAcross + vAcross) - vBeyond) + v;
    us[7] = (s16) (uAcross + uTwice) + u;
    vs[7] = (s16) ((vAcross + vAcross) - vBeyond) + v;
    us[8] = (s16) (uTwice - uAcross) + u;
    vs[8] = (s16) ((vAcross + vAcross) + vBeyond) + v;
    matrixDrawWorld(&gTrackDL, &gTrackMtx);
    cycle = gTrackHeader->colourCycles[0];
    if (cycle != NO_CYCLE) {
        second = gTrackHeader->colourCycles[1];
        if (second == NO_CYCLE) {
            second = cycle;
        }
    } else {
        cycle = NULL;
    }
    primColour = 0xFFFFFFFF;
    envColour = 0xFFFFFF00;
    if (cycle != NULL) {
        envColour = *(u32 *) &second->r & 0xFFFFFF00;
        primColour = *(u32 *) &cycle->r;
    }
    drawColoured(&gTrackDL, 1, primColour, envColour);
    frame = textureFrame(texture, gSkyFrame << 8);
    gDma1p(gTrackDL++, G_DMADL, OS_K0_TO_PHYSICAL(frame->cmd), frame->cmdCount * sizeof(Gfx), frame->cmdCount);
    gSPVertices(gTrackDL++, OS_K0_TO_PHYSICAL(gTrackVtx), SKY_POINTS);
    gSPTriangles(gTrackDL++, OS_K0_TO_PHYSICAL(gTrackTri), SKY_TRIANGLES, 1);
    gDPPipeSync(gTrackDL++);
    if (cycle != NULL) {
        gDPSetPrimColor(gTrackDL++, 0, 0, 255, 255, 255, 255);
        gDPSetEnvColor(gTrackDL++, 255, 255, 255, 0);
    }
    drawReset(&gTrackDL);
    y = camera->trans.y + 192.0f;
    for (i = 0; i < SKY_POINTS; i++) {
        vertex->x = xs[i] + camera->trans.x;
        vertex->y = y;
        vertex->z = zs[i] + camera->trans.z;
        vertex->r = 255;
        vertex->g = 255;
        vertex->b = 255;
        if (i < 5) {
            vertex->a = 255;
        } else {
            vertex->a = 0;
        }
        vertex++;
    }
    corners = gSkyPlaneTriangles;
    for (i = 0; i < SKY_TRIANGLES; i++) {
        triangle->vi.s.flags = 0x40;
        triangle->vi.s.vi0 = corners[0];
        triangle->u0 = us[corners[0]];
        triangle->v0 = vs[corners[0]];
        triangle->vi.s.vi1 = corners[1];
        triangle->u1 = us[corners[1]];
        triangle->v1 = vs[corners[1]];
        triangle->vi.s.vi2 = corners[2];
        triangle->u2 = us[corners[2]];
        triangle->v2 = vs[corners[2]];
        corners += 3;
        triangle++;
    }
    gTrackVtx = vertex;
    gTrackTri = triangle;
}

/* @implements 0x800289B8 us skyDrawColours
   WHAT IT DOES: draws the sky as one rectangle that runs from one colour into another
   HOW: 300 high, 360 on a PAL console, half of it with two viewports
   WAITS: no
   entry: nothing; exit: commands added */
void skyDrawColours(void) {
    s16 z;
    s16 alpha;
    s16 bottom;
    s16 top;
    u8 bottomR;
    u8 bottomG;
    u8 bottomB;
    u8 topR;
    u8 topG;
    u8 topB;
    Vertex *vertex;
    Triangle *triangle;

    vertex = gTrackVtx;
    triangle = gTrackTri;
    bottomR = gTrackHeader->skyBottomR;
    bottomG = gTrackHeader->skyBottomG;
    bottomB = gTrackHeader->skyBottomB;
    topR = gTrackHeader->skyTopR;
    topG = gTrackHeader->skyTopG;
    topB = gTrackHeader->skyTopB;
    z = 20;
    alpha = 255;
    drawReset(&gTrackDL);
    textureSet(&gTrackDL, NULL, 8);
    gSPVertices(gTrackDL++, OS_K0_TO_PHYSICAL(vertex), 4);
    gSPTriangles(gTrackDL++, OS_K0_TO_PHYSICAL(triangle), 2, 0);
    if (osTvType == 0) {
        bottom = -180;
        top = 180;
    } else {
        bottom = -150;
        top = 150;
    }
    if (cameraGetLayout() == 1) {
        bottom >>= 1;
        top >>= 1;
    }
    vertex[0].x = -200;
    vertex[0].y = bottom;
    vertex[0].z = z;
    vertex[0].r = bottomR;
    vertex[0].g = bottomG;
    vertex[0].b = bottomB;
    vertex[0].a = alpha;
    vertex[1].x = 200;
    vertex[1].y = bottom;
    vertex[1].z = z;
    vertex[1].r = bottomR;
    vertex[1].g = bottomG;
    vertex[1].b = bottomB;
    vertex[1].a = alpha;
    vertex[2].x = -200;
    vertex[2].y = top;
    vertex[2].z = z;
    vertex[2].r = topR;
    vertex[2].g = topG;
    vertex[2].b = topB;
    vertex[2].a = alpha;
    vertex[3].x = 200;
    vertex[3].y = top;
    vertex[3].z = z;
    vertex[3].r = topR;
    vertex[3].g = topG;
    vertex[3].b = topB;
    vertex[3].a = alpha;
    vertex += 4;
    triangle[0].vi.s.flags = 0x40;
    triangle[0].vi.s.vi0 = 2;
    triangle[0].vi.s.vi1 = 1;
    triangle[0].vi.s.vi2 = 0;
    triangle[0].u0 = 0;
    triangle[0].v0 = 0;
    triangle[0].u1 = 0;
    triangle[0].v1 = 0;
    triangle[0].u2 = 0;
    triangle[0].v2 = 0;
    triangle[1].vi.s.flags = 0x40;
    triangle[1].vi.s.vi0 = 3;
    triangle[1].vi.s.vi1 = 2;
    triangle[1].vi.s.vi2 = 1;
    triangle[1].u0 = 0;
    triangle[1].v0 = 0;
    triangle[1].u1 = 0;
    triangle[1].v1 = 0;
    triangle[1].u2 = 0;
    triangle[1].v2 = 0;
    triangle += 2;
    gTrackVtx = vertex;
    gTrackTri = triangle;
}

/* @implements 0x80028C10 us skyDrawObject
   WHAT IT DOES: draws the sky's object, around the camera when the header says so
   HOW: moves it to the camera first
   WAITS: no
   entry: nothing; exit: commands added */
void skyDrawObject(void) {
    Camera *camera;

    if (gSkyObject != NULL) {
        camera = cameraGet();
        if (gTrackHeader->skyDome == 0) {
            gSkyObject->trans.x = camera->trans.x;
            gSkyObject->trans.y = camera->trans.y;
            gSkyObject->trans.z = camera->trans.z;
        }
        matrixDrawWorld(&gTrackDL, &gTrackMtx);
        if (gSkyObjectOn) {
            objectDraw(&gTrackDL, &gTrackMtx, &gTrackVtx, gSkyObject);
        }
    }
}
