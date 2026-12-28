/* setup_macos.m: the first launch's window on the Mac (AppKit); the work is setup/setup.c.
 *
 *   1 the player's two ROMs, each checked by MD5 as it is chosen
 *   2 the data made from them, with progress
 *   3 ready: the ROMs can be put away; Play
 *
 * After an update, or in a copy of the game in a new place, there is only 2, and the game starts by itself. The game's
 * own window comes after this one, in the same run of the program: as the host does (host_macos.m), this drains Cocoa's
 * queue itself and never runs [NSApp run]. DKR_SNAPSHOT=DIR writes each page to DIR as a PNG, and starts
 * by itself with two good ROMs. */
#import <Cocoa/Cocoa.h>
#include <pthread.h>
#include "host.h"
#include "setup.h"

const char *setup_beside(void) { return host_game_dir(); }
const char *setup_home(void) { return host_own_dir(); }

#define WIDTH 620
#define PAGE_WIDTH (WIDTH - 56)

static NSString *g_rom[SETUP_ROMS];
static int g_ok[SETUP_ROMS], g_checking[SETUP_ROMS];
static volatile int g_cancel;

static NSTextField *label(NSString *s, CGFloat size, BOOL bold)
{
    NSTextField *t = [NSTextField wrappingLabelWithString:s];
    t.font = bold ? [NSFont boldSystemFontOfSize:size] : [NSFont systemFontOfSize:size];
    t.selectable = YES;
    t.preferredMaxLayoutWidth = PAGE_WIDTH;
    return t;
}

static NSTextField *mono(NSString *s)
{
    NSTextField *t = [NSTextField wrappingLabelWithString:s];
    t.font = [NSFont monospacedSystemFontOfSize:11 weight:NSFontWeightRegular];
    t.textColor = NSColor.secondaryLabelColor;
    t.selectable = YES;
    t.preferredMaxLayoutWidth = PAGE_WIDTH;
    return t;
}

static NSStackView *stack(NSUserInterfaceLayoutOrientation way, NSArray<NSView *> *views, CGFloat spacing)
{
    NSStackView *s = [NSStackView stackViewWithViews:views];
    s.orientation = way;
    if (way == NSUserInterfaceLayoutOrientationVertical)
        s.alignment = NSLayoutAttributeLeading;
    s.spacing = spacing;
    return s;
}
#define COLUMN NSUserInterfaceLayoutOrientationVertical
#define ROW NSUserInterfaceLayoutOrientationHorizontal

@interface DkrSetup : NSObject <NSApplicationDelegate, NSWindowDelegate>
@property (strong) NSWindow *window;
@property (strong) NSMutableArray<NSTextField *> *lines;
@property (strong) NSButton *go;
@property (strong) NSProgressIndicator *bar;
@property (strong) NSTextField *status;
@property int why, result;                      /* result: -1 while it is open */
@property BOOL working, leaving;
- (void)done:(int)ok error:(NSString *)err;
@end

static void progress(void *ctx, double f, const char *s)
{
    DkrSetup *me = (__bridge DkrSetup *)ctx;
    NSString *said = s ? @(s) : nil;
    dispatch_async(dispatch_get_main_queue(), ^{
        me.bar.doubleValue = f;
        if (said && !g_cancel)
            me.status.stringValue = said;
    });
}

static void *work_main(void *arg)
{
    DkrSetup *me = (__bridge_transfer DkrSetup *)arg;
    char err[1024] = "", *rom[SETUP_ROMS] = { NULL };
    int i, ok;
    @autoreleasepool {
        for (i = 0; i < SETUP_ROMS; i++)
            if (g_rom[i])
                rom[i] = strdup(g_rom[i].fileSystemRepresentation);
        ok = setup_work(me.why, (const char *const *)rom, progress, (__bridge void *)me, &g_cancel, err, sizeof err);
        for (i = 0; i < SETUP_ROMS; i++)
            free(rom[i]);
        NSString *said = @(err);
        dispatch_async(dispatch_get_main_queue(), ^{ [me done:ok error:said]; });
    }
    return NULL;
}

@implementation DkrSetup

/* Quit, or the window closed: a setup under way is stopped first, and cleans up after itself */
- (void)leave
{
    if (self.working) {
        self.leaving = YES;
        [self stop:nil];
    } else {
        self.result = 0;
    }
}
- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)app { [self leave]; return NSTerminateCancel; }
- (BOOL)windowShouldClose:(NSWindow *)w { [self leave]; return NO; }

- (NSButton *)button:(NSString *)t action:(SEL)a first:(BOOL)first
{
    NSButton *b = [NSButton buttonWithTitle:t target:self action:a];
    if (first)
        b.keyEquivalent = @"\r";
    return b;
}

