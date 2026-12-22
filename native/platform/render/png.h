/* png.h: a frame to a PNG file (png.c). */
#ifndef DKR_PNG_H
#define DKR_PNG_H

#include <stdint.h>

enum { PNG_RGBA, PNG_BGRA };   /* byte order of each 4-byte pixel */

/* w x h pixels, stride bytes apart, top row first; 1 when written */
int png_write(const char *path, const uint8_t *px, int w, int h, int stride, int order);

#endif
