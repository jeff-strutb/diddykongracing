/* actorpath.c: moves the actors of the cutscenes. A track of keys (behaviour 49) makes an object and
 * leads it on a curve through the keys; each key says how fast, how it turns, what it plays and what
 * the screen does. Behind it the curve itself, through four numbers.
 */
#include "actor.h"
#include "racepath.h"
#include "testprint.h"

#define BEHAVIOR_RACE_SIGN 12           /* not made while gTimeTrialChosen is set */
#define BEHAVIOR_CAMERA 51
#define MODEL_3D 0
#define ACTOR_HIDDEN 0x4000             /* Object.trans.flags */
#define CURVE_POINTS 5                  /* four for the curve and one for its next piece */
#define MAX_TICKS 8
#define SPEED_UNIT 0.1

/* the tables of the ROM (assetGet) */
#define ASSET_FOGS 13
#define ASSET_FADE_COLOURS 14

/* ActorState.effect without its bit 7 */
#define EFFECT_NONE 127
#define EFFECT_FOG 8                    /* and above: the fog with this number, from 8 */
#define EFFECT_FLASH_GREY 7
#define EFFECT_FLASH 6
#define EFFECT_DONE 255
#define EFFECT_PASSES 0x80

#define BUTTON_A 0x8000
#define BUTTON_B 0x4000
#define BUTTON_START 0x1000

#define NO_TEXT 255
#define STOP_SOUND 255
#define STOP_MUSIC -2

typedef struct Fog {
    u8 near;                    /* 0x00  from 900 */
    u8 far;                     /* 0x01 */
    u8 r, g, b;                 /* 0x02 */
} Fog;

/* What the screen fades with */
typedef struct ScreenFade {
    u8 kind;                    /* 0x00 */
    u8 r, g, b;                 /* 0x01 */
    u16 time;                   /* 0x04 */
    u16 hold;                   /* 0x06 */
} ScreenFade;

extern s32 osTvType;                  /* 0: PAL */
extern s8 gActorSignalSlot;
extern s8 gActorSignals[2];
extern s8 gActorsRestart;                   /* all tracks start again */
extern s8 gActorPriority;
extern s8 gActorCameraCount;                   /* the cutscene cameras made */
extern s8 gActorsHold;
extern s8 gActorListId;
extern Object **gActorKeys;             /* the keys, by track and order */
extern s16 gActorKeyCount;
extern s16 gCutscene;                  /* the cutscene */
extern Object **gRacers;             /* the racers' objects */
extern u8 gTimeTrialChosen;

void musicLock(void);
void musicUnlock(void);
void musicPlay(u8 tune);
void musicFade(s32 fade);
void musicFadeCancel(void);
u8 musicGetPlaying(void);
void soundPlay(u16 sound, void **handle);
void soundStop(void *handle);
s32 ticksForTv(s32 ticks);
Object *objectSpawn(ObjectEntry *entry, s32 flags);
void objectFree(Object *obj);
s32 objectMove(Object *obj, f32 dx, f32 dy, f32 dz);
void *assetGet(s32 table);
void cutsceneSetId(s32 cutscene);
void fogChange(s32 view, u8 r, u8 g, u8 b, s32 near, s32 far, s32 time);
s32 cameraGetLayout(void);
void cameraSetActive(s32 view);
Camera *cameraGetPlayer(void);
u16 joypadNew(s32 player);
s8 levelIsTimeTrial(void);
s32 mathAtan2f(f32 x, f32 z);
void emittersUpdate(Object *obj, s32 ticks);
s32 transitionActive(void);
s32 transitionBegin(void *fade);
void textboxShow(s32 text);
f32 sqrtf(f32 x);

void actorSetUp(Object *key, Object *actor);
void actorMake(Object *key, ActorKey *entry);
void actorStart(Object *actor, ActorState *state, ActorKey *entry);
void actorReachKey(Object *actor, ActorKey *entry, ActorState *state, s32 first);
void actorStartTrack(s32 track);
s32 actorFinish(Object *actor, s32 ticks);
f32 curveAt(f32 *points, s32 index, f32 t);
f32 curveAtWithSlope(f32 *points, s32 index, f32 t, f32 *slope);
f32 lineAt(f32 *points, s32 index, f32 t);
f32 lineAtWithSlope(f32 *points, s32 index, f32 t, f32 *slope);

/* @implements 0x8001EE74 us actorsStart
   WHAT IT DOES: makes the actors of all tracks that have none yet and puts them at their start
   HOW: the first key of a track makes the object; those of any cutscene go on as they are, unless all
   are to start again
   WAITS: no
   entry: nothing; exit: the keys' objects, gActorsRestart cleared */
void actorsStart(void) {
    s32 i;
    Object *key;
    ActorKey *entry;

    for (i = 0; i < gActorKeyCount; i++) {
        key = gActorKeys[i];
        entry = (ActorKey *) key->entry;
        if (key->data.obj == NULL && entry->order == 0 && entry->objectId != -1) {
            actorMake(key, entry);
        }
        if (gActorsRestart != 0 || entry->cutscene != KEY_ANY_CUTSCENE) {
            if (key->data.obj != NULL) {
                actorSetUp(key, key->data.obj);
            }
        }
    }
    gActorsRestart = 0;
}

/* @implements 0x8001EFA4 us actorSetUp
   WHAT IT DOES: puts an actor at its first key with all that the key says
   HOW: writes the whole state anew; a sound that still plays is stopped
   WAITS: no
   entry: the key's object, the actor; exit: the actor and its state */
