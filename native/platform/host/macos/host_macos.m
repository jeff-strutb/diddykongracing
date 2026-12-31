/* host_macos.m: the macOS host: a Cocoa window that shows the frames, the keyboard and
 * Core Audio out. The game controllers are host/apple's.
 *
 * The game has a thread of its own and the main thread keeps the window, so this host
 * never runs [NSApp run]: each host_poll_event drains Cocoa's queue itself. Frames are
 * drawn by the Metal renderer, on the display's thread, into the window's CAMetalLayer
 * (host_window_handle), at the window's own pixels whatever its shape. The main thread
 * notes the window's size as it changes, so it is drawn while it is being resized.
 *
 * Quitting, from the menu, the Dock or by closing the window, is an event
 * (HOST_EV_CLOSE): the run comes to its end before the program does, and the window is
 * out of full screen and closed before that too (host_window_close). The app's icon is
 * the bundle's (package_app.sh). */
#import <Cocoa/Cocoa.h>
#import <QuartzCore/QuartzCore.h>
#import <Metal/Metal.h>
#import <AudioToolbox/AudioToolbox.h>

#include <stdatomic.h>

#include "host.h"
#include "../desktop/savedir.h"
#include "keep.h"
#include "pads_gc.h"

#ifdef DKR_MAC_CRT
void crt_menu(NSMenu *menu);
#endif

#define APP_NAME "Diddy Kong Racing"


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

/* the mouse's arrow is shown: only then is anybody told of it */
static _Atomic int s_cursor;

static void point_event(float x, float y, int pressed)
{
    int n = (s_qt + 1) % QMAX;
    if (n != s_qh && atomic_load(&s_cursor)) {
        s_q[s_qt].x = x;
        s_q[s_qt].y = y;
        qpush(HOST_EV_POINT, 0, pressed);
    }
}

/* ---- process -------------------------------------------------------------------- */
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
    pads_open();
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
#ifdef DKR_MAC_CRT
        crt_menu(m);
#endif
        m = menu_add(bar, @"Window");
        [m addItemWithTitle:@"Minimize" action:@selector(performMiniaturize:) keyEquivalent:@"m"];
        [m addItemWithTitle:@"Close" action:@selector(performClose:) keyEquivalent:@"w"];
        [NSApp setMainMenu:bar];
        [NSApp setWindowsMenu:m];
        [NSApp finishLaunching];
    }
}

const char *host_game_dir(void)
{
    static char dir[1024];
    if (!dir[0]) {
        @autoreleasepool {
            NSString *p = [[NSBundle mainBundle] bundlePath];
            if ([[p pathExtension] isEqualToString:@"app"])
                p = [p stringByDeletingLastPathComponent];
            snprintf(dir, sizeof dir, "%s/%s Data", [p fileSystemRepresentation], APP_NAME);
        }
    }
    return dir;
}

const char *host_own_dir(void)
{
    static char dir[1024];
    const char *e = getenv("DKR_HOMEDIR");
    if (!e)
        e = getenv("DKR_SAVEDIR");
    if (!dir[0]) {
        @autoreleasepool {
            NSString *base = [NSSearchPathForDirectoriesInDomains(NSApplicationSupportDirectory,
                                                                 NSUserDomainMask, YES) firstObject];
            if (e && e[0])
                snprintf(dir, sizeof dir, "%s", e);
            else
                snprintf(dir, sizeof dir, "%s/%s", base ? [base fileSystemRepresentation] : ".", APP_NAME);
        }
    }
    return dir;
}

