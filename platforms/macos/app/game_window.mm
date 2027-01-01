// The window on the Mac: it gives the game a place to be drawn, keys, mouse, controller and time. What the game is, it does
// not know.
#import "app/game_window.h"

#import <Carbon/Carbon.h>
#import <QuartzCore/QuartzCore.h>

#include <algorithm>
#include <functional>
#include <memory>
#include <mutex>

#import "app/host.h"
#import "app/input.h"
#import "app/offscreen.h"
#import "app/opening_view.h"
#include "network/online.h"
#include "render/detail.h"
#include "render/display.h"

using namespace ge;

constexpr float kFrame = 1 / 60.f;

// --- The view: draws with Metal and reports input ---
@interface GameView : NSView
@property(nonatomic, readonly) CAMetalLayer* metalLayer;
@property(nonatomic, readonly) BOOL captured;  // The mouse belongs to the game, and its pointer is hidden.
@property(nonatomic) BOOL menus;               // The pointer is needed, so clicks go to the interface.
@property(nonatomic) BOOL leavesCursorAlone;   // For tests, so they never take the real cursor.
@property(nonatomic, copy) void (^tell)(const InputEvent&);
@property(nonatomic, copy) void (^typed)(NSString*);  // Letters as the player's own keyboard makes them, or pasted text.
- (void)capture;
- (void)letGo;
- (void)goBright:(BOOL)bright;  // For HDR.
@end

// Whether what is drawn can be brighter than white. All other colours look the same either way.
static void set_bright(CAMetalLayer* layer, bool bright) {
    layer.pixelFormat = bright ? kBrightFormat : MTLPixelFormatBGR10A2Unorm;
    CGColorSpaceRef space = CGColorSpaceCreateWithName(bright ? kCGColorSpaceExtendedSRGB : kCGColorSpaceSRGB);
    layer.colorspace = space;
    CGColorSpaceRelease(space);
    layer.wantsExtendedDynamicRangeContent = bright;
}