void actorSetUp(Object *key, Object *actor) {
    f32 scale;
    ActorKey *entry;
    ActorState *state;

    entry = (ActorKey *) key->entry;
    scale = entry->scale & 0xFF;
    state = actor->data.any;
    if (scale < 1.0f) {
        scale = 1.0f;
    }
    scale /= 64;
    actor->trans.scale = actor->header->scale * scale;
    actor->prop0.i = 0;
    actor->prop1.i = 0;
    if (entry->place >= 2 && entry->place < KEY_SET_TO_RACER) {
        actor->prop0.i = entry->place - 1;
    }
    if (entry->place >= KEY_SET_TO_RACER && entry->place < KEY_SET_TO_CAMERA) {
        actor->prop0.i = entry->place - 9;
    }
    actor->trans.x = key->trans.x;
    actor->trans.y = key->trans.y;
    actor->trans.z = key->trans.z;
    actor->trans.yaw = key->trans.yaw;
    actor->trans.roll = key->trans.roll;
    actor->trans.pitch = key->trans.pitch;
    state->keyIndex = 0;
    state->cutscene = entry->cutscene;
    state->track = entry->track;
    state->speed = (f32) entry->speed * SPEED_UNIT;
    state->delay = ticksForTv(entry->delay);
    actor->animationId = entry->animationId;
    actor->animFrame = entry->animFrame;
    state->animSpeed = entry->animSpeed;
    state->animFrame = 0.0f;
    state->loopMode = entry->loopMode;
    state->turnMode = entry->turnMode;
    state->target = entry->target;
    state->straight = entry->straight;
    state->spinYaw = entry->spinYaw;
    state->spinPitch = entry->spinPitch;
    state->spinRoll = entry->spinRoll;
    state->buttons = entry->buttons;
    state->animBackwards = 0;
    state->step = 0.0f;
    state->along = 0.0f;
    key->particleEmitters = NULL;
    state->pause = ticksForTv(entry->pause);
    state->hideWhenDone = entry->hideWhenDone;
    if (entry->particleFlags >= 0) {
        state->particleFlags = entry->particleFlags;
    }
    state->music = entry->music;
    state->nextSound = entry->sound;
    state->effect = entry->effect;
    state->effectColour = entry->effectColour;
    state->fadeFlags = entry->fadeFlags;
    state->effectTime = entry->effectTime;
    state->opacity = 255;
    if (state->sound != NULL) {
        soundStop(state->sound);
    }
    state->sound = NULL;
    state->musicFade = entry->musicFade;
    state->key = key;
    state->started = 0;
}

/* @implements 0x8001F23C us actorMake
   WHAT IT DOES: makes the object of a track; a camera is made once for each view
   HOW: from an entry with the key's place. The cameras after the first are counted only when they
   could be made: with no room left this would never end
   WAITS: no
   entry: the key's object and entry; exit: key->data.obj, gActorCameraCount counted up by a camera */
void actorMake(Object *key, ActorKey *entry) {
    s32 views;
    ObjectEntry spawn;
    s32 i;
    ActorState *state;
    Object *actor;

    spawn.x = entry->common.x;
    spawn.y = entry->common.y;
    spawn.z = entry->common.z;
    spawn.size = ((entry->objectId >> 1) & 0x80) | sizeof(ObjectEntry);
    spawn.objectId = entry->objectId;
    key->data.obj = objectSpawn(&spawn, 1);
    actor = key->data.obj;
    if (actor != NULL && actor->behaviorId == BEHAVIOR_RACE_SIGN && gTimeTrialChosen) {
        objectFree(actor);
        key->data.obj = NULL;
        actor = NULL;
    }
    if (actor != NULL) {
        actor->entry = NULL;
        actorSetUp(key, actor);
        if (actor->header->behaviorId == BEHAVIOR_CAMERA) {
            state = actor->data.any;
            state->priority = gActorCameraCount;
            views = cameraGetLayout();
            if (levelIsTimeTrial()) {
                views = 1;
            }
            i = 0;
            while (i < views) {
                actor = objectSpawn(&spawn, 1);
                if (actor != NULL) {
                    actor->entry = NULL;
                    actorSetUp(key, actor);
                    state = actor->data.any;
                    i++;
                    state->view = i;
                    state->priority = gActorCameraCount;
                }
            }
            gActorCameraCount++;
        }
    }
}

/* @implements 0x8001F3B8 us actorsGetListId
   WHAT IT DOES: whose keys are in the list of keys
   HOW: as actorsSetListId stored it
   WAITS: no
   entry: nothing; exit: the number */
s8 actorsGetListId(void) {
    return gActorListId;
}

/* @implements 0x8001F3C8 us actorsSetListId
   WHAT IT DOES: says whose keys are in the list of keys
   HOW: another number than before empties the list
   WAITS: no
   entry: the number; exit: gActorListId, gActorKeyCount */
void actorsSetListId(s32 id) {
    if (id != gActorListId) {
        gActorKeyCount = 0;
    }
    gActorListId = id;
}

/* @implements 0x8001F3EC us trackCountKeys
   WHAT IT DOES: how many keys a track has
   HOW: counts them in the list
   WAITS: no
   entry: the track; exit: the number, -1 when there are no keys at all */
s32 trackCountKeys(s32 track) {
    s32 i;
    s32 count;

    if (gActorKeyCount == 0) {
        return -1;
    }
    count = 0;
    for (i = 0; i < gActorKeyCount; i++) {
        if (track == gActorKeys[i]->prop1.i) {
            count++;
        }
    }
    return count;
}

/* @implements 0x8001F450 us actorsHold
   WHAT IT DOES: keeps the actors that pause at a key where they are
   HOW: their pause is not counted down any more
   WAITS: no
   entry: nothing; exit: gActorsHold */
void actorsHold(void) {
    gActorsHold = TRUE;
}

/* @draft 0x8001F460 us actorUpdate
   WHAT IT DOES: moves an actor along its keys for one frame, with its animation, sounds and effects
   HOW: first the wait before the start, then what the last key asked for (music, a sound, fog or a fade
   of the screen), then the animation, then the place on the curve through the keys around it. The
   step is corrected by the way really made, so that the speed is the key's. At a new key its orders
   are taken over; after the last it stops or goes on at loopTo
   WAITS: no
   entry: the actor, ticks, the object whose animation is run or NULL
   exit: 1 while it is hidden or stopped, 0 while it runs */
