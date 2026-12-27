/* main.m: the release builder's macOS front end (AppKit).
 *
 *   1 what to build for: the Mac, the iPhone and iPad (signed with the player's own
 *     Xcode signing when this Mac has it, else an unsigned .ipa), or Android on ARM or x86-64
 *   2 the player's own two ROMs, the N64 game's and the DS game's, checked by MD5, and the folder to build into
 *   3 the build (core/build.c), with progress
 *   4 the result: the app, the .ipa or the .apk, or what went wrong
 *
 * Arguments fill in the choices for a scripted run, and --build starts it:
 *   --target mac|ios|android-arm64|android-x86_64  --dest DIR
 *   --rom FILE  --dsrom FILE  --build
 * RB_SNAPSHOT=DIR writes each page the window shows to DIR as a PNG.
 */
#import <Cocoa/Cocoa.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include "rb.h"

/* the pieces in Resources/payload */
int rb_host_payload(const char *name, char *path, size_t n, char *err, size_t errlen)
{
    @autoreleasepool {
        static NSDictionary<NSString *, NSString *> *map;
        if (!map)
            map = @{ @"game": @"mac/" RB_PRODUCT ".app", @"convert": @"convert", @"ios-app": @"ios/" RB_PRODUCT ".app",
                     @"ios-sign": @"ios_sign.sh", @"android-arm64": @"android-arm64.apk",
                     @"android-x86_64": @"android-x86_64.apk" };
        NSString *rel = map[@(name)];
        NSString *src = rel ? [[[NSBundle mainBundle] resourcePath] stringByAppendingPathComponent:
                                  [@"payload" stringByAppendingPathComponent:rel]] : nil;
        if (!src || ![NSFileManager.defaultManager fileExistsAtPath:src]) {
            snprintf(err, errlen, "the builder is missing its copy of the game (%s); download it again", name);
            return 0;
        }
        snprintf(path, n, "%s", src.fileSystemRepresentation);
        return 1;
    }
}

@interface Builder : NSObject <NSApplicationDelegate, NSWindowDelegate>
@property (strong) NSWindow *window;
@property int target;
@property (copy) NSString *signing;          /* the iPhone build's signing, nil: unsigned */
@property BOOL destChosen;                    /* else the target's own: Applications, or the Desktop for a phone's */
@property BOOL buildNow;                      /* --build: a scripted run */
@property (copy) NSString *dest;
@property (strong) NSTextField *destLabel;
@property (strong) NSButton *buildButton;
@property (strong) NSMutableArray<NSButton *> *targets;
@property (strong) NSProgressIndicator *bar;
@property (strong) NSTextField *status;
@end

/* the ROMs, by rb.h's numbers: the file chosen, whether it is the right one, its lines in the window */
static NSString *g_rom[RB_ROMS];
static BOOL g_romOK[RB_ROMS];
static NSTextField *g_romRow[RB_ROMS];

static volatile int g_cancel;
static atomic_int g_checks;      /* hashes still running */

#define PAGE_WIDTH 564           /* the window's 620 without its margins */

static NSTextField *label(NSString *s, CGFloat size, BOOL bold)
{
    NSTextField *t = [NSTextField wrappingLabelWithString:s];
    t.font = bold ? [NSFont boldSystemFontOfSize:size] : [NSFont systemFontOfSize:size];
    t.selectable = YES;
    return t;
}

static NSTextField *mono(NSString *s)
{
    NSTextField *t = [NSTextField labelWithString:s];
    t.font = [NSFont monospacedSystemFontOfSize:11 weight:NSFontWeightRegular];
    t.textColor = NSColor.secondaryLabelColor;
    t.selectable = YES;
    return t;
}

static NSStackView *vstack(NSArray<NSView *> *views, CGFloat spacing)
{
    NSStackView *s = [NSStackView stackViewWithViews:views];
    s.orientation = NSUserInterfaceLayoutOrientationVertical;
    s.alignment = NSLayoutAttributeLeading;
    s.spacing = spacing;
    return s;
}

