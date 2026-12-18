#pragma once
#include <windows.h>
#include <bcrypt.h>
#include <fpdfview.h>
#include <algorithm>
#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include <limits>
#include "destination-null-reader.h"
#include "pdf-large-engine.h"
#pragma comment(lib, "bcrypt.lib")

namespace pdfsource {
constexpr DWORD BlockLimit = 1024 * 1024;
enum : DWORD {
    Open = 1, Read = 2, Nulls = 3,
    EngineOpen = 4, EngineRender = 5, EngineOutline = 6, EngineLinks = 7,
    EngineFollowLink = 8, EngineFollowDest = 9, EngineSearch = 10,
    EngineCountPage = 11, EnginePageMatches = 12, EngineTextGeometry = 13, EngineCopyText = 14
};
struct Request { DWORD command = 0, size = 0; unsigned long long offset = 0; int page = -1, selector = -1; };
struct Reply { DWORD error = 0, size = 0; unsigned long long length = 0; };
inline bool Transfer(HANDLE pipe, void* data, DWORD size, bool write) {
    auto bytes = static_cast<unsigned char*>(data);
    while (size) {
        DWORD count = 0;
        BOOL ok = write ? WriteFile(pipe, bytes, size, &count, nullptr) : ReadFile(pipe, bytes, size, &count, nullptr);
        if (!ok || !count) return false;
        bytes += count; size -= count;
    }
    return true;
}
// Only file reads and structure inspection happen here. No UI, PDFium or writes.
inline int Service(const wchar_t* pipeName, const std::function<void(const std::wstring&, const Request&)>& beforeIo = {}) {
    HANDLE pipe = CreateFileW(pipeName, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    if (pipe == INVALID_HANDLE_VALUE) return 2;
    HANDLE file = INVALID_HANDLE_VALUE;
    std::wstring path;
    DestinationNullReader destinations;
    pdflarge::EngineHost engine;
    Request request;
    while (Transfer(pipe, &request, sizeof(request), false)) {
        Reply reply;
        if (request.size > BlockLimit) break;
        std::vector<unsigned char> payload(request.size);
        std::vector<unsigned char> response;
        if (request.command != Read && request.size && !Transfer(pipe, payload.data(), request.size, false)) break;
        if (request.command == Open) {
            if (file != INVALID_HANDLE_VALUE || !request.size || request.size % sizeof(wchar_t)) break;
            path.assign(reinterpret_cast<const wchar_t*>(payload.data()), request.size / sizeof(wchar_t));
            if (path.find(L'\0') != std::wstring::npos) break;
            if (beforeIo) beforeIo(path, request);
            file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_RANDOM_ACCESS, nullptr);
            LARGE_INTEGER length{};
            if (file == INVALID_HANDLE_VALUE || !GetFileSizeEx(file, &length)) reply.error = GetLastError();
            else reply.length = static_cast<unsigned long long>(length.QuadPart);
        } else if (request.command == Read && file != INVALID_HANDLE_VALUE) {
            if (beforeIo) beforeIo(path, request);
            LARGE_INTEGER offset{}; offset.QuadPart = static_cast<LONGLONG>(request.offset);
            if (!SetFilePointerEx(file, offset, nullptr, FILE_BEGIN) ||
                !ReadFile(file, payload.data(), request.size, &reply.size, nullptr)) reply.error = GetLastError();
            if (!reply.error && reply.size != request.size) reply.error = ERROR_HANDLE_EOF;
        } else if (request.command == Nulls && file != INVALID_HANDLE_VALUE) {
            if (beforeIo) beforeIo(path, request);
            // Payload: password length, path length, UTF-8 password, outline path.
            if (payload.size() < 8) break;
            DWORD sizes[2]{}; memcpy(sizes, payload.data(), 8);
            if (sizes[0] > 65536 || sizes[1] > 64 || payload.size() != 8ull + sizes[0] + sizes[1] * 4ull) break;
            std::string password(reinterpret_cast<const char*>(payload.data() + 8), sizes[0]);
            std::vector<unsigned int> outline(sizes[1]);
            if (sizes[1]) memcpy(outline.data(), payload.data() + 8 + sizes[0], sizes[1] * 4);
            unsigned int mask = 0;
            bool ok = destinations.Open(path, password) && destinations.Read(request.page, request.selector, outline, mask);
            if (!password.empty()) SecureZeroMemory(password.data(), password.size());
            SecureZeroMemory(payload.data(), payload.size());
            reply.error = ok ? 0 : ERROR_INVALID_DATA; reply.length = mask;
        } else if (request.command >= EngineOpen && request.command <= EngineCopyText && file != INVALID_HANDLE_VALUE) {
            if (beforeIo) beforeIo(path, request);
            pdflarge::BinReader in(payload.data(), payload.size());
            pdflarge::BinWriter out;
            if (request.command == EngineOpen) {
                std::string password;
                if (!in.String(password)) break;
                int pages = 0; bool copyAllowed = false, printAllowed = false; unsigned long fpdfError = 0;
                bool ok = engine.Open(path, password, pages, copyAllowed, printAllowed, fpdfError);
                if (!password.empty()) SecureZeroMemory(password.data(), password.size());
                if (!payload.empty()) SecureZeroMemory(payload.data(), payload.size());
                out.Pod(ok); out.Pod(pages); out.Pod(copyAllowed); out.Pod(printAllowed); out.Pod(fpdfError);
            } else if (request.command == EngineRender) {
                pdflarge::RenderParams p{};
                if (!in.Pod(p)) break;
                engine.Render(p, out);
            } else if (request.command == EngineOutline) {
                engine.Outline(out);
            } else if (request.command == EngineLinks) {
                int page = 0, rotation = 0;
                if (!in.Pod(page) || !in.Pod(rotation)) break;
                engine.Links(page, rotation, out);
            } else if (request.command == EngineFollowLink) {
                int page = 0, rotation = 0; double x = 0, y = 0; DestinationViewport prev{};
                if (!in.Pod(page) || !in.Pod(x) || !in.Pod(y) || !in.Pod(rotation) || !in.Pod(prev)) break;
                engine.FollowLink(page, x, y, rotation, prev, destinations, out);
            } else if (request.command == EngineFollowDest) {
                PdfDestination dest; int rotation = 0; DestinationViewport prev{};
                if (!in.Dest(dest) || !in.Pod(rotation) || !in.Pod(prev)) break;
                engine.FollowDest(std::move(dest), rotation, prev, destinations, out);
            } else if (request.command == EngineSearch) {
                std::wstring query; int page = 0, limit = -1, rotation = 0; bool backwards = false, continuing = false; SearchOptions opts{};
                if (!in.WString(query) || !in.Pod(page) || !in.Pod(backwards) || !in.Pod(continuing) || !in.Pod(limit) || !in.Pod(rotation) || !in.Pod(opts)) break;
                engine.Search(query, page, backwards, continuing, limit, rotation, opts, out);
            } else if (request.command == EngineCountPage) {
                int page = 0, selPage = 0, selIdx = 0, rotation = 0; std::wstring query; SearchOptions opts{};
                if (!in.Pod(page) || !in.Pod(selPage) || !in.Pod(selIdx) || !in.Pod(rotation) || !in.WString(query) || !in.Pod(opts)) break;
                engine.CountPage(page, selPage, selIdx, rotation, query, opts, out);
            } else if (request.command == EnginePageMatches) {
                int page = 0, rotation = 0; std::wstring query; SearchOptions opts{};
                if (!in.Pod(page) || !in.Pod(rotation) || !in.WString(query) || !in.Pod(opts)) break;
                engine.PageMatches(page, rotation, query, opts, out);
            } else if (request.command == EngineTextGeometry) {
                int page = 0, rotation = 0;
                if (!in.Pod(page) || !in.Pod(rotation)) break;
                engine.TextGeometry(page, rotation, out);
            } else if (request.command == EngineCopyText) {
                int fp = 0, fc = 0, lp = 0, lc = 0, rotation = 0;
                if (!in.Pod(fp) || !in.Pod(fc) || !in.Pod(lp) || !in.Pod(lc) || !in.Pod(rotation)) break;
                engine.CopyText(fp, fc, lp, lc, rotation, out);
            }
            if (out.data.size() > pdflarge::ReplyLimit) { reply.error = ERROR_NOT_ENOUGH_MEMORY; }
            else { response = std::move(out.data); reply.size = static_cast<DWORD>(response.size()); }
        } else break;
        if (!Transfer(pipe, &reply, sizeof(reply), true)) break;
        if (request.command == Read && !reply.error && !Transfer(pipe, payload.data(), reply.size, true)) break;
        if (request.command >= EngineOpen && request.command <= EngineCopyText && !reply.error && reply.size &&
            !Transfer(pipe, response.data(), reply.size, true)) break;
    }
    if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
    CloseHandle(pipe); return 0;
}
inline std::wstring Quote(const std::wstring& value) {
    // Paths ending in a backslash need the standard Windows argv escaping too.
    std::wstring out = L"\""; size_t slashes = 0;
    for (wchar_t c : value) {
        if (c == L'\\') { ++slashes; continue; }
        out.append(slashes * (c == L'"' ? 2 : 1), L'\\'); slashes = 0;
        if (c == L'"') out += L'\\'; out += c;
    }
    out.append(slashes * 2, L'\\'); return out + L'"';
}
}

