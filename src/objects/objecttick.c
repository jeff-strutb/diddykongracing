/* objecttick.c: once a frame, lets every object of the level act and moves its pictures on. Then
 * what goes with it: the time to the start of a race, the noises a movement makes and the moving
 * of one object.
 */
#include "objectparts.h"
#include "racer.h"

#define KIND_5 5
#define KIND_15 15
#define KIND_33 33

#define COUNTDOWN 80                    /* where the count waits for the players */

#define BUTTON_A 0x8000
#define BUTTON_B 0x4000

/* The frames of an animation that make a noise: an asset, the frames behind it */
typedef struct {
    s8 count;                   /* 0x00 */
    s8 speed;                   /* 0x01  an eighth of it; read as unsigned */
    s8 strength;                /* 0x02 */
    s8 frames[1];               /* 0x03 */
} StepFrames;

/* What a kind keeps that shows a number of two digits */
typedef struct {
    s32 cnt_0[4];               /* 0x00 */
    u8 number;                  /* 0x10 */
} CounterData;

extern s8 gMoveAnywhere;
extern s8 gActorSignalSlot;
extern s8 gActorSignals[2];
extern s8 gRacersJustSpawned;
extern s8 gActorPriority;
extern s16 gFinishTimer;
extern s8 gActorsHold;
extern f32 gLastTicks;
extern s32 gObjectListsMade;
extern s32 gRaceCountdown;
extern s32 gRaceCountdownBefore;
extern s32 gRaceTicks;
extern Object **gObjects;
extern s32 gObjectCount;
extern s32 gFirstTickedObject;
extern s32 gObjectParticleCount;
extern Object **gSolidObjects;
extern s32 gSolidObjectCount;
extern s16 gCutscene;
extern Object **gRacers;
extern Object **gRacersByPlace;
extern Object **gRacersByIndex;
extern s32 gRacerCount;
extern s8 gChallengeDelay;
extern s8 gIntroSkipState;

void objectLogAdd(s16 id);
s32 hudIsInPlace(void);
void objectsCollide(void);
void cutsceneSwapOut(void);
void kindUpdate(Object *obj, s32 ticks);
void cutsceneSwapIn(s32 a);
void collisionUpdateMatrices(Object *obj);
void racerUpdate(Object *obj, s32 ticks);
s32 levelGetType(void);
void racerAiLearn(Object *obj, Racer *racer, s32 ticks);
void particleUpdate(Object *particle, s32 ticks);
void lightsUpdate(s32 ticks);
s32 lightsGetCount(void);
void objectSetLights(Object *obj);
void challengeStart(void);
void checkpointsInit(void);
void kind10Init(void);
void cutsceneInit(void);
void raceUpdatePlaces(s32 ticks);
void finishUpdate(s32 ticks);
void audioLinesUpdate(Object **racers, s32 count, s32 ticks);
void dialogueEnd(void);
void contactsTick(void);
s32 joypadNew(s32 player);
void cutsceneSetId(s32 a);
s32 trophyRaceWorld(void);
s32 menuIsTracksMode(void);
void exitStart(s32 a);
void textureAnimate(Texture *texture, u32 *flags, s32 *frame, s32 ticks);
void *assetGet(s32 asset);
void cameraShakeNear(f32 x, f32 y, f32 z, f32 distance, f32 strength);
void soundPointPlay(u16 sound, f32 x, f32 y, f32 z, s32 flags, void **handle);
LevelModel *trackGetLevelModel(void);
BoundingBox *blockGetBounds(s32 block);
s32 blockAt(f32 x, f32 y, f32 z);
void objectsFlushFreed(void);
void boostsUpdate(s32 ticks);
void racerChangeVehicleTick(void);
void objectScrollTexture(Object *obj, s32 ticks);
void objectModelsAge(void);

/* @draft 0x80010994 us objectsTick
   WHAT IT DOES: moves everything in the level on by one frame
   HOW: the platforms first, then the other objects, then the racers in their order, the boosts, the
   things that follow a racer, the particles and the lights. Objects made on the way wait for the
   next frame
   WAITS: no
   entry: ticks since the last frame; exit: the objects */
