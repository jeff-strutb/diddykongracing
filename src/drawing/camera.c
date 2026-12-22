/* camera.c: the cameras, the views the screen is cut into, and the matrices everything is drawn
 * with. Four cameras follow the players and four more run the cutscenes. A view (Screen) is a
 * rectangle of the screen; while its on bit is set it takes the place of the usual cut into one,
 * two, three or four parts. Matrices are kept in a small stack: slot 0 the view, the others models.
 */
#include "game.h"
#include "testprint.h"

#define CAMERAS 4
#define SCREENS 4
#define MATRIX_DEPTH 5
#define CAMERA_FOV 60.0f
#define CAMERA_ASPECT 1.3333334f
#define CAMERA_NEAR 10.0f
#define CAMERA_FAR 15000.0f
#define DEGREE 182                      /* 0x10000 / 360 */
#define KEEP 0x8000                     /* screenSetViewport: leave this one to the view's box */
#define TEXT_VIEWPORT 5                 /* gViewports from here: for the flat drawing */
#define SCREEN_VIEWPORT 10              /* and from here: two sets of five for the views */

#define SCREEN_ON 1
#define SCREEN_TURN_ON 2                /* on from the next frame */
#define SCREEN_TURN_OFF 4
#define SCREEN_HAS_X 8
#define SCREEN_HAS_Y 0x10
#define SCREEN_HAS_WIDTH 0x20
#define SCREEN_HAS_HEIGHT 0x40

#define LAYOUT_ONE 0
#define LAYOUT_TWO_ROWS 1
#define LAYOUT_TWO_COLUMNS 2
#define LAYOUT_FOUR 3

#define SPRITE_FACE_CAMERA 1
#define SPRITE_NO_COLOUR 0x100
#define CHEAT_MIRROR 4

#define SCREEN_WIDTH(size) ((size) & 0xFFFF)
#define SCREEN_HEIGHT(size) (((size) >> 16) & 0xFFFF)
#define SCREEN_HEIGHT_U(size) ((size) >> 16)    /* of an unsigned size */

#define MTX_SLOT(n) ((n) << 6)

/* the game's microcode: vertices, the matrix in use, and sprites that face the camera */
#define gSPVertices(pkt, v, n) \
    gDma1p(pkt, G_DMAVTX, v, ((((n) << 3) + (n)) << 1) + 8, (((n) - 1) << 3) | ((u32) (v) & 6))
#define G_DMAVTX 0x04
#define gSPUseMatrix(pkt, slot)     gMoveWd(pkt, G_MW_MVPMATRIX, 0, MTX_SLOT(slot))
#define gSPBillboard(pkt, on)       gMoveWd(pkt, G_MW_BILLBOARD, 0, on)
/* where the RSP finds it; as an address, so that constants fold into it */
#define PHYSICAL(p)                 ((u32) ((u8 *) (p) + 0x80000000))

typedef struct Screen {
    s32 x1;                     /* 0x00  its box */
    s32 y1;                     /* 0x04 */
    s32 x2;                     /* 0x08 */
    s32 y2;                     /* 0x0C */
    s32 x;                      /* 0x10  the viewport's own middle and size, when set */
    s32 y;                      /* 0x14 */
    s32 width;                  /* 0x18 */
    s32 height;                 /* 0x1C */
    s32 scissorX1;              /* 0x20  the box, cut to the screen */
    s32 scissorY1;              /* 0x24 */
    s32 scissorX2;              /* 0x28 */
    s32 scissorY2;              /* 0x2C */
    s32 flags;                  /* 0x30 */
} Screen;

extern Camera gCameras[CAMERAS * 2];
extern s32 gViewLayout;
extern s32 gActiveCamera;
extern s32 gViewCount;
extern Transform gCameraTrans;          /* passed to the matrix makers */
extern s32 gMatrixSlot;
extern s32 gSpriteFrameDirect;          /* 1: a sprite's frame is its number, not a part of 256 */
extern f32 gCameraFov;
extern s8 gCutsceneCameraOn;
extern s8 gFlatSpriteAspect;
extern s32 gCameraShakeOn;
extern s32 gMatrixDepth;
extern s32 gCameraRelDepth;
extern f32 gCameraRelX[6];              /* the camera, seen from each model of the stack */
extern f32 gCameraRelY[6];
extern f32 gCameraRelZ[5];
extern u16 gPerspNorm;
extern MtxF *gMatrixStack[6];
extern Mtx *gMatrixStackFixed[6];
extern MtxF gMatrixStackData[MATRIX_DEPTH];
extern MtxF gPerspective;
extern MtxF gViewProjection;
extern MtxF gViewMatrix;
extern MtxF gCameraMatrix;              /* the view's inverse */
extern Mtx gPerspectiveFixed;
extern Mtx gCameraMatrixFixed;
extern MtxF gModelMatrix;
extern MtxF gModelViewMatrix;
extern OSMesgQueue gJoypadQueue;
extern f32 gVideoAspect;                  /* the screen's height for its width: PAL or NTSC */
extern s8 gScreenFlipped;
extern Screen gScreens[SCREENS];
extern s32 gViewportSet;                /* 0 or 1: the RSP may still read the other */
extern Vertex gSpriteVertex[];
extern Vp gViewports[20];
extern Transform gFlatCamera;
extern Transform gFlatModel;
extern MtxF gFlatMatrix;
extern u8 gCameraZooms[CAMERAS];

s32 sharedTurnShowsSecond(void);
void mirrorSetLight(f32 x, f32 y, f32 z);
s32 blockAt(f32 x, f32 y, f32 z);
void mtxMultiply(MtxF *a, MtxF *b, MtxF *out);
void mtxToRsp(MtxF *in, Mtx *out);
void mtxFromTransform(MtxF *out, Transform *trans);
void mtxScaleY(MtxF *m, f32 scale);
void mtxMoveY(MtxF *m, f32 offset);
void mtxFromInverse(MtxF *out, Transform *trans);
void mtxFlatTurn(MtxF *out, s32 roll, f32 scale, f32 aspect);
void mtxTranslation(MtxF *out, f32 x, f32 y, f32 z);
void mtxScaling(MtxF *out, f32 x, f32 y, f32 z);
s32 mathAtan2f(f32 x, f32 z);
f32 mathSinf(s16 angle);
f32 mathCosf(s16 angle);
s32 mathSin(s16 angle);
s32 videoGetSize(void);
void spriteSetFlags(Gfx **dlist, s32 flags);
s32 menuActiveCodes(void);
int debugPrintf(const char *format, ...);
f32 sqrtf(f32 x);
void guPerspectiveF(MtxF *m, u16 *perspNorm, f32 fovy, f32 aspect, f32 near, f32 far, f32 scale);
void guMtxXFMF(MtxF *m, f32 x, f32 y, f32 z, f32 *ox, f32 *oy, f32 *oz);

void cameraPlace(s32 x, s32 y, s32 z, s32 roll, s32 pitch, s32 yaw);
s32 cameraSetLayout(s32 layout);
void cameraSetActive(s32 camera);
void cameraDrawView(Gfx **dlist, Mtx **mtx);
void cameraScissor(Gfx **dlist);
void cameraLoadMatrices(Gfx **dlist, Mtx **mtx);
void cameraSetViewport(Gfx **dlist, s32 width, s32 height, s32 x, s32 y);
Camera *cameraGet(void);

/* @implements 0x80065EA0 us cameraInit
   WHAT IT DOES: sets all eight cameras to their start and makes the perspective matrix
   HOW: also reads a word of the cartridge; when it is not 0x8965 the screen is drawn upside down
   WAITS: for the cartridge's bus
   entry: nothing; exit: the cameras, the matrix stack, the perspective */
void cameraInit(void) {
    s32 i;
    s32 slot;
    u32 stat;

    for (slot = 0; slot < MATRIX_DEPTH; slot++) { gMatrixStack[slot] = (MtxF *) &((f32 *) gMatrixStackData)[slot << 4]; }
    for (i = 0; i < CAMERAS * 2; i++) {
        gActiveCamera = i;
        cameraPlace(200, 200, 200, 0, 0, 180);
    }
    gCutsceneCameraOn = FALSE;
    gActiveCamera = 0;
    gMatrixDepth = 0;
    gCameraRelDepth = 0;
    gViewLayout = LAYOUT_ONE;
    gSpriteFrameDirect = 0;
    gCameraShakeOn = FALSE;
    gFlatSpriteAspect = 0;
    gScreenFlipped = FALSE;
    WAIT_ON_IOBUSY(stat);
    if ((IO_READ(0x10000578) & 0xFFFF) != 0x8965) {
        gScreenFlipped = TRUE;
    }
    guPerspectiveF(&gPerspective, &gPerspNorm, CAMERA_FOV, CAMERA_ASPECT, CAMERA_NEAR, CAMERA_FAR, 1.0f);
    mtxToRsp(&gPerspective, &gPerspectiveFixed);
    gCameraFov = CAMERA_FOV;
}

