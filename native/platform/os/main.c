/* main.c: the process. Two things it does:
 *   diddykongracing --convert OUT   the conversion (os/pack.c), once, when the game is
 *                       built: the cartridge's data (romdata.bin, os/romdata.c) made
 *                       native and written as the pack
 *                       (--convert-pass2 TMP is its second run)
 *   play                in a release, the pack made first if this is the first launch (setup/setup.c); the pack loaded, then the game (gameThread, src/system/game.c) on a thread
 *                       of its own; the host's own thread runs the window and the
 *                       keyboard until the window is closed, and then waits for the game
 *                       to come to its end. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "packrt.h"
#include "host.h"
#include "plat.h"
#include "dkr_keys.h"
#include "../render/rdr.h"
#ifdef DKR_FIRST_LAUNCH
#include "../../setup/setup.h"
#endif

#define END_MS 2000             /* how long the game may take to come to its end */

DkrConfig dkr_config;

void gameThread(void);          /* src/system/game.c */

void dkr_log(const char *fmt, ...)
{
    va_list ap;
    if (!getenv("DKR_LOG"))
        return;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
}

static void usage(void)
{
    fprintf(stderr,
            "usage: diddykongracing [--headless] [--frames N] [--script FILE]\n"
            "                     [--shots DIR --shot-at F1,F2,...]\n"
#ifndef DKR_FIRST_LAUNCH
            "       diddykongracing --convert OUT   (the cartridge's data, DKR_ROMDATA or romdata.bin, into the game's data)\n"
#else
            "                     [--rom FILE --dsrom FILE [--go]]\n"
            "  --go        sets up without a window, on the first launch\n"
#endif
            "  --headless  no window, no sound out, as fast as it can\n"
            "  --frames    end after N retraces, 60 a second\n"
            "  --script    the controllers from a file (its form: os/si.c)\n"
            "  --shots     save the frames shown at the retraces --shot-at names as PNGs\n");
    exit(2);
}

/* the window's events until the run ends */
static void window_run(void)
{
    host_event ev;
    while (!dkr_os_finished() && !dkr_os_ending()) {
        if (!host_poll_event(&ev, 10))
            continue;
        switch (ev.type) {
        case HOST_EV_CLOSE:
            dkr_os_end();
            break;
        case HOST_EV_FOCUS:             /* in the background: paused, nothing held */
            if (!dkr_scripted())        /* (a scripted run goes on there) */
                dkr_os_pause(!ev.down);
            if (!ev.down)
                dkr_input_release();
            break;
        case HOST_EV_KEY:
            dkr_os_lock();
            dkr_input_key(ev.vk, ev.down);
            dkr_os_unlock();
            break;
        case HOST_EV_TOUCH:
            dkr_os_lock();
            if (!dkr_menu_is_open())
                dkr_touch_event(ev.id, ev.phase, ev.x, ev.y);
            else if (ev.phase != HOST_TOUCH_UP)
                dkr_input_point(ev.x, ev.y, ev.phase == HOST_TOUCH_DOWN);
            dkr_os_unlock();
            break;
        case HOST_EV_POINT:
            dkr_os_lock();
            dkr_input_point(ev.x, ev.y, ev.down);
            dkr_os_unlock();
            break;
        case HOST_EV_TEXT:
            dkr_os_lock();
            dkr_touch_char(ev.vk);
            dkr_os_unlock();
            break;
        case HOST_EV_BACK:
            dkr_os_lock();
            if (!dkr_input_back(ev.down))
                dkr_touch_back(ev.down);
            dkr_os_unlock();
            break;
        }
    }
    dkr_settings_end();
    dkr_os_end();
    dkr_os_wait(END_MS);
}

int dkr_can_quit(void) { return host_can_quit(); }

/* (a phone's host has the process's own main, and calls this one dkr_main: link.sh) */
int main(int argc, char **argv);
int main(int argc, char **argv)
{
    int i, keep;
#ifndef DKR_FIRST_LAUNCH
    const char *convert = NULL;
#endif
    int pass2 = 0;
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--headless")) dkr_config.headless = 1;
        else if (!strcmp(argv[i], "--frames") && i + 1 < argc) dkr_config.frames = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--script") && i + 1 < argc) dkr_config.script = argv[++i];
        else if (!strcmp(argv[i], "--shots") && i + 1 < argc) dkr_config.shot_dir = argv[++i];
        else if (!strcmp(argv[i], "--shot-at") && i + 1 < argc) dkr_config.shot_at = argv[++i];
#ifndef DKR_FIRST_LAUNCH
        else if (!strcmp(argv[i], "--convert") && i + 1 < argc) convert = argv[++i];
        else if (!strcmp(argv[i], "--convert-pass2") && i + 1 < argc) { convert = argv[++i]; pass2 = 1; }
#endif
#ifdef DKR_FIRST_LAUNCH
        else if (!strcmp(argv[i], "--rom") && i + 1 < argc) setup_given[SETUP_N64] = argv[++i];
        else if (!strcmp(argv[i], "--dsrom") && i + 1 < argc) setup_given[SETUP_DS] = argv[++i];
        else if (!strcmp(argv[i], "--go")) setup_go = 1;
#endif
        else usage();
    }
#ifndef DKR_FIRST_LAUNCH
    if (convert)                        /* no window, no host: the data only */
        return dkr_convert(convert, pass2);
#endif
#ifdef DKR_FIRST_LAUNCH                 /* a release: the data is made the first time, from the player's ROMs */
    if (!getenv(DKR_PACK_ENV) && !setup_first_launch())
        return 0;
#endif
    dkr_os_init();
    host_init(argc, argv);
    if (dkr_config.script)
        dkr_script_load(dkr_config.script);
    if (!dkr_pack_load()) {
#ifdef DKR_FIRST_LAUNCH
        setup_forget();
#define AGAIN "Start the game again: it will be made anew."
#else
#define AGAIN "Build the game again."
#endif
        if (!dkr_config.headless)
            host_message_box("The game's data (" DKR_PACK_NAME ") is missing or damaged. " AGAIN, "Diddy Kong Racing");
        host_shutdown();
        return 1;
    }
    /* a scripted or headless run is the same every time: it has the default keys and new
       paks and saves that are gone after it, unless a folder is named for them */
    keep = (!dkr_scripted() && !dkr_config.headless) || getenv("DKR_SAVEDIR") || getenv("DKR_HOMEDIR");
    dkr_keys_load(keep ? host_save_dir() : NULL);
    dkr_saves_init(keep ? host_save_dir() : NULL);
    dkr_settings_load(keep ? host_save_dir() : NULL);
    dkr_gfx_init();
    dkr_audio_init();
    if (!dkr_config.headless) {
        if (!host_window_open(1280, 720, "Diddy Kong Racing")) {
            fprintf(stderr, "dkr: no window\n");
            host_shutdown();
            return 1;
        }
        rdr_window();
    }
    dkr_os_start(gameThread);
    if (dkr_config.headless)
        dkr_os_wait(0xFFFFFFFFu);
    else
        window_run();
    fprintf(stderr, "dkr: %u retraces\n", dkr_frame());
    dkr_audio_end();
    host_shutdown();
    fflush(NULL);
    /* (the mixer's thread, and a game that did not come to its end, stop here) */
    _Exit(0);
}
