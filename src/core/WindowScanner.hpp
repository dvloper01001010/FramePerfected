
#pragma once

#include <cstdint>
#include <functional>
#include <vector>

namespace frameperfected {

enum class ReplayResult {
    Pass,
    Fail,
    Inconclusive
};

struct FrameWindow {
    int firstOffset = 0;
    int lastOffset = 0;

    int width() const {
        return lastOffset - firstOffset + 1;
    }
};

struct ScanConfig {
    int radius = 60;
};

using ReplayValidator = std::function<ReplayResult(int offset)>;

class WindowScanner {
public:
    static std::vector<FrameWindow> scan(
        const ScanConfig& config,
        const ReplayValidator& validator
    );
};

} // namespace frameperfected
