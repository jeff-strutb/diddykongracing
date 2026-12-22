/* thread.c: the game's run: its thread with the retraces, the display's thread, the clock, the
 * mixer's tick and the sound's lock (include/machine.h, dkr_os.h).
 *
 * The game runs on one thread of its own (gameThread); the host's own thread keeps
 * the window and the keyboard. The game's ticks are 60 a second, as the console's retraces
 * were, by the clock and by nothing else: the game's wait lasts until the next is due. The
 * display has a thread too, which draws a picture for each refresh of the display (gfx/gfx.c),
 * between the last ticks, and is held back by the display alone. The mixer is a third, woken
 * every tick the sound sets. The clock is the host's, counted in the console counter's ticks;
 * while the window is in the background it stands still, and with it the game, the display
 * and the mixer.
 *
 * Without a window (--headless) there is no display thread and time is not the
 * host's: a retrace comes whenever the game waits for one, the clock moves on by a
 * sixtieth of a second with it, and the game goes on once the mixer has done the
 * ticks it owes. So a scripted run is the same every time, and as fast as it can be.
 * With DKR_REALTIME=N it takes the time a window's run takes, or an N-th of that. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"
#include "machine.h"
#include "plat.h"
#include "../render/rdr.h"
#include "../render/rdr_batch.h"

#define TICKS_HZ ((uint64_t)DKR_TICKS_HZ)
#define RETRACE_HZ 60
#define NS 1000000000ull
#define RETRACES_KEPT 2             /* the console kept two for a game that was busy */
#define FOR_EVER 0xFFFFFFFFu
#define STALL (NS / 5)              /* not looked at for so long, the clock has stood still */

static host_mutex *G;               /* all that follows, and the input */
static host_cond *s_changed;        /* a tick to draw, the mixer rests, or something ended */
static host_mutex *s_sound;         /* the sound's state */
static uint64_t s_t0;               /* host ns at tick 0, moved on while paused */
static uint64_t s_looked;           /* host ns when the clock was last looked at */
static uint64_t s_stopped;          /* host ns when the clock stopped, while it is stopped */
static volatile int s_paused;
static int s_pause_asked;           /* it is to be paused, */
static int s_keep;                  /* but a game over the network runs */
static uint64_t s_real_next;        /* DKR_REALTIME: the next retrace without a window, host ns */
static volatile uint32_t s_frame;   /* the last retrace the game was let go for */
static volatile int s_ending;       /* the run is to end */
static int s_game_over, s_display_over;

volatile int dkr_frames_shown = -1;

void dkr_os_init(void)
{
    G = host_mutex_new();
    s_changed = host_cond_new();
    s_sound = host_mutex_new();
    s_t0 = s_looked = host_ticks_ns();
}

/* ---- the clock ----------------------------------------------------------------- */
/* The game's, the mixer's and the display's threads look at it many times a second. When none did
 * for a fifth of a second the host itself stood still (it slept, or the program was stopped):
 * the time that took is left out, rather than raced after. */
uint64_t dkr_count(void)
{
    uint64_t ns, now;
    if (dkr_config.headless)
        return (uint64_t)s_frame * TICKS_HZ / RETRACE_HZ;
    host_mutex_lock(G);
    now = host_ticks_ns();
    if (!s_paused && now - s_looked > STALL)
        s_t0 += now - s_looked;
    s_looked = now;
    ns = (s_paused ? s_stopped : now) - s_t0;
    host_mutex_unlock(G);
    return ns / NS * TICKS_HZ + ns % NS * TICKS_HZ / NS;
}

uint32_t dkr_clock(void) { return (uint32_t)dkr_count(); }
uint32_t dkr_frame(void) { return s_frame; }
double dkr_retraces(void) { return (double)dkr_count() * RETRACE_HZ / (double)TICKS_HZ; }

/* under G */
static void pause_now(void)
{
    int on = s_pause_asked && !s_keep;
    if (on && !s_paused) {
        s_stopped = host_ticks_ns();
        s_paused = 1;
    } else if (!on && s_paused) {
        s_looked = host_ticks_ns();
        s_t0 += s_looked - s_stopped;
        s_paused = 0;
    }
    host_cond_broadcast(s_changed);
}

