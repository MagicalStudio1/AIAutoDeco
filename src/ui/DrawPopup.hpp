#pragma once

#include "../ai/AIClient.hpp"
#include "Glass.hpp"
#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/file.hpp>
#include <functional>
#include <vector>

namespace autodeco {

enum class DrawTool { Brush, Line, Eraser, Curve };

class CanvasNode : public cocos2d::CCLayer {
public:
    static constexpr int COLS = 140;
    static constexpr int ROWS = 105;

    static CanvasNode* create(cocos2d::CCSize size);

    void setTool(DrawTool t) { m_tool = t; }
    void setColor(cocos2d::ccColor3B c) { m_color = c; }
    void setThickness(int t) { m_thick = t; }
    void undo();
    void redo();
    void clearAll();
    void setReference(cocos2d::CCImage* img);
    void setReferenceOpacity(int percent);
    bool hasReference() const { return m_ref != nullptr; }
    /// Replaces the canvas content (resampled, aspect preserved).
    void importGrid(std::vector<int> const& keys, int cols, int rows);
    /// Tight crop of non-empty cells. Returns false if the canvas is empty.
    bool cropped(std::vector<int>& out, int& cols, int& rows) const;
    size_t strokeCount() const { return m_undo.size(); }

protected:
    bool init(cocos2d::CCSize size);
    void registerWithTouchDispatcher() override;
    bool ccTouchBegan(cocos2d::CCTouch*, cocos2d::CCEvent*) override;
    void ccTouchMoved(cocos2d::CCTouch*, cocos2d::CCEvent*) override;
    void ccTouchEnded(cocos2d::CCTouch*, cocos2d::CCEvent*) override;
    void ccTouchCancelled(cocos2d::CCTouch*, cocos2d::CCEvent*) override;

    void pushUndo();
    void redraw();
    void stampDisc(float gx, float gy, float r, int key);
    void stampSegment(cocos2d::CCPoint a, cocos2d::CCPoint b, float r, int key);
    cocos2d::CCPoint toGrid(cocos2d::CCPoint local) const;
    void commit();
    void floodErase(cocos2d::CCPoint g);

    cocos2d::CCSize m_size;
    float m_cell = 2.f;
    std::vector<int> m_grid;
    std::vector<std::vector<int>> m_undo, m_redo;
    DrawTool m_tool = DrawTool::Brush;
    cocos2d::ccColor3B m_color{255, 255, 255};
    int m_thick = 3;
    bool m_drawing = false;
    std::vector<cocos2d::CCPoint> m_pts; // local display coords
    cocos2d::CCDrawNode* m_view = nullptr;
    cocos2d::CCDrawNode* m_preview = nullptr;
    cocos2d::CCSprite* m_ref = nullptr;
};

class DrawPopup : public geode::Popup {
public:
    static DrawPopup* create(EditorUI* editorUI);

protected:
    bool init(EditorUI* editorUI);
    void onClose(cocos2d::CCObject* sender) override;
    void onTool(cocos2d::CCObject*);
    void onPalette(cocos2d::CCObject*);
    void onColor(cocos2d::CCObject*);
    void onThickness(cocos2d::CCObject*);
    void onUndo(cocos2d::CCObject*);
    void onRedo(cocos2d::CCObject*);
    void onClear(cocos2d::CCObject*);
    void onRef(cocos2d::CCObject*);
    void onAI(cocos2d::CCObject*);
    void onBuild(cocos2d::CCObject*);
    void setStatus(std::string const& text);
    void refreshColorSwatch();

    EditorUI* m_editorUI = nullptr;
    CanvasNode* m_canvas = nullptr;
    glass::GlassButton* m_toolSprites[4] = {nullptr, nullptr, nullptr, nullptr};
    cocos2d::CCSprite* m_swatch = nullptr;
    cocos2d::CCLabelBMFont* m_thickLabel = nullptr;
    cocos2d::CCLabelBMFont* m_refLabel = nullptr;
    cocos2d::CCLabelBMFont* m_statusLabel = nullptr;
    cocos2d::ccColor3B m_color{255, 255, 255};
    int m_thick = 3;
    int m_refOpacity = 0; // 0 = no reference
    std::vector<uint8_t> m_refBytes;
    geode::async::TaskHolder<geode::utils::file::PickResult> m_picker;
};

class AIPromptPopup : public geode::Popup {
public:
    using Done = std::function<void(std::vector<int> keys, int cols, int rows)>;
    static AIPromptPopup* create(std::vector<uint8_t> refBytes, Done done);

protected:
    bool init(std::vector<uint8_t> refBytes, Done done);
    void onClose(cocos2d::CCObject* sender) override;
    void onGenerate(cocos2d::CCObject*);

    std::vector<uint8_t> m_ref;
    Done m_done;
    AIClient m_ai;
    bool m_busy = false;
    geode::TextInput* m_input = nullptr;
    cocos2d::CCLabelBMFont* m_status = nullptr;
};

} // namespace autodeco
