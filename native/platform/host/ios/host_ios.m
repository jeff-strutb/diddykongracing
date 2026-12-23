/* host_ios.m: the iOS and iPadOS host: the app and its scene, a view that shows the pictures,
 * touch, a keyboard when there is one, and Core Audio out. The game controllers are
 * host/apple's; time, threads and files host/posix's.
 *
 * UIKit keeps the process's main thread. The game's main (os/main.c, which the build calls
 * dkr_main) has a thread of its own, started when the scene is first on the screen: it is the host's
 * thread to the rest of the platform, and takes what UIKit reports from a queue (host_poll_event).
 *
 * Pictures are drawn by the Metal renderer into the view's CAMetalLayer, a pixel of it for each of the
 * screen's. The view has whatever shape the system gives the app: a phone held either way, a tablet's
 * window of any size.
 *
 * When the app is not in front the game stands still (HOST_EV_FOCUS). When it leaves the screen the
 * display's thread gets no window any more (host_window_take), and the system is held up until that
 * thread has seen it: iOS takes no work for the GPU from an app in the background. */
#import <UIKit/UIKit.h>
#import <AVFoundation/AVFoundation.h>
#import <AudioToolbox/AudioToolbox.h>
#import <Metal/Metal.h>
#import <QuartzCore/QuartzCore.h>

#include <pthread.h>
#include <stdatomic.h>

#include "host.h"
#include "pads_gc.h"

#define APP_NAME "Diddy Kong Racing"

int dkr_main(int argc, char **argv);    /* os/main.c */

static int s_argc;
static char **s_argv;

/* ---- the event queue UIKit fills and host_poll_event drains ----------------------- */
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
        struct timespec t = { wait_ms / 1000, (long)(wait_ms % 1000) * 1000000L };
        pthread_cond_timedwait_relative_np(&s_qcome, &s_qlock, &t);
    }
    got = s_qh != s_qt;
    if (got) {
        *ev = s_q[s_qh];
        s_qh = (s_qh + 1) % QMAX;
    }
    pthread_mutex_unlock(&s_qlock);
    return got;
}

/* ---- a keyboard: HID usage -> Win32 virtual key ------------------------------------- */
static int hid_vk(long u)
{
    static const struct { uint8_t hid, vk; } k[] = {
        { 0x28, 0x0D }, { 0x58, 0x0D }, { 0x29, 0x1B }, { 0x2A, 0x08 }, { 0x2B, 0x09 }, { 0x2C, 0x20 },
        { 0x4F, 0x27 }, { 0x50, 0x25 }, { 0x51, 0x28 }, { 0x52, 0x26 },
        { 0xE1, 0x10 }, { 0xE5, 0x10 }, { 0xE0, 0x11 }, { 0xE4, 0x11 }, { 0xE2, 0x12 }, { 0xE6, 0x12 },
        { 0x35, 0xC0 }, { 0x2D, 0xBD }, { 0x2E, 0xBB }, { 0x2F, 0xDB }, { 0x30, 0xDD }, { 0x31, 0xDC },
        { 0x33, 0xBA }, { 0x34, 0xDE }, { 0x36, 0xBC }, { 0x37, 0xBE }, { 0x38, 0xBF },
        { 0x4A, 0x24 }, { 0x4B, 0x21 }, { 0x4D, 0x23 }, { 0x4E, 0x22 }, { 0x49, 0x2D }, { 0x4C, 0x2E },
        { 0x54, 0x6F }, { 0x55, 0x6A }, { 0x56, 0x6D }, { 0x57, 0x6B }, { 0x62, 0x60 }, { 0x63, 0x6E },
    };
    size_t i;
    if (u >= 0x04 && u <= 0x1D)
        return 'A' + (int)(u - 0x04);
    if (u >= 0x1E && u <= 0x26)
        return '1' + (int)(u - 0x1E);
    if (u == 0x27)
        return '0';
    if (u >= 0x3A && u <= 0x45)
        return 0x70 + (int)(u - 0x3A);
    if (u >= 0x59 && u <= 0x61)                 /* the number pad's 1 to 9 */
        return 0x61 + (int)(u - 0x59);
    for (i = 0; i < sizeof k / sizeof k[0]; i++)
        if (k[i].hid == u)
            return k[i].vk;
    return 0;
}

static uint8_t s_down[256];             /* by HID usage: held (the main thread's) */

