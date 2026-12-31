#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include "render-budget.h"

enum class ZoomMode { Manual, FitWidth, FitPage, FitHeight, TwoThirds };

// At the start of a page, one gap sits above the visible portion.
inline double TwoThirdsScale(double width, double height, int viewportWidth, int viewportHeight, int gap) {
    double widthScale = std::max(1, viewportWidth - 2 * gap - 16) / width;
    double heightScale = 1.5 * std::max(1, viewportHeight - gap) / height;
    return std::min(widthScale, heightScale);
}

// Scale that a fit mode gives to a page, shared by the layout and both engines so
// the bitmap and the space reserved for it always have the same size.
inline double FitModeScale(double pageWidth, double pageHeight, int viewportWidth, int viewportHeight, ZoomMode mode, int gap) {
    if (mode == ZoomMode::TwoThirds) return TwoThirdsScale(pageWidth, pageHeight, viewportWidth, viewportHeight, gap);
    double widthScale = std::max(100.0, static_cast<double>(viewportWidth - 2 * gap - 16)) / pageWidth;
    double heightScale = viewportHeight > 0 ?
        std::max(100.0, static_cast<double>(viewportHeight - 2 * gap - 16)) / pageHeight : widthScale;
    if (mode == ZoomMode::FitHeight) return heightScale;
    if (mode == ZoomMode::FitPage) return std::min(widthScale, heightScale);
    return widthScale;
}
inline double PageScale(double pageWidth, double pageHeight, int viewportWidth, int viewportHeight, double zoom, ZoomMode mode, int gap) {
    if (mode == ZoomMode::Manual && zoom > 0 && std::isfinite(zoom)) return zoom;
    return FitModeScale(pageWidth, pageHeight, viewportWidth, viewportHeight, mode, gap);
}

// Geometry only. Unknown pages use an estimate until their first render; opening
// a document never walks its full PDF page tree just to obtain dimensions.
class DocumentLayout {
    struct Size { double width = 0, height = 0; };
    std::vector<Size> sizes_;
    std::vector<std::int64_t> tops_;
    std::vector<int> widths_, heights_;
    std::vector<double> scales_;
    std::vector<bool> oversize_;
    double estimateWidth_ = 612, estimateHeight_ = 792;
    bool estimated_ = false;
    int maxWidth_ = 0;
    int gap_ = Gap;
public:
    static constexpr int Gap = 24;
    void Reset(int pages) {
        sizes_.assign(pages, {}); tops_.clear(); widths_.clear(); heights_.clear(); scales_.clear(); oversize_.clear();
        estimateWidth_ = 612; estimateHeight_ = 792; estimated_ = false;
        maxWidth_ = 0;
    }
    void Rotate() {
        std::swap(estimateWidth_, estimateHeight_);
        for (auto& size : sizes_) std::swap(size.width, size.height);
    }
    void Learn(int page, double width, double height) {
        if (page < 0 || page >= static_cast<int>(sizes_.size()) || width <= 0 || height <= 0) return;
        sizes_[page] = {width, height};
        if (!estimated_) { estimateWidth_ = width; estimateHeight_ = height; estimated_ = true; }
    }
    void Rebuild(int viewportWidth, int viewportHeight, double zoom, ZoomMode mode, int gap = Gap) {
        gap_ = gap > 0 ? gap : Gap;
        tops_.resize(sizes_.size() + 1); widths_.resize(sizes_.size()); heights_.resize(sizes_.size());
        scales_.resize(sizes_.size()); oversize_.resize(sizes_.size());
        tops_[0] = gap_;
        maxWidth_ = 0;
        for (size_t i = 0; i < sizes_.size(); ++i) {
            double pw = sizes_[i].width > 0 ? sizes_[i].width : estimateWidth_;
            double ph = sizes_[i].height > 0 ? sizes_[i].height : estimateHeight_;
            double scale = PageScale(pw, ph, viewportWidth, viewportHeight, zoom, mode, gap_);
            scales_[i] = scale;
            oversize_[i] = ExceedsRenderBudget(pw, ph, scale);
            auto target = LayoutSize(pw, ph, scale);
            widths_[i] = std::max(1, target.width);
            heights_[i] = std::max(1, target.height);
            maxWidth_ = std::max(maxWidth_, widths_[i]);
            tops_[i + 1] = tops_[i] + heights_[i] + gap_;
        }
    }
    // Compatibility for tests and callers that only know width: zoom > 0 is a
    // manual scale, zero means fit width, as before.
    void Rebuild(int viewportWidth, double zoom, int gap = Gap) {
        Rebuild(viewportWidth, 0, zoom, zoom > 0 ? ZoomMode::Manual : ZoomMode::FitWidth, gap);
    }
    double Scale(int page) const { return page >= 0 && page < static_cast<int>(scales_.size()) ? scales_[page] : 0; }
    // True once the page has reported its real size instead of an estimate.
    bool Known(int page) const { return page >= 0 && page < Count() && sizes_[page].width > 0; }
    // The page is too large for one bitmap at this zoom: it needs visible-area renders.
    bool Oversize(int page) const { return page >= 0 && page < static_cast<int>(oversize_.size()) && oversize_[page]; }
    double PageWidth(int page) const { return sizes_[page].width; }
    double PageHeight(int page) const { return sizes_[page].height; }
    int Count() const { return static_cast<int>(sizes_.size()); }
    int PageAt(std::int64_t y) const {
        if (sizes_.empty() || tops_.empty()) return 0;
        auto i = std::upper_bound(tops_.begin(), tops_.end(), y) - tops_.begin() - 1;
        return std::max(0, std::min(Count() - 1, static_cast<int>(i)));
    }
    std::int64_t Top(int page) const { return tops_[page]; }
    int Width(int page) const { return widths_[page]; }
    int Height(int page) const { return heights_[page]; }
    int HorizontalExtent(int viewport) const { return std::max(viewport, maxWidth_ + 2 * gap_); }
    int MaxHorizontal(int viewport) const { return HorizontalExtent(viewport) - viewport; }
    int Left(int page, int viewport, int offset = 0) const { return (HorizontalExtent(viewport) - widths_[page]) / 2 - offset; }
    std::int64_t Total() const { return tops_.empty() ? 0 : tops_.back(); }
};
