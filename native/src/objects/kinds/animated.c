/* animated.c: the objects a level's animations move, all along the way actorUpdate works out:
 * dancers, solid parts, the characters of the selection screen, the camera and the cars of the
 * cutscenes, and the pig's ship that shoots. animationInit is the one that starts them.
 */
#include "kinds.h"
#include "racepath.h"
#include "level.h"
#include "model.h"
#include "racers.h"

#define SOUND_LASER 307
#define CHARACTER_HEIGHT 60.0f          /* of those to be selected */
#define SOUND_DINOSAUR 571

extern u8 gCharactersFirst[];           /* the characters, by who is unlocked: neither, */
extern u8 gCharactersWithB[];           /* the second only, */
extern u8 gCharactersWithA[];           /* the first only, */
extern u8 gCharactersAll[];             /* both */
extern u8 gCharacterFrames[];           /* for each character: frames of this player's number, */
extern u8 gCharacterShown[];            /* and whose number is shown */
OUTSIDE_RACE static u8 sNewFrames[NEW_RACERS];  /* the same for the new ones */
OUTSIDE_RACE static u8 sNewShown[NEW_RACERS];
OUTSIDE_RACE static f32 sNewBeat[NEW_RACERS];   /* where the music was, and how often it went on from there */
OUTSIDE_RACE static u8 sNewBeats[NEW_RACERS];

/* @implements 0x80037A18 us animationInit
   WHAT IT DOES: sets one step of an animation up and makes the object it moves
   HOW: fills in what the entry leaves open (track, place in the order, cutscene) in the entry
   itself; the first step of the cutscene that runs makes the object. An object that no longer
   fits the entry is freed
   WAITS: no
   entry: the object, its entry, not 0 when it was made before; exit: data the moved object, prop0
   how it was made, prop1 the track */
void animationInit(Object *obj, ActorKey *entry, s32 again) {
    Object *animated;
    f32 scale;
    s32 last;

    scale = entry->scale & 0xFF;
    if (scale < 1) {
        scale = 1;
    }
    scale /= 64;
    obj->trans.scale = obj->header->scale * scale;
    obj->trans.yaw = entry->yaw << 8;
    obj->trans.pitch = entry->pitch << 8;
    obj->trans.roll = entry->roll << 8;
    if (entry->track == TRACK_KEEP) {
        entry->track = actorsGetListId();
    } else {
        if (entry->track < 0 && entry->track >= TRACK_KEEP) {
            entry->track = 0;
        }
        actorsSetListId(entry->track);
    }
    if (entry->cutscene == -1) {
        entry->cutscene = cutsceneGetId();
    }
    if (entry->cutscene == KEY_ANY_CUTSCENE) {
        entry->track |= TRACK_ALWAYS;
    }
    last = trackCountKeys(entry->track);
    if (entry->order == -2) {
        entry->order = last;
        if (entry->order < 0) {
            entry->order = 0;
        }
    } else {
        if (last >= 0 && entry->order >= last) {
            entry->order = last;
        }
        if (entry->order < 0) {
            entry->order = 0;
        }
    }
    objectsSetNew();
    obj->prop1.i = entry->track;
    obj->prop0.i = again;
    if (again != 0 && (joypadNew(0) & 1)) {
        obj->prop0.i = 2;
    }
    if (cutsceneGetId() == entry->cutscene || entry->cutscene == KEY_ANY_CUTSCENE) {
        if (obj->data.obj == NULL && entry->order == 0 && entry->objectId != -1) {
            actorMake(obj, entry);
        }
    }
    if (obj->data.obj != NULL) {
        animated = obj->data.obj;
        actorSetUp(obj, animated);
        if (entry->order != 0 || animated->objectId != entry->objectId) {
            objectFree(animated);
            obj->data.obj = NULL;
        }
    }
    if (actorPlace(obj->prop1.i)) {
        actorsStart();
    }
}

/* @implements 0x80037CE8 us animatedLoop
   WHAT IT DOES: moves an object of an animation (kinds 50, 81, 85 and 86)
   HOW: along its steps
   WAITS: no
   entry: the object, frames; exit: its place */
void animatedLoop(Object *obj, s32 updateRate) {
    actorUpdate(obj, updateRate, obj);
}