@implementation GameView {
    NSEventModifierFlags _modifiers;
    float _wheel;
}
- (instancetype)initWithFrame:(NSRect)frame {
    if ((self = [super initWithFrame:frame])) {
        self.wantsLayer = YES;
        self.layerContentsRedrawPolicy = NSViewLayerContentsRedrawNever;
    }
    return self;
}
- (CALayer*)makeBackingLayer {
    CAMetalLayer* layer = [CAMetalLayer layer];
    layer.device = MTLCreateSystemDefaultDevice();
    layer.framebufferOnly = YES;
    layer.opaque = YES;
    set_bright(layer, false);
    return layer;
}
- (CAMetalLayer*)metalLayer { return (CAMetalLayer*)self.layer; }
- (void)goBright:(BOOL)bright {
    if (self.metalLayer.wantsExtendedDynamicRangeContent != bright) set_bright(self.metalLayer, bright);
}
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)acceptsFirstMouse:(NSEvent*)event { return YES; }
- (void)fitDrawable {
    CGFloat scale = self.window ? self.window.backingScaleFactor : 2;
    self.metalLayer.contentsScale = scale;
    self.metalLayer.drawableSize = CGSizeMake(std::max(16.0, self.bounds.size.width * scale), std::max(16.0, self.bounds.size.height * scale));
}
- (void)setFrameSize:(NSSize)size {
    [super setFrameSize:size];
    [self fitDrawable];
}
- (void)viewDidChangeBackingProperties {
    [super viewDidChangeBackingProperties];
    [self fitDrawable];
}
// Where the pointer is, in pixels from the top left.
- (float2)pixelsAt:(NSEvent*)event {
    const NSPoint p = [self convertPoint:event.locationInWindow fromView:nil];
    const CGFloat scale = self.metalLayer.contentsScale;
    return {float(p.x * scale), float((self.bounds.size.height - p.y) * scale)};
}
- (void)say:(InputEvent::What)what key:(ge::Key)key repeat:(BOOL)repeat {
    if (key != ge::Key::kNone && _tell) _tell({.what = what, .key = key, .repeat = bool(repeat)});
}
- (void)capture {
    if (_captured) return;
    _captured = YES;
    if (_leavesCursorAlone) return;
    // The hidden pointer stays inside the window, so clicks never land in another app.
    const NSRect frame = [self.window convertRectToScreen:[self convertRect:self.bounds toView:nil]];
    if (!NSPointInRect(NSEvent.mouseLocation, frame)) CGWarpMouseCursorPosition(CGPointMake(NSMidX(frame), NSMaxY(NSScreen.screens.firstObject.frame) - NSMidY(frame)));
    CGAssociateMouseAndMouseCursorPosition(false);
    [NSCursor hide];
}
- (void)letGo {
    if (!_captured) return;
    _captured = NO;
    if (_leavesCursorAlone) return;
    CGAssociateMouseAndMouseCursorPosition(true);
    [NSCursor unhide];
}
- (void)button:(NSEvent*)event down:(BOOL)down {
    if (_menus && _tell) _tell({.what = InputEvent::What::kPointer, .at = [self pixelsAt:event]});
    if (down && !_menus && !_captured) return [self capture];  // This click only takes the mouse.
    [self say:down ? InputEvent::What::kPress : InputEvent::What::kRelease key:mouse_button(event.buttonNumber) repeat:NO];
}
- (void)mouseDown:(NSEvent*)event { [self button:event down:YES]; }
- (void)mouseUp:(NSEvent*)event { [self button:event down:NO]; }
- (void)rightMouseDown:(NSEvent*)event { [self button:event down:YES]; }
- (void)rightMouseUp:(NSEvent*)event { [self button:event down:NO]; }
- (void)otherMouseDown:(NSEvent*)event { [self button:event down:YES]; }
- (void)otherMouseUp:(NSEvent*)event { [self button:event down:NO]; }
- (void)travel:(NSEvent*)event {
    if (!_tell) return;
    if (_captured) _tell({.what = InputEvent::What::kLook, .by = {float(event.deltaX), float(event.deltaY)}});
    else if (_menus) _tell({.what = InputEvent::What::kPointer, .at = [self pixelsAt:event]});
}
- (void)mouseMoved:(NSEvent*)event { [self travel:event]; }
- (void)mouseDragged:(NSEvent*)event { [self travel:event]; }
- (void)rightMouseDragged:(NSEvent*)event { [self travel:event]; }
- (void)otherMouseDragged:(NSEvent*)event { [self travel:event]; }
- (void)scrollWheel:(NSEvent*)event {
    if (!_tell) return;
    const float step = event.hasPreciseScrollingDeltas ? 1.f : 12.f, y = float(event.scrollingDeltaY) * step;
    if (_menus) return _tell({.what = InputEvent::What::kScroll, .by = {float(event.scrollingDeltaX) * step, y}});
    if (event.momentumPhase != NSEventPhaseNone) return;  // Coasting on a trackpad would go on as if the player still scrolled.
    if (event.phase == NSEventPhaseBegan) _wheel = 0;
    _wheel += y;
    if (std::fabs(_wheel) < (event.hasPreciseScrollingDeltas ? 40 : 6)) return;
    const ge::Key key = _wheel > 0 ? ge::Key::kWheelUp : ge::Key::kWheelDown;
    _wheel = 0;
    [self say:InputEvent::What::kPress key:key repeat:NO];
    [self say:InputEvent::What::kRelease key:key repeat:NO];
}
- (void)keyDown:(NSEvent*)event {
    [self say:InputEvent::What::kPress key:key_for(event.keyCode) repeat:event.isARepeat];
    if (_typed && !(event.modifierFlags & (NSEventModifierFlagCommand | NSEventModifierFlagControl))) _typed(event.characters);
}
- (void)paste:(id)sender {
    NSString* text = [NSPasteboard.generalPasteboard stringForType:NSPasteboardTypeString];
    if (text && _typed) _typed(text);
}
- (void)keyUp:(NSEvent*)event { [self say:InputEvent::What::kRelease key:key_for(event.keyCode) repeat:NO]; }
- (void)flagsChanged:(NSEvent*)event {
    const std::pair<NSEventModifierFlags, ge::Key> keys[] = {
        {NSEventModifierFlagShift, ge::Key::kShift}, {NSEventModifierFlagControl, ge::Key::kControl}, {NSEventModifierFlagOption, ge::Key::kOption}, {NSEventModifierFlagCommand, ge::Key::kCommand}};
    const NSEventModifierFlags now = event.modifierFlags, changed = now ^ _modifiers;
    _modifiers = now;
    for (auto [flag, key] : keys)
        if (changed & flag) [self say:now & flag ? InputEvent::What::kPress : InputEvent::What::kRelease key:key repeat:NO];
}
@end

// --- The app ---
@interface GameAppDelegate () <CAMetalDisplayLinkDelegate>
@end

