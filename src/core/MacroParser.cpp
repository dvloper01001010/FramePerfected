#include "MacroParser.hpp"

#include <matjson.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

namespace frameperfected {
namespace {

bool readNumber(
    matjson::Value const& object,
    std::string_view key,
    double& output
) {
    if (!object.contains(key) || !object[key].isNumber()) {
        return false;
    }
    auto value = object[key].asDouble();
    if (value.isErr()) return false;
    output = value.unwrap();
    return std::isfinite(output);
}

bool readUnsigned(
    matjson::Value const& object,
    std::string_view key,
    std::uint64_t& output
) {
    if (!object.contains(key) || !object[key].isNumber()) {
        return false;
    }
    auto value = object[key].asUInt();
    if (value.isErr()) return false;
    const auto parsed = value.unwrap();
    if (parsed > std::numeric_limits<std::uint64_t>::max()) return false;
    output = static_cast<std::uint64_t>(parsed);
    return true;
}

bool readString(
    matjson::Value const& object,
    std::string_view key,
    std::string& output
) {
    if (!object.contains(key) || !object[key].isString()) {
        return false;
    }
    auto value = object[key].asString();
    if (value.isErr()) return false;
    output = value.unwrap();
    return true;
}

bool readBool(
    matjson::Value const& object,
    std::string_view key,
    bool& output
) {
    if (!object.contains(key) || !object[key].isBool()) {
        return false;
    }
    auto value = object[key].asBool();
    if (value.isErr()) return false;
    output = value.unwrap();
    return true;
}

} // namespace

MacroParseResult MacroParser::parseXdBotJson(std::string_view json) {
    MacroParseResult result;
    auto parsed = matjson::Value::parse(json);
    if (parsed.isErr()) {
        result.error = "The file is not valid JSON.";
        return result;
    }

    const auto root = parsed.unwrap();
    if (!root.isObject()) {
        result.error = "The JSON root must be an object.";
        return result;
    }

    if (!root.contains("inputs") || !root["inputs"].isArray()) {
        result.error = "Missing required inputs array.";
        return result;
    }

    MacroData macro;
    macro.sourceFormat = "xdBot JSON";

    readString(root, "author", macro.author);
    readNumber(root, "gameVersion", macro.gameVersion);
    readNumber(root, "framerate", macro.ticksPerSecond);
    readNumber(root, "duration", macro.durationSeconds);
    readUnsigned(root, "lastRecordedFrame", macro.lastRecordedFrame);
    readUnsigned(root, "seed", macro.seed);

    if (!std::isfinite(macro.ticksPerSecond) ||
        macro.ticksPerSecond <= 0.0 ||
        macro.ticksPerSecond > 10000.0) {
        result.error = "The macro has an invalid framerate.";
        return result;
    }

    if (macro.durationSeconds < 0.0) {
        result.error = "The macro has an invalid duration.";
        return result;
    }

    if (root.contains("bot") && root["bot"].isObject()) {
        readString(root["bot"], "name", macro.botName);
        readString(root["bot"], "version", macro.botVersion);
    }

    if (root.contains("level") && root["level"].isObject()) {
        readString(root["level"], "name", macro.levelName);
        readUnsigned(root["level"], "id", macro.levelId);
    }

    const auto inputsResult = root["inputs"].asArray();
    if (inputsResult.isErr()) {
        result.error = "The inputs field could not be read.";
        return result;
    }

    const auto& inputs = inputsResult.unwrap();
    if (inputs.size() > 2000000) {
        result.error = "The macro contains too many input events.";
        return result;
    }

    macro.events.reserve(inputs.size());
    for (std::size_t i = 0; i < inputs.size(); ++i) {
        const auto& item = inputs[i];
        if (!item.isObject()) {
            result.error = "An input event is not an object (event " +
                std::to_string(i) + ").";
            return result;
        }

        InputEvent event;
        std::uint64_t button = 1;
        bool isPlayerTwo = false;

        if (!readUnsigned(item, "frame", event.frame) ||
            !readUnsigned(item, "btn", button) ||
            button > static_cast<std::uint64_t>(
                std::numeric_limits<std::int32_t>::max()) ||
            !readBool(item, "down", event.pressed)) {
            result.error = "An input event is missing a valid frame, button, or down value (event " +
                std::to_string(i) + ").";
            return result;
        }

        event.buttonId = static_cast<std::int32_t>(button);
        if (item.contains("subframe") &&
            !readNumber(item, "subframe", event.subframe)) {
            result.error = "An input event has an invalid subframe (event " +
                std::to_string(i) + ").";
            return result;
        }
        if (event.subframe < 0.0 || event.subframe >= 1.0) {
            result.error = "An input event subframe must be in the range [0, 1).";
            return result;
        }

        if (item.contains("2p") &&
            !readBool(item, "2p", isPlayerTwo)) {
            result.error = "An input event has an invalid player flag.";
            return result;
        }

        event.player = isPlayerTwo ? 2 : 1;
        macro.hasPlayer2 = macro.hasPlayer2 || isPlayerTwo;
        macro.events.push_back(event);
    }

    if (root.contains("frameFixes")) {
        if (!root["frameFixes"].isArray()) {
            result.error = "The frameFixes field must be an array.";
            return result;
        }

        const auto fixesResult = root["frameFixes"].asArray();
        if (fixesResult.isErr()) {
            result.error = "The frameFixes field could not be read.";
            return result;
        }

        const auto& fixes = fixesResult.unwrap();
        if (fixes.size() > 5000000) {
            result.error = "The macro contains too many frame fixes.";
            return result;
        }

        macro.frameFixes.reserve(fixes.size() * 2);
        for (const auto& fix : fixes) {
            if (!fix.isObject()) continue;

            std::uint64_t frame = 0;
            if (!readUnsigned(fix, "frame", frame)) continue;

            for (const auto& playerInfo : {
                std::pair<std::string_view, std::uint8_t>{"p1", 1},
                std::pair<std::string_view, std::uint8_t>{"p2", 2}
            }) {
                const auto key = playerInfo.first;
                if (!fix.contains(key) || !fix[key].isObject()) continue;

                PlayerFrameFix frameFix;
                frameFix.frame = frame;
                frameFix.player = playerInfo.second;

                if (!readNumber(fix[key], "x", frameFix.x) ||
                    !readNumber(fix[key], "y", frameFix.y)) {
                    continue;
                }

                if (fix[key].contains("r")) {
                    if (!readNumber(fix[key], "r", frameFix.rotation)) {
                        continue;
                    }
                    frameFix.hasRotation = true;
                }

                if (frameFix.player == 2) macro.hasPlayer2 = true;
                macro.frameFixes.push_back(frameFix);
            }
        }
    }

    std::stable_sort(
        macro.events.begin(),
        macro.events.end(),
        [](const InputEvent& a, const InputEvent& b) {
            if (a.frame != b.frame) return a.frame < b.frame;
            return a.subframe < b.subframe;
        }
    );

    std::stable_sort(
        macro.frameFixes.begin(),
        macro.frameFixes.end(),
        [](const PlayerFrameFix& a, const PlayerFrameFix& b) {
            if (a.frame != b.frame) return a.frame < b.frame;
            return a.player < b.player;
        }
    );

    if (!macro.events.empty()) {
        macro.lastRecordedFrame = std::max(
            macro.lastRecordedFrame,
            macro.events.back().frame
        );
    }

    result.success = true;
    result.macro = std::move(macro);
    return result;
}

} // namespace frameperfected
