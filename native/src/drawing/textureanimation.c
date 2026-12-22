/* textureanimation.c: what moves by itself: a texture's frames, and the colours and brightnesses of a
 * level that run through a list.
 */
#include "level.h"

/* how a texture's frames run; the caller keeps the flags for each user of it */
#define ANIM_RANDOM 0x800000            /* stands on the first frame, runs there and back now and then */
#define ANIM_BACK_AND_FORTH 0x2000000   /* with ANIM_RANDOM: it runs now */
#define ANIM_BACKWARDS 0x4000000

extern Gfx gColouredDL[];
extern Gfx gColouredZBufferDL[];
extern Gfx gColouredModes[][2];

/* @implements 0x8007EF80 us textureAnimate
   WHAT IT DOES: moves a texture's animation on
   HOW: round and round, back and forth, backwards, or once there and back at random moments. The
   chance comes once in one of the console's frames
   WAITS: no
   entry: the texture, flags, the frame in 24.8, time passed; exit: flags, frame */
void textureAnimate(Texture *texture, u32 *flags, s32 *frame, s32 ticks) {
    s32 random;
    s32 backwards;
    s32 backAndForth;
    s32 turned;

    random = *flags & ANIM_RANDOM;
    backwards = *flags & ANIM_BACKWARDS;
    backAndForth = *flags & ANIM_BACK_AND_FORTH;
    if (random) {
        if (!backAndForth) {
            if (gTickWhole && randomRange(0, 1000) > 985) {
                *flags &= ~ANIM_BACKWARDS;
                *flags |= ANIM_BACK_AND_FORTH;
            }
        } else if (!backwards) {
            *frame += texture->frameStep * ticks;
            if (*frame >= texture->frames) {
                *frame = (texture->frames * 2 - *frame) - 1;
                if (*frame < 0) {
                    *frame = 0;
                    *flags &= ~(ANIM_BACKWARDS | ANIM_BACK_AND_FORTH);
                } else {
                    *flags |= ANIM_BACKWARDS;
                }
            }
        } else {
            *frame -= texture->frameStep * ticks;
            if (*frame < 0) {
                *frame = 0;
                *flags &= ~(ANIM_BACKWARDS | ANIM_BACK_AND_FORTH);
            }
        }
    } else if (backAndForth) {
        if (!backwards) {
            *frame += texture->frameStep * ticks;
        } else {
            *frame -= texture->frameStep * ticks;
        }
        do {
            turned = FALSE;
            if (*frame < 0) {
                *frame = -*frame;
                *flags &= ~ANIM_BACKWARDS;
                turned = TRUE;
            }
            if (*frame >= texture->frames) {
                *frame = (texture->frames * 2 - *frame) - 1;
                *flags |= ANIM_BACKWARDS;
                turned = TRUE;
            }
        } while (turned);
    } else if (!backwards) {
        *frame += texture->frameStep * ticks;
        while (*frame >= texture->frames) {
            *frame -= texture->frames;
        }
    } else {
        *frame -= texture->frameStep * ticks;
        while (*frame < 0) {
            *frame += texture->frames;
        }
    }
}

/* @implements 0x8007F1E8 us colourCycleInit
   WHAT IT DOES: sets a colour cycle to its start
   HOW: adds up how long it takes
   WAITS: no
   entry: the cycle; exit: the same */
void colourCycleInit(ColourCycle *cycle) {
    s32 i;

    cycle->index = 0;
    cycle->time = 0;
    cycle->length = 0;
    cycle->r = cycle->steps[0].r;
    cycle->g = cycle->steps[0].g;
    cycle->b = cycle->steps[0].b;
    cycle->a = cycle->steps[0].a;
    for (i = 0; i < cycle->count; i++) {
        cycle->length += cycle->steps[i].time;
    }
}

/* @implements 0x8007F24C us colourCycleUpdate
   WHAT IT DOES: moves a colour cycle on
   HOW: goes evenly from each colour to the next, and from the last to the first
   WAITS: no
   entry: the cycle, time passed; exit: its colour now */
