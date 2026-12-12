#include "ImageArt.hpp"
#include "ObjectCatalog.hpp"
#include <algorithm>
#include <array>
#include <cmath>

using namespace geode::prelude;

namespace autodeco {

namespace {
struct Rgb { float r, g, b; };

// Median-cut quantizer: returns up to k representative colors
std::vector<Rgb> medianCut(std::vector<Rgb> samples, int k) {
    std::vector<std::vector<Rgb>> boxes;
    boxes.push_back(std::move(samples));

    while (static_cast<int>(boxes.size()) < k) {
        // pick the box with the largest channel range
        int best = -1;
        float bestRange = 0.f;
        int bestChan = 0;
        for (size_t i = 0; i < boxes.size(); ++i) {
            if (boxes[i].size() < 2) continue;
            float mn[3] = {255, 255, 255}, mx[3] = {0, 0, 0};
            for (auto const& c : boxes[i]) {
                float v[3] = {c.r, c.g, c.b};
                for (int j = 0; j < 3; ++j) {
                    mn[j] = std::min(mn[j], v[j]);
                    mx[j] = std::max(mx[j], v[j]);
                }
            }
            for (int j = 0; j < 3; ++j) {
                if (mx[j] - mn[j] > bestRange) {
                    bestRange = mx[j] - mn[j];
                    best = static_cast<int>(i);
                    bestChan = j;
                }
            }
        }
        if (best < 0 || bestRange < 1.f) break;

        auto& box = boxes[best];
        std::sort(box.begin(), box.end(), [bestChan](Rgb const& a, Rgb const& b) {
            float av = bestChan == 0 ? a.r : (bestChan == 1 ? a.g : a.b);
            float bv = bestChan == 0 ? b.r : (bestChan == 1 ? b.g : b.b);
            return av < bv;
        });
        size_t mid = box.size() / 2;
        std::vector<Rgb> hi(box.begin() + mid, box.end());
        box.resize(mid);
        boxes.push_back(std::move(hi));
    }

    std::vector<Rgb> out;
    for (auto const& box : boxes) {
        if (box.empty()) continue;
        Rgb sum{0, 0, 0};
        for (auto const& c : box) { sum.r += c.r; sum.g += c.g; sum.b += c.b; }
        float n = static_cast<float>(box.size());
        out.push_back({sum.r / n, sum.g / n, sum.b / n});
    }
    return out;
}
} // namespace

PixelArtResult buildPixelArt(CCImage* img, PixelArtOptions const& opt, float cx, float cy, bool addTriggers) {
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

    int cols = std::clamp(opt.cols, 8, 96);
    int rows = std::clamp(static_cast<int>(std::lround(static_cast<float>(srcH) * cols / srcW)), 1, 96);

    // 1. Box-average downscale (alpha-aware)
    std::vector<Rgb> cell(static_cast<size_t>(cols) * rows);
    std::vector<bool> solid(cell.size(), false);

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
                    float pa = bpp == 4 ? px[3] : 255.f;
                    r += px[0]; g += px[1]; b += px[2]; a += pa;
                    ++n;
                }
            }
            if (n == 0) continue;
            size_t idx = static_cast<size_t>(ry) * cols + rx;
            cell[idx] = {r / n, g / n, b / n};
            solid[idx] = (a / n) >= 110.f;
        }
    }

    // 2. Quantize
    std::vector<Rgb> samples;
    samples.reserve(cell.size());
    for (size_t i = 0; i < cell.size(); ++i) {
        if (solid[i]) samples.push_back(cell[i]);
    }
    if (samples.empty()) {
        res.error = "Anh toan trong suot, khong co gi de ve.";
        return res;
    }
    auto pal = medianCut(samples, std::clamp(opt.colors, 2, 16));

    std::vector<int> index(cell.size(), -1);
    for (size_t i = 0; i < cell.size(); ++i) {
        if (!solid[i]) continue;
        float bestD = 1e30f;
        int bestK = 0;
        for (size_t k = 0; k < pal.size(); ++k) {
            float dr = cell[i].r - pal[k].r, dg = cell[i].g - pal[k].g, db = cell[i].b - pal[k].b;
            float d = dr * dr + dg * dg + db * db;
            if (d < bestD) { bestD = d; bestK = static_cast<int>(k); }
        }
        index[i] = bestK;
    }

    // 3. Greedy rectangle merge
    ObjectStringBuilder builder;
    std::vector<bool> used(cell.size(), false);
    float cp = opt.cellPx;

    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < cols; ++x) {
            size_t i = static_cast<size_t>(y) * cols + x;
            if (used[i] || index[i] < 0) continue;
            int k = index[i];

            int w = 1;
            while (x + w < cols && !used[i + w] && index[i + w] == k) ++w;

            int h = 1;
            bool grow = true;
            while (grow && y + h < rows) {
                for (int dx = 0; dx < w; ++dx) {
                    size_t j = static_cast<size_t>(y + h) * cols + x + dx;
                    if (used[j] || index[j] != k) { grow = false; break; }
                }
                if (grow) ++h;
            }

            for (int dy = 0; dy < h; ++dy)
                for (int dx = 0; dx < w; ++dx)
                    used[static_cast<size_t>(y + dy) * cols + x + dx] = true;

            float px = cx + (x + w * 0.5f - cols * 0.5f) * cp;
            float py = cy + (rows * 0.5f - (y + h * 0.5f)) * cp;
            int ch = opt.firstChannel + k;

            builder.addObject({
                .id = ObjectCatalog::get().solidFillBlock,
                .x = px,
                .y = std::max(15.f, py),
                .scaleX = (w * cp + 0.4f) / 30.f,
                .scaleY = (h * cp + 0.4f) / 30.f,
                .color1 = ch,
                .color2 = ch,
                .zLayer = 3,
                .noTouch = true
            });
        }
    }

    res.objectCount = builder.count();
    if (res.objectCount > 2500) {
        res.error = fmt::format("Qua nhieu object ({}). Giam Width hoac Colors!", res.objectCount);
        return res;
    }

    for (size_t k = 0; k < pal.size(); ++k) {
        auto c = ccColor3B{
            static_cast<GLubyte>(std::clamp(pal[k].r, 0.f, 255.f)),
            static_cast<GLubyte>(std::clamp(pal[k].g, 0.f, 255.f)),
            static_cast<GLubyte>(std::clamp(pal[k].b, 0.f, 255.f))
        };
        res.palette.push_back(c);
        if (addTriggers) {
            builder.addColorTrigger(
                cx - cols * cp * 0.5f - 45.f,
                cy + rows * cp * 0.5f + 30.f + static_cast<float>(k) * 30.f,
                opt.firstChannel + static_cast<int>(k),
                c.r, c.g, c.b, 0.f, 1.f, false
            );
        }
    }

    res.objectString = builder.str();
    res.objectCount = builder.count();
    res.ok = true;
    return res;
}

} // namespace autodeco
