#pragma once

#include <cocos2d.h>
#include <optional>
#include <string>
#include <vector>

namespace autodeco {

enum class DecoStyleId {
    Modern = 0,
    NeonGlow,
    CyberTech,
    Core,
    Synthwave,
    Crystal,
    Minimal,
    Crimson,
    Count
};

enum class DecoDensity {
    Low = 0,
    Medium,
    High
};

struct ColorChannelDef {
    cocos2d::ccColor3B color;
    bool blending = false;
    float opacity = 1.0f;
};

struct StylePalette {
    ColorChannelDef primaryBlock;    // Channel 20: Block fill base
    ColorChannelDef secondaryFill;   // Channel 21: Inner pattern / bevel
    ColorChannelDef outline;         // Channel 22: Crisp borders
    ColorChannelDef glow;            // Channel 23: Blending glow & halos
    ColorChannelDef accent;          // Channel 24: Floating deco / pulses
    ColorChannelDef bgTint;          // Optional BG / Trigger tint
};

struct StylePreset {
    DecoStyleId id;
    std::string key;
    std::string displayName;
    std::string subtitle;
    StylePalette palette;
    float glowScale = 1.0f;
    float detailFrequency = 0.65f;
    bool addCornerBrackets = true;
    bool addInnerGrid = false;
    bool addBevelLines = true;
    bool addSaws = false;
    bool addStars = true;
    bool pulseSync = false;
};

struct DecoOptions {
    DecoStyleId style = DecoStyleId::Modern;
    DecoDensity density = DecoDensity::Medium;
    bool selectedOnly = true;
    bool useCloudAI = false;
    bool addGlow = true;
    bool addAirDeco = true;
    bool addTriggers = true;
    bool updateColorChannels = true;
    std::string customPrompt;
    std::optional<StylePalette> customPalette; // user-picked colors (override preset/AI)
};

struct AIPlacedObject {
    std::string kind; // "glow", "star", "gear", "fill", "line", "orb"
    float x = 0.f;
    float y = 0.f;
    float scale = 1.0f;
    float rotation = 0.f;
    int colorSlot = 4; // 0=primary, 1=secondary, 2=outline, 3=glow, 4=accent
    int zLayer = -1;   // -5..9
};

struct AIDecoPlan {
    bool hasPaletteOverride = false;
    StylePalette palette;
    float densityMultiplier = 1.0f;
    float glowIntensity = 1.0f;
    std::string themeSummary;
    std::vector<AIPlacedObject> extraObjects;
};

class StylePresets {
public:
    static std::vector<StylePreset> const& all();
    static StylePreset const& get(DecoStyleId id);
    static DecoStyleId fromKey(std::string const& key);
    static DecoDensity densityFromKey(std::string const& key);
    static std::string densityToKey(DecoDensity d);
};

} // namespace autodeco
