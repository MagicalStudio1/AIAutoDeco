#pragma once

#include "../deco/ImageArt.hpp"
#include <Geode/Geode.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/file.hpp>
#include <functional>
#include <string>
#include <vector>

namespace autodeco {

class ArtPanel : public cocos2d::CCNode {
public:
    static ArtPanel* create(EditorUI* editorUI);

protected:
    bool init(EditorUI* editorUI);
    void onChoose(cocos2d::CCObject*);
    void onCycleWidth(cocos2d::CCObject*);
    void onCycleDetail(cocos2d::CCObject*);
    void onCycleSize(cocos2d::CCObject*);
    void onPaste(cocos2d::CCObject*);
    void onHistory(cocos2d::CCObject*);
    void onDraw(cocos2d::CCObject*);
    void onLimit(cocos2d::CCObject*);
    void setStatus(std::string const& text, cocos2d::ccColor3B color = {180, 235, 255});

    cocos2d::CCSize m_size{440.f, 290.f};
    EditorUI* m_editorUI = nullptr;
    PixelArtOptions m_opt;
    std::vector<uint8_t> m_bytes;
    geode::async::TaskHolder<geode::utils::file::PickResult> m_picker;

    cocos2d::CCLabelBMFont* m_widthLabel = nullptr;
    cocos2d::CCLabelBMFont* m_detailLabel = nullptr;
    cocos2d::CCLabelBMFont* m_sizeLabel = nullptr;
    cocos2d::CCLabelBMFont* m_statusLabel = nullptr;
    cocos2d::CCLabelBMFont* m_limitLabel = nullptr;
};

class HistoryPopup : public geode::Popup {
public:
    static HistoryPopup* create(EditorUI* editorUI);

protected:
    bool init(EditorUI* editorUI);
    void rebuild();
    void onPaste(cocos2d::CCObject*);
    void onDelete(cocos2d::CCObject*);

    EditorUI* m_editorUI = nullptr;
    cocos2d::CCNode* m_list = nullptr;
};

} // namespace autodeco