s32 actorUpdate(Object *actor, s32 ticks, Object *animated) {
    ActorState *state;
    ActorKey *entry;
    ObjectModel *model;
    ModelInstance *instance;
    s8 *row;                    /* of a fog or a fade's colours */
    Camera *camera;             /* or the key, or the target */
    s32 track;
    s32 index;
    s32 number;                 /* the buttons asked for, how solid it is, where the fog starts, a key */
    s32 i;                      /* also where the fog ends */
    s32 count;                  /* the frames of the animation, then the keys of the track */
    s32 loopTo;
    f32 x[CURVE_POINTS];
    f32 y[CURVE_POINTS];
    f32 z[CURVE_POINTS];
    f32 t;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 distance;
    f32 time;
    f32 speed;
    f32 way;
    f32 turn;
    f32 scale[CURVE_POINTS];
    f32 yaw[CURVE_POINTS];
    f32 pitch[CURVE_POINTS];
    f32 roll[CURVE_POINTS];
    f32 keyScale;
    s32 last;                   /* not used, but has its word in the frame */
    s32 first;
    ScreenFade fade;
    s32 next;                   /* the buttons pressed, the effect, then the next key */

    if (gCutscene < 0) {
        return 1;
    }
    if (ticks > MAX_TICKS) {
        ticks = MAX_TICKS;
    }
    time = ticks;
    state = actor->data.any;
    if (osTvType == 0) {
        time *= 1.2;
    }
    if (state->delay < 0) {
        number = 0;
        if (state->buttons & 1) {
            number |= BUTTON_A;
        }
        if (state->buttons & 2) {
            number |= BUTTON_B;
        }
        if (state->buttons & 4) {
            number |= BUTTON_START;
        }
        next = 0;
        for (i = 0; i < 4; i++) { next |= joypadNew(i); }
        if (next & number) {
            state->delay = 1;
        }
    }
    if (state->delay >= 0 && state->started == 0) {
        state->delay -= ticks;
        if (state->delay <= 0) {
            state->started = 1;
            entry = (ActorKey *) state->key->entry;
            actorStart(actor, state, entry);
            state->delay = 0;
            actorReachKey(actor, entry, state, -1);
        }
    }
    if (state->delay != 0) {
        if (state->hideWhenDone) {
            actor->trans.flags |= ACTOR_HIDDEN;
            state->opacity = 0;
            return 1;
        }
        return 0;
    }
    actor->trans.flags &= ~ACTOR_HIDDEN;
    if (state->music > 0) {
        if (state->music != musicGetPlaying()) {
            musicPlay(state->music);
            musicLock();
        }
        state->music = STOP_MUSIC;
        musicFadeCancel();
    } else if (state->music == STOP_MUSIC) {
        musicUnlock();
        state->music = -1;
    }
    if (state->nextSound != 0 && state->soundId == 0) {
        if ((state->nextSound & 0xFF) == STOP_SOUND) {
            if (state->sound != NULL) {
                soundStop(state->sound);
            }
        } else {
            if (state->sound != NULL) {
                soundStop(state->sound);
            }
            soundPlay(state->nextSound & 0xFF, &state->sound);
        }
        state->nextSound = 0;
    }
    if (state->musicFade != 0) {
        musicFade(state->musicFade << 8);
        state->musicFade = 0;
    }

    number = state->opacity;
    if (state->fadeFlags & ACTOR_FADE_OUT) {
        if (state->fadeFlags & ACTOR_FADE_FROM_END) {
            number = 0;
        }
        if (number > ticks * 8) {
            number -= ticks * 8;
        } else {
            number = 0;
            actor->trans.flags |= ACTOR_HIDDEN;
        }
    } else {
        if (state->fadeFlags & ACTOR_FADE_FROM_END) {
            number = 255;
        }
        number += ticks * 8;
        if (number > 255) {
            number = 255;
        }
        actor->trans.flags &= ~ACTOR_HIDDEN;
    }
    state->opacity = number;

    next = state->effect & 0x7F;
    if (next != EFFECT_NONE) {
        if (next >= EFFECT_FOG) {
            row = assetGet(ASSET_FOGS);
            row += (next - EFFECT_FOG) * sizeof(Fog);
            number = (s8) ((Fog *) row)->near;
            i = (s8) ((Fog *) row)->far;
            number = (number & 0xFF) + 900;
            i = (i & 0xFF) + 900;
            fogChange(0, (s8) ((Fog *) row)->r, (s8) ((Fog *) row)->g, (s8) ((Fog *) row)->b, number, i,
                          ticksForTv(6) * state->effectTime);
        } else if (next >= EFFECT_FLASH) {
            fade.kind = 64;
            if (next == EFFECT_FLASH_GREY) {
                fade.r = 200; fade.g = 200; fade.b = 255;
            } else {
                fade.r = 255; fade.g = 255; fade.b = 255;
            }
            fade.time = 7;
            fade.hold = 3;
            transitionBegin(&fade);
        } else {
            fade.kind = state->effect;
            row = (s8 *) assetGet(ASSET_FADE_COLOURS) + state->effectColour * 3;
            fade.r = row[0];
            fade.g = row[1];
            fade.b = row[2];
            if (state->effect & EFFECT_PASSES) {
                fade.hold = 0;
            } else {
                fade.hold = 0xFFFF;
            }
            fade.time = ticksForTv(6) * state->effectTime;
            if (transitionActive() == 0 || (fade.kind & 0x80)) {
                transitionBegin(&fade);
            }
        }
        state->effect = EFFECT_DONE;
    }

    if (state->turnMode == TURN_SPIN) {
        t = time * 8.0;
        actor->trans.yaw += (s16) (state->spinYaw * t);
        actor->trans.pitch += (s16) (state->spinPitch * t);
        actor->trans.roll += (s16) (state->spinRoll * t);
    }

    if (animated != NULL && animated->header->modelType == MODEL_3D) {
        animated->animationId = actor->animationId;
        if ((s16) state->animFrame != animated->animFrame) {
            state->animFrame = animated->animFrame;
        }
        instance = animated->models[animated->modelIndex];
        if (instance != NULL) {
            model = instance->model;
            if (animated->animationId >= 0 && animated->animationId < model->numberOfAnimations) {
                count = ((ModelAnimation *) model->animations)[animated->animationId].frames - 1;
                count <<= 4;
                switch (state->loopMode) {
                    case ACTOR_LOOP:
                        state->animFrame += state->animSpeed * time;
                        if (state->animFrame >= count) {
                            state->animFrame -= count;
                        }
                        break;
                    case ACTOR_STOP:
                        state->animFrame += state->animSpeed * time;
                        if (state->animFrame >= count) {
                            state->animFrame = count - 1.0f;
                        }
                        break;
                    case ACTOR_LOOP_BACK:
                        if (state->animBackwards == 0) {
                            state->animFrame += state->animSpeed * time;
                            if (state->animFrame >= count) {
                                state->animBackwards = 1;
                                state->animFrame = count - 1.0f;
                            }
                        } else {
                            state->animFrame -= state->animSpeed * time;
                            if (state->animFrame <= 0.0f) {
                                state->animFrame = 0.0f;
                                state->animBackwards = 0;
                            }
                        }
                        break;
                    case ACTOR_ONCE_BACK:
                        if (state->animBackwards == 0) {
                            state->animFrame += state->animSpeed * time;
                            if (state->animFrame >= count) {
                                state->animBackwards = 1;
                                state->animFrame = count - 1.0f;
                            }
                        } else {
                            state->animFrame -= state->animSpeed * time;
                            if (state->animFrame <= 0.0f) {
                                state->animFrame = 0.0f;
                            }
                        }
                        break;
                }
            }
        }
        animated->animFrame = state->animFrame;
    }

    if (state->speed <= 0.0) {
        return actorFinish(actor, ticks);
    }
    track = state->track;
    first = 0;
    while (first < gActorKeyCount && track != gActorKeys[first]->prop1.i) {
        first++;
    }
    if (first >= gActorKeyCount) {
        return actorFinish(actor, ticks);
    }
    count = 1;
    while (first + count < gActorKeyCount && track == gActorKeys[first + count]->prop1.i) {
        count++;
    }
    if (count < 2) {
        return actorFinish(actor, ticks);
    }
    keyScale = 1.0 / gActorKeys[0]->header->scale;
    entry = (ActorKey *) gActorKeys[first + count - 1]->entry;
    loopTo = -1;
    if (count >= 3) {
        if (entry->loopTo >= 0 && entry->loopTo < count - 1) {
            loopTo = entry->loopTo;
        }
    }
    if (loopTo == -1 && state->keyIndex >= count - 1) {
        return actorFinish(actor, ticks);
    }
    if (state->pause >= 0) {
        if (!gActorsHold) {
            state->pause -= ticks;
        }
        return 0;
    }

    /* the five keys around the actor, from the one before */
    i = state->keyIndex - 1;
    for (number = 0; number < CURVE_POINTS; number++) {
        if (i == -1) {
            if (loopTo != 0) {
                x[number] = gActorKeys[first]->trans.x
                       + (gActorKeys[first]->trans.x - gActorKeys[first + 1]->trans.x);
                y[number] = gActorKeys[first]->trans.y
                       + (gActorKeys[first]->trans.y - gActorKeys[first + 1]->trans.y);
                z[number] = gActorKeys[first]->trans.z
                       + (gActorKeys[first]->trans.z - gActorKeys[first + 1]->trans.z);
                yaw[number] = gActorKeys[first]->trans.yaw;
                pitch[number] = gActorKeys[first]->trans.pitch;
                roll[number] = gActorKeys[first]->trans.roll;
                scale[number] = gActorKeys[first]->trans.scale;
            } else {
                index = first + (count - 1);
                x[number] = gActorKeys[index]->trans.x;
                y[number] = gActorKeys[index]->trans.y;
                z[number] = gActorKeys[index]->trans.z;
                yaw[number] = gActorKeys[index]->trans.yaw;
                pitch[number] = gActorKeys[index]->trans.pitch;
                roll[number] = gActorKeys[index]->trans.roll;
                scale[number] = gActorKeys[index]->trans.scale;
            }
        } else if (i >= count) {
            if (loopTo == -1) {
                i = count - 1;
                index = first + i;
                entry = (ActorKey *) gActorKeys[index]->entry;
                if (entry->place == KEY_AT_CAMERA) {
                    cameraSetActive(state->view);
                    camera = cameraGetPlayer();
                } else {
                    camera = (Camera *) gActorKeys[index];
                }
                x[number] = (camera->trans.x - gActorKeys[index - 1]->trans.x) + camera->trans.x;
                y[number] = (camera->trans.y - gActorKeys[index - 1]->trans.y) + camera->trans.y;
                z[number] = (camera->trans.z - gActorKeys[index - 1]->trans.z) + camera->trans.z;
                pitch[number] = camera->trans.pitch;
                roll[number] = camera->trans.roll;
                camera = (Camera *) gActorKeys[index];
                yaw[number] = camera->trans.yaw;
                scale[number] = gActorKeys[index]->trans.scale;
            } else {
                index = first + loopTo + i - count;
                x[number] = gActorKeys[index]->trans.x;
                y[number] = gActorKeys[index]->trans.y;
                z[number] = gActorKeys[index]->trans.z;
                yaw[number] = gActorKeys[index]->trans.yaw;
                pitch[number] = gActorKeys[index]->trans.pitch;
                roll[number] = gActorKeys[index]->trans.roll;
                scale[number] = gActorKeys[index]->trans.scale;
            }
        } else {
            index = i + first;
            entry = (ActorKey *) gActorKeys[index]->entry;
            if (entry->place == KEY_AT_CAMERA) {
                cameraSetActive(state->view);
                camera = cameraGetPlayer();
            } else {
                camera = (Camera *) gActorKeys[index];
            }
            x[number] = camera->trans.x;
            y[number] = camera->trans.y;
            z[number] = camera->trans.z;
            pitch[number] = camera->trans.pitch;
            roll[number] = camera->trans.roll;
            camera = (Camera *) gActorKeys[index];
            yaw[number] = camera->trans.yaw;
            if (entry->place == KEY_AT_CAMERA) {
                pitch[number] = -pitch[number];
            }
            scale[number] = gActorKeys[index]->trans.scale;
        }
        i++;
    }

    /* twice: the first time only to correct the step */
    if (state->step == 0.0f) {
        state->step = 0.01f;
    }
    next = 0;
    for (i = 0; i < 2; i++) {
        t = state->along + state->step * time;
        if (t >= 1.0) {
            next = 1;
            t -= 1.0;
        }
        if (state->straight == 0) {
            dx = curveAt(x, next, t);
            dy = curveAt(y, next, t);
            dz = curveAt(z, next, t);
        } else {
            dx = lineAt(x, next, t);
            dy = lineAt(y, next, t);
            dz = lineAt(z, next, t);
        }
        dx -= actor->trans.x;
        dy -= actor->trans.y;
        dz -= actor->trans.z;
        if (i != 1) {
            next = 0;
            speed = sqrtf(dx * dx + dy * dy + dz * dz) / time;
            if (speed != 0.0f) {
                state->step *= state->speed / speed;
            }
        }
    }
    actor->trans.scale = curveAt(scale, next, t) * keyScale * actor->header->scale;
    if (next != 0 && loopTo == -1 && count == state->keyIndex + 2) {
        dx = curveAt(x, 0, 1.0f);
        dy = curveAt(y, 0, 1.0f);
        dz = curveAt(z, 0, 1.0f);
        dx -= actor->trans.x;
        dy -= actor->trans.y;
        dz -= actor->trans.z;
    }
    actor->velX = dx / time;
    actor->velY = dy / time;
    actor->velZ = dz / time;
    objectMove(actor, dx, dy, dz);

    switch (state->turnMode) {
        case TURN_SPIN:
            break;
        case TURN_ALONG_PATH:
            if (state->straight == 0) {
                curveAtWithSlope(x, next, t, &dx);
                curveAtWithSlope(y, next, t, &dy);
                curveAtWithSlope(z, next, t, &dz);
            } else {
                lineAtWithSlope(x, next, t, &dx);
                lineAtWithSlope(y, next, t, &dy);
                lineAtWithSlope(z, next, t, &dz);
            }
            distance = sqrtf(dx * dx + dy * dy + dz * dz);
            if (distance != 0.0f) {
                distance = 100.0 / distance;
                dx *= distance;
                dy *= distance;
                dz *= distance;
            }
            actor->trans.yaw = mathAtan2f(dx, dz) - 0x8000;
            actor->trans.pitch = mathAtan2f(dy, 100.0f);
            break;
        case TURN_TO_TARGET:
            break;
        default:
            /* the short way round from one key to the next */
            for (number = 1; number < CURVE_POINTS; number++) {
                way = yaw[number] - yaw[number - 1];
                turn = 0.0f;
                if (way > 32768.0) {
                    turn -= 65536.0;
                } else if (way < -32768.0) {
                    turn += 65536.0;
                }
                for (i = number; i < CURVE_POINTS; i++) { yaw[i] += turn; }
                way = pitch[number] - pitch[number - 1];
                turn = 0.0f;
                if (way > 32768.0) {
                    turn -= 65536.0;
                } else if (way < -32768.0) {
                    turn += 65536.0;
                }
                for (i = number; i < CURVE_POINTS; i++) { pitch[i] += turn; }
                way = roll[number] - roll[number - 1];
                turn = 0.0f;
                if (way > 32768.0) {
                    turn -= 65536.0;
                } else if (way < -32768.0) {
                    turn += 65536.0;
                }
                for (i = number; i < CURVE_POINTS; i++) { roll[i] += turn; }
            }
            if (state->straight == 0) {
                actor->trans.yaw = curveAt(yaw, next, t);
                actor->trans.pitch = curveAt(pitch, next, t);
                actor->trans.roll = curveAt(roll, next, t);
            } else {
                actor->trans.yaw = lineAt(yaw, next, t);
                actor->trans.pitch = lineAt(pitch, next, t);
                actor->trans.roll = lineAt(roll, next, t);
            }
            break;
    }
    state->along = t;

    /* the speed goes over to the next key's; dx and dz hold the two */
    number = state->keyIndex;
    if (loopTo != -1 && number >= count) {
        number = number - count + loopTo;
    }
    entry = (ActorKey *) gActorKeys[first + number]->entry;
    dx = (f32) entry->speed * SPEED_UNIT;
    if (dx < 0.0f) {
        dx = state->baseSpeed;
    } else {
        state->baseSpeed = dx;
    }
    if (dx >= 0.0f && next == 0) {
        i = number + 1;
        if (loopTo != -1 && i >= count) {
            i = i - count + loopTo;
        }
        if (i < count) {
            entry = (ActorKey *) gActorKeys[first + i]->entry;
            if (entry->speed >= 0) {
                dz = (f32) entry->speed * SPEED_UNIT;
            } else {
                dz = dx;
            }
        }
        state->speed = (dz - dx) * t + dx;
    }
    if (next != 0) {
        state->keyIndex++;
        if (loopTo == -1) {
            if (state->keyIndex >= count) {
                state->keyIndex = count - 1;
            } else {
                entry = (ActorKey *) gActorKeys[first + state->keyIndex]->entry;
                actorReachKey(actor, entry, state, first);
            }
        } else {
            if (state->keyIndex > count) {
                state->keyIndex = loopTo + 1;
            }
            next = state->keyIndex;
            if (next >= count) {
                next = next - count + loopTo;
            }
            next += first;
            actorReachKey(actor, (ActorKey *) gActorKeys[next]->entry, state, first);
        }
    }

    if (state->turnMode == TURN_TO_TARGET) {
        for (number = 0; number < gActorKeyCount && state->target != gActorKeys[number]->prop1.i; number++) {
        }
        if (number != gActorKeyCount) {
            camera = (Camera *) gActorKeys[number]->data.obj;
            if (camera != NULL) {
                dx = camera->trans.x - actor->trans.x;
                dy = camera->trans.y - actor->trans.y;
                dz = camera->trans.z - actor->trans.z;
                t = sqrtf(dx * dx + dy * dy + dz * dz);
                if (t > 0.0f) {
                    actor->trans.yaw = mathAtan2f(dx, dz) - 0x8000;
                    actor->trans.pitch = mathAtan2f(dy, t);
                }
            }
        }
    }
    actor->particleFlags = state->particleFlags;
    emittersUpdate(actor, ticks);
    return 0;
}

