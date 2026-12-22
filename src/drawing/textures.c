/* textures.c: textures and sprites: loaded once and counted, and the display lists that choose how
 * the triangles after them are drawn.
 */
#include "game.h"
#include "testprint.h"

/* this file adds the offset as a number, after the cast */
#undef OS_K0_TO_PHYSICAL
#define OS_K0_TO_PHYSICAL(x) ((u32) (x) + 0x80000000)
#define POINTER_TO_PHYSICAL(x) ((u32) ((char *) (x) - 0x80000000))      /* the same address, one constant for all uses */

#define TEXTURE_SLOTS 700
#define SPRITE_SLOTS 100
#define PALETTE_BYTES 640
#define SPRITE_HEADER_BYTES 512
#define TEXTURE_HEADER_BYTES 40         /* what is read to see how large a texture is */
#define TABLE_END -1
#define NO_ID -1
#define NO_SLOT -1
#define NO_PALETTE -1

/* files of the ROM */
#define FILE_TEXTURES_2D 2
#define FILE_TABLE_2D 3
#define FILE_TEXTURES_3D 4
#define FILE_TABLE_3D 5
#define FILE_SPRITES 12
#define FILE_SPRITE_TABLE 13
#define FILE_PALETTES 14

#define ID_2D 0x8000                    /* in a texture's number: from the second file */
#define FORMAT_CI4 7
#define FORMAT_CI8 8
#define FRAME_COMMANDS (12 * sizeof(Gfx))   /* the room for the commands that load one frame */
#define PALETTE_COMMANDS (6 * sizeof(Gfx))  /* and for those that load its palette */

#define COLOUR_TEXTURES 0xFF00FFFF
#define COLOUR_SPRITE_TEXTURES 0x00FF0163

/* how to draw: a texture's flags and the caller's */
#define DRAW_ANTIALIAS 0x1
#define DRAW_ZBUFFER 0x2
#define DRAW_TRANSLUCENT 0x4
#define DRAW_BIT_3 0x8
#define DRAW_BIT_4 0x10
#define DRAW_PALETTE 0x20
#define DRAW_BIT_8 0x100
#define DRAW_BIT_9 0x200
#define DRAW_BIT_11 0x800
#define DRAW_NO_FOG 0x8000000

#define G_ZBUFFER 0x1
#define G_SHADE 0x4
#define G_SHADING_SMOOTH 0x200
#define G_FOG 0x10000
#define G_ENDDL 0xB8

#define TEXTURE_FRAMES(tex) ((tex)->frames >> 8)
#define TEXTURE_FRAME(tex, i) ((Texture *) ((u8 *) (tex) + (i) * (tex)->textureSize))

/* a short list fetched whole: n commands */
#define gSPShortList(pkt, list, n) gDma1p(pkt, G_DMADL, list, (n) * sizeof(Gfx), n)
#define gDrawMode(pkt, mode) gSPShortList(pkt, OS_K0_TO_PHYSICAL(mode), 2)
#define gSpriteVertices(pkt, v, n) \
    gDma1p(pkt, G_DMAVTX, v, ((((n) << 3) + (n)) << 1) + 8, (((n) - 1) << 3) | ((u32) (v) & 6) | 1)
#define gSpriteTriangles(pkt, t, n) gDma1p(pkt, G_DMATRI, t, (n) * 16, (((n) - 1) << 4) | 1)
#define G_DMAVTX 0x04

/* 16 bit texels into the place tmem, and a tile of it; the lines are turned by the RDP (dxt) */
#define gLoadLayer(pkt, texels, tmem, tile, width, height, maskS, maskT, dxt)                         \
{                                                                                                     \
    gDPSetTextureImage(pkt, G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, texels);                                  \
    gDPSetTile(pkt, G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, tmem, 7, 0, 0, maskT, 0, 0, maskS, 0);            \
    gDPLoadSync(pkt);                                                                                 \
    gDPLoadBlock(pkt, 7, 0, 0, (width) * (height) - 1, dxt);                                          \
    gDPPipeSync(pkt);                                                                                 \
    gDPSetTile(pkt, G_IM_FMT_RGBA, G_IM_SIZ_16b, (width) * 2 / 8, tmem, tile, 0, 0, maskT, 0, 0, maskS, 0); \
    gDPSetTileSize(pkt, tile, 0, 0, ((width) - 1) << 2, ((height) - 1) << 2);                         \
}

/* The lists of what is loaded: two words for each, its number (NO_ID: free) and its address */
#define TEXTURE_ID(slot) gTextureSlots[(slot) << 1]
#define TEXTURE_AT(slot) gTextureSlots[((slot) << 1) + 1]
#define SPRITE_ID(slot) gSpriteSlots[(slot) << 1]
#define SPRITE_AT(slot) gSpriteSlots[((slot) << 1) + 1]
#define SLOT_BYTES (2 * sizeof(s32))

/* A sprite in the ROM: each frame is made of several textures */
typedef struct SpriteHeader {
    s16 baseTexture;            /* 0x00 */
    s16 frames;                 /* 0x02 */
    s16 x;                      /* 0x04  the middle */
    s16 y;                      /* 0x06 */
    s32 sph_8;                  /* 0x08 */
    u8 starts[1];               /* 0x0C  each frame's first texture; one more for the end */
} SpriteHeader;

