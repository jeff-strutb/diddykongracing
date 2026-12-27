/* camera.c: the cameras, the views the screen is cut into, and the matrices everything is drawn
 * with. Four cameras follow the players and four more run the cutscenes. A view (Screen) is a
 * rectangle of the screen; while its on bit is set it takes the place of the usual cut into one,
 * two or four parts. Matrices are kept in a small stack: slot 0 the view, the others models.
 *
 * Places on the screen are counted in a picture of 320 by 240, which lies in the window's middle.
 * A view of the world is stretched from the picture's middle until it fills the window, and its
 * perspective widened by as much, so it shows more and nothing in it is pulled out of shape. The
 * angle up and down is the game's in a window of 4:3 or wider, the one across in a narrower one.
 */
#include "game.h"
#include "testprint.h"
#include "netrace.h"

#define CAMERAS 4
#define SCREENS 4
#define MATRIX_DEPTH 8
#define CAMERA_FOV 60.0f
#define CAMERA_ASPECT 1.3333334f
#define CAMERA_NEAR 10.0f
#define CAMERA_FAR 15000.0f
#define DEGREE 182                      /* 0x10000 / 360 */
#define HALF_DEGREE 0.00872664626f      /* in radians */
#define KEEP 0x8000                     /* screenSetViewport: leave this one to the view's box */

#define PICTURE_WIDTH 320
#define PICTURE_HEIGHT 240
#define MIDDLE_X 160.0f
#define MIDDLE_Y 120.0f

#define SCREEN_ON 1
#define SCREEN_TURN_ON 2                /* on from the next frame */
#define SCREEN_TURN_OFF 4
#define SCREEN_HAS_X 8
#define SCREEN_HAS_Y 0x10
#define SCREEN_HAS_WIDTH 0x20
#define SCREEN_HAS_HEIGHT 0x40

#define LAYOUT_ONE 0
#define LAYOUT_TWO_ROWS 1
#define LAYOUT_THREE_AND_TRACK 2        /* the players' in three of four parts, the camera beside the track; 3: four */

#define SPRITE_FACE_CAMERA 1
#define SPRITE_NO_COLOUR 0x100
#define CHEAT_MIRROR 4

#define VIEWPORTS 256                   /* set in one tick, at most */
#define VIEW_DRAWS 4                    /* cameras one part of the screen is drawn with in a tick */
#define LEAP 120.0f                     /* no camera goes as far in a tick, unless it jumps */
#define LEAP_COSINE 0.8f                /* nor turns by as much */

#define LEVEL_FLAG 34                   /* the checkered flag behind the trophy races' screens */
#define FLAG_WIDE 1.36f                 /* as many pictures of 4:3 it covers, across and down */
#define FLAG_TALL 1.2f

typedef struct Screen {
    s32 x1;                     /* its box */
    s32 y1;
    s32 x2;
    s32 y2;
    s32 x;                      /* the viewport's own middle and size, when set */
    s32 y;
    s32 width;
    s32 height;
    s32 flags;
    f32 middleX;                /* the viewport as worked out by screensUpdate */
    f32 middleY;
    f32 halfWidth;
    f32 halfHeight;
} Screen;

/* a part of the screen as it is drawn, in the picture's numbers before it is stretched */
typedef struct Pane {
    f32 left;                   /* what is drawn of it */
    f32 top;
    f32 right;
    f32 bottom;
    f32 middleX;                /* where the camera looks, and how far the viewport goes from there */
    f32 middleY;
    f32 halfWidth;
    f32 halfHeight;
    f32 stretchX;               /* about the picture's middle */
    f32 stretchY;
    s32 whole;                  /* stretched as far as the window goes: the drawer does it, exactly */
} Pane;

/* how a camera stood when a part of the screen was last drawn with it: tells a jump */
typedef struct ViewPast {
    s32 tick;
    s32 camera;
    s32 layout;
    Vec3f place;
    Vec3f ahead;
    f32 step;                   /* how far it went in that tick */
    s32 cut;
} ViewPast;

extern Camera gCameras[CAMERAS * 2];
extern s32 gViewLayout;
extern s32 gActiveCamera;
extern s32 gViewCount;
extern Transform gCameraTrans;          /* passed to the matrix makers */
extern s32 gMatrixSlot;
extern s32 gSpriteFrameDirect;          /* 1: a sprite's frame is its number, not a part of 256 */
extern f32 gCameraFov;
extern s8 gCutsceneCameraOn;
extern s32 gCameraShakeOn;
extern s32 gMatrixDepth;
extern s32 gCameraRelDepth;
extern f32 gCameraRelX[MATRIX_DEPTH];   /* the camera, seen from each model of the stack */
extern f32 gCameraRelY[MATRIX_DEPTH];
extern f32 gCameraRelZ[MATRIX_DEPTH];
extern Mtx *gMatrixStackFixed[MATRIX_DEPTH];    /* each as it was put into the display list */
extern MtxF gMatrixStackData[MATRIX_DEPTH];
extern MtxF gPerspective;
extern MtxF gViewProjection;
extern MtxF gViewMatrix;
extern MtxF gCameraMatrix;              /* the view's inverse */
extern MtxF gModelMatrix;
extern MtxF gModelViewMatrix;
extern Vertex gSpriteVertex[1];
extern Vp gViewports[20];               /* the first is what a new one starts as */
extern MtxF gFlatMatrix;
extern u8 gCameraZooms[CAMERAS];

#define WHOLE_SCREEN { 0, 0, PICTURE_WIDTH, PICTURE_HEIGHT, PICTURE_WIDTH / 2, PICTURE_HEIGHT / 2, \
                       PICTURE_WIDTH, PICTURE_HEIGHT, 0, MIDDLE_X, MIDDLE_Y, MIDDLE_X, MIDDLE_Y }
static Screen sScreens[SCREENS] = { WHOLE_SCREEN, WHOLE_SCREEN, WHOLE_SCREEN, WHOLE_SCREEN };
static f32 sStretchX = 1.0f;            /* of what is being drawn: 1 for flat drawing */
static f32 sStretchY = 1.0f;
/* what has been drawn stays drawn when a network race goes back (netrace.h) */
OUTSIDE_RACE static Vp sViewports[VIEWPORTS] = { 0 };   /* the display list's own until the tick's end */
OUTSIDE_RACE static s32 sViewportCount = 0;
OUTSIDE_RACE static s32 sTick = 2;      /* 0: a view that was never drawn */
OUTSIDE_RACE static u8 sCutMarks[CAMERAS * 2] = { 0 };  /* 1: this camera jumps; 2: and that has been drawn */
OUTSIDE_RACE static ViewPast sPasts[CAMERAS][VIEW_DRAWS] = { 0 };
OUTSIDE_RACE static s32 sPastCounts[CAMERAS] = { 0 };   /* how many of them were drawn this tick */
OUTSIDE_RACE static s32 sPastTicks[CAMERAS] = { 0 };
OUTSIDE_RACE static s32 sCutOn = 0;     /* the display list is told not to blend */

/* perspectiveMake: the perspective of an angle
   What is shown grows with the stretch of the view, so that a thing keeps its size and shape
   Entry: where to, degrees, how much wider and taller than the picture; exit: the matrix */
static void perspectiveMake(MtxF m, f32 fov, f32 stretchX, f32 stretchY) {
    f32 cotangent;

    cotangent = cosf(fov * HALF_DEGREE) / sinf(fov * HALF_DEGREE);
    memset(m, 0, sizeof(MtxF));
    m[0][0] = cotangent / CAMERA_ASPECT / stretchX;
    m[1][1] = cotangent / stretchY;
    m[2][2] = (CAMERA_NEAR + CAMERA_FAR) / (CAMERA_NEAR - CAMERA_FAR);
    m[2][3] = -1.0f;
    m[3][2] = 2.0f * CAMERA_NEAR * CAMERA_FAR / (CAMERA_NEAR - CAMERA_FAR);
}