const char *host_save_dir(void) { return desktop_save_dir(host_game_dir(), host_own_dir()); }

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
static _Atomic int s_full;          /* it has the whole screen, or is on its way there */
static int s_turning;               /* on its way there or back (the main thread's) */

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
/* the game has no use for the pointer: it is hidden over the view, until a menu asks for it */
- (void)resetCursorRects
{
    static NSCursor *blank;
    if (atomic_load(&s_cursor)) {
        [self addCursorRect:[self bounds] cursor:[NSCursor arrowCursor]];
        return;
    }
    if (!blank) {
        NSImage *img = [[NSImage alloc] initWithSize:NSMakeSize(1, 1)];
        blank = [[NSCursor alloc] initWithImage:img hotSpot:NSZeroPoint];
    }
    [self addCursorRect:[self bounds] cursor:blank];
}
- (void)point:(NSEvent *)ev pressed:(int)pressed
{
    NSPoint at = [self convertPoint:[ev locationInWindow] fromView:nil];
    CGFloat k = [s_win backingScaleFactor];
    point_event((float)(at.x * k), (float)(([self bounds].size.height - at.y) * k), pressed);
}
- (void)mouseMoved:(NSEvent *)ev { [self point:ev pressed:0]; }
- (void)mouseDragged:(NSEvent *)ev { [self point:ev pressed:0]; }
- (void)mouseDown:(NSEvent *)ev { [self point:ev pressed:1]; }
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
- (void)windowWillEnterFullScreen:(NSNotification *)n { (void)n; s_turning = 1; atomic_store(&s_full, 1); }
- (void)windowDidEnterFullScreen:(NSNotification *)n { (void)n; s_turning = 0; }
- (void)windowDidFailToEnterFullScreen:(NSWindow *)w { (void)w; s_turning = 0; atomic_store(&s_full, 0); }
- (void)windowWillExitFullScreen:(NSNotification *)n { (void)n; s_turning = 1; atomic_store(&s_full, 0); }
- (void)windowDidExitFullScreen:(NSNotification *)n { (void)n; s_turning = 0; }
- (void)windowDidFailToExitFullScreen:(NSWindow *)w { (void)w; s_turning = 0; atomic_store(&s_full, 1); }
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
        [s_win setAcceptsMouseMovedEvents:YES];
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
        if (env_is_1("DKR_FULLSCREEN") || atomic_load(&s_full))
            [s_win toggleFullScreen:nil];
    }
    return 1;
}

/* Cocoa's events handled for ms, or until the window is no longer on its way into full screen or
 * out of it */
static void window_wait(uint32_t ms, int turning)
{
    uint64_t until = host_ticks_ns() + (uint64_t)ms * 1000000ull;
    while (host_ticks_ns() < until && (!turning || s_turning)) {
        @autoreleasepool {
            NSEvent *e = [NSApp nextEventMatchingMask:NSEventMaskAny
                                            untilDate:[NSDate dateWithTimeIntervalSinceNow:0.01]
                                               inMode:NSDefaultRunLoopMode dequeue:YES];
            if (e)
                [NSApp sendEvent:e];
        }
    }
}

/* A window in full screen has a space of its own, which the system takes down when the window has
 * left it. It must not have to do that for a program that is gone: the system's window server can
 * then stop for good, and the whole machine's picture with it. So the window leaves full screen
 * here, and the server is told that it is closed, before the program ends. */
#define TURN_MS 3000            /* how long the way into full screen or out of it may take */
#define CLOSE_MS 50

void host_window_close(void)
{
    @autoreleasepool {
        if (s_win) {
            window_wait(TURN_MS, 1);
            if ([s_win styleMask] & NSWindowStyleMaskFullScreen) {
                s_turning = 1;
                [s_win toggleFullScreen:nil];
                window_wait(TURN_MS, 1);
            }
            atomic_store(&s_shown, 0);
            atomic_store(&s_pixels, 0);
            [s_win setDelegate:nil];
            [s_win orderOut:nil];
            [CATransaction flush];
            window_wait(CLOSE_MS, 0);
            s_win = nil;
            s_view = nil;
        }
    }
}

int host_full_screen(void) { return atomic_load(&s_full); }

/* (the window is the main thread's, which gets to it in host_poll_event) */
void host_set_full_screen(int on)
{
    if (!s_win) {
        atomic_store(&s_full, on);
        return;
    }
    dispatch_async(dispatch_get_main_queue(), ^{
        if (s_win && atomic_load(&s_full) != on)
            [s_win toggleFullScreen:nil];
    });
}

void host_cursor(int on)
{
    atomic_store(&s_cursor, on);
    dispatch_async(dispatch_get_main_queue(), ^{
        if (s_win)
            [s_win invalidateCursorRectsForView:s_view];
    });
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
