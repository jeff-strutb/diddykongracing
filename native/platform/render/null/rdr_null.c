/* rdr_null.c: no renderer (runs that show nothing): rdr_init declines, so no picture is ever
 * begun. */
#include <stddef.h>
#include "../rdr.h"

int rdr_init(void) { return 0; }
void rdr_window(void) {}
int rdr_window_now(void *window) { (void)window; return 0; }
int rdr_frame_wait(void) { return 0; }
void rdr_frame_begin(float fb_w, float fb_h, int keep) { (void)fb_w; (void)fb_h; (void)keep; }
int rdr_texture(const uint8_t *rgba, int w, int h) { (void)rgba; (void)w; (void)h; return 0; }
void rdr_texture_free(int tex) { (void)tex; }
void rdr_triangles(const RdrState *st, const RdrVtx *v, int n) { (void)st; (void)v; (void)n; }
void rdr_rect(const RdrState *st, float x0, float y0, float x1, float y1, float s, float t, float dsdx,
              float dtdy, int fill, const float rgba[4])
{
    (void)st; (void)x0; (void)y0; (void)x1; (void)y1; (void)s; (void)t; (void)dsdx; (void)dtdy;
    (void)fill; (void)rgba;
}
void rdr_clear_depth(void) {}
void rdr_frame_end(void) {}
const uint32_t *rdr_frame_pixels(int *w, int *h) { *w = *h = 0; return NULL; }
