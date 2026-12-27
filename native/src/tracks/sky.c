/* sky.c: the level's moving textures and its two kinds of sky: an object around the camera, or a plane
 * with a texture that moves. The cartridge has a third for more than one player, two colours, which is
 * not used: every view has the level's own.
 */
#include <stdlib.h>
#include "level.h"
#include "machine.h"
#include "tick.h"

#define SKY_SIZE 1280.0f
#define SKY_POINTS 9
#define SKY_TRIANGLES 8
#define SKY_SIDE_MAX 20000.0f           /* so far to a side the plane is seen from its edge */
#define VIEWS 4
#define SKY_NEARER 0.7f                 /* its farthest corner stays before the camera's far end */
#define ANIM_FINE 0x80000000            /* a batch's flag: it keeps its frame's fraction */

extern u8 gSkyPlaneTriangles[SKY_TRIANGLES * 3];         /* three corners for each triangle */
extern Gfx *gTrackDL;
extern Mtx *gTrackMtx;
extern Vertex *gTrackVtx;
extern Triangle *gTrackTri;
extern Object *gSkyObject;
extern s32 gSkyObjectOn;
extern s32 gSkyFrame;

OUTSIDE_RACE static s16 sSkyU[VIEWS] = { 0 };       /* where each view's texture stood when it was drawn last */
OUTSIDE_RACE static s16 sSkyV[VIEWS] = { 0 };

/* trackAnimateTextures
   WHAT IT DOES: moves the frames of all the level's animated textures on
   HOW: each batch keeps its own frame; those with the top flag also keep a fraction of 64ths. The
        others lose what is less than that each time: they move once for every two retraces, as far
        as two take them
   entry: retraces passed, 0 when the game is paused; exit: nothing */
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
                        if (batches[j].flags & ANIM_FINE) {
                            frame |= batches[j].frameFraction;
                            textureAnimate(texture, &batches[j].flags, &frame, updateRate);
                            batches[j].frameFraction = frame & 0x3F;
                        } else if (gTickWhole) {
                            textureAnimate(texture, &batches[j].flags, &frame, tickCount(updateRate));
                        }
                        batches[j].frame = (frame >> 6) & 0xFF;
                    }
                }
            }
        }
    }
}

/* skyCreate
   WHAT IT DOES: makes the sky's object
   HOW: from an entry made up here, which the object must then forget
   entry: the object's number, -1 for none; exit: gSkyObject set */
void skyCreate(s32 objectId) {
    ObjectEntry entry;

    if (objectId == -1) {
        gSkyObject = NULL;
    } else {
        entry.x = 0;
        entry.y = 0;
        entry.z = 0;
        entry.size = sizeof(ObjectEntry) | (objectId >> 8) << 7;    /* its ninth bit */
        entry.objectId = objectId;
        gSkyObject = objectSpawn(&entry, 2);
        if (gSkyObject != NULL) {
            gSkyObject->entry = NULL;
            gSkyObject->objectId = -1;
        }
    }
}

/* skySetObjectOn
   WHAT IT DOES: turns the drawing of the sky's object on or off for this tick
   HOW: one store
   entry: 0 or 1; exit: nothing */
void skySetObjectOn(s32 on) {
    gSkyObjectOn = on;
}

/* skyDrawPlane
   WHAT IT DOES: draws the sky as a plane 192 above the camera
   HOW: a square and four more points beyond it, transparent at the far edge, turned with the camera;
        the texture stays in place while the camera moves over it. The plane is as much wider as the
        window is. Between two ticks its coordinates are blended too; in the tick in which the texture's
        place starts again it is left to the drawer, which knows after how much a texture repeats
   entry: nothing; exit: commands added */
