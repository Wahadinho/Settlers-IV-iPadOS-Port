#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>
#import <CoreImage/CoreImage.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include "ios_platform.h"
#include "inno.h"

static NSArray<NSDictionary<NSString *, NSString *> *> *S4CurrentControls(void) {
    return @[
        @{@"key": @"1 FINGER TAP",          @"desc": @"Left Click — Select unit / menu"},
        @{@"key": @"DOUBLE TAP",            @"desc": @"Building — Open its menu"},
        @{@"key": @"GOLDEN ARROW",          @"desc": @"Side Panel — Fold away / bring back"},
        @{@"key": @"1 FINGER DRAG",         @"desc": @"Selection Box — Drag around units"},
        @{@"key": @"2 FINGERS TAP / HOLD",  @"desc": @"Right Click — 2-finger tap / hold"},
        @{@"key": @"2 FINGERS DRAG / PINCH",@"desc": @"Camera Pan & Pinch Zoom"}
    ];
}

@interface S4LauncherVC : UIViewController <UIDocumentPickerDelegate>
@property (nonatomic, strong) UIImageView *bgViewA;
@property (nonatomic, strong) UIImageView *bgViewB;
@property (nonatomic, strong) NSArray<UIImage *> *slides;
@property (nonatomic, assign) NSInteger slideIndex;
@property (nonatomic, strong) NSTimer *slideTimer;
@property (nonatomic, strong) UILabel *statusBadge;
@property (nonatomic, strong) UILabel *fileLabel;
@property (nonatomic, strong) UIProgressView *progressBar;
@property (nonatomic, strong) UILabel *progressText;
@property (nonatomic, strong) UIButton *pickBtn;
@property (nonatomic, strong) UIButton *installBtn;
@property (nonatomic, strong) UIButton *playBtn;
@property (nonatomic, strong) NSURL *pickedInstallerURL;
@property (nonatomic, assign) BOOL isInstalling;
@property (nonatomic, assign) CGFloat uiScale;
@property (nonatomic, copy) void (^onPlay)(void);
@end

static __weak S4LauncherVC *gActiveLauncher = nil;

static void S4InnoProgressCallback(uint64_t done, uint64_t total) {
    S4LauncherVC *vc = gActiveLauncher;
    if (!vc || total == 0) return;
    float pct = (float)done / (float)total;
    unsigned long long doneMB = done >> 20;
    unsigned long long totalMB = total >> 20;
    dispatch_async(dispatch_get_main_queue(), ^{
        [vc.progressBar setProgress:pct animated:YES];
        vc.progressText.text = [NSString stringWithFormat:@"Extracting: %llu / %llu MB (%.0f%%)", doneMB, totalMB, pct * 100.0f];
    });
}

@implementation S4LauncherVC

- (UIFont *)s4FontOfSize:(CGFloat)size bold:(BOOL)bold {
    UIFont *f = [UIFont fontWithName:@"Cinzel-Black" size:size];
    if (!f) f = [UIFont systemFontOfSize:size weight:bold ? UIFontWeightHeavy : UIFontWeightSemibold];
    return f;
}

- (UIImage *)applyFancyFilterToImage:(UIImage *)input {
    if (!input || (!input.CIImage && !input.CGImage)) return input;
    CIContext *ctx = [CIContext contextWithOptions:nil];
    CIImage *ci = [[CIImage alloc] initWithImage:input];
    if (!ci) return input;
    CIFilter *color = [CIFilter filterWithName:@"CIColorControls"];
    [color setValue:ci forKey:kCIInputImageKey];
    [color setValue:@(1.14) forKey:kCIInputContrastKey];
    [color setValue:@(1.10) forKey:kCIInputSaturationKey];
    [color setValue:@(-0.04) forKey:kCIInputBrightnessKey];
    ci = color.outputImage ?: ci;
    CIFilter *vignette = [CIFilter filterWithName:@"CIVignette"];
    [vignette setValue:ci forKey:kCIInputImageKey];
    [vignette setValue:@(1.35) forKey:kCIInputIntensityKey];
    [vignette setValue:@(2.2) forKey:kCIInputRadiusKey];
    ci = vignette.outputImage ?: ci;
    CGImageRef cg = [ctx createCGImage:ci fromRect:ci.extent];
    if (!cg) return input;
    UIImage *out = [UIImage imageWithCGImage:cg];
    CGImageRelease(cg);
    return out;
}