/* @implements 0x800210CC us actorClaimPriority
   WHAT IT DOES: says if a camera may take the picture: the one with the highest priority does
   HOW: keeps the highest so far
   WAITS: no
   entry: its priority; exit: 1 when none before was higher */
s32 actorClaimPriority(s8 priority) {
    if (priority >= gActorPriority) {
        gActorPriority = priority;
        return 1;
    }
    return 0;
}

/* @implements 0x80021104 us actorStart
   WHAT IT DOES: moves an actor's first key to the camera or to a racer when the key asks for it
   HOW: the camera looks the other way, so its yaw and pitch are turned round
   WAITS: no
   entry: the actor, its state, the first key's entry; exit: the key's object, a camera's priority */
void actorStart(Object *actor, ActorState *state, ActorKey *entry) {
    Camera *camera;
    Object *key;
    Object *racer;

    key = state->key;
    if (actor->behaviorId == BEHAVIOR_CAMERA) {
        state->priority = gActorCameraCount;
        gActorCameraCount++;
    }
    if (entry->place == KEY_SET_TO_CAMERA) {
        cameraSetActive(state->view);
        camera = cameraGetPlayer();
        key->trans.x = camera->trans.x;
        key->trans.y = camera->trans.y;
        key->trans.z = camera->trans.z;
        key->trans.yaw = 0x8000 - camera->trans.yaw;
        key->trans.pitch = -camera->trans.pitch;
        key->trans.roll = camera->trans.roll;
    }
    if (entry->place >= KEY_SET_TO_RACER && entry->place < KEY_SET_TO_CAMERA) {
        racer = gRacers[entry->place - KEY_SET_TO_RACER];
        if (racer != NULL) {
            key->trans.x = racer->trans.x;
            key->trans.y = racer->trans.y;
            key->trans.z = racer->trans.z;
            key->trans.yaw = racer->trans.yaw;
            key->trans.pitch = racer->trans.pitch;
            key->trans.roll = racer->trans.roll;
        }
    }
}

