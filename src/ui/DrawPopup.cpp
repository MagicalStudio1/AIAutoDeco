#include "DrawPopup.hpp"
#include "../deco/ImageArt.hpp"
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
int packRGB(ccColor3B c) { return (c.r << 16) | (c.g << 8) | c.b; }
ccColor4F toF(int key, float a = 1.f) {
    return {((key >> 16) & 255) / 255.f, ((key >> 8) & 255) / 255.f, (key & 255) / 255.f, a};
}
constexpr int BG_KEY = 0x1a3566;

// Quadratic curve from a to b; the control point bulges 25% of the chord to the left of the drag.
CCPoint curveCtrl(CCPoint a, CCPoint b) {
    float dx = b.x - a.x, dy = b.y - a.y;
    CCPoint mid{(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f};
    return {mid.x - dy * 0.25f, mid.y + dx * 0.25f};
}
CCPoint curveAt(CCPoint a, CCPoint c, CCPoint b, float t) {
    float u = 1.f - t;
    return {u * u * a.x + 2.f * u * t * c.x + t * t * b.x, u * u * a.y + 2.f * u * t * c.y + t * t * b.y};
}
constexpr int kCurveSteps = 24;
} // namespace

// ============================================================================
// CanvasNode
// ============================================================================

CanvasNode* CanvasNode::create(CCSize size) {
    auto* ret = new CanvasNode();
    if (ret && ret->init(size)) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool CanvasNode::init(CCSize size) {
    if (!CCLayer::init()) return false;
    m_size = size;
    m_cell = size.width / static_cast<float>(COLS);
    this->setContentSize(size);
    m_grid.assign(static_cast<size_t>(COLS) * ROWS, -1);

    auto* bg = CCLayerColor::create({0x1a, 0x35, 0x66, 255}, size.width, size.height);
    this->addChild(bg, 0);

    m_view = CCDrawNode::create();
    this->addChild(m_view, 2);
    m_preview = CCDrawNode::create();
    this->addChild(m_preview, 3);

    this->setTouchEnabled(true);
    return true;
}

void CanvasNode::registerWithTouchDispatcher() {
    CCDirector::get()->getTouchDispatcher()->addTargetedDelegate(this, -520, true);
}

CCPoint CanvasNode::toGrid(CCPoint local) const {
    return {local.x / m_cell, static_cast<float>(ROWS) - local.y / m_cell};
}

void CanvasNode::stampDisc(float gx, float gy, float r, int key) {
    int x0 = std::max(0, static_cast<int>(std::floor(gx - r)));
    int x1 = std::min(COLS - 1, static_cast<int>(std::ceil(gx + r)));
    int y0 = std::max(0, static_cast<int>(std::floor(gy - r)));
    int y1 = std::min(ROWS - 1, static_cast<int>(std::ceil(gy + r)));
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            float dx = (x + 0.5f) - gx, dy = (y + 0.5f) - gy;
            if (dx * dx + dy * dy <= r * r + 0.25f) m_grid[static_cast<size_t>(y) * COLS + x] = key;
        }
    }
}

void CanvasNode::stampSegment(CCPoint a, CCPoint b, float r, int key) {
    float len = std::hypot(b.x - a.x, b.y - a.y);
    int steps = std::max(1, static_cast<int>(len / 0.4f));
    for (int i = 0; i <= steps; ++i) {
        float t = static_cast<float>(i) / steps;
        stampDisc(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, r, key);
    }
}

void CanvasNode::pushUndo() {
    m_undo.push_back(m_grid);
    if (m_undo.size() > 30) m_undo.erase(m_undo.begin());
    m_redo.clear();
}

void CanvasNode::redraw() {
    m_view->clear();
    for (auto const& r : mergeRects(m_grid, COLS, ROWS)) {
        float x0 = r.x * m_cell, x1 = (r.x + r.w) * m_cell;
        float y0 = (ROWS - (r.y + r.h)) * m_cell, y1 = (ROWS - r.y) * m_cell;
        CCPoint v[4] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
        m_view->drawPolygon(v, 4, toF(r.key), 0.f, toF(r.key, 0.f));
    }
}

bool CanvasNode::ccTouchBegan(CCTouch* t, CCEvent*) {
    auto p = this->convertToNodeSpace(t->getLocation());
    if (p.x < 0 || p.y < 0 || p.x > m_size.width || p.y > m_size.height) return false;
    // only react if every ancestor is visible
    for (CCNode* n = this; n; n = n->getParent()) if (!n->isVisible()) return false;
    m_drawing = true;
    m_pts.clear();
    m_pts.push_back(p);
    this->ccTouchMoved(t, nullptr);
    return true;
}