- (void)loadSlides {
    NSMutableArray<UIImage *> *arr = [NSMutableArray array];
    NSArray<NSString *> *names = @[@"1.jpeg", @"2.jpeg", @"3.jpg", @"4.jpg", @"5.jpeg"];
    for (NSString *n in names) {
        NSString *path = [[NSBundle mainBundle] pathForResource:[n stringByDeletingPathExtension] ofType:[n pathExtension]];
        if (path) {
            UIImage *raw = [UIImage imageWithContentsOfFile:path];
            UIImage *filtered = [self applyFancyFilterToImage:raw];
            if (filtered) [arr addObject:filtered];
        }
    }
    self.slides = arr;
}

- (UIButton *)makeS4ButtonWithTitle:(NSString *)title primary:(BOOL)primary {
    CGFloat s = self.uiScale;
    UIButton *btn = [UIButton buttonWithType:UIButtonTypeSystem];
    [btn setTitle:title forState:UIControlStateNormal];
    btn.titleLabel.font = [self s4FontOfSize:round((primary ? 16.5 : 13.0) * s) bold:YES];
    [btn setTitleColor:[UIColor colorWithRed:1.0 green:0.93 blue:0.74 alpha:1.0] forState:UIControlStateNormal];
    [btn setTitleColor:[UIColor colorWithWhite:0.55 alpha:0.8] forState:UIControlStateDisabled];
    CAGradientLayer *grad = [CAGradientLayer layer];
    if (primary) {
        grad.colors = @[
            (id)[UIColor colorWithRed:0.20 green:0.46 blue:0.18 alpha:0.96].CGColor,
            (id)[UIColor colorWithRed:0.10 green:0.26 blue:0.09 alpha:0.98].CGColor
        ];
    } else {
        grad.colors = @[
            (id)[UIColor colorWithRed:0.34 green:0.22 blue:0.11 alpha:0.95].CGColor,
            (id)[UIColor colorWithRed:0.19 green:0.12 blue:0.06 alpha:0.98].CGColor
        ];
    }
    grad.cornerRadius = 9.0 * s;
    grad.frame = CGRectMake(0, 0, 800, 120);
    [btn.layer insertSublayer:grad atIndex:0];
    btn.layer.cornerRadius = 9.0 * s;
    btn.layer.masksToBounds = YES;
    btn.layer.borderWidth = 1.6;
    btn.layer.borderColor = [UIColor colorWithRed:0.85 green:0.68 blue:0.30 alpha:0.9].CGColor;
    [btn.heightAnchor constraintEqualToConstant:round(40.0 * s)].active = YES;
    return btn;
}

