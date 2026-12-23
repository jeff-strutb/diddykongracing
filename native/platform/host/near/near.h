/* near.h: between near.c, which has the packets, and the system's half, which has the radio: near_ios.m for Bluetooth and
 * direct_ios.m for Wi-Fi without a network; near_android.c with Near.java. (Wi-Fi Direct on Android, Direct.java, makes a
 * network, and the ordinary sockets use it.) A link by Bluetooth is a stream of bytes to another phone, both ways; one by
 * Wi-Fi carries packets as they are. */
#ifndef DKR_NEAR_H
#define DKR_NEAR_H

#include "host.h"

/* What the phones know each other by: a service, and in it a value to be read, the number (PSM, two bytes, low one
   first) of the L2CAP channel that the host listens on. Near.java has the same. */
#define NEAR_SERVICE    "7B1D0001-52C5-4F0E-9A36-444B524E4554"
#define NEAR_PSM        "7B1D0002-52C5-4F0E-9A36-444B524E4554"

enum {
    NEAR_FRAME = HOST_NEAR_MAX + 2,     /* a packet on its way: its length before it, low byte first */
    NEAR_LINGER_MS = 300                /* links stay this long after HOST_NEAR_OFF, for the last words */
};

/* ---- near.c, for the system's half; from any thread ---- */
enum { NEAR_BLUETOOTH, NEAR_WIFI };
int  near_link_up(int kind);            /* a new link's number, or 0: there are enough */
void near_link_down(int link);
/* bytes that have come; 0: they make no sense, or the link is down, and it is to be closed */
int  near_link_in(int link, const uint8_t *p, int n);
void near_packet_in(int link, const uint8_t *p, int n);         /* the same for a packet by itself, without a frame */
/* the next packet to write, as a frame of at most NEAR_FRAME bytes: its size, 0 when none comes within wait_ms, or
   -1 when the link is down */
int  near_link_out(int link, uint8_t *p, uint32_t wait_ms);

/* ---- the system's half, for near.c; from the game's thread, and none of them waits ---- */
/* mode: HOST_NEAR_... ; alone: there is no network either, so it is worth asking for Bluetooth to be turned on */
void near_sys_set(int mode, int alone);
void near_sys_wake(int link);           /* near_link_out has something */
void near_sys_drop(int link);           /* it is to be closed */
int  near_sys_state(void);              /* HOST_NEAR_ON, _REFUSED or _NO_RADIO; while a mode is set */

#endif
