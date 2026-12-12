#include "DesignPanel.hpp"
#include "../deco/AutoDecoEngine.hpp"
#include "../deco/LayoutAnalyzer.hpp"
#include <Geode/ui/ColorPickPopup.hpp>
#include <Geode/ui/Notification.hpp>
#include <fmt/format.h>

#include "Glass.hpp"

using namespace geode::prelude;

namespace autodeco {

namespace {
CCSprite* makeColorSwatch(cocos2d::ccColor3B color) {
    auto* spr = CCSprite::createWithSpriteFrameName("GJ_colorBtn_001.png");
    if (!spr) {
        spr = CCSprite::create("GJ_square01.png");
    }
    if (spr) {
        spr->setColor(color);
        spr->setScale(0.45f);
    }
    return spr;
}

// Swatch slots: 0=primary, 1=outline, 2=glow, 3=accent
ColorChannelDef& swatchSlot(StylePalette& p, int idx) {
    switch (idx) {
        case 0: return p.primaryBlock;
        case 1: return p.outline;
        case 2: return p.glow;
        default: return p.accent;
    }
}

CCMenuItemToggler* createCheckboxRow(
    CCNode* parent,
    CCMenu* menu,
    CCPoint pos,
    char const* labelText,
    bool initialState,
    CCObject* target,
    SEL_MenuHandler callback
) {
    auto* toggler = CCMenuItemToggler::create(glass::toggleSprite(false), glass::toggleSprite(true), target, callback);
    toggler->setPosition(pos);
    toggler->toggle(initialState);
    menu->addChild(toggler);

    auto* lbl = CCLabelBMFont::create(labelText, "chatFont.fnt");
    lbl->setScale(0.95f);
    lbl->setColor({225, 230, 245});
    lbl->setAnchorPoint({0.f, 0.5f});
    lbl->setPosition({pos.x + 28.f, pos.y + 1.f});
    parent->addChild(lbl);
    return toggler;
}
} // namespace

// ============================================================================
// APIConfigPopup
// ============================================================================

APIConfigPopup* APIConfigPopup::create() {
    auto* ret = new APIConfigPopup();
    if (ret && ret->init()) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool APIConfigPopup::init() {
    if (!Popup::init(360.f, 235.f, "square02_001.png")) return false;
    glass::styleBg(m_bgSprite);
    this->setTitle("Cloud AI API Config", "bigFont.fnt", 0.7f);

    m_cfg = AIConfig::loadFromSettings();

    auto* menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    menu->setContentSize(m_size);
    m_mainLayer->addChild(menu);

    // Provider row
    auto* provTitle = CCLabelBMFont::create("Provider:", "bigFont.fnt");
    provTitle->setScale(0.38f);
    provTitle->setAnchorPoint({0.f, 0.5f});
    provTitle->setPosition({28.f, m_size.height - 56.f});
    m_mainLayer->addChild(provTitle);

    auto* provBg = glass::GlassButton::create(m_cfg.provider.c_str(), 95, true, "bigFont.fnt", "GJ_button_04.png", 26.f, 0.45f);
    auto* provBtn = CCMenuItemSpriteExtra::create(provBg, this, menu_selector(APIConfigPopup::onCycleProvider));
    provBtn->setPosition({170.f, m_size.height - 56.f});
    menu->addChild(provBtn);
    m_providerLabel = provBg->m_label;

    // API Key
    auto* keyTitle = CCLabelBMFont::create("API Key:", "bigFont.fnt");
    keyTitle->setScale(0.38f);
    keyTitle->setAnchorPoint({0.f, 0.5f});
    keyTitle->setPosition({28.f, m_size.height - 90.f});
    m_mainLayer->addChild(keyTitle);

    m_keyInput = TextInput::create(220.f, "Paste Gemini / OpenAI key...", "chatFont.fnt");
    m_keyInput->setPosition({222.f, m_size.height - 90.f});
    m_keyInput->setPasswordMode(true);
    m_keyInput->setString(m_cfg.apiKey);
    m_mainLayer->addChild(m_keyInput);

    // Model ID
    auto* modelTitle = CCLabelBMFont::create("Model:", "bigFont.fnt");
    modelTitle->setScale(0.38f);
    modelTitle->setAnchorPoint({0.f, 0.5f});
    modelTitle->setPosition({28.f, m_size.height - 124.f});
    m_mainLayer->addChild(modelTitle);

    m_modelInput = TextInput::create(220.f, "gemini-2.5-flash / gpt-4o-mini", "chatFont.fnt");
    m_modelInput->setPosition({222.f, m_size.height - 124.f});
    m_modelInput->setString(m_cfg.model);
    m_mainLayer->addChild(m_modelInput);

    // Custom Endpoint
    auto* epTitle = CCLabelBMFont::create("Endpoint:", "bigFont.fnt");
    epTitle->setScale(0.35f);
    epTitle->setAnchorPoint({0.f, 0.5f});
    epTitle->setPosition({28.f, m_size.height - 158.f});
    m_mainLayer->addChild(epTitle);

    m_endpointInput = TextInput::create(220.f, "Custom chat/completions URL", "chatFont.fnt");
    m_endpointInput->setPosition({222.f, m_size.height - 158.f});
    m_endpointInput->setString(m_cfg.customEndpoint);
    m_mainLayer->addChild(m_endpointInput);

    // Save button
    auto* saveSpr = glass::GlassButton::create("Save Config", "goldFont.fnt", "GJ_button_01.png", 0.8f);
    auto* saveBtn = CCMenuItemSpriteExtra::create(saveSpr, this, menu_selector(APIConfigPopup::onSave));
    saveBtn->setPosition({m_size.width * 0.5f, 30.f});
    menu->addChild(saveBtn);

    return true;
}

void APIConfigPopup::onCycleProvider(CCObject*) {
    if (m_cfg.provider == "Gemini") {
        m_cfg.provider = "OpenAI";
        if (m_modelInput->getString().find("gemini") != std::string::npos) {
            m_modelInput->setString("gpt-4o-mini");
        }
    } else if (m_cfg.provider == "OpenAI") {
        m_cfg.provider = "Custom";
    } else {
        m_cfg.provider = "Gemini";
        if (m_modelInput->getString().find("gpt") != std::string::npos) {
            m_modelInput->setString("gemini-2.5-flash");
        }
    }
    if (m_providerLabel) {
        m_providerLabel->setString(m_cfg.provider.c_str());
    }
}

void APIConfigPopup::onSave(CCObject*) {
    m_cfg.apiKey = m_keyInput->getString();
    m_cfg.model = m_modelInput->getString();
    m_cfg.customEndpoint = m_endpointInput->getString();
    m_cfg.saveToSettings();

    Notification::create("API config saved!", NotificationIcon::Success)->show();
    this->onClose(nullptr);
}

// ============================================================================
// DesignPanel
// ============================================================================

DesignPanel* DesignPanel::create(EditorUI* editorUI, std::function<void()> close) {
    auto* ret = new DesignPanel();
    if (ret && ret->init(editorUI, std::move(close))) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool DesignPanel::init(EditorUI* editorUI, std::function<void()> close) {
    if (!CCNode::init()) return false;
    this->setContentSize(m_size);
    m_close = std::move(close);
    m_editorUI = editorUI;

    auto* mod = Mod::get();
    m_options.style = StylePresets::fromKey(mod->getSettingValue<std::string>("default-style"));
    m_options.density = StylePresets::densityFromKey(mod->getSettingValue<std::string>("default-density"));
    m_options.addTriggers = mod->getSettingValue<bool>("use-triggers");

    // Default to Selected Only when user has objects selected; otherwise Full Level
    bool hasSelection = m_editorUI && m_editorUI->getSelectedObjects() && m_editorUI->getSelectedObjects()->count() > 0;
    m_options.selectedOnly = hasSelection;

    auto* menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    menu->setContentSize(m_size);
    this->addChild(menu);

    // ---- Style Selector Card ----
    auto* cardBg = glass::rounded(396.f, 64.f, {255, 255, 255}, 22);
    cardBg->setPosition({m_size.width * 0.5f, m_size.height - 72.f});
    this->addChild(cardBg);

    auto* prevArrow = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
    prevArrow->setScale(0.75f);
    auto* prevBtn = CCMenuItemSpriteExtra::create(prevArrow, this, menu_selector(DesignPanel::onPrevStyle));
    prevBtn->setPosition({42.f, m_size.height - 72.f});
    menu->addChild(prevBtn);

    auto* nextArrow = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
    nextArrow->setScale(0.75f);
    nextArrow->setFlipX(true);
    auto* nextBtn = CCMenuItemSpriteExtra::create(nextArrow, this, menu_selector(DesignPanel::onNextStyle));
    nextBtn->setPosition({m_size.width - 42.f, m_size.height - 72.f});
    menu->addChild(nextBtn);

    m_styleNameLabel = CCLabelBMFont::create("", "bigFont.fnt");
    m_styleNameLabel->setScale(0.55f);
    m_styleNameLabel->setPosition({m_size.width * 0.5f - 40.f, m_size.height - 58.f});
    this->addChild(m_styleNameLabel);

    m_styleDescLabel = CCLabelBMFont::create("", "chatFont.fnt");
    m_styleDescLabel->setScale(0.72f);
    m_styleDescLabel->setColor({215, 225, 240});
    m_styleDescLabel->setPosition({m_size.width * 0.5f - 40.f, m_size.height - 82.f});
    this->addChild(m_styleDescLabel);

    // Color swatches on right side of card
    float swX = m_size.width - 152.f;
    float swY = m_size.height - 72.f;
    m_swatchPrimary = makeColorSwatch({255, 255, 255});
    m_swatchOutline = makeColorSwatch({255, 255, 255});
    m_swatchGlow    = makeColorSwatch({255, 255, 255});
    m_swatchAccent  = makeColorSwatch({255, 255, 255});

    CCSprite* swatches[4] = {m_swatchPrimary, m_swatchOutline, m_swatchGlow, m_swatchAccent};
    for (int i = 0; i < 4; ++i) {
        if (!swatches[i]) continue;
        swatches[i]->setScale(0.55f);
        auto* btn = CCMenuItemSpriteExtra::create(swatches[i], this, menu_selector(DesignPanel::onPickColor));
        btn->setTag(i);
        btn->setPosition({swX + i * 20.f, swY});
        menu->addChild(btn);
    }

    // ---- Options Grid ----
    float col1X = 44.f;
    float col2X = 232.f;
    float row1Y = m_size.height - 124.f;
    float row2Y = m_size.height - 150.f;
    float row3Y = m_size.height - 176.f;

    createCheckboxRow(
        this, menu, {col1X, row1Y},
        "Selected Only", m_options.selectedOnly,
        this, menu_selector(DesignPanel::onToggleSelected)
    );
    createCheckboxRow(
        this, menu, {col2X, row1Y},
        "Cloud AI (Gemini/GPT)", m_options.useCloudAI,
        this, menu_selector(DesignPanel::onToggleCloudAI)
    );
    createCheckboxRow(
        this, menu, {col1X, row2Y},
        "Add Glow & Halos", m_options.addGlow,
        this, menu_selector(DesignPanel::onToggleGlow)
    );
    createCheckboxRow(
        this, menu, {col2X, row2Y},
        "Add Air / BG Deco", m_options.addAirDeco,
        this, menu_selector(DesignPanel::onToggleAir)
    );
    createCheckboxRow(
        this, menu, {col1X, row3Y},
        "Color/Pulse Triggers", m_options.addTriggers,
        this, menu_selector(DesignPanel::onToggleTriggers)
    );

    // Density stepper button
    auto* densTitle = CCLabelBMFont::create("Density:", "chatFont.fnt");
    densTitle->setScale(0.95f);
    densTitle->setColor({225, 230, 245});
    densTitle->setAnchorPoint({0.f, 0.5f});
    densTitle->setPosition({col2X - 16.f, row3Y});
    this->addChild(densTitle);

    auto* densSpr = glass::GlassButton::create(
        StylePresets::densityToKey(m_options.density).c_str(),
        76, true, "bigFont.fnt", "GJ_button_04.png", 22.f, 0.42f
    );
    auto* densBtn = CCMenuItemSpriteExtra::create(densSpr, this, menu_selector(DesignPanel::onCycleDensity));
    densBtn->setPosition({col2X + 108.f, row3Y});
    menu->addChild(densBtn);
    m_densityLabel = densSpr->m_label;

    // ---- Custom AI Prompt Input ----
    m_promptInput = TextInput::create(305.f, "AI Prompt (e.g. neon blue & pink cyberpunk)...", "chatFont.fnt");
    m_promptInput->setPosition({184.f, m_size.height - 210.f});
    this->addChild(m_promptInput);

    auto* cfgSpr = glass::GlassButton::create("API Config", 78, true, "bigFont.fnt", "GJ_button_05.png", 26.f, 0.36f);
    auto* cfgBtn = CCMenuItemSpriteExtra::create(cfgSpr, this, menu_selector(DesignPanel::onOpenAPIConfig));
    cfgBtn->setPosition({m_size.width - 56.f, m_size.height - 210.f});
    menu->addChild(cfgBtn);

    // ---- Status Label ----
    m_statusLabel = CCLabelBMFont::create(
        hasSelection ? "Ready: Selected objects will be decorated." : "Ready: Full level geometry will be decorated.",
        "chatFont.fnt"
    );
    m_statusLabel->setScale(0.75f);
    m_statusLabel->setColor({180, 235, 255});
    m_statusLabel->setPosition({m_size.width * 0.5f, 62.f});
    this->addChild(m_statusLabel);

    // ---- Build Button ----
    auto* buildSpr = glass::GlassButton::create("Build Deco!", "goldFont.fnt", "GJ_button_01.png", 0.9f);
    m_buildBtn = CCMenuItemSpriteExtra::create(buildSpr, this, menu_selector(DesignPanel::onBuildDeco));
    m_buildBtn->setPosition({m_size.width * 0.5f, 30.f});
    menu->addChild(m_buildBtn);

    refreshStyleDisplay();
    return true;
}

StylePalette DesignPanel::currentPalette() const {
    return m_options.customPalette ? *m_options.customPalette
                                   : StylePresets::get(m_options.style).palette;
}

void DesignPanel::onPickColor(CCObject* sender) {
    int idx = static_cast<CCNode*>(sender)->getTag();
    auto pal = currentPalette();
    auto cur = swatchSlot(pal, idx).color;

    auto* picker = ColorPickPopup::create(ccColor4B{cur.r, cur.g, cur.b, 255});
    if (!picker) return;
    Ref<DesignPanel> selfRef = this;
    picker->setCallback([selfRef, idx](ccColor4B const& c) {
        auto p = selfRef->currentPalette();
        swatchSlot(p, idx).color = {c.r, c.g, c.b};
        selfRef->m_options.customPalette = p;
        selfRef->refreshStyleDisplay();
    });
    picker->show();
}

void DesignPanel::refreshStyleDisplay() {
    auto const& preset = StylePresets::get(m_options.style);
    if (m_styleNameLabel) m_styleNameLabel->setString(preset.displayName.c_str());
    if (m_styleDescLabel) m_styleDescLabel->setString(preset.subtitle.c_str());

    auto pal = currentPalette();
    if (m_swatchPrimary) m_swatchPrimary->setColor(pal.primaryBlock.color);
    if (m_swatchOutline) m_swatchOutline->setColor(pal.outline.color);
    if (m_swatchGlow)    m_swatchGlow->setColor(pal.glow.color);
    if (m_swatchAccent)  m_swatchAccent->setColor(pal.accent.color);
}

void DesignPanel::setStatus(std::string const& text, ccColor3B color) {
    if (m_statusLabel) {
        m_statusLabel->setString(text.c_str());
        m_statusLabel->setColor(color);
    }
}

void DesignPanel::onPrevStyle(CCObject*) {
    int count = static_cast<int>(DecoStyleId::Count);
    int idx = (static_cast<int>(m_options.style) - 1 + count) % count;
    m_options.style = static_cast<DecoStyleId>(idx);
    m_options.customPalette.reset();
    refreshStyleDisplay();
}

void DesignPanel::onNextStyle(CCObject*) {
    int count = static_cast<int>(DecoStyleId::Count);
    int idx = (static_cast<int>(m_options.style) + 1) % count;
    m_options.style = static_cast<DecoStyleId>(idx);
    m_options.customPalette.reset();
    refreshStyleDisplay();
}

void DesignPanel::onCycleDensity(CCObject*) {
    int next = (static_cast<int>(m_options.density) + 1) % 3;
    m_options.density = static_cast<DecoDensity>(next);
    if (m_densityLabel) {
        m_densityLabel->setString(StylePresets::densityToKey(m_options.density).c_str());
    }
}

void DesignPanel::onToggleSelected(CCObject* sender) {
    auto* t = static_cast<CCMenuItemToggler*>(sender);
    m_options.selectedOnly = !t->isToggled();
}

void DesignPanel::onToggleCloudAI(CCObject* sender) {
    auto* t = static_cast<CCMenuItemToggler*>(sender);
    m_options.useCloudAI = !t->isToggled();
}

void DesignPanel::onToggleGlow(CCObject* sender) {
    auto* t = static_cast<CCMenuItemToggler*>(sender);
    m_options.addGlow = !t->isToggled();
}

void DesignPanel::onToggleAir(CCObject* sender) {
    auto* t = static_cast<CCMenuItemToggler*>(sender);
    m_options.addAirDeco = !t->isToggled();
}

void DesignPanel::onToggleTriggers(CCObject* sender) {
    auto* t = static_cast<CCMenuItemToggler*>(sender);
    m_options.addTriggers = !t->isToggled();
}

void DesignPanel::onOpenAPIConfig(CCObject*) {
    if (auto* pop = APIConfigPopup::create()) {
        pop->show();
    }
}

void DesignPanel::runFinishApply(AnalyzedLayout const& layout, std::optional<AIDecoPlan> const& aiPlan) {
    auto* lel = m_editorUI ? m_editorUI->m_editorLayer : LevelEditorLayer::get();
    auto res = AutoDecoEngine::buildAndApply(lel, m_editorUI, layout, m_options, aiPlan);
    m_isBuilding = false;
    if (m_buildBtn) m_buildBtn->setEnabled(true);

    if (res.success) {
        std::string note = aiPlan && !aiPlan->themeSummary.empty()
            ? fmt::format("Done! {} objects ({})", res.objectsCreated, aiPlan->themeSummary)
            : fmt::format("Done! {} deco objects added (Undo supported)", res.objectsCreated);
        Notification::create(note, NotificationIcon::Success)->show();
        if (m_close) m_close();
    } else {
        setStatus(res.message, {255, 110, 110});
        Notification::create(res.message, NotificationIcon::Error)->show();
    }
}

void DesignPanel::onBuildDeco(CCObject*) {
    if (m_isBuilding) return;
    if (!m_editorUI || !m_editorUI->m_editorLayer) {
        setStatus("Editor layer not found!", {255, 110, 110});
        return;
    }

    m_options.customPrompt = m_promptInput ? m_promptInput->getString() : "";

    auto layout = LayoutAnalyzer::analyze(m_editorUI->m_editorLayer, m_editorUI, m_options.selectedOnly);
    if (!layout.valid) {
        std::string msg = m_options.selectedOnly
            ? "No blocks selected! Select blocks or uncheck 'Selected Only'."
            : "No layout blocks found in level!";
        setStatus(msg, {255, 175, 90});
        return;
    }

    if (!m_options.useCloudAI) {
        setStatus("Generating local procedural deco...", {160, 255, 180});
        runFinishApply(layout, std::nullopt);
        return;
    }

    auto cfg = AIConfig::loadFromSettings();
    if (cfg.apiKey.empty()) {
        setStatus("Missing API Key! Tap 'API Config' or turn off Cloud AI.", {255, 130, 110});
        return;
    }

    m_isBuilding = true;
    if (m_buildBtn) m_buildBtn->setEnabled(false);
    setStatus(fmt::format("Asking {} AI ({})...", cfg.provider, cfg.model), {255, 235, 130});

    Ref<DesignPanel> selfRef = this;
    m_aiClient.requestDecoPlan(cfg, layout, m_options, [selfRef, layout](std::optional<AIDecoPlan> plan, std::string err) {
        if (!selfRef || !selfRef->getParent()) return;
        if (!plan) {
            selfRef->setStatus(fmt::format("AI error ({}) -> Using local fallback!", err), {255, 185, 95});
            Notification::create("Cloud AI failed, applied local deco fallback", NotificationIcon::Warning)->show();
        }
        selfRef->runFinishApply(layout, plan);
    });
}

} // namespace autodeco
