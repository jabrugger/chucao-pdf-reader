#include "../src/settings.h"
#include "../src/session-state.h"
#include <cstdio>
#include <stdexcept>
void Check(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
void Raw(const std::wstring& name, const std::string& data) {
    HANDLE file = CreateFileW(name.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    Check(file != INVALID_HANDLE_VALUE, "create fixture"); DWORD written = 0;
    bool ok = WriteFile(file, data.data(), static_cast<DWORD>(data.size()), &written, nullptr) != 0;
    CloseHandle(file); Check(ok && written == data.size(), "write fixture");
}
int wmain(int argc, wchar_t** argv) {
    if (argc != 2) return 2;
    try {
        std::wstring folder = argv[1]; CreateDirectoryW(folder.c_str(), nullptr);
        auto settingsFile = folder + L"\\unit-settings.dat", sessionFile = folder + L"\\unit-session.dat";
        SettingsStore settings(settingsFile); SessionStore sessions(sessionFile);
        Raw(settingsFile, "\xef\xbb\xbf" "ChucaoSettings 1\r\ntheme=dark\r\n");
        auto read = settings.Read(); Check(read && read->dark && !read->restoreSession, "legacy theme and safe default");
        Check(settings.Write({false, true}), "save restore preference"); read = settings.Read();
        Check(read && !read->dark && read->restoreSession, "preferences round trip");
        Check(settings.Write({true, false, true}), "save system theme"); read = settings.Read();
        Check(read && read->followSystem && !read->restoreSession, "system theme round trip");
        Raw(settingsFile, "ChucaoSettings 1\ntheme=system\nrestore=1\n"); read = settings.Read();
        Check(read && read->followSystem && read->restoreSession, "system theme with restore");
        Raw(settingsFile, "ChucaoSettings 1\ntheme=dark\n"); read = settings.Read();
        Check(read && read->dark && !read->followSystem, "explicit theme does not follow system");
        Check(read && read->autoShowOutline, "index opens automatically by default");
        Check(settings.Write({false, false, false, false}), "save manual index"); read = settings.Read();
        Check(read && !read->autoShowOutline, "manual index round trip");
        Raw(settingsFile, "ChucaoSettings 1\ntheme=light\noutline=0\nrestore=1\n"); read = settings.Read();
        Check(read && !read->autoShowOutline && read->restoreSession, "outline preference alongside restore");
        Raw(settingsFile, "ChucaoSettings 1\ntheme=light\nupdates=1\n"); read = settings.Read();
        Check(read && read->checkUpdates, "updates preference parsed");
        Raw(settingsFile, "ChucaoSettings 1\ntheme=dark\nupdates=maybe\n"); Check(!settings.Read(), "invalid updates preference ignored safely");
        AppSettings withUpdates; withUpdates.checkUpdates = true; withUpdates.autoUpdate = true;
        Check(settings.Write(withUpdates), "save updates preference"); read = settings.Read();
        Check(read && read->checkUpdates && read->autoUpdate && !read->dark && !read->restoreSession && read->autoShowOutline, "updates and auto_update preference round trip");
        Raw(settingsFile, "ChucaoSettings 1\ntheme=light\nupdates=1\nauto_update=maybe\n"); Check(!settings.Read(), "invalid auto_update preference ignored safely");
        Raw(settingsFile, "ChucaoSettings 1\ntheme=light\nupdates=1\nupdates_last=1700000000\n"); read = settings.Read();
        Check(read && read->updatesLastCheck == 1700000000, "last update check parsed");
        Raw(settingsFile, "ChucaoSettings 1\ntheme=dark\nupdates_last=oops\n"); Check(!settings.Read(), "invalid last update check ignored safely");
        withUpdates.updatesLastCheck = 1700000123;
        Check(settings.Write(withUpdates), "save last update check"); read = settings.Read();
        Check(read && read->updatesLastCheck == 1700000123, "last update check round trip");
        Raw(settingsFile, "ChucaoSettings 1\ntheme=dark\noutline=maybe\n"); Check(!settings.Read(), "invalid outline preference ignored safely");
        Raw(settingsFile, "ChucaoSettings 1\ntheme=dark\nrestore=oops\n"); Check(!settings.Read(), "invalid restore ignored safely");
        Check(settings.Write({false, false, false, true, true, {10, 20, 1010, 720}, false}), "save window placement");
        read = settings.Read();
        Check(read && read->hasWindow && read->windowRect.left == 10 && read->windowRect.bottom == 720 && !read->maximized, "window placement round trip");
        Raw(settingsFile, "ChucaoSettings 1\ntheme=dark\nwindow=10 20 1010 720 1\n"); read = settings.Read();
        Check(read && read->hasWindow && read->maximized, "maximized window flag");
        Raw(settingsFile, "ChucaoSettings 1\ntheme=dark\nwindow=oops\n"); Check(!settings.Read(), "invalid window ignored safely");
        Raw(settingsFile, "ChucaoSettings 1\ntheme=dark\nwindow=10 20 20 20 0\n"); Check(!settings.Read(), "degenerate window ignored safely");
        // Two windows: each one saves its own change without undoing the other's.
        AppSettings base; base.restoreSession = true; Check(settings.Write(base), "shared starting point");
        AppSettings stale = base; // What a second window read at startup.
        Check(settings.Update(base, [](AppSettings& value) { value.dark = true; value.restoreSession = false; }).has_value(), "first window changes options");
        auto merged = settings.Update(stale, [](AppSettings& value) { value.hasWindow = true; value.windowRect = {10, 20, 1010, 720}; });
        read = settings.Read();
        Check(merged && read && read->dark && !read->restoreSession && read->hasWindow && read->windowRect.right == 1010, "closing the second window keeps the first one's options");
        DeleteFileW(settingsFile.c_str());
        Check(settings.Update(stale, [](AppSettings& value) { value.updatesLastCheck = 7; }).has_value(), "update without a file");
        read = settings.Read(); Check(read && read->restoreSession && read->updatesLastCheck == 7, "missing file starts from the window's own options");
        // Command line of a start that installs a pending update first.
        auto reopened = SessionFromArguments({L"--theme-dark", folder + L"\\informe final.pdf", folder + L"\\b.pdf", folder + L"/INFORME FINAL.pdf"});
        Check(reopened.paths.size() == 2 && reopened.active == 0, "arguments: switches skipped, repeated document activates its tab");
        Check(sessions.Write(reopened) && sessions.Read().paths.size() == 2 &&
            sessions.Read().paths[0] == ReadingStateStore::NormalizePath(folder + L"\\informe final.pdf"), "paths with spaces survive the update");
        Check(SessionFromArguments({}).paths.empty(), "no documents, no session");
        SavedSession session{{folder + L"\\lectura-café.pdf", folder + L"\\漢字.pdf"}, 1};
        Check(sessions.Write(session), "save Unicode session"); auto saved = sessions.Read();
        Check(saved.paths.size() == 2 && saved.active == 1 && saved.paths[1] == ReadingStateStore::NormalizePath(session.paths[1]), "paths, order and active tab round trip");
        session.active = 2; Check(!sessions.Write(session), "invalid active tab rejected");
        session.active = 0; session.paths.resize(65, L"C:\\x.pdf"); Check(!sessions.Write(session), "bounded session");
        Raw(sessionFile, "ChucaoSession 1\n5\n\"C:\\\\x.pdf\"\n"); Check(sessions.Read().paths.empty(), "invalid active record ignored");
        Raw(sessionFile, "ChucaoSession 1\n0\n\"\xff\"\n"); Check(sessions.Read().paths.empty(), "invalid UTF-8 ignored");
        Raw(sessionFile, std::string(1024 * 1024 + 1, 'x')); Check(sessions.Read().paths.empty(), "oversized session ignored");
        Check(sessions.Write({}) && sessions.Read().paths.empty(), "clear and recover corrupt session");
        Check(!SessionStore(folder).Write({}), "write failure preserves directory");
        std::puts("preferences: legacy, opt-in, updates, window placement, Unicode, active tab, bounds, corruption and clear OK"); return 0;
    } catch (const std::exception& error) { std::fprintf(stderr, "%s\n", error.what()); return 1; }
}
