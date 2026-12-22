/* objectdraw.c: draws objects: a sprite that faces the camera, a mesh a kind moves itself, or a
 * model with its lighting, its parts and what the racer carries. The current ends of the display
 * list, the matrices and the vertices are kept in gObjectDL, gObjectMtx and gObjectVtx meanwhile.
 */
#include "objectparts.h"
#include "racer.h"

#define KIND_3 3
#define KIND_5 5
#define KIND_COUNTER 14
#define KIND_22 22
#define KIND_47 47
#define KIND_57 57
#define KIND_GHOST 58
#define KIND_MESH 61
#define KIND_63 63
#define KIND_68 68
#define KIND_BOOST 89
#define KIND_109 109
#define KIND_116 116
#define KIND_119 119

#define CAR_VEHICLES 5
#define VEHICLE_3 3
#define BOOST_BURNING 2
#define CIC_6103 6103                   /* the lockout chip of the game's own cartridge */

#define ASSET_BOOSTS 20
#define ASSET_SHIELDS 21
#define ASSET_MAGNETS 22

/* flags of a sprite's drawing */
#define DRAW_SPRITE_PART 0x10A
#define DRAW_MODEL_PART 0x10B
#define DRAW_SEE_THROUGH 0x004

#define LATER_LISTS 9

#define WHITE_NO_ALPHA 0xFFFFFF00

typedef struct {
    s16 x, y, z;
    s16 redGreen;
    s16 blueAlpha;
} ConeVertex;

typedef struct {
    u32 vertices;
    u32 uv0;
    u32 uv1;
    u32 uv2;
} ConeTriangle;

typedef struct {
    u8 unread;                  /* cleared, never read */
    u8 phase;
    u8 turn;
    u8 opacity;
} MagnetState;

/* Where a racer's shield is and how big: asset 21, ten racers for each of three vehicles */
typedef struct {
    s16 x, y, z;
    s16 bob;
    f32 scale;
    f32 stretch;
} ShieldPlace;

/* What kind 47 keeps */
typedef struct {
    s32 qud_0[8];               /* 0x00 */
    Vertex *vertices;           /* 0x20 */
    Texture *texture;           /* 0x24 */
} QuadData;

/* What kind 5 keeps */
typedef struct {
    Object *owner;              /* 0x00 */
    s32 own_4[5];               /* 0x04 */
    u8 weaponType;                  /* 0x18 */
} OwnedData;

/* What kind 109 keeps */
typedef struct {
    s32 str_0[12];              /* 0x00 */
    f32 stretch;                /* 0x30 */
} StretchData;

typedef struct {
    ObjectEntry common;         /* 0x00 */
    u8 men_8[5];                /* 0x08 */
    u8 percent;                 /* 0x0D */
} MeshEntry;

extern s32 osCicId;                  /* the lockout chip's kind */
extern ConeVertex *gBoostVertices[2];
extern ConeTriangle *gBoostTriangles[2];
extern Object *gShieldObject;
extern Object *gMagnetObject;
extern s32 gDrawsMagnet;
extern u32 gMagnetColours[];
extern f32 gObjectStretch;
extern f32 gObjectTint;
extern Gfx *gLaterLists[LATER_LISTS];
extern s16 gLaterListCount;
extern f32 gRacerLift;
extern Gfx *gObjectDL;
extern Mtx *gObjectMtx;
extern Vertex *gObjectVtx;
extern s32 gBoostBuffer;
extern u8 gShieldPhases[];
extern u8 gBoostShapes[];
extern u8 gBoostLooks[];
extern MagnetState gMagnetStates[];

void *assetGet(s32 asset);
void matrixPush(Gfx **dlist, Mtx **matrices, Object *obj, f32 stretch, f32 lift);
void matrixPop(Gfx **dlist);
void matrixLoadHead(Gfx **dlist, Mtx **matrices, ModelInstance *model, s32 angle);
void matrixDrawPair(Gfx **dlist, Mtx **matrices, Object *obj, Object *owner, f32 stretch);
s32 spriteDraw(Gfx **dlist, Mtx **matrices, Vertex **vertices, Object *obj, Sprite *sprite, s32 flags);
void textureSetFrame(Gfx **dlist, Texture *texture, s32 flags, s32 frame);
void drawPlainOn(void);
void drawPlainOff(void);
void drawReset(Gfx **dlist);
void drawColoured(Gfx **dlist, s32 mode, u32 primary, u32 environment);
s32 objectAnimate(Object *obj);
s32 cameraGetLayout(void);
s32 cameraGetActive(void);
void modelShade(ObjectModel *model, Object *obj, s32 mode, f32 tint);
void objShadeStill(ObjectModel *model, Object *obj, f32 tint);
void vecRotate(Transform *trans, Vec3f *point);
f32 mathSinf(s16 angle);
f32 mathCosf(s16 angle);
f32 sqrtf(f32 value);
Camera *cameraGet(void);
void crashNoteObject(s32 slot, s32 value);
void particleDraw(Object *particle, Gfx **dlist, Mtx **matrices, Vertex **vertices, s32 flags);
void objectAnimateTextures(Object *obj, s32 ticks);
void objectShowNumber(ObjectModel *model, Object *obj);
s32 objectDrawBatches(ObjectModel *model, Object *obj, s32 first, s32 mode, s32 countIsLit);
void objectDrawBoost(Object *obj);
void objectDrawNearer(Object *parent, Sprite *sprite, SpritePlace *place, s32 flags);
void laterListStart(Gfx **dlist);
void laterListEnd(Gfx **dlist);
void racerPoseSet(Object *obj);
void racerPoseClear(Object *obj);
void objectDrawByModel(Object *obj);
void objectDrawFinish(Object *obj);

