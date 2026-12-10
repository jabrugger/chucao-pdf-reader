#pragma once
#include <functional>
#include <fpdf_doc.h>
#include <algorithm>
#include <cmath>
#include <vector>

// Plain metadata: no PDFium handles cross the worker boundary.
struct PdfDestination {
    int page = -1;
    bool hasX = false, hasY = false;
    double x = 0, y = 0;
    unsigned long view = PDFDEST_VIEW_UNKNOWN_MODE;
    bool hasZoom = false;
    double zoom = 0;
    // FitR carries an explicit rectangle in PDF coordinates.
    bool hasRectangle = false;
    double left = 0, bottom = 0, right = 0, top = 0;
    std::vector<unsigned int> outlinePath;
    bool AmbiguousCoordinate() const {
        return ((view == PDFDEST_VIEW_FITH || view == PDFDEST_VIEW_FITBH) && hasY && y == 0) ||
            ((view == PDFDEST_VIEW_FITV || view == PDFDEST_VIEW_FITBV) && hasX && x == 0);
    }
    void ApplyNullMask(unsigned int mask) {
        if ((view == PDFDEST_VIEW_FITH || view == PDFDEST_VIEW_FITBH) && (mask & 1)) hasY = false;
        if ((view == PDFDEST_VIEW_FITV || view == PDFDEST_VIEW_FITBV) && (mask & 1)) hasX = false;
    }
};
struct DestinationViewport { int page = -1; double x = 0, y = 0; };
// A small affine snapshot of PDFium's page transform. Captured while the page is
// already open, so the UI can compare bookmark positions without PDFium calls or
// loading every page in the document. Includes CropBox and intrinsic rotation.
struct PageCoordinates {
    bool valid = false;
    double defaultX = 0, defaultY = 0;
    double originY = 0, fromX = 0, fromY = 0;
    double Y(double x, double y) const {
        return std::clamp(originY + fromX * x + fromY * y, 0.0, 1.0);
    }
};
inline PageCoordinates ReadPageCoordinates(FPDF_PAGE page) {
    PageCoordinates result;
    int x = 0, a = 0, b = 0, c = 0;
    constexpr int extent = 1000000;
    if (FPDF_DeviceToPage(page, 0, 0, extent, extent, 0, 0, 0, &result.defaultX, &result.defaultY) &&
        FPDF_PageToDevice(page, 0, 0, extent, extent, 0, 0, 0, &x, &a) &&
        FPDF_PageToDevice(page, 0, 0, extent, extent, 0, 1000, 0, &x, &b) &&
        FPDF_PageToDevice(page, 0, 0, extent, extent, 0, 0, 1000, &x, &c)) {
        result.valid = true;
        result.originY = a / static_cast<double>(extent);
        result.fromX = (static_cast<double>(b) - a) / (1000.0 * extent);
        result.fromY = (static_cast<double>(c) - a) / (1000.0 * extent);
    }
    return result;
}
inline double OutlineDestinationY(const PdfDestination& destination, const PageCoordinates& coordinates) {
    if (!coordinates.valid) return 0;
    if (destination.view == PDFDEST_VIEW_FITR && destination.hasRectangle)
        return std::min(coordinates.Y(destination.left, destination.top), coordinates.Y(destination.right, destination.bottom));
    // Match ResolveDestination's top-edge fallback for destinations without Y.
    if (!destination.hasY) return 0;
    return coordinates.Y(destination.hasX ? destination.x : coordinates.defaultX, destination.y);
}
struct DestinationLocation {
    int page = -1;
    double width = 0, height = 0, x = 0, y = 0;
    unsigned long view = PDFDEST_VIEW_UNKNOWN_MODE;
    double zoom = 0;
    // Normalized rectangle used by FitR and the content-box modes (FitB/FitBH/FitBV).
    bool hasBox = false;
    double boxLeft = 0, boxTop = 0, boxRight = 1, boxBottom = 1;
    // FitH/FitBH without a top coordinate keep the reader's vertical scroll;
    // FitV/FitBV without a left coordinate keep the horizontal one.
    bool preserveY = false, preserveX = false;
    bool retainedPosition = false;
    PageCoordinates coordinates;
};
inline PdfDestination ReadDestination(FPDF_DOCUMENT pdf, FPDF_DEST destination) {
    PdfDestination result;
    if (!destination) return result;
    int page = FPDFDest_GetDestPageIndex(pdf, destination);
    if (page < 0 || page >= FPDF_GetPageCount(pdf)) return result;
    result.page = page;
    unsigned long count = 0; FS_FLOAT parameters[4]{};
    result.view = FPDFDest_GetView(destination, &count, parameters);
    FPDF_BOOL hasX = false, hasY = false, hasZoom = false;
    FS_FLOAT x = 0, y = 0, zoom = 0;
    if (FPDFDest_GetLocationInPage(destination, &hasX, &hasY, &hasZoom, &x, &y, &zoom)) {
        result.hasX = hasX && std::isfinite(x); result.hasY = hasY && std::isfinite(y);
        result.x = x; result.y = y;
        result.hasZoom = hasZoom && std::isfinite(zoom) && zoom > 0; result.zoom = zoom;
    }
    // FitH/FitBH carry an optional top coordinate and FitV/FitBV an optional left
    // one. FPDFDest_GetView reports the parameter only while it is present in the
    // array (count > 0): an absent coordinate leaves hasX/hasY false, so the reader
    // can keep its current scroll on that axis. The helper resolves ambiguous
    // zero/null parameters lazily, before navigation (never during initial open).
    if (count >= 1 && std::isfinite(parameters[0])) {
        if (result.view == PDFDEST_VIEW_FITH || result.view == PDFDEST_VIEW_FITBH) { result.hasY = true; result.y = parameters[0]; }
        if (result.view == PDFDEST_VIEW_FITV || result.view == PDFDEST_VIEW_FITBV) { result.hasX = true; result.x = parameters[0]; }
    }
    if (result.view == PDFDEST_VIEW_FITR && count >= 4 &&
        std::isfinite(parameters[0]) && std::isfinite(parameters[1]) &&
        std::isfinite(parameters[2]) && std::isfinite(parameters[3])) {
        result.hasRectangle = true;
        result.left = std::min(parameters[0], parameters[2]);
        result.right = std::max(parameters[0], parameters[2]);
        result.bottom = std::min(parameters[1], parameters[3]);
        result.top = std::max(parameters[1], parameters[3]);
    }
    return result;
}
// Only the chosen target page is loaded. Conversion includes CropBox and rotation.
inline DestinationLocation ResolveDestination(FPDF_DOCUMENT pdf, const PdfDestination& destination,
    const std::function<FPDF_PAGE(int)>& loadPage = {}, const DestinationViewport& previous = {}) {
    DestinationLocation result;
    if (destination.page < 0 || destination.page >= FPDF_GetPageCount(pdf)) return result;
    double previousX = 0, previousY = 0; bool retained = false;
    bool needsPrevious = (!destination.hasX && (destination.view == PDFDEST_VIEW_XYZ || destination.view == PDFDEST_VIEW_FITV || destination.view == PDFDEST_VIEW_FITBV)) ||
        (!destination.hasY && (destination.view == PDFDEST_VIEW_XYZ || destination.view == PDFDEST_VIEW_FITH || destination.view == PDFDEST_VIEW_FITBH));
    if (needsPrevious && previous.page >= 0 && previous.page < FPDF_GetPageCount(pdf) && std::isfinite(previous.x) && std::isfinite(previous.y)) {
        auto source = loadPage ? loadPage(previous.page) : FPDF_LoadPage(pdf, previous.page);
        if (source) {
            retained = FPDF_DeviceToPage(source, 0, 0, 100000, 100000, 0,
                static_cast<int>(std::clamp(previous.x, -10.0, 10.0) * 100000),
                static_cast<int>(std::clamp(previous.y, -10.0, 10.0) * 100000), &previousX, &previousY) != 0;
            FPDF_ClosePage(source);
        }
    }
    auto page = loadPage ? loadPage(destination.page) : FPDF_LoadPage(pdf, destination.page); if (!page) return result;
    result.coordinates = ReadPageCoordinates(page);
    result.width = FPDF_GetPageWidth(page); result.height = FPDF_GetPageHeight(page);
    if (result.width > 0 && result.height > 0 && std::isfinite(result.width) && std::isfinite(result.height)) {
        result.page = destination.page;
        result.view = destination.view;
        result.zoom = destination.hasZoom && std::isfinite(destination.zoom) && destination.zoom > 0 ? destination.zoom : 0;
        auto normalize = [&](double pdfX, double pdfY, double& nx, double& ny) {
            int x = 0, y = 0;
            if (!FPDF_PageToDevice(page, 0, 0, 100000, 100000, 0, pdfX, pdfY, &x, &y)) return false;
            nx = std::max(0.0, std::min(1.0, x / 100000.0));
            ny = std::max(0.0, std::min(1.0, y / 100000.0));
            return true;
        };
        if (destination.view == PDFDEST_VIEW_FITR && destination.hasRectangle) {
            double ax = 0, ay = 0, bx = 0, by = 0;
            if (normalize(destination.left, destination.top, ax, ay) && normalize(destination.right, destination.bottom, bx, by)) {
                result.hasBox = true;
                result.boxLeft = std::min(ax, bx); result.boxRight = std::max(ax, bx);
                result.boxTop = std::min(ay, by); result.boxBottom = std::max(ay, by);
                result.x = result.boxLeft; result.y = result.boxTop;
            }
        } else if (destination.view == PDFDEST_VIEW_FITB || destination.view == PDFDEST_VIEW_FITBH || destination.view == PDFDEST_VIEW_FITBV) {
            FS_RECTF box{static_cast<float>(destination.left), static_cast<float>(destination.top),
                static_cast<float>(destination.right), static_cast<float>(destination.bottom)};
            if (!FPDF_GetPageBoundingBox(page, &box))
                box = FS_RECTF{0, static_cast<float>(result.height), static_cast<float>(result.width), 0};
            double ax = 0, ay = 0, bx = 0, by = 0;
            if (normalize(box.left, box.top, ax, ay) && normalize(box.right, box.bottom, bx, by)) {
                result.hasBox = true;
                result.boxLeft = std::min(ax, bx); result.boxRight = std::max(ax, bx);
                result.boxTop = std::min(ay, by); result.boxBottom = std::max(ay, by);
            }
            // FitBH fits the box width, FitBV its height and FitB both.
            if (destination.view == PDFDEST_VIEW_FITBH) {
                result.x = .5; result.y = result.boxTop;
            } else {
                result.x = result.boxLeft; result.y = result.boxTop;
            }
        }
        double defaultX = 0, defaultY = 0; int x = 0, y = 0;
        bool hasX = destination.hasX && std::isfinite(destination.x);
        bool hasY = destination.hasY && std::isfinite(destination.y);
        bool keepX = !hasX && (destination.view == PDFDEST_VIEW_XYZ || destination.view == PDFDEST_VIEW_FITV || destination.view == PDFDEST_VIEW_FITBV);
        bool keepY = !hasY && (destination.view == PDFDEST_VIEW_XYZ || destination.view == PDFDEST_VIEW_FITH || destination.view == PDFDEST_VIEW_FITBH);
        double resolvedX = destination.x, resolvedY = destination.y;
        if (retained && keepX) { hasX = true; resolvedX = previousX; }
        if (retained && keepY) { hasY = true; resolvedY = previousY; }
        result.retainedPosition = retained;
        bool swappedAxes = std::abs(result.coordinates.fromX) > std::abs(result.coordinates.fromY);
        if ((hasX || hasY) &&
            FPDF_DeviceToPage(page, 0, 0, 100000, 100000, 0, 0, 0, &defaultX, &defaultY) &&
            FPDF_PageToDevice(page, 0, 0, 100000, 100000, 0,
                hasX ? resolvedX : defaultX, hasY ? resolvedY : defaultY, &x, &y)) {
            // Explicit FitH/FitBH/FitV/FitBV coordinates take precedence over the box edge.
            if (destination.view != PDFDEST_VIEW_FITR) {
                // A PDF X or Y coordinate can affect either display axis after a quarter turn.
                if (swappedAxes ? hasY : hasX) result.x = std::max(0.0, std::min(1.0, x / 100000.0));
                if (swappedAxes ? hasX : hasY) result.y = std::max(0.0, std::min(1.0, y / 100000.0));
            }
        }
        // FitH/FitBH omit their top coordinate and FitV/FitBV their left one when
        // the destination array carries no parameter for it; the reader then keeps
        // its current scroll on that axis instead of jumping to the edge.
        result.preserveY = keepY;
        result.preserveX = keepX;
        if (swappedAxes) std::swap(result.preserveX, result.preserveY);
    }
    FPDF_ClosePage(page); return result;
}
inline double DestinationZoom(const DestinationLocation& target, int width, int height, double current, int margin = 48) {
    if (!std::isfinite(target.width) || !std::isfinite(target.height) || target.width <= 0 || target.height <= 0) return current;
    double availableWidth = std::max(1, width - margin), availableHeight = std::max(1, height - margin);
    double value = current;
    double boxWidth = target.hasBox ? (target.boxRight - target.boxLeft) * target.width : target.width;
    double boxHeight = target.hasBox ? (target.boxBottom - target.boxTop) * target.height : target.height;
    if (target.view == PDFDEST_VIEW_XYZ && target.zoom > 0 && std::isfinite(target.zoom)) value = target.zoom;
    else if (target.view == PDFDEST_VIEW_FIT) value = std::min(availableWidth / target.width, availableHeight / target.height);
    else if (target.view == PDFDEST_VIEW_FITH) value = availableWidth / target.width;
    else if (target.view == PDFDEST_VIEW_FITV) value = availableHeight / target.height;
    else if (target.view == PDFDEST_VIEW_FITR || target.view == PDFDEST_VIEW_FITB || target.view == PDFDEST_VIEW_FITBH || target.view == PDFDEST_VIEW_FITBV) {
        // A degenerate rectangle cannot define a useful zoom; keep the current one.
        if (!(boxWidth > 0 && boxHeight > 0)) return current;
        if (target.view == PDFDEST_VIEW_FITBH) value = availableWidth / boxWidth;
        else if (target.view == PDFDEST_VIEW_FITBV) value = availableHeight / boxHeight;
        else value = std::min(availableWidth / boxWidth, availableHeight / boxHeight);
    }
    else return current;
    return std::max(.25, std::min(4.0, value));
}
