/* host_macos.m: the macOS host: a Cocoa window that shows the frames, the keyboard and
 * the game controllers, and Core Audio out.
 *
 * The game has a thread of its own and the main thread keeps the window, so this host
 * never runs [NSApp run]: each host_poll_event drains Cocoa's queue itself. Frames are
 * drawn by the Metal renderer, on the display's thread, into the window's CAMetalLayer
 * (host_window_handle), at the window's own pixels whatever its shape. The main thread
 * notes the window's size as it changes, so it is drawn while it is being resized.
 *
 * Quitting, from the menu, the Dock or by closing the window, is an event
 * (HOST_EV_CLOSE): the run comes to its end before the program does. The app's icon is
 * the bundle's (package_app.sh). */
#import <Cocoa/Cocoa.h>
#import <QuartzCore/QuartzCore.h>
#import <Metal/Metal.h>
#import <AudioToolbox/AudioToolbox.h>
#import <CoreHaptics/CoreHaptics.h>
#import <GameController/GameController.h>

#include <stdatomic.h>

#include "host.h"

#define APP_NAME "Diddy Kong Racing"

/* what is kept beyond a call is retained by hand unless the compiler does it (ARC) */
#if __has_feature(objc_arc)
#define KEEP(o) (o)
#define DROP(o) ((void)(o))
#else
#define KEEP(o) [(o) retain]
#define DROP(o) [(o) release]
#endif

/* ---- the event queue the host fills and host_poll_event drains ------------------- */
/* (the main thread's alone) */
#define QMAX 256
static host_event s_q[QMAX];
static int s_qh, s_qt;
static uint8_t s_down[128];          /* by mac key code: held, for modifier changes */

static void qpush(int type, int vk, int down)
{
    int n = (s_qt + 1) % QMAX;
    if (n != s_qh) {
        s_q[s_qt].type = type;
        s_q[s_qt].vk = vk;
        s_q[s_qt].down = down;
        s_qt = n;
    }
}

/* ---- process -------------------------------------------------------------------- */
static host_mutex *s_pads_lock;
static void pads_close(void);

@interface DkrAppDelegate : NSObject <NSApplicationDelegate>
@end
@implementation DkrAppDelegate
/* Quit: the run is to end, and the program ends with it. Only when the user logs out or
 * the machine is shut down is it left at once, or it would hold that up (what was saved
 * is on the disk already) */
- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)app
{
    NSAppleEventDescriptor *ev = [[NSAppleEventManager sharedAppleEventManager] currentAppleEvent];
    (void)app;
    if (ev && [ev eventID] == kAEQuitApplication && [ev attributeDescriptorForKeyword:kAEQuitReason])
        return NSTerminateNow;
    qpush(HOST_EV_CLOSE, 0, 0);
    return NSTerminateCancel;
}
@end
static DkrAppDelegate *s_app_delegate;

static NSMenu *menu_add(NSMenu *bar, NSString *title)
{
    NSMenu *m = [[NSMenu alloc] initWithTitle:title];
    NSMenuItem *item = [NSMenuItem new];
    [item setSubmenu:m];
    [bar addItem:item];
    return m;
}