/* @implements 0x80011960 us objectDrawMesh
   WHAT IT DOES: draws vertices and triangles of its own at an object's place
   HOW: with one texture, or without
   WAITS: no
   entry: the object, the vertices and triangles with their numbers, the texture, its flags and
   frame, how high it is stretched; exit: the display list */
void objectDrawMesh(Object *obj, Vertex *vertices, s32 vertexCount, Triangle *triangles, s32 triangleCount,
                    Texture *texture, s32 flags, s32 frame, f32 stretch) {
    s32 textured;

    textured = FALSE;
    matrixPush(&gObjectDL, &gObjectMtx, obj, stretch, 0.0f);
    gDPSetPrimColor(gObjectDL++, 0, 0, 255, 255, 255, 255);
    gDPSetEnvColor(gObjectDL++, 255, 255, 255, 0);
    if (texture != NULL) {
        textured = TRUE;
    }
    textureSetFrame(&gObjectDL, texture, flags, frame);
    gSPVertices(gObjectDL++, OS_K0_TO_PHYSICAL(vertices), vertexCount);
    gSPTriangles(gObjectDL++, OS_K0_TO_PHYSICAL(triangles), triangleCount, textured);
    matrixPop(&gObjectDL);
}

/* @implements 0x80011AD0 us objectDrawOwnMesh
   WHAT IT DOES: draws the kinds that have no model but a mesh in their own data
   HOW: by the kind
   WAITS: no
   entry: the object; exit: the display list */
void objectDrawOwnMesh(Object *obj) {
    QuadData *quad;
    SixPointMesh *mesh;
    BoostEffect *boost;
    f32 stretch;

    switch (obj->behaviorId) {
        case KIND_47:
            if (obj->prop1.i >= 0) {
                quad = obj->data.any;
                objectDrawMesh(obj, quad->vertices, 4, (Triangle *) quad, 2, quad->texture, 11, 0, 1.0f);
            }
            break;
        case KIND_MESH:
            mesh = obj->data.any;
            objectDrawMesh(obj, &mesh->vertices[mesh->buffer * 6], 6, mesh->triangles, 8, mesh->texture, 10, 0, 1.0f);
            break;
        case KIND_3:
            mesh = obj->data.any;
            stretch = ((MeshEntry *) obj->entry)->percent;
            stretch *= 0.01f;
            objectDrawMesh(obj, &mesh->vertices[mesh->buffer * 6], 6, mesh->triangles, 8, mesh->texture, 26, 0, stretch);
            break;
        case KIND_BOOST:
            if (obj->prop0.p != NULL) {
                boost = obj->data.any;
                if (boost->state > 0 || boost->size > 0.0f) {
                    objectDrawBoost(obj);
                }
            }
            break;
    }
}

/* @implements 0x80011C94 us objectDrawSprite
   WHAT IT DOES: draws an object that is a sprite
   HOW: with its light, its fading and some kinds' own colours; a few kinds are drawn over a racer,
   nearer to the camera
   WAITS: no
   entry: the object; exit: the display list, the colours put back to white */
