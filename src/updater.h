#pragma once
// Opt-in release check using an HTTPS HEAD request, with optional verified
// installer download (HTTPS + SHA-256 via SHA256SUMS.txt).
// Internal fragment of main.cpp: include it only from there, after the Windows
// headers and app-info.h. No identifier or telemetry is sent.
#include <winhttp.h>
#include <bcrypt.h>
#include <tlhelp32.h>
#include <atomic>
#include <limits>
#include <optional>
#include <sstream>
#include <vector>
#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "bcrypt.lib")

namespace {
struct UpdateInfo {
    bool checked = false;    // a release payload was read and its tag parsed
    bool newer = false;      // the published tag is above CHUCAO_VERSION_STRING
    bool downloaded = false; // verified installer is ready on disk
    std::wstring latest;     // e.g. L"v0.2.21"
    std::wstring url;        // releases tag page to open in the browser
    std::wstring installerPath;
    std::wstring sha256;
};

// Parse "v1.2.3" or "1.2.3" into three numeric components; returns false if no
// leading numeric component is present or trailing non-version characters remain.
bool ParseVersionTriple(const std::wstring& tag, int out[3]) {
    out[0] = out[1] = out[2] = 0;
    size_t i = 0;
    if (i < tag.size() && (tag[i] == L'v' || tag[i] == L'V')) ++i;
    bool anyDigit = false;
    for (int part = 0; part < 3; ++part) {
        int value = 0; bool digit = false;
        while (i < tag.size() && tag[i] >= L'0' && tag[i] <= L'9') {
            int d = tag[i] - L'0';
            if (value > ((std::numeric_limits<int>::max)() - d) / 10) return false;
            value = value * 10 + d; digit = true; anyDigit = true; ++i;
        }
        if (!digit) return false;
        out[part] = value;
        if (i < tag.size() && tag[i] == L'.') {
            ++i;
            if (part == 2 || i == tag.size()) return false;
        } else break;
    }
    return anyDigit && i == tag.size();
}

bool VersionNewer(const std::wstring& latest, const std::wstring& current) {
    int a[3]{}, b[3]{};
    ParseVersionTriple(latest, a); ParseVersionTriple(current, b);
    for (int i = 0; i < 3; ++i) if (a[i] != b[i]) return a[i] > b[i];
    return false;
}

// Extract the "tag_name" string value from a GitHub releases/latest JSON body.
// Returns an empty string when the payload does not look like a release object.
std::wstring LatestTagFromJson(const std::string& json) {
    const std::string needle = "\"tag_name\":\"";
    size_t pos = json.find(needle);
    if (pos == std::string::npos) return {};
    pos += needle.size();
    size_t end = json.find('"', pos);
    if (end == std::string::npos) return {};
    std::string value = json.substr(pos, end - pos);
    int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()), nullptr, 0);
    if (count <= 0) return {};
    std::wstring result(count, 0);
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()), &result[0], count);
    return result;
}

// Derive /<owner>/<repo>/releases/latest from CHUCAO_REPOSITORY.
std::wstring ReleasesWebPath() {
    std::wstring repo = CHUCAO_WIDE(CHUCAO_REPOSITORY);
    size_t pos = repo.find(L"github.com/");
    if (pos == std::wstring::npos) return {};
    std::wstring slug = repo.substr(pos + 11);
    while (!slug.empty() && slug.back() == L'/') slug.pop_back();
    if (slug.empty() || slug.find(L'/') == std::wstring::npos) return {};
    return L"/" + slug + L"/releases/latest";
}

// Extract the tag segment from a GitHub redirect URL (.../releases/tag/<tag>).
std::wstring LatestTagFromLocation(const std::wstring& location) {
    const std::wstring marker = L"/releases/tag/";
    size_t pos = location.find(marker);
    if (pos == std::wstring::npos) return {};
    pos += marker.size();
    size_t end = location.find_first_of(L"/?#", pos);
    return end == std::wstring::npos ? location.substr(pos) : location.substr(pos, end - pos);
}