void dkr_os_pause(int on)
{
    host_mutex_lock(G);
    s_pause_asked = on;
    pause_now();
    host_mutex_unlock(G);
}

void dkr_os_keep(int on)
{
    host_mutex_lock(G);
    s_keep = on;
    pause_now();
    host_mutex_unlock(G);
}

/* DKR_REALTIME: a run without a window keeps time, so many times as fast; 0: it does not */
int dkr_os_speed(void)
{
    static int speed = -1;
    if (speed < 0) {
        const char *real = getenv("DKR_REALTIME");
        speed = real && dkr_config.headless ? atoi(real) : 0;
        if (speed < 0)
            speed = 0;
    }
    return speed;
}

void dkr_os_shift(int microseconds)
{
    host_mutex_lock(G);
    s_t0 += (int64_t)microseconds * 1000;
    s_real_next += (int64_t)microseconds * 1000 / (dkr_os_speed() ? dkr_os_speed() : 1);
    host_mutex_unlock(G);
}

int dkr_os_paused(void) { return s_paused; }

void dkr_os_changed(void)
{
    host_mutex_lock(G);
    host_cond_broadcast(s_changed);
    host_mutex_unlock(G);
}

void dkr_os_lock(void)   { host_mutex_lock(G); }
void dkr_os_unlock(void) { host_mutex_unlock(G); }

/* ---- the sound's lock ---------------------------------------------------------- */
void MachineSoundLock(void)   { host_mutex_lock(s_sound); }
void MachineSoundUnlock(void) { host_mutex_unlock(s_sound); }

/* ---- the display's thread ------------------------------------------------------- */
/* DKR_STATS: once a second: the game's ticks and the pictures drawn, those the screen showed where
 * the renderer is told, the longest time from one picture to the next, and the time each took
 * (without the wait for the display it is mostly the drawing) */
static void stats(uint64_t took)
{
    static int on = -1;
    static uint64_t t0, last, worst, spent, most;
    static uint32_t f0;
    static int s0, n;
    uint64_t now;
    if (on < 0)
        on = getenv("DKR_STATS") != NULL;
    if (!on)
        return;
    now = host_ticks_ns();
    if (last && now - last > worst)
        worst = now - last;
    last = now;
    spent += took;
    if (took > most)
        most = took;
    n++;
    if (t0 && now - t0 >= NS) {
        double sec = (double)(now - t0) / 1e9;
        int shown = dkr_frames_shown;
        char sh[40] = "";
        if (shown >= 0)
            snprintf(sh, sizeof sh, " (%.1f shown)", (shown - (s0 < 0 ? 0 : s0)) / sec);
        fprintf(stderr, "stats: %.1f ticks/s, %.1f pictures/s%s, longest gap %.1f ms, a picture %.2f ms avg %.1f max\n",
                (s_frame - f0) / sec, n / sec, sh, (double)worst / 1e6, (double)spent / 1e6 / n, (double)most / 1e6);
        t0 = 0;
    }
    if (!t0) {
        t0 = now;
        f0 = s_frame;
        s0 = dkr_frames_shown;
        worst = spent = most = 0;
        n = 0;
    }
}

static void *display_main(void *v)
{
    (void)v;
    host_thread_interactive();
    while (!s_ending) {
        void *window = host_window_take();
        uint64_t t;
        int idle, away, drawn;
        dkr_gfx_window(window);
        host_mutex_lock(G);
        away = !window && s_paused;                     /* (a phone's app that is not on the screen) */
        idle = away || dkr_gfx_idle();
        if (idle) {
            host_window_give();
            if (!s_ending)
                host_cond_wait(s_changed, G, away ? 50 : 10);
        }
        host_mutex_unlock(G);
        if (idle) {
            dkr_fps_picture(0);
            continue;
        }
        t = host_ticks_ns();
        drawn = dkr_gfx_picture();
        host_window_give();
        dkr_fps_picture(drawn);
        if (drawn)
            stats(host_ticks_ns() - t);
        else
            host_sleep_ms(5);
    }
    host_window_take();                                 /* nothing more is drawn: let go of it */
    rdr_window_now(NULL);
    host_window_give();
    host_mutex_lock(G);
    s_display_over = 1;
    host_cond_broadcast(s_changed);
    host_mutex_unlock(G);
    return NULL;
}