/* @implements 0x80037D08 us doorOpenerLoop
   WHAT IT DOES: holds the doors open until its animation is over
   HOW: doorsHoldOpen with 1 while it moves and its delay is not above 0
   WAITS: no
   entry: the object, frames; exit: the doors' switch */
void doorOpenerLoop(Object *obj, s32 updateRate) {
    s32 open;
    ActorState *data;

    data = obj->data.any;
    open = 1 - actorUpdate(obj, updateRate, obj);
    if (data->delay > 0) {
        open = 0;
    }
    doorsHoldOpen(open);
}

/* @implements 0x80037D54 us overridePositionInit
   WHAT IT DOES: nothing
   HOW: other code looks for the object
   WAITS: no
   entry: the object, its entry; exit: nothing */
void overridePositionInit(Object *obj, ObjectEntry *entry) {
}

/* @implements 0x80037D60 us animatedNothing
   WHAT IT DOES: nothing (unreached)
   HOW: -
   WAITS: no
   entry: an object and an entry or the frames; exit: nothing */
void animatedNothing(Object *obj, ObjectEntry *entry) {
}

/* @implements 0x80037D6C us pigShipInit
   WHAT IT DOES: nothing
   HOW: the loop needs no more than the animation gives
   WAITS: no
   entry: the object, its entry; exit: nothing */
void pigShipInit(Object *obj, ObjectEntry *entry) {
}

/* @implements 0x80037D78 us pigShipLoop
   WHAT IT DOES: moves the pig's ship and fires its lasers while the animation asks for it
   HOW: bit 0 of the particle flags; each of the model's attachment points fires a bolt backwards,
   every 20 frames
   WAITS: no
   entry: the object, frames; exit: its place, prop1 the time to the next shots, new bolts */
void pigShipLoop(Object *obj, s32 updateRate) {
    ModelInstance *instance;
    ObjectModel *model;
    f32 x;
    f32 y;
    f32 z;
    s32 index;
    s32 i;
    MtxF mtx;
    MtxF bolt_mtx;
    ObjectEntry entry;
    Transform trans;
    Object *bolt;

    actorUpdate(obj, updateRate, obj);
    instance = obj->models[0];
    if (instance != NULL) {
        model = instance->model;
        if (obj->prop1.i > 0) {
            obj->prop1.i -= updateRate;
        } else {
            obj->prop1.i = 0;
        }
        if (obj->attach != NULL && obj->prop1.i == 0) {
            if (obj->particleFlags & 1) {
                obj->prop1.i = 20;
                mtxFromTransform(mtx, &obj->trans);
                trans.x = 0.0f;
                trans.y = 0.0f;
                trans.z = 0.0f;
                trans.scale = 1.0f;
                trans.yaw = obj->trans.yaw;
                trans.pitch = obj->trans.pitch;
                trans.roll = 0;
                mtxFromTransform(bolt_mtx, &trans);
                for (i = 0; i < obj->attach->count; i++) {
                    index = obj->attach->partIndices[i];
                    if (index >= 0 && index < model->attachPointCount && obj->vertices != NULL) {
                        x = obj->vertices[model->attachPoints[index]].x;
                        y = obj->vertices[model->attachPoints[index]].y;
                        z = obj->vertices[model->attachPoints[index]].z;
                        guMtxXFMF(mtx, x, y, z, &x, &y, &z);
                        entry.x = x;
                        entry.y = y;
                        entry.z = z;
                        entry.size = sizeof(ObjectEntry);
                        entry.objectId = OBJECT_LASER_BOLT;
                        bolt = objectSpawn(&entry, 1);
                        if (bolt != NULL) {
                            bolt->entry = NULL;
                            bolt->trans.yaw = obj->trans.yaw + 0x8000;
                            bolt->trans.pitch = -obj->trans.pitch;
                            bolt->prop0.i = 60;
                            guMtxXFMF(bolt_mtx, 0.0f, 0.0f, -30.0f, &bolt->velX, &bolt->velY, &bolt->velZ);
                            soundPointPlay(SOUND_LASER, obj->trans.x, obj->trans.y, obj->trans.z, 4, NULL);
                        }
                    }
                }
            }
        }
    }
}

/* @implements 0x800380F8 us hoverAnimatedLoop
   WHAT IT DOES: moves a hovercraft of an animation and turns its fan
   HOW: the fan is the third attached object of three, else the first; it shows its models in turn, 30 a
   second
   WAITS: no
   entry: the object, frames; exit: its place, the fan's model */