extern s32 *gTextureTables[2];          /* offsets into the two files; end with -1 */
extern s32 *gTextureSlots;
extern u8 *gPalettes;
extern s32 gTextureSlotCount;
extern s32 gTextureCounts[2];
extern s32 gPaletteBytesUsed;
extern s32 gTextureSharesPalette;       /* the next texture uses the palette of the one before */
extern s32 *gSpriteTable;
extern s32 *gSpriteSlots;
extern SpriteHeader *gSpriteHeader;     /* room to read one */
extern s32 gSpriteCount;
extern s32 gSpriteSlotCount;
extern s32 gSpriteLoadArgument;
extern Vertex *gSpriteVertexNext;       /* where the sprite in the making goes on */
extern Gfx *gSpriteGfxNext;
extern Triangle *gSpriteTriangleNext;
extern Texture *gTextureHeader;         /* room to read one */
extern u8 *gTextureInSprite;
extern s32 gDrawFlags;                  /* what the display list has set */
extern s32 gDrawFlagsForbidden;
extern Texture *gDrawTexture;
extern s16 gDrawTextured;
extern s16 gDrawFlagsUnknown;           /* gDrawFlags does not say what is set */
extern s16 gDrawPlain;
extern u32 gTextureColour;              /* the memory colour of new textures */
extern s32 gSpriteUsesTextureModes;

extern Gfx gTextureModesNoFog[][2];
extern Gfx gSpriteModesCoverageSave[][2];
extern Gfx gSpriteModes[][2];
extern Gfx gTextureModes[][2];
extern Gfx gTextureModesPrimitive[][2];
extern Gfx gTextureModesDecal[][2];
extern Gfx gUntexturedModesNoFog[][2];
extern Gfx gUntexturedModes[][2];
extern Gfx gPlainModesDecal[][2];
extern Gfx gPlainModes[][2];
extern Gfx gTwoLayerModes[][2];

void memFree(void *data);
void *memAllocSafe(s32 size, u32 colour);
void *memAlloc(s32 size, u32 colour);
u8 *align16(u8 *address);
void *romLoadFile(s32 file);
s32 romLoadPart(s32 file, void *to, s32 offset, s32 size);
s32 inflateSize(u8 *packed);
u8 *inflate(u8 *packed, u8 *to);
void textureMakeCommands(Texture *texture, Gfx *cmd);

Texture *textureLoad(s32 id);
void textureFree(Texture *texture);
s32 textureMemory(s32 id);
void textureSetFrame(Gfx **dlist, Texture *texture, s32 flags, s32 frame);
void spriteBuildFrame(SpriteHeader *header, Sprite *sprite, s32 frame);

/* @implements 0x8007AC70 us texturesInit
   WHAT IT DOES: makes the lists of loaded textures and sprites and reads the tables of all there are
   HOW: a table ends with -1
   WAITS: for the ROM
   entry: nothing; exit: all of them */
void texturesInit(void) {
    s32 i;

    gTextureSlots = memAllocSafe(TEXTURE_SLOTS * SLOT_BYTES, COLOUR_TEXTURES);
    gPalettes = memAllocSafe(PALETTE_BYTES, COLOUR_TEXTURES);
    gTextureSlotCount = 0;
    gPaletteBytesUsed = 0;
    gTextureTables[0] = romLoadFile(FILE_TABLE_3D);
    gTextureTables[1] = romLoadFile(FILE_TABLE_2D);
    for (i = 0; gTextureTables[0][i] != TABLE_END; i++) {}
    gTextureCounts[0] = --i;
    for (i = 0; gTextureTables[1][i] != TABLE_END; i++) {}
    gTextureCounts[1] = --i;
    gSpriteSlots = memAllocSafe(SPRITE_SLOTS * SLOT_BYTES, COLOUR_TEXTURES);
    gSpriteHeader = memAllocSafe(SPRITE_HEADER_BYTES, COLOUR_TEXTURES);
    gSpriteSlotCount = 0;
    gSpriteTable = romLoadFile(FILE_SPRITE_TABLE);
    gSpriteCount = 0;
    while (gSpriteTable[gSpriteCount] != TABLE_END) {
        gSpriteCount++;
    }
    gSpriteCount--;
    gTextureHeader = memAllocSafe(TEXTURE_HEADER_BYTES, COLOUR_TEXTURES);
    gTextureSharesPalette = FALSE;
}

/* @implements 0x8007AE0C us drawForbidFlags
   WHAT IT DOES: takes drawing flags out of everything drawn from now on
   HOW: gDrawFlagsForbidden
   WAITS: no
   entry: flags; exit: gDrawFlagsForbidden */
void drawForbidFlags(s32 flags) {
    gDrawFlagsForbidden |= flags;
}

/* @implements 0x8007AE28 us drawAllowFlags
   WHAT IT DOES: allows drawing flags again
   HOW: gDrawFlagsForbidden
   WAITS: no
   entry: flags; exit: gDrawFlagsForbidden */
void drawAllowFlags(s32 flags) {
    gDrawFlagsForbidden &= ~flags;
}

/* @implements 0x8007AE44 us textureCount3D
   WHAT IT DOES: how many textures the first file has
   HOW: from its table
   WAITS: no
   entry: nothing; exit: the number (unreached) */
s32 textureCount3D(void) {
    return gTextureCounts[0];
}

/* @implements 0x8007AE54 us textureCount2D
   WHAT IT DOES: how many textures the second file has
   HOW: from its table
   WAITS: no
   entry: nothing; exit: the number (unreached) */
s32 textureCount2D(void) {
    return gTextureCounts[1];
}

/* @implements 0x8007AE64 us spriteCount
   WHAT IT DOES: how many sprites there are
   HOW: from their table
   WAITS: no
   entry: nothing; exit: the number (unreached) */
s32 spriteCount(void) {
    return gSpriteCount;
}