/* @implements 0x8002125C us actorReachKey
   WHAT IT DOES: takes over what a key says when the actor comes to it
   HOW: copies it into the state, shows its text, and starts another cutscene or another track
   WAITS: no
   entry: the actor, the key's entry, the state, the track's first key (not used); exit: the state */
void actorReachKey(Object *actor, ActorKey *entry, ActorState *state, s32 first) {
    if (entry->animationId >= 0) {
        if (actor->animationId != entry->animationId) {
            actor->animFrame = entry->animFrame;
        }
        actor->animationId = entry->animationId;
        state->animSpeed = entry->animSpeed;
        state->loopMode = entry->loopMode;
    }
    if (entry->particleFlags >= 0) {
        state->particleFlags = entry->particleFlags;
    }
    state->pause = ticksForTv(entry->pause);
    state->straight = entry->straight;
    state->hideWhenDone = entry->hideWhenDone;
    state->music = entry->music;
    state->musicFade = entry->musicFade;
    state->nextSound = entry->sound;
    state->effect = entry->effect;
    state->effectColour = entry->effectColour;
    state->fadeFlags = entry->fadeFlags;
    state->effectTime = entry->effectTime;
    if (entry->text != NO_TEXT) {
        textboxShow(entry->text);
    }
    if (entry->nextCutscene >= 0) {
        cutsceneSetId(entry->nextCutscene);
    } else {
        if (entry->startsTrack >= 0) {
            actorStartTrack(entry->startsTrack);
        }
        if (entry->signal >= 0) {
            gActorSignals[gActorSignalSlot]++;
        }
    }
}

