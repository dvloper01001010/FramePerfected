
#include "WindowScanner.hpp"

namespace frameperfected {

std::vector<FrameWindow> WindowScanner::scan(
    const ScanConfig& config,
    const ReplayValidator& validator
) {
    std::vector<FrameWindow> windows;

    if (!validator || config.radius < 0) {
        return windows;
    }

    bool insideWindow = false;
    FrameWindow current{};

    for (int offset = -config.radius;
         offset <= config.radius;
         ++offset) {

        const ReplayResult result = validator(offset);

        if (result == ReplayResult::Pass) {
            if (!insideWindow) {
                current.firstOffset = offset;
                insideWindow = true;
            }

            current.lastOffset = offset;
        } else {
            if (insideWindow) {
                windows.push_back(current);
                insideWindow = false;
            }
        }
    }

    if (insideWindow) {
        windows.push_back(current);
    }

    return windows;
}

} // namespace frameperfected
