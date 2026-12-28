/* host.h: what each operating system supplies under the platform layer (os, gfx,
 * audio, render).
 *
 *   host/posix    time, threads, files and the network (all but Windows)
 *   host/win32    the same on Windows
 *   host/null     no window, no input, no sound (--headless runs, the conversion)
 *   host/macos    a Cocoa window, keyboard and game controllers, Core Audio
 *   host/windows  a Win32 window and keyboard, WASAPI
 *   host/linux    window, keyboard and sound over SDL 3
 *   host/sdl      game controllers through SDL 3 (host/windows, host/linux)
 *   host/desktop  what a phone has and these do not: no touch, a window that stays
 *   host/ios      the app and its scene, touch, keyboard, Core Audio (iPhone, iPad)
 *   host/android  a native activity, touch, keyboard, controllers, AAudio
 *   host/apple    game controllers through GameController (host/macos, host/ios)
 *
 * Environment, for all of them:
 *   DKR_SAVEDIR     the save folder
 *   DKR_RESDIR      the folder of the program's own files
 *   DKR_FULLSCREEN  1: the window opens full screen
 *   DKR_NOACTIVATE  1: the window opens without taking the focus */
#ifndef DKR_HOST_H
#define DKR_HOST_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- time ----------------------------------------------------------------------- */
uint64_t host_ticks_ns(void);                 /* monotonic, arbitrary origin */
void     host_sleep_ms(uint32_t ms);
/* wait until host_ticks_ns() is t, as exactly as the system can (well within a millisecond) */
void     host_sleep_until(uint64_t t);

/* ---- threads and synchronisation ------------------------------------------------ */
typedef struct host_mutex  host_mutex;        /* recursive */
typedef struct host_cond   host_cond;
typedef struct host_thread host_thread;

host_mutex  *host_mutex_new(void);
void         host_mutex_lock(host_mutex *m);
void         host_mutex_unlock(host_mutex *m);
host_cond   *host_cond_new(void);
/* 0 when signalled, 1 on timeout; timeout_ms 0xFFFFFFFF waits for ever */
int          host_cond_wait(host_cond *c, host_mutex *m, uint32_t timeout_ms);
void         host_cond_broadcast(host_cond *c);
host_thread *host_thread_start(void *(*fn)(void *), void *arg);
/* the calling thread keeps time for the game (paces frames, feeds the sound): ask the
 * system to wake it on time */
void         host_thread_interactive(void);

/* ---- files ----------------------------------------------------------------------- */
int         host_mkdir(const char *path);     /* nonzero when it is there */
/* from takes to's name, replacing a file there (as POSIX rename does; the Windows C
 * runtime's rename will not): nonzero when done */
int         host_rename(const char *from, const char *to);
/* the player's saves and settings, in the game's own folder: "saves" beside the program on Windows and Linux, and on
 * the Mac in "Diddy Kong Racing Data" beside the app, for what is in an app goes with it at an update; on a phone the
 * app's own files. Where the game's folder cannot be written: desktop/savedir.c */
const char *host_save_dir(void);
/* (macOS, Linux) the game's own folder, and the player's own one of the system, ~/Library/Application Support/Diddy Kong
 * Racing or $XDG_DATA_HOME/Diddy Kong Racing (~/.local/share), which only has notes of where the game is. DKR_HOMEDIR
 * names another for the second */
const char *host_game_dir(void);
const char *host_own_dir(void);
/* where the program's own files are: a macOS app's Resources, else the executable's
 * folder */
const char *host_resource_dir(void);
#ifdef __ANDROID__
/* a file inside the app's package (its assets), as it lies there; NULL: there is none. It stays */
const void *host_asset(const char *name, size_t *n);
#endif

/* ---- window and keyboard ---------------------------------------------------------- */
enum {
    HOST_EV_NONE,
    HOST_EV_KEY,          /* vk (a Win32 virtual key), down */
    HOST_EV_FOCUS,        /* down: 1 gained, 0 lost */
    HOST_EV_CLOSE,        /* the window is to be closed, or the program to quit */
    HOST_EV_TOUCH,        /* a finger: id (its own while it is down), phase, x, y */
    HOST_EV_TEXT,         /* vk: a character typed on the keyboard host_text shows, '\b', '\r', or 0:
                             the player has put it away */
    HOST_EV_BACK,         /* Android's Back, down */
    HOST_EV_POINT         /* the mouse has moved to x, y; down: and its button was pressed there. Only
                             while host_cursor shows it */
};
enum { HOST_TOUCH_DOWN, HOST_TOUCH_MOVE, HOST_TOUCH_UP };
typedef struct host_event {
    int type;
    int vk, down;
    int id, phase;
    float x, y;           /* the window's pixels, y down */
} host_event;

/* a window whose drawing area is width x height points, or less where the screen has no room.
 * It takes any size and any shape: it is resized freely, with no ratio kept and no largest
 * size, goes full screen, and is drawn while it is being resized */
int  host_window_open(int width, int height, const char *title);
void host_window_close(void);
/* the whole screen (1) or a window (0), as it is now, -1 where there is no choice; and one asked for,
 * before the window is opened too. Any thread */
int  host_full_screen(void);
void host_set_full_screen(int on);
/* the mouse's arrow over the window, which is not there to begin with. Any thread */
void host_cursor(int on);
/* the next event, waiting up to wait_ms for one; 1 if *ev was filled */
int  host_poll_event(host_event *ev, uint32_t wait_ms);
void host_message_box(const char *text, const char *caption);
/* what a GPU renderer draws into: the window's HWND on Windows, its CAMetalLayer on
 * macOS and iOS, its SDL_Window on Linux, its ANativeWindow on Android; NULL without a window */