void hoverAnimatedLoop(Object *obj, s32 updateRate) {
    Object *fan;

    actorUpdate(obj, updateRate, obj);
    if (obj->attach != NULL && obj->attach->count > 0) {
        if (obj->attach->count == 3) {
            fan = obj->attach->objects[2];
        } else {
            fan = obj->attach->objects[0];
        }
        fan->trans.yaw = 0x4000;
        if (gTickWhole) {
            fan->modelIndex++;
            if (fan->modelIndex == fan->header->numberOfModelIds) {
                fan->modelIndex = 0;
            }
        }
    }
}

/* @implements 0x8003818C us solidAnimatedInit
   WHAT IT DOES: makes a moved object solid (kinds 70 and 103)
   HOW: by its model's faces, against models too
   WAITS: no
   entry: the object, its entry; exit: the interaction set */
void solidAnimatedInit(Object *obj, ObjectEntry *entry) {
    obj->interaction->flags = HIT_MODELS | HIT_PUSHED;
    obj->interaction->type = HIT_FACES;
    obj->interaction->hitboxRadius = 20;
    obj->interaction->weight = 0;
}

/* @implements 0x800381C0 us solidAnimatedLoop
   WHAT IT DOES: moves a solid object of an animation
   HOW: along its steps
   WAITS: no
   entry: the object, frames; exit: its place */
void solidAnimatedLoop(Object *obj, s32 updateRate) {
    actorUpdate(obj, updateRate, obj);
}

/* @implements 0x800381E0 us solidPlainInit
   WHAT IT DOES: makes an object solid (kinds 72, 95 and 104)
   HOW: by its model's faces
   WAITS: no
   entry: the object, its entry; exit: the interaction set */
void solidPlainInit(Object *obj, ObjectEntry *entry) {
    obj->interaction->flags = HIT_PUSHED;
    obj->interaction->type = HIT_FACES;
    obj->interaction->hitboxRadius = 20;
    obj->interaction->weight = 0;
}

/* @implements 0x80038214 us solidNoisyInit
   WHAT IT DOES: makes a moved object with a sound solid (kinds 96 and 101)
   HOW: by its model's faces, against models too
   WAITS: no
   entry: the object, its entry; exit: the interaction set */
void solidNoisyInit(Object *obj, ObjectEntry *entry) {
    obj->interaction->flags = HIT_MODELS | HIT_PUSHED;
    obj->interaction->type = HIT_FACES;
    obj->interaction->hitboxRadius = 20;
    obj->interaction->weight = 0;
}

/* @implements 0x80038248 us solidPlainNoisyInit
   WHAT IT DOES: makes a moved object with a sound solid (kinds 97 and 102)
   HOW: by its model's faces
   WAITS: no
   entry: the object, its entry; exit: the interaction set */
void solidPlainNoisyInit(Object *obj, ObjectEntry *entry) {
    obj->interaction->flags = HIT_PUSHED;
    obj->interaction->type = HIT_FACES;
    obj->interaction->hitboxRadius = 20;
    obj->interaction->weight = 0;
}

/* @implements 0x8003827C us solidNoisyLoop
   WHAT IT DOES: moves an object of an animation and lets its sound go with it
   HOW: starts the sound the animation gives and moves it while it plays
   WAITS: no
   entry: the object, frames; exit: its place, the sound */
void solidNoisyLoop(Object *obj, s32 updateRate) {
    ActorState *data;

    data = obj->data.any;
    if (data->soundId == 0 && data->nextSound != 0) {
        data->soundId = data->nextSound & 0xFF;
    }
    if (data->soundId != 0) {
        if (data->movingSound == NULL) {
            soundPointPlay(data->soundId, obj->trans.x, obj->trans.y, obj->trans.z, 1, &data->movingSound);
        } else {
            soundPointMove(data->movingSound, obj->trans.x, obj->trans.y, obj->trans.z);
        }
    }
    actorUpdate(obj, updateRate, obj);
}

/* @implements 0x80038330 us animatedNothing2
   WHAT IT DOES: nothing (unreached)
   HOW: -
   WAITS: no
   entry: an object and an entry or the frames; exit: nothing */
void animatedNothing2(Object *obj, ObjectEntry *entry) {
}

