#include <windows.h>
#include <fpdfview.h>
#include <fpdf_edit.h>
#include <fpdf_save.h>
#include <fpdf_progressive.h>
#include "../src/document-layout.h"
#include "../src/document-outline.h"
#include "../src/document-links.h"
#include "../src/pdf-search.h"
#include "../src/pdf-errors.h"
#include <atomic>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>
#include <map>
#include <cstdio>
#include <stdexcept>

namespace {
constexpr UINT Ready = WM_APP + 1;
std::string Utf8(const std::wstring& value) {
    int size = WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
    std::string result(size, 0);
    WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), result.data(), size, nullptr, nullptr);
    return result;
}
template<class Char> struct EraseSecretOnExit {
    std::basic_string<Char>& value;
    ~EraseSecretOnExit() { if (!value.empty()) SecureZeroMemory(value.data(), value.size() * sizeof(Char)); }
};
void Check(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
}
#include "../src/pdf-worker.h"
namespace {
struct Capture {
    std::deque<std::unique_ptr<Result>> results;
    void Pump() {
        MSG message{};
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&message);
    }
    std::unique_ptr<Result> Wait(const std::function<bool(const Result&)>& accepts) {
        ULONGLONG deadline = GetTickCount64() + 15000;
        do {
            Pump();
            for (auto it = results.begin(); it != results.end(); ++it) if (accepts(**it)) {
                auto result = std::move(*it); results.erase(it); return result;
            }
            MsgWaitForMultipleObjects(0, nullptr, FALSE, 20, QS_ALLINPUT);
        } while (GetTickCount64() < deadline);
        throw std::runtime_error("worker result timeout");
    }
};
LRESULT CALLBACK CaptureProc(HWND window, UINT message, WPARAM wp, LPARAM lp) {
    if (message == WM_NCCREATE)
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams));
    if (message == Ready) {
        auto capture = reinterpret_cast<Capture*>(GetWindowLongPtrW(window, GWLP_USERDATA));
        capture->results.emplace_back(reinterpret_cast<Result*>(lp)); return 0;
    }
    return DefWindowProcW(window, message, wp, lp);
}
struct Writer : FPDF_FILEWRITE {
    std::string bytes;
    Writer() { version = 1; WriteBlock = [](FPDF_FILEWRITE* self, const void* data, unsigned long size) -> int {
        static_cast<Writer*>(self)->bytes.append(static_cast<const char*>(data), size); return 1;
    }; }
};
void TestQueue() {
    PdfJobQueue queue;
    int counts = 0, previews = 0, rendering = 0;
    queue.PushBackground([&] { ++counts; });
    for (int scroll = 0; scroll < 10000; ++scroll) {
        queue.CancelThumbnails();
        for (int page = 0; page < 8; ++page)
            queue.PushBackground([&, scroll] { Check(scroll == 9999, "stale thumbnail reached renderer"); ++previews; }, true);
        Check(queue.BackgroundCount() == 9, "rapid scroll keeps a bounded pending viewport");
    }
    queue.Push([&] { ++rendering; });
    queue.Take()();
    Check(rendering == 1 && previews == 0 && counts == 0, "document rendering takes priority over background work");
    while (!queue.Empty()) queue.Take()();
    Check(previews == 8 && counts == 1, "cancellation keeps the current viewport and search count");
}
void MakeFixture(const std::wstring& path) {
    FPDF_InitLibrary(); auto pdf = FPDF_CreateNewDocument();
    Check(pdf != nullptr, "create PDF");
    for (int i = 0; i < 64; ++i) {
        auto page = FPDFPage_New(pdf, i, 612, 792); Check(page != nullptr, "create page");
        auto object = FPDFPageObj_NewTextObj(pdf, "Helvetica", 16); Check(object != nullptr, "create text");
        const wchar_t* text = i == 0 ? L"Chucao CHUCAO chucao Chucaos preChucao caf\u00e9 cafe CAF\u00c9 cafetera" :
            i == 1 ? L"Chucao caf\u00e9" : L"Otra pagina sin coincidencias";
        Check(FPDFText_SetText(object, reinterpret_cast<FPDF_WIDESTRING>(text)) != 0, "set text");
        FPDFPageObj_Transform(object, 1, 0, 0, 1, 24, 730);
        FPDFPage_InsertObject(page, object); Check(FPDFPage_GenerateContent(page) != 0, "generate content");
        FPDF_ClosePage(page);
    }
    auto page = FPDF_LoadPage(pdf, 0); auto text = FPDFText_LoadPage(page);
    auto count = [&](const wchar_t* query, SearchOptions options) {
        int found = 0;
        VisitPdfMatches(text, query, options, [&](PdfTextMatch match) {
            Check(match.first >= 0 && match.count > 0, "normalized match maps to source characters");
            std::wstring selected(static_cast<size_t>(match.count) + 2, 0);
            int copied = FPDFText_GetText(text, match.first, match.count, reinterpret_cast<unsigned short*>(selected.data()));
            Check(copied > 0, "copy original match span"); selected.resize(copied - 1);
            auto original = options.ignoreAccents ? SearchFold(selected) : selected;
            auto expected = options.ignoreAccents ? SearchFold(query) : std::wstring(query);
            Check(CompareStringOrdinal(original.c_str(), static_cast<int>(original.size()), expected.c_str(),
                static_cast<int>(expected.size()), !options.matchCase) == CSTR_EQUAL, "match span preserves original text positions");
            ++found; return true;
        }, [] { return false; });
        return found;
    };
    SearchOptions options;
    Check(count(L"Chucao", options) == 5, "case-insensitive substrings");
    options.matchCase = true; Check(count(L"Chucao", options) == 3, "case-sensitive substrings");
    options.wholeWords = true; Check(count(L"Chucao", options) == 1, "case and whole words combined");
    options.matchCase = false; Check(count(L"Chucao", options) == 3, "whole words exclude prefixes and suffixes");
    options = {}; Check(count(L"cafe", options) == 2, "accents distinguished by default");
    options.ignoreAccents = true; Check(count(L"cafe", options) == 4, "accents ignored with original glyph mapping");
    options.wholeWords = true; Check(count(L"cafe", options) == 3, "whole words with ignored accents");
    options.matchCase = true; Check(count(L"cafe", options) == 2, "case-sensitive folded whole words");
    Check(SearchFold(L"cafe\u0301") == L"cafe" && SearchFold(L"CAF\u00c9") == L"CAFE", "precomposed and combining accents");
    int visited = 0;
    VisitPdfMatches(text, L"Chucao", {}, [&](PdfTextMatch) { ++visited; return false; }, [] { return false; });
    Check(visited == 1, "visitor early exit");
    VisitPdfMatches(text, L"Chucao", {}, [&](PdfTextMatch) { ++visited; return true; }, [] { return true; });
    Check(visited == 1, "cancel before native matching");
    int polls = 0;
    VisitPdfMatches(text, L"cafe", options, [&](PdfTextMatch) { ++visited; return true; }, [&] { return ++polls > 1; });
    Check(visited == 1, "cancel folded text extraction");
    FPDFText_ClosePage(text); FPDF_ClosePage(page);
    Writer writer; Check(FPDF_SaveAsCopy(pdf, &writer, FPDF_NO_INCREMENTAL) != 0, "save fixture");
    FPDF_CloseDocument(pdf); FPDF_DestroyLibrary();
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    Check(file != INVALID_HANDLE_VALUE, "create fixture file"); DWORD written = 0;
    bool ok = WriteFile(file, writer.bytes.data(), static_cast<DWORD>(writer.bytes.size()), &written, nullptr) && written == writer.bytes.size();
    CloseHandle(file); Check(ok, "write fixture");
}
}
int wmain(int argc, wchar_t** argv) {
    if (argc != 2) return 2;
    Capture capture; HWND window = nullptr; std::unique_ptr<PdfWorker> worker;
    try {
        TestQueue();
        std::wstring folder = argv[1]; CreateDirectoryW(folder.c_str(), nullptr);
        auto path = folder + L"\\search-caf\u00e9.pdf"; MakeFixture(path);
        WNDCLASSW cls{}; cls.lpfnWndProc = CaptureProc; cls.hInstance = GetModuleHandleW(nullptr); cls.lpszClassName = L"ChucaoSearchWorkerTest";
        Check(RegisterClassW(&cls) != 0, "register test window");
        window = CreateWindowW(cls.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, cls.hInstance, &capture);
        Check(window != nullptr, "message-only test window"); worker = std::make_unique<PdfWorker>(window);
        worker->Load(path, L"", 1);
        auto opened = capture.Wait([](const Result& r) { return r.kind == Result::Opened; });
        Check(opened->pages == 64, "worker opened all fixture pages");
        SearchOptions options; options.wholeWords = true;
        unsigned long long ticket = 0;
        auto search = [&](const std::wstring& query, int page, bool backwards = false) {
            ticket = worker->Search(query, page, 1, backwards, options);
            auto result = capture.Wait([&](const Result& r) { return r.kind == Result::Search && r.revision == ticket; });
            Check(result->match >= 0 && !result->boxes.empty(), "worker found match and geometry"); return result;
        };
        auto first = search(L"Chucao", 0); int firstIndex = first->match;
        auto next = search(L"Chucao", 0); Check(next->page == 0 && next->match > firstIndex, "next match on page");
        auto previous = search(L"Chucao", 0, true); Check(previous->match == firstIndex, "previous match on page");
        auto wrappedBack = search(L"Chucao", 0, true); Check(wrappedBack->page == 1, "backward wraps through document");
        worker->CountMatches(L"Chucao", options, 1, ticket, 1, wrappedBack->match);
        auto counted = capture.Wait([&](const Result& r) { return r.kind == Result::SearchCount && r.revision == ticket && r.complete; });
        Check(counted->match == 4 && counted->ordinal == 4, "document count and selected ordinal");
        auto wrappedForward = search(L"Chucao", 1); Check(wrappedForward->page == 0 && wrappedForward->match == firstIndex, "forward wraps to first match");
        worker->CountMatches(L"Chucao", options, 1, ticket, 0, firstIndex);
        counted = capture.Wait([&](const Result& r) { return r.kind == Result::SearchCount && r.revision == ticket && r.complete; });
        Check(counted->match == 4 && counted->ordinal == 1, "cached count follows current selection");
        options.highlightAll = true;
        auto highlightedNext = search(L"Chucao", 0);
        Check(highlightedNext->match > firstIndex, "highlight toggle preserves F3 navigation");
        worker->PageMatches(0, L"Chucao", options, 1, ticket);
        auto highlights = capture.Wait([&](const Result& r) { return r.kind == Result::SearchHighlights && r.revision == ticket; });
        Check(highlights->boxes.size() == 3, "highlight all matching whole words");
        worker->CountMatches(L"Chucao", options, 1, ticket, 0, highlightedNext->match);
        counted = capture.Wait([&](const Result& r) { return r.kind == Result::SearchCount && r.revision == ticket && r.complete; });
        Check(counted->match == 4 && counted->ordinal == 2, "highlight toggle preserves cached count and ordinal");
        options = {};
        auto counting = search(L"pagina", 0);
        worker->CountMatches(L"pagina", options, 1, ticket, counting->page, counting->match);
        capture.Wait([&](const Result& r) { return r.kind == Result::SearchCount && r.revision == ticket && !r.complete; });
        worker->CancelSearch();
        auto changed = search(L"cafe", 0);
        worker->CountMatches(L"cafe", options, 1, ticket, changed->page, changed->match);
        counted = capture.Wait([&](const Result& r) { return r.kind == Result::SearchCount && r.revision == ticket && r.complete; });
        Check(counted->text == L"cafe" && counted->match == 2, "changed query replaces in-flight count");
        options.ignoreAccents = true; options.wholeWords = true;
        auto folded = search(L"cafe", 0);
        worker->CountMatches(L"cafe", options, 1, ticket, folded->page, folded->match);
        counted = capture.Wait([&](const Result& r) { return r.kind == Result::SearchCount && r.revision == ticket && r.complete; });
        Check(counted->match == 4, "folded document count");
        unsigned long long batch = 0; int expectedPage = 0;
        for (int scroll = 0; scroll < 500; ++scroll) {
            batch = worker->StartThumbnailBatch(); expectedPage = (scroll * 17) % 64;
            worker->RenderThumbnail(expectedPage, 72, 96, 1, batch);
        }
        worker->Render({0}, 800, 600, 0, ZoomMode::FitWidth, 24, 1, 777);
        auto image = capture.Wait([](const Result& r) { return r.kind == Result::Image && r.viewVersion == 777; });
        Check(image->page == 0 && !image->pixels.empty(), "document render survives preview stress");
        auto thumbnail = capture.Wait([&](const Result& r) { return r.kind == Result::Thumbnail && r.revision == batch; });
        Check(thumbnail->page == expectedPage && !thumbnail->pixels.empty() && thumbnail->pixels.size() <= 72 * 96 * 4,
            "latest thumbnail viewport finishes within render bounds");
        worker->CountMatches(L"cafe", options, 1, ticket, folded->page, folded->match);
        worker->Close(2);
        capture.Wait([](const Result& r) { return r.kind == Result::Closed && r.document == 2; });
        worker.reset(); capture.Pump(); capture.results.clear(); DestroyWindow(window); window = nullptr;
        std::puts("search/worker: options, accents, glyphs, counts, wrap, stale queries, 10000 viewport cancellations, foreground priority and close OK");
        return 0;
    } catch (const std::exception& error) {
        worker.reset(); capture.Pump(); capture.results.clear(); if (window) DestroyWindow(window);
        std::fprintf(stderr, "%s\n", error.what()); return 1;
    }
}
