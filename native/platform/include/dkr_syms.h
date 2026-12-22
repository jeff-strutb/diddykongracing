/* dkr_syms.h: the tables tools/globals.py writes (gen/dkr_syms.c): the game's data,
 * where the cartridge has each piece of it and how its bytes lie there and here. Only
 * the converter (os/lift.c) and the pack (os/pack.c) use them. No value of the
 * cartridge's is in them. */
#ifndef DKR_SYMS_H
#define DKR_SYMS_H
#include <stdint.h>

enum {
    DKR_RUN_NUMBER,         /* size bytes, turned to the host's order */
    DKR_RUN_POINTER,        /* 4 bytes there, a native pointer here */
    DKR_RUN_EITHER,         /* 4 bytes there: an address of the program, then as a pointer, or a number, then
                               the first 4 bytes of one */
    DKR_RUN_MATRIX,         /* a Mtx: 16 whole halves then 16 fractions there, 16 floats here */
    DKR_RUN_LIST            /* a Gfx: a command of 8 bytes there (conv_command) */
};

typedef struct DkrRun {     /* count units of one kind in an element of an object */
    uint32_t off, noff;     /* where the first is, there and here, from the element's start */
    uint32_t kind, size;    /* DKR_RUN_*; bytes there */
    uint32_t count;
    uint32_t stride, nstride;
} DkrRun;

typedef struct DkrObj {     /* a variable, or things without a name that the data points at */
    uint32_t addr, span;    /* its address there and its bytes; address 0: only the converter knows it */
    void *nat;              /* the native object */
    uint32_t size;          /* its bytes here */
    uint32_t count;         /* elements */
    uint32_t stride, nstride;
    uint32_t data;          /* 1: the cartridge has its value; 0: it starts out zero */
    uint32_t run0, nruns;   /* an element's units */
    const char *name;
} DkrObj;

typedef struct DkrFn {      /* a function the data points at */
    uint32_t addr;
    void *fn;
} DkrFn;

extern const uint64_t dkr_layout_hash;  /* of all the pack's bytes depend on (gen/layout.txt) */
extern const uint64_t dkr_source_hash;  /* of the game's C */
extern const DkrRun dkr_runs[];
extern const DkrObj dkr_objs[];         /* by address, those without one last; no two overlap */
extern const int dkr_nobjs;
extern const DkrFn dkr_fns[];           /* by address */
extern const int dkr_nfns;
#endif
