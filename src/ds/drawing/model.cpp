/* model.cpp: a model: its textures, its colour, its hidden parts, and its drawing into a display list, with joints or without.
   What it needs of the list's room is counted by the same walk over its parts that later writes the list. */
#include "ds.h"
#include "nitro.h"
#include "texture.h"
#include "model.h"

#define MAX_JOINTS 29u              /* the matrix stack holds no more */

extern "C" {

void modelPushJoints(Model *self, Mtx43 *m, GXDLInfo *list);
void listVtx16(GXDLInfo *list, s32 x, s32 y, s32 z);
void listTexCoord(GXDLInfo *list, s32 s, s32 t);
s32 polygonNextId(void);                                        /* the next free polygon number */
void listVtx(GXDLInfo *list, s32 x, s32 y, s32 z);
void listVtxAfter(GXDLInfo *list, s32 x, s32 y, s32 z, s32 fromX, s32 fromY, s32 fromZ);
s32 drawGetSides(void);                                        /* the side of the faces that is drawn */
void animPlayerGetBones(void *anim, Mtx43 *joints, s32 a);
void *assetGet(s32 file);
s32 displayListBytes(s32 commands, s32 params, BOOL packed);
void *stackAlloc(u32 size);
void stackFree(void *p);
void *heapAlloc(u32 size, s32 tag);
void heapFree(void *p);
void *arrayNewTagged(u32 size, s32 tag);
void arrayFree(void *p);
void mtx33Scale(const Mtx33 *m, Mtx33 *out, fx32 s);

void modelInit(Model *self, ModelFile *file);
void modelSetFlip(Model *self, s32 index, s32 frame);
void modelMixLight(Model *self);
void modelSetAlpha(Model *self, s32 alpha);
void modelSetColour(Model *self, s32 red, s32 green, s32 blue);
void modelSetBrightness(Model *self, s32 brightness);
void modelBegin(Model *self, Mtx43 *view, Mtx43 *place, GXDLInfo *list);
void modelMeasure(Model *self);
void modelScaleJoints(Model *self);
void modelDrawJoints(Model *self, GXDLInfo *list);
void modelMeasureJoints(Model *self, s32 *commands, s32 *params);
void modelDrawPlain(Model *self, GXDLInfo *list);
void modelMeasurePlain(Model *self, s32 *commands, s32 *params);

#define MODEL_KEY(name, self) ((u64) (name) | (u64) (u32) (self) << 32)

static inline void vecSet(Vec *v, fx32 x, fx32 y, fx32 z)
{
    v->x = x;
    v->y = y;
    v->z = z;
}

/* @implements main:02011C84 ds modelInit
   brings the file's textures into video memory and shows all parts */
void modelInit(Model *self, ModelFile *file)
{
    TextureSet *flipSet;
    u32 flipName;
    u32 words;
    s32 textures;
    TextureSet *set;
    u32 *names;
    s32 flips;

    self->file = file;
    self->joints = NULL;
    words = (self->file->nodes + 31) >> 5;
    if (words != 0) {
        self->shown = (u32 *) heapAlloc(words * sizeof(u32), 10);
        for (u32 i = 0; i < words; i++)
            self->shown[i] = -1;
    }
    textures = file->textures + 1;
    self->textures = (ModelTexture *) heapAlloc(textures * sizeof(ModelTexture), 10);
    set = modelFileTextureSet(file);
    if (set != NULL)
        textureSetAdd(set, self);
    names = modelFileTextureNames(file);
    for (s32 i = 1; i < textures; i++)
        self->textures[i].texture = textureUse(MODEL_KEY(names[i - 1], self));
    self->textures[0].texture = textureUse(0);
    self->flips = NULL;
    flips = self->file->flips;
    if (flips != 0) {
        TexFlip *p = (TexFlip *) arrayNewTagged(flips * sizeof(TexFlip), 10);

        if (p != NULL)
            p = (TexFlip *) __cxa_vec_newinit(p, flips, sizeof(TexFlip), 0, NULL, NULL);
        self->flips = p;
        for (s32 i = 0; i < self->file->flips; i++) {
            modelFileFlip(self->file, i, &flipSet, &flipName);
            self->flips[i].texture = -1;
            for (s32 j = 0; j < file->textures; j++) {
                if (flipName == self->textures[j + 1].texture->data->name) {
                    self->flips[i].texture = j + 1;
                    break;
                }
            }
            texFlipInit(&self->flips[i], flipSet, FALSE);
            modelSetFlip(self, i, 0);
        }
    }
    modelSetColour(self, FX_ONE, FX_ONE, FX_ONE);
    modelSetBrightness(self, FX_ONE);
    modelSetAlpha(self, FX_ONE);
    modelMeasure(self);
}

/* @implements main:02011DE8 ds modelLoad */
void modelLoad(Model *self, s32 file)
{
    modelInit(self, (ModelFile *) assetGet(file));
}

/* @implements main:02011DFC ds modelFlipCount */
s32 modelFlipCount(Model *self)
{
    return self->file->flips;
}

/* @implements main:02011E04 ds modelFlipFrames */
s32 modelFlipFrames(Model *self, s32 index)
{
    return texFlipFrames(&self->flips[index]);
}

/* @implements main:02011E14 ds modelSetFlip
   shows one picture of a flip book in place of the texture it stands for */
void modelSetFlip(Model *self, s32 index, s32 frame)
{
    TexFlip *flip = &self->flips[index];
    Texture *texture = self->textures[flip->texture].texture;

    flip->image = texture->image;
    flip->palette = -1;
    if (texture->palette != NULL)
        flip->palette = texture->palette->place;
    if (flip->image == -1)
        flip->frame = -1;
    else
        texFlipSetFrame(flip, NULL, frame);
}

/* @implements main:02011E54 ds modelDestroy */
void modelDestroy(Model *self)
{
    u32 *names = modelFileTextureNames(self->file);
    TextureSet *set;

    for (s32 i = 0; i < self->file->textures; i++)
        textureFree(MODEL_KEY(names[i], self));
    set = modelFileTextureSet(self->file);
    if (set != NULL)
        textureSetDrop(set, self);
    textureFree(0);
    if (self->shown != NULL) {
        heapFree(self->shown);
        self->shown = NULL;
    }
    heapFree(self->textures);
    self->textures = NULL;
    if (self->joints != NULL) {
        heapFree(self->joints);
        self->joints = NULL;
    }
    if (self->flips != NULL) {
        arrayFree(self->flips);
        self->flips = NULL;
    }
}

/* @implements main:02011ED4 ds modelHasJoints */
BOOL modelHasJoints(Model *self)
{
    if (self->file->joints != 0)
        return TRUE;
    return FALSE;
}

/* @implements main:02011EE4 ds modelMixLight */
void modelMixLight(Model *self)
{
    s32 red = FX_Whole(FX_MulFunc(self->red * 31, self->brightness));
    s32 green = FX_Whole(FX_MulFunc(self->green * 31, self->brightness));
    s32 blue = FX_Whole(FX_MulFunc(self->blue * 31, self->brightness));

    self->light = red | (blue << 10 | green << 5);
}

/* @implements main:02011F2C ds modelSetAlpha */
void modelSetAlpha(Model *self, s32 alpha)
{
    self->alpha = alpha;
}

/* @implements main:02011F30 ds modelSetColour */
void modelSetColour(Model *self, s32 red, s32 green, s32 blue)
{
    self->red = red;
    self->green = green;
    self->blue = blue;
    modelMixLight(self);
}

/* @implements main:02011F40 ds modelSetBrightness */
void modelSetBrightness(Model *self, s32 brightness)
{
    self->brightness = brightness;
    modelMixLight(self);
}

/* @implements main:02011F4C ds modelGetBrightness */
s32 modelGetBrightness(Model *self)
{
    return self->brightness;
}

/* @implements main:02011F54 ds modelShowPart */
void modelShowPart(Model *self, s32 node)
{
    self->shown[node >> 5] |= 1 << (node & 31);
}

/* @implements main:02011F74 ds modelHidePart */
void modelHidePart(Model *self, s32 node)
{
    self->shown[node >> 5] &= ~(1 << (node & 31));
}

/* @implements main:02011F90 ds modelPartIsShown */
u32 modelPartIsShown(Model *self, s32 node)
{
    return self->shown[node >> 5] & (1 << (node & 31));
}

/* @implements main:02011FA4 ds modelGetPoint
   a point the file names, in the model's own space */
void modelGetPoint(Model *self, s32 index, Vec *out)
{
    s16 *point = modelFilePoint(self->file, index);

    vecSet(out, point[0], point[1], point[2]);
}

/* @implements main:02011FC4 ds modelGetPointAt
   the same point where the matrix puts it */
void modelGetPointAt(Model *self, s32 index, Mtx43 *m, Vec *out)
{
    s16 *point = modelFilePoint(self->file, index);

    vecSet(out, point[0], point[1], point[2]);
    MTX_MultVec43(out, m, out);
}

/* @implements main:02011FF0 ds modelChangeTexture
   one of its own textures takes the picture of another from a set */
void modelChangeTexture(Model *self, u32 name, TextureSet *set, s32 index)
{
    textureChangeTo(MODEL_KEY(name, self), set, index);
}

/* @implements main:02012004 ds modelAddTextures */
void modelAddTextures(Model *self, TextureSet *set)
{
    textureSetAdd(set, self);
}

/* @implements main:02012014 ds modelFinish
   draws the parts and takes the matrix off that modelBegin put on; more than 29 joints are drawn by modelBegin itself */
void modelFinish(Model *self, GXDLInfo *list)
{
    if (self->file->joints != 0) {
        if (self->file->joints <= MAX_JOINTS)
            modelDrawJoints(self, list);
    } else {
        modelDrawPlain(self, list);
    }
    G3C_PopMtx(list, 1);
}

/* @implements main:02012038 ds modelBegin
   light and matrices; those of the joints go on the stack all at once if there is room */
void modelBegin(Model *self, Mtx43 *view, Mtx43 *place, GXDLInfo *list)
{
    Mtx43 m;

    G3C_MaterialColorSpecEmi(list, 0, 0, FALSE);
    G3C_LightColor(list, 0, self->light);
    G3C_MtxMode(list, 2);
    G3C_PushMtx(list);
    if (self->joints != NULL) {
        if (self->file->joints <= MAX_JOINTS) {
            MTX_Concat43(place, view, &m);
            modelPushJoints(self, &m, list);
        } else {
            G3C_MultMtx43(list, place);
            G3C_PushMtx(list);
            modelScaleJoints(self);
            modelDrawJoints(self, list);
            G3C_PopMtx(list, 1);
        }
    } else {
        G3C_MultMtx43(list, place);
    }
}

/* @implements main:020120C4 ds modelPose
   works the joints out from the animation and begins the drawing */
void modelPose(Model *self, void *anim, Mtx43 *view, Mtx43 *place, GXDLInfo *list, s32 a)
{
    BOOL own = !self->joints;

    if (own)
        self->joints = (Mtx43 *) stackAlloc(self->file->joints * sizeof(Mtx43));
    animPlayerGetBones(anim, self->joints, a);
    modelBegin(self, view, place, list);
    if (own) {
        stackFree(self->joints);
        self->joints = NULL;
    }
}

/* @implements main:02012114 ds modelMeasure */
void modelMeasure(Model *self)
{
    s32 commands = 3;
    s32 params = 2;

    if (self->file->joints != 0)
        modelMeasureJoints(self, &commands, &params);
    else
        modelMeasurePlain(self, &commands, &params);
    self->listBytes = displayListBytes(commands, params, TRUE);
}

/* @implements main:02012148 ds modelSlideTexture
   moves the texture by a matrix of its own */
void modelSlideTexture(Model *self, GXDLInfo *list, fx32 s, fx32 t)
{
    Mtx44 m;

    MTX_Identity44_(&m);
    m.m[3][0] = s << 4;
    m.m[3][1] = t << 4;
    G3C_MtxMode(list, 3);
    G3C_LoadMtx44(list, &m);
    G3C_MtxMode(list, 2);
}

#pragma thumb off

/* @implements main:0201217C ds modelScaleJoints */
void modelScaleJoints(Model *self)
{
    ModelFile *file = self->file;
    Mtx43 *joint;
    s32 count;

    if (file->flags & 1)
        return;
    joint = self->joints;
    count = file->joints;
    while (count--) {
        mtx33Scale((Mtx33 *) joint, (Mtx33 *) joint, 0x40000);
        joint++;
    }
}

/* @implements main:020121CC ds modelDrawJoints
   the parts of a model with joints: every vertex goes with one joint. The matrices of up to 29 joints lie on the stack and
   one is picked by going up or down in it; with more, each joint's matrix is multiplied on when it is needed */
void modelDrawJoints(Model *self, GXDLInfo *list)
{
    TextureState state;
    ModelFile *file = self->file;
    ModelPart *part;
    s32 i, texture, joints, mode, sides;
    ModelJointVertex *vertices;
    s32 lastS, lastT, faces;
    BOOL onStack;
    s32 joint, colour;

    mode = -1;
    joints = file->joints;
    texture = mode - 1;
    colour = mode + 0x20000;
    joint = -joints;
    onStack = joints <= 29;
    sides = drawGetSides();
    part = modelFileParts(file);
    for (i = 0; i < file->parts; i++) {
        s32 want;
        ModelFace *face;
        ModelJointVertex *before;

        if (part->node != 0xFFFF && !modelPartIsShown(self, part->node)) {
            part++;
            continue;
        }
        want = part->flags & (PART_OTHER_LIGHT | 7);
        if (want != mode) {
            s32 alpha, number, misc, lights;

            if (want & PART_LAST)
                break;
            alpha = FX_MUL(self->alpha, 30) + 1;
            if (want & PART_CLEAR) {
                number = 9;
                misc = 0xD000;
            } else {
                number = 1;
                if (alpha != 31)
                    number = polygonNextId();
                misc = 0x9000;
            }
            lights = 1;
            if (want & PART_OTHER_LIGHT) {
                lights = 8;
                colour = 0x1FFFF;
            } else if (mode & PART_OTHER_LIGHT) {
                colour = 0x1FFFF;
            }
            if (mode != -1)
                G3C_End(list);
            G3C_PolygonAttr(list, lights, 0, sides, number, alpha, misc);
            mode = want;
            G3C_Begin(list, 0);
        }
        vertices = modelPartJointVertices(part);
        face = modelPartFaces(part);
        before = NULL;
        faces = part->faces;
        while (faces--) {
            s32 next = face->texture + 1;

            if (next != texture) {
                texture = next;
                textureGetState(self->textures[next].texture, &state);
                G3C_TexImageParam(list, state.format, 0, state.sizeS, state.sizeT, state.repeat, 0, 1, state.address);
                if (state.format != 0 && state.format != 7)
                    G3C_TexPlttBase(list, state.palette, state.format);
                G3C_Begin(list, 0);
                lastS = state.width - 1;
                lastT = state.height - 1;
            }
            for (s32 j = 0; j < 3; j++) {
                ModelJointVertex *vertex = &vertices[face->vertex[j]];
                s32 number;

                if (colour != face->colour[j]) {
                    colour = face->colour[j];
                    G3C_MaterialColorDiffAmb(list, 0, (GXRgb) colour, FALSE);
                    G3C_Normal(list, 0, 0xFFF, 0);
                }
                listTexCoord(list, face->at[j].s * lastS, face->at[j].t * lastT);
                number = vertex->joint;
                if (joint != -number) {
                    if (onStack) {
                        G3C_PopMtx(list, -(number + joint));
                    } else {
                        G3C_PopMtx(list, 1);
                        G3C_PushMtx(list);
                        G3C_MultMtx43(list, &self->joints[number]);
                    }
                    joint = -number;
                }
                if (before == NULL)
                    listVtx(list, vertex->x, vertex->y, vertex->z);
                else
                    listVtxAfter(list, vertex->x, vertex->y, vertex->z, before->x, before->y, before->z);
                before = vertex;
            }
            face++;
        }
        part++;
    }
    if (onStack && joint != -(s32) joints)              /* the cast: worked out again, not kept from above */
        G3C_PopMtx(list, -joint);
    G3C_End(list);
}

/* @implements main:02012604 ds modelMeasureJoints
   counts the commands modelDrawJoints writes, and their words */
void modelMeasureJoints(Model *self, s32 *commandsOut, s32 *paramsOut)
{
    TextureState state;
    ModelFile *file = self->file;
    ModelPart *part;
    s32 i;
    s32 mode;
    s32 joint, colour, params, commands;
    s32 texture;

    params = 0;
    commands = 0;
    commands += file->joints;
    commands += file->joints;
    params += file->joints * 12;
    joint = -file->joints;
    mode = -1;
    texture = -2;
    colour = 0x1FFFF;
    part = modelFileParts(file);
    for (i = 0; i < file->parts; i++) {
        s32 want;
        ModelFace *face;
        ModelJointVertex *vertices;
        s32 faces;

        if (part->node != 0xFFFF && !modelPartIsShown(self, part->node)) {
            part++;
            continue;
        }
        want = part->flags & 7;
        if (want != mode) {
            commands++;
            if (mode != -1)
                commands++;
            mode = want;
            commands++;
            params += 2;
        }
        vertices = modelPartJointVertices(part);
        face = modelPartFaces(part);
        faces = part->faces;
        while (faces--) {
            s32 next = face->texture + 1;

            if (next != texture) {
                texture = next;
                textureGetState(self->textures[next].texture, &state);
                if (state.format != 0 && state.format != 7) {
                    commands++;
                    params++;
                }
                commands += 2;
                params += 2;
            }
            commands += 6;
            params += 9;
            for (s32 j = 0; j < 3; j++) {
                ModelJointVertex *vertex = &vertices[face->vertex[j]];

                if (colour != face->colour[j]) {
                    colour = face->colour[j];
                    commands += 2;
                    params += 2;
                }
                if (joint != -vertex->joint) {
                    joint = -vertex->joint;
                    commands++;
                    params++;
                }
            }
            face++;
        }
        part++;
    }
    if (joint != -file->joints) {
        commands++;
        params++;
    }
    *commandsOut += commands + 1;
    *paramsOut += params;
}

#pragma thumb on

/* A display list with one command to a word. */
typedef struct { u32 *command; u32 *param; } LooseList;

/* @implements main:02012824 ds looseListPut2 */
void looseListPut2(LooseList *self, u32 command, u32 a, u32 b)
{
    *self->command = command;
    self->param[0] = a;
    self->param[1] = b;
}

/* @implements main:02012838 ds looseListNext
   goes on behind a command with so many words */
void looseListNext(LooseList *self, s32 params)
{
    self->command = self->param + params;
    self->param = self->command + 1;
}

/* @implements main:02012848 ds looseListPut1 */
void looseListPut1(LooseList *self, u32 command, u32 a)
{
    *self->command = command;
    self->param[0] = a;
}

/* @implements main:02012854 ds modelDrawPlain
   the parts of a model without joints */
void modelDrawPlain(Model *self, GXDLInfo *list)
{
    TextureState state;
    ModelPart *part;
    s32 mode, texture, colour;
    s32 lastS, lastT;
    s32 sides;

    G3C_Scale(list, 0x40000, 0x40000, 0x40000);
    mode = -1;
    texture = mode - 1;
    colour = (u32) mode >> 15;
    sides = drawGetSides();
    part = modelFileParts(self->file);
    for (s32 i = 0; i < self->file->parts; i++) {
        s32 want;
        ModelVertex *vertices;
        ModelFace *face;
        s32 alpha, lights, faces;

        if (part->node != 0xFFFF && !modelPartIsShown(self, part->node)) {
            part++;
            continue;
        }
        want = part->flags & (PART_OTHER_LIGHT | PART_NO_FOG | 7);
        if (want != mode) {
            s32 number, misc;

            if (want & PART_LAST)
                break;
            alpha = FX_MUL(self->alpha, 30) + 1;
            if (want & PART_CLEAR) {
                number = 9;
                misc = 0xD000;
            } else {
                number = 1;
                if (alpha != 31)
                    number = polygonNextId();
                misc = 0x9000;
            }
            if (part->flags & PART_NO_FOG)
                misc &= ~0x8000;
            lights = 1;
            if (want & PART_OTHER_LIGHT) {
                lights = 8;
                colour = 0x1FFFF;
            } else if (mode & PART_OTHER_LIGHT) {
                colour = 0x1FFFF;
            }
            if (mode != -1)
                G3C_End(list);
            G3C_PolygonAttr(list, lights, 0, sides, number, alpha, misc);
            mode = want;
            G3C_Begin(list, 0);
        }
        face = modelPartFaces(part);
        vertices = modelPartVertices(part);
        faces = part->faces;
        while (faces--) {
            s32 next = face->texture + 1;

            if (next != texture) {
                s32 gen;

                texture = next;
                textureGetState(self->textures[next].texture, &state);
                gen = 0;
                if (state.matrix != -1)
                    gen = 1;
                G3C_TexImageParam(list, state.format, gen, state.sizeS, state.sizeT, state.repeat, 0, 1, state.address);
                if (state.format != 0 && state.format != 7)
                    G3C_TexPlttBase(list, state.palette, state.format);
                G3C_Begin(list, 0);
                lastS = state.width - 1;
                lastT = state.height - 1;
            }
            for (s32 j = 0; j < 3; j++) {
                ModelVertex *vertex = &vertices[face->vertex[j]];

                if (colour != face->colour[j]) {
                    colour = face->colour[j];
                    G3C_MaterialColorDiffAmb(list, 0, (GXRgb) colour, FALSE);
                    G3C_Normal(list, 0, 0xFFF, 0);
                }
                listTexCoord(list, face->at[j].s * lastS, face->at[j].t * lastT);
                listVtx16(list, vertex->x, vertex->y, vertex->z);
            }
            face++;
        }
        part++;
    }
    G3C_End(list);
}

/* @implements main:02012AB0 ds modelMeasurePlain
   counts the commands modelDrawPlain writes, and their words */
void modelMeasurePlain(Model *self, s32 *commandsOut, s32 *paramsOut)
{
    TextureState state;
    ModelPart *part;
    s32 mode, texture, colour;
    s32 params, commands;

    params = 0;
    commands = 0;
    commands += 2;
    params += 15;
    mode = -1;
    texture = -2;
    colour = 0x1FFFF;
    part = modelFileParts(self->file);
    for (s32 i = 0; i < self->file->parts; i++) {
        s32 want;
        ModelFace *face;
        s32 faces;

        if (part->node != 0xFFFF && !modelPartIsShown(self, part->node)) {
            part++;
            continue;
        }
        want = part->flags & 7;
        if (want != mode) {
            commands++;
            if (mode != -1)
                commands++;
            mode = want;
            commands++;
            params += 2;
        }
        face = modelPartFaces(part);
        modelPartVertices(part);
        faces = part->faces;
        while (faces--) {
            s32 next = face->texture + 1;

            if (next != texture) {
                texture = next;
                textureGetState(self->textures[next].texture, &state);
                if (state.format != 0 && state.format != 7) {
                    commands++;
                    params++;
                }
                commands += 2;
                params += 2;
            }
            for (s32 j = 0; j < 3; j++) {
                if (colour != face->colour[j]) {
                    colour = face->colour[j];
                    commands += 2;
                    params += 2;
                }
            }
            commands += 6;
            params += 9;
            face++;
        }
        part++;
    }
    *commandsOut += commands + 1;
    *paramsOut += params;
}

/* @implements main:02012BD0 ds modelFileParts */
ModelPart *modelFileParts(ModelFile *self)
{
    return (ModelPart *) ((u8 *) self + self->partsAt);
}

/* @implements main:02012BD8 ds modelPartFaces */
ModelFace *modelPartFaces(ModelPart *self)
{
    return (ModelFace *) ((u8 *) self + self->facesAt);
}

/* @implements main:02012BE0 ds modelPartJointVertices */
ModelJointVertex *modelPartJointVertices(ModelPart *self)
{
    return (ModelJointVertex *) ((u8 *) self + self->verticesAt);
}

/* @implements main:02012BE8 ds modelPartVertices */
ModelVertex *modelPartVertices(ModelPart *self)
{
    return (ModelVertex *) ((u8 *) self + self->verticesAt);
}

/* @implements main:02012BF0 ds modelFileTextureSet */
TextureSet *modelFileTextureSet(ModelFile *self)
{
    return (TextureSet *) ((u8 *) self + self->textureSetAt);
}

/* @implements main:02012BF8 ds modelFileTextureNames */
u32 *modelFileTextureNames(ModelFile *self)
{
    return (u32 *) ((u8 *) self + self->textureNamesAt);
}

/* @implements main:02012C00 ds modelFilePoint */
s16 *modelFilePoint(ModelFile *self, s32 index)
{
    return (s16 *) ((u8 *) self + self->pointsAt + index * 6);
}

typedef struct { u32 name; s32 setAt; } ModelFileFlip;

/* @implements main:02012C0C ds modelFileFlip
   the name is always that of the first flip book: the game's mistake */
void modelFileFlip(ModelFile *self, s32 index, TextureSet **set, u32 *name)
{
    ModelFileFlip *flips = (ModelFileFlip *) ((u8 *) self + self->flipsAt);

    if (set != NULL)
        *set = (TextureSet *) ((u8 *) flips + flips[index].setAt);
    if (name != NULL)
        *name = flips->name;
}

}