void objectDrawSprite(Object *obj) {
    s32 light;
    s32 alpha;
    s32 flags;
    s32 primaryIsSet;
    s32 environmentIsSet;
    SpritePlace place;
    Object *parent;
    Sprite *sprite;

    light = 255;
    primaryIsSet = FALSE;
    environmentIsSet = FALSE;
    flags = obj->trans.flags | 0x100 | 8;
    if (obj->shading != NULL) {
        light = obj->shading->ambient * 255.0f;
        primaryIsSet = TRUE;
        environmentIsSet = TRUE;
    }
    if (obj->behaviorId == KIND_22) {
        if (obj->opacity > 255) {
            obj->opacity = obj->prop1.i & 0xFF;
        } else {
            obj->opacity = (obj->opacity * (obj->prop1.i & 0xFF)) >> 8;
        }
    }
    alpha = obj->opacity;
    if (alpha > 255) {
        alpha = 255;
    }
    if (obj->behaviorId == KIND_119) {
        alpha >>= 1;
    }
    if (alpha < 255) {
        flags |= DRAW_SEE_THROUGH;
        primaryIsSet = TRUE;
    }
    if (obj->behaviorId == KIND_5 && obj->trans.scale == 6.0f) {
        gDPSetPrimColor(gObjectDL++, 0, 0, (light * 3) >> 2, light, light >> 1, alpha);
        primaryIsSet = TRUE;
    } else if (obj->behaviorId == KIND_119) {
        gDPSetPrimColor(gObjectDL++, 0, 0, 150, 230, 255, alpha);
        primaryIsSet = TRUE;
    } else if (primaryIsSet || alpha < 255) {
        gDPSetPrimColor(gObjectDL++, 0, 0, light, light, light, alpha);
    } else {
        gDPSetPrimColor(gObjectDL++, 0, 0, 255, 255, 255, 255);
    }
    if (environmentIsSet) {
        gDPSetEnvColor(gObjectDL++, obj->shading->r, obj->shading->g, obj->shading->b, obj->shading->a);
    } else if (obj->behaviorId == KIND_68) {
        gDPSetEnvColor(gObjectDL++, 255, 255, 0, 255);
        environmentIsSet = TRUE;
    } else {
        gDPSetEnvColor(gObjectDL++, 255, 255, 255, 0);
    }
    sprite = (Sprite *) obj->models[obj->modelIndex];
    parent = NULL;
    if (obj->behaviorId == KIND_116) {
        parent = obj->prop0.p;
        if (obj->prop1.i > 0) {
            parent = obj;
        }
    }
    if (parent != NULL || (obj->behaviorId == KIND_5 && ((OwnedData *) obj->data.any)->weaponType == 10)) {
        place.trans.roll = 0;
        place.trans.pitch = 0;
        place.trans.yaw = 0;
        place.trans.scale = obj->trans.scale;
        place.trans.x = 0.0f;
        place.trans.y = 12.0f;
        place.trans.z = 0.0f;
        place.frame = obj->animFrame;
        place.nearer = 32;
        if (parent == NULL) {
            parent = ((OwnedData *) obj->data.any)->owner;
            if (parent == NULL) {
                parent = obj;
            }
        }
        objectDrawNearer(parent, sprite, &place, 0x106);
    } else {
        spriteDraw(&gObjectDL, &gObjectMtx, &gObjectVtx, obj, sprite, flags);
    }
    if (primaryIsSet) {
        gDPSetPrimColor(gObjectDL++, 0, 0, 255, 255, 255, 255);
    }
    if (environmentIsSet) {
        gDPSetEnvColor(gObjectDL++, 255, 255, 255, 0);
    }
}

/* @implements 0x800120C8 us objectDrawModel
   WHAT IT DOES: draws an object that is a model, with its parts and what it carries
   HOW: the vertices are lit when the model needs it; the solid batches are drawn, then the parts,
   then the batches one can see through. A part that lights up is drawn again later from a list of
   its own. On a cartridge with another lockout chip the parts are left out
   WAITS: no
   entry: the object; exit: the display list, the colours put back to white */