void objectsTick(s32 ticks) {
    s32 i;
    s32 j;
    s32 last;
    Object *obj;
    s32 buttons;
    Racer *racer;

    objectLogAdd(-1);
    gRaceCountdownBefore = gRaceCountdown;
    if (gRaceCountdown > 0 && hudIsInPlace()) {
        gRaceCountdown -= ticks;
        gRaceTicks = 0;
    } else {
        gRaceTicks += ticks;
    }
    if (gRaceCountdown <= 0) {
        gRaceCountdown = 0;
    }
    gActorPriority = 0;
    gActorSignalSlot = 1 - gActorSignalSlot;
    gActorSignals[gActorSignalSlot] = 0;
    for (last = 0; last < gRacerCount; last++) {
        racer = gRacers[last]->data.racer;
        racer->prevX = gRacers[last]->trans.x;
        racer->prevY = gRacers[last]->trans.y;
        racer->prevZ = gRacers[last]->trans.z;
    }
    objectModelsAge();
    objectsCollide();
    cutsceneSwapOut();
    for (i = 0; i < gSolidObjectCount; i++) {
        kindUpdate(gSolidObjects[i], ticks);
    }
    cutsceneSwapIn(1);
    for (i = 0; i < gSolidObjectCount; i++) {
        collisionUpdateMatrices(gSolidObjects[i]);
    }
    last = gObjectCount;
    for (i = gFirstTickedObject; i < last; i++) {
        obj = gObjects[i];
        if (!(obj->trans.flags & OBJECT_IS_PARTICLE) && obj->behaviorId != KIND_33 && obj->behaviorId != KIND_5 &&
            obj->behaviorId != KIND_15) {
            if (obj->interaction != NULL) {
                if (obj->interaction->type != 2) {
                    kindUpdate(obj, ticks);
                }
            } else {
                kindUpdate(obj, ticks);
            }
            if (obj->header->modelType == MODEL_3D) {
                for (j = 0; j < obj->header->numberOfModelIds; j++) {
                    if (obj->models[j] != NULL) {
                        obj->models[j]->model->animationTicks = ticks;
                    }
                }
                if (obj->header->scrollTexture != 255) {
                    objectScrollTexture(obj, ticks);
                }
            }
        }
    }
    for (i = 0; i < gRacerCount; i++) {
        racerUpdate(gRacers[i], ticks);
    }
    if (!levelGetType()) {
        for (i = 0; i < gRacerCount; i++) {
            racer = gRacersByPlace[i]->data.racer;
            if (racer->playerIndex != -1) {
                racerAiLearn(gRacersByPlace[i], racer, ticks);
                i = gRacerCount;
            }
        }
    }
    boostsUpdate(ticks);
    for (i = gFirstTickedObject; i < last; i++) {
        obj = gObjects[i];
        if ((!(obj->trans.flags & OBJECT_IS_PARTICLE) && obj->behaviorId == KIND_5) || obj->behaviorId == KIND_15) {
            kindUpdate(obj, ticks);
        }
    }
    if (gObjectParticleCount > 0) {
        for (i = gFirstTickedObject; i < last; i++) {
            obj = gObjects[i];
            if (obj->trans.flags & OBJECT_IS_PARTICLE) {
                particleUpdate(obj, ticks);
            }
        }
    }
    lightsUpdate(ticks);
    if (lightsGetCount() > 0) {
        for (i = gFirstTickedObject; i < gObjectCount; i++) {
            obj = gObjects[i];
            if (!(obj->trans.flags & OBJECT_IS_PARTICLE) && obj->shading != NULL) {
                objectSetLights(obj);
            }
        }
    }
    cutsceneSwapIn(0);
    if (gChallengeDelay != 0) {
        challengeStart();
    }
    if (gObjectListsMade == 0) {
        objectsFlushFreed();
        checkpointsInit();
        kind10Init();
        cutsceneInit();
    }
    if (gRacerCount != 0) {
        if (gFinishTimer == 0) {
            raceUpdatePlaces(ticks);
        } else {
            finishUpdate(ticks);
        }
    }
    audioLinesUpdate(gRacersByIndex, gRacerCount, ticks);
    gObjectListsMade = 1;
    gLastTicks = ticks;
    gRacersJustSpawned = 0;
    gActorsHold = 0;
    racerChangeVehicleTick();
    dialogueEnd();
    contactsTick();
    if (gIntroSkipState == 1) {
        if (gRaceCountdown == COUNTDOWN && gCutscene == 0) {
            buttons = 0;
            for (last = 0; last < 4; last++) {
                buttons |= joypadNew(last);
            }
            if (buttons & BUTTON_A) {
                cutsceneSetId(100);
            } else if ((buttons & BUTTON_B) && !trophyRaceWorld() && !menuIsTracksMode()) {
                exitStart(1);
            }
        }
    } else if (gIntroSkipState == 0) {
        gIntroSkipState = 1;
    }
}