void host_init(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    s_pads_lock = host_mutex_new();
    @autoreleasepool {
        NSMenu *bar = [NSMenu new], *m;
        NSMenuItem *item;
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        s_app_delegate = [DkrAppDelegate new];
        [NSApp setDelegate:s_app_delegate];
        m = menu_add(bar, @APP_NAME);
        [m addItemWithTitle:@"About " APP_NAME action:@selector(orderFrontStandardAboutPanel:) keyEquivalent:@""];
        [m addItem:[NSMenuItem separatorItem]];
        [m addItemWithTitle:@"Hide " APP_NAME action:@selector(hide:) keyEquivalent:@"h"];
        item = [m addItemWithTitle:@"Hide Others" action:@selector(hideOtherApplications:) keyEquivalent:@"h"];
        [item setKeyEquivalentModifierMask:NSEventModifierFlagOption | NSEventModifierFlagCommand];
        [m addItem:[NSMenuItem separatorItem]];
        [m addItemWithTitle:@"Quit " APP_NAME action:@selector(terminate:) keyEquivalent:@"q"];
        m = menu_add(bar, @"View");
        item = [m addItemWithTitle:@"Enter Full Screen" action:@selector(toggleFullScreen:) keyEquivalent:@"f"];
        [item setKeyEquivalentModifierMask:NSEventModifierFlagControl | NSEventModifierFlagCommand];
        m = menu_add(bar, @"Window");
        [m addItemWithTitle:@"Minimize" action:@selector(performMiniaturize:) keyEquivalent:@"m"];
        [m addItemWithTitle:@"Close" action:@selector(performClose:) keyEquivalent:@"w"];
        [NSApp setMainMenu:bar];
        [NSApp setWindowsMenu:m];
        [NSApp finishLaunching];
    }
}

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
            if (!e && base)
                host_mkdir([base fileSystemRepresentation]);
        }
        host_mkdir(dir);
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

void host_shutdown(void)
{
    host_audio_close();
    pads_close();
    host_window_close();
}

/* ---- keys: mac key code -> Win32 virtual key --------------------------------------- */
static const struct { uint16_t mac; uint8_t vk; } k_keys[] = {
    { 0x35, 0x1B }, { 0x24, 0x0D }, { 0x4C, 0x0D }, { 0x31, 0x20 },
    { 0x30, 0x09 }, { 0x33, 0x08 },
    { 0x7B, 0x25 }, { 0x7C, 0x27 }, { 0x7E, 0x26 }, { 0x7D, 0x28 },
    { 0x38, 0x10 }, { 0x3C, 0x10 }, { 0x3B, 0x11 }, { 0x3E, 0x11 },
    { 0x3A, 0x12 }, { 0x3D, 0x12 },
    { 0x00, 'A' }, { 0x0B, 'B' }, { 0x08, 'C' }, { 0x02, 'D' },
    { 0x0E, 'E' }, { 0x03, 'F' }, { 0x05, 'G' }, { 0x04, 'H' },
    { 0x22, 'I' }, { 0x26, 'J' }, { 0x28, 'K' }, { 0x25, 'L' },
    { 0x2E, 'M' }, { 0x2D, 'N' }, { 0x1F, 'O' }, { 0x23, 'P' },
    { 0x0C, 'Q' }, { 0x0F, 'R' }, { 0x01, 'S' }, { 0x11, 'T' },
    { 0x20, 'U' }, { 0x09, 'V' }, { 0x0D, 'W' }, { 0x07, 'X' },
    { 0x10, 'Y' }, { 0x06, 'Z' },
    { 0x12, '1' }, { 0x13, '2' }, { 0x14, '3' }, { 0x15, '4' },
    { 0x17, '5' }, { 0x16, '6' }, { 0x1A, '7' }, { 0x1C, '8' },
    { 0x19, '9' }, { 0x1D, '0' },
    { 0x7A, 0x70 }, { 0x78, 0x71 }, { 0x63, 0x72 }, { 0x76, 0x73 },
    { 0x60, 0x74 }, { 0x61, 0x75 }, { 0x62, 0x76 }, { 0x64, 0x77 },
    { 0x65, 0x78 }, { 0x6D, 0x79 }, { 0x67, 0x7A }, { 0x6F, 0x7B },
    { 0x32, 0xC0 }, { 0x1B, 0xBD }, { 0x18, 0xBB }, { 0x21, 0xDB },
    { 0x1E, 0xDD }, { 0x2A, 0xDC }, { 0x29, 0xBA }, { 0x27, 0xDE },
    { 0x2B, 0xBC }, { 0x2F, 0xBE }, { 0x2C, 0xBF },
    { 0x73, 0x24 }, { 0x74, 0x21 }, { 0x77, 0x23 }, { 0x79, 0x22 },
    { 0x72, 0x2D }, { 0x75, 0x2E },
    { 0x52, 0x60 }, { 0x53, 0x61 }, { 0x54, 0x62 }, { 0x55, 0x63 },
    { 0x56, 0x64 }, { 0x57, 0x65 }, { 0x58, 0x66 }, { 0x59, 0x67 },
    { 0x5B, 0x68 }, { 0x5C, 0x69 }, { 0x41, 0x6E }, { 0x43, 0x6A },
    { 0x45, 0x6B }, { 0x4E, 0x6D }, { 0x4B, 0x6F },
};