/* @implements 0x80066060 us cameraSetZoom
   WHAT IT DOES: sets how far a player's camera stays behind
   HOW: kept beside the cameras too, so that it outlives a level
   WAITS: no
   entry: camera 0 to 3, the zoom; exit: gCameraZooms and the camera */
void cameraSetZoom(s32 camera, s32 zoom) {
    if (camera >= 0 && camera < CAMERAS) {
        gCameraZooms[camera] = zoom;
        gCameras[camera].zoom = zoom;
    }
}

/* @implements 0x80066098 us cameraSetFlatAspect
   WHAT IT DOES: says whether flat sprites are stretched to the TV's height
   HOW: on PAL only
   WAITS: no
   entry: 1 or 0; exit: gFlatSpriteAspect */
void cameraSetFlatAspect(s8 on) {
    if (osTvType == OS_TV_PAL) {
        gFlatSpriteAspect = on;
    }
}

/* @implements 0x800660C0 us cameraShakeOn
   WHAT IT DOES: lets cameras shake
   HOW: a flag
   WAITS: no
   entry: nothing; exit: gCameraShakeOn */
void cameraShakeOn(void) {
    gCameraShakeOn = TRUE;
}

/* @implements 0x800660D0 us cameraShakeOff
   WHAT IT DOES: stops cameras from shaking
   HOW: a flag
   WAITS: no
   entry: nothing; exit: gCameraShakeOn */
void cameraShakeOff(void) {
    gCameraShakeOn = FALSE;
}

/* @implements 0x800660DC us cameraGetFov
   WHAT IT DOES: the angle the cameras see
   HOW: reads it
   WAITS: no
   entry: nothing; exit: degrees (unreached) */
f32 cameraGetFov(void) {
    return gCameraFov;
}

/* @implements 0x800660EC us cameraSetFov
   WHAT IT DOES: sets the angle the cameras see
   HOW: makes the perspective anew, only when it changes and lies between 0 and 90
   WAITS: no
   entry: degrees; exit: the perspective matrices */
void cameraSetFov(f32 fov) {
    if (fov > 0.0f && fov < 90.0f && fov != gCameraFov) {
        gCameraFov = fov;
        guPerspectiveF(&gPerspective, &gPerspNorm, fov, CAMERA_ASPECT, CAMERA_NEAR, CAMERA_FAR, 1.0f);
        mtxToRsp(&gPerspective, &gPerspectiveFixed);
    }
}

/* @implements 0x80066194 us cameraResetFov
   WHAT IT DOES: makes the perspective for the usual 60 degrees
   HOW: gCameraFov itself is left as it was
   WAITS: no
   entry: nothing; exit: the perspective matrices (unreached) */
void cameraResetFov(void) {
    guPerspectiveF(&gPerspective, &gPerspNorm, CAMERA_FOV, CAMERA_ASPECT, CAMERA_NEAR, CAMERA_FAR, 1.0f);
    mtxToRsp(&gPerspective, &gPerspectiveFixed);
}

/* @implements 0x80066204 us cameraGetModelView
   WHAT IT DOES: the last model's matrix, with the view and the perspective in it
   HOW: its address
   WAITS: no
   entry: nothing; exit: the matrix (unreached) */
MtxF *cameraGetModelView(void) {
    return &gModelViewMatrix;
}

/* @implements 0x80066210 us cameraGetLayout
   WHAT IT DOES: how the screen is cut
   HOW: reads it
   WAITS: no
   entry: nothing; exit: 0 one view, 1 two rows, 2 two columns, 3 four */
s32 cameraGetLayout(void) {
    return gViewLayout;
}

/* @implements 0x80066220 us cameraGetActive
   WHAT IT DOES: which camera is in use
   HOW: reads it
   WAITS: no
   entry: nothing; exit: its number */
s32 cameraGetActive(void) {
    return gActiveCamera;
}

/* @implements 0x80066230 us cameraDrawStill
   WHAT IT DOES: sets up one view with a camera that stands at the origin
   HOW: puts the camera there, draws the view, puts the camera back
   WAITS: no
   entry: display list, matrices; exit: both moved on */
void cameraDrawStill(Gfx **dlist, Mtx **mtx) {
    Camera *camera;
    s16 yaw;
    s16 pitch;
    s16 roll;
    s16 tilt;
    f32 x;
    f32 y;
    f32 z;

    cameraSetLayout(LAYOUT_ONE);
    cameraSetActive(0);
    camera = cameraGet();
    yaw = camera->trans.yaw;
    pitch = camera->trans.pitch;
    roll = camera->trans.roll;
    x = camera->trans.x;
    y = camera->trans.y;
    z = camera->trans.z;
    tilt = camera->pitch;
    camera->trans.roll = 0;
    camera->trans.pitch = 0;
    camera->trans.yaw = -0x8000;
    camera->pitch = 0;
    camera->trans.x = 0.0f;
    camera->trans.y = 0.0f;
    camera->trans.z = 0.0f;
    mirrorSetLight(0.0f, 0.0f, -1.0f);
    cameraDrawView(dlist, mtx);
    camera->pitch = tilt;
    camera->trans.yaw = yaw;
    camera->trans.pitch = pitch;
    camera->trans.roll = roll;
    camera->trans.x = x;
    camera->trans.y = y;
    camera->trans.z = z;
}

/* @implements 0x80066348 us cameraDistance
   WHAT IT DOES: how far a point is from the camera in use
   HOW: straight
   WAITS: no
   entry: the point; exit: the distance */
f32 cameraDistance(f32 x, f32 y, f32 z) {
    s32 index;
    f32 dz;
    f32 dx;
    f32 dy;

    index = gActiveCamera;
    if (gCutsceneCameraOn) {
        index += CAMERAS;
    }
    dz = z - gCameras[index].trans.z;
    dx = x - gCameras[index].trans.x;
    dy = y - gCameras[index].trans.y;
    return sqrtf(dz * dz + (dx * dx + dy * dy));
}

/* @implements 0x800663DC us cameraPlace
   WHAT IT DOES: puts the active camera at a place, at rest
   HOW: angles in degrees; the zoom comes from what was chosen before
   WAITS: no
   entry: place, angles; exit: the camera */
void cameraPlace(s32 x, s32 y, s32 z, s32 roll, s32 pitch, s32 yaw) {
    gCameras[gActiveCamera].trans.roll = roll * DEGREE;
    gCameras[gActiveCamera].trans.x = x;
    gCameras[gActiveCamera].trans.y = y;
    gCameras[gActiveCamera].trans.z = z;
    gCameras[gActiveCamera].trans.pitch = pitch * DEGREE;
    gCameras[gActiveCamera].pitch = 0;
    gCameras[gActiveCamera].glideX = 0.0f;
    gCameras[gActiveCamera].glideY = 0.0f;
    gCameras[gActiveCamera].glideZ = 0.0f;
    gCameras[gActiveCamera].shake = 0.0f;
    gCameras[gActiveCamera].distance = 160.0f;
    gCameras[gActiveCamera].trans.yaw = yaw * DEGREE;
    gCameras[gActiveCamera].zoom = gCameraZooms[gActiveCamera];
}

/* @implements 0x80066488 us cameraPlaceCutscene
   WHAT IT DOES: puts a cutscene camera at a place and changes to the cutscene cameras
   HOW: finds the level block it is in
   WAITS: no
   entry: camera, place, angles; exit: the camera, gCutsceneCameraOn */
void cameraPlaceCutscene(s32 index, f32 x, f32 y, f32 z, s16 yaw, s16 pitch, s16 roll) {
    index += CAMERAS;
    gCameras[index].pitch = 0;
    gCameras[index].trans.x = x;
    gCameras[index].trans.y = y;
    gCameras[index].trans.z = z;
    gCameras[index].trans.yaw = yaw;
    gCameras[index].trans.pitch = pitch;
    gCameras[index].trans.roll = roll;
    gCameras[index].cell = blockAt(x, y, z);
    gCutsceneCameraOn = TRUE;
}

/* @implements 0x80066510 us cameraInCutscene
   WHAT IT DOES: whether the cutscene cameras are in use
   HOW: reads the flag
   WAITS: no
   entry: nothing; exit: 1 or 0 */
s8 cameraInCutscene(void) {
    return gCutsceneCameraOn;
}

/* @implements 0x80066520 us cameraEndCutscene
   WHAT IT DOES: goes back to the players' cameras
   HOW: clears the flag
   WAITS: no
   entry: nothing; exit: gCutsceneCameraOn */
