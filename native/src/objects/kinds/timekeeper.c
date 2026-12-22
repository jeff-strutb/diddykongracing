/* timekeeper.c: the stopwatch man of the island. He walks along the nodes, comes to the player who
 * sounds his horn or bumps into him, turns him round and opens his menu.
 */
#include "kinds.h"
#include "level.h"
#include "racepath.h"

#define SOUND_HELLO 321
#define SOUND_GOODBYE_A 322
#define SOUND_GOODBYE_B 323
#define MUSIC_TIMEKEEPER 36
#define MENU_CLOSED 3
#define DIALOGUE_TIMEKEEPER 2

/* Object.prop0: what he does */
#define TT_WALKS 0
#define TT_COMES 1
#define TT_TURNS 2
#define TT_TALKS 3
#define TT_LEAVES 4

extern f32 gTalkerHeight;               /* the height of whoever speaks to the player */
extern struct SoundState *gTimekeeperVoice;   /* his voice */

/* @implements 0x80036194 us timekeeperInit
   WHAT IT DOES: sets the stopwatch man up
   HOW: a solid ball; he has no node yet and says nothing
   WAITS: no
   entry: the object, its entry; exit: interaction, the walker's data */
void timekeeperInit(Object *obj, ObjectEntry *entry) {
    Walker *walker;

    obj->interaction->flags = HIT_PUSHED;
    obj->interaction->type = HIT_BALL;
    obj->interaction->hitboxRadius = 30;
    obj->interaction->weight = 0;
    walker = obj->data.any;
    walker->nodes[1] = NO_NODE;
    walker->pathDistance = 0.0f;
    gTimekeeperVoice = NULL;
}

/* How fast he follows his place beside the racer: a tenth of the way in a frame of the console */
static f32 followSpeed(f32 way, s32 updateRate) {
    return updateRate == 1 ? way * tickShare(0.1f, 1) : way * 0.05;
}

/* @implements 0x800361E0 us timekeeperLoop
   WHAT IT DOES: walks the stopwatch man about and runs his talk with the player
   HOW: by prop0. The player starts the talk within 300 in front of him; he comes to a place before
   the racer, turns to him, speaks while the menu is open, and gives music and fog back after it.
   He always stands on the highest ground under him
   WAITS: no
   entry: the object, frames; exit: place, turn, animation, prop0 and prop1 (time until he can be
   spoken to again)
   bug: a difference of the two angles past half a turn becomes -0xFFFF, then 0xFFFF, where it
   should be brought back */
