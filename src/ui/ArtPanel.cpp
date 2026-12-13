#include "ArtPanel.hpp"
#include <algorithm>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>
#include "../deco/Placement.hpp"
#include "DrawPopup.hpp"
#include <Geode/ui/Notification.hpp>
#include <Geode/ui/Popup.hpp>
#include <fmt/format.h>

#include "Glass.hpp"

using namespace geode::prelude;

namespace autodeco {

namespace {
constexpr int WIDTHS[] = {64, 128, 192, 256, 384, 512};
constexpr int SIZES[] = {300, 600, 1200, 2400};
constexpr int STEPS[] = {32, 16, 8, 4, 2};

char const* sizeName(int w) {
    switch (w) {
        case 300: return "Small";
        case 600: return "Medium";
        case 1200: return "Large";
        default: return "Huge";
    }
}
char const* detailName(int step) {
    switch (step) {
        case 32: return "Low";
        case 16: return "Medium";
        case 8:  return "High";
        case 4:  return "Max";
        default: return "Exact";
    }
}
template <size_t N>
int nextOf(int const (&arr)[N], int cur) {
    for (size_t i = 0; i < N; ++i) if (arr[i] == cur) return arr[(i + 1) % N];
    return arr[0];
}
} // namespace

// ============================================================================
// ArtPanel
// ============================================================================

ArtPanel* ArtPanel::create(EditorUI* editorUI) {
    auto* ret = new ArtPanel();
    if (ret && ret->init(editorUI)) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool ArtPanel::init(EditorUI* editorUI) {
    if (!CCNode::init()) return false;
    this->setContentSize(m_size);
    m_editorUI = editorUI;

    auto* menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    menu->setContentSize(m_size);
    this->addChild(menu);

    float cx = m_size.width * 0.5f;

    auto* info = CCLabelBMFont::create("Paste any PNG/JPG into the level as flat colored squares.", "chatFont.fnt");
    info->setScale(0.7f);
    info->setColor({242, 245, 255});
    info->setPosition({cx, m_size.height - 62.f});
    this->addChild(info);

    auto* chooseSpr = glass::GlassButton::create("Import Image", 150, true, "bigFont.fnt", "GJ_button_02.png", 30.f, 0.5f);
    auto* chooseBtn = CCMenuItemSpriteExtra::create(chooseSpr, this, menu_selector(ArtPanel::onChoose));
    chooseBtn->setPosition({cx - 100.f, m_size.height - 105.f});
    menu->addChild(chooseBtn);

    auto makeCycle = [&](std::string const& text, float x, SEL_MenuHandler cb, CCLabelBMFont*& labelOut) {
        auto* spr = glass::GlassButton::create(text.c_str(), 110, true, "bigFont.fnt", "GJ_button_04.png", 26.f, 0.4f);
        auto* btn = CCMenuItemSpriteExtra::create(spr, this, cb);
        btn->setPosition({x, m_size.height - 155.f});
        menu->addChild(btn);
        labelOut = spr->m_label;
    };
    makeCycle(fmt::format("Res: {}", m_opt.cols), cx - 120.f, menu_selector(ArtPanel::onCycleWidth), m_widthLabel);
    makeCycle(fmt::format("Detail: {}", detailName(m_opt.step)), cx, menu_selector(ArtPanel::onCycleDetail), m_detailLabel);
    makeCycle(fmt::format("Size: {}", sizeName(static_cast<int>(m_opt.artWidth))), cx + 120.f, menu_selector(ArtPanel::onCycleSize), m_sizeLabel);

    m_statusLabel = CCLabelBMFont::create("Pick an image, then press Paste.", "chatFont.fnt");
    m_statusLabel->setScale(0.75f);
    m_statusLabel->setColor({150, 205, 255});
    m_statusLabel->setPosition({cx, 72.f});
    this->addChild(m_statusLabel);

    auto* drawSpr = glass::GlassButton::create("Draw / AI", 100, true, "bigFont.fnt", "GJ_button_02.png", 30.f, 0.5f);
    auto* drawBtn = CCMenuItemSpriteExtra::create(drawSpr, this, menu_selector(ArtPanel::onDraw));
    drawBtn->setPosition({cx + 100.f, m_size.height - 105.f});
    menu->addChild(drawBtn);

    auto* limSpr = glass::GlassButton::create(maxObjectLimitText().c_str(), 100, true, "bigFont.fnt", "GJ_button_04.png", 26.f, 0.4f);
    auto* limBtn = CCMenuItemSpriteExtra::create(limSpr, this, menu_selector(ArtPanel::onLimit));
    limBtn->setPosition({cx + 120.f, 30.f});
    menu->addChild(limBtn);
    m_limitLabel = limSpr->m_label;

    auto* histSpr = glass::GlassButton::create("History", 70, true, "bigFont.fnt", "GJ_button_05.png", 26.f, 0.4f);
    auto* histBtn = CCMenuItemSpriteExtra::create(histSpr, this, menu_selector(ArtPanel::onHistory));
    histBtn->setPosition({60.f, 30.f});
    menu->addChild(histBtn);

    auto* pasteSpr = glass::GlassButton::create("Paste!", "goldFont.fnt", "GJ_button_01.png", 0.9f);
    auto* pasteBtn = CCMenuItemSpriteExtra::create(pasteSpr, this, menu_selector(ArtPanel::onPaste));
    pasteBtn->setPosition({cx, 30.f});
    menu->addChild(pasteBtn);

    return true;
}

void ArtPanel::setStatus(std::string const& text, ccColor3B color) {
    if (m_statusLabel) {
        m_statusLabel->setString(text.c_str());
        m_statusLabel->setColor(color);
    }
}

void ArtPanel::onChoose(CCObject*) {
    m_picker.spawn(
        "autodeco-pick-image",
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
            if (!res.isOk()) {
                this->setStatus("Khong mo duoc file picker!", {255, 135, 125});
                return;
            }
            auto opt = std::move(res).unwrap();
            if (!opt.has_value()) return;

            auto bytes = utils::file::readBinary(opt.value());
            if (!bytes.isOk()) {
                this->setStatus("Khong doc duoc file anh!", {255, 135, 125});
                return;
            }
            m_bytes = std::move(bytes).unwrap();
            this->setStatus(fmt::format("Da chon anh ({} KB). Bam Paste!", m_bytes.size() / 1024), {140, 255, 170});
        }
    );
}

void ArtPanel::onCycleWidth(CCObject*) {
    m_opt.cols = nextOf(WIDTHS, m_opt.cols);
    if (m_widthLabel) m_widthLabel->setString(fmt::format("Res: {}", m_opt.cols).c_str());
}

void ArtPanel::onCycleDetail(CCObject*) {
    m_opt.step = nextOf(STEPS, m_opt.step);
    if (m_detailLabel) m_detailLabel->setString(fmt::format("Detail: {}", detailName(m_opt.step)).c_str());
}

void ArtPanel::onCycleSize(CCObject*) {
    m_opt.artWidth = static_cast<float>(nextOf(SIZES, static_cast<int>(m_opt.artWidth)));
    if (m_sizeLabel) m_sizeLabel->setString(fmt::format("Size: {}", sizeName(static_cast<int>(m_opt.artWidth))).c_str());
}

void ArtPanel::onDraw(CCObject*) {
    if (auto* pop = DrawPopup::create(m_editorUI)) pop->show();
}

void ArtPanel::onLimit(CCObject*) {
    cycleMaxObjectLimit();
    if (m_limitLabel) m_limitLabel->setString(maxObjectLimitText().c_str());
}

void ArtPanel::onHistory(CCObject*) {
    if (auto* pop = HistoryPopup::create(m_editorUI)) pop->show();
}

void ArtPanel::onPaste(CCObject*) {
    if (m_bytes.empty()) {
        this->setStatus("Chua chon anh! Bam Import Image.", {255, 190, 90});
        return;
    }

    auto* img = new CCImage();
    if (!img->initWithImageData(m_bytes.data(), static_cast<int>(m_bytes.size()))) {
        img->release();
        this->setStatus("Dinh dang anh khong ho tro (dung PNG/JPG).", {255, 135, 125});
        return;
    }
    int srcW = img->getWidth(), srcH = img->getHeight();
    auto art = buildPixelArt(img, m_opt, 0.f, 0.f); // generated around the origin
    img->release();

    if (!art.ok) {
        this->setStatus(art.error, {255, 135, 125});
        return;
    }
    if (art.objectCount > static_cast<size_t>(maxObjectLimit())) {
        this->setStatus(fmt::format("Qua Limit ({} object). Bam Limit de tang.", art.objectCount), {255, 135, 125});
        return;
    }

    size_t n = placeObjectsAtView(m_editorUI, art.objectString);
    if (n == 0) {
        this->setStatus("Loi khi them object vao editor!", {255, 135, 125});
        return;
    }

    addHistory({fmt::format("Image {}x{} (res {})", srcW, srcH, m_opt.cols), n, art.objectString});
    Notification::create(fmt::format("Da tao {} object tu anh (Undo duoc)", n), NotificationIcon::Success)->show();
    this->setStatus(fmt::format("Done! {} objects. Undo to remove.", n), {140, 255, 170});
}

// Small top-down preview of a saved build: one dot per object (sampled), fitted into w x h.
CCNode* makeThumb(std::string const& data, float w, float h) {
    auto* dn = CCDrawNode::create();
    size_t total = static_cast<size_t>(std::count(data.begin(), data.end(), ';')) + 1;
    size_t stride = std::max<size_t>(1, total / 1500);
    std::vector<CCPoint> pts;
    float minX = 1e9f, maxX = -1e9f, minY = 1e9f, maxY = -1e9f;
    size_t obj = 0, pos = 0;
    while (pos < data.size()) {
        size_t end = data.find(';', pos);
        if (end == std::string::npos) end = data.size();
        if (end > pos && obj % stride == 0) {
            std::stringstream ss(data.substr(pos, end - pos));
            std::string key, val;
            float x = 0.f, y = 0.f;
            bool hx = false, hy = false;
            while (std::getline(ss, key, ',') && std::getline(ss, val, ',')) {
                if (key == "2") { x = std::strtof(val.c_str(), nullptr); hx = true; }
                else if (key == "3") { y = std::strtof(val.c_str(), nullptr); hy = true; }
            }
            if (hx && hy) {
                pts.push_back({x, y});
                minX = std::min(minX, x); maxX = std::max(maxX, x);
                minY = std::min(minY, y); maxY = std::max(maxY, y);
            }
        }
        ++obj;
        pos = end + 1;
    }
    if (pts.empty()) return dn;
    float spanX = std::max(1.f, maxX - minX), spanY = std::max(1.f, maxY - minY);
    float scale = std::min(w / spanX, h / spanY);
    float ox = (w - spanX * scale) * 0.5f, oy = (h - spanY * scale) * 0.5f;
    for (auto const& p : pts) {
        dn->drawDot({ox + (p.x - minX) * scale, oy + (p.y - minY) * scale}, 1.2f, ccColor4F{0.55f, 0.85f, 1.f, 0.9f});
    }
    return dn;
}

// ============================================================================
// HistoryPopup
// ============================================================================

HistoryPopup* HistoryPopup::create(EditorUI* editorUI) {
    auto* ret = new HistoryPopup();
    if (ret && ret->init(editorUI)) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool HistoryPopup::init(EditorUI* editorUI) {
    if (!Popup::init(380.f, 330.f, "square02_001.png")) return false;
    glass::styleBg(m_bgSprite);
    m_editorUI = editorUI;
    this->setTitle("History", "bigFont.fnt", 0.7f);
    this->rebuild();
    return true;
}

void HistoryPopup::rebuild() {
    if (m_list) m_list->removeFromParent();
    m_list = CCNode::create();
    m_list->setContentSize(m_size);
    m_mainLayer->addChild(m_list);

    auto* menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    menu->setContentSize(m_size);
    m_list->addChild(menu);

    auto entries = loadHistory();
    if (entries.empty()) {
        auto* lbl = CCLabelBMFont::create("No history yet. Paste an image first.", "chatFont.fnt");
        lbl->setPosition({m_size.width * 0.5f, m_size.height * 0.5f});
        m_list->addChild(lbl);
        return;
    }

    // six rows fit the popup; the store keeps the newest eight
    size_t rows = std::min<size_t>(entries.size(), 6);
    for (size_t i = 0; i < rows; ++i) {
        float y = m_size.height - 66.f - static_cast<float>(i) * 44.f;

        auto* thumb = makeThumb(entries[i].data, 36.f, 36.f);
        thumb->setPosition({22.f, y - 18.f});
        m_list->addChild(thumb);

        auto* lbl = CCLabelBMFont::create(fmt::format("{} - {} obj", entries[i].label, entries[i].count).c_str(), "chatFont.fnt");
        lbl->setScale(0.7f);
        lbl->setAnchorPoint({0.f, 0.5f});
        lbl->setPosition({72.f, y});
        m_list->addChild(lbl);

        auto* pSpr = glass::GlassButton::create("Paste", 46, true, "bigFont.fnt", "GJ_button_01.png", 20.f, 0.4f);
        auto* pBtn = CCMenuItemSpriteExtra::create(pSpr, this, menu_selector(HistoryPopup::onPaste));
        pBtn->setTag(static_cast<int>(i));
        pBtn->setPosition({m_size.width - 70.f, y});
        menu->addChild(pBtn);

        auto* dSpr = glass::GlassButton::create("X", 22, true, "bigFont.fnt", "GJ_button_06.png", 20.f, 0.4f);
        auto* dBtn = CCMenuItemSpriteExtra::create(dSpr, this, menu_selector(HistoryPopup::onDelete));
        dBtn->setTag(static_cast<int>(i));
        dBtn->setPosition({m_size.width - 28.f, y});
        menu->addChild(dBtn);
    }
}

void HistoryPopup::onPaste(CCObject* sender) {
    auto entries = loadHistory();
    size_t idx = static_cast<size_t>(static_cast<CCNode*>(sender)->getTag());
    if (idx >= entries.size()) return;
    size_t n = placeObjectsAtView(m_editorUI, entries[idx].data);
    Notification::create(
        n ? fmt::format("Da dan lai {} object (Undo duoc)", n) : std::string("Loi khi dan lai!"),
        n ? NotificationIcon::Success : NotificationIcon::Error
    )->show();
    if (n) this->onClose(nullptr);
}

void HistoryPopup::onDelete(CCObject* sender) {
    removeHistory(static_cast<size_t>(static_cast<CCNode*>(sender)->getTag()));
    this->rebuild();
}

} // namespace autodeco
