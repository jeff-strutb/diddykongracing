/* host_desktop.c: what host.h asks for because phones have it, as it is on a desktop (host/macos,
 * host/windows, host/linux) and without a window (host/null): no touch, no motor in the machine, no
 * nearby play, and a window that stays until the program closes it. */
#include <string.h>

#include "host.h"

void *host_window_take(void) { return host_window_handle(); }
void host_window_give(void) {}

int host_touch(float *scale, int inset[4])
{
    *scale = 1;
    memset(inset, 0, 4 * sizeof inset[0]);
    return 0;
}

void host_text(int on) { (void)on; }
int host_rumble(int on) { (void)on; return 0; }
int host_can_quit(void) { return 1; }

int host_near_can(void) { return 0; }
void host_near(int mode) { (void)mode; }
int host_near_state(void) { return HOST_NEAR_IDLE; }
int host_near_network(const char **name, const char **password) { (void)name; (void)password; return 0; }
void host_near_send(uint32_t ip, const void *data, int size) { (void)ip; (void)data; (void)size; }
int host_near_receive(uint32_t *ip, void *data, int room) { (void)ip; (void)data; (void)room; return 0; }
