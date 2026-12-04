#pragma once
#include <windows.h>
#include <fpdf_text.h>
#include <algorithm>
#include <functional>
#include <string>
#include <vector>

struct SearchOptions {
    bool matchCase = false, wholeWords = false, ignoreAccents = false, highlightAll = false;
    // Highlighting only changes presentation, not the query or its navigation.
    bool SameQueryOptions(const SearchOptions& other) const {
        return matchCase == other.matchCase && wholeWords == other.wholeWords &&
            ignoreAccents == other.ignoreAccents;
    }
};
struct PdfTextMatch { int first = 0, count = 0; };
inline std::wstring SearchFold(const std::wstring& text) {
    int length = FoldStringW(MAP_COMPOSITE, text.data(), static_cast<int>(text.size()), nullptr, 0);
    if (!length) return text;
    std::wstring decomposed(length, 0), result;
    if (!FoldStringW(MAP_COMPOSITE, text.data(), static_cast<int>(text.size()), &decomposed[0], length)) return text;
    std::vector<WORD> types(length);
    if (!GetStringTypeW(CT_CTYPE3, decomposed.data(), length, types.data())) return text;
    for (int i = 0; i < length; ++i)
        if (!(types[i] & (C3_NONSPACING | C3_DIACRITIC))) result += decomposed[i];
    return result;
}
inline bool SearchWordCharacter(wchar_t value) {
    WORD type = 0;
    return value == L'_' || (GetStringTypeW(CT_CTYPE1, &value, 1, &type) && (type & (C1_ALPHA | C1_DIGIT)));
}
// Visit matches without retaining a document-sized result list. Return false to stop.
inline void VisitPdfMatches(FPDF_TEXTPAGE page, const std::wstring& query, const SearchOptions& options,
    const std::function<bool(PdfTextMatch)>& visit, const std::function<bool()>& cancelled) {
    if (!page || query.empty() || cancelled()) return;
    if (!options.ignoreAccents) {
        unsigned long flags = (options.matchCase ? FPDF_MATCHCASE : 0) | (options.wholeWords ? FPDF_MATCHWHOLEWORD : 0);
        auto find = FPDFText_FindStart(page, reinterpret_cast<FPDF_WIDESTRING>(query.c_str()), flags, 0);
        if (!find) return;
        while (!cancelled() && FPDFText_FindNext(find)) {
            if (!visit({FPDFText_GetSchResultIndex(find), FPDFText_GetSchCount(find)})) break;
        }
        FPDFText_FindClose(find); return;
    }
    auto term = SearchFold(query); if (term.empty()) return;
    int count = FPDFText_CountChars(page);
    // Bound the extra normalized text/mapping for malformed or pathological pages.
    if (count < 0 || count > 2000000) return;
    std::wstring text; std::vector<int> glyphs;
    for (int i = 0; i < count; ++i) {
        if ((i & 255) == 0 && cancelled()) return;
        unsigned int code = FPDFText_GetUnicode(page, i);
        if (!code || code > 0x10ffff) continue;
        std::wstring unit;
        if (code <= 0xffff) unit += static_cast<wchar_t>(code);
        else { code -= 0x10000; unit += static_cast<wchar_t>(0xd800 + (code >> 10)); unit += static_cast<wchar_t>(0xdc00 + (code & 1023)); }
        unit = SearchFold(unit);
        text += unit; glyphs.insert(glyphs.end(), unit.size(), i);
    }
    size_t offset = 0;
    while (offset < text.size() && !cancelled()) {
        int found = FindStringOrdinal(FIND_FROMSTART, text.data() + offset, static_cast<int>(text.size() - offset),
            term.data(), static_cast<int>(term.size()), !options.matchCase);
        if (found < 0) break;
        size_t first = offset + found, end = first + term.size();
        bool whole = (!first || !SearchWordCharacter(text[first - 1])) &&
            (end == text.size() || !SearchWordCharacter(text[end]));
        if ((!options.wholeWords || whole) && !visit({glyphs[first], glyphs[end - 1] - glyphs[first] + 1})) break;
        offset = end;
    }
}
