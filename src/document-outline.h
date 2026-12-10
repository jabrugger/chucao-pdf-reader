#pragma once
#include <fpdf_doc.h>
#include <functional>
#include <cwchar>
#include <set>
#include <string>
#include <vector>
#include <utility>
#include "pdf-destinations.h"
#include "document-layout.h"
#include <map>

struct OutlineEntry { std::wstring title; int parent = -1, page = -1; PdfDestination destination; };
struct DocumentOutline { std::vector<OutlineEntry> entries; bool limited = false; };

inline int OutlineEntryAt(const DocumentOutline& outline, const DocumentLayout& layout,
    const std::map<int, PageCoordinates>& coordinates, std::int64_t reading) {
    if (layout.Count() == 0) return -1;
    int page = layout.PageAt(reading), found = -1;
    std::int64_t nearest = -1;
    for (int i = 0; i < static_cast<int>(outline.entries.size()); ++i) {
        const auto& entry = outline.entries[i];
        if (entry.page < 0 || entry.page > page) continue;
        auto mapping = coordinates.find(entry.page);
        // Visible pages supply their transform with their bitmap. Do not guess
        // which same-page heading is current while that page is still loading.
        if (entry.page == page && mapping == coordinates.end() && entry.destination.hasY) continue;
        double y = mapping != coordinates.end() ? OutlineDestinationY(entry.destination, mapping->second) : 0;
        auto position = layout.Top(entry.page) + static_cast<std::int64_t>(y * layout.Height(entry.page));
        if (position <= reading && position >= nearest) { nearest = position; found = i; }
    }
    return found;
}

// Called only by the PDFium worker. No page loading or external actions.
inline DocumentOutline ReadOutline(FPDF_DOCUMENT pdf, const std::function<bool()>& cancelled) {
    DocumentOutline result;
    struct Pending { FPDF_BOOKMARK bookmark; int parent, depth; std::vector<unsigned int> path; };
    std::vector<Pending> pending{{FPDFBookmark_GetFirstChild(pdf, nullptr), -1, 0, {0}}};
    std::set<FPDF_BOOKMARK> visited;
    while (!pending.empty() && !cancelled()) {
        auto item = pending.back(); pending.pop_back();
        if (!item.bookmark) continue;
        if (result.entries.size() >= 4096) { result.limited = true; break; }
        if (!visited.insert(item.bookmark).second) { result.limited = true; continue; }
        auto bytes = FPDFBookmark_GetTitle(item.bookmark, nullptr, 0);
        std::wstring title = L"Sin título";
        if (bytes >= 2 && bytes <= 2048 && bytes % 2 == 0) {
            title.assign(bytes / 2, L'\0');
            FPDFBookmark_GetTitle(item.bookmark, &title[0], bytes);
            title.resize(wcsnlen(title.c_str(), title.size()));
            for (auto& c : title) if (c < L' ') c = L' ';
            if (title.empty()) title = L"Sin título";
        } else if (bytes > 2048) { title = L"Título demasiado largo"; result.limited = true; }
        FPDF_DEST destination = nullptr;
        auto action = FPDFBookmark_GetAction(item.bookmark);
        if (action) {
            if (FPDFAction_GetType(action) == PDFACTION_GOTO) destination = FPDFAction_GetDest(pdf, action);
        } else destination = FPDFBookmark_GetDest(pdf, item.bookmark);
        auto target = ReadDestination(pdf, destination);
        target.outlinePath = item.path;
        int page = target.page;
        int index = static_cast<int>(result.entries.size());
        result.entries.push_back({std::move(title), item.parent, page, target});
        auto siblingPath = item.path; ++siblingPath.back();
        pending.push_back({FPDFBookmark_GetNextSibling(pdf, item.bookmark), item.parent, item.depth, std::move(siblingPath)});
        auto child = FPDFBookmark_GetFirstChild(pdf, item.bookmark);
        auto childPath = item.path; childPath.push_back(0);
        if (child && item.depth < 63) pending.push_back({child, index, item.depth + 1, std::move(childPath)});
        else if (child) result.limited = true;
    }
    return result;
}
