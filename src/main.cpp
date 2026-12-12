#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include "ui/AutoDecoPopup.hpp"

using namespace geode::prelude;

class $modify(AutoDecoEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) {
            return false;
        }

        auto* btnSpr = ButtonSprite::create("AI Deco", 52, true, "bigFont.fnt", "GJ_button_01.png", 26.f, 0.34f);
        auto* btn = CCMenuItemSpriteExtra::create(
            btnSpr,
            this,
            menu_selector(AutoDecoEditorUI::onOpenAutoDeco)
        );
        btn->setID("autodeco-ai-button"_spr);

        if (auto* undoMenu = this->getChildByID("undo-menu")) {
            undoMenu->addChild(btn);
            undoMenu->updateLayout();
        } else if (auto* settingsMenu = this->getChildByID("settings-menu")) {
            settingsMenu->addChild(btn);
            settingsMenu->updateLayout();
        } else {
            auto winSize = CCDirector::get()->getWinSize();
            auto* fallbackMenu = CCMenu::create();
            fallbackMenu->setID("autodeco-fallback-menu"_spr);
            fallbackMenu->setPosition({winSize.width * 0.5f, winSize.height - 24.f});
            fallbackMenu->addChild(btn);
            this->addChild(fallbackMenu, 100);
        }

        return true;
    }

    void onOpenAutoDeco(CCObject*) {
        if (auto* popup = autodeco::AutoDecoPopup::create(this)) {
            popup->show();
        }
    }
};
