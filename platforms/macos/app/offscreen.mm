#import "app/offscreen.h"

#import <Foundation/Foundation.h>
#import <ImageIO/ImageIO.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <map>
#include <mutex>
#include <optional>
#include <sstream>

#import "app/chip_watch.h"
#import "app/host.h"
#import "app/settings_check.h"
#import "metal/light_file.h"
#import "metal/opening_film.h"
#import "metal/pictures.h"
#include "scene/greybox.h"
#include "scene/light_card.h"
#include "scene/map_file.h"
#include "scene/map_scene.h"

namespace ge {

std::string option(const std::vector<std::string>& a, const std::string& name, const std::string& fallback) {
    for (size_t i = 0; i + 1 < a.size(); ++i)
        if (a[i] == name) return a[i + 1];
    return fallback;
}
bool has_option(const std::vector<std::string>& a, const std::string& name) { return std::find(a.begin(), a.end(), name) != a.end(); }
std::string content_folder(const std::vector<std::string>& args) { return option(args, "--content", std::string(NSBundle.mainBundle.resourcePath.UTF8String) + "/content"); }

CameraPose tour(float progress) {
    struct Stop {
        float3 at, look;
    };
    static const Stop stops[] = {
        {{5.2f, 1.7f, 11.5f}, {-2.5f, 1.4f, -6}}, {{2.2f, 1.6f, 7.6f}, {-4, 1.1f, 3.4f}},     {{-3.0f, 1.5f, 7.4f}, {-3.4f, 1.0f, 4.6f}},
        {{-6.4f, 1.6f, 4.2f}, {-9, 1.4f, -2}},    {{-7.0f, 1.65f, 0.3f}, {-13, 1.3f, 0}},     {{-10.5f, 1.65f, 0.4f}, {-14.5f, 1.0f, -1.8f}},
        {{-10.2f, 1.65f, 1.0f}, {-4, 1.4f, -2}},  {{-6.0f, 1.65f, -4.5f}, {-5, 1.3f, -9}},    {{0.5f, 1.7f, -6.0f}, {5, 1.4f, -10}},
        {{7.5f, 1.7f, -3.0f}, {0, 1.6f, 3}},      {{8.4f, 1.7f, 4.5f}, {-3, 1.6f, -4}},       {{5.2f, 1.7f, 11.5f}, {-2.5f, 1.4f, -6}}};
    const int n = int(std::size(stops));
    float t = saturate(progress) * (n - 1);
    int i = std::min(int(t), n - 2);
    float k = t - i;
    auto curve = [&](auto get) {
        float3 a = get(stops[std::max(i - 1, 0)]), b = get(stops[i]), c = get(stops[i + 1]), d = get(stops[std::min(i + 2, n - 1)]);
        return 0.5f * (2 * b + (c - a) * k + (2 * a - 5 * b + 4 * c - d) * (k * k) + (3 * b - a - 3 * c + d) * (k * k * k));
    };
    CameraPose p;
    p.position = curve([](const Stop& s) { return s.at; });
    float3 d = normalize(curve([](const Stop& s) { return s.look; }) - p.position);
    p.yaw = std::atan2(-d.x, -d.z);
    p.pitch = std::asin(d.y);
    return p;
}

namespace {

double percentile(std::vector<double> v, double p) {
    if (v.empty()) return 0;
    std::sort(v.begin(), v.end());
    return v[std::min(v.size() - 1, size_t(p * double(v.size())))];
}
double mean(const std::vector<double>& v) {
    double s = 0;
    for (double x : v) s += x;
    return v.empty() ? 0 : s / double(v.size());
}
NSDictionary* summary(const std::vector<double>& v) {
    return @{@"average" : @(mean(v)), @"fastest_tenth" : @(percentile(v, 0.1)), @"median" : @(percentile(v, 0.5)), @"p99" : @(percentile(v, 0.99)), @"worst" : @(percentile(v, 1))};
}

id<MTLBuffer> read_pixels(id<MTLDevice> device, id<MTLTexture> texture) {
    NSUInteger w = texture.width, h = texture.height, row = w * 4;
    id<MTLBuffer> pixels = [device newBufferWithLength:row * h options:MTLResourceStorageModeShared];
    id<MTLCommandBuffer> c = [[device newCommandQueue] commandBuffer];
    id<MTLBlitCommandEncoder> b = [c blitCommandEncoder];
    [b copyFromTexture:texture sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0) sourceSize:MTLSizeMake(w, h, 1)
                       toBuffer:pixels destinationOffset:0 destinationBytesPerRow:row destinationBytesPerImage:row * h];
    [b endEncoding];
    [c commit];
    [c waitUntilCompleted];
    return pixels;
}

// Draws the light card at each time of day and compares it with the art book.
bool light_matches(Renderer& renderer, Scene& scene, id<MTLDevice> device, id<MTLTexture> target) {
    bool all = true;
    for (int phase = 0; phase < kPhaseCount; ++phase) {
        scene.daylight.set(Phase(phase));
        for (int i = 0; i < 60; ++i)
            @autoreleasepool { renderer.draw(scene, light_card_camera(), 0, target, nil, nullptr); }
        renderer.wait_until_idle();
        id<MTLBuffer> pixels = read_pixels(device, target);
        auto* bytes = static_cast<const uint8_t*>(pixels.contents);
        for (const LightCheck& check : kLightChecks) {
            const int reach = 6, w = int(target.width), cx = int(check.x * float(w)), cy = int(check.y * float(target.height));
            int sum[3] = {};
            for (int y = cy - reach; y <= cy + reach; ++y)
                for (int x = cx - reach; x <= cx + reach; ++x)
                    for (int c = 0; c < 3; ++c) sum[c] += bytes[(y * w + x) * 4 + 2 - c];
            const int n = (2 * reach + 1) * (2 * reach + 1);
            bool ok = true;
            for (int c = 0; c < 3; ++c) ok = ok && std::abs(sum[c] / n - check.rgb[phase][c]) <= kLightCheckTolerance;
            static const char* const names[kPhaseCount] = {"morning", "day", "evening"};
            printf("%-6s %-8s %-22s art book %3d %3d %3d, game %3d %3d %3d\n", ok ? "ok" : "FAILED", names[phase], check.name, check.rgb[phase][0], check.rgb[phase][1], check.rgb[phase][2],
                   sum[0] / n, sum[1] / n, sum[2] / n);
            all = all && ok;
        }
    }
    return all;
}

CameraPose looking(float3 from, float3 at, float degrees) {
    const float3 ahead = normalize(at - from);
    return {.position = from, .yaw = std::atan2(-ahead.x, -ahead.z), .pitch = std::asin(ahead.y), .field_of_view = degrees};
}

// Looks around the plaza for black patches. One bad number in one pixel can spread into a large one.
bool nothing_is_black(Renderer& renderer, Scene& scene, id<MTLDevice> device, id<MTLTexture> target) {
    bool all = true;
    for (int stop = 0; stop <= 24; ++stop) {
        CameraPose camera = tour(float(stop) / 24);
        scene.daylight.set(Phase(stop % kPhaseCount));
        if (stop == 24) {  // Where one was found.
            camera = looking({3.6f, 1.6f, 9}, {2.4f, 1, 6.4f}, 60);
            scene.daylight.set(Phase::kDay);
        }
        for (int i = 0; i < 6; ++i)
            @autoreleasepool { renderer.draw(scene, camera, 2, target, nil, nullptr); }
        renderer.wait_until_idle();
        id<MTLBuffer> pixels = read_pixels(device, target);
        auto* bytes = static_cast<const uint8_t*>(pixels.contents);
        size_t black = 0;
        const size_t count = target.width * target.height;
        for (size_t i = 0; i < count; ++i) black += bytes[i * 4] + bytes[i * 4 + 1] + bytes[i * 4 + 2] == 0;
        if (black * 200 < count) continue;
        printf("FAILED stop %d: %.1f%% of the picture is black\n", stop, double(black) * 100 / double(count));
        all = false;
    }
    if (all) printf("No black patches anywhere in the plaza\n");
    return all;
}

}  // namespace

