/* doors.c: what opens: the doors that count balloons or keys, the clock man's door, the triggers
 * that set a bit of the level's flags, and the bridges with their switches.
 */
#include "gamestate.h"
#include "kinds.h"

#define SOUND_DOOR 546
#define SOUND_RAMP 585
#define MUSIC_DOOR 17                   /* the short tune when a door will not open */
#define TUNE_CHANNEL_LOUD 16

#define OBJECT_LEVEL_DOOR 25
#define OBJECT_WORLD_GATE 135
#define OBJECT_BOSS_DOOR 215

#define VEHICLE_CAR 1                   /* bits of an entry's vehicles */
#define VEHICLE_HOVER 2
#define VEHICLE_PLANE 4

#define ALL_BALLOONS 47
#define BATTLE 5                        /* the level's race type */

#define DOOR_BY_NEARNESS 1              /* DoorState.flags */
#define DOOR_GOES_UP 2
#define OPENS 1
#define SHUTS -1

#define BRIDGE_BY_NEARNESS 0
#define BRIDGE_BY_VEHICLE 2
#define BRIDGE_RAMP 3
#define RAMP_DOWN -4864

extern s32 osTvType;                  /* the television's kind: 0 is PAL */
extern s8 gTTDoorPictures0[8];                /* by the clock man's amulet pieces: the left half's picture */
extern s8 gTTDoorPictures1[8];                /* the right half's */

GameState *gameStateGet(void);
Object **racersGet(s32 *count);
Object *racerGet(s32 index);
f32 sqrtf(f32 x);
f32 mathSinf(s16 angle);
f32 mathCosf(s16 angle);
s32 doorAdd(Object *obj);
void doorSet(Object *obj, s32 number);
void debugPrintf(const char *format, ...);
s32 textboxState(void);
void textboxSetNumber(s32 number);
void textboxShow(u16 text);
void musicFade(s32 step);
void jingleSetVoiceLimit(u8 channel);
void jinglePlayLocked(u8 tune);
s32 jingleGetLocked(void);
void lineJinglesStop(void);
void lineJinglesAllow(void);
s32 doorsAreHeldOpen(void);
void soundPointPlay(u16 soundId, f32 x, f32 y, f32 z, u8 kind, void **handle);
void soundPointStop(void *handle);
u8 levelGetType(void);
void actorStartTrack(s32 animation);
void kind39GetPlace(s32 switchId, f32 *x, f32 *y, f32 *z);
s32 countdownTick(s32 switchId);
void countdownStart(s32 switchId);

/* @implements 0x8003B7CC us doorInit
   WHAT IT DOES: sets up a door
   HOW: takes its number in the level; prop0 is the angle it has shut, prop1 open
   WAITS: no
   entry: the object, its entry; exit: the door's state */
void doorInit(Object *obj, DoorEntry *entry) {
    DoorState *door;
    f32 scale;

    door = obj->data.any;
    if (entry->number == -1) {
        entry->number = doorAdd(obj);
    } else {
        doorSet(obj, entry->number);
    }
    door->number = entry->number;
    door->flags = entry->flags;
    door->balloonsCopy = entry->balloons;
    door->balloons = entry->balloons;
    door->radius = entry->radius;
    if (door->number == -1) {
        debugPrintf("Illegal door no!!!\n");
    }
    obj->modelIndex = entry->model;
    obj->trans.yaw = (entry->closedAngle & 0x3F) << 10;
    door->y = obj->trans.y;
    door->musicTimer = 0;
    obj->prop0.i = obj->trans.yaw;
    obj->prop1.i = (entry->openAngle & 0x3F) << 10;
    scale = entry->scale & 0xFF;
    if (scale < 10.0f) {
        scale = 10.0f;
    }
    scale /= 64;
    obj->trans.scale = obj->header->scale * scale;
    door->text = entry->text;
    door->key = entry->key;
    obj->interaction->flags = HIT_PUSHED | HIT_FAR;
    obj->interaction->type = HIT_FACES;
    obj->interaction->hitboxRadius = 20;
    obj->interaction->weight = 0;
    if (obj->modelIndex >= obj->header->numberOfModelIds) {
        obj->modelIndex = 0;
    }
}

