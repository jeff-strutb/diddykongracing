/* objectdraw.c: draws objects: a sprite that faces the camera, a mesh a kind moves itself, or a
 * model with its lighting, its parts and what the racer carries. The current ends of the display
 * list, the matrices and the vertices are kept in gObjectDL, gObjectMtx and gObjectVtx meanwhile.
 */
#include "bigracer.h"
#include "machine.h"
#include "objectparts.h"
#include "particle.h"
#include "tick.h"

#define KIND_FISH 3
#define KIND_5 5
#define KIND_DOOR 14
#define KIND_EXPLOSION 22
#define KIND_FLAG 47
#define KIND_57 57
#define KIND_GHOST 58
#define KIND_BUTTERFLY 61
#define KIND_63 63
#define KIND_68 68
#define KIND_BOOST 89
#define KIND_FROG 109
#define KIND_116 116
#define KIND_119 119

#define CAR_VEHICLES 5
#define VEHICLE_3 3
#define BOOST_BURNING 2

/* flags of a sprite's drawing */
#define DRAW_SPRITE_PART 0x10A
#define DRAW_MODEL_PART 0x10B
#define DRAW_SEE_THROUGH 0x004

#define LATER_LISTS 9

#define OBJECT_MENU_SKY 155             /* the clouds round the menus' scenes */
#define CULL_FRONT 0x1000
#define CODE_MIRROR 4                   /* menuActiveCodes: all is drawn from behind */

#define WHITE_NO_ALPHA 0xFFFFFF00

typedef struct MagnetState {
    u8 mag_0;
    u8 phase;
    u8 turn;
    u8 opacity;
} MagnetState;

extern Object *gShieldObject;
extern Object *gMagnetObject;
extern u32 gMagnetColours[];
extern f32 gObjectStretch;
extern f32 gObjectTint;
extern Gfx *gLaterLists[LATER_LISTS];
extern s16 gLaterListCount;
extern f32 gRacerLift;
extern Gfx *gObjectDL;
extern Mtx *gObjectMtx;
extern Vertex *gObjectVtx;
extern Triangle *gTrackTri;
extern u8 gShieldPhases[];
extern u8 gBoostShapes[];
extern u8 gBoostLooks[];
extern MagnetState gMagnetStates[];

OUTSIDE_RACE static s32 sOwnLight = 0;  /* objectsOwnLight */
static s32 sBelow;                      /* objectDrawBelow: the model is drawn upside down */
static f32 sBelowRim;                   /* about this height of its own */

/* @implements 0x80011960 us objectDrawMesh
   WHAT IT DOES: draws vertices and triangles of its own at an object's place
   HOW: with one texture, or without
   WAITS: no
   entry: the object, the vertices and triangles with their numbers, the texture, its flags and
   frame, how high it is stretched; exit: the display list */
void objectDrawMesh(Object *obj, const Vertex *vertices, s32 vertexCount, const Triangle *triangles,
                    s32 triangleCount, Texture *texture, s32 flags, s32 frame, f32 stretch) {
    s32 textured;

    textured = FALSE;
    matrixPush(&gObjectDL, &gObjectMtx, &obj->trans, stretch, 0.0f);
    gDPSetPrimColor(gObjectDL++, 0, 0, 255, 255, 255, 255);
    gDPSetEnvColor(gObjectDL++, 255, 255, 255, 0);
    if (texture != NULL) {
        textured = TRUE;
    }
    textureSetFrame(&gObjectDL, texture, flags, frame);
    gSPVertices(gObjectDL++, vertices, vertexCount);
    gSPTriangles(gObjectDL++, triangles, triangleCount, textured);
    matrixPop(&gObjectDL);
}

/* @implements 0x80011AD0 us objectDrawOwnMesh
   WHAT IT DOES: draws the kinds that have no model but a mesh in their own data
   HOW: by the kind
   WAITS: no
   entry: the object; exit: the display list */
