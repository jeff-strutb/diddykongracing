/* objectspawn.c: makes an object from its entry. The object and all that hangs on it lie one behind
 * the other in one piece of memory, each part on a multiple of 16 bytes.
 */
#include "objectparts.h"
#include "objectmap.h"
#include "light.h"
#include "particle.h"

extern Object **gObjects;
extern s32 gObjectCount;

static u32 gObjectSerial;               /* the last number objectNewSerial gave */

/* WHAT IT DOES: gives an object a number no other thing of the run has had
   HOW: counts. The drawing blends what goes under one number from tick to tick, so an object that is
   put somewhere else at once needs a new one, as a new object does
   WAITS: no
   entry: the object, or a particle; exit: Object.serial */
void objectNewSerial(Object *obj) {
    gObjectSerial++;
    obj->serial = gObjectSerial;
}

/* adds room for a part to the size of an object's memory; gives where the part begins */
static size_t roomFor(size_t *size, size_t bytes) {
    size_t start;

    start = *size;
    *size = start + ((bytes + 15) & ~(size_t) 15);
    return start;
}

/* loads the models from first to count, by their sort: models, textures or sprites; the first two models
   can be left out. FALSE when one is missing */
static s32 loadModels(Object *obj, s32 first, s32 count, s32 modelType, s32 parts, s32 flags) {
    s32 i;
    s32 *ids;
    s32 loaded;

    loaded = TRUE;
    ids = obj->header->modelIds;
    for (i = first; i < count; i++) {
        if (modelType == MODEL_3D) {
            if ((i == 0 && (flags & SPAWN_NO_MODEL_0)) || (i == 1 && (flags & SPAWN_NO_MODEL_1))) {
                continue;
            }
            obj->models[i] = modelNew(ids[i], parts);
            loaded &= obj->models[i] != NULL;
        } else if (modelType == MODEL_TEXTURE) {
            obj->textures[i] = textureLoad(ids[i]);
            loaded &= obj->textures[i] != NULL;
        } else {
            obj->sprites[i] = spriteLoad(ids[i], 10);
            loaded &= obj->sprites[i] != NULL;
        }
    }
    return loaded;
}

/* gives back an object that could not be finished: its textures, models, header and memory */
static void discard(Object *obj, s32 count, s32 modelType) {
    if (obj->shadow != NULL && obj->shadow->texture != NULL) {
        textureFree(obj->shadow->texture);
    }
    if (obj->waterEffect != NULL && obj->waterEffect->texture != NULL) {
        textureFree(obj->waterEffect->texture);
    }
    objectFreeModels(obj, count, modelType);
    objectHeaderRelease(obj->kind);
    modelsLimitMotions(0);
    memFree(obj);
}

/* @implements 0x8000EA54 us objectSpawn
   WHAT IT DOES: makes an object with its models, shadow, lights and parts
   HOW: finds out how many models there are and which parts, takes memory for all of it and fills it.
   When anything is missing all that was got is freed again. For kind 100 the variable that holds the
   sort of model is used to count the trophies, which leaves it at what is over: with a trophy of the
   fifth world its models are asked for as sprites, there are none, and it is not made
   WAITS: no
   entry: the entry, SPAWN_ flags; exit: the object or NULL */
