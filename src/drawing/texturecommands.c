/* texturecommands.c: the commands that load a texture into the RDP's texture memory, made once for
 * each frame when the texture is loaded.
 */
#include "game.h"

/* a texture's format, the low 4 bits */
#define TEX_RGBA32 0
#define TEX_RGBA16 1
#define TEX_I8 2
#define TEX_I4 3
#define TEX_IA16 4
#define TEX_IA8 5
#define TEX_IA4 6
#define TEX_CI4 7

/* the high 4 bits: 0 and 2 are drawn translucent */
#define KIND_0 0
#define KIND_2 2

/* a texture's flags */
#define TEX_TRANSLUCENT 0x4
#define TEX_PALETTE 0x20
#define TEX_CLAMP_S 0x40
#define TEX_CLAMP_T 0x80
#define TEX_LINES_TURNED 0x400          /* the file has every second line's words exchanged already */

#define G_IM_FMT_CI 2
#define G_IM_FMT_I 4
#define G_IM_SIZ_4b 0
#define G_IM_SIZ_32b 3
#define G_TX_CLAMP 2
#define G_TX_LOADTILE 7
#define G_TX_RENDERTILE 0

/* The words of a line and what the RDP's line counter goes up by, 1 / words in 1.11 fixed */
#define LINE_WORDS(width, bytes) MAX(1, (width) * (bytes) / 8)
#define DXT(width, bytes) ((2048 + LINE_WORDS(width, bytes) - 1) / LINE_WORDS(width, bytes))
#define TILE_LINE(width, bytes) (((width) * (bytes) + 7) >> 3)
#define LINE_WORDS_4B(width) ((width) / 16)
#define DXT_4B(width) ((2048 + LINE_WORDS_4B(width) - 1) / LINE_WORDS_4B(width))

/* Seven commands: load the texels as one block, then describe them; loadSize: 16 or 32 bits */
#define gLoadTexture(pkt, texels, format, loadSize, size, line, lrs, dxt, w, h)                      \
{                                                                                                    \
    gDPSetTextureImage(pkt, format, loadSize, 1, texels);                                            \
    gDPSetTile(pkt, format, loadSize, 0, 0, G_TX_LOADTILE, 0, cmT, maskT, 0, cmS, maskS, 0);         \
    gDPLoadSync(pkt);                                                                                \
    gDPLoadBlock(pkt, G_TX_LOADTILE, 0, 0, lrs, dxt);                                                \
    gDPPipeSync(pkt);                                                                                \
    gDPSetTile(pkt, format, size, line, 0, G_TX_RENDERTILE, 0, cmT, maskT, 0, cmS, maskS, 0);        \
    gDPSetTileSize(pkt, G_TX_RENDERTILE, 0, 0, ((w) - 1) << 2, ((h) - 1) << 2);                      \
}

/* Six commands: the 16 colours of a palette */
#define gLoadPalette(pkt, colours)                                                                   \
{                                                                                                    \
    gDPSetTextureImage(pkt, G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, colours);                                \
    gDPTileSync(pkt);                                                                                \
    gDPSetTile(pkt, 0, 0, 0, 256, G_TX_LOADTILE, 0, 0, 0, 0, 0, 0, 0);                               \
    gDPLoadSync(pkt);                                                                                \
    gDPLoadTLUTCmd(pkt, G_TX_LOADTILE, 15);                                                          \
    gDPPipeSync(pkt);                                                                                \
}

#define TEXELS OS_K0_TO_PHYSICAL(texture + 1)

extern u8 *gPalettes;

u8 *paletteAddress(s16 offset);

/* @implements 0x8007D0F4 us textureMakeCommands
   WHAT IT DOES: makes the commands that load one frame of a texture
   HOW: by its format. A side of 2, 4, ... 64 texels repeats, any other is clamped. When the file's lines
   are not turned yet the RDP turns them while it loads
   WAITS: no
   entry: the frame, room for the commands; exit: the commands; cmd, cmdCount and flags of the frame */
