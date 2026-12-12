#include "../src/core/WindowScanner.hpp"

#include <cassert>
#include <iostream>

int main() {
    using namespace frameperfected;

    const auto regions = WindowScanner::scan(
        ScanConfig{4},
        [](int offset) {
            if ((offset >= -3 && offset <= -2) ||
                (offset >= 1 && offset <= 3)) {
                return ReplayResult::Pass;
            }
            return ReplayResult::Fail;
        }
    );

    assert(regions.size() == 2);
    assert(regions[0].firstOffset == -3);
    assert(regions[0].lastOffset == -2);
    assert(regions[0].width() == 2);
    assert(regions[1].firstOffset == 1);
    assert(regions[1].lastOffset == 3);
    assert(regions[1].width() == 3);

    const auto uncertain = WindowScanner::scan(
        ScanConfig{1},
        [](int offset) {
            if (offset == 0) return ReplayResult::Inconclusive;
            return ReplayResult::Pass;
        }
    );
    assert(uncertain.size() == 2);
    assert(uncertain[0].firstOffset == -1);
    assert(uncertain[0].lastOffset == -1);
    assert(uncertain[1].firstOffset == 1);
    assert(uncertain[1].lastOffset == 1);

    assert(WindowScanner::scan(ScanConfig{-1}, [](int) {
        return ReplayResult::Pass;
    }).empty());

    assert(WindowScanner::scan(ScanConfig{1}, ReplayValidator{}).empty());

    std::cout << "FramePerfected WindowScanner tests passed.\n";
    return 0;
}
