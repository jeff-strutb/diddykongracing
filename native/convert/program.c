/* program.c: the display lists of the program's own data made native (include/gbi.h), the sum
 * of the cartridge's bytes, and whether every variable marked CONVERTED has been set.
 *
 * A command there is two words, those of the console's Fast3D as this game uses it. Each has
 * one native command of the same meaning, so a table of pieces of lists (gTextureModes) keeps
 * its places. None of these lists loads a picture or names an address. */
#include "convert.h"
#include "dkr_syms.h"

/* the commands' names, by their first byte */
enum {
    OP_NOP = 0x00, OP_CLEAR_GEOMETRY = 0xB6, OP_SET_GEOMETRY = 0xB7, OP_END = 0xB8, OP_OTHERMODE_L = 0xB9,
    OP_OTHERMODE_H = 0xBA, OP_TEXTURE = 0xBB, OP_MOVE_WORD = 0xBC, OP_LOAD_SYNC = 0xE6, OP_PIPE_SYNC = 0xE7,
    OP_TILE_SYNC = 0xE8, OP_SET_PRIM_DEPTH = 0xEE, OP_SET_OTHERMODE = 0xEF, OP_FILL_COLOUR = 0xF7,
    OP_FOG_COLOUR = 0xF8, OP_BLEND_COLOUR = 0xF9, OP_PRIM_COLOUR = 0xFA, OP_ENV_COLOUR = 0xFB, OP_COMBINE = 0xFC
};

#define FILES 50
#define ROM_FIRST 0xDCE60       /* where dkr_romdata begins */
#define WORD_CLIP 0x04          /* the clip ratio, which the drawer has no need of */

void conv_command(Gfx *to, u32 address) {
    u32 w0;
    u32 w1;

    w0 = dkr_data_word(address);
    w1 = dkr_data_word(address + 4);
    switch (w0 >> 24) {
    case OP_NOP:
        if (w0 != 0 || w1 != 0) {
            conv_stop("the list at %08X has a command not known, %08X %08X", address, w0, w1);
        }
        gSPNoOp(to);
        break;
    case OP_LOAD_SYNC:
    case OP_PIPE_SYNC:
    case OP_TILE_SYNC:
        gDPPipeSync(to);
        break;
    case OP_MOVE_WORD:
        if ((w0 & 0xFF) != WORD_CLIP) {
            conv_stop("the list at %08X sets a word not known, %08X %08X", address, w0, w1);
        }
        gSPNoOp(to);
        break;
    case OP_SET_GEOMETRY:
        gSPSetGeometryMode(to, w1);
        break;
    case OP_CLEAR_GEOMETRY:
        gSPClearGeometryMode(to, w1);
        break;
    case OP_END:
        gSPEndDisplayList(to);
        break;
    case OP_OTHERMODE_L:
        gSPSetOtherMode(to, G_SETOTHERMODE_L, (w0 >> 8) & 0xFF, w0 & 0xFF, w1);
        break;
    case OP_OTHERMODE_H:
        gSPSetOtherMode(to, G_SETOTHERMODE_H, (w0 >> 8) & 0xFF, w0 & 0xFF, w1);
        break;
    case OP_SET_OTHERMODE:
        GX_CMD(to, GX_SETOTHERMODE, 0, 0, 0, w0 & 0xFFFFFF, w1, NULL);
        break;
    case OP_TEXTURE:
        GX_CMD(to, GX_TEXTURE, w0 & 0xFF, (w0 >> 8) & 7, (w0 >> 11) & 7, w1, 0, NULL);
        break;
    case OP_COMBINE:
        gDPSetCombine(to, w0, w1);
        break;
    case OP_SET_PRIM_DEPTH:
        GX_CMD(to, GX_PRIMDEPTH, 0, 0, 0, w1, 0, NULL);
        break;
    case OP_FILL_COLOUR:
        gDPSetFillColor(to, w1);
        break;
    case OP_FOG_COLOUR:
        GX_CMD(to, GX_FOGCOLOR, 0, 0, 0, w1, 0, NULL);
        break;
    case OP_BLEND_COLOUR:
        GX_CMD(to, GX_BLENDCOLOR, 0, 0, 0, w1, 0, NULL);
        break;
    case OP_PRIM_COLOUR:
        GX_CMD(to, GX_PRIMCOLOR, (w0 >> 8) & 0xFF, w0 & 0xFF, 0, w1, 0, NULL);
        break;
    case OP_ENV_COLOUR:
        GX_CMD(to, GX_ENVCOLOR, 0, 0, 0, w1, 0, NULL);
        break;
    default:
        conv_stop("the list at %08X has a command not known, %08X %08X", address, w0, w1);
    }
}

CONVERTED u32 gCartridgeSum;            /* (menus/magiccodes.c shows them) */
CONVERTED s32 gCartridgeEnd;

/* the sum is of what lies behind the boot code, up to the end of the last file */
void conv_program(void) {
    const u8 *at;
    const u8 *end;
    u32 size;

    at = conv_file(FILES - 1, &size);
    end = at + size;
    gCartridgeEnd = ROM_FIRST + (end - dkr_romdata);
    gCartridgeSum = dkr_rom_code_sum;
    for (at = dkr_romdata; at < end; at++) {
        gCartridgeSum += *at;
    }
}

/* those the converter alone knows have no address on the cartridge */
void conv_check(void) {
    const u8 *bytes;
    s32 i;
    u32 j;

    for (i = 0; i < dkr_nobjs; i++) {
        if (dkr_objs[i].addr != 0) {
            continue;
        }
        bytes = dkr_objs[i].nat;
        for (j = 0; j < dkr_objs[i].size && bytes[j] == 0; j++) {
        }
        if (j == dkr_objs[i].size) {
            conv_stop("%s is CONVERTED and nothing sets it", dkr_objs[i].name);
        }
    }
}
