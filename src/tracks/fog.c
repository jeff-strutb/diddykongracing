/* fog.c: each viewport's fog: its colour and where it starts and ends, now and on the way to other
 * values; and the direction the camera looks in.
 */
#include "level.h"

#define FOG_END 1023
#define FOG_GAP 5
#define NO_VIEW -1
#define VIEWS 4

/* One viewport's fog: 56 bytes. The values now and their steps are 16.16 fixed. */
typedef struct Fog {
    s32 r;                      /* 0x00 */
    s32 g;                      /* 0x04 */
    s32 b;                      /* 0x08 */
    s32 near;                   /* 0x0C */
    s32 far;                    /* 0x10 */
    s32 stepR;                  /* 0x14  added each frame */
    s32 stepG;                  /* 0x18 */
    s32 stepB;                  /* 0x1C */
    s32 stepNear;               /* 0x20 */
    s32 stepFar;                /* 0x24 */
    u8 endR;                    /* 0x28  what it is on the way to */
    u8 endG;                    /* 0x29 */
    u8 endB;                    /* 0x2A */
    s16 endNear;                /* 0x2C */
    s16 endFar;                 /* 0x2E */
    s32 time;                   /* 0x30  frames left */
    Object *changer;            /* 0x34  the object that changed it last */
} Fog;

/* The map entry of an object that changes the fog of who comes near */
typedef struct FogChangerEntry {
    ObjectEntry common;         /* 0x00 */
    u8 radius;                  /* 0x08 */
    u8 r;                       /* 0x09 */
    u8 g;                       /* 0x0A */
    u8 b;                       /* 0x0B */
    s16 near;                   /* 0x0C */
    s16 far;                    /* 0x0E */
    s16 time;                   /* 0x10 */
} FogChangerEntry;

typedef struct {
    s32 x, y, z;
} Direction;

extern Gfx *gTrackDL;
extern Camera *gTrackCamera;
extern Fog gFogs[VIEWS];
extern Direction gViewDirection;        /* 65536 long */

s32 cameraGetLayout(void);
s32 cameraInCutscene(void);
Camera *cameraGet(void);
Camera *cameraGetAll(void);
Object **racersGet(s32 *count);
void mirrorSetLight(f32 x, f32 y, f32 z);
void mtxFromTransform(MtxF *mtx, Transform *trans);
void guMtxXFMF(MtxF mtx, f32 x, f32 y, f32 z, f32 *outX, f32 *outY, f32 *outZ);

void viewDirectionUpdate(void);

/* @implements 0x80030664 us fogSet
   WHAT IT DOES: sets a viewport's fog at once
   HOW: near and far are put in order, far at most 1023 and near at least 5 before it
   WAITS: no
   entry: the viewport, near, far, colour; exit: gFogs, nothing under way */
void fogSet(s32 view, s16 near, s16 far, u8 r, u8 g, u8 b) {
    s32 swap;
    Fog *fog;

    fog = &gFogs[view];
    if (far < near) {
        swap = near;
        near = far;
        far = swap;
    }
    if (far > FOG_END) {
        far = FOG_END;
    }
    if (near >= far - FOG_GAP) {
        near = far - FOG_GAP;
    }
    fog->stepNear = 0;
    fog->stepFar = 0;
    fog->stepR = 0;
    fog->stepG = 0;
    fog->stepB = 0;
    fog->r = r << 16;
    fog->g = g << 16;
    fog->b = b << 16;
    fog->near = near << 16;
    fog->far = far << 16;
    fog->endR = r;
    fog->endG = g;
    fog->endB = b;
    fog->endNear = near;
    fog->endFar = far;
    fog->time = 0;
    fog->changer = NULL;
}

/* @implements 0x80030750 us fogGet
   WHAT IT DOES: gives a viewport's fog as it is now
   HOW: the whole part of each value
   WAITS: no
   entry: the viewport; exit: near, far and colour through the pointers */
void fogGet(s32 view, s16 *near, s16 *far, u8 *r, u8 *g, u8 *b) {
    Fog *fog;

    fog = &gFogs[view];
    *near = fog->near >> 16;
    *far = fog->far >> 16;
    *r = fog->r >> 16;
    *g = fog->g >> 16;
    *b = fog->b >> 16;
}

