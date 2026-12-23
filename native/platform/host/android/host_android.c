/* host_android.c: the Android host: a native activity (no Java of the game's own), its surface for
 * Vulkan, touch, a keyboard when there is one, the game controllers, and AAudio out. Time, threads
 * and files are host/posix's.
 *
 * Three threads: the system calls the activity on its own (only what is under "the activity's thread"
 * here runs there); the NDK's glue gives this host one that takes the commands and the input
 * (android_main); and the game's main (os/main.c, which the build calls dkr_main) has one, started with
 * the first surface: it is the host's thread to the rest of the platform.
 *
 * The surface comes and goes with the app on the screen. The display's thread takes it for each picture
 * (host_window_take), and the system is held up until that thread has let go of one that goes.
 *
 * What no C interface gives is asked of the system's Java classes: the controllers' names and motors, the
 * bars hidden, the camera's cutout, the display's rates, nearby play.
 *
 * environment.txt in the save folder, where only the app itself and a debugger can write, may hold lines
 * NAME=VALUE for the environment, and "args ..." for the command line: there is no other way to give them. */
#include <aaudio/AAudio.h>
#include <android/asset_manager.h>
#include <android/configuration.h>
#include <android/log.h>
#include <android/native_activity.h>
#include <android/native_window.h>
#include <android/window.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <jni.h>
#include <net/if.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#define VK_USE_PLATFORM_ANDROID_KHR
#include <vulkan/vulkan.h>

/* the glue is part of this file: the system's way in is ours, below, and goes on to the glue's */
#define ANativeActivity_onCreate glue_on_create
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wstrict-prototypes"
#include <android_native_app_glue.c>
#pragma clang diagnostic pop
#undef ANativeActivity_onCreate

#include "host.h"

#define TAG "diddykongracing"

int dkr_main(int argc, char **argv);    /* os/main.c */

static struct android_app *s_app;
static char s_dir[1024];                /* the app's own folder */

static void later(struct timespec *t, long ms)
{
    clock_gettime(CLOCK_REALTIME, t);
    t->tv_sec += ms / 1000;
    t->tv_nsec += ms % 1000 * 1000000L;
    if (t->tv_nsec >= 1000000000L) {
        t->tv_sec++;
        t->tv_nsec -= 1000000000L;
    }
}

/* ---- the event queue android_main fills and host_poll_event drains -------------------- */
#define QMAX 512
static host_event s_q[QMAX];
static int s_qh, s_qt;
static pthread_mutex_t s_qlock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t s_qcome = PTHREAD_COND_INITIALIZER;

static void qpush(const host_event *e)
{
    int n;
    pthread_mutex_lock(&s_qlock);
    n = (s_qt + 1) % QMAX;
    if (n != s_qh) {
        s_q[s_qt] = *e;
        s_qt = n;
    }
    pthread_cond_signal(&s_qcome);
    pthread_mutex_unlock(&s_qlock);
}

static void qkey(int type, int vk, int down)
{
    host_event e;
    memset(&e, 0, sizeof e);
    e.type = type;
    e.vk = vk;
    e.down = down;
    qpush(&e);
}

int host_poll_event(host_event *ev, uint32_t wait_ms)
{
    int got;
    pthread_mutex_lock(&s_qlock);
    if (s_qh == s_qt && wait_ms) {
        struct timespec t;
        later(&t, wait_ms == 0xFFFFFFFFu ? 1000 : (long)wait_ms);
        pthread_cond_timedwait(&s_qcome, &s_qlock, &t);
    }
    got = s_qh != s_qt;
    if (got) {
        *ev = s_q[s_qh];
        s_qh = (s_qh + 1) % QMAX;
    }
    pthread_mutex_unlock(&s_qlock);
    return got;
}

/* ---- the system's Java classes --------------------------------------------------------- */
/* this thread's way to them: it stays joined until it ends */
static JNIEnv *java(void)
{
    JavaVM *vm = s_app->activity->vm;
    JNIEnv *e = NULL;
    if ((*vm)->GetEnv(vm, (void **)&e, JNI_VERSION_1_6) != JNI_OK && (*vm)->AttachCurrentThread(vm, &e, NULL) != JNI_OK)
        return NULL;
    return e;
}

/* what was called may have thrown: 1, and forgotten */
static int threw(JNIEnv *e)
{
    if (!(*e)->ExceptionCheck(e))
        return 0;
    (*e)->ExceptionClear(e);
    return 1;
}

/* o's method called, by name: an object, a number, a float or nothing; 0 when it cannot be */
static jmethodID method(JNIEnv *e, jobject o, const char *name, const char *sig)
{
    jclass c = (*e)->GetObjectClass(e, o);
    jmethodID m = (*e)->GetMethodID(e, c, name, sig);
    (*e)->DeleteLocalRef(e, c);
    return threw(e) ? NULL : m;
}
static jobject call_object(JNIEnv *e, jobject o, const char *name, const char *sig, ...)
{
    jmethodID m = o ? method(e, o, name, sig) : NULL;
    jobject r;
    va_list ap;
    if (!m)
        return NULL;
    va_start(ap, sig);
    r = (*e)->CallObjectMethodV(e, o, m, ap);
    va_end(ap);
    return threw(e) ? NULL : r;
}
static int call_int(JNIEnv *e, jobject o, const char *name, const char *sig, ...)
{
    jmethodID m = o ? method(e, o, name, sig) : NULL;
    int r;
    va_list ap;
    if (!m)
        return 0;
    va_start(ap, sig);
    if (sig[strlen(sig) - 1] == 'Z')
        r = (*e)->CallBooleanMethodV(e, o, m, ap);
    else
        r = (*e)->CallIntMethodV(e, o, m, ap);
    va_end(ap);
    return threw(e) ? 0 : r;
}
static void call_void(JNIEnv *e, jobject o, const char *name, const char *sig, ...)
{
    jmethodID m = o ? method(e, o, name, sig) : NULL;
    va_list ap;
    if (!m)
        return;
    va_start(ap, sig);
    (*e)->CallVoidMethodV(e, o, m, ap);
    va_end(ap);
    threw(e);
}
static float call_float(JNIEnv *e, jobject o, const char *name)
{
    jmethodID m = o ? method(e, o, name, "()F") : NULL;
    float r = m ? (*e)->CallFloatMethod(e, o, m) : 0;
    return threw(e) ? 0 : r;
}

/* ---- the activity's thread --------------------------------------------------------------- */
static _Atomic int s_inset[4];          /* what the camera or a corner takes: left, top, right, bottom, pixels */
static _Atomic float s_rate;            /* the display's fastest, Hz */