// The PDFium thread waits only on a local named pipe, never on remote storage.
// Cancellation kills the read-only child and cancels local pipe I/O. No thread
// is terminated and no PDFium buffer is left owned by a pending filesystem read.
class PdfSourceProcess {
    HANDLE pipe_ = INVALID_HANDLE_VALUE, process_ = nullptr, job_ = nullptr;
    unsigned long long length_ = 0;
    bool interrupted_ = false;
    std::function<bool()> cancelled_;
    DWORD error_ = 0;
    struct CachedBlock { unsigned long offset; std::vector<unsigned char> bytes; };
    std::vector<CachedBlock> metadata_;
    size_t cached_ = 0;
    bool cacheMetadata_ = true;
    std::wstring helperPath_;
    bool Transfer(void* data, DWORD size, bool write) {
        auto bytes = static_cast<unsigned char*>(data);
        while (size) {
            if (cancelled_ && cancelled_()) { interrupted_ = true; Stop(); return false; }
            OVERLAPPED operation{}; operation.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
            if (!operation.hEvent) return false;
            DWORD count = 0;
            BOOL ok = write ? WriteFile(pipe_, bytes, size, &count, &operation) : ReadFile(pipe_, bytes, size, &count, &operation);
            if (!ok && GetLastError() == ERROR_IO_PENDING) {
                for (;;) {
                    DWORD waited = WaitForSingleObject(operation.hEvent, 20);
                    if (waited == WAIT_OBJECT_0) { ok = GetOverlappedResult(pipe_, &operation, &count, FALSE); break; }
                    if (waited != WAIT_TIMEOUT || (cancelled_ && cancelled_())) {
                        interrupted_ = true;
                        CancelIoEx(pipe_, &operation);
                        // This is local NPFS I/O, not the uncooperative file provider.
                        GetOverlappedResult(pipe_, &operation, &count, TRUE);
                        ok = FALSE; break;
                    }
                }
            }
            if (!ok) error_ = GetLastError();
            CloseHandle(operation.hEvent);
            if (!ok || !count) { interrupted_ = true; Stop(); return false; }
            bytes += count; size -= count;
        }
        return true;
    }
    bool Start() {
        wchar_t exe[32768]{}; DWORD n = GetModuleFileNameW(nullptr, exe, 32768);
        if (!n || n >= 32768) return false;
        std::wstring executable = helperPath_;
        if (executable.empty()) {
            executable.assign(exe, n); executable.resize(executable.find_last_of(L"\\/") + 1);
            executable += L"Chucao.FileReader.exe";
        }
        unsigned int random[2]{};
        if (BCryptGenRandom(nullptr, reinterpret_cast<PUCHAR>(random), sizeof(random), BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) return false;
        std::wstring name = L"\\\\.\\pipe\\ChucaoRead-" + std::to_wstring(GetCurrentProcessId()) + L"-" +
            std::to_wstring(random[0]) + L"-" + std::to_wstring(random[1]);
        pipe_ = CreateNamedPipeW(name.c_str(), PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE,
            PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, 1, 65536, 65536, 0, nullptr);
        if (pipe_ == INVALID_HANDLE_VALUE) return false;
        OVERLAPPED connect{}; connect.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!connect.hEvent) { Stop(); return false; }
        if (!ConnectNamedPipe(pipe_, &connect) && GetLastError() != ERROR_IO_PENDING) { CloseHandle(connect.hEvent); Stop(); return false; }
        job_ = CreateJobObjectW(nullptr, nullptr);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{}; limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        bool configured = job_ && SetInformationJobObject(job_, JobObjectExtendedLimitInformation, &limits, sizeof(limits));
        std::wstring command = pdfsource::Quote(executable) + L" --pdf-source-service " + pdfsource::Quote(name);
        STARTUPINFOW startup{sizeof(startup)}; PROCESS_INFORMATION child{};
        bool created = configured && CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, FALSE,
            CREATE_NO_WINDOW | CREATE_SUSPENDED, nullptr, nullptr, &startup, &child);
        bool ok = false;
        if (created) {
            process_ = child.hProcess;
            if (AssignProcessToJobObject(job_, process_)) {
                ResumeThread(child.hThread);
                ULONGLONG deadline = GetTickCount64() + 10000;
                while (GetTickCount64() < deadline && !(cancelled_ && cancelled_())) {
                    if (WaitForSingleObject(connect.hEvent, 20) == WAIT_OBJECT_0) { ok = true; break; }
                    if (WaitForSingleObject(process_, 0) == WAIT_OBJECT_0) break;
                }
            } else TerminateProcess(process_, ERROR_CANCELLED);
            CloseHandle(child.hThread);
        }
        if (!ok) { CancelIoEx(pipe_, &connect); DWORD count; GetOverlappedResult(pipe_, &connect, &count, TRUE); }
        else { ULONG pid = 0; ok = GetNamedPipeClientProcessId(pipe_, &pid) && pid == child.dwProcessId; }
        CloseHandle(connect.hEvent);
        if (!ok) { interrupted_ = cancelled_ && cancelled_(); Stop(); }
        return ok;
    }