/* @implements 0x80021400 us actorStartTrack
   WHAT IT DOES: starts the actor of a track that waits to be started
   HOW: a delay below 0 becomes 1
   WAITS: no
   entry: the track, its low 8 bits count; exit: the actor's delay */
void actorStartTrack(s32 track) {
    s32 i;
    ActorState *state;

    track &= 0xFF;
    for (i = 0; i < gActorKeyCount && track != (gActorKeys[i]->prop1.i & 0xFF); i++) {
    }
    if (i < gActorKeyCount) {
        if (gActorKeys[i]->data.obj != NULL) {
            state = gActorKeys[i]->data.obj->data.any;
            if (state->delay < 0) {
                state->delay = 1;
            }
        }
    }
}

/* @implements 0x800214C4 us actorsGetSignals
   WHAT IT DOES: how many keys with a signal were passed in the last frame
   HOW: the counter the frame before used
   WAITS: no
   entry: nothing; exit: the number */
s8 actorsGetSignals(void) {
    return gActorSignals[1 - gActorSignalSlot];
}

/* @implements 0x800214E4 us actorFinish
   WHAT IT DOES: what an actor does at the end of its track: waits, hides and starts anew
   HOW: a pause of -1 holds it there for good
   WAITS: no
   entry: the actor, ticks; exit: 1 when it is gone or starts again */
s32 actorFinish(Object *actor, s32 ticks) {
    ActorState *state;
    s32 i;

    state = actor->data.any;
    if (state->hideWhenDone) {
        actor->trans.flags |= ACTOR_HIDDEN;
    }
    if (state->pause == -1) {
        return state->hideWhenDone;
    }
    if (state->pause >= 0) {
        state->pause -= ticks;
    }
    if (state->pause == -1) {
        state->pause = -2;
    }
    if (state->pause <= 0) {
        actor->trans.flags |= ACTOR_HIDDEN;
        for (i = 0; i < gActorKeyCount && state->track != gActorKeys[i]->prop1.i; i++) {
        }
        if (i >= gActorKeyCount) {
            testPrint("ARGHHHHHHHHH\n");
        }
        actorSetUp(gActorKeys[i], actor);
        return 1;
    }
    return 0;
}

/* @draft 0x80021600 us actorPlace
   WHAT IT DOES: puts the actor of a track where its state says, without moving it on
   HOW: as actorUpdate does, on the piece of the curve it is in
   WAITS: no
   entry: the track; exit: 1 when there is no such actor */