/* beatRound: how far a new character's dance has gone round, 0 to 1, when it takes so many times two beats
   entry: which of them, where the music is in its two beats, how many; exit: the part */
static f32 beatRound(s32 which, f32 beat, s32 loops) {
    if (which < 0 || which >= NEW_RACERS) {
        return beat;
    }
    if (beat < sNewBeat[which]) {
        sNewBeats[which]++;
    }
    sNewBeat[which] = beat;
    return (sNewBeats[which] % loops + beat) / loops;
}

/* @implements 0x8003833C us characterSelectLoop
   WHAT IT DOES: moves a character of the selection screen
   HOW: one that players stand on dances and shows their numbers in turn, 16 frames each, on the
   batches with the first four textures; one whose player has chosen makes particles. Animations
   marked so keep time with the music's beat, there and back; one of the new characters' that ends as
   it began goes round
   WAITS: no
   entry: the object, frames; exit: animationId, animFrame, the model's batches */
void characterSelectLoop(Object *obj, s32 updateRate) {
    s32 i;
    s32 character;
    s32 found;                  /* then the player's number */
    ModelInstance *instance;
    ActorState *data;
    s32 count;
    ObjectModel *model;
    s8 *chosen;
    u8 *characters;
    u8 *frames;
    u8 *shown;
    u8 players[4];
    u8 playerCount;
    f32 beat;
    f32 feetX;
    f32 feetY;
    f32 headX;
    f32 headY;

    found = FALSE;
    actorUpdate(obj, updateRate, NULL);
    data = obj->data.any;
    obj->particleFlags = 0;
    if (data == NULL) {
        return;
    }
    instance = obj->models[obj->modelIndex];
    if (instance == NULL) {
        return;
    }
    model = instance->model;
    if (menuCodeBit1()) {
        if (menuCodeBit0()) {
            characters = gCharactersAll;
            count = 10;
        } else {
            characters = gCharactersWithB;
            count = 9;
        }
    } else {
        if (menuCodeBit0()) {
            characters = gCharactersWithA;
            count = 9;
        } else {
            characters = gCharactersFirst;
            count = 8;
        }
    }
    for (character = 0; character < count && !found; character++) {
        if (data->track == characters[character]) {
            found = TRUE;
        }
    }
    if (found) {
        character--;
        frames = &gCharacterFrames[character];
        shown = &gCharacterShown[character];
    } else if (data->track >= TRACK_NEW_SELECT && data->track < TRACK_NEW_SELECT + NEW_RACERS) {
        found = TRUE;
        character = count + data->track - TRACK_NEW_SELECT;
        frames = &sNewFrames[character - count];
        shown = &sNewShown[character - count];
    }
    if (found) {
        if (cameraProject(obj->trans.x, obj->trans.y, obj->trans.z, &feetX, &feetY, NULL) &&
            cameraProject(obj->trans.x, obj->trans.y + CHARACTER_HEIGHT, obj->trans.z, &headX, &headY, NULL)) {
            selectTouch(character, feetX, headY, feetY);
        }
        obj->animationId = 1;
        for (found = 0, playerCount = 0; found < 4; found++) {
            if (menuCharacterOf(found) == character) {
                players[playerCount++] = found;
            }
        }
        *frames += updateRate;
        if (*frames >= 16) {
            *frames &= 0xF;
            (*shown)++;
        }
        if (*shown >= playerCount) {
            *shown = 0;
        }
        if (playerCount > 0) {
            chosen = menuCharacters();
            for (i = 0; i < playerCount; i++) {
                if (chosen[players[i]] == 1) {
                    obj->particleFlags = 1;
                    emittersUpdate(obj, updateRate);
                }
            }
            for (i = 0; i < model->numberOfBatches; i++) {
                if (((TriangleBatch *) model->batches)[i].textureIndex >= 0
                    && ((TriangleBatch *) model->batches)[i].textureIndex < 4) {
                    ((TriangleBatch *) model->batches)[i].textureIndex = players[*shown];
                }
            }
            obj->animationId = 0;
        }
    }
    if (obj->animationId >= 0 && obj->animationId < model->numberOfAnimations) {
        character = ((ModelAnimation *) model->animations)[obj->animationId].frames - 1;
        character <<= 4;
        if (data->loopMode == 1) {
            beat = musicBeat();
            if (((ModelMotion *) model->animations)[obj->animationId].data->loops != 0) {
                obj->animFrame = character * beatRound(data->track - TRACK_NEW_SELECT, beat,
                                                       ((ModelMotion *) model->animations)[obj->animationId].data->loops);
            } else if (beat > 0.5) {
                beat = beat - 0.5;
                beat = beat * 2.0;
                obj->animFrame = character - beat * character;
            } else {
                beat = beat * 2;
                obj->animFrame = character * beat;
            }
        }
    }
}