- (void)page:(NSArray<NSView *> *)rows buttons:(NSArray<NSButton *> *)buttons
{
    NSView *root = [NSView new], *content = stack(COLUMN, rows, 14), *bb = stack(ROW, buttons, 8);
    content.translatesAutoresizingMaskIntoConstraints = NO;
    bb.translatesAutoresizingMaskIntoConstraints = NO;
    [root addSubview:content];
    [root addSubview:bb];
    [NSLayoutConstraint activateConstraints:@[
        [content.topAnchor constraintEqualToAnchor:root.topAnchor constant:24],
        [content.leadingAnchor constraintEqualToAnchor:root.leadingAnchor constant:28],
        [content.trailingAnchor constraintEqualToAnchor:root.trailingAnchor constant:-28],
        [bb.trailingAnchor constraintEqualToAnchor:root.trailingAnchor constant:-20],
        [bb.bottomAnchor constraintEqualToAnchor:root.bottomAnchor constant:-20],
        [content.bottomAnchor constraintLessThanOrEqualToAnchor:bb.topAnchor constant:-16],
    ]];
    self.window.contentView = root;
    [self snapshot];
}

- (void)snapshot
{
    static int n;
    NSString *dir = NSProcessInfo.processInfo.environment[@"DKR_SNAPSHOT"];
    int k = ++n;
    if (!dir)
        return;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 200 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
        NSView *v = self.window.contentView;
        NSBitmapImageRep *rep = [v bitmapImageRepForCachingDisplayInRect:v.bounds];
        [v.effectiveAppearance performAsCurrentDrawingAppearance:^{
            [NSGraphicsContext saveGraphicsState];
            NSGraphicsContext.currentContext = [NSGraphicsContext graphicsContextWithBitmapImageRep:rep];
            [NSColor.windowBackgroundColor setFill];
            NSRectFill(v.bounds);
            [NSGraphicsContext restoreGraphicsState];
        }];
        [v cacheDisplayInRect:v.bounds toBitmapImageRep:rep];
        [[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}]
            writeToFile:[dir stringByAppendingPathComponent:[NSString stringWithFormat:@"page%02d.png", k]] atomically:YES];
    });
}

/* ---- 1: the ROMs ---- */
- (void)ask
{
    NSMutableArray<NSView *> *rows = [NSMutableArray arrayWithArray:@[ label(@SETUP_ASK_TITLE, 20, YES), label(@SETUP_ASK_TEXT, 13, NO) ]];
    int i;
    self.lines = [NSMutableArray array];
    for (i = 0; i < SETUP_ROMS; i++) {
        NSButton *b = [self button:@"Choose..." action:@selector(choose:) first:NO];
        NSTextField *line = mono(@"No file chosen"), *title = [NSTextField labelWithString:@(setup_rom_title[i])];
        title.font = [NSFont boldSystemFontOfSize:13];
        b.tag = i;
        [self.lines addObject:line];
        [rows addObject:stack(COLUMN, @[ stack(ROW, @[ title, b ], 8),
                                         mono([NSString stringWithFormat:@"Expected MD5  %s", setup_rom_md5[i]]), line ], 4)];
    }
    self.go = [self button:@"Set Up" action:@selector(setUp:) first:YES];
    [self page:rows buttons:@[ [self button:@"Quit" action:@selector(quit:) first:NO], self.go ]];
    for (i = 0; i < SETUP_ROMS; i++)
        if (g_rom[i])
            [self check:g_rom[i] as:i];
    [self ready];
}

- (void)ready { self.go.enabled = g_ok[0] && g_ok[1] && !g_checking[0] && !g_checking[1]; }

- (void)choose:(NSButton *)b
{
    NSOpenPanel *p = [NSOpenPanel openPanel];
    int which = (int)b.tag;
    p.message = @(setup_rom_title[which]);
    [p beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse r) {
        if (r == NSModalResponseOK)
            [self check:p.URL.path as:which];
    }];
}

- (void)check:(NSString *)path as:(int)which
{
    NSString *name = path.lastPathComponent;
    g_rom[which] = path;
    g_ok[which] = 0;
    g_checking[which]++;
    self.lines[which].stringValue = [NSString stringWithFormat:@"%@: checking...", name];
    self.lines[which].textColor = NSColor.secondaryLabelColor;
    [self ready];
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        setup_check c;
        setup_check_rom(which, path.fileSystemRepresentation, &c);
        NSString *said = [NSString stringWithFormat:@"%@\nYour file's MD5  %s  %@\n%s", name, c.md5, c.ok ? @"✓ matches" : @"✗ does not match", c.note];
        int ok = c.ok;
        dispatch_async(dispatch_get_main_queue(), ^{
            g_checking[which]--;
            if ([g_rom[which] isEqualToString:path]) {      /* (else another was chosen since) */
                NSTextField *line = self.lines[which];
                line.stringValue = said;
                line.textColor = ok ? NSColor.systemGreenColor : NSColor.systemRedColor;
                g_ok[which] = ok;
            }
            [self ready];
            [self snapshot];
            if (getenv("DKR_SNAPSHOT") && self.go.enabled)
                [self setUp:nil];
        });
    });
}

