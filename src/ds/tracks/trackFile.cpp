/* trackFile.cpp: the ground of a course as it comes from its file: blocks of triangles with their pictures, the display
   lists made of them, and which block is seen from which. */
#include "ds.h"
#include "nitro.h"
#include "trackfile.h"

extern "C" {

/* what a picture tells the 3D hardware */
typedef struct {
    s32 format;                                 /* 00 */
    s32 sizeS, sizeT;                           /* 04, 08: as the hardware counts them */
    s32 repeat;                                 /* 0C */
    s32 width, height;                          /* 10, 14 */
    u32 address;                                /* 18 */
    u32 palette;                                /* 1C */
    s32 matrix;                                 /* 20: number of the texture matrix; -1 none */
} PictureInfo;

typedef struct { s16 s, t; } TrackUv;
typedef struct { s32 max, count; struct { TrackBlock *block; s32 number; } hit[1]; } TrackHit;

void vecMinMax(Vec *a, Vec *b, Vec *min, Vec *max);
void vecShiftLeft(Vec *from, Vec *to, s32 shift);
void listVtx(GXDLInfo *l, s16 x, s16 y, s16 z);
void listVtxAfter(GXDLInfo *l, s16 x, s16 y, s16 z, s16 lastX, s16 lastY, s16 lastZ);
s32 drawGetSides(void);
s32 areaTreeFindPoint(TrackDraw *self, fx32 x, fx32 z, TrackHit *hit);
void vecScale(fx32 s, const Vec *v, Vec *out);
void textureGetState(void *picture, PictureInfo *out);
void textureSetAdd(void *pack, s32 a);
void textureSetNames(void *pack, TrackPicture *out);
void *textureUse(void *texture, s32 a);
void textureFree(void *texture, s32 a);
void *heapAlloc(u32 size, u32 align);
void *heapAllocLargest(s32 *size, s32 align, s32 a, s32 tag, s32 heap);
void heapFree(void *p);

u32 trackFileCountBlocks(TrackFile *file);
TrackBlock *trackFileGetBlock(TrackFile *file, s32 number);
TrackTriangle *trackBlockGetTriangle(TrackBlock *block, s32 number);
s16 *trackBlockGetUvs(TrackBlock *block);
u16 *trackBlockGetColours(TrackBlock *block);
u32 *trackFileGetSeen(TrackFile *file, s32 number);
void *trackFileGetTextures(TrackFile *file);
void trackDrawMakeList(TrackDraw *self, s32 number, GXDLInfo *l);
s32 trackDrawMakeListIn(TrackDraw *self, s32 number, s32 a, void *buffer, s32 size);

static inline void vecSet(Vec *v, fx32 x, fx32 y, fx32 z) { v->x = x; v->y = y; v->z = z; }
static inline s32 trackAbs(s32 x) { s32 s = x >> 31; return (x ^ s) - s; }

/* @implements main:020044D0 ds trackDrawInit
   loads the pictures and measures the display list of every block */
void trackDrawInit(TrackDraw *self, TrackFile *file) {
    s32 size;
    s32 count;
    void *pack;
    void *buffer;
    self->file = file;
    count = file->textures + 1;
    self->pictures = (TrackPicture *) heapAlloc(count * sizeof(TrackPicture), 7);
    pack = trackFileGetTextures(file);
    textureSetAdd(pack, 0);
    textureSetNames(pack, self->pictures + 1);
    for (s32 i = 1; i < count; i++)
        self->pictures[i].picture = textureUse(self->pictures[i].texture, 0);
    self->pictures[0].picture = textureUse(NULL, 0);
    buffer = heapAllocLargest(&size, 4, 0, 7, 0);
    for (u32 i = 0; i < file->count; i++) {
        TrackBlock *block = trackFileGetBlock(self->file, i);
        if (block->list != -1)
            break;
        block->list = trackDrawMakeListIn(self, i, 1, buffer, size);
    }
    heapFree(buffer);
}

/* @implements main:02004584 ds trackDrawDestroy */
void trackDrawDestroy(TrackDraw *self) {
    for (u32 i = 0; i < self->file->textures + 1; i++)
        textureFree(self->pictures[i].texture, 0);
    heapFree(self->pictures);
}

/* @implements main:020045B8 ds trackDrawCountBlocks */
u32 trackDrawCountBlocks(TrackDraw *self) {
    return trackFileCountBlocks(self->file);
}

/* @implements main:020045C4 ds trackDrawIsSeen
   is block `to` seen from block `from`? */
BOOL trackDrawIsSeen(TrackDraw *self, u32 from, u32 to) {
    TrackFile *file = self->file;
    if (from >= file->count || to >= file->count)
        return TRUE;
    return trackFileGetSeen(file, from)[to >> 5] & (1 << (to & 31));
}

/* @implements main:020045F0 ds trackDrawGetLowest
   the lowest place of the course */
s32 trackDrawGetLowest(TrackDraw *self) {
    return self->file->lowest;
}

/* @implements main:020045F8 ds trackDrawFindBlock
   the block at a place, -1 when there is none */
s32 trackDrawFindBlock(TrackDraw *self, fx32 x, fx32 z) {
    TrackHit hit;
    hit.max = 1;
    if (areaTreeFindPoint(self, x, z, &hit))
        return hit.hit[0].number;
    return -1;
}

/* @implements main:02004618 ds trackDrawFindSeen
   the row of bits of what is seen from a place, NULL outside the course */
u32 *trackDrawFindSeen(TrackDraw *self, fx32 x, fx32 z) {
    s32 number = trackDrawFindBlock(self, x, z);
    if (number == -1)
        return NULL;
    return trackFileGetSeen(self->file, number);
}

/* @implements main:02004638 ds trackDrawGetBox */
void trackDrawGetBox(TrackDraw *self, s32 number, TrackBox *out) {
    TrackBlock *block = trackFileGetBlock(self->file, number);
    vecSet(&out->min, block->min.x, block->min.y, block->min.z);
    vecSet(&out->size, block->size.x, block->size.y, block->size.z);
}

#pragma thumb off

/* @implements main:0200465C ds trackDrawMakeList
   writes the display list of a block: its batches of triangles, each with its own polygon attributes. Batches with bit 8
   are not drawn; textures, colours and corners are written only where they change */
void trackDrawMakeList(TrackDraw *self, s32 number, GXDLInfo *l) {
    s32 bits;                                   /* the flags of the batch, later where the numbers of a corner lie */
    TrackBlock *block = trackFileGetBlock(self->file, number);
    Vec16 *positions = (Vec16 *) ((u8 *) block + block->positions);
    u16 *colours = trackBlockGetColours(block);
    TrackUv *uvs = (TrackUv *) trackBlockGetUvs(block);
    TrackBatch *batch;
    s32 batches;
    s32 flags;
    s32 texture;
    s32 colour;
    s32 sides;
    s32 cull;
    s32 polygon;
    s32 misc;
    s32 scaleS;
    s32 scaleT;
    G3C_PushMtx(l);
    G3C_Scale(l, 0x40000, 0x40000, 0x40000);
    G3C_Translate(l, block->move.x, block->move.y, block->move.z);
    batch = block->batch;
    batches = block->batches;
    flags = -1;
    texture = -2;
    colour = 0x1FFFF;
    sides = drawGetSides();
    while (batches--) {
        bits = batch->flags & 0x30020B;
        if (bits != flags) {
            if (bits & 1) {
                cull = sides;
                polygon = 1;
                misc = 0x9000;
            } else if (bits & 2) {
                cull = sides;
                polygon = 9;
                misc = 0xD800;
            } else if (bits & 0x200) {
                cull = 3;
                polygon = 1;
                misc = 0x9800;
            } else if (bits & 8) {
                batch++;
                continue;
            }
            polygon += (bits >> 20) & 3;
            if (flags != -1)
                G3C_End(l);
            G3C_PolygonAttr(l, 0, 0, cull, polygon, bits & 2 ? 30 : 31, misc);
            flags = bits;
            G3C_Begin(l, 0);
        }
        {
            TrackTriangle *triangle = trackBlockGetTriangle(block, batch->first);
            Vec16 *last = NULL;
            s32 count = batch->count;
            while (count--) {
                s32 number = (triangle->texture >> 1) + 1;
                if (number != texture) {
                    PictureInfo info;
                    s32 generate;
                    texture = number;
                    textureGetState(self->pictures[number].picture, &info);
                    generate = 0;
                    if (info.matrix != -1) {
                        G3C_MtxMode(l, 3);
                        G3C_RestoreMtx(l, info.matrix);
                        G3C_MtxMode(l, 2);
                        generate = 1;
                    }
                    G3C_TexImageParam(l, info.format, generate, info.sizeS, info.sizeT, info.repeat, 0, 1, info.address);
                    if (info.format != 0 && info.format != 7)
                        G3C_TexPlttBase(l, info.palette, info.format);
                    G3C_Begin(l, 0);
                    scaleS = (info.width - 1) << 4;
                    scaleT = (info.height - 1) << 4;
                }
                s32 i;
                for (i = 0, bits = 0; i < 3; i++) {
                    TrackUv *uv = &uvs[(triangle->uvs >> bits) & 0x3FF];
                    s16 s = scaleS * uv->s >> 8;
                    s16 t = scaleT * uv->t >> 8;
                    u16 *c;
                    Vec16 *at;
                    G3CS_Direct1(l, 0x22, (u16) s | (u16) t << 16);
                    G3C_UpdateGXDLInfo(l, 1);
                    c = &colours[(triangle->colours >> bits) & 0x3FF];
                    if (colour != *c) {
                        G3CS_Direct1(l, 0x20, *c);
                        G3C_UpdateGXDLInfo(l, 1);
                        colour = *c;
                    }
                    at = &positions[(triangle->corners >> bits) & 0x3FF];
                    if (!last)
                        listVtx(l, at->x, at->y, at->z);
                    else
                        listVtxAfter(l, at->x, at->y, at->z, last->x, last->y, last->z);
                    last = at;
                    bits += 10;
                }
                triangle++;
            }
        }
        batch++;
    }
    G3C_PopMtx(l, 1);
}

#pragma thumb on

/* @implements main:02004ADC ds trackDrawMakeListIn
   returns the size of the list */
s32 trackDrawMakeListIn(TrackDraw *self, s32 number, s32 a, void *buffer, s32 size) {
    GXDLInfo l;
    G3_BeginMakeDL(&l, buffer, size);
    trackDrawMakeList(self, number, &l);
    return G3_EndMakeDL(&l);
}

/* @implements main:02004B04 ds trackDrawGetListSize */
s32 trackDrawGetListSize(TrackDraw *self, s32 number) {
    return trackFileGetBlock(self->file, number)->list;
}

/* @implements main:02004B10 ds trackIndicesTurn
   the first and the third of three packed numbers change places */
u32 trackIndicesTurn(u32 packed) {
    return (packed & 0xC00FFC00) | ((packed & 0x3FF) << 20) | ((packed >> 20) & 0x3FF);
}

/* @implements main:02004B2C ds trackTriangleTurn */
void trackTriangleTurn(TrackTriangle *self) {
    self->corners = trackIndicesTurn(self->corners);
    self->colours = trackIndicesTurn(self->colours);
    self->uvs = trackIndicesTurn(self->uvs);
}

/* @implements main:02004B4C ds trackTriangleSetNormal
   works out the normal, its longest axis and which way round the triangle lies across that axis */
void trackTriangleSetNormal(TrackTriangle *self, Vec16 *positions) {
    Vec corner[3];
    Vec side[2];
    Vec normal;
    s32 axis;
    s32 u;
    s32 v;
    u32 corners = self->corners;
    s32 at = corners & 0x3FF;
    vecSet(&corner[0], positions[at].x, positions[at].y, positions[at].z);
    at = (corners >> 10) & 0x3FF;
    vecSet(&corner[1], positions[at].x, positions[at].y, positions[at].z);
    at = (corners >> 20) & 0x3FF;
    vecSet(&corner[2], positions[at].x, positions[at].y, positions[at].z);
    vecShiftLeft(&corner[0], &corner[0], 6);
    vecShiftLeft(&corner[1], &corner[1], 6);
    vecShiftLeft(&corner[2], &corner[2], 6);
    VEC_Subtract(&corner[1], &corner[0], &side[0]);
    VEC_Subtract(&corner[2], &corner[0], &side[1]);
    VEC_CrossProduct(&side[0], &side[1], &normal);
    VEC_Normalize(&normal, &normal);
    self->normal[0] = normal.x;
    self->normal[1] = normal.y;
    self->normal[2] = normal.z;
    self->corners &= 0x1FFFFFFF;
    normal.x = trackAbs(normal.x);
    normal.y = trackAbs(normal.y);
    normal.z = trackAbs(normal.z);
    axis = 0;
    if (normal.x > normal.y) {
        if (normal.x < normal.z)
            axis = 2;
    } else {
        axis = 1;
        if (normal.y < normal.z)
            axis = 2;
    }
    switch (axis) {
    case 0:
        u = 1;
        v = 2;
        break;
    case 1:
        u = 0;
        v = 2;
        break;
    case 2:
        u = 0;
        v = 1;
        break;
    }
    self->texture &= ~1;
    if (FX_MulFunc((&corner[1].x)[u] - (&corner[0].x)[u], (&corner[1].x)[v] - (&corner[2].x)[v])
        - FX_MulFunc((&corner[1].x)[v] - (&corner[0].x)[v], (&corner[1].x)[u] - (&corner[2].x)[u]) > 0)
        self->texture |= 1;
    self->corners |= axis << 30;
}

/* @implements main:02004CC8 ds trackBlockSetBox */
void trackBlockSetBox(TrackBlock *self) {
    Vec at;
    Vec min;
    Vec max;
    Vec unused;
    Vec16 *p = (Vec16 *) ((u8 *) self + self->positions);
    min.x = 0x7FFFFFFF;
    min.y = 0x7FFFFFFF;
    min.z = 0x7FFFFFFF;
    max.x = 0x80000000;
    max.y = 0x80000000;
    max.z = 0x80000000;
    for (s32 i = 0; i < self->positionCount; i++) {
        vecSet(&at, p->x, p->y, p->z);
        vecMinMax(&at, &min, &min, &unused);
        vecMinMax(&at, &max, &unused, &max);
        p++;
    }
    VEC_Subtract(&max, &min, &max);
    vecScale(0x40000, &min, &min);
    vecScale(0x40000, &max, &max);
    self->boxMin = min;
    self->boxSize = max;
    self->min.x = self->origin.x + self->boxMin.x;
    self->size.x = self->boxSize.x;
    self->min.y = self->origin.y + self->boxMin.y;
    self->size.y = self->boxSize.y;
    self->min.z = self->origin.z + self->boxMin.z;
    self->size.z = self->boxSize.z;
}

/* @implements main:02007770 ds trackFileCountBlocks */
u32 trackFileCountBlocks(TrackFile *file) {
    return file->count;
}

/* @implements main:02007774 ds trackFileGetBlock */
TrackBlock *trackFileGetBlock(TrackFile *file, s32 number) {
    u8 *blocks = (u8 *) file + file->blocks;
    return (TrackBlock *) (blocks + ((s32 *) blocks)[number]);
}

/* @implements main:02007780 ds trackBlockGetTriangle */
TrackTriangle *trackBlockGetTriangle(TrackBlock *block, s32 number) {
    return (TrackTriangle *) ((u8 *) block + block->triangles) + number;
}

/* @implements main:0200778C ds trackBlockGetUvs */
s16 *trackBlockGetUvs(TrackBlock *block) {
    return (s16 *) ((u8 *) block + block->uvs);
}

/* @implements main:02007794 ds trackBlockGetColours */
u16 *trackBlockGetColours(TrackBlock *block) {
    return (u16 *) ((u8 *) block + block->colours);
}

/* @implements main:0200779C ds trackFileGetSeen */
u32 *trackFileGetSeen(TrackFile *file, s32 number) {
    return (u32 *) ((u8 *) file + file->seen) + number * file->seenSize;
}

/* @implements main:020077AC ds trackFileGetTextures */
void *trackFileGetTextures(TrackFile *file) {
    return (u8 *) file + file->texturePack;
}

/* @implements main:020077B4 ds trackFileGetTextureFlags
   the flags of the ground with a texture */
u16 *trackFileGetTextureFlags(TrackFile *file, s32 number) {
    return (u16 *) ((u8 *) file + file->textureFlags) + number;
}

/* @implements main:020077C0 ds trackFileGetPoint
   one of the loose points */
void *trackFileGetPoint(TrackFile *file, s32 number) {
    return (u8 *) file + file->points + number * 12;
}

}