/* cameraInit: sets all eight cameras to their start and makes the perspective matrix
   Entry: nothing; exit: the cameras, the matrix stack, the perspective. What is drawn next is not
   blended with what was drawn before */
void cameraInit(void) {
    s32 i;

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
    gCameraFov = CAMERA_FOV;
    perspectiveMake(gPerspective, gCameraFov, sStretchX, sStretchY);
    cameraMarkCut(-1);
}

/* cameraSetZoom: sets how far a player's camera stays behind
   Kept beside the cameras too, so that it outlives a level
   Entry: camera 0 to 3, the zoom; exit: gCameraZooms and the camera */
void cameraSetZoom(s32 camera, s32 zoom) {
    if (camera >= 0 && camera < CAMERAS) {
        gCameraZooms[camera] = zoom;
        gCameras[camera].zoom = zoom;
    }
}

/* cameraShakeOn: lets cameras shake
   Entry: nothing; exit: gCameraShakeOn */
void cameraShakeOn(void) {
    gCameraShakeOn = TRUE;
}

/* cameraShakeOff: stops cameras from shaking
   Entry: nothing; exit: gCameraShakeOn */
void cameraShakeOff(void) {
    gCameraShakeOn = FALSE;
}

/* cameraGetFov: the angle the cameras see up and down in a 4:3 picture
   Entry: nothing; exit: degrees */
f32 cameraGetFov(void) {
    return gCameraFov;
}

/* cameraSetFov: sets the angle the cameras see
   Only one between 0 and 90 is taken. The next view drawn has it
   Entry: degrees; exit: gCameraFov, the perspective */
void cameraSetFov(f32 fov) {
    if (fov > 0.0f && fov < 90.0f && fov != gCameraFov) {
        gCameraFov = fov;
        perspectiveMake(gPerspective, gCameraFov, sStretchX, sStretchY);
    }
}

/* cameraGetModelView: the last model's matrix, with the view and the perspective in it
   Entry: nothing; exit: the matrix */
MtxF *cameraGetModelView(void) {
    return &gModelViewMatrix;
}

/* cameraGetLayout: how the screen is cut
   Entry: nothing; exit: 0 one view, 1 two rows, 2 three views, 3 four */
s32 cameraGetLayout(void) {
    return gViewLayout;
}

/* cameraGetActive: which camera is in use
   Entry: nothing; exit: its number */
s32 cameraGetActive(void) {
    return gActiveCamera;
}

/* cameraDrawStill: sets up one view with a camera that stands at the origin
   Puts the camera there, draws the view, puts the camera back
   Entry: display list, matrices; exit: both moved on */
void cameraDrawStill(Gfx **dlist, Mtx **mtx) {
    Camera *camera;
    Transform trans;
    s16 tilt;

    cameraSetLayout(LAYOUT_ONE);
    cameraSetActive(0);
    camera = cameraGet();
    trans = camera->trans;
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
    camera->trans = trans;
}

/* cameraInUse: the number of the camera a part of the screen is seen with
   Entry: the part's own camera; exit: that, or the cutscene's while those are on */
static s32 cameraInUse(s32 camera) {
    return gCutsceneCameraOn ? camera + CAMERAS : camera;
}

/* cameraDistance: how far a point is from the camera in use
   Entry: the point; exit: the distance */
f32 cameraDistance(f32 x, f32 y, f32 z) {
    s32 index;
    f32 dz;
    f32 dx;
    f32 dy;

    index = cameraInUse(gActiveCamera);
    dz = z - gCameras[index].trans.z;
    dx = x - gCameras[index].trans.x;
    dy = y - gCameras[index].trans.y;
    return sqrtf(dz * dz + (dx * dx + dy * dy));
}

/* cameraNearest: how far a point is from the nearest camera of those that show a part of the screen
   For what is made once in a tick and drawn in every view. The camera beside the track counts too
   Entry: the point; exit: the distance */
f32 cameraNearest(f32 x, f32 y, f32 z) {
    s32 saved;
    s32 views;
    s32 i;
    f32 distance;
    f32 nearest;

    if (gViewLayout == LAYOUT_ONE) {
        return cameraDistance(x, y, z);
    }
    saved = gActiveCamera;
    views = gViewLayout == LAYOUT_THREE_AND_TRACK ? CAMERAS : gViewLayout + 1;
    nearest = CAMERA_FAR;
    for (i = 0; i < views; i++) {
        gActiveCamera = i;
        distance = cameraDistance(x, y, z);
        nearest = MIN(nearest, distance);
    }
    gActiveCamera = saved;
    return nearest;
}

/* cameraPlace: puts the active camera at a place, at rest
   The zoom comes from what was chosen before; the cutscenes' cameras have none
   Entry: place, angles in degrees; exit: the camera */
void cameraPlace(s32 x, s32 y, s32 z, s32 roll, s32 pitch, s32 yaw) {
    Camera *camera;

    camera = &gCameras[gActiveCamera];
    camera->trans.roll = roll * DEGREE;
    camera->trans.x = x;
    camera->trans.y = y;
    camera->trans.z = z;
    camera->trans.pitch = pitch * DEGREE;
    camera->pitch = 0;
    camera->glideX = 0.0f;
    camera->glideY = 0.0f;
    camera->glideZ = 0.0f;
    camera->shake = 0.0f;
    camera->distance = 160.0f;
    camera->trans.yaw = yaw * DEGREE;
    camera->zoom = gActiveCamera < CAMERAS ? gCameraZooms[gActiveCamera] : 0;
    cameraMarkCut(gActiveCamera);
}

/* cameraPlaceCutscene: puts a cutscene camera at a place and changes to the cutscene cameras
   Finds the level block it is in. It is called every tick a cutscene runs: a jump from one place to
   another shows when the view is drawn
   Entry: camera, place, angles; exit: the camera, gCutsceneCameraOn */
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

/* cameraInCutscene: whether the cutscene cameras are in use
   Entry: nothing; exit: 1 or 0 */
s8 cameraInCutscene(void) {
    return gCutsceneCameraOn;
}

/* cameraEndCutscene: goes back to the players' cameras
   Entry: nothing; exit: gCutsceneCameraOn */
void cameraEndCutscene(void) {
    gCutsceneCameraOn = FALSE;
}

/* cameraSetLayout: sets how the screen is cut
   Anything but 0 to 3 is taken as 0; the active camera goes back to 0 when it has no view
   Entry: the layout; exit: how many views it has */
s32 cameraSetLayout(s32 layout) {
    if (layout >= 0 && layout < 4) {
        gViewLayout = layout;
    } else {
        testPrint("Camera Error: Illegal mode!\n");
        gViewLayout = LAYOUT_ONE;
    }
    gViewCount = gViewLayout + 1;
    if (gActiveCamera >= gViewCount) {
        gActiveCamera = 0;
    }
    return gViewCount;
}

/* cameraSetActive: sets which camera is in use
   Anything but 0 to 3 is taken as 0
   Entry: its number; exit: gActiveCamera */
void cameraSetActive(s32 camera) {
    if (camera >= 0 && camera < CAMERAS) {
        gActiveCamera = camera;
    } else {
        testPrint("Camera Error: Illegal player no!\n");
        gActiveCamera = 0;
    }
}