bool save_png(id<MTLDevice> device, id<MTLTexture> texture, NSString* path) {
    NSUInteger w = texture.width, h = texture.height, row = w * 4;
    id<MTLBuffer> pixels = read_pixels(device, texture);
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef context = CGBitmapContextCreate(pixels.contents, w, h, 8, row, space, uint32_t(kCGImageAlphaNoneSkipFirst) | uint32_t(kCGBitmapByteOrder32Little));
    CGImageRef image = CGBitmapContextCreateImage(context);
    const bool jpeg = [path.pathExtension isEqualToString:@"jpg"];
    CGImageDestinationRef out = CGImageDestinationCreateWithURL((__bridge CFURLRef)[NSURL fileURLWithPath:path], (__bridge CFStringRef)(jpeg ? UTTypeJPEG : UTTypePNG).identifier, 1, nullptr);
    bool ok = false;
    if (out) {
        CGImageDestinationAddImage(out, image, (__bridge CFDictionaryRef)@{(__bridge NSString*)kCGImageDestinationLossyCompressionQuality : @0.92});
        ok = CGImageDestinationFinalize(out);
        CFRelease(out);
    }
    CGImageRelease(image);
    CGContextRelease(context);
    CGColorSpaceRelease(space);
    return ok;
}

namespace {

NSURL* shaders() { return [NSBundle.mainBundle URLForResource:@"shaders" withExtension:@"metallib"]; }
int complain(const std::string& what) { return fprintf(stderr, "%s\n", what.c_str()), 1; }

// As in Settings, Graphics: --quality balanced, high or ultra, --scale 0.25 to 1, --motion-blur.
bool draw_options(const std::vector<std::string>& args, DrawOptions& options) {
    const std::string quality = option(args, "--quality", "high");
    if (quality == "balanced") options.quality = Quality::kBalanced;
    else if (quality == "ultra") options.quality = Quality::kUltra;
    else if (quality != "high") return false;
    options.scale = std::stof(option(args, "--scale", "1"));
    options.motion_blur = has_option(args, "--motion-blur");
    return options.scale >= 0.25f && options.scale <= 1;
}

// Which keys somebody presses in a film, and when. "1:Return,4:+W,6:-W" is a tap on Return after a second, and W held down
// from the fourth second to the sixth.
struct Tap {
    float at;
    Key key;
    bool down, up;
};
bool read_keys(const std::string& text, std::vector<Tap>& out) {
    static const std::map<std::string, Key> named = {{"Left", Key::kLeft}, {"Right", Key::kRight}, {"Up", Key::kUp}, {"Down", Key::kDown}, {"Return", Key::kReturn},
                                                     {"Esc", Key::kEscape}, {"Tab", Key::kTab}, {"Space", Key::kSpace}, {"Shift", Key::kShift}};
    std::stringstream list(text);
    for (std::string one; std::getline(list, one, ',');) {
        const size_t colon = one.find(':');
        if (colon == std::string::npos || colon == 0 || colon + 1 == one.size()) return false;
        std::string name = one.substr(colon + 1);
        const char hold = name[0] == '+' || name[0] == '-' ? name[0] : 0;
        if (hold) name.erase(0, 1);
        const auto at = named.find(name);
        if (at == named.end() && (name.size() != 1 || name[0] < 'A' || name[0] > 'Z')) return false;
        out.push_back({float(std::atof(one.c_str())), at != named.end() ? at->second : Key(int(Key::kA) + name[0] - 'A'), hold != '-', hold != '+'});
    }
    return true;
}

// What is drawn: the game itself, one of its maps, or one of the two places that test the engine.
struct Subject {
    std::unique_ptr<Host> host;              // For the game.
    std::shared_ptr<Scene> scene;
    std::optional<CameraPose> chosen;        // --from-point
    bool card = false;
    float clock = 0;
    std::vector<Tap> taps;
    size_t next_tap = 0;