- (void)viewDidLoad {
    [super viewDidLoad];
    gActiveLauncher = self;
    self.view.backgroundColor = [UIColor blackColor];

    CGFloat screenW = MAX(self.view.bounds.size.width, self.view.bounds.size.height);
    CGFloat s = MIN(MAX(screenW / 1180.0, 0.85), 1.30);
    self.uiScale = s;

    [self loadSlides];
    self.bgViewA = [[UIImageView alloc] initWithFrame:self.view.bounds];
    self.bgViewA.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    self.bgViewA.contentMode = UIViewContentModeScaleAspectFill;
    self.bgViewA.clipsToBounds = YES;

    self.bgViewB = [[UIImageView alloc] initWithFrame:self.view.bounds];
    self.bgViewB.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    self.bgViewB.contentMode = UIViewContentModeScaleAspectFill;
    self.bgViewB.clipsToBounds = YES;
    self.bgViewB.alpha = 0.0;

    if (self.slides.count > 0) self.bgViewA.image = self.slides[0];
    [self.view addSubview:self.bgViewA];
    [self.view addSubview:self.bgViewB];

    UIView *scrim = [[UIView alloc] initWithFrame:self.view.bounds];
    scrim.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    scrim.backgroundColor = [UIColor colorWithRed:0.05 green:0.04 blue:0.02 alpha:0.40];
    [self.view addSubview:scrim];

    UILabel *titleLbl = [[UILabel alloc] init];
    titleLbl.translatesAutoresizingMaskIntoConstraints = NO;
    titleLbl.text = @"Settlers IV iPadOS";
    titleLbl.textAlignment = NSTextAlignmentCenter;
    titleLbl.font = [self s4FontOfSize:round(46.0 * s) bold:YES];
    titleLbl.textColor = [UIColor colorWithRed:0.96 green:0.80 blue:0.38 alpha:1.0];
    titleLbl.layer.shadowColor = [UIColor blackColor].CGColor;
    titleLbl.layer.shadowOffset = CGSizeMake(0, 3);
    titleLbl.layer.shadowOpacity = 0.95;
    titleLbl.layer.shadowRadius = 5.0;
    [self.view addSubview:titleLbl];

    UILabel *subLbl = [[UILabel alloc] init];
    subLbl.translatesAutoresizingMaskIntoConstraints = NO;
    subLbl.text = @"GOLD EDITION  •  STATIC RECOMPILATION  •  METAL ENGINE";
    subLbl.textAlignment = NSTextAlignmentCenter;
    subLbl.font = [UIFont systemFontOfSize:round(12.5 * s) weight:UIFontWeightBold];
    subLbl.textColor = [UIColor colorWithRed:0.92 green:0.84 blue:0.64 alpha:0.95];
    [self.view addSubview:subLbl];

    UIStackView *leftColumn = [[UIStackView alloc] init];
    leftColumn.translatesAutoresizingMaskIntoConstraints = NO;
    leftColumn.axis = UILayoutConstraintAxisVertical;
    leftColumn.spacing = round(12.0 * s);
    leftColumn.alignment = UIStackViewAlignmentFill;
    [self.view addSubview:leftColumn];

    UIView *topBox = [[UIView alloc] init];
    topBox.backgroundColor = [UIColor colorWithRed:0.11 green:0.08 blue:0.05 alpha:0.88];
    topBox.layer.cornerRadius = 12.0 * s;
    topBox.layer.borderWidth = 2.0;
    topBox.layer.borderColor = [UIColor colorWithRed:0.83 green:0.65 blue:0.28 alpha:0.92].CGColor;

    UIStackView *topStack = [[UIStackView alloc] init];
    topStack.translatesAutoresizingMaskIntoConstraints = NO;
    topStack.axis = UILayoutConstraintAxisVertical;
    topStack.spacing = round(9.0 * s);
    [topBox addSubview:topStack];

    CGFloat pad = round(13.0 * s);
    [NSLayoutConstraint activateConstraints:@[
        [topStack.topAnchor constraintEqualToAnchor:topBox.topAnchor constant:pad],
        [topStack.bottomAnchor constraintEqualToAnchor:topBox.bottomAnchor constant:-pad],
        [topStack.leadingAnchor constraintEqualToAnchor:topBox.leadingAnchor constant:pad],
        [topStack.trailingAnchor constraintEqualToAnchor:topBox.trailingAnchor constant:-pad]
    ]];

    self.pickBtn = [self makeS4ButtonWithTitle:@"SELECT GOG .EXE" primary:NO];
    [self.pickBtn addTarget:self action:@selector(onPickInstaller) forControlEvents:UIControlEventTouchUpInside];

    self.installBtn = [self makeS4ButtonWithTitle:@"INSTALL" primary:NO];
    self.installBtn.enabled = NO;
    [self.installBtn addTarget:self action:@selector(onInstallPressed) forControlEvents:UIControlEventTouchUpInside];

    self.playBtn = [self makeS4ButtonWithTitle:@"PLAY" primary:YES];
    [self.playBtn addTarget:self action:@selector(onPlayPressed) forControlEvents:UIControlEventTouchUpInside];

    self.progressBar = [[UIProgressView alloc] initWithProgressViewStyle:UIProgressViewStyleDefault];
    self.progressBar.progressTintColor = [UIColor colorWithRed:0.88 green:0.68 blue:0.24 alpha:1.0];
    self.progressBar.trackTintColor = [UIColor colorWithWhite:0.22 alpha:0.8];
    self.progressBar.hidden = YES;

    self.progressText = [[UILabel alloc] init];
    self.progressText.font = [UIFont monospacedDigitSystemFontOfSize:round(10.0 * s) weight:UIFontWeightSemibold];
    self.progressText.textColor = [UIColor colorWithRed:0.95 green:0.86 blue:0.62 alpha:1.0];
    self.progressText.textAlignment = NSTextAlignmentCenter;
    self.progressText.numberOfLines = 2;
    self.progressText.hidden = YES;

    [topStack addArrangedSubview:self.pickBtn];
    [topStack addArrangedSubview:self.installBtn];
    [topStack addArrangedSubview:self.playBtn];
    [topStack addArrangedSubview:self.progressBar];
    [topStack addArrangedSubview:self.progressText];

    UIView *bottomBox = [[UIView alloc] init];
    bottomBox.backgroundColor = [UIColor colorWithRed:0.11 green:0.08 blue:0.05 alpha:0.86];
    bottomBox.layer.cornerRadius = 12.0 * s;
    bottomBox.layer.borderWidth = 2.0;
    bottomBox.layer.borderColor = [UIColor colorWithRed:0.83 green:0.65 blue:0.28 alpha:0.85].CGColor;

    UIStackView *bottomStack = [[UIStackView alloc] init];
    bottomStack.translatesAutoresizingMaskIntoConstraints = NO;
    bottomStack.axis = UILayoutConstraintAxisVertical;
    bottomStack.spacing = round(7.0 * s);
    [bottomBox addSubview:bottomStack];

    [NSLayoutConstraint activateConstraints:@[
        [bottomStack.topAnchor constraintEqualToAnchor:bottomBox.topAnchor constant:pad],
        [bottomStack.bottomAnchor constraintEqualToAnchor:bottomBox.bottomAnchor constant:-pad],
        [bottomStack.leadingAnchor constraintEqualToAnchor:bottomBox.leadingAnchor constant:pad],
        [bottomStack.trailingAnchor constraintEqualToAnchor:bottomBox.trailingAnchor constant:-pad]
    ]];

    self.statusBadge = [[UILabel alloc] init];
    self.statusBadge.textAlignment = NSTextAlignmentCenter;
    self.statusBadge.font = [UIFont systemFontOfSize:round(10.5 * s) weight:UIFontWeightBold];
    self.statusBadge.layer.cornerRadius = 7.0 * s;
    self.statusBadge.layer.masksToBounds = YES;
    [self.statusBadge.heightAnchor constraintEqualToConstant:round(26.0 * s)].active = YES;
    [bottomStack addArrangedSubview:self.statusBadge];

    self.fileLabel = [[UILabel alloc] init];
    self.fileLabel.text = @"No GOG installer selected";
    self.fileLabel.font = [UIFont systemFontOfSize:round(10.5 * s) weight:UIFontWeightMedium];
    self.fileLabel.textColor = [UIColor colorWithRed:0.90 green:0.85 blue:0.74 alpha:0.9];
    self.fileLabel.numberOfLines = 1;
    self.fileLabel.lineBreakMode = NSLineBreakByTruncatingMiddle;
    [bottomStack addArrangedSubview:self.fileLabel];

    UIView *sep = [[UIView alloc] init];
    sep.backgroundColor = [UIColor colorWithRed:0.62 green:0.48 blue:0.22 alpha:0.5];
    [sep.heightAnchor constraintEqualToConstant:1.0].active = YES;
    [bottomStack addArrangedSubview:sep];

    UILabel *ctrlHeader = [[UILabel alloc] init];
    ctrlHeader.text = @"TOUCH CONTROLS";
    ctrlHeader.font = [self s4FontOfSize:round(12.0 * s) bold:YES];
    ctrlHeader.textColor = [UIColor colorWithRed:0.90 green:0.74 blue:0.35 alpha:1.0];
    [bottomStack addArrangedSubview:ctrlHeader];

    for (NSDictionary<NSString *, NSString *> *item in S4CurrentControls()) {
        UIStackView *row = [[UIStackView alloc] init];
        row.axis = UILayoutConstraintAxisHorizontal;
        row.spacing = round(6.0 * s);

        UILabel *k = [[UILabel alloc] init];
        k.text = item[@"key"];
        k.font = [UIFont systemFontOfSize:round(10.0 * s) weight:UIFontWeightBold];
        k.textColor = [UIColor colorWithRed:0.98 green:0.84 blue:0.46 alpha:1.0];
        [k.widthAnchor constraintEqualToConstant:round(142.0 * s)].active = YES;

        UILabel *d = [[UILabel alloc] init];
        d.text = item[@"desc"];
        d.font = [UIFont systemFontOfSize:round(10.0 * s) weight:UIFontWeightRegular];
        d.textColor = [UIColor colorWithRed:0.88 green:0.84 blue:0.76 alpha:0.95];
        d.numberOfLines = 2;

        [row addArrangedSubview:k];
        [row addArrangedSubview:d];
        [bottomStack addArrangedSubview:row];
    }

    [leftColumn addArrangedSubview:topBox];
    [leftColumn addArrangedSubview:bottomBox];

    [NSLayoutConstraint activateConstraints:@[
        [titleLbl.topAnchor constraintEqualToAnchor:self.view.safeAreaLayoutGuide.topAnchor constant:round(12.0 * s)],
        [titleLbl.centerXAnchor constraintEqualToAnchor:self.view.centerXAnchor],
        [subLbl.topAnchor constraintEqualToAnchor:titleLbl.bottomAnchor constant:round(3.0 * s)],
        [subLbl.centerXAnchor constraintEqualToAnchor:self.view.centerXAnchor],
        [leftColumn.leadingAnchor constraintEqualToAnchor:self.view.safeAreaLayoutGuide.leadingAnchor constant:round(20.0 * s)],
        [leftColumn.centerYAnchor constraintEqualToAnchor:self.view.safeAreaLayoutGuide.centerYAnchor constant:round(32.0 * s)],
        [leftColumn.widthAnchor constraintEqualToConstant:round(340.0 * s)]
    ]];

    [self refreshGameDetection];
    if (self.slides.count > 1) {
        self.slideTimer = [NSTimer scheduledTimerWithTimeInterval:5.5 target:self selector:@selector(advanceSlide) userInfo:nil repeats:YES];
    }
}

