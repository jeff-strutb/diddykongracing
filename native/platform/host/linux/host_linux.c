/* host_linux.c: the Linux host: a window, the keyboard, the game controllers and sound out
 * over SDL 3 (linked statically; X11, Wayland, PipeWire, PulseAudio and ALSA are each
 * loaded at run time when the machine has them). host/posix under it supplies time,
 * threads and files.
 *
 * The game has a thread of its own and the main thread keeps the window: host_poll_event
 * pumps SDL's queue. Pictures are drawn by the Vulkan renderer on a surface SDL makes for
 * the window (host_vk_surface; the build says so with -DHOST_LINUX_VULKAN).
 *
 *   keys      SDL's scan codes (the key's place, whatever the layout) to Win32 virtual keys
 *   sound     SDL's audio stream: PipeWire, PulseAudio or ALSA, 32-bit float
 *   pads      every game controller SDL knows, the Steam Deck's own among them
 *             (host/sdl/sdl_pads.c)
 *   F11, Alt+Enter   full screen
 *
 * The window takes any size and shape. Its size is counted in the display's own pixels
 * everywhere (a scaled desktop does not enlarge the picture), and is kept, with whether
 * the window can be seen, as the events tell it: the display's thread asks for both, and
 * SDL answers such questions on the main thread only.
 *
 * icon.png beside the executable is the window's icon when it is there. */
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "host.h"
#include "sdl_pads.h"

#define APP_NAME "Diddy Kong Racing"
#define APP_ID "diddykongracing"       /* the window's class, for a .desktop file's StartupWMClass */

/* ---- process -------------------------------------------------------------------- */
/* every folder of p made, as mkdir -p */
static void mkdirs(const char *p)
{
    char b[1024];
    char *s;
    snprintf(b, sizeof b, "%s", p);
    for (s = b + 1; *s; s++)
        if (*s == '/') {
            *s = 0;
            host_mkdir(b);
            *s = '/';
        }
    host_mkdir(b);
}

static const char *exe_dir(void)
{
    static char here[1024];
    ssize_t k;
    char *s;
    if (here[0])
        return here;
    k = readlink("/proc/self/exe", here, sizeof here - 1);
    if (k <= 0) {
        strcpy(here, ".");
        return here;
    }
    here[k] = 0;
    if ((s = strrchr(here, '/')) != NULL)
        *s = 0;
    return here;
}

const char *host_save_dir(void)
{
    static char dir[1024];
    const char *e;
    if (dir[0])
        return dir;
    if ((e = getenv("DKR_SAVEDIR")) && e[0])
        snprintf(dir, sizeof dir, "%s", e);
    else if ((e = getenv("XDG_DATA_HOME")) && e[0] == '/')
        snprintf(dir, sizeof dir, "%s/%s", e, APP_NAME);
    else if ((e = getenv("HOME")) && e[0])
        snprintf(dir, sizeof dir, "%s/.local/share/%s", e, APP_NAME);
    else
        snprintf(dir, sizeof dir, "%s/save", exe_dir());
    mkdirs(dir);
    return dir;
}

const char *host_resource_dir(void)
{
    const char *e = getenv("DKR_RESDIR");
    return e ? e : exe_dir();
}

void host_init(int argc, char **argv)
{
    int i;
    /* without a window nobody asks for events, and SDL would keep a request to stop for itself */
    for (i = 1; i < argc; i++)
        if (!strcmp(argv[i], "--headless"))
            SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    SDL_SetAppMetadata(APP_NAME, NULL, APP_ID);
    if (!SDL_Init(SDL_INIT_VIDEO))
        fprintf(stderr, "host: SDL: %s\n", SDL_GetError());
    sdl_pads_init(0);
}

