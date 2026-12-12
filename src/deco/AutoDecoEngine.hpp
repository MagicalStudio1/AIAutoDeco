#pragma once

#include "LayoutAnalyzer.hpp"
#include "StylePresets.hpp"
#include <optional>
#include <string>

namespace autodeco {

struct DecoBuildResult {
    bool success = false;
    size_t objectsCreated = 0;
    std::string message;
};

class AutoDecoEngine {
public:
    static constexpr int CH_PRIMARY   = 20;
    static constexpr int CH_SECONDARY = 21;
    static constexpr int CH_OUTLINE   = 22;
    static constexpr int CH_GLOW      = 23;
    static constexpr int CH_ACCENT    = 24;

    static DecoBuildResult buildAndApply(
        LevelEditorLayer* lel,
        EditorUI* ui,
        AnalyzedLayout const& layout,
        DecoOptions const& options,
        std::optional<AIDecoPlan> const& aiPlan = std::nullopt
    );

    static void setChannel(LevelEditorLayer* lel, int channel, cocos2d::ccColor3B color);
    static void applyPaletteToEditor(LevelEditorLayer* lel, StylePalette const& palette);
};

} // namespace autodeco
