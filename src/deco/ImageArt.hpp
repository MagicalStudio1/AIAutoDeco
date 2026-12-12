#pragma once

#include <Geode/Geode.hpp>
#include <string>
#include <vector>

namespace autodeco {

struct PixelArtOptions {
    int cols = 32;          // horizontal resolution in cells
    int colors = 6;         // palette size after quantization
    float cellPx = 6.f;     // world units per cell
    int firstChannel = 101; // first color channel used for the palette
};

struct PixelArtResult {
    bool ok = false;
    std::string error;
    size_t objectCount = 0;
    std::string objectString;
    std::vector<cocos2d::ccColor3B> palette; // palette[i] -> channel firstChannel + i
};

/// Turns a decoded image into merged rectangles built from the basic block.
/// (centerX, centerY) is the world position of the art's center.
PixelArtResult buildPixelArt(
    cocos2d::CCImage* img,
    PixelArtOptions const& opt,
    float centerX,
    float centerY,
    bool addTriggers
);

} // namespace autodeco