/* @implements 0x8003B988 us doorUpdate
   WHAT IT DOES: opens and shuts a door, and says why it stays shut
   HOW: it may open when its bit is set in the level's flags; the balloons or the key set that bit.
   It turns or goes up, and a racer in the wrong vehicle keeps it shut
   WAITS: no
   entry: the object, the frame's ticks; exit: the door, the level's flags */
void doorUpdate(Object *obj, s32 updateRate) {
    s32 levelFlags;
    s32 moved;
    s32 bit;
    s32 distance;
    s32 vehicle;
    s16 turn;
    DoorState *door;
    GameState *state;
    Object *racerObj;
    Racer *racer;
    DoorEntry *entry;
    f32 updateRateF;

    entry = (DoorEntry *) obj->entry;
    updateRateF = updateRate;
    if (osTvType == 0) {
        updateRateF *= 1.2;
    }
    state = gameStateGet();
    levelFlags = state->courseFlags[state->level];
    door = obj->data.any;
    if (door->number >= 0) {
        bit = 0x10000 << door->number;
        distance = obj->interaction->distance;
        if (!(door->flags & DOOR_BY_NEARNESS)) {
            distance = 0;
        }
        if (!(levelFlags & bit) && obj->interaction->distance < door->radius) {
            racerObj = obj->interaction->obj;
            if (racerObj != NULL && racerObj->header->behaviorId == KIND_RACER) {
                racer = racerObj->data.racer;
                if (racer->playerIndex != -1 && racerObj == ((ObjectContact *) obj->collision)->obj) {
                    if (door->text != -1 && textboxState() == 0 && door->textTimer == 0) {
                        musicFade(-8);
                        door->musicTimer = 140;
                        jingleSetVoiceLimit(TUNE_CHANNEL_LOUD);
                        lineJinglesStop();
                        jinglePlayLocked(MUSIC_DOOR);
                        textboxSetNumber(door->balloons);
                        textboxShow((u8) door->text);
                    }
                    door->textTimer = 300;
                }
                if (textboxState() != 0) {
                    door->textTimer = 300;
                }
            }
        }
        if (door->musicTimer != 0 && jingleGetLocked() == 0) {
            if (updateRate < door->musicTimer) {
                door->musicTimer -= updateRate;
            } else {
                door->musicTimer = 0;
                musicFade(8);
                jingleSetVoiceLimit(6);
                lineJinglesAllow();
            }
        }
        if (door->textTimer > 0) {
            door->textTimer -= updateRate;
        } else {
            door->textTimer = 0;
        }
        vehicle = 0;
        if (obj->interaction->distance < door->radius) {
            racerObj = obj->interaction->obj;
            if (racerObj != NULL && racerObj->header->behaviorId == KIND_RACER) {
                racer = racerObj->data.racer;
                switch (racer->vehicle) {
                    default:
                        vehicle = VEHICLE_CAR;
                        break;
                    case 1:
                        vehicle = VEHICLE_HOVER;
                        break;
                    case 2:
                        vehicle = VEHICLE_PLANE;
                        break;
                }
            }
        }
        vehicle &= entry->vehicles;
        if (entry->common.objectId == OBJECT_WORLD_GATE || entry->common.objectId == OBJECT_BOSS_DOOR) {
            if (doorsAreHeldOpen()) {
                distance = 0;
            }
        }
        if (door->moving == 0) {
            if (vehicle == 0 && (levelFlags & bit) && distance < door->radius) {
                door->moving = OPENS;
            } else if (door->radius + 10 < distance) {
                door->moving = SHUTS;
            }
        }
        moved = FALSE;
        if (door->flags & DOOR_GOES_UP) {
            if ((levelFlags & bit) && entry->common.objectId == OBJECT_LEVEL_DOOR) {
                if (state->courseFlags[entry->level] & 2) {
                    if (state->world == 5 || (state->bosses & (1 << state->world))) {
                        door->balloons = entry->balloonsAgain;
                        if (door->balloons >= 10) {
                            obj->modelIndex = 3;
                        } else {
                            obj->modelIndex = 2;
                        }
                    } else {
                        obj->modelIndex = 0;
                    }
                }
                if (state->courseFlags[entry->level] & 4) {
                    obj->modelIndex = 1;
                }
            }
            if (door->moving == OPENS) {
                if (obj->trans.y < door->y + 130.0) {
                    obj->trans.y += updateRateF * 2.0;
                    moved = TRUE;
                }
            } else if (door->moving == SHUTS) {
                if (door->y < obj->trans.y) {
                    obj->trans.y -= updateRateF * 2.0;
                    moved = TRUE;
                }
            }
        } else {
            if (entry->common.objectId == OBJECT_BOSS_DOOR) {
                obj->modelIndex = 0;
                if ((state->bosses & (1 << state->world)) && state->balloons[state->world] == 8) {
                    obj->modelIndex = 1;
                }
                if (state->bosses & (1 << (state->world + 6))) {
                    obj->modelIndex = 2;
                }
                if (state->world == 5 && obj->modelIndex < 2) {
                    obj->modelIndex++;
                }
            }
            turn = 0;
            if (door->moving == OPENS) {
                turn = obj->trans.yaw - obj->prop1.i;
            } else if (door->moving == SHUTS) {
                turn = obj->trans.yaw - obj->prop0.i;
            }
            turn >>= 3;
            if (turn > 512) {
                turn = 512;
            }
            if (turn < -512) {
                turn = -512;
            }
            obj->trans.yaw -= turn;
            if (turn != 0) {
                moved = TRUE;
            }
        }
        if (moved) {
            if (door->sound == NULL) {
                soundPointPlay(SOUND_DOOR, obj->trans.x, obj->trans.y, obj->trans.z, 1, &door->sound);
            }
        } else {
            door->moving = 0;
            if (door->sound != NULL) {
                soundPointStop((void *) (s32) door->sound);
                door->sound = NULL;
            }
        }
        if (door->key >= 0) {
            vehicle = 1 << door->key;   /* here the bit of its key */
            if (state->keys & vehicle) {
                state->courseFlags[state->level] |= bit;
            }
        } else if (entry->ofWorld == 0) {
            if (state->balloons[0] >= door->balloons) {
                state->courseFlags[state->level] |= bit;
            } else {
                state->courseFlags[state->level] &= ~bit;
            }
        } else {
            if (state->balloons[state->world] >= door->balloons) {
                state->courseFlags[state->level] |= bit;
            } else {
                state->courseFlags[state->level] &= ~bit;
            }
        }
    }
    obj->interaction->distance = 255;
    obj->interaction->obj = NULL;
    obj->interaction->flags &= ~HIT_TOUCHED;
    ((ObjectContact *) obj->collision)->obj = NULL;
}

