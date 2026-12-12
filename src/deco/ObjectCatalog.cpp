#include "ObjectCatalog.hpp"
#include <Geode/Geode.hpp>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <fmt/format.h>

using namespace geode::prelude;

namespace autodeco {

namespace {}

ObjectCatalog const& ObjectCatalog::get() {
    // Every deco shape is built from the basic 30x30 block (ID 211), which exists in every GD
    // version. The engine stretches / rotates / recolors it, so no guessed IDs are needed.
    static ObjectCatalog catalog;
    return catalog;
}

int ObjectCatalog::resolveKind(std::string const& kind) const {
    if (kind == "glow") return radialGlow;
    if (kind == "edge_glow") return edgeGlow;
    if (kind == "star" || kind == "orb") return starDeco;
    if (kind == "gear" || kind == "saw") return sawDeco;
    if (kind == "line") return bevelLine;
    if (kind == "grid") return techGrid;
    return solidFillBlock;
}

void ObjectStringBuilder::addObject(ObjProps const& p) {
    m_buf += fmt::format("1,{},2,{:.2f},3,{:.2f}", p.id, p.x, p.y);
    if (p.flipX) m_buf += ",4,1";
    if (p.flipY) m_buf += ",5,1";
    if (std::abs(p.rotation) > 0.01f) m_buf += fmt::format(",6,{:.1f}", p.rotation);
    if (p.editorLayer > 0) m_buf += fmt::format(",20,{}", p.editorLayer);
    int c2 = (p.color2 > 0) ? p.color2 : p.color1;
    if (p.color1 > 0) m_buf += fmt::format(",21,{}", p.color1);
    if (c2 > 0) m_buf += fmt::format(",22,{}", c2);
    if (p.zLayer != 0) m_buf += fmt::format(",24,{}", p.zLayer);
    if (p.zOrder != 0) m_buf += fmt::format(",25,{}", p.zOrder);
    if (std::abs(p.scale - 1.0f) > 0.01f) m_buf += fmt::format(",32,{:.3f}", p.scale);
    if (p.dontFade) m_buf += ",64,1";
    if (p.dontEnter) m_buf += ",67,1";
    if (!p.hsv.empty()) m_buf += fmt::format(",41,1,43,{}", p.hsv);
    if (p.noTouch) m_buf += ",121,1";
    if (std::abs(p.scaleX - 1.0f) > 0.01f) m_buf += fmt::format(",128,{:.3f}", p.scaleX);
    if (std::abs(p.scaleY - 1.0f) > 0.01f) m_buf += fmt::format(",129,{:.3f}", p.scaleY);
    m_buf += ';';
    ++m_count;
}

void ObjectStringBuilder::addColorTrigger(
    float x, float y, int targetChannel,
    int r, int g, int b, float duration, float opacity, bool blending
) {
    m_buf += fmt::format(
        "1,{},2,{:.2f},3,{:.2f},7,{},8,{},9,{},10,{:.2f},17,{},23,{},35,{:.2f},36,1;",
        ObjectCatalog::TRIGGER_COLOR,
        x, y,
        std::clamp(r, 0, 255),
        std::clamp(g, 0, 255),
        std::clamp(b, 0, 255),
        std::max(0.f, duration),
        blending ? 1 : 0,
        targetChannel,
        std::clamp(opacity, 0.f, 1.f)
    );
    ++m_count;
}

void ObjectStringBuilder::addPulseTrigger(
    float x, float y, int targetChannel,
    int r, int g, int b, float fadeIn, float hold, float fadeOut
) {
    m_buf += fmt::format(
        "1,{},2,{:.2f},3,{:.2f},7,{},8,{},9,{},45,{:.2f},46,{:.2f},47,{:.2f},48,0,51,{},52,0,36,1;",
        ObjectCatalog::TRIGGER_PULSE,
        x, y,
        std::clamp(r, 0, 255),
        std::clamp(g, 0, 255),
        std::clamp(b, 0, 255),
        std::max(0.f, fadeIn),
        std::max(0.f, hold),
        std::max(0.f, fadeOut),
        targetChannel
    );
    ++m_count;
}

} // namespace autodeco
