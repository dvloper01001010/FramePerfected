#include "MacroStorage.hpp"

#include <Geode/Geode.hpp>
#include <Geode/utils/file.hpp>

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

using namespace geode::prelude;

namespace frameperfected {
namespace {

asp::fs::Path macroDirectory() {
    return Mod::get()->getSaveDir() / "macros";
}

std::uint64_t contentHash(std::string_view data) {
    // FNV-1a 64-bit: deterministic across app launches and devices.
    std::uint64_t hash = 14695981039346656037ull;
    for (unsigned char byte : data) {
        hash ^= byte;
        hash *= 1099511628211ull;
    }
    return hash;
}

} // namespace

bool MacroStorage::saveLatest(std::string_view contents, std::string& error) {
    const auto directory = macroDirectory();
    auto created = geode::utils::file::createDirectoryAll(directory);
    if (created.isErr()) {
        error = "Could not create the macro library directory.";
        return false;
    }

    const auto first = contents.find_first_not_of(" \\t\\r\\n");
    const bool isJson = first != std::string_view::npos &&
        (contents[first] == '{' || contents[first] == '[');
    const bool isBinary = !isJson;
    const auto extension = isBinary ? ".gdr" : ".json";
    const auto archiveName = fmt::format(
        "macro_{:016x}{}",
        contentHash(contents),
        extension
    );

    // Keep a content-addressed copy, so importing the same file twice
    // does not create duplicate archive entries.
    auto archived = geode::utils::file::writeStringSafe(
        directory / archiveName,
        contents
    );
    if (archived.isErr()) {
        error = "Could not save the macro in the library.";
        return false;
    }

    // This small pointer file makes the last imported macro easy to restore.
    auto latest = geode::utils::file::writeStringSafe(
        directory / (isBinary ? "latest.gdr" : "latest.json"),
        contents
    );
    if (latest.isErr()) {
        error = "The macro was archived, but the latest-macro pointer could not be updated.";
        return false;
    }

    // Write the format marker last, so restoration always selects the newest import.
    auto format = geode::utils::file::writeStringSafe(
        directory / "latest.format",
        isBinary ? "gdr" : "json"
    );
    if (format.isErr()) {
        error = "The macro was archived, but its latest-format marker could not be updated.";
        return false;
    }

    return true;
}

std::optional<std::string> MacroStorage::loadLatest() {
    const auto directory = macroDirectory();
    auto format = geode::utils::file::readString(directory / "latest.format");
    if (format.isOk()) {
        const auto selected = format.unwrap();
        auto latest = geode::utils::file::readString(
            directory / (selected == "gdr" ? "latest.gdr" : "latest.json")
        );
        if (latest.isOk()) return latest.unwrap();
    }

    // Backward-compatible fallback for libraries created before latest.format.
    auto json = geode::utils::file::readString(directory / "latest.json");
    if (json.isOk()) return json.unwrap();
    auto binary = geode::utils::file::readString(directory / "latest.gdr");
    if (binary.isErr()) return std::nullopt;
    return binary.unwrap();
}

std::size_t MacroStorage::count() {
    auto files = geode::utils::file::readDirectory(macroDirectory());
    if (files.isErr()) return 0;

    std::size_t total = 0;
    for (const auto& path : files.unwrap()) {
        const auto name = path.string();
        if ((name.ends_with(".json") && name != "latest.json") ||
            (name.ends_with(".gdr") && name != "latest.gdr")) {
            ++total;
        }
    }
    return total;
}


std::vector<std::string> MacroStorage::loadAll() {
    std::vector<std::string> macros;
    auto files = geode::utils::file::readDirectory(macroDirectory());
    if (files.isErr()) return macros;

    auto paths = files.unwrap();
    std::sort(paths.begin(), paths.end(), [](const auto& a, const auto& b) {
        return a.string() < b.string();
    });

    for (const auto& path : paths) {
        const auto name = path.string();
        const bool archivedMacro =
            (name.ends_with(".json") && !name.ends_with("latest.json")) ||
            (name.ends_with(".gdr") && !name.ends_with("latest.gdr"));
        if (!archivedMacro) continue;

        auto contents = geode::utils::file::readString(path);
        if (contents.isOk()) macros.push_back(contents.unwrap());
    }
    return macros;
}

} // namespace frameperfected
