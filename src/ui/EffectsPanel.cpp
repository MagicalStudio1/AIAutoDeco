#include "EffectsPanel.hpp"
#include "../deco/Placement.hpp"
#include <Geode/ui/ColorPickPopup.hpp>
#include <Geode/ui/Notification.hpp>
#include <algorithm>
#include <cmath>
#include <fmt/format.h>

using namespace geode::prelude;

namespace autodeco {

namespace {
struct Sel {
    std::vector<GameObject*> objs;
    float minX = 0, maxX = 0, minY = 0, maxY = 0;
    bool valid() const { return !objs.empty(); }
    float cx() const { return (minX + maxX) * 0.5f; }
    float cy() const { return (minY + maxY) * 0.5f; }
};

Sel getSelection(EditorUI* ui) {
    Sel s;
    if (!ui) return s;
    auto* arr = ui->getSelectedObjects();
    if (!arr || arr->count() == 0) return s;
    bool first = true;
    for (auto* obj : CCArrayExt<GameObject*>(arr)) {
        if (!obj) continue;
        auto p = obj->getPosition();
        if (first) { s.minX = s.maxX = p.x; s.minY = s.maxY = p.y; first = false; }
        s.minX = std::min(s.minX, p.x); s.maxX = std::max(s.maxX, p.x);
        s.minY = std::min(s.minY, p.y); s.maxY = std::max(s.maxY, p.y);
        s.objs.push_back(obj);
    }
    return s;
}

int assignNewGroup(EditorUI* ui, Sel const& sel) {
    auto* lel = ui->m_editorLayer;
    int gid = lel->getNextFreeGroupID({});
    for (auto* o : sel.objs) {
        if (!o->m_isTrigger) o->addToGroup(gid);
    }
    return gid;
}

// invisible helper object (used as rotation center) belonging to group `gid`
std::string centerObject(float x, float y, int gid) {
    return fmt::format("1,211,2,{:.2f},3,{:.2f},32,0.05,57,{},121,1;", x, y, gid);
}

std::string moveTrigger(float x, float y, int target, float mx, float my, float dur) {
    return fmt::format("1,901,2,{:.2f},3,{:.2f},28,{:.2f},29,{:.2f},10,{:.2f},30,0,51,{},36,1;", x, y, mx, my, dur, target);
}

std::string rotateTrigger(float x, float y, int target, int center, float deg, float dur) {
    return fmt::format("1,1346,2,{:.2f},3,{:.2f},68,{:.1f},69,0,10,{:.2f},30,0,51,{},71,{},70,0,36,1;", x, y, deg, dur, target, center);
}

std::string pulseTrigger(float x, float y, int target, ccColor3B c, float fi, float hold, float fo) {
    return fmt::format("1,1006,2,{:.2f},3,{:.2f},7,{},8,{},9,{},45,{:.2f},46,{:.2f},47,{:.2f},48,0,51,{},52,1,36,1;",
        x, y, c.r, c.g, c.b, fi, hold, fo, target);
}

std::vector<std::string> splitFields(std::string const& s) {
    std::vector<std::string> f;
    size_t p = 0;
    while (true) {
        size_t c = s.find(',', p);
        if (c == std::string::npos) { f.push_back(s.substr(p)); break; }
        f.push_back(s.substr(p, c - p));
        p = c + 1;
    }
    return f;
}

std::string joinFields(std::vector<std::string> const& f) {
    std::string out;
    for (size_t i = 0; i < f.size(); ++i) { if (i) out += ','; out += f[i]; }
    return out;
}

void setField(std::vector<std::string>& f, std::string const& key, std::string const& val) {
    for (size_t i = 0; i + 1 < f.size(); i += 2) {
        if (f[i] == key) { f[i + 1] = val; return; }
    }
    f.push_back(key);
    f.push_back(val);
}

std::string getField(std::vector<std::string> const& f, std::string const& key, std::string def = "") {
    for (size_t i = 0; i + 1 < f.size(); i += 2) if (f[i] == key) return f[i + 1];
    return def;
}

// darken HSV value of an object string field list by `factor`
void darken(std::vector<std::string>& f, float factor) {
    std::string cur = getField(f, "43");
    float h = 0, s = 1, v = 1;
    std::string sf = "0", vf = "0";
    if (!cur.empty()) {
        std::vector<std::string> p;
        size_t a = 0;
        while (true) {
            size_t b = cur.find('a', a);
            if (b == std::string::npos) { p.push_back(cur.substr(a)); break; }
            p.push_back(cur.substr(a, b - a));
            a = b + 1;
        }
        if (p.size() >= 5) {
            h = std::strtof(p[0].c_str(), nullptr);
            s = std::strtof(p[1].c_str(), nullptr);
            v = std::strtof(p[2].c_str(), nullptr);
            sf = p[3]; vf = p[4];
        }
    }
    setField(f, "41", "1");
    setField(f, "43", fmt::format("{}a{:.3f}a{:.3f}a{}a{}", static_cast<int>(std::lround(h)), s, v * factor, sf, vf));
}
} // namespace

EffectsPanel* EffectsPanel::create(EditorUI* editorUI) {
    auto* ret = new EffectsPanel();
    if (ret && ret->init(editorUI)) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool EffectsPanel::init(EditorUI* editorUI) {
    if (!CCNode::init()) return false;
    this->setContentSize(m_size);
    m_editorUI = editorUI;

    auto* menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    menu->setContentSize(m_size);
    this->addChild(menu, 5);

    char const* names[4] = {"Pulse", "Move/Rot", "3D Depth", "Animate"};
    float cx = m_size.width * 0.5f;
    for (int i = 0; i < 4; ++i) {
        auto* spr = ButtonSprite::create(names[i], 92, true, "bigFont.fnt", "GJ_button_04.png", 24.f, 0.4f);
        auto* btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(EffectsPanel::onSubTab));
        btn->setTag(i);
        btn->setPosition({cx + (static_cast<float>(i) - 1.5f) * 100.f, m_size.height - 58.f});
        menu->addChild(btn);
        m_subSprites[i] = spr;
    }

    m_selLabel = CCLabelBMFont::create("", "chatFont.fnt");
    m_selLabel->setScale(0.72f);
    m_selLabel->setPosition({cx, m_size.height - 84.f});
    this->addChild(m_selLabel);

    m_statusLabel = CCLabelBMFont::create("Select objects in the editor, then Generate.", "chatFont.fnt");
    m_statusLabel->setScale(0.72f);
    m_statusLabel->setColor({180, 235, 255});
    m_statusLabel->setPosition({cx, 72.f});
    this->addChild(m_statusLabel);

    auto* genSpr = ButtonSprite::create("Generate!", "goldFont.fnt", "GJ_button_01.png", 0.9f);
    auto* genBtn = CCMenuItemSpriteExtra::create(genSpr, this, menu_selector(EffectsPanel::onGenerate));
    genBtn->setPosition({cx, 32.f});
    menu->addChild(genBtn);

    this->selectSubTab(0);
    return true;
}

void EffectsPanel::setStatus(std::string const& text, ccColor3B color) {
    if (m_statusLabel) { m_statusLabel->setString(text.c_str()); m_statusLabel->setColor(color); }
}

void EffectsPanel::refreshSelectionLabel() {
    auto sel = getSelection(m_editorUI);
    if (!sel.valid()) {
        m_selLabel->setString("No objects selected");
        m_selLabel->setColor({255, 175, 90});
    } else {
        m_selLabel->setString(fmt::format("{} objects selected ({:.0f} x {:.0f})", sel.objs.size(), sel.maxX - sel.minX, sel.maxY - sel.minY).c_str());
        m_selLabel->setColor({215, 225, 240});
    }
}

void EffectsPanel::onSubTab(CCObject* sender) {
    this->selectSubTab(static_cast<CCNode*>(sender)->getTag());
}

void EffectsPanel::selectSubTab(int index) {
    m_sub = index;
    for (int i = 0; i < 4; ++i) m_subSprites[i]->updateBGImage(i == index ? "GJ_button_01.png" : "GJ_button_04.png");
    this->refreshSelectionLabel();

    if (m_content) m_content->removeFromParent();
    m_content = CCNode::create();
    m_content->setContentSize(m_size);
    this->addChild(m_content, 4);
    m_swatch = nullptr;
    m_cycles.clear();

    auto* menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    menu->setContentSize(m_size);
    m_content->addChild(menu);

    auto addCycle = [&](std::string name, std::vector<std::string> opts, int def) {
        Cycle c;
        c.name = std::move(name);
        c.options = std::move(opts);
        c.index = def;
        m_cycles.push_back(c);
    };

    switch (index) {
        case 0:
            addCycle("Repeat", {"1", "3", "5", "8"}, 1);
            addCycle("Speed", {"Fast", "Normal", "Slow"}, 1);
            break;
        case 1:
            addCycle("Action", {"Move", "Rotate"}, 0);
            addCycle("Dir", {"Up", "Down", "Left", "Right"}, 0);
            addCycle("Dist", {"30", "60", "120", "240"}, 1);
            addCycle("Angle", {"45", "90", "180", "360"}, 1);
            addCycle("Time", {"0.25", "0.5", "1", "2"}, 1);
            break;
        case 2:
            addCycle("Layers", {"2", "4", "6", "8"}, 1);
            addCycle("Dir", {"NE", "NW", "SE", "SW"}, 3);
            addCycle("Offset", {"2", "3", "5", "8"}, 1);
            addCycle("Dark", {"Soft", "Medium", "Strong"}, 1);
            break;
        default:
            addCycle("Preset", {"Swing", "Float", "Spin"}, 0);
            addCycle("Count", {"4", "8", "16"}, 1);
            addCycle("Time", {"0.25", "0.5", "1"}, 1);
            addCycle("Amount", {"Small", "Medium", "Big"}, 1);
            break;
    }

    float cxm = m_size.width * 0.5f;
    for (size_t i = 0; i < m_cycles.size(); ++i) {
        auto& c = m_cycles[i];
        int col = static_cast<int>(i % 3), row = static_cast<int>(i / 3);
        float x = cxm + (static_cast<float>(col) - 1.f) * 122.f;
        float y = m_size.height - 124.f - row * 36.f;
        auto* spr = ButtonSprite::create(fmt::format("{}: {}", c.name, c.options[c.index]).c_str(), 114, true, "bigFont.fnt", "GJ_button_04.png", 26.f, 0.38f);
        auto* btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(EffectsPanel::onCycle));
        btn->setTag(static_cast<int>(i));
        btn->setPosition({x, y});
        menu->addChild(btn);
        c.label = spr->m_label;
    }