Object *objectSpawn(ObjectEntry *entry, s32 flags) {
    s32 value;
    GameState *state;
    ObjectHeader *header;
    s32 i;
    s32 count;
    s32 parts;
    s32 kind;
    s32 modelIndex;
    size_t size;
    size_t dataSize;
    size_t models;
    size_t data;
    size_t shading;
    size_t shadow;
    size_t water;
    size_t interaction;
    size_t collision;
    size_t attach;
    size_t emitters;
    size_t lights;
    u8 *memory;
    Object *obj;

    state = gameStateGet();
    if ((flags & SPAWN_LISTED) && gObjectCount >= OBJECT_LIST_ROOM) {
        return NULL;
    }
    value = entry->objectId | ((entry->size & 0x80) << 1);
    if (flags & SPAWN_KIND) {
        kind = value;
    } else {
        kind = gObjectIdToKind[value];
    }
    if (kind >= gObjectKindCount) {
        kind = 0;
    }
    header = objectHeaderLoad(kind);
    if (header == NULL) {
        return NULL;
    }
    if (header->behaviorId == 99 && (state->cutsceneFlags & 1)) {
        objectHeaderRelease(kind);
        return NULL;
    }
    parts = kindParts(header->behaviorId);
    header->spawnCount++;
    count = header->numberOfModelIds;
    if (flags & SPAWN_ONE_MODEL) {
        count = 1;
    }
    value = header->modelType;
    modelIndex = 0;
    i = 0;                              /* the first model that is wanted */
    switch (header->behaviorId) {
        case 62:
            modelsLimitMotions(7);
            break;
        case 86:
            i = menuControllerOf(0);
            modelIndex = i;
            count = i + 1;
            break;
        case 91:
            i = (state->trophies >> ((state->world - 1) << 1)) & 3;
            if (i != 0) {
                i--;
                count = i + 1;
                modelIndex = i;
            }
            break;
        case 95:
            i = state->bossAmuletPieces;
            count = i + 1;
            modelIndex = i;
            break;
        case 100:
            value = state->trophies;
            for (count = 0; count < 4; count++) {
                if ((value & 3) == 3) {
                    i++;
                }
                value >>= 2;
            }
            modelIndex = i;
            count = i + 1;
            break;
        case 77:
            count = 1;
            if (menuIsAdventureTwo()) {
                header->modelIds[0] = header->modelIds[1];
            }
            header->numberOfModelIds = 1;
            break;
    }
    if (!(flags & SPAWN_KIND)) {
        switch (entry->objectId | ((entry->size & 0x80) << 1)) {
            case 203:
                count = 1;
                if (menuIsAdventureTwo()) {
                    header->modelIds[0] = header->modelIds[1];
                }
                header->numberOfModelIds = 1;
                break;
            case 25:
                count = 5;
                if (menuIsAdventureTwo()) {
                    for (i = 0; i < 5; i++) {
                        header->modelIds[i] = header->modelIds[i + 5];
                    }
                }
                header->numberOfModelIds = 5;
                i = 0;
                break;
        }
    }

    dataSize = kindDataSize(header->behaviorId);
    size = 0;
    roomFor(&size, sizeof(Object));
    models = roomFor(&size, (count > header->numberOfModelIds ? count : header->numberOfModelIds) * sizeof(ModelInstance *));
    data = roomFor(&size, dataSize);
    shading = roomFor(&size, parts & PART_SHADING ? sizeof(ObjectShading) : 0);
    shadow = roomFor(&size, parts & PART_SHADOW ? sizeof(ShadowData) : 0);
    water = roomFor(&size, parts & PART_WATER_EFFECT ? sizeof(ShadowData) : 0);
    interaction = roomFor(&size, parts & PART_INTERACTION ? sizeof(ObjectInteraction) : 0);
    collision = roomFor(&size, parts & PART_COLLISION ? sizeof(ObjectCollision) : 0);
    attach = roomFor(&size, header->attachPointCount > 0 ? sizeof(AttachPoints) : 0);
    emitters = roomFor(&size, header->particleCount * sizeof(ParticleEmitter));
    lights = roomFor(&size, header->lightSourceCount * sizeof(Light *));
    memory = memAlloc(size, COLOUR_OBJECTS);

    obj = (Object *) memory;
    objectNewSerial(obj);
    obj->trans.flags = OBJECT_FLAG_1;
    if (header->flags & 0x80) {
        obj->trans.flags |= OBJECT_FLAG_80;
    }
    obj->header = header;
    obj->trans.x = entry->x;
    obj->trans.y = entry->y;
    obj->trans.z = entry->z;
    obj->cell = blockAt(obj->trans.x, obj->trans.y, obj->trans.z);
    obj->kind = kind;
    obj->entry = entry;
    obj->objectId = entry->objectId | ((entry->size & 0x80) << 1);
    obj->trans.scale = header->scale;
    obj->radius = header->radius * obj->trans.scale;
    obj->opacity = 255;
    obj->modelIndex = modelIndex;
    obj->models = (ModelInstance **) (memory + models);
    if (!loadModels(obj, i, count, value, parts, flags)) {
        discard(obj, count, value);
        return NULL;
    }
    if (dataSize != 0) {
        obj->data.any = memory + data;
    }
    if (parts & PART_SHADING) {
        objectInitShading(obj, (ObjectShading *) (memory + shading), count);
    }
    if (parts & PART_SHADOW) {
        if (!objectInitShadow(obj, (ShadowData *) (memory + shadow))) {
            discard(obj, count, value);
            return NULL;
        }
    }
    if (parts & PART_WATER_EFFECT) {
        if (!objectInitWaterEffect(obj, (ShadowData *) (memory + water))) {
            discard(obj, count, value);
            return NULL;
        }
    }
    if (parts & PART_INTERACTION) {
        objectInitInteraction(obj, (ObjectInteraction *) (memory + interaction));
    }
    if (parts & PART_COLLISION) {
        objectInitCollision(obj, (ObjectCollision *) (memory + collision));
    }
    if (header->attachPointCount > 0 && header->attachPointCount < 10) {
        obj->attach = (AttachPoints *) (memory + attach);
    }
    if (header->particleCount > 0) {
        objectInitEmitters(obj, (ParticleEmitter *) (memory + emitters));
    }
    if (header->lightSourceCount > 0) {
        obj->lights = (Light **) (memory + lights);
    }

    if (flags & SPAWN_LISTED) {
        gObjects[gObjectCount] = obj;
        gObjectCount++;
    }
    kindInit(obj, entry);
    if (obj->interaction != NULL) {
        obj->interaction->x = obj->trans.x;
        obj->interaction->y = obj->trans.y;
        obj->interaction->z = obj->trans.z;
    }
    if (obj->attach != NULL && !objectInitParts(obj)) {
        discard(obj, count, value);
        if (flags & SPAWN_LISTED) {
            gObjectCount--;
        }
        return NULL;
    }
    if (header->lightSourceCount > 0) {
        objectInitLights(obj);
    }
    modelsLimitMotions(0);
    return obj;
}

