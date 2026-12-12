#pragma once

#include <Geode/Geode.hpp>
#include <string>

namespace autodeco {

struct PixelArtOptions {
    int cols = 64;           // horizontal resolution in cells
    int step = 8;            // color quantization step per channel (smaller = more exact, more objects)
    float cellPx = 7.5f;     // world units per cell (7.5 = 1/4 block)
    int baseChannel = 100;   // color channel set to pure red; per-object HSV produces the real color
};

struct PixelArtResult {
    bool ok = false;
    std::string error;
    size_t objectCount = 0;
    std::string objectString;
};

/// Pastes an image into the level as flat colored squares (object 211), merging equal-colored
/// neighbours into rectangles. (centerX, centerY) is the art's world center.
PixelArtResult buildPixelArt(
    cocos2d::CCImage* img,
    PixelArtOptions const& opt,
    float centerX,
    float centerY
);

} // namespace autodeco