    if (index == 0) {
        auto* lbl = CCLabelBMFont::create("Color", "bigFont.fnt");
        lbl->setScale(0.4f);
        lbl->setPosition({cxm - 122.f - 6.f, m_size.height - 160.f});
        m_content->addChild(lbl);
        auto* sw = CCSprite::createWithSpriteFrameName("GJ_colorBtn_001.png");
        if (!sw) sw = CCSprite::create("GJ_square01.png");
        m_swatch = sw;
        m_swatch->setScale(0.8f);
        m_swatch->setColor(m_pulseColor);
        auto* swBtn = CCMenuItemSpriteExtra::create(m_swatch, this, menu_selector(EffectsPanel::onColor));
        swBtn->setPosition({cxm - 122.f + 40.f, m_size.height - 160.f});
        menu->addChild(swBtn);
    }

    char const* help[4] = {
        "Color pulses on the selected objects.",
        "Move or rotate the selection once.",
        "Adds darker layers behind for a 3D look.",
        "Repeating swing / float / spin triggers."
    };
    auto* h = CCLabelBMFont::create(help[index], "chatFont.fnt");
    h->setScale(0.7f);
    h->setColor({160, 170, 190});
    h->setPosition({cxm, 100.f});
    m_content->addChild(h);
}

void EffectsPanel::onCycle(CCObject* sender) {
    size_t i = static_cast<size_t>(static_cast<CCNode*>(sender)->getTag());
    if (i >= m_cycles.size()) return;
    auto& c = m_cycles[i];
    c.index = (c.index + 1) % static_cast<int>(c.options.size());
    if (c.label) c.label->setString(fmt::format("{}: {}", c.name, c.options[c.index]).c_str());
}