/* the system's bars out of the way (a swipe at the edge shows them for a moment), and what it says of
 * the display */
static void dress(ANativeActivity *a)
{
    static const char *const side[4] = { "getSafeInsetLeft", "getSafeInsetTop", "getSafeInsetRight", "getSafeInsetBottom" };
    JNIEnv *e = a->env;
    jobject win, view, bars, insets, cut, wm, disp;
    jobjectArray modes;
    int i, n;
    if ((*e)->PushLocalFrame(e, 64) != 0) {
        threw(e);
        return;
    }
    win = call_object(e, a->clazz, "getWindow", "()Landroid/view/Window;");
    view = call_object(e, win, "getDecorView", "()Landroid/view/View;");
    if (a->sdkVersion >= 30) {
        bars = call_object(e, win, "getInsetsController", "()Landroid/view/WindowInsetsController;");
        call_void(e, bars, "setSystemBarsBehavior", "(I)V", 2);         /* shown for a moment by a swipe */
        call_void(e, bars, "hide", "(I)V", 1 | 2 | 4);                  /* status, navigation, caption */
    } else {
        call_void(e, view, "setSystemUiVisibility", "(I)V", 0x1706);    /* full screen, sticky */
    }
    if (a->sdkVersion >= 28) {
        insets = call_object(e, view, "getRootWindowInsets", "()Landroid/view/WindowInsets;");
        cut = call_object(e, insets, "getDisplayCutout", "()Landroid/view/DisplayCutout;");
        if (insets)
            for (i = 0; i < 4; i++)
                atomic_store(&s_inset[i], cut ? call_int(e, cut, side[i], "()I") : 0);
    }
    wm = call_object(e, a->clazz, "getWindowManager", "()Landroid/view/WindowManager;");
    disp = call_object(e, wm, "getDefaultDisplay", "()Landroid/view/Display;");
    modes = (jobjectArray)call_object(e, disp, "getSupportedModes", "()[Landroid/view/Display$Mode;");
    n = modes ? (*e)->GetArrayLength(e, modes) : 0;
    for (i = 0; i < n; i++) {
        jobject m = (*e)->GetObjectArrayElement(e, modes, i);
        float hz = threw(e) ? 0 : call_float(e, m, "getRefreshRate");
        if (hz > atomic_load(&s_rate))
            atomic_store(&s_rate, hz);
        (*e)->DeleteLocalRef(e, m);
    }
    (*e)->PopLocalFrame(e, NULL);
}

/* ---- nearby play -------------------------------------------------------------------------------- */
/* Wi-Fi Direct: the host's device makes a small network, the others come into it, and from then on the
 * sockets of host/posix reach everybody in it. Its name and password are the same in every copy of the game,
 * so nothing has to be looked for, chosen or typed; any other device can come in with them as into any
 * Wi-Fi. (Android 10: before that a network could not be given a name.)
 *
 * The system answers through Java classes an app writes itself, and this one has none. So it is asked
 * without wanting an answer, and twice a second the activity's thread looks how it stands: whether the player has
 * allowed it, and whether the network's interface is there. */
#define NEAR_NAME "DIRECT-DK-RACING"    /* (it has to begin with DIRECT- and two characters) */
#define NEAR_PASSWORD "DKRACING64"
#define NEAR_AGAIN 15000000000ull       /* ns: one attempt is given so long */
#define NEAR_CLEAR 5000000000ull        /* and the last network so long to go */
#define P2P "Landroid/net/wifi/p2p/WifiP2pManager"
#define P2P_LISTENER P2P "$ActionListener;"

static _Atomic int s_near_mode, s_near_state;
static int s_near_pipe[2] = { -1, -1 };
static jobject s_p2p, s_channel;        /* WifiP2pManager and its Channel */

int host_near_can(void)
{
    static int can = -1;
    JNIEnv *e;
    if (can >= 0)
        return can;
    can = 0;
    if (s_app->activity->sdkVersion >= 29 && (e = java()) != NULL && (*e)->PushLocalFrame(e, 16) == 0) {
        can = call_int(e, call_object(e, s_app->activity->clazz, "getPackageManager", "()Landroid/content/pm/PackageManager;"),
                       "hasSystemFeature", "(Ljava/lang/String;)Z", (*e)->NewStringUTF(e, "android.hardware.wifi.direct"));
        (*e)->PopLocalFrame(e, NULL);
    }
    return can;
}

/* the network's interface is there and has an address */
static int near_up(void)
{
    struct ifaddrs *list, *i;
    int up = 0;
    if (getifaddrs(&list) != 0)
        return 0;
    for (i = list; i; i = i->ifa_next)
        if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET && (i->ifa_flags & IFF_UP) && !strncmp(i->ifa_name, "p2p", 3))
            up = 1;
    freeifaddrs(list);
    return up;
}

/* whether the player has allowed it; ask: the system asks him */
static int near_allowed(ANativeActivity *a, int ask)
{
    /* (before Android 13 it was a part of the permission for the place where one is, which is not looked at) */
    static const char *const now[] = { "android.permission.NEARBY_WIFI_DEVICES" };
    static const char *const then[] = { "android.permission.ACCESS_FINE_LOCATION", "android.permission.ACCESS_COARSE_LOCATION" };
    const char *const *names = a->sdkVersion >= 33 ? now : then;
    int i, n = a->sdkVersion >= 33 ? 1 : 2;
    JNIEnv *e = a->env;
    jobjectArray list;
    if (call_int(e, a->clazz, "checkSelfPermission", "(Ljava/lang/String;)I", (*e)->NewStringUTF(e, names[0])) == 0)
        return 1;
    if (ask) {
        list = (*e)->NewObjectArray(e, n, (*e)->FindClass(e, "java/lang/String"), NULL);
        for (i = 0; i < n; i++)
            (*e)->SetObjectArrayElement(e, list, i, (*e)->NewStringUTF(e, names[i]));
        call_void(e, a->clazz, "requestPermissions", "([Ljava/lang/String;I)V", list, 1);
    }
    return 0;
}

static void near_leave(JNIEnv *e)
{
    call_void(e, s_p2p, "cancelConnect", "(" P2P "$Channel;" P2P_LISTENER ")V", s_channel, (jobject)NULL);
    call_void(e, s_p2p, "removeGroup", "(" P2P "$Channel;" P2P_LISTENER ")V", s_channel, (jobject)NULL);
}