void textureMakeCommands(Texture *texture, Gfx *cmd) {
    s32 format;
    s32 kind;
    s32 width;
    s32 height;
    s32 cmS;
    s32 cmT;
    s32 maskS;
    s32 maskT;
    s32 clampS;
    s32 clampT;
    s32 side;
    s32 i;
    u8 *palette;
    Gfx *dlist;

    dlist = cmd;
    texture->cmd = cmd;
    format = texture->format & 0xF;
    kind = (texture->format >> 4) & 0xF;
    height = texture->height & 0xFF;
    width = texture->width & 0xFF;
    side = 1;
    maskS = 1;
    maskT = 1;
    clampS = TRUE;
    clampT = TRUE;
    for (i = 0; i < 7; i++) {
        if (side < width) {
            maskS = i + 1;
        } else if (side == width) {
            clampS = FALSE;
        }
        if (side < height) {
            maskT = i + 1;
        } else if (side == height) {
            clampT = FALSE;
        }
        side <<= 1;
    }
    if (clampS || (texture->flags & TEX_CLAMP_S)) {
        cmS = G_TX_CLAMP;
        maskS = 0;
    } else {
        cmS = 0;
    }
    if (clampT || (texture->flags & TEX_CLAMP_T)) {
        cmT = G_TX_CLAMP;
        maskT = 0;
    } else {
        cmT = 0;
    }
    if (!(texture->flags & TEX_LINES_TURNED)) {
        if (format == TEX_RGBA32) {
            gLoadTexture(dlist++, TEXELS, G_IM_FMT_RGBA, G_IM_SIZ_32b, G_IM_SIZ_32b, TILE_LINE(width, 2),
                         width * height - 1, DXT(width, 4), width, height);
            if (kind == KIND_0 || kind == KIND_2) {
                texture->flags |= TEX_TRANSLUCENT;
            }
        }
        if (format == TEX_RGBA16) {
            gLoadTexture(dlist++, TEXELS, G_IM_FMT_RGBA, G_IM_SIZ_16b, G_IM_SIZ_16b, TILE_LINE(width, 2),
                         width * height - 1, DXT(width, 2), width, height);
            if (kind == KIND_0 || kind == KIND_2) {
                texture->flags |= TEX_TRANSLUCENT;
            }
        }
        if (format == TEX_CI4) {
            palette = paletteAddress(texture->tlutOffset);
            gLoadTexture(dlist++, TEXELS, G_IM_FMT_CI, G_IM_SIZ_16b, G_IM_SIZ_4b, ((width >> 1) + 7) >> 3,
                         ((width * height + 3) >> 2) - 1, DXT_4B(width), width, height);
            gLoadPalette(dlist++, palette);
            texture->flags |= TEX_PALETTE;
            if (kind == KIND_0 || kind == KIND_2) {
                texture->flags |= TEX_TRANSLUCENT;
            }
        }
        if (format == TEX_IA16) {
            gLoadTexture(dlist++, TEXELS, G_IM_FMT_IA, G_IM_SIZ_16b, G_IM_SIZ_16b, TILE_LINE(width, 2),
                         width * height - 1, DXT(width, 2), width, height);
            texture->flags |= TEX_TRANSLUCENT;
        }
        if (format == TEX_IA8) {
            gLoadTexture(dlist++, TEXELS, G_IM_FMT_IA, G_IM_SIZ_16b, G_IM_SIZ_8b, TILE_LINE(width, 1),
                         ((width * height + 1) >> 1) - 1, DXT(width, 1), width, height);
            texture->flags |= TEX_TRANSLUCENT;
        }
        if (format == TEX_IA4) {
            gLoadTexture(dlist++, TEXELS, G_IM_FMT_IA, G_IM_SIZ_16b, G_IM_SIZ_4b, ((width >> 1) + 7) >> 3,
                         ((width * height + 3) >> 2) - 1, DXT_4B(width), width, height);
            texture->flags |= TEX_TRANSLUCENT;
        }
        if (format == TEX_I8) {
            gLoadTexture(dlist++, TEXELS, G_IM_FMT_I, G_IM_SIZ_16b, G_IM_SIZ_8b, TILE_LINE(width, 1),
                         ((width * height + 1) >> 1) - 1, DXT(width, 1), width, height);
        }
        if (format == TEX_I4) {
            gLoadTexture(dlist++, TEXELS, G_IM_FMT_I, G_IM_SIZ_16b, G_IM_SIZ_4b, ((width >> 1) + 7) >> 3,
                         ((width * height + 3) >> 2) - 1, DXT_4B(width), width, height);
        }
        texture->cmdCount = dlist - texture->cmd;
    } else {
        if (format == TEX_RGBA32) {
            gLoadTexture(dlist++, TEXELS, G_IM_FMT_RGBA, G_IM_SIZ_32b, G_IM_SIZ_32b, TILE_LINE(width, 2),
                         width * height - 1, 0, width, height);
            if (kind == KIND_0 || kind == KIND_2) {
                texture->flags |= TEX_TRANSLUCENT;
            }
        }
        if (format == TEX_RGBA16) {
            gLoadTexture(dlist++, TEXELS, G_IM_FMT_RGBA, G_IM_SIZ_16b, G_IM_SIZ_16b, TILE_LINE(width, 2),
                         width * height - 1, 0, width, height);
            if (kind == KIND_0 || kind == KIND_2) {
                texture->flags |= TEX_TRANSLUCENT;
            }
        }
        if (format == TEX_CI4) {
            palette = paletteAddress(texture->tlutOffset);
            gLoadTexture(dlist++, TEXELS, G_IM_FMT_CI, G_IM_SIZ_16b, G_IM_SIZ_4b, ((width >> 1) + 7) >> 3,
                         ((width * height + 3) >> 2) - 1, 0, width, height);
            gLoadPalette(dlist++, palette);
            texture->flags |= TEX_PALETTE;
            if (kind == KIND_0 || kind == KIND_2) {
                texture->flags |= TEX_TRANSLUCENT;
            }
        }
        if (format == TEX_IA16) {
            gLoadTexture(dlist++, TEXELS, G_IM_FMT_IA, G_IM_SIZ_16b, G_IM_SIZ_16b, TILE_LINE(width, 2),
                         width * height - 1, 0, width, height);
            texture->flags |= TEX_TRANSLUCENT;
        }
        if (format == TEX_IA8) {
            gLoadTexture(dlist++, TEXELS, G_IM_FMT_IA, G_IM_SIZ_16b, G_IM_SIZ_8b, TILE_LINE(width, 1),
                         ((width * height + 1) >> 1) - 1, 0, width, height);
            texture->flags |= TEX_TRANSLUCENT;
        }
        if (format == TEX_IA4) {
            gLoadTexture(dlist++, TEXELS, G_IM_FMT_IA, G_IM_SIZ_16b, G_IM_SIZ_4b, ((width >> 1) + 7) >> 3,
                         ((width * height + 3) >> 2) - 1, 0, width, height);
            texture->flags |= TEX_TRANSLUCENT;
        }
        if (format == TEX_I8) {
            gLoadTexture(dlist++, TEXELS, G_IM_FMT_I, G_IM_SIZ_16b, G_IM_SIZ_8b, TILE_LINE(width, 1),
                         ((width * height + 1) >> 1) - 1, 0, width, height);
        }
        if (format == TEX_I4) {
            gLoadTexture(dlist++, TEXELS, G_IM_FMT_I, G_IM_SIZ_16b, G_IM_SIZ_4b, ((width >> 1) + 7) >> 3,
                         ((width * height + 3) >> 2) - 1, 0, width, height);
        }
        texture->cmdCount = dlist - texture->cmd;
    }
}

/* @implements 0x8007EF64 us paletteAddress
   WHAT IT DOES: where a palette is in memory
   HOW: from the start of gPalettes
   WAITS: no
   entry: a texture's tlutOffset; exit: the address */
u8 *paletteAddress(s16 offset) {
    return offset + gPalettes;
}
