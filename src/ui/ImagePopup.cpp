#include "ImagePopup.hpp"
#include "../deco/AutoDecoEngine.hpp"
#include <Geode/ui/Notification.hpp>
#include <fmt/format.h>

using namespace geode::prelude;

namespace autodeco {

namespace {
constexpr int WIDTHS[] = {64, 128, 192, 256, 384, 512};
constexpr int SIZES[] = {300, 600, 1200, 2400};

char const* sizeName(int w) {
    switch (w) {
        case 300: return "Small";
        case 600: return "Medium";
        case 1200: return "Large";
        default: return "Huge";
    }
}
// Quantization step per channel: smaller = closer to the original colors (more objects)
constexpr int STEPS[] = {32, 16, 8, 4, 2};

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
    for (size_t i = 0; i < N; ++i) {
        if (arr[i] == cur) return arr[(i + 1) % N];
    }
    return arr[0];
}
} // namespace

ImagePopup* ImagePopup::create(EditorUI* editorUI) {
    auto* ret = new ImagePopup();
    if (ret && ret->init(editorUI)) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool ImagePopup::init(EditorUI* editorUI) {
    if (!Popup::init(360.f, 230.f, "GJ_square02.png")) return false;
    m_editorUI = editorUI;
    this->setTitle("Paste Image");

    auto* menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    menu->setContentSize(m_size);
    m_mainLayer->addChild(menu);

    float cx = m_size.width * 0.5f;

    auto* chooseSpr = ButtonSprite::create("Choose Image", 150, true, "bigFont.fnt", "GJ_button_02.png", 30.f, 0.5f);
    auto* chooseBtn = CCMenuItemSpriteExtra::create(chooseSpr, this, menu_selector(ImagePopup::onChoose));
    chooseBtn->setPosition({cx, m_size.height - 62.f});
    menu->addChild(chooseBtn);

    auto makeCycle = [&](std::string const& text, float x, SEL_MenuHandler cb, CCLabelBMFont*& labelOut) {
        auto* spr = ButtonSprite::create(text.c_str(), 96, true, "bigFont.fnt", "GJ_button_04.png", 26.f, 0.38f);
        auto* btn = CCMenuItemSpriteExtra::create(spr, this, cb);
        btn->setPosition({x, m_size.height - 112.f});
        menu->addChild(btn);
        labelOut = spr->m_label;
    };
    makeCycle(fmt::format("Res: {}", m_opt.cols), cx - 104.f, menu_selector(ImagePopup::onCycleWidth), m_widthLabel);
    makeCycle(fmt::format("Detail: {}", detailName(m_opt.step)), cx, menu_selector(ImagePopup::onCycleDetail), m_detailLabel);
    makeCycle(fmt::format("Size: {}", sizeName(static_cast<int>(m_opt.artWidth))), cx + 104.f, menu_selector(ImagePopup::onCycleSize), m_sizeLabel);

    m_statusLabel = CCLabelBMFont::create("Pick a PNG/JPG, then press Paste.", "chatFont.fnt");
    m_statusLabel->setScale(0.75f);
    m_statusLabel->setColor({180, 235, 255});
    m_statusLabel->setPosition({cx, 72.f});
    m_mainLayer->addChild(m_statusLabel);

    auto* buildSpr = ButtonSprite::create("Paste!", "goldFont.fnt", "GJ_button_01.png", 0.85f);
    auto* buildBtn = CCMenuItemSpriteExtra::create(buildSpr, this, menu_selector(ImagePopup::onBuild));
    buildBtn->setPosition({cx, 34.f});
    menu->addChild(buildBtn);

    return true;
}

void ImagePopup::onClose(CCObject* sender) {
    m_picker.cancel();
    Popup::onClose(sender);
}

void ImagePopup::setStatus(std::string const& text, ccColor3B color) {
    if (m_statusLabel) {
        m_statusLabel->setString(text.c_str());
        m_statusLabel->setColor(color);
    }
}

void ImagePopup::onChoose(CCObject*) {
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
                this->setStatus("Khong mo duoc file picker!", {255, 130, 110});
                return;
            }
            auto opt = std::move(res).unwrap();
            if (!opt.has_value()) return; // cancelled

            auto bytes = utils::file::readBinary(opt.value());
            if (!bytes.isOk()) {
                this->setStatus("Khong doc duoc file anh!", {255, 130, 110});
                return;
            }
            m_bytes = std::move(bytes).unwrap();
            this->setStatus(fmt::format("Da chon anh ({} KB). Bam Paste!", m_bytes.size() / 1024), {160, 255, 180});
        }
    );
}

void ImagePopup::onCycleWidth(CCObject*) {
    m_opt.cols = nextOf(WIDTHS, m_opt.cols);
    if (m_widthLabel) m_widthLabel->setString(fmt::format("Res: {}", m_opt.cols).c_str());
}

void ImagePopup::onCycleSize(CCObject*) {
    m_opt.artWidth = static_cast<float>(nextOf(SIZES, static_cast<int>(m_opt.artWidth)));
    if (m_sizeLabel) m_sizeLabel->setString(fmt::format("Size: {}", sizeName(static_cast<int>(m_opt.artWidth))).c_str());
}

void ImagePopup::onCycleDetail(CCObject*) {
    m_opt.step = nextOf(STEPS, m_opt.step);
    if (m_detailLabel) m_detailLabel->setString(fmt::format("Detail: {}", detailName(m_opt.step)).c_str());
}

void ImagePopup::onBuild(CCObject*) {
    if (m_bytes.empty()) {
        this->setStatus("Chua chon anh! Bam Choose Image.", {255, 175, 90});
        return;
    }
    auto* lel = m_editorUI ? m_editorUI->m_editorLayer : LevelEditorLayer::get();
    if (!lel || !lel->m_objectLayer) {
        this->setStatus("Editor layer not found!", {255, 110, 110});
        return;
    }

    auto* img = new CCImage();
    if (!img->initWithImageData(m_bytes.data(), static_cast<int>(m_bytes.size()))) {
        img->release();
        this->setStatus("Dinh dang anh khong ho tro (dung PNG/JPG).", {255, 110, 110});
        return;
    }

    // Place the art at the center of the current editor view
    auto win = CCDirector::get()->getWinSize();
    auto center = lel->m_objectLayer->convertToNodeSpace({win.width * 0.5f, win.height * 0.5f});

    auto art = buildPixelArt(img, m_opt, center.x, center.y);
    img->release();

    if (!art.ok) {
        this->setStatus(art.error, {255, 130, 110});
        return;
    }


    auto* created = lel->createObjectsFromString(art.objectString, true, true);
    if (!created || created->count() == 0) {
        this->setStatus("Loi khi them object vao editor!", {255, 110, 110});
        return;
    }
    if (auto* undoObj = UndoObject::createWithArray(created, UndoCommand::Paste)) {
        lel->addToUndoList(undoObj, false);
    }
    lel->updateObjectColors(created);
    if (m_editorUI) {
        m_editorUI->deselectAll();
        // Selecting tens of thousands of objects would freeze the editor
        if (created->count() <= 3000) {
            m_editorUI->selectObjects(created, true);
        }
        m_editorUI->updateButtons();
    }

    Notification::create(fmt::format("Da tao {} object tu anh (Undo duoc)", created->count()), NotificationIcon::Success)->show();
    this->onClose(nullptr);
}

} // namespace autodeco