void timekeeperLoop(Object *obj, s32 updateRate) {
    f32 rate;
    f32 dx;
    f32 dz;
    f32 distance;
    f32 y;
    Walker *walker;
    Object *racerObj;
    f32 speed;
    s32 angle;
    s32 result;
    s32 buttons;
    Racer *racer;
    LevelHeader *header;
    SurfaceHeight **surfaces;

    y = obj->trans.y;
    rate = updateRate;
    walker = obj->data.any;
    if (obj->animFrame == 0 && walker->frame > 1.0) {
        walker->frame = 0.0f;
    }
    header = levelGetHeader();
    distance = 0.0f;
    angle = 0;
    racer = NULL;
    obj->velX = 0.0f;
    obj->velZ = 0.0f;
    racerObj = racerGet(0);
    if (racerObj != NULL) {
        racer = racerObj->data.racer;
        dx = racerObj->trans.x - racer->backX * 50.0f - racer->sideX * 5.0f - obj->trans.x;
        dz = racerObj->trans.z - racer->backZ * 50.0f - racer->sideZ * 5.0f - obj->trans.z;
        distance = sqrtf(dx * dx + dz * dz);
        angle = mathAtan2f(racerObj->trans.x - obj->trans.x, racerObj->trans.z - obj->trans.z);
        angle -= racerObj->trans.yaw & 0xFFFF;
        if (angle > 0x8000) {
            angle = -0xFFFF;
        }
        if (angle < -0x8000) {
            angle = 0xFFFF;
        }
        if (racer->door != NULL) {
            obj->prop0.i = TT_WALKS;
            obj->prop1.i = 1;
        }
    }
    buttons = joypadNew(0);
    if (obj->prop0.i == TT_WALKS && racerObj != NULL && distance < 300.0 && obj->prop1.i == 0 &&
        angle > -0x2000 && angle < 0x2000) {
        if (((obj->interaction->flags & HIT_TOUCHED) && racerObj == obj->interaction->obj) || (buttons & BUTTON_Z)) {
            if (buttons & BUTTON_Z) {
                racerHorn(racerObj, racer);
            }
            obj->prop0.i = TT_COMES;
            fogGet(0, &walker->fogNear, &walker->fogFar, &walker->fogR, &walker->fogG, &walker->fogB);
            fogChange(0, 128, 128, 255, 900, 998, 240);
            musicChannelsReset();
            musicPlay(MUSIC_TIMEKEEPER);
            vehicleSoundFree(racerObj);
            racer->vehicleSound = NULL;
        }
    }
    if (obj->prop0.i != TT_WALKS) {
        racersHold();
        hudHide(3);
    }
    if (obj->prop0.i >= TT_TURNS) {
        result = dialogueLoop(DIALOGUE_TIMEKEEPER);
    } else {
        dialogueStart(DIALOGUE_TIMEKEEPER);
        result = 0;
    }
    switch (obj->prop0.i) {
        case TT_COMES:
            obj->animationId = 0;
            walker->nodes[1] = NO_NODE;
            if (distance < 100.0) {
                cameraFlyOut();
            }
            if (distance > 10.0) {
                angle = mathAtan2f(dx / distance, dz / distance) - (obj->trans.yaw & 0xFFFF) + 0x8000;
                WRAP_ANGLE(angle);
                if (angle > 0 && angle < 16) {
                    angle = 16;
                }
                obj->trans.yaw += tickEase(angle, 4);
                speed = -2.0f;
                if (angle > 0x800 || angle < -0x800) {
                    speed = -0.5f;
                }
                walker->speed += (speed - walker->speed) * tickShare(0.125f, updateRate);
                obj->velX = mathSinf(obj->trans.yaw) * walker->speed;
                obj->velZ = mathCosf(obj->trans.yaw) * walker->speed;
                walker->frame -= walker->speed * 2 * rate;
            } else {
                obj->prop0.i = TT_TURNS;
            }
            objectMove(obj, obj->velX * rate, obj->velY * rate, obj->velZ * rate);
            gameHoldPause(1);
            break;
        case TT_TURNS:
            cameraFlyOut();
            obj->animationId = 0;
            walker->frame += 3.0 * rate;
            angle = racerObj->trans.yaw - (obj->trans.yaw & 0xFFFF) + 0x8000;
            WRAP_ANGLE(angle);
            if (angle > 0 && angle < 16) {
                angle = 16;
            }
            obj->trans.yaw += tickEase(angle, 4);
            obj->velX = followSpeed(dx, updateRate);
            obj->velZ = followSpeed(dz, updateRate);
            if (angle < 0x500 && angle > -0x500) {
                obj->prop0.i = TT_TALKS;
                timekeeperSpeak(SOUND_HELLO, 1);
            }
            objectMove(obj, obj->velX * rate, obj->velY * rate, obj->velZ * rate);
            break;
        case TT_TALKS:
            obj->velX = followSpeed(dx, updateRate);
            obj->velZ = followSpeed(dz, updateRate);
            obj->animationId = 1;
            walker->frame += rate * 1.0;
            cameraFlyOut();
            if (result == MENU_CLOSED) {
                obj->prop0.i = TT_LEAVES;
                if (timeTrialIsChosen()) {
                    timekeeperSpeak(SOUND_GOODBYE_A, 1);
                } else {
                    timekeeperSpeak(SOUND_GOODBYE_B, 1);
                }
                fogChange(0, walker->fogR, walker->fogG, walker->fogB, walker->fogNear, walker->fogFar, 180);
                musicPlay(header->music);
                musicSetChannels(header->instruments);
                racer->vehicleSound = vehicleSoundNew(racer->characterId, racer->vehicle);
            }
            obj->prop1.i = 180;
            objectMove(obj, obj->velX * rate, obj->velY * rate, obj->velZ * rate);
            break;
        case TT_LEAVES:
            walker->frame += rate * 1.0;
            cameraFlyOut();
            if (obj->prop1.i < 140) {
                obj->prop1.i += 60;
                obj->prop0.i = TT_WALKS;
                obj->animationId = 0;
            }
            break;
        default:
            obj->animationId = 0;
            walker->speed = 0.0f;
            if (walker->nodes[1] == NO_NODE) {
                walker->nodes[1] = nodeNearest(obj->trans.x, obj->trans.y, obj->trans.z, 0);
                if (walker->nodes[1] != NO_NODE) {
                    walker->nodes[2] = nodeNext(walker->nodes[1], -1, 0);
                    walker->nodes[3] = nodeNext(walker->nodes[2], walker->nodes[1], 0);
                    walker->nodes[4] = nodeNext(walker->nodes[3], walker->nodes[2], 0);
                    walker->nodes[0] = walker->nodes[1];
                }
            } else {
                speed = nodePathMove(walker, obj, rate, 1.0f, 0);
                walker->frame += speed * 1.5;
            }
            break;
    }
    obj->trans.y = y;
    result = surfaceHeightsAt(obj->cell, obj->trans.x, obj->trans.z, &surfaces);
    if (result != 0) {
        for (result--; result >= 0; result--) {
            if (surfaces[result]->surface != SURFACE_WATER && surfaces[result]->surface != SURFACE_WATER_BLOCK &&
                surfaces[result]->normalY > 0.0) {
                obj->trans.y = surfaces[result]->y;
            }
        }
    }
    obj->trans.pitch = 0;
    obj->trans.roll = 0;
    if (obj->prop0.i != TT_WALKS) {
        gTalkerHeight = obj->trans.y;
    }
    obj->animFrame = walker->frame * 1.0;
    objectFixAnimation(obj);
    if (obj->prop1.i > 0) {
        obj->prop1.i -= updateRate;
    } else {
        obj->prop1.i = 0;
    }
}

/* @implements 0x80036BCC us timekeeperSpeak
   WHAT IT DOES: lets the stopwatch man say something
   HOW: with bit 0 of the second argument what he says now is cut off, else the new sound is
   dropped while he speaks
   WAITS: no
   entry: the sound, whether to cut off; exit: gTimekeeperVoice the sound's handle */
void timekeeperSpeak(u16 soundId, s32 stop) {
    if (gTimekeeperVoice != NULL && (stop & 1)) {
        soundStop(gTimekeeperVoice);
        gTimekeeperVoice = NULL;
    }
    if (gTimekeeperVoice == NULL) {
        soundPlay(soundId, &gTimekeeperVoice);
    }
}