/* @implements 0x800307BC us fogClear
   WHAT IT DOES: moves a viewport's fog to the far end, out of sight, and keeps its colour
   HOW: from 1018 to 1023
   WAITS: no
   entry: the viewport; exit: gFogs, nothing under way */
void fogClear(s32 view) {
    Fog *fog;

    fog = &gFogs[view];
    fog->stepNear = 0;
    fog->stepFar = 0;
    fog->stepR = 0;
    fog->stepG = 0;
    fog->stepB = 0;
    fog->near = (FOG_END - FOG_GAP) << 16;
    fog->far = FOG_END << 16;
    fog->endR = fog->r >> 16;
    fog->endG = fog->g >> 16;
    fog->endB = fog->b >> 16;
    fog->endNear = FOG_END - FOG_GAP;
    fog->endFar = FOG_END;
    fog->time = 0;
    fog->changer = NULL;
}

/* @implements 0x80030838 us fogUpdate
   WHAT IT DOES: moves the fog of every viewport on towards what it changes to
   HOW: adds the steps while there is time left, and at the end sets the exact values
   WAITS: no
   entry: the number of viewports, frames passed; exit: gFogs */
void fogUpdate(s32 views, s32 updateRate) {
    s32 i;

    for (i = 0; i < views; i++) {
        if (gFogs[i].time > 0) {
            if (updateRate < gFogs[i].time) {
                gFogs[i].r += gFogs[i].stepR * updateRate;
                gFogs[i].g += gFogs[i].stepG * updateRate;
                gFogs[i].b += gFogs[i].stepB * updateRate;
                gFogs[i].near += gFogs[i].stepNear * updateRate;
                gFogs[i].far += gFogs[i].stepFar * updateRate;
                gFogs[i].time -= updateRate;
            } else {
                gFogs[i].r = gFogs[i].endR << 16;
                gFogs[i].g = gFogs[i].endG << 16;
                gFogs[i].b = gFogs[i].endB << 16;
                gFogs[i].near = gFogs[i].endNear << 16;
                gFogs[i].far = gFogs[i].endFar << 16;
                gFogs[i].time = 0;
            }
        }
    }
}

/* @implements 0x8003093C us fogDraw
   WHAT IT DOES: writes the commands that set the fog of a viewport
   HOW: the colour, then the factor and offset that near and far give
   WAITS: no
   entry: the viewport; exit: gTrackDL moved on by two */
void fogDraw(s32 view) {
    gDPSetFogColor(gTrackDL++, gFogs[view].r >> 16, gFogs[view].g >> 16, gFogs[view].b >> 16, 255);
    gSPFogPosition(gTrackDL++, gFogs[view].near >> 16, gFogs[view].far >> 16);
}

/* @implements 0x80030A74 us fogChangerUpdate
   WHAT IT DOES: an object that changes the fog of every player who comes near it
   HOW: tests the racers, or the cameras in a cutscene; the change runs over the entry's time and is
        not started again by the same object
   WAITS: no
   entry: the object, its prop0 the squared distance; exit: gFogs */
