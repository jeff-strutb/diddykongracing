/* trackcamera.c: whether the camera sees its racer through a wall, and the camera beside the track that
 * shows the race in the fourth quarter of the screen.
 */
#include "level.h"

#define TURN_FRAMES 180
#define WRAP_ANGLE(angle)               \
    if ((angle) > 0x8000) {             \
        (angle) = -(0xFFFF - (angle));  \
    }

extern Camera *gTrackCamera;
extern s32 gTTCamRacer;
extern s32 gTTCamNode;
extern s32 gTTCamTurnTime;
extern s32 *gHitList;
extern s32 gHitCount;

Object **racersGet(s32 *count);
s32 kind10Nearest(Object *racer, s32 *node);
Object *kind10Get(s32 node);
s32 cameraInCutscene(void);
s32 cameraGetActive(void);
s32 hitListGather(s32 count, f32 *from, f32 *to, s32 mode);
Camera *cameraGetPlayer(void);
f32 sqrtf(f32 value);
s32 mathAtan2(s32 x, s32 z);

s32 blockAt(f32 x, f32 y, f32 z);

/* @implements 0x80027568 us trackCameraBehindWall
   WHAT IT DOES: tells whether a wall stands between the viewport's racer and its camera
   HOW: takes the facets near the line between them and looks for one the line passes through with
        the camera behind it; not in replays nor in the camera modes 3 and from 5 on
   WAITS: no
   entry: nothing; exit: 1 when there is one */
s32 trackCameraBehindWall(void) {
    LevelBlock *block;
    u16 *facet;
    f32 sideA;
    s32 i;
    s32 j;
    s32 turned;                         /* first the entry of the list */
    s32 plane;
    s32 k;
    s32 count;
    f32 *planes;
    f32 a;
    f32 b;
    f32 c;
    f32 d;
    f32 x;
    f32 y;
    f32 z;
    f32 t;
    f32 cameraDistance;
    f32 racerDistance;
    f32 side;
    f32 sideB;
    f32 sideC;
    u32 behind;
    Racer *player;
    Object **racers;
    Object *racer;
    f32 sideD;
    s32 unused;

    racers = racersGet(&count);
    if (count == 0) {
        return 0;
    }
    if (cameraInCutscene() || gTrackCamera->mode >= 5 || gTrackCamera->mode == 3) {
        return 0;
    }
    j = cameraGetActive();
    racer = NULL;
    for (i = 0; i < count; i++) {
        player = racers[i]->data.racer;
        if (j == player->playerIndex) {
            racer = racers[i];
            i = count;
        }
    }
    if (racer == NULL) {
        return 0;
    }
    hitListGather(1, &racer->trans.x, &gTrackCamera->trans.x, -1);
    behind = 0;
    for (k = 0; k < gHitCount && !behind; k++) {
        turned = gHitList[k];
        if (turned > 0) {
            block = (LevelBlock *) (turned | 0x80000000);
        } else {
            planes = (f32 *) block->planes;
            facet = (u16 *) turned;
            plane = facet[0] << 2;          /* four numbers to a plane */
            a = planes[plane + 0];
            b = planes[plane + 1];
            c = planes[plane + 2];
            d = planes[plane + 3];
            cameraDistance = (gTrackCamera->trans.x * a + b * gTrackCamera->trans.y + c * gTrackCamera->trans.z + d) - 14.0;
            if (cameraDistance < -0.1) {
                j = 0;
                racerDistance = racer->trans.x * a + b * racer->trans.y + c * racer->trans.z + d;
                if (racerDistance >= -0.1) {
                    x = gTrackCamera->trans.x - racer->trans.x;
                    behind = 1;
                    y = gTrackCamera->trans.y - racer->trans.y;
                    z = gTrackCamera->trans.z - racer->trans.z;
                    if (racerDistance != cameraDistance) {
                        t = racerDistance / (racerDistance - cameraDistance);
                    } else {
                        t = 0.0f;
                    }
                    x = racer->trans.x + x * t;
                    y = racer->trans.y + y * t;
                    z = racer->trans.z + z * t;
                    for (; j < 3 && (s32) behind == 1; j++) {
                        plane = facet[j + 1];
                        turned = 0;
                        if (plane & 0x8000) {
                            plane &= 0x7FFF;
                            turned = 1;
                        }
                        plane <<= 2;
                        sideA = planes[plane + 0];
                        sideB = planes[plane + 1];
                        sideC = planes[plane + 2];
                        sideD = planes[plane + 3];
                        side = sideA * x + sideB * y + sideC * z + sideD;
                        if (turned) {
                            side = -side;
                        }
                        if (side > 4.0f) {
                            behind = 0;
                        }
                    }
                }
            }
        }
    }
    return behind;
}

/* @implements 0x800278E8 us ttCamUpdate
   WHAT IT DOES: moves the camera beside the track: to the camera object nearest the first racer
   HOW: follows the first of those still racing, or else the winner; when the racer changes and the
        camera object does not, it turns over 180 frames
   WAITS: no
   entry: frames passed; exit: nothing */
void ttCamUpdate(s32 updateRate) {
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
    s16 turn;

    racers = racersGet(&count);
    leader = NULL;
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
    cameraObject = kind10Get(racer->ttCamNode);
    if (gTTCamNode != racer->ttCamNode) {
        gTTCamTurnTime = 0;
    } else if (gTTCamRacer != racer->playerIndex) {
        gTTCamTurnTime = TURN_FRAMES;
        gTTCamRacer = racer->playerIndex;
    }
    if (cameraObject != NULL) {
        camera = cameraGetPlayer();
        camera->trans.x = cameraObject->trans.x;
        camera->trans.y = cameraObject->trans.y;
        camera->trans.z = cameraObject->trans.z;
        xDiff = camera->trans.x - object->trans.x;
        yDiff = camera->trans.y - object->trans.y;
        zDiff = camera->trans.z - object->trans.z;
        length = sqrtf(xDiff * xDiff + zDiff * zDiff);
        if (gTTCamTurnTime) {
            turn = -mathAtan2(xDiff, zDiff) - camera->trans.yaw + 0x8000;
            WRAP_ANGLE(turn)
            camera->trans.yaw += (u16) (s32) (turn / (16.0f * (gTTCamTurnTime / 180.0f)));
            turn = mathAtan2(yDiff, length) - camera->trans.pitch;
            WRAP_ANGLE(turn)
            camera->trans.pitch += (u16) (s32) (turn / (16.0f * (gTTCamTurnTime / 180.0f)));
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
}
