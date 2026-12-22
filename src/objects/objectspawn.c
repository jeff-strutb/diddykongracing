/* objectspawn.c: makes an object from its entry. The object and all that hangs on it are laid out
 * one behind the other in a scratch buffer first, then copied into one piece of memory of the size
 * they took.
 */
#include "objectparts.h"
#include "testprint.h"

#define SCRATCH_WORDS 512
#define MOST_OBJECTS 512

/* what a kind asks for besides its models (kindParts) */
#define PART_SHADING 0x01
#define PART_SHADOW 0x02
#define PART_WATER_EFFECT 0x04
#define PART_INTERACTION 0x10
#define PART_COLLISION 0x20

#define INTERACTION_SIZE 0x28
#define COLLISION_SIZE 0x10C

#define ALL_WORD 0xFFFF0000

/* A light on an object, as its header has it: 24 bytes */
typedef struct {
    s32 lgt_0[6];
} LightEntry;

typedef struct {
    s32 emt_0[8];
} Emitter;

/* The ripples an object makes on water */
typedef struct {
    f32 scale;                  /* 0x00 */
    Texture *texture;           /* 0x04 */
    s16 meshStart;              /* 0x08 */
    s16 meshEnd;                /* 0x0A */
    s16 frame;                  /* 0x0C */
    s16 frameStep;                  /* 0x0E */
    s32 wat_10;                 /* 0x10 */
} WaterEffect;

extern s32 *gObjectScratch;
extern s32 gObjectKindCount;
extern Texture *gNewShadowTexture;
extern Texture *gNewWaterTexture;
extern Object **gObjects;
extern s32 gObjectCount;
extern void *gObjectPool;
extern s16 *gObjectIdToKind;
extern s32 gLastObjectId;
extern Object **gObjectsToFree;
extern s32 gObjectsToFreeCount;

GameState *gameStateGet(void);
void crashNoteObject(s32 slot, s32 value);
s32 blockAt(f32 x, f32 y, f32 z);
s32 objectLogAdd(s16 id);
s32 kindParts(s32 behaviorId);
void modelsLimitMotions(s32 a);
s32 menuControllerOf(s32 player);
s32 menuIsAdventureTwo(void);
ModelInstance *modelNew(s32 id, s32 parts);
void modelFreeInstance(s32 model);
Texture *textureLoad(s32 id);
void textureFree(s32 texture);
Sprite *spriteLoad(s32 id, s32 flags);
void spriteFree(s32 sprite);
s32 kindDataSize(Object *obj, void *data);
void *memSubPoolAlloc(void *pool, s32 size);
void *memAlloc(s32 size, u32 colour);
void memFree(void *data);
void kindInit(Object *obj, ObjectEntry *entry, s32 unused);
void *lightAddToObject(Object *obj, LightEntry *entry);
void shadingSet(ObjectShading *shading, f32 ambient, f32 diffuse, s32 a, s32 pitch, s32 yaw);
void emitterSetDefault(Emitter *emitter, s32 a, s32 b);
void emitterSet(Emitter *emitter, s32 a, s32 b, s16 x, s16 y, s16 z);
void collisionInit(Object *obj);
ObjectHeader *objectHeaderLoad(s32 kind);
void objectHeaderRelease(s32 kind);

void objectFreeModels(Object *obj, s32 count, s32 modelType);
void objectInitLights(Object *obj);
s32 objectInitShading(Object *obj, ObjectShading *shading);
s32 objectInitParts(Object *obj);
s32 objectInitEmitters(Object *obj, Emitter *emitters);
s32 objectInitShadow(Object *obj, ShadowData *shadow);
s32 objectInitWaterEffect(Object *obj, WaterEffect *effect);
s32 objectInitInteraction(Object *obj, ObjectInteraction *interaction);
s32 objectInitCollision(Object *obj, void *collision);
Object *objectSpawnPart(s32 kind);

/* the address a pointer into the scratch buffer has in the object's own memory */
#define MOVED(type, pointer) ((type) ((u8 *) obj + (s32) (pointer) - (s32) gObjectScratch))