void EffectsPanel::onColor(CCObject*) {
    auto* picker = ColorPickPopup::create(ccColor4B{m_pulseColor.r, m_pulseColor.g, m_pulseColor.b, 255});
    if (!picker) return;
    Ref<EffectsPanel> self = this;
    picker->setCallback([self](ccColor4B const& c) {
        self->m_pulseColor = {c.r, c.g, c.b};
        if (self->m_swatch) self->m_swatch->setColor(self->m_pulseColor);
    });
    picker->show();
}

void EffectsPanel::onGenerate(CCObject*) {
    this->refreshSelectionLabel();
    if (!getSelection(m_editorUI).valid()) {
        this->setStatus("Chon object trong editor truoc!", {255, 175, 90});
        return;
    }
    switch (m_sub) {
        case 0: generatePulse(); break;
        case 1: generateMoveRotate(); break;
        case 2: generateDepth(); break;
        default: generateAnimate(); break;
    }
}

void EffectsPanel::generatePulse() {
    auto sel = getSelection(m_editorUI);
    int gid = assignNewGroup(m_editorUI, sel);
    static constexpr int REPEATS[] = {1, 3, 5, 8};
    int n = REPEATS[cyc(0)];
    float fi, hold, fo;
    switch (cyc(1)) {
        case 0: fi = 0.05f; hold = 0.05f; fo = 0.2f; break;
        case 2: fi = 0.3f; hold = 0.2f; fo = 0.8f; break;
        default: fi = 0.1f; hold = 0.1f; fo = 0.4f; break;
    }
    float spacing = std::max(60.f, (fi + hold + fo) * 311.f);
    std::string str;
    for (int i = 0; i < n; ++i) {
        str += pulseTrigger(sel.minX - 60.f - i * spacing * 0.0f + i * spacing, sel.maxY + 90.f, gid, m_pulseColor, fi, hold, fo);
    }
    size_t c = createObjectsAbsolute(m_editorUI, str, false);
    this->setStatus(c ? fmt::format("Done! {} pulse trigger(s), group {}.", c, gid) : "Loi tao trigger!", c ? ccColor3B{160, 255, 180} : ccColor3B{255, 110, 110});
}

