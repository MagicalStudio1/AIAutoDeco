#include "AutoDecoEngine.hpp"
#include "ObjectCatalog.hpp"
#include <Geode/Geode.hpp>
#include <algorithm>
#include <cmath>
#include <fmt/format.h>
#include <unordered_set>

using namespace geode::prelude;

namespace autodeco {

namespace {
uint32_t hashCoord(int x, int y, int salt) {
    uint32_t h = static_cast<uint32_t>(x * 73856093) ^
                 static_cast<uint32_t>(y * 19349663) ^
                 static_cast<uint32_t>(salt * 83492791);
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    return h;
}

float densityFactor(DecoDensity d) {
    switch (d) {
        case DecoDensity::Low: return 0.55f;
        case DecoDensity::High: return 1.45f;
        default: return 1.0f;
    }
}

void setChannelColor(GJEffectManager* em, int channelID, ColorChannelDef const& def) {
    if (!em) return;
    if (auto* existing = em->getColorAction(channelID)) {
        existing->m_color = def.color;
        existing->m_fromColor = def.color;
        existing->m_toColor = def.color;
        existing->m_blending = def.blending;
        existing->m_fromOpacity = def.opacity;
        existing->m_toOpacity = def.opacity;
        existing->m_currentOpacity = def.opacity;
        em->updateColorAction(existing);
    } else if (auto* action = ColorAction::create(def.color, def.blending, 0)) {
        action->m_fromOpacity = def.opacity;
        action->m_toOpacity = def.opacity;
        action->m_currentOpacity = def.opacity;
        em->setColorAction(action, channelID);
    }
}

int mapColorSlot(int slot) {
    switch (slot) {
        case 0: return AutoDecoEngine::CH_PRIMARY;
        case 1: return AutoDecoEngine::CH_SECONDARY;
        case 2: return AutoDecoEngine::CH_OUTLINE;
        case 3: return AutoDecoEngine::CH_GLOW;
        default: return AutoDecoEngine::CH_ACCENT;
    }
}
} // namespace

void AutoDecoEngine::setChannel(LevelEditorLayer* lel, int channel, ccColor3B color) {
    if (!lel || !lel->m_effectManager) return;
    ColorChannelDef def;
    def.color = color;
    setChannelColor(lel->m_effectManager, channel, def);
    lel->updateLevelColors();
}

void AutoDecoEngine::applyPaletteToEditor(LevelEditorLayer* lel, StylePalette const& palette) {
    if (!lel || !lel->m_effectManager) return;
    setChannelColor(lel->m_effectManager, CH_PRIMARY, palette.primaryBlock);
    setChannelColor(lel->m_effectManager, CH_SECONDARY, palette.secondaryFill);
    setChannelColor(lel->m_effectManager, CH_OUTLINE, palette.outline);
    setChannelColor(lel->m_effectManager, CH_GLOW, palette.glow);
    setChannelColor(lel->m_effectManager, CH_ACCENT, palette.accent);
    lel->updateLevelColors();
}

DecoBuildResult AutoDecoEngine::buildAndApply(
    LevelEditorLayer* lel,
    EditorUI* ui,
    AnalyzedLayout const& layout,
    DecoOptions const& options,
    std::optional<AIDecoPlan> const& aiPlan
) {
    DecoBuildResult res;
    if (!lel || !layout.valid) {
        res.message = "Khong tim thay block/object hop le de deco!";
        return res;
    }

    auto const& preset = StylePresets::get(options.style);
    auto const& cat = ObjectCatalog::get();

    StylePalette palette = options.customPalette
        ? *options.customPalette
        : ((aiPlan && aiPlan->hasPaletteOverride) ? aiPlan->palette : preset.palette);

    float dMult = densityFactor(options.density);
    float glowScaleMult = preset.glowScale;
    if (aiPlan) {
        dMult *= std::clamp(aiPlan->densityMultiplier, 0.5f, 1.8f);
        glowScaleMult *= std::clamp(aiPlan->glowIntensity, 0.5f, 1.8f);
    }

    if (options.updateColorChannels) {
        applyPaletteToEditor(lel, palette);
    }

    ObjectStringBuilder builder;

    // 1. Place Color & Pulse triggers at start of selection / level
    if (options.addTriggers) {
        float trigX = std::max(15.f, layout.minX - 45.f);
        float baseTrigY = layout.maxY + 120.f;

        auto emitChannelTrigger = [&](int ch, ColorChannelDef const& def, float yOffset) {
            builder.addColorTrigger(
                trigX, baseTrigY + yOffset, ch,
                def.color.r, def.color.g, def.color.b,
                0.25f, def.opacity, def.blending
            );
        };

        emitChannelTrigger(CH_PRIMARY, palette.primaryBlock, 0.f);
        emitChannelTrigger(CH_SECONDARY, palette.secondaryFill, 30.f);
        emitChannelTrigger(CH_OUTLINE, palette.outline, 60.f);
        emitChannelTrigger(CH_GLOW, palette.glow, 90.f);
        emitChannelTrigger(CH_ACCENT, palette.accent, 120.f);

        if (preset.pulseSync || options.style == DecoStyleId::NeonGlow || options.style == DecoStyleId::Crimson) {
            float span = std::max(120.f, layout.maxX - layout.minX);
            float step = (options.density == DecoDensity::High) ? 180.f : 270.f;
            for (float px = layout.minX; px <= layout.maxX; px += step) {
                builder.addPulseTrigger(
                    px, baseTrigY + 150.f, CH_GLOW,
                    palette.accent.color.r, palette.accent.color.g, palette.accent.color.b,
                    0.04f, 0.06f, 0.32f
                );
                if (span < 200.f) break;
            }
        }
    }

    // Track occupied block coordinates so air deco never collides with solid blocks
    std::unordered_set<int64_t> occupiedCells;
    occupiedCells.reserve(layout.blocks.size());
    for (auto const& cell : layout.blocks) {
        occupiedCells.insert(LayoutAnalyzer::packGrid(cell.gx, cell.gy));
    }

    // Every shape is the basic 30x30 block, stretched/rotated/recolored.
    auto shape = [&](float x, float y, float w, float h, float rot, int ch, int ch2, int z, int zo) {
        builder.addObject({
            .id = cat.solidFillBlock,
            .x = x,
            .y = y,
            .rotation = rot,
            .scaleX = w / 30.f,
            .scaleY = h / 30.f,
            .color1 = ch,
            .color2 = ch2,
            .zLayer = z,
            .zOrder = zo,
            .noTouch = true
        });
    };
    auto diamond = [&](float x, float y, float size, int ch, int z, int zo) {
        shape(x, y, size, size, 45.f, ch, ch, z, zo);
    };

    float edgeT = (options.style == DecoStyleId::Minimal) ? 2.5f : 4.f;
    float glowT1 = 9.f * glowScaleMult;
    float glowT2 = 22.f * glowScaleMult;

    // 2. Solid blocks: flat tile panel + crisp outline + inner bevel + outward glow
    for (auto const& cell : layout.blocks) {
        uint32_t h = hashCoord(cell.gx, cell.gy, static_cast<int>(options.style));

        if (cell.isSlope) {
            if (options.addGlow) diamond(cell.x, cell.y, 26.f * glowScaleMult, CH_GLOW, -1, -2);
            continue;
        }

        // Tile panel over the original block (inset so the grid stays visible)
        shape(cell.x, cell.y, 27.f, 27.f, 0.f, CH_PRIMARY, CH_PRIMARY, 5, -2);

        // Inner detail: small diamond or tech square in the tile center
        float innerChance = std::min(1.f, preset.detailFrequency * dMult);
        float roll = static_cast<float>(h % 100) / 100.f;
        if (roll < innerChance) {
            bool useTech = preset.addInnerGrid || (options.style == DecoStyleId::Core);
            if (useTech) {
                shape(cell.x, cell.y, 14.f, 14.f, 0.f, CH_SECONDARY, CH_SECONDARY, 5, -1);
                shape(cell.x, cell.y, 6.f, 6.f, 0.f, CH_ACCENT, CH_ACCENT, 5, 0);
            } else {
                diamond(cell.x, cell.y, 12.f, CH_SECONDARY, 5, -1);
            }
        }

        struct Face { int nx; int ny; bool exposed; };
        Face faces[4] = {
            {0,  1, cell.exposedTop},
            {0, -1, cell.exposedBottom},
            {-1, 0, cell.exposedLeft},
            {1,  0, cell.exposedRight},
        };

        for (auto const& f : faces) {
            if (!f.exposed) continue;
            bool horiz = (f.ny != 0);
            float nx = static_cast<float>(f.nx);
            float ny = static_cast<float>(f.ny);

            // Crisp outline along the edge
            float oOff = 15.f - edgeT * 0.5f;
            shape(cell.x + nx * oOff, cell.y + ny * oOff,
                  horiz ? 30.f : edgeT, horiz ? edgeT : 30.f, 0.f,
                  CH_OUTLINE, CH_OUTLINE, 5, 4);

            // Thin accent bevel just inside the outline
            if (preset.addBevelLines && options.density != DecoDensity::Low) {
                float bOff = 15.f - edgeT - 2.f;
                shape(cell.x + nx * bOff, cell.y + ny * bOff,
                      horiz ? 22.f : 1.5f, horiz ? 1.5f : 22.f, 0.f,
                      CH_ACCENT, CH_ACCENT, 5, 3);
            }

            // Outward glow (two layers = soft falloff)
            if (options.addGlow) {
                shape(cell.x + nx * (15.f + glowT1 * 0.5f), cell.y + ny * (15.f + glowT1 * 0.5f),
                      horiz ? 30.f : glowT1, horiz ? glowT1 : 30.f, 0.f,
                      CH_GLOW, CH_GLOW, -1, -3);
                shape(cell.x + nx * (15.f + glowT2 * 0.5f), cell.y + ny * (15.f + glowT2 * 0.5f),
                      horiz ? 30.f : glowT2, horiz ? glowT2 : 30.f, 0.f,
                      CH_GLOW, CH_GLOW, -3, -4);
            }
        }

        // Accent dots on exposed outer corners
        if (preset.addCornerBrackets) {
            auto corner = [&](float cx, float cy) {
                diamond(cell.x + cx, cell.y + cy, 7.f, CH_ACCENT, 5, 6);
            };
            if (cell.exposedTop && cell.exposedLeft)     corner(-14.f,  14.f);
            if (cell.exposedTop && cell.exposedRight)    corner( 14.f,  14.f);
            if (cell.exposedBottom && cell.exposedLeft)  corner(-14.f, -14.f);
            if (cell.exposedBottom && cell.exposedRight) corner( 14.f, -14.f);
        }
    }

    // 3. Cluster accents: soft backdrop tint + corner markers behind large platforms
    if (options.addGlow) {
        for (auto const& cl : layout.clusters) {
            if (cl.cellCount < 4) continue;
            float midX = (cl.minX + cl.maxX) * 0.5f;
            float midY = (cl.minY + cl.maxY) * 0.5f;
            if (preset.addSaws && options.addAirDeco) {
                shape(midX, midY, 46.f * dMult, 46.f * dMult, 45.f, CH_SECONDARY, CH_ACCENT, -3, -2);
            }
        }
    }

    // 4. Hazard & portal/orb halos
    if (options.addGlow) {
        for (auto const& haz : layout.hazards) {
            diamond(haz.x, haz.y, 34.f * glowScaleMult, CH_ACCENT, -1, -1);
        }
        for (auto const& port : layout.portalsAndOrbs) {
            diamond(port.x, port.y, 56.f * glowScaleMult, CH_GLOW, -3, -1);
            diamond(port.x, port.y, 28.f * glowScaleMult, CH_ACCENT, -1, 0);
        }
    }

    // 5. Air & background ambient deco (sparkles, soft diamonds)
    if (options.addAirDeco) {
        int stepGrid = (options.density == DecoDensity::High) ? 3 :
                       (options.density == DecoDensity::Low ? 6 : 4);

        int gxMin = static_cast<int>(std::floor((layout.minX - 60.f) / LayoutAnalyzer::GRID_SIZE));
        int gxMax = static_cast<int>(std::ceil((layout.maxX + 60.f) / LayoutAnalyzer::GRID_SIZE));
        int gyMin = static_cast<int>(std::floor((layout.minY - 60.f) / LayoutAnalyzer::GRID_SIZE));
        int gyMax = static_cast<int>(std::ceil((layout.maxY + 90.f) / LayoutAnalyzer::GRID_SIZE));

        size_t airCount = 0;
        constexpr size_t MAX_AIR_ITEMS = 220;

        for (int gx = gxMin; gx <= gxMax && airCount < MAX_AIR_ITEMS; gx += stepGrid) {
            for (int gy = gyMin; gy <= gyMax && airCount < MAX_AIR_ITEMS; gy += stepGrid) {
                if (occupiedCells.count(LayoutAnalyzer::packGrid(gx, gy))) continue;

                uint32_t h = hashCoord(gx, gy, 991 + static_cast<int>(options.style));
                if ((h % 100) > static_cast<uint32_t>(38.f * dMult)) continue;

                float wx = gx * LayoutAnalyzer::GRID_SIZE + 15.f + static_cast<float>(static_cast<int>(h % 17) - 8);
                float wy = gy * LayoutAnalyzer::GRID_SIZE + 15.f + static_cast<float>(static_cast<int>((h >> 4) % 17) - 8);
                if (wy < 15.f) continue;

                float rnd = static_cast<float>((h >> 8) % 10) / 10.f;

                if (preset.addStars && (h % 3 != 0)) {
                    diamond(wx, wy, 6.f + 10.f * rnd, (h % 2 == 0) ? CH_ACCENT : CH_GLOW, -5, -3);
                    ++airCount;
                } else if (options.addGlow) {
                    diamond(wx, wy, (26.f + 26.f * rnd) * glowScaleMult, CH_GLOW, -5, -6);
                    ++airCount;
                }

                if (preset.addSaws && (h % 11 == 0)) {
                    shape(wx, wy, 22.f, 22.f, static_cast<float>(h % 45), CH_SECONDARY, CH_ACCENT, -5, -4);
                    ++airCount;
                }
            }
        }
    }

    // 6. Merge Cloud AI custom object placements (validated & bounded)
    if (aiPlan) {
        float pad = 180.f;
        for (auto const& aiObj : aiPlan->extraObjects) {
            float clampedX = std::clamp(aiObj.x, layout.minX - pad, layout.maxX + pad);
            float clampedY = std::clamp(aiObj.y, std::max(15.f, layout.minY - pad), layout.maxY + pad);
            int ch = mapColorSlot(aiObj.colorSlot);
            int zL = std::clamp(aiObj.zLayer, -5, 9);
            float sc = std::clamp(aiObj.scale, 0.2f, 3.5f);

            float w = 30.f * sc, hgt = 30.f * sc, rot = aiObj.rotation;
            if (aiObj.kind == "glow") { w = hgt = 34.f * sc; rot += 45.f; }
            else if (aiObj.kind == "star" || aiObj.kind == "orb") { w = hgt = 10.f * sc; rot += 45.f; }
            else if (aiObj.kind == "line") { w = 60.f * sc; hgt = 3.f; }
            else if (aiObj.kind == "gear" || aiObj.kind == "saw") { w = hgt = 24.f * sc; rot += 45.f; }

            shape(clampedX, clampedY, w, hgt, rot, ch, ch, zL, -2);
        }
    }

    if (builder.empty()) {
        res.message = "Khong co object deco nao duoc tao!";
        return res;
    }

    std::string rawObjects = builder.str();
    auto* created = lel->createObjectsFromString(rawObjects, true, true);
    if (!created || created->count() == 0) {
        res.message = "Loi khi them object vao LevelEditorLayer!";
        return res;
    }

    // Register a single grouped Undo entry so the user can revert everything in 1 tap
    if (auto* undoObj = UndoObject::createWithArray(created, UndoCommand::Paste)) {
        lel->addToUndoList(undoObj, false);
    }

    lel->updateObjectColors(created);
    if (ui) {
        ui->deselectAll();
        ui->selectObjects(created, true);
        ui->updateButtons();
        ui->updateObjectInfoLabel();
    }

    res.success = true;
    res.objectsCreated = created->count();
    res.message = fmt::format("Da tao {} object deco ({})!", res.objectsCreated, preset.displayName);
    return res;
}

} // namespace autodeco