void objectDrawModel(Object *obj) {
    s32 i;
    s32 light;
    s32 alpha;
    s32 turned;
    s32 count;
    s32 primaryIsSet;
    s32 environmentIsSet;
    s32 flags;
    s32 next;
    s32 index;
    f32 x;
    f32 y;
    f32 z;
    s8 skip;
    s8 glows;
    Object *part;
    Racer *racer;
    ModelInstance *instance;
    ObjectModel *model;
    ModelInstance *sprite;

    instance = obj->models[obj->modelIndex];
    if (instance == NULL) {
        return;
    }
    model = instance->model;
    primaryIsSet = FALSE;
    environmentIsSet = FALSE;
    light = 255;
    if (obj->shading != NULL) {
        light = obj->shading->ambient * 255.0f * gObjectTint;
        primaryIsSet = TRUE;
        environmentIsSet = TRUE;
    }
    if (obj->behaviorId == KIND_RACER) {
        racer = obj->data.racer;
        racerPoseSet(obj);
    } else {
        racer = NULL;
    }
    if (instance->modelType <= 0) {
        obj->vertices = instance->vertices[instance->vertexBuffer];
        if (instance->animUpdateTimer == 2) {
            objectAnimate(obj);
        }
        if (instance->animUpdateTimer != 0 && model->normals != NULL) {
            flags = TRUE;
            if (racer != NULL && racer->vehicle < CAR_VEHICLES && racer->playerIndex == -1) {
                flags = FALSE;
            }
            if (cameraGetLayout() != 0) {
                flags = FALSE;
            }
            obj->vertices = instance->vertices[instance->vertexBuffer];
            if (obj->behaviorId == KIND_63) {
                modelShade(model, obj, 0, gObjectTint);
            } else if (flags) {
                modelShade(model, obj, -1, gObjectTint);
            } else {
                objShadeStill(model, obj, gObjectTint);
            }
        }
        if (racer != NULL && racer->playerIndex == -1 && racer->vehicle < CAR_VEHICLES) {
            instance->modelType = 2;
        } else {
            instance->modelType = 1;
        }
    }
    obj->vertices = instance->vertices[instance->vertexBuffer];
    if (obj->behaviorId == KIND_COUNTER) {
        objectShowNumber(model, obj);
    }
    if (model->animationTicks != 0 && model->animatedBatches > 0) {
        objectAnimateTextures(obj, model->animationTicks);
        instance->model->animationTicks = 0;
    }
    matrixPush(&gObjectDL, &gObjectMtx, obj, gObjectStretch, 0.0f);
    turned = FALSE;
    if (racer != NULL) {
        racerPoseClear(obj);
        if (obj->animationId == 0 || racer->vehicle >= CAR_VEHICLES) {
            matrixLoadHead(&gObjectDL, &gObjectMtx, instance, racer->headYaw);
            turned = TRUE;
        } else {
            racer->headYaw = 0;
        }
    }
    alpha = obj->opacity;
    if (alpha > 255) {
        alpha = 255;
    }
    if (obj->behaviorId == KIND_57) {
        alpha >>= 1;
    }
    if (alpha < 255) {
        primaryIsSet = TRUE;
    }
    if (environmentIsSet) {
        gDPSetEnvColor(gObjectDL++, obj->shading->r, obj->shading->g, obj->shading->b, obj->shading->a);
    } else {
        gDPSetEnvColor(gObjectDL++, 255, 255, 255, 0);
    }
    if (obj->header->litFromSides != 0) {
        gDPSetPrimColor(gObjectDL++, 0, 0, obj->shading->primaryR, obj->shading->primaryG, obj->shading->primaryB,
                        alpha);
        drawPlainOn();
    } else if (primaryIsSet) {
        gDPSetPrimColor(gObjectDL++, 0, 0, light, light, light, alpha);
    } else {
        gDPSetPrimColor(gObjectDL++, 0, 0, 255, 255, 255, 255);
    }
    if (alpha < 255) {
        next = objectDrawBatches(model, obj, 0, DRAW_SEE_THROUGH, turned);
    } else {
        next = objectDrawBatches(model, obj, 0, 0, turned);
    }
    if (obj->header->litFromSides != 0) {
        if (primaryIsSet) {
            gDPSetPrimColor(gObjectDL++, 0, 0, light, light, light, alpha);
        } else {
            gDPSetPrimColor(gObjectDL++, 0, 0, 255, 255, 255, 255);
        }
        drawPlainOff();
    }
    if (obj->attach != NULL) {
        count = obj->attach->count;
        if (racer != NULL && racer->vehicle == VEHICLE_3) {
            count = 0;
        }
        for (i = 0; i < count; i++) {
            part = obj->attach->objects[i];
            if (!(part->trans.flags & OBJECT_HIDDEN)) {
                index = obj->attach->partIndices[i];
                if (index >= 0 && index < model->attachPointCount) {
                    sprite = part->models[part->modelIndex];
                    x = obj->vertices[model->attachPoints[index]].x;
                    y = obj->vertices[model->attachPoints[index]].y;
                    z = obj->vertices[model->attachPoints[index]].z;
                    part->trans.x += x;
                    part->trans.y += y;
                    part->trans.z += z;
                    if (part->header->modelType == MODEL_SPRITE) {
                        flags = DRAW_SPRITE_PART;
                    } else {
                        flags = DRAW_MODEL_PART;
                    }
                    if (alpha < 255) {
                        flags |= DRAW_SEE_THROUGH;
                    }
                    skip = FALSE;
                    if (osCicId != CIC_6103) {
                        skip = TRUE;
                    }
                    if (!skip) {
                        glows = (part->trans.flags & OBJECT_FLAG_80) && count == 3;
                        if (racer != NULL && racer->opacity < 255) {
                            glows = FALSE;
                        }
                        if (glows) {
                            laterListStart(&gObjectDL);
                            gDPSetEnvColor(gObjectDL++, 255, 255, 255, 0);
                            gDPSetPrimColor(gObjectDL++, 0, 0, light, light, light, alpha);
                        }
                        part->prop0.i = spriteDraw(&gObjectDL, &gObjectMtx, &gObjectVtx, part, (Sprite *) sprite,
                                                      flags);
                        if (glows) {
                            gSelectMatrix(gObjectDL++, 0);
                            laterListEnd(&gObjectDL);
                        }
                    }
                    part->trans.x -= x; part->trans.y -= y; part->trans.z -= z;
                }
            }
        }
    }
    if (racer != NULL) {
        part = racer->heldObject;
        if (part != NULL) {
            index = obj->header->heldAttachPoint;
            if (index >= 0 && index < model->attachPointCount) {
                sprite = part->models[part->modelIndex];
                x = obj->vertices[model->attachPoints[index]].x;
                y = obj->vertices[model->attachPoints[index]].y;
                z = obj->vertices[model->attachPoints[index]].z;
                part->trans.x += (x - part->trans.x) * 0.25;
                part->trans.y += (y - part->trans.y) * 0.25;
                part->trans.z += (z - part->trans.z) * 0.25;
                if (part->header->modelType == MODEL_SPRITE) {
                    spriteDraw(&gObjectDL, &gObjectMtx, &gObjectVtx, part, (Sprite *) sprite, DRAW_SPRITE_PART);
                }
            }
        }
    }
    if (next != -1) {
        if (obj->header->litFromSides != 0) {
            gDPSetPrimColor(gObjectDL++, 0, 0, obj->shading->primaryR, obj->shading->primaryG,
                            obj->shading->primaryB, alpha);
            drawPlainOn();
        }
        objectDrawBatches(model, obj, next, DRAW_SEE_THROUGH, turned);
        if (obj->header->litFromSides != 0) {
            drawPlainOff();
        }
    }
    if (primaryIsSet || obj->header->litFromSides != 0) {
        gDPSetPrimColor(gObjectDL++, 0, 0, 255, 255, 255, 255);
    }
    if (environmentIsSet) {
        gDPSetEnvColor(gObjectDL++, 255, 255, 255, 0);
    }
    matrixPop(&gObjectDL);
}

