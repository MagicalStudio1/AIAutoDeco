#pragma once

#include <Geode/Geode.hpp>
#include <string>
#include <vector>

namespace autodeco {

struct PixelArtOptions {
    int cols = 128;          // horizontal resolution in cells
    int step = 8;            // color quantization step per channel (1 = exact, larger = fewer objects)
    float artWidth = 600.f;  // total width of the pasted art in world units (30 = 1 block)
    int baseChannel = 1011;  // GD's special white channel; per-object HSV produces the real color
};

struct PixelArtResult {
    bool ok = false;
    std::string error;
    size_t objectCount = 0;
    std::string objectString;
};

struct RectCell { int x, y, w, h, key; };

/// Greedy merge of equal-colored neighbours (key -1 = empty).
std::vector<RectCell> mergeRects(std::vector<int> const& key, int cols, int rows);

/// Builds objects from a packed-RGB grid, centered on (cx, cy).
PixelArtResult buildFromKeys(
    std::vector<int> const& key, int cols, int rows,
    float artWidth, int baseChannel, float cx, float cy
);

/// Pastes an image into the level as flat colored squares (object 211), merging equal-colored
/// neighbours into rectangles. (centerX, centerY) is the art's world center.
PixelArtResult buildPixelArt(
    cocos2d::CCImage* img,
    PixelArtOptions const& opt,
    float centerX,
    float centerY
);

} // namespace autodeco