static NSStackView *hstack(NSArray<NSView *> *views)
{
    NSStackView *s = [NSStackView stackViewWithViews:views];
    s.orientation = NSUserInterfaceLayoutOrientationHorizontal;
    s.spacing = 8;
    return s;
}

/* where a build goes unless the player says otherwise */
static NSString *usual_dest(int target)
{
    return [NSSearchPathForDirectoriesInDomains(target == RB_MACOS ? NSApplicationDirectory : NSDesktopDirectory,
                                                NSUserDomainMask, YES) firstObject];
}

static void progress_cb(void *ctx, double f, const char *s)
{
    Builder *b = (__bridge Builder *)ctx;
    NSString *str = s ? @(s) : nil;
    dispatch_async(dispatch_get_main_queue(), ^{
        b.bar.doubleValue = f * 100;
        if (str)
            b.status.stringValue = str;
    });
}

@implementation Builder

- (void)applicationDidFinishLaunching:(NSNotification *)n
{
    NSMenu *bar = [NSMenu new], *app = [NSMenu new];
    NSMenuItem *item = [NSMenuItem new];
    [app addItemWithTitle:@"Quit " RB_BUILDER action:@selector(terminate:) keyEquivalent:@"q"];
    item.submenu = app;
    [bar addItem:item];
    NSApp.mainMenu = bar;

    self.target = RB_MACOS;
    {
        NSArray<NSString *> *a = NSProcessInfo.processInfo.arguments;
        NSUInteger i;
        for (i = 1; i < a.count; i++) {
            NSString *k = a[i], *v = i + 1 < a.count ? a[i + 1] : @"";
            int which = rb_rom_of_arg(k.UTF8String);
            if ([k isEqualToString:@"--build"]) { self.buildNow = YES; continue; }
            if ([k isEqualToString:@"--target"]) self.target = rb_target_arg(v.UTF8String);
            else if ([k isEqualToString:@"--dest"]) { self.dest = v; self.destChosen = YES; }
            else if (which >= 0) g_rom[which] = v;
            else continue;
            i++;
        }
    }
    if (self.target < 0) {
        fprintf(stderr, RB_BUILDER ": --target is mac, ios, android-arm64 or android-x86_64\n");
        exit(2);
    }
    if (!self.destChosen)
        self.dest = usual_dest(self.target);
    {
        char d[512];
        self.signing = rb_ios_signing(d, sizeof d) ? @(d) : nil;
    }
    self.window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 620, 600)
                                              styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable
                                                backing:NSBackingStoreBuffered defer:NO];
    self.window.title = @RB_BUILDER;
    self.window.delegate = self;
    [self.window center];
    if (self.buildNow) {
        for (int i = 0; i < RB_ROMS; i++) {
            rb_check c;
            g_romOK[i] = g_rom[i] && rb_check_rom(i, g_rom[i].fileSystemRepresentation, &c);
            if (!g_romOK[i]) {          /* a scripted run: its result on stdout, its status the exit code */
                printf("failed: %s: %s\n", rb_rom_arg(i), g_rom[i] ? c.note : "not given; both ROMs are needed");
                exit(1);
            }
        }
        [self toRom:nil];
        [self startBuild];
    } else {
        [self showTarget];
    }
    [self.window makeKeyAndOrderFront:nil];
    [NSApp activateIgnoringOtherApps:YES];
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)a { return YES; }

- (void)setPage:(NSView *)content buttons:(NSArray<NSButton *> *)buttons
{
    NSView *root = [NSView new];
    NSStackView *bb = hstack(buttons);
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
    NSString *dir = NSProcessInfo.processInfo.environment[@"RB_SNAPSHOT"];
    if (!dir)
        return;
    int k = ++n;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 300 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
        NSView *v = self.window.contentView;
        NSRect r = v.bounds;
        NSBitmapImageRep *rep = [v bitmapImageRepForCachingDisplayInRect:r];
        [v.effectiveAppearance performAsCurrentDrawingAppearance:^{
            [NSGraphicsContext saveGraphicsState];
            NSGraphicsContext.currentContext = [NSGraphicsContext graphicsContextWithBitmapImageRep:rep];
            [NSColor.windowBackgroundColor setFill];
            NSRectFill(r);
            [NSGraphicsContext restoreGraphicsState];
        }];
        [v cacheDisplayInRect:r toBitmapImageRep:rep];
        [[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}]
            writeToFile:[dir stringByAppendingPathComponent:[NSString stringWithFormat:@"page%02d.png", k]] atomically:YES];
    });
}