void cameraEndCutscene(void) {
    gCutsceneCameraOn = FALSE;
}

/* @implements 0x8006652C us cameraSetLayout
   WHAT IT DOES: sets how the screen is cut
   HOW: anything but 0 to 3 is taken as 0; the active camera goes back to 0 when it has no view
   WAITS: no
   entry: the layout; exit: how many views it has */
s32 cameraSetLayout(s32 layout) {
    if (layout >= 0 && layout < 4) {
        gViewLayout = layout;
    } else {
        testPrint("Camera Error: Illegal mode!\n");
        gViewLayout = LAYOUT_ONE;
    }
    switch (gViewLayout) {
        case LAYOUT_ONE:
            gViewCount = 1;
            break;
        case LAYOUT_TWO_ROWS:
            gViewCount = 2;
            break;
        case LAYOUT_TWO_COLUMNS:
            gViewCount = 3;
            break;
        case LAYOUT_FOUR:
            gViewCount = 4;
            break;
    }
    if (gActiveCamera >= gViewCount) {
        gActiveCamera = 0;
    }
    return gViewCount;
}

/* @implements 0x800665E8 us cameraSetActive
   WHAT IT DOES: sets which camera is in use
   HOW: anything but 0 to 3 is taken as 0
   WAITS: no
   entry: its number; exit: gActiveCamera */
void cameraSetActive(s32 camera) {
    if (camera >= 0 && camera < CAMERAS) {
        gActiveCamera = camera;
    } else {
        testPrint("Camera Error: Illegal player no!\n");
        gActiveCamera = 0;
    }
}

/* @implements 0x80066610 us screensUpdate
   WHAT IT DOES: once a frame, turns views on or off as asked and works out their viewports
   HOW: into the set of viewports the last frame did not use; mirrored tracks have a negative width
   WAITS: no
   entry: gScreens; exit: gViewports, gViewportSet */
void screensUpdate(void) {
    s32 width;
    s32 height;
    s32 index;
    s32 y;
    s32 x;
    s32 i;

    gViewportSet = 1 - gViewportSet;
    for (i = 0; i < SCREENS; i++) {
        if (gScreens[i].flags & SCREEN_TURN_OFF) {
            gScreens[i].flags &= ~SCREEN_ON;
        } else if (gScreens[i].flags & SCREEN_TURN_ON) {
            gScreens[i].flags |= SCREEN_ON;
        }
        gScreens[i].flags &= ~(SCREEN_TURN_ON | SCREEN_TURN_OFF);
        if (gScreens[i].flags & SCREEN_ON) {
            if (!(gScreens[i].flags & SCREEN_HAS_X)) {
                x = ((gScreens[i].x2 - gScreens[i].x1 + 1) << 1) + (gScreens[i].x1 << 2);
            } else {
                x = gScreens[i].x;
                x *= 4;
            }
            if (!(gScreens[i].flags & SCREEN_HAS_Y)) {
                y = ((gScreens[i].y2 - gScreens[i].y1 + 1) << 1) + (gScreens[i].y1 << 2);
            } else {
                y = gScreens[i].y;
                y *= 4;
            }
            if (!(gScreens[i].flags & SCREEN_HAS_WIDTH)) {
                width = gScreens[i].x2 - gScreens[i].x1 + 1;
                width *= 2;
            } else {
                width = gScreens[i].width;
                width *= 2;
            }
            if (!(gScreens[i].flags & SCREEN_HAS_HEIGHT)) {
                height = gScreens[i].y2 - gScreens[i].y1 + 1;
                height *= 2;
            } else {
                height = gScreens[i].height;
                height *= 2;
            }
            index = i;
            index += gViewportSet * 5;
            index += SCREEN_VIEWPORT;
            if (menuActiveCodes() & CHEAT_MIRROR) {
                width = -width;
            }
            gViewports[index].vp.vtrans[0] = x;
            gViewports[index].vp.vtrans[1] = y;
            gViewports[index].vp.vscale[0] = width;
            gViewports[index].vp.vscale[1] = height;
        }
    }
}

/* @implements 0x80066818 us screenTurnOn
   WHAT IT DOES: turns a view on
   HOW: now, or from the next frame
   WAITS: no
   entry: the view, 1 for now; exit: its flags */
void screenTurnOn(s32 screen, s32 now) {
    if (now) {
        gScreens[screen].flags |= SCREEN_ON;
    } else {
        gScreens[screen].flags |= SCREEN_TURN_ON;
    }
    gScreens[screen].flags &= ~SCREEN_TURN_OFF;
}

/* @implements 0x80066894 us screenTurnOff
   WHAT IT DOES: turns a view off
   HOW: now, or from the next frame
   WAITS: no
   entry: the view, 1 for now; exit: its flags */
void screenTurnOff(s32 screen, s32 now) {
    if (now) {
        gScreens[screen].flags &= ~SCREEN_ON;
    } else {
        gScreens[screen].flags |= SCREEN_TURN_OFF;
    }
    gScreens[screen].flags &= ~SCREEN_TURN_ON;
}

/* @implements 0x80066910 us screenIsOn
   WHAT IT DOES: whether a view is on
   HOW: its flag
   WAITS: no
   entry: the view; exit: 1 or 0 */
s32 screenIsOn(s32 screen) {
    return gScreens[screen].flags & SCREEN_ON;
}

/* @implements 0x80066940 us screenSetBox
   WHAT IT DOES: sets a view's box
   HOW: sorts the corners and cuts them to the screen; a box outside it gets an empty scissor
   WAITS: no
   entry: the view, two corners; exit: the box and the scissor */
void screenSetBox(s32 screen, s32 x1, s32 y1, s32 x2, s32 y2) {
    s32 width;
    s32 height;
    s32 size;
    s32 swap;

    size = videoGetSize();
    height = SCREEN_HEIGHT(size);
    width = SCREEN_WIDTH(size);
    if (x2 < x1) {
        swap = x1;
        x1 = x2;
        x2 = swap;
    }
    if (y2 < y1) {
        swap = y1;
        y1 = y2;
        y2 = swap;
    }
    if (x1 >= width || x2 < 0 || y1 >= SCREEN_HEIGHT(size) || y2 < 0) {
        gScreens[screen].scissorX1 = 0;
        gScreens[screen].scissorY1 = 0;
        gScreens[screen].scissorX2 = 0;
        gScreens[screen].scissorY2 = 0;
    } else {
        if (x1 < 0) {
            gScreens[screen].scissorX1 = 0;
        } else {
            gScreens[screen].scissorX1 = x1;
        }
        if (y1 < 0) {
            gScreens[screen].scissorY1 = 0;
        } else {
            gScreens[screen].scissorY1 = y1;
        }
        if (x2 >= width) {
            gScreens[screen].scissorX2 = width - 1;
        } else {
            gScreens[screen].scissorX2 = x2;
        }
        if (y2 >= height) {
            gScreens[screen].scissorY2 = height - 1;
        } else {
            gScreens[screen].scissorY2 = y2;
        }
    }
    gScreens[screen].x1 = x1;
    gScreens[screen].y1 = y1;
    gScreens[screen].x2 = x2;
    gScreens[screen].y2 = y2;
}

/* @implements 0x80066AA8 us screenSetViewport
   WHAT IT DOES: gives a view a middle and a size of its own; 0x8000 leaves one to the box
   HOW: a bit for each. The y is stored over the x: the original's mistake
   WAITS: no
   entry: the view, middle, size; exit: the view */
void screenSetViewport(s32 screen, s32 x, s32 y, s32 width, s32 height) {
    if (x != KEEP) {
        gScreens[screen].x = x;
        gScreens[screen].flags |= SCREEN_HAS_X;
    } else {
        gScreens[screen].flags &= ~SCREEN_HAS_X;
    }
    if (y != KEEP) {
        gScreens[screen].x = y;
        gScreens[screen].flags |= SCREEN_HAS_Y;
    } else {
        gScreens[screen].flags &= ~SCREEN_HAS_Y;
    }
    if (width != KEEP) {
        gScreens[screen].width = width;
        gScreens[screen].flags |= SCREEN_HAS_WIDTH;
    } else {
        gScreens[screen].flags &= ~SCREEN_HAS_WIDTH;
    }
    if (height != KEEP) {
        gScreens[screen].height = height;
        gScreens[screen].flags |= SCREEN_HAS_HEIGHT;
    } else {
        gScreens[screen].flags &= ~SCREEN_HAS_HEIGHT;
    }
}

/* @implements 0x80066BA8 us screenGetScissor
   WHAT IT DOES: a view's box as cut to the screen
   HOW: copies it out
   WAITS: no
   entry: the view, where to; exit: 0 when it is empty, else 1 */
