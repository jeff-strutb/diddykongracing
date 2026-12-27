/* fog.c: each viewport's fog: its colour and where it starts and ends, now and on the way to other
 * values; and the direction the camera looks in.
 */
#include "level.h"
#include "kinds.h"

#define FOG_END 1023
#define FOG_GAP 5
#define NO_VIEW -1
#define VIEWS 4

/* One viewport's fog. The values now and their steps are 16.16 fixed. */
typedef struct Fog {
    s32 r;
    s32 g;
    s32 b;
    s32 near;
    s32 far;
    s32 stepR;                  /* added for each retrace */
    s32 stepG;
    s32 stepB;
    s32 stepNear;
    s32 stepFar;
    u8 endR;                    /* what it is on the way to */
    u8 endG;
    u8 endB;
    s16 endNear;
    s16 endFar;
    s32 time;                   /* retraces left */
    Object *changer;            /* the object that changed it last */
} Fog;

extern Gfx *gTrackDL;
extern Camera *gTrackCamera;
extern Fog gFogs[VIEWS];
extern s32 gViewDirection[3];           /* x, y and z, 65536 long */

/* fogSet
   WHAT IT DOES: sets a viewport's fog at once
   HOW: near and far are put in order, far at most 1023 and near at least 5 before it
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

/* fogGet
   WHAT IT DOES: gives a viewport's fog as it is now
   HOW: the whole part of each value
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

/* fogClear
   WHAT IT DOES: moves a viewport's fog to the far end, out of sight, and keeps its colour
   HOW: from 1018 to 1023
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

/* fogUpdate
   WHAT IT DOES: moves the fog of every viewport on towards what it changes to
   HOW: adds the steps while there is time left, and at the end sets the exact values
   entry: the number of viewports, retraces passed; exit: gFogs */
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

/* fogTurn
   WHAT IT DOES: gives the first viewport another's fog, for a race over the network is drawn in one
   entry: the viewport; exit: gFogs */
void fogTurn(s32 view) {
    gFogs[0] = gFogs[view];
}

/* fogDraw
   WHAT IT DOES: writes the commands that set the fog of a viewport
   HOW: the colour, then the factor and offset that near and far give, then the level's table if it
        has one
   entry: the viewport; exit: gTrackDL moved on by three */
void fogDraw(s32 view) {
    gDPSetFogColor(gTrackDL++, gFogs[view].r >> 16, gFogs[view].g >> 16, gFogs[view].b >> 16, 255);
    gSPFogPosition(gTrackDL++, gFogs[view].near >> 16, gFogs[view].far >> 16);
    gSPFogTable(gTrackDL++, gTrackHeader->fogByTable ? &gTrackHeader->fogTable : NULL);
}

/* fogChangerUpdate
   WHAT IT DOES: an object that changes the fog of every player who comes near it
   HOW: tests the racers, or the cameras in a cutscene; the change runs over the entry's time and is
        not started again by the same object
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

/* fogChange
   WHAT IT DOES: starts a change of a viewport's fog
   HOW: the steps are the way left through the time, which must not be 0
   entry: the viewport, colour, near, far, retraces; exit: gFogs */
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

/* viewDirectionUpdate
   WHAT IT DOES: works out the direction the track's camera looks in
   HOW: turns a vector of 65536 along -z by the camera's three angles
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
    mtxFromTransform(mtx, &trans);
    guMtxXFMF(mtx, x, y, z, &x, &y, &z);
    gViewDirection[0] = x;
    gViewDirection[1] = y;
    gViewDirection[2] = z;
}