static void key_event(uint16_t mac, int down)
{
    size_t i;
    if (mac >= 128 || s_down[mac] == down)
        return;                   /* (auto-repeat, and a modifier told of twice) */
    s_down[mac] = (uint8_t)down;
    for (i = 0; i < sizeof k_keys / sizeof k_keys[0]; i++)
        if (k_keys[i].mac == mac) {
            qpush(HOST_EV_KEY, k_keys[i].vk, down);
            return;
        }
}

/* ---- the window ----------------------------------------------------------------- */
@interface DkrView : NSView
@end

@interface DkrWindowDelegate : NSObject <NSWindowDelegate>
@end

static NSWindow *s_win;
static DkrView *s_view;
static DkrWindowDelegate *s_delegate;
static CAMetalLayer *s_layer;
static _Atomic uint64_t s_pixels;   /* the drawing area: width << 32 | height */
static _Atomic int s_shown;         /* some of the window can be seen */

static void window_measure(void);

@implementation DkrView
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)wantsUpdateLayer { return YES; }
- (CALayer *)makeBackingLayer { return s_layer; }
- (void)setFrameSize:(NSSize)size
{
    [super setFrameSize:size];
    window_measure();
}
- (void)viewDidChangeBackingProperties      /* another screen, of another density */
{
    [super viewDidChangeBackingProperties];
    window_measure();
}
/* the game has no use for the pointer: it is hidden over the view */
- (void)resetCursorRects
{
    static NSCursor *blank;
    if (!blank) {
        NSImage *img = [[NSImage alloc] initWithSize:NSMakeSize(1, 1)];
        blank = [[NSCursor alloc] initWithImage:img hotSpot:NSZeroPoint];
    }
    [self addCursorRect:[self bounds] cursor:blank];
}
- (void)keyDown:(NSEvent *)ev
{
    if (!([ev modifierFlags] & NSEventModifierFlagCommand))      /* (those are the menu's) */
        key_event([ev keyCode], 1);
}
- (void)keyUp:(NSEvent *)ev { key_event([ev keyCode], 0); }
- (void)flagsChanged:(NSEvent *)ev
{
    /* a modifier's own key code: down when its flag is now set */
    NSEventModifierFlags f = [ev modifierFlags];
    uint16_t k = [ev keyCode];
    int down = 0;
    switch (k) {
    case 0x38: case 0x3C: down = (f & NSEventModifierFlagShift) != 0; break;
    case 0x3B: case 0x3E: down = (f & NSEventModifierFlagControl) != 0; break;
    case 0x3A: case 0x3D: down = (f & NSEventModifierFlagOption) != 0; break;
    default: return;
    }
    key_event(k, down);
}
@end