s32 screenGetScissor(s32 screen, s32 *x1, s32 *y1, s32 *x2, s32 *y2) {
    *x1 = gScreens[screen].scissorX1;
    *x2 = gScreens[screen].scissorX2;
    *y1 = gScreens[screen].scissorY1;
    *y2 = gScreens[screen].scissorY2;
    if ((*x1 | *x2 | *y1 | *y2) == 0) {
        return FALSE;
    }
    return TRUE;
}

/* @implements 0x80066C2C us screenGetBox
   WHAT IT DOES: a view's box as it was set
   HOW: copies it out
   WAITS: no
   entry: the view, where to; exit: the four numbers */
void screenGetBox(s32 screen, s32 *x1, s32 *y1, s32 *x2, s32 *y2) {
    *x1 = gScreens[screen].x1;
    *y1 = gScreens[screen].y1;
    *x2 = gScreens[screen].x2;
    *y2 = gScreens[screen].y2;
}

/* @implements 0x80066C80 us screenGetFullBox
   WHAT IT DOES: the whole screen as a box
   HOW: from the video's size
   WAITS: no
   entry: where to; exit: the four numbers (unreached) */
void screenGetFullBox(s32 *x1, s32 *y1, s32 *x2, s32 *y2) {
    u32 size;

    size = videoGetSize();
    *x1 = 0;
    *y1 = 0;
    *x2 = SCREEN_WIDTH(size);
    *y2 = SCREEN_HEIGHT_U(size);
}

/* @implements 0x80066CDC us cameraDrawView
   WHAT IT DOES: sets scissor, viewport and matrices for the active camera's part of the screen
   HOW: from its view when that is on, else by the layout; with two adventurers one camera is used
   when there is one view. Three players get the four parts. PAL screens are shifted
   WAITS: no
   entry: display list, matrices or NULL for none; exit: both moved on */
void cameraDrawView(Gfx **dlist, Mtx **mtx) {
    u32 size;
    u32 height;
    u32 width;
    u32 halfHeight;
    u32 halfWidth;
    u32 y;
    u32 x;
    u32 startX;
    u32 startY;
    s32 pad[2];                 /* the frame has room for two more */
    s32 layout;
    s32 savedCamera;
    s32 screen;
    s32 camera;

    savedCamera = gActiveCamera;
    screen = savedCamera;
    if (sharedTurnShowsSecond() && gViewLayout == LAYOUT_ONE) {
        gActiveCamera = 1;
        screen = 0;
    }
    size = videoGetSize();
    height = SCREEN_HEIGHT_U(size);
    width = SCREEN_WIDTH(size);
    if (gScreens[screen].flags & SCREEN_ON) {
        camera = gActiveCamera;
        gActiveCamera = screen;
        gDPSetScissor((*dlist)++, G_SC_NON_INTERLACE, gScreens[gActiveCamera].scissorX1, gScreens[gActiveCamera].scissorY1, gScreens[gActiveCamera].scissorX2, gScreens[gActiveCamera].scissorY2);
        cameraSetViewport(dlist, 0, 0, 0, 0);
        gActiveCamera = camera;
        if (mtx != NULL) {
            cameraLoadMatrices(dlist, mtx);
        }
        gActiveCamera = savedCamera;
        return;
    }
    layout = gViewLayout;
    if (layout == LAYOUT_TWO_COLUMNS) {
        layout = LAYOUT_FOUR;
    }
    halfWidth = width >> 1;
    halfHeight = height >> 1;
    if (osTvType == OS_TV_PAL) {
        halfHeight = 145;
    }
    switch (layout) {
        case LAYOUT_ONE:
            x = width >> 1;
            y = halfHeight;
            if (osTvType == OS_TV_PAL) {
                y -= 18;
            }
            gDPSetScissor((*dlist)++, G_SC_NON_INTERLACE, 0, 0, width, height);
            break;
        case LAYOUT_TWO_ROWS:
            x = width >> 1;
            y = gActiveCamera;
            if (y == 0) {
                y = height >> 2;
                if (osTvType == OS_TV_PAL) {
                    y -= 12;
                }
                gDPSetScissor((*dlist)++, G_SC_NON_INTERLACE, 0, 0, width, (height >> 1) - (height >> 7));
            } else {
                y = (height >> 1) + (height >> 2);
                gDPSetScissor((*dlist)++, G_SC_NON_INTERLACE, 0, (height >> 1) + (height >> 7), width, height - (height >> 7));
            }
            break;
        case LAYOUT_TWO_COLUMNS:
            y = halfHeight;
            if (gActiveCamera == 0) {
                x = width >> 2;
                gDPSetScissor((*dlist)++, G_SC_NON_INTERLACE, 0, 0, (width >> 1) - (width >> 8), height);
            } else {
                x = (width >> 1) + (width >> 2);
                gDPSetScissor((*dlist)++, G_SC_NON_INTERLACE, (width >> 1) + (width >> 8), 0, width - (width >> 8), height);
            }
            break;
        case LAYOUT_FOUR:
            halfHeight >>= 1;
            halfWidth >>= 1;
            startX = 0;
            startY = 0;
            switch (gActiveCamera) {
                case 0:
                    gDPSetScissor((*dlist)++, G_SC_NON_INTERLACE, startX, startY, (width >> 1) - (width >> 8), (height >> 1) - (height >> 7));
                    break;
                case 1:
                    startX = width >> 1;
                    gDPSetScissor((*dlist)++, G_SC_NON_INTERLACE, (width >> 1) + (width >> 8), 0, (width >> 1) + (width >> 1) - (width >> 8), (height >> 1) - (height >> 7));
                    break;
                case 2:
                    startY = height >> 1;
                    gDPSetScissor((*dlist)++, G_SC_NON_INTERLACE, 0, (height >> 1) + (height >> 7), (width >> 1) - (width >> 8), (height >> 1) + (height >> 1) - (height >> 7));
                    break;
                case 3:
                    startX = width >> 1;
                    startY = height >> 1;
                    gDPSetScissor((*dlist)++, G_SC_NON_INTERLACE, (width >> 1) + (width >> 8), (height >> 1) + (height >> 7), (width >> 1) + (width >> 1) - (width >> 8), (height >> 1) + (height >> 1) - (height >> 7));
                    break;
            }
            y = startY + halfHeight;
            x = startX + halfWidth;
            if (osTvType == OS_TV_PAL) {
                if (gActiveCamera < 2) {
                    y -= 20;
                } else {
                    y -= 6;
                }
            }
            break;
    }
    if (osTvType == OS_TV_PAL) {
        x -= 4;
    }
    cameraSetViewport(dlist, halfWidth, halfHeight, x, y);
    if (mtx != NULL) {
        cameraLoadMatrices(dlist, mtx);
    }
    gActiveCamera = savedCamera;
}

/* @implements 0x80067A3C us cameraScissor
   WHAT IT DOES: sets only the scissor for the active camera's part of the screen
   HOW: by the layout, as cameraDrawView does
   WAITS: no
   entry: display list; exit: moved on */
void cameraScissor(Gfx **dlist) {
    s32 size;
    s32 width;
    s32 height;
    s32 x1;
    s32 y1;
    s32 x2;
    s32 y2;
    s32 layout;

    size = videoGetSize();
    height = SCREEN_HEIGHT(size);
    width = SCREEN_WIDTH(size);
    layout = gViewLayout;
    if (layout != LAYOUT_ONE) {
        if (layout == LAYOUT_TWO_COLUMNS) {
            layout = LAYOUT_FOUR;
        }
        x1 = 0;
        y1 = 0;
        x2 = width; y2 = height;
        switch (layout) {
            case LAYOUT_TWO_ROWS:
                if (gActiveCamera == 0) {
                    y2 = (height >> 1) - (height >> 7);
                } else {
                    y1 = (height >> 1) + (height >> 7);
                    y2 = height - (height >> 7);
                }
                break;
            case LAYOUT_TWO_COLUMNS:
                if (gActiveCamera == 0) {
                    x2 = (width >> 1) - (width >> 8);
                } else {
                    x1 = (width >> 1) + (width >> 8);
                    x2 = width - (width >> 8);
                }
                break;
            case LAYOUT_FOUR:
                switch (gActiveCamera) {
                    case 0:
                        x2 = (width >> 1) - (width >> 8); y2 = (height >> 1) - (height >> 7);
                        break;
                    case 1:
                        x1 = (width >> 1) + (width >> 8);
                        x2 = width - (width >> 8);
                        y2 = (height >> 1) - (height >> 7);
                        break;
                    case 2:
                        y1 = (height >> 1) + (height >> 7);
                        x2 = (width >> 1) - (width >> 8);
                        y2 = height - (height >> 7);
                        break;
                    case 3:
                        x1 = (width >> 1) + (width >> 8); y1 = (height >> 1) + (height >> 7);
                        x2 = width - (width >> 8); y2 = height - (height >> 7);
                        break;
                }
                break;
        }
        gDPSetScissor((*dlist)++, G_SC_NON_INTERLACE, x1, y1, x2, y2);
    } else {
        gDPSetScissor((*dlist)++, G_SC_NON_INTERLACE, 0, 0, width, height);
    }
}

