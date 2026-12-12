#pragma once

#include "../deco/ImageArt.hpp"
#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/file.hpp>
#include <string>
#include <vector>

namespace autodeco {

class ImagePopup : public geode::Popup {
public:
    static ImagePopup* create(EditorUI* editorUI);

protected:
    bool init(EditorUI* editorUI);
    void onClose(cocos2d::CCObject* sender) override;

    void onChoose(cocos2d::CCObject*);
    void onCycleWidth(cocos2d::CCObject*);
    void onCycleDetail(cocos2d::CCObject*);
    void onCycleSize(cocos2d::CCObject*);
    void onBuild(cocos2d::CCObject*);
    void setStatus(std::string const& text, cocos2d::ccColor3B color = {180, 235, 255});

    EditorUI* m_editorUI = nullptr;
    PixelArtOptions m_opt;
    std::vector<uint8_t> m_bytes;
    geode::async::TaskHolder<geode::utils::file::PickResult> m_picker;

    cocos2d::CCLabelBMFont* m_widthLabel = nullptr;
    cocos2d::CCLabelBMFont* m_detailLabel = nullptr;
    cocos2d::CCLabelBMFont* m_sizeLabel = nullptr;
    cocos2d::CCLabelBMFont* m_statusLabel = nullptr;
};

} // namespace autodeco
