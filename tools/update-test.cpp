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
        puts("updates: cancellation, superseded result, single delivery and managed shutdown OK");
        return 0;
    } catch (const std::exception& error) { fprintf(stderr, "%s\n", error.what()); return 1; }
}
