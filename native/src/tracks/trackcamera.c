/* trackcamera.c: whether the camera sees its racer through a wall, and the camera beside the track that
 * shows the race in the fourth quarter of the screen.
 */
#include "level.h"

#define TURN_FRAMES 180                 /* in ticks of 1/60 s */

extern Camera *gTrackCamera;
extern s32 gTTCamRacer;
extern s32 gTTCamNode;
extern s32 gTTCamTurnTime;

/* trackCameraBehindWall
   WHAT IT DOES: tells whether a wall stands between the viewport's racer and its camera
   HOW: takes the facets near the line between them and looks for one the line passes through with
        the camera behind it; not in replays nor in the camera modes 3 and from 5 on
   entry: nothing; exit: 1 when there is one */
s32 trackCameraBehindWall(void) {
    const Hit *hit;
    const Plane *plane;
    s32 i;
    s32 j;
    s32 view;
    s32 count;
    f32 x;
    f32 y;
    f32 z;
    f32 t;
    f32 cameraDistance;
    f32 racerDistance;
    f32 side;
    s32 behind;
    Object **racers;
    Object *racer;

    racers = racersGet(&count);
    if (count == 0) {
        return 0;
    }
    if (cameraInCutscene() || gTrackCamera->mode >= 5 || gTrackCamera->mode == 3) {
        return 0;
    }
    view = cameraGetActive();
    racer = NULL;
    for (i = 0; i < count && racer == NULL; i++) {
        if (view == racers[i]->data.racer->playerIndex) {
            racer = racers[i];
        }
    }
    if (racer == NULL) {
        return 0;
    }
    hitListGather(1, &racer->trans.x, &gTrackCamera->trans.x, -1);
    behind = 0;
    for (i = 0; i < gHitCount && !behind; i++) {
        hit = &gHits[i];
        plane = &hit->planes[hit->facet->plane];
        cameraDistance = (gTrackCamera->trans.x * plane->a + plane->b * gTrackCamera->trans.y
                          + plane->c * gTrackCamera->trans.z + plane->d) - 14.0;
        if (cameraDistance < -0.1) {
            racerDistance = racer->trans.x * plane->a + plane->b * racer->trans.y + plane->c * racer->trans.z
                            + plane->d;
            if (racerDistance >= -0.1) {
                behind = 1;
                if (racerDistance != cameraDistance) {
                    t = racerDistance / (racerDistance - cameraDistance);
                } else {
                    t = 0.0f;
                }
                x = racer->trans.x + (gTrackCamera->trans.x - racer->trans.x) * t;
                y = racer->trans.y + (gTrackCamera->trans.y - racer->trans.y) * t;
                z = racer->trans.z + (gTrackCamera->trans.z - racer->trans.z) * t;
                for (j = 0; j < 3 && behind == 1; j++) {
                    plane = &hit->planes[hit->facet->edges[j] & 0x7FFF];
                    side = plane->a * x + plane->b * y + plane->c * z + plane->d;
                    if (hit->facet->edges[j] & 0x8000) {
                        side = -side;
                    }
                    if (side > 4.0f) {
                        behind = 0;
                    }
                }
            }
        }
    }
    return behind;
}

/* ttCamUpdate
   WHAT IT DOES: moves the camera beside the track: to the camera object nearest the first racer
   HOW: follows the first of those still racing, or else the winner; when the racer changes and the
        camera object does not, it turns over 180 ticks
   entry: ticks passed; exit: 1 when the camera has jumped to another place */
s32 ttCamUpdate(s32 updateRate) {
    Object **racers;
    f32 xDiff;
    f32 yDiff;
    f32 zDiff;
    f32 length;
    Camera *camera;
    Object *object;
    Object *cameraObject;
    Object *leaderObject;
    Object *winnerObject;
    Racer *racer;
    Racer *leader;
    Racer *winner;
    s32 count;
    s32 i;
    s32 node;
    s32 jumped;
    s16 turn;                   /* half a turn either way at most, for it wraps */
    f32 slowness;               /* how many turns of this size the way would take */

    racers = racersGet(&count);
    leader = NULL;
    leaderObject = NULL;
    winner = NULL;
    winnerObject = NULL;
    jumped = FALSE;
    for (i = 0; i < count; i++) {
        if (racers[i] != NULL) {
            racer = racers[i]->data.racer;
            node = racer->ttCamNode;
            kind10Nearest(racers[i], &node);
            racer->ttCamNode = node;
            if (racer->finished) {
                if (racer->finishPlace == 1) {
                    winner = racer;
                    winnerObject = racers[i];
                }
            } else if (leader == NULL) {
                leader = racer;
                leaderObject = racers[i];
            } else if (racer->place < leader->place) {
                leader = racer;
                leaderObject = racers[i];
            }
        }
    }
    if (leader != NULL) {
        racer = leader;
        object = leaderObject;
    } else {
        racer = winner;
        object = winnerObject;
    }
    if (object == NULL) {
        return jumped;
    }
    cameraObject = kind10Get(racer->ttCamNode);
    if (gTTCamNode != racer->ttCamNode) {
        gTTCamTurnTime = 0;
    } else if (gTTCamRacer != racer->playerIndex) {
        gTTCamTurnTime = TURN_FRAMES;
        gTTCamRacer = racer->playerIndex;
    }
    if (cameraObject != NULL) {
        jumped = gTTCamNode != racer->ttCamNode;
        camera = cameraGetPlayer();
        camera->trans.x = cameraObject->trans.x;
        camera->trans.y = cameraObject->trans.y;
        camera->trans.z = cameraObject->trans.z;
        xDiff = camera->trans.x - object->trans.x;
        yDiff = camera->trans.y - object->trans.y;
        zDiff = camera->trans.z - object->trans.z;
        length = sqrtf(xDiff * xDiff + zDiff * zDiff);
        if (gTTCamTurnTime) {
            slowness = 16.0f * (gTTCamTurnTime / 180.0f);
            if (updateRate != 2) {
                /* below 1 the console's turn went too far, and back; in shorter ticks it just arrives */
                slowness = slowness > 1.0f ? 1.0f / tickShare(1.0f / slowness, updateRate) : 1.0f;
            }
            turn = -mathAtan2(xDiff, zDiff) - camera->trans.yaw + 0x8000;
            camera->trans.yaw += (u16) (s32) (turn / slowness);
            turn = mathAtan2(yDiff, length) - camera->trans.pitch;
            camera->trans.pitch += (u16) (s32) (turn / slowness);
            gTTCamTurnTime -= updateRate;
            if (gTTCamTurnTime < 0) {
                gTTCamTurnTime = 0;
            }
        } else {
            camera->trans.yaw = 0x8000 - mathAtan2(xDiff, zDiff);
            camera->trans.pitch = mathAtan2(yDiff, length);
        }
        camera->trans.roll = 0;
        camera->cell = blockAt(camera->trans.x, racer->backY, camera->trans.z);
        gTTCamNode = racer->ttCamNode;
    }
    return jumped;
}