void objectDrawOwnMesh(Object *obj) {
    CharacterFlag *flag;
    Butterfly *butterfly;
    Fish *fish;
    BoostEffect *boost;

    switch (obj->behaviorId) {
        case KIND_FLAG:
            if (obj->prop1.i >= 0) {
                flag = obj->data.any;
                objectDrawMesh(obj, flag->vertices, 4, flag->triangles, 2, flag->texture, 11, 0, 1.0f);
            }
            break;
        case KIND_BUTTERFLY:
            butterfly = obj->data.any;
            objectDrawMesh(obj, butterfly->vertices[butterfly->buffer], 6, butterfly->triangles, 8,
                           butterfly->texture, 10, 0, 1.0f);
            break;
        case KIND_FISH:
            fish = obj->data.any;
            objectDrawMesh(obj, &fish->vertices[fish->buffer * 6], 6, fish->triangles, 8, fish->texture, 26, 0,
                           ((FishEntry *) obj->entry)->stretch * 0.01f);
            break;
        case KIND_BOOST:
            if (obj->prop0.obj != NULL) {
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
    if (obj->behaviorId == KIND_EXPLOSION) {
        obj->opacity = (obj->opacity * (obj->prop1.i & 0xFF)) >> 8;
    }
    alpha = obj->opacity;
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
    sprite = obj->sprites[obj->modelIndex];
    parent = NULL;
    if (obj->behaviorId == KIND_116) {
        parent = obj->prop0.obj;
        if (obj->prop1.i > 0) {
            parent = obj;
        }
    }
    if (parent != NULL || (obj->behaviorId == KIND_5 && ((WeaponState *) obj->data.any)->type == WEAPON_BUBBLE)) {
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
            parent = ((WeaponState *) obj->data.any)->owner;
            if (parent == NULL) {
                parent = obj;
            }
        }
        objectDrawNearer(parent, sprite, &place, 0x106);
    } else {
        spriteDraw(&gObjectDL, &gObjectMtx, &gObjectVtx, &obj->trans, obj->animFrame, sprite, flags);
    }
    if (primaryIsSet) {
        gDPSetPrimColor(gObjectDL++, 0, 0, 255, 255, 255, 255);
    }
    if (environmentIsSet) {
        gDPSetEnvColor(gObjectDL++, 255, 255, 255, 0);
    }
}

/* objectsOwnLight: says whether each view lights the models for itself
   The light that goes with the camera and the pictures on mirroring surfaces are other ones in each view,
   but a model's vertices and triangles are the same for all until the tick's list has been drawn. With one
   view they are changed in place; with more each view changes a copy of its own (modelOwnLight)
   Entry: 1 while trackDraw draws more than one view, else 0; exit: sOwnLight */
void objectsOwnLight(s32 on) {
    sOwnLight = on;
}

/* modelOwnLight: lights a model for the view that is being drawn, in copies that stay as long as the list
   Entry: the model, the object with the vertices as they are for all views, whether the light goes with
   the camera; exit: the object's vertices are the copy; the triangles to draw with */
static Triangle *modelOwnLight(ObjectModel *model, Object *obj, s32 withCamera) {
    s32 i;
    Vertex *vertices;
    Triangle *shared;
    Triangle *triangles;

    vertices = gObjectVtx;
    gObjectVtx += model->numberOfVertices;
    memcpy(vertices, obj->vertices, model->numberOfVertices * sizeof(Vertex));
    obj->vertices = vertices;
    shared = model->triangles;
    triangles = shared;
    for (i = 0; i < model->numberOfBatches && triangles == shared; i++) {
        if (model->batches[i].flags & MODEL_BATCH_MIRROR) {
            triangles = gTrackTri;
            gTrackTri += model->numberOfTriangles;
            memcpy(triangles, shared, model->numberOfTriangles * sizeof(Triangle));
        }
    }
    model->triangles = triangles;
    modelShade(model, obj, withCamera, gObjectTint);
    model->triangles = shared;
    return triangles;
}

/* @implements 0x800120C8 us objectDrawModel
   WHAT IT DOES: draws an object that is a model, with its parts and what it carries
   HOW: the vertices are lit when the model needs it; the solid batches are drawn, then the parts,
   then the batches one can see through. A part that lights up is kept for later in a list of its own.
   With several views each has the light and the mirrored pictures as its own camera sees them.
   The console worked a computer's racer's vertices out every second frame, here it is every tick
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
    s8 glows;
    s32 still;                          /* its light does not go with the camera, nor does it mirror */
    s32 ownLight;
    Triangle *shared;                   /* the model's own triangles */
    Object *part;
    Racer *racer;
    ModelInstance *instance;
    ObjectModel *model;
    Sprite *sprite;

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
    still = racer != NULL && racer->vehicle < CAR_VEHICLES && racer->playerIndex == -1;
    ownLight = sOwnLight && !still && instance->animUpdateTimer != 0 && model->normals != NULL;
    if (instance->modelType <= 0) {
        obj->vertices = instance->vertices[instance->vertexBuffer];
        if (instance->animUpdateTimer == 2) {
            objectAnimate(obj);
        }
        if (instance->animUpdateTimer != 0 && model->normals != NULL && !ownLight) {
            obj->vertices = instance->vertices[instance->vertexBuffer];
            if (obj->behaviorId == KIND_63) {
                modelShade(model, obj, 0, gObjectTint);
            } else if (!still) {
                modelShade(model, obj, -1, gObjectTint);
            } else {
                objShadeStill(model, obj, gObjectTint);
            }
        }
        if (gTickRate == 2 && racer != NULL && racer->playerIndex == -1 && racer->vehicle < CAR_VEHICLES) {
            instance->modelType = 2;
        } else {
            instance->modelType = 1;
        }
    }
    obj->vertices = instance->vertices[instance->vertexBuffer];
    if (obj->behaviorId == KIND_DOOR) {
        objectShowNumber(model, obj);
    }
    shared = model->triangles;
    if (ownLight) {
        model->triangles = modelOwnLight(model, obj, obj->behaviorId == KIND_63 ? 0 : -1);
    }
    if (model->animationTicks != 0 && model->animatedBatches > 0) {
        objectAnimateTextures(obj, model->animationTicks);
        instance->model->animationTicks = 0;
    }
    if (sBelow) {
        matrixPush(&gObjectDL, &gObjectMtx, &obj->trans, -gObjectStretch, sBelowRim * 2.0f);
    } else {
        matrixPush(&gObjectDL, &gObjectMtx, &obj->trans, gObjectStretch, 0.0f);
    }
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
                    sprite = part->sprites[part->modelIndex];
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
                    glows = (part->trans.flags & OBJECT_FLAG_80) && count == 3;
                    if (racer != NULL && racer->opacity < 255) {
                        glows = FALSE;
                    }
                    if (glows) {
                        laterListStart(&gObjectDL);
                        gDPSetEnvColor(gObjectDL++, 255, 255, 255, 0);
                        gDPSetPrimColor(gObjectDL++, 0, 0, light, light, light, alpha);
                    }
                    gxKey(gObjectDL++, obj, obj->serial, DRAWN_IN_VIEW(DRAWN_PART + i));
                    part->prop0.i = spriteDraw(&gObjectDL, &gObjectMtx, &gObjectVtx, &part->trans, part->animFrame, sprite, flags);
                    if (glows) {
                        gSelectMatrix(gObjectDL++, 0);
                        laterListEnd(&gObjectDL);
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
                sprite = part->sprites[part->modelIndex];
                x = obj->vertices[model->attachPoints[index]].x;
                y = obj->vertices[model->attachPoints[index]].y;
                z = obj->vertices[model->attachPoints[index]].z;
                part->trans.x += (x - part->trans.x) * tickShare(0.25f, gTickRate);
                part->trans.y += (y - part->trans.y) * tickShare(0.25f, gTickRate);
                part->trans.z += (z - part->trans.z) * tickShare(0.25f, gTickRate);
                if (part->header->modelType == MODEL_SPRITE) {
                    gxKey(gObjectDL++, part, part->serial, DRAWN_IN_VIEW(DRAWN_HELD));
                    spriteDraw(&gObjectDL, &gObjectMtx, &gObjectVtx, &part->trans, part->animFrame, sprite, DRAW_SPRITE_PART);
                }
            }
        }
    }
    if (next != -1) {
        gxKey(gObjectDL++, obj, obj->serial, DRAWN_IN_VIEW(DRAWN_SEE_THROUGH));
        if (obj->header->litFromSides != 0) {
            gDPSetPrimColor(gObjectDL++, 0, 0, obj->shading->primaryR, obj->shading->primaryG,
                            obj->shading->primaryB, alpha);
            drawPlainOn();
        }
        if (turned) {                   /* its parts have put theirs in the place of the head's */
            matrixLoadHead(&gObjectDL, &gObjectMtx, instance, racer->headYaw);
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
    if (ownLight) {
        model->triangles = shared;
        obj->vertices = instance->vertices[instance->vertexBuffer];
    }
}

/* @implements 0x80012C30 us laterListsReset
   WHAT IT DOES: forgets the display lists kept for later
   HOW: sets their number to 0
   WAITS: no
   entry: nothing; exit: gLaterListCount */
void laterListsReset(void) {
    gLaterListCount = 0;
}

/* @implements 0x80012C3C us laterListsDraw
   WHAT IT DOES: draws the parts that were kept for later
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
   WHAT IT DOES: begins a list to be drawn later, inside the running display list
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

/* objectDrawBelow
   WHAT IT DOES: carries a sky on below the rim of its model, where only a window taller than 4:3 looks
   HOW: the model upside down about its lowest vertex, so that the two meet without a seam; seen from
        behind then. It is drawn before the sky itself, which covers it where it reaches lower
   entry: the sky's object in its place; exit: the display list */
void objectDrawBelow(Gfx **dlist, Mtx **matrices, Vertex **vertices, Object *obj) {
    ObjectModel *model;
    f32 wide;
    f32 tall;
    s32 i;

    MachineView(&wide, &tall);
    if (tall <= 1.0f || obj->header->modelType != MODEL_3D) {
        return;
    }
    model = obj->models[obj->modelIndex]->model;
    sBelowRim = 0.0f;
    for (i = 0; i < model->numberOfVertices; i++) {
        if (i == 0 || model->vertices[i].y < sBelowRim) {
            sBelowRim = model->vertices[i].y;
        }
    }
    gObjectDL = *dlist;
    gObjectMtx = *matrices;
    gObjectVtx = *vertices;
    if (menuActiveCodes() & CODE_MIRROR) {
        gSPClearGeometryMode(gObjectDL++, CULL_FRONT);
    } else {
        gSPSetGeometryMode(gObjectDL++, CULL_FRONT);
    }
    gxKey(gObjectDL++, obj, obj->serial, DRAWN_IN_VIEW(DRAWN_BELOW));
    sBelow = TRUE;
    objectDrawByModel(obj);
    sBelow = FALSE;
    if (menuActiveCodes() & CODE_MIRROR) {
        gSPSetGeometryMode(gObjectDL++, CULL_FRONT);
    } else {
        gSPClearGeometryMode(gObjectDL++, CULL_FRONT);
    }
    *dlist = gObjectDL;
    *matrices = gObjectMtx;
    *vertices = gObjectVtx;
}

/* @implements 0x80012D5C us objectDraw
   WHAT IT DOES: draws an object, if it is not hidden
   HOW: takes the ends of the three buffers over and gives them back; the drawing may change the
   scale, which is put back. A particle comes here too
   WAITS: no
   entry: the display list, matrices, vertices, the object; exit: the three */
void objectDraw(Gfx **dlist, Mtx **matrices, Vertex **vertices, Object *obj) {
    f32 scale;

    if (obj->trans.flags & 0x5000) {
        return;
    }
    /* (a particle has no number there) */
    if (!(obj->trans.flags & OBJECT_IS_PARTICLE) && obj->objectId == OBJECT_MENU_SKY) {
        objectDrawBelow(dlist, matrices, vertices, obj);
    }
    gObjectDL = *dlist;
    gObjectMtx = *matrices;
    gObjectVtx = *vertices;
    gxKey(gObjectDL++, obj, obj->serial, DRAWN_IN_VIEW(DRAWN_ITSELF));
    scale = obj->trans.scale;
    objectDrawByModel(obj);
    obj->trans.scale = scale;
    *dlist = gObjectDL;
    *matrices = gObjectMtx;
    *vertices = gObjectVtx;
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
        bigRacerPose(obj, TRUE);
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
        bigRacerPose(obj, FALSE);
    }
}

