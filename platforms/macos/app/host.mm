#import "app/host.h"

#import <AppKit/AppKit.h>

#include <algorithm>
#include <cmath>

namespace ge {
namespace {
NSString* const kSavedSettings = @"Settings";

NSURL* resource(NSString* name, NSString* type) { return [NSBundle.mainBundle URLForResource:name withExtension:type]; }
}

std::unique_ptr<Host> Host::create(id<MTLDevice> device, MTLPixelFormat output, const std::string& content, std::string& error) {
    auto h = std::make_unique<Host>();
    h->atlas_bytes_ = [NSData dataWithContentsOfURL:resource(@"ui", @"atlas")];
    if (!h->atlas_.read(static_cast<const uint8_t*>(h->atlas_bytes_.bytes), h->atlas_bytes_.length, error)) return nullptr;
    h->drawing_ = UiRenderer::create(device, resource(@"shaders", @"metallib"), h->atlas_, output, error);
    if (!h->drawing_ || !(h->game_ = make_game(content, h->atlas_, error))) return nullptr;
    PictureId slot = 1;
    for (const std::string& file : h->game_->pictures())
        if (!h->drawing_->load_picture(slot++, [NSURL fileURLWithPath:@((content + "/" + file).c_str())])) return error = "The picture " + file + " is missing", nullptr;
    if (const std::string problem = h->game_->problem(); !problem.empty()) NSLog(@"%s", problem.c_str());

    Machine& m = h->game_->machine();
    m.chip = [device.name stringByReplacingOccurrencesOfString:@"Apple " withString:@""].UTF8String;
    NSString* name = [NSFullUserName() componentsSeparatedByCharactersInSet:NSCharacterSet.whitespaceCharacterSet].firstObject;
    if (name.length) m.player = name.UTF8String;
    m.can_make_frames = Renderer::can_make_frames_between(device);
    return h;
}

Host::~Host() { save_settings(); }

// --- Settings ---

Settings Host::saved_settings() {
    Settings s;
    NSWorkspace* system = NSWorkspace.sharedWorkspace;
    s.reduce_motion = system.accessibilityDisplayShouldReduceMotion;
    s.solid_panels = system.accessibilityDisplayShouldReduceTransparency;
    s.read_aloud = system.voiceOverEnabled;
    if (NSString* saved = [NSUserDefaults.standardUserDefaults stringForKey:kSavedSettings]) read_text(saved.UTF8String, s);
    return s;
}

void Host::keep_settings() {
    saves_ = true;
    game_->settings() = saved_settings();
}

void Host::save_settings() const {
    if (saves_) [NSUserDefaults.standardUserDefaults setObject:@(to_text(game_->settings()).c_str()) forKey:kSavedSettings];
}

// --- Sound ---

void Host::start_sound(bool aloud) {
    aloud_ = aloud;
    std::string why;
    output_ = SoundOutput::start([this, game = game_.get(), aloud](float* out, int frames) {
        if (hushed.load(std::memory_order_relaxed)) return void(std::fill_n(out, 2 * frames, 0.f));
        game->render(out, frames);
        float most = loudest_.load(std::memory_order_relaxed);
        for (int i = 0; i < 2 * frames; ++i) most = std::max(most, std::fabs(out[i]));
        loudest_.store(most, std::memory_order_relaxed);
        if (!aloud) std::fill_n(out, 2 * frames, 0.f);
    }, why);
    if (!output_) NSLog(@"No sound: %s", why.c_str());
}

// --- Every frame ---

void Host::answer(Game::Ask ask) {
    NSPasteboard* clipboard = NSPasteboard.generalPasteboard;
    switch (ask) {
        case Game::Ask::kSaveSettings: save_settings(); break;
        case Game::Ask::kQuit: if (quit) quit(); break;
        case Game::Ask::kCopy: [clipboard clearContents], [clipboard setString:@(game_->to_copy().c_str()) forType:NSPasteboardTypeString]; break;
        case Game::Ask::kPaste: game_->enter_text([clipboard stringForType:NSPasteboardTypeString].UTF8String ?: ""); break;
    }
}

void Host::update(float seconds, float2 pixels) {
    game_->update(seconds, pixels);
    drawing_->set_shapes(game_->painter());
    pad_rumble_.run(game_->motors());
    if (const SpokenLine line = game_->take_line(); output_ && (!line.text.empty() || line.at_once)) {
        if (!voice_) voice_ = std::make_unique<SystemVoice>(aloud_);
        voice_->say(line, std::clamp(game_->settings().volume, 0.f, 1.f));
    }
    game_->machine().reads_aloud = voice_ && voice_->speaking();
    for (const Game::Ask ask : game_->take_asks()) answer(ask);
}

// --- The world ---

std::shared_ptr<Stage::World> Stage::make(id<MTLDevice> device, MTLPixelFormat output, std::shared_ptr<Scene> scene) {
    auto w = std::make_shared<World>();
    w->renderer = Renderer::create(device, resource(@"shaders", @"metallib"), *scene, output, w->error);
    w->scene = std::move(scene);
    return w;
}

bool Stage::open(std::shared_ptr<Scene> scene, std::string& error) {
    auto w = make(device_, output_, std::move(scene));
    if (!w->renderer) return error = w->error, false;
    now_ = std::move(w);
    now_->renderer->set_overlay(overlay_);
    return true;
}

bool Stage::want(const std::shared_ptr<Scene>& scene) {
    if (done_ && *done_) {
        const std::shared_ptr<World> made = *made_;
        done_ = nullptr, made_ = nullptr, coming_ = nullptr;
        if (!made->renderer) problem_ = made->error;
        else if (made->scene == scene) {
            now_->renderer->wait_until_idle();   // Both draw the same interface.
            now_ = made;
            now_->renderer->set_overlay(overlay_);
            return true;
        }
    }
    if (scene == now_->scene || done_ || !problem_.empty()) return false;
    coming_ = scene;
    done_ = std::make_shared<std::atomic<bool>>(false);
    made_ = std::make_shared<std::shared_ptr<World>>();
    const auto done = done_;
    const auto made = made_;
    id<MTLDevice> device = device_;
    const MTLPixelFormat output = output_;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        *made = make(device, output, scene);
        *done = true;
    });
    return false;
}

}  // namespace ge