UpdateInfo FromReleaseTag(const std::wstring& tag) {
    UpdateInfo info;
    int parsed[3]{};
    if (tag.empty() || !ParseVersionTriple(tag, parsed)) return info;
    info.url = std::wstring(CHUCAO_WIDE(CHUCAO_REPOSITORY)) + L"/releases/tag/" + tag;
    info.checked = true;
    info.latest = tag;
    info.newer = VersionNewer(tag, CHUCAO_WIDE(CHUCAO_VERSION_STRING));
    return info;
}

// Evaluate a release payload against the current version.
UpdateInfo FromReleaseJson(const std::string& body) {
    return FromReleaseTag(LatestTagFromJson(body));
}

// Time-boxed HTTPS HEAD against github.com/<owner>/<repo>/releases/latest,
// reading the 302 Location header without hitting api.github.com's 60 req/h limit.
std::wstring UpdateRedirectLocation(const wchar_t* host, const std::wstring& path) {
    std::wstring location;
    HINTERNET session = WinHttpOpen(L"Chucao/" CHUCAO_WIDE(CHUCAO_VERSION_STRING),
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return location;
    HINTERNET connect = WinHttpConnect(session, host, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (connect) {
        HINTERNET request = WinHttpOpenRequest(connect, L"HEAD", path.c_str(), nullptr,
            WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
        if (request) {
            WinHttpSetTimeouts(request, 3000, 3000, 3000, 3000);
            DWORD disable = WINHTTP_DISABLE_REDIRECTS;
            WinHttpSetOption(request, WINHTTP_OPTION_DISABLE_FEATURE, &disable, sizeof(disable));
            if (WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                WinHttpReceiveResponse(request, nullptr)) {
                DWORD size = 0;
                WinHttpQueryHeaders(request, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX,
                    nullptr, &size, WINHTTP_NO_HEADER_INDEX);
                if (GetLastError() == ERROR_INSUFFICIENT_BUFFER && size >= sizeof(wchar_t) && size <= 4096) {
                    location.resize(size / sizeof(wchar_t));
                    if (WinHttpQueryHeaders(request, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX,
                        &location[0], &size, WINHTTP_NO_HEADER_INDEX)) {
                        while (!location.empty() && location.back() == L'\0') location.pop_back();
                    } else {
                        location.clear();
                    }
                }
            }
            WinHttpCloseHandle(request);
        }
        WinHttpCloseHandle(connect);
    }
    WinHttpCloseHandle(session);
    return location;
}

UpdateInfo CheckForUpdate() {
    std::wstring path = ReleasesWebPath();
    if (path.empty()) return {};
    return FromReleaseTag(LatestTagFromLocation(UpdateRedirectLocation(L"github.com", path)));
}

std::wstring CurrentExeDirectory() {
    std::wstring buffer(MAX_PATH, L'\0');
    for (;;) {
        DWORD length = GetModuleFileNameW(nullptr, &buffer[0], static_cast<DWORD>(buffer.size()));
        if (length == 0) return {};
        if (length < buffer.size()) {
            buffer.resize(length);
            auto slash = buffer.find_last_of(L"\\/");
            return slash == std::wstring::npos ? L"" : buffer.substr(0, slash);
        }
        if (buffer.size() >= 32768) return {};
        buffer.resize(buffer.size() * 2);
    }
}

bool IsInstalledCopy(const std::wstring& exeDir = CurrentExeDirectory()) {
    if (exeDir.empty()) return false;
    DWORD attrs = GetFileAttributesW((exeDir + L"\\unins000.exe").c_str());
    return attrs != INVALID_FILE_ATTRIBUTES && !(attrs & FILE_ATTRIBUTE_DIRECTORY);
}

int CountRunningChucaoProcesses() {
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return 1;
    PROCESSENTRY32W entry{}; entry.dwSize = sizeof(entry);
    int count = 0;
    if (Process32FirstW(snapshot, &entry)) {
        do {
            if (_wcsicmp(entry.szExeFile, L"Chucao.exe") == 0) ++count;
        } while (Process32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);
    return count;
}

bool IsValidSha256Hex(const std::wstring& value) {
    if (value.size() != 64) return false;
    for (wchar_t c : value) {
        bool hex = (c >= L'0' && c <= L'9') || (c >= L'a' && c <= L'f') || (c >= L'A' && c <= L'F');
        if (!hex) return false;
    }
    return true;
}

std::wstring LowerAscii(std::wstring value) {
    for (wchar_t& c : value) if (c >= L'A' && c <= L'Z') c = static_cast<wchar_t>(c - L'A' + L'a');
    return value;
}

std::wstring ComputeFileSha256(const std::wstring& path) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (file == INVALID_HANDLE_VALUE) return {};
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    std::wstring result;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) == 0) {
        DWORD objLen = 0, cbData = 0, hashLen = 0;
        if (BCryptGetProperty(alg, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&objLen), sizeof(objLen), &cbData, 0) == 0 &&
            BCryptGetProperty(alg, BCRYPT_HASH_LENGTH, reinterpret_cast<PUCHAR>(&hashLen), sizeof(hashLen), &cbData, 0) == 0 &&
            hashLen == 32) {
            std::vector<UCHAR> obj(objLen);
            if (BCryptCreateHash(alg, &hash, obj.data(), objLen, nullptr, 0, 0) == 0) {
                std::vector<BYTE> buffer(65536);
                DWORD read = 0;
                bool ok = true;
                while (ReadFile(file, buffer.data(), static_cast<DWORD>(buffer.size()), &read, nullptr) && read > 0) {
                    if (BCryptHashData(hash, buffer.data(), read, 0) != 0) { ok = false; break; }
                }
                if (ok) {
                    UCHAR digest[32]{};
                    if (BCryptFinishHash(hash, digest, sizeof(digest), 0) == 0) {
                        const wchar_t digits[] = L"0123456789abcdef";
                        result.reserve(64);
                        for (UCHAR b : digest) { result += digits[b >> 4]; result += digits[b & 15]; }
                    }
                }
                BCryptDestroyHash(hash);
            }
        }
        BCryptCloseAlgorithmProvider(alg, 0);
    }
    CloseHandle(file);
    return result;
}

