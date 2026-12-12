#pragma once

#include <string>
#include <vector>

namespace autodeco {

/**
 * Dynamically resolved Geometry Dash object IDs from ObjectToolbox::sharedState().
 * Uses only the basic block (ID 1) so it renders identically on every GD build.
 */
struct ObjectCatalog {
    // All shapes use the basic block (ID 1); see AutoDecoEngine for how they are shaped.
    int solidFillBlock = 1;
    int innerDetailBlock = 1;
    int bevelLine = 1;
    int cornerBracket = 1;
    int edgeGlow = 1;
    int radialGlow = 1;
    int gradientBlock = 1;
    int starDeco = 1;
    int sawDeco = 1;
    int techGrid = 1;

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