@implementation GameAppDelegate {
    std::vector<std::string> _arguments;
    NSWindow* _window;
    GameView* _view;
    OpeningView* _opening;                 // The studio's film, until the game can be seen.
    int _drawnBehind;                      // Frames of the game, while that was on top.
    NSTextField* _loading;                 // Instead of it, when something is only tried out.
    CAMetalDisplayLink* _link;
    std::unique_ptr<Host> _host;
    std::unique_ptr<Stage> _stage;         // After the host, whose interface it draws until it is gone.
    NSTimer* _unseen;
    id<NSObject> _busy;                    // Tells the system that somebody is playing.
    PadReader _pad;
    CFTimeInterval _began, _previous, _titleUpdated;

    // Timing, written from GPU completion threads.
    std::mutex _lock;
    std::vector<double> _shownAt, _gpu;
    std::vector<std::pair<double, double>> _drawn;  // For _steady: how long the graphics chip worked on each frame, and when it was done.
    double _showing;                                // How long it takes to show one, with frames in between.

    SteadyPicture _steady;
    FramePacer _pacer;
    float _rate, _displayRate;  // Frames a second: what the game aims for, and what the display can show.
    float _headroom;            // How many times brighter than white the display goes just now.

    double _testSeconds;        // Above 0 in --display-test mode.
    BOOL _playTest;             // In --play-test mode.
    BOOL _openingTest;          // In --opening-test mode.
    BOOL _test;                 // In any of these: for nobody, so in silence and without touching what the player saved.
    CFTimeInterval _launched, _openedAt;
}

- (instancetype)initWithArguments:(const std::vector<std::string>&)arguments {
    if ((self = [super init])) {
        _arguments = arguments;
        _testSeconds = std::atof(option(arguments, "--display-test", "0").c_str());
        _playTest = has_option(arguments, "--play-test");
        _openingTest = has_option(arguments, "--opening-test");
        _test = _testSeconds > 0 || _playTest || _openingTest;
    }
    return self;
}

- (Settings&)settings { return _host->game().settings(); }

- (void)applicationWillFinishLaunching:(NSNotification*)note {
    NSApp.activationPolicy = _test ? NSApplicationActivationPolicyAccessory : NSApplicationActivationPolicyRegular;  // A test has a window, but no place in the Dock.
    [self buildMenus];
}

- (void)applicationDidFinishLaunching:(NSNotification*)note {
    _window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 1440, 900)
                                          styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable
                                            backing:NSBackingStoreBuffered
                                              defer:NO];
    _window.title = @GAME_NAME;
    _window.releasedWhenClosed = NO;
    _window.collectionBehavior = NSWindowCollectionBehaviorFullScreenPrimary;
    _window.contentMinSize = NSMakeSize(640, 400);
    _window.backgroundColor = NSColor.blackColor;
    _window.acceptsMouseMovedEvents = YES;
    _window.delegate = self;
    _view = [[GameView alloc] initWithFrame:_window.contentView.bounds];
    _window.contentView = _view;
    __weak GameAppDelegate* weak = self;
    _view.tell = ^(const InputEvent& e) { [weak heard:e]; };
    [self showOpening];
    if (!_opening) {
        _loading = [NSTextField labelWithString:@"Loading…"];
        _loading.font = [NSFont systemFontOfSize:15 weight:NSFontWeightMedium];
        _loading.textColor = [NSColor colorWithWhite:1 alpha:0.7];
        _loading.translatesAutoresizingMaskIntoConstraints = NO;
        [_view addSubview:_loading];
        [NSLayoutConstraint activateConstraints:@[ [_loading.centerXAnchor constraintEqualToAnchor:_view.centerXAnchor], [_loading.centerYAnchor constraintEqualToAnchor:_view.centerYAnchor] ]];
    }
    [_window center];
    [_window makeFirstResponder:_view];
    _view.leavesCursorAlone = _test;
    if (_test) {
        // Without taking the keyboard from anyone. Only the test of the display has to be in sight, the others go behind what is open.
        _testSeconds > 0 ? [_window orderFrontRegardless] : [_window orderBack:nil];
    } else {
        _window.frameAutosaveName = @"Game";
        [_window makeKeyAndOrderFront:nil];
        [NSApp activate];
    }

    id<MTLDevice> device = _view.metalLayer.device;
    const std::string content = content_folder(_arguments);
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        std::string error;
        Host* host = Host::create(device, MTLPixelFormatBGR10A2Unorm, content, error).release();
        Stage* stage = nullptr;
        if (host) {
            stage = new Stage(device, MTLPixelFormatBGR10A2Unorm, host->overlay());
            if (!stage->open(host->game().scene(), error)) delete stage, stage = nullptr;
        }
        NSString* message = @(error.c_str());
        dispatch_async(dispatch_get_main_queue(), ^{ [self startWith:host stage:stage error:message]; });
    });
}

- (void)giveUp:(NSString*)why {
    [_opening stop];
    _opening = nil;
    if (_test) {  // Nobody is there to close a message.
        fprintf(stderr, "The game could not start: %s\n", why.UTF8String);
        exit(1);
    }
    NSAlert* alert = [NSAlert new];
    alert.messageText = @GAME_NAME " could not start";
    alert.informativeText = why;
    [alert runModal];
    [NSApp terminate:nil];
}