/* @implements 0x8007AE74 us textureLoad
   WHAT IT DOES: loads a texture with all its frames, or counts one more user of a loaded one
   HOW: a packed one is read to the end of its memory and unpacked towards its start. A palette goes into
   gPalettes. Each frame gets the commands that load it. Bugs kept: a number out of range is only
   remembered as 0, its own place in the table is still read; when a list is full 0 is returned after
   all the work
   WAITS: for the ROM
   entry: number, with ID_2D one of the second file; exit: the texture or 0 */
Texture *textureLoad(s32 id) {
    s32 which;
    u8 *packed;
    s32 i;
    s32 index;
    s32 slot;
    s32 size;
    s32 palette;
    s32 file;
    Texture *texture;
    Texture *frame;
    s32 offset;
    u16 count;
    s32 unpacked;

    id &= 0xFFFF;
    index = id;
    file = FILE_TEXTURES_3D;
    which = 0;
    if (id & ID_2D) {
        which = 1;
        index = id & 0x7FFF;
        file = FILE_TEXTURES_2D;
    }
    if (index >= gTextureCounts[which] || index < 0) {
        testPrint("Error: Texture no %x out of range on load. !!\n", id);
        id = 0;
    }
    for (i = 0; i < gTextureSlotCount; i++) {
        if (id == TEXTURE_ID(i)) {
            texture = (Texture *) TEXTURE_AT(i);
            texture->refCount++;
            return texture;
        }
    }
    offset = gTextureTables[which][index];
    size = gTextureTables[which][index + 1] - offset;
    romLoadPart(file, gTextureHeader, offset, TEXTURE_HEADER_BYTES);
    count = TEXTURE_FRAMES(gTextureHeader);
    if (!gTextureHeader->isCompressed) {
        texture = memAlloc(count * FRAME_COMMANDS + size, gTextureColour);
        if (texture == NULL) {
            return NULL;
        }
        romLoadPart(file, texture, offset, size);
    } else {
        unpacked = inflateSize((u8 *) (gTextureHeader + 1)) + sizeof(Texture);
        texture = memAlloc(count * FRAME_COMMANDS + unpacked, gTextureColour);
        if (texture == NULL) {
            return NULL;
        }
        packed = (u8 *) texture + unpacked - size;
        packed -= (s32) packed % 16;
        romLoadPart(file, packed, offset, size);
        inflate(packed + sizeof(Texture), (u8 *) texture);
        size = unpacked - sizeof(Texture);
    }
    slot = NO_SLOT;
    for (i = 0; i < gTextureSlotCount; i++) {
        if (TEXTURE_ID(i) == NO_ID) {
            slot = i;
        }
    }
    if (slot == NO_SLOT) {
        slot = gTextureSlotCount;
        gTextureSlotCount++;
    }
    TEXTURE_ID(slot) = id;
    TEXTURE_AT(slot) = (s32) texture;
    palette = NO_PALETTE;
    if ((texture->format & 0xF) == FORMAT_CI4) {
        if (!gTextureSharesPalette) {
            romLoadPart(FILE_PALETTES, gPalettes + gPaletteBytesUsed, texture->tlutOffset, 32);
            texture->tlutOffset = gPaletteBytesUsed;
            gPaletteBytesUsed += 32;
        }
        palette = gPaletteBytesUsed - 32;
    }
    if ((texture->format & 0xF) == FORMAT_CI8) {
        if (!gTextureSharesPalette) {
            romLoadPart(FILE_PALETTES, gPalettes + gPaletteBytesUsed, texture->tlutOffset, 128);
            texture->tlutOffset = gPaletteBytesUsed;
            gPaletteBytesUsed += 128;
        }
        palette = gPaletteBytesUsed - 128;
    }
    gTextureSharesPalette = FALSE;
    offset = (s32) align16((u8 *) texture + size);
    frame = texture;
    for (i = 0; i < count; i++) {
        textureMakeCommands(frame, (Gfx *) offset);
        if (palette >= 0) {
            frame->tlutOffset = palette;
            offset += PALETTE_COMMANDS;
        }
        offset += FRAME_COMMANDS;
        frame = (Texture *) ((u8 *) frame + frame->textureSize);
    }
    if (gPaletteBytesUsed >= PALETTE_BYTES) {
        testPrint("TEX Error: Palette memory overflow!!\n");
        return NULL;
    }
    if (gTextureSlotCount > TEXTURE_SLOTS) {
        testPrint("TEX Error: TexTab overflow!!\n");
        return NULL;
    }
    return texture;
}

/* @implements 0x8007B2BC us textureFree
   WHAT IT DOES: takes back one use of a texture; frees it after the last
   HOW: its slot becomes free
   WAITS: no
   entry: the texture or 0; exit: gTextureSlots */
void textureFree(Texture *texture) {
    s32 i;

    if (texture == NULL) {
        testPrint("texFreeTexture: NULL tex!!\n");
    } else {
        texture->refCount--;
        if (texture->refCount <= 0) {
            for (i = 0; i < gTextureSlotCount; i++) {
                if (texture == (Texture *) TEXTURE_AT(i)) {
                    memFree(texture);
                    TEXTURE_ID(i) = NO_ID;
                    TEXTURE_AT(i) = NO_ID;
                    return;
                }
            }
            testPrint("TEX Error: Tryed to deallocate non-existent texture!!\n");
        }
    }
}

/* @implements 0x8007B374 us textureSetColour
   WHAT IT DOES: sets the memory colour of the textures loaded from now on
   HOW: gTextureColour
   WAITS: no
   entry: colour; exit: gTextureColour */
void textureSetColour(u32 colour) {
    gTextureColour = colour;
}

/* @implements 0x8007B380 us textureInSlot
   WHAT IT DOES: the texture in a slot
   HOW: from gTextureSlots
   WAITS: no
   entry: slot; exit: the texture or 0 (unreached) */