/* ---- the mixer's tick ----------------------------------------------------------- */
static uint64_t s_tick_len, s_tick_t0, s_tick_done;     /* in the clock's ticks */
static void (*s_mixer)(void *);
static int s_mixer_rests;           /* it waits, and no tick is owed */

/* the mixer's period, counted from now */
void dkr_audio_tick(uint32_t usec)
{
    host_mutex_lock(G);
    s_tick_len = (uint64_t)usec * TICKS_HZ / 1000000ull;
    if (!s_tick_len)
        s_tick_len = 1;
    s_tick_t0 = dkr_count();
    s_tick_done = 0;
    host_mutex_unlock(G);
}

/* under G: a tick is owed */
static int tick_owed(void)
{
    return s_tick_len && (dkr_count() - s_tick_t0) / s_tick_len > s_tick_done;
}

/* the mixer's next tick: the one it is owed, at once; if it ran more than two ticks
 * late, the others are gone. Without a window it has them all. At the end of the run
 * it is held here. */
void dkr_audio_wait(void)
{
    host_mutex_lock(G);
    for (;;) {
        uint64_t now = dkr_count();
        uint32_t ms = 10;
        if (!s_ending && tick_owed()) {
            uint64_t owed = (now - s_tick_t0) / s_tick_len;
            if (!dkr_config.headless && owed > s_tick_done + 2)
                s_tick_done = owed - 2;
            s_tick_done++;
            break;
        }
        s_mixer_rests = 1;
        host_cond_broadcast(s_changed);
        if (s_ending || s_paused || dkr_config.headless || !s_tick_len) {
            host_cond_wait(s_changed, G, s_ending ? FOR_EVER : 100);
        } else {
            ms = (uint32_t)((s_tick_t0 + (s_tick_done + 1) * s_tick_len - now) * 1000ull / TICKS_HZ);
            host_mutex_unlock(G);
            host_sleep_ms(ms ? ms : 1);
            host_mutex_lock(G);
        }
    }
    s_mixer_rests = 0;
    host_mutex_unlock(G);
}

static void *mixer_main(void *v)
{
    (void)v;
    host_thread_interactive();
    s_mixer(NULL);
    return NULL;
}

void dkr_audio_start(void (*mixer)(void *))
{
    s_mixer = mixer;
    host_thread_start(mixer_main, NULL);
}

/* ---- the game's thread ---------------------------------------------------------- */
/* The window's shape. It is looked at once a retrace, so that all of a tick is drawn for one */
static f32 s_wide = 1, s_tall = 1;

static void view(void)
{
    int w = 0, h = 0, tw, th;
    float shape;
    if (!dkr_config.headless) {
        host_window_pixels(&w, &h);
        if (w <= 0 || h <= 0)
            return;                             /* (as it was, while it is minimised) */
    }
    rdr_target_size(w, h, &tw, &th);
    shape = (float)tw * 3 / ((float)th * 4);
    s_wide = shape > 1 ? shape : 1;
    s_tall = shape < 1 ? 1 / shape : 1;
}

void MachineView(f32 *wide, f32 *tall)
{
    *wide = s_wide;
    *tall = s_tall;
}

/* under G: the last retrace asked for (--frames) has come */
static void last_retrace(void)
{
    if (dkr_config.frames && s_frame >= (uint32_t)dkr_config.frames)
        s_ending = 1;
}

/* The game waits for the next retrace. Up to two that came while it was busy are
 * waiting for it, as many as the console kept; more are gone. */
