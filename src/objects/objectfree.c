/* objectfree.c: takes objects away. An object that is to go is put on a list; the list is worked
 * off at a point of the frame where nobody holds a pointer to one.
 */
#include "objectparts.h"
#include "racer.h"

/* the kinds that keep something of their own (Object.behaviorId) */
#define KIND_5 5
#define KIND_12 12
#define KIND_18 18
#define KIND_33 33
#define KIND_36 36
#define KIND_43 43
#define KIND_44 44
#define KIND_49 49
#define KIND_59 59
#define KIND_MESH 61
#define KIND_67 67
#define KIND_76 76
#define KIND_83 83
#define KIND_85 85
#define KIND_116 116

typedef struct {
    s32 emt_0[8];
} Emitter;

/* The sounds a kind keeps going, in its own data */
typedef struct {
    s32 snd_0[6];               /* 0x00 */
    s32 keySound;               /* 0x18 */
    void *shotSound;            /* 0x1C */
    s32 movingSound;            /* 0x20 */
} KindSounds;

extern s32 gObjectKindCount;
extern Object *gSwapObjects[];
extern s8 gSwapCount;
extern Object **gObjects;
extern s32 gObjectCount;
extern s32 gObjectParticleCount;
extern s16 gObjectListSplit;
extern s32 D_8011AE88;
extern s16 *gObjectIdToKind;
extern s32 gLastObjectId;
extern Object **gObjectsToFree;
extern s32 gObjectsToFreeCount;

void objectLogAdd(s16 id);
void particleFree(Object *particle);
void modelFreeInstance(s32 model);
void spriteFree(Sprite *sprite);
void textureFree(Texture *texture);
void memFree(void *data);
void lightRemove(void *light);
void soundPointStop(void *sound);
void soundStop(s32 sound);
void rocketSoundsRemove(void);
void swellRemove(Object *obj);
void flareRemove(Object *obj);
void flareRemoveBlocker(Object *obj);
void vehicleSoundFree(Object *obj);
void emitterFreeTrail(Emitter *emitter);
void objectHeaderRelease(s32 kind);
void objectDestroy(Object *obj, s32 all);

/* @implements 0x8000FFB8 us objectFree
   WHAT IT DOES: marks an object to be destroyed
   HOW: puts it on the list objectsFlushFreed works off
   WAITS: no
   entry: the object; exit: the list */
void objectFree(Object *obj) {
    objectLogAdd(obj->objectId | 0x8000);
    gObjectsToFree[gObjectsToFreeCount] = obj;
    gObjectsToFreeCount++;
}

/* @implements 0x80010018 us objectLastId
   WHAT IT DOES: the highest number an entry may have
   HOW: gLastObjectId
   WAITS: no
   entry: nothing; exit: the number (unreached) */
s32 objectLastId(void) {
    return gLastObjectId;
}

/* @implements 0x80010028 us objectIdHasKind
   WHAT IT DOES: whether an entry's number stands for a kind of object there is
   HOW: looks its kind up
   WAITS: no
   entry: the number; exit: TRUE or FALSE (unreached) */
s32 objectIdHasKind(s32 id) {
    return gObjectIdToKind[id] < gObjectKindCount;
}

/* @implements 0x8001004C us objectsFlushFreed
   WHAT IT DOES: destroys the objects that were marked
   HOW: takes each out of the list of objects, closing the gap; one that is not in it is destroyed
   all the same. Destroying one may mark more, which are done too
   WAITS: no
   entry: the marked objects; exit: none left */
void objectsFlushFreed(void) {
    s32 i;
    s32 j;
    s32 found;
    Object *obj;

    D_8011AE88 = 0;
    for (i = 0; i < gObjectsToFreeCount; i++) {
        obj = gObjectsToFree[i];
        found = -1;
        for (j = 0; j < gObjectCount; j++) {
            if (obj == gObjects[j]) {
                found = j;
            }
        }
        if (found != -1) {
            if (found < gObjectListSplit) {
                gObjectListSplit--;
            }
            gObjectCount--;
            for (j = found; j < gObjectCount; j++) {
                gObjects[j] = gObjects[j + 1];
            }
        }
        objectDestroy(obj, FALSE);
    }
    if (i > 0); /* a test that left no code */
    gObjectsToFreeCount = 0;
}

/* @implements 0x800101AC us objectDestroy
   WHAT IT DOES: frees an object with its parts, lights, sounds, textures, models and emitters
   HOW: a particle has its own way; what a kind keeps besides is freed by the kind
   WAITS: no
   entry: the object, whether all objects go at once; exit: nothing */