/* ---- keys: SDL scan code -> Win32 virtual key --------------------------------------- */
static const struct { uint16_t sc; uint8_t vk; } k_keys[] = {
    { SDL_SCANCODE_ESCAPE, 0x1B }, { SDL_SCANCODE_RETURN, 0x0D }, { SDL_SCANCODE_KP_ENTER, 0x0D },
    { SDL_SCANCODE_SPACE, 0x20 }, { SDL_SCANCODE_TAB, 0x09 }, { SDL_SCANCODE_BACKSPACE, 0x08 },
    { SDL_SCANCODE_LEFT, 0x25 }, { SDL_SCANCODE_RIGHT, 0x27 }, { SDL_SCANCODE_UP, 0x26 },
    { SDL_SCANCODE_DOWN, 0x28 },
    { SDL_SCANCODE_LSHIFT, 0x10 }, { SDL_SCANCODE_RSHIFT, 0x10 }, { SDL_SCANCODE_LCTRL, 0x11 },
    { SDL_SCANCODE_RCTRL, 0x11 }, { SDL_SCANCODE_LALT, 0x12 }, { SDL_SCANCODE_RALT, 0x12 },
    { SDL_SCANCODE_A, 'A' }, { SDL_SCANCODE_B, 'B' }, { SDL_SCANCODE_C, 'C' }, { SDL_SCANCODE_D, 'D' },
    { SDL_SCANCODE_E, 'E' }, { SDL_SCANCODE_F, 'F' }, { SDL_SCANCODE_G, 'G' }, { SDL_SCANCODE_H, 'H' },
    { SDL_SCANCODE_I, 'I' }, { SDL_SCANCODE_J, 'J' }, { SDL_SCANCODE_K, 'K' }, { SDL_SCANCODE_L, 'L' },
    { SDL_SCANCODE_M, 'M' }, { SDL_SCANCODE_N, 'N' }, { SDL_SCANCODE_O, 'O' }, { SDL_SCANCODE_P, 'P' },
    { SDL_SCANCODE_Q, 'Q' }, { SDL_SCANCODE_R, 'R' }, { SDL_SCANCODE_S, 'S' }, { SDL_SCANCODE_T, 'T' },
    { SDL_SCANCODE_U, 'U' }, { SDL_SCANCODE_V, 'V' }, { SDL_SCANCODE_W, 'W' }, { SDL_SCANCODE_X, 'X' },
    { SDL_SCANCODE_Y, 'Y' }, { SDL_SCANCODE_Z, 'Z' },
    { SDL_SCANCODE_1, '1' }, { SDL_SCANCODE_2, '2' }, { SDL_SCANCODE_3, '3' }, { SDL_SCANCODE_4, '4' },
    { SDL_SCANCODE_5, '5' }, { SDL_SCANCODE_6, '6' }, { SDL_SCANCODE_7, '7' }, { SDL_SCANCODE_8, '8' },
    { SDL_SCANCODE_9, '9' }, { SDL_SCANCODE_0, '0' },
    { SDL_SCANCODE_F1, 0x70 }, { SDL_SCANCODE_F2, 0x71 }, { SDL_SCANCODE_F3, 0x72 },
    { SDL_SCANCODE_F4, 0x73 }, { SDL_SCANCODE_F5, 0x74 }, { SDL_SCANCODE_F6, 0x75 },
    { SDL_SCANCODE_F7, 0x76 }, { SDL_SCANCODE_F8, 0x77 }, { SDL_SCANCODE_F9, 0x78 },
    { SDL_SCANCODE_F10, 0x79 }, { SDL_SCANCODE_F11, 0x7A }, { SDL_SCANCODE_F12, 0x7B },
    { SDL_SCANCODE_GRAVE, 0xC0 }, { SDL_SCANCODE_MINUS, 0xBD }, { SDL_SCANCODE_EQUALS, 0xBB },
    { SDL_SCANCODE_LEFTBRACKET, 0xDB }, { SDL_SCANCODE_RIGHTBRACKET, 0xDD },
    { SDL_SCANCODE_BACKSLASH, 0xDC }, { SDL_SCANCODE_SEMICOLON, 0xBA },
    { SDL_SCANCODE_APOSTROPHE, 0xDE }, { SDL_SCANCODE_COMMA, 0xBC }, { SDL_SCANCODE_PERIOD, 0xBE },
    { SDL_SCANCODE_SLASH, 0xBF },
    { SDL_SCANCODE_HOME, 0x24 }, { SDL_SCANCODE_PAGEUP, 0x21 }, { SDL_SCANCODE_END, 0x23 },
    { SDL_SCANCODE_PAGEDOWN, 0x22 }, { SDL_SCANCODE_INSERT, 0x2D }, { SDL_SCANCODE_DELETE, 0x2E },
    { SDL_SCANCODE_KP_0, 0x60 }, { SDL_SCANCODE_KP_1, 0x61 }, { SDL_SCANCODE_KP_2, 0x62 },
    { SDL_SCANCODE_KP_3, 0x63 }, { SDL_SCANCODE_KP_4, 0x64 }, { SDL_SCANCODE_KP_5, 0x65 },
    { SDL_SCANCODE_KP_6, 0x66 }, { SDL_SCANCODE_KP_7, 0x67 }, { SDL_SCANCODE_KP_8, 0x68 },
    { SDL_SCANCODE_KP_9, 0x69 }, { SDL_SCANCODE_KP_PERIOD, 0x6E }, { SDL_SCANCODE_KP_MULTIPLY, 0x6A },
    { SDL_SCANCODE_KP_PLUS, 0x6B }, { SDL_SCANCODE_KP_MINUS, 0x6D }, { SDL_SCANCODE_KP_DIVIDE, 0x6F },
};

