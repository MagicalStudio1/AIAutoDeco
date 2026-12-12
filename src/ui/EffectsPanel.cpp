#include "EffectsPanel.hpp"
#include "../deco/Placement.hpp"
#include <Geode/ui/ColorPickPopup.hpp>
#include <Geode/ui/Notification.hpp>
#include <algorithm>
#include <cmath>
#include <fmt/format.h>

#include "Glass.hpp"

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

void dropField(std::vector<std::string>& f, std::string const& key) {
    for (size_t i = 0; i + 1 < f.size();) {
        if (f[i] == key) f.erase(f.begin() + static_cast<long>(i), f.begin() + static_cast<long>(i) + 2);
        else i += 2;
    }
}

struct Layer { float dx, dy, rot, scale, dark; };

std::vector<Layer> prismLayers(int sides, int n, float off) {
    std::vector<Layer> L;
    for (int i = 1; i <= n; ++i) {
        float t = static_cast<float>(i) / n;
        L.push_back({0.f, off * i * 0.5f, i * (360.f / sides), 1.f - 0.15f * t, 0.92f - 0.35f * t});
    }
    return L;
}

std::vector<Layer> ringLayers(int count, float rx, float ry, float scale, float rotOffset) {
    std::vector<Layer> L;
    for (int k = 0; k < count; ++k) {
        float a = 6.2831853f * k / count;
        float s = std::sin(a);
        L.push_back({rx * std::cos(a), ry * s, a * 57.2958f + rotOffset, scale, 0.55f + 0.4f * (s + 1.f) * 0.5f});
    }
    return L;
}

std::vector<Layer> layersFor(int shape, int n, float off) {
    std::vector<Layer> L;
    auto stack = [&](auto fn) {
        for (int i = 1; i <= n; ++i) {
            float t = static_cast<float>(i) / n;
            L.push_back(fn(static_cast<float>(i), t));
        }
    };
    switch (shape) {
        case 0:  return ringLayers(std::max(8, 2 * n), off * n * 1.8f, off * n * 0.5f, 0.55f, 0.f);  // planet + ring
        case 13: return ringLayers(std::max(8, 2 * n), off * n * 1.2f, off * n * 1.2f, 0.6f, 0.f);   // donut
        case 14: return ringLayers(5, off * 3.f, off * 3.f, 0.8f, 0.f);                               // star
        case 2:  return prismLayers(8, n, off);
        case 7:  return prismLayers(5, n, off);
        case 8:  return prismLayers(6, n, off);
        case 11: return ringLayers(std::max(6, 2 * n), off * n * 0.9f, off * n * 0.9f, 0.85f, 37.f);
        case 12: return ringLayers(std::max(6, 2 * n), off * n * 0.9f, off * n * 0.9f, 0.85f, 41.f);
        case 3:  stack([&](float i, float t) { return Layer{off * i * 0.3f, off * i * 0.3f, 45.f * i, 1.f - 0.1f * t, 0.9f - 0.3f * t}; }); break;
        case 5:  stack([&](float i, float t) { return Layer{0.f, off * i, 45.f * i, 1.f - 0.6f * t, 0.9f - 0.4f * t}; }); break;
        case 9:  stack([&](float i, float t) { return Layer{off * i * 0.6f, 0.f, 0.f, 1.f, 1.f - 0.25f * t}; }); break;
        case 10: stack([&](float i, float t) { return Layer{0.f, off * i * 1.5f, 0.f, 1.f - 0.75f * t, 0.95f - 0.4f * t}; }); break;
        case 4:  stack([&](float i, float t) { return Layer{0.f, off * i * 1.2f, 0.f, 1.f - 0.7f * t, 0.95f - 0.4f * t}; }); break;
        case 6:  stack([&](float i, float t) { return Layer{-off * i, off * i * 0.5f, 0.f, 1.f, 0.9f - 0.5f * t}; }); break;
        default: stack([&](float i, float t) { return Layer{off * i, off * i, 0.f, 1.f, 0.9f - 0.5f * t}; }); break;
    }
    return L;
}

