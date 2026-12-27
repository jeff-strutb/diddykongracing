/* net.c: the local network, as the game asks for it (include/machine.h), over the host's sockets.
 *
 * For tests DKR_NETLAG=MS[,JITTER[,LOSS]] makes the network worse than it is: what arrives is held back
 * that many milliseconds and up to JITTER more, and LOSS of a hundred packets never come.
 * DKR_NEARBY=only sends nothing over the network, only over the links between phones (host.h). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"
#include "machine.h"
#include "plat.h"
#include "dkr_syms.h"
#include "files.h"

#define NETWORKS 8
#define HELD 1024
#define NEAR_NET 0xF0000000u            /* a link's address is this and its number: no machine has such a one */

typedef struct Held {
    uint64_t when;                      /* host ns; 0: nothing here */
    NetAddress from;
    int size;
    u8 data[NET_PACKET];
} Held;

static int s_socket = -1;
static u16 s_port;
static host_net_if s_ifs[NETWORKS];
static int s_nifs;
static int s_lag = -1, s_jitter, s_loss;
static Held *s_held;

static int speed(void) { return dkr_os_speed() ? dkr_os_speed() : 1; }

/* DKR_NETGROUP=N: a game that only others with the same number find, on this machine alone */
static int group(void)
{
    static int n = -1;
    if (n < 0)
        n = getenv("DKR_NETGROUP") ? atoi(getenv("DKR_NETGROUP")) : 0;
    return n;
}

static u16 group_port(u16 port)
{
    return port >= NET_PORT && port < NET_PORT + NET_PORTS ? (u16)(port + group() * 8) : port;
}

static int near_only(void)
{
    static int only = -1;
    if (only < 0)
        only = getenv("DKR_NEARBY") && !strcmp(getenv("DKR_NEARBY"), "only");
    return only;
}

s32 MachineNetOpen(u16 port)
{
    port = group_port(port);
    MachineNetClose();
    if (s_lag < 0) {
        const char *lag = getenv("DKR_NETLAG");
        s_lag = 0;
        if (lag)
            sscanf(lag, "%d,%d,%d", &s_lag, &s_jitter, &s_loss);
        if (s_lag || s_jitter || s_loss)
            s_held = (Held *)calloc(HELD, sizeof *s_held);
    }
    s_socket = host_udp_open(port);
    s_port = port;
    s_nifs = -1;
    return s_socket >= 0;
}

void MachineNetClose(void)
{
    int i;
    if (s_socket >= 0)
        host_udp_close(s_socket);
    s_socket = -1;
    for (i = 0; s_held && i < HELD; i++)
        s_held[i].when = 0;
}

void MachineNetSend(NetAddress to, const u8 *data, s32 size)
{
    if (group() && to.ip != 0x7F000001)
        return;
    if (to.ip >> 24 == NEAR_NET >> 24) {
        host_near_send(to.ip & 0xFFFFFF, data, size);
        return;
    }
    if (to.ip == 0xFFFFFFFF && to.port == NET_PORT)
        host_near_send(HOST_NEAR_ALL, data, size);
    if (near_only())
        return;
    if (s_socket >= 0)
        host_udp_send(s_socket, to.ip, group_port(to.port), data, size);
}

/* the next packet as it comes from the system */
static int receive(NetAddress *from, u8 *data)
{
    int n;
    if (s_socket < 0)
        return 0;
    n = host_udp_receive(s_socket, &from->ip, &from->port, data, NET_PACKET);
    if (n < 0) {
        host_udp_close(s_socket);
        s_socket = host_udp_open(s_port);
        n = 0;
    }
    if (n == 0) {
        n = host_near_recv(&from->ip, data, NET_PACKET);
        if (n < 0)
            return 0;
        from->ip |= NEAR_NET;
        from->port = NET_PORT;
    }
    return n;
}

s32 MachineNetReceive(NetAddress *from, u8 *data)
{
    uint64_t now;
    int i, n, next;
    if (!s_held)
        return receive(from, data);
    now = host_ticks_ns();
    for (;;) {
        NetAddress a;
        u8 bytes[NET_PACKET];
        n = receive(&a, bytes);
        if (!n)
            break;
        if (rand() % 100 < s_loss)
            continue;
        for (i = 0; i < HELD && s_held[i].when; i++)
            ;
        if (i == HELD)
            continue;
        s_held[i].when = now + (uint64_t)(s_lag + (s_jitter ? rand() % (s_jitter + 1) : 0)) * 1000000u / (unsigned)speed();
        s_held[i].from = a;
        s_held[i].size = n;
        memcpy(s_held[i].data, bytes, (size_t)n);
    }
    next = -1;
    for (i = 0; i < HELD; i++)
        if (s_held[i].when && s_held[i].when <= now && (next < 0 || s_held[i].when < s_held[next].when))
            next = i;
    if (next < 0)
        return 0;
    s_held[next].when = 0;
    *from = s_held[next].from;
    memcpy(data, s_held[next].data, (size_t)s_held[next].size);
    return s_held[next].size;
}

s32 MachineNetNetwork(s32 i, u32 *ip, u32 *mask)
{
    if (i == 0 || s_nifs < 0)
        s_nifs = host_net_ifs(s_ifs, NETWORKS);     /* (a phone may have changed over to another) */
    if (i >= s_nifs)
        return FALSE;
    *ip = s_ifs[i].ip;
    *mask = s_ifs[i].mask;
    return TRUE;
}

s32 MachineNetRank(NetAddress a) { return a.ip >> 24 != NEAR_NET >> 24 ? 2 : a.ip & HOST_NEAR_WIFI ? 1 : 0; }

s32 MachineNearbyCan(void) { return host_near_can(); }
void MachineNearby(s32 mode) { host_near_set(mode); }
s32 MachineNearbyState(void) { return host_near_state(); }
s32 MachineNearbyNetwork(const char **name, const char **password) { return host_near_network(name, password); }

u32 MachineNetRandom(void)
{
    static uint64_t x;
    x ^= host_ticks_ns() * 0x9E3779B97F4A7C15ull ^ (uint64_t)(uintptr_t)&x;
    x = (x ^ x >> 30) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ x >> 27) * 0x94D049BB133111EBull;
    x ^= x >> 31;
    return (u32)x;
}

u32 MachineNetBuild(void)
{
    uint64_t hash = dkr_source_hash ^ dkr_layout_hash;
    hash ^= (uint64_t)packCount(PACK_LEVEL_HEADER) << 48;   /* (the DS cartridge's tracks are in it, or not) */
    return (u32)hash ^ (u32)(hash >> 32);
}

u64 MachineTime(void) { return host_ticks_ns() / 1000 * (uint64_t)speed(); }

void MachineKeepRunning(s32 on) { dkr_os_keep(on); }

void MachineClockShift(s32 microseconds) { dkr_os_shift(microseconds); }
