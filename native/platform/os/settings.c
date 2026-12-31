/* settings.c: what of the picture the player chooses in the pause menu: the whole screen or a window,
 * the counter of the pictures shown, and the karts with the DS game's bodywork or without. All are kept in
 * the save folder, in display.cfg. */
#include <stdio.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"
#include "plat.h"
#include "dkr_keys.h"

static char s_path[1100];           /* display.cfg, empty: nothing is kept */
static int s_full, s_fps, s_karts;

static void settings_write(void)
{
    char tmp[1110];
    FILE *f;
    int ok;
    snprintf(tmp, sizeof tmp, "%s.tmp", s_path);
    if (!s_path[0] || !(f = fopen(tmp, "w")))
        return;
    fprintf(f, "# Diddy Kong Racing: the picture. 1 is on, 0 is off.\nFULLSCREEN %d\nFPS %d\nORIGINALKARTS %d\n",
            s_full, s_fps, s_karts);
    ok = !ferror(f);
    if (fclose(f) != 0 || !ok || !host_rename(tmp, s_path)) {
        remove(tmp);
        fprintf(stderr, "dkr: %s cannot be written: the settings are not kept\n", s_path);
    }
}

void dkr_settings_load(const char *dir)
{
    char line[128], name[16];
    int on;
    FILE *f;
    if (!dir)
        return;
    snprintf(s_path, sizeof s_path, "%s/display.cfg", dir);
    if (!(f = fopen(s_path, "r")))
        return;
    while (fgets(line, sizeof line, f)) {
        if (sscanf(line, "%15s %d", name, &on) != 2)
            continue;
        if (!strcmp(name, "FULLSCREEN"))
            s_full = on != 0;
        else if (!strcmp(name, "FPS"))
            s_fps = on != 0;
        else if (!strcmp(name, "ORIGINALKARTS"))
            s_karts = on != 0;
    }
    fclose(f);
    if (s_full)
        host_set_full_screen(1);
}

/* (it may have been changed without the menu: by a key or the window's own button) */
void dkr_settings_end(void)
{
    int on = getenv("DKR_FULLSCREEN") ? -1 : host_full_screen();
    if (on >= 0 && on != s_full) {
        s_full = on;
        settings_write();
    }
}

int dkr_full_screen(void) { return host_full_screen(); }

void dkr_set_full_screen(int on)
{
    host_set_full_screen(on);
    s_full = on;
    settings_write();
}

int dkr_fps_shown(void) { return s_fps; }

void dkr_set_fps_shown(int on)
{
    s_fps = on;
    settings_write();
}

int dkr_karts_original(void) { return s_karts; }

void dkr_set_karts_original(int on)
{
    s_karts = on;
    settings_write();
}

/* ---- the counter ------------------------------------------------------------------- */
static volatile int s_rate = -1;

int dkr_fps(void) { return s_rate; }

/* Those the screen showed where the renderer is told of them, else those drawn. The count is of half a
 * second at a time; a picture that stands still needs none drawn, and is no slower for it: such a time
 * is left out */
void dkr_fps_picture(int drawn)
{
    enum { SPAN_MS = 500 };
    static uint64_t since;
    static int pictures, shown, still;
    uint64_t now = host_ticks_ns();
    int at = dkr_frames_shown;
    if (!drawn)
        still = 1;
    else
        pictures++;
    if (since && now - since < SPAN_MS * 1000000ull)
        return;
    if (since && !still) {
        int n = at >= 0 && shown >= 0 && at > shown ? at - shown : pictures;
        s_rate = (int)((double)n * 1e9 / (double)(now - since) + 0.5);
    }
    since = now;
    pictures = still = 0;
    shown = at;
}

/* The host installs its callback before the game thread starts. */
static CrtEdit s_edit;
static _Atomic int s_crt[CRT_RESET];

void dkr_crt_publish(CrtEdit edit, int enabled, const int levels[4])
{
    if (!s_edit)
        s_edit = edit;
    atomic_store(&s_crt[CRT_ENABLED], enabled);
    for (int i = CRT_CURVE; i <= CRT_VIGNETTE; i++)
        atomic_store(&s_crt[i], levels[i - CRT_CURVE]);
}

int dkr_crt_value(int row)
{
    return s_edit && row >= 0 && row < CRT_RESET ? atomic_load(&s_crt[row]) : -1;
}

void dkr_crt_edit(int row, int delta)
{
    if (s_edit)
        s_edit(row, delta);
}