    bool open(const std::vector<std::string>& args, id<MTLDevice> device, std::string& error);
    CameraPose camera(float progress) const { return chosen ? *chosen : host ? host->game().camera() : card ? light_card_camera() : tour(progress); }
    void advance(float seconds, float2 pixels) {
        clock += seconds;
        for (; next_tap < taps.size() && taps[next_tap].at <= clock; ++next_tap) {
            const Tap& t = taps[next_tap];
            if (!host) continue;
            if (t.down) host->game().handle({.what = InputEvent::What::kPress, .key = t.key});
            if (t.up) host->game().handle({.what = InputEvent::What::kRelease, .key = t.key});
        }
        if (host) host->update(seconds, pixels);
        else if (!card) animate(*scene, clock);
    }
};

bool Subject::open(const std::vector<std::string>& args, id<MTLDevice> device, std::string& error) {
    const std::string content = content_folder(args), map = option(args, "--map", "");
    if (has_option(args, "--screen") || has_option(args, "--game")) {
        if (!(host = Host::create(device, MTLPixelFormatBGRA8Unorm, content, error))) return false;
        Settings& s = host->game().settings();
        s.text_size = std::stoi(option(args, "--text-size", "0"));
        s.solid_panels = has_option(args, "--solid");
        scene = host->game().scene();
    } else {
        scene = std::make_shared<Scene>();
        MapFile file;
        card = has_option(args, "--light-check") || has_option(args, "--light-card");
        if (card) *scene = make_light_card();
        else if (map.empty()) *scene = make_greybox(option(args, "--load", "") == "budget" ? GreyboxLoad::kFinalArtBudget : GreyboxLoad::kNormal);
        else if (!load_map(content, map, file, error) || !load_map_scene(content, file, *scene, error)) return false;
        else chosen = CameraPose{.position = scene->spawn + float3(0, 1.65f, 0), .yaw = scene->spawn_yaw};
        scene->daylight.set(Phase::kDay);
    }
    // --look FILE or the name of one in content/looks.
    if (std::string look = option(args, "--look", ""); !look.empty()) {
        if (!look.ends_with(".json")) look = content + "/looks/" + look + ".json";
        const auto looks = load_looks(look, error);
        if (!looks) return false;
        scene->daylight.use(looks);
    }
    if (has_option(args, "--from-point")) {  // x,y,z of the camera, then of what it looks at.
        float3 p, q;
        if (sscanf(option(args, "--from-point", "").c_str(), "%f,%f,%f,%f,%f,%f", &p.x, &p.y, &p.z, &q.x, &q.y, &q.z) != 6) return error = "--from-point needs six numbers", false;
        chosen = looking(p, q, std::stof(option(args, "--view", "80")));
    }
    if (!read_keys(option(args, "--keys", ""), taps)) return error = "--keys must look like 1:Return,4:+W,6:-W", false;
    return true;
}

// --phase morning, day or evening. Without it the game decides.
bool choose_phase(const std::vector<std::string>& args, Scene& scene) {
    const std::string name = option(args, "--phase", "");
    if (name.empty()) return true;
    for (int i = 0; i < kPhaseCount; ++i)
        if (name == std::array{"morning", "day", "evening"}[size_t(i)]) return scene.daylight.set(Phase(i)), true;
    return false;
}

// One picture, one of every screen into a folder, or a film as numbered pictures, 30 for each second.
int take_pictures(const std::vector<std::string>& args, Subject& subject, Renderer& renderer, id<MTLDevice> device, id<MTLTexture> target) {
    const float2 pixels(float(target.width), float(target.height));
    const std::string screen = option(args, "--screen", ""), to = option(args, "--screenshot", "screenshot.png");
    const bool all = screen == "all";
    Game* const game = subject.host ? &subject.host->game() : nullptr;
    if (game && !has_option(args, "--bare")) renderer.set_overlay(subject.host->overlay());  // --bare leaves out the interface.
    const auto draw = [&](float seconds) {
        subject.advance(seconds, pixels);
        @autoreleasepool { renderer.draw(*subject.scene, subject.camera(std::stof(option(args, "--at", "0"))), subject.clock + 2, target, nil, nullptr); }
    };
    const std::vector<std::string> names = all ? game->screens() : std::vector<std::string>{screen};
    for (const std::string& name : names) {
        if (!name.empty() && !game->show_screen(name)) {
            std::string known;
            for (const std::string& n : game->screens()) known += " " + n;
            return complain("There is no screen called " + name + ". There are:" + known);
        }
        if (!choose_phase(args, *subject.scene)) return complain("--phase must be morning, day or evening");
        if (has_option(args, "--seconds")) break;
        // Leads up to the moment, so that whatever is kept from frame to frame is in its usual state.
        for (int i = 0; i < 90; ++i) draw(1 / 60.f);
        renderer.wait_until_idle();
        const std::string path = all ? to + "/" + name + ".png" : to;
        if (!save_png(device, target, @(path.c_str()))) return complain("Could not write " + path);
        printf("Wrote %s\n", path.c_str());
    }
    if (!has_option(args, "--seconds")) return 0;

    constexpr int kRate = 30;
    const int count = int(std::stof(option(args, "--seconds", "1")) * kRate);
    const std::string base = std::filesystem::path(to).replace_extension().string();
    std::unique_ptr<OpeningFilm> studio;     // --opening puts the studio's film in front, as on the first launch.
    std::unique_ptr<Opening> opening;
    if (has_option(args, "--opening")) {
        std::string error;
        if (!(studio = OpeningFilm::create(device, shaders(), content_folder(args) + "/ui/opening", error))) return complain(error);
        opening = std::make_unique<Opening>(Opening::Choices{.whole = true}, 0);
        opening->ready(0);
    }
    for (int i = 0; i < count; ++i) {
        draw(1.f / kRate);
        renderer.wait_until_idle();
        if (const double at = double(i) / kRate; opening && !opening->over(at)) studio->draw_over(opening->look(at), target);
        NSString* const path = [NSString stringWithFormat:@"%s-%04d.jpg", base.c_str(), i];
        if (!save_png(device, target, path)) return complain("Could not write " + std::string(path.UTF8String));
    }
    printf("Wrote %d pictures, %s-0000.jpg and on\n", count, base.c_str());
    return 0;
}

// First as fast as possible, which shows the frame rate that the chip can hold. Then one frame at a time, which shows what
// each part costs without frames overlapping.
int measure(const std::vector<std::string>& args, Subject& subject, Renderer& renderer, id<MTLDevice> device, id<MTLTexture> target) {
    const float2 pixels(float(target.width), float(target.height));
    const int flowing = std::max(60, std::stoi(option(args, "--frames", "1200"))), alone = flowing / 2, warm_up = 240;
    if (subject.host) {
        renderer.set_overlay(subject.host->overlay());
        if (!subject.host->game().show_screen(option(args, "--screen", "play"))) return complain("There is no such screen");
    }
    std::vector<double> cpu, animation, gpu, apart, passes[kPassCount];
    double last_end = 0;
    uint64_t triangles = 0, shadow_triangles = 0;
    uint32_t draws = 0;
    std::mutex lock;
    ChipWatch watch;
    for (int i = -warm_up; i < flowing + alone; ++i) @autoreleasepool {
        const bool solo = i >= flowing;
        const auto started = std::chrono::steady_clock::now();
        const float progress = solo ? float(i - flowing) / float(alone) : float(std::max(i, 0)) / float(flowing);
        subject.advance(1 / 120.f, pixels);
        CameraPose camera = subject.camera(progress);
        if (subject.chosen || subject.host) camera.yaw += progress * 2 * kPi;  // Looks all the way round. A still picture costs less than play does.
        if (i >= 0) animation.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count());
        renderer.draw(*subject.scene, camera, subject.clock, target, nil, [&, i, solo](const FrameTiming& t) {
            std::lock_guard<std::mutex> hold(lock);
            if (i >= 0) {
                cpu.push_back(t.cpu_ms);
                if (!solo && i > 0) apart.push_back((t.gpu_end - last_end) * 1000);
                if (solo) {
                    gpu.push_back(t.gpu_ms);
                    for (int p = 0; p < kPassCount; ++p) passes[p].push_back(t.pass_ms[p]);
                }
                triangles = std::max(triangles, t.triangles), shadow_triangles = std::max(shadow_triangles, t.shadow_triangles), draws = std::max(draws, t.draws);
            }
            last_end = t.gpu_end;
        });
        if (solo) renderer.wait_until_idle();
    }
    renderer.wait_until_idle();
    std::lock_guard<std::mutex> hold(lock);
    NSMutableArray* parts = [NSMutableArray array];
    for (int p = 0; p < kPassCount; ++p) [parts addObject:@{@"name" : @(kPassNames[p]), @"ms" : summary(passes[p])}];
    NSMutableDictionary* others = [NSMutableDictionary dictionary];  // With much here, the times say little.
    for (const auto& [program, seconds] : watch.others()) others[@(program.c_str())] = @(seconds);
    const std::string load = subject.host ? "game" : option(args, "--map", option(args, "--load", "greybox"));
    NSDictionary* report = @{
        @"device" : device.name, @"width" : @(target.width), @"height" : @(target.height), @"frames" : @(flowing), @"solo_frames" : @(alone), @"load" : @(load.c_str()),
        @"cpu_ms" : summary(cpu), @"animation_ms" : summary(animation), @"gpu_ms" : summary(gpu), @"frame_apart_ms" : summary(apart), @"passes" : parts,
        @"most_triangles" : @(triangles), @"most_shadow_triangles" : @(shadow_triangles), @"most_draws" : @(draws), @"lamps" : @(subject.scene->lights.size()),
        @"others_on_chip_seconds" : others, @"bake_seconds" : @(renderer.bake_seconds()), @"gpu_memory_mb" : @(double(device.currentAllocatedSize) / 1048576.0),
    };
    NSData* json = [NSJSONSerialization dataWithJSONObject:report options:NSJSONWritingPrettyPrinted | NSJSONWritingSortedKeys error:nil];
    const std::string path = option(args, "--report", "");
    if (path.empty()) return fwrite(json.bytes, 1, json.length, stdout), putchar('\n'), 0;
    return [json writeToFile:@(path.c_str()) atomically:YES] ? 0 : complain("Could not write " + path);
}