void colourCycleUpdate(ColourCycle *cycle, s32 ticks) {
    u32 r0, g0, b0, a0;
    u32 r1, g1, b1, a1;
    s32 step;
    s32 next;
    s32 part;                   /* first the step after this one */

    if (cycle->count >= 2) {
        cycle->time += ticks;
        while (cycle->time >= cycle->length) {
            cycle->time -= cycle->length;
        }
        while (cycle->time >= cycle->steps[cycle->index].time) {
            cycle->time -= cycle->steps[cycle->index].time;
            cycle->index++;
            if (cycle->index >= cycle->count) {
                cycle->index = 0;
            }
        }
        part = cycle->index + 1;
        step = cycle->index;
        next = part;
        if (part >= cycle->count) {
            next = 0;
        }
        part = (cycle->time << 16) / cycle->steps[step].time;
        r0 = cycle->steps[step].r;
        g0 = cycle->steps[step].g;
        b0 = cycle->steps[step].b;
        a0 = cycle->steps[step].a;
        r1 = cycle->steps[next].r;
        g1 = cycle->steps[next].g;
        b1 = cycle->steps[next].b;
        a1 = cycle->steps[next].a;
        cycle->r = (((r1 - r0) * part) >> 16) + r0;
        cycle->g = (((g1 - g0) * part) >> 16) + g0;
        cycle->b = (((b1 - b0) * part) >> 16) + b0;
        cycle->a = (((a1 - a0) * part) >> 16) + a0;
    }
}

/* @implements 0x8007F414 us lightCycleInit
   WHAT IT DOES: sets a light cycle to its start
   HOW: adds up how long it takes
   WAITS: no
   entry: the cycle; exit: the same */
void lightCycleInit(LightCycle *cycle) {
    s32 i;

    cycle->index = 0;
    cycle->time = 0;
    cycle->length = 0;
    cycle->brightness = cycle->steps[0].brightness;
    for (i = 0; i < cycle->count; i++) {
        cycle->length += cycle->steps[i].time;
    }
}

/* @implements 0x8007F460 us lightCycleUpdate
   WHAT IT DOES: moves a light cycle on
   HOW: bug kept: adds a part of the next brightness itself, not of the difference to it
   WAITS: no
   entry: the cycle, time passed; exit: its brightness now */
void lightCycleUpdate(LightCycle *cycle, s32 ticks) {
    s32 step;
    s32 next;

    if (cycle->count >= 2) {
        cycle->time += ticks;
        while (cycle->time >= cycle->length) {
            cycle->time -= cycle->length;
        }
        while (cycle->time >= cycle->steps[cycle->index].time) {
            cycle->time -= cycle->steps[cycle->index].time;
            cycle->index++;
            if (cycle->index >= cycle->count) {
                cycle->index = 0;
            }
        }
        step = cycle->index;
        next = step + 1;
        if (step + 1 >= cycle->count) {
            next = 0;
        }
        cycle->brightness = cycle->steps[step].brightness
                            + cycle->steps[next].brightness * cycle->time / cycle->steps[step].time;
    }
}

/* @implements 0x8007F594 us drawColoured
   WHAT IT DOES: sets one of three ways to draw in a plain colour
   HOW: a list for the state, two commands for the way, then the two colours
   WAITS: no
   entry: the display list, 0, 1 or more, the primitive and environment colours, red highest; exit: the
   display list */
void drawColoured(Gfx **dlist, u32 mode, u32 primitive, u32 environment) {
    Gfx *gfx;
    Gfx *state;
    u32 way;

    state = gColouredDL;
    way = mode;
    if (mode >= 2) {
        way = 2;
        state = gColouredZBufferDL;
    }
    gfx = *dlist;
    gSPDisplayList(gfx++, state);
    gSPShortList(gfx++, gColouredModes[way], 2);
    gDPSetPrimColor(gfx++, 0, 0, primitive >> 24, primitive >> 16, primitive >> 8, primitive);
    gDPSetEnvColor(gfx++, environment >> 24, environment >> 16, environment >> 8, environment);
    *dlist = gfx;
}
