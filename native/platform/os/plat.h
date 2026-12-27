/* plat.h: the platform layer's internals (platform/os, gfx, audio).
 *
 * What the game asks of the machine (include/machine.h, dkr_os.h) is done here on
 * the host. The game runs on a thread of its own, 60 ticks a second (retraces, as on the
 * console); the display's thread draws pictures from its last ticks, one for each refresh of
 * the display, whatever that is; the mixer has a third. The host's own thread keeps the
 * window and the keyboard. */
#ifndef DKR_PLAT_H
#define DKR_PLAT_H
#include <stddef.h>
#include <stdint.h>
#include "dkr_os.h"

/* ---- the run ---------------------------------------------------------------- */
typedef struct DkrConfig {
    int  headless;          /* no window; the retraces come as fast as the game takes them */
    int  frames;            /* stop after this many retraces (0: never) */
    const char *script;     /* scripted controllers (os/si.c) */
    const char *shot_dir;   /* save frames as PNGs here: */
    const char *shot_at;    /* ... at these retraces (a comma list) */
} DkrConfig;
extern DkrConfig dkr_config;

void dkr_log(const char *fmt, ...);

/* ---- the run and the clock (os/thread.c) ------------------------------------ */
#define DKR_TICKS_HZ 46875000u              /* the clock's ticks a second, the console counter's */
uint64_t dkr_count(void);                   /* the clock: ticks since the start; it stands still
                                               while the window is in the background */
uint32_t dkr_frame(void);                   /* the last retrace the game was let go for */
double dkr_retraces(void);                  /* the clock in retraces */
void dkr_os_init(void);                     /* the locks; before anything else here */
void dkr_os_start(void (*run)(void));       /* run it (gameThread) on the game's thread */
void dkr_os_pause(int on);                  /* time stands still */
int  dkr_os_paused(void);
void dkr_os_keep(int on);                   /* and now it does not, whoever asks: a game over the network runs */
int  dkr_os_speed(void);                    /* DKR_REALTIME: how fast a run without a window goes; 0: it keeps no time */
void dkr_os_shift(int microseconds);        /* the ticks to come are moved, later when above 0 */
void dkr_os_end(void);                      /* ask the game to come to its end */
int  dkr_os_ending(void);                   /* it was asked to */
int  dkr_os_finished(void);                 /* the game and the display have ended */
int  dkr_os_wait(uint32_t timeout_ms);      /* wait for that (0xFFFFFFFF: for ever); 1 when they have */
void dkr_os_lock(void);                     /* the input's lock: the host's thread sets the keys */
void dkr_os_unlock(void);                   /* the game's thread reads */
void dkr_os_changed(void);                  /* there is a new tick to draw */
extern volatile int dkr_frames_shown;       /* pictures the screen showed, counted by the renderer; -1:
                                               it does not */

/* ---- the controllers (os/si.c) ---------------------------------------------- */
void dkr_script_load(const char *path);     /* the controllers from a script from here on */
int  dkr_scripted(void);
void dkr_keys_load(const char *dir);        /* the keys, and keys.cfg in that folder over them (NULL: none) */
void dkr_input_key(int vk, int down);       /* a key (a Win32 virtual key) went down or up */
void dkr_input_release(void);               /* nothing held any more, the motors stopped */
int  dkr_input_point(float x, float y, int pressed);    /* the pointer or a finger, the window's pixels; 0: */
int  dkr_input_back(int down);              /* and Android's Back: the pause menu is not there to take it */

/* ---- the settings of the picture (os/settings.c; dkr_keys.h is the menu's side) ------------- */
void dkr_settings_load(const char *dir);    /* display.cfg in that folder (NULL: none, and none is kept) */
void dkr_settings_end(void);                /* the window as the player leaves it is the next run's */
void dkr_fps_picture(int drawn);            /* the display's thread: a picture was drawn, or none was due */

/* ---- touch (os/touch.c; drawn by gfx/touchpad.c; dkr_touch.h is the game's side of it) ----- */
/* All but dkr_touch_look and dkr_touch_there are called under the input's lock */
typedef struct DkrTouch {
    unsigned held;                          /* a bit for each input (dkr_keys.h) */
    float x, y;                             /* the stick in the console's units, y up; round: -1..1, y down */
    int round;
} DkrTouch;
void dkr_touch_event(int id, int phase, float x, float y);   /* a finger (host.h's phases), the window's pixels */
void dkr_touch_char(int c);                 /* typed on the system's keyboard; 0: the player has put it away */
void dkr_touch_back(int down);              /* Android's Back: START at the wheel, else B */
void dkr_touch_release(void);               /* no finger is down any more */
int  dkr_touch_held(void);                  /* fingers down */
void dkr_touch_read(DkrTouch *out);         /* the game's thread, once a tick */
void dkr_touch_hide(void);                  /* a controller or a key is used: gone until the next touch */
int  dkr_touch_there(void);                 /* 1 when the machine is worked by touch; any thread */
enum { DKR_SPOT_WHEEL, DKR_SPOT_RING, DKR_SPOT_KNOB, DKR_SPOT_BRAKE, DKR_SPOT_ITEM, DKR_SPOT_SLIDE,
       DKR_SPOT_PAUSE, DKR_SPOT_BACK, DKR_SPOT_GO, DKR_SPOT_ICON, DKR_SPOT_USES, DKR_SPOT_TYPED, DKR_SPOT_KINDS };
enum { DKR_SPOTS = 12, DKR_SPOTS_SOON = 60, DKR_SPOT_TEXT = 32 };
typedef struct DkrSpot {                    /* what is drawn of it, the window's pixels */
    int what;
    float x, y, w, h;                       /* its middle and its size */
    float turn, alpha;                      /* the wheel's, clockwise */
    float k;                                /* pixels to a point */
    float grow;                             /* times its size */
    int on;                                 /* it is held */
    int item;                               /* the item button: DkrTouchGame.colour, -1 none; its picture's number; the uses */
    char text[DKR_SPOT_TEXT];               /* a pedal's name, what is typed, or the word to go */
} DkrSpot;
int  dkr_touch_look(DkrSpot spot[DKR_SPOTS]);   /* how many there are */
int  dkr_touch_soon(DkrSpot spot[DKR_SPOTS_SOON]);  /* all there can be in this window, the first needed first */
void dkr_touch_draw(float w, float h);      /* the display's thread, last in a picture w by h of the game's pixels */

int  dkr_can_quit(void);                    /* the program may end itself (host_can_quit) */

/* ---- the saves and the Controller Paks (os/io.c) -------------------------------- */
void dkr_saves_init(const char *dir);        /* where their files are; NULL: kept in memory only */

/* ---- the picture (gfx/gfx.c) ---------------------------------------------- */
void dkr_gfx_init(void);
void dkr_gfx_retrace(uint32_t frame);       /* without a window: this retrace has come */
void dkr_gfx_window(void *window);          /* the display's thread: the window it draws into now, NULL: none */
int  dkr_gfx_idle(void);                    /* the display's thread: 1 when the last picture still stands */
int  dkr_gfx_picture(void);                 /* the next one, when the display takes it; 0: there is none */

/* ---- audio out (audio/out.c) ------------------------------------------------ */
void dkr_audio_init(void);
void dkr_audio_end(void);                   /* the run is over: DKR_WAV's file is made whole */
/* the output's low-pass cut, Hz (0: none past the resampler's own; audio/out.c) */
void dkr_audio_lowpass(int hz);
/* what the mixer made: stereo floats (-1..1), interleaved, at the rate it mixes at */
void dkr_audio_buffer(const float *lr, int frames, int rate);
#endif
