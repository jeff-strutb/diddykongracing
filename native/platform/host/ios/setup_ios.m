/* setup_ios.m: the first launch's screens on the iPhone and iPad (UIKit), over the game's own; the work is setup/setup.c.
 *
 *   1 the player's two ROMs, chosen in the system's file browser (Files, iCloud Drive), each checked by MD5
 *   2 the data made from them, with progress
 *   3 ready: the ROMs can be put away; Play
 *
 * After an update there is only 2, and the game starts by itself. The game's thread waits in host_setup meanwhile. The
 * file browser gives copies, in the app's temporary folder: they are deleted when the data is made. The data is in the
 * app's Application Support, left out of the device's backups, which the saves beside it are in. */
#import <UIKit/UIKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include "host.h"
#include "setup.h"

const char *setup_beside(void) { return NULL; }
const char *setup_home(void) { return host_save_dir(); }

@interface DkrSetupController : UIViewController <UIDocumentPickerDelegate>
@property int why;
@property (copy) void (^over)(int ok);
- (void)done:(int)ok error:(NSString *)err;
- (NSArray<NSString *> *)roms;
- (void)give:(NSString *)path as:(int)which;
@end

static volatile int g_cancel;

static void progress(void *ctx, double f, const char *s);

static void *work_main(void *arg)
{
    DkrSetupController *me = (__bridge_transfer DkrSetupController *)arg;
    @autoreleasepool {
        NSArray<NSString *> *rom = me.roms;
        char err[1024] = "", *name[SETUP_ROMS] = { NULL };
        int i, ok;
        for (i = 0; i < (int)rom.count; i++)
            name[i] = strdup(rom[i].fileSystemRepresentation);
        ok = setup_work(me.why, (const char *const *)name, progress, (__bridge void *)me, &g_cancel, err, sizeof err);
        for (i = 0; i < SETUP_ROMS; i++)
            free(name[i]);
        NSString *said = @(err);
        dispatch_async(dispatch_get_main_queue(), ^{ [me done:ok error:said]; });
    }
    return NULL;
}

@implementation DkrSetupController {
    UIStackView *_page;
    UILabel *_line[SETUP_ROMS], *_status;
    UIProgressView *_bar;
    UIButton *_go, *_stop;
    NSURL *_file[SETUP_ROMS];
    int _ok[SETUP_ROMS], _asked[SETUP_ROMS], _picking;
}

static void progress(void *ctx, double f, const char *s)
{
    DkrSetupController *me = (__bridge DkrSetupController *)ctx;
    NSString *said = s ? @(s) : nil;
    dispatch_async(dispatch_get_main_queue(), ^{
        [me->_bar setProgress:(float)f animated:NO];
        if (said && !g_cancel)
            me->_status.text = said;
    });
}

/* the files' paths, when both are there */
- (NSArray<NSString *> *)roms
{
    NSMutableArray *a = [NSMutableArray array];
    int i;
    for (i = 0; i < SETUP_ROMS && _file[i]; i++)
        [a addObject:_file[i].path];
    return a;
}

/* one named beforehand (setup.h) */
- (void)give:(NSString *)path as:(int)which { _file[which] = [NSURL fileURLWithPath:path]; }

- (void)viewDidLoad
{
    UIScrollView *scroll = [UIScrollView new];
    UILayoutGuide *safe, *in;
    [super viewDidLoad];
    self.overrideUserInterfaceStyle = UIUserInterfaceStyleDark;
    self.view.backgroundColor = UIColor.systemBackgroundColor;
    _page = [UIStackView new];
    _page.axis = UILayoutConstraintAxisVertical;
    _page.spacing = 12;
    scroll.translatesAutoresizingMaskIntoConstraints = NO;
    _page.translatesAutoresizingMaskIntoConstraints = NO;
    [self.view addSubview:scroll];
    [scroll addSubview:_page];
    safe = self.view.safeAreaLayoutGuide;
    in = scroll.contentLayoutGuide;
    NSLayoutConstraint *wide = [_page.widthAnchor constraintEqualToAnchor:scroll.frameLayoutGuide.widthAnchor constant:-48];
    wide.priority = 999;        /* (a tablet's page is no wider than a page) */
    [NSLayoutConstraint activateConstraints:@[
        [scroll.topAnchor constraintEqualToAnchor:safe.topAnchor], [scroll.bottomAnchor constraintEqualToAnchor:safe.bottomAnchor],
        [scroll.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor], [scroll.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor],
        [_page.topAnchor constraintEqualToAnchor:in.topAnchor constant:24], [_page.bottomAnchor constraintEqualToAnchor:in.bottomAnchor constant:-24],
        [_page.centerXAnchor constraintEqualToAnchor:scroll.frameLayoutGuide.centerXAnchor],
        [in.widthAnchor constraintEqualToAnchor:scroll.frameLayoutGuide.widthAnchor],
        wide, [_page.widthAnchor constraintLessThanOrEqualToAnchor:scroll.frameLayoutGuide.widthAnchor constant:-48], [_page.widthAnchor constraintLessThanOrEqualToConstant:620],
    ]];
    if (self.why == SETUP_ASK)
        [self ask];
    else
        [self work];
}