/* @implements 0x8000F648 us objectFreeModels
   WHAT IT DOES: gives an object's models back
   HOW: by what they are: models, textures or sprites; those not loaded are passed over
   WAITS: no
   entry: the object, how many, the sort; exit: nothing */
void objectFreeModels(Object *obj, s32 count, s32 modelType) {
    s32 i;

    for (i = 0; i < count; i++) {
        if (obj->models[i] != NULL) {
            if (modelType == MODEL_3D) {
                modelFreeInstance(obj->models[i]);
            } else if (modelType == MODEL_TEXTURE) {
                textureFree(obj->textures[i]);
            } else {
                spriteFree(obj->sprites[i]);
            }
        }
    }
}

/* @implements 0x8000F758 us objectInitLights
   WHAT IT DOES: makes the lights an object carries
   HOW: one for each entry in its header
   WAITS: no
   entry: the object; exit: Object.lights */
void objectInitLights(Object *obj) {
    s32 i;

    for (i = 0; i < obj->header->lightSourceCount; i++) {
        obj->lights[i] = lightAddToObject(obj, &obj->header->lightEntries[i]);
    }
}

/* @implements 0x8000F7EC us objectInitShading
   WHAT IT DOES: sets up how an object is lit
   HOW: a model only when it has normals, with the colours and the light of its header; a sprite
   is white and fully lit
   WAITS: no
   entry: the object, the room for it, how many models; exit: Object.shading, NULL when it is not lit */
void objectInitShading(Object *obj, ObjectShading *shading, s32 count) {
    ObjectHeader *header;
    s32 i;

    header = obj->header;
    if (header->modelType == MODEL_3D) {
        for (i = 0; i < count && obj->models[i] == NULL; i++) {}
        if (i < count && obj->models[i]->model->normals != NULL) {
            obj->shading = shading;
            shadingSet(shading, header->ambientLight, header->directLight, 0, header->directPitch, header->directYaw);
            if (header->neverLit != 0) {
                shading->r = header->ownLightR;
                shading->g = header->ownLightG;
                shading->b = header->ownLightB;
                shading->a = header->neverLit;
                shading->lightX = -(shading->directX >> 1);
                shading->lightY = -(shading->directY >> 1);
                shading->lightZ = -(shading->directZ >> 1);
            }
        }
    } else if (header->modelType == MODEL_SPRITE) {
        obj->shading = shading;
        shading->ambient = 1.0f;
        shading->r = 255;
        shading->g = 255;
        shading->b = 255;
        shading->a = 0;
    }
}

/* @implements 0x8000F99C us objectInitParts
   WHAT IT DOES: makes the parts that hang on an object, such as wheels
   HOW: all of them, then frees those there are when one is missing
   WAITS: no
   entry: the object; exit: FALSE when it failed */
s32 objectInitParts(Object *obj) {
    AttachPoints *attach;
    Object *part;
    s32 i;
    s32 made;

    attach = obj->attach;
    attach->count = obj->header->attachPointCount;
    made = TRUE;
    for (i = 0; i < attach->count; i++) {
        attach->objects[i] = objectSpawnPart(obj->header->vehiclePartIds[i]);
        if (attach->objects[i] == NULL) {
            made = FALSE;
        }
    }
    if (!made) {
        for (i = 0; i < attach->count; i++) {
            part = attach->objects[i];
            if (part != NULL) {
                objectFreeModels(part, part->header->numberOfModelIds, part->header->modelType);
                objectHeaderRelease(part->kind);
                memFree(part);
            }
        }
        return FALSE;
    }
    attach->partIndices = obj->header->vehiclePartIndices;
    return TRUE;
}

