/* near_ios.m: nearby play on iPhone and iPad (host.h): devices that share no network reach each other
 * over the system's own link between two of them, the Wi-Fi radio without an access point.
 *
 * The host offers a service of this game's; who looks for games finds it and opens a connection of
 * packets to it. Where both are in one network as well, the system may take that way instead. Only the
 * Network framework gets at this link: to the rest of the platform each device at the other end has a
 * made-up address, HOST_NEAR_NET and a number, and what is sent to all goes to every one of them.
 *
 * Everything but the ring of packets that came belongs to one queue, s_line. */
#import <Foundation/Foundation.h>
#include <Network/Network.h>
#include <dns_sd.h>
#include <pthread.h>
#include <stdatomic.h>

#include "host.h"

#define SERVICE "_dkrace._udp"          /* (Info.plist names it too: package_ios.sh) */
#define FRIENDS 12
#define AGAIN (NSEC_PER_SEC)            /* what has failed is tried again after so long */
#define RING 256
#define PACKET 1200

/* a device at the other end */
typedef struct Friend {
    uint32_t ip;                        /* 0: the place is free */
    int ready;
    int there;                          /* its service is offered (for who looks) */
    unsigned used;                      /* counts up: the place that was not used for longest is taken */
    char name[64];                      /* its service's; "" when it has come to us */
} Friend;

typedef struct Came {
    uint32_t ip;
    int size;
    uint8_t data[PACKET];
} Came;

static dispatch_queue_t s_line;
static Friend s_friends[FRIENDS];
static nw_connection_t s_links[FRIENDS];
static nw_endpoint_t s_ends[FRIENDS];
static unsigned s_count, s_used;
static unsigned s_turn;                 /* counts the calls of host_near: what was begun before one is void */
static nw_listener_t s_listener;
static nw_browser_t s_browser;
static _Atomic int s_state;

static Came s_ring[RING];
static unsigned s_head, s_tail;
static pthread_mutex_t s_lock = PTHREAD_MUTEX_INITIALIZER;

static void offer(void);
static void look(void);
static void link_up(int i);

int host_near_can(void) { return 1; }

int host_near_network(const char **name, const char **password)
{
    (void)name;
    (void)password;
    return 0;
}

static nw_parameters_t parameters(void)
{
    nw_parameters_t p = nw_parameters_create_secure_udp(NW_PARAMETERS_DISABLE_PROTOCOL, NW_PARAMETERS_DEFAULT_CONFIGURATION);
    nw_parameters_set_include_peer_to_peer(p, true);
    nw_parameters_set_service_class(p, nw_service_class_interactive_voice);     /* (what cannot wait) */
    return p;
}

/* after a while, if nothing has changed until then */
static void again(void (^what)(void))
{
    unsigned turn = s_turn;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)AGAIN), s_line, ^{
        if (turn == s_turn)
            what();
    });
}

/* ---- the connections (on s_line) ---- */
static int by_ip(uint32_t ip)
{
    int i;
    for (i = 0; i < FRIENDS; i++)
        if (s_friends[i].ip && s_friends[i].ip == ip)
            return i;
    return -1;
}

static void link_down(int i)
{
    nw_connection_t c = s_links[i];
    s_links[i] = nil;
    s_friends[i].ready = 0;
    if (c)
        nw_connection_cancel(c);
}

static int place(void)
{
    int i, oldest = 0;
    for (i = 0; i < FRIENDS; i++) {
        if (!s_friends[i].ip) {
            oldest = i;
            break;
        }
        if (s_friends[i].used < s_friends[oldest].used)
            oldest = i;
    }
    link_down(oldest);
    s_ends[oldest] = nil;
    memset(&s_friends[oldest], 0, sizeof s_friends[oldest]);
    s_friends[oldest].ip = HOST_NEAR_NET | (++s_count & 0xFFFFFF);
    s_friends[oldest].used = ++s_used;
    return oldest;
}