void *host_window_handle(void);
/* The display's thread, around each picture: the handle as it is now, which stays good until it is
 * given back. A phone takes the window away when the app leaves the screen: NULL then, and the system
 * is held up until the display's thread has seen that, let go of the window, and given it back */
void *host_window_take(void);
void host_window_give(void);
/* Vulkan's (host/linux, host/android): the instance extensions a surface on the window needs, 0
 * when there is no Vulkan; and the surface (a VkSurfaceKHR) made in instance, 1 when made */
int  host_vk_extensions(const char *const **names, uint32_t *n);
int  host_vk_surface(void *window, void *instance, void *surface);
/* the window's drawing area in pixels as it is now (0 x 0 without a window); any thread may
 * ask. On macOS the layer is kept to it */
void host_window_pixels(int *w, int *h);
/* 1 while some of the window can be seen: not minimised, not hidden; any thread */
int  host_window_shown(void);
/* 1 when the machine is worked by touch; scale: the pixels to a point (1/160 of an inch or so), inset:
 * what of the window's left, top, right and bottom, in pixels, a corner or a camera takes; any thread */
int  host_touch(float *scale, int inset[4]);
/* the system's keyboard on the screen: shown (or shown again), or put away. While it is there what is
 * typed comes as HOST_EV_TEXT, from a real keyboard too, and not as keys. Any thread; nothing where
 * there is no touch */
void host_text(int on);

/* ---- sound out --------------------------------------------------------------------- */
/* the callback fills frames of interleaved stereo float */
typedef void (*host_audio_fn)(float *lr, int frames, void *user);
int  host_audio_open(int rate, host_audio_fn fn, void *user);
void host_audio_close(void);

/* ---- game controllers --------------------------------------------------------------- */
/* Up to four, in the order they were connected: each keeps its place until it is pulled,
 * and one that comes takes the first free place.
 *   x, y     left stick, -1..1, y positive downward
 *   rx, ry   right stick, likewise
 *   buttons  0 A  1 B  2 X  3 Y  4 LB  5 RB  6 view  7 menu  8 L3  9 R3
 *            10 LT  11 RT (past half)  12-15 d-pad up/right/down/left
 * The buttons are named by where they are on an Xbox pad: A is the lowest of the four. */
#define HOST_PADS 4
typedef struct host_pad {
    float    x, y;
    float    rx, ry;
    unsigned buttons;
} host_pad;
int host_pad_there(int i);              /* 1 while the i-th place has one */
int host_pad_read(int i, host_pad *p);  /* the same; its state, at rest when there is none */
int host_pad_name(int i, char *buf, int n); /* its maker's name for it; 0 when there is none */
int host_pad_rumble(int i, int on);     /* its motor, held until changed; 1 when it has one */
int host_rumble(int on);                /* the machine's own (a phone's), likewise */

/* ---- the local network ------------------------------------------------------------------ */
/* Packets over UDP and IPv4. Addresses are numbers: 192.168.0.1 is 0xC0A80001 */
typedef struct host_net_if {
    uint32_t ip, mask;                  /* this machine's address on one of its networks */
} host_net_if;
/* a socket that never waits and may send to all at once; port 0: any free one. -1 when it is taken */
int  host_udp_open(uint16_t port);
void host_udp_close(int s);
int  host_udp_send(int s, uint32_t ip, uint16_t port, const void *data, int size); /* 1 when it was sent */
/* the next packet's size; 0 when there is none; -1: the system has taken the socket away (a phone's
 * does, from an app it held up): open another */
int  host_udp_receive(int s, uint32_t *ip, uint16_t *port, void *data, int room);
int  host_net_ifs(host_net_if *ifs, int most);  /* the networks this machine is in, without its own loop */

/* ---- phones near each other, by Bluetooth or directly by Wi-Fi, without a network (host/near) ----
 * One is the host and the others look for it: every one in reach is linked to it by itself. A link carries
 * packets and has a number, never 0; one by Wi-Fi has bit 23 set, and is the better one. On Android the direct Wi-Fi
 * is a small network that the host makes: whoever is in it is reached by UDP, not by a link. */
enum { HOST_NEAR_MAX = 1400, HOST_NEAR_ALL = 0, HOST_NEAR_WIFI = 0x800000 };
enum {
    HOST_NEAR_OFF,                      /* the links go too, a moment later */
    HOST_NEAR_HOST,                     /* can be found */
    HOST_NEAR_SEARCH,                   /* finds hosts and links to them */
    HOST_NEAR_KEEP                      /* neither: the links there are stay, and the radio has nothing else to do */
};
enum {
    HOST_NEAR_IDLE,
    HOST_NEAR_ON,
    HOST_NEAR_REFUSED,                  /* the player has to allow it in the system */
    HOST_NEAR_NO_RADIO                  /* Wi-Fi and Bluetooth are turned off */
};
int  host_near_can(void);               /* 1 where there is such a thing */
/* The first time, the system asks the player for permission. Without it there is never a link. */
void host_near_set(int mode);
int  host_near_state(void);
/* 1 when the host's network is there (Android): any device can come into it, by this name and password */
int  host_near_network(const char **name, const char **password);
/* to a link or to all: n, or -1 when there is none, or no room for a large one now */
int  host_near_send(uint32_t to, const void *p, int n);
int  host_near_recv(uint32_t *from, void *p, int cap);          /* its size, or -1: none waits */

/* ---- process ------------------------------------------------------------------------- */
void host_init(int argc, char **argv);
void host_shutdown(void);               /* the sound, the motors and the window closed */
int  host_can_quit(void);               /* 1 where programs end themselves (on iOS they do not) */

#ifdef __cplusplus
}
#endif
#endif