- (NSButton *)button:(NSString *)t action:(SEL)a
{
    NSButton *b = [NSButton buttonWithTitle:t target:self action:a];
    return b;
}

/* ---- 1: what to build for ------------------------------------------------------------------------ */
- (void)showTarget
{
    int k[RB_TARGETS], n = rb_targets(k), i;
    NSMutableArray<NSView *> *rows = [NSMutableArray arrayWithArray:@[
        label(@RB_BUILDER, 20, YES),
        label(@RB_BUILDER " makes a native build of Diddy Kong Racing (Nintendo 64, 1997) from your own copy of it: "
              @"the game as C, compiled for your device, with nothing emulated, and with the racers, tracks and scenery of Diddy Kong "
              @"Racing DS (2007) from your copy of that. Choose what to build it for.", 13, NO),
    ]];
    self.targets = [NSMutableArray array];
    for (i = 0; i < n; i++) {
        NSButton *b = [NSButton radioButtonWithTitle:@(rb_target_title(k[i])) target:self action:@selector(pickTarget:)];
        NSTextField *what = label(@(rb_target_what(k[i])), 12, NO);
        NSMutableArray<NSView *> *row = [NSMutableArray arrayWithArray:@[ b, what ]];
        b.tag = k[i];
        [self.targets addObject:b];
        b.state = self.target == k[i] ? NSControlStateValueOn : NSControlStateValueOff;
        what.textColor = NSColor.secondaryLabelColor;
        [what.widthAnchor constraintEqualToConstant:520].active = YES;
        if (k[i] == RB_IOS) {
            NSTextField *sign;
            if (self.signing) {
                sign = label([NSString stringWithFormat:@"It is signed with your Xcode signing (%@), ready to install on your iPhone or iPad.",
                                                        self.signing], 12, NO);
                sign.textColor = NSColor.secondaryLabelColor;
            } else {
                sign = label(@"No Xcode signing certificate with a provisioning profile was found on this Mac, so it will be an unsigned "
                             @".ipa: you sign and install it yourself (for example with AltStore or Sideloadly).", 12, NO);
                sign.textColor = NSColor.systemRedColor;
            }
            [sign.widthAnchor constraintEqualToConstant:520].active = YES;
            [row addObject:sign];
        }
        [rows addObject:vstack(row, 2)];
    }
    NSButton *next = [self button:@"Continue" action:@selector(toRom:)];
    next.keyEquivalent = @"\r";
    [self setPage:vstack(rows, 14) buttons:@[ next ]];
}

- (void)pickTargetValue:(int)t
{
    self.target = t;
    if (!self.destChosen)
        self.dest = usual_dest(t);
}

/* (AppKit clears the others only of buttons in one view, and each is in a row of its own) */
- (void)pickTarget:(NSButton *)b
{
    for (NSButton *o in self.targets)
        o.state = o == b ? NSControlStateValueOn : NSControlStateValueOff;
    [self pickTargetValue:(int)b.tag];
}

- (void)chooseDest:(id)s
{
    NSOpenPanel *p = [NSOpenPanel openPanel];
    p.canChooseDirectories = YES;
    p.canChooseFiles = NO;
    p.canCreateDirectories = YES;
    p.prompt = @"Choose";
    p.directoryURL = [NSURL fileURLWithPath:self.dest];
    [p beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse r) {
        if (r == NSModalResponseOK) {
            self.dest = p.URL.path;
            self.destChosen = YES;
            self.destLabel.stringValue = self.dest;
        }
    }];
}

