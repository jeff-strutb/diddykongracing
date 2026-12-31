#ifdef DKR_MAC_CRT
#import <Cocoa/Cocoa.h>
#include "metal/crt.h"
#include "dkr_keys.h"

static void edit(int row, int delta);

static const int defaultLevels[] = {12, 18, 8, 14};
static NSString *const keys[] = {@"CRTCurvature", @"CRTScanlines", @"CRTMask", @"CRTVignette"};
static NSString *const names[] = {@"Curvature", @"Scanlines", @"RGB mask", @"Vignette"};

@interface DkrCRT : NSObject {
    NSPanel *panel;
    NSMenuItem *toggle;
    NSButton *enabled;
    NSSlider *slider[4];
    NSTextField *value[4];
}
- (void)install:(NSMenu *)menu;
@end

@implementation DkrCRT
- (void)apply
{
    BOOL on = enabled.state == NSControlStateValueOn;
    toggle.state = enabled.state;
    int levels[4];
    for (int i = 0; i < 4; i++) {
        int n = (int)slider[i].integerValue;
        slider[i].enabled = on;
        value[i].stringValue = [NSString stringWithFormat:@"%d%%", n];
        levels[i] = n;
    }
    dkr_crt_publish(edit, on, levels);
    if (on)
        metal_crt(levels[0], levels[1], levels[2], levels[3]);
    else
        metal_crt(0, 0, 0, 0);
}

- (void)change:(id)sender
{
    if (sender == toggle)
        enabled.state = !enabled.state;
    NSUserDefaults *prefs = [NSUserDefaults standardUserDefaults];
    [prefs setBool:enabled.state forKey:@"CRTEnabled"];
    for (int i = 0; i < 4; i++)
        [prefs setInteger:slider[i].integerValue forKey:keys[i]];
    [self apply];
}

- (void)reset:(id)sender
{
    (void)sender;
    enabled.state = NSControlStateValueOff;
    for (int i = 0; i < 4; i++)
        slider[i].integerValue = defaultLevels[i];
    [self change:nil];
}

- (void)editRow:(int)row delta:(int)delta
{
    if (row == CRT_RESET) {
        [self reset:nil];
        return;
    }
    if (row == CRT_ENABLED) {
        enabled.state = delta ? delta > 0 : !enabled.state;
    } else {
        NSSlider *control = slider[row - CRT_CURVE];
        control.integerValue += delta;
        enabled.state = NSControlStateValueOn;
    }
    [self change:nil];
}

- (void)show:(id)sender
{
    (void)sender;
    [panel orderFront:nil];
}

- (void)install:(NSMenu *)menu
{
    [menu addItem:[NSMenuItem separatorItem]];
    toggle = [menu addItemWithTitle:@"CRT Effect" action:@selector(change:) keyEquivalent:@"k"];
    toggle.target = self;
    [menu addItemWithTitle:@"CRT Settings…" action:@selector(show:) keyEquivalent:@","].target = self;

    panel = [[NSPanel alloc] initWithContentRect:NSMakeRect(0, 0, 360, 252)
        styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskNonactivatingPanel
        backing:NSBackingStoreBuffered defer:NO];
    panel.title = @"CRT Settings";
    panel.releasedWhenClosed = NO;
    panel.floatingPanel = YES;
    panel.becomesKeyOnlyIfNeeded = YES;
    panel.collectionBehavior = NSWindowCollectionBehaviorFullScreenAuxiliary | NSWindowCollectionBehaviorMoveToActiveSpace;
    [panel center];

    NSUserDefaults *prefs = [NSUserDefaults standardUserDefaults];
    enabled = [NSButton checkboxWithTitle:@"CRT Effect" target:self action:@selector(change:)];
    enabled.frame = NSMakeRect(18, 208, 140, 24);
    enabled.state = [prefs boolForKey:@"CRTEnabled"];
    [panel.contentView addSubview:enabled];
    for (int i = 0; i < 4; i++) {
        CGFloat y = 169 - i * 36;
        NSTextField *label = [NSTextField labelWithString:names[i]];
        label.frame = NSMakeRect(18, y, 86, 20);
        [panel.contentView addSubview:label];
        NSInteger n = [prefs objectForKey:keys[i]] ? [prefs integerForKey:keys[i]] : defaultLevels[i];
        slider[i] = [NSSlider sliderWithValue:n minValue:0 maxValue:100 target:self action:@selector(change:)];
        slider[i].continuous = YES;
        slider[i].frame = NSMakeRect(108, y, 180, 22);
        [slider[i] setAccessibilityLabel:names[i]];
        [panel.contentView addSubview:slider[i]];
        value[i] = [NSTextField labelWithString:@""];
        value[i].alignment = NSTextAlignmentRight;
        value[i].frame = NSMakeRect(290, y, 52, 20);
        [panel.contentView addSubview:value[i]];
    }
    NSButton *reset = [NSButton buttonWithTitle:@"Restore Default" target:self action:@selector(reset:)];
    [reset sizeToFit];
    [reset setFrameOrigin:NSMakePoint(346 - reset.frame.size.width, 12)];
    [panel.contentView addSubview:reset];
    [self apply];
}
@end

static DkrCRT *controller;

static void edit(int row, int delta)
{
    dispatch_async(dispatch_get_main_queue(), ^{
        [controller editRow:row delta:delta];
    });
}

void crt_menu(NSMenu *menu)
{
    controller = [DkrCRT new];
    [controller install:menu];
}
#endif