/* @draft 0x80011134 us objectAnimateTextures
   WHAT IT DOES: moves the textures of an object's model that have several frames on
   HOW: textureAnimate counts in frames times 64; the fraction is not kept
   WAITS: no
   entry: the object, ticks; exit: the batches' frames */
void objectAnimateTextures(Object *obj, s32 ticks) {
    s32 i;
    s32 animated;
    s32 frame;
    ModelInstance *instance;
    ObjectModel *model;
    TriangleBatch *batches;
    Texture *texture;
    s32 textureIndex;

    instance = obj->models[obj->modelIndex];
    model = instance->model;
    animated = model->animatedBatches;
    batches = model->batches;
    for (i = 0; animated > 0 && i < model->numberOfBatches; i++) {
        if (batches[i].flags & BATCH_ANIMATED) {
            textureIndex = batches[i].textureIndex;
            if (textureIndex != BATCH_NO_TEXTURE) {
                texture = ((ModelTexture *) model->textures)[textureIndex].texture;
                frame = batches[i].frame;
                frame <<= 6;
                textureAnimate(texture, &batches[i].flags, &frame, ticks);
                batches[i].frame = frame >> 6;
            }
        }
    }
}

/* @draft 0x80011264 us objectShowNumber
   WHAT IT DOES: puts an object's number on its model
   HOW: the texture with more than nine frames has the ones, the other the tens from 1 on; a frame
   is four steps
   WAITS: no
   entry: the model, the object; exit: the batches' frames */
void objectShowNumber(ObjectModel *model, Object *obj) {
    s32 i;
    s32 ones;
    s32 tens;
    s32 base;
    TriangleBatch *batches;
    Texture *texture;
    CounterData *counter;
    s32 textureIndex;

    if (model->animatedBatches > 0) {
        counter = obj->data.any;
        batches = model->batches;
        base = 10;
        ones = counter->number;
        tens = (ones / base - 1) << 2;
        ones = (ones % base) << 2;
        for (i = 0; i < model->numberOfBatches; i++) {
            if (batches[i].flags & BATCH_ANIMATED) {
                textureIndex = batches[i].textureIndex;
                if (textureIndex != BATCH_NO_TEXTURE) {
                    texture = ((ModelTexture *) model->textures)[textureIndex].texture;
                    if (texture->frames > TENTH_FRAME) {
                        batches[i].frame = ones;
                    } else if (tens >= 0) {
                        batches[i].frame = tens;
                    }
                }
            }
        }
    }
}

/* @implements 0x80011364 us objectsNothing
   WHAT IT DOES: nothing
   HOW: empty
   WAITS: no
   entry: a number; exit: nothing (unreached) */
void objectsNothing(s32 unused) {
}

/* @implements 0x8001136C us objectsAreNew
   WHAT IT DOES: whether objects were asked to be looked at again
   HOW: gObjectListsMade is 0 until the frame has done it
   WAITS: no
   entry: nothing; exit: TRUE or FALSE (unreached) */
s32 objectsAreNew(void) {
    if (gObjectListsMade != 0) {
        return FALSE;
    }
    return TRUE;
}

/* @implements 0x80011390 us objectsSetNew
   WHAT IT DOES: has the lists made from the objects made anew at the end of the frame
   HOW: clears gObjectListsMade
   WAITS: no
   entry: nothing; exit: the flag */
void objectsSetNew(void) {
    gObjectListsMade = 0;
}

/* @implements 0x8001139C us raceCountdown
   WHAT IT DOES: the ticks to the start of the race
   HOW: gRaceCountdown
   WAITS: no
   entry: nothing; exit: ticks, 0 when it runs */
s32 raceCountdown(void) {
    return gRaceCountdown;
}

/* @implements 0x800113AC us raceCountdownBefore
   WHAT IT DOES: the ticks to the start as they were a frame ago
   HOW: gRaceCountdownBefore
   WAITS: no
   entry: nothing; exit: ticks */
s32 raceCountdownBefore(void) {
    return gRaceCountdownBefore;
}

/* @implements 0x800113BC us raceTicks
   WHAT IT DOES: the ticks since the start of the race
   HOW: gRaceTicks
   WAITS: no
   entry: nothing; exit: ticks (unreached) */
s32 raceTicks(void) {
    return gRaceTicks;
}

