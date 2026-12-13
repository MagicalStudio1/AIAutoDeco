#pragma once

#include "../ai/AIClient.hpp"
#include <Geode/Geode.hpp>
#include <string>
#include <utility>
#include <vector>

namespace autodeco {

/// Chat tab: talks to the AI using the API key set in Design > API Config.
class ChatPanel : public cocos2d::CCNode {
public:
    static ChatPanel* create(EditorUI* editorUI);

protected:
    bool init(EditorUI* editorUI);
    void onSend(cocos2d::CCObject*);
    void onClear(cocos2d::CCObject*);
    void refreshLog();
    void pushMessage(std::string const& role, std::string const& text);

    EditorUI* m_editorUI = nullptr;
    geode::ScrollLayer* m_scroll = nullptr;
    cocos2d::CCLabelBMFont* m_log = nullptr;
    cocos2d::CCLabelBMFont* m_status = nullptr;
    geode::TextInput* m_input = nullptr;
    AIClient m_client;
    std::vector<std::pair<std::string, std::string>> m_history; // (role, text)
    bool m_busy = false;
};

} // namespace autodeco
