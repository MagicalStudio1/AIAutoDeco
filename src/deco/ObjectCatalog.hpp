#pragma once

#include <string>
#include <vector>

namespace autodeco {

/**
 * Dynamically resolved Geometry Dash object IDs from ObjectToolbox::sharedState().
 * Uses only the flat square (ID 211).
 */
struct ObjectCatalog {
    // All shapes use object 211 (flat 30x30 colorable square, no gradient/outline).
    int solidFillBlock = 211;
    int innerDetailBlock = 211;
    int bevelLine = 211;
    int cornerBracket = 211;
    int edgeGlow = 211;
    int radialGlow = 211;
    int gradientBlock = 211;
    int starDeco = 211;
    int sawDeco = 211;
    int techGrid = 211;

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
        std::string hsv; // optional "HaSaVa0a0" for color 1 (enables HSV)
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