- (void)startWith:(Host*)host stage:(Stage*)stage error:(NSString*)error {
    _host.reset(host);
    _stage.reset(stage);
    if (!host || !stage) return [self giveUp:error];
    Game& game = host->game();
    if (!_test) host->keep_settings();
    game.go_online(friends_on_this_network());
    host->hushed = _opening != nil;
    host->quit = [] { [NSApp terminate:nil]; };
    if (!(_testSeconds > 0)) host->start_sound(!_test);
    const std::string first = option(_arguments, "--screen", _testSeconds > 0 ? "play" : "");
    if (!first.empty() && !game.show_screen(first)) return [self giveUp:@"There is no screen with that name"];
    _view.typed = ^(NSString* text) { host->game().enter_text(text.UTF8String ?: ""); };
    _view.menus = YES;
    [_loading removeFromSuperview];
    __weak GameAppDelegate* weak = self;
    _unseen = [NSTimer timerWithTimeInterval:1.0 / 30 repeats:YES block:^(NSTimer*) { [weak playUnseen]; }];
    [NSRunLoop.mainRunLoop addTimer:_unseen forMode:NSRunLoopCommonModes];
    _began = _previous = CACurrentMediaTime();
    _link = [[CAMetalDisplayLink alloc] initWithMetalLayer:_view.metalLayer];
    _link.delegate = self;
    _link.preferredFrameLatency = 1;
    [self matchDisplay];
    [_link addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
    if (_playTest) [self performSelector:@selector(runPlayTest) withObject:nil afterDelay:0];
}

// --- The studio's film ---

// It is shown whole on the first launch after an install or an update, and only its end on others. --opening first, later or none
// chooses one of these.
- (void)showOpening {
    static NSString* const kSeen = @"OpeningSeen";
    const std::string asked = option(_arguments, "--opening", "");
    if (_testSeconds > 0 || _playTest || has_option(_arguments, "--screen") || asked == "none") return;
    NSDate* built = nil;
    [NSBundle.mainBundle.executableURL getResourceValue:&built forKey:NSURLContentModificationDateKey error:nil];
    NSString* const version = [NSString stringWithFormat:@"%@ %.0f", NSBundle.mainBundle.infoDictionary[@"CFBundleShortVersionString"], built.timeIntervalSince1970];
    Settings settings = Host::saved_settings();
    if (_openingTest) settings = {}, settings.volume = 0;
    const BOOL whole = asked == "first" || (asked != "later" && ![[NSUserDefaults.standardUserDefaults stringForKey:kSeen] isEqualToString:version]);
    _launched = CACurrentMediaTime();
    _opening = [[OpeningView alloc] initWithFrame:_view.bounds whole:whole settings:settings content:content_folder(_arguments)];
    [_view addSubview:_opening];
    _view.menus = YES;  // So that a click does not take the mouse.
    __weak GameAppDelegate* weak = self;
    _opening.always = ^{ [weak whileOpening]; };
    _opening.nearly = ^{ [weak drawAgain]; };
    const BOOL test = _openingTest;
    _opening.opens = ^{
        if (!test) [NSUserDefaults.standardUserDefaults setObject:version forKey:kSeen];
        [weak openingOpens];
    };
    _opening.over = ^{ [weak openingIsOver]; };
}
- (void)openingOpens {
    _openedAt = CACurrentMediaTime();
    if (_host) _host->hushed = false;
}
- (void)openingIsOver {
    _opening = nil;
    [self drawAgain];
    if (_openingTest) [self performSelector:@selector(finishOpeningTest) withObject:nil afterDelay:1];
}
// Behind the film the game only draws until everything it needs is loaded, and again shortly before it can be seen.
- (void)drawAgain { _link.paused = NO; }
- (void)drewBehindOpening {
    if (!_opening || _opening.opened || ++_drawnBehind != 4) return;  // The first frames are slow, and nobody sees them.
    _link.paused = YES;
    [_opening gameIsReady];
}
- (void)whileOpening {
    if (_opening.opened) return;
    // Where nobody sees the window nothing is drawn, and nobody has to wait for it.
    if (_link && !(_window.occlusionState & NSWindowOcclusionStateVisible) && CACurrentMediaTime() - _began > 1) [_opening gameIsReady];
    if (_openingTest && option(_arguments, "--opening-test", "") == "skip" && CACurrentMediaTime() - _launched > 1.5) [self key:kVK_Space text:@" " down:YES], [self key:kVK_Space text:@" " down:NO];
    if (!_link || _link.paused) _pad.read([self](const InputEvent& e) { [self heard:e]; });
}

// Everything the player does with keys, mouse and controller. Any key ends the film.
- (void)heard:(const InputEvent&)e {
    if (_opening && !_opening.opened) {
        if (e.what == InputEvent::What::kPress && !e.repeat && !starts_a_shortcut(e.key)) [_opening skip];
        if (e.what != InputEvent::What::kPointer) return;
    }
    if (_host) _host->game().handle(e);
}

// --- Every frame ---

// Safe to call more than once. Invalidating the same display link twice crashes inside QuartzCore.
- (void)stopDrawing {
    [_link invalidate];
    _link = nil;
}

// Asks for as many frames as the player wants, or as the display can show.
- (void)matchDisplay {
    constexpr float kRates[] = {0, 60, 90, 120};
    NSScreen* const screen = _window.screen ?: NSScreen.mainScreen;
    const float most = float(screen.maximumFramesPerSecond), wanted = _host ? kRates[std::clamp([self settings].frame_rate, 0, 3)] : 0;
    const float rate = wanted > 0 ? std::min(wanted, most) : most;
    if (!_link || (rate == _rate && most == _displayRate)) return;
    _rate = rate, _displayRate = most;
    // A display can only show each frame for a whole number of its own. For anything else _pacer leaves some out.
    const bool even = std::fabs(most / rate - std::round(most / rate)) < 0.01f;
    _link.preferredFrameRateRange = CAFrameRateRangeMake(std::min(60.f, rate), even ? rate : most, rate);
}
- (void)windowDidChangeScreen:(NSNotification*)note { [self matchDisplay]; }

// How many times brighter than white this display can go just now. It changes with its brightness and with the room.
- (void)matchBrightness:(float)passed {
    NSScreen* const screen = _window.screen ?: NSScreen.mainScreen;
    const Settings& s = [self settings];
    const bool can = screen.maximumPotentialExtendedDynamicRangeColorComponentValue > 1, bright = can && s.hdr;
    Machine& machine = _host->game().machine();
    machine.displays_hz = int(screen.maximumFramesPerSecond), machine.display_is_bright = can;
    [_view goBright:bright];
    const float most = s.soften_flashes ? 1.5f : GE_MOST_HEADROOM;
    const float now = bright ? std::clamp(float(screen.maximumExtendedDynamicRangeColorComponentValue), 1.f, most) : 1;
    const float before = std::max(_headroom, 1.f);
    _headroom = bright ? before + (now - before) * std::min(1.f, passed * 2) : 1;  // Slowly, so that nobody sees it change.
}

// Draws as the player chose, and with less when frames take too long.
- (void)prepare:(Renderer&)renderer {
    const Settings& s = [self settings];
    const bool playing = _host->game().playing();
    // With frames in between there is twice as long for each one that is drawn, but both also have to be shown.
    const bool between = renderer.makes_frames_between();
    _steady.aim(Quality(s.quality), Upscaling(s.upscaling), (between ? 2 : 1) / double(_rate));
    std::vector<std::pair<double, double>> drawn;
    {
        std::lock_guard<std::mutex> hold(_lock);
        drawn.swap(_drawn);
    }
    for (const auto& [took, at] : drawn) _steady.drew(took + (between ? 2 * _showing : 0), at);
    renderer.set_options({.quality = _steady.quality(), .scale = _steady.scale(), .motion_blur = s.motion_blur, .frames_between = s.frames_between && playing,
                          .less_when_blurred = true, .headroom = _headroom});
}

- (void)metalDisplayLink:(CAMetalDisplayLink*)link needsUpdate:(CAMetalDisplayLinkUpdate*)update {
    const CFTimeInterval now = update.targetPresentationTimestamp;
    [self matchDisplay];
    if (!_pacer.due(now, _rate < _displayRate ? _rate : 0)) return;
    const float passed = float(std::clamp(now - _previous, 0.0, 0.25));
    _previous = now;
    const float seconds = float(now - _began);
    id<CAMetalDrawable> drawable = update.drawable;
    [self playFor:passed];

    Game& game = _host->game();
    if (_stage->want(game.scene())) game.on_show(_stage->scene());
    if (const std::string problem = _stage->take_problem(); !problem.empty()) return [self giveUp:@(problem.c_str())];
    Renderer& renderer = _stage->renderer();
    [self matchBrightness:passed];
    [self prepare:renderer];
    renderer.resize(uint32_t(drawable.texture.width), uint32_t(drawable.texture.height));
    CameraPose camera = game.camera();
    if (_testSeconds > 0) camera.yaw += seconds * 0.5f;  // Something has to move.

    __weak GameAppDelegate* weak = self;
    [drawable addPresentedHandler:^(id<MTLDrawable> d) { [weak shownAt:d.presentedTime]; }];
    renderer.draw(_stage->scene(), camera, seconds, drawable.texture, drawable, [weak](const FrameTiming& t) { [weak drew:t]; });

    [self drewBehindOpening];
    if (now - _titleUpdated > 0.5) {
        _titleUpdated = now;
        [self showTiming];
    }
    if (_testSeconds > 0 && seconds > _testSeconds) {
        [self stopDrawing];
        renderer.wait_until_idle();
        [self finishDisplayTest];
    }
}

// Nothing is drawn while the window is covered or minimized, but the others play on.
- (void)playUnseen {
    const CFTimeInterval now = CACurrentMediaTime();
    if (!_link || now - _previous < 0.1) return;
    if (!_host->game().playing() && !_test) return;  // Menus nobody sees can wait, but not in a test.
    const float passed = float(std::min(now - _previous, 0.25));
    _previous = now;
    [self playFor:passed];
}

- (void)playFor:(float)passed {
    _pad.read([self](const InputEvent& e) { [self heard:e]; });
    Game& game = _host->game();
    game.set_pad_brand(_pad.brand());
    const CGSize size = _view.metalLayer.drawableSize;
    _host->update(passed, {float(size.width), float(size.height)});

    // The game takes the mouse as soon as nothing on screen needs it, and gives it back when something does.
    const BOOL menus = game.wants_pointer();
    if (menus != _view.menus) {
        _view.menus = menus;
        if (menus) [_view letGo];
        else if (_window.isKeyWindow || _test) [_view capture];
    }
    if (game.playing() == (_busy != nil)) return;
    if (!_busy) return void(_busy = [NSProcessInfo.processInfo beginActivityWithOptions:NSActivityUserInitiated | NSActivityLatencyCritical | NSActivityIdleDisplaySleepDisabled reason:@"Playing"]);
    [NSProcessInfo.processInfo endActivity:_busy];
    _busy = nil;
}

- (void)shownAt:(CFTimeInterval)time {
    if (time <= 0) return;  // Never reached the screen.
    std::lock_guard<std::mutex> hold(_lock);
    _shownAt.push_back(time);
}
- (void)drew:(const FrameTiming&)t {
    std::lock_guard<std::mutex> hold(_lock);
    if (t.only_shown) return void(_showing = t.gpu_ms / 1000);
    _gpu.push_back(t.gpu_ms);
    if (_testSeconds <= 0) _drawn.push_back({t.gpu_ms / 1000, CACurrentMediaTime()});
}

- (void)showTiming {
    std::lock_guard<std::mutex> hold(_lock);
    if (_testSeconds > 0 || _shownAt.size() < 2 || _gpu.empty()) return;
    const double rate = double(_shownAt.size() - 1) / (_shownAt.back() - _shownAt.front());
    double gpu = 0;
    for (double g : _gpu) gpu += g / double(_gpu.size());
    NSString* const size = _steady.scale() < 1 ? [NSString stringWithFormat:@" · Drawn at %.0f%%", double(_steady.scale()) * 100] : @"";
    _window.subtitle = [NSString stringWithFormat:@"%.0f fps · GPU %.1f ms%@%@", rate, gpu, size, _view.menus || _view.captured ? @"" : @" · Click to look around"];
    _host->game().machine().frames_a_second = int(rate + 0.5);
    _shownAt.erase(_shownAt.begin(), _shownAt.end() - 1);
    _gpu.clear();
}

- (void)windowDidResignKey:(NSNotification*)note {
    [_view letGo];
    if (_host) _host->game().handle({.what = InputEvent::What::kLoseFocus});
}
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)app { return YES; }
- (BOOL)applicationSupportsSecureRestorableState:(NSApplication*)app { return YES; }
- (void)applicationWillTerminate:(NSNotification*)note {
    [_opening stop];
    [_view letGo];
    [_unseen invalidate];
    [self stopDrawing];
    if (_stage) _stage->renderer().wait_until_idle();
    _stage.reset();
    _host.reset();  // Saves the settings and says goodbye to the others.
}