void MachineRetraceWait(void)
{
    host_mutex_lock(G);
    if (dkr_config.headless) {
        int tries, real = dkr_os_speed();
        if (real) {                     /* (several that play with each other have to keep time) */
            uint64_t now = host_ticks_ns(), next = s_real_next + NS / RETRACE_HZ / (unsigned)real;
            if (next + STALL < now)
                next = now;
            s_real_next = next;
            host_mutex_unlock(G);
            host_sleep_until(next);
            host_mutex_lock(G);
        }
        s_frame++;
        host_mutex_unlock(G);
        dkr_gfx_retrace(s_frame);
        host_mutex_lock(G);
        /* (one that does not come to rest at all is not waited for for ever: from there on the
           run may differ from another) */
        for (tries = 0; s_mixer && !s_ending && (tick_owed() || !s_mixer_rests) && tries < 1000; tries++) {
            host_cond_broadcast(s_changed);
            host_cond_wait(s_changed, G, 10);
        }
        if (tries == 1000)
            fprintf(stderr, "dkr: retrace %u: the mixer does not come to rest\n", (unsigned)s_frame);
        last_retrace();                 /* (after its sound, which so is in DKR_WAV's file) */
    }
    while (!dkr_config.headless && !s_ending) {
        uint32_t come;
        uint64_t next;
        if (s_paused) {
            host_cond_wait(s_changed, G, 100);
            continue;
        }
        come = (uint32_t)(dkr_count() * RETRACE_HZ / TICKS_HZ);
        if (come > s_frame) {
            if (come - s_frame > RETRACES_KEPT)
                s_frame = come - RETRACES_KEPT;
            s_frame++;
            last_retrace();
            break;
        }
        next = s_t0 + (uint64_t)(s_frame + 1) * NS / RETRACE_HZ + 100;  /* (surely past it) */
        host_mutex_unlock(G);
        host_sleep_until(next);
        host_mutex_lock(G);
    }
    host_mutex_unlock(G);
    view();
}

s32 MachineRunEnds(void) { return s_ending; }

static void (*s_run)(void);

/* floats too small to be kept whole become 0, as on the console, whatever the processor */
static void tiny_floats_off(void)
{
#if defined(__aarch64__)
    unsigned long long r;

    __asm__ volatile("mrs %0, fpcr" : "=r"(r));
    __asm__ volatile("msr fpcr, %0" : : "r"(r | 1ull << 24));
#elif defined(__x86_64__)
    unsigned r;

    __asm__ volatile("stmxcsr %0" : "=m"(r));
    r |= 0x8040;
    __asm__ volatile("ldmxcsr %0" : : "m"(r));
#endif
}

static void *game_main(void *v)
{
    (void)v;
    tiny_floats_off();
    host_thread_interactive();
    s_run();
    host_mutex_lock(G);
    s_ending = 1;
    s_game_over = 1;
    host_cond_broadcast(s_changed);
    host_mutex_unlock(G);
    return NULL;
}

/* the game on a thread of its own, and the display's; the window is open */
void dkr_os_start(void (*run)(void))
{
    s_run = run;
    s_t0 = s_looked = host_ticks_ns();
    view();
    if (dkr_config.headless)
        s_display_over = 1;
    else
        host_thread_start(display_main, NULL);
    host_thread_start(game_main, NULL);
}

void dkr_os_end(void)
{
    host_mutex_lock(G);
    s_ending = 1;
    host_cond_broadcast(s_changed);
    host_mutex_unlock(G);
}

int dkr_os_ending(void) { return s_ending; }

int dkr_os_finished(void)
{
    int r;
    host_mutex_lock(G);
    r = s_game_over && s_display_over;
    host_mutex_unlock(G);
    return r;
}

int dkr_os_wait(uint32_t timeout_ms)
{
    uint64_t until = host_ticks_ns() + (uint64_t)timeout_ms * 1000000ull;
    int r;
    host_mutex_lock(G);
    while (!(r = s_game_over && s_display_over) && (timeout_ms == FOR_EVER || host_ticks_ns() < until))
        host_cond_wait(s_changed, G, timeout_ms == FOR_EVER ? FOR_EVER : 20);
    host_mutex_unlock(G);
    return r;
}