std::wstring ParseSha256Sums(const std::string& body, const std::wstring& filename) {
    if (body.empty() || filename.empty() || filename.find_first_of(L"\\/") != std::wstring::npos) return {};
    std::istringstream lines(body);
    std::string line;
    for (int count = 0; count < 256 && std::getline(lines, line); ++count) {
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n' || line.back() == ' ' || line.back() == '\t'))
            line.pop_back();
        if (line.size() < 66) continue;
        std::wstring hex;
        hex.reserve(64);
        bool validHex = true;
        for (size_t i = 0; i < 64; ++i) {
            unsigned char c = static_cast<unsigned char>(line[i]);
            bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
            if (!ok) { validHex = false; break; }
            hex += static_cast<wchar_t>(c >= 'A' && c <= 'F' ? c - 'A' + 'a' : c);
        }
        if (!validHex) continue;
        size_t pos = 64;
        if (pos >= line.size() || (line[pos] != ' ' && line[pos] != '\t')) continue;
        while (pos < line.size() && (line[pos] == ' ' || line[pos] == '\t')) ++pos;
        if (pos < line.size() && line[pos] == '*') ++pos;
        std::string nameBytes = line.substr(pos);
        if (nameBytes.empty() || nameBytes.find('/') != std::string::npos || nameBytes.find('\\') != std::string::npos) continue;
        int wlen = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, nameBytes.data(), static_cast<int>(nameBytes.size()), nullptr, 0);
        if (wlen <= 0) continue;
        std::wstring name(wlen, L'\0');
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, nameBytes.data(), static_cast<int>(nameBytes.size()), &name[0], wlen);
        if (CompareStringOrdinal(name.c_str(), static_cast<int>(name.size()),
            filename.c_str(), static_cast<int>(filename.size()), TRUE) == CSTR_EQUAL)
            return hex;
    }
    return {};
}