static void hear(nw_connection_t c, uint32_t ip)
{
    nw_connection_receive_message(c, ^(dispatch_data_t content, nw_content_context_t context, bool complete, nw_error_t error) {
        int i = by_ip(ip);
        (void)context;
        (void)complete;
        if (i < 0 || s_links[i] != c)
            return;
        if (content && dispatch_data_get_size(content) <= PACKET) {
            s_friends[i].used = ++s_used;
            pthread_mutex_lock(&s_lock);
            if (s_head - s_tail < RING) {
                Came *to = &s_ring[s_head % RING];
                to->ip = ip;
                to->size = (int)dispatch_data_get_size(content);
                dispatch_data_apply(content, ^bool(dispatch_data_t region, size_t offset, const void *bytes, size_t size) {
                    (void)region;
                    memcpy(to->data + offset, bytes, size);
                    return true;
                });
                s_head++;
            }
            pthread_mutex_unlock(&s_lock);
        }
        if (!error)
            hear(c, ip);
    });
}

/* the connection of a place is begun; when it fails it is made anew, under the same address, by the side
   that looks */
static void link_start(int i, nw_connection_t c)
{
    uint32_t ip = s_friends[i].ip;
    s_links[i] = c;
    nw_connection_set_queue(c, s_line);
    nw_connection_set_state_changed_handler(c, ^(nw_connection_state_t state, nw_error_t error) {
        int k = by_ip(ip);
        (void)error;
        if (k < 0 || s_links[k] != c)
            return;
        s_friends[k].ready = state == nw_connection_state_ready;
        if (state == nw_connection_state_ready) {
            hear(c, ip);
        } else if (state == nw_connection_state_failed) {
            link_down(k);
            again(^{
                int n = by_ip(ip);
                if (n >= 0 && !s_links[n] && s_friends[n].there)
                    link_up(n);
            });
        }
    });
    nw_connection_start(c);
}

static void link_up(int i)
{
    link_start(i, nw_connection_create(s_ends[i], parameters()));
}

/* ---- the host's side, and the side that looks (on s_line) ---- */
static void trouble(nw_error_t error)
{
    int refused = error && nw_error_get_error_domain(error) == nw_error_domain_dns &&
                  nw_error_get_error_code(error) == kDNSServiceErr_PolicyDenied;
    atomic_store(&s_state, refused ? HOST_NEAR_REFUSED : HOST_NEAR_STARTING);
}

static void offer(void)
{
    char name[32];
    nw_listener_t l = nw_listener_create(parameters());
    if (!l) {
        again(^{ offer(); });
        return;
    }
    s_listener = l;
    /* (not the device's own name: that may be its owner's) */
    snprintf(name, sizeof name, "game-%08x", arc4random());
    nw_listener_set_queue(l, s_line);
    nw_listener_set_advertise_descriptor(l, nw_advertise_descriptor_create_bonjour_service(name, SERVICE, NULL));
    nw_listener_set_new_connection_handler(l, ^(nw_connection_t c) {
        if (s_listener == l)
            link_start(place(), c);
        else
            nw_connection_cancel(c);
    });
    nw_listener_set_state_changed_handler(l, ^(nw_listener_state_t state, nw_error_t error) {
        if (s_listener != l)
            return;
        if (state == nw_listener_state_ready) {
            atomic_store(&s_state, HOST_NEAR_READY);
        } else if (state == nw_listener_state_waiting) {
            trouble(error);
        } else if (state == nw_listener_state_failed) {     /* (as after the app was held up) */
            trouble(error);
            s_listener = nil;
            nw_listener_cancel(l);
            again(^{ offer(); });
        }
    });
    nw_listener_start(l);
}

