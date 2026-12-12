#include "LayoutAnalyzer.hpp"
#include <algorithm>
#include <cmath>
#include <fmt/format.h>
#include <matjson.hpp>
#include <queue>
#include <unordered_set>

using namespace geode::prelude;

namespace autodeco {

int64_t LayoutAnalyzer::packGrid(int gx, int gy) {
    return (static_cast<int64_t>(gx) << 32) | static_cast<uint32_t>(gy);
}

namespace {
bool isHazardType(GameObjectType t) {
    return t == GameObjectType::Hazard || t == GameObjectType::AnimatedHazard;
}

bool isInteractiveType(GameObjectType t) {
    switch (t) {
        case GameObjectType::InverseGravityPortal:
        case GameObjectType::NormalGravityPortal:
        case GameObjectType::ShipPortal:
        case GameObjectType::CubePortal:
        case GameObjectType::YellowJumpPad:
        case GameObjectType::PinkJumpPad:
        case GameObjectType::GravityPad:
        case GameObjectType::YellowJumpRing:
        case GameObjectType::PinkJumpRing:
        case GameObjectType::GravityRing:
        case GameObjectType::InverseMirrorPortal:
        case GameObjectType::NormalMirrorPortal:
        case GameObjectType::BallPortal:
        case GameObjectType::RegularSizePortal:
        case GameObjectType::MiniSizePortal:
        case GameObjectType::UfoPortal:
        case GameObjectType::DualPortal:
        case GameObjectType::SoloPortal:
        case GameObjectType::WavePortal:
        case GameObjectType::RobotPortal:
        case GameObjectType::TeleportPortal:
        case GameObjectType::GreenRing:
        case GameObjectType::DropRing:
        case GameObjectType::SpiderPortal:
        case GameObjectType::RedJumpPad:
        case GameObjectType::RedJumpRing:
        case GameObjectType::CustomRing:
        case GameObjectType::DashRing:
        case GameObjectType::GravityDashRing:
        case GameObjectType::SwingPortal:
        case GameObjectType::GravityTogglePortal:
        case GameObjectType::SpiderOrb:
        case GameObjectType::SpiderPad:
        case GameObjectType::TeleportOrb:
            return true;
        default:
            return false;
    }
}
} // namespace

AnalyzedLayout LayoutAnalyzer::analyze(LevelEditorLayer* lel, EditorUI* ui, bool selectedOnly) {
    AnalyzedLayout layout;
    if (!lel) return layout;

    cocos2d::CCArray* sourceArr = nullptr;
    if (selectedOnly && ui) {
        sourceArr = ui->getSelectedObjects();
    }
    if (!sourceArr || sourceArr->count() == 0) {
        if (selectedOnly) {
            return layout;
        }
        sourceArr = lel->m_objects;
    }
    if (!sourceArr || sourceArr->count() == 0) return layout;

    std::unordered_map<int64_t, size_t> cellIndexMap;
    bool hasBounds = false;

    auto expandBounds = [&](float x, float y) {
        if (!hasBounds) {
            layout.minX = layout.maxX = x;
            layout.minY = layout.maxY = y;
            hasBounds = true;
        } else {
            layout.minX = std::min(layout.minX, x);
            layout.maxX = std::max(layout.maxX, x);
            layout.minY = std::min(layout.minY, y);
            layout.maxY = std::max(layout.maxY, y);
        }
    };

    for (auto* obj : CCArrayExt<GameObject*>(sourceArr)) {
        if (!obj) continue;
        if (obj->m_isTrigger || obj->m_isDecoration || obj->m_isDecoration2) continue;

        auto type = obj->getType();
        if (type == GameObjectType::Decoration || type == GameObjectType::Special) continue;

        auto pos = obj->getPosition();
        // Skip off-map / trigger-bar items below ground if absurdly low
        if (pos.y < -150.f) continue;

        ++layout.sourceObjectCount;
        expandBounds(pos.x, pos.y);

        if (type == GameObjectType::Solid || type == GameObjectType::Breakable || type == GameObjectType::Slope) {
            int gx = static_cast<int>(std::floor(pos.x / GRID_SIZE));
            int gy = static_cast<int>(std::floor(pos.y / GRID_SIZE));
            int64_t key = packGrid(gx, gy);

            if (cellIndexMap.find(key) == cellIndexMap.end()) {
                BlockCell cell;
                cell.gx = gx;
                cell.gy = gy;
                cell.x = pos.x;
                cell.y = pos.y;
                cell.isSlope = (type == GameObjectType::Slope);
                cell.rotation = obj->getRotation();
                cellIndexMap[key] = layout.blocks.size();
                layout.blocks.push_back(cell);
            }
        } else if (isHazardType(type)) {
            layout.hazards.push_back({
                pos.x, pos.y, obj->m_objectID, obj->getRotation(), obj->m_scaleX
            });
        } else if (isInteractiveType(type)) {
            layout.portalsAndOrbs.push_back({
                pos.x, pos.y, obj->m_objectID, obj->getRotation(), obj->m_scaleX
            });
        }
    }

    // Determine exposed faces on non-slope solid blocks
    for (auto& cell : layout.blocks) {
        if (cell.isSlope) {
            cell.exposedTop = true;
            cell.exposedBottom = true;
            cell.exposedLeft = true;
            cell.exposedRight = true;
            continue;
        }
        auto hasSolidAt = [&](int gx, int gy) {
            auto it = cellIndexMap.find(packGrid(gx, gy));
            return it != cellIndexMap.end() && !layout.blocks[it->second].isSlope;
        };
        cell.exposedTop    = !hasSolidAt(cell.gx, cell.gy + 1);
        cell.exposedBottom = !hasSolidAt(cell.gx, cell.gy - 1);
        cell.exposedLeft   = !hasSolidAt(cell.gx - 1, cell.gy);
        cell.exposedRight  = !hasSolidAt(cell.gx + 1, cell.gy);
    }

    // Connected component clustering for clean AI summary & cluster-level deco
    std::unordered_set<int64_t> visited;
    constexpr int dirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};

