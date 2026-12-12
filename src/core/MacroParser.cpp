#include "MacroParser.hpp"

#include <matjson.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <utility>
#include <vector>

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


namespace {

struct MsgValue {
    enum class Type { Nil, Boolean, Number, String, Array, Map } type = Type::Nil;
    bool boolean = false;
    double number = 0.0;
    std::string string;
    std::vector<MsgValue> array;
    std::vector<std::pair<std::string, MsgValue>> map;

    MsgValue const* get(std::string_view key) const {
        if (type != Type::Map) return nullptr;
        for (const auto& entry : map) {
            if (entry.first == key) return &entry.second;
        }
        return nullptr;
    }
};

class MsgPackReader {
    std::string_view m_data;
    std::size_t m_pos = 0;
    std::size_t m_nodes = 0;

    bool readByte(std::uint8_t& out) {
        if (m_pos >= m_data.size()) return false;
        out = static_cast<std::uint8_t>(m_data[m_pos++]);
        return true;
    }

    bool readUnsigned(std::size_t count, std::uint64_t& out) {
        if (count > 8 || m_pos + count > m_data.size()) return false;
        out = 0;
        for (std::size_t i = 0; i < count; ++i) {
            out = (out << 8) | static_cast<std::uint8_t>(m_data[m_pos++]);
        }
        return true;
    }

    bool readString(std::size_t size, std::string& out) {
        if (size > 16 * 1024 * 1024 || m_pos + size > m_data.size()) return false;
        out.assign(m_data.data() + m_pos, size);
        m_pos += size;
        return true;
    }

    bool readLength(std::uint8_t marker, std::size_t& length) {
        std::uint64_t value = 0;
        if (marker == 0xd9 || marker == 0xdc || marker == 0xde) {
            if (!readUnsigned(1, value)) return false;
        } else if (marker == 0xda || marker == 0xdd || marker == 0xdf) {
            if (!readUnsigned(2, value)) return false;
        } else if (marker == 0xdb) {
            if (!readUnsigned(4, value)) return false;
        } else {
            return false;
        }
        if (value > 5'000'000) return false;
        length = static_cast<std::size_t>(value);
        return true;
    }

    bool parseValue(MsgValue& out, unsigned depth) {
        if (depth > 64 || ++m_nodes > 8'000'000) return false;
        std::uint8_t marker = 0;
        if (!readByte(marker)) return false;

        if (marker <= 0x7f) {
            out.type = MsgValue::Type::Number;
            out.number = marker;
            return true;
        }
        if (marker >= 0xe0) {
            out.type = MsgValue::Type::Number;
            out.number = static_cast<std::int8_t>(marker);
            return true;
        }
        if ((marker & 0xe0) == 0xa0) {
            out.type = MsgValue::Type::String;
            return readString(marker & 0x1f, out.string);
        }
        if ((marker & 0xf0) == 0x90) {
            out.type = MsgValue::Type::Array;
            const auto count = marker & 0x0f;
            out.array.resize(count);
            for (auto& item : out.array) if (!parseValue(item, depth + 1)) return false;
            return true;
        }
        if ((marker & 0xf0) == 0x80) {
            out.type = MsgValue::Type::Map;
            const auto count = marker & 0x0f;
            for (std::size_t i = 0; i < count; ++i) {
                MsgValue key, value;
                if (!parseValue(key, depth + 1) || key.type != MsgValue::Type::String ||
                    !parseValue(value, depth + 1)) return false;
                out.map.emplace_back(std::move(key.string), std::move(value));
            }
            return true;
        }

        switch (marker) {
            case 0xc0: out.type = MsgValue::Type::Nil; return true;
            case 0xc2: case 0xc3:
                out.type = MsgValue::Type::Boolean;
                out.boolean = marker == 0xc3;
                return true;
            case 0xca: {
                std::uint64_t bits = 0;
                if (!readUnsigned(4, bits)) return false;
                std::uint32_t raw = static_cast<std::uint32_t>(bits);
                float value;
                std::memcpy(&value, &raw, sizeof(value));
                out.type = MsgValue::Type::Number;
                out.number = value;
                return std::isfinite(out.number);
            }
            case 0xcb: {
                std::uint64_t bits = 0;
                if (!readUnsigned(8, bits)) return false;
                double value;
                std::memcpy(&value, &bits, sizeof(value));
                out.type = MsgValue::Type::Number;
                out.number = value;
                return std::isfinite(out.number);
            }
            case 0xcc: case 0xcd: case 0xce: case 0xcf: {
                std::uint64_t value = 0;
                const std::size_t bytes = marker == 0xcc ? 1 : marker == 0xcd ? 2 : marker == 0xce ? 4 : 8;
                if (!readUnsigned(bytes, value)) return false;
                out.type = MsgValue::Type::Number;
                out.number = static_cast<double>(value);
                return true;
            }
            case 0xd0: case 0xd1: case 0xd2: case 0xd3: {
                std::uint64_t value = 0;
                const std::size_t bytes = marker == 0xd0 ? 1 : marker == 0xd1 ? 2 : marker == 0xd2 ? 4 : 8;
                if (!readUnsigned(bytes, value)) return false;
                const unsigned bits = static_cast<unsigned>(bytes * 8);
                const auto signedValue = bits == 64
                    ? static_cast<std::int64_t>(value)
                    : static_cast<std::int64_t>(value << (64 - bits)) >> (64 - bits);
                out.type = MsgValue::Type::Number;
                out.number = static_cast<double>(signedValue);
                return true;
            }
            case 0xd9: case 0xda: case 0xdb: {
                std::size_t size = 0;
                if (!readLength(marker, size)) return false;
                out.type = MsgValue::Type::String;
                return readString(size, out.string);
            }
            case 0xdc: case 0xdd: {
                std::size_t count = 0;
                if (!readLength(marker, count)) return false;
                out.type = MsgValue::Type::Array;
                out.array.resize(count);
                for (auto& item : out.array) if (!parseValue(item, depth + 1)) return false;
                return true;
            }
            case 0xde: case 0xdf: {
                std::size_t count = 0;
                if (!readLength(marker, count)) return false;
                out.type = MsgValue::Type::Map;
                out.map.reserve(count);
                for (std::size_t i = 0; i < count; ++i) {
                    MsgValue key, value;
                    if (!parseValue(key, depth + 1) || key.type != MsgValue::Type::String ||
                        !parseValue(value, depth + 1)) return false;
                    out.map.emplace_back(std::move(key.string), std::move(value));
                }
                return true;
            }
            default: return false;
        }
    }

public:
    explicit MsgPackReader(std::string_view data) : m_data(data) {}

