#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace frameperfected {

class MacroStorage {
public:
    // Saves an immutable content-addressed copy and updates latest.json.
    static bool saveLatest(std::string_view contents, std::string& error);

    // Loads the most recently imported macro, if one exists.
    static std::optional<std::string> loadLatest();

    // Counts stored JSON files in the macro library.
    static std::size_t count();
};

} // namespace frameperfected
