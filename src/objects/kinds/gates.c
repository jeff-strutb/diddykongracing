/* gates.c: places of a level that notice a racer: points with a text, exits, the gates where the
 * vehicle changes and those of kind 41, with the camera, start and checkpoint places that only
 * keep their entry's numbers.
 */
#include "kinds.h"
#include "gamestate.h"
#include "racepath.h"

#define RUMBLE_CHANGE 8
#define VEHICLE_PLANE_LOOP 4            /* a gate's vehicle: the racer follows the nodes */
#define BALLOONS_FOR_BOSS 8

void objectsSetNew(void);
Object **racersGet(s32 *count);
s32 nodeNearest(f32 x, f32 y, f32 z, s32 kind);
Object *nodeGet(s32 node);
u32 joypadNew(s32 player);
GameState *gameStateGet(void);
f32 mathSinf(s16 angle);
f32 mathCosf(s16 angle);
void rumbleStart(s16 player, u8 effect);
void textboxShow(s32 textId);
f32 sqrtf(f32 x);

/* @implements 0x80038854 us infoPointInit
   WHAT IT DOES: sets a point with a text up
   HOW: one that is seen is solid; radius and text go into one word
   WAITS: no
   entry: the object, its entry; exit: interaction, yaw, prop0 radius << 16 | text, prop1 seen */
void infoPointInit(Object *obj, InfoPointEntry *entry) {
    if (entry->visible) {
        obj->interaction->flags = HIT_FAR | HIT_PUSHED;
    } else {
        obj->interaction->flags = HIT_FAR | HIT_NEAR;
    }
    obj->interaction->type = HIT_BALL;
    obj->interaction->hitboxRadius = 15;
    obj->interaction->weight = 0;
    obj->prop0.i = entry->textId | (entry->radius << 16);
    obj->prop1.i = entry->visible;
    obj->trans.yaw = entry->yaw << 10;
}

/* @implements 0x800388D4 us infoPointLoop
   WHAT IT DOES: shows the text when a player near it presses Z
   HOW: the radius is in the interaction's far units
   WAITS: no
   entry: the object, frames; exit: flags, the text box */
void infoPointLoop(Object *obj, s32 updateRate) {
    Object *racerObj;
    Racer *racer;

    if (obj->prop1.i == 0) {
        obj->trans.flags |= OBJECT_HIDDEN;
    } else {
        obj->trans.flags &= ~OBJECT_HIDDEN;
    }
    if (obj->interaction->distance < ((obj->prop0.i >> 16) & 0xFF)) {
        racerObj = obj->interaction->obj;
        if (racerObj->header->behaviorId == KIND_RACER) {
            racer = racerObj->data.racer;
            if (racer->playerIndex != -1 && (joypadNew(racer->playerIndex) & BUTTON_Z)) {
                textboxShow(obj->prop0.i & 0xFF);
            }
        }
    }
}

/* @implements 0x80038E3C us exitInit
   WHAT IT DOES: sets an exit up
   HOW: a plane through its place, facing as the entry turns it, and a radius
   WAITS: no
   entry: the object, its entry; exit: the gate's data, scale, yaw, interaction */
void exitInit(Object *obj, ExitEntry *entry) {
    f32 scale;
    Gate *gate;

    scale = entry->radius & 0xFF;
    if (scale < 5) {
        scale = 5;
    }
    scale /= 128;
    obj->trans.scale = scale;
    gate = obj->data.any;
    obj->trans.yaw = (entry->yaw & 0xFF) << 10;
    gate->normalX = mathSinf(obj->trans.yaw);
    gate->normalY = 0.0f;
    gate->normalZ = mathCosf(obj->trans.yaw);
    gate->distance = -(gate->normalX * obj->trans.x + gate->normalZ * obj->trans.z);
    gate->radius = entry->radius;
    gate->kind.exit = entry->kind;
    obj->interaction->flags = HIT_NEAR;
    obj->interaction->type = HIT_BALL;
    obj->interaction->hitboxRadius = entry->radius;
    obj->interaction->weight = 0;
}

/* @implements 0x80038F58 us exitLoop
   WHAT IT DOES: takes a player who drives through the exit out of the level
   HOW: an exit of kind 0 is shut with exactly 8 of the world's balloons, one of kind 1 with fewer
   than 8: the two ways to the world's boss
   WAITS: no
   entry: the object, frames; exit: door the exit, doorTime the time until he leaves */