static void kb_event(long u, int down)
{
    int vk;
    if (u < 0 || u >= 256 || s_down[u] == down)
        return;
    s_down[u] = (uint8_t)down;
    if ((vk = hid_vk(u)) != 0)
        qkey(HOST_EV_KEY, vk, down);
}

/* ---- the view: the picture, and the fingers on it --------------------------------------- */
static CAMetalLayer *s_layer;
static _Atomic uint64_t s_pixels;       /* its size: width << 32 | height */
static _Atomic float s_scale = 1;       /* pixels to a point */
static _Atomic int s_inset[4];          /* what a corner or the camera takes: left, top, right, bottom, pixels */
static _Atomic int s_shown;

@interface DkrView : UIView
@end

@implementation DkrView {
    NSMutableDictionary<NSValue *, NSNumber *> *_ids;   /* finger -> its id */
}
+ (Class)layerClass { return [CAMetalLayer class]; }

- (void)measure
{
    CGFloat sc = self.window.windowScene.screen.nativeScale ?: 1;
    CGSize b = self.bounds.size;
    UIEdgeInsets s = self.safeAreaInsets;
    b.width = floor(b.width * sc + 0.5);
    b.height = floor(b.height * sc + 0.5);
    self.contentScaleFactor = sc;
    if (b.width >= 1 && b.height >= 1 && !CGSizeEqualToSize(s_layer.drawableSize, b))
        s_layer.drawableSize = b;
    atomic_store(&s_scale, (float)sc);
    atomic_store(&s_inset[0], (int)(s.left * sc));
    atomic_store(&s_inset[1], (int)(s.top * sc));
    atomic_store(&s_inset[2], (int)(s.right * sc));
    atomic_store(&s_inset[3], (int)(s.bottom * sc));
    atomic_store(&s_pixels, (uint64_t)b.width << 32 | (uint32_t)b.height);
}
- (void)layoutSubviews
{
    [super layoutSubviews];
    [self measure];
}
- (void)safeAreaInsetsDidChange
{
    [super safeAreaInsetsDidChange];
    [self measure];
}

- (int)idOf:(UITouch *)t
{
    NSValue *key = [NSValue valueWithNonretainedObject:t];
    NSNumber *had = _ids[key];
    int i = 0;
    if (!_ids)
        _ids = [NSMutableDictionary new];
    if (had)
        return had.intValue;
    while ([_ids.allValues containsObject:@(i)])
        i++;
    _ids[key] = @(i);
    return i;
}
- (void)send:(NSSet<UITouch *> *)touches phase:(int)phase
{
    CGFloat sc = self.contentScaleFactor;
    for (UITouch *t in touches) {
        CGPoint p = [t locationInView:self];
        host_event e;
        memset(&e, 0, sizeof e);
        e.type = HOST_EV_TOUCH;
        e.id = [self idOf:t];
        e.phase = phase;
        e.x = (float)(p.x * sc);
        e.y = (float)(p.y * sc);
        qpush(&e);
        if (phase == HOST_TOUCH_UP)
            [_ids removeObjectForKey:[NSValue valueWithNonretainedObject:t]];
    }
}
- (void)touchesBegan:(NSSet<UITouch *> *)t withEvent:(UIEvent *)ev { (void)ev; [self send:t phase:HOST_TOUCH_DOWN]; }
- (void)touchesMoved:(NSSet<UITouch *> *)t withEvent:(UIEvent *)ev { (void)ev; [self send:t phase:HOST_TOUCH_MOVE]; }
- (void)touchesEnded:(NSSet<UITouch *> *)t withEvent:(UIEvent *)ev { (void)ev; [self send:t phase:HOST_TOUCH_UP]; }
- (void)touchesCancelled:(NSSet<UITouch *> *)t withEvent:(UIEvent *)ev { (void)ev; [self send:t phase:HOST_TOUCH_UP]; }
@end

static DkrView *s_view;

/* ---- the system's keyboard ------------------------------------------------------------------ */
/* A view nobody sees that takes text: while it is the first responder the keyboard is up */
@interface DkrTextView : UIView <UIKeyInput>
@property (nonatomic) UITextAutocapitalizationType autocapitalizationType;
@property (nonatomic) UITextAutocorrectionType autocorrectionType;
@property (nonatomic) UITextSpellCheckingType spellCheckingType;
@property (nonatomic) UIKeyboardType keyboardType;
@property (nonatomic) UIKeyboardAppearance keyboardAppearance;
@property (nonatomic) UIReturnKeyType returnKeyType;
@end

