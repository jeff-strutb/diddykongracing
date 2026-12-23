/* near_android.c: what lies between near.c and Near.java, which has the radio. */
#include <jni.h>
#include <stdatomic.h>

#include "near/near.h"
#include "near_android.h"

static jclass s_java;                   /* Near, and its static methods */
static struct { jmethodID set, drop; } s_call;
static _Atomic int s_state, s_network;
static int s_can;

void near_sys_set(int mode, int alone)
{
    JNIEnv *env = host_android_env();
    if (env && s_java)
        (*env)->CallStaticVoidMethod(env, s_java, s_call.set, (jint)mode, (jboolean)(alone != 0));
}

void near_sys_wake(int link) { (void)link; }    /* the link's thread waits in near_link_out */

void near_sys_drop(int link)
{
    JNIEnv *env = host_android_env();
    if (env && s_java)
        (*env)->CallStaticVoidMethod(env, s_java, s_call.drop, (jint)link);
}

/* ---- called by Near.java ---- */
#define JAVA(type, name) static type JNICALL name

JAVA(jint, nativeUp)(JNIEnv *env, jclass cls)
{
    (void)env;
    (void)cls;
    return near_link_up(NEAR_BLUETOOTH);
}

JAVA(void, nativeDown)(JNIEnv *env, jclass cls, jint link)
{
    (void)env;
    (void)cls;
    near_link_down(link);
}

JAVA(jboolean, nativeIn)(JNIEnv *env, jclass cls, jint link, jbyteArray b, jint n)
{
    uint8_t part[1024];
    (void)cls;
    for (jint at = 0, k; at < n; at += k) {
        k = n - at < (jint)sizeof part ? n - at : (jint)sizeof part;
        (*env)->GetByteArrayRegion(env, b, at, k, (jbyte *)part);
        if (!near_link_in(link, part, k))
            return JNI_FALSE;
    }
    return JNI_TRUE;
}

JAVA(jint, nativeOut)(JNIEnv *env, jclass cls, jint link, jbyteArray b, jint wait_ms)
{
    uint8_t frame[NEAR_FRAME];
    int n = near_link_out(link, frame, (uint32_t)wait_ms);
    (void)cls;
    if (n > 0)
        (*env)->SetByteArrayRegion(env, b, 0, n, (const jbyte *)frame);
    return n;
}

JAVA(void, nativeState)(JNIEnv *env, jclass cls, jint state, jboolean network)
{
    (void)env;
    (void)cls;
    atomic_store(&s_state, state);
    atomic_store(&s_network, network != 0);
}

int near_sys_state(void) { return atomic_load(&s_state); }
int host_near_can(void) { return s_can; }

int host_near_network(const char **name, const char **password)
{
    *name = "DIRECT-DK-RACING";         /* Direct.java's */
    *password = "DKRACING64";
    return atomic_load(&s_network);
}

/* The classes are found through the activity's own loader, and the functions above are named to them here: the system
   has loaded this library for the native activity, and does not look into it for them. */
void near_android_init(JNIEnv *env, jobject activity, int sdk)
{
    static const JNINativeMethod natives[] = {
        { "nativeUp", "()I", (void *)nativeUp },
        { "nativeDown", "(I)V", (void *)nativeDown },
        { "nativeIn", "(I[BI)Z", (void *)nativeIn },
        { "nativeOut", "(I[BI)I", (void *)nativeOut },
        { "nativeState", "(IZ)V", (void *)nativeState },
    };
    jclass c = NULL;
    jobject loader = NULL;
    if (sdk < 29 || s_java || (*env)->PushLocalFrame(env, 16) != 0)     /* (Bluetooth channels came with Android 10) */
        return;
    loader = (*env)->CallObjectMethod(env, (*env)->GetObjectClass(env, activity),
        (*env)->GetMethodID(env, (*env)->FindClass(env, "java/lang/Class"), "getClassLoader", "()Ljava/lang/ClassLoader;"));
    if (loader)
        c = (*env)->CallObjectMethod(env, loader,
            (*env)->GetMethodID(env, (*env)->FindClass(env, "java/lang/ClassLoader"), "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;"),
            (*env)->NewStringUTF(env, "com.strutb.diddykongracing.Near"));
    if (c && !(*env)->ExceptionCheck(env) &&
        (*env)->RegisterNatives(env, c, natives, sizeof natives / sizeof natives[0]) == 0) {
        s_call.set = (*env)->GetStaticMethodID(env, c, "set", "(IZ)V");
        s_call.drop = (*env)->GetStaticMethodID(env, c, "drop", "(I)V");
        if (s_call.set && s_call.drop) {
            s_can = (*env)->CallStaticBooleanMethod(env, c, (*env)->GetStaticMethodID(env, c, "can", "(Landroid/content/Context;)Z"), activity);
            s_java = (*env)->NewGlobalRef(env, c);
        }
    }
    if ((*env)->ExceptionCheck(env)) {
        (*env)->ExceptionDescribe(env);
        (*env)->ExceptionClear(env);
        s_can = 0;
    }
    (*env)->PopLocalFrame(env, NULL);
}