/* @implements 0x80012C30 us laterListsReset
   WHAT IT DOES: forgets the display lists to be drawn again
   HOW: sets their number to 0
   WAITS: no
   entry: nothing; exit: gLaterListCount */
void laterListsReset(void) {
    gLaterListCount = 0;
}

/* @implements 0x80012C3C us laterListsDraw
   WHAT IT DOES: draws the parts again that were kept for later
   HOW: calls each of the lists
   WAITS: no
   entry: the display list; exit: the display list */
void laterListsDraw(Gfx **dlist) {
    s32 i;

    for (i = 0; i < gLaterListCount; i++) {
        gSPDisplayList((*dlist)++, gLaterLists[i]);
    }
}

/* @implements 0x80012C98 us laterListStart
   WHAT IT DOES: begins a list to be drawn again, inside the running display list
   HOW: leaves room for the jump over it that laterListEnd writes
   WAITS: no
   entry: the display list; exit: the list's start in gLaterLists */
void laterListStart(Gfx **dlist) {
    if (gLaterListCount < LATER_LISTS) {
        gSPNoOp((*dlist)++);
        gLaterLists[gLaterListCount] = *dlist;
    }
}

/* @implements 0x80012CE8 us laterListEnd
   WHAT IT DOES: ends the list laterListStart began
   HOW: writes its end, and before its start the jump to behind it
   WAITS: no
   entry: the display list; exit: one list more */
void laterListEnd(Gfx **dlist) {
    Gfx *start;

    if (gLaterListCount < LATER_LISTS) {
        gSPEndDisplayList((*dlist)++);
        start = gLaterLists[gLaterListCount];
        gSPBranchList(--start, *dlist);
        gLaterListCount++;
    }
}

/* @implements 0x80012D5C us objectDraw
   WHAT IT DOES: draws an object, if it is not hidden
   HOW: takes the ends of the three buffers over and gives them back; the drawing may change the
   scale, which is put back
   WAITS: no
   entry: the display list, matrices, vertices, the object; exit: the three */
void objectDraw(Gfx **dlist, Mtx **matrices, Vertex **vertices, Object *obj) {
    f32 scale;

    if (obj->trans.flags & 0x5000) {
        return;
    }
    crashNoteObject(2, obj->objectId);
    gObjectDL = *dlist;
    gObjectMtx = *matrices;
    gObjectVtx = *vertices;
    scale = obj->trans.scale;
    objectDrawByModel(obj);
    obj->trans.scale = scale;
    *dlist = gObjectDL;
    *matrices = gObjectMtx;
    *vertices = gObjectVtx;
    crashNoteObject(2, -1);
}

/* @implements 0x80012E28 us racerPoseSet
   WHAT IT DOES: gives a racer the angles and the height it is drawn with
   HOW: adds the racer's own angles; a car that leans is lifted, up to 24
   WAITS: no
   entry: the racer's object; exit: the object, gRacerLift */
void racerPoseSet(Object *obj) {
    f32 lift;
    Racer *racer;
    f32 leaning;
    f32 upright;

    if (obj->behaviorId == KIND_RACER) {
        racer = obj->data.racer;
        obj->trans.yaw += racer->drawYaw;
        obj->trans.pitch += racer->drawPitch;
        obj->trans.roll += racer->drawRoll;
        lift = 0;
        if (racer->vehicleBefore < CAR_VEHICLES) {
            leaning = mathCosf(racer->drawRoll);
            upright = mathCosf(racer->drawPitch - racer->drawPitchWanted) * leaning;
            if (upright < 0.0f) {
                lift = 0.0f;
            } else {
                lift = upright * upright;
            }
            lift = (1.0f - lift) * 24.0f + racer->drawLift;
        }
        obj->trans.y += lift;
        gRacerLift = lift;
    }
}

/* @implements 0x80012F30 us racerPoseClear
   WHAT IT DOES: takes back what racerPoseSet did
   HOW: subtracts the same
   WAITS: no
   entry: the racer's object, gRacerLift; exit: the object */
void racerPoseClear(Object *obj) {
    Racer *racer;

    if (obj->behaviorId == KIND_RACER) {
        racer = obj->data.racer;
        obj->trans.yaw -= racer->drawYaw;
        obj->trans.pitch -= racer->drawPitch;
        obj->trans.roll -= racer->drawRoll;
        obj->trans.y -= gRacerLift;
    }
}

