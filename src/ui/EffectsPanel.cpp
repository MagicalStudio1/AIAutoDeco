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
            y = m_size.height - 88.f;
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

// Draws a flat, shaded 3D-style block icon with CCDrawNode (no texture files).
// Coordinates use a 48x48 design grid, scaled to about 20px.
static CCNode* makeShapeIcon(int i) {
    auto* dn = CCDrawNode::create();
    const float s = 20.f / 48.f;
    auto P = [s](float x, float y) { return CCPoint{(x - 24.f) * s, (24.f - y) * s}; };
    auto C = [](int r, int g, int b) { return ccColor4F{r / 255.f, g / 255.f, b / 255.f, 1.f}; };
    auto poly = [&](std::vector<std::pair<float, float>> pts, ccColor4F col) {
        std::vector<CCPoint> v;
        for (auto& q : pts) v.push_back(P(q.first, q.second));
        dn->drawPolygon(v.data(), static_cast<unsigned int>(v.size()), col, 0.f, ccColor4F{0, 0, 0, 0});
    };
    auto ellipse = [&](float cx, float cy, float rx, float ry, ccColor4F col) {
        std::vector<CCPoint> v;
        for (int k = 0; k < 24; ++k) {
            float a = static_cast<float>(k) * 6.2831853f / 24.f;
            v.push_back(P(cx + rx * std::cos(a), cy + ry * std::sin(a)));
        }
        dn->drawPolygon(v.data(), static_cast<unsigned int>(v.size()), col, 0.f, ccColor4F{0, 0, 0, 0});
    };
    switch (i) {
        case 0: // planet
            ellipse(24, 24, 18, 18, C(168, 60, 110));
            ellipse(18, 17, 7, 7, C(232, 121, 168));
            for (int k = 0; k < 20; ++k) {
                float a0 = static_cast<float>(k) * 6.2831853f / 20.f;
                float a1 = static_cast<float>(k + 1) * 6.2831853f / 20.f;
                dn->drawSegment(P(24 + 23 * std::cos(a0), 26 + 5 * std::sin(a0)),
                                P(24 + 23 * std::cos(a1), 26 + 5 * std::sin(a1)), 0.9f, C(245, 195, 90));
            }
            break;
        case 1: // cube
            poly({{8, 16}, {26, 8}, {40, 16}, {22, 24}}, C(143, 211, 255));
            poly({{8, 16}, {22, 24}, {22, 42}, {8, 34}}, C(42, 163, 217));
            poly({{22, 24}, {40, 16}, {40, 34}, {22, 42}}, C(26, 111, 163));
            break;
        case 2: // octagon prism
            poly({{14, 10}, {34, 10}, {44, 24}, {34, 38}, {14, 38}, {4, 24}}, C(181, 140, 255));
            poly({{14, 10}, {34, 10}, {30, 18}, {18, 18}}, C(227, 212, 255));
            break;
        case 3: // diamond
            poly({{24, 4}, {42, 20}, {24, 44}, {6, 20}}, C(63, 208, 201));
            poly({{24, 4}, {42, 20}, {24, 20}}, C(159, 243, 238));
            poly({{6, 20}, {24, 20}, {24, 44}}, C(35, 133, 127));
            break;
        case 4: // pyramid
            poly({{24, 4}, {42, 40}, {6, 40}}, C(242, 179, 61));
            poly({{24, 4}, {6, 40}, {24, 40}}, C(168, 109, 18));
            break;
        case 5: // tetrahedron
            poly({{24, 4}, {44, 42}, {4, 42}}, C(76, 194, 122));
            poly({{24, 4}, {4, 42}, {24, 42}}, C(37, 116, 74));
            break;
        case 6: // triangular prism
            poly({{4, 36}, {14, 12}, {24, 36}}, C(228, 119, 90));
            poly({{24, 36}, {14, 12}, {40, 22}, {30, 44}}, C(184, 73, 44));
            break;
        case 7: // pentagon prism
            poly({{14, 8}, {34, 8}, {42, 20}, {36, 36}, {12, 36}, {6, 20}}, C(90, 169, 255));
            poly({{14, 8}, {34, 8}, {42, 20}, {24, 24}, {6, 20}}, C(185, 219, 255));
            break;
        case 8: // hexagon prism
            poly({{14, 8}, {34, 8}, {44, 24}, {34, 40}, {14, 40}, {4, 24}}, C(224, 85, 154));
            poly({{14, 8}, {34, 8}, {44, 24}, {24, 24}, {4, 24}}, C(255, 179, 214));
            break;
        case 9: // cylinder
            ellipse(24, 12, 16, 6, C(230, 235, 245));
            poly({{8, 12}, {40, 12}, {40, 36}, {8, 36}}, C(168, 177, 200));
            ellipse(24, 36, 16, 6, C(125, 135, 159));
            break;
        case 10: // cone
            poly({{24, 4}, {40, 40}, {8, 40}}, C(240, 138, 75));
            poly({{24, 4}, {8, 40}, {24, 40}}, C(179, 90, 38));
            break;
        case 11: // icosahedron
            poly({{24, 4}, {42, 14}, {42, 34}, {24, 44}, {6, 34}, {6, 14}}, C(79, 209, 184));
            poly({{24, 4}, {42, 14}, {24, 24}, {6, 14}}, C(184, 245, 232));
            poly({{24, 24}, {42, 14}, {42, 34}, {24, 44}}, C(42, 140, 122));
            break;
        case 12: // dodecahedron
            poly({{24, 4}, {40, 16}, {36, 36}, {12, 36}, {8, 16}}, C(232, 88, 79));
            poly({{24, 4}, {40, 16}, {24, 22}, {8, 16}}, C(255, 176, 168));
            break;
        case 13: // torus
            for (int k = 0; k < 24; ++k) {
                float a0 = static_cast<float>(k) * 6.2831853f / 24.f;
                float a1 = static_cast<float>(k + 1) * 6.2831853f / 24.f;
                dn->drawSegment(P(24 + 14 * std::cos(a0), 24 + 14 * std::sin(a0)),
                                P(24 + 14 * std::cos(a1), 24 + 14 * std::sin(a1)), 1.6f, C(192, 122, 166));
            }
            break;
        case 14: // star
            poly({{24, 3}, {30, 17}, {45, 18}, {33, 28}, {37, 44}, {24, 35}, {11, 44}, {15, 28}, {3, 18}, {18, 17}},
                 C(245, 201, 61));
            break;
        default: break;
    }
    dn->setPosition({14.f, 18.f});
    return dn;
}

