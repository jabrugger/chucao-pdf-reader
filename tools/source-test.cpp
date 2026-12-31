#include <windows.h>
#include <winioctl.h>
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
#include <deque>
#include <memory>
#include <mutex>
#include <thread>
#include <map>
#include <cstdio>
#include <fstream>
#include <filesystem>
#include <stdexcept>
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
struct Capture {
    std::deque<std::unique_ptr<Result>> results;
    std::unique_ptr<Result> Wait(Result::Kind kind, unsigned long long document) {
        ULONGLONG deadline = GetTickCount64() + 10000;
        do {
            MSG msg{}; while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&msg);
            for (auto it = results.begin(); it != results.end(); ++it) if ((*it)->kind == kind && (*it)->document == document) {
                auto result = std::move(*it); results.erase(it); return result;
            }
            MsgWaitForMultipleObjects(0, nullptr, FALSE, 10, QS_ALLINPUT);
        } while (GetTickCount64() < deadline);
        throw std::runtime_error("worker result timeout");
    }
};
LRESULT CALLBACK CaptureProc(HWND window, UINT message, WPARAM wp, LPARAM lp) {
    if (message == WM_NCCREATE) SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams));
    if (message == Ready) { reinterpret_cast<Capture*>(GetWindowLongPtrW(window, GWLP_USERDATA))->results.emplace_back(reinterpret_cast<Result*>(lp)); return 0; }
    return DefWindowProcW(window, message, wp, lp);
}
std::wstring EventName(DWORD pid, const wchar_t* suffix) { return L"Local\\ChucaoSourceTest-" + std::to_wstring(pid) + suffix; }
void WritePdf(const std::wstring& path, const std::string& mode, const std::string& parameter, bool named = false, bool heavy = false, bool rotated = false) {
    std::string dest = "[4 0 R /" + mode + (parameter.empty() ? "" : " " + parameter) + "]";
    std::string selected = named ? "(chapter)" : dest;
    std::string content = (heavy ? std::string(256 * 1024, ' ') : "") + std::string("0 0 100 100 re f\n");
    std::vector<std::string> objects{
        "<< /Type /Catalog /Pages 2 0 R /Outlines 5 0 R /Names << /Dests << /Names [(chapter) " + dest + "] >> >> >>",
        "<< /Type /Pages /Count 2 /Kids [3 0 R 4 0 R] >>",
        "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 600 800] /Annots [8 0 R] /Contents 9 0 R >>",
        "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 600 800] " + std::string(rotated ? "/Rotate 90 " : "") + "/Contents 9 0 R >>",
        "<< /Type /Outlines /First 6 0 R /Last 6 0 R /Count 2 >>",
        "<< /Title (parent) /Parent 5 0 R /First 7 0 R /Last 7 0 R /Count 1 >>",
        "<< /Title (chapter) /Parent 6 0 R /A << /S /GoTo /D " + selected + " >> >>",
        "<< /Type /Annot /Subtype /Link /Rect [50 650 150 750] /A << /S /GoTo /D " + selected + " >> >>",
        "<< /Length " + std::to_string(content.size()) + " >>\nstream\n" + content + "endstream"
    };
    std::string bytes = "%PDF-1.7\n"; std::vector<size_t> offsets{0};
    for (size_t i = 0; i < objects.size(); ++i) { offsets.push_back(bytes.size()); bytes += std::to_string(i + 1) + " 0 obj\n" + objects[i] + "\nendobj\n"; }
    size_t xref = bytes.size(); bytes += "xref\n0 " + std::to_string(offsets.size()) + "\n0000000000 65535 f \n";
    for (size_t i = 1; i < offsets.size(); ++i) { char line[32]{}; sprintf_s(line, "%010llu 00000 n \n", static_cast<unsigned long long>(offsets[i])); bytes += line; }
    bytes += "trailer\n<< /Size " + std::to_string(offsets.size()) + " /Root 1 0 R >>\nstartxref\n" + std::to_string(xref) + "\n%%EOF\n";
    std::ofstream out(std::filesystem::path(path), std::ios::binary); out << bytes; Check(out.good(), "write fixture");
}
void Command(const std::wstring& executable, const std::wstring& args) {
    std::wstring command = pdfsource::Quote(executable) + L" " + args;
    STARTUPINFOW startup{sizeof(startup)}; PROCESS_INFORMATION process{};
    Check(CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process) != FALSE, "start qpdf fixture generator");
    DWORD exitCode = 1; DWORD waited = WaitForSingleObject(process.hProcess, 10000);
    if (waited == WAIT_TIMEOUT) TerminateProcess(process.hProcess, 1);
    GetExitCodeProcess(process.hProcess, &exitCode); CloseHandle(process.hThread); CloseHandle(process.hProcess);
    Check(waited == WAIT_OBJECT_0 && exitCode == 0, "generate compressed/encrypted fixture");
}
}
int wmain(int argc, wchar_t** argv) {
    if (argc == 3 && std::wstring(argv[1]) == L"--pdf-source-service") {
        return pdfsource::Service(argv[2], [](const std::wstring& path, const pdfsource::Request& request) {
            // Derive the test parent's PID from the private pipe name.
            auto filename = std::filesystem::path(path).filename().wstring();
            // An engine that dies while answering, as a damaged PDF could cause.
            if (filename.find(L"crash-render") == 0 && request.command == pdfsource::EngineRender) ExitProcess(9);
            if (filename.find(L"crash-") == 0 && request.command != pdfsource::Open && request.command != pdfsource::EngineOpen &&
                request.command != pdfsource::EngineRender) ExitProcess(9);
            if (filename.find(L"slow-") != 0) return;
            auto dash = filename.find(L'-', 5); if (dash == std::wstring::npos) return;
            DWORD pid = wcstoul(filename.substr(5, dash - 5).c_str(), nullptr, 10);
            HANDLE armed = OpenEventW(SYNCHRONIZE, FALSE, EventName(pid, L"-armed").c_str());
            HANDLE blocked = OpenEventW(SYNCHRONIZE | EVENT_MODIFY_STATE, FALSE, EventName(pid, L"-blocked").c_str());
            bool shouldBlock = armed && blocked && WaitForSingleObject(armed, 0) == WAIT_OBJECT_0 && WaitForSingleObject(blocked, 0) == WAIT_TIMEOUT &&
                ((filename.find(L"-open") != std::wstring::npos && request.command == pdfsource::Open) ||
                 (filename.find(L"-read") != std::wstring::npos && request.command == pdfsource::Read) ||
                 (filename.find(L"-metadata") != std::wstring::npos && request.command == pdfsource::Nulls) ||
                 (filename.find(L"-largeopen") != std::wstring::npos && request.command == pdfsource::EngineOpen) ||
                 (filename.find(L"-largerender") != std::wstring::npos && request.command == pdfsource::EngineRender));
            if (shouldBlock) { SetEvent(blocked); Sleep(30000); }
            if (armed) CloseHandle(armed); if (blocked) CloseHandle(blocked);
        });
    }
    try {
        Check(argc == 3 || argc == 4, "source-test output-directory qpdf-executable [packaged-helper]");
        auto output = std::filesystem::path(argv[1]) / L"null-\u00f1";
        std::filesystem::create_directories(output);
        Capture capture; WNDCLASSW cls{}; cls.lpfnWndProc = CaptureProc; cls.hInstance = GetModuleHandleW(nullptr); cls.lpszClassName = L"ChucaoSourceTest"; RegisterClassW(&cls);
        HWND window = CreateWindowW(cls.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, cls.hInstance, &capture);
        Check(window != nullptr, "message-only window");
        auto file = [&](const wchar_t* name) { return (output / name).wstring(); };
        wchar_t self[32768]{}; Check(GetModuleFileNameW(nullptr, self, 32768) > 0, "test helper path");
        std::wstring normalHelper = argc == 4 ? argv[3] : self;
        {
            PdfWorker worker(window, normalHelper); unsigned long long document = 0, interaction = 0;
            for (const char* mode : {"FitH", "FitV", "FitBH", "FitBV", "XYZ"}) for (bool null : {false, true}) for (int encoding = 0; encoding < 3; ++encoding) {
                std::wstring path = file((L"destination-" + std::to_wstring(document) + L".pdf").c_str());
                std::string parameters = std::string(mode) == "XYZ" ? (null ? "null null 0" : "0 0 0") : (null ? "null" : "0");
                WritePdf(path, mode, parameters, encoding != 0);
                // Close the previous file before rewriting/transforming the next fixture.
                std::wstring password;
                if (encoding) {
                    auto transformed = path + L".transformed.pdf";
                    std::wstring args = L"--object-streams=generate ";
                    if (encoding == 2) { args += L"--encrypt reader owner 256 -- "; password = L"reader"; }
                    args += pdfsource::Quote(path) + L" " + pdfsource::Quote(transformed); Command(argv[2], args); path = transformed;
                }
                worker.Load(path, password, ++document, !password.empty()); capture.Wait(Result::Opened, document);
                worker.LoadOutline(document); auto outline = capture.Wait(Result::OutlineReady, document);
                Check(outline->outline.entries.size() == 2, "nested outline");
                auto destination = outline->outline.entries[1].destination;
                worker.FollowDestination(destination, document, ++interaction, {0, .25, .375});
                auto followed = capture.Wait(Result::OutlineFollowed, document);
                bool vertical = std::string(mode) == "FitH" || std::string(mode) == "FitBH";
                bool xyz = std::string(mode) == "XYZ";
                Check(followed->linkTarget.page == 1, "destination page");
                Check(followed->linkTarget.preserveY == (null && (vertical || xyz)), "null Y differs from explicit zero");
                Check(followed->linkTarget.preserveX == (null && (!vertical || xyz)), "null X differs from explicit zero");
                if (null && (vertical || xyz)) Check(std::abs(followed->linkTarget.y - .375) < .00002, "retain PDF Y on destination page");
                if (null && (!vertical || xyz)) Check(std::abs(followed->linkTarget.x - .25) < .00002, "retain PDF X on destination page");
                worker.FollowLink(0, .16, .125, document, ++interaction, {0, .25, .375});
                auto link = capture.Wait(Result::LinkFollowed, document);
                Check(link->linkTarget.page == 1 && link->linkTarget.preserveX == followed->linkTarget.preserveX && link->linkTarget.preserveY == followed->linkTarget.preserveY, "annotation and outline agree");
                worker.Close(++document); capture.Wait(Result::Closed, document);
            }
            auto rotated = file(L"rotated-null.pdf"); WritePdf(rotated, "FitH", "null", true, false, true);
            worker.Load(rotated, L"", ++document); capture.Wait(Result::Opened, document);
            worker.LoadOutline(document); auto outline = capture.Wait(Result::OutlineReady, document);
            worker.FollowDestination(outline->outline.entries[1].destination, document, ++interaction, {0, .25, .375});
            auto followed = capture.Wait(Result::OutlineFollowed, document);
            Check(followed->linkTarget.preserveX && !followed->linkTarget.preserveY && std::abs(followed->linkTarget.x - .625) < .00002, "null retains raw PDF coordinate across different intrinsic rotations");
            worker.Close(++document); capture.Wait(Result::Closed, document);
        }
        auto armedName = EventName(GetCurrentProcessId(), L"-armed"), blockedName = EventName(GetCurrentProcessId(), L"-blocked");
        HANDLE armed = CreateEventW(nullptr, TRUE, FALSE, armedName.c_str()), blocked = CreateEventW(nullptr, TRUE, FALSE, blockedName.c_str());
        Check(armed && blocked, "synchronization events");
        auto slowOpen = file((L"slow-" + std::to_wstring(GetCurrentProcessId()) + L"-open.pdf").c_str());
        auto slowRead = file((L"slow-" + std::to_wstring(GetCurrentProcessId()) + L"-read.pdf").c_str());
        auto normal = file(L"normal.pdf"); WritePdf(normal, "FitH", "null");
        // Build a sparse > 4 GiB PDF whose page content stream (obj 9) and xref
        // table physically reside past offset 0x100000100 (> 4 GiB).
        auto writeSparseOver4G = [&](const std::wstring& targetPath) -> bool {
            std::string content = "0 0 100 100 re f\n";
            std::vector<std::string> lowObjects{
                "<< /Type /Catalog /Pages 2 0 R /Outlines 5 0 R >>",
                "<< /Type /Pages /Count 2 /Kids [3 0 R 4 0 R] >>",
                "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 600 800] /Contents 9 0 R >>",
                "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 600 800] /Contents 9 0 R >>",
                "<< /Type /Outlines /First 6 0 R /Last 6 0 R /Count 2 >>",
                "<< /Title (parent) /Parent 5 0 R /First 7 0 R /Last 7 0 R /Count 1 >>",
                "<< /Title (chapter) /Parent 6 0 R /A << /S /GoTo /D [4 0 R /FitH null] >> >>",
                "<< /Type /Annot /Subtype /Link /Rect [50 650 150 750] /A << /S /GoTo /D [4 0 R /FitH null] >> >>"
            };
            std::string head = "%PDF-1.7\n";
            std::vector<unsigned long long> offsets{0};
            for (size_t i = 0; i < lowObjects.size(); ++i) {
                offsets.push_back(head.size());
                head += std::to_string(i + 1) + " 0 obj\n" + lowObjects[i] + "\nendobj\n";
            }
            HANDLE sparse = CreateFileW(targetPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            DWORD ignored = 0;
            if (sparse == INVALID_HANDLE_VALUE || !DeviceIoControl(sparse, FSCTL_SET_SPARSE, nullptr, 0, nullptr, 0, &ignored, nullptr)) {
                if (sparse != INVALID_HANDLE_VALUE) CloseHandle(sparse);
                return false;
            }
            Check(WriteFile(sparse, head.data(), static_cast<DWORD>(head.size()), &ignored, nullptr) && ignored == head.size(), "write sparse head");
            constexpr unsigned long long highBase = 0x100000100ull;
            LARGE_INTEGER pos{}; pos.QuadPart = static_cast<LONGLONG>(highBase);
            Check(SetFilePointerEx(sparse, pos, nullptr, FILE_BEGIN), "seek past 4 GiB");
            std::string highObj = "9 0 obj\n<< /Length " + std::to_string(content.size()) + " >>\nstream\n" + content + "endstream\nendobj\n";
            offsets.push_back(highBase);
            unsigned long long xrefPos = highBase + highObj.size();
            std::string tail = highObj + "xref\n0 " + std::to_string(offsets.size()) + "\n0000000000 65535 f \n";
            for (size_t i = 1; i < offsets.size(); ++i) {
                char line[32]{}; sprintf_s(line, "%010llu 00000 n \n", offsets[i]); tail += line;
            }
            tail += "trailer\n<< /Size " + std::to_string(offsets.size()) + " /Root 1 0 R >>\nstartxref\n" + std::to_string(xrefPos) + "\n%%EOF\n";
            Check(WriteFile(sparse, tail.data(), static_cast<DWORD>(tail.size()), &ignored, nullptr) && ignored == tail.size(), "write sparse >4 GiB object and xref");
            Check(SetEndOfFile(sparse), "finalize sparse >4 GiB fixture");
            CloseHandle(sparse);
            return true;
        };
        auto hasDarkPixels = [](const std::vector<unsigned char>& pixels) {
            for (size_t i = 0; i + 3 < pixels.size(); i += 4)
                if (pixels[i] < 128 && pixels[i + 1] < 128 && pixels[i + 2] < 128) return true;
            return false;
        };
        auto large = file(L"over-4g.pdf");
        auto slowLargeOpen = file((L"slow-" + std::to_wstring(GetCurrentProcessId()) + L"-largeopen.pdf").c_str());
        auto slowLargeRender = file((L"slow-" + std::to_wstring(GetCurrentProcessId()) + L"-largerender.pdf").c_str());
        if (writeSparseOver4G(large)) {
            {
                PdfWorker largeWorker(window, normalHelper);
                largeWorker.Load(large, L"", 80); capture.Wait(Result::Opened, 80);
                largeWorker.LoadOutline(80); auto outline = capture.Wait(Result::OutlineReady, 80);
                largeWorker.FollowDestination(outline->outline.entries[1].destination, 80, 1, {0, .25, .375});
                Check(capture.Wait(Result::OutlineFollowed, 80)->linkTarget.preserveY, "large-file metadata resolution");
                largeWorker.Render({1}, 800, 800, 1, ZoomMode::Manual, 24, 80, 1);
                auto rendered = capture.Wait(Result::Image, 80);
                Check(!rendered->pixels.empty() && hasDarkPixels(rendered->pixels), "render page stream stored past 4 GiB offset");
                largeWorker.Close(81); capture.Wait(Result::Closed, 81);
            }
            // Every request must get an answer even when the engine dies on it.
            for (const wchar_t* name : {L"crash-requests.pdf", L"crash-render.pdf"}) {
                auto crashing = file(name); Check(writeSparseOver4G(crashing), "sparse crash fixture");
                {
                    PdfWorker worker(window, self);
                    worker.Load(crashing, L"", 90); capture.Wait(Result::Opened, 90);
                    if (std::wstring(name) == L"crash-render.pdf") {
                        auto revision = worker.Render({0, 1}, 800, 800, 1, ZoomMode::Manual, 24, 90, 1);
                        for (int page : {0, 1}) {
                            auto failed = capture.Wait(Result::Failure, 90);
                            Check(failed->page == page && failed->revision == revision && !failed->message.empty(), "each page reports the engine failure");
                        }
                    } else {
                        worker.LoadOutline(90);
                        auto outline = capture.Wait(Result::OutlineReady, 90);
                        Check(outline->outline.entries.empty() && !outline->message.empty(), "outline failure is answered");
                        worker.LoadLinks(0, 90); Check(capture.Wait(Result::LinksReady, 90)->links.empty(), "links failure is answered");
                        auto ticket = worker.Search(L"x", 0, 90);
                        auto search = capture.Wait(Result::Search, 90);
                        Check(search->revision == ticket && search->match < 0 && !search->message.empty(), "search failure is not an empty result");
                        worker.TextGeometry(0, 90); Check(!capture.Wait(Result::Geometry, 90)->message.empty(), "text failure is answered");
                        worker.CopyText(0, 0, 0, 1, 90, 5); Check(!capture.Wait(Result::Copied, 90)->message.empty(), "copy failure is answered");
                        worker.CountMatches(L"x", {}, 90, ticket, 0, 0);
                        Check(capture.Wait(Result::SearchCount, 90)->complete, "count finishes without the unreadable pages");
                        worker.Render({0}, 800, 800, 1, ZoomMode::Manual, 24, 90, 2);
                        Check(!capture.Wait(Result::Image, 90)->pixels.empty(), "the engine restarts and draws after each failure");
                    }
                }
                std::filesystem::remove(crashing);
            }
            // Blocked open on > 4 GiB file: switch to another PDF quickly.
            Check(writeSparseOver4G(slowLargeOpen), "sparse slowLargeOpen");
            ResetEvent(blocked); SetEvent(armed);
            {
                PdfWorker largeSwitch(window, self);
                largeSwitch.Load(slowLargeOpen, L"", 82);
                Check(WaitForSingleObject(blocked, 5000) == WAIT_OBJECT_0, ">4 GiB open blocked before cancellation");
                auto t0 = GetTickCount64();
                largeSwitch.Load(normal, L"", 83); capture.Wait(Result::Opened, 83);
                Check(GetTickCount64() - t0 < 2000, "switch PDF while >4 GiB open is blocked");
                largeSwitch.Close(84); capture.Wait(Result::Closed, 84);
            }
            // Blocked render on > 4 GiB file: cancel, recover same document, preserve rotation.
            Check(writeSparseOver4G(slowLargeRender), "sparse slowLargeRender");
            ResetEvent(armed); ResetEvent(blocked);
            {
                PdfWorker largeRecover(window, self);
                largeRecover.Load(slowLargeRender, L"", 85); capture.Wait(Result::Opened, 85);
                largeRecover.SetRotation(1, 85);
                SetEvent(armed);
                largeRecover.Render({0}, 800, 800, 1, ZoomMode::Manual, 24, 85, 10);
                Check(WaitForSingleObject(blocked, 5000) == WAIT_OBJECT_0, ">4 GiB render blocked");
                auto t0 = GetTickCount64();
                auto latest = largeRecover.Render({1}, 800, 800, 1, ZoomMode::Manual, 24, 85, 11);
                auto image = capture.Wait(Result::Image, 85);
                Check(GetTickCount64() - t0 < 2000 && image->page == 1 && image->revision == latest && hasDarkPixels(image->pixels), "recover >4 GiB engine after cancelled render");
                Check(image->rotation == 1 && image->width == 800 && image->height == 600, "reading rotation survives >4 GiB recovery");
                largeRecover.Close(86); capture.Wait(Result::Closed, 86);
            }
            // Shutdown while > 4 GiB open is blocked.
            ResetEvent(blocked); SetEvent(armed);
            {
                auto largeShutdown = std::make_unique<PdfWorker>(window, self);
                largeShutdown->Load(slowLargeOpen, L"", 87);
                Check(WaitForSingleObject(blocked, 5000) == WAIT_OBJECT_0, ">4 GiB open blocked before shutdown");
                auto t0 = GetTickCount64();
                largeShutdown.reset();
                Check(GetTickCount64() - t0 < 1000, "shutdown while >4 GiB open is blocked");
            }
        } else std::puts("source: sparse >4 GiB fixture skipped (filesystem has no sparse support)");
        std::filesystem::remove(large);
        std::filesystem::remove(slowLargeOpen);
        std::filesystem::remove(slowLargeRender);
        std::filesystem::copy_file(normal, slowOpen, std::filesystem::copy_options::overwrite_existing);
        std::filesystem::copy_file(normal, slowRead, std::filesystem::copy_options::overwrite_existing);
        for (const auto& path : {slowOpen, slowRead}) {
            ResetEvent(blocked); SetEvent(armed);
            PdfWorker worker(window, self); worker.Load(path, L"", 100);
            Check(WaitForSingleObject(blocked, 5000) == WAIT_OBJECT_0, "helper blocked before cancellation");
            auto start = GetTickCount64(); worker.Load(normal, L"", 101); capture.Wait(Result::Opened, 101);
            Check(GetTickCount64() - start < 2000, "switch PDF while filesystem is blocked");
            worker.Render({0}, 800, 800, 1, ZoomMode::Manual, 24, 101, 1); capture.Wait(Result::Image, 101);
            worker.Close(102); capture.Wait(Result::Closed, 102);
        }
        // Interrupt an uncached page stream, then render the SAME document again.
        // A parser that cached the failed read must be discarded before retrying.
        WritePdf(slowRead, "FitH", "null", false, true);
        ResetEvent(armed); ResetEvent(blocked);
        {
            PdfWorker recovering(window, self); recovering.Load(slowRead, L"", 150); capture.Wait(Result::Opened, 150);
            recovering.SetRotation(1, 150);
            SetEvent(armed);
            recovering.Render({0}, 800, 800, 1, ZoomMode::Manual, 24, 150, 10);
            Check(WaitForSingleObject(blocked, 5000) == WAIT_OBJECT_0, "page resource is blocked");
            auto started = GetTickCount64();
            auto latest = recovering.Render({1}, 800, 800, 1, ZoomMode::Manual, 24, 150, 11);
            auto image = capture.Wait(Result::Image, 150);
            Check(GetTickCount64() - started < 2000 && image->page == 1 && image->revision == latest && !image->pixels.empty(), "reload parser after cancelled resource and render same document");
            Check(image->rotation == 1 && image->width == 800 && image->height == 600, "reading rotation survives parser recovery");
            recovering.Close(151); capture.Wait(Result::Closed, 151);
        }
        ResetEvent(blocked); SetEvent(armed);
        {
            auto metadata = file((L"slow-" + std::to_wstring(GetCurrentProcessId()) + L"-metadata.pdf").c_str());
            WritePdf(metadata, "FitH", "null");
            PdfWorker navigating(window, self); navigating.Load(metadata, L"", 170); capture.Wait(Result::Opened, 170);
            navigating.LoadOutline(170); auto outline = capture.Wait(Result::OutlineReady, 170);
            navigating.FollowDestination(outline->outline.entries[1].destination, 170, 1, {0, .25, .375});
            Check(WaitForSingleObject(blocked, 5000) == WAIT_OBJECT_0, "destination inspection is blocked");
            auto started = GetTickCount64();
            navigating.FollowDestination(outline->outline.entries[1].destination, 170, 2, {0, .25, .5});
            auto target = capture.Wait(Result::OutlineFollowed, 170);
            Check(GetTickCount64() - started < 2000 && target->revision == 2 && std::abs(target->linkTarget.y - .5) < .00002, "new navigation cancels obsolete destination read");
            navigating.Close(171); capture.Wait(Result::Closed, 171);
        }
        ResetEvent(blocked); SetEvent(armed);
        auto worker = std::make_unique<PdfWorker>(window, self); worker->Load(slowOpen, L"", 200);
        Check(WaitForSingleObject(blocked, 5000) == WAIT_OBJECT_0, "blocked before shutdown");
        auto start = GetTickCount64(); worker.reset(); Check(GetTickCount64() - start < 1000, "shutdown while blocked");
        CloseHandle(armed); CloseHandle(blocked);
        MSG message{}; while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&message);
        DestroyWindow(window);
        std::puts("source: null versus zero, nested/named destinations, encrypted object streams, links, blocked open/read, switch and shutdown OK");
        return 0;
    } catch (const std::exception& error) { std::fprintf(stderr, "source-test: %s\n", error.what()); return 1; }
}
