/* grass.cpp: a field of blades that sway. The blades are strewn over a rectangle when the level begins, each standing on
   the ground; drawing goes into one display list. */
#include "ds.h"
#include "nitro.h"

extern "C" {
#include "hubthings.h"

typedef struct {
    Vec16 corner[4];                            /* 00: below left, above left, above right, below right */
    s16 sine, cosine;                           /* 18: of the way it stands */
} GrassBlade;                                   /* 1C bytes */

struct GrassField : DrawnThing {
    fx32 width, depth;                          /* 78 */
    s32 angle;                                  /* 80: all blades stand about this way */
    s32 phase;                                  /* 84: of the wind */
    s32 count;                                  /* 88 */
    GrassBlade *blades;                         /* 8C */
    void *texture;                              /* 90 */
};

extern u8 vtGrass[], vtGrassPart[];

#define BLADE_HEIGHT 0x666

/* @draft ov1:020F10E8 ds grassStart */
void grassStart(GrassField *self)
{
    PlaceRecord *record = self->record;
    self->width = record->own.grass.width;
    self->depth = record->own.grass.depth;
    self->angle = record->own.grass.angle << 12;
    s32 spread = record->own.grass.spread << 12;
    self->count = FX_MulFunc(FX_MulFunc(self->width, self->depth), 0x2000) >> 12;
    self->blades = (GrassBlade *) arrayNew(self->count * sizeof(GrassBlade));
    for (s32 i = 0; i < self->count; i++) {
        Vec right, left;
        fx32 sine;
        s32 turn = randomBelow(spread);
        s32 angle = self->angle;
        fx32 x = randomBetween(&gRandom, -(self->width >> 1), self->width >> 1);
        fx32 z = randomBetween(&gRandom, -(self->depth >> 1), self->depth >> 1);
        fx32 cosine = fxSinCos(angle + turn, &sine);
        self->blades[i].sine = sine;
        self->blades[i].cosine = cosine;
        left.x = self->pos.x + x + FX_MulFunc(cosine, 0x800);
        left.z = self->pos.z + z + FX_MulFunc(sine, 0x800);
        right.x = self->pos.x + x - FX_MulFunc(cosine, 0x800);
        right.z = self->pos.z + z - FX_MulFunc(sine, 0x800);
        left.y = self->pos.y + 0x3000;
        areaTreeFindGround(gGround->ground, &left, &left, 0, 0, NULL);
        right.y = self->pos.y + 0x3000;
        areaTreeFindGround(gGround->ground, &right, &right, 0, 0, NULL);
        VEC_Subtract(&left, &self->pos, &left);
        VEC_Subtract(&right, &self->pos, &right);
        vecToFx16(&left, &self->blades[i].corner[0]);
        vecToFx16(&right, &self->blades[i].corner[3]);
        self->blades[i].corner[1] = self->blades[i].corner[0];
        self->blades[i].corner[1].y += BLADE_HEIGHT;
        self->blades[i].corner[2] = self->blades[i].corner[3];
        self->blades[i].corner[2].y += BLADE_HEIGHT;
    }
    textureSetAdd(assetGet(0x10CC), 0);
    self->texture = textureUse(0x57256359, 0);
    solidObjectSetBox(self, &self->pos, self->width, 0xA000, self->depth);
}

/* @implements ov1:020F1348 ds grassDestroy */
GrassField *grassDestroy(GrassField *self)
{
    *(void **) self = vtGrass;
    self->vtDrawn = vtGrassPart;
    arrayFree(self->blades);
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov1:020F1370 ds grassDelete */
GrassField *grassDelete(GrassField *self)
{
    *(void **) self = vtGrass;
    self->vtDrawn = vtGrassPart;
    arrayFree(self->blades);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020F13A0 ds grassUpdate
   near the camera the upper corners go to and fro along the blade */
void grassUpdate(GrassField *self)
{
    if (vecDistanceSquared(&gCameras->eye, &self->pos) < 0x51000) {
        fx32 sway = FX_MulFunc(fxSin(self->phase), 0x8F);
        for (s32 i = 0; i < self->count; i++) {
            Vec16 *corner = self->blades[i].corner;
            fx32 x = FX_MulFunc(self->blades[i].cosine, sway);
            fx32 z = FX_MulFunc(self->blades[i].sine, sway);
            Vec16 up;
            up.x = x;
            up.y = BLADE_HEIGHT;
            up.z = z;
            VEC_Fx16Add(&corner[0], &up, &corner[1]);
            VEC_Fx16Add(&corner[3], &up, &corner[2]);
        }
        self->phase += 0x8000;
    }
}

/* @implements ov1:020F1450 ds grassDraw
   far off only half of the blades, then a quarter, then none */
void grassDraw(GrassField *self, Vec *eye)
{
    s32 count = self->count;
    fx32 distance = vecDistanceSquared(eye, &self->pos);
    if (distance >= 0x64000) {
        count >>= 1;
        if (distance >= 0xC4000) {
            if (distance >= 0x271000)
                return;
            count >>= 1;
        }
    }
    GXDLInfo info;
    TextureInfo texture;
    textureGetState(self->texture, &texture);
    drawListBegin(&info);
    G3C_PolygonAttr(&info, 0, 0, 3, 1, 31, 0x9000);
    G3C_TexImageParam(&info, texture.format, 0, texture.s, texture.t, texture.repeat, 0, 1, texture.address);
    G3C_TexPlttBase(&info, texture.palette, texture.format);
    G3C_MtxMode(&info, 1);
    G3C_PushMtx(&info);
    G3C_Translate(&info, self->pos.x, self->pos.y, self->pos.z);
    G3C_Begin(&info, 1);
    G3C_Color(&info, 0x7FFF);
    fx32 right = texture.width << 12;
    fx32 below = texture.height << 12;
    for (s32 i = 0; i < count; i++) {
        GrassBlade *blade = &self->blades[i];
        listTexCoord(&info, 0, below);
        listVtx16(&info, blade->corner[0].x, blade->corner[0].y, blade->corner[0].z);
        listTexCoord(&info, 0, 0);
        listVtx16(&info, blade->corner[1].x, blade->corner[1].y, blade->corner[1].z);
        listTexCoord(&info, right, 0);
        listVtx16(&info, blade->corner[2].x, blade->corner[2].y, blade->corner[2].z);
        listTexCoord(&info, right, below);
        listVtx16(&info, blade->corner[3].x, blade->corner[3].y, blade->corner[3].z);
    }
    G3C_End(&info);
    G3C_PopMtx(&info, 1);
    drawListEnd(&info);
}

/* @implements ov1:020F15CC ds grassDrawFromDrawn
   the same, called through the second table: self comes in as &self->vtDrawn */
asm void grassDrawFromDrawn(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =grassDraw
    push {r2}
    mov r2, r12
    pop {pc}
}
}