/* cameraMarkCut: says that a camera jumps, so that the tick it is drawn in next is not blended with
   the one before. To be called whenever a camera is put somewhere without going there; far jumps,
   another layout and the change to a cutscene's camera and back are noticed without it
   Entry: 0 to 3 a player's camera, 4 to 7 a cutscene's, -1 all; exit: the mark */
void cameraMarkCut(s32 camera) {
    if (netRaceIsTicking()) {           /* only the player's here is drawn, and as the first one's */
        if (camera >= 0) {
            if ((camera & (CAMERAS - 1)) != netRaceLocal()) {
                return;
            }
            camera &= ~(CAMERAS - 1);
        }
        if (!netRaceTells(TELLS_CUT, camera)) {
            return;
        }
    }
    if (camera < 0) {
        memset(sCutMarks, 1, sizeof(sCutMarks));
    } else if (camera < CAMERAS * 2) {
        sCutMarks[camera] = 1;
    }
}

/* viewJumps: whether the camera in use jumped since its part of the screen was last drawn
   A part can be drawn with several cameras in a tick (a level, then a menu over it): each is compared
   with the one that came at the same place in the tick before. The same camera drawn again gets the
   same answer
   Entry: the part, its camera; exit: 1 or 0, sPasts */
static s32 viewJumps(s32 part, s32 index) {
    const Camera *camera;
    ViewPast *past;
    Vec3f ahead;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 step;
    f32 flat;
    s16 pitch;
    s32 i;

    camera = &gCameras[index];
    pitch = camera->trans.pitch + camera->pitch;
    flat = mathCosf(pitch);
    ahead.x = mathSinf(camera->trans.yaw) * flat;
    ahead.y = mathSinf(pitch);
    ahead.z = mathCosf(camera->trans.yaw) * flat;
    if (sPastTicks[part] != sTick) {
        sPastTicks[part] = sTick;
        sPastCounts[part] = 0;
    }
    for (i = 0; i < sPastCounts[part]; i++) {
        past = &sPasts[part][i];
        if (past->camera == index && past->layout == gViewLayout && past->place.x == camera->trans.x &&
            past->place.y == camera->trans.y && past->place.z == camera->trans.z && past->ahead.x == ahead.x &&
            past->ahead.y == ahead.y && past->ahead.z == ahead.z) {
            return past->cut;
        }
    }
    if (sPastCounts[part] == VIEW_DRAWS) {
        return FALSE;
    }
    past = &sPasts[part][sPastCounts[part]++];
    dx = camera->trans.x - past->place.x;
    dy = camera->trans.y - past->place.y;
    dz = camera->trans.z - past->place.z;
    step = sqrtf(dx * dx + dy * dy + dz * dz);
    past->cut = sCutMarks[index] || past->tick != sTick - 1 || past->camera != index || past->layout != gViewLayout ||
                (step > LEAP && step > past->step * 4.0f) ||
                ahead.x * past->ahead.x + ahead.y * past->ahead.y + ahead.z * past->ahead.z < LEAP_COSINE;
    if (sCutMarks[index]) {
        sCutMarks[index] = 2;
    }
    past->tick = sTick;
    past->camera = index;
    past->layout = gViewLayout;
    past->place.x = camera->trans.x;
    past->place.y = camera->trans.y;
    past->place.z = camera->trans.z;
    past->ahead = ahead;
    past->step = past->cut ? 0.0f : step;
    return past->cut;
}

/* cutSet: tells the display list whether what follows is blended with the tick before
   Entry: display list, 1 for not; exit: moved on, when that changes */
static void cutSet(Gfx **dlist, s32 on) {
    if (on != sCutOn) {
        sCutOn = on;
        gxCut((*dlist)++, on);
    }
}

/* screensUpdate: once a tick, turns views on or off as asked and works out their viewports
   It comes when the tick's display list is finished
   Entry: sScreens; exit: their viewports */
void screensUpdate(void) {
    Screen *screen;
    s32 i;

    for (i = 0; i < SCREENS; i++) {
        screen = &sScreens[i];
        if (screen->flags & SCREEN_TURN_OFF) {
            screen->flags &= ~SCREEN_ON;
        } else if (screen->flags & SCREEN_TURN_ON) {
            screen->flags |= SCREEN_ON;
        }
        screen->flags &= ~(SCREEN_TURN_ON | SCREEN_TURN_OFF);
        if (screen->flags & SCREEN_ON) {
            screen->middleX = (screen->flags & SCREEN_HAS_X) ? screen->x : (screen->x2 + screen->x1 + 1) * 0.5f;
            screen->middleY = (screen->flags & SCREEN_HAS_Y) ? screen->y : (screen->y2 + screen->y1 + 1) * 0.5f;
            screen->halfWidth = ((screen->flags & SCREEN_HAS_WIDTH) ? screen->width : screen->x2 - screen->x1 + 1) * 0.5f;
            screen->halfHeight = ((screen->flags & SCREEN_HAS_HEIGHT) ? screen->height : screen->y2 - screen->y1 + 1) * 0.5f;
        }
    }
    sTick++;
    sViewportCount = 0;
    sCutOn = FALSE;
    for (i = 0; i < CAMERAS * 2; i++) {
        if (sCutMarks[i] == 2) {
            sCutMarks[i] = 0;
        }
    }
}

/* screenTurnOn: turns a view on, now or from the next frame
   Entry: the view, 1 for now; exit: its flags */
void screenTurnOn(s32 screen, s32 now) {
    if (now) {
        sScreens[screen].flags |= SCREEN_ON;
    } else {
        sScreens[screen].flags |= SCREEN_TURN_ON;
    }
    sScreens[screen].flags &= ~SCREEN_TURN_OFF;
}

/* screenTurnOff: turns a view off, now or from the next frame
   Entry: the view, 1 for now; exit: its flags */
void screenTurnOff(s32 screen, s32 now) {
    if (now) {
        sScreens[screen].flags &= ~SCREEN_ON;
    } else {
        sScreens[screen].flags |= SCREEN_TURN_OFF;
    }
    sScreens[screen].flags &= ~SCREEN_TURN_ON;
}

/* screenIsOn: whether a view is on
   Entry: the view; exit: 1 or 0 */
s32 screenIsOn(s32 screen) {
    return sScreens[screen].flags & SCREEN_ON;
}

/* screenSetBox: sets a view's box, in the picture's numbers
   Entry: the view, two corners in any order; exit: the box */
void screenSetBox(s32 screen, s32 x1, s32 y1, s32 x2, s32 y2) {
    sScreens[screen].x1 = MIN(x1, x2);
    sScreens[screen].y1 = MIN(y1, y2);
    sScreens[screen].x2 = MAX(x1, x2);
    sScreens[screen].y2 = MAX(y1, y2);
}

/* screenSetWhole: a view that fills the window, whatever its shape
   The console showed the makers' names and the credits between two black bars, 40 lines above and 44 below
   Entry: the view; exit: its box */
void screenSetWhole(s32 screen) {
    screenSetBox(screen, 0, 0, PICTURE_WIDTH, PICTURE_HEIGHT);
}

/* screenSetViewport: gives a view a middle and a size of its own; 0x8000 leaves one to the box
   Entry: the view, middle, size; exit: the view */
