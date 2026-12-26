/* ds.h: the types and fixed-point arithmetic every source of the DS game uses. */
#ifndef DS_H
#define DS_H

typedef signed char s8;
typedef unsigned char u8;
typedef short s16;
typedef unsigned short u16;
typedef int s32;
typedef unsigned int u32;
typedef long long s64;
typedef unsigned long long u64;
typedef float f32;
typedef double f64;
typedef s32 fx32;               /* 20.12 */
typedef s16 fx16;               /* 4.12 */
typedef s32 BOOL;
#ifdef __cplusplus
#define _Bool bool              /* the original's bool: one byte, stored as 0 or 1 */
#endif

#define TRUE 1
#define FALSE 0
#define NULL 0

#define FX_ONE 0x1000
#define FX_MUL(a, b) ((fx32) (((s64) (a) * (b) + 0x800) >> 12))

typedef struct { fx32 x, y, z; } Vec;
typedef struct { fx16 x, y, z; } Vec16;
typedef struct { fx32 m[3][3]; } Mtx33;
typedef struct { fx32 m[4][3]; } Mtx43;
typedef struct { fx32 m[4][4]; } Mtx44;

/* The generator behind every random number of the game: x = x * mul + add, 64 bits. */
typedef struct { u64 x, mul, add; } Random;

#endif