/* ---- 2: the data ---- */
- (void)setUp:(id)s { self.why = SETUP_ASK; [self work]; }

- (void)work
{
    NSButton *stop = [self button:@"Cancel" action:@selector(stop:) first:NO];
    pthread_attr_t a;
    pthread_t t;
    self.bar = [NSProgressIndicator new];
    self.bar.indeterminate = NO;
    self.bar.minValue = 0;
    self.bar.maxValue = 1;
    [self.bar.widthAnchor constraintEqualToConstant:PAGE_WIDTH].active = YES;
    self.status = label(@"Starting", 13, NO);
    [self page:@[ label(self.why == SETUP_ASK ? @SETUP_WORK_TITLE : @SETUP_AGAIN_TITLE, 20, YES), self.bar, self.status ]
       buttons:self.why == SETUP_ASK ? @[ stop ] : @[]];
    g_cancel = 0;
    self.working = YES;
    pthread_attr_init(&a);
    pthread_attr_setstacksize(&a, SETUP_STACK);
    pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
    pthread_create(&t, &a, work_main, (__bridge_retained void *)self);
    pthread_attr_destroy(&a);
}

- (void)stop:(NSButton *)b
{
    g_cancel = 1;
    b.enabled = NO;
    self.status.stringValue = @"Stopping...";
}

/* ---- 3: the result ---- */
- (void)done:(int)ok error:(NSString *)err
{
    self.working = NO;
    if (self.leaving) {
        self.result = 0;
    } else if (ok && self.why != SETUP_ASK) {
        self.result = 1;
    } else if (ok) {
        [self page:@[ label(@SETUP_DONE_TITLE, 20, YES), label(@SETUP_DONE_TEXT, 13, YES),
                      label(@"Updates of the game do not need them either. The game's data is in this folder:", 13, NO),
                      mono(@(setup_data_dir())),
                      label(@"Your saves and settings are in this one. Deleting it deletes them:", 13, NO),
                      mono(@(host_save_dir())),
                      label(@"Game controllers work as they are connected, up to four. On the keyboard the arrows steer, X drives, Z brakes, "
                            @"C uses the item, Space hops and Return pauses. Escape opens the menu that changes them.", 13, NO) ]
           buttons:@[ [self button:@"Quit" action:@selector(quit:) first:NO], [self button:@"Play" action:@selector(play:) first:YES] ]];
    } else if (g_cancel) {
        [self ask];
    } else {
        NSTextField *t = label(err, 13, NO);
        t.textColor = NSColor.systemRedColor;
        [self page:@[ label(@SETUP_FAIL_TITLE, 20, YES), t ]
           buttons:@[ [self button:@"Quit" action:@selector(quit:) first:NO],
                      [self button:self.why == SETUP_ASK ? @"Back" : @"Choose ROMs" action:@selector(back:) first:YES] ]];
    }
}

- (void)back:(id)s { [self ask]; }
- (void)play:(id)s { self.result = 1; }
- (void)quit:(id)s { [self leave]; }
@end

int host_setup(int why)
{
    int result, i;
    @autoreleasepool {
        DkrSetup *me = [DkrSetup new];
        NSMenu *bar = [NSMenu new], *app = [NSMenu new];
        NSMenuItem *item = [NSMenuItem new];
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        NSApp.delegate = me;
        [app addItemWithTitle:@"Quit " SETUP_PRODUCT action:@selector(terminate:) keyEquivalent:@"q"];
        item.submenu = app;
        [bar addItem:item];
        NSApp.mainMenu = bar;
        [NSApp finishLaunching];
        me.result = -1;
        me.why = why;
        me.window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, WIDTH, 460)
                                                styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable
                                                  backing:NSBackingStoreBuffered defer:NO];
        me.window.releasedWhenClosed = NO;
        me.window.title = @SETUP_PRODUCT;
        me.window.delegate = me;
        for (i = 0; i < SETUP_ROMS; i++)
            if (setup_given[i])
                g_rom[i] = @(setup_given[i]);
        if (why != SETUP_ASK)
            [me work];
        else
            [me ask];
        [me.window center];
        if (getenv("DKR_NOACTIVATE")) {
            [me.window orderBack:nil];
        } else {
            [me.window makeKeyAndOrderFront:nil];
            [NSApp activateIgnoringOtherApps:YES];
        }
        while (me.result < 0) {
            @autoreleasepool {
                NSEvent *e = [NSApp nextEventMatchingMask:NSEventMaskAny untilDate:[NSDate dateWithTimeIntervalSinceNow:0.25]
                                                   inMode:NSDefaultRunLoopMode dequeue:YES];
                if (e)
                    [NSApp sendEvent:e];
                [NSApp updateWindows];
            }
        }
        result = me.result;
        me.window.delegate = nil;
        [me.window orderOut:nil];
        [me.window close];
        NSApp.delegate = nil;                   /* (host_init sets the game's own, and its menu) */
    }
    return result;
}