    for (auto const& cell : layout.blocks) {
        int64_t startKey = packGrid(cell.gx, cell.gy);
        if (visited.count(startKey)) continue;

        PlatformCluster cluster;
        cluster.minGx = cluster.maxGx = cell.gx;
        cluster.minGy = cluster.maxGy = cell.gy;
        cluster.minX = cluster.maxX = cell.x;
        cluster.minY = cluster.maxY = cell.y;

        std::queue<std::pair<int, int>> q;
        q.push({cell.gx, cell.gy});
        visited.insert(startKey);

        while (!q.empty()) {
            auto [cx, cy] = q.front();
            q.pop();

            auto it = cellIndexMap.find(packGrid(cx, cy));
            if (it == cellIndexMap.end()) continue;
            auto const& c = layout.blocks[it->second];

            cluster.minGx = std::min(cluster.minGx, c.gx);
            cluster.maxGx = std::max(cluster.maxGx, c.gx);
            cluster.minGy = std::min(cluster.minGy, c.gy);
            cluster.maxGy = std::max(cluster.maxGy, c.gy);
            cluster.minX = std::min(cluster.minX, c.x);
            cluster.maxX = std::max(cluster.maxX, c.x);
            cluster.minY = std::min(cluster.minY, c.y);
            cluster.maxY = std::max(cluster.maxY, c.y);
            ++cluster.cellCount;

            for (auto const& d : dirs) {
                int nx = cx + d[0];
                int ny = cy + d[1];
                int64_t nKey = packGrid(nx, ny);
                if (!visited.count(nKey) && cellIndexMap.count(nKey)) {
                    visited.insert(nKey);
                    q.push({nx, ny});
                }
            }
        }
        layout.clusters.push_back(cluster);
    }

    layout.valid = hasBounds && (!layout.blocks.empty() || !layout.hazards.empty() || !layout.portalsAndOrbs.empty());
    return layout;
}

std::string AnalyzedLayout::serializeForAI() const {
    matjson::Value root = matjson::Value::object();

    matjson::Value bounds = matjson::Value::object();
    bounds["minX"] = std::round(minX);
    bounds["maxX"] = std::round(maxX);
    bounds["minY"] = std::round(minY);
    bounds["maxY"] = std::round(maxY);
    root["bounds"] = bounds;
    root["blockCount"] = static_cast<int>(blocks.size());
    root["hazardCount"] = static_cast<int>(hazards.size());
    root["portalOrOrbCount"] = static_cast<int>(portalsAndOrbs.size());

    std::vector<matjson::Value> clusterArr;
    size_t maxClusters = std::min<size_t>(clusters.size(), 24);
    for (size_t i = 0; i < maxClusters; ++i) {
        auto const& cl = clusters[i];
        matjson::Value c = matjson::Value::object();
        c["x1"] = std::round(cl.minX);
        c["y1"] = std::round(cl.minY);
        c["x2"] = std::round(cl.maxX);
        c["y2"] = std::round(cl.maxY);
        c["blocks"] = cl.cellCount;
        clusterArr.push_back(c);
    }
    root["platforms"] = clusterArr;

    std::vector<matjson::Value> hazArr;
    size_t maxHaz = std::min<size_t>(hazards.size(), 20);
    for (size_t i = 0; i < maxHaz; ++i) {
        matjson::Value h = matjson::Value::object();
        h["x"] = std::round(hazards[i].x);
        h["y"] = std::round(hazards[i].y);
        hazArr.push_back(h);
    }
    root["hazards"] = hazArr;

    std::vector<matjson::Value> portArr;
    size_t maxPort = std::min<size_t>(portalsAndOrbs.size(), 16);
    for (size_t i = 0; i < maxPort; ++i) {
        matjson::Value p = matjson::Value::object();
        p["x"] = std::round(portalsAndOrbs[i].x);
        p["y"] = std::round(portalsAndOrbs[i].y);
        portArr.push_back(p);
    }
    root["portalsAndOrbs"] = portArr;

    return root.dump(matjson::NO_INDENTATION);
}

} // namespace autodeco
