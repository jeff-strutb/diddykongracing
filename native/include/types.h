/* types.h: the plain types the game is written in, the same size on every host,
 * and the controller's reading. */
#ifndef DKR_TYPES_H
#define DKR_TYPES_H
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef signed char s8;
typedef unsigned char u8;
typedef signed short s16;
typedef unsigned short u16;
typedef signed int s32;
typedef unsigned int u32;
typedef signed long long s64;
typedef unsigned long long u64;
typedef float f32;
typedef double f64;

typedef f32 MtxF[4][4];

#ifndef TRUE
#define TRUE 1
#define FALSE 0
#endif

/* a pad's buttons */
#define CONT_A      0x8000
#define CONT_B      0x4000
#define CONT_G      0x2000      /* Z */
#define CONT_START  0x1000
#define CONT_UP     0x0800
#define CONT_DOWN   0x0400
#define CONT_LEFT   0x0200
#define CONT_RIGHT  0x0100
#define CONT_L      0x0020
#define CONT_R      0x0010
#define CONT_E      0x0008      /* the yellow ones: up, down, left, right */
#define CONT_D      0x0004
#define CONT_C      0x0002
#define CONT_F      0x0001

/* one controller as last read; the buttons' bits are A 0x8000, B 0x4000, Z 0x2000,
 * START 0x1000, the cross 0x0F00, L 0x20, R 0x10, the yellow buttons 0x000F */
typedef struct {
    u16 button;
    s8 stick_x;
    s8 stick_y;
    u8 errno_;              /* not 0: nothing was read */
} OSContPad;

/* What a network race copies every tick and puts back is one piece of memory (racestate.h). A variable
 * that is of the other kind than the rest of its file says so with one of these */
#ifdef __APPLE__
#define IN_RACE __attribute__((section("__DATA,__dkrraced")))
#define OUTSIDE_RACE __attribute__((section("__DATA,__dkroutside")))
#else
#define IN_RACE __attribute__((section("dkrraced")))
#define OUTSIDE_RACE __attribute__((section("dkroutside")))
#endif

/* A variable the build's converter makes (convert/): it has no counterpart of the
 * same kind on the cartridge. tools/globals.py gives it storage and the pack keeps
 * what the converter put in it. */
#ifdef DKR_TOOLS
#define CONVERTED extern __attribute__((annotate("converted")))
#else
#define CONVERTED extern
#endif

#endif