/* @implements 0x80012F94 us objectDrawPrepare
   WHAT IT DOES: readies a racer for drawing: which of its models, how big and dark, which lamps shine
   HOW: the farther from the camera the simpler the model, by a table for the vehicle and the number of
   players. A player's own is always the best one, a ghost the second
   WAITS: no
   entry: the object; exit: Object.modelIndex, gObjectStretch, gObjectTint */
void objectDrawPrepare(Object *obj) {
    s32 i;
    s32 index;
    s32 distance;
    s32 first;
    s32 last;
    u8 *limits;
    f32 stretch;
    f32 away;
    f32 tint;
    ModelInstance *instance;
    Racer *racer;
    ObjectModel *model;

    stretch = 1.0f;
    tint = 1.0f;
    if (!(obj->trans.flags & OBJECT_IS_PARTICLE)) {
        if (obj->header->behaviorId == KIND_RACER) {
            racer = obj->data.racer;
            racer->fullUpdateTime = 30;
            if (racer->darkTime > 0) {
                tint = 1.0f - racer->darkTime * 0.05f;
                if (tint < 0.2f) {
                    tint = 0.2f;
                }
            }
            if (racer->playerIndex != -1 && racer->finished != 0) {
                index = 0;
            } else if (obj->behaviorId == KIND_GHOST) {
                index = 1;
            } else {
                i = racer->vehicle;
                if (i >= 3) {
                    i = 0;
                }
                limits = assetGet(i + 5);
                limits += cameraGetLayout() * 10;
                if (racer->playerIndex != cameraGetActive()) {
                    limits += 5;
                }
                distance = obj->cameraDistance;
                distance >>= 3;
                away = obj->cameraDistance;
                if (away < 0.0f) {
                    away = 0.0f;
                } else if (away > 3500.0f) {
                    away = 3500.0f;
                }
                away /= 2700.0f;
                away += 1.0f;
                obj->trans.scale *= away;
                distance *= ((f32 *) assetGet(4))[racer->characterId];
                if (distance < -50) {
                    index = 5;
                } else {
                    distance >>= 1;
                    if (distance < 0) {
                        distance = 0;
                    }
                    if (distance < limits[0]) {
                        index = 0;
                    } else if (distance < limits[1]) {
                        index = 1;
                    } else if (distance < limits[2]) {
                        index = 2;
                    } else if (distance < limits[3]) {
                        index = 3;
                    } else if (distance < limits[4]) {
                        index = 4;
                    } else {
                        index = 5;
                    }
                }
            }
            for (first = 0; obj->models[first] == NULL; first++) {}
            for (last = obj->header->numberOfModelIds - 1; obj->models[last] == NULL; last--) {}
            if (index < first) {
                index = first;
            }
            if (index > last) {
                index = last;
            }
            obj->modelIndex = index;
            if (obj->shading != NULL && obj->shading->ambient < 0.6f) {
                racer->lamps |= 0x40;
            } else {
                racer->lamps &= ~0x40;
            }
            /* from here the frame of the lamps */
            index = racer->lamps & 0xF;
            instance = obj->models[obj->modelIndex];
            model = instance->model;
            if (index != 0) {
                index--;
                if (racer->lamps & 0x80) {
                    index++;
                    racer->lamps = (racer->lamps & ~0x10) | 0x20;
                } else if (racer->lamps & 0x40) {
                    index += 3;
                    racer->lamps = (racer->lamps & ~0x20) | 0x10;
                } else if (racer->lamps & 0x20) {
                    index++;
                } else {
                    index += 3;
                }
            }
            index <<= 2;
            for (i = 0; i < model->numberOfBatches; i++) {
                if ((((TriangleBatch *) model->batches)[i].flags & 0x810000) == BATCH_ANIMATED) {
                    ((TriangleBatch *) model->batches)[i].frame = index;
                }
            }
            obj->trans.x += racer->drawX;
            obj->trans.y += racer->drawY;
            obj->trans.z += racer->drawZ;
            stretch = racer->stretch;
        } else if (obj->behaviorId == KIND_109) {
            stretch = ((StretchData *) obj->data.any)->stretch;
        }
    }
    gObjectStretch = stretch;
    gObjectTint = tint;
}

/* @implements 0x8001348C us objectDrawByModel
   WHAT IT DOES: draws an object by the sort of its model
   HOW: a particle has its own way
   WAITS: no
   entry: the object; exit: the display list */
void objectDrawByModel(Object *obj) {
    objectDrawPrepare(obj);
    if (obj->trans.flags & OBJECT_IS_PARTICLE) {
        particleDraw(obj, &gObjectDL, &gObjectMtx, &gObjectVtx, OBJECT_IS_PARTICLE);
    } else if (obj->header->modelType == MODEL_3D) {
        objectDrawModel(obj);
    } else if (obj->header->modelType == MODEL_SPRITE) {
        objectDrawSprite(obj);
    } else if (obj->header->modelType == MODEL_TEXTURE) {
        objectDrawOwnMesh(obj);
    }
    objectDrawFinish(obj);
}

/* @implements 0x80013548 us objectDrawFinish
   WHAT IT DOES: puts a racer back where it was before the drawing
   HOW: takes off what objectDrawPrepare added
   WAITS: no
   entry: the object; exit: its place */