/* @implements 0x80067D3C us cameraLoadMatrices
   WHAT IT DOES: makes the active camera's view matrix, its product with the perspective, and its inverse
   HOW: the shake moves it up and down when shaking is on
   WAITS: no
   entry: display list, matrices (not used); exit: gViewMatrix, gViewProjection, gCameraMatrix */
void cameraLoadMatrices(Gfx **dlist, Mtx **mtx) {
    s32 savedCamera;

    gSPPerspNormalize((*dlist)++, gPerspNorm);
    savedCamera = gActiveCamera;
    if (gCutsceneCameraOn) {
        gActiveCamera += CAMERAS;
    }
    gCameraTrans.yaw = 0x8000 + gCameras[gActiveCamera].trans.yaw;
    gCameraTrans.pitch = gCameras[gActiveCamera].trans.pitch + gCameras[gActiveCamera].pitch;
    gCameraTrans.roll = gCameras[gActiveCamera].trans.roll;
    gCameraTrans.x = -gCameras[gActiveCamera].trans.x;
    gCameraTrans.y = -gCameras[gActiveCamera].trans.y;
    if (gCameraShakeOn) {
        gCameraTrans.y -= gCameras[gActiveCamera].shake;
    }
    gCameraTrans.z = -gCameras[gActiveCamera].trans.z;
    mtxFromInverse(&gViewMatrix, &gCameraTrans);
    mtxMultiply(&gViewMatrix, &gPerspective, &gViewProjection);
    gCameraTrans.yaw = -0x8000 - gCameras[gActiveCamera].trans.yaw;
    gCameraTrans.pitch = -(gCameras[gActiveCamera].trans.pitch + gCameras[gActiveCamera].pitch);
    gCameraTrans.roll = -gCameras[gActiveCamera].trans.roll;
    gCameraTrans.scale = 1.0f;
    gCameraTrans.x = gCameras[gActiveCamera].trans.x;
    gCameraTrans.y = gCameras[gActiveCamera].trans.y;
    if (gCameraShakeOn) {
        gCameraTrans.y += gCameras[gActiveCamera].shake;
    }
    gCameraTrans.z = gCameras[gActiveCamera].trans.z;
    mtxFromTransform(&gCameraMatrix, &gCameraTrans);
    mtxToRsp(&gCameraMatrix, &gCameraMatrixFixed);
    gActiveCamera = savedCamera;
}

/* @implements 0x80067F20 us cameraSetFlatHeight
   WHAT IT DOES: stretches the flat drawing up and down
   HOW: the matrix's y scale
   WAITS: no
   entry: the scale; exit: gFlatMatrix */
void cameraSetFlatHeight(f32 scale) {
    gFlatMatrix[1][1] = scale;
}

/* @implements 0x80067F2C us cameraDrawFlat
   WHAT IT DOES: sets up drawing in the screen's own pixels, for menus
   HOW: a viewport of twice the width both ways and a matrix that changes nothing but the scale
   WAITS: no
   entry: display list, matrices; exit: both moved on, the matrix stack empty */
void cameraDrawFlat(Gfx **dlist, Mtx **mtx) {
    u32 size;
    u32 width;
    u32 height;
    s32 i;
    s32 j;

    size = videoGetSize();
    height = SCREEN_HEIGHT_U(size);
    width = SCREEN_WIDTH(size);
    mtxToRsp(&gFlatMatrix, *mtx);
    gMatrixStackFixed[0] = *mtx;
    gViewports[gActiveCamera + TEXT_VIEWPORT].vp.vscale[0] = width * 2;
    gViewports[gActiveCamera + TEXT_VIEWPORT].vp.vscale[1] = width * 2;
    gViewports[gActiveCamera + TEXT_VIEWPORT].vp.vtrans[0] = width * 2;
    gViewports[gActiveCamera + TEXT_VIEWPORT].vp.vtrans[1] = height * 2;
    gSPViewport((*dlist)++, PHYSICAL(&gViewports[gActiveCamera + TEXT_VIEWPORT]));
    gSPMatrix((*dlist)++, PHYSICAL(*mtx), MTX_SLOT(0));
    (*mtx)++;
    gMatrixDepth = 0;
    gMatrixSlot = 0;
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) { gViewProjection[i][j] = gFlatMatrix[i][j]; }
    }
}

/* @implements 0x8006807C us cameraDrawFixed
   WHAT IT DOES: sets up drawing for a camera that never moves
   HOW: from the two transforms gFlatCamera and gFlatModel
   WAITS: no
   entry: display list, matrices; exit: both moved on, the matrix stack empty */
void cameraDrawFixed(Gfx **dlist, Mtx **mtx) {
    mtxFromInverse(&gModelMatrix, &gFlatCamera);
    mtxMultiply(&gModelMatrix, &gPerspective, &gViewProjection);
    mtxFromInverse(gMatrixStack[0], &gFlatModel);
    mtxMultiply(gMatrixStack[0], &gViewProjection, &gModelMatrix);
    mtxToRsp(&gModelMatrix, *mtx);
    gSPMatrix((*dlist)++, PHYSICAL(*mtx), MTX_SLOT(0));
    (*mtx)++;
    gMatrixDepth = 0;
    gMatrixSlot = 0;
}

/* @implements 0x80068158 us cameraSetViewport
   WHAT IT DOES: sets the viewport of the active camera
   HOW: from the size and middle given, or its view's own when that is on
   WAITS: no
   entry: display list, half the size, the middle; exit: the list moved on, gViewports */
void cameraSetViewport(Gfx **dlist, s32 width, s32 height, s32 x, s32 y) {
    s32 scaleX;

    scaleX = (menuActiveCodes() & CHEAT_MIRROR) ? -width : width;
    if (gScreenFlipped) {
        height = -height;
        scaleX = -width;
    }
    if (!(gScreens[gActiveCamera].flags & SCREEN_ON)) {
        gViewports[gActiveCamera].vp.vtrans[0] = x * 4;
        gViewports[gActiveCamera].vp.vtrans[1] = y * 4;
        gViewports[gActiveCamera].vp.vscale[0] = scaleX * 4;
        gViewports[gActiveCamera].vp.vscale[1] = height * 4;
        gSPViewport((*dlist)++, PHYSICAL(&gViewports[gActiveCamera]));
    } else {
        gSPViewport((*dlist)++, PHYSICAL(&gViewports[gActiveCamera + gViewportSet * 5 + SCREEN_VIEWPORT]));
    }
}

/* @implements 0x800682AC us cameraDrawFullScreen
   WHAT IT DOES: sets scissor and viewport to the whole screen
   HOW: as camera 4, which has no view: the flags read for it are those of a viewport, never on
   WAITS: no
   entry: display list; exit: moved on, the active camera 0 */
void cameraDrawFullScreen(Gfx **dlist) {
    u32 size;
    u32 height;
    u32 width;

    gActiveCamera = CAMERAS;
    size = videoGetSize();
    height = SCREEN_HEIGHT_U(size);
    width = SCREEN_WIDTH(size);
    if (!(gScreens[gActiveCamera].flags & SCREEN_ON)) {
        gDPSetScissor((*dlist)++, G_SC_NON_INTERLACE, 0, 0, width - 1, height - 1);
        cameraSetViewport(dlist, width >> 1, height >> 1, width >> 1, height >> 1);
    } else {
        cameraScissor(dlist);
        cameraSetViewport(dlist, 0, 0, 0, 0);
    }
    gActiveCamera = 0;
}

/* @implements 0x80068408 us matrixDrawWorld
   WHAT IT DOES: loads the matrix for what stands in the world's own coordinates
   HOW: the view and perspective with a model matrix that changes nothing
   WAITS: no
   entry: display list, matrices; exit: both moved on */
void matrixDrawWorld(Gfx **dlist, Mtx **mtx) {
    mtxTranslation(gMatrixStack[gMatrixDepth], 0.0f, 0.0f, 0.0f);
    mtxMultiply(gMatrixStack[gMatrixDepth], &gViewProjection, &gModelMatrix);
    mtxToRsp(&gModelMatrix, *mtx);
    gMatrixStackFixed[gMatrixDepth] = *mtx;
    gSPMatrix((*dlist)++, PHYSICAL(*mtx), MTX_SLOT(gMatrixSlot));
    (*mtx)++;
}

