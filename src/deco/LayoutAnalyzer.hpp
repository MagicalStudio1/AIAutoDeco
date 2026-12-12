#pragma once

#include <Geode/Geode.hpp>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace autodeco {

struct BlockCell {
    int gx = 0;
    int gy = 0;
    float x = 0.f;
    float y = 0.f;
    bool isSlope = false;
    float rotation = 0.f;
    bool exposedTop = false;
    bool exposedBottom = false;
    bool exposedLeft = false;
    bool exposedRight = false;
};

struct PointItem {
    float x = 0.f;
    float y = 0.f;
    int objectID = 0;
    float rotation = 0.f;
    float scale = 1.0f;
};

struct PlatformCluster {
    int minGx = 0;
    int maxGx = 0;
    int minGy = 0;
    int maxGy = 0;
    float minX = 0.f;
    float maxX = 0.f;
    float minY = 0.f;
    float maxY = 0.f;
    int cellCount = 0;
};

struct AnalyzedLayout {
    std::vector<BlockCell> blocks;
    std::vector<PointItem> hazards;
    std::vector<PointItem> portalsAndOrbs;
    std::vector<PlatformCluster> clusters;

    float minX = 0.f;
    float maxX = 0.f;
    float minY = 0.f;
    float maxY = 0.f;
    int sourceObjectCount = 0;
    bool valid = false;

    std::string serializeForAI() const;
};

class LayoutAnalyzer {
public:
    static constexpr float GRID_SIZE = 30.0f;

    static int64_t packGrid(int gx, int gy);
    static AnalyzedLayout analyze(LevelEditorLayer* lel, EditorUI* ui, bool selectedOnly);
};

} // namespace autodeco