bool IsAllowedUpdateHost(const std::wstring& host) {
    static const wchar_t* const allowed[] = {
        L"github.com",
        L"objects.githubusercontent.com",
        L"release-assets.githubusercontent.com",
        L"github-releases.githubusercontent.com"
    };
    for (const wchar_t* item : allowed) {
        if (CompareStringOrdinal(host.c_str(), -1, item, -1, TRUE) == CSTR_EQUAL) return true;
    }
    return false;
}

struct ParsedHttpsUrl {
    std::wstring host;
    std::wstring path;
    INTERNET_PORT port = INTERNET_DEFAULT_HTTPS_PORT;
};

std::optional<ParsedHttpsUrl> ParseAllowedUpdateUrl(const std::wstring& url) {
    if (url.empty() || url.size() > 4096) return {};
    URL_COMPONENTSW parts{}; parts.dwStructSize = sizeof(parts);
    parts.dwHostNameLength = static_cast<DWORD>(-1);
    parts.dwUrlPathLength = static_cast<DWORD>(-1);
    parts.dwExtraInfoLength = static_cast<DWORD>(-1);
    parts.dwUserNameLength = static_cast<DWORD>(-1);
    parts.dwPasswordLength = static_cast<DWORD>(-1);
    if (!WinHttpCrackUrl(url.c_str(), static_cast<DWORD>(url.size()), 0, &parts)) return {};
    if (parts.nScheme != INTERNET_SCHEME_HTTPS || parts.dwUserNameLength != 0 || parts.dwPasswordLength != 0) return {};
    if (!parts.lpszHostName || parts.dwHostNameLength == 0 || !parts.lpszUrlPath || parts.dwUrlPathLength == 0) return {};
    std::wstring host(parts.lpszHostName, parts.dwHostNameLength);
    if (!IsAllowedUpdateHost(host)) return {};
    std::wstring path(parts.lpszUrlPath, parts.dwUrlPathLength);
    if (parts.lpszExtraInfo && parts.dwExtraInfoLength > 0)
        path.append(parts.lpszExtraInfo, parts.dwExtraInfoLength);
    return ParsedHttpsUrl{std::move(host), std::move(path), parts.nPort};
}

