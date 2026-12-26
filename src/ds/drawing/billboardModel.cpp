/* billboardModel.cpp: a flat picture out of a model file: of the model only the size and the first texture are used. */
#include "ds.h"
#include "nitro.h"
#include "model.h"

extern "C" {

typedef struct {
    ModelFile *file;                            /* 00 */
    s32 f04;
    Texture *texture;                           /* 08 */
    fx32 width, height;                         /* 0C, 10 */
    u32 flags;                                  /* 14: how billboardDraw draws it */
} Billboard;

typedef struct { u8 pad00[0xC]; Mtx43 matrix; } BillboardView;

extern void billboardDraw(const Mtx43 *view, GXDLInfo *list, const Vec *pos, fx32 width, fx32 height, u32 flags,
                          const TextureState *texture);
extern void billboardDrawTurned(const Mtx43 *view, GXDLInfo *list, const Vec *pos, fx32 width, fx32 height, fx32 sin, fx32 cos,
                          u32 flags, const TextureState *texture);

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

/* @implements main:02011194 ds billboardLoad
   a model that lies on the ground is measured along x and z, one that stands along x and y */
void billboardLoad(Billboard *self, ModelFile *file, u32 flags) {
    ModelPart *part = modelFileParts(file);
    ModelVertex *vertex = modelPartVertices(part);
    s32 left = FX32_MAX, right = FX32_MIN;
    s32 bottom = FX32_MAX, top = FX32_MIN;
    s32 count = part->vertices;
    if (vertex->z != 0) {
        while (count--) {
            left = MIN(left, vertex->x);
            right = MAX(right, vertex->x);
            bottom = MIN(bottom, vertex->z);
            top = MAX(top, vertex->z);
            vertex++;
        }
    } else {
        while (count--) {
            left = MIN(left, vertex->x);
            right = MAX(right, vertex->x);
            bottom = MIN(bottom, vertex->y);
            top = MAX(top, vertex->y);
            vertex++;
        }
    }
    self->file = file;
    self->width = (right - left) << 6;
    self->height = (top - bottom) << 6;
    self->flags = flags;
    TextureSet *own = modelFileTextureSet(file);
    if (own)
        textureSetAdd(own, NULL);
    for (s32 i = 0; i < file->flips; i++) {
        TextureSet *set;
        u32 name;
        modelFileFlip(file, i, &set, &name);
        textureSetAdd(set, NULL);
        textureChangeTo(name, set, 0);
    }
    self->texture = textureUse(*modelFileTextureNames(file));
}

/* @implements main:02011294 ds billboardDrawAt */
void billboardDrawAt(Billboard *self, BillboardView *view, GXDLInfo *list, const Vec *pos) {
    TextureState state;
    textureGetState(self->texture, &state);
    billboardDraw(&view->matrix, list, pos, self->width, self->height, self->flags, &state);
}

/* @implements main:020112C8 ds billboardDrawTurnedAt */
void billboardDrawTurnedAt(Billboard *self, BillboardView *view, GXDLInfo *list, const Vec *pos, fx32 sin, fx32 cos) {
    TextureState state;
    textureGetState(self->texture, &state);
    billboardDrawTurned(&view->matrix, list, pos, self->width, self->height, sin, cos, self->flags, &state);
}

}