void EffectsPanel::build3DGrid(CCMenu* menu) {
    static char const* NAMES[15] = {
        "Hanh tinh", "Lap phuong", "Bat giac", "Kim cuong", "Kim tu thap",
        "Tu dien", "Lang tru tam giac", "Ngu giac", "Luc giac", "Tru",
        "Non", "Icosaedron", "Dodecaedron", "Vanh khuyen", "Ngoi sao"
    };
    float cx = m_size.width * 0.5f;
    for (int i = 0; i < 15; ++i) {
        int c = i % 5, r = i / 5;
        bool on = (i == m_shape);
        auto* card = CCNode::create();
        card->setContentSize({66.f, 36.f});
        auto* plate = glass::rounded(66.f, 36.f, on ? ccColor3B{255, 255, 255} : ccColor3B{120, 130, 160}, on ? 110 : 40);
        plate->setPosition({33.f, 18.f});
        card->addChild(plate);
        card->addChild(makeShapeIcon(i), 2);
        auto* name = CCLabelBMFont::create(NAMES[i], "chatFont.fnt");
        name->setScale(0.34f);
        name->setColor(on ? ccColor3B{18, 22, 36} : ccColor3B{242, 245, 255});
        name->setPosition({43.f, 18.f});
        card->addChild(name, 2);
        auto* btn = CCMenuItemSpriteExtra::create(card, this, menu_selector(EffectsPanel::onShape));
        btn->setTag(i);
        btn->setPosition({cx + (static_cast<float>(c) - 2.f) * 74.f, 172.f - static_cast<float>(r) * 44.f});
        menu->addChild(btn);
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