bool DownloadHttpsStream(const std::wstring& initialUrl, size_t maxBytes, const std::atomic<bool>* cancel,
    const std::function<bool(const BYTE*, DWORD)>& sink) {
    HINTERNET session = WinHttpOpen(L"Chucao/" CHUCAO_WIDE(CHUCAO_VERSION_STRING),
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return false;
    std::wstring currentUrl = initialUrl;
    bool ok = false;
    for (int hop = 0; hop < 6; ++hop) {
        if (cancel && cancel->load()) break;
        auto parsed = ParseAllowedUpdateUrl(currentUrl);
        if (!parsed) break;
        HINTERNET connect = WinHttpConnect(session, parsed->host.c_str(), parsed->port, 0);
        if (!connect) break;
        HINTERNET request = WinHttpOpenRequest(connect, L"GET", parsed->path.c_str(), nullptr,
            WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
        std::wstring nextUrl;
        bool redirect = false;
        if (request) {
            WinHttpSetTimeouts(request, 5000, 5000, 10000, 15000);
            DWORD disable = WINHTTP_DISABLE_REDIRECTS;
            WinHttpSetOption(request, WINHTTP_OPTION_DISABLE_FEATURE, &disable, sizeof(disable));
            if (WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                WinHttpReceiveResponse(request, nullptr)) {
                DWORD status = 0, statusSize = sizeof(status);
                WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                    WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize, WINHTTP_NO_HEADER_INDEX);
                if (status == 301 || status == 302 || status == 303 || status == 307 || status == 308) {
                    DWORD locSize = 0;
                    WinHttpQueryHeaders(request, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX,
                        nullptr, &locSize, WINHTTP_NO_HEADER_INDEX);
                    if (GetLastError() == ERROR_INSUFFICIENT_BUFFER && locSize >= sizeof(wchar_t) && locSize <= 8192) {
                        nextUrl.resize(locSize / sizeof(wchar_t));
                        if (WinHttpQueryHeaders(request, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX,
                            &nextUrl[0], &locSize, WINHTTP_NO_HEADER_INDEX)) {
                            while (!nextUrl.empty() && nextUrl.back() == L'\0') nextUrl.pop_back();
                            if (!nextUrl.empty() && nextUrl.front() == L'/')
                                nextUrl = L"https://" + parsed->host + nextUrl;
                            redirect = !nextUrl.empty();
                        }
                    }
                } else if (status == 200) {
                    std::vector<BYTE> buffer(65536);
                    size_t total = 0;
                    bool readOk = true;
                    for (;;) {
                        if (cancel && cancel->load()) { readOk = false; break; }
                        DWORD read = 0;
                        if (!WinHttpReadData(request, buffer.data(), static_cast<DWORD>(buffer.size()), &read)) {
                            readOk = false; break;
                        }
                        if (read == 0) break;
                        if (total + read > maxBytes || !sink(buffer.data(), read)) { readOk = false; break; }
                        total += read;
                    }
                    ok = readOk && total > 0;
                }
            }
            WinHttpCloseHandle(request);
        }
        WinHttpCloseHandle(connect);
        if (ok || !redirect) break;
        currentUrl = std::move(nextUrl);
    }
    WinHttpCloseHandle(session);
    return ok;
}

std::wstring InstallerFileNameForTag(const std::wstring& tag) {
    int parsed[3]{};
    if (!ParseVersionTriple(tag, parsed)) return {};
    std::wstring version = tag;
    if (!version.empty() && (version.front() == L'v' || version.front() == L'V')) version.erase(0, 1);
    return L"Chucao-" + version + L"-setup.exe";
}

bool DownloadVerifiedInstaller(UpdateInfo& info, const std::wstring& updatesDir, const std::atomic<bool>* cancel = nullptr) {
    if (!info.checked || !info.newer || updatesDir.empty()) return false;
    std::wstring fileName = InstallerFileNameForTag(info.latest);
    if (fileName.empty()) return false;
    std::wstring repo = CHUCAO_WIDE(CHUCAO_REPOSITORY);
    while (!repo.empty() && repo.back() == L'/') repo.pop_back();
    std::wstring baseUrl = repo + L"/releases/download/" + info.latest + L"/";

    std::string sumsBody;
    if (!DownloadHttpsStream(baseUrl + L"SHA256SUMS.txt", 64u * 1024u, cancel,
        [&](const BYTE* data, DWORD size) {
            sumsBody.append(reinterpret_cast<const char*>(data), size);
            return true;
        }))
        return false;
    std::wstring expectedSha = ParseSha256Sums(sumsBody, fileName);
    if (!IsValidSha256Hex(expectedSha)) return false;

    if (!CreateDirectoryW(updatesDir.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) {
        auto slash = updatesDir.find_last_of(L"\\/");
        if (slash != std::wstring::npos) CreateDirectoryW(updatesDir.substr(0, slash).c_str(), nullptr);
        if (!CreateDirectoryW(updatesDir.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) return false;
    }

    std::wstring targetPath = updatesDir + L"\\" + fileName;
    if (GetFileAttributesW(targetPath.c_str()) != INVALID_FILE_ATTRIBUTES &&
        ComputeFileSha256(targetPath) == expectedSha) {
        info.downloaded = true;
        info.installerPath = targetPath;
        info.sha256 = expectedSha;
        return true;
    }

    std::wstring tempPath = targetPath + L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
    HANDLE file = CreateFileW(tempPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    bool downloaded = DownloadHttpsStream(baseUrl + fileName, 100u * 1024u * 1024u, cancel,
        [&](const BYTE* data, DWORD size) {
            DWORD written = 0;
            return WriteFile(file, data, size, &written, nullptr) != 0 && written == size;
        });
    if (downloaded) FlushFileBuffers(file);
    CloseHandle(file);
    if (!downloaded || ComputeFileSha256(tempPath) != expectedSha ||
        !MoveFileExW(tempPath.c_str(), targetPath.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(tempPath.c_str());
        return false;
    }
    info.downloaded = true;
    info.installerPath = targetPath;
    info.sha256 = expectedSha;
    return true;
}

struct PendingUpdate {
    std::wstring tag;
    std::wstring installerPath;
    std::wstring sha256;
};

class PendingUpdateStore {
    std::wstring filename_;
    static std::string ToUtf8(const std::wstring& value) {
        if (value.empty()) return {};
        int count = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
        if (count <= 0) return {};
        std::string out(count, '\0');
        WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()), &out[0], count, nullptr, nullptr);
        return out;
    }
    static std::wstring FromUtf8(const std::string& value) {
        if (value.empty() || value.size() > 32768) return {};
        int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()), nullptr, 0);
        if (count <= 0) return {};
        std::wstring out(count, L'\0');
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()), &out[0], count);
        return out;
    }