Texture *textureInSlot(s32 slot) {
    Texture *texture;

    if (slot < 0 || slot >= gTextureSlotCount) {
        return NULL;
    }
    texture = (Texture *) TEXTURE_AT(slot);
    if (texture == (Texture *) NO_ID) {
        return NULL;
    }
    return texture;
}

/* @implements 0x8007B3D0 us drawReset
   WHAT IT DOES: forgets how things were drawn, so that the next texture sets everything
   HOW: also turns the Z buffer and smooth shading on
   WAITS: no
   entry: the display list; exit: the same */
void drawReset(Gfx **dlist) {
    gDrawTexture = NULL;
    gDrawFlags = 0;
    gDrawTextured = FALSE;
    gDrawFlagsUnknown = TRUE;
    gDrawFlagsForbidden = 0;
    gDrawPlain = FALSE;
    gDPPipeSync((*dlist)++);
    gSPSetGeometryMode((*dlist)++, G_ZBUFFER | G_SHADE | G_SHADING_SMOOTH);
}

/* @implements 0x8007B43C us drawPlainOn
   WHAT IT DOES: from now on draws without fog and with a few flags only
   HOW: gDrawPlain, which textureSetFrame reads
   WAITS: no
   entry: nothing; exit: gDrawPlain */
void drawPlainOn(void) {
    gDrawPlain = TRUE;
    gDrawFlagsUnknown = TRUE;
}

/* @implements 0x8007B454 us drawPlainOff
   WHAT IT DOES: ends what drawPlainOn began
   HOW: gDrawPlain
   WAITS: no
   entry: nothing; exit: gDrawPlain */
void drawPlainOff(void) {
    gDrawPlain = FALSE;
    gDrawFlagsUnknown = TRUE;
}

/* @implements 0x8007B46C us textureFrame
   WHAT IT DOES: one frame of a texture
   HOW: frames are alike in size; past the end it is the last
   WAITS: no
   entry: the texture, frame << 16; exit: the frame */
Texture *textureFrame(Texture *texture, s32 frame) {
    if (frame > 0) {
        if (frame < texture->frames << 8) {
            texture = TEXTURE_FRAME(texture, frame >> 16);
        } else {
            texture = TEXTURE_FRAME(texture, TEXTURE_FRAMES(texture) - 1);
        }
    }
    return texture;
}

/* @implements 0x8007B4C8 us textureSet
   WHAT IT DOES: sets a texture that does not move for the triangles that follow
   HOW: textureSetFrame with frame 0
   WAITS: no
   entry: the display list, the texture or 0, flags; exit: the display list */
void textureSet(Gfx **dlist, Texture *texture, s32 flags) {
    textureSetFrame(dlist, texture, flags, 0);
}

/* @implements 0x8007B4E8 us textureSetFrame
   WHAT IT DOES: sets a texture and how to draw for the triangles that follow
   HOW: writes only what differs from what was set last; each way to draw is a list of two commands
   WAITS: no
   entry: the display list, the texture or 0, flags, frame << 16; exit: the display list */
void textureSetFrame(Gfx **dlist, Texture *texture, s32 flags, s32 frame) {
    s32 changed;
    s32 sync;
    s32 mode;

    changed = gDrawFlagsUnknown;
    sync = TRUE;
    if (texture != NULL) {
        if (frame != 0 && frame < texture->frames << 8) {
            texture = TEXTURE_FRAME(texture, frame >> 16);
        }
        flags |= texture->flags;
        if (texture != gDrawTexture) {
            gSPShortList((*dlist)++, OS_K0_TO_PHYSICAL(texture->cmd), texture->cmdCount);
            gDrawTexture = texture;
            sync = FALSE;
        }
        if (!gDrawTextured) {
            changed = TRUE;
            gDrawTextured = TRUE;
        }
    } else if (gDrawTextured) {
        changed = TRUE;
        gDrawTextured = FALSE;
    }
    if (gDrawPlain) {
        flags &= DRAW_BIT_11 | DRAW_PALETTE | DRAW_TRANSLUCENT | DRAW_ZBUFFER | DRAW_ANTIALIAS;
    } else {
        flags &= DRAW_NO_FOG | DRAW_BIT_11 | DRAW_BIT_8 | 0x3F;
    }
    flags &= ~gDrawFlagsForbidden;
    if (flags & DRAW_NO_FOG) {
        flags &= ~DRAW_BIT_3;
    } else {
        flags &= ~DRAW_BIT_8;
    }
    if (flags != gDrawFlags || changed) {
        if (sync) {
            gDPPipeSync((*dlist)++);
        }
        if ((flags & DRAW_NO_FOG) != (gDrawFlags & DRAW_NO_FOG) || gDrawFlagsUnknown) {
            if ((flags & DRAW_NO_FOG) || gDrawPlain) {
                gSPClearGeometryMode((*dlist)++, G_FOG);
            } else {
                gSPSetGeometryMode((*dlist)++, G_FOG);
            }
        }
        if ((flags & DRAW_ZBUFFER) != (gDrawFlags & DRAW_ZBUFFER) || gDrawFlagsUnknown) {
            if (flags & DRAW_ZBUFFER) {
                gSPSetGeometryMode((*dlist)++, G_ZBUFFER);
            } else {
                gSPClearGeometryMode((*dlist)++, G_ZBUFFER);
            }
        }
        gDrawFlagsUnknown = FALSE;
        gDrawFlags = flags;
        if (!gDrawTextured) {
            if (flags & DRAW_NO_FOG) {
                gDrawMode((*dlist)++, gUntexturedModesNoFog[flags & 3]);
            } else {
                gDrawMode((*dlist)++, gUntexturedModes[flags & 0xF]);
            }
        } else if (gDrawPlain) {
            if ((flags & DRAW_BIT_11) && (flags & DRAW_ZBUFFER)) {
                mode = 0;
                if (flags & DRAW_ANTIALIAS) {
                    mode |= 1;
                }
                if (flags & DRAW_TRANSLUCENT) {
                    mode |= 2;
                }
                if (flags & DRAW_PALETTE) {
                    mode |= 4;
                }
                gDrawMode((*dlist)++, gPlainModesDecal[mode]);
            } else {
                if (flags & DRAW_PALETTE) {
                    flags = (flags ^ DRAW_PALETTE) | DRAW_BIT_3;
                }
                gDrawMode((*dlist)++, gPlainModes[flags]);
            }
        } else if ((flags & DRAW_BIT_11) && (flags & DRAW_ZBUFFER)) {
            mode = 0;
            if (flags & DRAW_ANTIALIAS) {
                mode |= 1;
            }
            if (flags & DRAW_TRANSLUCENT) {
                mode |= 2;
            }
            if (flags & DRAW_BIT_3) {
                mode |= 4;
            }
            if (flags & DRAW_PALETTE) {
                mode |= 8;
            }
            gDrawMode((*dlist)++, gTextureModesDecal[mode]);
        } else if (flags & DRAW_BIT_4) {
            mode = flags & 7;
            if (flags & DRAW_BIT_3) {
                mode |= 8;
            }
            gDrawMode((*dlist)++, gTextureModesPrimitive[mode]);
        } else {
            flags &= ~DRAW_BIT_11;
            if (flags & DRAW_NO_FOG) {
                mode = flags & 3;
                if (flags & DRAW_BIT_8) {
                    mode |= 4;
                } else {
                    gSPSetGeometryMode((*dlist)++, G_ZBUFFER);
                    gDrawFlags |= DRAW_ZBUFFER;
                }
                gDrawMode((*dlist)++, gTextureModesNoFog[mode]);
            } else {
                gDrawMode((*dlist)++, gTextureModes[flags]);
            }
        }
    }
}

