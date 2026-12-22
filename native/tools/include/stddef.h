/* The C library's names as tools/globals.py and tools/abicheck.py need them to read
 * the game: no system's headers, so that they read it the same for every target, the
 * console's 32-bit one too. Nothing is compiled with these. */
#ifndef DKR_TOOLS_STDDEF_H
#define DKR_TOOLS_STDDEF_H
typedef __SIZE_TYPE__ size_t;
typedef __PTRDIFF_TYPE__ ptrdiff_t;
#define NULL ((void *)0)
#define offsetof(t, m) __builtin_offsetof(t, m)
#endif