void CanvasNode::ccTouchMoved(CCTouch* t, CCEvent*) {
    if (!m_drawing) return;
    auto p = this->convertToNodeSpace(t->getLocation());
    p.x = std::clamp(p.x, 0.f, m_size.width);
    p.y = std::clamp(p.y, 0.f, m_size.height);

    float rDisp = std::max(0.5f, m_thick * 0.5f) * m_cell;
    auto col = toF(m_tool == DrawTool::Eraser ? BG_KEY : packRGB(m_color));

    if (m_tool == DrawTool::Line) {
        m_preview->clear();
        m_preview->drawSegment(m_pts.front(), p, rDisp, col);
        if (m_pts.size() == 1) m_pts.push_back(p); else m_pts.back() = p;
    } else if (m_tool == DrawTool::Curve) {
        m_preview->clear();
        if (m_pts.size() == 1) m_pts.push_back(p); else m_pts.back() = p;
        CCPoint a = m_pts.front(), b = m_pts.back(), c = curveCtrl(a, b);
        CCPoint prev = a;
        for (int i = 1; i <= kCurveSteps; ++i) {
            CCPoint q = curveAt(a, c, b, static_cast<float>(i) / kCurveSteps);
            m_preview->drawSegment(prev, q, rDisp, col);
            prev = q;
        }
    } else {
        m_preview->drawSegment(m_pts.back(), p, rDisp, col);
        m_pts.push_back(p);
    }
}

void CanvasNode::commit() {
    if (m_pts.empty()) return;
    pushUndo();
    float r = std::max(0.5f, m_thick * 0.5f);
    int key = (m_tool == DrawTool::Eraser) ? -1 : packRGB(m_color);
    if (m_pts.size() == 1) {
        auto g = toGrid(m_pts[0]);
        if (m_tool == DrawTool::Eraser) floodErase(g);
        else stampDisc(g.x, g.y, r, key);
    } else if (m_tool == DrawTool::Line) {
        stampSegment(toGrid(m_pts.front()), toGrid(m_pts.back()), r, key);
    } else if (m_tool == DrawTool::Curve) {
        CCPoint a = m_pts.front(), b = m_pts.back(), c = curveCtrl(a, b);
        CCPoint prev = a;
        for (int i = 1; i <= kCurveSteps; ++i) {
            CCPoint q = curveAt(a, c, b, static_cast<float>(i) / kCurveSteps);
            stampSegment(toGrid(prev), toGrid(q), r, key);
            prev = q;
        }
    } else {
        for (size_t i = 1; i < m_pts.size(); ++i) stampSegment(toGrid(m_pts[i - 1]), toGrid(m_pts[i]), r, key);
    }
    m_preview->clear();
    this->redraw();
}

// Erases the whole connected stroke (same colour, 8-neighbour) under a tap.
void CanvasNode::floodErase(CCPoint g) {
    int sx = static_cast<int>(std::floor(g.x)), sy = static_cast<int>(std::floor(g.y));
    if (sx < 0 || sy < 0 || sx >= COLS || sy >= ROWS) return;
    int key = m_grid[static_cast<size_t>(sy) * COLS + sx];
    if (key == -1) return;
    std::vector<int> stack{sy * COLS + sx};
    m_grid[static_cast<size_t>(sy) * COLS + sx] = -1;
    while (!stack.empty()) {
        int idx = stack.back();
        stack.pop_back();
        int x = idx % COLS, y = idx / COLS;
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                int nx = x + dx, ny = y + dy;
                if (nx < 0 || ny < 0 || nx >= COLS || ny >= ROWS) continue;
                size_t n = static_cast<size_t>(ny) * COLS + nx;
                if (m_grid[n] != key) continue;
                m_grid[n] = -1;
                stack.push_back(static_cast<int>(n));
            }
        }
    }
}

void CanvasNode::ccTouchEnded(CCTouch* t, CCEvent*) {
    if (!m_drawing) return;
    this->ccTouchMoved(t, nullptr);
    m_drawing = false;
    this->commit();
}

void CanvasNode::ccTouchCancelled(CCTouch*, CCEvent*) {
    m_drawing = false;
    m_preview->clear();
}