void EffectsPanel::generateMoveRotate() {
    auto sel = getSelection(m_editorUI);
    int gid = assignNewGroup(m_editorUI, sel);
    static constexpr float DIST[] = {30, 60, 120, 240};
    static constexpr float ANG[] = {45, 90, 180, 360};
    static constexpr float TIME[] = {0.25f, 0.5f, 1.f, 2.f};
    float t = TIME[cyc(4)];
    float x = sel.minX - 60.f, y = sel.maxY + 90.f;
    std::string str;
    if (cyc(0) == 0) {
        float d = DIST[cyc(2)];
        float mx = 0, my = 0;
        switch (cyc(1)) {
            case 0: my = d; break;
            case 1: my = -d; break;
            case 2: mx = -d; break;
            default: mx = d; break;
        }
        str = moveTrigger(x, y, gid, mx, my, t);
    } else {
        int cgid = m_editorUI->m_editorLayer->getNextFreeGroupID({gid});
        str = centerObject(sel.cx(), sel.cy(), cgid) + rotateTrigger(x, y, gid, cgid, ANG[cyc(3)], t);
    }
    size_t c = createObjectsAbsolute(m_editorUI, str, false);
    this->setStatus(c ? fmt::format("Done! Trigger added (group {}).", gid) : "Loi tao trigger!", c ? ccColor3B{160, 255, 180} : ccColor3B{255, 110, 110});
}

