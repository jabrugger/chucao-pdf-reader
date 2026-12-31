#include <windows.h>
#include <string>
#include <memory>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <functional>
#include <chrono>
#include <cstdio>
#include <stdexcept>
#include "../src/app-info.h"
#include "../src/updater.h"
int main() {
    try {
        auto detected = FromReleaseTag(L"v9.9.9");
        if (!detected.newer || detected.url != std::wstring(CHUCAO_WIDE(CHUCAO_REPOSITORY)) + L"/releases/tag/v9.9.9")
            throw std::runtime_error("update link must target the detected release");
        if (!FromReleaseTag(L"invalid/tag").url.empty())
            throw std::runtime_error("invalid tag must not produce a release link");
        std::mutex mutex;
        std::condition_variable wake;
        bool started = false, release = false;
        int calls = 0;
        UpdateChecks checks([&] {
            std::unique_lock<std::mutex> lock(mutex);
            ++calls; started = true; wake.notify_all();
            if (calls == 1) wake.wait(lock, [&] { return release; });
            UpdateInfo info; info.checked = true; info.latest = std::to_wstring(calls);
            return info;
        });
        auto first = checks.Start();
        {
            std::unique_lock<std::mutex> lock(mutex);
            if (!wake.wait_for(lock, std::chrono::seconds(5), [&] { return started; }))
                throw std::runtime_error("worker did not start");
        }
        checks.Cancel(first); // Closing a dialog does not wait for the network.
        auto second = checks.Start();
        { std::lock_guard<std::mutex> lock(mutex); release = true; }
        wake.notify_all();
        auto deadline = GetTickCount64() + 5000;
        std::unique_ptr<UpdateInfo> result;
        while (!(result = checks.Take(second)) && GetTickCount64() < deadline) Sleep(1);
        if (!result || result->latest != L"2" || checks.Take(first) || checks.Take(second))
            throw std::runtime_error("stale result or ownership mismatch");
        bool finished = false;
        {
            UpdateChecks closing([&] {
                { std::lock_guard<std::mutex> lock(mutex); started = true; }
                wake.notify_all();
                Sleep(20);
                finished = true;
                return UpdateInfo{};
            });
            { std::lock_guard<std::mutex> lock(mutex); started = false; }
            closing.Start();
            std::unique_lock<std::mutex> lock(mutex);
            wake.wait(lock, [&] { return started; });
        }
        if (!finished) throw std::runtime_error("shutdown did not join the active worker");

        // SHA256SUMS.txt parsing, URL allowlist, installer naming, CNG SHA-256 and PendingUpdateStore
        std::string sums =
            "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA  Chucao-0.2.21-win-x64.zip\r\n"
            "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef *Chucao-0.2.21-setup.exe\n"
            "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb  ../evil.exe\n";
        if (ParseSha256Sums(sums, L"Chucao-0.2.21-setup.exe") != L"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef")
            throw std::runtime_error("failed to parse SHA256SUMS.txt");
        if (ParseSha256Sums(sums, L"Chucao-0.2.21-win-x64.zip") != L"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa")
            throw std::runtime_error("SHA256SUMS.txt hex should normalize to lowercase");
        if (!ParseSha256Sums(sums, L"../evil.exe").empty() || !ParseSha256Sums(sums, L"missing.exe").empty())
            throw std::runtime_error("invalid or missing SHA256SUMS entry must be rejected");
        if (InstallerFileNameForTag(L"v0.2.21") != L"Chucao-0.2.21-setup.exe" || !InstallerFileNameForTag(L"bad").empty())
            throw std::runtime_error("installer filename derivation mismatch");
        if (!ParseAllowedUpdateUrl(L"https://github.com/jabrugger/chucao-pdf-reader/releases/download/v0.2.21/SHA256SUMS.txt") ||
            !ParseAllowedUpdateUrl(L"https://objects.githubusercontent.com/some/asset") ||
            ParseAllowedUpdateUrl(L"http://github.com/insecure") ||
            ParseAllowedUpdateUrl(L"https://evil.example.com/Chucao-setup.exe"))
            throw std::runtime_error("update URL allowlist failed");

        wchar_t tempDir[MAX_PATH]{};
        GetTempPathW(MAX_PATH, tempDir);
        std::wstring testDir = std::wstring(tempDir) + L"chucao-update-test-" + std::to_wstring(GetCurrentProcessId());
        CreateDirectoryW(testDir.c_str(), nullptr);
        std::wstring sampleFile = testDir + L"\\sample.bin";
        HANDLE hf = CreateFileW(sampleFile.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hf == INVALID_HANDLE_VALUE) throw std::runtime_error("cannot create sha256 test file");
        const char abc[] = "abc";
        DWORD written = 0;
        WriteFile(hf, abc, 3, &written, nullptr);
        CloseHandle(hf);
        std::wstring abcSha = ComputeFileSha256(sampleFile);
        if (abcSha != L"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")
            throw std::runtime_error("SHA-256 vector mismatch for 'abc'");

        PendingUpdateStore pendingStore(testDir + L"\\pending-update.dat");
        if (!pendingStore.Write({L"v0.2.22", sampleFile, abcSha}))
            throw std::runtime_error("PendingUpdateStore write failed");
        auto pendingRead = pendingStore.Read();
        if (!pendingRead || pendingRead->tag != L"v0.2.22" || pendingRead->installerPath != sampleFile || pendingRead->sha256 != abcSha)
            throw std::runtime_error("PendingUpdateStore round-trip mismatch");
        pendingStore.Clear();
        if (pendingStore.Read().has_value())
            throw std::runtime_error("PendingUpdateStore clear failed");
        if (pendingStore.Write({L"not-a-tag", sampleFile, abcSha}) || pendingStore.Write({L"v0.2.22", sampleFile, L"short"}))
            throw std::runtime_error("PendingUpdateStore must reject invalid records");
        auto installerArgs = BuildSilentInstallerArgs(L"C:\\Mis apps\\Chucao");
        // Setup strips quotes inside its parameters, so no document path may travel there.
        if (installerArgs.find(L"/SILENT") == std::wstring::npos || installerArgs.find(L"/RELAUNCH=1") == std::wstring::npos ||
            installerArgs.find(L"/DIR=\"C:\\Mis apps\\Chucao\"") == std::wstring::npos || installerArgs.find(L"/RELAUNCHARGS") != std::wstring::npos)
            throw std::runtime_error("silent installer args mismatch");
        DeleteFileW(sampleFile.c_str());
        RemoveDirectoryW(testDir.c_str());

        puts("updates: cancellation, superseded result, single delivery, SHA-256, URL allowlist, pending store and managed shutdown OK");
        return 0;
    } catch (const std::exception& error) { fprintf(stderr, "%s\n", error.what()); return 1; }
}