// --- Tests: real events through the window. None of them touch the user's cursor. ---

- (void)finish:(bool)ok {
    fflush(stdout);
    [self stopDrawing];
    _stage->renderer().wait_until_idle();
    exit(ok ? 0 : 1);
}
- (void)key:(unsigned short)code text:(NSString*)text down:(BOOL)down {
    [_window sendEvent:[NSEvent keyEventWithType:down ? NSEventTypeKeyDown : NSEventTypeKeyUp location:NSZeroPoint modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime
                                    windowNumber:_window.windowNumber context:nil characters:text charactersIgnoringModifiers:text isARepeat:NO keyCode:code]];
}
- (void)type:(unsigned short)code text:(NSString*)text {
    [self key:code text:text down:YES];
    [self playFor:kFrame];
    [self key:code text:text down:NO];
    [self playFor:kFrame];
}

// The film has gone. A moment later the game has to be there, and to be heard.
- (void)finishOpeningTest {
    const bool skips = option(_arguments, "--opening-test", "") == "skip";
    const bool heard = !_host->can_be_heard() || [self within:10 until:[self] { return self->_host->loudest_sound() > 0; }];
    const bool ok = !_opening && !_host->hushed && heard && _view.subviews.count == 0;
    printf("opening %s: %s after %.1f s, %s\n", ok ? "ok" : "FAILED", skips ? "skipped" : "opened", _openedAt - _launched, heard ? "and the game is heard" : "and the game stays silent");
    [self finish:ok];
}

