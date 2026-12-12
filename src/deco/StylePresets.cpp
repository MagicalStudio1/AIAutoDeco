#include "StylePresets.hpp"

namespace autodeco {

std::vector<StylePreset> const& StylePresets::all() {
    static std::vector<StylePreset> presets = {
        {
            DecoStyleId::Modern,
            "Modern",
            "Modern Clean",
            "Khoi phang sac net, vien 2 mau, do bong nhe",
            StylePalette{
                .primaryBlock  = { { 36, 44, 68 }, false, 1.0f },
                .secondaryFill = { { 56, 72, 108 }, false, 0.85f },
                .outline       = { { 235, 244, 255 }, false, 1.0f },
                .glow          = { { 95, 210, 255 }, true, 0.45f },
                .accent        = { { 255, 130, 175 }, false, 0.90f },
                .bgTint        = { { 22, 28, 48 }, false, 1.0f }
            },
            1.0f, 0.55f, true, false, true, false, true, false
        },
        {
            DecoStyleId::NeonGlow,
            "NeonGlow",
            "Neon Glow",
            "Vien phat sang ruc ro, blending bloom & pulse",
            StylePalette{
                .primaryBlock  = { { 14, 14, 28 }, false, 1.0f },
                .secondaryFill = { { 28, 22, 58 }, false, 0.90f },
                .outline       = { { 0, 255, 235 }, false, 1.0f },
                .glow          = { { 0, 220, 255 }, true, 0.85f },
                .accent        = { { 255, 50, 210 }, true, 0.90f },
                .bgTint        = { { 10, 8, 24 }, false, 1.0f }
            },
            1.35f, 0.70f, true, true, true, false, true, true
        },
        {
            DecoStyleId::CyberTech,
            "CyberTech",
            "Cyber Tech",
            "Mach dien tu, luoi tech, banh rang & cyan/amber",
            StylePalette{
                .primaryBlock  = { { 18, 24, 30 }, false, 1.0f },
                .secondaryFill = { { 30, 48, 58 }, false, 0.90f },
                .outline       = { { 70, 245, 255 }, false, 1.0f },
                .glow          = { { 0, 210, 255 }, true, 0.65f },
                .accent        = { { 255, 185, 45 }, true, 0.95f },
                .bgTint        = { { 12, 18, 24 }, false, 1.0f }
            },
            1.15f, 0.80f, true, true, true, true, false, true
        },
        {
            DecoStyleId::Core,
            "Core",
            "Core / Overdetail",
            "Chi tiet day dac, banh rang co khi & nhieu lop",
            StylePalette{
                .primaryBlock  = { { 24, 20, 28 }, false, 1.0f },
                .secondaryFill = { { 54, 46, 66 }, false, 0.95f },
                .outline       = { { 215, 200, 245 }, false, 1.0f },
                .glow          = { { 165, 110, 255 }, true, 0.75f },
                .accent        = { { 255, 195, 95 }, true, 0.90f },
                .bgTint        = { { 16, 14, 22 }, false, 1.0f }
            },
            1.20f, 0.95f, true, true, true, true, true, true
        },
        {
            DecoStyleId::Synthwave,
            "Synthwave",
            "Synthwave / Retro",
            "Hoang hon tim hong, luoi neon thap nien 80",
            StylePalette{
                .primaryBlock  = { { 28, 12, 46 }, false, 1.0f },
                .secondaryFill = { { 68, 22, 92 }, false, 0.90f },
                .outline       = { { 255, 95, 195 }, false, 1.0f },
                .glow          = { { 255, 80, 175 }, true, 0.80f },
                .accent        = { { 255, 190, 65 }, true, 0.95f },
                .bgTint        = { { 24, 8, 40 }, false, 1.0f }
            },
            1.25f, 0.72f, true, true, true, false, true, true
        },
        {
            DecoStyleId::Crystal,
            "Crystal",
            "Crystal / Nature",
            "Ngoc luc bao phat quang, anh sang mem mai",
            StylePalette{
                .primaryBlock  = { { 14, 38, 40 }, false, 1.0f },
                .secondaryFill = { { 28, 76, 74 }, false, 0.88f },
                .outline       = { { 145, 255, 220 }, false, 1.0f },
                .glow          = { { 75, 255, 185 }, true, 0.75f },
                .accent        = { { 175, 235, 255 }, true, 0.85f },
                .bgTint        = { { 10, 28, 30 }, false, 1.0f }
            },
            1.30f, 0.65f, false, false, true, false, true, false
        },
        {
            DecoStyleId::Minimal,
            "Minimal",
            "Minimal Mono",
            "Toi gian trang den sang trong + 1 mau nhan",
            StylePalette{
                .primaryBlock  = { { 24, 24, 28 }, false, 1.0f },
                .secondaryFill = { { 42, 42, 48 }, false, 0.90f },
                .outline       = { { 242, 242, 245 }, false, 1.0f },
                .glow          = { { 255, 255, 255 }, true, 0.35f },
                .accent        = { { 95, 175, 255 }, true, 0.85f },
                .bgTint        = { { 16, 16, 20 }, false, 1.0f }
            },
            0.85f, 0.38f, true, false, false, false, false, false
        },
        {
            DecoStyleId::Crimson,
            "Crimson",
            "Hell / Crimson",
            "Do tham ruc lua, hao quang ac quy & pulse manh",
            StylePalette{
                .primaryBlock  = { { 22, 8, 12 }, false, 1.0f },
                .secondaryFill = { { 58, 14, 20 }, false, 0.92f },
                .outline       = { { 255, 55, 65 }, false, 1.0f },
                .glow          = { { 255, 40, 30 }, true, 0.90f },
                .accent        = { { 255, 145, 40 }, true, 0.95f },
                .bgTint        = { { 18, 4, 8 }, false, 1.0f }
            },
            1.40f, 0.85f, true, true, true, true, true, true
        }
    };
    return presets;
}

StylePreset const& StylePresets::get(DecoStyleId id) {
    auto const& list = all();
    size_t idx = static_cast<size_t>(id);
    if (idx >= list.size()) idx = 0;
    return list[idx];
}

DecoStyleId StylePresets::fromKey(std::string const& key) {
    auto const& list = all();
    for (auto const& p : list) {
        if (p.key == key) return p.id;
    }
    return DecoStyleId::Modern;
}

DecoDensity StylePresets::densityFromKey(std::string const& key) {
    if (key == "Low") return DecoDensity::Low;
    if (key == "High") return DecoDensity::High;
    return DecoDensity::Medium;
}

std::string StylePresets::densityToKey(DecoDensity d) {
    switch (d) {
        case DecoDensity::Low: return "Low";
        case DecoDensity::High: return "High";
        default: return "Medium";
    }
}

} // namespace autodeco
