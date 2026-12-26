/* random.h: the generator of the 64-bit random numbers, in the form that gives the ROM's code also for a limit that is
   known. Include it after nitro.h. */
#ifndef DS_RANDOM_H
#define DS_RANDOM_H

/* below max; the whole number for 0 */
static inline u32 randomBelow(Random *r, u32 max) {
    r->x = (s64) r->mul * (s64) r->x + r->add;
    if (max == 0)
        return (u32) (r->x >> 32);
    return (u32) ((s64) (r->x >> 32) * (s64) max >> 32);
}

#endif