void screenSetViewport(s32 screen, s32 x, s32 y, s32 width, s32 height) {
    sScreens[screen].flags &= ~(SCREEN_HAS_X | SCREEN_HAS_Y | SCREEN_HAS_WIDTH | SCREEN_HAS_HEIGHT);
    if (x != KEEP) {
        sScreens[screen].x = x;
        sScreens[screen].flags |= SCREEN_HAS_X;
    }
    if (y != KEEP) {
        sScreens[screen].y = y;
        sScreens[screen].flags |= SCREEN_HAS_Y;
    }
    if (width != KEEP) {
        sScreens[screen].width = width;
        sScreens[screen].flags |= SCREEN_HAS_WIDTH;
    }
    if (height != KEEP) {
        sScreens[screen].height = height;
        sScreens[screen].flags |= SCREEN_HAS_HEIGHT;
    }
}

/* screenGetStretch: how much wider and taller than its box a view is drawn, about the picture's middle
   One as wide as the picture fills the window. One of half that width, a window in a menu, keeps its
   place and shape; one that grows from the one to the other goes evenly between them. What a menu
   draws around such a view goes by this, or by screenGetBox, which has it in it
   Entry: the view, where to; exit: 1 or more each */
void screenGetStretch(s32 screen, f32 *x, f32 *y) {
    f32 part;
    f32 wide;
    f32 tall;

    MachineView(&wide, &tall);
    part = (sScreens[screen].x2 - sScreens[screen].x1 - PICTURE_WIDTH / 2) / (f32) (PICTURE_WIDTH / 2);
    if (part >= 1.0f) {
        *x = wide;
        *y = tall;
        return;
    }
    part = MAX(part, 0.0f);
    *x = 1.0f + (wide - 1.0f) * part;
    *y = 1.0f + (tall - 1.0f) * part;
}

/* paneFromScreen: a view that is on, as a part of the screen
   Its box is cut to the window, not to the picture. An edge at the picture's is at the window's
   Entry: where to, the view; exit: 0 when none of it can be seen, else 1 */
static s32 paneFromScreen(Pane *pane, s32 index) {
    const Screen *screen;
    f32 wide;
    f32 tall;
    f32 outX;
    f32 outY;

    screen = &sScreens[index];
    MachineView(&wide, &tall);
    screenGetStretch(index, &pane->stretchX, &pane->stretchY);
    pane->whole = pane->stretchX == wide && pane->stretchY == tall;
    outX = MIDDLE_X * wide / pane->stretchX;
    outY = MIDDLE_Y * tall / pane->stretchY;
    pane->left = MAX((f32) screen->x1, MIDDLE_X - outX);
    pane->top = MAX((f32) screen->y1, MIDDLE_Y - outY);
    pane->right = MIN((f32) (screen->x2 == PICTURE_WIDTH - 1 ? PICTURE_WIDTH : screen->x2), MIDDLE_X + outX);
    pane->bottom = MIN((f32) (screen->y2 == PICTURE_HEIGHT - 1 ? PICTURE_HEIGHT : screen->y2), MIDDLE_Y + outY);
    pane->middleX = screen->middleX;
    pane->middleY = screen->middleY;
    pane->halfWidth = screen->halfWidth;
    pane->halfHeight = screen->halfHeight;
    if (pane->left >= pane->right || pane->top >= pane->bottom) {
        pane->left = pane->right = MIDDLE_X;
        pane->top = pane->bottom = MIDDLE_Y;
        return FALSE;
    }
    return TRUE;
}

/* paneFromLayout: a part of the screen by the layout
   Two rows are each a whole picture of which the middle half is seen; three players get the four
   parts. The parts end a line before the picture's half and begin a line after it, at the bars between.
   A bar keeps its width where the parts are stretched, so they come nearer to the half by as much
   Entry: where to, whose part; exit: the part */
static void paneFromLayout(Pane *pane, s32 camera) {
    f32 barX;
    f32 barY;

    MachineView(&pane->stretchX, &pane->stretchY);
    /* (in quarters, as a scissor counts, rather under the bar than beside it) */
    barX = floorf((PICTURE_WIDTH >> 8) * 4 / pane->stretchX) / 4;
    barY = floorf((PICTURE_HEIGHT >> 7) * 4 / pane->stretchY) / 4;
    pane->whole = TRUE;
    pane->left = 0.0f;
    pane->top = 0.0f;
    pane->right = PICTURE_WIDTH;
    pane->bottom = PICTURE_HEIGHT;
    pane->middleX = MIDDLE_X;
    pane->middleY = MIDDLE_Y;
    pane->halfWidth = MIDDLE_X;
    pane->halfHeight = MIDDLE_Y;
    if (gViewLayout == LAYOUT_ONE) {
        return;
    }
    if (gViewLayout == LAYOUT_TWO_ROWS) {
        if (camera == 0) {
            pane->middleY = PICTURE_HEIGHT / 4;
            pane->bottom = PICTURE_HEIGHT / 2 - barY;
        } else {
            pane->middleY = PICTURE_HEIGHT / 2 + PICTURE_HEIGHT / 4;
            pane->top = PICTURE_HEIGHT / 2 + barY;
        }
        return;
    }
    pane->halfWidth = PICTURE_WIDTH / 4;
    pane->halfHeight = PICTURE_HEIGHT / 4;
    if (camera & 1) {
        pane->middleX = PICTURE_WIDTH / 2 + PICTURE_WIDTH / 4;
        pane->left = PICTURE_WIDTH / 2 + barX;
    } else {
        pane->middleX = PICTURE_WIDTH / 4;
        pane->right = PICTURE_WIDTH / 2 - barX;
    }
    if (camera & 2) {
        pane->middleY = PICTURE_HEIGHT / 2 + PICTURE_HEIGHT / 4;
        pane->top = PICTURE_HEIGHT / 2 + barY;
    } else {
        pane->middleY = PICTURE_HEIGHT / 4;
        pane->bottom = PICTURE_HEIGHT / 2 - barY;
    }
}

/* paneNow: the active camera's part of the screen
   With two adventurers and one view, the second's camera stands in the first one's place
   Entry: where to; exit: the part */
static void paneNow(Pane *pane) {
    s32 screen;

    screen = gActiveCamera;
    if (gViewLayout == LAYOUT_ONE && sharedTurnShowsSecond()) {
        screen = 0;
    }
    if (sScreens[screen].flags & SCREEN_ON) {
        paneFromScreen(pane, screen);
    } else {
        paneFromLayout(pane, gActiveCamera);
    }
}

/* across, down: a place of a part, stretched, in the picture's numbers */
static f32 across(const Pane *pane, f32 x) {
    return MIDDLE_X + (x - MIDDLE_X) * pane->stretchX;
}

static f32 down(const Pane *pane, f32 y) {
    return MIDDLE_Y + (y - MIDDLE_Y) * pane->stretchY;
}

/* paneScissor: lets nothing be drawn outside a part of the screen
   Entry: display list, the part; exit: moved on */
static void paneScissor(Gfx **dlist, const Pane *pane) {
    if (pane->whole) {
        gxScissorWide((*dlist)++, pane->left, pane->top, pane->right, pane->bottom);
    } else {
        gDPSetScissor((*dlist)++, G_SC_NON_INTERLACE, across(pane, pane->left), down(pane, pane->top),
                      across(pane, pane->right), down(pane, pane->bottom));
    }
}

/* viewportNew: a viewport for the display list
   The list is read at the tick's end: each command has one of its own till then
   Entry: middle and half size; exit: the viewport */
static Vp *viewportNew(f32 middleX, f32 middleY, f32 halfWidth, f32 halfHeight) {
    Vp *viewport;

    viewport = &sViewports[sViewportCount];
    sViewportCount = (sViewportCount + 1) % VIEWPORTS;
    *viewport = gViewports[0];
    viewport->vp.vscale[0] = halfWidth * 4.0f;
    viewport->vp.vscale[1] = halfHeight * 4.0f;
    viewport->vp.vtrans[0] = middleX * 4.0f;
    viewport->vp.vtrans[1] = middleY * 4.0f;
    return viewport;
}

