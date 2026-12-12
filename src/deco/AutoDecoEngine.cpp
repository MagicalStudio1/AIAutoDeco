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

    StylePalette palette = (aiPlan && aiPlan->hasPaletteOverride)
        ? aiPlan->palette
        : preset.palette;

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

    // 2. Decorate solid blocks (base fill + inner pattern + exposed edges + edge glow)
    for (auto const& cell : layout.blocks) {
        uint32_t h = hashCoord(cell.gx, cell.gy, static_cast<int>(options.style));

        // Base colorable block fill (behind gameplay outline on B1)
        builder.addObject({
            .id = cat.solidFillBlock,
            .x = cell.x,
            .y = cell.y,
            .rotation = cell.isSlope ? cell.rotation : 0.f,
            .scale = cell.isSlope ? 0.72f : 0.96f,
            .color1 = CH_PRIMARY,
            .color2 = CH_SECONDARY,
            .zLayer = 3, // B1
            .zOrder = -4,
            .noTouch = true
        });

        // Inner detail layer (checker / tech grid / bevels)
        float innerChance = preset.detailFrequency * dMult;
        float roll = static_cast<float>(h % 100) / 100.f;

        if (!cell.isSlope && roll < innerChance) {
            bool useTech = preset.addInnerGrid || (options.style == DecoStyleId::Core);
            builder.addObject({
                .id = useTech ? cat.techGrid : cat.innerDetailBlock,
                .x = cell.x,
                .y = cell.y,
                .rotation = static_cast<float>((h % 4) * 90),
                .scale = useTech ? 0.78f : 0.56f,
                .color1 = CH_SECONDARY,
                .color2 = CH_ACCENT,
                .zLayer = 3, // B1
                .zOrder = -2,
                .noTouch = true
            });

            // Overdetail / Core extra inner dot or small rotating micro-gear
            if ((options.style == DecoStyleId::Core || options.style == DecoStyleId::CyberTech) && (h % 3 == 0)) {
                builder.addObject({
                    .id = cat.starDeco,
                    .x = cell.x,
                    .y = cell.y,
                    .scale = 0.35f,
                    .color1 = CH_ACCENT,
                    .zLayer = 3,
                    .zOrder = -1,
                    .noTouch = true
                });
            }
        }

        if (cell.isSlope) {
            if (options.addGlow) {
                builder.addObject({
                    .id = cat.radialGlow,
                    .x = cell.x,
                    .y = cell.y,
                    .scale = 0.85f * glowScaleMult,
                    .color1 = CH_GLOW,
                    .zLayer = -1, // B3
                    .zOrder = -2,
                    .noTouch = true
                });
            }
            continue;
        }

        // Exposed edges: crisp outline strip + optional bevel + directional glow
        auto emitEdge = [&](float ox, float oy, float rot, float glowRot) {
            builder.addObject({
                .id = cat.bevelLine,
                .x = cell.x + ox,
                .y = cell.y + oy,
                .rotation = rot,
                .scaleX = 0.98f,
                .scaleY = (options.style == DecoStyleId::Minimal) ? 0.45f : 0.72f,
                .color1 = CH_OUTLINE,
                .color2 = CH_ACCENT,
                .zLayer = 5, // T1
                .zOrder = 4,
                .noTouch = true
            });

            if (preset.addBevelLines && options.density != DecoDensity::Low) {
                builder.addObject({
                    .id = cat.bevelLine,
                    .x = cell.x + ox * 0.72f,
                    .y = cell.y + oy * 0.72f,
                    .rotation = rot,
                    .scaleX = 0.78f,
                    .scaleY = 0.32f,
                    .color1 = CH_ACCENT,
                    .zLayer = 5,
                    .zOrder = 2,
                    .noTouch = true
                });
            }

            if (options.addGlow) {
                builder.addObject({
                    .id = cat.edgeGlow,
                    .x = cell.x + ox * 1.15f,
                    .y = cell.y + oy * 1.15f,
                    .rotation = glowRot,
                    .scale = 0.80f * glowScaleMult,
                    .color1 = CH_GLOW,
                    .zLayer = -1, // B3
                    .zOrder = -3,
                    .noTouch = true
                });
            }
        };

        if (cell.exposedTop)    emitEdge(0.f,  13.5f, 0.f,   0.f);
        if (cell.exposedBottom) emitEdge(0.f, -13.5f, 180.f, 180.f);
        if (cell.exposedLeft)   emitEdge(-13.5f, 0.f, -90.f, -90.f);
        if (cell.exposedRight)  emitEdge( 13.5f, 0.f,  90.f,  90.f);

        // Corner brackets / accent dots on exposed outer corners
        if (preset.addCornerBrackets) {
            auto emitCorner = [&](float cx, float cy) {
                builder.addObject({
                    .id = cat.starDeco,
                    .x = cell.x + cx,
                    .y = cell.y + cy,
                    .scale = 0.28f,
                    .color1 = CH_ACCENT,
                    .zLayer = 5,
                    .zOrder = 6,
                    .noTouch = true
                });
            };
            if (cell.exposedTop && cell.exposedLeft)     emitCorner(-12.f,  12.f);
            if (cell.exposedTop && cell.exposedRight)    emitCorner( 12.f,  12.f);
            if (cell.exposedBottom && cell.exposedLeft)  emitCorner(-12.f, -12.f);
            if (cell.exposedBottom && cell.exposedRight) emitCorner( 12.f, -12.f);
        }
    }

    // 3. Cluster-level ambient glow & big structural silhouettes
    if (options.addGlow) {
        for (auto const& cl : layout.clusters) {
            float midX = (cl.minX + cl.maxX) * 0.5f;
            float midY = (cl.minY + cl.maxY) * 0.5f;
            float spanX = std::max(30.f, (cl.maxX - cl.minX) + 30.f);
            float spanY = std::max(30.f, (cl.maxY - cl.minY) + 30.f);

            if (cl.cellCount >= 3) {
                builder.addObject({
                    .id = cat.radialGlow,
                    .x = midX,
                    .y = midY,
                    .scaleX = std::clamp(spanX / 52.f, 1.0f, 4.5f) * glowScaleMult,
                    .scaleY = std::clamp(spanY / 52.f, 1.0f, 4.5f) * glowScaleMult,
                    .color1 = CH_GLOW,
                    .zLayer = -3, // B4
                    .zOrder = -5,
                    .noTouch = true
                });
            }

            // Optional decorative rotating saw/gear anchored behind large clusters
            if (preset.addSaws && cl.cellCount >= 4 && options.addAirDeco) {
                builder.addObject({
                    .id = cat.sawDeco,
                    .x = midX,
                    .y = midY,
                    .scale = std::clamp(0.95f * dMult, 0.7f, 1.6f),
                    .color1 = CH_SECONDARY,
                    .color2 = CH_ACCENT,
                    .zLayer = -3, // B4
                    .zOrder = -2,
                    .noTouch = true
                });
            }
        }
    }

    // 4. Hazard & Portal/Orb halos
    if (options.addGlow) {
        for (auto const& haz : layout.hazards) {
            builder.addObject({
                .id = cat.radialGlow,
                .x = haz.x,
                .y = haz.y,
                .scale = 0.75f * glowScaleMult,
                .color1 = CH_ACCENT,
                .zLayer = -1, // B3
                .zOrder = -1,
                .noTouch = true
            });
        }
        for (auto const& port : layout.portalsAndOrbs) {
            builder.addObject({
                .id = cat.radialGlow,
                .x = port.x,
                .y = port.y,
                .scale = 1.45f * glowScaleMult,
                .color1 = CH_GLOW,
                .zLayer = -3, // B4
                .zOrder = -1,
                .noTouch = true
            });
            builder.addObject({
                .id = cat.starDeco,
                .x = port.x,
                .y = port.y,
                .scale = 0.55f,
                .color1 = CH_ACCENT,
                .zLayer = -1,
                .zOrder = 0,
                .noTouch = true
            });
        }
    }

    // 5. Air & Background ambient deco (stars, gears, glow pillars)
    if (options.addAirDeco) {
        int stepGrid = (options.density == DecoDensity::High) ? 3 :
                       (options.density == DecoDensity::Low ? 6 : 4);

        int gxMin = static_cast<int>(std::floor((layout.minX - 60.f) / LayoutAnalyzer::GRID_SIZE));
        int gxMax = static_cast<int>(std::ceil((layout.maxX + 60.f) / LayoutAnalyzer::GRID_SIZE));
        int gyMin = static_cast<int>(std::floor((layout.minY - 60.f) / LayoutAnalyzer::GRID_SIZE));
        int gyMax = static_cast<int>(std::ceil((layout.maxY + 90.f) / LayoutAnalyzer::GRID_SIZE));

        // Guard against huge empty ranges on sparse full-level scans
        size_t airCount = 0;
        constexpr size_t MAX_AIR_ITEMS = 220;

        for (int gx = gxMin; gx <= gxMax && airCount < MAX_AIR_ITEMS; gx += stepGrid) {
            for (int gy = gyMin; gy <= gyMax && airCount < MAX_AIR_ITEMS; gy += stepGrid) {
                if (occupiedCells.count(LayoutAnalyzer::packGrid(gx, gy))) continue;

                uint32_t h = hashCoord(gx, gy, 991 + static_cast<int>(options.style));
                if ((h % 100) > static_cast<uint32_t>(38.f * dMult)) continue;

                float wx = gx * LayoutAnalyzer::GRID_SIZE + 15.f + static_cast<float>(static_cast<int>(h % 17) - 8);
                float wy = gy * LayoutAnalyzer::GRID_SIZE + 15.f + static_cast<float>(static_cast<int>((h >> 4) % 17) - 8);

                if (preset.addStars && (h % 3 != 0)) {
                    builder.addObject({
                        .id = cat.starDeco,
                        .x = wx,
                        .y = wy,
                        .rotation = static_cast<float>(h % 360),
                        .scale = 0.28f + 0.35f * static_cast<float>((h >> 8) % 10) / 10.f,
                        .color1 = (h % 2 == 0) ? CH_ACCENT : CH_GLOW,
                        .zLayer = -5, // B5
                        .zOrder = -3,
                        .noTouch = true
                    });
                    ++airCount;
                } else if (options.addGlow) {
                    builder.addObject({
                        .id = cat.radialGlow,
                        .x = wx,
                        .y = wy,
                        .scale = (1.1f + 0.8f * static_cast<float>((h >> 5) % 10) / 10.f) * glowScaleMult,
                        .color1 = CH_GLOW,
                        .zLayer = -5, // B5
                        .zOrder = -6,
                        .noTouch = true
                    });
                    ++airCount;
                }

                if (preset.addSaws && (h % 11 == 0)) {
                    builder.addObject({
                        .id = cat.sawDeco,
                        .x = wx,
                        .y = wy,
                        .scale = 0.65f,
                        .color1 = CH_SECONDARY,
                        .color2 = CH_ACCENT,
                        .zLayer = -5, // B5
                        .zOrder = -4,
                        .noTouch = true
                    });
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
            int objID = cat.resolveKind(aiObj.kind);
            int ch = mapColorSlot(aiObj.colorSlot);
            int zL = std::clamp(aiObj.zLayer, -5, 9);

            builder.addObject({
                .id = objID,
                .x = clampedX,
                .y = clampedY,
                .rotation = aiObj.rotation,
                .scale = std::clamp(aiObj.scale, 0.2f, 3.5f),
                .color1 = ch,
                .color2 = CH_ACCENT,
                .zLayer = zL,
                .zOrder = -2,
                .noTouch = true
            });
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
