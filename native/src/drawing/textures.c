/* textures.c: textures and sprites: loaded once and counted, and the display lists that choose how
 * the triangles after them are drawn.
 */
#include "game.h"
#include "textures.h"

#define COLOUR_TEXTURES 0xFF00FFFF
#define COLOUR_SPRITE_TEXTURES 0x00FF0163

#define NO_ID -1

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

/* each way to draw is a list of two commands */
#define gDrawMode(pkt, mode) gSPShortList(pkt, mode, 2)

#define SPRITE_MODES 8
#define SPRITE_COMMANDS 3               /* at most for each texture of a sprite: it, vertices, triangles */
#define QUADS 5                         /* rectangles whose vertices are loaded together */
#define ALIGN16(n) (((n) + 15) & ~(size_t) 15)

/* The lists of what is loaded; a place is free when its number is NO_ID. There are as many places as
 * there are textures and sprites, so there is always one */
typedef struct TextureSlot {
    s32 id;
    Texture *texture;
} TextureSlot;

typedef struct SpriteSlot {
    s32 id;
    Sprite *sprite;
} SpriteSlot;

extern TextureSlot *gTextureSlots;
extern s32 gTextureSlotCount;
extern s32 gTextureCounts[2];           /* of PACK_TEXTURE_3D, of PACK_TEXTURE_2D */
extern SpriteSlot *gSpriteSlots;
extern s32 gSpriteCount;
extern s32 gSpriteSlotCount;
extern Vertex *gSpriteVertexNext;       /* where the sprite in the making goes on */
extern Gfx *gSpriteGfxNext;
extern Triangle *gSpriteTriangleNext;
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

/* @implements 0x8007AC70 us texturesInit
   WHAT IT DOES: makes the lists of loaded textures and sprites
   HOW: with a place for everything there is
   WAITS: no
   entry: nothing; exit: all of them */