/* @implements 0x8003C1E0 us ttDoorInit
   WHAT IT DOES: sets up one half of the clock man's door
   HOW: as doorInit, without a number
   WAITS: no
   entry: the object, its entry; exit: the door's state */
void ttDoorInit(Object *obj, TTDoorEntry *entry) {
    DoorState *door;
    f32 scale;

    obj->modelIndex = 0;
    door = obj->data.any;
    obj->trans.yaw = (entry->closedAngle & 0x3F) << 10;
    door->flags = entry->side;
    door->text = entry->text;
    door->y = obj->trans.y;
    door->musicTimer = 0;
    door->radius = entry->radius;
    obj->prop0.i = obj->trans.yaw;
    obj->prop1.i = (entry->openAngle & 0x3F) << 10;
    scale = entry->scale & 0xFF;
    if (scale < 10.0f) {
        scale = 10.0f;
    }
    scale /= 64;
    obj->trans.scale = obj->header->scale * scale;
    obj->interaction->flags = HIT_PUSHED | HIT_FAR;
    obj->interaction->type = HIT_FACES;
    obj->interaction->hitboxRadius = 20;
    obj->interaction->weight = 0;
    if (obj->modelIndex >= obj->header->numberOfModelIds) {
        obj->modelIndex = 0;
    }
}

