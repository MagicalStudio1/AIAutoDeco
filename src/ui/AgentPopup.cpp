#include "AgentPopup.hpp"
#include "ArtPanel.hpp"
#include "DesignPanel.hpp"

using namespace geode::prelude;

namespace autodeco {

AgentPopup* AgentPopup::create(EditorUI* editorUI) {
    auto* ret = new AgentPopup();
    if (ret && ret->init(editorUI)) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool AgentPopup::init(EditorUI* editorUI) {
    if (!Popup::init(440.f, 290.f)) return false;
    m_editorUI = editorUI;

    auto* menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    menu->setContentSize(m_size);
    m_mainLayer->addChild(menu, 10);

    char const* names[3] = {"Design", "Art", "Effects"};
    float cx = m_size.width * 0.5f;
    for (int i = 0; i < 3; ++i) {
        auto* spr = ButtonSprite::create(names[i], 110, true, "bigFont.fnt", "GJ_button_04.png", 26.f, 0.5f);
        auto* btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(AgentPopup::onTab));
        btn->setTag(i);
        btn->setPosition({cx + (static_cast<float>(i) - 1.f) * 120.f, m_size.height - 22.f});
        menu->addChild(btn);
        m_tabSprites[i] = spr;
    }

    m_panels[0] = DesignPanel::create(editorUI, [this]() { this->onClose(nullptr); });
    m_panels[1] = ArtPanel::create(editorUI);

    auto* fx = CCNode::create();
    fx->setContentSize(m_size);
    auto* lbl = CCLabelBMFont::create("Effects: Pulse, Move/Rotate, 3D", "bigFont.fnt");
    lbl->setScale(0.5f);
    lbl->setPosition({cx, m_size.height * 0.5f + 10.f});
    fx->addChild(lbl);
    auto* soon = CCLabelBMFont::create("Coming in the next update", "chatFont.fnt");
    soon->setPosition({cx, m_size.height * 0.5f - 14.f});
    fx->addChild(soon);
    m_panels[2] = fx;

    for (auto* p : m_panels) p->retain();
    this->selectTab(0);
    return true;
}

void AgentPopup::onTab(CCObject* sender) {
    this->selectTab(static_cast<CCNode*>(sender)->getTag());
}

void AgentPopup::selectTab(int index) {
    if (index == m_tab || index < 0 || index > 2) return;
    if (m_tab >= 0) m_panels[m_tab]->removeFromParent();
    m_tab = index;
    m_mainLayer->addChild(m_panels[index]);
    for (int i = 0; i < 3; ++i) {
        m_tabSprites[i]->updateBGImage(i == index ? "GJ_button_01.png" : "GJ_button_04.png");
    }
}

} // namespace autodeco