/* the host makes the network, the others come into it */
static void near_enter(ANativeActivity *a, int mode)
{
    static const char kind[] = "android/net/wifi/p2p/WifiP2pConfig$Builder";
    static const char set[] = "(Ljava/lang/String;)Landroid/net/wifi/p2p/WifiP2pConfig$Builder;";
    JNIEnv *e = a->env;
    jclass c;
    jmethodID make;
    jobject b, config, o;
    if (!s_channel) {
        o = call_object(e, a->clazz, "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;", (*e)->NewStringUTF(e, "wifip2p"));
        s_p2p = o ? (*e)->NewGlobalRef(e, o) : NULL;
        o = call_object(e, s_p2p, "initialize", "(Landroid/content/Context;Landroid/os/Looper;" P2P "$ChannelListener;)" P2P "$Channel;",
                        a->clazz, call_object(e, a->clazz, "getMainLooper", "()Landroid/os/Looper;"), (jobject)NULL);
        s_channel = o ? (*e)->NewGlobalRef(e, o) : NULL;
        if (!s_channel)
            return;
    }
    c = (*e)->FindClass(e, kind);
    if (threw(e) || !c)
        return;
    make = (*e)->GetMethodID(e, c, "<init>", "()V");
    b = threw(e) ? NULL : (*e)->NewObject(e, c, make);
    if (threw(e))
        return;
    call_object(e, b, "setNetworkName", set, (*e)->NewStringUTF(e, NEAR_NAME));
    call_object(e, b, "setPassphrase", set, (*e)->NewStringUTF(e, NEAR_PASSWORD));
    config = call_object(e, b, "build", "()Landroid/net/wifi/p2p/WifiP2pConfig;");
    if (config)
        call_void(e, s_p2p, mode == HOST_NEAR_HOST ? "createGroup" : "connect",
                  "(" P2P "$Channel;Landroid/net/wifi/p2p/WifiP2pConfig;" P2P_LISTENER ")V", s_channel, config, (jobject)NULL);
}

/* on the activity's thread */
static void near_look(ANativeActivity *a)
{
    static int mode, entered, asked;
    static uint64_t tried, clear;
    JNIEnv *e = a->env;
    uint64_t now = host_ticks_ns();
    int want = atomic_load(&s_near_mode), up;
    if (want != mode) {
        if (entered) {
            near_leave(e);
            clear = now + NEAR_CLEAR;
        }
        mode = want;
        entered = asked = 0;
    }
    if (mode == HOST_NEAR_OFF)
        return;
    if (!near_allowed(a, !asked)) {
        asked = 1;
        atomic_store(&s_near_state, HOST_NEAR_REFUSED);
        return;
    }
    if (!call_int(e, call_object(e, a->clazz, "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;",
                                 (*e)->NewStringUTF(e, "wifi")), "isWifiEnabled", "()Z")) {
        entered = 0;
        atomic_store(&s_near_state, HOST_NEAR_NO_WIFI);
        return;
    }
    up = near_up();
    atomic_store(&s_near_state, up && entered ? HOST_NEAR_READY : HOST_NEAR_STARTING);
    if (up && (entered || now < clear))
        return;                         /* (or the last one is still going) */
    if (!entered || now - tried > NEAR_AGAIN) {
        if (entered)
            near_leave(e);
        near_enter(a, mode);
        entered = 1;
        tried = now;
    }
}

static int near_called(int fd, int events, void *data)
{
    ANativeActivity *a = data;
    char c[16];
    (void)events;
    while (read(fd, c, sizeof c) > 0)
        ;
    if ((*a->env)->PushLocalFrame(a->env, 64) == 0) {
        near_look(a);
        (*a->env)->PopLocalFrame(a->env, NULL);
    } else {
        threw(a->env);
    }
    return 1;
}

/* the activity's thread is to look */
static void near_call(void)
{
    if (s_near_pipe[1] >= 0)
        (void)!write(s_near_pipe[1], "", 1);
}

static void near_open(ANativeActivity *a)
{
    if (s_near_pipe[0] < 0 && pipe2(s_near_pipe, O_NONBLOCK | O_CLOEXEC) == 0)
        ALooper_addFd(ALooper_forThread(), s_near_pipe[0], ALOOPER_POLL_CALLBACK, ALOOPER_EVENT_INPUT, near_called, a);
}

void host_near(int mode)
{
    if (atomic_exchange(&s_near_mode, mode) == mode)
        return;
    atomic_store(&s_near_state, mode == HOST_NEAR_OFF ? HOST_NEAR_IDLE : HOST_NEAR_STARTING);
    near_call();
}

int host_near_state(void) { return atomic_load(&s_near_mode) == HOST_NEAR_OFF ? HOST_NEAR_IDLE : atomic_load(&s_near_state); }

int host_near_network(const char **name, const char **password)
{
    *name = NEAR_NAME;
    *password = NEAR_PASSWORD;
    return atomic_load(&s_near_mode) == HOST_NEAR_HOST && host_near_state() == HOST_NEAR_READY;
}

/* (the sockets do it) */
void host_near_send(uint32_t ip, const void *data, int size) { (void)ip; (void)data; (void)size; }
int host_near_receive(uint32_t *ip, void *data, int room) { (void)ip; (void)data; (void)room; return 0; }

/* ---- the activity's beginning ---- */
static void (*s_glue_focus)(ANativeActivity *, int);
static void (*s_glue_resized)(ANativeActivity *, ANativeWindow *);
static void (*s_glue_config)(ANativeActivity *);

static void on_focus(ANativeActivity *a, int has)
{
    if (has)
        dress(a);
    s_glue_focus(a, has);
}
static void on_resized(ANativeActivity *a, ANativeWindow *w)
{
    dress(a);
    s_glue_resized(a, w);
}
static void on_config(ANativeActivity *a)
{
    dress(a);
    s_glue_config(a);
}

JNIEXPORT void ANativeActivity_onCreate(ANativeActivity *a, void *saved, size_t size);
JNIEXPORT void ANativeActivity_onCreate(ANativeActivity *a, void *saved, size_t size)
{
    ANativeActivity_setWindowFlags(a, AWINDOW_FLAG_KEEP_SCREEN_ON | AWINDOW_FLAG_FULLSCREEN, 0);
    glue_on_create(a, saved, size);
    near_open(a);
    s_glue_focus = a->callbacks->onWindowFocusChanged;
    s_glue_resized = a->callbacks->onNativeWindowResized;
    s_glue_config = a->callbacks->onConfigurationChanged;
    a->callbacks->onWindowFocusChanged = on_focus;
    a->callbacks->onNativeWindowResized = on_resized;
    a->callbacks->onConfigurationChanged = on_config;
}

/* ---- the game controllers ------------------------------------------------------------------- */
/* What they send comes with the input; which there are is asked of the system twice a second, in the
 * order of their numbers, which is the order they were connected in */