/* paneViewport: sets the viewport of a part of the screen, turned about on mirrored tracks
   Entry: display list, the part; exit: the list moved on */
static void paneViewport(Gfx **dlist, const Pane *pane) {
    f32 half;

    half = (menuActiveCodes() & CHEAT_MIRROR) ? -pane->halfWidth : pane->halfWidth;
    if (pane->whole) {
        gxViewportWide((*dlist)++, viewportNew(pane->middleX, pane->middleY, half, pane->halfHeight));
    } else {
        gSPViewport((*dlist)++, viewportNew(across(pane, pane->middleX), down(pane, pane->middleY),
                                            half * pane->stretchX, pane->halfHeight * pane->stretchY));
    }
}

/* screenGetScissor: a view's box as cut to the window
   In the picture's numbers and with its stretch: it can lie outside the 320 by 240
   Entry: the view, where to; exit: 0 when it is empty, else 1 */
s32 screenGetScissor(s32 screen, s32 *x1, s32 *y1, s32 *x2, s32 *y2) {
    Pane pane;

    if (!paneFromScreen(&pane, screen)) {
        *x1 = 0;
        *y1 = 0;
        *x2 = 0;
        *y2 = 0;
        return FALSE;
    }
    *x1 = floorf(across(&pane, pane.left));
    *y1 = floorf(down(&pane, pane.top));
    *x2 = ceilf(across(&pane, pane.right));
    *y2 = ceilf(down(&pane, pane.bottom));
    return TRUE;
}

/* screenGetBox: a view's box as it is drawn, before it is cut
   In the picture's numbers and with its stretch
   Entry: the view, where to; exit: the four numbers */
void screenGetBox(s32 screen, s32 *x1, s32 *y1, s32 *x2, s32 *y2) {
    f32 x;
    f32 y;

    screenGetStretch(screen, &x, &y);
    *x1 = floorf(MIDDLE_X + (sScreens[screen].x1 - MIDDLE_X) * x);
    *y1 = floorf(MIDDLE_Y + (sScreens[screen].y1 - MIDDLE_Y) * y);
    *x2 = ceilf(MIDDLE_X + (sScreens[screen].x2 - MIDDLE_X) * x);
    *y2 = ceilf(MIDDLE_Y + (sScreens[screen].y2 - MIDDLE_Y) * y);
}

/* screenGetFullBox: the whole picture as a box
   Entry: where to; exit: the four numbers */
void screenGetFullBox(s32 *x1, s32 *y1, s32 *x2, s32 *y2) {
    *x1 = 0;
    *y1 = 0;
    *x2 = PICTURE_WIDTH;
    *y2 = PICTURE_HEIGHT;
}

/* cameraDrawView: sets scissor, viewport and matrices for the active camera's part of the screen
   From its view when that is on, else by the layout. What follows is not blended with the tick before
   when the camera jumped
   Entry: display list, matrices or NULL for none; exit: both moved on */
void cameraDrawView(Gfx **dlist, Mtx **mtx) {
    s32 savedCamera;
    s32 part;
    Pane pane;

    savedCamera = gActiveCamera;
    part = savedCamera;
    if (gViewLayout == LAYOUT_ONE && sharedTurnShowsSecond()) {
        gActiveCamera = 1;
        part = 0;
    }
    paneNow(&pane);
    if (mtx != NULL) {
        cutSet(dlist, viewJumps(part, cameraInUse(gActiveCamera)));
    }
    paneScissor(dlist, &pane);
    paneViewport(dlist, &pane);
    if (mtx != NULL) {
        cameraLoadMatrices(dlist, mtx);
    }
    gActiveCamera = savedCamera;
}

/* cameraScissor: sets only the scissor for the active camera's part of the screen
   By the layout alone, also while its view is on
   Entry: display list; exit: moved on */
void cameraScissor(Gfx **dlist) {
    Pane pane;

    paneFromLayout(&pane, gActiveCamera);
    paneScissor(dlist, &pane);
}

/* flagStretch: in the flag's scene a window that sees past the flag's edges sees it larger instead
   entry: sStretchX, sStretchY; exit: both by one factor less, so that nothing is pulled out of shape */
static void flagStretch(void) {
    f32 larger;

    if (levelGetId() != LEVEL_FLAG) {
        return;
    }
    larger = MAX(sStretchX / FLAG_WIDE, sStretchY / FLAG_TALL);
    if (larger > 1.0f) {
        sStretchX /= larger;
        sStretchY /= larger;
    }
}

/* cameraLoadMatrices: makes the active camera's view matrix, its product with the perspective, and its
   inverse
   The shake moves it up and down when shaking is on
   Entry: display list, matrices (neither used: a matrix goes into the list with what is drawn);
   exit: gPerspective, gViewMatrix, gViewProjection, gCameraMatrix */
void cameraLoadMatrices(Gfx **dlist, Mtx **mtx) {
    const Camera *camera;
    Pane pane;

    (void) dlist;
    (void) mtx;
    paneNow(&pane);
    sStretchX = pane.stretchX;
    sStretchY = pane.stretchY;
    flagStretch();
    perspectiveMake(gPerspective, gCameraFov, sStretchX, sStretchY);
    camera = &gCameras[cameraInUse(gActiveCamera)];
    gCameraTrans.yaw = 0x8000 + camera->trans.yaw;
    gCameraTrans.pitch = camera->trans.pitch + camera->pitch;
    gCameraTrans.roll = camera->trans.roll;
    gCameraTrans.x = -camera->trans.x;
    gCameraTrans.y = -camera->trans.y;
    if (gCameraShakeOn) {
        gCameraTrans.y -= camera->shake;
    }
    gCameraTrans.z = -camera->trans.z;
    mtxFromInverse(gViewMatrix, &gCameraTrans);
    mtxMultiply(gViewMatrix, gPerspective, gViewProjection);
    gCameraTrans.yaw = -0x8000 - camera->trans.yaw;
    gCameraTrans.pitch = -(camera->trans.pitch + camera->pitch);
    gCameraTrans.roll = -camera->trans.roll;
    gCameraTrans.scale = 1.0f;
    gCameraTrans.x = camera->trans.x;
    gCameraTrans.y = camera->trans.y;
    if (gCameraShakeOn) {
        gCameraTrans.y += camera->shake;
    }
    gCameraTrans.z = camera->trans.z;
    mtxFromTransform(gCameraMatrix, &gCameraTrans);
}

/* cameraViewShape: how far the active camera's part of the screen sees to the sides and up and down
   What is really seen in the window as it is now, through the part's scissor. Something at depth d
   before the camera and x to the side is seen when |x| <= d * halfWidthTan; likewise up and down
   Entry: where to, each may be NULL; exit: the tangents of half the angles */
void cameraViewShape(f32 *halfWidthTan, f32 *halfHeightTan) {
    Pane pane;
    f32 tangent;

    paneNow(&pane);
    tangent = tanf(gCameraFov * HALF_DEGREE);
    if (halfWidthTan != NULL) {
        *halfWidthTan = tangent * CAMERA_ASPECT * pane.stretchX *
                        MAX(pane.middleX - pane.left, pane.right - pane.middleX) / pane.halfWidth;
    }
    if (halfHeightTan != NULL) {
        *halfHeightTan = tangent * pane.stretchY * MAX(pane.middleY - pane.top, pane.bottom - pane.middleY) / pane.halfHeight;
    }
}

