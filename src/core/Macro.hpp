#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace frameperfected {

struct InputEvent {
    std::uint64_t frame = 0;
    double subframe = 0.0;
    std::int32_t buttonId = 1;
    std::uint8_t player = 1;
    bool pressed = false;
};

struct PlayerFrameFix {
    std::uint64_t frame = 0;
    std::uint8_t player = 1;
    double x = 0.0;
    double y = 0.0;
    double rotation = 0.0;
    bool hasRotation = false;
};

struct MacroData {
    std::string sourceFormat;
    std::string author;
    std::string botName;
    std::string botVersion;
    std::string levelName;
    std::uint64_t levelId = 0;
    double gameVersion = 0.0;
    double ticksPerSecond = 240.0;
    double durationSeconds = 0.0;
    std::uint64_t lastRecordedFrame = 0;
    std::uint64_t seed = 0;
    bool hasPlayer2 = false;
    std::vector<InputEvent> events;
    std::vector<PlayerFrameFix> frameFixes;
};

} // namespace frameperfected
