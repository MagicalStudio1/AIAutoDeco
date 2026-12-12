#pragma once

#include <string>
#include <vector>

namespace autodeco {

/**
 * Dynamically resolved Geometry Dash object IDs from ObjectToolbox::sharedState().
 * Guaranteed to use only IDs that actually exist in the running GD 2.2081 build.
 */
struct ObjectCatalog {
    int solidFillBlock = 211;      // Colorable 30x30 fill square (no hitbox)
    int innerDetailBlock = 211;    // Inner grid/detail tile
    int bevelLine = 504;           // Thin line / outline segment
    int cornerBracket = 504;       // Corner / edge accent
    int edgeGlow = 503;            // Directional glow strip / corner glow
    int radialGlow = 1888;         // Soft circular glow orb
    int gradientBlock = 503;       // Gradient fade block
    int starDeco = 1764;           // Sparkle / star / dot accent
    int sawDeco = 88;              // Decorative spinning gear/saw (BG)
    int techGrid = 211;            // Tech grid / pattern tile

    static constexpr int TRIGGER_COLOR = 899;
    static constexpr int TRIGGER_PULSE = 1006;

    static ObjectCatalog const& get();
    int resolveKind(std::string const& kind) const;
};

/**
 * Helper to serialize Geometry Dash objects into RobTop's comma/semicolon level string format.
 */
class ObjectStringBuilder {
public:
    struct ObjProps {
        int id = 211;
        float x = 0.f;
        float y = 0.f;
        float rotation = 0.f;
        float scale = 1.0f;
        float scaleX = 1.0f;
        float scaleY = 1.0f;
        bool flipX = false;
        bool flipY = false;
        int color1 = 0;
        int color2 = 0;
        int zLayer = 0;   // -5=B5, -3=B4, -1=B3, 1=B2, 3=B1, 5=T1, 7=T2, 9=T3
        int zOrder = 0;
        int editorLayer = 0;
        bool noTouch = true;
        bool dontFade = false;
        bool dontEnter = false;
    };

    void addObject(ObjProps const& p);

    void addColorTrigger(
        float x, float y, int targetChannel,
        int r, int g, int b, float duration, float opacity, bool blending
    );

    void addPulseTrigger(
        float x, float y, int targetChannel,
        int r, int g, int b, float fadeIn, float hold, float fadeOut
    );

    bool empty() const { return m_count == 0; }
    size_t count() const { return m_count; }
    std::string str() const { return m_buf; }

private:
    std::string m_buf;
    size_t m_count = 0;
};

} // namespace autodeco