@implementation DkrWindowDelegate
- (BOOL)windowShouldClose:(NSWindow *)w
{
    (void)w;
    qpush(HOST_EV_CLOSE, 0, 0);
    return NO;                /* host_shutdown closes it, when the run has ended */
}
- (void)windowDidChangeOcclusionState:(NSNotification *)n
{
    (void)n;
    atomic_store(&s_shown, ([s_win occlusionState] & NSWindowOcclusionStateVisible) != 0);
}
- (void)windowDidBecomeKey:(NSNotification *)n
{
    (void)n;
    qpush(HOST_EV_FOCUS, 0, 1);
}
- (void)windowDidResignKey:(NSNotification *)n
{
    (void)n;
    /* keys held when the focus leaves go up elsewhere */
    memset(s_down, 0, sizeof s_down);
    qpush(HOST_EV_FOCUS, 0, 0);
}
@end

static int env_is_1(const char *name)
{
    const char *e = getenv(name);
    return e && e[0] == '1';
}

/* the main thread's, whenever the size or the screen's density changes: the layer's drawables are
 * kept at the window's own pixels */
static void window_measure(void)
{
    CGFloat sc;
    NSSize b;
    if (!s_win || !s_view)
        return;
    sc = [s_win backingScaleFactor];
    b = [s_view bounds].size;
    b.width = floor(b.width * sc + 0.5);
    b.height = floor(b.height * sc + 0.5);
    [s_layer setContentsScale:sc];
    if (b.width >= 1 && b.height >= 1)
        [s_layer setDrawableSize:NSSizeToCGSize(b)];
    atomic_store(&s_pixels, (uint64_t)b.width << 32 | (uint32_t)b.height);
}

int host_window_open(int width, int height, const char *title)
{
    @autoreleasepool {
        NSRect r, room = [[NSScreen mainScreen] visibleFrame];
        if (s_win)
            return 1;
        /* no larger than the screen has room for below a title bar */
        if (room.size.width > 100 && width > room.size.width)
            width = (int)room.size.width;
        if (room.size.height > 100 && height > room.size.height - 40)
            height = (int)room.size.height - 40;
        r = NSMakeRect(0, 0, width, height);
        s_win = [[NSWindow alloc] initWithContentRect:r
                                            styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                                                      NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable
                                              backing:NSBackingStoreBuffered
                                                defer:NO];
        if (!s_win)
            return 0;
        [s_win setReleasedWhenClosed:NO];
        [s_win setTitle:[NSString stringWithUTF8String:title ? title : APP_NAME]];
        [s_win setContentMinSize:NSMakeSize(64, 64)];       /* (any shape: the picture fills it) */
        [s_win setCollectionBehavior:NSWindowCollectionBehaviorFullScreenPrimary];
        [s_win setBackgroundColor:[NSColor blackColor]];
        s_layer = KEEP([CAMetalLayer layer]);
        [s_layer setPixelFormat:MTLPixelFormatBGRA8Unorm];
        [s_layer setOpaque:YES];
        [s_layer setBackgroundColor:CGColorGetConstantColor(kCGColorBlack)];
        [s_layer setContentsGravity:kCAGravityResize];      /* (for the instant before a new size is drawn) */
        s_view = [[DkrView alloc] initWithFrame:r];
        [s_view setWantsLayer:YES];
        [s_view setLayerContentsRedrawPolicy:NSViewLayerContentsRedrawNever];
        [s_win setContentView:s_view];
        s_delegate = [DkrWindowDelegate new];
        [s_win setDelegate:s_delegate];
        [s_win center];
        window_measure();
        atomic_store(&s_shown, 1);
        if (env_is_1("DKR_NOACTIVATE")) {     /* a test run launched in the background stays there */
            [s_win orderBack:nil];
        } else {
            [s_win makeKeyAndOrderFront:nil];
            [NSApp activateIgnoringOtherApps:YES];
        }
        [s_win makeFirstResponder:s_view];
        if (env_is_1("DKR_FULLSCREEN"))
            [s_win toggleFullScreen:nil];
    }
    return 1;
}

void host_window_close(void)
{
    @autoreleasepool {
        if (s_win) {
            atomic_store(&s_shown, 0);
            atomic_store(&s_pixels, 0);
            [s_win setDelegate:nil];
            [s_win orderOut:nil];
            s_win = nil;
            s_view = nil;
        }
    }
}