/* cameraViewBox: where the active camera's part of the screen is in the window
   In the picture's numbers, of which the window can show more than 320 by 240
   Entry: where to; exit: its edges */
void cameraViewBox(f32 *left, f32 *top, f32 *right, f32 *bottom) {
    Pane pane;

    paneNow(&pane);
    *left = across(&pane, pane.left);
    *top = down(&pane, pane.top);
    *right = across(&pane, pane.right);
    *bottom = down(&pane, pane.bottom);
}

/* cameraSeesSphere: whether any of a ball can be seen in the view set up last
   Entry: its middle and radius; exit: 1 or 0 */
s32 cameraSeesSphere(f32 x, f32 y, f32 z, f32 radius) {
    f32 wide;
    f32 high;
    f32 depth;
    f32 viewX;
    f32 viewY;
    f32 viewZ;

    guMtxXFMF(gViewMatrix, x, y, z, &viewX, &viewY, &viewZ);
    depth = -viewZ;
    if (depth + radius < CAMERA_NEAR || depth - radius > CAMERA_FAR) {
        return FALSE;
    }
    cameraViewShape(&wide, &high);
    if (fabsf(viewX) - depth * wide > radius * sqrtf(1.0f + wide * wide)) {
        return FALSE;
    }
    return fabsf(viewY) - depth * high <= radius * sqrtf(1.0f + high * high);
}

/* cameraSeesBox: whether any of a box can be seen in the view set up last
   It cannot when all its corners lie outside the same side of what is seen
   Entry: two opposite corners; exit: 1 or 0 */
s32 cameraSeesBox(f32 x1, f32 y1, f32 z1, f32 x2, f32 y2, f32 z2) {
    f32 wide;
    f32 high;
    f32 depth;
    f32 viewX;
    f32 viewY;
    f32 viewZ;
    s32 outside;
    s32 i;

    cameraViewShape(&wide, &high);
    outside = 0x3F;
    for (i = 0; i < 8; i++) {
        guMtxXFMF(gViewMatrix, (i & 1) ? x2 : x1, (i & 2) ? y2 : y1, (i & 4) ? z2 : z1, &viewX, &viewY, &viewZ);
        depth = -viewZ;
        outside &= (depth < CAMERA_NEAR ? 1 : 0) | (depth > CAMERA_FAR ? 2 : 0) |
                   (viewX > depth * wide ? 4 : 0) | (-viewX > depth * wide ? 8 : 0) |
                   (viewY > depth * high ? 0x10 : 0) | (-viewY > depth * high ? 0x20 : 0);
        if (outside == 0) {
            return TRUE;
        }
    }
    return FALSE;
}

/* cameraProject: where in the picture a point of the world is, in the view set up last
   The place can lie outside the 320 by 240: the window may show more
   Entry: the point, where to put the place and the depth, the depth may be NULL; exit: 0 when it is
   behind the camera or too near it, and then nothing but the depth is set; else 1 */
s32 cameraProject(f32 x, f32 y, f32 z, f32 *pictureX, f32 *pictureY, f32 *depth) {
    Pane pane;
    f32 tangent;
    f32 viewX;
    f32 viewY;
    f32 viewZ;

    guMtxXFMF(gViewMatrix, x, y, z, &viewX, &viewY, &viewZ);
    if (depth != NULL) {
        *depth = -viewZ;
    }
    if (-viewZ < CAMERA_NEAR) {
        return FALSE;
    }
    paneNow(&pane);
    tangent = tanf(gCameraFov * HALF_DEGREE);
    viewX /= -viewZ * tangent * CAMERA_ASPECT;
    viewY /= -viewZ * tangent;
    if (menuActiveCodes() & CHEAT_MIRROR) {
        viewX = -viewX;
    }
    *pictureX = across(&pane, pane.middleX) + viewX * pane.halfWidth;
    *pictureY = down(&pane, pane.middleY) - viewY * pane.halfHeight;
    return TRUE;
}

/* cameraSetFlatHeight: stretches the flat drawing up and down
   Entry: the scale; exit: gFlatMatrix */
void cameraSetFlatHeight(f32 scale) {
    gFlatMatrix[1][1] = scale;
}

/* matrixPut: puts a matrix into the display list
   Entry: display list, matrices, the matrix, its slot; exit: both moved on, where it is kept */
static Mtx *matrixPut(Gfx **dlist, Mtx **mtx, MtxF matrix, s32 slot) {
    Mtx *kept;

    kept = (*mtx)++;
    mtxToRsp(matrix, kept);
    gSPMatrix((*dlist)++, kept, slot);
    return kept;
}

/* cameraDrawFlat: sets up drawing in the picture's own numbers, for menus
   From its middle: 160 to each side, 120 up and down, whatever the window's shape
   Entry: display list, matrices; exit: both moved on, the matrix stack empty */
void cameraDrawFlat(Gfx **dlist, Mtx **mtx) {
    cutSet(dlist, FALSE);
    sStretchX = 1.0f;
    sStretchY = 1.0f;
    gSPViewport((*dlist)++, viewportNew(MIDDLE_X, MIDDLE_Y, MIDDLE_X, MIDDLE_X));
    gMatrixStackFixed[0] = matrixPut(dlist, mtx, gFlatMatrix, 0);
    gMatrixDepth = 0;
    gMatrixSlot = 0;
    memcpy(gViewProjection, gFlatMatrix, sizeof(MtxF));
}

/* cameraDrawFilm: sets up the whole window for a film, whose camera is none of the eight
   Entry: display list, the matrix of what it sees, degrees up and down in a 4:3 picture, how near and far
   it sees; exit: the list moved on, gViewProjection */
void cameraDrawFilm(Gfx **dlist, MtxF view, f32 fov, f32 nearZ, f32 farZ) {
    MtxF perspective;
    Pane pane;

    cutSet(dlist, FALSE);
    paneFromLayout(&pane, 0);
    perspectiveMake(perspective, fov, pane.stretchX, pane.stretchY);
    perspective[2][2] = (nearZ + farZ) / (nearZ - farZ);
    perspective[3][2] = 2.0f * nearZ * farZ / (nearZ - farZ);
    mtxMultiply(view, perspective, gViewProjection);
    gxScissorWide((*dlist)++, pane.left, pane.top, pane.right, pane.bottom);
    gxViewportWide((*dlist)++, viewportNew(pane.middleX, pane.middleY, pane.halfWidth, pane.halfHeight));
}

/* cameraPutFilm: loads the matrix of one of a film's things
   Entry: display list, matrices, where the thing is; exit: both moved on */
void cameraPutFilm(Gfx **dlist, Mtx **mtx, MtxF place) {
    MtxF product;

    mtxMultiply(place, gViewProjection, product);
    matrixPut(dlist, mtx, product, 0);
}

/* cameraDrawFlatView: the same for the active camera's part of the screen
   160 to each side and 120 up and down are its picture as large as it is drawn there; of two rows each
   shows the middle of it. The scissor stays
   Entry: display list, matrices, where to; exit: both moved on, the matrix stack empty; how many times
   160 to each side and 120 up and down are seen */
void cameraDrawFlatView(Gfx **dlist, Mtx **mtx, f32 *wide, f32 *tall) {
    Pane pane;

    cameraDrawFlat(dlist, mtx);
    paneFromLayout(&pane, gActiveCamera);
    if (gViewLayout != LAYOUT_ONE) {
        gSPViewport((*dlist)++, viewportNew(across(&pane, pane.middleX), down(&pane, pane.middleY), pane.halfWidth,
                                            pane.halfWidth));
    }
    *wide = pane.stretchX * MAX(pane.middleX - pane.left, pane.right - pane.middleX) / pane.halfWidth;
    *tall = pane.stretchY * MAX(pane.middleY - pane.top, pane.bottom - pane.middleY) / pane.halfHeight;
}

