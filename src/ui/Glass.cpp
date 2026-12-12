#include "Glass.hpp"
#include <algorithm>

using namespace geode::prelude;

namespace autodeco::glass {

CCNode* rounded(float w, float h, ccColor3B color, GLubyte opacity) {
    auto* holder = CCNode::create();
    holder->setContentSize({w, h});
    holder->setAnchorPoint({0.5f, 0.5f});
    holder->ignoreAnchorPointForPosition(false);

    // Liquid-glass 9-slice texture shipped in resources/ (big and small variants)
    bool isSmall = std::min(w, h) < 60.f;
    auto dir = Mod::get()->getResourcesDir();
    std::string file = (dir / (isSmall ? "glass_s.png" : "glass.png")).string();
    float size = isSmall ? 48.f : 128.f;
    float cap = isSmall ? 14.f : 34.f;
    auto* bg = CCScale9Sprite::create(file.c_str(), CCRect{0, 0, size, size}, CCRect{cap, cap, size - 2 * cap, size - 2 * cap});
    if (!bg) {
        bg = CCScale9Sprite::create("square02_001.png");
    }
    bg->setContentSize({w, h});
    bg->setColor(color);
    bg->setOpacity(opacity);
    bg->setPosition({w * 0.5f, h * 0.5f});
    holder->addChild(bg);
    return holder;
}

void styleBg(CCNodeRGBA* bg) {
    if (!bg) return;
    bg->setColor({20, 24, 40});
    bg->setOpacity(246);
}

CCNode* toggleSprite(bool on) {
    constexpr float W = 46.f, H = 26.f;
    auto* holder = rounded(W, H, on ? ACCENT : ccColor3B{150, 160, 186}, 235);
    auto* knob = rounded(18.f, 18.f, {255, 255, 255}, 255);
    knob->setPosition({on ? W - 12.f : 12.f, H * 0.5f});
    holder->addChild(knob);
    return holder;
}

// ---------------------------------------------------------------------------
// GlassButton
// ---------------------------------------------------------------------------

GlassButton* GlassButton::create(char const* text, int width, bool, char const*, char const* bg, float height, float) {
    auto* ret = new GlassButton();
    if (ret && ret->init(text, static_cast<float>(width), std::max(24.f, height), bg)) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

GlassButton* GlassButton::create(char const* text, char const*, char const* bg, float scale) {
    auto* probe = CCLabelBMFont::create(text, "chatFont.fnt");
    float w = probe->getContentSize().width * 1.05f + 44.f;
    float h = scale >= 0.85f ? 34.f : 28.f;
    auto* ret = new GlassButton();
    if (ret && ret->init(text, std::max(80.f, w), h, bg)) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool GlassButton::init(std::string const& text, float width, float height, char const* bg) {
    if (!CCNode::init()) return false;
    m_w = width;
    m_h = height;
    this->setContentSize({width, height});
    this->setAnchorPoint({0.5f, 0.5f});
    this->ignoreAnchorPointForPosition(false);

    m_label = CCLabelBMFont::create(text.c_str(), "chatFont.fnt");
    m_label->setPosition({width * 0.5f, height * 0.5f + 1.f});
    this->addChild(m_label, 2);

    this->updateBGImage(bg);

    // fit text
    float base = height >= 32.f ? 1.0f : 0.88f;
    float lw = m_label->getContentSize().width;
    float scale = (lw * base > width - 14.f) ? (width - 14.f) / lw : base;
    m_label->setScale(scale);
    return true;
}

void GlassButton::updateBGImage(char const* bgName) {
    if (m_bg) m_bg->removeFromParent();
    std::string n = bgName ? bgName : "";

    ccColor3B col{255, 255, 255};
    GLubyte op = 34;
    ccColor3B txt{245, 247, 255};
    if (n == "GJ_button_01.png") { col = WHITE_; op = 242; txt = {18, 22, 36}; }
    else if (n == "GJ_button_02.png") { col = ACCENT; op = 235; txt = {255, 255, 255}; }
    else if (n == "GJ_button_06.png") { col = {220, 70, 85}; op = 235; txt = {255, 255, 255}; }
    else if (n == "GJ_button_05.png") { col = {120, 130, 160}; op = 90; }

    m_bg = rounded(m_w, m_h, col, op);
    m_bg->setPosition({m_w * 0.5f, m_h * 0.5f});
    this->addChild(m_bg, 0);
    if (m_label) m_label->setColor(txt);
}

// ---------------------------------------------------------------------------
// SegmentedTabs
// ---------------------------------------------------------------------------

SegmentedTabs* SegmentedTabs::create(std::vector<std::string> names, float tabW, float h, std::function<void(int)> onSelect) {
    auto* ret = new SegmentedTabs();
    if (ret && ret->init(std::move(names), tabW, h, std::move(onSelect))) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool SegmentedTabs::init(std::vector<std::string> names, float tabW, float h, std::function<void(int)> onSelect) {
    if (!CCNode::init()) return false;
    m_cb = std::move(onSelect);
    m_tabW = tabW;
    m_h = h;
    float total = tabW * static_cast<float>(names.size());
    this->setContentSize({total, h});
    this->setAnchorPoint({0.5f, 0.5f});
    this->ignoreAnchorPointForPosition(false);

    auto* bar = rounded(total, h, {255, 255, 255}, 30);
    bar->setPosition({total * 0.5f, h * 0.5f});
    this->addChild(bar, 0);

    m_pill = rounded(tabW - 6.f, h - 6.f, {255, 255, 255}, 235);
    m_pill->setPosition({tabW * 0.5f, h * 0.5f});
    this->addChild(m_pill, 1);

    auto* menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    menu->setContentSize({total, h});
    this->addChild(menu, 3);

    for (size_t i = 0; i < names.size(); ++i) {
        auto* lbl = CCLabelBMFont::create(names[i].c_str(), "chatFont.fnt");
        lbl->setScale(1.05f);
        lbl->setPosition({tabW * (static_cast<float>(i) + 0.5f), h * 0.5f + 1.f});
        this->addChild(lbl, 2);
        m_labels.push_back(lbl);

        auto* hit = CCNode::create();
        hit->setContentSize({tabW, h});
        auto* btn = CCMenuItemSpriteExtra::create(hit, this, menu_selector(SegmentedTabs::onPress));
        btn->setTag(static_cast<int>(i));
        btn->setPosition({tabW * (static_cast<float>(i) + 0.5f), h * 0.5f});
        menu->addChild(btn);
    }
    this->select(0, false);
    return true;
}

void SegmentedTabs::onPress(CCObject* sender) {
    int i = static_cast<CCNode*>(sender)->getTag();
    this->select(i, true);
    if (m_cb) m_cb(i);
}

void SegmentedTabs::select(int index, bool animate) {
    if (index < 0 || index >= static_cast<int>(m_labels.size())) return;
    m_index = index;
    CCPoint target{m_tabW * (static_cast<float>(index) + 0.5f), m_h * 0.5f};
    m_pill->stopAllActions();
    if (animate) {
        m_pill->runAction(CCEaseExponentialOut::create(CCMoveTo::create(0.28f, target)));
    } else {
        m_pill->setPosition(target);
    }
    for (int i = 0; i < static_cast<int>(m_labels.size()); ++i) {
        m_labels[i]->setColor(i == index ? ccColor3B{18, 22, 36} : ccColor3B{235, 240, 255});
    }
}

} // namespace autodeco::glass
