#include "Glass.hpp"
#include <algorithm>
#include <cmath>
#include <vector>

using namespace geode::prelude;

namespace autodeco::glass {

namespace {
// Rounded-rect outline as a convex polygon (no texture files needed)
std::vector<CCPoint> roundedPoints(float w, float h, float r) {
    std::vector<CCPoint> p;
    const int seg = 14;
    const float pi = 3.14159265f;
    auto arc = [&](float cx, float cy, float a0) {
        for (int i = 0; i <= seg; ++i) {
            float a = a0 + (pi / 2.f) * static_cast<float>(i) / seg;
            p.push_back({cx + r * std::cos(a), cy + r * std::sin(a)});
        }
    };
    arc(w - r, h - r, 0.f);
    arc(r, h - r, pi / 2.f);
    arc(r, r, pi);
    arc(w - r, r, 1.5f * pi);
    return p;
}
} // namespace

CCNode* rounded(float w, float h, ccColor3B color, GLubyte opacity) {
    auto* holder = CCNode::create();
    holder->setContentSize({w, h});
    holder->setAnchorPoint({0.5f, 0.5f});
    holder->ignoreAnchorPointForPosition(false);

    float r = std::min(std::min(w, h) * 0.5f, 12.f);
    float a = static_cast<float>(opacity) / 255.f;

    // Pre-blend over the dark popup background and draw fully opaque.
    // Translucent CCDrawNode fills rendered as solid white on some devices.
    auto blend = [a](float c, float bg, float amt) {
        float t = c * amt + bg * (1.f - amt);
        return std::clamp(t, 0.f, 1.f);
    };
    const float bgR = 20.f / 255.f, bgG = 24.f / 255.f, bgB = 40.f / 255.f;
    float cr = color.r / 255.f, cg = color.g / 255.f, cb = color.b / 255.f;
    ccColor4F fill{blend(cr, bgR, a), blend(cg, bgG, a), blend(cb, bgB, a), 1.f};
    ccColor4F sheen{blend(1.f, fill.r, 0.10f), blend(1.f, fill.g, 0.10f), blend(1.f, fill.b, 0.10f), 1.f};
    ccColor4F rim{blend(1.f, fill.r, 0.30f), blend(1.f, fill.g, 0.30f), blend(1.f, fill.b, 0.30f), 1.f};

    auto* dn = CCDrawNode::create();
    // soft 1px edge (CCDrawNode has no anti-aliasing): a slightly larger, blended outline underneath
    ccColor4F halo{(fill.r + bgR / 255.f) * 0.5f, (fill.g + bgG / 255.f) * 0.5f, (fill.b + bgB / 255.f) * 0.5f, 1.f};
    auto edge = roundedPoints(w + 1.6f, h + 1.6f, r + 0.8f);
    for (auto& q : edge) { q.x -= 0.8f; q.y -= 0.8f; }
    dn->drawPolygon(edge.data(), static_cast<unsigned int>(edge.size()), halo, 0.f, ccColor4F{0, 0, 0, 0});

    auto pts = roundedPoints(w, h, r);
    dn->drawPolygon(pts.data(), static_cast<unsigned int>(pts.size()), fill, 0.f, ccColor4F{0, 0, 0, 0});

    auto hi = roundedPoints(w - 6.f, h * 0.46f, std::min(r, h * 0.2f));
    for (auto& q : hi) { q.x += 3.f; q.y += h * 0.52f; }
    dn->drawPolygon(hi.data(), static_cast<unsigned int>(hi.size()), sheen, 0.f, ccColor4F{0, 0, 0, 0});

    for (size_t i = 0; i < pts.size(); ++i) {
        dn->drawSegment(pts[i], pts[(i + 1) % pts.size()], 0.7f, rim);
    }

    holder->addChild(dn);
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
    if (n == "GJ_button_01.png") { col = ACCENT; op = 240; txt = {255, 255, 255}; }
    else if (n == "GJ_button_02.png") { col = ACCENT; op = 235; txt = {255, 255, 255}; }
    else if (n == "GJ_button_06.png") { col = {220, 70, 85}; op = 235; txt = {255, 255, 255}; }
    else if (n == "GJ_button_05.png") { col = {70, 82, 120}; op = 200; txt = {255, 255, 255}; }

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