static DkrTextView *s_text;
static int s_text_on;                   /* (the main thread's) */

@implementation DkrTextView
- (BOOL)canBecomeFirstResponder { return YES; }
- (BOOL)hasText { return YES; }
- (void)insertText:(NSString *)text
{
    NSUInteger i;
    for (i = 0; i < text.length; i++) {
        unichar c = [text characterAtIndex:i];
        if (c == '\n' || c == '\r')
            qkey(HOST_EV_TEXT, '\r', 1);
        else if (c >= ' ' && c < 127)
            qkey(HOST_EV_TEXT, c, 1);
    }
}
- (void)deleteBackward { qkey(HOST_EV_TEXT, '\b', 1); }
- (BOOL)resignFirstResponder
{
    BOOL r = [super resignFirstResponder];
    if (r && s_text_on) {               /* the player has put it away */
        s_text_on = 0;
        qkey(HOST_EV_TEXT, 0, 1);
        dispatch_async(dispatch_get_main_queue(), ^{
            if (!s_text_on)
                [s_view.window.rootViewController becomeFirstResponder];
        });
    }
    return r;
}
@end

void host_text(int on)
{
    dispatch_async(dispatch_get_main_queue(), ^{
        if (on && !s_text) {
            s_text = [[DkrTextView alloc] initWithFrame:CGRectMake(0, 0, 1, 1)];
            s_text.userInteractionEnabled = NO;
            s_text.autocapitalizationType = UITextAutocapitalizationTypeAllCharacters;
            s_text.autocorrectionType = UITextAutocorrectionTypeNo;
            s_text.spellCheckingType = UITextSpellCheckingTypeNo;
            s_text.keyboardType = UIKeyboardTypeASCIICapable;
            s_text.keyboardAppearance = UIKeyboardAppearanceDark;
            s_text.returnKeyType = UIReturnKeyDone;
            [s_view addSubview:s_text];
        }
        if (on) {
            s_text_on = [s_text becomeFirstResponder];
        } else if (s_text_on) {
            s_text_on = 0;
            [s_text resignFirstResponder];
            [s_view.window.rootViewController becomeFirstResponder];
        }
    });
}

@interface DkrViewController : UIViewController
@end

@implementation DkrViewController {
    CADisplayLink *_link;
}
- (void)loadView
{
    s_view = [[DkrView alloc] initWithFrame:CGRectZero];
    s_view.backgroundColor = [UIColor blackColor];
    s_view.multipleTouchEnabled = YES;
    s_layer = (CAMetalLayer *)s_view.layer;
    s_layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
    s_layer.opaque = YES;
    self.view = s_view;
}
- (BOOL)prefersStatusBarHidden { return YES; }
- (BOOL)prefersHomeIndicatorAutoHidden { return YES; }
/* a finger at an edge is the game's first: the system's gesture takes a second one */
- (UIRectEdge)preferredScreenEdgesDeferringSystemGestures { return UIRectEdgeAll; }
- (BOOL)canBecomeFirstResponder { return YES; }

/* The pictures are the display's thread's. This only asks the system for the display's full rate, which
 * it else keeps down where the rate can change (120 Hz) */
- (void)tick:(CADisplayLink *)link { (void)link; }
- (void)viewDidAppear:(BOOL)animated
{
    [super viewDidAppear:animated];
    [self becomeFirstResponder];
    if (!_link) {
        float hz = (float)s_view.window.windowScene.screen.maximumFramesPerSecond;
        _link = [CADisplayLink displayLinkWithTarget:self selector:@selector(tick:)];
        if (hz > 60)
            _link.preferredFrameRateRange = CAFrameRateRangeMake(60, hz, hz);
        [_link addToRunLoop:[NSRunLoop mainRunLoop] forMode:NSRunLoopCommonModes];
    }
}

- (int)keys:(NSSet<UIPress *> *)presses down:(int)down
{
    int any = 0;
    if (down && s_text_on)              /* they are text now */
        return 0;
    for (UIPress *p in presses)
        if (p.key) {
            kb_event((long)p.key.keyCode, down);
            any = 1;
        }
    return any;
}
- (void)pressesBegan:(NSSet<UIPress *> *)presses withEvent:(UIPressesEvent *)ev
{
    if (![self keys:presses down:1])
        [super pressesBegan:presses withEvent:ev];
}
- (void)pressesEnded:(NSSet<UIPress *> *)presses withEvent:(UIPressesEvent *)ev
{
    if (![self keys:presses down:0])
        [super pressesEnded:presses withEvent:ev];
}
- (void)pressesCancelled:(NSSet<UIPress *> *)presses withEvent:(UIPressesEvent *)ev
{
    if (![self keys:presses down:0])
        [super pressesCancelled:presses withEvent:ev];
}
@end

