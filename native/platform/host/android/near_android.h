/* near_android.h: between near_android.c and host_android.c. */
#ifndef DKR_NEAR_ANDROID_H
#define DKR_NEAR_ANDROID_H

#include <jni.h>

JNIEnv *host_android_env(void);         /* the calling thread's; NULL when there is none */
void near_android_init(JNIEnv *env, jobject activity, int sdk);         /* on the activity's thread */

#endif