void fogChangerUpdate(Object *obj) {
    s32 i;
    s32 near;
    s32 count;
    s32 far;
    s32 r;
    s32 g;
    s32 b;
    s32 time;
    s32 view;
    s32 swap;
    s32 player;
    f32 x;
    f32 z;
    f32 radius;
    FogChangerEntry *entry;
    Object **racers;
    Camera *cameras;
    Racer *racer;
    Object *racerObj;                   /* unused; the frame has room for it */
    Fog *fog;

    entry = (FogChangerEntry *) obj->entry;
    racers = NULL;
    cameras = NULL;
    if (cameraInCutscene()) {
        cameras = cameraGetAll();
        count = cameraGetLayout() + 1;
    } else {
        racers = racersGet(&count);
    }
    for (i = 0; i < count; i++) {
        view = NO_VIEW;
        if (racers != NULL) {
            racer = racers[i]->data.racer;
            player = racer->playerIndex;
            if (player >= 0 && player < VIEWS && obj != gFogs[player].changer) {
                x = racers[i]->trans.x;
                z = racers[i]->trans.z;
                view = player;
            }
        } else if (i < VIEWS && obj != gFogs[i].changer) {
            x = cameras[i].trans.x;
            z = cameras[i].trans.z;
            view = i;
        }
        if (view != NO_VIEW) {
            x -= obj->trans.x;
            z -= obj->trans.z;
            radius = obj->prop0.f;
            if (x * x + z * z < radius) {
                near = entry->near;
                far = entry->far;
                r = entry->r;
                g = entry->g;
                b = entry->b;
                time = entry->time;
                if (far < near) {
                    swap = near;
                    near = far;
                    far = swap;
                }
                if (far > FOG_END) {
                    far = FOG_END;
                }
                if (near >= far - FOG_GAP) {
                    near = far - FOG_GAP;
                }
                fog = &gFogs[view];
                fog->endR = r;
                fog->endG = g;
                fog->endB = b;
                fog->endNear = near;
                fog->endFar = far;
                fog->stepR = ((r << 16) - fog->r) / time;
                fog->stepG = ((g << 16) - fog->g) / time;
                fog->stepB = ((b << 16) - fog->b) / time;
                fog->stepNear = ((near << 16) - fog->near) / time;
                fog->stepFar = ((far << 16) - fog->far) / time;
                fog->time = time;
                fog->changer = obj;
            }
        }
    }
}

/* @implements 0x80030DE0 us fogChange
   WHAT IT DOES: starts a change of a viewport's fog
   HOW: the steps are the way left through the time, which must not be 0
   WAITS: no
   entry: the viewport, colour, near, far, frames; exit: gFogs */
void fogChange(s32 view, s32 r, s32 g, s32 b, s32 near, s32 far, s32 time) {
    s32 swap;
    Fog *fog;

    fog = &gFogs[view];
    if (far < near) {
        swap = near;
        near = far;
        far = swap;
    }
    if (far > FOG_END) {
        far = FOG_END;
    }
    if (near >= far - FOG_GAP) {
        near = far - FOG_GAP;
    }
    fog->endR = r;
    fog->endG = g;
    fog->endB = b;
    fog->endNear = near;
    fog->endFar = far;
    fog->stepR = ((r << 16) - fog->r) / time;
    fog->stepG = ((g << 16) - fog->g) / time;
    fog->stepB = ((b << 16) - fog->b) / time;
    fog->stepNear = ((near << 16) - fog->near) / time;
    fog->stepFar = ((far << 16) - fog->far) / time;
    fog->time = time;
    fog->changer = NULL;
}

/* @implements 0x80030FA0 us viewDirectionLight
   WHAT IT DOES: hands the direction the camera looks in to mirrorSetLight (unreached)
   HOW: works the direction out for the active camera and makes it 1 long
   WAITS: no
   entry: nothing; exit: gTrackCamera, gViewDirection */
void viewDirectionLight(void) {
    gTrackCamera = cameraGet();
    viewDirectionUpdate();
    mirrorSetLight(gViewDirection.x / 65536.0f, gViewDirection.y / 65536.0f, gViewDirection.z / 65536.0f);
}

/* @implements 0x80031018 us viewDirectionUpdate
   WHAT IT DOES: works out the direction the track's camera looks in
   HOW: turns a vector of 65536 along -z by the camera's three angles
   WAITS: no
   entry: gTrackCamera; exit: gViewDirection */
void viewDirectionUpdate(void) {
    MtxF mtx;
    Transform trans;
    f32 x;
    f32 y;
    f32 z;

    x = 0.0f;
    y = 0.0f;
    z = -65536.0f;
    trans.roll = gTrackCamera->trans.roll;
    trans.pitch = gTrackCamera->trans.pitch;
    trans.yaw = gTrackCamera->trans.yaw;
    trans.x = 0.0f;
    trans.y = 0.0f;
    trans.z = 0.0f;
    trans.scale = 1.0f;
    mtxFromTransform(&mtx, &trans);
    guMtxXFMF(mtx, x, y, z, &x, &y, &z);
    gViewDirection.x = x;
    gViewDirection.y = y;
    gViewDirection.z = z;
}