/* ---- the event queue the host fills and host_poll_event drains ------------------- */
#define QMAX 256
static host_event s_q[QMAX];
static int s_qh, s_qt;
static uint8_t s_down[SDL_SCANCODE_COUNT];   /* held */

static void qpush(int type, int vk, int down)
{
    int n = (s_qt + 1) % QMAX;
    if (n != s_qh) {
        s_q[s_qt].type = type;
        s_q[s_qt].vk = vk;
        s_q[s_qt].down = down;
        s_qt = n;
    }
}

static int s_cursor;                  /* the mouse's arrow is shown: only then is anybody told of it */

static void point_event(float x, float y, int pressed)
{
    int n = (s_qt + 1) % QMAX;
    if (n != s_qh && __atomic_load_n(&s_cursor, __ATOMIC_ACQUIRE)) {
        s_q[s_qt].x = x;
        s_q[s_qt].y = y;
        qpush(HOST_EV_POINT, 0, pressed);
    }
}

static void key_event(SDL_Scancode sc, int down)
{
    size_t i;
    if ((unsigned)sc >= SDL_SCANCODE_COUNT || s_down[sc] == down)
        return;                       /* (auto-repeat) */
    s_down[sc] = (uint8_t)down;
    for (i = 0; i < sizeof k_keys / sizeof k_keys[0]; i++)
        if (k_keys[i].sc == sc) {
            qpush(HOST_EV_KEY, k_keys[i].vk, down);
            return;
        }
}

/* ---- the window ----------------------------------------------------------------- */
static SDL_Window *s_win;
static uint64_t s_pixels;             /* its size in pixels: width << 32 | height */
static int s_full;                    /* it has the whole screen; before it is there: it is to */
static int s_seen;                    /* it is on the screen, not minimised nor wholly covered */

/* the main thread: the window's size and whether it can be seen, for the other threads */
static void window_note(void)
{
    int w = 0, h = 0;
    if (s_win && !SDL_GetWindowSizeInPixels(s_win, &w, &h))
        w = h = 0;
    __atomic_store_n(&s_pixels, (uint64_t)(uint32_t)w << 32 | (uint32_t)h, __ATOMIC_RELEASE);
    if (s_win)
        __atomic_store_n(&s_full, (SDL_GetWindowFlags(s_win) & SDL_WINDOW_FULLSCREEN) != 0, __ATOMIC_RELEASE);
    __atomic_store_n(&s_seen, s_win && !(SDL_GetWindowFlags(s_win) & (SDL_WINDOW_HIDDEN | SDL_WINDOW_MINIMIZED |
                                                                      SDL_WINDOW_OCCLUDED)), __ATOMIC_RELEASE);
}

static int env_is_1(const char *name)
{
    const char *e = getenv(name);
    return e && e[0] == '1';
}

