/* host_desktop.c: what host.h asks for because phones have it, as it is on a desktop (host/macos,
 * host/windows, host/linux) and without a window (host/null): no touch, no motor in the machine, and
 * a window that stays until the program closes it. */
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