/* @implements 0x8007BA5C us textureSetTwoLayers
   WHAT IT DOES: sets a texture whose texels are followed by a second one, drawn together
   HOW: loads both, 64 by 16 or 32 by 32 texels of 16 bits, into the two halves of the texture memory
   WAITS: no
   entry: the display list, the texture, flags, frame << 16; exit: the display list */
void textureSetTwoLayers(Gfx **dlist, Texture *texture, s32 flags, s32 frame) {
    u8 *first;
    u8 *second;

    if (frame != 0 && frame < texture->frames << 8) {
        texture = TEXTURE_FRAME(texture, frame >> 16);
    }
    first = (u8 *) (texture + 1);
    second = first + 2048;
    if (texture->width == 64) {
        gLoadLayer((*dlist)++, OS_K0_TO_PHYSICAL(first), 256, 1, 64, 16, 6, 4, 128);
        gLoadLayer((*dlist)++, OS_K0_TO_PHYSICAL(second), 0, 0, 64, 16, 6, 4, 128);
    } else {
        gLoadLayer((*dlist)++, OS_K0_TO_PHYSICAL(first), 256, 1, 32, 32, 5, 5, 256);
        gLoadLayer((*dlist)++, OS_K0_TO_PHYSICAL(second), 0, 0, 32, 32, 5, 5, 256);
    }
    gDPPipeSync((*dlist)++);
    gDrawTexture = NULL;
    flags &= 0x1F;
    gSPSetGeometryMode((*dlist)++, G_FOG);
    if (flags & DRAW_ZBUFFER) {
        gSPSetGeometryMode((*dlist)++, G_ZBUFFER);
    } else {
        gSPClearGeometryMode((*dlist)++, G_ZBUFFER);
    }
    gDrawFlagsUnknown = TRUE;
    gDrawFlags = 0;
    gDrawMode((*dlist)++, gTwoLayerModes[flags]);
}

/* @implements 0x8007BF1C us spriteSetMode
   WHAT IT DOES: chooses between the two sets of ways in which sprites are drawn
   HOW: gSpriteUsesTextureModes
   WAITS: no
   entry: 0 or not; exit: gSpriteUsesTextureModes */
void spriteSetMode(s32 on) {
    gSpriteUsesTextureModes = on;
    gDrawFlagsUnknown = TRUE;
}

/* @implements 0x8007BF34 us spriteSetFlags
   WHAT IT DOES: sets how to draw for a sprite, whose own list loads its textures
   HOW: writes only what differs from what was set last
   WAITS: no
   entry: the display list, flags; exit: the display list */
void spriteSetFlags(Gfx **dlist, s32 flags) {
    if (flags != gDrawFlags || gDrawFlagsUnknown) {
        gDPPipeSync((*dlist)++);
        if ((gDrawFlags & DRAW_NO_FOG) || gDrawFlagsUnknown) {
            gSPSetGeometryMode((*dlist)++, G_FOG);
        }
        flags &= ~DRAW_NO_FOG;
        flags &= ~gDrawFlagsForbidden;
        if ((flags & DRAW_ZBUFFER) != (gDrawFlags & DRAW_ZBUFFER) || gDrawFlagsUnknown) {
            if (flags & DRAW_ZBUFFER) {
                gSPSetGeometryMode((*dlist)++, G_ZBUFFER);
            } else {
                gSPClearGeometryMode((*dlist)++, G_ZBUFFER);
            }
        }
        gDrawFlagsUnknown = FALSE;
        gDrawFlags = flags;
        flags &= ~DRAW_BIT_11;
        if (gSpriteUsesTextureModes == 0) {
            if (gDrawFlags & DRAW_BIT_9) {
                gDrawMode((*dlist)++, gSpriteModesCoverageSave[(flags >> 1) & 1]);
            } else {
                gDrawMode((*dlist)++, gSpriteModes + (flags - 16));
            }
        } else {
            gDrawMode((*dlist)++, gTextureModes[flags]);
        }
        gDrawTexture = NULL;
        gDrawTextured = TRUE;
    }
}

