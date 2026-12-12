#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/file.hpp>

#include "../core/MacroParser.hpp"

using namespace geode::prelude;

namespace frameperfected {

class MacroPopup final : public geode::Popup {
protected:
    CCLabelBMFont* m_status = nullptr;

    bool init() {
        if (!Popup::init(300.f, 190.f)) {
            return false;
        }

        this->setTitle("FramePerfected");

        auto info = CCLabelBMFont::create(
            "Import an xdBot JSON macro to inspect it.",
            "bigFont.fnt"
        );
        info->setScale(0.38f);
        info->setPosition({150.f, 142.f});
        this->addChild(info);

        m_status = CCLabelBMFont::create(
            "No macro loaded",
            "bigFont.fnt"
        );
        m_status->setScale(0.42f);
        m_status->setPosition({150.f, 103.f});
        this->addChild(m_status);

        auto importLabel = CCLabelBMFont::create(
            "Import JSON",
            "bigFont.fnt"
        );
        auto importButton = CCMenuItemSpriteExtra::create(
            importLabel,
            this,
            menu_selector(MacroPopup::onImport)
        );
        auto menu = CCMenu::create();
        menu->addChild(importButton);
        menu->setPosition({150.f, 52.f});
        this->addChild(menu);

        return true;
    }

    void onImport(CCObject*) {
        geode::utils::file::FilePickOptions options;
        options.filters.push_back({
            "xdBot JSON macro",
            {"*.json"}
        });

        Ref<MacroPopup> self = this;
        geode::async::spawn(
            geode::utils::file::pick(
                geode::utils::file::PickMode::OpenFile,
                std::move(options)
            ),
            [self](geode::utils::file::PickResult result) {
                if (!self) return;

                if (result.isErr()) {
                    self->setStatus("File picker failed");
                    return;
                }

                auto selected = result.unwrap();
                if (!selected) {
                    self->setStatus("Import cancelled");
                    return;
                }

                auto contents = geode::utils::file::readString(*selected);
                if (contents.isErr()) {
                    self->setStatus("Could not read selected file");
                    return;
                }

                auto parsed = MacroParser::parseXdBotJson(contents.unwrap());
                if (!parsed.success) {
                    self->setStatus(parsed.error.c_str());
                    return;
                }

                const auto& macro = parsed.macro;
                const auto summary = fmt::format(
                    "{} events | {} frame fixes | {:.0f} TPS",
                    macro.events.size(),
                    macro.frameFixes.size(),
                    macro.ticksPerSecond
                );
                self->setStatus(summary.c_str());

                log::info(
                    "Imported xdBot JSON: {} events, {} frame fixes, {} TPS",
                    macro.events.size(),
                    macro.frameFixes.size(),
                    macro.ticksPerSecond
                );
            }
        );
    }

    void setStatus(char const* text) {
        if (!m_status) return;
        m_status->setString(text);
    }

    void setStatus(std::string const& text) {
        this->setStatus(text.c_str());
    }

public:
    static MacroPopup* create() {
        auto ret = new MacroPopup();
        if (ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

} // namespace frameperfected

class $modify(FramePerfectedMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) {
            return false;
        }

        auto label = CCLabelBMFont::create("FP", "bigFont.fnt");
        auto item = CCMenuItemSpriteExtra::create(
            label,
            this,
            menu_selector(FramePerfectedMenuLayer::onFramePerfected)
        );

        auto menu = CCMenu::create();
        menu->addChild(item);
        menu->setPosition({CCDirector::sharedDirector()->getWinSize().width - 34.f, 34.f});
        this->addChild(menu, 100);

        return true;
    }

    void onFramePerfected(CCObject*) {
        auto popup = frameperfected::MacroPopup::create();
        if (popup) popup->show();
    }
};