// Builds every shader as the app does when it starts. That fails if a shader and the code that draws with it disagree.
int check_shaders() {
    id<MTLDevice> device = MTLCreateSystemDefaultDevice();
    if (![device supportsFamily:MTLGPUFamilyApple5]) {
        printf("The shaders were not checked, because this machine has no Apple GPU.\n");
        return 77;  // ctest calls this skipped.
    }
    NSData* bytes = [NSData dataWithContentsOfURL:[NSBundle.mainBundle URLForResource:@"ui" withExtension:@"atlas"]];
    Atlas atlas;
    std::string error;
    if (!Renderer::shaders_fit(device, shaders(), MTLPixelFormatBGRA8Unorm, error) || !atlas.read(static_cast<const uint8_t*>(bytes.bytes), bytes.length, error) ||
        !UiRenderer::create(device, shaders(), atlas, MTLPixelFormatBGRA8Unorm, error) || !OpeningFilm::create(device, shaders(), content_folder({}) + "/ui/opening", error))
        return complain(error);
    printf("Every shader fits, on %s.\n", device.name.UTF8String);
    return 0;
}

// The light of every place in the game, for the build.
int pack_places(const std::string& content, const std::string& packed) {
    NSData* bytes = [NSData dataWithContentsOfURL:[NSBundle.mainBundle URLForResource:@"ui" withExtension:@"atlas"]];
    Atlas atlas;
    std::string error;
    if (!atlas.read(static_cast<const uint8_t*>(bytes.bytes), bytes.length, error)) return complain(error);
    const std::unique_ptr<Game> game = make_game(content, atlas, error);
    if (!game) return complain(error);
    return pack_light(game->places(), shaders(), [NSURL fileURLWithPath:@(packed.c_str())]) ? 0 : 1;
}