- (void)advanceSlide {
    if (self.slides.count < 2) return;
    self.slideIndex = (self.slideIndex + 1) % self.slides.count;
    self.bgViewB.image = self.slides[self.slideIndex];
    [UIView animateWithDuration:1.4 animations:^{
        self.bgViewB.alpha = 1.0;
    } completion:^(BOOL finished) {
        self.bgViewA.image = self.bgViewB.image;
        self.bgViewB.alpha = 0.0;
    }];
}

- (BOOL)hasValidGameFiles {
    NSString *docs = [NSString stringWithUTF8String:ios_documents_path()];
    NSString *exePath = [docs stringByAppendingPathComponent:@"Exe/S4_Main.exe"];
    return [[NSFileManager defaultManager] fileExistsAtPath:exePath];
}

- (void)refreshGameDetection {
    if ([self hasValidGameFiles]) {
        self.statusBadge.text = @"✓  GAME DATA DETECTED — READY";
        self.statusBadge.backgroundColor = [UIColor colorWithRed:0.13 green:0.34 blue:0.13 alpha:0.88];
        self.statusBadge.textColor = [UIColor colorWithRed:0.68 green:0.96 blue:0.64 alpha:1.0];
        self.playBtn.enabled = YES;
        self.playBtn.alpha = 1.0;
    } else {
        self.statusBadge.text = @"!  NO GAME FILES — SELECT GOG .EXE";
        self.statusBadge.backgroundColor = [UIColor colorWithRed:0.38 green:0.18 blue:0.08 alpha:0.88];
        self.statusBadge.textColor = [UIColor colorWithRed:1.0 green:0.82 blue:0.55 alpha:1.0];
        self.playBtn.enabled = NO;
        self.playBtn.alpha = 0.45;
    }
}

