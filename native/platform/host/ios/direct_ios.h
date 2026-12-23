/* direct_ios.h: direct_ios.m, for near_ios.m, which has near.c's calls. */
#ifndef DKR_DIRECT_IOS_H
#define DKR_DIRECT_IOS_H

void direct_set(int mode);              /* HOST_NEAR_... */
int  direct_wake(int link);             /* 0: the link is not one by Wi-Fi */
int  direct_drop(int link);
int  direct_refused(void);              /* the player has not allowed the local network */

#endif
