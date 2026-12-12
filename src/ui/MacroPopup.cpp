#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/file.hpp>

#include "../core/MacroParser.hpp"
#include "../core/MacroStorage.hpp"

using namespace geode::prelude;

namespace frameperfected {

class MacroPopup final : public geode::Popup {
protected:
    CCLabelBMFont* m_status = nullptr;
    CCLabelBMFont* m_libraryStatus = nullptr;

    bool init() {
        if (!Popup::init(300.f, 205.f)) {
            return false;
        }

        this->setTitle("FramePerfected");

        auto info = CCLabelBMFont::create(
            "Import an xdBot JSON macro to inspect it.",
            "bigFont.fnt"
        );
        info->setScale(0.38f);
        info->setPosition({150.f, 155.f});
        this->addChild(info);

        m_status = CCLabelBMFont::create(
            "No macro loaded",
            "bigFont.fnt"
        );
        m_status->setScale(0.40f);
        m_status->setPosition({150.f, 119.f});
        this->addChild(m_status);

        m_libraryStatus = CCLabelBMFont::create(
            "Saved macros: 0",
            "bigFont.fnt"
        );
        m_libraryStatus->setScale(0.38f);
        m_libraryStatus->setPosition({150.f, 88.f});
        this->addChild(m_libraryStatus);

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
        menu->setPosition({150.f, 47.f});
        this->addChild(menu);

        refreshLibraryCount();
        restoreLatestMacro();
        return true;
    }

    void restoreLatestMacro() {
        auto saved = MacroStorage::loadLatest();
        if (!saved) return;

        const auto savedFirst = saved->find_first_not_of(" \t\r\n");
        const bool savedIsJson = savedFirst != std::string::npos && (*saved)[savedFirst] == '{';
        auto parsed = savedIsJson
            ? MacroParser::parseXdBotJson(*saved)
            : MacroParser::parseXdBotBinary(*saved);
        if (!parsed.success) {
            setStatus("Saved macro could not be restored");
            log::warn("The latest saved macro failed validation: {}", parsed.error);
            return;
        }

        showMacroSummary(parsed.macro, "Restored");
    }

    void refreshLibraryCount() {
        if (!m_libraryStatus) return;
        const auto count = MacroStorage::count();
        const auto label = fmt::format("Saved macros: {}", count);
        m_libraryStatus->setString(label.c_str());
    }

    void showMacroSummary(MacroData const& macro, char const* prefix = "Loaded") {
        const auto summary = fmt::format(
            "{}: {} events | {} frame fixes | {:.0f} TPS",
            prefix,
            macro.events.size(),
            macro.frameFixes.size(),
            macro.ticksPerSecond
        );
        setStatus(summary);
    }

    void onImport(CCObject*) {
        geode::utils::file::FilePickOptions options;
        options.filters.push_back({
            "xdBot macro files",
            {"*.json", "*.gdr"}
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

                const auto rawMacro = contents.unwrap();
                const auto first = rawMacro.find_first_not_of(" \t\r\n");
                const bool isJson = first != std::string::npos && rawMacro[first] == '{';
                auto parsed = isJson
                    ? MacroParser::parseXdBotJson(rawMacro)
                    : MacroParser::parseXdBotBinary(rawMacro);
                if (!parsed.success) {
                    self->setStatus(parsed.error.c_str());
                    return;
                }

                std::string storageError;
                if (!MacroStorage::saveLatest(rawMacro, storageError)) {
                    self->setStatus(storageError);
                    return;
                }

                self->showMacroSummary(parsed.macro, "Saved");
                self->refreshLibraryCount();

                log::info(
                    "Saved xdBot JSON macro: {} events, {} frame fixes, {} TPS",
                    parsed.macro.events.size(),
                    parsed.macro.frameFixes.size(),
                    parsed.macro.ticksPerSecond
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