typedef struct Pad {
    int on, dev;
    unsigned buttons;
    float x, y, rx, ry, lt, rt, hx, hy;
    char name[64];
    jobject motor;                      /* its Vibrator; NULL: it has none */
} Pad;
static Pad s_pad[HOST_PADS];
static jobject s_own;                   /* the phone's own Vibrator */
static pthread_mutex_t s_plock = PTHREAD_MUTEX_INITIALIZER;

#define SOURCE(s, kind) (((s) & (kind)) == (kind))

static int is_pad(int source) { return SOURCE(source, AINPUT_SOURCE_GAMEPAD) || SOURCE(source, AINPUT_SOURCE_JOYSTICK); }

/* v, a Vibrator, kept when there is a motor behind it */
static jobject motor_of(JNIEnv *e, jobject v)
{
    return v && call_int(e, v, "hasVibrator", "()Z") ? (*e)->NewGlobalRef(e, v) : NULL;
}

/* the places brought up to date (android_main's thread) */
static void pads_look(void)
{
    JNIEnv *e = java();
    jclass c;
    jmethodID ids, get;
    jintArray list;
    jint dev[64];
    int i, k, n;
    if (!e || (*e)->PushLocalFrame(e, 200) != 0)
        return;
    c = (*e)->FindClass(e, "android/view/InputDevice");
    ids = c ? (*e)->GetStaticMethodID(e, c, "getDeviceIds", "()[I") : NULL;
    get = c ? (*e)->GetStaticMethodID(e, c, "getDevice", "(I)Landroid/view/InputDevice;") : NULL;
    list = ids && get ? (jintArray)(*e)->CallStaticObjectMethod(e, c, ids) : NULL;
    if (threw(e) || !list) {
        (*e)->PopLocalFrame(e, NULL);
        return;
    }
    n = (*e)->GetArrayLength(e, list);
    n = n > 64 ? 64 : n;
    (*e)->GetIntArrayRegion(e, list, 0, n, dev);
    pthread_mutex_lock(&s_plock);
    for (i = 0; i < HOST_PADS; i++) {
        for (k = 0; k < n && dev[k] != s_pad[i].dev; k++)
            ;
        if (s_pad[i].on && k == n) {
            if (s_pad[i].motor)
                (*e)->DeleteGlobalRef(e, s_pad[i].motor);
            memset(&s_pad[i], 0, sizeof s_pad[i]);
        }
    }
    pthread_mutex_unlock(&s_plock);
    for (k = 0; k < n; k++) {
        jobject d;
        jstring name;
        Pad p;
        for (i = 0; i < HOST_PADS && !(s_pad[i].on && s_pad[i].dev == dev[k]); i++)
            ;                           /* (this thread alone changes which there are) */
        if (i < HOST_PADS)
            continue;
        d = (*e)->CallStaticObjectMethod(e, c, get, dev[k]);
        if (threw(e) || !d)
            continue;
        if (!call_int(e, d, "isVirtual", "()Z") && is_pad(call_int(e, d, "getSources", "()I"))) {
            memset(&p, 0, sizeof p);
            p.on = 1;
            p.dev = dev[k];
            name = (jstring)call_object(e, d, "getName", "()Ljava/lang/String;");
            if (name) {
                const char *s = (*e)->GetStringUTFChars(e, name, NULL);
                snprintf(p.name, sizeof p.name, "%s", s ? s : "");
                if (s)
                    (*e)->ReleaseStringUTFChars(e, name, s);
            }
            if (!p.name[0])
                strcpy(p.name, "Controller");
            for (i = 0; i < HOST_PADS && s_pad[i].on; i++)
                ;
            if (i < HOST_PADS) {
                p.motor = motor_of(e, call_object(e, d, "getVibrator", "()Landroid/os/Vibrator;"));
                pthread_mutex_lock(&s_plock);
                s_pad[i] = p;
                pthread_mutex_unlock(&s_plock);
            }
        }
        (*e)->DeleteLocalRef(e, d);
    }
    (*e)->PopLocalFrame(e, NULL);
}

/* under s_plock: device dev's place, or NULL */
static Pad *pad_of(int dev)
{
    int i;
    for (i = 0; i < HOST_PADS; i++)
        if (s_pad[i].on && s_pad[i].dev == dev)
            return &s_pad[i];
    return NULL;
}

static int pad_bit(int key)
{
    switch (key) {
    case AKEYCODE_BUTTON_A: return 0;
    case AKEYCODE_BUTTON_B: return 1;
    case AKEYCODE_BUTTON_X: return 2;
    case AKEYCODE_BUTTON_Y: return 3;
    case AKEYCODE_BUTTON_L1: return 4;
    case AKEYCODE_BUTTON_R1: return 5;
    case AKEYCODE_BUTTON_SELECT: return 6;
    case AKEYCODE_BUTTON_START: return 7;
    case AKEYCODE_BUTTON_THUMBL: return 8;
    case AKEYCODE_BUTTON_THUMBR: return 9;
    case AKEYCODE_BUTTON_L2: return 10;
    case AKEYCODE_BUTTON_R2: return 11;
    case AKEYCODE_DPAD_UP: return 12;
    case AKEYCODE_DPAD_RIGHT: return 13;
    case AKEYCODE_DPAD_DOWN: return 14;
    case AKEYCODE_DPAD_LEFT: return 15;
    }
    return -1;
}

int host_pad_read(int i, host_pad *o)
{
    Pad p;
    memset(o, 0, sizeof *o);
    if (i < 0 || i >= HOST_PADS)
        return 0;
    pthread_mutex_lock(&s_plock);
    p = s_pad[i];
    pthread_mutex_unlock(&s_plock);
    if (!p.on)
        return 0;
    o->x = p.x;
    o->y = p.y;
    o->rx = p.rx;
    o->ry = p.ry;
    o->buttons = p.buttons;
    if (p.lt > 0.5f) o->buttons |= 1u << 10;
    if (p.rt > 0.5f) o->buttons |= 1u << 11;
    if (p.hy < -0.5f) o->buttons |= 1u << 12;
    if (p.hx > 0.5f) o->buttons |= 1u << 13;
    if (p.hy > 0.5f) o->buttons |= 1u << 14;
    if (p.hx < -0.5f) o->buttons |= 1u << 15;
    return 1;
}

int host_pad_there(int i)
{
    int r;
    if (i < 0 || i >= HOST_PADS)
        return 0;
    pthread_mutex_lock(&s_plock);
    r = s_pad[i].on;
    pthread_mutex_unlock(&s_plock);
    return r;
}

