#pragma once

#include "../ai/AIClient.hpp"
#include "../deco/StylePresets.hpp"
#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>

namespace autodeco {

class APIConfigPopup : public geode::Popup {
public:
    static APIConfigPopup* create();

protected:
    bool init() override;
    void onCycleProvider(cocos2d::CCObject*);
    void onSave(cocos2d::CCObject*);

    AIConfig m_cfg;
    cocos2d::CCLabelBMFont* m_providerLabel = nullptr;
    geode::TextInput* m_keyInput = nullptr;
    geode::TextInput* m_modelInput = nullptr;
    geode::TextInput* m_endpointInput = nullptr;
};

class AutoDecoPopup : public geode::Popup {
public:
    static AutoDecoPopup* create(EditorUI* editorUI);

protected:
    bool init(EditorUI* editorUI);
    void onClose(cocos2d::CCObject* sender) override;

    void onPrevStyle(cocos2d::CCObject*);
    void onNextStyle(cocos2d::CCObject*);
    void onCycleDensity(cocos2d::CCObject*);
    void onToggleSelected(cocos2d::CCObject*);
    void onToggleCloudAI(cocos2d::CCObject*);
    void onToggleGlow(cocos2d::CCObject*);
    void onToggleAir(cocos2d::CCObject*);
    void onToggleTriggers(cocos2d::CCObject*);
    void onOpenAPIConfig(cocos2d::CCObject*);
    void onPickColor(cocos2d::CCObject*);
    void onOpenImage(cocos2d::CCObject*);
    void onBuildDeco(cocos2d::CCObject*);

    StylePalette currentPalette() const;
    void refreshStyleDisplay();
    void setStatus(std::string const& text, cocos2d::ccColor3B color = {255, 255, 255});
    void runFinishApply(AnalyzedLayout const& layout, std::optional<AIDecoPlan> const& aiPlan);

    EditorUI* m_editorUI = nullptr;
    DecoOptions m_options;
    AIClient m_aiClient;
    bool m_isBuilding = false;

    cocos2d::CCLabelBMFont* m_styleNameLabel = nullptr;
    cocos2d::CCLabelBMFont* m_styleDescLabel = nullptr;
    cocos2d::CCLabelBMFont* m_densityLabel = nullptr;
    cocos2d::CCLabelBMFont* m_statusLabel = nullptr;
    cocos2d::CCSprite* m_swatchPrimary = nullptr;
    cocos2d::CCSprite* m_swatchOutline = nullptr;
    cocos2d::CCSprite* m_swatchGlow = nullptr;
    cocos2d::CCSprite* m_swatchAccent = nullptr;

    geode::TextInput* m_promptInput = nullptr;
    CCMenuItemSpriteExtra* m_buildBtn = nullptr;
};

} // namespace autodeco
