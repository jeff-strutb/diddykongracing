/* objectfree.c: takes objects away. An object that is to go is put on a list; the list is worked
 * off at a point of the frame where nobody holds a pointer to one.
 */
#include "objectparts.h"
#include "objectmap.h"
#include "particle.h"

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
#define KIND_BUTTERFLY 61
#define KIND_67 67
#define KIND_76 76
#define KIND_83 83
#define KIND_85 85
#define KIND_116 116

extern Object *gSwapObjects[];
extern s8 gSwapCount;
extern Object **gObjects;
extern s32 gObjectCount;
extern s32 gObjectParticleCount;
extern s16 gObjectListSplit;
extern Object **gObjectsToFree;
extern s32 gObjectsToFreeCount;

/* @implements 0x8000FFB8 us objectFree
   WHAT IT DOES: marks an object to be destroyed
   HOW: puts it on the list objectsFlushFreed works off; one that is on it is not put there again
   WAITS: no
   entry: the object; exit: the list */
void objectFree(Object *obj) {
    s32 i;

    for (i = 0; i < gObjectsToFreeCount; i++) {
        if (gObjectsToFree[i] == obj) {
            return;
        }
    }
    gObjectsToFree[gObjectsToFreeCount] = obj;
    gObjectsToFreeCount++;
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
    Object *other;
    Racer *racer;
    WeaponState *weapon;
    ShotData *shot;
    ActorState *actor;
    Butterfly *butterfly;

    if (obj->trans.flags & OBJECT_IS_PARTICLE) {
        particleFree((Particle *) obj);
        gObjectParticleCount--;
        return;
    }
    if (obj->attach != NULL) {
        for (j = 0; j < obj->attach->count; j++) {
            other = obj->attach->objects[j];
            objectFreeModels(other, other->header->numberOfModelIds, other->header->modelType);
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
            /* (when all go, the list still has those that are gone) */
            for (j = 0; j < gObjectCount && !all; j++) {
                other = gObjects[j];
                if (other->behaviorId == KIND_BUTTERFLY) {
                    butterfly = other->data.any;
                    if (butterfly->target == obj) {
                        butterfly->target = NULL;
                        butterfly->state = 1;       /* it flies about, looking for somebody else */
                    }
                }
            }
            break;
        case KIND_5:
        case KIND_18:
            weapon = obj->data.any;
            if (weapon->sound != NULL) {
                soundPointStop(weapon->sound);
                weapon->sound = NULL;
                if (obj->behaviorId == KIND_18) {
                    rocketSoundsRemove();
                }
            }
            break;
        case KIND_116:
            shot = obj->data.any;
            if (shot->sound != NULL) {
                soundStop(shot->sound);
            }
            break;
        case 96:
        case 97:
        case 101:
        case 102:
            actor = obj->data.any;
            if (actor->movingSound != NULL) {
                soundPointStop(actor->movingSound);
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
            actor = obj->data.any;
            if (actor->sound != NULL) {
                soundStop(actor->sound);
            }
            break;
    }
    if (obj->behaviorId == KIND_RACER) {
        racer = obj->data.racer;
        if (racer->surfaceSound != NULL) {
            soundStop(racer->surfaceSound);
        }
        if (racer->skidSound != NULL) {
            soundStop(racer->skidSound);
        }
        if (racer->unusedSkidSound != NULL) {
            soundStop(racer->unusedSkidSound);
        }
        if (racer->unusedCarSound != NULL) {
            soundStop(racer->unusedCarSound);
        }
        if (racer->squashSound != NULL) {
            soundStop(racer->squashSound);
        }
        if (racer->voiceSound != NULL) {
            soundPointStop(racer->voiceSound);
        }
        if (racer->shieldSound != NULL) {
            soundPointStop(racer->shieldSound);
        }
        if (racer->magnetSound != NULL) {
            soundStop(racer->magnetSound);
        }
        vehicleSoundFree(obj);
        for (i = 0; i < gObjectCount && !all; i++) {
            if ((gObjects[i]->trans.flags & OBJECT_IS_PARTICLE) && obj == gObjects[i]->owner) {
                gObjects[i]->owner = NULL;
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
    objectFreeModels(obj, obj->header->numberOfModelIds, obj->header->modelType);
    for (i = 0; i < obj->header->particleCount; i++) {
        emitterFreeTrail(&obj->particleEmitters[i]);
    }
    objectHeaderRelease(obj->kind);
    memFree(obj);
}
