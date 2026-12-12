#include "ObjectCatalog.hpp"
#include <Geode/Geode.hpp>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <fmt/format.h>

using namespace geode::prelude;

namespace autodeco {

namespace {
std::string toLower(std::string_view sv) {
    std::string out(sv);
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return out;
}

bool containsAny(std::string const& hay, std::initializer_list<char const*> needles) {
    for (auto const* n : needles) {
        if (hay.find(n) != std::string::npos) return true;
    }
    return false;
}

template <class KeyMap>
int findBestFrameMatch(
    KeyMap const& keys,
    std::initializer_list<int> preferredIDs,
    std::initializer_list<char const*> includeTerms,
    std::initializer_list<char const*> excludeTerms
) {
    // First validate preferred classic IDs if they exist in ObjectToolbox and match expectations
    for (int id : preferredIDs) {
        auto it = keys.find(id);
        if (it != keys.end()) {
            auto lower = toLower(std::string(it->second));
            if (!containsAny(lower, excludeTerms)) {
                if (includeTerms.size() == 0 || containsAny(lower, includeTerms)) {
                    return id;
                }
            }
        }
    }

    // Fallback: scan ObjectToolbox for matching sprite frame names
    for (auto const& [id, frame] : keys) {
        if (id <= 0) continue;
        auto lower = toLower(frame);
        if (containsAny(lower, excludeTerms)) continue;
        if (containsAny(lower, includeTerms)) {
            return id;
        }
    }

    // Final safe fallback: return first preferred ID that exists at all
    for (int id : preferredIDs) {
        if (keys.find(id) != keys.end()) return id;
    }
    return 211;
}
} // namespace

ObjectCatalog const& ObjectCatalog::get() {
    static ObjectCatalog catalog;
    static bool initialized = false;

    if (!initialized) {
        initialized = true;
        if (auto* toolbox = ObjectToolbox::sharedState()) {
            auto const& keys = toolbox->m_allKeys;
            if (!keys.empty()) {
                catalog.solidFillBlock = findBestFrameMatch(
                    keys,
                    { 211, 1886, 467 },
                    { "d_square", "square_c", "block_c", "d_block", "211" },
                    { "spike", "saw", "portal", "trigger", "coin" }
                );
                catalog.innerDetailBlock = findBestFrameMatch(
                    keys,
                    { 467, 468, 211 },
                    { "d_grid", "d_tile", "d_square", "detail" },
                    { "spike", "saw", "portal", "trigger" }
                );
                catalog.bevelLine = findBestFrameMatch(
                    keys,
                    { 504, 1753, 505, 211 },
                    { "d_line", "rod", "edge", "outline", "plank" },
                    { "spike", "saw", "portal", "trigger", "glow" }
                );
                catalog.cornerBracket = findBestFrameMatch(
                    keys,
                    { 505, 504, 211 },
                    { "corner", "d_line", "rod" },
                    { "spike", "saw", "portal", "trigger" }
                );
                catalog.edgeGlow = findBestFrameMatch(
                    keys,
                    { 503, 1888, 1011 },
                    { "glow", "gradient" },
                    { "spike", "saw", "portal", "trigger" }
                );
                catalog.radialGlow = findBestFrameMatch(
                    keys,
                    { 1888, 1887, 503 },
                    { "glow_0", "circle", "glow" },
                    { "spike", "saw", "portal", "trigger", "line" }
                );
                catalog.gradientBlock = findBestFrameMatch(
                    keys,
                    { 503, 1011, 1888 },
                    { "gradient", "glow" },
                    { "spike", "saw", "portal", "trigger" }
                );
                catalog.starDeco = findBestFrameMatch(
                    keys,
                    { 1764, 1765, 1766, 914 },
                    { "star", "spark", "dot", "d_ball", "circle_02" },
                    { "spike", "saw", "portal", "trigger", "coin" }
                );
                catalog.sawDeco = findBestFrameMatch(
                    keys,
                    { 1705, 1706, 678, 88 },
                    { "d_gear", "gear", "saw" },
                    { "portal", "trigger" }
                );
                catalog.techGrid = findBestFrameMatch(
                    keys,
                    { 468, 469, 211 },
                    { "grid", "tech", "pixel", "d_square" },
                    { "spike", "saw", "portal", "trigger" }
                );

                log::info(
                    "AutoDeco ObjectCatalog resolved: fill={}, bevel={}, edgeGlow={}, radialGlow={}, star={}, saw={}",
                    catalog.solidFillBlock,
                    catalog.bevelLine,
                    catalog.edgeGlow,
                    catalog.radialGlow,
                    catalog.starDeco,
                    catalog.sawDeco
                );
            }
        }
    }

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
    if (p.color1 > 0) m_buf += fmt::format(",21,{}", p.color1);
    if (p.color2 > 0) m_buf += fmt::format(",22,{}", p.color2);
    if (p.zLayer != 0) m_buf += fmt::format(",24,{}", p.zLayer);
    if (p.zOrder != 0) m_buf += fmt::format(",25,{}", p.zOrder);
    if (std::abs(p.scale - 1.0f) > 0.01f) m_buf += fmt::format(",32,{:.3f}", p.scale);
    if (p.dontFade) m_buf += ",64,1";
    if (p.dontEnter) m_buf += ",67,1";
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