/* @implements 0x8007C12C us spriteLoad
   WHAT IT DOES: loads a sprite and its textures, or counts one more user of a loaded one
   HOW: makes a display list, vertices and triangles for each frame, all in one piece of memory after the
   sprite. All its textures use the palette of the first
   WAITS: for the ROM
   entry: number, a value nothing reads; exit: the sprite or 0 */
Sprite *spriteLoad(s32 id, s32 unused) {
    s32 i;
    SpriteHeader *header;
    s32 slot;
    s32 size;
    s32 textures;
    Sprite *sprite;
    s32 headSize;
    s8 failed;
    s8 added;

    gSpriteLoadArgument = unused;
    if (id < 0 || id >= gSpriteCount) {
        return NULL;
    }
    for (i = 0, added = FALSE; i < gSpriteSlotCount; i++) {
        if (id == SPRITE_ID(i)) {
            sprite = (Sprite *) SPRITE_AT(i);
            sprite->refCount++;
            return sprite;
        }
    }
    slot = NO_SLOT;
    for (i = 0; i < gSpriteSlotCount; i++) {
        if (SPRITE_ID(i) == NO_ID) {
            slot = i;
        }
    }
    if (slot == NO_SLOT) {
        added = TRUE;
        slot = gSpriteSlotCount;
        gSpriteSlotCount++;
    }
    size = gSpriteTable[id + 1] - gSpriteTable[id];
    if (size > SPRITE_HEADER_BYTES) {
        testPrint("SRPBUF overflow!!\n");
    }
    header = gSpriteHeader;
    romLoadPart(FILE_SPRITES, header, gSpriteTable[id], size);
    textures = header->starts[header->frames];
    size = textures * 4 * (s32) sizeof(Vertex) + textures * 4 * (s32) sizeof(Gfx) + header->frames * sizeof(Gfx);
    size += textures * 2 * sizeof(Triangle);
    size += textures * sizeof(Texture *);
    size += (s32) align16((u8 *) sizeof(Sprite));
    size += (s32) align16((u8 *) (header->frames * sizeof(Gfx *)));
    sprite = memAlloc(size, COLOUR_TEXTURES);
    if (sprite == NULL) {
        if (added) {
            gSpriteSlotCount--;
        }
        return NULL;
    }
    headSize = (s32) align16((u8 *) sizeof(Sprite));
    gSpriteTriangleNext = (Triangle *) (align16((u8 *) (header->frames * sizeof(Gfx *)))
                                        + (s32) sprite + headSize);
    gSpriteGfxNext = (Gfx *) ((u8 *) gSpriteTriangleNext + textures * (2 * sizeof(Triangle)));
    gSpriteVertexNext = (Vertex *) ((u8 *) gSpriteGfxNext + textures * (4 * sizeof(Gfx))
                                    + header->frames * sizeof(Gfx));
    sprite->textures = (Texture **) ((u8 *) gSpriteVertexNext + textures * (4 * sizeof(Vertex)));
    failed = FALSE;
    for (i = 0; i < textures; i++) {
        gTextureColour = COLOUR_SPRITE_TEXTURES;
        sprite->textures[i] = textureLoad(header->baseTexture + i);
        if (sprite->textures[i] == NULL) {
            failed = TRUE;
        }
        gTextureColour = COLOUR_TEXTURES;
        gTextureSharesPalette = TRUE;
    }
    gTextureSharesPalette = FALSE;
    if (failed) {
        for (i = 0; i < textures; i++) {
            if (sprite->textures[i] != NULL) {
                textureFree(sprite->textures[i]);
            }
        }
        if (added) {
            gSpriteSlotCount--;
        }
        memFree(sprite);
        return NULL;
    }
    sprite->textureCount = textures;                      /* loaded, this is the number of textures */
    sprite->frameCount = header->frames;    /* and this of frames */
    for (i = 0; i < header->frames; i++) {
        sprite->u.lists[i] = gSpriteGfxNext;
        spriteBuildFrame(header, sprite, i);
    }
    if (gSpriteSlotCount >= SPRITE_SLOTS) {
        testPrint("Error: Sprite table overflow!!\n");
        return NULL;
    }
    SPRITE_ID(slot) = id;
    SPRITE_AT(slot) = (s32) sprite;
    sprite->refCount = 1;
    return sprite;
}

/* @implements 0x8007C52C us spriteInSlot
   WHAT IT DOES: the sprite in a slot
   HOW: from gSpriteSlots
   WAITS: no
   entry: slot; exit: the sprite or 0 (unreached) */
Sprite *spriteInSlot(s32 slot) {
    Sprite *sprite;

    if (slot < 0 || slot >= gSpriteSlotCount) {
        return NULL;
    }
    sprite = (Sprite *) SPRITE_AT(slot);
    if (sprite == (Sprite *) NO_ID) {
        return NULL;
    }
    return sprite;
}

/* @implements 0x8007C57C us textureMemory
   WHAT IT DOES: how much memory a texture takes when it is loaded
   HOW: as textureLoad has it. Bug kept: whether it is packed, and the frames of one that is not, are read
   from the header of the texture looked at before
   WAITS: for the ROM
   entry: number; exit: bytes, 0 for a wrong number */