/* cameraDrawFullScreen: sets scissor and viewport to the whole window
   Entry: display list; exit: moved on, the active camera 0 */
void cameraDrawFullScreen(Gfx **dlist) {
    s32 layout;
    Pane pane;

    cutSet(dlist, FALSE);
    gActiveCamera = 0;
    layout = gViewLayout;
    gViewLayout = LAYOUT_ONE;
    paneFromLayout(&pane, 0);
    gViewLayout = layout;
    paneScissor(dlist, &pane);
    paneViewport(dlist, &pane);
}

/* matrixDrawWorld: loads the matrix for what stands in the world's own coordinates
   Entry: display list, matrices; exit: both moved on */
void matrixDrawWorld(Gfx **dlist, Mtx **mtx) {
    mtxTranslation(gMatrixStackData[gMatrixDepth], 0.0f, 0.0f, 0.0f);
    mtxMultiply(gMatrixStackData[gMatrixDepth], gViewProjection, gModelMatrix);
    gMatrixStackFixed[gMatrixDepth] = matrixPut(dlist, mtx, gModelMatrix, gMatrixSlot);
}

/* spriteSetFrameDirect: says how a sprite's frame is given
   Entry: 1: its number; 0: a part of 256 of the whole animation; exit: gSpriteFrameDirect */
void spriteSetFrameDirect(s32 on) {
    gSpriteFrameDirect = on;
}

/* spriteStart: the point a sprite is drawn about, and its own matrix
   A sprite's vertices are offsets on the screen from that point, before the division by its depth. In
   a view that is stretched they shrink by as much, like all else in it
   Entry: display list, matrices, vertices, the point, the matrix of the offsets; exit: the three moved
   on, the stack one deeper */
static void spriteStart(Gfx **dlist, Mtx **mtx, Vertex **vertices, const Transform *trans, MtxF turn) {
    Vertex *vertex;
    s32 i;

    vertex = (*vertices)++;
    vertex->x = (s32) trans->x;
    vertex->y = (s32) trans->y;
    vertex->z = (s32) trans->z;
    vertex->r = 255;
    vertex->g = 255;
    vertex->b = 255;
    vertex->a = 255;
    gSPVertices((*dlist)++, vertex, 1);
    for (i = 0; i < 3; i++) {
        turn[i][0] /= sStretchX;
        turn[i][1] /= sStretchY;
    }
    gMatrixDepth++;
    memcpy(gMatrixStackData[gMatrixDepth], turn, sizeof(MtxF));
    gMatrixStackFixed[gMatrixDepth] = matrixPut(dlist, mtx, turn, 2);
    gSPBillboard((*dlist)++, TRUE);
}

/* spriteEnd: goes back from a sprite to the matrix before it
   Entry: display list; exit: moved on, the stack one less deep */
static void spriteEnd(Gfx **dlist) {
    gMatrixDepth--;
    gSPUseMatrix((*dlist)++, gMatrixDepth == 0 ? 0 : 1);
    gSPBillboard((*dlist)++, FALSE);
}

/* spriteDraw: draws a sprite in the world
   Facing the camera, or (flag 1) turned towards the camera by a matrix of its own, its frame chosen
   by the side it is seen from
   Entry: display list, matrices, vertices, its place, the frame (of 256), its sprite, flags; exit: the
   three moved on; 0 when a sprite with sides is seen from behind, else 1 */