static void found(nw_browse_result_t was, nw_browse_result_t is)
{
    nw_endpoint_t end = nw_browse_result_copy_endpoint(is ? is : was);
    const char *name = nw_endpoint_get_bonjour_service_name(end);
    int i;
    if (!name)
        return;
    for (i = 0; i < FRIENDS && !(s_friends[i].ip && !strcmp(s_friends[i].name, name)); i++)
        ;
    if (!is) {
        if (i < FRIENDS)
            s_friends[i].there = 0;     /* (a connection that goes on working is kept) */
        return;
    }
    if (i == FRIENDS) {
        i = place();
        strlcpy(s_friends[i].name, name, sizeof s_friends[i].name);
    }
    s_ends[i] = end;
    s_friends[i].there = 1;
    if (!s_links[i])
        link_up(i);
}

static void look(void)
{
    nw_browser_t b = nw_browser_create(nw_browse_descriptor_create_bonjour_service(SERVICE, NULL), parameters());
    s_browser = b;
    nw_browser_set_queue(b, s_line);
    nw_browser_set_browse_results_changed_handler(b, ^(nw_browse_result_t was, nw_browse_result_t is, bool complete) {
        (void)complete;
        if (s_browser == b)
            found(was, is);
    });
    nw_browser_set_state_changed_handler(b, ^(nw_browser_state_t state, nw_error_t error) {
        if (s_browser != b)
            return;
        if (state == nw_browser_state_ready) {
            atomic_store(&s_state, HOST_NEAR_READY);
        } else if (state == nw_browser_state_waiting) {
            trouble(error);
        } else if (state == nw_browser_state_failed) {
            trouble(error);
            s_browser = nil;
            nw_browser_cancel(b);
            again(^{ look(); });
        }
    });
    nw_browser_start(b);
}

/* ---- for the game's thread ---- */
void host_near(int mode)
{
    static int now = HOST_NEAR_OFF;
    if (mode == now)
        return;
    now = mode;
    if (!s_line)
        s_line = dispatch_queue_create("nearby", dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL,
                                                                                         QOS_CLASS_USER_INTERACTIVE, 0));
    atomic_store(&s_state, mode == HOST_NEAR_OFF ? HOST_NEAR_IDLE : HOST_NEAR_STARTING);
    dispatch_async(s_line, ^{
        nw_listener_t l = s_listener;
        nw_browser_t b = s_browser;
        int i;
        s_turn++;
        s_listener = nil;
        s_browser = nil;
        if (l)
            nw_listener_cancel(l);
        if (b)
            nw_browser_cancel(b);
        for (i = 0; i < FRIENDS; i++) {
            link_down(i);
            s_ends[i] = nil;
        }
        memset(s_friends, 0, sizeof s_friends);
        pthread_mutex_lock(&s_lock);
        s_tail = s_head;
        pthread_mutex_unlock(&s_lock);
        if (mode == HOST_NEAR_HOST)
            offer();
        else if (mode == HOST_NEAR_FIND)
            look();
    });
}

int host_near_state(void) { return atomic_load(&s_state); }

void host_near_send(uint32_t ip, const void *data, int size)
{
    dispatch_data_t d;
    if (!s_line || size <= 0)
        return;
    d = dispatch_data_create(data, (size_t)size, NULL, DISPATCH_DATA_DESTRUCTOR_DEFAULT);
    dispatch_async(s_line, ^{
        int i;
        for (i = 0; i < FRIENDS; i++)
            if (s_friends[i].ready && (ip == 0xFFFFFFFFu || s_friends[i].ip == ip))
                nw_connection_send(s_links[i], d, NW_CONNECTION_DEFAULT_MESSAGE_CONTEXT, true, NW_CONNECTION_SEND_IDEMPOTENT_CONTENT);
    });
}

int host_near_receive(uint32_t *ip, void *data, int room)
{
    int n = 0;
    pthread_mutex_lock(&s_lock);
    while (!n && s_tail != s_head) {
        const Came *c = &s_ring[s_tail++ % RING];
        if (c->size > 0 && c->size <= room) {
            *ip = c->ip;
            memcpy(data, c->data, (size_t)c->size);
            n = c->size;
        }
    }
    pthread_mutex_unlock(&s_lock);
    return n;
}
