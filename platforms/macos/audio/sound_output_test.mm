// Opens the Mac's sound output for a moment and checks that it asks for samples at the right pace.
// Plays silence, so that nobody is startled.
#import <Foundation/Foundation.h>

#include <algorithm>
#include <atomic>
#include <chrono>

#import "audio/sound_output.h"
#include "check.h"

using namespace ge;

int main() {
    std::string error;
    std::atomic<int> frames{0}, calls{0}, longest{0};
    std::atomic<double> last{0}, wait{0};  // When it last asked, and the longest time between two askings, in seconds.
    std::unique_ptr<SoundOutput> output = SoundOutput::start([&](float* out, int n) {
        const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        if (last > 0 && now - last > wait) wait = now - last;
        last = now;
        std::fill_n(out, 2 * n, 0.f);
        frames += n, ++calls;
        if (n > longest) longest = n;
    }, error);
    if (!output) {
        printf("No sound output here: %s\n", error.c_str());
        return 0;
    }
    [NSThread sleepForTimeInterval:0.3];  // Let it get going.
    // GitHub's virtual Macs hold the sound up now and then, for 20 to 40 ms at a time. A pace that is really wrong is
    // wrong in every second.
    const auto right = [](double pace) { return pace > 46000 && pace < 50000; };
    double pace = 0;
    for (int tries = 0; tries < 5 && !right(pace); ++tries) {
        const int before = frames;
        wait = 0;
        NSDate* begun = [NSDate date];
        [NSThread sleepForTimeInterval:1];
        pace = (frames - before) / -begun.timeIntervalSinceNow;
        printf("%.0f samples a second in steps of up to %d, at most %.0f ms apart, heard after %.0f ms\n", pace, longest.load(), wait * 1000, output->seconds_late() * 1000);
    }
    CHECK(output->running() && right(pace), "the pace is wrong");
    output.reset();
    const int after = calls;
    [NSThread sleepForTimeInterval:0.1];
    CHECK(calls == after, "it still asks for samples after the end");
    return report();
}