// Lets the game run in real time until something is true. Slow machines get plenty of it.
- (bool)within:(float)seconds until:(const std::function<bool()>&)done {
    const CFTimeInterval end = CACurrentMediaTime() + seconds;
    while (CACurrentMediaTime() < end) {
        if (done()) return true;  // Asked once: the answer may be another one the next time.
        [NSRunLoop.mainRunLoop runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.01]];
    }
    return done();
}

// From the first screen into the game, walks, looks around, pauses and goes back. It expects what every game here has in
// common: Return on the first screen begins, W walks, Escape pauses. Change it if yours differs.
- (void)runPlayTest {
    Game& game = _host->game();
    bool all = true;
    const auto check = [&](bool ok, const char* what) {
        printf("%-6s %s\n", ok ? "ok" : "FAILED", what);
        all = all && ok;
    };
    check([self within:60 until:[self] { std::lock_guard<std::mutex> hold(self->_lock); return !self->_gpu.empty() || !(self->_window.occlusionState & NSWindowOcclusionStateVisible); }], "the first screen is drawn");
    if (_host->can_be_heard()) check([self within:20 until:[self] { return self->_host->loudest_sound() > 0; }], "it can be heard");
    const NSSize asked = NSMakeSize(900, 600);
    [_window setContentSize:asked];
    const CGSize size = _view.metalLayer.drawableSize;
    const CGFloat scale = _window.backingScaleFactor;
    check(size.width == asked.width * scale && size.height == asked.height * scale, "the picture follows the size of the window");

    [self type:kVK_Return text:@"\r"];
    check([self within:60 until:[&] { return game.playing() && !game.wants_pointer(); }], "Return begins to play");
    check(_view.captured, "the mouse belongs to the game");
    const CameraPose before = game.camera();
    CGEventRef moved = CGEventCreateMouseEvent(nullptr, kCGEventMouseMoved, CGPointMake(100, 100), kCGMouseButtonLeft);
    CGEventSetIntegerValueField(moved, kCGMouseEventDeltaX, 40);
    [_view mouseMoved:[NSEvent eventWithCGEvent:moved]];
    CFRelease(moved);
    [self within:0.2f until:[] { return false; }];
    check(std::fabs(game.camera().yaw - before.yaw) > 0.01f, "the mouse looks around");
    const float3 from = game.camera().position;
    [self key:kVK_ANSI_W text:@"w" down:YES];
    check([self within:20 until:[&] { return length(game.camera().position - from) > 1; }], "W walks");
    [self key:kVK_ANSI_W text:@"w" down:NO];
    [self type:kVK_Escape text:@"\x1b"];
    check(game.wants_pointer() && !_view.captured, "Escape pauses and gives the mouse back");
    [self type:kVK_Escape text:@"\x1b"];
    check(!game.wants_pointer() && _view.captured, "and Escape goes on");
    [self finish:all];
}
- (void)finishDisplayTest {
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 300 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
        std::lock_guard<std::mutex> hold(self->_lock);
        double refresh = 1.0 / double((self->_window.screen ?: NSScreen.mainScreen).maximumFramesPerSecond);
        std::vector<double> gaps;
        size_t late = 0, paused = 0;
        std::sort(self->_shownAt.begin(), self->_shownAt.end());
        for (size_t i = 61; i < self->_shownAt.size(); ++i) {  // The first half second is start-up.
            double gap = self->_shownAt[i] - self->_shownAt[i - 1];
            if (gap > 0.5) {  // The window was covered or the screen slept, so nothing was due.
                ++paused;
                continue;
            }
            gaps.push_back(gap * 1000);
            if (gap > refresh * 1.5) ++late;
        }
        std::sort(gaps.begin(), gaps.end());
        double total = 0;
        for (double g : gaps) total += g;
        if (gaps.empty()) printf("{\"error\": \"the window was not shown long enough, on screen: %s\"}\n", (self->_window.occlusionState & NSWindowOcclusionStateVisible) ? "yes" : "no");
        else
            printf("{\"width\": %.0f, \"height\": %.0f, \"refresh_hz\": %.0f, \"frames_shown\": %zu, \"average_fps\": %.2f, \"p99_gap_ms\": %.2f, \"worst_gap_ms\": %.2f, \"late_frames\": %zu, \"times_hidden\": %zu}\n",
                   self->_view.metalLayer.drawableSize.width, self->_view.metalLayer.drawableSize.height, 1 / refresh, gaps.size(), 1000.0 * double(gaps.size()) / total,
                   gaps[size_t(double(gaps.size()) * 0.99)], gaps.back(), late, paused);
        fflush(stdout);
        [NSApp terminate:nil];
    });
}