/* @implements 0x8000EA54 us objectSpawn
   WHAT IT DOES: makes an object with its models, shadow, lights and parts
   HOW: builds it in the scratch buffer, asks for as much as was used and moves the pointers. When
   anything is missing all that was got is freed again. For kind 100 the variable that holds the
   sort of model is used to count the trophies, which leaves it at what is over: the ROM's
   WAITS: for the ROM, when a model has to be loaded
   entry: the entry, SPAWN_ flags; exit: the object or NULL */
Object *objectSpawn(ObjectEntry *entry, s32 flags) {
    s32 value;
    GameState *state;
    s32 i;
    s32 count;
    s32 size;
    s32 parts;
    s16 kind;
    u8 *next;
    Object *obj;
    Object *built;
    s32 adventureTwo;
    s32 used;
    s8 failed;

    state = gameStateGet();
    value = entry->objectId | ((entry->size & 0x80) << 1);
    crashNoteObject(0, value);
    if (flags & SPAWN_KIND) {
        kind = value;
    } else {
        kind = gObjectIdToKind[value];
    }
    if (kind >= gObjectKindCount) {
        kind = 0;
    }
    for (i = 0; i < SCRATCH_WORDS; i++) {
        gObjectScratch[i] = 0;
    }
    obj = (Object *) gObjectScratch;
    obj->trans.flags = OBJECT_FLAG_1;
    obj->header = objectHeaderLoad(kind);
    if (obj->header == NULL) {
        testPrint("ObjSetupObject(1) Memory fail!!\n");
        return NULL;
    }
    if (obj->header->flags & 0x80) {
        obj->trans.flags |= OBJECT_FLAG_80;
    }
    if (obj->header->behaviorId == 99 && (state->cutsceneFlags & 1)) {
        crashNoteObject(0, -1);
        return NULL;
    }
    obj->trans.x = entry->x;
    obj->trans.y = entry->y;
    obj->trans.z = entry->z;
    obj->cell = blockAt(obj->trans.x, obj->trans.y, obj->trans.z);
    obj->kind = kind;
    obj->entry = entry;
    obj->objectId = value;
    objectLogAdd(value);
    obj->trans.scale = obj->header->scale;
    obj->radius = obj->header->radius * obj->trans.scale;
    obj->opacity = 255;
    parts = kindParts(obj->header->behaviorId);
    obj->header->spawnCount++;
    count = obj->header->numberOfModelIds;
    value = obj->header->modelType;
    obj->models = (ModelInstance **) ((u8 *) obj + sizeof(Object));
    if (flags & SPAWN_ONE_MODEL) {
        count = 1;
    }
    i = 0;
    switch (obj->header->behaviorId) {
        case 62:
            modelsLimitMotions(7);
            break;
        case 86:
            i = menuControllerOf(0);
            obj->modelIndex = i;
            count = i + 1;
            break;
        case 91:
            i = (state->trophies >> ((state->world - 1) << 1)) & 3;
            if (i != 0) {
                i--;
                count = i + 1;
                obj->modelIndex = i;
            }
            break;
        case 95:
            i = state->bossAmuletPieces;
            count = i + 1;
            obj->modelIndex = i;
            break;
        case 100:
            value = state->trophies;
            for (count = 0; count < 4; count++) {
                if ((value & 3) == 3) {
                    i++;
                }
                value >>= 2;
            }
            obj->modelIndex = i;
            count = i + 1;
            break;
        case 77:
            count = 1;
            if (menuIsAdventureTwo()) {
                obj->header->modelIds[0] = obj->header->modelIds[1];
            }
            obj->header->numberOfModelIds = 1;
            break;
    }
    if (!(flags & SPAWN_KIND)) {
        switch (obj->objectId) {
            case 203:
                count = 1;
                if (menuIsAdventureTwo()) {
                    obj->header->modelIds[0] = obj->header->modelIds[1];
                }
                obj->header->numberOfModelIds = 1;
                break;
            case 25:
                adventureTwo = menuIsAdventureTwo();
                count = 5;
                if (adventureTwo) {
                    for (i = 0; i < 5; i++) {
                        obj->header->modelIds[i] = obj->header->modelIds[i + 5];
                    }
                }
                obj->header->numberOfModelIds = 5;
                i = 0;
                break;
        }
    }
    failed = FALSE;
    if (value == MODEL_3D) {
        while (i < count) {
            if (i == 0 && (flags & SPAWN_NO_MODEL_0)) {
                obj->models[i] = NULL;
            } else if (i == 1 && (flags & SPAWN_NO_MODEL_1)) {
                obj->models[i] = NULL;
            } else {
                obj->models[i] = modelNew(obj->header->modelIds[i], parts);
                if (obj->models[i] == NULL) {
                    failed = TRUE;
                }
            }
            i++;
        }
    } else if (value == MODEL_TEXTURE) {
        for (; i < count; i++) {
            obj->models[i] = (ModelInstance *) textureLoad(obj->header->modelIds[i]);
            if (obj->models[i] == NULL) {
                failed = TRUE;
            }
        }
    } else {
        for (; i < count; i++) {
            obj->models[i] = (ModelInstance *) spriteLoad(obj->header->modelIds[i], 10);
            if (obj->models[i] == NULL) {
                failed = TRUE;
            }
        }
    }
    if (failed) {
        testPrint("ObjSetupObject(2) Memory fail!!\n");
        objectFreeModels(obj, count, value);
        objectHeaderRelease(kind);
        return NULL;
    }
    next = (u8 *) ((s32) obj->models + obj->header->numberOfModelIds * 4);
    next += kindDataSize(obj, next);
    gNewShadowTexture = NULL;
    gNewWaterTexture = NULL;
    if (parts & PART_SHADING) {
        next += objectInitShading(obj, (ObjectShading *) next);
    }
    if (parts & PART_SHADOW) {
        used = objectInitShadow(obj, (ShadowData *) next);
        next += used;
        if (used == 0) {
            testPrint("ObjSetupObject(5) Memory fail!!\n");
            objectFreeModels(obj, count, value);
            objectHeaderRelease(kind);
            return NULL;
        }
    }
    if (parts & PART_WATER_EFFECT) {
        used = objectInitWaterEffect(obj, (WaterEffect *) next);
        next += used;
        if (used == 0) {
            testPrint("ObjSetupObject(6) Memory fail!!\n");
            if (gNewShadowTexture != NULL) {
                textureFree((s32) gNewShadowTexture);
            }
            objectFreeModels(obj, count, value);
            objectHeaderRelease(kind);
            return NULL;
        }
    }
    if (parts & PART_INTERACTION) {
        next += objectInitInteraction(obj, (ObjectInteraction *) next);
    }
    if (parts & PART_COLLISION) {
        next += objectInitCollision(obj, next);
    }
    if (obj->header->attachPointCount > 0 && obj->header->attachPointCount < 10) {
        obj->attach = (AttachPoints *) next;
        next += sizeof(AttachPoints);
    }
    if (obj->header->particleCount > 0) {
        next += objectInitEmitters(obj, (Emitter *) next);
    }
    if (obj->header->lightSourceCount > 0) {
        obj->lights = (void **) next;
        next += obj->header->lightSourceCount * 4;
    }

    size = next - (u8 *) obj;
    built = obj;
    obj = memSubPoolAlloc(gObjectPool, size);
    if (obj == NULL) {
        testPrint("ObjSetupObject(3) Memory fail!!\n");
        if (gNewShadowTexture != NULL) {
            textureFree((s32) gNewShadowTexture);
        }
        if (gNewWaterTexture != NULL) {
            textureFree((s32) gNewWaterTexture);
        }
        objectFreeModels(built, count, value);
        objectHeaderRelease(kind);
        return NULL;
    }
    i = 0;
    if (size & 0xF) {
        size = (size & ~0xF) + 16;
    }
    size >>= 2;                         /* in words from here on */
    for (; i < size; i++) {
        ((s32 *) obj)[i] = gObjectScratch[i];
    }
    if (obj->waterEffect != NULL) {
        obj->waterEffect = MOVED(ShadowData *, obj->waterEffect);
    }
    if (obj->shadow != NULL) {
        obj->shadow = MOVED(ShadowData *, obj->shadow);
    }
    if (obj->shading != NULL) {
        obj->shading = MOVED(ObjectShading *, obj->shading);
    }
    if (obj->data.any != NULL) {
        obj->data.any = MOVED(void *, obj->data.any);
    }
    if (obj->interaction != NULL) {
        obj->interaction = MOVED(ObjectInteraction *, obj->interaction);
    }
    if (obj->collision != NULL) {
        obj->collision = MOVED(void *, obj->collision);
    }
    if (obj->attach != NULL) {
        obj->attach = MOVED(AttachPoints *, obj->attach);
    }
    if (obj->header->particleCount > 0) {
        obj->particleEmitters = MOVED(void *, obj->particleEmitters);
    }
    if (obj->header->lightSourceCount > 0) {
        obj->lights = MOVED(void **, obj->lights);
    }
    obj->models = (ModelInstance **) ((u8 *) obj + sizeof(Object));
    if (flags & SPAWN_LISTED) {
        gObjects[gObjectCount] = obj;
        gObjectCount++;
        if (gObjectCount >= MOST_OBJECTS) {
            testPrint("ObjList Overflow %d!!!\n", gObjectCount);
        }
    }
    kindInit(obj, entry, 0);
    if (obj->interaction != NULL) {
        obj->interaction->x = obj->trans.x;
        obj->interaction->y = obj->trans.y;
        obj->interaction->z = obj->trans.z;
    }
    if (obj->header->attachPointCount > 0 && obj->header->attachPointCount < 10) {
        if (objectInitParts(obj)) {
            testPrint("ObjSetupObject(4) Memory fail!!\n");
            if (gNewShadowTexture != NULL) {
                textureFree((s32) gNewShadowTexture);
            }
            if (gNewWaterTexture != NULL) {
                textureFree((s32) gNewWaterTexture);
            }
            objectFreeModels(obj, count, value);
            objectHeaderRelease(kind);
            memFree(obj);
            if (flags & SPAWN_LISTED) {
                gObjectCount--;
            }
            return NULL;
        }
    }
    if (obj->header->lightSourceCount > 0) {
        objectInitLights(obj);
    }
    modelsLimitMotions(0);
    crashNoteObject(0, -1);
    return obj;
}