/* @implements 0x80012F94 us objectDrawPrepare
   WHAT IT DOES: readies a racer for drawing: which of its models, how big and dark, which lamps shine
   HOW: the farther from the camera the simpler the model, by a table for the vehicle. The table has
   shorter distances for more players, which are not used: each view gets what one player's has. A
   player's own is always the best one, a ghost the second
   WAITS: no
   entry: the object; exit: Object.modelIndex, gObjectStretch, gObjectTint */
void objectDrawPrepare(Object *obj) {
    s32 i;
    s32 index;
    s32 distance;
    s32 first;
    s32 last;
    const u8 *limits;                   /* of each model but the last: five for the view's own racer, five for others */
    const f32 *scales;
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
                limits = assetGet(ASSET_MODEL_DISTANCES + i);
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
                scales = assetGet(ASSET_DISTANCE_SCALES);
                distance *= scales[characterLike(racer->characterId)];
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
            if (objectIsBigRacer(obj)) {
                index = BIG_BODY;
                obj->trans.scale = obj->header->scale;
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
                if ((model->batches[i].flags & 0x810000) == BATCH_ANIMATED) {
                    model->batches[i].frame = index;
                }
            }
            obj->trans.x += racer->drawX;
            obj->trans.y += racer->drawY;
            obj->trans.z += racer->drawZ;
            stretch = racer->stretch;
        } else if (obj->behaviorId == KIND_FROG) {
            stretch = ((FrogState *) obj->data.any)->height;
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
        particleDraw((Particle *) obj, &gObjectDL, &gObjectMtx, &gObjectVtx, OBJECT_IS_PARTICLE);
    } else if (obj->header->modelType == MODEL_3D) {
        objectDrawModel(obj);
        if (obj->header->behaviorId == KIND_RACER && bigRacerCarpet(obj)) {
            gxKey(gObjectDL++, obj, obj->serial, DRAWN_IN_VIEW(DRAWN_CARPET));
            objectDrawModel(obj);
            bigRacerCarpetEnd(obj);
        }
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
   HOW: with the racer's matrix; boostShow puts the boost's number in Object.prop1 when it burns: before
   it first did, a boost takes the shape and the pictures of boost 0
   WAITS: no
   entry: the boost's object; exit: the display list */
void objectDrawBoost(Object *obj) {
    s32 index;
    s32 textured;
    SpritePlace place;
    BoostShape *shape;
    BoostEffect *boost;
    BoostEffect *boosts;
    BoostEffect *look;
    BoostCone *cone;
    Object *owner;

    index = obj->prop1.i;
    owner = obj->prop0.obj;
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
    boosts = assetOwn(ASSET_BOOSTS);
    look = &boosts[gBoostLooks[index]];
    racerPoseSet(owner);
    matrixPush(&gObjectDL, &gObjectMtx, &owner->trans, 1.0f, 0.0f);
    racerPoseClear(owner);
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
    spriteDraw(&gObjectDL, &gObjectMtx, &gObjectVtx, &place.trans, place.frame, look->sprite, DRAW_SPRITE_PART);
    if (boost->state == BOOST_BURNING) {
        textureSetFrame(&gObjectDL, look->texture, 14, 0);
        if (look->texture != NULL) {
            textured = TRUE;
        } else {
            textured = FALSE;
        }
        cone = &gBoostCones[boost - boosts];
        gSPVertices(gObjectDL++, cone->vertices, 9);
        gSPTriangles(gObjectDL++, cone->triangles, 8, textured);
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
    spriteDraw(&gObjectDL, &gObjectMtx, &gObjectVtx, &place->trans, place->frame, sprite, flags);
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
    const ShieldPlace *place;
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
        gShieldObject->trans.scale = place->scale;
        stretch = place->stretch;
        bigRacerShield(obj, &gShieldObject->trans, &stretch);
        gShieldObject->trans.scale *= breath;
        stretch *= breath;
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
        gxKey(gObjectDL++, obj, obj->serial, DRAWN_IN_VIEW(DRAWN_SHIELD));
        matrixDrawPair(&gObjectDL, &gObjectMtx, &gShieldObject->trans, &obj->trans, stretch);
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
   HOW: as the shield, in the colour of the magnet and flickering. Of its model's two batches only the
   last is seen: the cartridge wrote that one's texture over the triangles of the first
   WAITS: no
   entry: the display list, matrices, vertices, the racer's object; exit: the three */
void racerDrawMagnet(Gfx **dlist, Mtx **matrices, Vertex **vertices, Object *obj) {
    Racer *racer;
    ModelInstance *instance;
    ObjectModel *model;
    const f32 *place;                   /* x, y, z, scale, stretch */
    TriangleBatch *batch;
    Texture *texture;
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
        breath = mathCosf(gMagnetStates[index].phase << 10) * 0.02f + 0.98f;
        gMagnetObject->trans.scale = place[3] * bigRacerMagnet(obj) * breath;
        stretch = place[4] * breath;
        gMagnetObject->trans.yaw = gMagnetStates[index].turn << 12;
        gMagnetObject->trans.pitch = 0;
        gMagnetObject->trans.roll = 0;
        instance = gMagnetObject->models[0];
        model = instance->model;
        gMagnetObject->vertices = instance->vertices[instance->vertexBuffer];
        opacity = ((gMagnetStates[index].phase << 3) & 0x7F) + 128;
        drawColoured(&gObjectDL, 2, opacity | WHITE_NO_ALPHA, gMagnetColours[racer->magnetKind]);
        gxKey(gObjectDL++, obj, obj->serial, DRAWN_IN_VIEW(DRAWN_MAGNET));
        matrixDrawPair(&gObjectDL, &gObjectMtx, &gMagnetObject->trans, &obj->trans, stretch);
        batch = &model->batches[model->numberOfBatches - 1];
        texture = textureFrame(model->textures[batch->textureIndex].texture, batch->frame << 14);
        gSPShortDisplayList(gObjectDL++, texture->cmd, texture->cmdCount);
        gSPVertices(gObjectDL++, &gMagnetObject->vertices[batch->vertexStart],
                    batch[1].vertexStart - batch->vertexStart);
        gSPTriangles(gObjectDL++, &model->triangles[batch->triangleStart],
                     batch[1].triangleStart - batch->triangleStart, TRUE);
        gSelectMatrix(gObjectDL++, 0);
        gDPSetPrimColor(gObjectDL++, 0, 0, 255, 255, 255, 255);
        drawReset(&gObjectDL);
        *dlist = gObjectDL;
        *matrices = gObjectMtx;
        *vertices = gObjectVtx;
    }
}
