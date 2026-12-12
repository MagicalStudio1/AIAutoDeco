#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>

namespace autodeco {

class AgentPopup : public geode::Popup {
public:
    static AgentPopup* create(EditorUI* editorUI);
    ~AgentPopup() override {
        for (auto* p : m_panels) CC_SAFE_RELEASE(p);
    }

protected:
    bool init(EditorUI* editorUI);
    void onTab(cocos2d::CCObject*);
    void selectTab(int index);

    EditorUI* m_editorUI = nullptr;
    int m_tab = -1;
    cocos2d::CCNode* m_panels[3] = {nullptr, nullptr, nullptr};
    ButtonSprite* m_tabSprites[3] = {nullptr, nullptr, nullptr};
};

} // namespace autodeco