    bool parse(MsgValue& root) {
        if (!parseValue(root, 0)) return false;
        return m_pos == m_data.size();
    }
};

bool msgNumber(MsgValue const* value, double& out) {
    if (!value || value->type != MsgValue::Type::Number ||
        !std::isfinite(value->number)) return false;
    out = value->number;
    return true;
}

bool msgUnsigned(MsgValue const* value, std::uint64_t& out) {
    double number = 0.0;
    if (!msgNumber(value, number) || number < 0.0 ||
        number > static_cast<double>(std::numeric_limits<std::uint64_t>::max()) ||
        std::floor(number) != number) return false;
    out = static_cast<std::uint64_t>(number);
    return true;
}

bool msgString(MsgValue const* value, std::string& out) {
    if (!value || value->type != MsgValue::Type::String) return false;
    out = value->string;
    return true;
}

bool msgBool(MsgValue const* value, bool& out) {
    if (!value || value->type != MsgValue::Type::Boolean) return false;
    out = value->boolean;
    return true;
}

} // namespace

namespace frameperfected {

MacroParseResult MacroParser::parseXdBotBinary(std::string_view bytes) {
    MacroParseResult result;
    if (bytes.empty() || bytes.size() > 64 * 1024 * 1024) {
        result.error = "The binary macro is empty or exceeds the 64 MiB limit.";
        return result;
    }

    MsgValue root;
    MsgPackReader reader(bytes);
    if (!reader.parse(root) || root.type != MsgValue::Type::Map) {
        result.error = "The file is not a supported xdBot MessagePack macro.";
        return result;
    }

    const auto* inputs = root.get("inputs");
    if (!inputs || inputs->type != MsgValue::Type::Array ||
        inputs->array.size() > 2'000'000) {
        result.error = "The binary macro is missing a valid inputs array.";
        return result;
    }

    MacroData macro;
    macro.sourceFormat = "xdBot MessagePack";
    msgString(root.get("author"), macro.author);
    msgNumber(root.get("gameVersion"), macro.gameVersion);
    msgNumber(root.get("framerate"), macro.ticksPerSecond);
    msgNumber(root.get("duration"), macro.durationSeconds);
    msgUnsigned(root.get("lastRecordedFrame"), macro.lastRecordedFrame);
    msgUnsigned(root.get("seed"), macro.seed);

    if (!std::isfinite(macro.ticksPerSecond) || macro.ticksPerSecond <= 0.0 ||
        macro.ticksPerSecond > 10000.0 || macro.durationSeconds < 0.0) {
        result.error = "The binary macro has invalid timing metadata.";
        return result;
    }

    if (const auto* bot = root.get("bot")) {
        msgString(bot->get("name"), macro.botName);
        msgString(bot->get("version"), macro.botVersion);
    }
    if (const auto* level = root.get("level")) {
        msgString(level->get("name"), macro.levelName);
        msgUnsigned(level->get("id"), macro.levelId);
    }

    macro.events.reserve(inputs->array.size());
    for (std::size_t i = 0; i < inputs->array.size(); ++i) {
        const auto& item = inputs->array[i];
        InputEvent event;
        std::uint64_t button = 0;
        bool playerTwo = false;
        if (item.type != MsgValue::Type::Map ||
            !msgUnsigned(item.get("frame"), event.frame) ||
            !msgUnsigned(item.get("btn"), button) ||
            button > static_cast<std::uint64_t>(std::numeric_limits<std::int32_t>::max()) ||
            !msgBool(item.get("down"), event.pressed)) {
            result.error = "Invalid input event in binary macro at index " + std::to_string(i) + ".";
            return result;
        }
        if (const auto* subframe = item.get("subframe")) {
            if (!msgNumber(subframe, event.subframe) ||
                event.subframe < 0.0 || event.subframe >= 1.0) {
                result.error = "Invalid subframe in binary macro at event " + std::to_string(i) + ".";
                return result;
            }
        }
        if (const auto* p2 = item.get("2p")) {
            if (!msgBool(p2, playerTwo)) {
                result.error = "Invalid player flag in binary macro.";
                return result;
            }
        }
        event.buttonId = static_cast<std::int32_t>(button);
        event.player = playerTwo ? 2 : 1;
        macro.hasPlayer2 = macro.hasPlayer2 || playerTwo;
        macro.events.push_back(event);
    }

    if (const auto* fixes = root.get("frameFixes")) {
        if (fixes->type != MsgValue::Type::Array || fixes->array.size() > 5'000'000) {
            result.error = "The binary macro has an invalid frameFixes array.";
            return result;
        }
        macro.frameFixes.reserve(fixes->array.size() * 2);
        for (const auto& fix : fixes->array) {
            std::uint64_t frame = 0;
            if (fix.type != MsgValue::Type::Map || !msgUnsigned(fix.get("frame"), frame)) {
                result.error = "Invalid frame fix in binary macro.";
                return result;
            }
            for (const auto& playerInfo : {
                std::pair<std::string_view, std::uint8_t>{"p1", 1},
                std::pair<std::string_view, std::uint8_t>{"p2", 2}
            }) {
                const auto* player = fix.get(playerInfo.first);
                if (!player) continue;
                PlayerFrameFix frameFix;
                frameFix.frame = frame;
                frameFix.player = playerInfo.second;
                if (!msgNumber(player->get("x"), frameFix.x) ||
                    !msgNumber(player->get("y"), frameFix.y)) {
                    result.error = "A binary frame fix is missing valid coordinates.";
                    return result;
                }
                if (const auto* rotation = player->get("r")) {
                    if (!msgNumber(rotation, frameFix.rotation)) {
                        result.error = "A binary frame fix has an invalid rotation.";
                        return result;
                    }
                    frameFix.hasRotation = true;
                }
                if (frameFix.player == 2) macro.hasPlayer2 = true;
                macro.frameFixes.push_back(frameFix);
            }
        }
    }

    std::stable_sort(macro.events.begin(), macro.events.end(),
        [](const InputEvent& a, const InputEvent& b) {
            if (a.frame != b.frame) return a.frame < b.frame;
            return a.subframe < b.subframe;
        });
    std::stable_sort(macro.frameFixes.begin(), macro.frameFixes.end(),
        [](const PlayerFrameFix& a, const PlayerFrameFix& b) {
            if (a.frame != b.frame) return a.frame < b.frame;
            return a.player < b.player;
        });
    if (!macro.events.empty()) {
        macro.lastRecordedFrame = std::max(macro.lastRecordedFrame, macro.events.back().frame);
    }

    result.success = true;
    result.macro = std::move(macro);
    return result;
}

} // namespace frameperfected