/* ---- on the screen and off it ----------------------------------------------------------- */
static pthread_mutex_t s_wlock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t s_wcond = PTHREAD_COND_INITIALIZER;
static int s_away;                      /* the app is in the background: no window for anyone */
static int s_got, s_seen;               /* the display's thread has the window; it has seen there is none */

void *host_window_take(void)
{
    void *l;
    pthread_mutex_lock(&s_wlock);
    l = s_away ? NULL : (__bridge void *)s_layer;
    s_got = l != NULL;
    pthread_mutex_unlock(&s_wlock);
    return l;
}

void host_window_give(void)
{
    pthread_mutex_lock(&s_wlock);
    s_seen = !s_got;
    s_got = 0;
    pthread_cond_broadcast(&s_wcond);
    pthread_mutex_unlock(&s_wlock);
}

/* (main thread) out, and not back before the display's thread has let go: it looks 20 times a second or
 * more. One that has ended, or hangs, is not waited for long */
static void window_away(void)
{
    struct timespec half = { 0, 500000000L };
    atomic_store(&s_shown, 0);
    pthread_mutex_lock(&s_wlock);
    s_away = 1;
    s_seen = 0;
    while (!s_seen)
        if (pthread_cond_timedwait_relative_np(&s_wcond, &s_wlock, &half))
            break;
    pthread_mutex_unlock(&s_wlock);
}

static void window_back(void)
{
    pthread_mutex_lock(&s_wlock);
    s_away = 0;
    pthread_mutex_unlock(&s_wlock);
    atomic_store(&s_shown, 1);
}

static void *game_main(void *arg)
{
    (void)arg;
    dkr_main(s_argc, s_argv);           /* (it returns only when there is no game to run) */
    return NULL;
}

static void audio_again(void);

@interface DkrSceneDelegate : UIResponder <UIWindowSceneDelegate>
@property (strong, nonatomic) UIWindow *window;
@end

@implementation DkrSceneDelegate
- (void)scene:(UIScene *)scene willConnectToSession:(UISceneSession *)session options:(UISceneConnectionOptions *)opt
{
    (void)session;
    (void)opt;
    self.window = [[UIWindow alloc] initWithWindowScene:(UIWindowScene *)scene];
    self.window.backgroundColor = [UIColor blackColor];
    self.window.rootViewController = [DkrViewController new];
    [self.window makeKeyAndVisible];
}
- (void)sceneWillEnterForeground:(UIScene *)scene
{
    (void)scene;
    window_back();
}
- (void)sceneDidBecomeActive:(UIScene *)scene
{
    static int started;
    (void)scene;
    [UIApplication sharedApplication].idleTimerDisabled = YES;  /* (a controller is no touch: the screen stays on) */
    qkey(HOST_EV_FOCUS, 0, 1);
    audio_again();
    if (!started) {
        pthread_attr_t a;
        pthread_t t;
        started = 1;
        [self.window layoutIfNeeded];
        pthread_attr_init(&a);
        pthread_attr_setstacksize(&a, 8u << 20);
        pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
        pthread_create(&t, &a, game_main, NULL);
        pthread_attr_destroy(&a);
    }
}
- (void)sceneWillResignActive:(UIScene *)scene
{
    int i;
    (void)scene;
    for (i = 0; i < 256; i++)           /* keys held now go up elsewhere */
        kb_event(i, 0);
    qkey(HOST_EV_FOCUS, 0, 0);
}
- (void)sceneDidEnterBackground:(UIScene *)scene
{
    (void)scene;
    window_away();
}
@end

@interface DkrAppDelegate : UIResponder <UIApplicationDelegate>
@end

@implementation DkrAppDelegate
- (UISceneConfiguration *)application:(UIApplication *)app
    configurationForConnectingSceneSession:(UISceneSession *)session
                                   options:(UISceneConnectionOptions *)opt
{
    UISceneConfiguration *c = [[UISceneConfiguration alloc] initWithName:@"Default" sessionRole:session.role];
    (void)app;
    (void)opt;
    c.delegateClass = [DkrSceneDelegate class];
    return c;
}
@end