void *host_window_handle(void) { return (__bridge void *)s_layer; }
int host_window_shown(void) { return atomic_load(&s_shown); }

/* any thread: the layer's drawables have this size too (window_measure) */
void host_window_pixels(int *w, int *h)
{
    uint64_t px = atomic_load(&s_pixels);
    *w = (int)(px >> 32);
    *h = (int)(uint32_t)px;
}

int host_poll_event(host_event *ev, uint32_t wait_ms)
{
    @autoreleasepool {
        NSDate *until = wait_ms == 0 ? [NSDate distantPast]
                      : wait_ms == 0xFFFFFFFFu ? [NSDate distantFuture]
                      : [NSDate dateWithTimeIntervalSinceNow:wait_ms / 1000.0];
        while (s_qh == s_qt) {
            NSEvent *e = [NSApp nextEventMatchingMask:NSEventMaskAny untilDate:until
                                               inMode:NSDefaultRunLoopMode dequeue:YES];
            if (!e)
                break;
            [NSApp sendEvent:e];
            [NSApp updateWindows];
            until = [NSDate distantPast];      /* the rest of what is queued, no more waiting */
        }
    }
    if (s_qh == s_qt)
        return 0;
    *ev = s_q[s_qh];
    s_qh = (s_qh + 1) % QMAX;
    return 1;
}

void host_message_box(const char *text, const char *caption)
{
    @autoreleasepool {
        NSAlert *a = [NSAlert new];
        [a setMessageText:[NSString stringWithUTF8String:caption ? caption : APP_NAME]];
        [a setInformativeText:[NSString stringWithUTF8String:text ? text : ""]];
        [NSApp activateIgnoringOtherApps:YES];
        [a runModal];
        DROP(a);
    }
}

/* ---- sound out: an output unit pulling the platform's mixer --------------------- */
static AudioComponentInstance s_unit;
static host_audio_fn s_afn;
static void *s_auser;

static OSStatus render(void *ref, AudioUnitRenderActionFlags *flags, const AudioTimeStamp *ts,
                       UInt32 bus, UInt32 frames, AudioBufferList *io)
{
    (void)ref; (void)flags; (void)ts; (void)bus;
    if (s_afn)
        s_afn((float *)io->mBuffers[0].mData, (int)frames, s_auser);
    else
        memset(io->mBuffers[0].mData, 0, io->mBuffers[0].mDataByteSize);
    return noErr;
}

int host_audio_open(int rate, host_audio_fn fn, void *user)
{
    AudioComponentDescription desc = { kAudioUnitType_Output, kAudioUnitSubType_DefaultOutput,
                                       kAudioUnitManufacturer_Apple, 0, 0 };
    AudioStreamBasicDescription fmt;
    AURenderCallbackStruct cb = { render, NULL };
    AudioComponent comp;
    if (s_unit)
        return 1;
    comp = AudioComponentFindNext(NULL, &desc);
    if (!comp || AudioComponentInstanceNew(comp, &s_unit) != noErr)
        return 0;
    memset(&fmt, 0, sizeof fmt);
    fmt.mSampleRate = rate;
    fmt.mFormatID = kAudioFormatLinearPCM;
    fmt.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
    fmt.mFramesPerPacket = 1;
    fmt.mChannelsPerFrame = 2;
    fmt.mBitsPerChannel = 32;
    fmt.mBytesPerFrame = 8;
    fmt.mBytesPerPacket = 8;
    s_afn = fn;
    s_auser = user;
    if (AudioUnitSetProperty(s_unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0,
                             &fmt, sizeof fmt) != noErr ||
        AudioUnitSetProperty(s_unit, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0,
                             &cb, sizeof cb) != noErr ||
        AudioUnitInitialize(s_unit) != noErr || AudioOutputUnitStart(s_unit) != noErr) {
        AudioComponentInstanceDispose(s_unit);
        s_unit = NULL;
        return 0;
    }
    return 1;
}