/* ---- 2: the player's ROMs ------------------------------------------------------------------- */
- (void)toRom:(id)s
{
    NSMutableArray<NSView *> *rows = [NSMutableArray arrayWithArray:@[
        label(@"Your copies of the game", 20, YES),
        label(@"The game's data is copyrighted, so the builder cannot include it. Provide a ROM of each of the two cartridges; "
              @"both are needed. For the Nintendo 64 that is the No-Intro dump of " RB_ROM_NAME " (.z64; the same dump as .v64 or "
              @".n64 is accepted), for the Nintendo DS the American cartridge, " RB_DS_NAME " (.nds).", 13, NO),
    ]];
    for (int i = 0; i < RB_ROMS; i++) {
        NSButton *b = [self button:@"Choose..." action:@selector(chooseFile:)];
        b.tag = i;
        g_romRow[i] = mono(@"No file chosen");
        g_romRow[i].lineBreakMode = NSLineBreakByWordWrapping;      /* what is wrong with a file may take two lines, */
        g_romRow[i].maximumNumberOfLines = 0;
        g_romRow[i].preferredMaxLayoutWidth = PAGE_WIDTH;           /* and must not widen the window */
        [g_romRow[i] setContentCompressionResistancePriority:NSLayoutPriorityDefaultLow forOrientation:NSLayoutConstraintOrientationHorizontal];
        [rows addObject:vstack(@[ hstack(@[ label(@(rb_rom_title(i)), 13, YES), b ]),
                                  mono([NSString stringWithFormat:@"Expected MD5  %s", rb_rom_md5(i)]), g_romRow[i] ], 4)];
    }
    self.destLabel = mono(self.dest);
    self.destLabel.lineBreakMode = NSLineBreakByTruncatingMiddle;
    [self.destLabel setContentCompressionResistancePriority:NSLayoutPriorityDefaultLow forOrientation:NSLayoutConstraintOrientationHorizontal];
    NSButton *back = [self button:@"Back" action:@selector(backToTarget:)];
    self.buildButton = [self button:@"Build" action:@selector(build:)];
    self.buildButton.keyEquivalent = @"\r";
    [rows addObject:vstack(@[ label(@"Build into:", 13, YES),
                              hstack(@[ self.destLabel, [self button:@"Choose..." action:@selector(chooseDest:)] ]) ], 4)];
    [self setPage:vstack(rows, 14) buttons:@[ back, self.buildButton ]];
    for (int i = 0; i < RB_ROMS; i++)
        if (g_rom[i])
            [self check:g_rom[i] as:i];
    [self updateBuildButton];
}

- (void)backToTarget:(id)s { [self showTarget]; }

- (void)updateBuildButton
{
    BOOL all = YES;
    for (int i = 0; i < RB_ROMS; i++)
        all = all && g_romOK[i];
    self.buildButton.enabled = all && atomic_load(&g_checks) == 0;
}

- (void)chooseFile:(NSButton *)b
{
    NSOpenPanel *p = [NSOpenPanel openPanel];
    int which = (int)b.tag;
    p.canChooseFiles = YES;
    p.canChooseDirectories = NO;
    [p beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse r) {
        if (r == NSModalResponseOK)
            [self check:p.URL.path as:which];
    }];
}

- (void)check:(NSString *)path as:(int)which
{
    NSTextField *row = g_romRow[which];
    NSString *name = path.lastPathComponent;
    g_rom[which] = path;
    g_romOK[which] = NO;
    row.stringValue = [NSString stringWithFormat:@"%@: checking...", name];
    row.textColor = NSColor.secondaryLabelColor;
    atomic_fetch_add(&g_checks, 1);
    [self updateBuildButton];
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        rb_check cc;
        rb_check_rom(which, path.fileSystemRepresentation, &cc);
        dispatch_async(dispatch_get_main_queue(), ^{
            atomic_fetch_sub(&g_checks, 1);
            if ([g_rom[which] isEqualToString:path]) {
                NSString *verdict = cc.ok ? @"✓ matches" : @"✗ does not match";
                NSString *note = cc.note[0] ? [NSString stringWithFormat:@"\n%s", cc.note] : @"";
                row.stringValue = [NSString stringWithFormat:@"%@\nYour file's MD5  %s  %@%@", name, cc.md5, verdict, note];
                row.textColor = cc.ok ? NSColor.systemGreenColor : NSColor.systemRedColor;
                g_romOK[which] = cc.ok;
            }
            [self updateBuildButton];
            [self snapshot];
        });
    });
}