void objectDrawFinish(Object *obj) {
    Racer *racer;

    if (!(obj->trans.flags & OBJECT_IS_PARTICLE)) {
        if (obj->header->behaviorId == KIND_RACER) {
            racer = obj->data.racer;
            obj->trans.x -= racer->drawX;
            obj->trans.y -= racer->drawY;
            obj->trans.z -= racer->drawZ;
        }
    }
}

/* @implements 0x800135B8 us objectDrawBoost
   WHAT IT DOES: draws a racer's boost: its sprite, and the cone when it burns
   HOW: with the racer's matrix; boostShow has put the cone's place in Object.prop1
   WAITS: no
   entry: the boost's object; exit: the display list */
void objectDrawBoost(Object *obj) {
    s32 index;
    s32 textured;
    SpritePlace place;
    BoostShape *shape;
    BoostEffect *boost;
    BoostEffect *look;
    ConeVertex *vertices;
    ConeTriangle *triangles;

    index = (obj->prop1.i >> 28) & 0xF;
    boost = obj->data.any;
    switch (gBoostShapes[index]) {
        case 0:
            shape = &boost->shapes[0];
            break;
        case 1:
            shape = &boost->shapes[1];
            break;
        default:
            shape = &boost->shapes[2];
            break;
    }
    look = (BoostEffect *) assetGet(ASSET_BOOSTS) + gBoostLooks[index];
    racerPoseSet(obj->prop0.p);
    matrixPush(&gObjectDL, &gObjectMtx, obj->prop0.p, 1.0f, 0.0f);
    racerPoseClear(obj->prop0.p);
    place.trans.x = shape->x;
    place.trans.y = shape->y;
    place.trans.z = shape->z;
    place.trans.scale = mathCosf(boost->phase << 12) * shape->spriteWave + shape->spriteScale;
    if (boost->state < BOOST_BURNING) {
        place.trans.scale *= boost->size;
    }
    if (gBoostLooks[index] != 0) {
        place.trans.scale *= 1.15f;
    }
    place.trans.roll = 0;
    place.trans.pitch = 0;
    place.trans.yaw = 0;
    place.frame = 0;
    gDPSetPrimColor(gObjectDL++, 0, 0, 255, 255, 255, 255);
    gDPSetEnvColor(gObjectDL++, 255, 255, 255, 0);
    spriteDraw(&gObjectDL, &gObjectMtx, &gObjectVtx, (Object *) &place, look->sprite, DRAW_SPRITE_PART);
    if (boost->state == BOOST_BURNING) {
        textureSetFrame(&gObjectDL, look->texture, 14, 0);
        if (look->texture != NULL) {
            textured = TRUE;
        } else {
            textured = FALSE;
        }
        vertices = &gBoostVertices[gBoostBuffer][(obj->prop1.i >> 14) & 0x3FFF];
        triangles = &gBoostTriangles[gBoostBuffer][obj->prop1.i & 0x3FFF];
        gSPVertices(gObjectDL++, OS_K0_TO_PHYSICAL(vertices), 9);
        gSPTriangles(gObjectDL++, OS_K0_TO_PHYSICAL(triangles), 8, textured);
    }
    matrixPop(&gObjectDL);
}

/* @implements 0x800138A8 us objectDrawNearer
   WHAT IT DOES: draws a sprite over an object, moved some way to the camera
   HOW: turns its place with the object, then goes along the line to the camera
   WAITS: no
   entry: the object, the sprite, its place beside the object, flags; exit: the display list, the
   place in the level */
void objectDrawNearer(Object *parent, Sprite *sprite, SpritePlace *place, s32 flags) {
    f32 x;
    f32 y;
    f32 z;
    Camera *camera;
    f32 length;

    vecRotate(&parent->trans, (Vec3f *) &place->trans.x);
    place->trans.x += parent->trans.x; place->trans.y += parent->trans.y; place->trans.z += parent->trans.z;
    camera = cameraGet();
    x = camera->trans.x - place->trans.x; y = camera->trans.y - place->trans.y; z = camera->trans.z - place->trans.z;
    length = sqrtf(x * x + y * y + z * z);
    if (length > 0.0) {
        length = place->nearer / length;
        x *= length;
        y *= length;
        z *= length;
    }
    place->trans.x += x; place->trans.y += y; place->trans.z += z;
    spriteDraw(&gObjectDL, &gObjectMtx, &gObjectVtx, (Object *) place, sprite, flags);
}

/* @implements 0x80013A0C us racerDrawShield
   WHAT IT DOES: draws the shield around a racer that has one
   HOW: one object serves all; it bobs, breathes and turns, and fades in the last 64 ticks
   WAITS: no
   entry: the display list, matrices, vertices, the racer's object; exit: the three */
