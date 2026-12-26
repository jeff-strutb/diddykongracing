/* shadow.cpp: a shadow is a texture laid over the triangles of the track below a thing. The ground is searched for, the
   triangles near it are collected and drawn once more, each corner's place in the texture found by a matrix that goes
   from the track to the texture. The higher the thing, the smaller its shadow. */
#include "ds.h"
#include "nitro.h"
#include "texture.h"

extern "C" {
#include "surface.h"

#define SHADOW_ALPHA 30
#define SHADOW_POLYGON 10
#define SHADOW_LIFT 0x333                       /* the search begins so far above the place; a shadow shrinks by as much a unit */
#define NO_GROUND 0x7FFFFFFF

typedef struct { SurfaceTest wanted; s16 max, count; s64 nearest; SurfaceHit hit[10]; } SurfaceHits10;

/* how the shadow lies; of a thing's three angles the second */
typedef struct { fx32 pitch, heading; } ShadowTurn;

extern u8 gMirrored;

void listVtx16(GXDLInfo *list, fx16 x, fx16 y, fx16 z);
void listTexCoord(GXDLInfo *list, fx32 s, fx32 t);
fx32 fxSinCos(fx32 angle, fx32 *sin);
void vecScale(fx32 s, const Vec *v, Vec *out);
void mtx33Scale(const Mtx33 *m, Mtx33 *out, fx32 s);
void mtx43MoveWithin(const Mtx43 *m, Mtx43 *out, const Vec *pos);
BOOL surfaceTestShadow(u32 flags);
void surfaceHitsInit(SurfaceHits *self, s32 max, SurfaceTest wanted);
BOOL areaTreeFindGround(AreaTree *self, const Vec *at, Vec *on, Vec *normal, u32 *flags, SurfaceHits *hits);
s32 areaTreeCollectNear(AreaTree *self, const Vec *at, fx32 radius, SurfaceHits *hits, u8 rough);

void shadowDrawTriangles(AreaTree *tree, const SurfaceHit *hits, s32 count, fx32 size, const Vec *at, const Mtx33 *turn,
                         const TextureState *texture, GXDLInfo *list);

#pragma thumb off

/* @implements itcm:01FFD794 ds shadowDrawOn
   on triangles already found; turn may be NULL */
void shadowDrawOn(AreaTree *tree, const SurfaceHit *hits, s32 count, fx32 size, const Vec *at, const ShadowTurn *turn,
                  const TextureState *texture, GXDLInfo *list) {
    Mtx33 m;
    fx32 sin, cos;

    cos = fxSinCos(turn ? turn->heading : 0, &sin);
    MTX_RotZ33_(&m, sin, cos);
    m.m[2][0] = m.m[1][0];
    m.m[2][1] = m.m[1][1];
    m.m[2][2] = m.m[1][2];
    m.m[1][0] = 0;
    m.m[1][1] = 0;
    m.m[1][2] = 0;
    shadowDrawTriangles(tree, hits, count, size, at, &m, texture, list);
}

/* @implements itcm:01FFD838 ds shadowListSize
   the bytes of the display list of a shadow on so many triangles */
s32 shadowListSize(s32 triangles) {
    s32 words = 26;                             /* for each triangle */
    words *= triangles;
    return (words + 15) * 4;
}

/* @implements itcm:01FFD84C ds shadowDrawTriangles */
void shadowDrawTriangles(AreaTree *tree, const SurfaceHit *hits, s32 count, fx32 size, const Vec *at, const Mtx33 *turn,
                         const TextureState *texture, GXDLInfo *list) {
    Mtx43 scaled;
    Mtx43 toTexture;
    Vec offset;
    Vec place;
    Vec corner;
    const Triangle *triangle;
    const Vec16 *corners;
    Area *area;
    fx32 half;

    if (count == 0)
        return;
    FX_DivAsync(texture->width << 12, FX_MUL(size, 64));
    vecScale(64, at, &place);
    G3C_MtxMode(list, 2);
    G3C_TexImageParam(list, texture->format, 0, texture->sizeS, texture->sizeT, 0, 0, 1, texture->address);
    if (texture->format != 0 && texture->format != 7)
        G3C_TexPlttBase(list, texture->palette, texture->format);
    G3C_PolygonAttr(list, 0, 0, gMirrored ? 1 : 2, SHADOW_POLYGON, SHADOW_ALPHA, 0xD000);
    G3C_Begin(list, 0);
    G3C_Color(list, 0x7FFF);
    mtx33Scale(turn, (Mtx33 *) &scaled, FX_GetDivResult());
    half = (texture->width >> 1) << 12;
    scaled.m[3][0] = half;
    scaled.m[3][1] = half;
    scaled.m[3][2] = 0;
    corners = NULL;
    area = NULL;
    while (count--) {
        triangle = hits->triangle;
        if (area != hits->area) {
            fx32 x, y, z;
            if (area)
                G3C_PopMtx(list, 1);
            area = hits->area;
            x = area->drawOrigin.x;
            y = area->drawOrigin.y;
            z = area->drawOrigin.z;
            offset.x = -(place.x - x);
            offset.y = -(place.y - y);
            offset.z = -(place.z - z);
            G3C_PushMtx(list);
            G3C_Scale(list, 64 * FX_ONE, 64 * FX_ONE, 64 * FX_ONE);
            G3C_Translate(list, x, y, z);
            mtx43MoveWithin(&scaled, &toTexture, &offset);
            corners = (const Vec16 *) ((u8 *) area + area->corners);
        }
        const Vec16 *c;
        for (s32 shift = 0; shift < 30; shift += 10) {
            c = &corners[triangle->corners >> shift & 0x3FF];
            corner.x = c->x;
            corner.y = c->y;
            corner.z = c->z;
            MTX_MultVec43(&corner, &toTexture, &corner);
            listTexCoord(list, corner.x, corner.y);
            listVtx16(list, c->x, c->y, c->z);
        }
        hits++;
    }
    G3C_PopMtx(list, 1);
    G3C_End(list);
}

/* @implements itcm:01FFDB14 ds shadowDraw
   finds the ground under a place and draws the shadow there. hits and groundHits may be NULL; height gets how far the
   ground lies below the place, negative, and may be NULL */
void shadowDraw(AreaTree *tree, SurfaceHits *hits, const ShadowTurn *turn, const Vec *at, fx32 size,
                const TextureState *texture, GXDLInfo *list, SurfaceHits *groundHits, fx32 *height) {
    SurfaceHits10 own;
    Vec on;
    BOOL found;
    fx32 above, shrunk;

    if (hits == NULL) {
        own.max = 10;
        hits = (SurfaceHits *) &own;
    }
    on = *at;
    on.y += SHADOW_LIFT;
    found = areaTreeFindGround(tree, &on, &on, NULL, NULL, groundHits);
    above = on.y - at->y;
    if (height) {
        if (found)
            *height = at->y - on.y;
        else
            *height = NO_GROUND;
    }
    if (above <= 0)
        above = 0;
    shrunk = FX_MUL(size, FX_ONE - FX_MUL(above, SHADOW_LIFT));
    if (shrunk <= 0)
        return;
    surfaceHitsInit(hits, hits->max, surfaceTestShadow);
    areaTreeCollectNear(tree, &on, shrunk * 0x400 >> 12, hits, TRUE);
    shadowDrawOn(tree, hits->hit, hits->count, shrunk, &on, turn, texture, list);
}

#pragma thumb on

}