int host_window_open(int width, int height, const char *title)
{
    SDL_WindowFlags f = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    SDL_Rect room;
    SDL_Surface *icon;
    char png[1100];
    float k = 1, desk;
    if (s_win)
        return 1;
#ifdef HOST_LINUX_VULKAN
    f |= SDL_WINDOW_VULKAN;
#endif
    if (env_is_1("DKR_FULLSCREEN") || s_full)
        f |= SDL_WINDOW_FULLSCREEN;
    if (env_is_1("DKR_NOACTIVATE"))
        SDL_SetHint(SDL_HINT_WINDOW_ACTIVATE_WHEN_SHOWN, "0");
    /* its size at the desktop's scale, or as large as the screen has room for below a
     * title bar */
    desk = SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay());
    if (desk > 0)
        k *= desk;
    if (SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &room) && room.h > 100 && room.w > 100) {
        if (k * height > room.h - 40)
            k = (float)(room.h - 40) / height;
        if (k * width > room.w)
            k = (float)room.w / width;
    }
    s_win = SDL_CreateWindow(title ? title : APP_NAME, (int)(width * k), (int)(height * k), f);
    if (!s_win) {
        fprintf(stderr, "host: window: %s\n", SDL_GetError());
        return 0;
    }
    snprintf(png, sizeof png, "%s/icon.png", host_resource_dir());
    if ((icon = SDL_LoadPNG(png)) != NULL) {
        SDL_SetWindowIcon(s_win, icon);
        SDL_DestroySurface(icon);
    }
    SDL_HideCursor();                  /* the game has no use for it */
    if (!env_is_1("DKR_NOACTIVATE"))
        SDL_RaiseWindow(s_win);
    window_note();
    return 1;
}

void host_window_close(void)
{
    if (s_win) {
        SDL_DestroyWindow(s_win);
        s_win = NULL;
        window_note();
    }
}

/* What other threads ask of the window goes to the main thread as an event of SDL's queue */
enum { ASK_FULL, ASK_WINDOW, ASK_CURSOR };

static void ask(int what)
{
    SDL_Event e;
    SDL_zero(e);
    e.type = SDL_EVENT_USER;
    e.user.code = what;
    SDL_PushEvent(&e);
}

int host_full_screen(void) { return __atomic_load_n(&s_full, __ATOMIC_ACQUIRE); }

void host_set_full_screen(int on)
{
    if (s_win)
        ask(on ? ASK_FULL : ASK_WINDOW);
    else
        s_full = on;
}

void host_cursor(int on)
{
    __atomic_store_n(&s_cursor, on, __ATOMIC_RELEASE);
    if (s_win)
        ask(ASK_CURSOR);
}

/* the SDL_Window: what host_vk_surface takes */
void *host_window_handle(void) { return s_win; }

void host_window_pixels(int *w, int *h)
{
    uint64_t p = __atomic_load_n(&s_pixels, __ATOMIC_ACQUIRE);
    *w = (int)(p >> 32);
    *h = (int)(uint32_t)p;
}

/* (nothing takes the pictures of a window that is wholly covered either: on Wayland a
 * present to it may wait until it can be seen again) */
int host_window_shown(void) { return __atomic_load_n(&s_seen, __ATOMIC_ACQUIRE); }

/* the instance extensions a Vulkan surface on the window needs; 0 without SDL's
 * Vulkan (no loader on the machine) */
int host_vk_extensions(const char *const **names, uint32_t *n)
{
    static int loaded;
    Uint32 k = 0;
    const char *const *v;
    if (!loaded)                       /* (a Vulkan window has loaded it already) */
        loaded = SDL_Vulkan_LoadLibrary(NULL) ? 1 : -1;
    v = loaded > 0 ? SDL_Vulkan_GetInstanceExtensions(&k) : NULL;
    *names = v;
    *n = v ? k : 0;
    return v != NULL;
}

/* a VkSurfaceKHR for window (host_window_handle) made in instance (a VkInstance),
 * into *surface; 1 when made */
int host_vk_surface(void *window, void *instance, void *surface)
{
    if (!window || !instance)
        return 0;
    if (!SDL_Vulkan_CreateSurface((SDL_Window *)window, (VkInstance)instance, NULL, (VkSurfaceKHR *)surface)) {
        fprintf(stderr, "host: vulkan surface: %s\n", SDL_GetError());
        return 0;
    }
    return 1;
}