- (UILabel *)label:(NSString *)s style:(UIFontTextStyle)style bold:(BOOL)bold
{
    UILabel *t = [UILabel new];
    UIFont *f = [UIFont preferredFontForTextStyle:style];
    t.font = bold ? [UIFont boldSystemFontOfSize:f.pointSize] : f;
    t.numberOfLines = 0;
    t.text = s;
    [_page addArrangedSubview:t];
    return t;
}

- (UILabel *)mono:(NSString *)s
{
    UILabel *t = [self label:s style:UIFontTextStyleCaption1 bold:NO];
    t.font = [UIFont monospacedSystemFontOfSize:t.font.pointSize weight:UIFontWeightRegular];
    t.textColor = UIColor.secondaryLabelColor;
    return t;
}

- (UIButton *)button:(NSString *)s main:(BOOL)main action:(SEL)a
{
    UIButtonConfiguration *c = main ? [UIButtonConfiguration filledButtonConfiguration] : [UIButtonConfiguration grayButtonConfiguration];
    UIButton *b;
    c.title = s;
    b = [UIButton buttonWithConfiguration:c primaryAction:nil];
    [b addTarget:self action:a forControlEvents:UIControlEventPrimaryActionTriggered];
    return b;
}

/* a button of the page's own, at its right */
- (UIButton *)last:(NSString *)s main:(BOOL)main action:(SEL)a
{
    UIButton *b = [self button:s main:main action:a];
    UIStackView *row = [[UIStackView alloc] initWithArrangedSubviews:@[ [UIView new], b ]];
    [_page addArrangedSubview:row];
    return b;
}

- (void)clear
{
    int i;
    for (UIView *v in _page.arrangedSubviews)
        [v removeFromSuperview];
    for (i = 0; i < SETUP_ROMS; i++)
        _line[i] = nil;
    _bar = nil;
    _status = nil;
    _go = _stop = nil;
}

/* ---- 1: the ROMs ---- */
- (void)ask
{
    int i;
    self.why = SETUP_ASK;
    [self clear];
    [self label:@SETUP_ASK_TITLE style:UIFontTextStyleTitle1 bold:YES];
    [self label:@SETUP_ASK_TEXT style:UIFontTextStyleBody bold:NO];
    for (i = 0; i < SETUP_ROMS; i++) {
        UILabel *t = [self label:@(setup_rom_title[i]) style:UIFontTextStyleBody bold:YES];
        UIButton *b = [self button:@"Choose..." main:NO action:@selector(choose:)];
        UIStackView *row;
        b.tag = i;
        [b setContentHuggingPriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
        [b setContentCompressionResistancePriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
        [t removeFromSuperview];
        row = [[UIStackView alloc] initWithArrangedSubviews:@[ t, b ]];
        row.spacing = 8;
        row.alignment = UIStackViewAlignmentCenter;
        [_page addArrangedSubview:row];
        [self mono:[NSString stringWithFormat:@"Expected MD5\n%s", setup_rom_md5[i]]];
        _line[i] = [self mono:@"No file chosen"];
        if (_file[i])
            [self check:_file[i] as:i];
    }
    _go = [self last:@"Set Up" main:YES action:@selector(setUp)];
    [self ready];
}

- (void)ready { _go.enabled = _ok[0] && _ok[1]; }

- (void)choose:(UIButton *)b
{
    UIDocumentPickerViewController *p = [[UIDocumentPickerViewController alloc] initForOpeningContentTypes:@[ UTTypeItem ] asCopy:YES];
    _picking = (int)b.tag;
    p.delegate = self;
    [self presentViewController:p animated:YES completion:nil];
}

- (void)documentPicker:(UIDocumentPickerViewController *)p didPickDocumentsAtURLs:(NSArray<NSURL *> *)urls
{
    (void)p;
    if (urls.count)
        [self check:urls[0] as:_picking];
}

- (void)check:(NSURL *)file as:(int)which
{
    int asked = ++_asked[which];
    _file[which] = file;
    _ok[which] = 0;
    _line[which].text = [NSString stringWithFormat:@"%@: checking...", file.lastPathComponent];
    _line[which].textColor = UIColor.secondaryLabelColor;
    [self ready];
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        setup_check c;
        setup_check_rom(which, file.path.fileSystemRepresentation, &c);
        NSString *said = [NSString stringWithFormat:@"%@\nYour file's MD5\n%s\n%@\n%s", file.lastPathComponent, c.md5,
                                                    c.ok ? @"✓ matches" : @"✗ does not match", c.note];
        int ok = c.ok;
        dispatch_async(dispatch_get_main_queue(), ^{
            if (self->_asked[which] != asked)           /* (another was chosen since) */
                return;
            self->_ok[which] = ok;
            self->_line[which].text = said;
            self->_line[which].textColor = ok ? UIColor.systemGreenColor : UIColor.systemRedColor;
            [self ready];
            if (getenv("DKR_SNAPSHOT") && self->_go.enabled)    /* (a scripted run) */
                [self setUp];
        });
    });
}