void CanvasNode::undo() {
    if (m_undo.empty()) return;
    m_redo.push_back(m_grid);
    m_grid = m_undo.back();
    m_undo.pop_back();
    this->redraw();
}

void CanvasNode::redo() {
    if (m_redo.empty()) return;
    m_undo.push_back(m_grid);
    m_grid = m_redo.back();
    m_redo.pop_back();
    this->redraw();
}

void CanvasNode::clearAll() {
    pushUndo();
    std::fill(m_grid.begin(), m_grid.end(), -1);
    this->redraw();
}

void CanvasNode::setReference(CCImage* img) {
    if (m_ref) { m_ref->removeFromParent(); m_ref = nullptr; }
    if (!img) return;
    auto* tex = new CCTexture2D();
    if (!tex->initWithImage(img)) { tex->release(); return; }
    m_ref = CCSprite::createWithTexture(tex);
    tex->release();
    if (!m_ref) return;
    auto cs = m_ref->getContentSize();
    float sc = std::min(m_size.width / cs.width, m_size.height / cs.height);
    m_ref->setScale(sc);
    m_ref->setPosition({m_size.width * 0.5f, m_size.height * 0.5f});
    m_ref->setOpacity(80);
    this->addChild(m_ref, 1);
}

void CanvasNode::setReferenceOpacity(int percent) {
    if (!m_ref) return;
    m_ref->setVisible(percent > 0);
    m_ref->setOpacity(static_cast<GLubyte>(std::clamp(percent, 0, 100) * 255 / 100));
}

void CanvasNode::importGrid(std::vector<int> const& keys, int cols, int rows) {
    if (cols <= 0 || rows <= 0 || keys.size() < static_cast<size_t>(cols) * rows) return;
    pushUndo();
    std::fill(m_grid.begin(), m_grid.end(), -1);
    float scale = std::min(static_cast<float>(COLS) / cols, static_cast<float>(ROWS) / rows);
    float offX = (COLS - cols * scale) * 0.5f;
    float offY = (ROWS - rows * scale) * 0.5f;
    for (int y = 0; y < ROWS; ++y) {
        for (int x = 0; x < COLS; ++x) {
            int sx = static_cast<int>(std::floor((x + 0.5f - offX) / scale));
            int sy = static_cast<int>(std::floor((y + 0.5f - offY) / scale));
            if (sx < 0 || sy < 0 || sx >= cols || sy >= rows) continue;
            m_grid[static_cast<size_t>(y) * COLS + x] = keys[static_cast<size_t>(sy) * cols + sx];
        }
    }
    this->redraw();
}

bool CanvasNode::cropped(std::vector<int>& out, int& cols, int& rows) const {
    int minX = COLS, minY = ROWS, maxX = -1, maxY = -1;
    for (int y = 0; y < ROWS; ++y)
        for (int x = 0; x < COLS; ++x)
            if (m_grid[static_cast<size_t>(y) * COLS + x] >= 0) {
                minX = std::min(minX, x); maxX = std::max(maxX, x);
                minY = std::min(minY, y); maxY = std::max(maxY, y);
            }
    if (maxX < 0) return false;
    cols = maxX - minX + 1;
    rows = maxY - minY + 1;
    out.assign(static_cast<size_t>(cols) * rows, -1);
    for (int y = 0; y < rows; ++y)
        for (int x = 0; x < cols; ++x)
            out[static_cast<size_t>(y) * cols + x] = m_grid[static_cast<size_t>(y + minY) * COLS + x + minX];
    return true;
}

// ============================================================================
// DrawPopup
// ============================================================================