int host_pad_name(int i, char *buf, int n)
{
    int r;
    if (i < 0 || i >= HOST_PADS || n <= 0)
        return 0;
    pthread_mutex_lock(&s_plock);
    r = s_pad[i].on;
    if (r)
        snprintf(buf, (size_t)n, "%s", s_pad[i].name);
    pthread_mutex_unlock(&s_plock);
    return r;
}

/* a Vibrator on, until it is told otherwise, or off */
static void vibrate(JNIEnv *e, jobject motor, int on)
{
    jclass c;
    jmethodID make;
    jlongArray times;
    jobject effect;
    static const jlong second[2] = { 0, 1000 };         /* no rest, a second of it, and again from there */
    if (!on) {
        call_void(e, motor, "cancel", "()V");
        return;
    }
    if ((*e)->PushLocalFrame(e, 8) != 0) {
        threw(e);
        return;
    }
    c = (*e)->FindClass(e, "android/os/VibrationEffect");
    make = c ? (*e)->GetStaticMethodID(e, c, "createWaveform", "([JI)Landroid/os/VibrationEffect;") : NULL;
    times = make ? (*e)->NewLongArray(e, 2) : NULL;
    if (times) {
        (*e)->SetLongArrayRegion(e, times, 0, 2, second);
        effect = (*e)->CallStaticObjectMethod(e, c, make, times, 0);
        if (!threw(e) && effect)
            call_void(e, motor, "vibrate", "(Landroid/os/VibrationEffect;)V", effect);
    }
    threw(e);
    (*e)->PopLocalFrame(e, NULL);
}

int host_pad_rumble(int i, int on)
{
    JNIEnv *e = java();
    jobject motor = NULL;
    if (!e || i < 0 || i >= HOST_PADS)
        return 0;
    pthread_mutex_lock(&s_plock);
    if (s_pad[i].motor)
        motor = (*e)->NewLocalRef(e, s_pad[i].motor);
    pthread_mutex_unlock(&s_plock);
    if (!motor)
        return 0;
    vibrate(e, motor, on);
    (*e)->DeleteLocalRef(e, motor);
    return 1;
}

int host_rumble(int on)
{
    JNIEnv *e = java();
    if (!e || !s_own)
        return 0;
    vibrate(e, s_own, on);
    return 1;
}

/* the phone's own motor, looked for once */
static void own_motor(void)
{
    JNIEnv *e = java();
    jstring s;
    if (!e)
        return;
    s = (*e)->NewStringUTF(e, "vibrator");
    s_own = motor_of(e, call_object(e, s_app->activity->clazz, "getSystemService",
                                    "(Ljava/lang/String;)Ljava/lang/Object;", s));
    (*e)->DeleteLocalRef(e, s);
}

/* ---- the system's keyboard ------------------------------------------------------------------ */
/* It writes to the activity's view, which takes no text, and so what is typed comes as keys (on_key) */
static _Atomic int s_text;              /* 1: asked for; 2: and it was seen */

static jobject decor(JNIEnv *e)
{
    return call_object(e, call_object(e, s_app->activity->clazz, "getWindow", "()Landroid/view/Window;"),
                       "getDecorView", "()Landroid/view/View;");
}

void host_text(int on)
{
    JNIEnv *e;
    jobject imm, token;
    if (on) {
        atomic_store(&s_text, 1);
        ANativeActivity_showSoftInput(s_app->activity, ANATIVEACTIVITY_SHOW_SOFT_INPUT_FORCED);
        return;
    }
    if (!atomic_exchange(&s_text, 0) || !(e = java()) || (*e)->PushLocalFrame(e, 16) != 0)
        return;
    imm = call_object(e, s_app->activity->clazz, "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;",
                      (*e)->NewStringUTF(e, "input_method"));
    token = call_object(e, decor(e), "getWindowToken", "()Landroid/os/IBinder;");
    if (token)
        call_int(e, imm, "hideSoftInputFromWindow", "(Landroid/os/IBinder;I)Z", token, 0);
    (*e)->PopLocalFrame(e, NULL);
}

/* the player may put it away: looked for twice a second, where the system tells */
static void text_look(void)
{
    JNIEnv *e;
    int up, was = atomic_load(&s_text);
    if (!was || s_app->activity->sdkVersion < 30 || !(e = java()) || (*e)->PushLocalFrame(e, 16) != 0)
        return;
    up = call_int(e, call_object(e, decor(e), "getRootWindowInsets", "()Landroid/view/WindowInsets;"), "isVisible", "(I)Z", 8);
    (*e)->PopLocalFrame(e, NULL);
    if (up && was == 1)
        atomic_compare_exchange_strong(&s_text, &was, 2);
    else if (!up && was == 2 && atomic_compare_exchange_strong(&s_text, &was, 0))
        qkey(HOST_EV_TEXT, 0, 1);
}

/* ---- input ---------------------------------------------------------------------------------- */
static int vk_of(int k)
{
    static const struct { short key; unsigned char vk; } t[] = {
        { AKEYCODE_ESCAPE, 0x1B }, { AKEYCODE_ENTER, 0x0D }, { AKEYCODE_NUMPAD_ENTER, 0x0D }, { AKEYCODE_SPACE, 0x20 },
        { AKEYCODE_TAB, 0x09 }, { AKEYCODE_DEL, 0x08 }, { AKEYCODE_FORWARD_DEL, 0x2E }, { AKEYCODE_INSERT, 0x2D },
        { AKEYCODE_DPAD_LEFT, 0x25 }, { AKEYCODE_DPAD_UP, 0x26 }, { AKEYCODE_DPAD_RIGHT, 0x27 }, { AKEYCODE_DPAD_DOWN, 0x28 },
        { AKEYCODE_SHIFT_LEFT, 0x10 }, { AKEYCODE_SHIFT_RIGHT, 0x10 }, { AKEYCODE_CTRL_LEFT, 0x11 },
        { AKEYCODE_CTRL_RIGHT, 0x11 }, { AKEYCODE_ALT_LEFT, 0x12 }, { AKEYCODE_ALT_RIGHT, 0x12 },
        { AKEYCODE_MOVE_HOME, 0x24 }, { AKEYCODE_MOVE_END, 0x23 }, { AKEYCODE_PAGE_UP, 0x21 }, { AKEYCODE_PAGE_DOWN, 0x22 },
        { AKEYCODE_GRAVE, 0xC0 }, { AKEYCODE_MINUS, 0xBD }, { AKEYCODE_EQUALS, 0xBB }, { AKEYCODE_LEFT_BRACKET, 0xDB },
        { AKEYCODE_RIGHT_BRACKET, 0xDD }, { AKEYCODE_BACKSLASH, 0xDC }, { AKEYCODE_SEMICOLON, 0xBA },
        { AKEYCODE_APOSTROPHE, 0xDE }, { AKEYCODE_COMMA, 0xBC }, { AKEYCODE_PERIOD, 0xBE }, { AKEYCODE_SLASH, 0xBF },
        { AKEYCODE_NUMPAD_DIVIDE, 0x6F }, { AKEYCODE_NUMPAD_MULTIPLY, 0x6A }, { AKEYCODE_NUMPAD_SUBTRACT, 0x6D },
        { AKEYCODE_NUMPAD_ADD, 0x6B }, { AKEYCODE_NUMPAD_DOT, 0x6E },
    };
    size_t i;
    if (k >= AKEYCODE_A && k <= AKEYCODE_Z)
        return 'A' + (k - AKEYCODE_A);
    if (k >= AKEYCODE_0 && k <= AKEYCODE_9)
        return '0' + (k - AKEYCODE_0);
    if (k >= AKEYCODE_F1 && k <= AKEYCODE_F12)
        return 0x70 + (k - AKEYCODE_F1);
    if (k >= AKEYCODE_NUMPAD_0 && k <= AKEYCODE_NUMPAD_9)
        return 0x60 + (k - AKEYCODE_NUMPAD_0);
    for (i = 0; i < sizeof t / sizeof t[0]; i++)
        if (t[i].key == k)
            return t[i].vk;
    return 0;
}