void host_audio_close(void)
{
    if (s_unit) {
        AudioOutputUnitStop(s_unit);
        AudioUnitUninitialize(s_unit);
        AudioComponentInstanceDispose(s_unit);
        s_unit = NULL;
    }
}

/* ---- game controllers ------------------------------------------------------------- */
/* Any controller macOS knows (Xbox, PlayStation, MFi, Switch Pro) through
 * GameController.framework, four at most, each in its place in s_pad until it is gone.
 * The list is looked at again at every read. */
typedef struct Pad {
    GCController *c;
    CHHapticEngine *engine;             /* the motor's, made when it first runs */
    id<CHHapticPatternPlayer> motor;    /* one event at full strength with no end */
    int runs;
} Pad;
static Pad s_pad[HOST_PADS];

static void motor_drop(Pad *p)
{
    if (p->motor && p->runs)
        [p->motor stopAtTime:CHHapticTimeImmediate error:nil];
    if (p->engine)
        [p->engine stopWithCompletionHandler:nil];
    DROP(p->motor);
    DROP(p->engine);
    p->motor = nil;
    p->engine = nil;
    p->runs = 0;
}

static void pad_drop(Pad *p)
{
    motor_drop(p);
    DROP(p->c);
    p->c = nil;
}

static void pads_close(void)
{
    int i;
    @autoreleasepool {
        host_mutex_lock(s_pads_lock);
        for (i = 0; i < HOST_PADS; i++)
            pad_drop(&s_pad[i]);
        host_mutex_unlock(s_pads_lock);
    }
}

/* under the lock: the places brought up to date with the controllers there are */
static void pads_look(void)
{
    NSArray<GCController *> *all = GCController.controllers;
    int i;
    for (i = 0; i < HOST_PADS; i++)
        if (s_pad[i].c && ![all containsObject:s_pad[i].c])
            pad_drop(&s_pad[i]);
    for (GCController *c in all) {
        if (!c.extendedGamepad)
            continue;
        for (i = 0; i < HOST_PADS && s_pad[i].c != c; i++)
            ;
        if (i < HOST_PADS)
            continue;
        for (i = 0; i < HOST_PADS && s_pad[i].c; i++)
            ;
        if (i == HOST_PADS)
            break;
        s_pad[i].c = KEEP(c);
        c.playerIndex = (GCControllerPlayerIndex)i;     /* its light */
    }
}

int host_pad_there(int i)
{
    int r;
    if (i < 0 || i >= HOST_PADS)
        return 0;
    @autoreleasepool {
        host_mutex_lock(s_pads_lock);
        pads_look();
        r = s_pad[i].c != nil;
        host_mutex_unlock(s_pads_lock);
    }
    return r;
}

int host_pad_read(int i, host_pad *o)
{
    memset(o, 0, sizeof *o);
    if (i < 0 || i >= HOST_PADS)
        return 0;
    @autoreleasepool {
        GCExtendedGamepad *g;
        unsigned b = 0;
        host_mutex_lock(s_pads_lock);
        pads_look();
        g = s_pad[i].c.extendedGamepad;
        host_mutex_unlock(s_pads_lock);
        if (!g)
            return 0;
        o->x = g.leftThumbstick.xAxis.value;
        o->y = -g.leftThumbstick.yAxis.value;
        o->rx = g.rightThumbstick.xAxis.value;
        o->ry = -g.rightThumbstick.yAxis.value;
        if (g.buttonA.pressed) b |= 1u << 0;
        if (g.buttonB.pressed) b |= 1u << 1;
        if (g.buttonX.pressed) b |= 1u << 2;
        if (g.buttonY.pressed) b |= 1u << 3;
        if (g.leftShoulder.pressed) b |= 1u << 4;
        if (g.rightShoulder.pressed) b |= 1u << 5;
        if (g.buttonOptions.pressed) b |= 1u << 6;
        if (g.buttonMenu.pressed) b |= 1u << 7;
        if (g.leftThumbstickButton.pressed) b |= 1u << 8;
        if (g.rightThumbstickButton.pressed) b |= 1u << 9;
        if (g.leftTrigger.value > 0.5f) b |= 1u << 10;
        if (g.rightTrigger.value > 0.5f) b |= 1u << 11;
        if (g.dpad.up.pressed) b |= 1u << 12;
        if (g.dpad.right.pressed) b |= 1u << 13;
        if (g.dpad.down.pressed) b |= 1u << 14;
        if (g.dpad.left.pressed) b |= 1u << 15;
        o->buttons = b;
        return 1;
    }
}