DrawPopup* DrawPopup::create(EditorUI* editorUI) {
    auto* ret = new DrawPopup();
    if (ret && ret->init(editorUI)) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool DrawPopup::init(EditorUI* editorUI) {
    if (!Popup::init(440.f, 290.f, "square02_001.png")) return false;
    glass::styleBg(m_bgSprite);
    m_editorUI = editorUI;

    m_canvas = CanvasNode::create({280.f, 210.f});
    m_canvas->setPosition({14.f, 36.f});
    m_mainLayer->addChild(m_canvas, 5);

    m_statusLabel = CCLabelBMFont::create("Draw, then press Build.", "chatFont.fnt");
    m_statusLabel->setScale(0.7f);
    m_statusLabel->setColor({150, 205, 255});
    m_statusLabel->setAnchorPoint({0.f, 0.5f});
    m_statusLabel->setPosition({16.f, 266.f});
    m_mainLayer->addChild(m_statusLabel);

    auto* menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    menu->setContentSize(m_size);
    m_mainLayer->addChild(menu, 10);

    float rx = 367.f;
    auto addBtn = [&](char const* text, float y, SEL_MenuHandler cb, int tag = 0, float w = 104.f, float x = 367.f, char const* bg = "GJ_button_04.png") {
        auto* spr = glass::GlassButton::create(text, w, true, "bigFont.fnt", bg, 24.f, 0.4f);
        auto* b = CCMenuItemSpriteExtra::create(spr, this, cb);
        b->setTag(tag);
        b->setPosition({x, y});
        menu->addChild(b);
        return spr;
    };

    // tools: 2x2 grid (Brush, Line / Eraser, Curve); tag = DrawTool value
    char const* toolNames[4] = {"Brush", "Line", "Eraser", "Curve"};
    float toolX[4] = {336.f, 404.f, 336.f, 404.f};
    float toolY[4] = {262.f, 262.f, 235.f, 235.f};
    for (int i = 0; i < 4; ++i) {
        m_toolSprites[i] = addBtn(toolNames[i], toolY[i], menu_selector(DrawPopup::onTool), i, 64.f, toolX[i]);
    }
    m_toolSprites[0]->updateBGImage("GJ_button_01.png");

    auto* colorLbl = CCLabelBMFont::create("Color", "bigFont.fnt");
    colorLbl->setScale(0.36f);
    colorLbl->setPosition({335.f, 206.f});
    m_mainLayer->addChild(colorLbl);

    auto* sw = CCSprite::createWithSpriteFrameName("GJ_colorBtn_001.png");
    if (!sw) sw = CCSprite::create("GJ_square01.png");
    m_swatch = sw;
    if (m_swatch) {
        m_swatch->setScale(0.7f);
        auto* swBtn = CCMenuItemSpriteExtra::create(m_swatch, this, menu_selector(DrawPopup::onColor));
        swBtn->setPosition({384.f, 206.f});
        menu->addChild(swBtn);
    }
    this->refreshColorSwatch();

    // quick palette: one tap sets the brush colour
    static constexpr ccColor3B kPalette[7] = {
        {255, 80, 160}, {255, 220, 60}, {220, 60, 255}, {80, 220, 90},
        {20, 20, 20}, {255, 255, 255}, {60, 200, 255}};
    for (int i = 0; i < 7; ++i) {
        auto* chip = CCLayerColor::create({kPalette[i].r, kPalette[i].g, kPalette[i].b, 255}, 14.f, 14.f);
        auto* chipBtn = CCMenuItemSpriteExtra::create(chip, this, menu_selector(DrawPopup::onPalette));
        chipBtn->setTag(i);
        chipBtn->setPosition({326.f + i * 16.f, 180.f});
        menu->addChild(chipBtn);
    }

    auto* thick = addBtn(fmt::format("Size: {}", m_thick).c_str(), 154.f, menu_selector(DrawPopup::onThickness));
    m_thickLabel = thick->m_label;

    addBtn("<", 128.f, menu_selector(DrawPopup::onUndo), 0, 30.f, 332.f);
    addBtn(">", 128.f, menu_selector(DrawPopup::onRedo), 0, 30.f, 367.f);
    addBtn("Clr", 128.f, menu_selector(DrawPopup::onClear), 0, 34.f, 402.f);

    auto* ref = addBtn("Ref Img", 101.f, menu_selector(DrawPopup::onRef));
    m_refLabel = ref->m_label;
    addBtn("Import AI", 74.f, menu_selector(DrawPopup::onAI), 0, 104.f, 367.f, "GJ_button_02.png");

    auto* buildSpr = glass::GlassButton::create("Build", "goldFont.fnt", "GJ_button_01.png", 0.8f);
    auto* buildBtn = CCMenuItemSpriteExtra::create(buildSpr, this, menu_selector(DrawPopup::onBuild));
    buildBtn->setPosition({rx, 36.f});
    menu->addChild(buildBtn);

    return true;
}

void DrawPopup::onClose(CCObject* sender) {
    m_picker.cancel();
    Popup::onClose(sender);
}

void DrawPopup::setStatus(std::string const& text) {
    if (m_statusLabel) m_statusLabel->setString(text.c_str());
}

void DrawPopup::refreshColorSwatch() {
    if (m_swatch) m_swatch->setColor(m_color);
    if (m_canvas) m_canvas->setColor(m_color);
}

void DrawPopup::onTool(CCObject* sender) {
    int i = static_cast<CCNode*>(sender)->getTag();
    for (int k = 0; k < 4; ++k) m_toolSprites[k]->updateBGImage(k == i ? "GJ_button_01.png" : "GJ_button_04.png");
    m_canvas->setTool(static_cast<DrawTool>(i));
}

void DrawPopup::onPalette(CCObject* sender) {
    static constexpr ccColor3B kPalette[7] = {
        {255, 80, 160}, {255, 220, 60}, {220, 60, 255}, {80, 220, 90},
        {20, 20, 20}, {255, 255, 255}, {60, 200, 255}};
    int i = static_cast<CCNode*>(sender)->getTag();
    if (i < 0 || i >= 7) return;
    m_color = kPalette[i];
    this->refreshColorSwatch();
}

void DrawPopup::onColor(CCObject*) {
    auto* picker = ColorPickPopup::create(ccColor4B{m_color.r, m_color.g, m_color.b, 255});
    if (!picker) return;
    Ref<DrawPopup> self = this;
    picker->setCallback([self](ccColor4B const& c) {
        self->m_color = {c.r, c.g, c.b};
        self->refreshColorSwatch();
    });
    picker->show();
}

void DrawPopup::onThickness(CCObject*) {
    static constexpr int T[] = {1, 2, 3, 5, 8, 12};
    int next = T[0];
    for (size_t i = 0; i < std::size(T); ++i) if (T[i] == m_thick) { next = T[(i + 1) % std::size(T)]; break; }
    m_thick = next;
    m_canvas->setThickness(m_thick);
    if (m_thickLabel) m_thickLabel->setString(fmt::format("Size: {}", m_thick).c_str());
}

void DrawPopup::onUndo(CCObject*) { m_canvas->undo(); }
void DrawPopup::onRedo(CCObject*) { m_canvas->redo(); }
void DrawPopup::onClear(CCObject*) { m_canvas->clearAll(); }

void DrawPopup::onRef(CCObject*) {
    if (m_canvas->hasReference()) {
        // cycle opacity: 15 -> 30 -> 50 -> off(0, removed on next pick)
        static constexpr int O[] = {15, 30, 50, 0};
        int next = O[0];
        for (size_t i = 0; i < std::size(O); ++i) if (O[i] == m_refOpacity) { next = O[(i + 1) % std::size(O)]; break; }
        m_refOpacity = next;
        m_canvas->setReferenceOpacity(m_refOpacity);
        if (m_refLabel) m_refLabel->setString(m_refOpacity ? fmt::format("Ref {}%", m_refOpacity).c_str() : "Ref off");
        return;
    }
    m_picker.spawn(
        "autodeco-pick-ref",
        utils::file::pick(
            utils::file::PickMode::OpenFile,
            utils::file::FilePickOptions {
                .filters = { utils::file::FilePickOptions::Filter {
                    .description = "Images",
                    .files = { "*.png", "*.jpg", "*.jpeg" },
                }}
            }
        ),
        [this](utils::file::PickResult res) {
            if (!res.isOk()) { this->setStatus("Khong mo duoc file picker!"); return; }
            auto opt = std::move(res).unwrap();
            if (!opt.has_value()) return;
            auto bytes = utils::file::readBinary(opt.value());
            if (!bytes.isOk()) { this->setStatus("Khong doc duoc file anh!"); return; }
            m_refBytes = std::move(bytes).unwrap();

            auto* img = new CCImage();
            if (!img->initWithImageData(m_refBytes.data(), static_cast<int>(m_refBytes.size()))) {
                img->release();
                this->setStatus("Dinh dang anh khong ho tro.");
                return;
            }
            m_canvas->setReference(img);
            img->release();
            m_refOpacity = 30;
            m_canvas->setReferenceOpacity(30);
            if (m_refLabel) m_refLabel->setString("Ref 30%");
            this->setStatus("Reference loaded - trace over it. Tap Ref to change opacity.");
        }
    );
}

void DrawPopup::onAI(CCObject*) {
    Ref<DrawPopup> self = this;
    auto* pop = AIPromptPopup::create(m_refBytes, [self](std::vector<int> keys, int cols, int rows) {
        self->m_canvas->importGrid(keys, cols, rows);
        self->setStatus("AI art imported - edit it or press Build.");
    });
    if (pop) pop->show();
}

void DrawPopup::onBuild(CCObject*) {
    std::vector<int> keys;
    int cols = 0, rows = 0;
    if (!m_canvas->cropped(keys, cols, rows)) {
        this->setStatus("Canvas trong! Ve gi do truoc.");
        return;
    }
    auto art = buildFromKeys(keys, cols, rows, cols * 3.5f, 1011, 0.f, 0.f);
    if (!art.ok) { this->setStatus(art.error); return; }
    if (art.objectCount > static_cast<size_t>(maxObjectLimit())) {
        this->setStatus(fmt::format("Qua Limit ({} object). Tang Limit o tab Art.", art.objectCount));
        return;
    }

    size_t n = placeObjectsAtView(m_editorUI, art.objectString);
    if (n == 0) { this->setStatus("Loi khi them object vao editor!"); return; }

    addHistory({fmt::format("Drawing {}x{}", cols, rows), n, art.objectString});
    Notification::create(fmt::format("Da tao {} object (Undo duoc)", n), NotificationIcon::Success)->show();
    this->onClose(nullptr);
}

// ============================================================================
// AIPromptPopup
// ============================================================================

AIPromptPopup* AIPromptPopup::create(std::vector<uint8_t> refBytes, Done done) {
    auto* ret = new AIPromptPopup();
    if (ret && ret->init(std::move(refBytes), std::move(done))) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool AIPromptPopup::init(std::vector<uint8_t> refBytes, Done done) {
    if (!Popup::init(340.f, 170.f, "square02_001.png")) return false;
    glass::styleBg(m_bgSprite);
    m_ref = std::move(refBytes);
    m_done = std::move(done);
    this->setTitle("Import AI", "bigFont.fnt", 0.7f);

    auto* inputBg = glass::rounded(300.f, 36.f, {120, 130, 160}, 70);
    inputBg->setPosition({m_size.width * 0.5f, m_size.height - 62.f});
    m_mainLayer->addChild(inputBg);

    m_input = TextInput::create(290.f, "Object? e.g. gold coin, pixel tree...", "chatFont.fnt");
    m_input->setPosition({m_size.width * 0.5f, m_size.height - 62.f});
    m_mainLayer->addChild(m_input);

    m_status = CCLabelBMFont::create(m_ref.empty() ? "No reference image (optional: use Ref Img first)." : "Reference image will be sent to the AI.", "chatFont.fnt");
    m_status->setScale(0.7f);
    m_status->setColor({150, 205, 255});
    m_status->setPosition({m_size.width * 0.5f, 74.f});
    auto* statusBg = glass::rounded(300.f, 26.f, {120, 130, 160}, 50);
    statusBg->setPosition({m_size.width * 0.5f, 74.f});
    m_mainLayer->addChild(statusBg);
    m_mainLayer->addChild(m_status);

    auto* menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    m_mainLayer->addChild(menu);
    auto* spr = glass::GlassButton::create("Generate", "goldFont.fnt", "GJ_button_01.png", 0.8f);
    auto* btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(AIPromptPopup::onGenerate));
    btn->setPosition({m_size.width * 0.5f, 32.f});
    menu->addChild(btn);
    return true;
}

void AIPromptPopup::onClose(CCObject* sender) {
    m_ai.cancel();
    Popup::onClose(sender);
}

void AIPromptPopup::onGenerate(CCObject*) {
    if (m_busy) return;
    auto cfg = AIConfig::loadFromSettings();
    if (cfg.apiKey.empty()) {
        m_status->setString("Missing API key! Design tab > API Config.");
        m_status->setColor({255, 135, 125});
        return;
    }
    m_busy = true;
    m_status->setString(fmt::format("Asking {} ({})...", cfg.provider, cfg.model).c_str());
    m_status->setColor({255, 230, 130});

    Ref<AIPromptPopup> self = this;
    m_ai.requestObjectGrid(cfg, m_input->getString(), m_ref, 64, 48,
        [self](std::vector<int> keys, int cols, int rows, std::string err) {
            self->m_busy = false;
            if (!err.empty() || keys.empty()) {
                self->m_status->setString(err.c_str());
                self->m_status->setColor({255, 135, 125});
                return;
            }
            if (self->m_done) self->m_done(std::move(keys), cols, rows);
            self->onClose(nullptr);
        }
    );
}

} // namespace autodeco