/* ---- 2: the data ---- */
- (void)setUp { [self work]; }

- (void)work
{
    pthread_attr_t a;
    pthread_t t;
    [self clear];
    [self label:self.why == SETUP_ASK ? @SETUP_WORK_TITLE : @SETUP_AGAIN_TITLE style:UIFontTextStyleTitle1 bold:YES];
    _bar = [[UIProgressView alloc] initWithProgressViewStyle:UIProgressViewStyleDefault];
    [_page addArrangedSubview:_bar];
    _status = [self label:@"Starting" style:UIFontTextStyleBody bold:NO];
    [self label:@"Keep the app open until this is done." style:UIFontTextStyleBody bold:NO];
    if (self.why == SETUP_ASK)
        _stop = [self last:@"Cancel" main:NO action:@selector(stop)];
    g_cancel = 0;
    pthread_attr_init(&a);
    pthread_attr_setstacksize(&a, SETUP_STACK);
    pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
    pthread_create(&t, &a, work_main, (__bridge_retained void *)self);
    pthread_attr_destroy(&a);
}

- (void)stop
{
    g_cancel = 1;
    _stop.enabled = NO;
    _status.text = @"Stopping...";
}

/* ---- 3: the result ---- */
- (void)done:(int)ok error:(NSString *)err
{
    int i;
    if (!ok && g_cancel) {
        [self ask];
        return;
    }
    if (!ok) {
        [self clear];
        [self label:@SETUP_FAIL_TITLE style:UIFontTextStyleTitle1 bold:YES];
        [self label:err style:UIFontTextStyleBody bold:NO].textColor = UIColor.systemRedColor;
        [self last:self.why == SETUP_ASK ? @"Back" : @"Choose ROMs" main:YES action:@selector(ask)];
        return;
    }
    [[NSURL fileURLWithPath:@(setup_data_dir())] setResourceValue:@YES forKey:NSURLIsExcludedFromBackupKey error:NULL];
    for (i = 0; i < SETUP_ROMS; i++)
        if (_file[i] && [_file[i].path hasPrefix:NSTemporaryDirectory().stringByStandardizingPath])     /* (the browser's copies) */
            [NSFileManager.defaultManager removeItemAtURL:_file[i] error:NULL];
    if (self.why != SETUP_ASK) {
        self.over(1);
        return;
    }
    [self clear];
    [self label:@SETUP_DONE_TITLE style:UIFontTextStyleTitle1 bold:YES];
    [self label:@SETUP_DONE_TEXT style:UIFontTextStyleBody bold:YES];
    [self label:@"Updates of the app do not need them either. Keep a copy somewhere: the game's data and your saves are inside the app, so "
                @"deleting the app deletes them, and you would need the ROMs again." style:UIFontTextStyleBody bold:NO];
    [self last:@"Play" main:YES action:@selector(play)];
}

- (void)play { self.over(1); }
- (BOOL)prefersStatusBarHidden { return YES; }
@end

int host_setup(int why)
{
    dispatch_semaphore_t over = dispatch_semaphore_create(0);
    __block int result = 0;
    dispatch_async(dispatch_get_main_queue(), ^{
        UIWindowScene *scene = nil;
        UIWindow *w = nil;
        DkrSetupController *c = [DkrSetupController new];
        int i;
        for (UIScene *s in UIApplication.sharedApplication.connectedScenes)
            if ([s isKindOfClass:[UIWindowScene class]])
                scene = (UIWindowScene *)s;
        w = scene.windows.firstObject;
        c.why = why;
        c.modalPresentationStyle = UIModalPresentationFullScreen;
        for (i = 0; i < SETUP_ROMS; i++)
            if (setup_given[i])
                [c give:@(setup_given[i]) as:i];
        c.over = ^(int ok) {
            [w.rootViewController dismissViewControllerAnimated:NO completion:^{
                [w.rootViewController becomeFirstResponder];    /* (the keyboard is the game's again) */
                result = ok;
                dispatch_semaphore_signal(over);
            }];
        };
        [w.rootViewController presentViewController:c animated:NO completion:nil];
    });
    dispatch_semaphore_wait(over, DISPATCH_TIME_FOREVER);
    return result;
}