/* ---- 3: the build ------------------------------------------------------------------------------ */
- (void)build:(id)s
{
    rb_job job = { 0 };
    int ours = 0;
    job.target = self.target;
    job.dest_dir = self.dest.fileSystemRepresentation;
    if (rb_output_exists(&job, &ours)) {
        char out[2048];
        rb_output_path(&job, out, sizeof out);
        NSAlert *a = [NSAlert new];
        if (!ours) {
            a.messageText = [NSString stringWithFormat:@"%s already exists", rb_output_name(self.target)];
            a.informativeText = [NSString stringWithFormat:@"%s was not made by " RB_BUILDER ", so it will not be replaced. "
                                                           @"Move it away or choose another folder.", out];
            [a beginSheetModalForWindow:self.window completionHandler:nil];
            return;
        }
        a.messageText = [NSString stringWithFormat:@"Replace %s?", rb_output_name(self.target)];
        a.informativeText = [NSString stringWithFormat:@"An earlier build is at %s. Your saves and settings are kept: they are %s, "
                                                       @"not in the build.", out,
                                                       self.target == RB_MACOS ? "in your Library" : "with the app on your device"];
        [a addButtonWithTitle:@"Replace"];
        [a addButtonWithTitle:@"Cancel"];
        [a beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse r) {
            if (r == NSAlertFirstButtonReturn)
                [self startBuild];
        }];
        return;
    }
    [self startBuild];
}

- (void)startBuild
{
    NSButton *cancel = [self button:@"Cancel" action:@selector(cancelBuild:)];
    self.bar = [NSProgressIndicator new];
    self.bar.indeterminate = NO;
    self.bar.minValue = 0;
    self.bar.maxValue = 100;
    [self.bar.widthAnchor constraintEqualToConstant:540].active = YES;
    self.status = label(@"Starting", 13, NO);
    [self setPage:vstack(@[ label([NSString stringWithFormat:@"Building " RB_PRODUCT " for %s", rb_target_name(self.target)], 20, YES),
                            self.bar, self.status ], 14) buttons:@[ cancel ]];
    g_cancel = 0;
    int target = self.target;
    NSString *dest = self.dest, *n64 = g_rom[RB_N64], *ds = g_rom[RB_DS];
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        rb_job job = { 0 };
        char err[1024] = "", out[2048];
        /* the paths copied: fileSystemRepresentation's are autoreleased, and a
           build can wait minutes (a keychain prompt when signing) */
        char *d = strdup(dest.fileSystemRepresentation), *r = strdup(n64.fileSystemRepresentation), *r2 = strdup(ds.fileSystemRepresentation);
        job.target = target;
        job.dest_dir = d;
        job.rom[RB_N64] = r;
        job.rom[RB_DS] = r2;
        int ok = d && r && r2 && rb_build(&job, progress_cb, (__bridge void *)self, &g_cancel, err, sizeof err);
        if (d)
            rb_output_path(&job, out, sizeof out);
        free(d);
        free(r);
        free(r2);
        NSString *e = @(err), *o = @(out);
        dispatch_async(dispatch_get_main_queue(), ^{ [self showResult:ok error:e output:o]; });
    });
}

- (void)cancelBuild:(NSButton *)b
{
    g_cancel = 1;
    b.enabled = NO;
    self.status.stringValue = @"Stopping...";
}

