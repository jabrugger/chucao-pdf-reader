// Worker behaviour that needs no window: printing in the background, visible-area
// renders of large pages and replies when memory runs out.
#include <windows.h>
#include <fpdfview.h>
#include <fpdf_edit.h>
#include <fpdf_progressive.h>
#include "../src/document-layout.h"
#include "../src/document-outline.h"
#include "../src/document-links.h"
#include "../src/pdf-search.h"
#include "../src/pdf-errors.h"
#include <atomic>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <new>
#include <stdexcept>
#include <thread>

// Allocations above the limit fail as if the machine had no memory left.
static std::atomic<size_t> allocationLimit{static_cast<size_t>(-1)};
void* operator new(size_t size) {
    if (size > allocationLimit) throw std::bad_alloc();
    if (void* memory = std::malloc(size ? size : 1)) return memory;
    throw std::bad_alloc();
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, size_t) noexcept { std::free(memory); }

// A printer that only counts. The device context is a small memory bitmap.
static std::atomic<int> endedPages{0}, endedDocuments{0}, abortedDocuments{0}, failAtPage{0};
static HANDLE firstPagePrinted = nullptr;
// While reset, the printer stops after a page: the test can act in the middle of a
// job on any computer, without heavy pages or guessing times.
static HANDLE printerReady = nullptr;
static int CountStartDoc(HDC, const DOCINFOW*) { return 1; }
static int CountStartPage(HDC) { return failAtPage && endedPages + 1 >= failAtPage ? 0 : 1; }
static int CountEndPage(HDC) { ++endedPages; SetEvent(firstPagePrinted); WaitForSingleObject(printerReady, 10000); return 1; }
static int CountEndDoc(HDC) { ++endedDocuments; return 1; }
static int CountAbortDoc(HDC) { ++abortedDocuments; return 1; }
#define StartDocW CountStartDoc
#define StartPage CountStartPage
#define EndPage CountEndPage
#define EndDoc CountEndDoc
#define AbortDoc CountAbortDoc