s32 textureMemory(s32 id) {
    s32 which;
    s32 offset;
    s32 size;
    s32 file;
    s32 frames;
    Texture *header;

    file = FILE_TEXTURES_3D;
    which = 0;
    if (id & ID_2D) {
        file = FILE_TEXTURES_2D;
        which = 1;
        id &= 0x7FFF;
    }
    if (id >= gTextureCounts[which] || id < 0) {
        return 0;
    }
    offset = gTextureTables[which][id];
    size = gTextureTables[which][id + 1] - offset;
    if (gTextureHeader->isCompressed) {
        romLoadPart(file, gTextureHeader, offset, TEXTURE_HEADER_BYTES);
        header = gTextureHeader;
        size = inflateSize((u8 *) (header + 1));
    }
    frames = TEXTURE_FRAMES(gTextureHeader) & 0xFFFF;
    return frames * FRAME_COMMANDS + size;
}

/* @implements 0x8007C660 us textureIsInSprite
   WHAT IT DOES: says whether any sprite uses a texture
   HOW: the first call reads every sprite's header and notes its textures
   WAITS: for the ROM
   entry: number; exit: 1 or 0 (unreached) */
s32 textureIsInSprite(s32 id) {
    s32 i;
    s32 j;
    s32 offset;
    s32 textures;
    SpriteHeader *header;

    if (id & ID_2D) {
        return FALSE;
    }
    if (gTextureInSprite == NULL) {
        gTextureInSprite = memAllocSafe(gTextureCounts[0], COLOUR_TEXTURES);
        for (i = 0; i < gTextureCounts[0]; i++) {
            gTextureInSprite[i] = FALSE;
        }
        for (i = 0; i < gSpriteCount; i++) {
            header = gSpriteHeader;
            offset = gSpriteTable[i];
            romLoadPart(FILE_SPRITES, header, offset, gSpriteTable[i + 1] - offset);
            textures = header->starts[header->frames];
            for (j = 0; j < textures; j++) {
                gTextureInSprite[header->baseTexture + j] = TRUE;
            }
        }
    }
    return gTextureInSprite[id];
}

/* @implements 0x8007C860 us textureIdInSlot
   WHAT IT DOES: the number of the texture in a slot
   HOW: from gTextureSlots
   WAITS: no
   entry: slot; exit: the number or -1 (unreached) */
s32 textureIdInSlot(s32 slot) {
    if (slot < 0 || slot >= gTextureSlotCount) {
        return NO_ID;
    }
    return TEXTURE_ID(slot);
}

/* @implements 0x8007C8A0 us spriteIdInSlot
   WHAT IT DOES: the number of the sprite in a slot
   HOW: from gSpriteSlots
   WAITS: no
   entry: slot; exit: the number or -1 (unreached) */
s32 spriteIdInSlot(s32 slot) {
    if (slot < 0 || slot >= gSpriteSlotCount) {
        return NO_ID;
    }
    return SPRITE_ID(slot);
}

/* @implements 0x8007C8E0 us spriteInfo
   WHAT IT DOES: a sprite's middle, frames, format and the memory its textures take
   HOW: loads its first texture for the format
   WAITS: for the ROM
   entry: number, where to put them; exit: those; 1, or 0 for a wrong number */
s32 spriteInfo(s32 id, s32 *x, s32 *y, s32 *frames, s32 *format, s32 *memory) {
    s32 offset;
    s32 size;
    s32 i;
    s32 j;
    SpriteHeader *header;
    Texture *texture;

    if (id < 0 || id >= gSpriteCount) {
none:
        *x = 0;
        *y = 0;
        *frames = 0;
        return FALSE;
    }
    offset = gSpriteTable[id];
    size = gSpriteTable[id + 1] - offset;
    header = gSpriteHeader;
    romLoadPart(FILE_SPRITES, header, offset, size);
    texture = textureLoad(header->starts[0] + header->baseTexture);
    if (texture == NULL) {
        goto none;
    }
    *format = texture->format & 0xF;
    textureFree(texture);
    *memory = 0;
    for (i = 0; i < header->frames; i++) {
        for (j = header->starts[i]; j < header->starts[i + 1]; j++) {
            *memory += textureMemory(header->baseTexture + j);
        }
    }
    *frames = header->frames;
    *x = header->x;
    *y = header->y;
    return TRUE;
}

/* @implements 0x8007CA68 us spriteFrameInfo
   WHAT IT DOES: the size of a sprite's frame and the memory its textures take
   HOW: the box around all its textures. A frame one past the last is let through, as in the original
   WAITS: for the ROM
   entry: number, frame, where to put them; exit: those, 0 for a wrong number */
void spriteFrameInfo(s32 id, s32 frame, s32 *width, s32 *height, s32 *memory) {
    s32 offset;
    s32 size;
    s32 i;
    s32 left;
    s32 right;
    s32 top;
    s32 bottom;
    s32 x;
    s32 y;
    s32 w;
    s32 h;
    SpriteHeader *header;
    Texture *texture;

    if (id < 0 || id >= gSpriteCount) {
        *width = 0;
        *height = 0;
        return;
    }
    offset = gSpriteTable[id];
    size = gSpriteTable[id + 1] - offset;
    header = gSpriteHeader;
    romLoadPart(FILE_SPRITES, header, offset, size);
    if (frame > header->frames) {
none:
        *width = 0;
        *height = 0;
        *memory = 0;
        return;
    }
    texture = textureLoad(header->starts[frame] + header->baseTexture);
    if (texture == NULL) {
        goto none;
    }
    *memory = textureMemory(header->starts[frame] + header->baseTexture);
    left = texture->spriteX - header->x;
    top = header->y - texture->spriteY;
    w = texture->width;
    h = texture->height;
    right = left + w;
    bottom = top - h;
    textureFree(texture);
    for (i = header->starts[frame] + 1; i < header->starts[frame + 1]; i++) {
        texture = textureLoad(header->baseTexture + i);
        if (texture == NULL) {
            goto none;
        }
        *memory += textureMemory(header->baseTexture + i);
        x = texture->spriteX - header->x;
        y = header->y - texture->spriteY;
        w = texture->width;
        h = texture->height;
        if (x < left) {
            left = x;
        }
        if (right < x + w) {
            right = x + w;
        }
        if (y - h < bottom) {
            bottom = y - h;
        }
        if (top < y) {
            top = y;
        }
        textureFree(texture);
    }
    *width = right - left;
    *height = top - bottom;
}