public:
    explicit PendingUpdateStore(std::wstring filename) : filename_(std::move(filename)) {}
    std::optional<PendingUpdate> Read() const {
        if (filename_.empty()) return {};
        HANDLE file = CreateFileW(filename_.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE) return {};
        LARGE_INTEGER size{}; DWORD read = 0;
        if (!GetFileSizeEx(file, &size) || size.QuadPart <= 0 || size.QuadPart > 65536) { CloseHandle(file); return {}; }
        std::string data(static_cast<size_t>(size.QuadPart), '\0');
        bool ok = ReadFile(file, &data[0], static_cast<DWORD>(data.size()), &read, nullptr) != 0;
        CloseHandle(file);
        if (!ok || read != data.size()) return {};
        std::istringstream lines(data);
        std::string header, tag, sha, path;
        auto strip = [](std::string& s) { while (!s.empty() && (s.back() == '\r' || s.back() == '\n')) s.pop_back(); };
        if (!std::getline(lines, header) || !std::getline(lines, tag) || !std::getline(lines, sha) || !std::getline(lines, path)) return {};
        strip(header); strip(tag); strip(sha); strip(path);
        if (header != "ChucaoPendingUpdate 1") return {};
        PendingUpdate item{FromUtf8(tag), FromUtf8(path), LowerAscii(FromUtf8(sha))};
        int parsed[3]{};
        if (!ParseVersionTriple(item.tag, parsed) || !IsValidSha256Hex(item.sha256) || item.installerPath.empty()) return {};
        return item;
    }
    bool Write(const PendingUpdate& item) const {
        int parsed[3]{};
        if (filename_.empty() || !ParseVersionTriple(item.tag, parsed) || !IsValidSha256Hex(item.sha256) || item.installerPath.empty())
            return false;
        auto slash = filename_.find_last_of(L"\\/");
        if (slash == std::wstring::npos) return false;
        if (!CreateDirectoryW(filename_.substr(0, slash).c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) return false;
        std::string data = "ChucaoPendingUpdate 1\n" + ToUtf8(item.tag) + "\n" + ToUtf8(LowerAscii(item.sha256)) + "\n" + ToUtf8(item.installerPath) + "\n";
        std::wstring temp = filename_ + L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
        HANDLE file = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE) return false;
        DWORD written = 0;
        bool ok = WriteFile(file, data.data(), static_cast<DWORD>(data.size()), &written, nullptr) != 0 && written == data.size() && FlushFileBuffers(file);
        CloseHandle(file);
        if (ok) ok = MoveFileExW(temp.c_str(), filename_.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
        if (!ok) DeleteFileW(temp.c_str());
        return ok;
    }
    void Clear() const {
        if (!filename_.empty()) DeleteFileW(filename_.c_str());
    }
};