- (void)onPickInstaller {
    UIDocumentPickerViewController *picker = [[UIDocumentPickerViewController alloc] initForOpeningContentTypes:@[UTTypeItem] asCopy:YES];
    picker.delegate = self;
    picker.allowsMultipleSelection = NO;
    picker.modalPresentationStyle = UIModalPresentationFormSheet;
    [self presentViewController:picker animated:YES completion:nil];
}

- (void)documentPicker:(UIDocumentPickerViewController *)controller didPickDocumentsAtURLs:(NSArray<NSURL *> *)urls {
    NSURL *url = urls.firstObject;
    if (!url) return;
    self.pickedInstallerURL = url;
    self.fileLabel.text = [NSString stringWithFormat:@"Selected: %@", url.lastPathComponent];
    self.installBtn.enabled = YES;
    self.installBtn.alpha = 1.0;
}

- (void)onInstallPressed {
    if (!self.pickedInstallerURL || self.isInstalling) return;
    self.isInstalling = YES;
    self.pickBtn.enabled = NO;
    self.installBtn.enabled = NO;
    self.playBtn.enabled = NO;
    self.progressBar.hidden = NO;
    self.progressText.hidden = NO;
    self.progressBar.progress = 0.0;
    self.progressText.text = @"Starting GOG extraction...";

    NSURL *url = self.pickedInstallerURL;
    NSString *destDir = [NSString stringWithUTF8String:ios_documents_path()];

    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        char err[512] = {0};
        bool ok = inno_unpack(url.path.UTF8String, destDir.UTF8String, S4InnoProgressCallback, err, sizeof(err));
        [[NSFileManager defaultManager] removeItemAtURL:url error:nil];

        NSString *errMsg = ok ? nil : [NSString stringWithUTF8String:err];
        dispatch_async(dispatch_get_main_queue(), ^{
            self.isInstalling = NO;
            self.pickBtn.enabled = YES;
            self.installBtn.enabled = NO;
            self.pickedInstallerURL = nil;
            if (ok) {
                self.progressBar.progress = 1.0;
                self.progressText.text = @"Installation complete!";
                [self refreshGameDetection];
            } else {
                self.progressText.text = [NSString stringWithFormat:@"Error: %@", errMsg ?: @"Failed"];
                [self refreshGameDetection];
            }
        });
    });
}