/* @implements 0x8007CCB0 us spriteFree
   WHAT IT DOES: takes back one use of a sprite; frees it and its textures after the last
   HOW: its slot becomes free
   WAITS: no
   entry: the sprite or 0; exit: gSpriteSlots */
void spriteFree(Sprite *sprite) {
    s32 i;
    s32 j;

    if (sprite == NULL) {
        testPrint("texFreeSprite: NULL sprite!!\n");
    } else {
        sprite->refCount--;
        if (sprite->refCount <= 0) {
            for (i = 0; i < gSpriteSlotCount; i++) {
                if (sprite == (Sprite *) SPRITE_AT(i)) {
                    for (j = 0; j < sprite->textureCount; j++) {
                        textureFree(sprite->textures[j]);
                    }
                    memFree(sprite);
                    SPRITE_ID(i) = NO_ID;
                    SPRITE_AT(i) = NO_ID;
                    return;
                }
            }
            testPrint("TEXSPR Error: Tryed to deallocate non-existent sprite!!\n");
        }
    }
}

/* @implements 0x8007CDC0 us spriteBuildFrame
   WHAT IT DOES: makes the display list, vertices and triangles of one frame of a sprite
   HOW: a rectangle for each texture; the vertices are loaded for five rectangles at a time
   WAITS: no
   entry: the ROM's sprite, the loaded one, frame; exit: the three gSprite...Next */
void spriteBuildFrame(SpriteHeader *header, Sprite *sprite, s32 frame) {
    s32 i;
    s32 end;
    s32 middleX;
    s32 middleY;
    s32 quad;
    s32 quads;
    s32 first;
    s32 x;
    s32 y;
    s32 width;
    s32 height;
    Texture *texture;
    Vertex *vertex;
    Vertex *vertices;
    Gfx *dlist;
    Triangle *triangle;

    middleX = header->x;
    middleY = header->y;
    i = header->starts[frame];
    end = header->starts[frame + 1];
    dlist = gSpriteGfxNext;
    vertex = gSpriteVertexNext;
    triangle = gSpriteTriangleNext;
    if (i < end) {
        texture = sprite->textures[i];
        sprite->drawFlags = (texture->flags & 0xFFFF) & 0x3B;
    }
    first = 0;
    quad = 0;
    while (i < end) {
        vertices = vertex;
        texture = sprite->textures[i];
        width = texture->width;
        height = texture->height;
        x = texture->spriteX - middleX;
        y = middleY - texture->spriteY;
        vertex->x = x;
        vertex->y = y - 1;
        vertex->z = 0;
        vertex->r = 255;
        vertex->g = 255;
        vertex->b = 255;
        vertex->a = 255;
        vertex++;
        vertex->x = x + width - 1;
        vertex->y = y - 1;
        vertex->z = 0;
        vertex->r = 255;
        vertex->g = 255;
        vertex->b = 255;
        vertex->a = 255;
        vertex++;
        vertex->x = x + width - 1;
        vertex->y = y - height;
        vertex->z = 0;
        vertex->r = 255;
        vertex->g = 255;
        vertex->b = 255;
        vertex->a = 255;
        vertex++;
        vertex->x = x;
        vertex->y = y - height;
        vertex->z = 0;
        vertex->r = 255;
        vertex->g = 255;
        vertex->b = 255;
        vertex->a = 255;
        vertex++;
        gSPShortList(dlist++, POINTER_TO_PHYSICAL(texture->cmd), texture->cmdCount);
        if (quad == 0) {
            quads = end - i;
            if (quads > 5) {
                quads = 5;
            }
            gSpriteVertices(dlist++, POINTER_TO_PHYSICAL(vertices), quads * 4);
        }
        gSpriteTriangles(dlist++, POINTER_TO_PHYSICAL(triangle), 2);
        triangle->vi.s.flags = 0x40;
        triangle->vi.s.vi0 = first + 3;
        triangle->vi.s.vi1 = first + 2;
        triangle->vi.s.vi2 = first + 1;
        triangle->u0 = (width - 1) << 5;
        triangle->v0 = (height - 1) << 5;
        triangle->u1 = (width - 1) << 5;
        triangle->v1 = 0;
        triangle->u2 = 1;
        triangle->v2 = 0;
        triangle++;
        triangle->vi.s.flags = 0x40;
        triangle->vi.s.vi0 = first + 4;
        triangle->vi.s.vi1 = first + 3;
        triangle->vi.s.vi2 = first + 1;
        triangle->u0 = 1;
        triangle->v0 = (height - 1) << 5;
        triangle->u1 = (width - 1) << 5;
        triangle->v1 = (height - 1) << 5;
        triangle->u2 = 1;
        triangle->v2 = 0;
        triangle++;
        first += 4;
        quad++;
        i++;
        if (quad >= 5) {
            quad = 0;
            first = 0;
        }
    }
    gDPPipeSync(dlist++);
    gImmp1(dlist++, G_ENDDL, 0);
    gSpriteGfxNext = dlist;
    gSpriteVertexNext = vertex;
    gSpriteTriangleNext = triangle;
}