void CleanupOldInstallers(const std::wstring& updatesDir, const std::wstring& keepPath = {}) {
    if (updatesDir.empty()) return;
    WIN32_FIND_DATAW find{};
    HANDLE handle = FindFirstFileW((updatesDir + L"\\*").c_str(), &find);
    if (handle == INVALID_HANDLE_VALUE) return;
    do {
        if (find.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        std::wstring full = updatesDir + L"\\" + find.cFileName;
        if (!keepPath.empty() && CompareStringOrdinal(full.c_str(), -1, keepPath.c_str(), -1, TRUE) == CSTR_EQUAL) continue;
        DeleteFileW(full.c_str());
    } while (FindNextFileW(handle, &find));
    ::FindClose(handle);
}

std::wstring BuildSilentInstallerArgs(const std::wstring& installDir, const std::wstring& relaunchArgs = {}) {
    std::wstring args = L"/SILENT /SUPPRESSMSGBOXES /NORESTART /CLOSEAPPLICATIONS /DIR=\"" + installDir + L"\" /RELAUNCH=1";
    if (!relaunchArgs.empty()) {
        std::wstring escaped;
        for (wchar_t c : relaunchArgs) {
            if (c == L'"') escaped += L"\"\"";
            else escaped += c;
        }
        args += L" /RELAUNCHARGS=\"" + escaped + L"\"";
    }
    return args;
}

bool LaunchSilentInstaller(const std::wstring& installerPath, const std::wstring& installDir, const std::wstring& relaunchArgs = {}) {
    if (installerPath.empty() || installDir.empty()) return false;
    std::wstring cmd = L"\"" + installerPath + L"\" " + BuildSilentInstallerArgs(installDir, relaunchArgs);
    STARTUPINFOW si{}; si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(installerPath.c_str(), &cmd[0], nullptr, nullptr, FALSE, 0, nullptr, installDir.c_str(), &si, &pi))
        return false;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}

// One owned worker. Results stay in this object and are polled by the UI,
// so closing a dialog cannot leave a pointer in a destroyed window's queue.
class UpdateChecks {
    std::mutex mutex_;
    std::condition_variable wake_;
    bool stop_ = false, pending_ = false, download_ = false;
    std::wstring updatesDir_;
    unsigned long long ticket_ = 0;
    std::atomic<bool> cancelFlag_{false};
    std::unique_ptr<UpdateInfo> result_;
    std::function<UpdateInfo()> check_;
    std::thread thread_;
    void Run() {
        std::unique_lock<std::mutex> lock(mutex_);
        for (;;) {
            wake_.wait(lock, [this] { return stop_ || pending_; });
            if (stop_) return;
            auto ticket = ticket_;
            bool download = download_;
            std::wstring updatesDir = updatesDir_;
            pending_ = false;
            cancelFlag_ = false;
            lock.unlock();
            auto result = std::make_unique<UpdateInfo>();
            try {
                *result = check_();
                if (download && result->checked && result->newer && !cancelFlag_.load())
                    DownloadVerifiedInstaller(*result, updatesDir, &cancelFlag_);
            } catch (...) {}
            lock.lock();
            if (!stop_ && ticket == ticket_) result_ = std::move(result);
        }
    }
public:
    explicit UpdateChecks(std::function<UpdateInfo()> check = CheckForUpdate)
        : check_(std::move(check)), thread_([this] { Run(); }) {}
    ~UpdateChecks() {
        cancelFlag_ = true;
        { std::lock_guard<std::mutex> lock(mutex_); stop_ = true; }
        wake_.notify_one();
        thread_.join();
    }
    unsigned long long Start(bool downloadInstaller = false, std::wstring updatesDir = {}) {
        std::lock_guard<std::mutex> lock(mutex_);
        cancelFlag_ = true;
        ++ticket_; result_.reset(); download_ = downloadInstaller; updatesDir_ = std::move(updatesDir);
        pending_ = true; wake_.notify_one();
        return ticket_;
    }
    void Cancel(unsigned long long ticket) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (ticket == ticket_) { cancelFlag_ = true; ++ticket_; pending_ = false; result_.reset(); }
    }
    std::unique_ptr<UpdateInfo> Take(unsigned long long ticket) {
        std::lock_guard<std::mutex> lock(mutex_);
        return ticket == ticket_ ? std::move(result_) : nullptr;
    }
};
} // namespace
