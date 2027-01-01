// Listens to the sound engine without ears: levels, sides, walls, echoes and beats, all in memory.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <thread>

#include "audio/hearing.h"
#include "audio/mixer.h"
#include "audio/music.h"
#include "audio/room.h"
#include "audio/sound_bank.h"
#include "audio/voices.h"
#include "check.h"

using namespace ge;

namespace {

using Sound2 = std::vector<float>;  // Left and right take turns.

SoundClip tone(float hz, float seconds, float level = 0.5f, int channels = 1) {
    SoundClip c;
    c.channels = channels;
    c.frames = int(seconds * kSampleRate);
    for (int i = 0; i < c.frames; ++i)
        for (int k = 0; k < channels; ++k) c.samples.push_back(int16_t(32767 * level * ge::sin(2 * kPi * hz * float(i) / kSampleRate)));
    return c;
}

// Noise with the balance of most real sounds: less and less towards the treble.
SoundClip hiss(float seconds, float level = 0.6f) {
    SoundClip c;
    c.frames = int(seconds * kSampleRate);
    uint32_t r = 1;
    float soft = 0;
    for (int i = 0; i < c.frames; ++i) {
        r = r * 1664525u + 1013904223u;
        soft += (float(int32_t(r) / 65536) - soft) * 0.15f;
        c.samples.push_back(int16_t(clamp(level * 2 * soft, -32000, 32000)));
    }
    return c;
}

SoundClip click(float seconds) {
    SoundClip c;
    c.frames = int(seconds * kSampleRate);
    c.samples.assign(size_t(c.frames), 0);
    c.samples[0] = 30000;
    return c;
}

Sound2 render(Mixer& m, float seconds, int at_once = 480) {
    Sound2 out(size_t(seconds * kSampleRate) * 2);
    for (size_t i = 0; i < out.size(); i += size_t(at_once) * 2) m.render(out.data() + i, std::min(at_once, int(out.size() - i) / 2));
    return out;
}

float level(const Sound2& s, int side, float from = 0, float to = 1e9f) {
    const size_t a = size_t(from * kSampleRate), b = std::min(size_t(double(to) * kSampleRate), s.size() / 2);
    double sum = 0;
    for (size_t i = a; i < b; ++i) sum += double(s[2 * i + size_t(side)]) * double(s[2 * i + size_t(side)]);
    return 10 * std::log10(float(sum / double(b - a)) + 1e-12f);
}
float both(const Sound2& s, float from = 0, float to = 1e9f) { return max(level(s, 0, from, to), level(s, 1, from, to)); }
float peak(const Sound2& s) {
    float p = 0;
    for (float x : s) p = max(p, abs(x));
    return p;
}
bool sane(const Sound2& s) {
    for (float x : s)
        if (!std::isfinite(x)) return false;
    return true;
}
// How much of it is above 4 kHz, next to all of it.
float treble(const Sound2& s, int side) {
    double high = 0, all = 0;
    float low[2] = {};
    for (size_t i = 0; i < s.size() / 2; ++i) {
        const float x = s[2 * i + size_t(side)];
        low[0] += (x - low[0]) * 0.41f, low[1] += (x - low[0] - low[1]) * 0.41f;
        const double h = double(x - low[0] - low[1]);
        high += h * h, all += double(x) * double(x);
    }
    return 10 * std::log10(float(high / (all + 1e-12)) + 1e-12f);
}
// By how many samples the left ear is behind the right.
int left_behind(const Sound2& s) {
    double best = -1;
    int lag = 0;
    for (int d = -50; d <= 50; ++d) {
        double sum = 0;
        for (int i = 2000; i < 12000; ++i) sum += double(s[size_t(2 * (i + d))]) * double(s[size_t(2 * i + 1)]);
        if (sum > best) best = sum, lag = d;
    }
    return lag;
}

Sound2 hear_at(const SoundClip& clip, float3 at, float blocked = 0, bool speakers = false) {
    Mixer m;
    Start s;
    s.clip = &clip;
    s.placed = true;
    s.placement = hear({{}, 0, 0, true, speakers}, at, {2, 60}, blocked);
    s.placement.room = 0;
    m.play(s);
    return render(m, clip.seconds());
}

// ------------------------------------------------------------ The mixer

void test_mixer() {
    const SoundClip a = tone(440, 1, 0.25f);
    {
        // A sound that goes straight through comes out as it went in.
        Mixer m;
        Start s;
        s.clip = &a;
        const uint32_t v = m.play(s);
        const Sound2 out = render(m, 1.2f);
        float worst = 0;
        for (int i = 0; i < a.frames; ++i) worst = max(worst, abs(out[size_t(2 * (i + kChunk))] - float(a.samples[size_t(i)]) / 32768));
        CHECK(worst < 1e-4f, "off by %.6f", double(worst));
        CHECK(!m.playing(v), "it should have ended");
        CHECK(peak(render(m, 0.1f)) < 1e-6f, "silence is not silent");
    }
    {
        // Pieces of any size give the same sound.
        Sound2 one, other;
        for (int at_once : {512, 37}) {
            Mixer m;
            Start s;
            s.clip = &a, s.rate = 1.05f;
            m.play(s);
            (at_once == 512 ? one : other) = render(m, 0.5f, at_once);
        }
        CHECK(one == other, "the size of the blocks changes the sound");
    }
    {
        // However loud it gets, it never goes over.
        const SoundClip loud = tone(90, 1, 0.99f), noise = hiss(1, 0.99f);
        Mixer m;
        Start s;
        for (int i = 0; i < 30; ++i) s.clip = i & 1 ? &loud : &noise, m.play(s);
        const Sound2 out = render(m, 1);
        CHECK(peak(out) <= 0.891f && peak(out) > 0.6f && sane(out), "the peak is %.3f", double(peak(out)));
        render(m, 0.01f);
        CHECK(level(render(m, 0.2f), 0) < -100, "something still plays");
    }
    {
        // A loop has no seam.
        const SoundClip loop = tone(500, 0.5f, 0.25f);  // Exactly 250 waves.
        Mixer m;
        Start s;
        s.clip = &loop, s.loop = true;
        const uint32_t v = m.play(s);
        const Sound2 out = render(m, 2.2f);
        float jump = 0;
        for (size_t i = 2 * kChunk + 2; i < out.size() / 2; ++i) jump = max(jump, abs(out[2 * i] - out[2 * i - 2]));
        CHECK(jump < 0.25f * 2 * kPi * 500 / kSampleRate * 1.05f, "a step of %.4f", double(jump));
        CHECK(m.playing(v), "a loop should go on");
        m.stop(v, 0.1f);
        const Sound2 end = render(m, 0.3f);
        CHECK(!m.playing(v) && level(end, 0, 0.2f) < -100, "it did not stop");
    }
    {
        // The most important sounds win when all places are taken.
        Mixer m;
        const SoundClip c = tone(300, 2, 0.01f);
        Start s;
        s.clip = &c, s.importance = 3;
        std::vector<uint32_t> low;
        for (int i = 0; i < kVoices; ++i) low.push_back(m.play(s));
        s.importance = 1;
        CHECK(!m.play(s), "a lesser sound pushed in");
        s.importance = 9;
        const uint32_t v = m.play(s);
        CHECK(v && m.playing(v), "the important sound was turned away");
        const int left = int(std::count_if(low.begin(), low.end(), [&](uint32_t l) { return m.playing(l); }));
        CHECK(left == kVoices - 1, "%d are left", left);
        render(m, 0.1f);
        CHECK(m.playing(v), "it was lost");
    }
    {
        // Begins when it is told to.
        Mixer m;
        const SoundClip c = click(0.1f);
        Start s;
        s.clip = &c, s.when = 24000;
        m.play(s);
        const Sound2 out = render(m, 1);
        const size_t at = size_t(std::max_element(out.begin(), out.end()) - out.begin()) / 2;
        CHECK(at == 24000 + kChunk, "it came at %zu", at);
    }
    {
        // After a bang everything but the interface is dull and quiet.
        const SoundClip c = hiss(1);
        for (Bus bus : {Bus::kWorld, Bus::kInterface}) {
            Mixer m;
            m.set_muffle(1);
            render(m, 0.3f);
            Start s;
            s.clip = &c, s.bus = bus;
            m.play(s);
            const float l = level(render(m, 1), 0);
            CHECK(bus == Bus::kInterface ? l > -17 : l < -28, "bus %d is at %.1f dB", int(bus), double(l));
        }
    }
    {
        // More orders than fit are dropped, not mixed up.
        Mixer m;
        const SoundClip c = tone(300, 0.05f, 0.1f);
        Start s;
        s.clip = &c;
        for (int i = 0; i < 5000; ++i) m.play(s);
        CHECK(sane(render(m, 0.5f)) && peak(render(m, 0.2f)) < 1e-4f, "the queue broke");
    }
}

// The way it really runs: the game on one thread, the system's sound on another.
void test_threads() {
    const SoundClip c = tone(300, 0.03f, 0.1f);
    Mixer m;
    std::atomic<bool> stop{false};
    std::atomic<int> broken{0};
    std::thread output([&] {
        std::vector<float> out(512);
        while (!stop) {
            m.render(out.data(), 256);
            for (float x : out) broken += !std::isfinite(x) || abs(x) > 0.9f;
        }
    });
    int ended = 0;
    std::vector<uint32_t> mine;
    for (int i = 0; i < 20000; ++i) {
        Start s;
        s.clip = &c, s.placed = i & 1;
        if (const uint32_t v = m.play(s)) mine.push_back(v);
        if (mine.size() > 40) ended += !m.playing(mine[mine.size() - 40]);
        if (!mine.empty()) m.place(mine.back(), {}), m.set_gain(mine[mine.size() / 2], 0.5f, 0.01f);
        if (i % 7 == 0 && !mine.empty()) m.stop(mine.back());
        if (i % 500 == 0) m.set_room(room_sound(i % 1000 ? "cellar" : "attic"));
        if (i % 50 == 0) std::this_thread::sleep_for(std::chrono::microseconds(200));
    }
    stop = true;
    output.join();
    CHECK(!broken && ended > 0 && m.clock() > 0, "%d samples broken, %d sounds ended", broken.load(), ended);
}

// ------------------------------------------------------------ Where sounds come from

void test_directions() {
    const SoundClip c = hiss(0.4f);
    const Sound2 right = hear_at(c, {5, 0, 0}), left = hear_at(c, {-5, 0, 0}), ahead = hear_at(c, {0, 0, -5}), behind = hear_at(c, {0, 0, 5}), above = hear_at(c, {0, 5, -0.5f});
    CHECK(level(right, 1) > level(right, 0) + 6 && level(left, 0) > level(left, 1) + 6, "sides: %.1f %.1f", double(level(right, 1) - level(right, 0)), double(level(left, 0) - level(left, 1)));
    CHECK(left_behind(right) > 25 && left_behind(right) < 36 && left_behind(left) < -25, "the far ear is %d samples late", left_behind(right));
    CHECK(abs(level(ahead, 0) - level(ahead, 1)) < 0.2f && abs(left_behind(ahead)) <= 1, "ahead is not in the middle");
    CHECK(treble(right, 1) > treble(right, 0) + 3, "the head casts no shadow");
    CHECK(treble(ahead, 0) > treble(behind, 0) + 1, "ahead and behind sound the same: %.1f %.1f", double(treble(ahead, 0)), double(treble(behind, 0)));
    CHECK(abs(treble(ahead, 0) - treble(above, 0)) > 0.1f, "above sounds like ahead");
    // All the way around, no direction is much louder than another.
    float lo = 100, hi = -100;
    for (int i = 0; i < 16; ++i) {
        const float a = kPi / 8 * float(i);
        const Sound2 s = hear_at(c, {5 * ge::cos(a), 0, 5 * ge::sin(a)});
        const float l = 10 * std::log10((pow(10.f, level(s, 0) / 10) + pow(10.f, level(s, 1) / 10)) / 2);
        lo = min(lo, l), hi = max(hi, l);
    }
    CHECK(hi - lo < 4.5f, "turning around changes the loudness by %.1f dB", double(hi - lo));

    // Turning the head turns the world the other way. Yaw grows to the left.
    const Placement turned = hear({{}, kPi / 2, 0, true, false}, {0, 0, -5}, {2, 60}, 0);
    CHECK(turned.gain[1] > turned.gain[0], "looking left, what was ahead is on the right");

    // Quieter and duller with distance, and nothing at the end of its reach.
    float last = 100;
    for (float d : {1.f, 2.f, 4.f, 8.f, 16.f, 32.f, 55.f}) {
        const float l = level(hear_at(c, {0, 0, -d}), 0);
        CHECK(d <= 2 ? l <= last + 0.1f : l < last - 3, "at %.0f m it is %.1f dB after %.1f", double(d), double(l), double(last));
        last = l;
    }
    CHECK(level(hear_at(c, {0, 0, -60}), 0) < -90, "it is heard beyond its reach");
    CHECK(treble(hear_at(c, {0, 0, -4}), 0) > treble(hear_at(c, {0, 0, -40}), 0) + 1, "distance should take the treble");

    // A wall takes level and treble.
    const Sound2 open = hear_at(c, {0, 0, -5}), walled = hear_at(c, {0, 0, -5}, 1);
    CHECK(level(open, 0) - level(walled, 0) > 12 && treble(open, 0) > treble(walled, 0) + 10, "a wall takes %.1f dB, treble %.1f", double(level(open, 0) - level(walled, 0)), double(treble(open, 0) - treble(walled, 0)));

    const Sound2 speaker = hear_at(c, {5, 0, 0}, 0, true);
    CHECK(level(speaker, 1) > level(speaker, 0) + 6 && abs(left_behind(speaker)) <= 1, "loudspeakers should only differ in level");

    // A sound that flies past makes no clicks.
    const SoundClip low = tone(200, 1.5f, 0.4f);
    Mixer m;
    Start s;
    s.clip = &low, s.placed = true;
    const Ears ears{{}, 0, 0};
    s.placement = hear(ears, {-6, 0, -1}, {2, 60}, 0);
    s.placement.room = 0;
    const uint32_t v = m.play(s);
    Sound2 all;
    for (int f = 0; f < 80; ++f) {
        Placement p = hear(ears, {-6 + 0.15f * float(f), 0, -1}, {2, 60}, 0);
        p.room = 0;
        m.place(v, p);
        const Sound2 part = render(m, 1.f / 60);
        all.insert(all.end(), part.begin(), part.end());
    }
    float jump = 0;
    for (size_t i = 200; i < all.size() / 2; ++i)
        for (size_t e = 0; e < 2; ++e) jump = max(jump, abs(all[2 * i + e] - 2 * all[2 * i - 2 + e] + all[2 * i - 4 + e]));
    CHECK(jump < 0.004f, "a click of %.4f", double(jump));
}

void test_walls() {
    // Two rooms with a wall 40 cm thick between them, and a doorway at one end.
    std::vector<StaticSolid> map(3);
    map[0].shape.size = {20, 0.5f, 20}, map[0].pose.position = {0, -0.5f, 0}, map[0].material = Material::kWood;
    map[1].shape.size = {0.4f, 4, 12}, map[1].pose.position = {0, 0, -2};
    map[2].shape.size = {20, 0.5f, 20}, map[2].pose.position = {0, 4, 0};
    Solids solids(map, {});
    const float3 ear{-3, 1.6f, -4};
    const float same_room = blocked_between(solids, ear, {-6, 1.6f, -2}), through = blocked_between(solids, ear, {5, 1.6f, -4}), upstairs = blocked_between(solids, ear, {-3, 6, -4});
    CHECK(same_room == 0, "nothing is in the way, yet %.2f", double(same_room));
    CHECK(through > 0.7f && upstairs > 0.7f, "through the wall %.2f, through the ceiling %.2f", double(through), double(upstairs));
    // Walking towards the doorway, the sound behind the wall opens up bit by bit.
    float last = blocked_between(solids, {-3, 1.6f, -4}, {4, 1.6f, 5}), most = 0;
    for (float z = -4; z <= 8; z += 0.05f) {
        const float b = blocked_between(solids, {-3, 1.6f, z}, {4, 1.6f, 5});
        most = max(most, abs(b - last));
        last = b;
    }
    CHECK(last < 0.1f && most < 0.4f, "ends at %.2f, with a step of %.2f", double(last), double(most));

    // A loose barrel in between must not be heard. Loose things do not count.
    solids.bodies().push_back({1, 0, {{-4.5f, 0.02f, -3}, {}}, false});
    CHECK(blocked_between(solids, ear, {-6, 1.6f, -2}) == same_room, "an object is in the way");
    CHECK(ground_under(solids, {3, 0, 3}) == Material::kWood, "the floor is wood");
}

// ------------------------------------------------------------ Rooms

float tail_after(const char* name, float from, float to) {
    const SoundClip c = click(0.05f);
    Mixer m;
    m.set_room(room_sound(name));
    Start s;
    s.clip = &c, s.placed = true;
    s.placement.gain[0] = s.placement.gain[1] = 0;
    s.placement.room = 1;
    m.play(s);
    return both(render(m, to), from, to);
}

void test_rooms() {
    // The square throws one short answer back. The stone cellar rings longest, the tavern is close and short.
    CHECK(tail_after("yard", 0.05f, 0.18f) > tail_after("yard", 0.0f, 0.05f) + 6, "a yard should answer late");
    CHECK(tail_after("room", 0.0f, 0.05f) > tail_after("yard", 0.0f, 0.05f) + 10, "a room should answer at once");
    const float stone = tail_after("cellar", 0.5f, 0.7f);
    for (const char* other : {"yard", "room", "attic", "waterside"}) CHECK(stone > tail_after(other, 0.5f, 0.7f) + 6, "%s rings as long as stone", other);
    for (const char* name : {"yard", "room", "cellar", "attic", "waterside", "snow", "ice-cave", "cabin"}) CHECK(tail_after(name, 2.5f, 3) < -100, "%s never falls silent", name);
    // Snow swallows sound: less comes back than from the square, and only late. An ice cave rings.
    CHECK(tail_after("snow", 0.0f, 0.12f) < tail_after("yard", 0.0f, 0.12f) - 3, "open snow should be dry");
    CHECK(tail_after("snow", 0.15f, 0.26f) > tail_after("snow", 0.0f, 0.12f) + 3, "ice cliffs should answer late");
    CHECK(tail_after("ice-cave", 0.4f, 0.6f) > tail_after("snow", 0.4f, 0.6f) + 12, "an ice cave should ring");
    CHECK(&room_sound("no such place") == &room_sound("yard"), "an unknown place is outdoors");

    // Walking from one place to another, the old one rings out, and nothing clicks or grows.
    const SoundClip c = hiss(3, 0.2f);
    Mixer m;
    Start s;
    s.clip = &c, s.placed = true, s.placement.room = 0.5f;
    m.play(s);
    for (int i = 0; i < 30; ++i) {
        m.set_room(room_sound(i & 1 ? "cellar" : "room"));
        const Sound2 out = render(m, 0.1f);
        CHECK(sane(out) && peak(out) < 0.8f, "after %d changes the peak is %.2f", i, double(peak(out)));
    }
}

// ------------------------------------------------------------ Music

void test_music() {
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "ge-audio-test";
    std::filesystem::create_directories(folder);
    std::ofstream(folder / "sounds.json") << R"({"format":1,"sounds":[{"id":"music/menu","bus":"music","loop":true,"placed":false,"files":["a"]},
        {"id":"music/game","bus":"music","loop":true,"placed":false,"files":["b"]},{"id":"music/danger","bus":"music","loop":true,"placed":false,"files":["c"]}]})";
    SoundBank bank;
    std::string error;
    CHECK(bank.open(folder.string(), error), "%s", error.c_str());
    bank.wait();
    CHECK(!bank.problem().empty(), "nobody notices that a file is missing");
    std::filesystem::remove_all(folder);
    Mixer m;
    Music music(m, bank);
    const auto run = [&](const char* piece, float seconds) {
        for (int f = 0; f < int(seconds * 60); ++f) music.update(piece), render(m, 1.f / 60);
    };
    run("music/menu", 0.2f);
    for (int i = 0; i < 3; ++i) bank.put(i, 0, tone(200 + 50 * float(i), 20, 0.3f, 2));
    for (int i = 0; i < 2000; ++i) m.set_bus(Bus::kMusic, 1);  // The speakers have not started yet, and orders pile up.
    music.update("music/menu");
    run("music/menu", 0.5f);
    CHECK(level(render(m, 0.2f), 0) > -40, "a piece that was loaded late is not heard");
    run("music/game", 5.13f);
    const int64_t beat = kSampleRate / 2;
    music.over("music/danger");
    CHECK(music.is_over() && (music.over_began() - music.began()) % (4 * beat) == 0, "the second piece is off the beat");
    run("music/game", 4);
    music.over("music/danger");
    run("music/game", 6);
    CHECK(music.is_over(), "asking again should keep it going");
    run("music/game", 2);
    CHECK(!music.is_over(), "the second piece should be over");
    run("", 2);
    CHECK(level(render(m, 0.2f), 0) < -80, "there is no silence");
}

}  // namespace

int main() {
    test_mixer();
    test_threads();
    test_directions();
    test_walls();
    test_rooms();
    test_music();
    return report();
}