/* @draft 0x800113CC us objectStepNoise
   WHAT IT DOES: shakes the cameras and makes a noise when an animation reaches certain frames, as a
   foot coming down
   HOW: compares the frame before with the frame now, both ways; two noises in turn
   WAITS: no
   entry: the object, which of its lists, the frame before, the two noises; exit: 0 or the number of
   the frame in the list, from 1 */
s32 objectStepNoise(Object *obj, s32 index, s32 before, s32 oddSound, s32 evenSound) {
    s32 i;
    s32 count;
    s32 now;
    s32 sound;
    StepFrames *steps;
    f32 distance;
    f32 strength;
    s32 result;

    result = 0;
    if (index < obj->header->stepListCount) {
        steps = assetGet((&obj->header->stepLists)[index]);
        distance = (steps->speed & 0xFF) * 8.0f;
        strength = steps->strength;
        count = steps->count;
        now = obj->animFrame;
        before >>= 4;
        now >>= 4;
        for (i = 0; i < count; i++) {
            if ((now >= steps->frames[i] && before < steps->frames[i]) ||
                (now <= steps->frames[i] && before > steps->frames[i])) {
                cameraShakeNear(obj->trans.x, obj->trans.y, obj->trans.z, distance, strength);
                if (i & 1) {
                    sound = oddSound;
                } else {
                    sound = evenSound;
                }
                soundPointPlay(sound, obj->trans.x, obj->trans.y, obj->trans.z, 4, NULL);
                result = i + 1;
                i = count;
            }
        }
    }
    return result;
}

/* @implements 0x80011560 us objectMoveAnywhere
   WHAT IT DOES: lets the next objectMove leave the level
   HOW: sets a flag objectMove clears
   WAITS: no
   entry: nothing; exit: gMoveAnywhere */
void objectMoveAnywhere(void) {
    gMoveAnywhere = TRUE;
}

/* @implements 0x80011570 us objectMove
   WHAT IT DOES: moves an object and finds the block of the level it is in
   HOW: when it is far outside the level it stays and belongs to no block. Only the far side in x is
   checked against the new place, the others against the old one: the ROM's
   WAITS: no
   entry: the object, how far it moves; exit: TRUE when it is outside */
s32 objectMove(Object *obj, f32 moveX, f32 moveY, f32 moveZ) {
    s32 blockX;
    s32 blockY;
    s32 blockZ;
    s32 outside;
    s32 left;
    LevelModel *level;
    BoundingBox *box;
    f32 newX;
    f32 newY;
    f32 newZ;
    f32 limit;

    level = trackGetLevelModel();
    newX = obj->trans.x + moveX;
    newY = obj->trans.y + moveY;
    newZ = obj->trans.z + moveZ;
    if (level == NULL) {
        gMoveAnywhere = FALSE;
        return FALSE;
    }
    outside = FALSE;
    limit = level->xMax + 1000.0;
    if (limit < newX) {
        outside = TRUE;
    }
    limit = level->xMin - 1000.0;
    if (obj->trans.x < limit) {
        outside = TRUE;
    }
    limit = level->yMax + 3000.0;
    if (limit < obj->trans.y) {
        outside = TRUE;
    }
    limit = level->yMin - 500.0;
    if (obj->trans.y < limit) {
        outside = TRUE;
    }
    limit = level->zMax + 1000.0;
    if (limit < obj->trans.z) {
        outside = TRUE;
    }
    limit = level->zMin - 1000.0;
    if (obj->trans.z < limit) {
        outside = TRUE;
    }
    if (gMoveAnywhere) {
        outside = FALSE;
    }
    gMoveAnywhere = FALSE;
    if (outside) {
        obj->cell = -1;
        return TRUE;
    }
    obj->trans.x = newX;
    obj->trans.y = newY;
    obj->trans.z = newZ;
    box = blockGetBounds(obj->cell);
    if (box == NULL) {
        obj->cell = blockAt((s32) newX, (s32) newY, (s32) newZ);
        return FALSE;
    } else {
        left = FALSE;
        blockX = newX;
        if (box->x2 < blockX || blockX < box->x1) {
            left = TRUE;
        }
        blockY = newY;
        if (box->y2 < blockY || blockY < box->y1) {
            left = TRUE;
        }
        blockZ = newZ;
        if (box->z2 < blockZ || blockZ < box->z1) {
            left = TRUE;
        }
        if (left) {
            blockX = blockAt(blockX, blockY, blockZ);
            if (blockX != -1) {
                obj->cell = blockX;
            }
        }
    }
    return FALSE;
}
