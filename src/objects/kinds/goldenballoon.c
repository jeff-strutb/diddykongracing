/* goldenballoon.c: the gate that fills up a racer's bananas, and the golden balloon.
 */
#include "gamestate.h"
#include "kinds.h"

#define SOUND_BANANA 34
#define SOUND_GOLDEN_BALLOON 573
#define VOICE_ALL_BANANAS 123           /* and the character's number */
#define MAX_BANANAS 10

#define START_WORD (*(u32 *) 0xA0000284) /* a word of the program's start in the cartridge */
#define START_WORD_VALUE 0x240B17D7

extern s32 osTvType;                  /* the television's kind: 0 is PAL */

GameState *gameStateGet(void);
Object **racersGet(s32 *count);
f32 sqrtf(f32 x);
void soundPointPlay(u16 soundId, f32 x, f32 y, f32 z, u8 kind, void **handle);
void soundPlayAt(u16 soundId, f32 x, f32 y, f32 z, void **handle);
s32 doorAdd(Object *obj);
void doorSet(Object *obj, s32 number);
void debugPrintf(const char *format, ...);
void emittersUpdate(Object *obj, s32 updateRate);
void objectFree(Object *obj);
s32 nodeNearest(f32 x, f32 y, f32 z, s32 kind);
s32 nodeNext(s32 node, s32 from, s32 choice);
void nodePathMove(Walker *walk, Object *obj, f32 updateRateF, f32 speed, s32 kind);

/* @implements 0x8003B174 us bananaGateUpdate
   WHAT IT DOES: gives a racer who goes through the gate his ten bananas
   HOW: he is in the radius, not too high or low, and behind the gate's plane
   WAITS: no
   entry: the object, the frame's ticks; exit: the racers' bananas */
void bananaGateUpdate(Object *obj, s32 updateRate) {
    Gate *gate;
    s32 i;
    s32 count;
    Object **racers;
    Object *racerObj;
    Racer *racer;
    f32 radius;
    f32 half;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 side;

    gate = obj->data.any;
    if (obj->interaction->distance < gate->radius) {
        radius = gate->radius;
        racers = racersGet(&count);
        for (i = 0; i < count; i++) {
            racerObj = racers[i];
            racer = racerObj->data.racer;
            half = radius * 0.5;
            dy = racerObj->trans.y - obj->trans.y;
            if (dy < half && -half < dy) {
                dx = racerObj->trans.x - obj->trans.x;
                dz = racerObj->trans.z - obj->trans.z;
                if (sqrtf(dx * dx + dy * dy + dz * dz) < radius) {
                    side = gate->normalX * racerObj->trans.x + gate->normalZ * racerObj->trans.z + gate->distance;
                    if (side < 0.0f) {
                        if (racer->bananas < MAX_BANANAS) {
                            racer->bananas = MAX_BANANAS;
                            soundPointPlay(SOUND_BANANA, racerObj->trans.x, racerObj->trans.y, racerObj->trans.z, 4, NULL);
                            soundPlayAt(racer->characterId + VOICE_ALL_BANANAS, racerObj->trans.x, racerObj->trans.y,
                                          racerObj->trans.z, NULL);
                        }
                    }
                }
            }
        }
    }
}

/* @implements 0x8003B368 us goldenBalloonInit
   WHAT IT DOES: sets up a golden balloon
   HOW: takes its number in the level; one of a world waits until that world's bit is set
   WAITS: no
   entry: the object, its entry; exit: prop0: 1 while it is hidden */
