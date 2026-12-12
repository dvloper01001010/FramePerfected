
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace frameperfected {

enum class Button {
    Primary,
    Secondary
};

struct InputEvent {
    std::uint64_t frame = 0;
    Button button = Button::Primary;
    std::uint8_t player = 1;
    bool pressed = false;
};

struct MacroData {
    std::string sourceFormat;
    std::uint32_t ticksPerSecond = 240;
    std::vector<InputEvent> events;
};

} // namespace frameperfected
