#include "WindowScanner.hpp"

namespace frameperfected {

std::vector<FrameWindow> WindowScanner::scan(
    const ScanConfig& config,
    const ReplayValidator& validator
) {
    std::vector<FrameWindow> windows;

    // Bound work and avoid signed overflow in the inclusive loop.
    if (!validator || config.radius < 0 || config.radius > 1000000) {
        return windows;
    }

    bool insideWindow = false;
    FrameWindow current{};

    for (int offset = -config.radius; ; ++offset) {
        const ReplayResult result = validator(offset);

        // Both Fail and Inconclusive terminate a known passing region.
        // Unknown samples must never be silently bridged into a wider window.
        if (result == ReplayResult::Pass) {
            if (!insideWindow) {
                current.firstOffset = offset;
                insideWindow = true;
            }
            current.lastOffset = offset;
        } else if (insideWindow) {
            windows.push_back(current);
            insideWindow = false;
        }

        if (offset == config.radius) break;
    }

    if (insideWindow) {
        windows.push_back(current);
    }

    return windows;
}

} // namespace frameperfected