std::string buildLayers(EditorUI* ui, Sel const& sel, std::vector<Layer> const& layers) {
    auto* lel = ui->m_editorLayer;
    std::string out;
    for (auto* o : sel.objs) {
        if (o->m_isTrigger) continue;
        auto base = splitFields(o->getSaveString(lel));
        dropField(base, "57"); // copies must not join the original's groups
        float x = std::strtof(getField(base, "2", "0").c_str(), nullptr);
        float y = std::strtof(getField(base, "3", "0").c_str(), nullptr);
        float rot0 = std::strtof(getField(base, "6", "0").c_str(), nullptr);
        float sc0 = std::strtof(getField(base, "32", "1").c_str(), nullptr);
        if (sc0 <= 0.f) sc0 = 1.f;
        int z0 = std::atoi(getField(base, "25", "0").c_str());
        for (auto const& L : layers) {
            auto f = base;
            setField(f, "2", fmt::format("{:.2f}", x + L.dx));
            setField(f, "3", fmt::format("{:.2f}", y + L.dy));
            setField(f, "6", fmt::format("{:.1f}", rot0 + L.rot));
            setField(f, "32", fmt::format("{:.3f}", sc0 * L.scale));
            setField(f, "25", std::to_string(z0 - 1));
            darken(f, L.dark);
            out += joinFields(f) + ";";
        }
    }
    return out;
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

    float cx = m_size.width * 0.5f;
    m_subTabs = glass::SegmentedTabs::create({"Pulse", "Move/Rot", "3D Depth", "Animate"}, 98.f, 28.f, [this](int i) { this->selectSubTab(i); });
    m_subTabs->setPosition({cx, m_size.height - 62.f});
    this->addChild(m_subTabs, 6);

    m_selLabel = CCLabelBMFont::create("", "chatFont.fnt");
    m_selLabel->setScale(0.72f);
    m_selLabel->setPosition({cx, m_size.height - 84.f});
    this->addChild(m_selLabel);

    m_statusLabel = CCLabelBMFont::create("Select objects in the editor, then Generate.", "chatFont.fnt");
    m_statusLabel->setScale(0.72f);
    m_statusLabel->setColor({150, 205, 255});
    m_statusLabel->setPosition({cx, 46.f});
    this->addChild(m_statusLabel);

    auto* genSpr = glass::GlassButton::create("Generate!", "goldFont.fnt", "GJ_button_01.png", 0.9f);
    auto* genBtn = CCMenuItemSpriteExtra::create(genSpr, this, menu_selector(EffectsPanel::onGenerate));
    genBtn->setPosition({cx, 18.f});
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
        m_selLabel->setColor({255, 190, 90});
    } else {
        m_selLabel->setString(fmt::format("{} objects selected ({:.0f} x {:.0f})", sel.objs.size(), sel.maxX - sel.minX, sel.maxY - sel.minY).c_str());
        m_selLabel->setColor({242, 245, 255});
    }
}

void EffectsPanel::selectSubTab(int index) {
    m_sub = index;
    if (m_subTabs) m_subTabs->select(index);
    this->refreshSelectionLabel();
    m_selLabel->setAnchorPoint({0.5f, 0.5f});
    m_selLabel->setPosition({m_size.width * 0.5f, m_size.height - 84.f});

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
            addCycle("Gap", {"1", "2", "3", "5"}, 1);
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
        float bw = 114.f;
        if (index == 2) {
            x = (i == 0) ? 296.f : 396.f;
            y = m_size.height - 84.f;
            bw = 96.f;
        }
        auto* spr = ButtonSprite::create(fmt::format("{}: {}", c.name, c.options[c.index]).c_str(), bw, true, "bigFont.fnt", "GJ_button_04.png", 26.f, 0.38f);
        auto* btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(EffectsPanel::onCycle));
        btn->setTag(static_cast<int>(i));
        btn->setPosition({x, y});
        menu->addChild(btn);
        c.label = spr->m_label;
    }

    if (index == 2) {
        this->build3DGrid(menu);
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
        "Pick a 3D shape, select objects, then Generate.",
        "Repeating swing / float / spin triggers."
    };
    auto* h = CCLabelBMFont::create(help[index], "chatFont.fnt");
    h->setScale(0.7f);
    h->setColor({175, 182, 205});
    h->setPosition({cxm, 110.f});
    m_content->addChild(h);
    h->setVisible(index != 2);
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
        this->setStatus("Chon object trong editor truoc!", {255, 190, 90});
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
    this->setStatus(c ? fmt::format("Done! {} pulse trigger(s), group {}.", c, gid) : "Loi tao trigger!", c ? ccColor3B{140, 255, 170} : ccColor3B{255, 135, 125});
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
    this->setStatus(c ? fmt::format("Done! Trigger added (group {}).", gid) : "Loi tao trigger!", c ? ccColor3B{140, 255, 170} : ccColor3B{255, 135, 125});
}