/* what a key writes, 0 nothing */
static int char_of(int k)
{
    if (k >= AKEYCODE_A && k <= AKEYCODE_Z)
        return 'A' + (k - AKEYCODE_A);
    if (k >= AKEYCODE_0 && k <= AKEYCODE_9)
        return '0' + (k - AKEYCODE_0);
    switch (k) {
    case AKEYCODE_SPACE: return ' ';
    case AKEYCODE_PERIOD: return '.';
    case AKEYCODE_DEL: return '\b';
    case AKEYCODE_ENTER:
    case AKEYCODE_NUMPAD_ENTER: return '\r';
    }
    return 0;
}

static float axis(const AInputEvent *e, int a) { return AMotionEvent_getAxisValue(e, a, 0); }
static float larger(float a, float b) { return a > b ? a : b; }

static int on_key(const AInputEvent *e)
{
    int key = AKeyEvent_getKeyCode(e), down = AKeyEvent_getAction(e) == AKEY_EVENT_ACTION_DOWN, bit = pad_bit(key), vk;
    if (bit >= 0 && is_pad(AInputEvent_getSource(e))) {
        Pad *p;
        pthread_mutex_lock(&s_plock);
        if ((p = pad_of(AInputEvent_getDeviceId(e))) != NULL)
            p->buttons = down ? p->buttons | 1u << bit : p->buttons & ~(1u << bit);
        pthread_mutex_unlock(&s_plock);
        return 1;
    }
    if (key == AKEYCODE_BACK) {
        if (AKeyEvent_getRepeatCount(e) == 0)
            qkey(HOST_EV_BACK, 0, down);
        return 1;
    }
    if (atomic_load(&s_text)) {         /* it is text now, from whichever keyboard */
        if ((vk = char_of(key)) != 0 && down)
            qkey(HOST_EV_TEXT, vk, 1);
        return vk != 0;
    }
    if (!(vk = vk_of(key)))
        return 0;                       /* (the volume keys: the system's) */
    if (AKeyEvent_getRepeatCount(e) == 0)
        qkey(HOST_EV_KEY, vk, down);
    return 1;
}

