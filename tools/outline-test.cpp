#include <windows.h>
#include "../src/document-outline.h"
#include <cstdio>
#include <stdexcept>

void Check(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
std::string Utf8(const std::wstring& path) {
    int size = WideCharToMultiByte(CP_UTF8, 0, path.data(), static_cast<int>(path.size()), nullptr, 0, nullptr, nullptr);
    std::string result(size, 0);
    WideCharToMultiByte(CP_UTF8, 0, path.data(), static_cast<int>(path.size()), &result[0], size, nullptr, nullptr);
    return result;
}
int wmain(int argc, wchar_t** argv) {
    if (argc != 2) return 2;
    FPDF_InitLibrary();
    FPDF_DOCUMENT pdf = nullptr;
    try {
        auto read = [&](const wchar_t* name) {
            if (pdf) FPDF_CloseDocument(pdf);
            pdf = FPDF_LoadDocument(Utf8(std::wstring(argv[1]) + L"\\" + name).c_str(), nullptr);
            Check(pdf != nullptr, "fixture open");
            return ReadOutline(pdf, [] { return false; });
        };
        auto outline = read(L"outline.pdf");
        Check(outline.entries.size() == 5 && !outline.limited, "outline count");
        Check(outline.entries[0].title == L"Capítulo café" && outline.entries[0].page == 0, "Unicode and named destination");
        Check(outline.entries[1].parent == 0 && outline.entries[1].page == 1, "hierarchy and GoTo action");
        Check(outline.entries[1].destination.hasX && outline.entries[1].destination.hasY &&
            outline.entries[1].destination.x == 150 && outline.entries[1].destination.y == 200, "XYZ metadata without page loading");
        for (int i = 2; i < 5; ++i) Check(outline.entries[i].page == -1, "external, invalid and script entries inactive");
        int checks = 0;
        auto cancelled = ReadOutline(pdf, [&] { return ++checks > 2; });
        Check(cancelled.entries.size() == 2, "cancel traversal");
        for (const auto* name : {L"destination-Fit.pdf", L"destination-FitH-200.pdf", L"destination-FitV-150.pdf",
            L"destination-XYZ-150-200-2.pdf", L"destination-XYZ-150-200-0.pdf",
            L"destination-FitR-50-100-300-400.pdf", L"destination-FitB.pdf", L"destination-FitBH-200.pdf", L"destination-FitBV-150.pdf"}) {
            outline = read(name);
            auto target = ResolveDestination(pdf, outline.entries[1].destination);
            double scale = DestinationZoom(target, 1048, 848, 3);
            if (target.view == PDFDEST_VIEW_FIT) Check(std::abs(scale - 1000.0 / 792) < 1e-6, "fit whole page");
            else if (target.view == PDFDEST_VIEW_FITH) Check(std::abs(scale - 1000.0 / 792) < 1e-6 && target.y == .5, "fit width at top coordinate");
            else if (target.view == PDFDEST_VIEW_FITV) Check(scale == 2 && target.x > 0, "fit height at left coordinate");
            else if (target.view == PDFDEST_VIEW_XYZ) Check(scale == (target.zoom > 0 ? 2 : 3), "explicit XYZ zoom and zero preserves current zoom");
            else {
                Check(target.hasBox, "box destination resolved");
                double left = 0, top = 0, right = 1, bottom = 1;
                if (target.view == PDFDEST_VIEW_FITR) {
                    left = 50.0 / target.width; right = 300.0 / target.width;
                    top = (target.height - 400.0) / target.height; bottom = (target.height - 100.0) / target.height;
                    Check(std::abs(target.boxLeft - left) < .002 && std::abs(target.boxRight - right) < .002 &&
                        std::abs(target.boxTop - top) < .002 && std::abs(target.boxBottom - bottom) < .002, "FitR rectangle");
                } else {
                    auto page = FPDF_LoadPage(pdf, 1); FS_RECTF box{0, static_cast<float>(target.height), static_cast<float>(target.width), 0};
                    if (page) { if (!FPDF_GetPageBoundingBox(page, &box)) box = FS_RECTF{0, static_cast<float>(target.height), static_cast<float>(target.width), 0}; FPDF_ClosePage(page); }
                    left = std::max(0.0, box.left / target.width); right = std::min(1.0, box.right / target.width);
                    top = std::max(0.0, (target.height - box.top) / target.height); bottom = std::min(1.0, (target.height - box.bottom) / target.height);
                    Check(std::abs(target.boxLeft - left) < .002 && std::abs(target.boxRight - right) < .002 &&
                        std::abs(target.boxTop - top) < .002 && std::abs(target.boxBottom - bottom) < .002, "content box matches the page bounding box");
                }
                double boxWidth = (target.boxRight - target.boxLeft) * target.width;
                double boxHeight = (target.boxBottom - target.boxTop) * target.height;
                double expected = target.view == PDFDEST_VIEW_FITBH ? 1000.0 / boxWidth :
                    target.view == PDFDEST_VIEW_FITBV ? 800.0 / boxHeight :
                    std::min(1000.0 / boxWidth, 800.0 / boxHeight);
                expected = std::max(.25, std::min(4.0, expected));
                Check(std::abs(scale - expected) < 1e-6, "box fit zoom");
                if (target.view == PDFDEST_VIEW_FITR) Check(std::abs(boxWidth - 250) < .5 && std::abs(boxHeight - 300) < .5, "FitR rectangle dimensions");
                if (target.view == PDFDEST_VIEW_FITBH) Check(target.y == .5 && target.x == .5, "FitBH top coordinate and centered width");
                if (target.view == PDFDEST_VIEW_FITBV) Check(target.x > 0 && target.y >= 0, "FitBV left coordinate");
            }
        }
        DestinationLocation bounded; bounded.page = 0; bounded.width = 100; bounded.height = 200;
        bounded.view = PDFDEST_VIEW_XYZ; bounded.zoom = 100;
        Check(DestinationZoom(bounded, 1000, 800, 0) == 4, "zoom upper bound");
        bounded.zoom = .01; Check(DestinationZoom(bounded, 1000, 800, 3) == .25, "zoom lower bound");
        bounded.view = PDFDEST_VIEW_FIT;
        Check(DestinationZoom(bounded, 10, 10, 3) == .25, "tiny viewport stays bounded");
        bounded.view = PDFDEST_VIEW_FITR;
        Check(std::abs(DestinationZoom(bounded, 1000, 800, 0) - 3.76) < 1e-9, "FitR without a rectangle falls back to the page size");
        bounded.hasBox = true;
        Check(std::abs(DestinationZoom(bounded, 1000, 800, 0) - 3.76) < 1e-9, "FitR whole-page box");
        bounded.boxLeft = bounded.boxRight = .5;
        Check(DestinationZoom(bounded, 1000, 800, 3) == 3, "degenerate box preserves the current zoom");
        for (const auto* name : {L"outline.pdf", L"rotated-outline.pdf"}) {
            outline = read(name);
            auto target = ResolveDestination(pdf, outline.entries[1].destination);
            Check(target.page == 1 && target.y > 0, "resolved outline position");
            Check(target.coordinates.valid && std::abs(OutlineDestinationY(outline.entries[1].destination, target.coordinates) - target.y) < .00002,
                "cached page transform matches navigation including rotation/crop");
            auto page = FPDF_LoadPage(pdf, 1); double x = 0, y = 0;
            bool mapped = FPDF_DeviceToPage(page, 0, 0, 100000, 100000, 0,
                static_cast<int>(std::round(target.x * 100000)), static_cast<int>(std::round(target.y * 100000)), &x, &y) != 0;
            FPDF_ClosePage(page);
            Check(mapped && std::abs(x - 150) < .1 && std::abs(y - 200) < .1, "XYZ after rotation/crop");
            Check(ResolveDestination(pdf, {}).page == -1, "invalid destination rejected");
        }
        outline = read(L"outline-null-200.pdf");
        Check(!outline.entries[1].destination.hasX && outline.entries[1].destination.hasY, "nullable X metadata");
        auto target = ResolveDestination(pdf, outline.entries[1].destination);
        Check(target.page == 1 && target.x == 0 && target.y > 0, "nullable X falls back to page edge");
        outline = read(L"outline-150-null.pdf");
        target = ResolveDestination(pdf, outline.entries[1].destination);
        Check(target.page == 1 && target.x > 0 && target.y == 0, "nullable Y falls back to page edge");
        // FitH/FitV/FitBH/FitBV may omit their single coordinate; the reader then
        // keeps its current scroll on that axis. An explicit zero must not be
        // treated as omitted, and a null coordinate is indistinguishable from zero
        // through the public PDFium API, so it also lands on the edge.
        struct OmitCase { const wchar_t* name; bool hasX, hasY; bool preserveX, preserveY; };
        const OmitCase omitCases[] = {
            {L"destination-FitH.pdf",       false, false, false, true },
            {L"destination-FitH-0.pdf",     false, true,  false, false},
            {L"destination-FitH-null.pdf",  false, true,  false, false},
            {L"destination-FitV.pdf",       false, false, true,  false},
            {L"destination-FitV-0.pdf",     true,  false, false, false},
            {L"destination-FitV-null.pdf",  true,  false, false, false},
            {L"destination-FitBH.pdf",      false, false, false, true },
            {L"destination-FitBH-0.pdf",    false, true,  false, false},
            {L"destination-FitBH-null.pdf", false, true,  false, false},
            {L"destination-FitBV.pdf",      false, false, true,  false},
            {L"destination-FitBV-0.pdf",    true,  false, false, false},
            {L"destination-FitBV-null.pdf", true,  false, false, false},
        };
        for (const auto& c : omitCases) {
            outline = read(c.name);
            auto omitted = ResolveDestination(pdf, outline.entries[1].destination);
            Check(omitted.page == 1, "omitted coordinate resolves the page");
            Check(outline.entries[1].destination.hasX == c.hasX && outline.entries[1].destination.hasY == c.hasY, "omitted coordinate metadata");
            Check(omitted.preserveX == c.preserveX && omitted.preserveY == c.preserveY, "omitted axis preserved");
        }
        Check(read(L"sample.pdf").entries.empty(), "document without outline");
        // Multiple headings on one page must follow position, not outline order.
        // These coordinates are synthetic; no user's document is a test fixture.
        outline = read(L"sample.pdf");
        auto page = FPDF_LoadPage(pdf, 0);
        auto coordinates = ReadPageCoordinates(page);
        FPDF_ClosePage(page);
        DocumentLayout layout; layout.Reset(2); layout.Learn(0, 612, 792); layout.Rebuild(900, 1.0);
        auto heading = [](int p, double y) {
            PdfDestination dest; dest.page = p; dest.view = PDFDEST_VIEW_XYZ;
            dest.hasY = true; dest.y = y;
            return OutlineEntry{L"Synthetic heading", -1, p, dest};
        };
        outline.entries = {heading(0, 600), heading(0, 200), heading(0, 400), heading(-1, 700)};
        std::map<int, PageCoordinates> mappings{{0, coordinates}};
        Check(OutlineEntryAt(outline, layout, mappings, layout.Top(0)) == -1, "before first heading has no active section");
        Check(OutlineEntryAt(outline, layout, mappings, layout.Top(0) + 220) == 0, "first heading, not last same-page bookmark");
        Check(OutlineEntryAt(outline, layout, mappings, layout.Top(0) + 420) == 2, "unordered bookmarks follow visual position");
        Check(OutlineEntryAt(outline, layout, mappings, layout.Top(0) + 620) == 1, "last heading follows actual position");
        Check(OutlineEntryAt(outline, layout, mappings, layout.Top(0) + 220) == 0, "backward navigation restores first heading");
        Check(OutlineEntryAt(outline, layout, {}, layout.Top(0) + 220) == -1, "pending geometry does not guess a section");
        outline.entries.push_back(heading(0, 994.25));
        Check(OutlineEntryAt(outline, layout, mappings, layout.Top(0)) == 4, "out-of-page destination agrees with clamped navigation");
        outline = read(L"outline-cycle.pdf");
        Check(outline.limited && outline.entries.size() == 3, "circular reference stops");
        outline = read(L"outline-long-title.pdf");
        Check(outline.limited && outline.entries[0].title == L"Título demasiado largo", "title allocation bound");
        outline = read(L"outline-deep.pdf");
        Check(outline.limited && outline.entries.size() == 64, "depth bound");
        outline = read(L"outline-wide.pdf");
        Check(outline.limited && outline.entries.size() == 4096, "entry bound");
        FPDF_CloseDocument(pdf); FPDF_DestroyLibrary();
        std::puts("outline: Unicode, hierarchy, XYZ/nullable coordinates, rotation/crop, inactive actions and traversal bounds OK");
        return 0;
    } catch (const std::exception& error) {
        if (pdf) FPDF_CloseDocument(pdf);
        FPDF_DestroyLibrary(); std::fprintf(stderr, "%s\n", error.what()); return 1;
    }
}
