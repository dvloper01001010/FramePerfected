#include "../src/core/WindowScanner.hpp"

#include <cassert>
#include <iostream>

int main() {
    using namespace fp;

    // Two separate passing regions prove the scanner does not stop at
    // the first failure or assume that all successful offsets are adjacent.
    auto result = scanOffsets(4, [](int offset) {
        if ((offset >= -3 && offset <= -2) ||
            (offset >= 1 && offset <= 3)) {
            return SampleState::Pass;
        }
        return SampleState::Fail;
    });

    assert(result.samples.size() == 9);
    assert(result.regions.size() == 2);
    assert(result.regions[0].earliestOffset == -3);
    assert(result.regions[0].latestOffset == -2);
    assert(result.regions[0].successfulPositions == 2);
    assert(result.regions[1].earliestOffset == 1);
    assert(result.regions[1].latestOffset == 3);
    assert(result.regions[1].successfulPositions == 3);
    assert(!result.containsInconclusive);

    auto uncertain = scanOffsets(1, [](int offset) {
        if (offset == 0) return SampleState::Inconclusive;
        return SampleState::Fail;
    });
    assert(uncertain.containsInconclusive);
    assert(uncertain.regions.empty());

    std::cout << "FramePerfected WindowScanner tests passed.\\n";
    return 0;
}
