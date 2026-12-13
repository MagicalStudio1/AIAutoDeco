#include "ChatPanel.hpp"
#include "Glass.hpp"

#include <algorithm>

using namespace geode::prelude;

namespace autodeco {

namespace {
constexpr size_t kMaxMessages = 30;
constexpr float kW = 392.f;
constexpr float kH = 232.f;
constexpr float kBoxX = 16.f, kBoxY = 72.f, kBoxW = 360.f, kBoxH = 150.f;
constexpr float kScrollStep = 48.f;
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
    this->addChild(menu, 5);

    // transcript background
    auto* box = glass::rounded(kBoxW, kBoxH, {120, 130, 160}, 60);
    box->setPosition({kBoxX + kBoxW * 0.5f, kBoxY + kBoxH * 0.5f});
    this->addChild(box);

    // clipped transcript: only what is inside the box is drawn
    auto* stencil = CCDrawNode::create();
    CCPoint rect[4] = {
        {kBoxX + 4.f, kBoxY + 4.f}, {kBoxX + kBoxW - 4.f, kBoxY + 4.f},
        {kBoxX + kBoxW - 4.f, kBoxY + kBoxH - 4.f}, {kBoxX + 4.f, kBoxY + kBoxH - 4.f}};
    stencil->drawPolygon(rect, 4, ccColor4F{1, 1, 1, 1}, 0.f, ccColor4F{0, 0, 0, 0});
    m_clip = CCClippingNode::create(stencil);
    m_clip->setContentSize({kW, kH});
    this->addChild(m_clip, 1);

    m_content = CCNode::create();
    m_content->setAnchorPoint({0.f, 0.f});
    m_clip->addChild(m_content);

    m_log = CCLabelBMFont::create("", "chatFont.fnt", (kBoxW - 28.f) / 0.5f, kCCTextAlignmentLeft, {0.f, 0.f});
    m_log->setScale(0.5f);
    m_log->setAnchorPoint({0.f, 1.f});
    m_log->setColor({242, 245, 255});
    m_content->addChild(m_log);

    // status line (left) and scroll/clear buttons (right), one row
    m_status = CCLabelBMFont::create("Ask for a decoration idea. Key: Design > API Config.", "chatFont.fnt");
    m_status->setScale(0.4f);
    m_status->setColor({150, 205, 255});
    m_status->setAnchorPoint({0.f, 0.5f});
    m_status->setPosition({kBoxX, 52.f});
    this->addChild(m_status);

    auto makeBtn = [&](char const* text, float w, char const* bg, float scale, SEL_MenuHandler sel, float x) {
        auto* spr = glass::GlassButton::create(text, static_cast<int>(w), true, "bigFont.fnt", bg, 24.f, scale);
        auto* btn = CCMenuItemSpriteExtra::create(spr, this, sel);
        btn->setPosition({x, 52.f});
        menu->addChild(btn);
    };
    makeBtn("^", 30.f, "GJ_button_04.png", 0.42f, menu_selector(ChatPanel::onScrollUp), 230.f);
    makeBtn("v", 30.f, "GJ_button_04.png", 0.42f, menu_selector(ChatPanel::onScrollDown), 266.f);
    makeBtn("Clear", 64.f, "GJ_button_05.png", 0.36f, menu_selector(ChatPanel::onClear), 326.f);

    // input row: field with its own glass background (left), send (right), same height
    auto* fieldBg = glass::rounded(256.f, 30.f, {120, 130, 160}, 80);
    fieldBg->setPosition({16.f + 128.f, 18.f});
    this->addChild(fieldBg);

    m_input = TextInput::create(244.f, "Type a message...", "chatFont.fnt");
    m_input->setPosition({16.f + 128.f, 18.f});
    this->addChild(m_input, 2);

    makeBtn("Send", 72.f, "GJ_button_01.png", 0.42f, menu_selector(ChatPanel::onSend), 340.f);
    // send sits on the input row, so move it down to the same centre line
    menu->getChildren();
    if (auto* last = typeinfo_cast<CCMenuItemSpriteExtra*>(menu->getChildren()->lastObject())) {
        last->setPosition({340.f, 18.f});
    }

    refreshLog();
    return true;
}

void ChatPanel::pushMessage(std::string const& role, std::string const& text) {
    m_history.emplace_back(role, text);
    while (m_history.size() > kMaxMessages) m_history.erase(m_history.begin());
    refreshLog();
}

void ChatPanel::refreshLog() {
    if (!m_log || !m_content) return;
    std::string out;
    for (auto const& [role, text] : m_history) {
        out += (role == "assistant") ? "AI: " : "You: ";
        out += text;
        out += "\n\n";
    }
    if (out.empty()) out = "No messages yet.";
    m_log->setString(out.c_str());

    m_contentH = std::max(kBoxH, m_log->getContentSize().height * m_log->getScale() + 16.f);
    m_content->setContentSize({kBoxW, m_contentH});
    m_log->setPosition({12.f, m_contentH - 8.f});
    // start at the newest message (bottom of the transcript)
    m_scroll = 0.f;
    applyScroll();
}

void ChatPanel::applyScroll() {
    float minScroll = std::min(0.f, kBoxH - m_contentH);
    m_scroll = std::clamp(m_scroll, minScroll, 0.f);
    // content bottom sits at kBoxY + m_scroll; 0 shows the newest messages
    m_content->setPosition({kBoxX, kBoxY + m_scroll});
}

void ChatPanel::onScrollUp(cocos2d::CCObject*) {
    m_scroll -= kScrollStep;
    applyScroll();
}

void ChatPanel::onScrollDown(cocos2d::CCObject*) {
    m_scroll += kScrollStep;
    applyScroll();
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