int main(int argc, char **argv)
{
    s_argc = argc;
    s_argv = argv;
    @autoreleasepool {
        return UIApplicationMain(argc, argv, nil, NSStringFromClass([DkrAppDelegate class]));
    }
}

/* ---- the process -------------------------------------------------------------------------- */
void host_init(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    pads_open();
}

void host_shutdown(void)
{
    host_audio_close();
    pads_close();
}

int host_can_quit(void) { return 0; }

const char *host_save_dir(void)
{
    static char dir[1024];
    const char *e = getenv("DKR_SAVEDIR");
    if (!dir[0]) {
        @autoreleasepool {
            NSString *base = [NSSearchPathForDirectoriesInDomains(NSApplicationSupportDirectory,
                                                                 NSUserDomainMask, YES) firstObject];
            if (e)
                snprintf(dir, sizeof dir, "%s", e);
            else
                snprintf(dir, sizeof dir, "%s/%s", base ? [base fileSystemRepresentation] : ".", APP_NAME);
            /* (a new app has no Application Support yet) */
            [[NSFileManager defaultManager] createDirectoryAtPath:[NSString stringWithUTF8String:dir]
                                      withIntermediateDirectories:YES attributes:nil error:NULL];
        }
    }
    return dir;
}

const char *host_resource_dir(void)
{
    static char res[1024];
    const char *e = getenv("DKR_RESDIR");
    if (e)
        return e;
    if (!res[0]) {
        @autoreleasepool {
            NSString *r = [[NSBundle mainBundle] resourcePath];
            snprintf(res, sizeof res, "%s", r ? [r fileSystemRepresentation] : ".");
        }
    }
    return res;
}

/* ---- the window, as the game's threads ask for it ------------------------------------------- */
/* (the scene has made it, of the size the system gives) */
static _Atomic int s_open;              /* the game asked for the window: a run without one has none */

/* (the game has the whole screen here, and there is no mouse) */
int host_full_screen(void) { return -1; }
void host_set_full_screen(int on) { (void)on; }
void host_cursor(int on) { (void)on; }

int host_window_open(int width, int height, const char *title)
{
    (void)width;
    (void)height;
    (void)title;
    s_open = s_layer != nil;
    return s_open;
}

void host_window_close(void) {}
void *host_window_handle(void) { return s_open ? (__bridge void *)s_layer : NULL; }
int host_window_shown(void) { return atomic_load(&s_shown); }

void host_window_pixels(int *w, int *h)
{
    uint64_t px = s_open ? atomic_load(&s_pixels) : 0;
    *w = (int)(px >> 32);
    *h = (int)(uint32_t)px;
}

int host_touch(float *scale, int inset[4])
{
    int i;
    *scale = atomic_load(&s_scale);
    for (i = 0; i < 4; i++)
        inset[i] = atomic_load(&s_inset[i]);
    return 1;
}

void host_message_box(const char *text, const char *caption)
{
    NSString *t = [NSString stringWithUTF8String:text ? text : ""];
    NSString *c = [NSString stringWithUTF8String:caption ? caption : APP_NAME];
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    fprintf(stderr, "%s: %s\n", c.UTF8String, t.UTF8String);
    if ([NSThread isMainThread])
        return;
    dispatch_async(dispatch_get_main_queue(), ^{
        UIAlertController *a = [UIAlertController alertControllerWithTitle:c message:t
                                                            preferredStyle:UIAlertControllerStyleAlert];
        [a addAction:[UIAlertAction actionWithTitle:@"OK" style:UIAlertActionStyleDefault
                                            handler:^(UIAlertAction *x) { (void)x; dispatch_semaphore_signal(done); }]];
        [s_view.window.rootViewController presentViewController:a animated:YES completion:nil];
    });
    dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
}

/* ---- sound out: an output unit pulling the platform's mixer ----------------------------------- */
static AudioComponentInstance s_unit;
static host_audio_fn s_afn;             /* NULL: no sound is wanted */
static void *s_auser;
static int s_arate;
static NSObject *s_alock;               /* the game's thread opens, the main thread starts again */

static OSStatus render(void *ref, AudioUnitRenderActionFlags *flags, const AudioTimeStamp *ts,
                       UInt32 bus, UInt32 frames, AudioBufferList *io)
{
    (void)ref; (void)flags; (void)ts; (void)bus;
    s_afn((float *)io->mBuffers[0].mData, (int)frames, s_auser);
    return noErr;
}