void goldenBalloonInit(Object *obj, GoldenBalloonEntry *entry) {
    Walker *walk;
    f32 scale;

    if (entry->number == -1) {
        entry->number = doorAdd(obj);
    } else {
        doorSet(obj, entry->number);
    }
    if (entry->number == -1) {
        debugPrintf("Illegal door no!!!\n");
    }
    obj->interaction->flags = HIT_NEAR;
    obj->interaction->type = 4;
    obj->interaction->hitboxRadius = 20;
    obj->interaction->weight = 0;
    scale = entry->scale & 0xFF;
    if (scale < 10.0f) {
        scale = 10.0f;
    }
    scale /= 64;
    obj->trans.scale = obj->header->scale * scale;
    walk = obj->data.any;
    walk->nodes[1] = NO_NODE;
    walk->pathDistance = 0.0f;
    obj->prop0.i = 0;
    if (entry->cutscene != 0) {
        if (gameStateGet()->challengeFlags & (1 << (entry->cutscene + 2))) {
            obj->prop0.i = 0;
        } else {
            obj->prop0.i = 1;
        }
    }
}

/* @implements 0x8003B4BC us goldenBalloonUpdate
   WHAT IT DOES: moves a golden balloon along the nodes until the player takes it
   HOW: counts it for the world and for all, sets its bit in the level's flags and bursts for 16
   ticks; it cannot be taken when a word of the cartridge is not the ROM's own
   WAITS: no
   entry: the object, the frame's ticks; exit: the game's state */
void goldenBalloonUpdate(Object *obj, s32 updateRate) {
    s32 bit;
    GameState *state;
    GoldenBalloonEntry *entry;
    Object *racerObj;
    Racer *racer;
    Walker *walk;
    f32 speed;
    s32 isCopy;
    f32 updateRateF;
    s32 step;

    updateRateF = updateRate;
    if (osTvType == 0) {
        updateRateF *= 1.2;
    }
    isCopy = FALSE;
    if (START_WORD != START_WORD_VALUE) {
        isCopy = TRUE;
    }
    state = gameStateGet();
    entry = (GoldenBalloonEntry *) obj->entry;
    bit = 0x10000 << entry->number;
    if (state->courseFlags[state->level] & bit) {
        if (obj->prop1.i > 0) {
            obj->particleFlags = 2;
            emittersUpdate(obj, updateRate);
            obj->prop1.i -= updateRate;
        } else {
            objectFree(obj);
        }
        return;
    }
    obj->trans.flags |= OBJECT_HIDDEN;
    if (obj->prop0.i == 0) {
        obj->trans.flags &= ~OBJECT_HIDDEN;
        step = updateRate * 2;
        if (obj->opacity < 255 - step) {
            obj->opacity += step;
        } else {
            obj->opacity = 255;
        }
        if (obj->interaction->distance < 45 && !isCopy) {
            racerObj = obj->interaction->obj;
            if (racerObj != NULL && racerObj->header->behaviorId == KIND_RACER) {
                racer = racerObj->data.racer;
                if (racer->playerIndex == 0) {
                    state->balloons[state->world]++;
                    if (state->world != 0) {
                        state->balloons[0]++;
                    }
                    state->courseFlags[state->level] |= bit;
                    if (racer->playerIndex == 1);    /* a test that left no code */
                    soundPlayAt(SOUND_GOLDEN_BALLOON, obj->trans.x, obj->trans.y, obj->trans.z, NULL);
                    obj->prop1.i = 16;
                    obj->particleFlags = 2;
                    obj->trans.flags |= OBJECT_HIDDEN;
                    emittersUpdate(obj, updateRate);
                }
            }
        }
        walk = obj->data.any;
        obj->animationId = 0;
        walk->speed = 0.0f;
        if (obj->opacity < 255) {
            speed = 0.0f;
        } else {
            speed = 1.0f;
        }
        if (walk->nodes[1] == NO_NODE) {
            walk->nodes[1] = nodeNearest(obj->trans.x, obj->trans.y, obj->trans.z, 0);
            if (walk->nodes[1] != NO_NODE) {
                walk->nodes[2] = nodeNext(walk->nodes[1], -1, 0);
                walk->nodes[3] = nodeNext(walk->nodes[2], walk->nodes[1], 0);
                walk->nodes[4] = nodeNext(walk->nodes[3], walk->nodes[2], 0);
                walk->nodes[0] = walk->nodes[1];
            }
        } else {
            nodePathMove(walk, obj, updateRateF, speed, 0);
        }
    }
}