void skyDrawPlane(void) {
    s32 i;
    s32 widthMask;
    s32 heightMask;
    s32 u;
    s32 v;
    s32 view;
    u32 primColour;
    u32 envColour;
    f32 windowWide;
    f32 windowTall;
    f32 side;                           /* how much wider than for a window of 4:3 */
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

    vertex = gTrackVtx;
    triangle = gTrackTri;
    camera = cameraGet();
    texture = gTrackHeader->skyTexture;
    widthMask = (texture->width << 5) - 1;
    heightMask = (texture->height << 5) - 1;
    sine = mathSinf(-camera->trans.yaw);
    cosine = mathCosf(-camera->trans.yaw);
    size = SKY_SIZE;
    MachineView(&windowWide, &windowTall);
    side = MIN(windowWide, SKY_SIDE_MAX / SKY_SIZE);
    across = cosine * size;
    along = sine * size;
    xs[0] = -across * side - along;
    zs[0] = -across + along * side;
    xs[1] = across * side - along;
    zs[1] = -across - along * side;
    xs[2] = across * side + along;
    zs[2] = across - along * side;
    xs[3] = -across * side + along;
    zs[3] = across + along * side;
    xs[4] = 0.0f;
    zs[4] = 0.0f;
    xs[5] = -across * side - (along + along);
    zs[5] = along * side - (across + across);
    xs[6] = across * side - (along + along);
    zs[6] = -(across + across) - along * side;
    xs[7] = across * side + (along + along);
    zs[7] = (across + across) - along * side;
    xs[8] = -across * side + (along + along);
    zs[8] = (across + across) + along * side;
    wide = (texture->width << 4) * gTrackHeader->skyRepeatU;
    high = (texture->height << 4) * gTrackHeader->skyRepeatV;
    u = ((s32) (camera->trans.x * ((size * 0.25f) / wide)) + (gTrackHeader->skyU >> 4)) & widthMask;
    v = ((s32) (camera->trans.z * ((size * 0.25f) / high)) + (gTrackHeader->skyV >> 4)) & heightMask;
    uAcross = wide * cosine;
    vAcross = wide * cosine;
    uAlong = high * sine;
    vAlong = high * sine;
    us[4] = u;
    vs[4] = v;
    us[0] = (s32) (-uAcross * side - uAlong) + u;
    vs[0] = (s32) (vAlong * side - vAcross) + v;
    us[1] = (s32) (uAcross * side - uAlong) + u;
    vs[1] = (s32) (-vAcross - vAlong * side) + v;
    us[2] = (s32) (uAcross * side + uAlong) + u;
    vs[2] = (s32) (vAcross - vAlong * side) + v;
    us[3] = (s32) (uAlong - uAcross * side) + u;
    vs[3] = (s32) (vAcross + vAlong * side) + v;
    us[5] = (s32) (-uAcross * side - (uAlong + uAlong)) + u;
    vs[5] = (s32) (vAlong * side - (vAcross + vAcross)) + v;
    us[6] = (s32) (uAcross * side - (uAlong + uAlong)) + u;
    vs[6] = (s32) (-(vAcross + vAcross) - vAlong * side) + v;
    us[7] = (s32) (uAcross * side + (uAlong + uAlong)) + u;
    vs[7] = (s32) ((vAcross + vAcross) - vAlong * side) + v;
    us[8] = (s32) ((uAlong + uAlong) - uAcross * side) + u;
    vs[8] = (s32) ((vAcross + vAcross) + vAlong * side) + v;
    matrixDrawWorld(&gTrackDL, &gTrackMtx);
    cycle = gTrackHeader->colourCycles[0];
    second = gTrackHeader->colourCycles[1];
    if (second == NULL) {
        second = cycle;
    }
    primColour = 0xFFFFFFFF;
    envColour = 0xFFFFFF00;
    if (cycle != NULL) {
        envColour = (u32) second->r << 24 | second->g << 16 | second->b << 8;
        primColour = (u32) cycle->r << 24 | cycle->g << 16 | cycle->b << 8 | cycle->a;
    }
    drawColoured(&gTrackDL, 1, primColour, envColour);
    frame = textureFrame(texture, gSkyFrame << 8);
    gSPShortList(gTrackDL++, frame->cmd, frame->cmdCount);
    gSPVertices(gTrackDL++, gTrackVtx, SKY_POINTS);
    view = cameraGetActive() & (VIEWS - 1);
    if (abs(u - sSkyU[view]) > widthMask >> 1 || abs(v - sSkyV[view]) > heightMask >> 1) {
        gSPTriangles(gTrackDL++, gTrackTri, SKY_TRIANGLES, 1);
    } else {
        gxTrianglesTurning(gTrackDL++, gTrackTri, SKY_TRIANGLES, 1);
    }
    sSkyU[view] = u;
    sSkyV[view] = v;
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

/* skyDrawObject
   WHAT IT DOES: draws the sky's object, around the camera when the header says so
   HOW: moves it to the camera first. The sky of the DS cartridge goes along with the eye, but not up and
        down: it stays at the height 0 (skyDraw in ../src/ds/tracks/trackParts.cpp). There one can see
        farther than here, so it is drawn nearer to the eye by so much and smaller by as much, which
        looks the same: all of it is farther away than its fog changes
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
        if (gTrackHeader->skyScale != 0.0f) {
            gSkyObject->trans.x = camera->trans.x;
            gSkyObject->trans.y = camera->trans.y * (1.0f - SKY_NEARER);
            gSkyObject->trans.z = camera->trans.z;
            gSkyObject->trans.scale = gTrackHeader->skyScale * SKY_NEARER;
        }
        matrixDrawWorld(&gTrackDL, &gTrackMtx);
        if (gSkyObjectOn) {
            objectDrawBelow(&gTrackDL, &gTrackMtx, &gTrackVtx, gSkyObject);
            objectDraw(&gTrackDL, &gTrackMtx, &gTrackVtx, gSkyObject);
        }
    }
}