s32 actorPlace(s32 track) {
    ActorState *state;
    Camera *camera;             /* or the key, or the target */
    Object *actor;
    ActorKey *entry;
    s32 index;
    s32 j;
    s32 first;
    s32 count;
    s32 i;
    s32 loopTo;
    f32 x[CURVE_POINTS];
    f32 y[CURVE_POINTS];
    f32 z[CURVE_POINTS];
    f32 dx;
    f32 dy;
    f32 dz;
    f32 t;
    f32 distance;
    f32 turn;
    f32 scale[CURVE_POINTS];
    f32 yaw[CURVE_POINTS];
    f32 pitch[CURVE_POINTS];
    f32 roll[CURVE_POINTS];
    f32 keyScale;

    if (gCutscene < 0) {
        return 1;
    }
    for (first = 0; first < gActorKeyCount && track != gActorKeys[first]->prop1.i; first++) {
    }
    if (first >= gActorKeyCount) {
        return 1;
    }
    count = 1;
    while (first + count < gActorKeyCount && track == gActorKeys[first + count]->prop1.i) {
        count++;
    }
    if (count < 2) {
        return 1;
    }
    actor = gActorKeys[first]->data.obj;
    if (actor == NULL) {
        return 1;
    }
    state = actor->data.any;
    keyScale = 1.0 / gActorKeys[first]->header->scale;
    entry = (ActorKey *) gActorKeys[first + count - 1]->entry;
    loopTo = -1;
    if (count >= 3) {
        if (entry->loopTo >= 0 && entry->loopTo < count - 1) {
            loopTo = entry->loopTo;
        }
    }

    i = state->keyIndex - 1;
    for (j = 0; j < CURVE_POINTS; j++) {
        if (i == -1) {
            if (loopTo != 0) {
                x[j] = gActorKeys[first]->trans.x
                       + (gActorKeys[first]->trans.x - gActorKeys[first + 1]->trans.x);
                y[j] = gActorKeys[first]->trans.y
                       + (gActorKeys[first]->trans.y - gActorKeys[first + 1]->trans.y);
                z[j] = gActorKeys[first]->trans.z
                       + (gActorKeys[first]->trans.z - gActorKeys[first + 1]->trans.z);
                yaw[j] = gActorKeys[first]->trans.yaw;
                pitch[j] = gActorKeys[first]->trans.pitch;
                roll[j] = gActorKeys[first]->trans.roll;
                scale[j] = gActorKeys[first]->trans.scale;
            } else {
                index = first + count - 1;
                x[j] = gActorKeys[index]->trans.x;
                y[j] = gActorKeys[index]->trans.y;
                z[j] = gActorKeys[index]->trans.z;
                yaw[j] = gActorKeys[index]->trans.yaw;
                pitch[j] = gActorKeys[index]->trans.pitch;
                roll[j] = gActorKeys[index]->trans.roll;
                scale[j] = gActorKeys[index]->trans.scale;
            }
        } else if (i >= count) {
            if (loopTo == -1) {
                i = count - 1;
                index = i + first;
                entry = (ActorKey *) gActorKeys[index]->entry;
                if (entry->place == KEY_AT_CAMERA) {
                    cameraSetActive(state->view);
                    camera = cameraGetPlayer();
                } else {
                    camera = (Camera *) gActorKeys[index];
                }
                x[j] = (camera->trans.x - gActorKeys[index - 1]->trans.x) + camera->trans.x;
                y[j] = (camera->trans.y - gActorKeys[index - 1]->trans.y) + camera->trans.y;
                z[j] = (camera->trans.z - gActorKeys[index - 1]->trans.z) + camera->trans.z;
                pitch[j] = camera->trans.pitch;
                roll[j] = camera->trans.roll;
                camera = (Camera *) gActorKeys[index];
                yaw[j] = camera->trans.yaw;
                scale[j] = gActorKeys[index]->trans.scale;
            } else {
                index = first + loopTo + i - count;
                x[j] = gActorKeys[index]->trans.x;
                y[j] = gActorKeys[index]->trans.y;
                z[j] = gActorKeys[index]->trans.z;
                yaw[j] = gActorKeys[index]->trans.yaw;
                pitch[j] = gActorKeys[index]->trans.pitch;
                roll[j] = gActorKeys[index]->trans.roll;
                scale[j] = gActorKeys[index]->trans.scale;
            }
        } else {
            index = i + first;
            entry = (ActorKey *) gActorKeys[index]->entry;
            if (entry->place == KEY_AT_CAMERA) {
                cameraSetActive(state->view);
                camera = cameraGetPlayer();
            } else {
                camera = (Camera *) gActorKeys[index];
            }
            x[j] = camera->trans.x;
            y[j] = camera->trans.y;
            z[j] = camera->trans.z;
            pitch[j] = camera->trans.pitch;
            roll[j] = camera->trans.roll;
            camera = (Camera *) gActorKeys[index];
            yaw[j] = camera->trans.yaw;
            if (entry->place == KEY_AT_CAMERA) {
                pitch[j] = -pitch[j];
            }
            scale[j] = gActorKeys[index]->trans.scale;
        }
        i++;
    }

    t = state->along;
    if (state->straight == 0) {
        dx = curveAt(x, 0, t);
        dy = curveAt(y, 0, t);
        dz = curveAt(z, 0, t);
    } else {
        dx = lineAt(x, 0, t);
        dy = lineAt(y, 0, t);
        dz = lineAt(z, 0, t);
    }
    dx -= actor->trans.x;
    dy -= actor->trans.y;
    dz -= actor->trans.z;
    objectMove(actor, dx, dy, dz);
    actor->trans.scale = curveAt(scale, 0, t) * keyScale * actor->header->scale;

    switch (state->turnMode) {
        case TURN_SPIN:
            break;
        case TURN_ALONG_PATH:
            if (state->straight == 0) {
                curveAtWithSlope(x, 0, t, &dx);
                curveAtWithSlope(y, 0, t, &dy);
                curveAtWithSlope(z, 0, t, &dz);
            } else {
                lineAtWithSlope(x, 0, t, &dx);
                lineAtWithSlope(y, 0, t, &dy);
                lineAtWithSlope(z, 0, t, &dz);
            }
            distance = sqrtf(dx * dx + dy * dy + dz * dz);
            if (distance != 0.0f) {
                distance = 100.0 / distance;
                dx *= distance;
                dy *= distance;
                dz *= distance;
            }
            actor->trans.yaw = mathAtan2f(dx, dz) - 0x8000;
            actor->trans.pitch = mathAtan2f(dy, 100.0f);
            break;
        case TURN_TO_TARGET:
            for (j = 0; j < gActorKeyCount && state->target != gActorKeys[j]->prop1.i; j++) {
            }
            if (j != gActorKeyCount) {
                camera = (Camera *) gActorKeys[j]->data.obj;
                if (camera != NULL) {
                    dx = camera->trans.x - actor->trans.x;
                    dy = camera->trans.y - actor->trans.y;
                    dz = camera->trans.z - actor->trans.z;
                    t = sqrtf(dx * dx + dy * dy + dz * dz);
                    if (t > 0.0f) {
                        actor->trans.yaw = mathAtan2f(dx, dz) - 0x8000;
                        actor->trans.pitch = mathAtan2f(dy, t);
                    }
                }
            }
            break;
        default:
            for (j = 1; j < CURVE_POINTS; j++) {
                distance = yaw[j] - yaw[j - 1];
                turn = 0.0f;
                if (distance > 32768.0) {
                    turn -= 65536.0;
                } else if (distance < -32768.0) {
                    turn += 65536.0;
                }
                for (i = j; i < CURVE_POINTS; i++) { yaw[i] += turn; }
                distance = pitch[j] - pitch[j - 1];
                turn = 0.0f;
                if (distance > 32768.0) {
                    turn -= 65536.0;
                } else if (distance < -32768.0) {
                    turn += 65536.0;
                }
                for (i = j; i < CURVE_POINTS; i++) { pitch[i] += turn; }
                distance = roll[j] - roll[j - 1];
                turn = 0.0f;
                if (distance > 32768.0) {
                    turn -= 65536.0;
                } else if (distance < -32768.0) {
                    turn += 65536.0;
                }
                for (i = j; i < CURVE_POINTS; i++) { roll[i] += turn; }
            }
            if (state->straight == 0) {
                actor->trans.yaw = curveAt(yaw, 0, t);
                actor->trans.pitch = curveAt(pitch, 0, t);
                actor->trans.roll = curveAt(roll, 0, t);
            } else {
                actor->trans.yaw = lineAt(yaw, 0, t);
                actor->trans.pitch = lineAt(pitch, 0, t);
                actor->trans.roll = lineAt(roll, 0, t);
            }
            break;
    }
    return 0;
}