public:
    explicit PdfSourceProcess(std::wstring helper = {}) : helperPath_(std::move(helper)) {}
    PdfSourceProcess(const PdfSourceProcess&) = delete;
    ~PdfSourceProcess() { Stop(); }
    void Stop() {
        if (job_) { TerminateJobObject(job_, ERROR_CANCELLED); CloseHandle(job_); job_ = nullptr; }
        if (pipe_ != INVALID_HANDLE_VALUE) { CloseHandle(pipe_); pipe_ = INVALID_HANDLE_VALUE; }
        if (process_) { WaitForSingleObject(process_, 50); CloseHandle(process_); process_ = nullptr; }
    }
    bool Interrupted() const { return interrupted_; }
    DWORD Error() const { return error_; }
    unsigned long long Length() const { return length_; }
    void SetCancellation(std::function<bool()> cancel) { cancelled_ = std::move(cancel); }
    void FinishMetadata() { cacheMetadata_ = false; }
    bool Open(const std::wstring& path) {
        if (!Start()) { if (!error_) error_ = ERROR_OPEN_FAILED; return false; }
        pdfsource::Request request; request.command = pdfsource::Open; request.size = static_cast<DWORD>(path.size() * sizeof(wchar_t));
        pdfsource::Reply reply;
        if (request.size > pdfsource::BlockLimit || !Transfer(&request, sizeof(request), true) ||
            !Transfer(const_cast<wchar_t*>(path.data()), request.size, true) || !Transfer(&reply, sizeof(reply), false)) return false;
        length_ = reply.length; error_ = reply.error; return error_ == 0;
    }
    bool Read(unsigned long offset, unsigned char* buffer, unsigned long size) {
        if (interrupted_ || (cancelled_ && cancelled_())) { interrupted_ = true; return false; }
        if (static_cast<unsigned long long>(offset) + size > length_) return false;
        for (const auto& block : metadata_) {
            if (offset >= block.offset && static_cast<unsigned long long>(offset) + size <= block.offset + block.bytes.size()) {
                memcpy(buffer, block.bytes.data() + (offset - block.offset), size); return true;
            }
        }
        unsigned long originalOffset = offset, originalSize = size; unsigned char* originalBuffer = buffer;
        while (size) {
            pdfsource::Request request; request.command = pdfsource::Read; request.offset = offset; request.size = std::min(size, pdfsource::BlockLimit);
            pdfsource::Reply reply;
            if (!Transfer(&request, sizeof(request), true) || !Transfer(&reply, sizeof(reply), false) || reply.error || reply.size != request.size ||
                !Transfer(buffer, request.size, false)) return false;
            offset += request.size; size -= request.size; buffer += request.size;
        }
        if (cacheMetadata_ && originalSize <= 65536 && cached_ + originalSize <= 2 * 1024 * 1024 && metadata_.size() < 2048) {
            metadata_.push_back({originalOffset, std::vector<unsigned char>(originalBuffer, originalBuffer + originalSize)}); cached_ += originalSize;
        }
        return true;
    }
    FPDF_FILEACCESS Access() {
        FPDF_FILEACCESS access{}; access.m_FileLen = static_cast<unsigned long>(length_); access.m_Param = this;
        access.m_GetBlock = [](void* self, unsigned long offset, unsigned char* out, unsigned long size) -> int {
            try { return static_cast<PdfSourceProcess*>(self)->Read(offset, out, size); }
            catch (...) { return 0; } // Never unwind through PDFium's C callback.
        }; return access;
    }
    bool NullMask(int sourcePage, int selector, const std::vector<unsigned int>& path, const std::string& password, unsigned int& mask) {
        if (path.size() > 64 || password.size() > 65536) return false;
        DWORD sizes[2]{static_cast<DWORD>(password.size()), static_cast<DWORD>(path.size())};
        std::vector<unsigned char> payload(8 + password.size() + path.size() * 4);
        memcpy(payload.data(), sizes, 8); memcpy(payload.data() + 8, password.data(), password.size());
        if (!path.empty()) memcpy(payload.data() + 8 + password.size(), path.data(), path.size() * 4);
        pdfsource::Request request; request.command = pdfsource::Nulls; request.size = static_cast<DWORD>(payload.size()); request.page = sourcePage; request.selector = selector;
        pdfsource::Reply reply;
        bool ok = Transfer(&request, sizeof(request), true) && Transfer(payload.data(), request.size, true) && Transfer(&reply, sizeof(reply), false);
        SecureZeroMemory(payload.data(), payload.size());
        mask = static_cast<unsigned int>(reply.length); return ok && !reply.error;
    }
    bool EngineCall(DWORD command, const std::vector<unsigned char>& payload, std::vector<unsigned char>& response) {
        response.clear();
        if (interrupted_ || (cancelled_ && cancelled_())) { interrupted_ = true; return false; }
        if (payload.size() > pdfsource::BlockLimit) return false;
        pdfsource::Request request; request.command = command; request.size = static_cast<DWORD>(payload.size());
        pdfsource::Reply reply;
        if (!Transfer(&request, sizeof(request), true)) return false;
        if (request.size && !Transfer(const_cast<unsigned char*>(payload.data()), request.size, true)) return false;
        if (!Transfer(&reply, sizeof(reply), false) || reply.error || reply.size > pdflarge::ReplyLimit) return false;
        if (reply.size) {
            response.resize(reply.size);
            if (!Transfer(response.data(), reply.size, false)) { response.clear(); return false; }
        }
        return true;
    }
    bool EngineOpen(const std::string& password, int& pages, bool& copyAllowed, bool& printAllowed, unsigned long& fpdfError) {
        pdflarge::BinWriter req; req.String(password);
        std::vector<unsigned char> resp;
        bool sent = EngineCall(pdfsource::EngineOpen, req.data, resp);
        if (!req.data.empty()) SecureZeroMemory(req.data.data(), req.data.size());
        if (!sent) return false;
        pdflarge::BinReader in(resp.data(), resp.size());
        bool ok = false;
        return in.Pod(ok) && in.Pod(pages) && in.Pod(copyAllowed) && in.Pod(printAllowed) && in.Pod(fpdfError) && ok;
    }
};
