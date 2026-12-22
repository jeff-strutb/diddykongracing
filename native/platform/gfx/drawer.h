/* drawer.h: the game's lists onto the renderer (drawer.c): a tick's list kept, and pictures
 * drawn between two of them. */
#ifndef DKR_DRAWER_H
#define DKR_DRAWER_H
#include "gbi.h"

#define FRAME_W 320         /* the picture, in the pixels the game counts in */
#define FRAME_H 240

void dkr_draw_init(void);

/* The game's thread: a tick's list run and kept. at: the retrace the tick began with. wide,
 * tall: the window's shape as the game has been told it (MachineView). The list and all it
 * points at have been read on return. */
void dkr_draw_capture(const Gfx *list, uint32_t at, float wide, float tall);
/* ticks kept so far; any thread */
uint32_t dkr_draw_ticks(void);

/* What follows is the thread's that draws: the display's, or without a window the game's. */

/* the renderer made ready, the first time; 1 when there is one */
int dkr_draw_start(void);
/* A picture as it is to be seen at `now', drawn and handed to the display. blend 0: the newest
 * tick as it is, at once. keep: rdr_frame_pixels will be asked for it. 0 when no tick has been
 * kept yet, and nothing was drawn */
int dkr_draw_picture(double now, int blend, int keep);
/* 1 when another picture would be the same: no tick has come since, and the last one was
 * drawn as it is */
int dkr_draw_settled(void);

#endif
