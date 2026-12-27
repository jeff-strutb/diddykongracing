/* textures.h: the pictures as the pack holds them, for the converter and for drawing/. Texture
 * itself, which everyone draws with, is in game.h.
 *
 * PACK_TEXTURE_2D and PACK_TEXTURE_3D: Texture[frames], all frames of one size and format, each with
 * its image; refCount, cmdCount and cmd are left for textureLoad.
 * PACK_SPRITE: SpriteHeader.
 * PACK_SCREEN: DkrImage, 320 by 240. The cartridge has none.
 */
#ifndef TEXTURES_H
#define TEXTURES_H
#include "game.h"

#define ID_2D 0x8000                    /* in a texture's number: one of PACK_TEXTURE_2D */

/* Texture.format: the texels' format in the low 4 bits. No texture of the game is colour-indexed */
#define TEX_RGBA32 0
#define TEX_RGBA16 1
#define TEX_I8 2
#define TEX_I4 3
#define TEX_IA16 4
#define TEX_IA8 5
#define TEX_IA4 6
#define TEX_FORMAT(texture) ((texture)->format & 0xF)
/* the high 4 bits: 0 and 2 are drawn translucent */
#define TEX_KIND(texture) ((texture)->format >> 4)
#define KIND_0 0
#define KIND_2 2

/* Texture.flags; the low ones say how it is drawn, as the callers' flags do (textures.c) */
#define TEX_TRANSLUCENT 0x4
#define TEX_CUT_OUT 0x10                /* of a sprite: what is clear is not drawn */
#define TEX_CLAMP_S 0x40
#define TEX_CLAMP_T 0x80
#define TEX_REPEAT_LONG 0x200           /* sides of 128 texels and more repeat too: none of the cartridge's */

#define TEXTURE_FRAMES(texture) ((texture)->frames >> 8)
#define TEXTURE_COMMANDS 3              /* of a frame's list: one binding (gbi.h) */

/* A sprite: each frame is made of several textures */
typedef struct SpriteHeader {
    s16 baseTexture;            /* the number of its first texture, one of PACK_TEXTURE_3D */
    s16 frames;
    s16 x;                      /* the middle */
    s16 y;
    u8 starts[];                /* each frame's first texture; one more for the end */
} SpriteHeader;

#endif