- (void)onPlayPressed {
    [self.slideTimer invalidate];
    self.slideTimer = nil;
    if (self.onPlay) {
        void (^cb)(void) = self.onPlay;
        self.onPlay = nil;
        cb();
    }
}

- (UIInterfaceOrientationMask)supportedInterfaceOrientations {
    return UIInterfaceOrientationMaskLandscape;
}

@end

void ios_show_launcher(void)
{
    @autoreleasepool {
        __block BOOL done = NO;
        UIWindowScene *activeScene = nil;
        for (UIScene *scene in [UIApplication sharedApplication].connectedScenes) {
            if ([scene isKindOfClass:[UIWindowScene class]]) {
                activeScene = (UIWindowScene *)scene;
                if (scene.activationState == UISceneActivationStateForegroundActive) break;
            }
        }
        UIWindow *win = activeScene
            ? [[UIWindow alloc] initWithWindowScene:activeScene]
            : [[UIWindow alloc] initWithFrame:[UIScreen mainScreen].bounds];
        win.windowLevel = UIWindowLevelNormal;

        S4LauncherVC *vc = [[S4LauncherVC alloc] init];
        vc.onPlay = ^{
            win.hidden = YES;
            win.rootViewController = nil;
            done = YES;
        };
        win.rootViewController = vc;
        [win makeKeyAndVisible];

        while (!done) {
            [[NSRunLoop currentRunLoop] runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.016]];
        }
    }
}