void racerDrawShield(Gfx **dlist, Mtx **matrices, Vertex **vertices, Object *obj) {
    Racer *racer;
    ModelInstance *instance;
    ObjectModel *model;
    ShieldPlace *place;
    f32 stretch;
    s32 vehicle;
    s32 index;
    s32 strength;
    f32 breath;

    racer = obj->data.racer;
    if (racer->shieldTime > 0 && gShieldObject != NULL) {
        gObjectDL = *dlist;
        gObjectMtx = *matrices;
        gObjectVtx = *vertices;
        index = racer->racerIndex;
        if (index >= 11) {
            index = 0;
        }
        vehicle = racer->vehicle;
        if (vehicle >= 3) {
            vehicle = 0;
        }
        place = assetGet(ASSET_SHIELDS);
        vehicle = vehicle * 10 + index;
        place = vehicle + place;
        gShieldObject->trans.x = place->x;
        gShieldObject->trans.y = place->y;
        gShieldObject->trans.z = place->z;
        gShieldObject->trans.y += place->bob * mathSinf(gShieldPhases[index] << 9);
        breath = mathCosf(gShieldPhases[index] << 10) * 0.05f + 0.95f;
        gShieldObject->trans.scale = place->scale * breath;
        stretch = place->stretch * breath;
        gShieldObject->trans.yaw = gShieldPhases[index] << 11;
        gShieldObject->trans.pitch = 0x800;
        gShieldObject->trans.roll = 0;
        strength = racer->shieldKind;
        if (strength != 0) {
            strength--;
        }
        if (strength >= 3) {
            strength = 2;
        }
        breath = (f32) strength * 0.1 + 1.0;
        gShieldObject->trans.scale *= breath;
        stretch *= breath;
        instance = gShieldObject->models[strength];
        model = instance->model;
        gShieldObject->vertices = instance->vertices[instance->vertexBuffer];
        gDPSetEnvColor(gObjectDL++, 255, 255, 255, 0);
        if (racer->shieldTime < 64) {
            gDPSetPrimColor(gObjectDL++, 0, 0, 255, 255, 255, racer->shieldTime * 4);
        } else {
            gDPSetPrimColor(gObjectDL++, 0, 0, 255, 255, 255, 255);
        }
        matrixDrawPair(&gObjectDL, &gObjectMtx, gShieldObject, obj, stretch);
        objectDrawBatches(model, gShieldObject, 0, DRAW_SEE_THROUGH, FALSE);
        gSelectMatrix(gObjectDL++, 0);
        if (racer->shieldTime < 64) {
            gDPSetPrimColor(gObjectDL++, 0, 0, 255, 255, 255, 255);
        }
        *dlist = gObjectDL;
        *matrices = gObjectMtx;
        *vertices = gObjectVtx;
    }
}

/* @implements 0x80013DCC us racerDrawMagnet
   WHAT IT DOES: draws the magnet's field around a racer that uses one
   HOW: as the shield, in the colour of the magnet and flickering
   WAITS: no
   entry: the display list, matrices, vertices, the racer's object; exit: the three */
void racerDrawMagnet(Gfx **dlist, Mtx **matrices, Vertex **vertices, Object *obj) {
    Racer *racer;
    ModelInstance *instance;
    ObjectModel *model;
    f32 *place;
    s32 vehicle;
    s32 index;
    s32 opacity;
    f32 stretch;
    f32 breath;

    racer = obj->data.racer;
    index = racer->racerIndex;
    if (gMagnetStates[index].opacity != 0 && gMagnetObject != NULL) {
        gObjectDL = *dlist;
        gObjectMtx = *matrices;
        gObjectVtx = *vertices;
        place = assetGet(ASSET_MAGNETS);
        vehicle = racer->vehicle;
        if (vehicle < 0 || vehicle >= 3) {
            vehicle = 0;
        }
        place = vehicle * 5 + place;
        index = racer->racerIndex;
        if (index >= 11) {
            index = 0;
        }
        gMagnetObject->trans.x = place[0];
        gMagnetObject->trans.y = place[1];
        gMagnetObject->trans.z = place[2];
        place += 3;
        breath = mathCosf(gMagnetStates[index].phase << 10) * 0.02f + 0.98f;
        gMagnetObject->trans.scale = place[0] * breath;
        place++;
        stretch = place[0] * breath;
        gMagnetObject->trans.yaw = gMagnetStates[index].turn << 12;
        gMagnetObject->trans.pitch = 0;
        gMagnetObject->trans.roll = 0;
        instance = gMagnetObject->models[0];
        model = instance->model;
        gMagnetObject->vertices = instance->vertices[instance->vertexBuffer];
        opacity = ((gMagnetStates[index].phase << 3) & 0x7F) + 128;
        drawColoured(&gObjectDL, 2, opacity | WHITE_NO_ALPHA, gMagnetColours[racer->magnetKind]);
        matrixDrawPair(&gObjectDL, &gObjectMtx, gMagnetObject, obj, stretch);
        gDrawsMagnet = TRUE;
        objectDrawBatches(model, gMagnetObject, 0, DRAW_SEE_THROUGH, FALSE);
        gDrawsMagnet = FALSE;
        gSelectMatrix(gObjectDL++, 0);
        gDPSetPrimColor(gObjectDL++, 0, 0, 255, 255, 255, 255);
        drawReset(&gObjectDL);
        *dlist = gObjectDL;
        *matrices = gObjectMtx;
        *vertices = gObjectVtx;
    }
}