// --- The menu bar ---

// For looking at it while it is made: another time of day, another look, or one of the screens with made-up players.
- (void)changeLight:(NSMenuItem*)item {
    if (_link) _stage->scene().daylight.change_to(Phase(item.tag));
}
// Light bounces anew, so this takes a moment.
- (void)changeLook:(NSMenuItem*)item {
    if (!_link) return;
    std::string error;
    const auto looks = load_looks(content_folder(_arguments) + "/looks/" + item.title.UTF8String + ".json", error);
    if (!looks) return NSLog(@"%s", error.c_str());
    const std::shared_ptr<Scene> scene = _host->game().scene();
    scene->daylight.use(looks);
    _stage->renderer().wait_until_idle();
    if (!_stage->open(scene, error)) NSLog(@"%s", error.c_str());
}
- (void)showScreen:(NSMenuItem*)item {
    if (_host) _host->game().show_screen(item.title.UTF8String);
}
// The names of looks and screens are only known once the game is there.
- (void)menuNeedsUpdate:(NSMenu*)menu {
    if (menu.numberOfItems || !_host) return;
    if ([menu.title isEqualToString:@"Screen"])
        for (const std::string& name : _host->game().screens()) [menu addItemWithTitle:@(name.c_str()) action:@selector(showScreen:) keyEquivalent:@""];
    else
        for (NSString* file in [[NSFileManager.defaultManager contentsOfDirectoryAtPath:@((content_folder(_arguments) + "/looks").c_str()) error:nil] sortedArrayUsingSelector:@selector(compare:)])
            if ([file.pathExtension isEqualToString:@"json"]) [menu addItemWithTitle:file.stringByDeletingPathExtension action:@selector(changeLook:) keyEquivalent:@""];
}