s32 spriteDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices, Transform *place, s32 frame, Sprite *sprite, s32 flags) {
    f32 dx;
    f32 dy;
    f32 dz;
    f32 distance;
    f32 sine;
    f32 cosine;
    f32 side;
    s32 tilt;
    s32 angle;
    s32 roll;
    s32 visible;
    MtxF turn;

    visible = TRUE;
    if (flags & SPRITE_FACE_CAMERA) {
        dx = gCameraRelX[gCameraRelDepth] - place->x;
        dy = gCameraRelY[gCameraRelDepth] - place->y;
        dz = gCameraRelZ[gCameraRelDepth] - place->z;
        sine = mathSinf(place->yaw);
        cosine = mathCosf(place->yaw);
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
        dx = gCameraRelX[gCameraRelDepth] - place->x;
        dy = gCameraRelY[gCameraRelDepth] - place->y;
        dz = gCameraRelZ[gCameraRelDepth] - place->z;
        distance = sqrtf(dx * dx + dz * dz);
        gCameraTrans.yaw = mathAtan2f(dx, dz);
        gCameraTrans.pitch = -mathAtan2f(dy, distance);
        gCameraTrans.roll = roll;
        gCameraTrans.scale = place->scale;
        gCameraTrans.x = place->x;
        gCameraTrans.y = place->y;
        gCameraTrans.z = place->z;
        mtxFromTransform(gModelMatrix, &gCameraTrans);
        gMatrixDepth++;
        mtxMultiply(gModelMatrix, gMatrixStackData[gMatrixDepth - 1], gMatrixStackData[gMatrixDepth]);
        mtxMultiply(gMatrixStackData[gMatrixDepth], gViewProjection, gModelMatrix);
        gMatrixStackFixed[gMatrixDepth] = matrixPut(dlist, mtx, gModelMatrix, 2);
        gSPVertices((*dlist)++, gSpriteVertex, 1);
    } else {
        roll = gCameras[cameraInUse(gActiveCamera)].trans.roll + place->roll;
        mtxFlatTurn(turn, roll, place->scale, CAMERA_ASPECT);
        spriteStart(dlist, mtx, vertices, place, turn);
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
    gSPDisplayList((*dlist)++, sprite->lists[frame]);
    spriteEnd(dlist);
    return visible;
}

/* spriteDrawFlat: draws a sprite over the screen, turned by its own angles
   Always faces the camera
   Entry: display list, matrices, vertices, its place, the frame (of 256), its sprite or NULL, flags;
   exit: the three moved on */
void spriteDrawFlat(Gfx **dlist, Mtx **mtx, Vertex **vertices, Transform *place, s32 frame, Sprite *sprite, s32 flags) {
    MtxF turn;

    if (sprite == NULL) {
        testPrint("\nCam do 2D sprite called with NULL pointer!");
        return;
    }
    gCameraTrans.yaw = -place->yaw;
    gCameraTrans.pitch = -place->pitch;
    gCameraTrans.roll = gCameras[gActiveCamera].trans.roll + place->roll;
    gCameraTrans.x = 0.0f;
    gCameraTrans.y = 0.0f;
    gCameraTrans.z = 0.0f;
    mtxScaling(gModelMatrix, place->scale, place->scale, 1.0f);
    mtxFromInverse(gMatrixStackData[gMatrixDepth + 1], &gCameraTrans);
    mtxMultiply(gModelMatrix, gMatrixStackData[gMatrixDepth + 1], turn);
    spriteStart(dlist, mtx, vertices, place, turn);
    if (!gSpriteFrameDirect) {
        frame = ((frame & 0xFF) * sprite->frameCount) >> 8;
    }
    spriteSetFlags(dlist, sprite->drawFlags | flags);
    if (frame >= sprite->frameCount) {
        testPrint("CamDo2DSprite FrameNo Overflow !!!\n");
        frame = sprite->frameCount - 1;
    }
    gSPDisplayList((*dlist)++, sprite->lists[frame]);
    spriteEnd(dlist);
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

/* matrixDrawPair: loads the matrix of a thing fixed to another: its own turn inside the other's
   The product of both, worked out in one go; its height can be scaled apart
   Entry: display list, matrices, the thing, what it is fixed to, height scale; exit: both moved on */
void matrixDrawPair(Gfx **dlist, Mtx **mtx, Transform *outer, Transform *inner, f32 scaleY) {
    f32 scale;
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
    mtxMultiply(m, gViewProjection, gModelViewMatrix);
    matrixPut(dlist, mtx, gModelViewMatrix, 1);
}

/* matrixPush: puts a model's matrix on the stack and loads it
   Also works out where the camera is as the model sees it, for the sprites on it
   Entry: display list, matrices, the model's transform, height scale, height offset; exit: both moved
   on, the stack one deeper */
void matrixPush(Gfx **dlist, Mtx **mtx, Transform *trans, f32 scaleY, f32 offsetY) {
    f32 x;
    f32 y;
    f32 z;
    s32 index;
    f32 scale;

    mtxFromTransform(gModelMatrix, trans);
    if (offsetY != 0.0f) {
        mtxMoveY(gModelMatrix, offsetY);
    }
    if (scaleY != 1.0f) {
        mtxScaleY(gModelMatrix, scaleY);
    }
    mtxMultiply(gModelMatrix, gMatrixStackData[gMatrixDepth], gMatrixStackData[gMatrixDepth + 1]);
    mtxMultiply(gMatrixStackData[gMatrixDepth + 1], gViewProjection, gModelViewMatrix);
    gMatrixDepth++;
    gMatrixStackFixed[gMatrixDepth] = matrixPut(dlist, mtx, gModelViewMatrix, 1);
    guMtxXFMF(gMatrixStackData[gMatrixDepth], 0.0f, 0.0f, 0.0f, &x, &y, &z);
    index = cameraInUse(gActiveCamera);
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
    mtxFromInverse(gModelMatrix, &gCameraTrans);
    guMtxXFMF(gModelMatrix, x, y, z, &x, &y, &z);
    scale = 1.0f / trans->scale;
    x *= scale;
    y *= scale;
    z *= scale;
    gCameraRelDepth++;
    gCameraRelX[gCameraRelDepth] = x;
    gCameraRelY[gCameraRelDepth] = y;
    gCameraRelZ[gCameraRelDepth] = z;
}

/* matrixLoadHead: loads the matrix of a racer's head, turned on the body matrixPush set up
   Turns about the head's own point: there, turn and tilt, and back
   Entry: display list, matrices, the model instance, the angle; exit: both moved on */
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
    mtxMultiply(m, gModelViewMatrix, product);
    matrixPut(dlist, mtx, product, 2);
    gSPUseMatrix((*dlist)++, 1);
}

/* cameraGetRelative: where the camera is as the last model sees it
   From the top of the stack
   Entry: where to; exit: the place */
void cameraGetRelative(f32 *x, f32 *y, f32 *z) {
    *x = gCameraRelX[gCameraRelDepth];
    *y = gCameraRelY[gCameraRelDepth];
    *z = gCameraRelZ[gCameraRelDepth];
}

/* matrixPop: takes the last model's matrix off the stack
   Loads the one below again, or goes back to the view's slot
   Entry: display list; exit: moved on */
void matrixPop(Gfx **dlist) {
    gCameraRelDepth--;
    gMatrixDepth--;
    if (gMatrixDepth > 0) {
        gSPMatrix((*dlist)++, gMatrixStackFixed[gMatrixDepth], 1);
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

/* cameraMove: moves the active camera
   Along the world's axes, then finds its level block
   Entry: how far; exit: the camera */
void cameraMove(f32 x, f32 y, f32 z) {
    gCameras[gActiveCamera].trans.x += x;
    gCameras[gActiveCamera].trans.y += y;
    gCameras[gActiveCamera].trans.z += z;
    gCameras[gActiveCamera].cell = blockAt(gCameras[gActiveCamera].trans.x, gCameras[gActiveCamera].trans.y, gCameras[gActiveCamera].trans.z);
}

/* cameraMoveAhead: moves the active camera along its own axes
   By its yaw; the height is not used
   Entry: sideways, up (not used), ahead; exit: the camera */
void cameraMoveAhead(f32 x, f32 y, f32 z) {
    gCameras[gActiveCamera].trans.x -= x * mathCosf(gCameras[gActiveCamera].trans.yaw);
    gCameras[gActiveCamera].trans.z -= x * mathSinf(gCameras[gActiveCamera].trans.yaw);
    gCameras[gActiveCamera].trans.x -= z * mathSinf(gCameras[gActiveCamera].trans.yaw);
    gCameras[gActiveCamera].trans.z += z * mathCosf(gCameras[gActiveCamera].trans.yaw);
    gCameras[gActiveCamera].cell = blockAt(gCameras[gActiveCamera].trans.x, gCameras[gActiveCamera].trans.y, gCameras[gActiveCamera].trans.z);
}

/* cameraTurn: turns the active camera
   Adds to its angles
   Entry: yaw, pitch, roll; exit: the camera */
void cameraTurn(s32 yaw, s32 pitch, s32 roll) {
    gCameras[gActiveCamera].trans.yaw += yaw;
    gCameras[gActiveCamera].trans.pitch += pitch;
    gCameras[gActiveCamera].trans.roll += roll;
}

/* cameraGetPlayers: the players' own cameras, also while a cutscene has others
   Entry: nothing; exit: the first of four */
Camera *cameraGetPlayers(void) {
    return gCameras;
}

/* cameraGetPlayer: the active player's camera, also during a cutscene
   Entry: nothing; exit: the camera */
Camera *cameraGetPlayer(void) {
    return &gCameras[gActiveCamera];
}

/* cameraGet: the camera in use
   The cutscene's one while those are on
   Entry: nothing; exit: the camera */
Camera *cameraGet(void) {
    return &gCameras[cameraInUse(gActiveCamera)];
}

/* cameraGetAll: the four cameras in use
   The cutscene's while those are on
   Entry: nothing; exit: the first of them */
Camera *cameraGetAll(void) {
    if (gCutsceneCameraOn) {
        return &gCameras[CAMERAS];
    }
    return gCameras;
}

/* cameraGetMatrix: the camera's own matrix, the view's inverse
   Entry: nothing; exit: the matrix */
MtxF *cameraGetMatrix(void) {
    return &gCameraMatrix;
}

/* cameraGetPerspective: the perspective of the view set up last
   Entry: nothing; exit: the matrix */
MtxF *cameraGetPerspective(void) {
    return &gPerspective;
}

/* cameraGetViewMatrix: the view matrix
   Entry: nothing; exit: the matrix */
MtxF *cameraGetViewMatrix(void) {
    return &gViewMatrix;
}

/* cameraDepthOf: how far before the camera a point is
   Its z in the view
   Entry: the point; exit: the depth, negative ahead */
f32 cameraDepthOf(f32 x, f32 y, f32 z) {
    f32 viewX;
    f32 viewY;
    f32 viewZ;

    guMtxXFMF(gViewMatrix, x, y, z, &viewX, &viewY, &viewZ);
    return viewZ;
}

/* cameraShakeNear: shakes the cameras near a point
   The closer the stronger, nothing at the radius
   Entry: the point, the radius, the strength; exit: the cameras */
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

/* cameraShakeAll: sets how strongly every camera shakes
   One for each view
   Entry: the strength; exit: the cameras */
void cameraShakeAll(f32 strength) {
    s32 i;

    for (i = 0; i <= gViewLayout; i++) {
        gCameras[i].shake = strength;
    }
}