/* @implements 0x8000FAC4 us objectInitEmitters
   WHAT IT DOES: sets up what an object can throw particles from
   HOW: two numbers of its header each: how it throws, what, and x; then y and z. The high half of the
   first all ones means the short form without a place
   WAITS: no
   entry: the object, the room for them; exit: Object.particleEmitters */
void objectInitEmitters(Object *obj, ParticleEmitter *emitters) {
    s32 i;
    s32 *entry;

    obj->particleEmitters = emitters;
    entry = obj->header->particleEntries;
    for (i = 0; i < obj->header->particleCount; i++) {
        if (((entry[0] >> 16) & 0xFFFF) == 0xFFFF) {
            emitterSetDefault(&emitters[i], (entry[0] >> 8) & 0xFF, entry[0] & 0xFF);
        } else {
            emitterSet(&emitters[i], (entry[0] >> 24) & 0xFF, (entry[0] >> 16) & 0xFF, entry[0] & 0xFFFF,
                       (entry[1] >> 16) & 0xFFFF, entry[1] & 0xFFFF);
        }
        entry += 2;
    }
}

/* @implements 0x8000FBCC us objectInitShadow
   WHAT IT DOES: sets up an object's shadow
   HOW: its size and texture are in the header
   WAITS: no
   entry: the object, the room for it; exit: Object.shadow, FALSE when the texture is missing */
s32 objectInitShadow(Object *obj, ShadowData *shadow) {
    obj->shadow = shadow;
    if (obj->header->shadowGroup) {
        shadow->texture = textureLoad(obj->header->shadowTextureId);
    }
    shadow->scale = obj->header->shadeAmbient;
    shadow->meshStart = -1;
    return !obj->header->shadowGroup || shadow->texture != NULL;
}

/* @implements 0x8000FC6C us objectInitWaterEffect
   WHAT IT DOES: sets up the ripples an object makes on water
   HOW: as the shadow, from other fields of the header
   WAITS: no
   entry: the object, the room for it; exit: Object.waterEffect, FALSE when the texture is missing */
s32 objectInitWaterEffect(Object *obj, ShadowData *effect) {
    obj->waterEffect = effect;
    effect->scale = obj->header->waterEffectScale;
    effect->frameStep = obj->header->waterEffectFrameStep >> 8;
    if (obj->header->waterEffectGroup) {
        effect->texture = textureLoad(obj->header->waterTextureId);
    }
    effect->meshStart = -1;
    return !obj->header->waterEffectGroup || effect->texture != NULL;
}

/* @implements 0x8000FD20 us objectInitInteraction
   WHAT IT DOES: gives an object the record of what it touches
   HOW: nothing is near yet
   WAITS: no
   entry: the object, the room for it; exit: Object.interaction */
void objectInitInteraction(Object *obj, ObjectInteraction *interaction) {
    obj->interaction = interaction;
    interaction->distance = 255;
}

/* @implements 0x8000FD34 us objectInitCollision
   WHAT IT DOES: gives an object a model others can run into
   HOW: collisionInit fills it
   WAITS: no
   entry: the object, the room for it; exit: Object.collision */
void objectInitCollision(Object *obj, ObjectCollision *collision) {
    obj->collision = collision;
    collisionInit(obj);
}

/* @implements 0x8000FD54 us objectSpawnPart
   WHAT IT DOES: makes a part of an object: an object with models and nothing else
   HOW: by its kind
   WAITS: no
   entry: the kind; exit: the part or NULL */
Object *objectSpawnPart(s32 kind) {
    size_t size;
    size_t models;
    Object *obj;
    ObjectHeader *header;

    if (kind >= gObjectKindCount) {
        kind = 0;
    }
    header = objectHeaderLoad(kind);
    if (header == NULL) {
        return NULL;
    }
    size = 0;
    roomFor(&size, sizeof(Object));
    models = roomFor(&size, header->numberOfModelIds * sizeof(ModelInstance *));
    obj = memAlloc(size, COLOUR_OBJECTS);
    objectNewSerial(obj);
    obj->trans.flags = OBJECT_FLAG_1;
    if (header->flags & 0x80) {
        obj->trans.flags |= OBJECT_FLAG_80;
    }
    obj->header = header;
    obj->kind = kind;
    obj->objectId = kind;
    obj->trans.scale = header->scale;
    obj->models = (ModelInstance **) ((u8 *) obj + models);
    if (!loadModels(obj, 0, header->numberOfModelIds, header->modelType, 0, 0)) {
        discard(obj, header->numberOfModelIds, header->modelType);
        return NULL;
    }
    return obj;
}