void exitLoop(Object *obj, s32 updateRate) {
    f32 dx;
    f32 dy;
    s32 count;
    f32 dz;
    f32 distance;
    f32 radius;
    s32 open;
    s32 i;
    Racer *racer;
    Object *racerObj;
    Object **racers;
    Gate *gate;
    GameState *state;

    gate = obj->data.any;
    open = TRUE;
    state = gameStateGet();
    if (gate->kind.exit == 0 && state->balloons[state->world] == BALLOONS_FOR_BOSS) {
        open = FALSE;
    }
    if (gate->kind.exit == 1 && state->balloons[state->world] < BALLOONS_FOR_BOSS) {
        open = FALSE;
    }
    if (open && obj->interaction->distance < gate->radius) {
        radius = gate->radius;
        racers = racersGet(&count);
        for (i = 0; i < count; i++) {
            racerObj = racers[i];
            racer = racerObj->data.racer;
            if (racer->playerIndex != -1 && racer->door == 0) {
                dx = racerObj->trans.x - obj->trans.x;
                dy = racerObj->trans.y - obj->trans.y;
                dz = racerObj->trans.z - obj->trans.z;
                distance = sqrtf(dx * dx + dy * dy + dz * dz);
                if (distance < radius) {
                    distance = gate->normalX * racerObj->trans.x + gate->normalZ * racerObj->trans.z + gate->distance;
                    if (distance < 0.0f) {
                        racer->door = (s32) obj;
                        racer->doorTime = -120;
                    }
                }
            }
        }
    }
}

/* @implements 0x80039160 us cameraControlInit
   WHAT IT DOES: keeps the number of a camera's place
   HOW: and asks for the lists of the map's places to be made again
   WAITS: no
   entry: the object, its entry; exit: prop0 */
void cameraControlInit(Object *obj, ByteEntry *entry) {
    obj->prop0.i = entry->value;
    objectsSetNew();
}

/* @implements 0x80039184 us cameraControlLoop
   WHAT IT DOES: nothing
   HOW: the camera looks for the place itself
   WAITS: no
   entry: the object, frames; exit: nothing */
void cameraControlLoop(Object *obj, s32 updateRate) {
}

/* @implements 0x80039190 us setupPointInit
   WHAT IT DOES: keeps the numbers of a place where a racer starts
   HOW: from the entry
   WAITS: no
   entry: the object, its entry; exit: prop0 the racer, prop1 the entrance, yaw */
void setupPointInit(Object *obj, SetupPointEntry *entry) {
    obj->prop0.i = entry->index;
    obj->prop1.i = entry->entrance;
    obj->trans.yaw = (entry->yaw & 0xFF) << 10;
}

/* @implements 0x800391BC us setupPointLoop
   WHAT IT DOES: nothing
   HOW: the start of the race looks for the place itself
   WAITS: no
   entry: the object, frames; exit: nothing */
void setupPointLoop(Object *obj, s32 updateRate) {
}

/* @implements 0x8003ACBC us checkpointInit
   WHAT IT DOES: sets a checkpoint's size and turn
   HOW: and asks for the list of checkpoints to be made again
   WAITS: no
   entry: the object, its entry, not 0 when it was made before; exit: scale and yaw */
void checkpointInit(Object *obj, CheckpointEntry *entry, s32 again) {
    f32 scale;

    scale = entry->scale & 0xFF;
    if (scale < 5) {
        scale = 5;
    }
    scale /= 64;
    obj->trans.scale = scale;
    obj->trans.yaw = (entry->yaw & 0xFF) << 10;
    objectsSetNew();
}

/* @implements 0x8003AD28 us checkpointLoop
   WHAT IT DOES: nothing
   HOW: the racers read the list of checkpoints
   WAITS: no
   entry: the object, frames; exit: nothing */
void checkpointLoop(Object *obj, s32 updateRate) {
}

/* @implements 0x8003AD34 us vehicleGateInit
   WHAT IT DOES: sets a gate up in which the vehicle changes
   HOW: as an exit
   WAITS: no
   entry: the object, its entry; exit: the gate's data, scale, yaw, interaction */
