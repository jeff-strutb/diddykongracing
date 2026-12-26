/* waterPatch.cpp: a patch of water that rises and falls.
   The heights of a grid come from the wave texture's source and are flattened with the distance from the eye. The grid
   is then cut into strips along the axis that is seen best, points on a straight line are left out, strips that are
   flat altogether are joined, and what is left is drawn as triangle strips. */
#include "ds.h"

extern "C" {
#include "nitro.h"

#define PATCH_POINTS 35
#define PATCH_STEP 0x1333                       /* 1.2: from one point of the grid to the next */
#define PATCH_FLAT (-1)

/* a point of a strip: where along it, and how high */
typedef struct { s16 at, height; } PatchPoint;
typedef struct {
    u8 count;
    u8 line;                                    /* the row or column of the grid it runs along */
    s16 next;                                   /* the next strip that counts, -1 at the end */
    PatchPoint point[PATCH_POINTS];
} PatchStrip;                                   /* 144 bytes */

typedef struct { u8 pad00[0x30]; fx32 height; } PatchShape;

typedef struct {
    s16 width, depth;                           /* points of the grid */
    void *picture;
    PatchShape *shape;
    u8 pad0C[4];
    Vec pos;
} WaterPatch;

typedef struct { s32 format, sizeS, sizeT, repeat, width, height; u32 address, palette; s32 matrix; } PatchTexture;

/* the object that owns the patches */
typedef struct {
    const void *vt;
    u8 pad04[0x20];
    s16 list;                                   /* 24: the cached display list, -1 none */
    u8 pad26[2];
    s16 number;                                 /* 28 */
    u8 pad2A[2];
    void **file;                                /* 2C */
} WaterModel;

extern s32 trackDrawGetListSize(void **file, s32 number);
extern void trackDrawMakeList(void **file, s32 number, GXDLInfo *l);
extern void listVtx16(GXDLInfo *l, s16 x, s16 y, s16 z);
extern void listVtxXY(GXDLInfo *l, s16 x, s16 y);
extern void listVtxXZ(GXDLInfo *l, s16 x, s16 z);
extern void listTexCoord(GXDLInfo *l, fx32 s, fx32 t);
extern void keptListBegin(s32 size, s16 *id, GXDLInfo *l);
extern void keptListDraw(s32 id);
extern void keptListEnd(s32 id, GXDLInfo *l);
extern s32 divideS32(s32 a, s32 b);
extern void wavesCopyHeights(void *picture, s16 *heights, s32 width, s32 depth, s32 x, s32 z);
extern void wavesGetTexture(void *picture, PatchTexture *out);
extern void *stackAlloc(s32 size);
extern void stackFree(void *p);
extern void G3C_VtxYZ(GXDLInfo *l, s16 y, s16 z);
extern void G3C_Translate(GXDLInfo *l, fx32 x, fx32 y, fx32 z);

/* @implements itcm:01FFA2D0 ds waterModelDraw */
void waterModelDraw(WaterModel *self) {
    GXDLInfo l;
    if (self->list == -1) {
        keptListBegin(trackDrawGetListSize(self->file, self->number), &self->list, &l);
        trackDrawMakeList(self->file, self->number, &l);
        keptListEnd(self->list, &l);
    }
    keptListDraw(self->list);
}

/* @implements itcm:01FFA318 ds waterModelGetNone */
s32 waterModelGetNone(WaterModel *self) {
    return 0;
}

/* @implements itcm:01FFA31C ds waterModelGetPart */
BOOL waterModelGetPart(WaterModel *self, void *x, s16 **out) {
    *out = &self->number;
    return TRUE;
}

#pragma thumb off

/* @implements itcm:01FFA324 ds patchFadeHeights
   full height within 3 units of the eye, none from 7 on */
void patchFadeHeights(Vec *eye, s16 *height, u32 width, u32 depth) {
    fx32 z = -eye->z;
    while (depth--) {
        fx32 x;
        fx32 zz;
        u32 i;
        zz = FX_MUL(z, z);
        x = -eye->x;
        for (i = 0; i < width; i++) {
            fx32 away = zz + FX_MUL(x, x);
            if (away > 0x9000) {
                fx32 scale = 0;
                if (away < 0x31000) {
                    scale = FX_ONE - FX_MUL(away, 42);
                    if (scale < 0)
                        scale = 0;
                }
                *height = FX_MUL(*height, scale);
            }
            height++;
            x += PATCH_STEP;
        }
        z += PATCH_STEP;
    }
}

/* @implements itcm:01FFA424 ds patchCutColumns
   a strip for every column; a point is left out where the line through it is flat in this column and the next */
void patchCutColumns(s16 *height, s32 width, s32 depth, PatchStrip *out) {
    s32 x, z;
    for (x = 0; x < width; x++) {
        out->count = 0;
        out->line = x;
        for (z = 0; z < depth; z++) {
            s16 *p = &height[x + z * width];
            if (z != 0 && z != depth - 1 && p[0] == p[-width] && p[0] == p[width]
                && (x == width - 1 || (p[1] == p[1 - width] && p[1] == p[1 + width])))
                continue;
            out->point[out->count].at = z;
            out->point[out->count].height = *p;
            out->count++;
        }
        out++;
    }
}

/* @implements itcm:01FFA53C ds patchCutRows
   the same with a strip for every row */
void patchCutRows(s16 *height, s32 width, s32 depth, PatchStrip *out) {
    s32 z, x;
    for (z = 0; z < depth; z++) {
        out->count = 0;
        out->line = z;
        for (x = 0; x < width; x++) {
            s16 *p = &height[x + z * width];
            if (x != 0 && x != width - 1 && p[0] == p[-1] && p[0] == p[1]
                && (z == depth - 1 || (p[width] == p[width - 1] && p[width] == p[width + 1])))
                continue;
            out->point[out->count].at = x;
            out->point[out->count].height = *p;
            out->count++;
        }
        out++;
    }
}

#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define ABS(a) ((a) < 0 ? -(a) : (a))

static inline fx32 patchFar(fx32 a, fx32 b) {
    return a > b ? a : b;
}

/* @implements itcm:01FFA63C ds patchChooseCut
   0: too far away, one flat square; 1: rows; 2: columns */
s32 patchChooseCut(WaterPatch *self, Vec *eye) {
    Vec min, max;
    fx32 outX, outZ, x, x2, z, z2;
    min.x = FX_MUL(self->pos.x, 0x40000);
    min.z = FX_MUL(self->pos.z, 0x40000);
    max.x = min.x + self->width * PATCH_STEP;
    max.z = min.z + self->depth * PATCH_STEP;
    outX = patchFar(patchFar(min.x - eye->x, 0), patchFar(eye->x - max.x, 0));
    outZ = patchFar(patchFar(min.z - eye->z, 0), patchFar(eye->z - max.z, 0));
    if (MAX(outX, outZ) > 0x7000)
        return 0;
    x2 = ABS(eye->x - max.x);
    x = ABS(min.x - eye->x);
    x = MAX(x, x2);
    z2 = ABS(eye->z - max.z);
    z = ABS(min.z - eye->z);
    z = MAX(z, z2);
    return x > z ? 2 : 1;
}

#define GRAY(x) ((x) | ((x) << 10 | (x) << 5))

/* how light a point is by its height: seven steps to both sides of 24 */
static inline u16 patchLight(s32 height) {
    s32 c = FX_MUL(height << 2, 7);
    if (c < -7)
        c = -7;
    if (c > 7)
        c = 7;
    c += 24;
    return GRAY(c);
}

/* @implements itcm:01FFA748 ds patchDraw */
void patchDraw(WaterPatch *self, Vec *eye, void **file, s32 number, GXDLInfo *l) {
    PatchTexture texture;
    Vec toEye;
    s16 *height;
    PatchStrip *strip, *last, *s;
    BOOL shaded;
    s32 cut, count, i;
    if (!self->picture)
        return;
    G3C_PushMtx(l);
    G3C_Scale(l, 0x40000, self->shape->height, 0x40000);
    G3C_Translate(l, self->pos.x, self->pos.y, self->pos.z);
    G3C_Scale(l, 0x4D000, 0x1000, 0x4D000);
    wavesGetTexture(self->picture, &texture);
    G3C_TexImageParam(l, texture.format, 0, texture.sizeS, texture.sizeT, texture.repeat, 0, 1, texture.address);
    shaded = texture.format == 6 || texture.format == 1;
    if (texture.format != 0 && texture.format != 7)
        G3C_TexPlttBase(l, texture.palette, *(const s32 *) &texture);   /* the format once more, from the start of it */
    G3C_PolygonAttr(l, 0, 0, 3, 11, 31, 0x9000);
    cut = patchChooseCut(self, eye);
    if (cut == 0) {
        s32 width = self->width - 1;
        s32 depth = self->depth - 1;
        G3C_Begin(l, 1);
        G3C_Color(l, shaded ? 0x6318 : 0x7FFF);
        listTexCoord(l, 0, 0);
        listVtx16(l, 0, 0, 0);
        listTexCoord(l, 0, depth << 16);
        listVtxXZ(l, 0, depth);
        listTexCoord(l, width << 16, depth << 16);
        listVtxXZ(l, width, depth);
        listTexCoord(l, width << 16, 0);
        listVtxXZ(l, width, 0);
        G3C_End(l);
        G3C_PopMtx(l, 1);
        return;
    }
    height = (s16 *) stackAlloc(self->width * self->depth * sizeof(s16));
    wavesCopyHeights(self->picture, height, self->width, self->depth, divideS32(self->pos.x, 77) + 0x10000,
                  divideS32(self->pos.z, 77) + 0x10000);
    toEye.x = eye->x - FX_MUL(self->pos.x, 0x40000);
    toEye.z = eye->z - FX_MUL(self->pos.z, 0x40000);
    patchFadeHeights(&toEye, height, self->width, self->depth);
    count = cut == 2 ? self->width : self->depth;
    strip = (PatchStrip *) stackAlloc(count * sizeof(PatchStrip));
    if (cut == 2)
        patchCutColumns(height, self->width, self->depth, strip);
    else
        patchCutRows(height, self->width, self->depth, strip);
    for (i = 1; i < count; i++)
        strip[i - 1].next = i;
    strip[i - 1].next = -1;
    last = strip;
    s = &strip[last->next];
    while (s && s->next != -1) {
        if (s->count == 2 && strip[s->next].count == 2 && last->count == 2) {
            last->next = s->next;
            s = last;
        }
        last = s;
        s = &strip[s->next];
    }
    if (!shaded)
        G3C_Color(l, 0x7FFF);
    if (cut == 1) {
        s = strip;
        while (s && s->next != -1) {
            PatchStrip *next, *more, *less;
            s32 k, h1, h2, line1, line2;
            G3C_Begin(l, 2);
            next = &strip[s->next];
            if (s->count > next->count) {
                more = s;
                less = next;
            } else {
                more = next;
                less = s;
            }
            k = 0;
            line1 = s->line;
            line2 = next->line;
            for (i = 0; i < more->count; i++) {
                s32 at = more->point[i].at;
                while (k < less->count - 1 && less->point[k + 1].at <= at)
                    k++;
                if (more == s) {
                    h1 = s->point[i].height;
                    h2 = next->point[k].height;
                } else {
                    h1 = s->point[k].height;
                    h2 = next->point[i].height;
                }
                if (shaded)
                    G3C_Color(l, patchLight(h1));
                listTexCoord(l, at << 16, line1 << 16);
                listVtx16(l, at, h1, line1);
                if (shaded)
                    G3C_Color(l, patchLight(h2));
                listTexCoord(l, at << 16, line2 << 16);
                G3C_VtxYZ(l, h2, line2);
            }
            s = next;
            G3C_End(l);
        }
    } else {
        s = strip;
        while (s && s->next != -1) {
            PatchStrip *next, *more, *less;
            s32 k, h1, h2, line1, line2;
            G3C_Begin(l, 2);
            next = &strip[s->next];
            if (s->count > next->count) {
                more = s;
                less = next;
            } else {
                more = next;
                less = s;
            }
            k = 0;
            line1 = s->line;
            line2 = next->line;
            for (i = 0; i < more->count; i++) {
                s32 at = more->point[i].at;
                while (k < less->count - 1 && less->point[k + 1].at <= at)
                    k++;
                if (more == s) {
                    h1 = s->point[i].height;
                    h2 = next->point[k].height;
                } else {
                    h1 = s->point[k].height;
                    h2 = next->point[i].height;
                }
                if (shaded)
                    G3C_Color(l, patchLight(h2));
                listTexCoord(l, line2 << 16, at << 16);
                listVtx16(l, line2, h2, at);
                if (shaded)
                    G3C_Color(l, patchLight(h1));
                listTexCoord(l, line1 << 16, at << 16);
                listVtxXY(l, line1, h1);
            }
            s = next;
            G3C_End(l);
        }
    }
    G3C_PopMtx(l, 1);
    stackFree(strip);
    stackFree(height);
}

#pragma thumb on

}