/* @implements 0x80068508 us spriteSetFrameDirect
   WHAT IT DOES: says how a sprite's frame is given
   HOW: 1: its number; 0: a part of 256 of the whole animation
   WAITS: no
   entry: 1 or 0; exit: gSpriteFrameDirect */
void spriteSetFrameDirect(s32 on) {
    gSpriteFrameDirect = on;
}

/* @implements 0x80068514 us spriteDraw
   WHAT IT DOES: draws a sprite in the world
   HOW: facing the camera by the microcode, or (flag 1) turned towards the camera by a matrix of its
   own, its frame chosen by the side it is seen from
   WAITS: no
   entry: display list, matrices, vertices, the object, its sprite, flags; exit: the three moved on;
   0 when a sprite with sides is seen from behind, else 1 */
s32 spriteDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices, Object *obj, Sprite *sprite, s32 flags) {
    f32 dx;
    f32 dy;
    f32 dz;
    f32 distance;
    f32 sine;
    f32 cosine;
    f32 side;
    s32 frame;
    s32 tilt;
    s32 angle;
    s32 roll;
    s32 visible;
    Vertex *vertex;

    visible = TRUE;
    if (flags & SPRITE_FACE_CAMERA) {
        dx = gCameraRelX[gCameraRelDepth] - obj->trans.x;
        dy = gCameraRelY[gCameraRelDepth] - obj->trans.y;
        dz = gCameraRelZ[gCameraRelDepth] - obj->trans.z;
        sine = mathSinf(obj->trans.yaw);
        cosine = mathCosf(obj->trans.yaw);
        side = dx * cosine + dz * sine;
        dz = dz * cosine - dx * sine;
        angle = mathAtan2f(side, sqrtf(dy * dy + dz * dz));
        tilt = -mathSin(mathAtan2f(side, dz)) >> 8;
        if (dz < 0.0f) {
            dz = -dz;
            tilt = 1 - tilt;
            angle = -angle;
        }
        roll = mathAtan2f(dy, dz);
        if (roll > 0x8000) {
            roll -= 0x10000;
        }
        roll = (roll * tilt) >> 8;
        frame = (angle >> 7) & 0xFF;
        if (frame > 127) {
            frame = 255 - frame;
            roll += 0x8000;
            visible = FALSE;
        }
        frame *= 2;
        dx = gCameraRelX[gCameraRelDepth] - obj->trans.x;
        dy = gCameraRelY[gCameraRelDepth] - obj->trans.y;
        dz = gCameraRelZ[gCameraRelDepth] - obj->trans.z;
        distance = sqrtf(dx * dx + dz * dz);
        gCameraTrans.yaw = mathAtan2f(dx, dz);
        gCameraTrans.pitch = -mathAtan2f(dy, distance);
        gCameraTrans.roll = roll;
        gCameraTrans.scale = obj->trans.scale;
        gCameraTrans.x = obj->trans.x;
        gCameraTrans.y = obj->trans.y;
        gCameraTrans.z = obj->trans.z;
        mtxFromTransform(&gModelMatrix, &gCameraTrans);
        gMatrixDepth++;
        mtxMultiply(&gModelMatrix, gMatrixStack[gMatrixDepth - 1], gMatrixStack[gMatrixDepth]);
        mtxMultiply(gMatrixStack[gMatrixDepth], &gViewProjection, &gModelMatrix);
        mtxToRsp(&gModelMatrix, *mtx);
        gMatrixStackFixed[gMatrixDepth] = *mtx;
        gSPMatrix((*dlist)++, PHYSICAL(*mtx), MTX_SLOT(2));
        (*mtx)++;
        gSPVertices((*dlist)++, PHYSICAL(gSpriteVertex), 1);
    } else {
        vertex = *vertices;
        vertex->x = obj->trans.x;
        vertex->y = obj->trans.y;
        vertex->z = obj->trans.z;
        vertex->r = 255;
        vertex->g = 255;
        vertex->b = 255;
        vertex->a = 255;
        gSPVertices((*dlist)++, PHYSICAL(*vertices), 1);
        (*vertices)++;
        if (!gCutsceneCameraOn) {
            roll = gCameras[gActiveCamera].trans.roll + obj->trans.roll;
        } else {
            roll = gCameras[gActiveCamera + CAMERAS].trans.roll + obj->trans.roll;
        }
        frame = obj->animFrame;
        gMatrixDepth++;
        mtxFlatTurn(gMatrixStack[gMatrixDepth], roll, obj->trans.scale, gVideoAspect);
        mtxToRsp(gMatrixStack[gMatrixDepth], *mtx);
        gMatrixStackFixed[gMatrixDepth] = *mtx;
        gSPMatrix((*dlist)++, PHYSICAL(*mtx), MTX_SLOT(2));
        (*mtx)++;
        gSPBillboard((*dlist)++, TRUE);
    }
    if (!gSpriteFrameDirect) {
        frame = ((frame & 0xFF) * sprite->frameCount) >> 8;
    }
    flags &= ~SPRITE_FACE_CAMERA;
    if (flags & 4) {
        flags |= 1;
    }
    spriteSetFlags(dlist, sprite->drawFlags | (flags & 0xF));
    if (!(flags & SPRITE_NO_COLOUR)) {
        gDPSetPrimColor((*dlist)++, 0, 0, 255, 255, 255, 255);
    }
    gSPDisplayList((*dlist)++, sprite->u.lists[frame]);
    if (--gMatrixDepth == 0) {
        frame = 0;
    } else {
        frame = 1;
    }
    gSPUseMatrix((*dlist)++, frame);
    gSPBillboard((*dlist)++, FALSE);
    return visible;
}

/* @implements 0x80068BF4 us spriteDrawFlat
   WHAT IT DOES: draws a sprite over the screen, turned by its own angles
   HOW: always faces the camera; on PAL it can be stretched to the TV's height
   WAITS: no
   entry: display list, matrices, vertices, the object, its sprite or NULL, flags; exit: the three
   moved on */
void spriteDrawFlat(Gfx **dlist, Mtx **mtx, Vertex **vertices, Object *obj, Sprite *sprite, s32 flags) {
    Vertex *vertex;
    f32 scale;
    s32 frame;
    s32 slot;
    MtxF turn;
    MtxF size;

    if (sprite == NULL) {
        testPrint("\nCam do 2D sprite called with NULL pointer!");
    } else {
        vertex = *vertices;
        vertex->x = obj->trans.x;
        vertex->y = obj->trans.y;
        vertex->z = obj->trans.z;
        vertex->r = 255;
        vertex->g = 255;
        vertex->b = 255;
        vertex->a = 255;
        gSPVertices((*dlist)++, PHYSICAL(*vertices), 1);
        (*vertices)++;
        frame = obj->animFrame;
        gMatrixDepth++;
        gCameraTrans.yaw = -obj->trans.yaw;
        gCameraTrans.pitch = -obj->trans.pitch;
        gCameraTrans.roll = gCameras[gActiveCamera].trans.roll + obj->trans.roll;
        gCameraTrans.x = 0.0f;
        gCameraTrans.y = 0.0f;
        gCameraTrans.z = 0.0f;
        if (gFlatSpriteAspect) {
            mtxScaling(&size, obj->trans.scale, obj->trans.scale, 1.0f);
            mtxFlatTurn(&turn, 0, 1.0f, gVideoAspect);
            mtxMultiply(&turn, &size, &gModelMatrix);
        } else {
            mtxScaling(&gModelMatrix, obj->trans.scale, obj->trans.scale, 1.0f);
        }
        mtxFromInverse(&turn, &gCameraTrans);
        mtxMultiply(&gModelMatrix, &turn, gMatrixStack[gMatrixDepth]);
        mtxToRsp(gMatrixStack[gMatrixDepth], *mtx);
        gMatrixStackFixed[gMatrixDepth] = *mtx;
        gSPMatrix((*dlist)++, PHYSICAL(*mtx), MTX_SLOT(2));
        (*mtx)++;
        gSPBillboard((*dlist)++, TRUE);
        if (!gSpriteFrameDirect) {
            frame = ((frame & 0xFF) * sprite->frameCount) >> 8;
        }
        spriteSetFlags(dlist, sprite->drawFlags | flags);
        if (frame >= sprite->frameCount) {
            testPrint("CamDo2DSprite FrameNo Overflow !!!\n");
            frame = sprite->frameCount - 1;
        }
        gSPDisplayList((*dlist)++, sprite->u.lists[frame]);
        if (--gMatrixDepth == 0) {
            frame = 0;
        } else {
            frame = 1;
        }
        gSPUseMatrix((*dlist)++, frame);
        gSPBillboard((*dlist)++, FALSE);
    }
}

