#pragma once
#include <windows.h>
#include <fpdfview.h>
#include <fpdf_edit.h>
#include <fpdf_text.h>
#include <fpdf_progressive.h>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include "document-layout.h"
#include "document-outline.h"
#include "document-links.h"
#include "pdf-search.h"
#include "pdf-errors.h"
#include "destination-null-reader.h"

namespace pdflarge {

constexpr DWORD ReplyLimit = 64u * 1024u * 1024u;

struct BinWriter {
    std::vector<unsigned char> data;
    template<class T> void Pod(const T& v) {
        size_t pos = data.size();
        data.resize(pos + sizeof(T));
        memcpy(data.data() + pos, &v, sizeof(T));
    }
    void Bytes(const void* p, size_t n) {
        DWORD len = static_cast<DWORD>(n);
        Pod(len);
        if (n) {
            size_t pos = data.size();
            data.resize(pos + n);
            memcpy(data.data() + pos, p, n);
        }
    }
    void String(const std::string& s) { Bytes(s.data(), s.size()); }
    void WString(const std::wstring& s) { Bytes(s.data(), s.size() * sizeof(wchar_t)); }
    template<class T> void Vec(const std::vector<T>& v) { Bytes(v.data(), v.size() * sizeof(T)); }
    void Dest(const PdfDestination& d) {
        Pod(d.page); Pod(d.hasX); Pod(d.hasY); Pod(d.x); Pod(d.y);
        Pod(d.view); Pod(d.hasZoom); Pod(d.zoom); Pod(d.hasRectangle);
        Pod(d.left); Pod(d.bottom); Pod(d.right); Pod(d.top);
        Vec(d.outlinePath);
    }
    void Link(const LinkTarget& t) {
        Pod(static_cast<const DestinationLocation&>(t));
        Pod(t.hit);
        WString(t.webUrl);
    }
};

struct BinReader {
    const unsigned char* p = nullptr;
    size_t n = 0, pos = 0;
    bool ok = true;
    BinReader(const unsigned char* data, size_t size) : p(data), n(size) {}
    template<class T> bool Pod(T& v) {
        if (!ok || pos + sizeof(T) > n) { ok = false; return false; }
        memcpy(&v, p + pos, sizeof(T)); pos += sizeof(T); return true;
    }
    bool String(std::string& s) {
        DWORD len = 0;
        if (!Pod(len) || pos + len > n) { ok = false; return false; }
        s.assign(reinterpret_cast<const char*>(p + pos), len); pos += len; return true;
    }
    bool WString(std::wstring& s) {
        DWORD bytes = 0;
        if (!Pod(bytes) || bytes % sizeof(wchar_t) != 0 || pos + bytes > n) { ok = false; return false; }
        s.assign(reinterpret_cast<const wchar_t*>(p + pos), bytes / sizeof(wchar_t)); pos += bytes; return true;
    }
    template<class T> bool Vec(std::vector<T>& v) {
        DWORD bytes = 0;
        if (!Pod(bytes) || bytes % sizeof(T) != 0 || pos + bytes > n) { ok = false; return false; }
        v.resize(bytes / sizeof(T));
        if (bytes) memcpy(v.data(), p + pos, bytes);
        pos += bytes; return true;
    }
    bool Dest(PdfDestination& d) {
        return Pod(d.page) && Pod(d.hasX) && Pod(d.hasY) && Pod(d.x) && Pod(d.y) &&
            Pod(d.view) && Pod(d.hasZoom) && Pod(d.zoom) && Pod(d.hasRectangle) &&
            Pod(d.left) && Pod(d.bottom) && Pod(d.right) && Pod(d.top) && Vec(d.outlinePath);
    }
    bool Link(LinkTarget& t) {
        DestinationLocation loc{};
        if (!Pod(loc) || !Pod(t.hit) || !WString(t.webUrl)) return false;
        static_cast<DestinationLocation&>(t) = loc;
        return true;
    }
};

struct RenderParams {
    int page = 0, viewportWidth = 0, viewportHeight = 0, gap = 24, rotation = 0;
    double zoom = 0;
    int mode = 0;
    bool thumbnail = false;
    int maxWidth = 0, maxHeight = 0;
    bool print = false; // full budget instead of the on-screen preview of large pages
    // Visible part of a page laid out at fullWidth x fullHeight; empty: whole page.
    PixelRect region;
    int fullWidth = 0, fullHeight = 0;
};

// Bitmap to allocate and where the whole page falls on it. Used by the worker and
// by the isolated engine, so both draw the same pixels for the same request.
struct RenderPlan { int width = 0, height = 0, left = 0, top = 0, fullWidth = 0, fullHeight = 0; double scale = 0; };
inline RenderPlan PlanRender(const RenderParams& p, double pageWidth, double pageHeight) {
    RenderPlan plan;
    if (p.thumbnail) {
        plan.scale = std::min(std::max(1, p.maxWidth) / pageWidth, std::max(1, p.maxHeight) / pageHeight);
        plan.width = std::max(1, std::min(p.maxWidth, static_cast<int>(std::round(pageWidth * plan.scale))));
        plan.height = std::max(1, std::min(p.maxHeight, static_cast<int>(std::round(pageHeight * plan.scale))));
    } else if (!p.region.Empty()) {
        if (!PixelRect{0, 0, p.fullWidth, p.fullHeight}.Contains(p.region) || p.region.width > RenderSideLimit ||
            static_cast<double>(p.region.width) * p.region.height > DetailPixelLimit) return {};
        return {p.region.width, p.region.height, -p.region.left, -p.region.top, p.fullWidth, p.fullHeight, p.fullWidth / pageWidth};
    } else {
        double scale = PageScale(pageWidth, pageHeight, p.viewportWidth, p.viewportHeight, p.zoom, static_cast<ZoomMode>(p.mode), p.gap);
        auto target = p.print ? LimitRenderSize(pageWidth, pageHeight, scale) : ScreenRenderSize(pageWidth, pageHeight, scale);
        plan.width = target.width; plan.height = target.height; plan.scale = target.scale;
    }
    plan.fullWidth = plan.width; plan.fullHeight = plan.height;
    return plan;
}

struct RenderReplyHeader {
    bool ok = false;
    int width = 0, height = 0;
    double scale = 1, pageWidth = 0, pageHeight = 0, milliseconds = 0;
    PageCoordinates coordinates;
};

inline std::string ToUtf8(const std::wstring& value) {
    int n = WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
    std::string result(n, 0);
    if (n) WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), result.data(), n, nullptr, nullptr);
    return result;
}