/* @implements 0x8003C2E4 us ttDoorUpdate
   WHAT IT DOES: opens and shuts one half of the clock man's door, and says why it stays shut
   HOW: it wants the four pieces of his amulet and 47 balloons
   WAITS: no
   entry: the object, the frame's ticks; exit: the door */
void ttDoorUpdate(Object *obj, s32 updateRate) {
    GameState *state;
    DoorState *door;
    s32 moved;
    s16 turn;
    Object *racerObj;
    Racer *racer;

    door = obj->data.any;
    state = gameStateGet();
    if (door->flags == 0) {
        obj->modelIndex = gTTDoorPictures0[state->ttAmuletPieces];
    } else {
        obj->modelIndex = gTTDoorPictures1[state->ttAmuletPieces];
    }
    if (obj->interaction->distance < door->radius && (state->ttAmuletPieces < 4 || state->balloons[0] < ALL_BALLOONS)) {
        racerObj = obj->interaction->obj;
        if (racerObj != NULL && racerObj->header->behaviorId == KIND_RACER) {
            racer = racerObj->data.racer;
            if (racer->playerIndex != -1 && racerObj == ((ObjectContact *) obj->collision)->obj) {
                if (door->text != -1 && textboxState() == 0 && door->textTimer == 0) {
                    musicFade(-8);
                    door->musicTimer = 140;
                    jingleSetVoiceLimit(TUNE_CHANNEL_LOUD);
                    jinglePlayLocked(MUSIC_DOOR);
                    textboxShow((u8) door->text);
                }
                door->textTimer = 300;
            }
            if (textboxState() != 0) {
                door->textTimer = 300;
            }
        }
    }
    if (door->musicTimer != 0 && jingleGetLocked() == 0) {
        if (updateRate < door->musicTimer) {
            door->musicTimer -= updateRate;
        } else {
            door->musicTimer = 0;
            musicFade(8);
            jingleSetVoiceLimit(6);
        }
    }
    if (door->textTimer > 0) {
        door->textTimer -= updateRate;
    } else {
        door->textTimer = 0;
    }
    moved = TRUE;
    if (state->ttAmuletPieces >= 4 && obj->interaction->distance < door->radius && state->balloons[0] >= ALL_BALLOONS) {
        turn = obj->trans.yaw - obj->prop1.i;
    } else {
        turn = obj->trans.yaw - obj->prop0.i;
    }
    turn >>= 3;
    if (turn > 512) {
        turn = 512;
    }
    if (turn < -512) {
        turn = -512;
    }
    obj->trans.yaw -= turn;
    if (turn == 0) {
        moved = FALSE;
    }
    if (moved) {
        if (door->sound == NULL) {
            soundPointPlay(SOUND_DOOR, obj->trans.x, obj->trans.y, obj->trans.z, 1, &door->sound);
        }
    } else if (door->sound != NULL) {
        soundPointStop((void *) (s32) door->sound);
        door->sound = NULL;
    }
    obj->interaction->distance = 255;
    obj->interaction->obj = NULL;
    obj->interaction->flags &= ~HIT_TOUCHED;
    ((ObjectContact *) obj->collision)->obj = NULL;
}

/* @implements 0x8003C644 us triggerInit
   WHAT IT DOES: sets up a trigger
   HOW: a round gate with a plane, and a number in the level as a door has
   WAITS: no
   entry: the object, its entry; exit: the gate */
void triggerInit(Object *obj, TriggerEntry *entry) {
    f32 scale;
    Gate *gate;

    if (entry->number == -1) {
        entry->number = doorAdd(obj);
    } else {
        doorSet(obj, entry->number);
    }
    if (entry->number == -1) {
        debugPrintf("Illegal door no!!!\n");
    }
    scale = entry->radius & 0xFF;
    if (scale < 5.0f) {
        scale = 5.0f;
    }
    scale /= 128;
    gate = obj->data.any;
    obj->trans.scale = scale;
    obj->trans.yaw = (entry->angle & 0x3F) << 10;
    gate->normalX = mathSinf(obj->trans.yaw);
    gate->normalY = 0.0f;
    gate->normalZ = mathCosf(obj->trans.yaw);
    gate->distance = -(gate->normalX * obj->trans.x + gate->normalZ * obj->trans.z);
    gate->radius = entry->radius;
    gate->kind.flags = entry->flags;
    obj->interaction->flags = HIT_NEAR;
    obj->interaction->type = HIT_BALL;
    obj->interaction->hitboxRadius = entry->radius;
    obj->interaction->weight = 0;
}

