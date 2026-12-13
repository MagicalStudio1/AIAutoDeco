#include "ChatPanel.hpp"
#include "Glass.hpp"

#include <algorithm>

using namespace geode::prelude;

namespace autodeco {

namespace {
constexpr size_t kMaxMessages = 30;
constexpr float kW = 392.f;
constexpr float kH = 232.f;
// transcript area (scrollable)
constexpr float kBoxX = 16.f, kBoxY = 72.f, kBoxW = 360.f, kBoxH = 150.f;
} // namespace

ChatPanel* ChatPanel::create(EditorUI* editorUI) {
    auto* ret = new ChatPanel();
    if (ret && ret->init(editorUI)) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool ChatPanel::init(EditorUI* editorUI) {
    if (!CCNode::init()) return false;
    this->setContentSize({kW, kH});
    m_editorUI = editorUI;

    auto* menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    menu->setContentSize({kW, kH});
    this->addChild(menu);

    // transcript background
    auto* box = glass::rounded(kBoxW, kBoxH, {120, 130, 160}, 60);
    box->setPosition({kBoxX + kBoxW * 0.5f, kBoxY + kBoxH * 0.5f});
    this->addChild(box);

    // scrollable transcript
    m_scroll = ScrollLayer::create(CCSize{kBoxW, kBoxH});
    m_scroll->setPosition({kBoxX, kBoxY});
    this->addChild(m_scroll, 1);

    m_log = CCLabelBMFont::create("", "chatFont.fnt", (kBoxW - 28.f) / 0.5f, kCCTextAlignmentLeft, {0.f, 0.f});
    m_log->setScale(0.5f);
    m_log->setAnchorPoint({0.f, 1.f});
    m_log->setColor({242, 245, 255});
    m_scroll->m_contentLayer->addChild(m_log);

    // status line (left) and clear button (right) above the input row
    m_status = CCLabelBMFont::create("Ask for a decoration idea. Key: Design > API Config.", "chatFont.fnt");
    m_status->setScale(0.42f);
    m_status->setColor({150, 205, 255});
    m_status->setAnchorPoint({0.f, 0.5f});
    m_status->setPosition({kBoxX, 54.f});
    this->addChild(m_status);

    auto* clearSpr = glass::GlassButton::create("Clear", 72, true, "bigFont.fnt", "GJ_button_05.png", 26.f, 0.36f);
    auto* clearBtn = CCMenuItemSpriteExtra::create(clearSpr, this, menu_selector(ChatPanel::onClear));
    clearBtn->setPosition({kBoxX + kBoxW - 36.f, 54.f});
    menu->addChild(clearBtn);

    // input row: text field (left), send (right)
    m_input = TextInput::create(260.f, "Type a message...", "chatFont.fnt");
    m_input->setPosition({kBoxX + 130.f, 18.f});
    this->addChild(m_input);

    auto* sendSpr = glass::GlassButton::create("Send", 72, true, "bigFont.fnt", "GJ_button_01.png", 28.f, 0.45f);
    auto* sendBtn = CCMenuItemSpriteExtra::create(sendSpr, this, menu_selector(ChatPanel::onSend));
    sendBtn->setPosition({kBoxX + kBoxW - 36.f, 18.f});
    menu->addChild(sendBtn);

    refreshLog();
    return true;
}

void ChatPanel::pushMessage(std::string const& role, std::string const& text) {
    m_history.emplace_back(role, text);
    while (m_history.size() > kMaxMessages) m_history.erase(m_history.begin());
    refreshLog();
}

void ChatPanel::refreshLog() {
    if (!m_log || !m_scroll) return;
    std::string out;
    for (auto const& [role, text] : m_history) {
        out += (role == "assistant") ? "AI: " : "You: ";
        out += text;
        out += "\n\n";
    }
    if (out.empty()) out = "No messages yet.";
    m_log->setString(out.c_str());

    // size the scroll content to the text so it can be dragged
    float textH = m_log->getContentSize().height * m_log->getScale() + 16.f;
    float contentH = std::max(kBoxH, textH);
    auto* content = m_scroll->m_contentLayer;
    content->setContentSize({kBoxW, contentH});
    m_log->setPosition({12.f, contentH - 8.f});
    // short chats sit at the top; long chats show the newest messages at the bottom
    content->setPositionY(textH <= kBoxH ? kBoxH - contentH : 0.f);
}

void ChatPanel::onSend(cocos2d::CCObject*) {
    if (m_busy || !m_input) return;
    std::string text = m_input->getString();
    if (text.empty()) return;

    AIConfig cfg = AIConfig::loadFromSettings();
    m_input->setString("");
    pushMessage("user", text);

    if (cfg.apiKey.empty()) {
        pushMessage("assistant", "No API key yet. Open Design > API Config and paste a free Gemini key.");
        return;
    }

    m_busy = true;
    m_status->setString("Thinking...");
    m_client.requestChat(cfg, m_history, [this](std::string reply, std::string err) {
        m_busy = false;
        m_status->setString("Ask for a decoration idea. Key: Design > API Config.");
        if (!err.empty()) {
            pushMessage("assistant", "Error: " + err);
        } else {
            pushMessage("assistant", reply);
        }
    });
}

void ChatPanel::onClear(cocos2d::CCObject*) {
    if (m_busy) return;
    m_history.clear();
    refreshLog();
}

} // namespace autodeco
