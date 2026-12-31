#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

// Bitmap size for a PDF page under the reader's fixed budget. The width and
// height caps bound both the allocation and the per-render pixel count. Returns
// zeroed fields for invalid input so callers can report a page error.
struct RenderTarget {
    int width = 0, height = 0;
    double scale = 0;
};

constexpr double RenderPixelLimit = 12000000.0;
constexpr double RenderSideLimit = 16000.0;
// A page over the budget keeps a small whole-page bitmap as a preview; the part
// on screen is rendered separately at full resolution (see DetailRegion).
constexpr double PreviewPixelLimit = 4000000.0;
// 56 MB of BGRA: also fits the reply limit of the isolated engine.
constexpr double DetailPixelLimit = 14000000.0;
// Layout only, no allocation: far above the largest standard page at 400 %.
constexpr double LayoutSideLimit = 200000.0;

inline RenderTarget ReduceToLimits(double pageWidth, double pageHeight, double scale, double sideLimit, double pixelLimit) {
    if (!(pageWidth > 0) || !(pageHeight > 0) || !(scale > 0) ||
        !std::isfinite(pageWidth) || !std::isfinite(pageHeight) || !std::isfinite(scale)) return {};
    double w = std::max(1.0, pageWidth * scale);
    double h = std::max(1.0, pageHeight * scale);
    if (!std::isfinite(w) || !std::isfinite(h) || !std::isfinite(w * h)) return {};
    double reduction = std::min(1.0, std::min(sideLimit / std::max(w, h), std::sqrt(pixelLimit / (w * h))));
    RenderTarget target;
    target.width = std::max(1, static_cast<int>(w * reduction));
    target.height = std::max(1, static_cast<int>(h * reduction));
    target.scale = target.width / pageWidth;
    return target;
}
inline RenderTarget LimitRenderSize(double pageWidth, double pageHeight, double scale) {
    return ReduceToLimits(pageWidth, pageHeight, scale, RenderSideLimit, RenderPixelLimit);
}
inline bool ExceedsRenderBudget(double pageWidth, double pageHeight, double scale) {
    double w = std::max(1.0, pageWidth * scale), h = std::max(1.0, pageHeight * scale);
    return std::max(w, h) > RenderSideLimit || w * h > RenderPixelLimit;
}
// Whole-page bitmap for the screen: exact when it fits, a preview otherwise.
inline RenderTarget ScreenRenderSize(double pageWidth, double pageHeight, double scale) {
    return ReduceToLimits(pageWidth, pageHeight, scale, RenderSideLimit,
        ExceedsRenderBudget(pageWidth, pageHeight, scale) ? PreviewPixelLimit : RenderPixelLimit);
}
// Size a page occupies in the document. Unlike the bitmaps, it follows the zoom.
inline RenderTarget LayoutSize(double pageWidth, double pageHeight, double scale) {
    return ReduceToLimits(pageWidth, pageHeight, scale, LayoutSideLimit, LayoutSideLimit * LayoutSideLimit);
}

// Rectangle in the pixels of the page as laid out at the current zoom.
struct PixelRect {
    int left = 0, top = 0, width = 0, height = 0;
    bool Empty() const { return width <= 0 || height <= 0; }
    bool Contains(const PixelRect& other) const {
        return other.left >= left && other.top >= top &&
            static_cast<std::int64_t>(other.left) + other.width <= static_cast<std::int64_t>(left) + width &&
            static_cast<std::int64_t>(other.top) + other.height <= static_cast<std::int64_t>(top) + height;
    }
};
// Part of the visible rectangle that one detail bitmap must cover. It is the
// whole rectangle except on viewports larger than the budget itself.
inline PixelRect RequiredDetail(PixelRect visible) {
    if (visible.Empty()) return {};
    int width = std::min(visible.width, static_cast<int>(RenderSideLimit));
    int height = std::min(visible.height, std::max(1, static_cast<int>(DetailPixelLimit / width)));
    return {visible.left + (visible.width - width) / 2, visible.top + (visible.height - height) / 2, width, height};
}
// Adds up to half a viewport on each side so short scrolls need no new render.
inline PixelRect DetailRegion(PixelRect required, int pageWidth, int pageHeight) {
    if (required.Empty()) return {};
    int marginX = required.width / 2, marginY = required.height / 2;
    while ((marginX || marginY) && (static_cast<double>(required.width) + 2.0 * marginX) *
        (static_cast<double>(required.height) + 2.0 * marginY) > DetailPixelLimit) { marginX /= 2; marginY /= 2; }
    int left = std::max(0, required.left - marginX), top = std::max(0, required.top - marginY);
    int right = std::min(pageWidth, required.left + required.width + marginX);
    int bottom = std::min(pageHeight, required.top + required.height + marginY);
    return {left, top, right - left, bottom - top};
}