static void translate(const SDL_Event *ev)
{
    if (ev->type >= SDL_EVENT_WINDOW_FIRST && ev->type <= SDL_EVENT_WINDOW_LAST)
        window_note();
    switch (ev->type) {
    case SDL_EVENT_KEY_DOWN:
        if (ev->key.scancode == SDL_SCANCODE_F11 ||
            (ev->key.scancode == SDL_SCANCODE_RETURN && (ev->key.mod & SDL_KMOD_ALT))) {
            if (!ev->key.repeat)       /* full screen: not the game's key */
                SDL_SetWindowFullscreen(s_win, !(SDL_GetWindowFlags(s_win) & SDL_WINDOW_FULLSCREEN));
            return;
        }
        key_event(ev->key.scancode, 1);
        break;
    case SDL_EVENT_USER:
        if (ev->user.code != ASK_CURSOR)
            SDL_SetWindowFullscreen(s_win, ev->user.code == ASK_FULL);
        else if (__atomic_load_n(&s_cursor, __ATOMIC_ACQUIRE))
            SDL_ShowCursor();
        else
            SDL_HideCursor();
        break;
    case SDL_EVENT_MOUSE_MOTION:
        point_event(ev->motion.x * SDL_GetWindowPixelDensity(s_win), ev->motion.y * SDL_GetWindowPixelDensity(s_win), 0);
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (ev->button.button == SDL_BUTTON_LEFT)
            point_event(ev->button.x * SDL_GetWindowPixelDensity(s_win), ev->button.y * SDL_GetWindowPixelDensity(s_win), 1);
        break;
    case SDL_EVENT_KEY_UP:
        key_event(ev->key.scancode, 0);
        break;
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
        qpush(HOST_EV_FOCUS, 0, 1);
        break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        /* keys held when the focus leaves go up elsewhere */
        memset(s_down, 0, sizeof s_down);
        qpush(HOST_EV_FOCUS, 0, 0);
        break;
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
    case SDL_EVENT_QUIT:
        qpush(HOST_EV_CLOSE, 0, 0);
        break;
    default:
        break;
    }
}

int host_poll_event(host_event *ev, uint32_t wait_ms)
{
    SDL_Event e;
    int first = 1;
    while (s_qh == s_qt) {
        int got;
        if (first && wait_ms)
            got = SDL_WaitEventTimeout(&e, wait_ms == 0xFFFFFFFFu ? -1 : (Sint32)wait_ms);
        else
            got = SDL_PollEvent(&e);
        first = 0;
        if (!got)
            break;
        translate(&e);
    }
    if (s_qh == s_qt)
        return 0;
    *ev = s_q[s_qh];
    s_qh = (s_qh + 1) % QMAX;
    return 1;
}

void host_message_box(const char *text, const char *caption)
{
    if (!SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, caption ? caption : APP_NAME, text ? text : "", s_win))
        fprintf(stderr, "%s: %s\n", caption ? caption : APP_NAME, text ? text : "");
}

/* ---- sound out: an SDL audio stream pulling the platform's mixer ------------------- */
static SDL_AudioStream *s_out;
static host_audio_fn s_afn;
static void *s_auser;

static void SDLCALL pull(void *user, SDL_AudioStream *st, int want, int total)
{
    float buf[2 * 1024];
    (void)user;
    (void)total;
    while (want > 0) {
        int frames = want / 8;
        if (frames > 1024)
            frames = 1024;
        if (frames <= 0)
            frames = 1;
        if (s_afn)
            s_afn(buf, frames, s_auser);
        else
            memset(buf, 0, (size_t)frames * 8);
        SDL_PutAudioStreamData(st, buf, frames * 8);
        want -= frames * 8;
    }
}

int host_audio_open(int rate, host_audio_fn fn, void *user)
{
    SDL_AudioSpec spec;
    if (s_out)
        return 1;
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        fprintf(stderr, "host: audio: %s\n", SDL_GetError());
        return 0;
    }
    spec.format = SDL_AUDIO_F32;
    spec.channels = 2;
    spec.freq = rate;
    s_afn = fn;
    s_auser = user;
    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "512");
    s_out = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, pull, NULL);
    if (!s_out) {
        fprintf(stderr, "host: audio: %s\n", SDL_GetError());
        return 0;
    }
    SDL_ResumeAudioStreamDevice(s_out);
    return 1;
}

void host_audio_close(void)
{
    if (s_out) {
        SDL_DestroyAudioStream(s_out);
        s_out = NULL;
    }
}

/* ---- game controllers: SDL's gamepads (host/sdl/sdl_pads.c) ------------------------ */
int host_pad_there(int i) { return sdl_pads_there(i); }
int host_pad_read(int i, host_pad *o) { return sdl_pads_read(i, o); }
int host_pad_name(int i, char *buf, int n) { return sdl_pads_name(i, buf, n); }
int host_pad_rumble(int i, int on) { return sdl_pads_rumble(i, on); }

/* ---- the end ------------------------------------------------------------------------ */
void host_shutdown(void)
{
    host_audio_close();
    sdl_pads_quit();
    host_window_close();
    SDL_Quit();
}