static int on_motion(const AInputEvent *e)
{
    int source = AInputEvent_getSource(e), act = AMotionEvent_getAction(e), kind = act & AMOTION_EVENT_ACTION_MASK;
    size_t which = (size_t)(act & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
    size_t i, n = AMotionEvent_getPointerCount(e);
    if (SOURCE(source, AINPUT_SOURCE_JOYSTICK)) {
        Pad *p;
        pthread_mutex_lock(&s_plock);
        if ((p = pad_of(AInputEvent_getDeviceId(e))) != NULL) {
            p->x = axis(e, AMOTION_EVENT_AXIS_X);
            p->y = axis(e, AMOTION_EVENT_AXIS_Y);
            p->rx = axis(e, AMOTION_EVENT_AXIS_Z);
            p->ry = axis(e, AMOTION_EVENT_AXIS_RZ);
            p->hx = axis(e, AMOTION_EVENT_AXIS_HAT_X);
            p->hy = axis(e, AMOTION_EVENT_AXIS_HAT_Y);
            /* (the triggers are on one pair of axes or the other) */
            p->lt = larger(axis(e, AMOTION_EVENT_AXIS_LTRIGGER), axis(e, AMOTION_EVENT_AXIS_BRAKE));
            p->rt = larger(axis(e, AMOTION_EVENT_AXIS_RTRIGGER), axis(e, AMOTION_EVENT_AXIS_GAS));
        }
        pthread_mutex_unlock(&s_plock);
        return 1;
    }
    if (!(source & AINPUT_SOURCE_CLASS_POINTER) || kind == AMOTION_EVENT_ACTION_HOVER_MOVE || kind == AMOTION_EVENT_ACTION_SCROLL)
        return 0;
    for (i = 0; i < n; i++) {           /* fingers; and a mouse, while its button is down */
        host_event h;
        memset(&h, 0, sizeof h);
        h.type = HOST_EV_TOUCH;
        h.id = AMotionEvent_getPointerId(e, i);
        h.phase = HOST_TOUCH_MOVE;
        h.x = AMotionEvent_getX(e, i);
        h.y = AMotionEvent_getY(e, i);
        if (kind == AMOTION_EVENT_ACTION_CANCEL || kind == AMOTION_EVENT_ACTION_UP)
            h.phase = HOST_TOUCH_UP;
        else if (i == which && kind == AMOTION_EVENT_ACTION_POINTER_UP)
            h.phase = HOST_TOUCH_UP;
        else if (i == which && (kind == AMOTION_EVENT_ACTION_DOWN || kind == AMOTION_EVENT_ACTION_POINTER_DOWN))
            h.phase = HOST_TOUCH_DOWN;
        qpush(&h);
    }
    return 1;
}

static int32_t on_input(struct android_app *a, AInputEvent *e)
{
    (void)a;
    return AInputEvent_getType(e) == AINPUT_EVENT_TYPE_KEY ? on_key(e) : on_motion(e);
}

/* ---- the surface ------------------------------------------------------------------------------ */
static pthread_mutex_t s_wlock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t s_wcond = PTHREAD_COND_INITIALIZER;
static _Atomic int s_open;              /* the game asked for the window: a run without one has none */
static ANativeWindow *s_win;            /* NULL: the app is not on the screen */
static ANativeWindow *s_got;            /* what the display's thread was given last */
static int s_seen = 1;                  /* and it has given that back, which was none */

static void window_come(ANativeWindow *w)
{
    float hz = atomic_load(&s_rate);
    if (hz > 0 && s_app->activity->sdkVersion >= 30) {      /* as many pictures as the display can show */
        int32_t (*ask)(ANativeWindow *, float, int8_t) =
            (int32_t (*)(ANativeWindow *, float, int8_t))dlsym(RTLD_DEFAULT, "ANativeWindow_setFrameRate");
        if (ask)
            ask(w, hz, 0);
    }
    pthread_mutex_lock(&s_wlock);
    s_win = w;
    pthread_mutex_unlock(&s_wlock);
}

/* the surface goes when this returns: not before the display's thread, which looks 20 times a second or
 * more, has let go of it. One that hangs is waited for less long than the system waits for the app */
static void window_go(void)
{
    struct timespec t;
    later(&t, 2000);
    pthread_mutex_lock(&s_wlock);
    s_win = NULL;
    s_seen = s_seen && !s_got;
    while (!s_seen)
        if (pthread_cond_timedwait(&s_wcond, &s_wlock, &t)) {
            fprintf(stderr, "host: the display's thread has not let go of the surface\n");
            break;
        }
    pthread_mutex_unlock(&s_wlock);
}

void *host_window_take(void)
{
    ANativeWindow *w;
    pthread_mutex_lock(&s_wlock);
    w = s_got = s_win;
    s_seen = 0;
    pthread_mutex_unlock(&s_wlock);
    return w;
}

void host_window_give(void)
{
    pthread_mutex_lock(&s_wlock);
    s_seen = s_got == NULL;
    pthread_cond_broadcast(&s_wcond);
    pthread_mutex_unlock(&s_wlock);
}

void *host_window_handle(void)
{
    ANativeWindow *w;
    pthread_mutex_lock(&s_wlock);
    w = s_open ? s_win : NULL;
    pthread_mutex_unlock(&s_wlock);
    return w;
}

int host_window_shown(void) { return host_window_handle() != NULL; }

void host_window_pixels(int *w, int *h)
{
    pthread_mutex_lock(&s_wlock);
    *w = s_open && s_win ? ANativeWindow_getWidth(s_win) : 0;
    *h = s_open && s_win ? ANativeWindow_getHeight(s_win) : 0;
    pthread_mutex_unlock(&s_wlock);
}

/* (the activity has it, of the size the system gives) */
/* (the game has the whole screen here, and there is no mouse) */
int host_full_screen(void) { return -1; }
void host_set_full_screen(int on) { (void)on; }
void host_cursor(int on) { (void)on; }

int host_window_open(int width, int height, const char *title)
{
    (void)width;
    (void)height;
    (void)title;
    s_open = 1;
    return 1;
}

void host_window_close(void) {}

int host_touch(float *scale, int inset[4])
{
    int i, d = AConfiguration_getDensity(s_app->config);
    *scale = d > 0 && d < ACONFIGURATION_DENSITY_ANY ? (float)d / 160 : 1;
    for (i = 0; i < 4; i++)
        inset[i] = atomic_load(&s_inset[i]);
    return 1;
}

int host_vk_extensions(const char *const **names, uint32_t *n)
{
    static const char *const ext[2] = { VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_ANDROID_SURFACE_EXTENSION_NAME };
    *names = ext;
    *n = 2;
    return 1;
}

int host_vk_surface(void *window, void *instance, void *surface)
{
    VkAndroidSurfaceCreateInfoKHR ci = { VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR };
    VkResult r;
    if (!window || !instance)
        return 0;
    ci.window = (ANativeWindow *)window;
    r = vkCreateAndroidSurfaceKHR((VkInstance)instance, &ci, NULL, (VkSurfaceKHR *)surface);
    if (r != VK_SUCCESS)
        fprintf(stderr, "host: vulkan surface: %d\n", (int)r);
    return r == VK_SUCCESS;
}

/* ---- sound out ------------------------------------------------------------------------------------ */
static AAudioStream *s_out;
static host_audio_fn s_afn;
static void *s_auser;
static int s_rate_out, s_quiet;         /* quiet: the app is not in front */
static pthread_mutex_t s_alock = PTHREAD_MUTEX_INITIALIZER;

static aaudio_data_callback_result_t pull(AAudioStream *s, void *user, void *data, int32_t frames)
{
    (void)s;
    (void)user;
    s_afn((float *)data, frames, s_auser);
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}

static void lost(AAudioStream *s, void *user, aaudio_result_t why);

/* under s_alock */
static int out_open(void)
{
    AAudioStreamBuilder *b;
    aaudio_result_t r;
    if (AAudio_createStreamBuilder(&b) != AAUDIO_OK)
        return 0;
    AAudioStreamBuilder_setFormat(b, AAUDIO_FORMAT_PCM_FLOAT);
    AAudioStreamBuilder_setChannelCount(b, 2);
    AAudioStreamBuilder_setSampleRate(b, s_rate_out);
    AAudioStreamBuilder_setPerformanceMode(b, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
    AAudioStreamBuilder_setDataCallback(b, pull, NULL);
    AAudioStreamBuilder_setErrorCallback(b, lost, NULL);
    r = AAudioStreamBuilder_openStream(b, &s_out);
    AAudioStreamBuilder_delete(b);
    if (r != AAUDIO_OK) {
        fprintf(stderr, "host: audio: %s\n", AAudio_convertResultToText(r));
        s_out = NULL;
        return 0;
    }
    /* room for two of the device's bursts: one is played while the next is made */
    AAudioStream_setBufferSizeInFrames(s_out, 2 * AAudioStream_getFramesPerBurst(s_out));
    if (!s_quiet)
        AAudioStream_requestStart(s_out);
    return 1;
}

static void out_shut(void)
{
    if (s_out) {
        AAudioStream_requestStop(s_out);
        AAudioStream_close(s_out);
        s_out = NULL;
    }
}

/* the device went (headphones pulled, another chosen): the sound goes on where the system has it now.
 * Not on the stream's own thread, which may not close it */
static void *again(void *gone)
{
    pthread_mutex_lock(&s_alock);
    if (s_out && s_out == (AAudioStream *)gone) {
        out_shut();
        out_open();
    }
    pthread_mutex_unlock(&s_alock);
    return NULL;
}

static void lost(AAudioStream *s, void *user, aaudio_result_t why)
{
    pthread_t t;
    (void)user;
    (void)why;
    if (pthread_create(&t, NULL, again, s) == 0)
        pthread_detach(t);
}

int host_audio_open(int rate, host_audio_fn fn, void *user)
{
    int r;
    pthread_mutex_lock(&s_alock);
    s_afn = fn;
    s_auser = user;
    s_rate_out = rate;
    r = s_out || out_open();
    pthread_mutex_unlock(&s_alock);
    return r;
}

void host_audio_close(void)
{
    pthread_mutex_lock(&s_alock);
    out_shut();
    pthread_mutex_unlock(&s_alock);
}

static void audio_quiet(int on)
{
    pthread_mutex_lock(&s_alock);
    s_quiet = on;
    if (s_out && on)
        AAudioStream_requestPause(s_out);
    else if (s_out)
        AAudioStream_requestStart(s_out);
    pthread_mutex_unlock(&s_alock);
}

/* ---- the app: its commands, and its end -------------------------------------------------------------- */
static int s_resumed, s_focused;

/* in front: on the screen, and what the player's input goes to */
static void in_front(void)
{
    static int was;
    int now = s_resumed && s_focused;
    if (now != was) {
        was = now;
        qkey(HOST_EV_FOCUS, 0, now);
        audio_quiet(!now);
    }
}

static void on_cmd(struct android_app *a, int32_t cmd)
{
    switch (cmd) {
    case APP_CMD_INIT_WINDOW: window_come(a->window); break;
    case APP_CMD_TERM_WINDOW: window_go(); break;
    case APP_CMD_RESUME: s_resumed = 1; in_front(); break;
    case APP_CMD_PAUSE: s_resumed = 0; in_front(); break;
    case APP_CMD_GAINED_FOCUS: s_focused = 1; in_front(); break;
    case APP_CMD_LOST_FOCUS: s_focused = 0; in_front(); break;
    }
}

/* the game's own words, on standard error, go to the system's log */
static void *log_main(void *arg)
{
    FILE *f = fdopen((int)(intptr_t)arg, "r");
    char line[1024];
    while (f && fgets(line, sizeof line, f)) {
        line[strcspn(line, "\n")] = 0;
        __android_log_write(ANDROID_LOG_INFO, TAG, line);
    }
    return NULL;
}

static void log_open(void)
{
    int fd[2];
    pthread_t t;
    if (pipe(fd) != 0)
        return;
    dup2(fd[1], STDERR_FILENO);
    close(fd[1]);
    setvbuf(stderr, NULL, _IOLBF, 1024);
    if (pthread_create(&t, NULL, log_main, (void *)(intptr_t)fd[0]) == 0)
        pthread_detach(t);
}

#define ARGS 16
static void *game_main(void *arg)
{
    static char name[] = "diddykongracing", rest[1024];
    char *argv[ARGS + 1] = { name }, line[1024], path[1100], *v;
    int argc = 1;
    FILE *f;
    (void)arg;
    snprintf(path, sizeof path, "%s/environment.txt", s_dir);
    if ((f = fopen(path, "r")) != NULL) {
        while (fgets(line, sizeof line, f)) {
            line[strcspn(line, "\r\n")] = 0;
            if (!strncmp(line, "args ", 5)) {
                char *w, *at;
                strcpy(rest, line + 5);
                for (argc = 1, w = strtok_r(rest, " ", &at); w && argc < ARGS; w = strtok_r(NULL, " ", &at))
                    argv[argc++] = w;
            } else if (line[0] != '#' && (v = strchr(line, '=')) != NULL) {
                *v = 0;
                setenv(line, v + 1, 1);
            }
        }
        fclose(f);
    }
    dkr_main(argc, argv);               /* (it ends the process, host_shutdown first; or there is no game to run) */
    host_shutdown();
    fflush(NULL);
    _exit(1);
}

static _Atomic int s_gone;              /* the activity is no more */

void android_main(struct android_app *a)
{
    int started = 0;
    s_app = a;
    if (s_dir[0])                       /* a second activity while the first one's game is coming to its end */
        _exit(0);
    snprintf(s_dir, sizeof s_dir, "%s", a->activity->internalDataPath);
    host_mkdir(s_dir);
    log_open();
    own_motor();
    a->onAppCmd = on_cmd;
    a->onInputEvent = on_input;
    for (;;) {
        struct android_poll_source *src = NULL;
        int events;
        ALooper_pollOnce(500, NULL, &events, (void **)&src);
        if (src)
            src->process(a, src);
        if (a->destroyRequested) {
            atomic_store(&s_gone, 1);
            qkey(HOST_EV_CLOSE, 0, 0);
            host_sleep_ms(started ? 3000 : 0);      /* (the game's end is the process's, and comes sooner) */
            fflush(NULL);
            _exit(0);
        }
        if (s_resumed) {
            static uint64_t looked;
            uint64_t now = host_ticks_ns();
            if (!looked || now - looked > 500000000ull) {
                looked = now;
                pads_look();
                text_look();
                if (atomic_load(&s_near_mode) != HOST_NEAR_OFF)
                    near_call();
            }
        }
        if (s_win && !started) {
            pthread_attr_t at;
            pthread_t t;
            started = 1;
            pthread_attr_init(&at);
            pthread_attr_setstacksize(&at, 8u << 20);
            pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
            pthread_create(&t, &at, game_main, NULL);
            pthread_attr_destroy(&at);
        }
    }
}

void host_init(int argc, char **argv)
{
    (void)argc;
    (void)argv;
}

/* the run is over: the activity is ended before the process is, or the system would take it for a crash */
void host_shutdown(void)
{
    int i;
    host_audio_close();
    if (!atomic_load(&s_gone))
        ANativeActivity_finish(s_app->activity);
    for (i = 0; i < 100 && !atomic_load(&s_gone); i++)
        host_sleep_ms(20);
}

int host_can_quit(void) { return 1; }

const char *host_save_dir(void)
{
    const char *e = getenv("DKR_SAVEDIR");
    return e && e[0] ? e : s_dir;
}

const char *host_resource_dir(void)
{
    const char *e = getenv("DKR_RESDIR");
    return e && e[0] ? e : s_dir;
}

const void *host_asset(const char *name, size_t *n)
{
    AAsset *f = AAssetManager_open(s_app->activity->assetManager, name, AASSET_MODE_BUFFER);
    const void *p = f ? AAsset_getBuffer(f) : NULL;    /* (stored as it is, so mapped from the package) */
    if (p)
        *n = (size_t)AAsset_getLength64(f);
    else if (f)
        AAsset_close(f);
    return p;
}

void host_message_box(const char *text, const char *caption)
{
    __android_log_print(ANDROID_LOG_ERROR, TAG, "%s: %s", caption ? caption : "", text ? text : "");
}