void texturesInit(void) {
    gTextureCounts[0] = packCount(PACK_TEXTURE_3D);
    gTextureCounts[1] = packCount(PACK_TEXTURE_2D);
    gTextureSlots = memAllocSafe((gTextureCounts[0] + gTextureCounts[1]) * sizeof(TextureSlot), COLOUR_TEXTURES);
    gTextureSlotCount = 0;
    gSpriteCount = packCount(PACK_SPRITE);
    gSpriteSlots = memAllocSafe(gSpriteCount * sizeof(SpriteSlot), COLOUR_TEXTURES);
    gSpriteSlotCount = 0;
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

/* the record of a texture, NULL when there is none of that number */
static const Texture *textureRecord(s32 id) {
    s32 number;

    number = id & ~ID_2D;
    if (number < 0 || number >= gTextureCounts[id & ID_2D ? 1 : 0]) {
        return NULL;
    }
    return packFile(id & ID_2D ? PACK_TEXTURE_2D : PACK_TEXTURE_3D, number);
}

/* @implements 0x8007AE74 us textureLoad
   WHAT IT DOES: loads a texture with all its frames, or counts one more user of a loaded one
   HOW: a copy of its record with, behind the frames, the commands that bind each
   WAITS: no
   entry: number, with ID_2D one of PACK_TEXTURE_2D; exit: the texture, NULL when there is none of that
   number */
Texture *textureLoad(s32 id) {
    const Texture *record;
    Texture *texture;
    Gfx *commands;
    s32 slot;
    s32 count;
    s32 i;

    id &= 0xFFFF;
    slot = gTextureSlotCount;
    for (i = 0; i < gTextureSlotCount; i++) {
        if (id == gTextureSlots[i].id) {
            texture = gTextureSlots[i].texture;
            texture->refCount++;
            return texture;
        }
        if (gTextureSlots[i].id == NO_ID) {
            slot = i;
        }
    }
    record = textureRecord(id);
    if (record == NULL) {
        return NULL;
    }
    if (slot == gTextureSlotCount) {
        gTextureSlotCount++;
    }
    count = TEXTURE_FRAMES(record);
    texture = memAlloc(count * (sizeof(Texture) + TEXTURE_COMMANDS * sizeof(Gfx)), gTextureColour);
    memcpy(texture, record, count * sizeof(Texture));
    commands = (Gfx *) (texture + count);
    for (i = 0; i < count; i++) {
        textureMakeCommands(&texture[i], commands + i * TEXTURE_COMMANDS);
    }
    texture->refCount = 1;
    gTextureSlots[slot].id = id;
    gTextureSlots[slot].texture = texture;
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
        return;
    }
    texture->refCount--;
    if (texture->refCount <= 0) {
        for (i = 0; i < gTextureSlotCount; i++) {
            if (texture == gTextureSlots[i].texture) {
                memFree(texture);
                gTextureSlots[i].id = NO_ID;
                gTextureSlots[i].texture = NULL;
                return;
            }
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
   HOW: a texture is the array of its frames; past the end it is the last
   WAITS: no
   entry: the texture, frame << 16; exit: the frame */
Texture *textureFrame(Texture *texture, s32 frame) {
    if (frame > 0) {
        if (frame < texture->frames << 8) {
            texture += frame >> 16;
        } else {
            texture += TEXTURE_FRAMES(texture) - 1;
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
    s32 mode;

    changed = gDrawFlagsUnknown;
    if (texture != NULL) {
        if (frame != 0 && frame < texture->frames << 8) {
            texture += frame >> 16;
        }
        flags |= texture->flags;
        if (texture != gDrawTexture) {
            gSPShortList((*dlist)++, texture->cmd, texture->cmdCount);
            gDrawTexture = texture;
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
                gDrawMode((*dlist)++, gPlainModes[flags & ~DRAW_BIT_11]);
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
   WHAT IT DOES: sets a texture whose upper half is one picture and whose lower half another, drawn
   together
   HOW: binds each half, 64 by 16 or 32 by 32 texels, to a slot of its own; both repeat
   WAITS: no
   entry: the display list, the texture, flags, frame << 16; exit: the display list */
void textureSetTwoLayers(Gfx **dlist, Texture *texture, s32 flags, s32 frame) {
    if (frame != 0 && frame < texture->frames << 8) {
        texture += frame >> 16;
    }
    if (texture->width == 64) {
        gxBindTexture((*dlist)++, 1, texture->image, 0, 0, GX_TX_WRAP, GX_TX_WRAP, 6, 4, 0, 0, 0, 0, 64, 16);
        gxBindTexture((*dlist)++, 0, texture->image, 0, 16, GX_TX_WRAP, GX_TX_WRAP, 6, 4, 0, 0, 0, 0, 64, 16);
    } else {
        gxBindTexture((*dlist)++, 1, texture->image, 0, 0, GX_TX_WRAP, GX_TX_WRAP, 5, 5, 0, 0, 0, 0, 32, 32);
        gxBindTexture((*dlist)++, 0, texture->image, 0, 32, GX_TX_WRAP, GX_TX_WRAP, 5, 5, 0, 0, 0, 0, 32, 32);
    }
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
   HOW: writes only what differs from what was set last. There are eight ways of its own; with
   DRAW_BIT_3 it is one of the first eight of the textures', which lie behind them on the cartridge
   WAITS: no
   entry: the display list, flags; exit: the display list */
void spriteSetFlags(Gfx **dlist, s32 flags) {
    s32 mode;

    if (flags != gDrawFlags || gDrawFlagsUnknown) {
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
                mode = flags & 0xF;
                if (mode >= SPRITE_MODES) {
                    gDrawMode((*dlist)++, gTextureModes[mode - SPRITE_MODES]);
                } else {
                    gDrawMode((*dlist)++, gSpriteModes[mode]);
                }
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
   sprite
   WAITS: no
   entry: number, a value nothing reads; exit: the sprite or 0 */
Sprite *spriteLoad(s32 id, s32 unused) {
    const SpriteHeader *header;
    Sprite *sprite;
    size_t lists;
    size_t textures;
    size_t triangles;
    size_t commands;
    size_t vertices;
    s32 slot;
    s32 count;
    s32 i;

    if (id < 0 || id >= gSpriteCount) {
        return NULL;
    }
    slot = gSpriteSlotCount;
    for (i = 0; i < gSpriteSlotCount; i++) {
        if (id == gSpriteSlots[i].id) {
            sprite = gSpriteSlots[i].sprite;
            sprite->refCount++;
            return sprite;
        }
        if (gSpriteSlots[i].id == NO_ID) {
            slot = i;
        }
    }
    if (slot == gSpriteSlotCount) {
        gSpriteSlotCount++;
    }
    header = packFile(PACK_SPRITE, id);
    count = header->starts[header->frames];
    lists = ALIGN16(sizeof(Sprite));                /* where each part begins */
    textures = lists + ALIGN16(header->frames * sizeof(Gfx *));
    triangles = textures + ALIGN16(count * sizeof(Texture *));
    commands = triangles + ALIGN16(count * 2 * sizeof(Triangle));
    vertices = commands + ALIGN16((count * SPRITE_COMMANDS + header->frames) * sizeof(Gfx));
    sprite = memAlloc(vertices + count * 4 * sizeof(Vertex), COLOUR_TEXTURES);
    sprite->lists = (Gfx **) ((u8 *) sprite + lists);
    sprite->textures = (Texture **) ((u8 *) sprite + textures);
    gSpriteTriangleNext = (Triangle *) ((u8 *) sprite + triangles);
    gSpriteGfxNext = (Gfx *) ((u8 *) sprite + commands);
    gSpriteVertexNext = (Vertex *) ((u8 *) sprite + vertices);
    gTextureColour = COLOUR_SPRITE_TEXTURES;
    for (i = 0; i < count; i++) {
        sprite->textures[i] = textureLoad(header->baseTexture + i);
    }
    gTextureColour = COLOUR_TEXTURES;
    sprite->textureCount = count;
    sprite->frameCount = header->frames;
    for (i = 0; i < header->frames; i++) {
        sprite->lists[i] = gSpriteGfxNext;
        spriteBuildFrame(header, sprite, i);
    }
    gSpriteSlots[slot].id = id;
    gSpriteSlots[slot].sprite = sprite;
    sprite->refCount = 1;
    return sprite;
}

/* @implements 0x8007C57C us textureMemory
   WHAT IT DOES: how much memory a texture takes
   HOW: its record's size, with its pictures
   WAITS: no
   entry: number; exit: bytes, 0 for a wrong number */
s32 textureMemory(s32 id) {
    if (textureRecord(id) == NULL) {
        return 0;
    }
    return packSize(id & ID_2D ? PACK_TEXTURE_2D : PACK_TEXTURE_3D, id & ~ID_2D);
}

/* @implements 0x8007C8E0 us spriteInfo
   WHAT IT DOES: a sprite's middle, frames, format and the memory its textures take
   HOW: the format is its first texture's
   WAITS: no
   entry: number, where to put them; exit: those; 1, or 0 for a wrong number */
s32 spriteInfo(s32 id, s32 *x, s32 *y, s32 *frames, s32 *format, s32 *memory) {
    const SpriteHeader *header;
    const Texture *texture;
    s32 i;

    if (id < 0 || id >= gSpriteCount) {
        *x = 0;
        *y = 0;
        *frames = 0;
        return FALSE;
    }
    header = packFile(PACK_SPRITE, id);
    texture = packFile(PACK_TEXTURE_3D, header->starts[0] + header->baseTexture);
    *format = TEX_FORMAT(texture);
    *memory = 0;
    for (i = header->starts[0]; i < header->starts[header->frames]; i++) {
        *memory += textureMemory(header->baseTexture + i);
    }
    *frames = header->frames;
    *x = header->x;
    *y = header->y;
    return TRUE;
}

/* @implements 0x8007CA68 us spriteFrameInfo
   WHAT IT DOES: the size of a sprite's frame and the memory its textures take
   HOW: the box around all its textures
   WAITS: no
   entry: number, frame, where to put them; exit: those, 0 for a wrong number */
void spriteFrameInfo(s32 id, s32 frame, s32 *width, s32 *height, s32 *memory) {
    const SpriteHeader *header;
    const Texture *texture;
    s32 left;
    s32 right;
    s32 top;
    s32 bottom;
    s32 x;
    s32 y;
    s32 i;

    *width = 0;
    *height = 0;
    *memory = 0;
    if (id < 0 || id >= gSpriteCount) {
        return;
    }
    header = packFile(PACK_SPRITE, id);
    if (frame < 0 || frame >= header->frames || header->starts[frame] >= header->starts[frame + 1]) {
        return;
    }
    left = right = top = bottom = 0;
    for (i = header->starts[frame]; i < header->starts[frame + 1]; i++) {
        texture = packFile(PACK_TEXTURE_3D, header->baseTexture + i);
        *memory += textureMemory(header->baseTexture + i);
        x = texture->spriteX - header->x;
        y = header->y - texture->spriteY;
        if (i == header->starts[frame]) {
            left = x;
            right = x + texture->width;
            top = y;
            bottom = y - texture->height;
        }
        left = MIN(left, x);
        right = MAX(right, x + texture->width);
        top = MAX(top, y);
        bottom = MIN(bottom, y - texture->height);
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
        return;
    }
    sprite->refCount--;
    if (sprite->refCount <= 0) {
        for (i = 0; i < gSpriteSlotCount; i++) {
            if (sprite == gSpriteSlots[i].sprite) {
                for (j = 0; j < sprite->textureCount; j++) {
                    textureFree(sprite->textures[j]);
                }
                memFree(sprite);
                gSpriteSlots[i].id = NO_ID;
                gSpriteSlots[i].sprite = NULL;
                return;
            }
        }
    }
}

/* a white corner of a sprite */
static void spriteCorner(Vertex *vertex, s32 x, s32 y) {
    vertex->x = x;
    vertex->y = y;
    vertex->z = 0;
    vertex->r = 255;
    vertex->g = 255;
    vertex->b = 255;
    vertex->a = 255;
}

/* @implements 0x8007CDC0 us spriteBuildFrame
   WHAT IT DOES: makes the display list, vertices and triangles of one frame of a sprite
   HOW: a rectangle for each texture; the vertices are loaded for five rectangles at a time, each time
   behind the one of the sprite's place
   WAITS: no
   entry: the sprite's header, the loaded one, frame; exit: the three gSprite...Next */
void spriteBuildFrame(const SpriteHeader *header, Sprite *sprite, s32 frame) {
    s32 i;
    s32 end;
    s32 quad;
    s32 first;
    s32 x;
    s32 y;
    s32 width;
    s32 height;
    Texture *texture;
    Vertex *vertex;
    Gfx *dlist;
    Triangle *triangle;

    i = header->starts[frame];
    end = header->starts[frame + 1];
    dlist = gSpriteGfxNext;
    vertex = gSpriteVertexNext;
    triangle = gSpriteTriangleNext;
    if (i < end) {
        sprite->drawFlags = sprite->textures[i]->flags & 0x3B;
    }
    quad = 0;
    for (; i < end; i++) {
        texture = sprite->textures[i];
        width = texture->width;
        height = texture->height;
        x = texture->spriteX - header->x;
        y = header->y - texture->spriteY;
        gSPShortList(dlist++, texture->cmd, texture->cmdCount);
        if (quad == 0) {
            gSPMoreVertices(dlist++, vertex, MIN(end - i, QUADS) * 4);
        }
        spriteCorner(vertex++, x, y - 1);
        spriteCorner(vertex++, x + width - 1, y - 1);
        spriteCorner(vertex++, x + width - 1, y - height);
        spriteCorner(vertex++, x, y - height);
        gSPTriangles(dlist++, triangle, 2, TRUE);
        first = quad * 4;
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
        quad++;
        if (quad >= QUADS) {
            quad = 0;
        }
    }
    gSPEndDisplayList(dlist++);
    gSpriteGfxNext = dlist;
    gSpriteVertexNext = vertex;
    gSpriteTriangleNext = triangle;
}
