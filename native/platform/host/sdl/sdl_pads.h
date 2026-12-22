/* sdl_pads.h: game controllers through SDL 3's gamepad API (sdl_pads.c), for the hosts
 * that read them so: host/linux (SDL is its whole host) and host/windows (SDL for the
 * controllers alone, the rest Win32). */
#ifndef SDL_PADS_H
#define SDL_PADS_H

#include "host.h"

/* SDL's gamepads up (SDL_INIT_GAMEPAD); own_thread: SDL reads them on a thread of its
 * own (Windows: no SDL event loop runs there) */
int  sdl_pads_init(int own_thread);
void sdl_pads_quit(void);
/* host.h's host_pad_there, host_pad_read, host_pad_name and host_pad_rumble */
int  sdl_pads_there(int i);
int  sdl_pads_read(int i, host_pad *p);
int  sdl_pads_name(int i, char *buf, int n);
int  sdl_pads_rumble(int i, int on);

#endif
