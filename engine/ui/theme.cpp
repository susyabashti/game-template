#include "ui/theme.h"

#include <fstream>
#include <iterator>

#include "core/json.h"

namespace ge::theme {

bool load(const std::string& file, std::string& error) {
    std::ifstream in(file, std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(in)), {});
    Json j;
    if (!in) return error = "Could not open " + file, false;
    if (!Json::parse(text, j, error)) return error = file + ": " + error, false;
    const struct {
        const char* name;
        Colour* colour;
    } all[] = {{"ink", &kInk}, {"paper", &kPaper}, {"well", &kWell}, {"line", &kLine}, {"mute", &kMute}, {"main", &kSun}, {"mainHover", &kSunHover}, {"mainPressed", &kSunPressed},
               {"focus", &kFocus}, {"focusDeep", &kFocusDeep}, {"quiet", &kQuiet}, {"danger", &kDanger}, {"dangerDeep", &kDangerDeep}, {"track", &kTrack}, {"choice", &kChoice},
               {"paperHover", &kPaperHover}, {"paperPressed", &kPaperPressed}, {"offFill", &kOffFill}, {"offLabel", &kOffLabel}, {"offLine", &kOffLine}, {"padKey", &kPadKey}};
    for (const auto& c : all) {
        const Json& v = j["colors"][c.name];
        if (!v) continue;
        size_t used = 0;
        const unsigned long n = v.text.size() == 7 && v.text[0] == '#' && v.text.find_first_not_of("0123456789abcdefABCDEF", 1) == std::string::npos ? std::stoul(v.text.substr(1), &used, 16) : 0;
        if (used != 6) return error = file + ": " + c.name + " has to look like #ffb45e", false;
        *c.colour = rgb(uint32_t(n));
    }
    return true;
}

}  // namespace ge::theme
