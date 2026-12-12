#pragma once

#include "Macro.hpp"

#include <string>
#include <string_view>

namespace frameperfected {

struct MacroParseResult {
    bool success = false;
    MacroData macro;
    std::string error;
};

class MacroParser {
public:
    static MacroParseResult parseXdBotJson(std::string_view json);
    static MacroParseResult parseXdBotBinary(std::string_view bytes);
};

} // namespace frameperfected
