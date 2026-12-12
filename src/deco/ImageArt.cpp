#include "ImageArt.hpp"
#include "ObjectCatalog.hpp"
#include <algorithm>
#include <cmath>

using namespace geode::prelude;

namespace autodeco {

namespace {
// GD HSV string for a WHITE base color (channel 1011): hue shift = target hue,
// saturation is ADDED (flag 1) so white gains the target saturation, value is a multiplier.
std::string hsvForRgb(int ri, int gi, int bi) {
    float r = ri / 255.f, g = gi / 255.f, b = bi / 255.f;
    float mx = std::max({r, g, b});
    float mn = std::min({r, g, b});
    float df = mx - mn;
    float h = 0.f;
    if (df > 1e-6f) {
        if (mx == r) h = std::fmod(60.f * ((g - b) / df) + 360.f, 360.f);
        else if (mx == g) h = std::fmod(60.f * ((b - r) / df) + 120.f, 360.f);
        else h = std::fmod(60.f * ((r - g) / df) + 240.f, 360.f);
    }
    float s = (mx <= 0.f) ? 0.f : df / mx;
    return fmt::format("{}a{:.3f}a{:.3f}a1a0", static_cast<int>(std::lround(h)), s, mx);
}
} // namespace

PixelArtResult buildPixelArt(CCImage* img, PixelArtOptions const& opt, float cx, float cy) {
    PixelArtResult res;
    if (!img || !img->getData()) {
        res.error = "Khong doc duoc du lieu anh.";
        return res;
    }

    int srcW = img->getWidth();
    int srcH = img->getHeight();
    if (srcW <= 0 || srcH <= 0) {
        res.error = "Anh khong hop le.";
        return res;
    }
    int bpp = img->hasAlpha() ? 4 : 3;
    unsigned char const* data = img->getData();

    int cols = std::clamp(opt.cols, 8, 640);
    int rows = std::clamp(static_cast<int>(std::lround(static_cast<float>(srcH) * cols / srcW)), 1, 640);
    int step = std::clamp(opt.step, 1, 64);

    // 1. Box-average downscale, then quantize to a packed RGB key (-1 = transparent)
    std::vector<int> key(static_cast<size_t>(cols) * rows, -1);
    for (int ry = 0; ry < rows; ++ry) {
        int y0 = ry * srcH / rows;
        int y1 = std::max(y0 + 1, (ry + 1) * srcH / rows);
        for (int rx = 0; rx < cols; ++rx) {
            int x0 = rx * srcW / cols;
            int x1 = std::max(x0 + 1, (rx + 1) * srcW / cols);
            float r = 0, g = 0, b = 0, a = 0;
            int n = 0;
            for (int y = y0; y < y1 && y < srcH; ++y) {
                for (int x = x0; x < x1 && x < srcW; ++x) {
                    unsigned char const* px = data + (static_cast<size_t>(y) * srcW + x) * bpp;
                    r += px[0]; g += px[1]; b += px[2];
                    a += bpp == 4 ? px[3] : 255.f;
                    ++n;
                }
            }
            if (n == 0 || a / n < 110.f) continue;
            auto q = [&](float v) {
                int c = static_cast<int>(std::lround(v / n / step)) * step;
                return std::clamp(c, 0, 255);
            };
            key[static_cast<size_t>(ry) * cols + rx] = (q(r) << 16) | (q(g) << 8) | q(b);
        }
    }

    return buildFromKeys(key, cols, rows, opt.artWidth, opt.baseChannel, cx, cy);
}

std::vector<RectCell> mergeRects(std::vector<int> const& key, int cols, int rows) {
    std::vector<RectCell> out;
    std::vector<bool> used(key.size(), false);
    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < cols; ++x) {
            size_t i = static_cast<size_t>(y) * cols + x;
            if (used[i] || key[i] < 0) continue;
            int k = key[i];

            int w = 1;
            while (x + w < cols && !used[i + w] && key[i + w] == k) ++w;

            int h = 1;
            bool grow = true;
            while (grow && y + h < rows) {
                for (int dx = 0; dx < w; ++dx) {
                    size_t j = static_cast<size_t>(y + h) * cols + x + dx;
                    if (used[j] || key[j] != k) { grow = false; break; }
                }
                if (grow) ++h;
            }
            for (int dy = 0; dy < h; ++dy)
                for (int dx = 0; dx < w; ++dx)
                    used[static_cast<size_t>(y + dy) * cols + x + dx] = true;
            out.push_back({x, y, w, h, k});
        }
    }
    return out;
}

PixelArtResult buildFromKeys(
    std::vector<int> const& key, int cols, int rows,
    float artWidth, int baseChannel, float cx, float cy
) {
    PixelArtResult res;
    ObjectStringBuilder builder;
    float cp = artWidth / static_cast<float>(cols);
    int solidId = ObjectCatalog::get().solidFillBlock;

    for (auto const& r : mergeRects(key, cols, rows)) {
        float px = cx + (r.x + r.w * 0.5f - cols * 0.5f) * cp;
        float py = cy + (rows * 0.5f - (r.y + r.h * 0.5f)) * cp;
        builder.addObject({
            .id = solidId,
            .x = px,
            .y = py,
            .scaleX = (r.w * cp + 0.3f) / 30.f,
            .scaleY = (r.h * cp + 0.3f) / 30.f,
            .color1 = baseChannel,
            .zLayer = 3,
            .noTouch = true,
            .hsv = hsvForRgb((r.key >> 16) & 255, (r.key >> 8) & 255, r.key & 255)
        });
    }

    res.objectCount = builder.count();
    if (res.objectCount == 0) {
        res.error = "Anh toan trong suot, khong co gi de ve.";
        return res;
    }
    if (res.objectCount > 500000) {
        res.error = fmt::format("Qua nhieu object ({}). Giam Res hoac Detail!", res.objectCount);
        return res;
    }
    res.objectString = builder.str();
    res.ok = true;
    return res;
}

} // namespace autodeco