void EffectsPanel::generateDepth() {
    auto sel = getSelection(m_editorUI);
    auto* lel = m_editorUI->m_editorLayer;
    static constexpr int LAYERS[] = {2, 4, 6, 8};
    static constexpr float OFFS[] = {2, 3, 5, 8};
    static constexpr float DARK[] = {0.85f, 0.7f, 0.55f};
    int layers = LAYERS[cyc(0)];
    float off = OFFS[cyc(2)];
    float dirX = (cyc(1) == 0 || cyc(1) == 2) ? 1.f : -1.f;
    float dirY = (cyc(1) == 0 || cyc(1) == 1) ? 1.f : -1.f;
    float dark = DARK[cyc(3)];

    std::string out;
    size_t srcCount = 0;
    for (auto* o : sel.objs) {
        if (o->m_isTrigger) continue;
        auto fields = splitFields(o->getSaveString(lel));
        ++srcCount;
        float x = std::strtof(getField(fields, "2", "0").c_str(), nullptr);
        float y = std::strtof(getField(fields, "3", "0").c_str(), nullptr);
        int z = std::atoi(getField(fields, "25", "0").c_str());
        for (int i = layers; i >= 1; --i) {
            auto f = fields;
            setField(f, "2", fmt::format("{:.2f}", x - dirX * off * i));
            setField(f, "3", fmt::format("{:.2f}", y - dirY * off * i));
            setField(f, "25", std::to_string(z - i));
            darken(f, std::pow(dark, static_cast<float>(i) / layers * 2.f));
            out += joinFields(f) + ";";
        }
    }
    if (out.empty() || srcCount * layers > 60000) {
        this->setStatus(out.empty() ? "Khong co object hop le!" : "Qua nhieu object, giam Layers.", {255, 130, 110});
        return;
    }
    size_t c = createObjectsAbsolute(m_editorUI, out, false);
    this->setStatus(c ? fmt::format("Done! {} depth objects added.", c) : "Loi tao object!", c ? ccColor3B{160, 255, 180} : ccColor3B{255, 110, 110});
}

void EffectsPanel::generateAnimate() {
    auto sel = getSelection(m_editorUI);
    int gid = assignNewGroup(m_editorUI, sel);
    static constexpr int COUNTS[] = {4, 8, 16};
    static constexpr float TIME[] = {0.25f, 0.5f, 1.f};
    int n = COUNTS[cyc(1)];
    float t = TIME[cyc(2)];
    int amt = cyc(3); // 0 small, 1 medium, 2 big
    float spacing = std::max(40.f, t * 311.f);
    float y = sel.maxY + 90.f;
    std::string str;

    if (cyc(0) == 0) { // swing
        static constexpr float A[] = {12, 25, 45};
        int cgid = m_editorUI->m_editorLayer->getNextFreeGroupID({gid});
        str += centerObject(sel.cx(), sel.cy(), cgid);
        for (int i = 0; i < n; ++i) {
            float deg = (i == 0) ? A[amt] : ((i % 2 == 1) ? -2.f * A[amt] : 2.f * A[amt]);
            str += rotateTrigger(sel.minX - 60.f + i * spacing, y, gid, cgid, deg, t);
        }
    } else if (cyc(0) == 1) { // float
        static constexpr float A[] = {8, 20, 40};
        for (int i = 0; i < n; ++i) {
            float dy = (i == 0) ? A[amt] : ((i % 2 == 1) ? -2.f * A[amt] : 2.f * A[amt]);
            str += moveTrigger(sel.minX - 60.f + i * spacing, y, gid, 0.f, dy, t);
        }
    } else { // spin
        int cgid = m_editorUI->m_editorLayer->getNextFreeGroupID({gid});
        str += centerObject(sel.cx(), sel.cy(), cgid);
        for (int i = 0; i < n; ++i) {
            str += rotateTrigger(sel.minX - 60.f + i * spacing, y, gid, cgid, 360.f, t);
        }
    }
    size_t c = createObjectsAbsolute(m_editorUI, str, false);
    this->setStatus(c ? fmt::format("Done! {} objects/triggers (group {}).", c, gid) : "Loi tao trigger!", c ? ccColor3B{160, 255, 180} : ccColor3B{255, 110, 110});
}

} // namespace autodeco