/* the inner transform of matrixDrawPair as a matrix: roll, then pitch, then yaw */
#define INNER_XX (rollCos * yawCos + rollSin * (pitchSin * yawSin))
#define INNER_XY (rollSin * pitchCos)
#define INNER_XZ (-yawSin * rollCos + rollSin * (pitchSin * yawCos))
#define INNER_YX (-rollSin * yawCos + rollCos * (pitchSin * yawSin))
#define INNER_YY (rollCos * pitchCos)
#define INNER_YZ (-rollSin * -yawSin + rollCos * (pitchSin * yawCos))
#define INNER_ZX (pitchCos * yawSin)
#define INNER_ZY (-pitchSin)
#define INNER_ZZ (pitchCos * yawCos)

/* @implements 0x80068FA8 us matrixDrawPair
   WHAT IT DOES: loads the matrix of a thing fixed to another: its own turn inside the other's
   HOW: the product of both, worked out in one go; its height can be scaled apart
   WAITS: no
   entry: display list, matrices, the thing, what it is fixed to, height scale; exit: both moved on */
void matrixDrawPair(Gfx **dlist, Mtx **mtx, Transform *outer, Transform *inner, f32 scaleY) {
    f32 scale;
    f32 unused;
    f32 tiltCos;
    f32 tiltSin;
    f32 turnCos;
    f32 turnSin;
    f32 rollCos;
    f32 rollSin;
    f32 pitchCos;
    f32 pitchSin;
    f32 yawCos;
    f32 yawSin;
    f32 x;
    f32 y;
    f32 z;
    f32 innerX;
    f32 innerY;
    f32 innerZ;
    MtxF m;

    tiltCos = mathCosf(outer->pitch);
    tiltSin = mathSinf(outer->pitch);
    turnCos = mathCosf(outer->yaw);
    turnSin = mathSinf(outer->yaw);
    x = outer->x;
    y = outer->y;
    z = outer->z;
    rollCos = mathCosf(inner->roll);
    rollSin = mathSinf(inner->roll);
    pitchCos = mathCosf(inner->pitch);
    pitchSin = mathSinf(inner->pitch);
    yawCos = mathCosf(inner->yaw);
    yawSin = mathSinf(inner->yaw);
    innerX = inner->x;
    innerY = inner->y;
    innerZ = inner->z;
    scale = outer->scale;
    scaleY *= scale;
    m[0][0] = (INNER_XX * turnCos + -turnSin * INNER_ZX) * scale;
    m[0][1] = (INNER_XY * turnCos + -turnSin * INNER_ZY) * scale;
    m[0][2] = (INNER_XZ * turnCos + -turnSin * INNER_ZZ) * scale;
    m[0][3] = 0.0f;
    m[1][0] = (INNER_YX * tiltCos + tiltSin * (turnSin * INNER_XX + turnCos * INNER_ZX)) * scaleY;
    m[1][1] = (INNER_YY * tiltCos + tiltSin * (turnSin * INNER_XY + turnCos * INNER_ZY)) * scaleY;
    m[1][2] = (INNER_YZ * tiltCos + tiltSin * (turnSin * INNER_XZ + turnCos * INNER_ZZ)) * scaleY;
    m[1][3] = 0.0f;
    m[2][0] = (-tiltSin * INNER_YX + tiltCos * (turnSin * INNER_XX + turnCos * INNER_ZX)) * scale;
    m[2][1] = (-tiltSin * INNER_YY + tiltCos * (turnSin * INNER_XY + turnCos * INNER_ZY)) * scale;
    m[2][2] = (-tiltSin * INNER_YZ + tiltCos * (turnSin * INNER_XZ + turnCos * INNER_ZZ)) * scale;
    m[2][3] = 0.0f;
    m[3][0] = INNER_XX * x + y * INNER_YX + z * INNER_ZX + innerX;
    m[3][1] = INNER_XY * x + y * INNER_YY + z * INNER_ZY + innerY;
    m[3][2] = INNER_XZ * x + y * INNER_YZ + z * INNER_ZZ + innerZ;
    m[3][3] = 1.0f;
    mtxMultiply(&m, &gViewProjection, &gModelViewMatrix);
    mtxToRsp(&gModelViewMatrix, *mtx);
    gSPMatrix((*dlist)++, PHYSICAL(*mtx), MTX_SLOT(1));
    (*mtx)++;
}

/* @implements 0x80069484 us matrixPush
   WHAT IT DOES: puts a model's matrix on the stack and loads it
   HOW: also works out where the camera is as the model sees it, for the sprites on it
   WAITS: no
   entry: display list, matrices, the model's transform, height scale, height offset; exit: both
   moved on, the stack one deeper */
void matrixPush(Gfx **dlist, Mtx **mtx, Transform *trans, f32 scaleY, f32 offsetY) {
    f32 x;
    f32 y;
    f32 z;
    s32 index;
    f32 scale;

    mtxFromTransform(&gModelMatrix, trans);
    if (offsetY != 0.0f) {
        mtxMoveY(&gModelMatrix, offsetY);
    }
    if (scaleY != 1.0f) {
        mtxScaleY(&gModelMatrix, scaleY);
    }
    mtxMultiply(&gModelMatrix, gMatrixStack[gMatrixDepth], gMatrixStack[gMatrixDepth + 1]);
    mtxMultiply(gMatrixStack[gMatrixDepth + 1], &gViewProjection, &gModelViewMatrix);
    mtxToRsp(&gModelViewMatrix, *mtx);
    gMatrixDepth++;
    gMatrixStackFixed[gMatrixDepth] = *mtx;
    if (gMatrixDepth >= MATRIX_DEPTH) {
        testPrint("cameraPushModelMtx: model stack overflow!!\n");
    }
    gSPMatrix((*dlist)++, PHYSICAL(*mtx), MTX_SLOT(1));
    (*mtx)++;
    guMtxXFMF(gMatrixStack[gMatrixDepth], 0.0f, 0.0f, 0.0f, &x, &y, &z);
    index = gActiveCamera;
    if (gCutsceneCameraOn) {
        index += CAMERAS;
    }
    x = gCameras[index].trans.x - x;
    y = gCameras[index].trans.y - y;
    z = gCameras[index].trans.z - z;
    gCameraTrans.yaw = -trans->yaw;
    gCameraTrans.pitch = -trans->pitch;
    gCameraTrans.roll = -trans->roll;
    gCameraTrans.x = 0.0f;
    gCameraTrans.y = 0.0f;
    gCameraTrans.z = 0.0f;
    gCameraTrans.scale = 1.0f;
    mtxFromInverse(&gModelMatrix, &gCameraTrans);
    guMtxXFMF(&gModelMatrix, x, y, z, &x, &y, &z);
    scale = 1.0f / trans->scale;
    x *= scale;
    y *= scale;
    z *= scale;
    gCameraRelDepth++;
    gCameraRelX[gCameraRelDepth] = x;
    gCameraRelY[gCameraRelDepth] = y;
    gCameraRelZ[gCameraRelDepth] = z;
    if (gCameraRelDepth >= MATRIX_DEPTH) {
        testPrint("camPushModelMtx: bsp stack overflow!!\n");
    }
}

/* @implements 0x80069790 us matrixLoadHead
   WHAT IT DOES: loads the matrix of a racer's head, turned on the body matrixPush set up
   HOW: turns about the head's own point: there, turn and tilt, and back
   WAITS: no
   entry: display list, matrices, the model instance, the angle; exit: both moved on */
void matrixLoadHead(Gfx **dlist, Mtx **mtx, ModelInstance *instance, s16 angle) {
    f32 turnCos;
    f32 turnSin;
    f32 x;
    f32 y;
    f32 z;
    f32 tiltCos;
    f32 tiltSin;
    MtxF product;
    MtxF m;

    x = instance->headX;
    y = instance->headY;
    z = instance->headZ;
    tiltCos = mathCosf(instance->headTilt);
    tiltSin = mathSinf(instance->headTilt);
    turnCos = mathCosf(angle);
    turnSin = mathSinf(angle);
    m[0][0] = turnCos * tiltCos;
    m[0][1] = turnCos * tiltSin;
    m[0][2] = -turnSin;
    m[0][3] = 0.0f;
    m[1][0] = -tiltSin;
    m[1][1] = tiltCos;
    m[1][2] = 0.0f;
    m[1][3] = 0.0f;
    m[2][0] = turnSin * tiltCos;
    m[2][1] = turnSin * tiltSin;
    m[2][2] = turnCos;
    m[2][3] = 0.0f;
    m[3][0] = -x * (turnCos * tiltCos) + -y * -tiltSin + -z * (turnSin * tiltCos) + x;
    m[3][1] = -x * (turnCos * tiltSin) + -y * tiltCos + -z * (turnSin * tiltSin) + y;
    m[3][2] = -x * -turnSin + -z * turnCos + z;
    m[3][3] = 1.0f;
    mtxMultiply(&m, &gModelViewMatrix, &product);
    mtxToRsp(&product, *mtx);
    gSPMatrix((*dlist)++, PHYSICAL(*mtx), MTX_SLOT(2));
    (*mtx)++;
    gSPUseMatrix((*dlist)++, 1);
}

