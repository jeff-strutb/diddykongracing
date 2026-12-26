/* billboard.cpp: flat pictures that always face the viewer, alone or many at once as particles are. The place is brought
   into the view first and the picture drawn there with the axes of the screen. */
#include "ds.h"
#include "nitro.h"
#include "texture.h"

extern "C" {

#define BILLBOARD_FLIP 0x3                      /* 1 and 2: the picture turned over along s and t */
#define BILLBOARD_UPRIGHT 0x4                   /* leans as the world's up does; in the groups: places are Vec, not Vec16 */
#define BILLBOARD_HIGH 0x10                     /* stands on its place */
#define BILLBOARD_LOW 0x20                      /* hangs from its place */
#define BILLBOARD_CLEAR 0x40                    /* uses the alpha set by billboardSetAlpha */
#define GROUP_CLEAR 0x2                         /* half to be seen through */
#define GROUP_VECS 0x4
#define FOG_AND_DEPTH 0x9800
#define FOG 0x9000

extern u8 gBillboardAlpha;                      /* 31 solid */
extern u16 gBillboardColour;
extern u8 gMirrored;

void listVtx16(GXDLInfo *list, fx16 x, fx16 y, fx16 z);
void listVtxXY(GXDLInfo *list, fx16 x, fx16 y);
void listTexCoord(GXDLInfo *list, fx32 s, fx32 t);
s32 polygonNextId(void);
void vecFlattenDepth(const Vec *v, Vec *out);
void mtx33Mul(const Mtx33 *a, const Mtx33 *b, Mtx33 *ab);
void mtx43SetRow(Mtx43 *m, const Vec *axis, s32 row);
void mtx43MoveWithin(const Mtx43 *m, Mtx43 *out, const Vec *pos);         /* m with pos in it */

void billboardDrawTurned(const Mtx43 *view, GXDLInfo *list, const Vec *pos, fx32 width, fx32 height, fx32 sin, fx32 cos,
                         u32 flags, const TextureState *texture);

#pragma thumb off

/* @implements itcm:01FFCE50 ds billboardSetAlpha */
void billboardSetAlpha(u8 alpha) {
    gBillboardAlpha = alpha;
}

/* @implements itcm:01FFCE60 ds billboardSetColour */
void billboardSetColour(u16 colour) {
    gBillboardColour = colour;
}

/* @implements itcm:01FFCE70 ds billboardDraw */
void billboardDraw(const Mtx43 *view, GXDLInfo *list, const Vec *pos, fx32 width, fx32 height, u32 flags,
                   const TextureState *texture) {
    billboardDrawTurned(view, list, pos, width, height, 0, FX_ONE, flags, texture);
}

/* @implements itcm:01FFCEAC ds billboardDrawTurned
   with the sine and cosine of the angle it is turned by */
void billboardDrawTurned(const Mtx43 *view, GXDLInfo *list, const Vec *pos, fx32 width, fx32 height, fx32 sin, fx32 cos,
                         u32 flags, const TextureState *texture) {
    Vec side;
    Mtx43 m;
    Mtx33 turn;
    s32 alpha, flip;
    fx32 s, t, top, bottom, s2, t2;

    mtx43MoveWithin(view, &m, pos);
    side.x = FX_ONE;
    side.y = 0;
    side.z = 0;
    mtx43SetRow(&m, &side, 0);
    if (flags & BILLBOARD_UPRIGHT)
        vecFlattenDepth((const Vec *) view->m[1], (Vec *) m.m[1]);
    if (!(sin == 0 && cos == FX_ONE)) {
        MTX_RotZ33_(&turn, sin, cos);
        mtx33Mul((Mtx33 *) &m, &turn, (Mtx33 *) &m);
    }
    alpha = 31;
    if (flags & BILLBOARD_CLEAR)
        alpha = gBillboardAlpha;
    G3C_PolygonAttr(list, 0, 0, gMirrored ? 1 : 2, alpha == 31 ? 1 : polygonNextId(), alpha, FOG_AND_DEPTH);
    flip = 0;
    switch (flags & BILLBOARD_FLIP) {
    case 1:
        flip = 1;
        break;
    case 2:
        flip = 2;
        break;
    case 3:
        flip = 3;
        break;
    }
    G3C_TexImageParam(list, texture->format, 0, texture->sizeS, texture->sizeT, 3, flip, 1, texture->address);
    if (texture->format != 0 && texture->format != 7)
        G3C_TexPlttBase(list, texture->palette, texture->format);
    G3C_MtxMode(list, 1);
    G3C_PushMtx(list);
    G3C_LoadMtx43(list, &m);
    G3C_Scale(list, width, height, FX_ONE);
    G3C_Begin(list, 1);
    G3C_Color(list, gBillboardColour);
    s = texture->width << 12;
    t = texture->height << 12;
    if (flags & BILLBOARD_HIGH) {
        top = FX_ONE;
        bottom = 0;
    } else if (flags & BILLBOARD_LOW) {
        top = 0;
        bottom = top - FX_ONE;
    } else {
        top = FX_ONE / 2;
        bottom = top - FX_ONE;
    }
    s2 = s * 2;
    t2 = t * 2;
    listTexCoord(list, s, t);
    listVtx16(list, -FX_ONE / 2, top, 0);
    listTexCoord(list, s, t2);
    listVtxXY(list, -FX_ONE / 2, bottom);
    listTexCoord(list, s2, t2);
    listVtxXY(list, FX_ONE / 2, bottom);
    listTexCoord(list, s2, t);
    listVtxXY(list, FX_ONE / 2, top);
    G3C_End(list);
    G3C_PopMtx(list, 1);
}

/* @implements itcm:01FFD158 ds billboardsDrawEach
   many of one picture, each with its own size, turn, alpha and colour; any of these rows may be NULL. The places
   count from origin, or are places in the world with GROUP_VECS */
void billboardsDrawEach(const Mtx43 *view, GXDLInfo *list, const Vec *origin, fx32 size, u16 colour, const void *places,
                        const fx16 *sizes, const fx16 *sins, const fx16 *coses, const u8 *alphas, const u16 *colours,
                        s32 count, u32 flags, const TextureState *texture) {
    Mtx43 m;
    Mtx33 turn;
    Vec side;
    Vec at;
    s32 i;
    const Vec *wide = NULL;
    s32 alphaAll = 31;
    fx16 half;
    fx32 s, t, s2, t2;

    if (flags & GROUP_VECS)
        wide = (const Vec *) places;
    if (alphas)
        alphaAll = alphas[0];
    else if (flags & GROUP_CLEAR)
        alphaAll = 15;
    G3C_TexImageParam(list, texture->format, 0, texture->sizeS, texture->sizeT, 3, 0, 1, texture->address);
    if (texture->format != 0 && texture->format != 7)
        G3C_TexPlttBase(list, texture->palette, texture->format);
    G3C_MtxMode(list, 1);
    G3C_PushMtx(list);
    G3C_Color(list, colour);
    half = size >> 1;
    s = texture->width << 12;
    t = texture->height << 12;
    s2 = s * 2;
    t2 = t * 2;
    side.x = FX_ONE;
    side.y = 0;
    side.z = 0;
    for (i = 0; i < count; i++) {
        s32 alpha;
        fx32 h;

        if (colours)
            G3C_Color(list, colours[i]);
        if (flags & GROUP_VECS) {
            mtx43MoveWithin(view, &m, &wide[i]);
        } else {
            at.x = origin->x + ((const Vec16 *) places)[i].x;
            at.y = origin->y + ((const Vec16 *) places)[i].y;
            at.z = origin->z + ((const Vec16 *) places)[i].z;
            mtx43MoveWithin(view, &m, &at);
        }
        mtx43SetRow(&m, &side, 0);
        if (sins && !(sins[i] == 0 && coses[i] == FX_ONE)) {
            MTX_RotZ33_(&turn, sins[i], coses[i]);
            mtx33Mul((Mtx33 *) &m, &turn, (Mtx33 *) &m);
        }
        G3C_LoadMtx43(list, &m);
        alpha = alphas ? alphas[i] : alphaAll;
        G3C_PolygonAttr(list, 0, 0, 3, polygonNextId(), alpha, FOG);
        G3C_Begin(list, 1);
        h = sizes ? FX_MUL(half, sizes[i]) : half;
        listTexCoord(list, s, t);
        listVtx16(list, -h, h, 0);
        listTexCoord(list, s, t2);
        listVtxXY(list, -h, -h);
        listTexCoord(list, s2, t2);
        listVtxXY(list, h, -h);
        listTexCoord(list, s2, t);
        listVtxXY(list, h, h);
        G3C_End(list);
    }
    G3C_PopMtx(list, 1);
}

/* @implements itcm:01FFD4EC ds billboardsDraw
   many of one picture close together, as one piece: one matrix, one polygon number */
void billboardsDraw(const Mtx43 *view, GXDLInfo *list, const Vec *origin, fx32 size, u16 colour, const Vec16 *places,
                    const fx16 *sizes, s32 count, u32 flags, const TextureState *texture) {
    Vec side;
    Mtx43 m;
    fx16 half;
    fx32 s, t, s2, t2;
    s32 alpha, i;

    mtx43MoveWithin(view, &m, origin);
    side.x = FX_ONE;
    side.y = 0;
    side.z = 0;
    mtx43SetRow(&m, &side, 0);
    G3C_TexImageParam(list, texture->format, 0, texture->sizeS, texture->sizeT, 3, 0, 1, texture->address);
    if (texture->format != 0 && texture->format != 7)
        G3C_TexPlttBase(list, texture->palette, texture->format);
    G3C_MtxMode(list, 1);
    G3C_PushMtx(list);
    G3C_LoadMtx43(list, &m);
    alpha = 31;
    if (flags & GROUP_CLEAR)
        alpha = 15;
    G3C_PolygonAttr(list, 0, 0, 3, 1, alpha, FOG);
    G3C_Begin(list, 1);
    G3C_Color(list, colour);
    s = texture->width << 12;
    t = texture->height << 12;
    s2 = s * 2;
    t2 = t * 2;
    half = size >> 1;
    for (i = 0; i < count; i++) {
        fx32 left, right, top, bottom;

        if (sizes) {
            fx32 h = FX_MUL(half, sizes[i]);
            left = places[i].x - h;
            right = places[i].x + h;
            bottom = places[i].y - h;
            top = places[i].y + h;
        } else {
            left = places[i].x - half;
            right = places[i].x + half;
            bottom = places[i].y - half;
            top = places[i].y + half;
        }
        listTexCoord(list, s, t);
        listVtx16(list, left, top, places[i].z);
        listTexCoord(list, s, t2);
        listVtxXY(list, left, bottom);
        listTexCoord(list, s2, t2);
        listVtxXY(list, right, bottom);
        listTexCoord(list, s2, t);
        listVtxXY(list, right, top);
    }
    G3C_End(list);
    G3C_PopMtx(list, 1);
}

#pragma thumb on

}
