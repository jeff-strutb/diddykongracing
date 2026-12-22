/* gfx.c: the game's lists to the drawer, and from it the pictures: to the window, as many as
 * its display takes, or without a window to files, one for each retrace asked for. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "plat.h"
#include "machine.h"
#include "drawer.h"
#include "host.h"
#include "../render/rdr.h"
#include "../render/png.h"

/* DKR_FRAMEHASH=FILE: without a window, each retrace, the picture then shown as a hash of its
 * pixels (a line of "retrace hash"), so that two builds that draw the same write the same file */
static const char *s_hash;
static int s_blend;                 /* pictures between the ticks; DKR_TWEEN=0: each tick as it is */
static int s_reads;                 /* without a window: something looks at the lists */

void dkr_gfx_init(void)
{
    const char *tween = getenv("DKR_TWEEN");
    s_blend = !tween || atoi(tween) != 0;
    s_hash = getenv("DKR_FRAMEHASH");
    if (s_hash && !*s_hash)
        s_hash = NULL;
    s_reads = s_hash || (dkr_config.shot_dir && dkr_config.shot_at) || getenv("DKR_DRAWLOG") || getenv("DKR_TEXDUMP") ||
              getenv("DKR_TICKHASH");
    dkr_draw_init();
}

/* The game's thread. The list is read from end to end here: nothing it points at is looked at
 * again after this. */
void MachineFrameDraw(const Gfx *list)
{
    f32 wide, tall;
    if (dkr_config.headless && !s_reads)
        return;
    MachineView(&wide, &tall);
    dkr_draw_capture(list, dkr_frame(), wide, tall);
    dkr_os_changed();
}

/* ---- pictures kept ------------------------------------------------------------------ */
static void frame_hash(uint32_t frame, const uint32_t *px, int w, int h)
{
    static FILE *out;
    uint64_t hv = 14695981039346656037ull;
    const uint8_t *b = (const uint8_t *)px;
    size_t i, n = (size_t)w * (size_t)h * 4;
    if (!out && !(out = fopen(s_hash, "w")))
        return;
    for (i = 0; i < n; i++)
        hv = (hv ^ b[i]) * 1099511628211ull;
    fprintf(out, "%u %016llx\n", (unsigned)frame, (unsigned long long)hv);
    fflush(out);
}

/* the first retrace after `last' and up to `now' that a picture is asked for of
 * (--shots DIR --shot-at F1,F2,...); 0: none */
static uint32_t shot_due(uint32_t last, uint32_t now)
{
    const char *p = dkr_config.shot_dir ? dkr_config.shot_at : NULL;
    uint32_t due = 0;
    while (p && *p) {
        uint32_t at = (uint32_t)strtoul(p, NULL, 10);
        if (at > last && at <= now && (!due || at < due))
            due = at;
        p = strchr(p, ',');
        if (p)
            p++;
    }
    return due;
}

static void shot_write(uint32_t frame, const uint32_t *px, int w, int h)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/frame%05u.png", dkr_config.shot_dir, (unsigned)frame);
    if (!png_write(path, (const uint8_t *)px, w, h, w * 4, PNG_BGRA))
        fprintf(stderr, "gfx: cannot write %s\n", path);
}

/* The game's thread, without a window: a retrace has come. The last tick's picture where it is
 * asked for */
void dkr_gfx_retrace(uint32_t frame)
{
    int w, h, shot = shot_due(frame - 1, frame) != 0;
    const uint32_t *px;
    if ((!shot && !s_hash) || !dkr_draw_start())
        return;
    if (!dkr_draw_settled() && !dkr_draw_picture(frame, 0, 1))
        return;                                 /* (the first tick is still to come) */
    px = rdr_frame_pixels(&w, &h);
    if (!px || w <= 0)
        return;
    if (s_hash)
        frame_hash(frame, px, w, h);
    if (shot)
        shot_write(frame, px, w, h);
}

/* ---- the window ------------------------------------------------------------------------ */
/* The display's thread alone, all of it */
static int s_w, s_h;                /* the window when the last picture was drawn */
static uint32_t s_shot;             /* the last retrace a picture of was asked for and kept */

/* When a picture is seen, in retraces. Its thread is let go once for each refresh of the
 * display, at a little less or more than the same distance: the time is taken as even, held to
 * the clock, or what moves would shake. */
static double picture_time(void)
{
    static double last, even, period;
    double now = dkr_retraces(), gap = now - last, off;
    last = now;
    if (!(gap > 0 && gap < 6)) {                /* the first, or after a rest */
        even = now;
        return now;
    }
    if (period <= 0)
        period = gap;
    period += (fmin(fmax(gap, period / 2), period * 2) - period) / 16;
    off = now - (even + period);
    if (fabs(off) > period * 0.75)              /* one was missed, or the refresh is another now */
        even = fmax(even, now);
    else
        even += period + off / 8;
    return even;
}

/* the window there is now (host_window_take): one that is new shows nothing yet */
void dkr_gfx_window(void *window)
{
    if (rdr_window_now(window))
        s_w = s_h = -1;
}

/* 1 when another picture would be as the last one was */
int dkr_gfx_idle(void)
{
    int w, h;
    host_window_pixels(&w, &h);
    return s_w == w && s_h == h && (dkr_os_paused() || dkr_draw_settled()) && !shot_due(s_shot, dkr_frame());
}

/* the next picture, when the display takes one: 0 when there is nothing to draw, or nothing to
 * show it on, and the caller is to wait a little */
int dkr_gfx_picture(void)
{
    uint32_t shot;
    int w, h, shown;
    if (!dkr_draw_start() || !dkr_draw_ticks())
        return 0;
    shown = host_window_shown() && rdr_frame_wait();
    shot = shot_due(s_shot, dkr_frame());
    if (!shown && !shot)
        return 0;
    host_window_pixels(&w, &h);
    if (!dkr_draw_picture(picture_time(), s_blend && !shot, shot != 0))
        return 0;
    s_w = w;
    s_h = h;
    if (shot) {
        const uint32_t *px = rdr_frame_pixels(&w, &h);
        if (px && w > 0)
            shot_write(shot, px, w, h);
        s_shot = shot;
    }
    return shown;
}