static int audio_ok(OSStatus r, const char *what)
{
    if (r != noErr)
        fprintf(stderr, "host: audio: %s: %d\n", what, (int)r);
    return r == noErr;
}

static void audio_drop(void)
{
    if (s_unit) {
        AudioOutputUnitStop(s_unit);
        AudioUnitUninitialize(s_unit);
        AudioComponentInstanceDispose(s_unit);
        s_unit = NULL;
    }
}

/* The session: a game is heard with the phone's silent switch on too, as a film is (the volume buttons are
 * what turns it down), and the player's own music goes on beside it */
static void audio_session(void)
{
    AVAudioSession *as = [AVAudioSession sharedInstance];
    NSError *e = nil;
    if (![as setCategory:AVAudioSessionCategoryPlayback mode:AVAudioSessionModeDefault
                 options:AVAudioSessionCategoryOptionMixWithOthers error:&e])
        fprintf(stderr, "host: audio: category: %s\n", e.localizedDescription.UTF8String);
    [as setPreferredSampleRate:s_arate error:NULL];
    [as setPreferredIOBufferDuration:512.0 / s_arate error:NULL];
    if (![as setActive:YES error:&e])
        fprintf(stderr, "host: audio: session: %s\n", e.localizedDescription.UTF8String);
}

static int audio_make(void)
{
    AudioComponentDescription desc = { kAudioUnitType_Output, kAudioUnitSubType_RemoteIO,
                                       kAudioUnitManufacturer_Apple, 0, 0 };
    AudioStreamBasicDescription fmt;
    AURenderCallbackStruct cb = { render, NULL };
    AudioComponent comp = AudioComponentFindNext(NULL, &desc);
    if (!comp || !audio_ok(AudioComponentInstanceNew(comp, &s_unit), "unit"))
        return 0;
    memset(&fmt, 0, sizeof fmt);
    fmt.mSampleRate = s_arate;
    fmt.mFormatID = kAudioFormatLinearPCM;
    fmt.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
    fmt.mFramesPerPacket = 1;
    fmt.mChannelsPerFrame = 2;
    fmt.mBitsPerChannel = 32;
    fmt.mBytesPerFrame = 8;
    fmt.mBytesPerPacket = 8;
    if (audio_ok(AudioUnitSetProperty(s_unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &fmt, sizeof fmt), "format") &&
        audio_ok(AudioUnitSetProperty(s_unit, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &cb, sizeof cb), "callback") &&
        audio_ok(AudioUnitInitialize(s_unit), "initialize"))
        return 1;
    audio_drop();
    return 0;
}

/* Starts the sound, or starts it again: when it opens, when the app is in front again, when an interruption has
 * ended. What could not be had one time is asked for again the next */
static void audio_again(void)
{
    if (!s_alock)
        return;
    @autoreleasepool {
        @synchronized (s_alock) {
            if (s_afn) {
                audio_session();
                if (s_unit || audio_make())
                    audio_ok(AudioOutputUnitStart(s_unit), "start");
            }
        }
    }
}

int host_audio_open(int rate, host_audio_fn fn, void *user)
{
    NSNotificationCenter *nc = [NSNotificationCenter defaultCenter];
    if (s_alock)
        return 1;
    s_afn = fn;
    s_auser = user;
    s_arate = rate;
    s_alock = [NSObject new];
    audio_again();
    /* a call or an alarm stops the unit, and when it ends the app may have been in front all along */
    [nc addObserverForName:AVAudioSessionInterruptionNotification object:nil queue:[NSOperationQueue mainQueue]
                usingBlock:^(NSNotification *n) {
                    if ([n.userInfo[AVAudioSessionInterruptionTypeKey] unsignedIntegerValue] == AVAudioSessionInterruptionTypeEnded)
                        audio_again();
                }];
    /* the system's sound server was started anew: nothing made before is any good */
    [nc addObserverForName:AVAudioSessionMediaServicesWereResetNotification object:nil queue:[NSOperationQueue mainQueue]
                usingBlock:^(NSNotification *n) {
                    (void)n;
                    @synchronized (s_alock) {
                        audio_drop();
                    }
                    audio_again();
                }];
    return 1;                           /* (what fails now may work when the app is next in front) */
}

void host_audio_close(void)
{
    if (!s_alock)
        return;
    @synchronized (s_alock) {
        audio_drop();
        s_afn = NULL;
    }
}