/* @implements 0x800699E4 us cameraGetRelative
   WHAT IT DOES: where the camera is as the last model sees it
   HOW: from the top of the stack
   WAITS: no
   entry: where to; exit: the place (unreached) */
void cameraGetRelative(f32 *x, f32 *y, f32 *z) {
    *x = gCameraRelX[gCameraRelDepth];
    *y = gCameraRelY[gCameraRelDepth];
    *z = gCameraRelZ[gCameraRelDepth];
}

/* @implements 0x80069A40 us matrixPop
   WHAT IT DOES: takes the last model's matrix off the stack
   HOW: loads the one below again, or goes back to the view's slot
   WAITS: no
   entry: display list; exit: moved on */
void matrixPop(Gfx **dlist) {
    gCameraRelDepth--;
    gMatrixDepth--;
    if (gMatrixDepth > 0) {
        gSPMatrix((*dlist)++, PHYSICAL(gMatrixStackFixed[gMatrixDepth]), MTX_SLOT(1));
    } else {
        gSPUseMatrix((*dlist)++, 0);
    }
    if (gMatrixDepth < 0) {
        testPrint("camPopModelMtx: model stack negative overflow!!\n");
    }
    if (gCameraRelDepth < 0) {
        testPrint("camPopModelMtx: bsp stack negative overflow!!\n");
    }
}

/* @implements 0x80069ACC us cameraMove
   WHAT IT DOES: moves the active camera
   HOW: along the world's axes, then finds its level block
   WAITS: no
   entry: how far; exit: the camera (unreached) */
void cameraMove(f32 x, f32 y, f32 z) {
    gCameras[gActiveCamera].trans.x += x;
    gCameras[gActiveCamera].trans.y += y;
    gCameras[gActiveCamera].trans.z += z;
    gCameras[gActiveCamera].cell = blockAt(gCameras[gActiveCamera].trans.x, gCameras[gActiveCamera].trans.y, gCameras[gActiveCamera].trans.z);
}

/* @implements 0x80069B70 us cameraMoveAhead
   WHAT IT DOES: moves the active camera along its own axes
   HOW: by its yaw; the height is not used
   WAITS: no
   entry: sideways, up (not used), ahead; exit: the camera (unreached) */
void cameraMoveAhead(f32 x, f32 y, f32 z) {
    gCameras[gActiveCamera].trans.x -= x * mathCosf(gCameras[gActiveCamera].trans.yaw);
    gCameras[gActiveCamera].trans.z -= x * mathSinf(gCameras[gActiveCamera].trans.yaw);
    gCameras[gActiveCamera].trans.x -= z * mathSinf(gCameras[gActiveCamera].trans.yaw);
    gCameras[gActiveCamera].trans.z += z * mathCosf(gCameras[gActiveCamera].trans.yaw);
    gCameras[gActiveCamera].cell = blockAt(gCameras[gActiveCamera].trans.x, gCameras[gActiveCamera].trans.y, gCameras[gActiveCamera].trans.z);
}

/* @implements 0x80069CB4 us cameraTurn
   WHAT IT DOES: turns the active camera
   HOW: adds to its angles
   WAITS: no
   entry: yaw, pitch, roll; exit: the camera (unreached) */
void cameraTurn(s32 yaw, s32 pitch, s32 roll) {
    gCameras[gActiveCamera].trans.yaw += yaw;
    gCameras[gActiveCamera].trans.pitch += pitch;
    gCameras[gActiveCamera].trans.roll += roll;
}

/* @implements 0x80069CFC us cameraGetPlayer
   WHAT IT DOES: the active player's camera, also during a cutscene
   HOW: its address
   WAITS: no
   entry: nothing; exit: the camera */
Camera *cameraGetPlayer(void) {
    return &gCameras[gActiveCamera];
}

/* @implements 0x80069D20 us cameraGet
   WHAT IT DOES: the camera in use
   HOW: the cutscene's one while those are on
   WAITS: no
   entry: nothing; exit: the camera */
Camera *cameraGet(void) {
    if (gCutsceneCameraOn) {
        return &gCameras[gActiveCamera + CAMERAS];
    }
    return &gCameras[gActiveCamera];
}

/* @implements 0x80069D7C us cameraGetAll
   WHAT IT DOES: the four cameras in use
   HOW: the cutscene's while those are on
   WAITS: no
   entry: nothing; exit: the first of them */
Camera *cameraGetAll(void) {
    if (gCutsceneCameraOn) {
        return &gCameras[CAMERAS];
    }
    return gCameras;
}

/* @implements 0x80069DA4 us cameraGetMatrix
   WHAT IT DOES: the camera's own matrix, the view's inverse
   HOW: its address
   WAITS: no
   entry: nothing; exit: the matrix */
MtxF *cameraGetMatrix(void) {
    return &gCameraMatrix;
}

/* @implements 0x80069DB0 us cameraGetPerspective
   WHAT IT DOES: the perspective as the RSP reads it
   HOW: its address
   WAITS: no
   entry: nothing; exit: the matrix */
Mtx *cameraGetPerspective(void) {
    return &gPerspectiveFixed;
}

/* @implements 0x80069DBC us cameraGetViewMatrix
   WHAT IT DOES: the view matrix
   HOW: its address
   WAITS: no
   entry: nothing; exit: the matrix */
MtxF *cameraGetViewMatrix(void) {
    return &gViewMatrix;
}

/* @implements 0x80069DC8 us cameraDepthOf
   WHAT IT DOES: how far before the camera a point is
   HOW: its z in the view
   WAITS: no
   entry: the point; exit: the depth, negative ahead */
f32 cameraDepthOf(f32 x, f32 y, f32 z) {
    f32 viewX;
    f32 viewY;
    f32 viewZ;

    guMtxXFMF(&gViewMatrix, x, y, z, &viewX, &viewY, &viewZ);
    return viewZ;
}

/* @implements 0x80069E14 us cameraShakeNear
   WHAT IT DOES: shakes the cameras near a point
   HOW: the closer the stronger, nothing at the radius
   WAITS: no
   entry: the point, the radius, the strength; exit: the cameras */
void cameraShakeNear(f32 x, f32 y, f32 z, f32 radius, f32 strength) {
    f32 dx;
    f32 dy;
    f32 dz;
    f32 distance;
    s32 i;

    for (i = 0; i <= gViewLayout; i++) {
        dx = x - gCameras[i].trans.x;
        dy = y - gCameras[i].trans.y;
        dz = z - gCameras[i].trans.z;
        distance = sqrtf(dx * dx + dy * dy + dz * dz);
        if (distance < radius) {
            gCameras[i].shake = ((radius - distance) * strength) / radius;
        }
    }
}

/* @implements 0x80069F28 us cameraShakeAll
   WHAT IT DOES: sets how strongly every camera shakes
   HOW: one for each view
   WAITS: no
   entry: the strength; exit: the cameras */
void cameraShakeAll(f32 strength) {
    s32 i;

    for (i = 0; i <= gViewLayout; i++) {
        gCameras[i].shake = strength;
    }
}

/* @implements 0x80069F64 us matrixPrintFixed
   WHAT IT DOES: prints a matrix the RSP reads
   HOW: whole part and fraction in hexadecimal
   WAITS: no
   entry: the matrix; exit: nothing (unreached) */
void matrixPrintFixed(Mtx *matrix) {
    s32 i;
    s32 j;
    s16 *mtx;

    mtx = (s16 *) matrix;
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            debugPrintf("%x.", mtx[i * 4 + j]);
            debugPrintf("%x  ", mtx[i * 4 + j + 16] & 0xFFFF);
        }
        debugPrintf("\n");
    }
    debugPrintf("\n");
}

/* @implements 0x8006A03C us matrixPrint
   WHAT IT DOES: prints a matrix of floats
   HOW: row by row
   WAITS: no
   entry: the matrix; exit: nothing (unreached) */
void matrixPrint(f32 *mtx) {
    s32 i;
    s32 j;

    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            debugPrintf("%f  ", mtx[i * 4 + j]);
        }
        debugPrintf("\n");
    }
    debugPrintf("\n");
}

/* @implements 0x8006A100 us joypadGetQueue
   WHAT IT DOES: the message queue the joypads answer on
   HOW: its address
   WAITS: no
   entry: nothing; exit: the queue */
OSMesgQueue *joypadGetQueue(void) {
    return &gJoypadQueue;
}
