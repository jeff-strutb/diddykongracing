/* sdl_pads.c: game controllers through SDL 3's gamepad API (sdl_pads.h).
 *
 * Every controller SDL knows: Xbox (XInput, GameInput), PlayStation (DualShock 4,
 * DualSense), Switch Pro and Joy-Cons, the Steam Deck's own and the Steam Controller
 * (through Steam Input, or SDL's own HIDAPI drivers without Steam), and the thousands its
 * controller database maps. Each in the layout host.h describes: SDL names the face
 * buttons by place (south, east, west, north), which are A, B, X and Y on an Xbox pad.
 *
 * There are four places. A controller that comes takes the first free one and keeps it
 * until it is pulled. One connected while the game runs is picked up at the next read
 * (they are looked for at most every 250 ms); one that goes frees its place at once.
 * Reads may come from any thread: the places are kept under a lock. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

#include "sdl_pads.h"

static SDL_Gamepad *s_pads[HOST_PADS];
static int s_up;
static SDL_Mutex *s_m;
static Uint64 s_looked;                /* when they were last looked for (ms) */

int sdl_pads_init(int own_thread)
{
    if (s_up)
        return 1;
    if (own_thread)
        SDL_SetHint(SDL_HINT_JOYSTICK_THREAD, "1");
    /* (on Windows there is no SDL window that could have the focus: read them always; the
       game itself stands still in the background) */
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
        fprintf(stderr, "host: gamepads: %s\n", SDL_GetError());
        return 0;
    }
    s_m = SDL_CreateMutex();
    s_up = 1;
    return 1;
}

void sdl_pads_quit(void)
{
    int i;
    if (!s_up)
        return;
    SDL_LockMutex(s_m);
    for (i = 0; i < HOST_PADS; i++)
        if (s_pads[i]) {
            SDL_RumbleGamepad(s_pads[i], 0, 0, 0);
            SDL_CloseGamepad(s_pads[i]);
            s_pads[i] = NULL;
        }
    s_up = 0;
    SDL_UnlockMutex(s_m);
    SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
}

/* under s_m: the places brought up to date with what SDL sees */
static void look(void)
{
    SDL_JoystickID *ids;
    Uint64 now = SDL_GetTicks();
    int n = 0, i, k;
    SDL_UpdateGamepads();
    for (i = 0; i < HOST_PADS; i++)
        if (s_pads[i] && !SDL_GamepadConnected(s_pads[i])) {
            SDL_CloseGamepad(s_pads[i]);
            s_pads[i] = NULL;
        }
    if (s_looked && now - s_looked < 250)
        return;
    s_looked = now;
    ids = SDL_GetGamepads(&n);
    for (k = 0; ids && k < n; k++) {
        int place = -1;
        for (i = 0; i < HOST_PADS; i++) {
            if (s_pads[i] && SDL_GetGamepadID(s_pads[i]) == ids[k])
                break;
            if (!s_pads[i] && place < 0)
                place = i;
        }
        if (i < HOST_PADS || place < 0)
            continue;
        s_pads[place] = SDL_OpenGamepad(ids[k]);
        if (s_pads[place])
            SDL_SetGamepadPlayerIndex(s_pads[place], place);    /* its light */
    }
    SDL_free(ids);
    /* (nothing drains SDL's event queue on Windows: what the reads put there goes) */
    SDL_FlushEvents(SDL_EVENT_JOYSTICK_AXIS_MOTION, SDL_EVENT_GAMEPAD_STEAM_HANDLE_UPDATED);
}

static float axis(SDL_Gamepad *g, SDL_GamepadAxis a)
{
    float v = SDL_GetGamepadAxis(g, a) / 32767.0f;
    return v < -1 ? -1 : v;
}

int sdl_pads_there(int i)
{
    int r;
    if (!s_up || i < 0 || i >= HOST_PADS)
        return 0;
    SDL_LockMutex(s_m);
    look();
    r = s_pads[i] != NULL;
    SDL_UnlockMutex(s_m);
    return r;
}

int sdl_pads_read(int i, host_pad *o)
{
    /* SDL's buttons in host_pad's order; the triggers are axes */
    static const SDL_GamepadButton k_buttons[16] = {
        SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_NORTH,
        SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, SDL_GAMEPAD_BUTTON_BACK,
        SDL_GAMEPAD_BUTTON_START, SDL_GAMEPAD_BUTTON_LEFT_STICK, SDL_GAMEPAD_BUTTON_RIGHT_STICK,
        SDL_GAMEPAD_BUTTON_INVALID, SDL_GAMEPAD_BUTTON_INVALID,
        SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_GAMEPAD_BUTTON_DPAD_DOWN,
        SDL_GAMEPAD_BUTTON_DPAD_LEFT,
    };
    SDL_Gamepad *g;
    int k;
    memset(o, 0, sizeof *o);
    if (!s_up || i < 0 || i >= HOST_PADS)
        return 0;
    SDL_LockMutex(s_m);
    look();
    g = s_pads[i];
    if (g) {
        o->x = axis(g, SDL_GAMEPAD_AXIS_LEFTX);
        o->y = axis(g, SDL_GAMEPAD_AXIS_LEFTY);      /* SDL's: positive downward, as host_pad's */
        o->rx = axis(g, SDL_GAMEPAD_AXIS_RIGHTX);
        o->ry = axis(g, SDL_GAMEPAD_AXIS_RIGHTY);
        for (k = 0; k < 16; k++)
            if (k_buttons[k] != SDL_GAMEPAD_BUTTON_INVALID && SDL_GetGamepadButton(g, k_buttons[k]))
                o->buttons |= 1u << k;
        if (axis(g, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > 0.5f)
            o->buttons |= 1u << 10;
        if (axis(g, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > 0.5f)
            o->buttons |= 1u << 11;
    }
    SDL_UnlockMutex(s_m);
    return g != NULL;
}

int sdl_pads_name(int i, char *buf, int n)
{
    const char *name;
    int r = 0;
    if (!s_up || i < 0 || i >= HOST_PADS || n <= 0)
        return 0;
    SDL_LockMutex(s_m);
    look();
    if (s_pads[i]) {
        name = SDL_GetGamepadName(s_pads[i]);
        snprintf(buf, (size_t)n, "%s", name && *name ? name : "Controller");
        r = 1;
    }
    SDL_UnlockMutex(s_m);
    return r;
}

/* the heavy (low-frequency) motor at full, held until changed (SDL's longest, 65
 * seconds, past any the game asks for) */
int sdl_pads_rumble(int i, int on)
{
    int r = 0;
    if (!s_up || i < 0 || i >= HOST_PADS)
        return 0;
    SDL_LockMutex(s_m);
    if (s_pads[i])
        r = SDL_RumbleGamepad(s_pads[i], on ? 0xFFFF : 0, 0, on ? 0xFFFF : 0);
    SDL_UnlockMutex(s_m);
    return r;
}