void objectDestroy(Object *obj, s32 all) {
    s32 i;
    s32 j;
    s32 count;
    s32 modelType;
    Object *other;
    Racer *racer;
    KindSounds *sounds;
    KindSounds *held;
    SixPointMesh *mesh;

    if (obj->trans.flags & OBJECT_IS_PARTICLE) {
        particleFree(obj);
        gObjectParticleCount--;
        return;
    }
    if (obj->attach != NULL) {
        for (j = 0; j < obj->attach->count; j++) {
            other = obj->attach->objects[j];
            modelType = other->header->modelType;
            count = other->header->numberOfModelIds;
            if (modelType == MODEL_3D) {
                for (i = 0; i < count; i++) {
                    modelFreeInstance((s32) other->models[i]);
                }
            } else {
                for (i = 0; i < count; i++) {
                    spriteFree((Sprite *) other->models[i]);
                }
            }
            objectHeaderRelease(other->kind);
            memFree(other);
        }
    }
    if (obj->lights != NULL) {
        for (j = 0; j < obj->header->lightSourceCount; j++) {
            lightRemove(obj->lights[j]);
        }
    }
    switch (obj->behaviorId) {
        case KIND_RACER:
        case KIND_85:
            for (j = 0; j < gObjectCount; j++) {
                other = gObjects[j];
                if (other->behaviorId == KIND_MESH) {
                    mesh = other->data.any;
                    if (mesh->owner == obj) {
                        mesh->owner = NULL;
                        mesh->ownerGone = TRUE;
                    }
                }
            }
            break;
        case KIND_5:
        case KIND_18:
            sounds = obj->data.any;
            if (sounds->shotSound != NULL) {
                soundPointStop(sounds->shotSound);
                sounds->shotSound = NULL;
                if (obj->behaviorId == KIND_18) {
                    rocketSoundsRemove();
                }
            }
            break;
        case KIND_116:
            sounds = obj->data.any;
            if (sounds->shotSound != NULL) {
                soundPointStop(sounds->shotSound);
            }
            break;
        case 96:
        case 97:
        case 101:
        case 102:
            held = obj->data.any;
            if (held->movingSound != 0) {
                soundPointStop((void *) held->movingSound);
            }
            break;
        case KIND_59:
            swellRemove(obj);
            break;
        case KIND_33:
            lightRemove(obj->data.any);
            break;
        case KIND_49:
            if (obj->data.obj != NULL && !all) {
                objectFree(obj->data.obj);
            }
            break;
        case KIND_83:
            i = 0;
            while (i < gSwapCount && obj != gSwapObjects[i]) {
                i++;
            }
            if (i < gSwapCount) {
                gSwapCount--;
                while (i < gSwapCount) {
                    gSwapObjects[i] = gSwapObjects[i + 1];
                    i++;
                }
            }
            break;
        case KIND_36:
        case KIND_67:
            if (obj->data.any != NULL) {
                memFree(obj->data.any);
            }
            break;
        case KIND_43:
            flareRemove(obj);
            break;
        case KIND_44:
            flareRemoveBlocker(obj);
            break;
        default:
            break;
    }
    switch (obj->behaviorId) {
        case KIND_12:
        case 50:
        case 51:
        case 53:
        case 54:
        case 56:
        case 70:
        case 72:
        case 80:
        case 81:
        case 84:
        case KIND_85:
        case 86:
        case 96:
        case 97:
        case 101:
        case 102:
        case 103:
        case 104:
        case 113:
        case 115:
        case 119:
            held = obj->data.any;
            if (held->keySound != 0) {
                soundStop(held->keySound);
            }
            break;
    }
    if (obj->behaviorId == KIND_RACER) {
        racer = obj->data.racer;
        if (racer->surfaceSound != NULL) {
            soundStop((s32) racer->surfaceSound);
        }
        if (racer->skidSound != NULL) {
            soundStop((s32) racer->skidSound);
        }
        if (racer->unusedSkidSound != NULL) {
            soundStop((s32) racer->unusedSkidSound);
        }
        if (racer->unusedCarSound != NULL) {
            soundStop((s32) racer->unusedCarSound);
        }
        if (racer->squashSound != NULL) {
            soundStop((s32) racer->squashSound);
        }
        if (racer->voiceSound != NULL) {
            soundPointStop(racer->voiceSound);
        }
        if (racer->shieldSound != NULL) {
            soundPointStop(racer->shieldSound);
        }
        if (*(s32 *) &racer->magnetSound != 0) {
            soundStop(*(s32 *) &racer->magnetSound);
        }
        vehicleSoundFree(obj);
        for (i = 0; i < gObjectCount; i++) {
            if ((gObjects[i]->trans.flags & OBJECT_IS_PARTICLE) && obj == (Object *) gObjects[i]->entry) {
                gObjects[i]->entry = NULL;
            }
            if (gObjects[i]->behaviorId == KIND_18 || gObjects[i]->behaviorId == KIND_76 ||
                gObjects[i]->behaviorId == KIND_5) {
                objectFree(gObjects[i]);
            }
        }
    }
    if (obj->shadow != NULL && obj->shadow->texture != NULL) {
        textureFree(obj->shadow->texture);
    }
    if (obj->waterEffect != NULL && obj->waterEffect->texture != NULL) {
        textureFree(obj->waterEffect->texture);
    }
    modelType = obj->header->modelType;
    count = obj->header->numberOfModelIds;
    if (modelType == MODEL_3D) {
        for (i = 0; i < count; i++) {
            if (obj->models[i] != NULL) {
                modelFreeInstance((s32) obj->models[i]);
            }
        }
    } else if (modelType == MODEL_TEXTURE) {
        for (i = 0; i < count; i++) {
            textureFree((Texture *) obj->models[i]);
        }
    } else {
        for (i = 0; i < count; i++) {
            spriteFree((Sprite *) obj->models[i]);
        }
    }
    if (obj->header->particleCount > 0) {
        for (i = 0; i < obj->header->particleCount; i++) {
            emitterFreeTrail(&((Emitter *) obj->particleEmitters)[i]);
        }
    }
    objectHeaderRelease(obj->kind);
    memFree(obj);
}