- (void)buildMenus {
    NSString* name = @GAME_NAME;
    NSMenu* bar = [NSMenu new];
    auto add = [&](NSString* title) {
        NSMenuItem* item = [bar addItemWithTitle:title action:nil keyEquivalent:@""];
        item.submenu = [[NSMenu alloc] initWithTitle:title];
        return item.submenu;
    };
    NSMenu* app = add(name);
    [app addItemWithTitle:[@"About " stringByAppendingString:name] action:@selector(orderFrontStandardAboutPanel:) keyEquivalent:@""];
    [app addItem:NSMenuItem.separatorItem];
    [app addItemWithTitle:[@"Hide " stringByAppendingString:name] action:@selector(hide:) keyEquivalent:@"h"];
    NSMenuItem* others = [app addItemWithTitle:@"Hide Others" action:@selector(hideOtherApplications:) keyEquivalent:@"h"];
    others.keyEquivalentModifierMask = NSEventModifierFlagCommand | NSEventModifierFlagOption;
    [app addItemWithTitle:@"Show All" action:@selector(unhideAllApplications:) keyEquivalent:@""];
    [app addItem:NSMenuItem.separatorItem];
    [app addItemWithTitle:[@"Quit " stringByAppendingString:name] action:@selector(terminate:) keyEquivalent:@"q"];
    [add(@"Edit") addItemWithTitle:@"Paste" action:@selector(paste:) keyEquivalent:@"v"];
    NSMenu* view = add(@"View");
    NSMenuItem* full = [view addItemWithTitle:@"Enter Full Screen" action:@selector(toggleFullScreen:) keyEquivalent:@"f"];
    full.keyEquivalentModifierMask = NSEventModifierFlagCommand | NSEventModifierFlagControl;
    [view addItem:NSMenuItem.separatorItem];
    NSArray<NSString*>* times = @[ @"Morning", @"Day", @"Evening" ];
    for (int i = 0; i < kPhaseCount; ++i)
        [view addItemWithTitle:times[NSUInteger(i)] action:@selector(changeLight:) keyEquivalent:[NSString stringWithFormat:@"%d", i + 1]].tag = i;
    for (NSString* title in @[ @"Look", @"Screen" ]) {
        NSMenuItem* more = [view addItemWithTitle:title action:nil keyEquivalent:@""];
        more.submenu = [[NSMenu alloc] initWithTitle:title];
        more.submenu.delegate = self;
    }
    NSMenu* window = add(@"Window");
    [window addItemWithTitle:@"Minimize" action:@selector(performMiniaturize:) keyEquivalent:@"m"];
    [window addItemWithTitle:@"Zoom" action:@selector(performZoom:) keyEquivalent:@""];
    [window addItemWithTitle:@"Close" action:@selector(performClose:) keyEquivalent:@"w"];
    NSApp.mainMenu = bar;
    NSApp.windowsMenu = window;
}
@end