int draw_something(const std::vector<std::string>& args) {
    const bool bench = has_option(args, "--benchmark"), check = has_option(args, "--light-check"), look = has_option(args, "--plaza-check");
    unsigned w = 0, h = 0;
    const std::string size = check || look ? "1600x1000" : option(args, "--size", bench ? "3456x2234" : "1920x1200");
    if (sscanf(size.c_str(), "%ux%u", &w, &h) != 2 || w < 16 || h < 16 || w > 8192 || h > 8192) return complain("--size must look like 1920x1200");
    DrawOptions options;
    if (!draw_options(args, options)) return complain("--quality must be balanced, high or ultra, and --scale from 0.25 to 1");
    id<MTLDevice> device = MTLCreateSystemDefaultDevice();
    std::string error;
    Subject subject;
    if (!subject.open(args, device, error)) return complain(error);
    if (!choose_phase(args, *subject.scene)) return complain("--phase must be morning, day or evening");
    const auto renderer = Renderer::create(device, shaders(), *subject.scene, MTLPixelFormatBGRA8Unorm, error);
    if (!renderer) return complain(error);
    renderer->set_options(options);
    renderer->resize(w, h);
    MTLTextureDescriptor* d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm width:w height:h mipmapped:NO];
    d.usage = MTLTextureUsageRenderTarget;
    d.storageMode = MTLStorageModePrivate;
    id<MTLTexture> target = [device newTextureWithDescriptor:d];
    if (check) return light_matches(*renderer, *subject.scene, device, target) ? 0 : 1;
    if (look) return nothing_is_black(*renderer, *subject.scene, device, target) ? 0 : 1;
    const int code = bench ? measure(args, subject, *renderer, device, target) : take_pictures(args, subject, *renderer, device, target);
    renderer->wait_until_idle();
    if (!code && !bench) printf("The light took %.2f s%s.\n", renderer->bake_seconds(), renderer->light_was_stored() ? " to read" : "");
    return code;
}

}  // namespace

bool run_offscreen(const std::vector<std::string>& args, int& code) {
    if (args.size() == 3 && args[0] == "--pack-pictures")  // From one folder to another. The build does this.
        return code = pack_pictures([NSURL fileURLWithPath:@(args[1].c_str())], [NSURL fileURLWithPath:@((args[1] + "/ui/pictures").c_str())], [NSURL fileURLWithPath:@(args[2].c_str())]) ? 0 : 1, true;
    if (args.size() == 3 && args[0] == "--pack-light") return code = pack_places(args[1], args[2]), true;
    if (has_option(args, "--settings-check")) return code = check_settings(args), true;
    if (has_option(args, "--shader-check")) return code = check_shaders(), true;
    for (const char* what : {"--screenshot", "--benchmark", "--light-check", "--plaza-check"})
        if (has_option(args, what)) return code = draw_something(args), true;
    return false;
}

}  // namespace ge