/* @implements 0x8003C7A4 us triggerUpdate
   WHAT IT DOES: when a racer goes through, sets the trigger's bit in the level's flags, shows its
   text and starts its animation
   HOW: once only in a battle, else each time
   WAITS: no
   entry: the object, the frame's ticks; exit: the level's flags */
void triggerUpdate(Object *obj, s32 updateRate) {
    s32 i;
    Object **racers;
    s32 count;
    Object *racerObj;
    Racer *racer;
    f32 radius;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 side;
    Gate *gate;
    TriggerEntry *entry;
    GameState *state;
    s32 bit;
    s32 levelFlags;
    u8 raceType;

    entry = (TriggerEntry *) obj->entry;
    gate = obj->data.any;
    state = gameStateGet();
    levelFlags = state->courseFlags[state->level];
    raceType = levelGetType();
    if (entry->number >= 0) {
        bit = 0x10000 << entry->number;
        if (obj->interaction->distance < gate->radius) {
            if (raceType != BATTLE || !(levelFlags & bit)) {
                radius = gate->radius;
                racers = racersGet(&count);
                for (i = 0; i < count; i++) {
                    racerObj = racers[i];
                    racer = racerObj->data.racer;
                    if ((!(gate->kind.flags & 1) && racer->playerIndex == -1)
                        || (!(gate->kind.flags & 2) && racer->playerIndex != -1)) {
                        dx = racerObj->trans.x - obj->trans.x;
                        dy = racerObj->trans.y - obj->trans.y;
                        dz = racerObj->trans.z - obj->trans.z;
                        if (sqrtf(dx * dx + dy * dy + dz * dz) < radius) {
                            side = gate->normalX * racerObj->trans.x + gate->normalZ * racerObj->trans.z
                                   + gate->distance;
                            if (side < 0.0f) {
                                state->courseFlags[state->level] |= bit;
                                if (entry->text != 255) {
                                    textboxShow(entry->text);
                                }
                                if (entry->animation != 255) {
                                    actorStartTrack(entry->animation + 128);
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

/* @implements 0x8003C9EC us bridgeInit
   WHAT IT DOES: sets up a bridge or ramp
   HOW: keeps the height it has at rest
   WAITS: no
   entry: the object, its entry; exit: the bridge's state */
void bridgeInit(Object *obj, BridgeEntry *entry) {
    BridgeState *bridge;

    bridge = obj->data.any;
    obj->modelIndex = entry->model;
    obj->trans.yaw = (entry->angle & 0x3F) << 10;
    bridge->y = obj->trans.y;
    obj->interaction->flags = HIT_PUSHED | HIT_FAR;
    obj->interaction->type = HIT_FACES;
    obj->interaction->hitboxRadius = 20;
    obj->interaction->weight = 0;
    bridge->sound = NULL;
    if (obj->modelIndex >= obj->header->numberOfModelIds) {
        obj->modelIndex = 0;
    }
}

/* @implements 0x8003CA68 us bridgeUpdate
   WHAT IT DOES: moves a bridge up or down, or tips a ramp, while it is told to
   HOW: prop0 says so: somebody near, the player's vehicle, or the time since its switch was hit.
   Bug kept: a ramp at rest stops its sound each frame and never forgets it
   WAITS: no
   entry: the object, the frame's ticks; exit: the object */
void bridgeUpdate(Object *obj, s32 updateRate) {
    f32 updateRateF;
    f32 height;
    s32 vehicle;
    BridgeState *bridge;
    BridgeEntry *entry;
    Object *racerObj;
    Racer *racer;
    f32 x;
    f32 y;
    f32 z;
    f32 x2;
    f32 y2;
    f32 z2;

    bridge = obj->data.any;
    entry = (BridgeEntry *) obj->entry;
    updateRateF = updateRate;
    if (osTvType == 0) {
        updateRateF *= 1.2;
    }
    if (entry->mode != BRIDGE_RAMP) {
        if (obj->prop0.i != 0) {
            height = (f32) entry->height * 2.0;
            if (height > 0.0f) {
                if (obj->trans.y < bridge->y + height) {
                    obj->trans.y += updateRateF * 2;
                }
            } else {
                if (bridge->y + height < obj->trans.y) {
                    obj->trans.y -= updateRateF * 2;
                }
            }
        } else if (entry->radius > 0) {
            if (bridge->y < obj->trans.y) {
                obj->trans.y -= updateRateF * 2;
            }
        } else {
            if (obj->trans.y < bridge->y) {
                obj->trans.y += updateRateF * 2;
            }
        }
    } else {
        if (obj->prop0.i != 0) {
            if (obj->trans.pitch > RAMP_DOWN) {
                obj->trans.pitch -= updateRate * 45;
            }
            if (bridge->sound == NULL) {
                kind39GetPlace(entry->switchId, &x, &y, &z);
                soundPointPlay(SOUND_RAMP, x, y, z, 1, &bridge->sound);
            }
        } else if (obj->trans.pitch < 0) {
            obj->trans.pitch += updateRate * 40;
            if (bridge->sound == NULL) {
                kind39GetPlace(entry->switchId, &x2, &y2, &z2);
                soundPointPlay(SOUND_RAMP, x2, y2, z2, 1, &bridge->sound);
            }
        } else {
            obj->trans.pitch = 0;
            if (bridge->sound != NULL) {
                soundPointStop(bridge->sound);
            }
        }
    }
    switch (entry->mode) {
        case BRIDGE_BY_NEARNESS:
            obj->prop0.i = 0;
            if (obj->interaction->distance < entry->radius) {
                obj->prop0.i = 1;
            }
            break;
        case BRIDGE_BY_VEHICLE:
            obj->prop0.i = 1;
            racerObj = racerGet(0);
            if (racerObj != NULL) {
                racer = racerObj->data.racer;
                switch (racer->vehicle) {
                    default:
                        vehicle = VEHICLE_CAR;
                        break;
                    case 1:
                        vehicle = VEHICLE_HOVER;
                        break;
                    case 2:
                        vehicle = VEHICLE_PLANE;
                        break;
                }
                if (entry->vehicles & vehicle) {
                    obj->prop0.i = 0;
                }
            }
            break;
        default:
            if (countdownTick(entry->switchId)) {
                obj->prop0.i = entry->time * 2;
            }
            if (obj->prop0.i > 0) {
                obj->prop0.i -= updateRate;
            } else {
                obj->prop0.i = 0;
            }
            break;
    }
    obj->interaction->distance = 255;
    obj->interaction->obj = NULL;
    obj->interaction->flags &= ~HIT_TOUCHED;
}

/* @implements 0x8003CE64 us bridgeSwitchInit
   WHAT IT DOES: sets up the bell or switch of a bridge
   HOW: prop0 is the number the bridge has too
   WAITS: no
   entry: the object, its entry; exit: the object */
void bridgeSwitchInit(Object *obj, SwitchEntry *entry) {
    obj->interaction->flags = HIT_NEAR;
    obj->interaction->type = HIT_BALL;
    obj->interaction->hitboxRadius = 20;
    obj->interaction->weight = 0;
    obj->prop0.i = entry->switchId;
}

/* @implements 0x8003CEA0 us bridgeSwitchUpdate
   WHAT IT DOES: tells the bridge when somebody touches the switch
   HOW: by the distance
   WAITS: no
   entry: the object, the frame's ticks; exit: the switch's timer */
void bridgeSwitchUpdate(Object *obj, s32 updateRate) {
    if (obj->interaction->distance < 45) {
        countdownStart(obj->prop0.i);
    }
    obj->interaction->distance = 255;
}
