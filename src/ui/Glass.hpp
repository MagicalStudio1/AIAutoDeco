#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <functional>
#include <string>
#include <vector>

namespace autodeco::glass {

constexpr cocos2d::ccColor3B INK{18, 22, 36};        // dark panel
constexpr cocos2d::ccColor3B ACCENT{64, 128, 255};
constexpr cocos2d::ccColor3B WHITE_{245, 246, 250};

/// Rounded translucent rectangle (corner radius ~8) as a node of size (w, h).
cocos2d::CCNode* rounded(float w, float h, cocos2d::ccColor3B color, GLubyte opacity);

/// Dark translucent glass look for a Popup's background.
void styleBg(cocos2d::extension::CCScale9Sprite* bg);

/// iOS-like switch used for checkbox rows.
cocos2d::CCNode* toggleSprite(bool on);

/// Flat pill button. API mirrors ButtonSprite so it can be used as a drop-in replacement.
class GlassButton : public cocos2d::CCNode {
public:
    cocos2d::CCLabelBMFont* m_label = nullptr;

    static GlassButton* create(char const* text, int width, bool absolute, char const* font, char const* bg, float height, float scale);
    static GlassButton* create(char const* text, char const* font, char const* bg, float scale);
    void updateBGImage(char const* bg);

protected:
    bool init(std::string const& text, float width, float height, char const* bg);
    cocos2d::CCNode* m_bg = nullptr;
    float m_w = 0.f, m_h = 0.f;
};

/// Segmented control with a white pill that slides under the active tab.
class SegmentedTabs : public cocos2d::CCNode {
public:
    static SegmentedTabs* create(std::vector<std::string> names, float tabW, float h, std::function<void(int)> onSelect);
    void select(int index, bool animate = true);

protected:
    bool init(std::vector<std::string> names, float tabW, float h, std::function<void(int)> onSelect);
    void onPress(cocos2d::CCObject*);

    std::vector<cocos2d::CCLabelBMFont*> m_labels;
    cocos2d::CCNode* m_pill = nullptr;
    std::function<void(int)> m_cb;
    float m_tabW = 0.f, m_h = 0.f;
    int m_index = -1;
};

} // namespace autodeco::glass
