/* lift.c: the program's initialised data, from the cartridge into the game's objects.
 *
 * On the console it lay at 0x800DC260, behind the program. Here every variable is a native
 * object, and so is every array without a name that the data points at (tools/globals.py).
 * Each element of each is built unit by unit from the cartridge's bytes by the layouts that
 * tool read from the source: a number in the host's order, a matrix from its 16.16 halves,
 * a display list's command by conv_command, an address as the pointer to the object or the
 * function that is there.
 *
 * Only the conversion runs this (os/pack.c). The pack it writes holds the objects as they
 * are left here. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dkr_syms.h"
#include "packrt.h"
#include "convert.h"

#define TEXT_ADDR 0x80000400u
#define TEXT_END  0x800D7780u
#define PROGRAM_END 0x8012D3F0u         /* of the memory that starts out zero, too */

static int s_bad;                       /* addresses that lead nowhere */

/* the object an address of the console's memory lies in, or NULL */
static const DkrObj *object_at(uint32_t a)
{
    int lo = 0, hi = dkr_nobjs;
    while (hi > 0 && !dkr_objs[hi - 1].addr)    /* (the converter's own are last) */
        hi--;
    while (lo < hi) {                   /* past the last that starts at or before a */
        int m = (lo + hi) / 2;
        if (dkr_objs[m].addr <= a)
            lo = m + 1;
        else
            hi = m;
    }
    return lo > 0 && a - dkr_objs[lo - 1].addr < dkr_objs[lo - 1].span ? &dkr_objs[lo - 1] : NULL;
}

void *dkr_data_ptr(uint32_t a)
{
    const DkrObj *o = object_at(a);
    uint32_t d, i, j;
    if (!o)
        return NULL;
    d = a - o->addr;
    if (d == 0)
        return o->nat;
    i = d / o->stride;
    d -= i * o->stride;
    if (i >= o->count)
        return NULL;
    if (d == 0)
        return (uint8_t *)o->nat + i * o->nstride;
    for (j = 0; j < o->nruns; j++) {
        const DkrRun *r = &dkr_runs[o->run0 + j];
        uint32_t k, in;
        if (d < r->off)
            continue;
        k = r->stride ? (d - r->off) / r->stride : 0;
        in = d - r->off - k * r->stride;
        if (k < r->count && (in == 0 || (r->kind == DKR_RUN_NUMBER && in < r->size)))
            return (uint8_t *)o->nat + i * o->nstride + r->noff + k * r->nstride + in;
    }
    return NULL;
}

static void *function_at(uint32_t a)
{
    int i;
    for (i = 0; i < dkr_nfns; i++)
        if (dkr_fns[i].addr == a)
            return dkr_fns[i].fn;
    return NULL;
}

/* the native pointer for the address v, which stands off bytes into o */
static void *resolve(const DkrObj *o, uint32_t off, uint32_t v)
{
    void *p = NULL;
    if (v == 0)
        return NULL;
    if (v >= TEXT_ADDR && v < TEXT_END)
        p = function_at(v);
    else
        p = dkr_data_ptr(v);
    if (!p) {
        fprintf(stderr, "diddykongracing: convert: %s+0x%X points at %08X, where there is nothing\n", o->name, off, v);
        s_bad++;
    }
    return p;
}

static int in_program(uint32_t v)
{
    return v >= TEXT_ADDR && v < PROGRAM_END;
}

/* a number of size bytes, 8 as well, turned as one */
static void number(uint8_t *to, const uint8_t *from, uint32_t size)
{
    const union { uint16_t v; uint8_t b; } little = { 1 };
    uint32_t i;
    for (i = 0; i < size; i++)
        to[i] = from[little.b ? size - 1 - i : i];
}

static void lift_run(const DkrObj *o, uint32_t element, const DkrRun *r)
{
    uint32_t k, i;
    for (k = 0; k < r->count; k++) {
        uint32_t off = element * o->stride + r->off + k * r->stride;
        uint8_t *to = (uint8_t *)o->nat + element * o->nstride + r->noff + k * r->nstride;
        const uint8_t *from = dkr_data_bytes(o->addr + off, r->size);
        if (r->kind == DKR_RUN_NUMBER || (r->kind == DKR_RUN_EITHER && !in_program(dkr_rd32(from)))) {
            number(to, from, r->size);
        } else if (r->kind == DKR_RUN_POINTER || r->kind == DKR_RUN_EITHER) {
            void *p = resolve(o, off, dkr_rd32(from));
            memcpy(to, &p, sizeof p);
        } else if (r->kind == DKR_RUN_MATRIX) {
            Mtx *m = (Mtx *)(void *)to;
            for (i = 0; i < 16; i++)
                m->m[i / 4][i % 4] = (f32)(s32)((u32)dkr_rd16(from + 2 * i) << 16 | dkr_rd16(from + 32 + 2 * i)) / 65536.0f;
        } else {
            conv_command((Gfx *)(void *)to, o->addr + off);
        }
    }
}

void dkr_lift(void)
{
    int i;
    uint32_t e, j;
    s_bad = 0;
    for (i = 0; i < dkr_nobjs; i++) {
        const DkrObj *o = &dkr_objs[i];
        if (!o->data)
            continue;
        for (e = 0; e < o->count; e++)
            for (j = 0; j < o->nruns; j++)
                lift_run(o, e, &dkr_runs[o->run0 + j]);
    }
    if (s_bad) {
        fprintf(stderr, "diddykongracing: convert: %d pointers of the program's data lead nowhere\n", s_bad);
        dkr_convert_stop();
    }
}