/* @implements 0x80038710 us cameraAnimatedLoop
   WHAT IT DOES: moves the camera of an animation and hands its place to the view
   HOW: only while the animation runs and no camera of higher priority was taken this frame
   WAITS: no
   entry: the object, frames; exit: the cutscene camera set */
void cameraAnimatedLoop(Object *obj, s32 updateRate) {
    s32 done;
    s32 taken;
    ActorState *data;

    data = obj->data.any;
    if (cutsceneGetId() == 0 && dsFlightIs(data->view)) {
        obj->trans.flags |= OBJECT_HIDDEN;
        if (dsFlightUpdate(data->view)) {
            actorClaimPriority(data->priority);
        }
        return;
    }
    done = actorUpdate(obj, updateRate, obj);
    obj->trans.flags |= OBJECT_HIDDEN;
    if (done == 0) {
        if (cameraGetLayout() == 0) {
            taken = actorClaimPriority(data->priority);
        } else {
            taken = 1;
        }
        if (taken) {
            cameraPlaceCutscene(data->view, obj->trans.x, obj->trans.y, obj->trans.z, 0x8000 - obj->trans.yaw,
                          -obj->trans.pitch, obj->trans.roll);
        }
    }
}

/* @implements 0x800387C0 us animatedNothing3
   WHAT IT DOES: nothing (unreached)
   HOW: -
   WAITS: no
   entry: an object and an entry or the frames; exit: nothing */
void animatedNothing3(Object *obj, ObjectEntry *entry) {
}

/* @implements 0x800387CC us carAnimatedLoop
   WHAT IT DOES: moves the place where a racer is held in a cutscene
   HOW: prop0 is the racer's number and 1; the racer follows holder while the animation runs
   WAITS: no
   entry: the object, frames; exit: prop1 whether it is over, holder */
void carAnimatedLoop(Object *obj, s32 updateRate) {
    Object *racerObj;
    s32 done;
    Racer *racer;

    racerObj = NULL;
    if (obj->prop0.i != 0) {
        racerObj = racerGet(obj->prop0.i - 1);
    }
    done = actorUpdate(obj, updateRate, obj);
    obj->prop1.i = done;
    obj->trans.flags |= OBJECT_HIDDEN;
    if (done == 0 && racerObj != NULL) {
        racer = racerObj->data.racer;
        racer->holder = obj;
    }
}

/* @implements 0x800391C8 us dinosaurInit
   WHAT IT DOES: makes the big dinosaur solid
   HOW: by the balls of its model
   WAITS: no
   entry: the object, its entry; exit: the interaction set */
void dinosaurInit(Object *obj, ObjectEntry *entry) {
    obj->interaction->flags = HIT_PUSHED;
    obj->interaction->type = HIT_MODEL_BALLS;
    obj->interaction->hitboxRadius = 20;
    obj->interaction->weight = 0;
}

/* @implements 0x800391FC us dinosaurLoop
   WHAT IT DOES: walks the dinosaur on, with its steps and its roar
   HOW: for a second after a racer came near it walks twice as fast
   WAITS: no
   entry: the object, frames; exit: its place, prop0 the time it still hurries */
void dinosaurLoop(Object *obj, s32 updateRate) {
    s32 frame;

    if (obj->prop0.i > 0) {
        obj->prop0.i -= updateRate;
        updateRate <<= 1;
    } else {
        obj->prop0.i = 0;
    }
    frame = obj->animFrame;
    actorUpdate(obj, updateRate, obj);
    objectStepNoise(obj, 0, frame, 172, 173);
    if (obj->interaction->distance < 255 && obj->prop0.i == 0) {
        obj->prop0.i = 60;
        soundPointPlay(SOUND_DINOSAUR, obj->trans.x, obj->trans.y, obj->trans.z, 4, NULL);
    }
}