/* @implements 0x8000F648 us objectFreeModels
   WHAT IT DOES: gives an object's models back
   HOW: by what they are: models, textures or sprites; those not loaded are passed over
   WAITS: no
   entry: the object, how many, the sort; exit: nothing */
void objectFreeModels(Object *obj, s32 count, s32 modelType) {
    s32 i;

    if (modelType == MODEL_3D) {
        for (i = 0; i < count; i++) {
            if (obj->models[i] != NULL) {
                modelFreeInstance((s32) obj->models[i]);
            }
        }
    } else if (modelType == MODEL_TEXTURE) {
        for (i = 0; i < count; i++) {
            if (obj->models[i] != NULL) {
                textureFree((s32) obj->models[i]);
            }
        }
    } else {
        for (i = 0; i < count; i++) {
            if (obj->models[i] != NULL) {
                spriteFree((s32) obj->models[i]);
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
        obj->lights[i] = lightAddToObject(obj, &((LightEntry *) obj->header->lightEntries)[i]);
    }
}

/* @implements 0x8000F7EC us objectInitShading
   WHAT IT DOES: sets up how an object is lit
   HOW: a model only when it has normals, with the colours and the light of its header; a sprite
   is white and fully lit
   WAITS: no
   entry: the object, the room for it; exit: the bytes used */
s32 objectInitShading(Object *obj, ObjectShading *shading) {
    s32 size;
    s32 i;

    obj->shading = shading;
    size = 0;
    if (obj->header->modelType == MODEL_3D) {
        for (i = 0; obj->models[i] == NULL; i++) {}
        if (obj->models[i] != NULL && obj->models[i]->model->normals != NULL) {
            shadingSet(obj->shading, obj->header->ambientLight, obj->header->directLight, 0, obj->header->directPitch,
                          obj->header->directYaw);
            if (obj->header->neverLit != 0) {
                obj->shading->r = obj->header->ownLightR;
                obj->shading->g = obj->header->ownLightG;
                obj->shading->b = obj->header->ownLightB;
                obj->shading->a = obj->header->neverLit;
                obj->shading->lightX = -(obj->shading->directX >> 1);
                obj->shading->lightY = -(obj->shading->directY >> 1);
                obj->shading->lightZ = -(obj->shading->directZ >> 1);
            }
            size = sizeof(ObjectShading);
        }
    } else if (obj->header->modelType == MODEL_SPRITE) {
        obj->shading->ambient = 1.0f;
        shading->r = 255;
        shading->g = 255;
        shading->b = 255;
        shading->a = 0;
        size = 8;
    }
    if (size == 0) {
        obj->shading = NULL;
    }
    return (size & ~3) + 4;
}

/* @implements 0x8000F99C us objectInitParts
   WHAT IT DOES: makes the parts that hang on an object, such as wheels
   HOW: all of them, then frees those there are when one is missing
   WAITS: for the ROM
   entry: the object; exit: TRUE when it failed */
s32 objectInitParts(Object *obj) {
    AttachPoints *attach;
    Object *part;
    s32 i;
    s32 failed;

    attach = obj->attach;
    attach->count = obj->header->attachPointCount;
    attach->count = attach->count;                      /* the ROM does store it a second time */
    failed = FALSE;
    for (i = 0; i < attach->count; i++) {
        attach->objects[i] = objectSpawnPart(*(s32 *) ((s32) obj->header->vehiclePartIds + (i << 2)));
        if (attach->objects[i] == NULL) {
            failed = TRUE;
        }
    }
    if (failed) {
        for (i = 0; i < attach->count; i++) {
            part = attach->objects[i];
            if (part != NULL) {
                objectFreeModels(part, part->header->numberOfModelIds, part->header->modelType);
                objectHeaderRelease(part->kind);
                memFree(part);
            }
        }
        return TRUE;
    }
    attach->partIndices = obj->header->vehiclePartIndices;
    return FALSE;
}

typedef struct {
    s32 kind;                           /* and texture, as two bytes and a halfword */
    s32 place;                          /* two halfwords */
} ParticleEntry;

/* @implements 0x8000FAC4 us objectInitEmitters
   WHAT IT DOES: sets up what an object can throw particles from
   HOW: two words of its header each; the first word's high half all ones means the short form
   WAITS: no
   entry: the object, the room for them; exit: the bytes used */
s32 objectInitEmitters(Object *obj, Emitter *emitters) {
    s32 i;
    ParticleEntry *entries;

    obj->particleEmitters = emitters;
    entries = (ParticleEntry *) obj->header->particleEntries;
    for (i = 0; i < obj->header->particleCount; i++) {
        if ((entries[i].kind & ALL_WORD) == ALL_WORD) {
            emitterSetDefault(&((Emitter *) obj->particleEmitters)[i], (entries[i].kind >> 8) & 0xFF, entries[i].kind & 0xFF);
        } else {
            emitterSet(&((Emitter *) obj->particleEmitters)[i], (entries[i].kind >> 24) & 0xFF, (entries[i].kind >> 16) & 0xFF,
                          entries[i].kind & 0xFFFF, (entries[i].place >> 16) & 0xFFFF, entries[i].place & 0xFFFF);
        }
    }
    return (obj->header->particleCount * sizeof(Emitter) + 3) & ~3;
}

/* @implements 0x8000FBCC us objectInitShadow
   WHAT IT DOES: sets up an object's shadow
   HOW: its size and texture are in the header
   WAITS: for the ROM, when the texture has to be loaded
   entry: the object, the room for it; exit: the bytes used, 0 when the texture is missing */
s32 objectInitShadow(Object *obj, ShadowData *shadow) {
    obj->shadow = shadow;
    shadow->texture = NULL;
    if (obj->header->shadowGroup) {
        shadow->texture = textureLoad(obj->header->shadowTextureId);
    }
    shadow->scale = obj->header->shadeAmbient;
    shadow->meshStart = -1;
    gNewShadowTexture = shadow->texture;
    if (obj->header->shadowGroup && shadow->texture == NULL) {
        return 0;
    }
    return sizeof(ShadowData);
}

/* @implements 0x8000FC6C us objectInitWaterEffect
   WHAT IT DOES: sets up the ripples an object makes on water
   HOW: as the shadow, from other fields of the header
   WAITS: for the ROM, when the texture has to be loaded
   entry: the object, the room for it; exit: the bytes used, 0 when the texture is missing */
s32 objectInitWaterEffect(Object *obj, WaterEffect *effect) {
    obj->waterEffect = (ShadowData *) effect;
    effect->scale = obj->header->waterEffectScale;
    effect->frame = 0;
    effect->frameStep = obj->header->waterEffectFrameStep >> 8;
    effect->texture = NULL;
    if (obj->header->waterEffectGroup) {
        effect->texture = textureLoad(obj->header->waterTextureId);
    }
    effect->meshStart = -1;
    gNewWaterTexture = effect->texture;
    if (obj->header->waterEffectGroup && effect->texture == NULL) {
        return 0;
    }
    return sizeof(WaterEffect);
}

/* @implements 0x8000FD20 us objectInitInteraction
   WHAT IT DOES: gives an object the record of what it touches
   HOW: nothing is near yet
   WAITS: no
   entry: the object, the room for it; exit: the bytes used */
s32 objectInitInteraction(Object *obj, ObjectInteraction *interaction) {
    obj->interaction = interaction;
    interaction->distance = 255;
    return INTERACTION_SIZE;
}

/* @implements 0x8000FD34 us objectInitCollision
   WHAT IT DOES: gives an object a model others can run into
   HOW: collisionInit fills it
   WAITS: no
   entry: the object, the room for it; exit: the bytes used */
s32 objectInitCollision(Object *obj, void *collision) {
    obj->collision = collision;
    collisionInit(obj);
    return COLLISION_SIZE;
}

/* @implements 0x8000FD54 us objectSpawnPart
   WHAT IT DOES: makes a part of an object: an object with models and nothing else
   HOW: by its kind, straight into its own memory
   WAITS: for the ROM, when a model has to be loaded
   entry: the kind; exit: the part or NULL */
Object *objectSpawnPart(s32 kind) {
    s32 modelType;
    s32 i;
    s32 size;
    s32 failed;
    s32 count;
    Object *obj;
    ObjectHeader *header;

    if (kind >= gObjectKindCount) {
        kind = 0;
    }
    header = objectHeaderLoad(kind);
    if (header == NULL) {
        return NULL;
    }
    size = header->numberOfModelIds * 4 + sizeof(Object);
    obj = memAlloc(size, COLOUR_OBJECTS);
    if (obj == NULL) {
        objectHeaderRelease(kind);
        return NULL;
    }
    for (i = 0; i < size; i++) { ((u8 *) obj)[i] = 0; }
    obj->trans.flags = OBJECT_FLAG_1;
    obj->header = header;
    obj->kind = kind;
    obj->objectId = kind;
    obj->trans.scale = header->scale;
    if (header->flags & 0x80) {
        obj->trans.flags |= OBJECT_FLAG_80;
    }
    count = obj->header->numberOfModelIds;
    modelType = obj->header->modelType;
    obj->models = (ModelInstance **) ((u8 *) obj + sizeof(Object));
    failed = FALSE;
    if (modelType == MODEL_3D) {
        for (i = 0; i < count; i++) {
            obj->models[i] = modelNew(obj->header->modelIds[i], 0);
            if (obj->models[i] == NULL) {
                failed = TRUE;
            }
        }
    } else {
        for (i = 0; i < count; i++) {
            obj->models[i] = (ModelInstance *) spriteLoad(obj->header->modelIds[i], 10);
            if (obj->models[i] == NULL) {
                failed = TRUE;
            }
        }
    }
    if (failed) {
        objectFreeModels(obj, count, modelType);
        objectHeaderRelease(kind);
        memFree(obj);
        return NULL;
    }
    return obj;
}
