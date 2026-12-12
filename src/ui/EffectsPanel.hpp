#pragma once

#include "Glass.hpp"
#include <Geode/Geode.hpp>
#include <string>
#include <vector>

namespace autodeco {

class EffectsPanel : public cocos2d::CCNode {
public:
    static EffectsPanel* create(EditorUI* editorUI);

protected:
    bool init(EditorUI* editorUI);
    void onCycle(cocos2d::CCObject*);
    void onColor(cocos2d::CCObject*);
    void onShape(cocos2d::CCObject*);
    void refresh3D(float);
    void build3DGrid(cocos2d::CCMenu* menu);
    void onGenerate(cocos2d::CCObject*);
    void selectSubTab(int index);
    void setStatus(std::string const& text, cocos2d::ccColor3B color = {180, 235, 255});
    void refreshSelectionLabel();

    struct Cycle {
        std::string name;
        std::vector<std::string> options;
        int index = 0;
        cocos2d::CCLabelBMFont* label = nullptr;
    };
    int cyc(size_t i) const { return i < m_cycles.size() ? m_cycles[i].index : 0; }

    void generatePulse();
    void generateMoveRotate();
    void generateDepth();
    void generateAnimate();

    cocos2d::CCSize m_size{440.f, 290.f};
    EditorUI* m_editorUI = nullptr;
    int m_sub = -1;
    cocos2d::CCNode* m_content = nullptr;
    glass::SegmentedTabs* m_subTabs = nullptr;
    cocos2d::CCLabelBMFont* m_selLabel = nullptr;
    cocos2d::CCLabelBMFont* m_statusLabel = nullptr;
    cocos2d::CCSprite* m_swatch = nullptr;
    cocos2d::ccColor3B m_pulseColor{255, 80, 160};
    std::vector<Cycle> m_cycles;
    int m_shape = 0;
};

} // namespace autodeco