class EngineHost {
    bool initialized_ = false;
    FPDF_DOCUMENT pdf_ = nullptr;
    std::wstring path_;
    std::string password_;
    std::map<int, int> originalRotations_;

    FPDF_PAGE LoadPage(int index, int rotation, bool original = false) {
        auto page = FPDF_LoadPage(pdf_, index);
        if (!page) return nullptr;
        auto entry = originalRotations_.find(index);
        if (entry == originalRotations_.end() && (rotation == 0 || original)) return page;
        int current = std::max(0, FPDFPage_GetRotation(page));
        if (entry == originalRotations_.end()) entry = originalRotations_.emplace(index, current).first;
        int desired = (entry->second + (original ? 0 : rotation)) % 4;
        if (current != desired) FPDFPage_SetRotation(page, desired);
        return page;
    }
    static std::vector<TextBox> MatchBoxes(FPDF_PAGE page, FPDF_TEXTPAGE text, PdfTextMatch match) {
        std::vector<TextBox> boxes;
        int count = FPDFText_CountRects(text, match.first, match.count);
        for (int i = 0; i < count && i < 4096; ++i) {
            double left, right, top, bottom;
            if (FPDFText_GetRect(text, i, &left, &top, &right, &bottom))
                boxes.push_back(PageBox(page, left, right, bottom, top));
        }
        return boxes;
    }
public:
    ~EngineHost() {
        if (pdf_) { FPDF_CloseDocument(pdf_); pdf_ = nullptr; }
        if (!password_.empty()) SecureZeroMemory(password_.data(), password_.size());
        if (initialized_) FPDF_DestroyLibrary();
    }
    bool Open(const std::wstring& path, const std::string& password, int& pages, bool& copyAllowed, bool& printAllowed, unsigned long& fpdfError) {
        if (!initialized_) {
            FPDF_LIBRARY_CONFIG config{}; config.version = 2;
            FPDF_InitLibraryWithConfig(&config);
            initialized_ = true;
        }
        if (pdf_) { FPDF_CloseDocument(pdf_); pdf_ = nullptr; }
        originalRotations_.clear();
        path_ = path;
        if (!password_.empty()) SecureZeroMemory(password_.data(), password_.size());
        password_ = password;
        pdf_ = FPDF_LoadDocument(ToUtf8(path_).c_str(), password_.c_str());
        if (!pdf_) {
            fpdfError = FPDF_GetLastError();
            return false;
        }
        pages = FPDF_GetPageCount(pdf_);
        auto perms = FPDF_GetDocPermissions(pdf_);
        copyAllowed = (perms & 16) != 0;
        printAllowed = (perms & 4) != 0;
        fpdfError = 0;
        return true;
    }
    void Render(const RenderParams& p, BinWriter& out) {
        RenderReplyHeader header{};
        std::wstring message;
        std::vector<unsigned char> pixels;
        if (!pdf_) { out.Pod(header); out.WString(message); out.Vec(pixels); return; }
        LARGE_INTEGER start{}, end{}, frequency{};
        QueryPerformanceFrequency(&frequency); QueryPerformanceCounter(&start);
        FPDF_PAGE pdfPage = LoadPage(p.page, p.rotation);
        if (!pdfPage) {
            message = PageFailureMessage(p.page, PageFailure::Read);
            out.Pod(header); out.WString(message); out.Vec(pixels); return;
        }
        double width = FPDF_GetPageWidth(pdfPage), height = FPDF_GetPageHeight(pdfPage);
        if (!(width > 0 && height > 0 && std::isfinite(width) && std::isfinite(height))) {
            FPDF_ClosePage(pdfPage);
            message = PageFailureMessage(p.page, PageFailure::Dimensions);
            out.Pod(header); out.WString(message); out.Vec(pixels); return;
        }
        header.pageWidth = width; header.pageHeight = height;
        auto plan = PlanRender(p, width, height);
        int outW = plan.width, outH = plan.height;
        if (!p.thumbnail) header.coordinates = ReadPageCoordinates(pdfPage);
        if (outW <= 0 || outH <= 0) {
            FPDF_ClosePage(pdfPage);
            message = PageFailureMessage(p.page, PageFailure::Dimensions);
            out.Pod(header); out.WString(message); out.Vec(pixels); return;
        }
        header.width = outW; header.height = outH; header.scale = plan.scale;
        pixels.resize(static_cast<size_t>(outW) * outH * 4);
        FPDF_BITMAP bitmap = FPDFBitmap_CreateEx(outW, outH, FPDFBitmap_BGRA, pixels.data(), outW * 4);
        if (bitmap) {
            FPDFBitmap_FillRect(bitmap, 0, 0, outW, outH, 0xffffffff);
            FPDF_RenderPageBitmap(bitmap, pdfPage, plan.left, plan.top, plan.fullWidth, plan.fullHeight, 0, FPDF_ANNOT);
            FPDFBitmap_Destroy(bitmap);
            header.ok = true;
        } else {
            pixels.clear();
            message = PageFailureMessage(p.page, PageFailure::Memory);
        }
        FPDF_ClosePage(pdfPage);
        QueryPerformanceCounter(&end);
        header.milliseconds = 1000.0 * (end.QuadPart - start.QuadPart) / frequency.QuadPart;
        out.Pod(header); out.WString(message); out.Vec(pixels);
    }
    void Outline(BinWriter& out) {
        DocumentOutline outline = pdf_ ? ReadOutline(pdf_, [] { return false; }) : DocumentOutline{};
        out.Pod(outline.limited);
        DWORD count = static_cast<DWORD>(outline.entries.size());
        out.Pod(count);
        for (const auto& e : outline.entries) {
            out.WString(e.title); out.Pod(e.parent); out.Pod(e.page); out.Dest(e.destination);
        }
    }
    void Links(int page, int rotation, BinWriter& out) {
        std::vector<PageLink> links;
        if (pdf_) {
            if (auto pdfPage = LoadPage(page, rotation)) {
                links = ReadPageLinks(pdf_, pdfPage, [] { return false; });
                FPDF_ClosePage(pdfPage);
            }
        }
        out.Vec(links);
    }
    void FollowLink(int page, double x, double y, int rotation, const DestinationViewport& previous, DestinationNullReader& nulls, BinWriter& out) {
        LinkTarget target;
        if (pdf_) {
            target = ResolvePageLink(pdf_, page, x, y,
                [this, rotation](int index) { return LoadPage(index, rotation); },
                [this, &nulls](PdfDestination& dest, int source, int annotation) {
                    if (!dest.AmbiguousCoordinate()) return;
                    unsigned int mask = 0;
                    if (nulls.Open(path_, password_) && nulls.Read(source, annotation, dest.outlinePath, mask)) dest.ApplyNullMask(mask);
                    else dest.page = -1;
                }, previous);
        }
        out.Link(target);
    }
    void FollowDest(PdfDestination dest, int rotation, const DestinationViewport& previous, DestinationNullReader& nulls, BinWriter& out) {
        LinkTarget target;
        if (pdf_) {
            if (dest.AmbiguousCoordinate()) {
                unsigned int mask = 0;
                if (nulls.Open(path_, password_) && nulls.Read(-1, -1, dest.outlinePath, mask)) dest.ApplyNullMask(mask);
                else dest.page = -1;
            }
            static_cast<DestinationLocation&>(target) = ResolveDestination(pdf_, dest,
                [this, rotation](int index) { return LoadPage(index, rotation); }, previous);
            target.hit = true;
        }
        out.Link(target);
    }
    void Search(const std::wstring& query, int page, bool backwards, bool continuing, int limit, int rotation, const SearchOptions& options, BinWriter& out) {
        int matchPage = -1, matchIndex = -1;
        double pageWidth = 0, pageHeight = 0;
        std::vector<TextBox> boxes;
        if (pdf_ && !query.empty()) {
            int count = FPDF_GetPageCount(pdf_);
            int effLimit = continuing ? limit : (backwards ? 2000000000 : -1);
            for (int step = 0; step <= count; ++step) {
                int index = (page + (backwards ? -step : step) + count) % count;
                auto loaded = LoadPage(index, rotation);
                auto text = loaded ? FPDFText_LoadPage(loaded) : nullptr;
                PdfTextMatch chosen{-1, 0};
                VisitPdfMatches(text, query, options, [&](PdfTextMatch match) {
                    bool eligible = step > 0 || (backwards ? match.first < effLimit : match.first > effLimit);
                    if (eligible) chosen = match;
                    return backwards || !eligible;
                }, [] { return false; });
                if (chosen.first >= 0) {
                    matchPage = index; matchIndex = chosen.first;
                    pageWidth = FPDF_GetPageWidth(loaded); pageHeight = FPDF_GetPageHeight(loaded);
                    boxes = MatchBoxes(loaded, text, chosen);
                }
                if (text) FPDFText_ClosePage(text);
                if (loaded) FPDF_ClosePage(loaded);
                if (chosen.first >= 0) break;
            }
        }
        out.Pod(matchPage); out.Pod(matchIndex); out.Pod(pageWidth); out.Pod(pageHeight); out.Vec(boxes);
    }
    void CountPage(int page, int selectedPage, int selectedIndex, int rotation, const std::wstring& query, const SearchOptions& options, BinWriter& out) {
        int count = 0, ordinalDelta = 0;
        if (pdf_) {
            auto loaded = LoadPage(page, rotation);
            auto text = loaded ? FPDFText_LoadPage(loaded) : nullptr;
            VisitPdfMatches(text, query, options, [&](PdfTextMatch match) {
                if (count < 2000000000) ++count;
                if (page < selectedPage || (page == selectedPage && match.first <= selectedIndex))
                    if (ordinalDelta < 2000000000) ++ordinalDelta;
                return true;
            }, [] { return false; });
            if (text) FPDFText_ClosePage(text);
            if (loaded) FPDF_ClosePage(loaded);
        }
        out.Pod(count); out.Pod(ordinalDelta);
    }
    void PageMatches(int page, int rotation, const std::wstring& query, const SearchOptions& options, BinWriter& out) {
        std::vector<TextBox> boxes;
        if (pdf_) {
            auto loaded = LoadPage(page, rotation);
            auto text = loaded ? FPDFText_LoadPage(loaded) : nullptr;
            VisitPdfMatches(text, query, options, [&](PdfTextMatch match) {
                auto found = MatchBoxes(loaded, text, match);
                for (const auto& box : found) if (boxes.size() < 2000) boxes.push_back(box);
                return boxes.size() < 2000;
            }, [] { return false; });
            if (text) FPDFText_ClosePage(text);
            if (loaded) FPDF_ClosePage(loaded);
        }
        out.Vec(boxes);
    }
    void TextGeometry(int page, int rotation, BinWriter& out) {
        bool copyAllowed = false;
        std::vector<TextBox> boxes;
        std::vector<unsigned int> chars;
        std::wstring message;
        if (pdf_) {
            copyAllowed = (FPDF_GetDocPermissions(pdf_) & 16) != 0;
            FPDF_PAGE pdfPage = LoadPage(page, rotation);
            FPDF_TEXTPAGE text = pdfPage ? FPDFText_LoadPage(pdfPage) : nullptr;
            int count = text ? FPDFText_CountChars(text) : 0;
            if (count > 200000) message = L"Esta página tiene demasiado texto para seleccionar.";
            else if (count > 0) {
                boxes.resize(count); chars.resize(count);
                for (int i = 0; i < count; ++i) {
                    double left, right, bottom, top;
                    if (FPDFText_GetCharBox(text, i, &left, &right, &bottom, &top)) boxes[i] = PageBox(pdfPage, left, right, bottom, top);
                    chars[i] = static_cast<unsigned int>(FPDFText_GetUnicode(text, i));
                }
            }
            if (text) FPDFText_ClosePage(text);
            if (pdfPage) FPDF_ClosePage(pdfPage);
        }
        out.Pod(copyAllowed); out.WString(message); out.Vec(boxes); out.Vec(chars);
    }
    void CopyText(int firstPage, int firstChar, int lastPage, int lastChar, int rotation, BinWriter& out) {
        std::wstring result, message;
        if (pdf_) {
            if (!(FPDF_GetDocPermissions(pdf_) & 16)) message = L"El documento no permite copiar texto con esta contraseña.";
            else {
                for (int i = firstPage; i <= lastPage; ++i) {
                    FPDF_PAGE pdfPage = LoadPage(i, rotation);
                    FPDF_TEXTPAGE text = pdfPage ? FPDFText_LoadPage(pdfPage) : nullptr;
                    if (!text) message = L"No se pudo leer todo el texto seleccionado.";
                    int total = text ? FPDFText_CountChars(text) : 0;
                    int start = i == firstPage ? firstChar : 0;
                    int end = i == lastPage ? std::min(total, lastChar + 1) : total;
                    int count = std::max(0, end - start);
                    if (count > 1000000 || result.size() + count > 1000000) message = L"La selección es demasiado grande para copiar de una vez.";
                    if (message.empty() && count) {
                        std::vector<unsigned short> buffer(static_cast<size_t>(count) + 1);
                        int written = FPDFText_GetText(text, start, count, buffer.data());
                        if (written > 1) {
                            if (!result.empty()) result += L"\r\n";
                            result.append(reinterpret_cast<wchar_t*>(buffer.data()), written - 1);
                        }
                    }
                    if (text) FPDFText_ClosePage(text);
                    if (pdfPage) FPDF_ClosePage(pdfPage);
                    if (!message.empty()) { result.clear(); break; }
                }
            }
        }
        out.WString(result); out.WString(message);
    }
};

} // namespace pdflarge
