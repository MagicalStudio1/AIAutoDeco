#include "ChatPanel.hpp"
#include "Glass.hpp"

using namespace geode::prelude;

namespace autodeco {

namespace {
constexpr size_t kMaxMessages = 16;
constexpr float kW = 392.f;
constexpr float kH = 232.f;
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

    // transcript box
    auto* box = glass::rounded(kW, 150.f, {120, 130, 160}, 60);
    box->setPosition({kW * 0.5f, kH - 14.f - 75.f});
    this->addChild(box);

    m_log = CCLabelBMFont::create("", "chatFont.fnt", kW - 24.f, kCCTextAlignmentLeft, {0.f, 0.f});
    m_log->setScale(0.5f);
    m_log->setAnchorPoint({0.f, 1.f});
    m_log->setPosition({12.f, kH - 22.f});
    m_log->setColor({242, 245, 255});
    this->addChild(m_log);

    m_status = CCLabelBMFont::create("Ask for a decoration idea. Key: Design > API Config.", "chatFont.fnt");
    m_status->setScale(0.45f);
    m_status->setColor({150, 205, 255});
    m_status->setAnchorPoint({0.f, 0.5f});
    m_status->setPosition({12.f, 62.f});
    this->addChild(m_status);

    m_input = TextInput::create(kW - 100.f, "Type a message...", "chatFont.fnt");
    m_input->setPosition({(kW - 100.f) * 0.5f + 12.f, 30.f});
    this->addChild(m_input);

    auto* sendSpr = glass::GlassButton::create("Send", 72, true, "bigFont.fnt", "GJ_button_01.png", 28.f, 0.45f);
    auto* sendBtn = CCMenuItemSpriteExtra::create(sendSpr, this, menu_selector(ChatPanel::onSend));
    sendBtn->setPosition({kW - 50.f, 30.f});
    menu->addChild(sendBtn);

    auto* clearSpr = glass::GlassButton::create("Clear", 80, true, "bigFont.fnt", "GJ_button_05.png", 26.f, 0.38f);
    auto* clearBtn = CCMenuItemSpriteExtra::create(clearSpr, this, menu_selector(ChatPanel::onClear));
    clearBtn->setPosition({kW - 46.f, 62.f});
    menu->addChild(clearBtn);

    refreshLog();
    return true;
}

void ChatPanel::pushMessage(std::string const& role, std::string const& text) {
    m_history.emplace_back(role, text);
    while (m_history.size() > kMaxMessages) m_history.erase(m_history.begin());
    refreshLog();
}

void ChatPanel::refreshLog() {
    if (!m_log) return;
    std::string out;
    for (auto const& [role, text] : m_history) {
        out += (role == "assistant") ? "AI: " : "You: ";
        out += text;
        out += "\n";
    }
    if (out.empty()) out = "No messages yet.";
    m_log->setString(out.c_str());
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