/* ---- 4: the result ------------------------------------------------------------------------------ */
- (void)showResult:(int)ok error:(NSString *)err output:(NSString *)out
{
    if (self.buildNow)                  /* a scripted run: its result on stdout, its status the exit code */
        printf("%s: %s\n", ok ? "built" : "failed", (ok ? out : err).UTF8String);
    if (ok) {
        NSButton *show = [self button:@"Show in Finder" action:@selector(reveal:)];
        NSButton *done = [self button:@"Done" action:@selector(terminate:)];
        NSString *how;
        NSArray<NSButton *> *buttons;
        show.identifier = out;
        if (self.target != RB_MACOS) {
            if (rb_is_android(self.target))
                how = @"Copy the .apk to your phone or tablet and open it there; Android asks once whether to allow installing from "
                      @"where you opened it. There it is called DKR. It is signed with a key of your own, made the first time and kept in your Library "
                      @"(Application Support, " RB_BUILDER "): builds from this Mac install over each other and keep your saves. "
                      @"To go on from another computer, copy that folder there. Removing the app deletes its saves.";
            else
                how = [self.signing ? @"It is signed with your Xcode signing. Install it on your iPhone or iPad from Xcode (Window, Devices and Simulators: "
                                      @"drag it onto the device's installed apps) or Apple Configurator. There it is called DKR."
                                    : @"It is not signed: sign and install it yourself, for example with AltStore or Sideloadly. On the device it is called DKR."
                    stringByAppendingString:@" Your saves and settings stay with the app on the device: installing a new build over it "
                                            @"keeps them, deleting the app deletes them."];
            show.keyEquivalent = @"\r";
            buttons = @[ done, show ];
        } else {
            NSButton *play = [self button:@"Open the Game" action:@selector(play:)];
            play.identifier = out;
            play.keyEquivalent = @"\r";
            how = @"View, Enter Full Screen (Control-Command-F) fills the screen. Game controllers work as they are connected, up to four; on "
                  @"the keyboard, the arrows steer, X drives, Z brakes, C uses the item, Space hops and Return pauses. Escape opens the "
                  @"menu that changes them, for each player. Your saves and settings are in your Library (Application Support, " RB_PRODUCT "); building again keeps them.";
            buttons = @[ done, show, play ];
        }
        [self setPage:vstack(@[ label(@RB_PRODUCT " is ready", 20, YES),
                                label([NSString stringWithFormat:@"The build is complete. It carries everything it needs, so your "
                                                                 @"ROMs are no longer required to play. %@", how], 13, NO),
                                mono(out) ], 14) buttons:buttons];
    } else {
        NSButton *back = [self button:@"Back" action:@selector(toRom:)];
        NSButton *quit = [self button:@"Quit" action:@selector(terminate:)];
        NSTextField *msg = label(err.length ? err : @"The build failed.", 13, NO);
        msg.textColor = NSColor.systemRedColor;
        [self setPage:vstack(@[ label(@"The build did not finish", 20, YES), msg ], 14) buttons:@[ quit, back ]];
    }
    if (self.buildNow)
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 600 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{ exit(ok ? 0 : 1); });
}

- (void)reveal:(NSButton *)b { [NSWorkspace.sharedWorkspace activateFileViewerSelectingURLs:@[ [NSURL fileURLWithPath:b.identifier] ]]; }

- (void)play:(NSButton *)b
{
    [NSWorkspace.sharedWorkspace openApplicationAtURL:[NSURL fileURLWithPath:b.identifier]
                                        configuration:[NSWorkspaceOpenConfiguration configuration]
                                    completionHandler:nil];
}

- (void)terminate:(id)s { [NSApp terminate:nil]; }

@end

int main(int argc, const char **argv)
{
    (void)argc;
    (void)argv;
    @autoreleasepool {
        NSApplication *app = [NSApplication sharedApplication];
        Builder *b = [Builder new];
        app.activationPolicy = NSApplicationActivationPolicyRegular;
        app.delegate = b;
        [app run];
    }
    return 0;
}