int host_pad_name(int i, char *buf, int n)
{
    int r = 0;
    if (i < 0 || i >= HOST_PADS || n <= 0)
        return 0;
    @autoreleasepool {
        host_mutex_lock(s_pads_lock);
        pads_look();
        if (s_pad[i].c) {
            const char *name = s_pad[i].c.vendorName.UTF8String;
            snprintf(buf, (size_t)n, "%s", name && *name ? name : "Controller");
            r = 1;
        }
        host_mutex_unlock(s_pads_lock);
    }
    return r;
}

/* under the lock: the pad's motor made ready to run */
static int motor_make(Pad *p)
{
    NSError *err = nil;
    CHHapticEventParameter *strength, *heavy;
    CHHapticEvent *ev;
    CHHapticPattern *pat;
    if (p->motor)
        return 1;
    p->engine = KEEP([p->c.haptics createEngineWithLocality:GCHapticsLocalityDefault]);
    if (!p->engine || ![p->engine startAndReturnError:&err]) {
        DROP(p->engine);
        p->engine = nil;
        return 0;
    }
    strength = [[CHHapticEventParameter alloc] initWithParameterID:CHHapticEventParameterIDHapticIntensity value:1.0f];
    /* (no sharpness: the heavy, slow motor, which is the Rumble Pak's kind) */
    heavy = [[CHHapticEventParameter alloc] initWithParameterID:CHHapticEventParameterIDHapticSharpness value:0.0f];
    ev = [[CHHapticEvent alloc] initWithEventType:CHHapticEventTypeHapticContinuous
                                       parameters:@[ strength, heavy ]
                                     relativeTime:0
                                         duration:GCHapticDurationInfinite];
    pat = [[CHHapticPattern alloc] initWithEvents:@[ ev ] parameters:@[] error:&err];
    p->motor = pat ? KEEP([p->engine createPlayerWithPattern:pat error:&err]) : nil;
    DROP(pat);
    DROP(ev);
    DROP(strength);
    DROP(heavy);
    if (!p->motor)
        motor_drop(p);
    return p->motor != nil;
}

int host_pad_rumble(int i, int on)
{
    Pad *p;
    int r = 0;
    if (i < 0 || i >= HOST_PADS)
        return 0;
    p = &s_pad[i];
    @autoreleasepool {
        host_mutex_lock(s_pads_lock);
        if (p->c && p->c.haptics) {
            r = 1;
            if (on && !p->runs) {
                /* (an engine the system has stopped meanwhile is made anew) */
                r = motor_make(p) && [p->motor startAtTime:CHHapticTimeImmediate error:nil];
                if (!r) {
                    motor_drop(p);
                    r = motor_make(p) && [p->motor startAtTime:CHHapticTimeImmediate error:nil];
                }
                p->runs = r;
            } else if (!on && p->runs) {
                if (![p->motor stopAtTime:CHHapticTimeImmediate error:nil])
                    motor_drop(p);
                p->runs = 0;
            }
        }
        host_mutex_unlock(s_pads_lock);
    }
    return r;
}
