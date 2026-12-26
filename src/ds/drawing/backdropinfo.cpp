/* backdropinfo.cpp: the backgrounds of maps and menus by number: a palette and up to four layers of tiles, whose files
   are loaded here for whoever shows them. */
#include "ds.h"
#include "nitro.h"
#include "coursemap.h"

extern "C" {

#define LAYER_USED 1
#define BACKDROPS_END 0x5C

typedef struct {
    u8 flags, priority;                         /* flags: BG_ON and the others of background.h */
    s16 screenFile, tilesFile, mapFile;          /* 2, 4, 6: 0 for none; the blocks, the characters, the map of blocks */
    s32 speed;
    s16 x, y;
} BackdropSourceLayer;                          /* 10 */
typedef struct { u16 id; s16 paletteFile; BackdropSourceLayer layers[4]; } BackdropSource;     /* 44 */

#define NONE { 0 }

/* All backgrounds: their number, the file of the palette and the layers. */
BackdropSource backdropSources[] = {
    { 0, -1 },
    { 1, 887, { NONE, NONE, { 0xF, 1, 877, 879, 878, FX_ONE } } },
    { 2, 937, { NONE, { 0x2F, 1, 934, 936, 935, FX_ONE } } },
    { 3, 1058, { { 0x1, 1, 1055, 1057, 1056 } } },
    { 4, 1232, { { 0x1, 1, 1234, 1236, 1235 } } },
    { 5, 1233, { { 0x1, 1, 1237, 1239, 1238 } } },
    { 6, 2125, { NONE, { 0x5, 1, 2100, 2102, 2101 }, { 0x5, 3, 2126, 2128, 2127 }, { 0x81, 1 } } },
    { 7, 2125, { NONE, NONE, { 0x5, 3, 2126, 2128, 2127 }, { 0x81, 1 } } },
    { 8, 2125, { NONE, { 0x5, 1, 3915, 3917, 3916 }, { 0x5, 3, 2126, 2128, 2127 }, { 0x81, 1 } } },
    { 10, 2125, { NONE, { 0x81, 1 }, { 0x5, 3, 2126, 2128, 2127 }, { 0x81, 1 } } },
    { 11, 1073, { NONE, NONE, { 0xF, 2, 1070, 1072, 1071, FX_ONE } } },
    { 12, 1970, { NONE, NONE, { 0xF, 2, 1971, 1973, 1972, FX_ONE } } },
    { 13, 1997, { NONE, NONE, { 0xF, 2, 1998, 2000, 1999, FX_ONE } } },
    { 14, 2001, { NONE, NONE, { 0xF, 2, 2002, 2004, 2003, FX_ONE } } },
    { 15, 2005, { NONE, NONE, { 0xF, 2, 2009, 2011, 2010, FX_ONE } } },
    { 16, 2006, { NONE, NONE, { 0xF, 2, 2012, 2014, 2013, FX_ONE } } },
    { 17, 2007, { NONE, NONE, { 0xF, 2, 2015, 2017, 2016, FX_ONE } } },
    { 18, 2089, { NONE, NONE, { 0xF, 2, 2090, 2092, 2091, FX_ONE } } },
    { 19, 2118, { NONE, NONE, { 0xF, 2, 2119, 2121, 2120, FX_ONE } } },
    { 20, 2456, { NONE, NONE, { 0xF, 2, 2457, 2459, 2458, FX_ONE } } },
    { 21, 2474, { NONE, NONE, { 0xF, 2, 2475, 2477, 2476, FX_ONE } } },
    { 22, 2512, { NONE, NONE, { 0xF, 2, 2513, 2515, 2514, FX_ONE } } },
    { 23, 2562, { NONE, NONE, { 0xF, 2, 2563, 2565, 2564, FX_ONE } } },
    { 24, 2864, { NONE, NONE, { 0xF, 2, 2865, 2867, 2866, FX_ONE } } },
    { 25, 2926, { NONE, NONE, { 0xF, 2, 2927, 2929, 2928, FX_ONE } } },
    { 26, 2947, { NONE, NONE, { 0xF, 2, 2948, 2950, 2949, FX_ONE } } },
    { 27, 2951, { NONE, NONE, { 0xF, 2, 2952, 2954, 2953, FX_ONE } } },
    { 28, 3427, { NONE, NONE, { 0xF, 2, 3428, 3430, 3429, FX_ONE } } },
    { 29, 2959, { NONE, NONE, { 0xF, 2, 2960, 2962, 2961, FX_ONE } } },
    { 30, 2963, { NONE, NONE, { 0xF, 2, 2964, 2966, 2965, FX_ONE } } },
    { 31, 3638, { NONE, NONE, { 0xF, 2, 3639, 3641, 3640, FX_ONE } } },
    { 32, 3642, { NONE, NONE, { 0xF, 2, 3643, 3645, 3644, FX_ONE } } },
    { 33, 3646, { NONE, NONE, { 0xF, 2, 3647, 3649, 3648, FX_ONE } } },
    { 34, 3650, { NONE, NONE, { 0xF, 2, 3651, 3653, 3652, FX_ONE } } },
    { 35, 3331, { { 0x81, 1 }, NONE, { 0xF, 2, 3328, 3330, 3329, FX_ONE } } },
    { 36, 3612, { { 0x81, 1 }, NONE, { 0xF, 2, 3436, 3438, 3437, FX_ONE } } },
    { 37, 3439, { { 0x81, 1 }, NONE, { 0xF, 2, 3440, 3442, 3441, FX_ONE } } },
    { 38, 3443, { { 0x81, 1 }, NONE, { 0xF, 2, 3444, 3446, 3445, FX_ONE } } },
    { 39, 3447, { { 0x81, 1 }, NONE, { 0xF, 2, 3448, 3450, 3449, FX_ONE } } },
    { 40, 3451, { { 0x81, 1 }, NONE, { 0xF, 2, 3452, 3454, 3453, FX_ONE } } },
    { 41, 3455, { { 0x81, 1 }, NONE, { 0xF, 2, 3456, 3458, 3457, FX_ONE } } },
    { 42, 3459, { { 0x81, 1 }, NONE, { 0xF, 2, 3460, 3462, 3461, FX_ONE } } },
    { 43, 3463, { { 0x81, 1 }, NONE, { 0xF, 2, 3464, 3466, 3465, FX_ONE } } },
    { 44, 3467, { { 0x81, 1 }, NONE, { 0xF, 2, 3468, 3470, 3469, FX_ONE } } },
    { 45, 3471, { { 0x81, 1 }, NONE, { 0xF, 2, 3472, 3474, 3473, FX_ONE } } },
    { 46, 3475, { { 0x81, 1 }, NONE, { 0xF, 2, 3476, 3478, 3477, FX_ONE } } },
    { 47, 3479, { { 0x81, 1 }, NONE, { 0xF, 2, 3480, 3482, 3481, FX_ONE } } },
    { 48, 3483, { { 0x81, 1 }, NONE, { 0xF, 2, 3484, 3486, 3485, FX_ONE } } },
    { 49, 3487, { { 0x81, 1 }, NONE, { 0xF, 2, 3488, 3490, 3489, FX_ONE } } },
    { 50, 3491, { { 0x81, 1 }, NONE, { 0xF, 2, 3492, 3494, 3493, FX_ONE } } },
    { 51, 3495, { { 0x81, 1 }, NONE, { 0xF, 2, 3496, 3498, 3497, FX_ONE } } },
    { 52, 3499, { { 0x81, 1 }, NONE, { 0xF, 2, 3500, 3502, 3501, FX_ONE } } },
    { 53, 3503, { { 0x81, 1 }, NONE, { 0xF, 2, 3504, 3506, 3505, FX_ONE } } },
    { 54, 3507, { { 0x81, 1 }, NONE, { 0xF, 2, 3508, 3510, 3509, FX_ONE } } },
    { 55, 3654, { { 0x81, 1 }, NONE, { 0xF, 2, 3655, 3657, 3656, FX_ONE } } },
    { 56, 3658, { { 0x81, 1 }, NONE, { 0xF, 2, 3659, 3661, 3660, FX_ONE } } },
    { 57, 3662, { { 0x81, 1 }, NONE, { 0xF, 2, 3663, 3665, 3664, FX_ONE } } },
    { 58, 3666, { { 0x81, 1 }, NONE, { 0xF, 2, 3667, 3669, 3668, FX_ONE } } },
    { 59, 2008, { { 0x81, 1 }, NONE, { 0xF, 2, 2018, 2135, 2019, FX_ONE } } },
    { 60, 2967, { { 0x81, 1 }, NONE, { 0xF, 2, 2968, 2970, 2969, FX_ONE } } },
    { 61, 2021, { { 0x81, 1 }, NONE, { 0xF, 2, 2022, 2024, 2023, FX_ONE } } },
    { 62, 2025, { { 0x81, 1 }, NONE, { 0xF, 2, 2026, 2028, 2027, FX_ONE } } },
    { 63, 2192, { { 0x81, 1 }, NONE, { 0xF, 2, 2193, 2195, 2194, FX_ONE } } },
    { 64, 2998, { { 0x81, 1 }, NONE, { 0xF, 2, 2999, 3001, 3000, FX_ONE } } },
    { 65, 3582, { { 0x81, 1 }, NONE, { 0xF, 2, 3583, 3585, 3584, FX_ONE } } },
    { 66, 2154, { { 0x81, 1 }, NONE, { 0xF, 2, 2155, 2157, 2156, FX_ONE } } },
    { 67, 2242, { { 0x81, 1 }, NONE, { 0xF, 2, 2243, 2245, 2244, FX_ONE } } },
    { 68, 2478, { { 0x81, 1 }, NONE, { 0xF, 2, 2479, 2481, 2480, FX_ONE } } },
    { 69, 2246, { { 0x81, 1 }, NONE, { 0xF, 2, 2247, 2249, 2248, FX_ONE } } },
    { 70, 5339, { NONE, NONE, { 0x1, 2, 5340, 5342, 5341 } } },
    { 71, 4462, { { 0x81, 1 }, NONE, { 0xF, 2, 4463, 4465, 4464, FX_ONE } } },
    { 72, 5318, { { 0x81, 1 }, NONE, { 0xF, 2, 5319, 5321, 5320, FX_ONE } } },
    { 73, 2250, { { 0x81, 1 }, NONE, { 0xF, 2, 2251, 2253, 2252, FX_ONE } } },
    { 74, 3314, { { 0x81, 1 }, NONE, { 0xF, 2, 3315, 3317, 3316, FX_ONE } } },
    { 75, 3318, { { 0x81, 1 }, NONE, { 0xF, 2, 3319, 3321, 3320, FX_ONE } } },
    { 76, 3322, { { 0x81, 1 }, NONE, { 0xF, 2, 3323, 3325, 3324, FX_ONE } } },
    { 77, 2116, { { 0x1, 0, 2113, 2115, 2114, FX_ONE } } },
    { 78, 2241, { NONE, { 0xA1, 0 }, { 0x1, 2, 2239, 2240, 2205, FX_ONE } } },
    { 79, 2241, { { 0x1, 1, 2239, 2240, 2205, FX_ONE }, { 0xA1, 0 } } },
    { 80, 2561, { { 0x21, 1, 2558, 2559, 2560, FX_ONE } } },
    { 81, 2922, { { 0x21, 1, 2923, 2924, 2925, FX_ONE } } },
    { 82, 2935, { { 0x1, 1, 2936, 2937, 2938, FX_ONE } } },
    { 83, 3130, { { 0x21, 1, 3131, 3132, 3133, FX_ONE } } },
    { 84, 2241, { NONE, { 0x1, 1, 2239, 2240, 2205, FX_ONE } } },
    { 85, 3835, { { 0x1, 1, 3832, 3834, 3833, FX_ONE } } },
    { 86, 2492, { NONE, { 0xA1, 1 }, { 0x21, 2, 2489, 2490, 2491, FX_ONE } } },
    { 87, 2492, { NONE, { 0xA1, 1 } } },
    { 88, 2241, { { 0x1, 1, 2239, 2240, 2205, FX_ONE } } },
    { 89, 3635, { { 0x5, 1, 3632, 3633, 3634, FX_ONE } } },
    { 90, 3853, { { 0x5, 1, 3850, 3851, 3852, FX_ONE }, { 0xA1, 1 } } },
    { 91, 0, { NONE, { 0x1, 2, 4604, 4605, 4606, FX_ONE }, { 0x1, 2, 0, 0, 0, FX_ONE }, { 0x1, 2, 4604, 4605, 4609, FX_ONE } } },
    { BACKDROPS_END, -1 },
};
#undef NONE

void *assetGet(s32 file);

/* @implements main:0205A524 ds backdropLayer */
BackdropLayer *backdropLayer(BackdropInfo *self, s32 layer)
{
    return &self->layers[layer];
}

/* @implements main:0205A530 ds backdropFind */
BackdropSource *backdropFind(s32 id)
{
    u16 found = backdropSources[0].id;
    BackdropSource *source = backdropSources;

    while (found != BACKDROPS_END) {
        if (found == id)
            return source;
        source++;
        found = source->id;
    }
    return NULL;
}

/* @implements main:0205A558 ds backdropLoad */
void backdropLoad(s32 id, BackdropInfo *out)
{
    BackdropSource *source = backdropFind(id);

    out->id = id;
    out->palette = NULL;
    if (source->paletteFile != 0)
        out->palette = assetGet(source->paletteFile);
    for (s32 i = 0; i < 4; i++) {
        BackdropSourceLayer *from = &source->layers[i];
        BackdropLayer *layer = &out->layers[i];

        layer->flags = 0;
        if (from->flags & LAYER_USED) {
            layer->flags = from->flags;
            layer->priority = from->priority;
            layer->speed = from->speed;
            layer->x = from->x;
            layer->y = from->y;
            layer->screen = NULL;
            if (from->screenFile != 0)
                layer->screen = assetGet(from->screenFile);
            layer->tiles = NULL;
            if (from->tilesFile != 0)
                layer->tiles = assetGet(from->tilesFile);
            layer->map = NULL;
            if (from->mapFile != 0)
                layer->map = assetGet(from->mapFile);
        }
    }
}

}
