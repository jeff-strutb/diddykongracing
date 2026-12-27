/* texturecommands.c: the commands that bind a texture's picture, made once for each frame when the
 * texture is loaded.
 */
#include "game.h"
#include "textures.h"

#define LARGEST_REPEAT 6                /* log2 of the longest side that repeats, */
#define LARGEST_LONG 9                  /* and of a texture with TEX_REPEAT_LONG */

/* the log2 of a side of 2, 4, ... 1 << largest texels, 0 for any other */
static s32 sideMask(s32 side, s32 largest) {
    s32 i;

    for (i = 1; i <= largest; i++) {
        if (side == 1 << i) {
            return i;
        }
    }
    return 0;
}

/* @implements 0x8007D0F4 us textureMakeCommands
   WHAT IT DOES: makes the commands that bind one frame of a texture
   HOW: a side of 2, 4, ... 64 texels repeats unless its flag says no, any other is clamped. What has
   an alpha is drawn translucent, of the colour formats only the kinds 0 and 2
   WAITS: no
   entry: the frame, room for TEXTURE_COMMANDS; exit: the commands; cmd, cmdCount and flags of the frame */
void textureMakeCommands(Texture *texture, Gfx *cmd) {
    s32 maskS;
    s32 maskT;
    s32 largest;
    s32 format;
    s32 kind;

    largest = texture->flags & TEX_REPEAT_LONG ? LARGEST_LONG : LARGEST_REPEAT;
    maskS = texture->flags & TEX_CLAMP_S ? 0 : sideMask(texture->width, largest);
    maskT = texture->flags & TEX_CLAMP_T ? 0 : sideMask(texture->height, largest);
    texture->cmd = cmd;
    gxBindTexture(cmd++, 0, texture->image, 0, 0, maskS ? GX_TX_WRAP : GX_TX_CLAMP, maskT ? GX_TX_WRAP : GX_TX_CLAMP,
                  maskS, maskT, 0, 0, 0, 0, texture->width, texture->height);
    texture->cmdCount = cmd - texture->cmd;
    format = TEX_FORMAT(texture);
    kind = TEX_KIND(texture);
    if (format == TEX_IA16 || format == TEX_IA8 || format == TEX_IA4) {
        texture->flags |= TEX_TRANSLUCENT;
    }
    if ((format == TEX_RGBA32 || format == TEX_RGBA16) && (kind == KIND_0 || kind == KIND_2)) {
        texture->flags |= TEX_TRANSLUCENT;
    }
}
