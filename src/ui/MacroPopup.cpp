#include <Geode/Geode.hpp>

#include <algorithm>
#include <cstddef>
#include <string>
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
    CCMenu* m_savedMenu = nullptr;
    CCMenu* m_pageMenu = nullptr;
    std::size_t m_libraryPage = 0;

    bool init() {
        if (!Popup::init(300.f, 245.f)) {
            return false;
        }

        this->setTitle("FramePerfected");

        auto info = CCLabelBMFont::create(
            "Import an xdBot JSON or GDR macro.",
            "bigFont.fnt"
        );
        info->setScale(0.38f);
        info->setPosition({150.f, 190.f});
        this->addChild(info);

        m_status = CCLabelBMFont::create(
            "No macro loaded",
            "bigFont.fnt"
        );
        m_status->setScale(0.40f);
        m_status->setPosition({150.f, 153.f});
        this->addChild(m_status);

        m_libraryStatus = CCLabelBMFont::create(
            "Saved macros: 0",
            "bigFont.fnt"
        );
        m_libraryStatus->setScale(0.38f);
        m_libraryStatus->setPosition({150.f, 122.f});
        this->addChild(m_libraryStatus);

        auto importLabel = CCLabelBMFont::create(
            "Import Macro",
            "bigFont.fnt"
        );
        auto importButton = CCMenuItemSpriteExtra::create(
            importLabel,
            this,
            menu_selector(MacroPopup::onImport)
        );
        auto menu = CCMenu::create();
        menu->addChild(importButton);
        menu->setPosition({150.f, 82.f});
        this->addChild(menu);

        auto savedTitle = CCLabelBMFont::create("Saved macros", "bigFont.fnt");
        savedTitle->setScale(0.38f);
        savedTitle->setPosition({150.f, 55.f});
        this->addChild(savedTitle);

        m_savedMenu = CCMenu::create();
        m_savedMenu->setPosition({150.f, 29.f});
        this->addChild(m_savedMenu);

        m_pageMenu = CCMenu::create();
        m_pageMenu->setPosition({150.f, 8.f});
        this->addChild(m_pageMenu);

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
        const auto macros = MacroStorage::loadAll();
        const auto count = macros.size();
        const auto label = fmt::format("Saved macros: {}", count);
        m_libraryStatus->setString(label.c_str());

        const auto pageCount = (count + 3) / 4;
        if (pageCount == 0) m_libraryPage = 0;
        else if (m_libraryPage >= pageCount) m_libraryPage = pageCount - 1;

        if (m_savedMenu) {
            m_savedMenu->removeAllChildren();
            const auto begin = m_libraryPage * 4;
            const auto end = std::min(count, begin + 4);
            for (std::size_t i = begin; i < end; ++i) {
                auto parsed = [&]() {
                    const auto first = macros[i].find_first_not_of(" \\t\\r\\n");
                    const bool json = first != std::string::npos && macros[i][first] == '{';
                    return json ? MacroParser::parseXdBotJson(macros[i])
                                : MacroParser::parseXdBotBinary(macros[i]);
                }();
                std::string buttonText = parsed.success && !parsed.macro.levelName.empty()
                    ? parsed.macro.levelName : fmt::format("Macro {}", i + 1);
                if (buttonText.size() > 9) buttonText = buttonText.substr(0, 8) + "…";
                auto buttonLabel = CCLabelBMFont::create(buttonText.c_str(), "bigFont.fnt");
                buttonLabel->setScale(0.30f);
                auto button = CCMenuItemSpriteExtra::create(
                    buttonLabel, this, menu_selector(MacroPopup::onLoadSaved)
                );
                button->setTag(static_cast<int>(i));
                button->setPosition({-105.f + static_cast<float>(i - begin) * 70.f, 0.f});
                m_savedMenu->addChild(button);
            }
        }

        if (m_pageMenu) {
            m_pageMenu->removeAllChildren();
            if (pageCount > 1) {
                auto prevLabel = CCLabelBMFont::create("< Prev", "bigFont.fnt");
                prevLabel->setScale(0.30f);
                auto prev = CCMenuItemSpriteExtra::create(
                    prevLabel, this, menu_selector(MacroPopup::onPreviousPage)
                );
                prev->setPosition({-45.f, 0.f});
                m_pageMenu->addChild(prev);
                auto nextLabel = CCLabelBMFont::create("Next >", "bigFont.fnt");
                nextLabel->setScale(0.30f);
                auto next = CCMenuItemSpriteExtra::create(
                    nextLabel, this, menu_selector(MacroPopup::onNextPage)
                );
                next->setPosition({45.f, 0.f});
                m_pageMenu->addChild(next);
            }
        }
    }

    void onPreviousPage(CCObject*) {
        if (m_libraryPage > 0) --m_libraryPage;
        refreshLibraryCount();
    }

    void onNextPage(CCObject*) {
        const auto pages = (MacroStorage::count() + 3) / 4;
        if (m_libraryPage + 1 < pages) ++m_libraryPage;
        refreshLibraryCount();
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

    void onLoadSaved(CCObject* sender) {
        auto* node = static_cast<CCNode*>(sender);
        const auto index = node->getTag();
        if (index < 0) return;

        auto macros = MacroStorage::loadAll();
        if (static_cast<std::size_t>(index) >= macros.size()) {
            setStatus("Saved macro is no longer available");
            refreshLibraryCount();
            return;
        }

        const auto& contents = macros[static_cast<std::size_t>(index)];
        const auto first = contents.find_first_not_of(" \\t\\r\\n");
        const bool isJson = first != std::string::npos && contents[first] == '{';
        auto parsed = isJson ? MacroParser::parseXdBotJson(contents)
                             : MacroParser::parseXdBotBinary(contents);
        if (!parsed.success) {
            setStatus("Saved macro failed validation");
            log::warn("A saved macro failed validation: {}", parsed.error);
            return;
        }
        showMacroSummary(parsed.macro, "Loaded");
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
                    "Saved xdBot macro: {} events, {} frame fixes, {} TPS",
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