/* @implements 0x80022540 us curveAt
   WHAT IT DOES: a number on the smooth curve through points[index + 1] and points[index + 2]
   HOW: a cubic; the slope at a point is half the way from the one before to the one after
   WAITS: no
   entry: the points, the first of four, how far from the second to the third; exit: the number */
f32 curveAt(f32 *points, s32 index, f32 t) {
    f32 value;
    f32 c2;
    f32 c1;
    f32 c0;

    c0 = (-0.5 * points[index]) + (1.5 * points[index + 1]) + (-1.5 * points[index + 2]) + (0.5 * points[index + 3]);
    c1 = (1.0 * points[index]) + (-2.5 * points[index + 1]) + (2.0 * points[index + 2]) + (-0.5 * points[index + 3]);
    c2 = (-0.5 * points[index]) + (0.5 * points[index + 2]);
    value = 1.0 * points[index + 1];
    value = ((c0 * t + c1) * t + c2) * t + value;
    return value;
}

/* @implements 0x8002263C us curveAtWithSlope
   WHAT IT DOES: as curveAt, and how steep the curve is there
   HOW: the cubic and what it changes by
   WAITS: no
   entry: the points, the first of four, how far, where the slope goes; exit: the number */
f32 curveAtWithSlope(f32 *points, s32 index, f32 t, f32 *slope) {
    f32 value;
    f32 c2;
    f32 c1;
    f32 c0;

    c0 = (-0.5 * points[index]) + (1.5 * points[index + 1]) + (-1.5 * points[index + 2]) + (0.5 * points[index + 3]);
    c1 = (1.0 * points[index]) + (-2.5 * points[index + 1]) + (2.0 * points[index + 2]) + (-0.5 * points[index + 3]);
    c2 = (-0.5 * points[index]) + (0.5 * points[index + 2]);
    value = 1.0 * points[index + 1];
    *slope = (c0 * 3 * t + 2 * c1) * t + c2;
    value = ((c0 * t + c1) * t + c2) * t + value;
    return value;
}

/* @implements 0x8002277C us curveSlope
   WHAT IT DOES: how steep the curve of curveAt is
   HOW: what the cubic changes by
   WAITS: no
   entry: the points, the first of four, how far; exit: the slope */
f32 curveSlope(f32 *points, s32 index, f32 t) {
    f32 value;
    f32 c2;
    f32 c1;
    f32 c0;

    c0 = (-0.5 * points[index]) + (1.5 * points[index + 1]) + (-1.5 * points[index + 2]) + (0.5 * points[index + 3]);
    c1 = (1.0 * points[index]) + (-2.5 * points[index + 1]) + (2.0 * points[index + 2]) + (-0.5 * points[index + 3]);
    c2 = (-0.5 * points[index]) + (0.5 * points[index + 2]);
    return (c0 * 3 * t + 2 * c1) * t + c2;
}

/* @implements 0x80022888 us lineAt
   WHAT IT DOES: a number on the straight line between points[index + 1] and points[index + 2]
   HOW: takes the same points as curveAt
   WAITS: no
   entry: the points, the first of four, how far; exit: the number */
f32 lineAt(f32 *points, s32 index, f32 t) {
    f32 value;

    value = points[index + 1] + (points[index + 2] - points[index + 1]) * t;
    return value;
}

/* @implements 0x800228B0 us lineAtWithSlope
   WHAT IT DOES: as lineAt, and how steep the line is
   HOW: the difference of the two points
   WAITS: no
   entry: the points, the first of four, how far, where the slope goes; exit: the number */
f32 lineAtWithSlope(f32 *points, s32 index, f32 t, f32 *slope) {
    f32 difference;
    f32 value;

    difference = points[index + 2] - points[index + 1];
    value = points[index + 1] + difference * t;
    *slope = difference;
    return value;
}

/* @implements 0x800228DC us actorNothing
   WHAT IT DOES: nothing (unreached)
   HOW: empty
   WAITS: no
   entry: three words; exit: nothing */
void actorNothing(s32 a, s32 b, s32 c) {
}