void vehicleGateInit(Object *obj, GateEntry *entry) {
    f32 scale;
    Gate *gate;

    scale = entry->radius & 0xFF;
    if (scale < 5) {
        scale = 5;
    }
    scale /= 128;
    obj->trans.scale = scale;
    gate = obj->data.any;
    obj->trans.yaw = (entry->yaw & 0xFF) << 10;
    gate->normalX = mathSinf(obj->trans.yaw);
    gate->normalY = 0.0f;
    gate->normalZ = mathCosf(obj->trans.yaw);
    gate->distance = -(gate->normalX * obj->trans.x + gate->normalZ * obj->trans.z);
    gate->radius = entry->radius;
    gate->kind.vehicle = entry->kind;
    obj->interaction->flags = HIT_NEAR;
    obj->interaction->type = HIT_BALL;
    obj->interaction->hitboxRadius = entry->radius;
    obj->interaction->weight = 0;
}

/* @implements 0x8003AE50 us vehicleGateLoop
   WHAT IT DOES: gives a racer that goes through the gate its vehicle
   HOW: 0 gives the one from before back; 4 lets the racer follow the nodes from the nearest one
   WAITS: no
   entry: the object, frames; exit: vehicle the vehicle, gateYaw the gate's yaw, for 4
   loopNode the node */
void vehicleGateLoop(Object *obj, s32 updateRate) {
    f32 dx;
    f32 dy;
    s32 count;
    f32 dz;
    f32 distance;
    f32 radius;
    Gate *gate;
    s32 i;
    Racer *racer;
    Object *racerObj;
    Object **racers;
    s32 node;

    gate = obj->data.any;
    if (obj->interaction->distance < gate->radius) {
        radius = gate->radius;
        racers = racersGet(&count);
        for (i = 0; i < count; i++) {
            racerObj = racers[i];
            racer = racerObj->data.racer;
            if (racer->vehicle != gate->kind.vehicle) {
                dx = racerObj->trans.x - obj->trans.x;
                dy = racerObj->trans.y - obj->trans.y;
                dz = racerObj->trans.z - obj->trans.z;
                distance = sqrtf(dx * dx + dy * dy + dz * dz);
                if (distance < radius) {
                    distance = gate->normalX * racerObj->trans.x + gate->normalZ * racerObj->trans.z + gate->distance;
                    if (distance < 0.0f) {
                        racer->airState = 0;
                        if (gate->kind.vehicle == 0) {
                            racer->vehicle = racer->vehicleBefore;
                        } else {
                            racer->vehicle = gate->kind.vehicle;
                        }
                        if (gate->kind.vehicle == VEHICLE_PLANE_LOOP) {
                            if (racer->finished == 0) {
                                rumbleStart(racer->playerIndex, RUMBLE_CHANGE);
                            }
                            node = nodeNearest(racerObj->trans.x, racerObj->trans.y, racerObj->trans.z, 0);
                            if (node != NO_NODE) {
                                racer->loopNode = nodeGet(node);
                            } else {
                                racer->loopNode = NULL;
                            }
                            racer->markerOrLoopNode = NULL;
                            racer->loopTime = 0;
                        }
                        racer->gateYaw = obj->trans.yaw;
                    }
                }
            }
        }
    }
}

/* @implements 0x8003B058 us bonusGateInit
   WHAT IT DOES: sets a gate of kind 41 up
   HOW: as an exit
   WAITS: no
   entry: the object, its entry; exit: the gate's data, scale, yaw, interaction */
void bonusGateInit(Object *obj, GateEntry *entry) {
    f32 scale;
    Gate *gate;

    scale = entry->radius & 0xFF;
    if (scale < 5) {
        scale = 5;
    }
    scale /= 128;
    obj->trans.scale = scale;
    gate = obj->data.any;
    obj->trans.yaw = (entry->yaw & 0xFF) << 10;
    gate->normalX = mathSinf(obj->trans.yaw);
    gate->normalY = 0.0f;
    gate->normalZ = mathCosf(obj->trans.yaw);
    gate->distance = -(gate->normalX * obj->trans.x + gate->normalZ * obj->trans.z);
    gate->radius = entry->radius;
    gate->kind.vehicle = entry->kind;
    obj->interaction->flags = HIT_NEAR;
    obj->interaction->type = HIT_BALL;
    obj->interaction->hitboxRadius = entry->radius;
    obj->interaction->weight = 0;
}
