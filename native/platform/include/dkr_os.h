/* dkr_os.h: what the sound asks of the machine besides include/machine.h
 * (platform/os/thread.c): the clock, and the mixer's thread with its tick. */
#ifndef DKR_OS_H
#define DKR_OS_H
#include <stdint.h>

/* the clock: 46,875,000 ticks a second since the start, standing still while the
 * window is in the background */
uint32_t dkr_clock(void);

/* the mixer's own thread, woken every tick of the clock */
void     dkr_audio_tick(uint32_t usec);              /* its period, counted from now */
void     dkr_audio_start(void (*mixer)(void *arg));  /* run it on a thread of its own */
void     dkr_audio_wait(void);                       /* its next tick (it may run two behind) */

#endif
