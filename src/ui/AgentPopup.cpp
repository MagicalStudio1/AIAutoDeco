#include "AgentPopup.hpp"
#include "ArtPanel.hpp"
#include "ChatPanel.hpp"
#include "DesignPanel.hpp"
#include "EffectsPanel.hpp"

#include "Glass.hpp"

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
    if (!Popup::init(440.f, 290.f, "square02_001.png")) return false;
    glass::styleBg(m_bgSprite);
    m_editorUI = editorUI;

    float cx = m_size.width * 0.5f;
    m_tabs = glass::SegmentedTabs::create({"Design", "Art", "Effects", "Chat"}, 96.f, 30.f, [this](int i) { this->selectTab(i); });
    m_tabs->setPosition({cx, m_size.height - 24.f});
    m_mainLayer->addChild(m_tabs, 10);

    m_panels[0] = DesignPanel::create(editorUI, [this]() { this->onClose(nullptr); });
    m_panels[1] = ArtPanel::create(editorUI);

    m_panels[2] = EffectsPanel::create(editorUI);
    m_panels[3] = ChatPanel::create(editorUI);

    for (auto* p : m_panels) p->retain();
    this->selectTab(0);
    return true;
}

void AgentPopup::selectTab(int index) {
    if (index == m_tab || index < 0 || index > 3) return;
    if (m_tab >= 0) m_panels[m_tab]->removeFromParent();
    m_tab = index;
    m_mainLayer->addChild(m_panels[index]);
    if (m_tabs) m_tabs->select(index);
}

} // namespace autodeco