namespace {
constexpr UINT Ready = WM_APP + 1;
std::string Utf8(const std::wstring& value) {
    int n = WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
    std::string result(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), result.data(), n, nullptr, nullptr); return result;
}
template<class Char> struct EraseSecretOnExit {
    std::basic_string<Char>& value;
    ~EraseSecretOnExit() { if (!value.empty()) SecureZeroMemory(value.data(), value.size() * sizeof(Char)); }
};
void Check(bool value, const char* message) { if (!value) throw std::runtime_error(message); }
}
#include "../src/pdf-worker.h"
namespace {
// Prints where the time goes and, on a timeout, what the worker had done so far.
struct Capture {
    ULONGLONG started = GetTickCount64();
    std::deque<std::unique_ptr<Result>> results;
    std::vector<Result::Kind> order;
    void Pump() { MSG msg{}; while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&msg); }
    std::unique_ptr<Result> Wait(Result::Kind kind, unsigned long long document) {
        ULONGLONG deadline = GetTickCount64() + 20000;
        do {
            Pump();
            for (auto it = results.begin(); it != results.end(); ++it) if ((*it)->kind == kind && (*it)->document == document) {
                auto result = std::move(*it); results.erase(it);
                std::printf("  %llu ms: kind %d, document %llu, page %d, %d printed\n", GetTickCount64() - started,
                    static_cast<int>(kind), document, result->page, endedPages.load());
                std::fflush(stdout);
                return result;
            }
            MsgWaitForMultipleObjects(0, nullptr, FALSE, 10, QS_ALLINPUT);
        } while (GetTickCount64() < deadline);
        std::string detail = "timeout waiting for kind " + std::to_string(kind) + " of document " + std::to_string(document) +
            " with " + std::to_string(endedPages) + " pages printed; unread results:";
        for (const auto& result : results) detail += " [kind " + std::to_string(result->kind) + ", document " +
            std::to_string(result->document) + ", page " + std::to_string(result->page) + ": " + Utf8(result->message) + "]";
        throw std::runtime_error(detail);
    }
    void Clear() { Pump(); results.clear(); order.clear(); }
};
LRESULT CALLBACK CaptureProc(HWND window, UINT message, WPARAM wp, LPARAM lp) {
    if (message == WM_NCCREATE) SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams));
    if (message == Ready) {
        auto capture = reinterpret_cast<Capture*>(GetWindowLongPtrW(window, GWLP_USERDATA));
        capture->results.emplace_back(reinterpret_cast<Result*>(lp)); capture->order.push_back(capture->results.back()->kind); return 0;
    }
    return DefWindowProcW(window, message, wp, lp);
}
void WritePdf(const std::wstring& path, int pages, int width, int height, int lines) {
    std::vector<std::string> objects{"<< /Type /Catalog /Pages 2 0 R >>"};
    std::string kids;
    for (int i = 0; i < pages; ++i) kids += std::to_string(3 + i * 2) + " 0 R ";
    objects.push_back("<< /Type /Pages /Count " + std::to_string(pages) + " /Kids [" + kids + "] >>");
    for (int i = 0; i < pages; ++i) {
        objects.push_back("<< /Type /Page /Parent 2 0 R /MediaBox [0 0 " + std::to_string(width) + " " + std::to_string(height) +
            "] /Contents " + std::to_string(4 + i * 2) + " 0 R >>");
        std::string content; char line[96]{};
        for (int k = 0; k < lines; ++k) {
            sprintf_s(line, "%d %d m %d %d l S\n", (k * 37 + i) % width, (k * 91) % height, (k * 53) % width, (k * 17 + i) % height);
            content += line;
        }
        objects.push_back("<< /Length " + std::to_string(content.size()) + " >>\nstream\n" + content + "endstream");
    }
    std::string bytes = "%PDF-1.7\n"; std::vector<size_t> offsets;
    for (size_t i = 0; i < objects.size(); ++i) { offsets.push_back(bytes.size()); bytes += std::to_string(i + 1) + " 0 obj\n" + objects[i] + "\nendobj\n"; }
    size_t xref = bytes.size(); bytes += "xref\n0 " + std::to_string(objects.size() + 1) + "\n0000000000 65535 f \n";
    for (auto offset : offsets) { char line[32]{}; sprintf_s(line, "%010llu 00000 n \n", static_cast<unsigned long long>(offset)); bytes += line; }
    bytes += "trailer\n<< /Size " + std::to_string(objects.size() + 1) + " /Root 1 0 R >>\nstartxref\n" + std::to_string(xref) + "\n%%EOF\n";
    std::ofstream out(std::filesystem::path(path), std::ios::binary); out << bytes; Check(out.good(), "write fixture");
}
HDC TestPrinter() {
    // The worker deletes the device context; the bitmap goes with the process.
    HDC screen = GetDC(nullptr), dc = CreateCompatibleDC(screen);
    SelectObject(dc, CreateCompatibleBitmap(screen, 600, 800)); ReleaseDC(nullptr, screen);
    Check(dc != nullptr, "memory printer"); return dc;
}
void ResetPrinter() { endedPages = endedDocuments = abortedDocuments = failAtPage = 0; ResetEvent(firstPagePrinted); }
}
int wmain(int argc, wchar_t** argv) {
    if (argc == 3 && std::wstring(argv[1]) == L"--pdf-source-service") return pdfsource::Service(argv[2]);
    if (argc != 2) return 2;
    try {
        auto folder = std::filesystem::path(argv[1]); std::filesystem::create_directories(folder);
        auto file = [&](const wchar_t* name) { return (folder / name).wstring(); };
        wchar_t self[32768]{}; Check(GetModuleFileNameW(nullptr, self, 32768) > 0, "test helper path");
        firstPagePrinted = CreateEventW(nullptr, TRUE, FALSE, nullptr); printerReady = CreateEventW(nullptr, TRUE, TRUE, nullptr);
        Capture capture; WNDCLASSW cls{}; cls.lpfnWndProc = CaptureProc; cls.hInstance = GetModuleHandleW(nullptr); cls.lpszClassName = L"ChucaoWorkerTest"; RegisterClassW(&cls);
        HWND window = CreateWindowW(cls.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, cls.hInstance, &capture);
        Check(window != nullptr, "message-only window");
        constexpr int Pages = 24;
        auto printed = file(L"imprimir con espacios.pdf"), other = file(L"other.pdf"), poster = file(L"large-page.pdf");
        WritePdf(printed, Pages, 595, 842, 200); WritePdf(other, 2, 595, 842, 10); WritePdf(poster, 2, 2384, 3370, 4000);
        const std::wstring sent = L"Documento enviado a la impresora.";
        auto complete = [&](const Result& result) {
            return result.message == sent && endedPages == Pages && endedDocuments == 1 && abortedDocuments == 0;
        };
        {
            PdfWorker worker(window, self);
            worker.Load(printed, L"", 1); capture.Wait(Result::Opened, 1);
            ResetPrinter(); worker.PrintDocument(TestPrinter(), 0, Pages - 1, 1);
            Check(complete(*capture.Wait(Result::Printed, 1)), "print every page");

            // Reading goes on while printing: a render asked for later arrives first.
            capture.Clear(); ResetPrinter(); ResetEvent(printerReady); worker.PrintDocument(TestPrinter(), 0, Pages - 1, 1);
            Check(WaitForSingleObject(firstPagePrinted, 10000) == WAIT_OBJECT_0, "printing started");
            worker.SetRotation(1, 1);
            for (int i = 0; i < 6; ++i) worker.Render({i}, 800, 800, 1, ZoomMode::Manual, 24, 1, 1); // Cancels the previous one.
            SetEvent(printerReady);
            auto result = capture.Wait(Result::Printed, 1);
            Check(complete(*result), "rotation and cancelled renders do not touch the printed copy");
            auto image = std::find(capture.order.begin(), capture.order.end(), Result::Image);
            Check(image != capture.order.end() && image < std::find(capture.order.begin(), capture.order.end(), Result::Printed), "the reader keeps drawing while it prints");

            // Changing tabs used to abort the job without a word.
            capture.Clear(); ResetPrinter(); ResetEvent(printerReady); worker.PrintDocument(TestPrinter(), 0, Pages - 1, 1);
            Check(WaitForSingleObject(firstPagePrinted, 10000) == WAIT_OBJECT_0, "printing started before the tab change");
            worker.Load(other, L"", 2);
            Check(endedPages == 1, "the tab change happened during the job");
            SetEvent(printerReady);
            Check(capture.Wait(Result::Opened, 2)->pages == 2, "the other tab opens while printing");
            Check(complete(*capture.Wait(Result::Printed, 1)), "printing survives a tab change");

            // The file can disappear after opening it (temporary attachments).
            worker.Load(printed, L"", 3); capture.Wait(Result::Opened, 3);
            auto moved = file(L"moved.pdf"); std::filesystem::remove(moved); std::filesystem::rename(printed, moved);
            ResetPrinter(); worker.PrintDocument(TestPrinter(), 0, Pages - 1, 3);
            Check(complete(*capture.Wait(Result::Printed, 3)), "print the open document after its file moved");
            std::filesystem::rename(moved, printed);

            ResetPrinter(); failAtPage = 4; worker.PrintDocument(TestPrinter(), 0, Pages - 1, 3);
            result = capture.Wait(Result::Printed, 3);
            Check(result->message != sent && endedPages == 3 && endedDocuments == 0 && abortedDocuments == 1, "a printer error is reported and aborts the job");

            // Large pages: the visible part has the same pixels as the whole page.
            worker.Render({0}, 800, 800, 2, ZoomMode::Manual, 24, 3, 10);
            auto whole = capture.Wait(Result::Image, 3);
            PixelRect region{301, 517, 400, 300};
            worker.Render({}, 800, 800, 2, ZoomMode::Manual, 24, 3, 11, {{0, region, whole->width, whole->height}});
            auto detail = capture.Wait(Result::Detail, 3);
            bool same = detail->width == region.width && detail->height == region.height && !detail->pixels.empty();
            // Clipping changes antialiasing by up to 3 levels; one pixel of offset, by over 250.
            for (int y = 0; same && y < region.height; ++y) for (int x = 0; same && x < region.width * 4; ++x)
                same = std::abs(detail->pixels[static_cast<size_t>(y) * region.width * 4 + x] -
                    whole->pixels[(static_cast<size_t>(region.top + y) * whole->width + region.left) * 4 + x]) <= 8;
            Check(same, "detail pixels match the whole page");
            worker.Load(poster, L"", 4); capture.Wait(Result::Opened, 4);
            worker.Render({0}, 800, 800, 4, ZoomMode::Manual, 24, 4, 12, {{0, {4000, 6000, 1600, 1200}, 9536, 13480}});
            auto preview = capture.Wait(Result::Image, 4);
            Check(static_cast<double>(preview->width) * preview->height <= PreviewPixelLimit, "large page keeps a small preview");
            detail = capture.Wait(Result::Detail, 4);
            Check(detail->width == 1600 && detail->height == 1200 && detail->fullWidth == 9536, "large page detail at 400 %");
            worker.Render({}, 800, 800, 4, ZoomMode::Manual, 24, 4, 13, {{0, {9000, 0, 1600, 1200}, 9536, 13480}});
            Check(capture.Wait(Result::Detail, 4)->pixels.empty(), "a region outside the page is refused");

            // Running out of memory costs one page, not the application.
            capture.Clear(); allocationLimit = 1024 * 1024;
            worker.Render({0, 1}, 800, 800, 1, ZoomMode::Manual, 24, 4, 14);
            auto first = capture.Wait(Result::Failure, 4), second = capture.Wait(Result::Failure, 4);
            allocationLimit = static_cast<size_t>(-1);
            Check(first->page == 0 && second->page == 1 && first->message == PageFailureMessage(0, PageFailure::Memory), "each page reports the lack of memory");
            worker.Render({0}, 800, 800, 1, ZoomMode::Manual, 24, 4, 15);
            Check(!capture.Wait(Result::Image, 4)->pixels.empty(), "the worker survives and draws again");
        }
        {
            auto worker = std::make_unique<PdfWorker>(window, self);
            worker->Load(printed, L"", 20); capture.Wait(Result::Opened, 20);
            ResetPrinter(); ResetEvent(printerReady); worker->PrintDocument(TestPrinter(), 0, Pages - 1, 20);
            Check(WaitForSingleObject(firstPagePrinted, 10000) == WAIT_OBJECT_0, "printing started before closing");
            // The printer answers only after the shutdown has begun.
            std::thread printer([] { Sleep(200); SetEvent(printerReady); });
            worker.reset(); printer.join();
            Check(endedPages < Pages && endedDocuments == 0 && abortedDocuments == 1, "closing the application aborts the job once");
        }
        capture.Clear(); DestroyWindow(window); CloseHandle(firstPagePrinted); CloseHandle(printerReady);
        std::puts("worker: background printing, tab change, moved file, printer error, shutdown, large page detail and low memory OK");
        return 0;
    } catch (const std::exception& error) { std::fprintf(stderr, "worker-test: %s\n", error.what()); return 1; }
}