void EffectsPanel::generateDepth() {
    static constexpr int LAYERS[] = {2, 4, 6, 8};
    static constexpr int GAPS[] = {1, 2, 3, 5};
    auto sel = getSelection(m_editorUI);
    auto layers = layersFor(m_shape, LAYERS[cyc(0)], static_cast<float>(GAPS[cyc(1)]));
    if (sel.objs.size() * layers.size() > static_cast<size_t>(maxObjectLimit())) {
        this->setStatus(fmt::format("Qua Limit ({} object). Bam Limit o tab Art de tang.", sel.objs.size() * layers.size()), {255, 135, 125});
        return;
    }
    std::string out = buildLayers(m_editorUI, sel, layers);
    if (out.empty()) {
        this->setStatus("Khong co object hop le!", {255, 135, 125});
        return;
    }
    size_t c = createObjectsAbsolute(m_editorUI, out, false);
    this->setStatus(c ? fmt::format("Done! {} 3D objects added.", c) : "Loi tao object!", c ? ccColor3B{140, 255, 170} : ccColor3B{255, 135, 125});
}

void EffectsPanel::onShape(CCObject* sender) {
    m_shape = static_cast<CCNode*>(sender)->getTag();
    this->scheduleOnce(schedule_selector(EffectsPanel::refresh3D), 0.f);
}

void EffectsPanel::refresh3D(float) {
    this->selectSubTab(2);
}

void EffectsPanel::build3DGrid(CCMenu* menu) {
    static char const* NAMES[15] = {
        "Hanh tinh", "Lap phuong", "Bat giac", "Kim cuong", "Kim tu thap",
        "Tu dien", "Lang tru tam giac", "Ngu giac", "Luc giac", "Tru",
        "Non", "Icosaedron", "Dodecaedron", "Vanh khuyen", "Ngoi sao"
    };
    auto dir = Mod::get()->getResourcesDir();
    float cx = m_size.width * 0.5f;
    for (int i = 0; i < 15; ++i) {
        int c = i % 5, r = i / 5;
        bool on = (i == m_shape);
        auto* card = CCNode::create();
        card->setContentSize({66.f, 36.f});
        auto* plate = glass::rounded(66.f, 36.f, on ? ccColor3B{255, 255, 255} : ccColor3B{120, 130, 160}, on ? 110 : 40);
        plate->setPosition({33.f, 18.f});
        card->addChild(plate);
        auto* icon = CCSprite::create((dir / ("icon_" + std::to_string(i) + ".png")).string().c_str());
        if (icon) {
            icon->setScale(28.f / 96.f);
            icon->setPosition({33.f, 18.f});
            card->addChild(icon, 2);
        }
        auto* btn = CCMenuItemSpriteExtra::create(card, this, menu_selector(EffectsPanel::onShape));
        btn->setTag(i);
        btn->setPosition({cx + (static_cast<float>(c) - 2.f) * 74.f, 172.f - static_cast<float>(r) * 44.f});
        menu->addChild(btn);
        (void)NAMES;
    }
    if (m_selLabel) {
        m_selLabel->setAnchorPoint({0.f, 0.5f});
        m_selLabel->setPosition({22.f, m_size.height - 84.f});
        auto sel = getSelection(m_editorUI);
        m_selLabel->setString(fmt::format("3D: {}  |  {} selected", NAMES[m_shape], sel.objs.size()).c_str());
    }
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
    this->setStatus(c ? fmt::format("Done! {} objects/triggers (group {}).", c, gid) : "Loi tao trigger!", c ? ccColor3B{140, 255, 170} : ccColor3B{255, 135, 125});
}

} // namespace autodeco
