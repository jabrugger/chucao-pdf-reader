// Diagnostic methods included inside Reader. All normal reader entry points stay in reader.h.
    void RunUpdatesTest() {
        std::string body;
        HANDLE file = CreateFileW(updatesTestFile.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
            OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file != INVALID_HANDLE_VALUE) {
            LARGE_INTEGER size{}; DWORD read = 0;
            if (GetFileSizeEx(file, &size) && size.QuadPart > 0 && size.QuadPart <= 65536) {
                body.resize(static_cast<size_t>(size.QuadPart));
                if (!ReadFile(file, &body[0], static_cast<DWORD>(body.size()), &read, nullptr)) body.clear();
                body.resize(read);
            }
            CloseHandle(file);
        }
        // Trim trailing whitespace/newlines before inspecting the fixture format.
        while (!body.empty() && (body.back() == '\r' || body.back() == '\n' || body.back() == ' ' || body.back() == '\t'))
            body.pop_back();
        UpdateInfo info;
        if (body.rfind("https://", 0) == 0 || body.rfind("http://", 0) == 0) {
            int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, body.data(), static_cast<int>(body.size()), nullptr, 0);
            std::wstring location;
            if (count > 0) {
                location.resize(count);
                MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, body.data(), static_cast<int>(body.size()), &location[0], count);
            }
            info = FromReleaseTag(LatestTagFromLocation(location));
        } else {
            info = FromReleaseJson(body);
        }
        char data[512]{};
        int size = sprintf_s(data, "{\"success\":%s,\"newer\":%s,\"latest\":\"%ls\"}\n",
            info.checked ? "true" : "false", info.newer ? "true" : "false", info.latest.c_str());
        HANDLE output = CreateFileW(benchmarkReport.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (output != INVALID_HANDLE_VALUE) { DWORD written = 0; WriteFile(output, data, size, &written, nullptr); CloseHandle(output); }
        PostMessageW(window, WM_CLOSE, 0, 0);
    }

    void RunSessionTest() {
        if (sessionTest == 1) OpenDocument(sessionTestA);
        else if (sessionTest == 2) { if (!RestoreSession()) BenchmarkResult(false); }
        else {
            bool ok = !RestoreSession() && tabs.empty() && !worker;
            RefreshHomeRecents(); sessionChecks = 2;
            SaveTestImage(benchmarkReport + L".home.bmp", window);
            BenchmarkResult(ok && recentEntries.size() == 2);
        }
    }

    void CheckSessionImage() {
        if (!pages || !viewReady || pendingReadingState) return;
        if (sessionTest == 1) {
            if (sessionStep == 0) { sessionChecks = 1; sessionStep = 1; OpenDocument(sessionTestB); }
            else {
                bool ok = tabs.size() == 2 && activeTab == 1 && pages == 4 && SaveSession();
                auto saved = SessionStore(SessionFile()).Read(); sessionChecks = 3;
                BenchmarkResult(ok && saved.paths.size() == 2 && saved.active == 1);
            }
        } else if (sessionTest == 2) {
            bool ok = restoreLastSession && tabs.size() == 2 && activeTab == 1 && pages == 4;
            ++sessionChecks;
            while (!tabs.empty()) CloseTab(activeTab);
            RefreshHomeRecents();
            ok = ok && recentEntries.size() == 2 && SendMessageW(homeList, LB_GETCOUNT, 0, 0) == 2;
            HWND clear = GetDlgItem(window, ForgetHistory);
            RECT action{}, list{};
            GetWindowRect(clear, &action); GetWindowRect(homeList, &list);
            ok = ok && (GetWindowLongPtrW(clear, GWL_STYLE) & WS_VISIBLE) && action.bottom == list.top && action.right <= list.right;

            ++sessionChecks; SaveTestImage(benchmarkReport + L".home.bmp", window);
            HWND options = CreateDialogParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_SETTINGS), window, SettingsProc, reinterpret_cast<LPARAM>(this));
            ok = ok && options && !GetDlgItem(options, IDC_SETTINGS_CLEAR) && SettingChecked(options, IDC_SETTINGS_RESTORE);
            if (options) { SaveTestImage(benchmarkReport + L".settings.bmp", options); DestroyWindow(options); }
            ++sessionChecks; BenchmarkResult(ok);
        }
    }

    void RunHcTest() {
        forceHighContrast = true;
        ApplyPalette(false, false);
        const auto& palette = UiTheme();
        bool ok = palette.bar == GetSysColor(COLOR_WINDOW) && palette.ink == GetSysColor(COLOR_WINDOWTEXT) &&
            palette.accent == GetSysColor(COLOR_HIGHLIGHT) && palette.canvas == GetSysColor(COLOR_WINDOW) &&
            palette.sheet == GetSysColor(COLOR_WINDOW) && !UiDark();
        SaveTestImage(benchmarkReport + L".hc.bmp");
        BenchmarkResult(ok);
    }

    void RunKeysTest() {
        bool ok = true;
        std::wstring debug;
        const int expected[] = {OpenMenu, Outline, Find, Previous, Next, Smaller, Larger, Fit, RotateCmd, Print, Theme, About};
        HWND item = GetDlgItem(window, OpenMenu);
        for (int id : expected) {
            debug += L"expect=" + std::to_wstring(id) + L" item=" + std::to_wstring(item ? GetDlgCtrlID(item) : -1) +
                L" tab=" + std::to_wstring(item ? (GetWindowLongPtrW(item, GWL_STYLE) & WS_TABSTOP) != 0 : 0) + L"\n";
            ok = ok && item == GetDlgItem(window, id);
            ok = ok && item && (GetWindowLongPtrW(item, GWL_STYLE) & WS_TABSTOP);
            if (!item) break;
            item = GetNextDlgTabItem(window, item, FALSE);
        }
        debug += L"cycle=" + std::to_wstring(item ? GetDlgCtrlID(item) : -1) + L"\n";
        ok = ok && item == GetDlgItem(window, OpenMenu);
        auto accessibleName = [](HWND control) {
            IAccessible* accessible = nullptr;
            std::wstring result;
            if (SUCCEEDED(AccessibleObjectFromWindow(control, static_cast<DWORD>(OBJID_CLIENT), IID_IAccessible,
                reinterpret_cast<void**>(&accessible)))) {
                VARIANT self{}; self.vt = VT_I4; self.lVal = CHILDID_SELF;
                BSTR name = nullptr;
                if (SUCCEEDED(accessible->get_accName(self, &name)) && name) {
                    result = name; SysFreeString(name);
                }
                accessible->Release();
            }
            return result;
        };
        auto queryName = accessibleName(query), themeName = accessibleName(GetDlgItem(window, Theme));
        auto previousName = accessibleName(GetDlgItem(window, Previous));
        debug += L"query=" + queryName + L"\ntheme=" + themeName + L"\nprevious=" + previousName + L"\n";
        ok = ok && queryName.find(L"Buscar") != std::wstring::npos;
        ok = ok && themeName.find(L"Opciones") != std::wstring::npos;
        ok = ok && previousName.find(L"Página anterior") != std::wstring::npos;
        status = L"Estado accesible de prueba"; Redraw();
        auto statusName = accessibleName(statusBar);
        debug += L"status=" + statusName + L"\n";
        ok = ok && statusBar && (GetWindowLongPtrW(statusBar, GWL_STYLE) & WS_VISIBLE) &&
            statusName == L"Estado accesible de prueba";
        SetFocus(window); CycleFocus();
        debug += L"focus1=" + std::to_wstring(GetFocus() ? GetDlgCtrlID(GetFocus()) : -1) + L"\n";
        ok = ok && GetFocus() == GetDlgItem(window, OpenMenu);
        CycleFocus();
        debug += L"focus2=" + std::to_wstring(GetFocus() ? GetDlgCtrlID(GetFocus()) : -1) + L"\n";
        ok = ok && GetFocus() == window;
        // Tab must move focus among the custom toolbar buttons through the dialog manager.
        SetFocus(GetDlgItem(window, OpenMenu));
        MSG key{}; key.hwnd = GetDlgItem(window, OpenMenu); key.message = WM_KEYDOWN; key.wParam = VK_TAB;
        IsDialogMessageW(window, &key);
        debug += L"tab=" + std::to_wstring(GetFocus() ? GetDlgCtrlID(GetFocus()) : -1) + L"\n";
        ok = ok && GetFocus() == GetDlgItem(window, Outline);
        SetFocus(window);
        if (!ok) {
            HANDLE log = CreateFileW((benchmarkReport + L".keys.txt").c_str(), GENERIC_WRITE, 0, nullptr,
                CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (log != INVALID_HANDLE_VALUE) {
                DWORD written = 0;
                WriteFile(log, debug.data(), static_cast<DWORD>(debug.size() * sizeof(wchar_t)), &written, nullptr);
                CloseHandle(log);
            }
        }
        SaveTestImage(benchmarkReport + L".keys.bmp");
        BenchmarkResult(ok);
    }

    void RunDpiTest() {
        bool ok = dpi >= 48;
        SaveTestImage(benchmarkReport + L".initial.bmp");
        auto apply = [&](int target, const wchar_t* suffix) {
            RECT rc{}; GetWindowRect(window, &rc);
            int width = rc.right - rc.left, height = rc.bottom - rc.top;
            RECT suggested{rc.left, rc.top, rc.left + MulDiv(width, target, dpi), rc.top + MulDiv(height, target, dpi)};
            SendMessageW(window, WM_DPICHANGED, MAKELONG(target, target), reinterpret_cast<LPARAM>(&suggested));
            LOGFONTW logFont{}; HFONT current = font;
            ok = ok && dpi == target && current && GetObjectW(current, sizeof(logFont), &logFont) == sizeof(logFont) &&
                logFont.lfHeight == -D(14) && BarPixels() == MulDiv(52, target, 96) &&
                ViewHeight() > 0 && ViewWidth() > 0;
            RECT about{}; GetWindowRect(GetDlgItem(window, About), &about);
            ok = ok && about.right - about.left == D(36);
            if (outlineTree) ok = ok && TreeView_GetItemHeight(outlineTree) == D(32);
            SaveTestImage(benchmarkReport + suffix);
        };
        apply(144, L".144.bmp");
        apply(192, L".192.bmp");
        BenchmarkResult(ok);
    }

    void RunThemeTest() {
        bool ok = true;
        auto writeRaw = [&](const std::string& content) {
            HANDLE file = CreateFileW(settingsFile.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (file == INVALID_HANDLE_VALUE) return false;
            DWORD written = 0;
            bool result = WriteFile(file, content.data(), static_cast<DWORD>(content.size()), &written, nullptr) != 0 &&
                written == content.size();
            CloseHandle(file);
            return result;
        };
        ok = ok && writeRaw("not a settings file\n");
        LoadTheme(); ok = ok && !UiDark(); // Corrupt profile falls back to light.
        // A UTF-8 BOM and CRLF line endings from another editor must still load dark.
        ok = ok && writeRaw(std::string("\xEF\xBB\xBF") + "ChucaoSettings 1\r\ntheme=dark\r\n");
        LoadTheme(); ok = ok && UiDark();
        ToggleTheme(); ok = ok && !UiDark();
        auto settings = SettingsStore(settingsFile).Read();
        ok = ok && settings.has_value() && !settings->dark;
        ToggleTheme(); ok = ok && UiDark();
        settings = SettingsStore(settingsFile).Read();
        ok = ok && settings.has_value() && settings->dark;
        SaveTestImage(benchmarkReport + L".dark.bmp");
        bool savedAutoUpdate = autoUpdate;
        autoUpdate = true;
        ok = ok && SettingsStore(settingsFile).Write(CollectSettings()); // Saved, as when Options opens.
        HWND options = CreateDialogParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_SETTINGS), window, SettingsProc, reinterpret_cast<LPARAM>(this));
        ok = ok && options != nullptr;
        if (options) {
            auto accessibleToggle = [&](int id, long expectedRole) {
                HWND control = GetDlgItem(options, id);
                IAccessible* accessible = nullptr;
                if (FAILED(AccessibleObjectFromWindow(control, static_cast<DWORD>(OBJID_CLIENT), IID_IAccessible, reinterpret_cast<void**>(&accessible)))) return false;
                VARIANT self{}; self.vt = VT_I4; self.lVal = CHILDID_SELF;
                VARIANT role{}, state{};
                bool valid = SUCCEEDED(accessible->get_accRole(self, &role)) && role.vt == VT_I4 && role.lVal == expectedRole &&
                    SUCCEEDED(accessible->get_accState(self, &state)) && state.vt == VT_I4 &&
                    ((state.lVal & STATE_SYSTEM_CHECKED) != 0) == SettingChecked(options, id) &&
                    ((state.lVal & STATE_SYSTEM_UNAVAILABLE) != 0) == (IsWindowEnabled(control) == FALSE);
                VariantClear(&role); VariantClear(&state); accessible->Release(); return valid;
            };
            for (int id : {IDC_SETTINGS_RESTORE, IDC_SETTINGS_OUTLINE, IDC_SETTINGS_ASSOCIATE, IDC_SETTINGS_UPDATES, IDC_SETTINGS_AUTO_UPDATE})
                ok = accessibleToggle(id, ROLE_SYSTEM_CHECKBUTTON) && ok;
            for (int id : {IDC_SETTINGS_THEME_SYSTEM, IDC_SETTINGS_THEME_LIGHT, IDC_SETTINGS_THEME_DARK})
                ok = accessibleToggle(id, ROLE_SYSTEM_RADIOBUTTON) && ok;
            if (!IsInstalledCopy()) ok = ok && !SettingChecked(options, IDC_SETTINGS_AUTO_UPDATE);
            std::wstring helpChecks;
            auto checkHelp = [&](bool value, const wchar_t* name) {
                ok = value && ok;
                helpChecks += std::wstring(name) + (value ? L": OK\n" : L": FAIL\n");
            };
            HWND help = reinterpret_cast<HWND>(GetPropW(options, L"ChucaoSettingsHelp"));
            checkHelp(help && SendMessageW(help, TTM_GETTOOLCOUNT, 0, 0) == 6, L"six help tools registered");
            checkHelp(!IsWindowVisible(help) && !GetPropW(options, L"ChucaoActiveHelp"), L"hidden when Options opens");
            for (int id = IDC_SETTINGS_HELP_THEME; id <= IDC_SETTINGS_HELP_AUTO_UPDATE; ++id) {
                HWND button = GetDlgItem(options, id);
                HWND target = reinterpret_cast<HWND>(GetPropW(button, L"ChucaoHelpTarget"));
                RECT optionBounds{}, helpBounds{};
                GetWindowRect(target, &optionBounds); GetWindowRect(button, &helpBounds);
                checkHelp(target && optionBounds.top == helpBounds.top && optionBounds.bottom == helpBounds.bottom, L"help aligned with option");
                SendMessageW(button, WM_MOUSEMOVE, 0, 0);
                checkHelp(GetPropW(button, L"ChucaoHelpHover") != nullptr, L"mouse enters help");
                wchar_t helpText[512]{};
                TOOLINFOW tool{sizeof(tool)}; tool.hwnd = options; tool.uId = reinterpret_cast<UINT_PTR>(button);
                tool.lpszText = helpText;
                checkHelp(SendMessageW(help, TTM_GETTOOLINFOW, 0, reinterpret_cast<LPARAM>(&tool)) != 0, L"tooltip metadata available");
                checkHelp(helpText[0], L"help text available");
                SendMessageW(button, WM_MOUSELEAVE, 0, 0);
                checkHelp(GetPropW(button, L"ChucaoHelpHover") == nullptr, L"mouse leaves help");
                SetFocus(button);
                checkHelp(GetFocus() == button && IsWindowVisible(help), L"keyboard focus opens tooltip");
                SendMessageW(button, WM_MOUSELEAVE, 0, 0);
                checkHelp(GetFocus() == button && !IsWindowVisible(help), L"mouse leave hides even with focus");
                SetFocus(GetDlgItem(options, IDC_SETTINGS_THEME_DARK));
                SetFocus(button);
                checkHelp(IsWindowVisible(help), L"keyboard refocus opens tooltip");
                SetFocus(GetDlgItem(options, IDC_SETTINGS_THEME_DARK));
                checkHelp(!IsWindowVisible(help), L"focus change hides tooltip");
                SetFocus(button);
                MSG escape{}; escape.hwnd = button; escape.message = WM_KEYDOWN; escape.wParam = VK_ESCAPE;
                checkHelp(IsDialogMessageW(options, &escape) != 0, L"Escape handled by dialog navigation");
                checkHelp(IsWindow(options) && !IsWindowVisible(help), L"Escape hides tooltip and keeps dialog open");
                SetFocus(GetDlgItem(options, IDC_SETTINGS_THEME_DARK));
                if (id == IDC_SETTINGS_HELP_THEME) {
                    // The simulated hover above can queue a real mouse-leave
                    // notification because the physical pointer is elsewhere.
                    TRACKMOUSEEVENT cancel{sizeof(cancel), TME_CANCEL | TME_LEAVE, button, 0};
                    TrackMouseEvent(&cancel);
                    MSG leave{};
                    while (PeekMessageW(&leave, button, WM_MOUSELEAVE, WM_MOUSELEAVE, PM_REMOVE)) {}
                }
                SetFocus(button);
                if (id == IDC_SETTINGS_HELP_THEME) {
                    checkHelp(IsWindowVisible(help), L"real timeout begins with visible tooltip");
                    auto timerStarted = GetTickCount64();
                    auto deadline = timerStarted + 6500;
                    while (IsWindowVisible(help) && GetTickCount64() < deadline) {
                        MSG pending{};
                        while (PeekMessageW(&pending, nullptr, 0, 0, PM_REMOVE)) {
                            TranslateMessage(&pending); DispatchMessageW(&pending);
                        }
                        Sleep(10);
                    }
                    checkHelp(GetTickCount64() - timerStarted >= 4500, L"real five-second timer elapsed");
                } else SendMessageW(button, WM_TIMER, 1, 0);
                checkHelp(!IsWindowVisible(help), L"timeout hides tooltip");
                SetFocus(GetDlgItem(options, IDC_SETTINGS_THEME_DARK));
                SetFocus(button);
                SendMessageW(options, WM_ACTIVATE, WA_INACTIVE, 0);
                checkHelp(!IsWindowVisible(help), L"deactivation hides tooltip");
                SetFocus(GetDlgItem(options, IDC_SETTINGS_THEME_DARK));
            }
            HANDLE checkFile = CreateFileW((benchmarkReport + L".help-checks.txt").c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (checkFile != INVALID_HANDLE_VALUE) {
                auto data = Utf8(helpChecks); DWORD written = 0;
                WriteFile(checkFile, data.data(), static_cast<DWORD>(data.size()), &written, nullptr);
                CloseHandle(checkFile);
            }
            RECT defaults{}, checkNow{};
            GetWindowRect(GetDlgItem(options, IDC_SETTINGS_DEFAULTAPPS), &defaults);
            GetWindowRect(GetDlgItem(options, IDC_SETTINGS_CHECK_NOW), &checkNow);
            ok = ok && defaults.left == checkNow.left;
            for (int id : {IDC_SETTINGS_CHECK_NOW, IDC_SETTINGS_DEFAULTAPPS}) {
                HWND link = GetDlgItem(options, id);
                SendMessageW(link, WM_MOUSEMOVE, 0, 0);
                ok = ok && GetPropW(link, L"ChucaoLinkHover") != nullptr;
                SendMessageW(link, WM_SETCURSOR, reinterpret_cast<WPARAM>(link), MAKELPARAM(HTCLIENT, WM_MOUSEMOVE));
                ok = ok && GetCursor() == LoadCursorW(nullptr, IDC_HAND);
                SaveTestImage(benchmarkReport + L".link-" + std::to_wstring(id) + L".bmp", options);
                SendMessageW(link, WM_MOUSELEAVE, 0, 0);
                ok = ok && GetPropW(link, L"ChucaoLinkHover") == nullptr;
            }
            for (int id : {IDC_SETTINGS_THEME_LIGHT, IDC_SETTINGS_THEME_DARK, IDC_SETTINGS_THEME_LIGHT}) {
                SendMessageW(options, WM_COMMAND, MAKEWPARAM(id, BN_CLICKED), reinterpret_cast<LPARAM>(GetDlgItem(options, id)));
                ok = ok && UiDark() == (id == IDC_SETTINGS_THEME_DARK);
                for (int radio : {IDC_SETTINGS_THEME_SYSTEM, IDC_SETTINGS_THEME_LIGHT, IDC_SETTINGS_THEME_DARK})
                    ok = accessibleToggle(radio, ROLE_SYSTEM_RADIOBUTTON) && ok;
                ok = ok && SettingChecked(options, id);
            }
            SaveTestImage(benchmarkReport + L".options-light.bmp", options);
            SendMessageW(options, WM_COMMAND, MAKEWPARAM(IDC_SETTINGS_THEME_DARK, BN_CLICKED), 0);
            SaveTestImage(benchmarkReport + L".options-dark.bmp", options);
            settings = SettingsStore(settingsFile).Read();
            ok = ok && autoUpdate && settings && settings->autoUpdate && settings->dark;
            DestroyWindow(options);
        }
        autoUpdate = savedAutoUpdate;
        BenchmarkResult(ok);
    }

    void CheckOutlinePeek() {
        if (!outlinePeek) { KillTimer(window, 7); return; }
        POINT point{}; GetCursorPos(&point); ScreenToClient(window, &point);
        bool inside = point.x >= 0 && point.x < OutlineWidth() + D(24) && point.y >= ContentTop() && point.y < ContentTop() + ViewHeight();
        UpdateOutlinePeek(inside);
    }

    void CheckThumbnailStress() {
        if (thumbnailStressStage == 2) return;
        if (thumbnailStressStage == 0) {
            if (pages != 64 || !thumbCache.empty() || !pendingThumbs.empty()) { BenchmarkResult(false); return; }
            SetSidePanelMode(SidePanelMode::Thumbnails); SetOutlinePinned(true);
            auto firstRevision = thumbRevision;
            for (int step = 0; step < 200; ++step)
                ScrollThumbnails(((step * 17) % pages) * ThumbCellHeight());
            if (thumbRevision < firstRevision + 100 || pendingThumbs.size() > 12) { BenchmarkResult(false); return; }
            auto stale = std::make_unique<Result>(); stale->kind = Result::Thumbnail;
            stale->document = document; stale->rotation = rotation; stale->revision = firstRevision;
            size_t before = thumbCache.size(); Receive(std::move(stale));
            if (thumbCache.size() != before) { BenchmarkResult(false); return; }
            thumbnailStressStage = 1;
            Render(); return;
        }
        auto first = thumbCache.find(thumbFirstRequested);
        auto documentImage = cache.find(page);
        if (first == thumbCache.end() || documentImage == cache.end() || documentImage->second.version != viewVersion) return;
        for (const auto& entry : thumbCache) {
            if (entry.first < thumbFirstRequested - 2 || entry.first > thumbLastRequested + 2) { BenchmarkResult(false); return; }
        }
        if (thumbCacheBytes > MaxThumbBytes || pendingThumbs.size() > 12) { BenchmarkResult(false); return; }
        SaveTestImage(benchmarkReport + L".thumbs.bmp", thumbnailView);
        SetOutlinePinned(false);
        if (ThumbnailsVisible() || !pendingThumbs.empty() || thumbBatchActive) { BenchmarkResult(false); return; }
        thumbnailStressStage = 2; BenchmarkResult(true);
    }

    void CheckInterface(bool searched = false, bool thumbReady = false) {
        if (interfaceStep == 2) {
            if (outlinePinned || outlinePeek || ViewLeft() != 0 || searchVisible || !outline.entries.empty() || !thumbCache.empty()) { BenchmarkResult(false); return; }
            SaveTestImage(benchmarkReport + L".without-index.bmp", window); BenchmarkResult(true); return;
        }
        if (interfaceStep == 0) {
            if (!outlinePinned || outline.entries.empty() || GetParent(outlineWindow) != window ||
                !(GetWindowLongPtrW(outlineWindow, GWL_STYLE) & WS_CHILD) || searchVisible ||
                (GetWindowLongPtrW(query, GWL_STYLE) & WS_VISIBLE) ||
                !thumbCache.empty() || !pendingThumbs.empty()) { BenchmarkResult(false); return; }
            int pinnedWidth = ViewWidth(); double oldZoom = zoom; ZoomMode oldMode = zoomMode;
            zoom = 3; zoomMode = ZoomMode::Manual; Reflow(); Render(); ScrollHorizontal(layout.MaxHorizontal(ViewWidth()) / 2);
            int anchor = layout.PageAt(scroll);
            double beforeCenter = (ViewWidth() / 2.0 - layout.Left(anchor, ViewWidth(), horizontal)) / layout.Width(anchor);
            SetOutlinePinned(false);
            double afterCenter = (ViewWidth() / 2.0 - layout.Left(anchor, ViewWidth(), horizontal)) / layout.Width(anchor);
            if (std::abs(beforeCenter - afterCenter) > .003) { BenchmarkResult(false); return; }
            int collapsedWidth = ViewWidth(); auto before = revision;
            PeekOutline();
            if (!outlinePeek || outlinePinned || ViewWidth() != collapsedWidth || revision != before || collapsedWidth <= pinnedWidth) { BenchmarkResult(false); return; }
            ActivateOutlineItem(TreeView_GetChild(outlineTree, TreeView_GetRoot(outlineTree)));
            if (outlinePinned || !outlinePeek) { BenchmarkResult(false); return; }
            UpdateOutlinePeek(false); // Simulate leaving the overlay without moving the desktop pointer.
            if (outlinePeek || outlinePinned || ViewWidth() != collapsedWidth || revision != before) { BenchmarkResult(false); return; }
            ++linkEpoch; // Navigation itself is covered by the outline diagnostic; ignore this pending reply.
            SetOutlinePinned(true);
            if (ViewWidth() != pinnedWidth) { BenchmarkResult(false); return; }
            zoom = oldZoom; zoomMode = oldMode; Reflow(); Render();
            int height = ViewHeight(); ShowSearch(false);
            if (!searchVisible || ViewHeight() != height - 44 || !(GetWindowLongPtrW(query, GWL_STYLE) & WS_VISIBLE) ||
                !(GetWindowLongPtrW(GetDlgItem(window, FindOptionsCmd), GWL_STYLE) & WS_VISIBLE)) { BenchmarkResult(false); return; }
            searchOptions.highlightAll = true;
            searchOptions.wholeWords = true;
            interfaceStep = 1; SetWindowTextW(query, L"Chucao"); Search(); return;
        }
        if (interfaceStep == 1 && searched) {
            if (searchBoxes.empty() || searchPage != 0) { BenchmarkResult(false); return; }
            if (!searchCountComplete || searchTotal < 1 || searchOrdinal < 1) return;
            auto hlIt = searchHighlights.find(0);
            if (hlIt == searchHighlights.end() || hlIt->second.empty()) return;
            auto box = searchBoxes.front(); TextPoint hit;
            int x = ViewLeft() + layout.Left(0, ViewWidth(), horizontal) + static_cast<int>((box.left + box.right) * .5 * layout.Width(0));
            int y = ContentTop() + static_cast<int>(layout.Top(0) - scroll + (box.top + box.bottom) * .5 * layout.Height(0));
            if (!PointOnPage(x, y, hit) || hit.page != 0) { BenchmarkResult(false); return; }
            SaveTestImage(benchmarkReport + L".interface.bmp", window);
            int totalBeforeStale = searchTotal, ordinalBeforeStale = searchOrdinal;
            auto staleCount = std::make_unique<Result>(); staleCount->kind = Result::SearchCount;
            staleCount->document = document; staleCount->rotation = rotation;
            staleCount->revision = searchRevision - 1; staleCount->text = activeSearchQuery;
            staleCount->match = 99999; staleCount->ordinal = 99999; staleCount->complete = true;
            Receive(std::move(staleCount));
            if (searchTotal != totalBeforeStale || searchOrdinal != ordinalBeforeStale) { BenchmarkResult(false); return; }
            HideSearch();
            if (searchVisible || Text(query) != L"Chucao" || !searchBoxes.empty() || !searchHighlights.empty()) { BenchmarkResult(false); return; }
            auto stale = std::make_unique<Result>(); stale->kind = Result::Search; stale->document = document;
            stale->text = L"Chucao"; stale->match = 0; stale->boxes = {box}; Receive(std::move(stale));
            if (!searchBoxes.empty()) { BenchmarkResult(false); return; }
            // Fullscreen toggle and restoration.
            Command(FullscreenCmd);
            if (!fullscreen || BarPixels() != 0 || FooterPixels() != 0 || TabBarHeight() != 0 || outlinePinned ||
                (GetWindowLongPtrW(GetDlgItem(window, OutlineRail), GWL_STYLE) & WS_VISIBLE)) { BenchmarkResult(false); return; }
            SaveTestImage(benchmarkReport + L".fullscreen.bmp", window);
            Command(FullscreenCmd);
            if (fullscreen || BarPixels() == 0 || FooterPixels() == 0 || !outlinePinned) { BenchmarkResult(false); return; }
            // On-demand thumbnails: still empty until switching to Thumbnails mode.
            if (!thumbCache.empty() || !pendingThumbs.empty()) { BenchmarkResult(false); return; }
            interfaceStep = 3;
            Command(ThumbnailsCmd);
            if (!ThumbnailsVisible() || !(GetWindowLongPtrW(thumbnailView, GWL_STYLE) & WS_VISIBLE) ||
                (GetWindowLongPtrW(outlineTree, GWL_STYLE) & WS_VISIBLE)) { BenchmarkResult(false); return; }
            return;
        }
        if (interfaceStep == 3 && thumbReady) {
            if (thumbCache.empty() || thumbCacheBytes == 0 || thumbCacheBytes > MaxThumbBytes) { BenchmarkResult(false); return; }
            SaveTestImage(benchmarkReport + L".thumbs.bmp", window);
            Command(NavigationModeCmd);
            if (ThumbnailsVisible() || (GetWindowLongPtrW(thumbnailView, GWL_STYLE) & WS_VISIBLE) ||
                !(GetWindowLongPtrW(outlineTree, GWL_STYLE) & WS_VISIBLE)) { BenchmarkResult(false); return; }
            interfaceStep = 2; Load(path.substr(0, path.find_last_of(L"\\/") + 1) + L"sample.pdf");
        }
    }

    void CheckOutlineFilter() {
        bool ok = outlineLoaded && outline.entries.size() == 5;
        SetWindowTextW(outlineFilter, L"café"); ApplyOutlineFilter();
        ok = ok && TreeView_GetCount(outlineTree) == 1 && Text(outlineLabel).find(L"1 de 5") != std::wstring::npos;
        auto root = TreeView_GetRoot(outlineTree);
        ok = ok && root != nullptr;
        // The clear button appears only while there is a query.
        HWND clear = outlineWindow ? GetDlgItem(outlineWindow, OutlineFilterClear) : nullptr;
        ok = ok && clear && (GetWindowLongPtrW(clear, GWL_STYLE) & WS_VISIBLE);
        NavigateFirstOutlineMatch();
        ok = ok && TreeView_GetSelection(outlineTree) == root;
        SetWindowTextW(outlineFilter, L"sub"); ApplyOutlineFilter();
        ok = ok && TreeView_GetCount(outlineTree) == 2 && Text(outlineLabel).find(L"1 de 5") != std::wstring::npos;
        SaveTestImage(benchmarkReport + L".outline-filter.bmp", outlineWindow);
        SetWindowTextW(outlineFilter, L"zzz"); ApplyOutlineFilter();
        ok = ok && TreeView_GetCount(outlineTree) == 0 && Text(outlineLabel).find(L"0 de 5") != std::wstring::npos;
        ClearOutlineFilterText();
        ok = ok && TreeView_GetCount(outlineTree) == 5 && Text(outlineLabel).find(L"5 secciones") != std::wstring::npos;
        // The clear button is hidden again once the query is empty.
        ok = ok && clear && !(GetWindowLongPtrW(clear, GWL_STYLE) & WS_VISIBLE);
        ++outlineFilterChecks;
        BenchmarkResult(ok);
    }

    void CheckOutline() {
        // The outline is loaded before the first page render so the panel is
        // already pinned when the document appears.
        if (viewReady) { BenchmarkResult(false); return; }
        if (outlineChecks == 2) {
            if (!outline.entries.empty() || TreeView_GetCount(outlineTree) != 0 || Text(outlineLabel) != L"Este documento no tiene índice.") { BenchmarkResult(false); return; }
            ++outlineChecks; BenchmarkResult(true); return;
        }
        if (outline.entries.size() != 5 || outline.entries[0].title != L"Capítulo café" || outline.entries[1].parent != 0 ||
            outline.entries[1].page != 1 || outline.entries[2].page != -1 || outline.entries[3].page != -1 || outline.entries[4].page != -1 ||
            TreeView_GetCount(outlineTree) != 5) { BenchmarkResult(false); return; }
        auto root = TreeView_GetRoot(outlineTree), child = TreeView_GetChild(outlineTree, root);
        TreeView_SelectItem(outlineTree, child);
        SaveTestImage(benchmarkReport + L".outline.bmp", outlineWindow);
        zoom = 3; zoomMode = ZoomMode::Manual; Reflow(); Render();
        outlineStep = 1;
        ActivateOutlineItem(child);
    }

    void CheckOutlineNavigation(const LinkTarget& target) {
        if (!outlineTest) return;
        auto root = TreeView_GetRoot(outlineTree);
        if (outlineStep == 1) {
            // Outline navigation preserves the reader's zoom/mode; only the page
            // and scroll position come from the destination.
            bool positioned = page == 1 && target.page == 1 && zoom == 3;
            if (!destinationsTest && rotation % 2 == 0) positioned = positioned && target.y > 0 && scroll > layout.Top(1);
            if (!positioned) { BenchmarkResult(false); return; }
            // The section being read (the child that was just opened) must be the shaded row.
            if (!destinationsTest && (outlineItems.size() < 2 || CurrentOutlineEntry() != 1 || outlineHighlight != outlineItems[1])) { BenchmarkResult(false); return; }
            testedDestinationZoom = zoom;
            ++outlineChecks;
            auto stale = std::make_unique<Result>(); stale->kind = Result::OutlineFollowed;
            stale->document = document - 1; stale->linkTarget.page = 0; Receive(std::move(stale));
            auto superseded = std::make_unique<Result>(); superseded->kind = Result::OutlineFollowed;
            superseded->document = document; superseded->revision = linkEpoch - 1; superseded->linkTarget.page = 0; Receive(std::move(superseded));
            if (page != 1) { BenchmarkResult(false); return; }
            outlineStep = 2;
            TreeView_SelectItem(outlineTree, root);
            NMTVKEYDOWN enter{}; enter.hdr.hwndFrom = outlineTree; enter.hdr.code = TVN_KEYDOWN; enter.wVKey = VK_RETURN;
            SendMessageW(outlineWindow, WM_NOTIFY, 0, reinterpret_cast<LPARAM>(&enter));
            return;
        }
        if (page != 0) { BenchmarkResult(false); return; }
        BackFromLink();
        if (page != 1 || zoom != testedDestinationZoom || (!destinationsTest && rotation % 2 == 0 && scroll <= layout.Top(1))) { BenchmarkResult(false); return; }
        BackFromLink();
        if (page != 0 || !linkHistory.empty()) { BenchmarkResult(false); return; }
        TreeView_SelectItem(outlineTree, TreeView_GetNextSibling(outlineTree, root)); NavigateOutline();
        if (page != 0) { BenchmarkResult(false); return; }
        outlineStep = 0;
        if (outlineChecks == 1) {
            Load(path); // Clear the old tree and reject late outline results on reopen.
            if (TreeView_GetCount(outlineTree) != 0) { BenchmarkResult(false); return; }
            auto stale = std::make_unique<Result>(); stale->kind = Result::OutlineReady; stale->document = document - 1;
            Receive(std::move(stale)); RequestOutline();
        } else {
            Load(path.substr(0, path.find_last_of(L"\\/") + 1) + L"sample.pdf");
        }
    }

    void BenchmarkResult(bool success) {
        if (benchmarkReport.empty()) return;
        double readyMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
        char data[1024]{};
        Endpoint a, b; SelectionRange(a, b);
        int size = sprintf_s(data, "{\"success\":%s,\"shell_ms\":%.3f,\"opened_ms\":%.3f,\"ready_ms\":%.3f,\"pages\":%d,\"navigation_steps\":%d,\"cache_hits\":%zu,\"cache_bytes\":%zu,\"outline_checks\":%d,\"link_checks\":%d,\"link_step\":%d,\"rotation\":%d,\"password_checks\":%d,\"state_checks\":%d,\"recent_checks\":%d,\"session_checks\":%d,\"tabs_checks\":%d,\"tabs_step\":%d,\"tabs_password_prompts\":%d,\"tabs_closed\":%d,\"text_checks\":%d,\"text_step\":%d,\"selection_first\":%d,\"selection_last\":%d,\"first_page\":%d,\"first_render_ms\":%.3f,\"first_bitmap_ms\":%.3f,\"first_compose_ms\":%.3f}\n", success ? "true" : "false", shellMs, openedMs, readyMs, pages, navigationStep, navigationHits, cacheBytes, outlineChecks, linkChecks, linkStep, rotation, passwordChecks, readingStateChecks, recentChecks, sessionChecks, tabsChecks, tabsStep, tabsPrompts, tabsClosed, textChecks, textStep, a.character, b.character, startupPage, startupRenderMs, startupBitmapMs, startupComposeMs);
        HANDLE output = CreateFileW(benchmarkReport.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (output != INVALID_HANDLE_VALUE) { DWORD written = 0; WriteFile(output, data, size, &written, nullptr); CloseHandle(output); }
        PostMessageW(window, WM_CLOSE, 0, 0);
    }

    void LoadPasswordCase(const wchar_t* name) {
        passwordAttempts = 0; Load(passwordTestRoot + name);
    }

    void TestPasswordPrompt(const std::wstring& prompt) {
        PasswordScript script;
        script.expectIncorrect = passwordAttempts > 0;
        if (passwordStage == 0) script.value = passwordAttempts == 0 ? L"" : passwordAttempts == 1 ? L"wrong" : L"Chucao-test";
        else if (passwordStage == 1) script.value = passwordAttempts == 0 ? L"wrong" : L"Chucao-café-漢字";
        else if (passwordStage == 2) script.action = PasswordScript::Cancel;
        else if (passwordStage == 4) { script.value = L"wrong"; if (passwordAttempts) script.action = PasswordScript::Escape; }
        else if (passwordStage == 6) script.action = PasswordScript::Close;
        else if (passwordStage == 8) script.value = L"reader";
        else { BenchmarkResult(false); return; }
        if (passwordAttempts >= 3) { BenchmarkResult(false); return; }
        std::wstring password;
        bool enabled = IsWindowEnabled(window) != 0;
        bool accepted = PasswordDialog(window, password, prompt, font, &script);
        EraseSecretOnExit<wchar_t> wipe{password};
        ++passwordAttempts;
        if (!script.verified || (IsWindowEnabled(window) != 0) != enabled || accepted != (script.action == PasswordScript::Submit)) { BenchmarkResult(false); return; }
        ++passwordChecks;
        if (accepted) {
            if (password != script.value) { BenchmarkResult(false); return; }
            Load(path, password, true);
        } else {
            status = L"Apertura cancelada."; Redraw();
            if (pages != 0 || !cache.empty() || !password.empty()) { BenchmarkResult(false); return; }
            ++passwordChecks; ++passwordStage; LoadPasswordCase(L"plain.pdf");
        }
    }

    void CheckPasswordImage() {
        if (pages != 2) { BenchmarkResult(false); return; }
        if ((passwordStage == 0 && passwordAttempts != 3) || (passwordStage == 1 && passwordAttempts != 2) ||
            ((passwordStage == 3 || passwordStage == 5 || passwordStage == 7) && passwordAttempts != 0)) { BenchmarkResult(false); return; }
        ++passwordChecks;
        if (passwordStage == 0) { passwordStage = 1; LoadPasswordCase(L"aes256-unicode.pdf"); }
        else if (passwordStage == 1) { passwordStage = 2; LoadPasswordCase(L"aes256-ascii.pdf"); }
        else if (passwordStage == 3) { passwordStage = 4; LoadPasswordCase(L"aes256-ascii.pdf"); }
        else if (passwordStage == 5) { passwordStage = 6; LoadPasswordCase(L"aes256-ascii.pdf"); }
        else if (passwordStage == 7) { passwordStage = 8; LoadPasswordCase(L"restricted.pdf"); }
        else if (passwordStage == 8) {
            if (canCopy || canPrint) { BenchmarkResult(false); return; }
            passwordStage = 9; worker->CopyText(0, 0, 0, 5, document, selectionRevision);
        } else BenchmarkResult(false);
    }

    void CheckLinks(Result::Kind kind, const LinkTarget& target = {}) {
        if (!linksTest) return;
        if (kind == Result::Image && (linkStep == 0 || linkStep == 5)) {
            linkStep = linkStep == 0 ? 1 : 6;
            pendingLinks.insert(0); worker->LoadLinks(0, document);
        } else if (kind == Result::LinksReady && linkStep == 1) {
            if (pageLinks[0].size() != 4 || webOpenAttempts) { BenchmarkResult(false); return; }
            auto box = pageLinks[0][0].box; TextPoint point{0, (box.left + box.right) / 2, (box.top + box.bottom) / 2};
            if (!LinkAt(point)) { BenchmarkResult(false); return; }
            zoom = 3; zoomMode = ZoomMode::Manual; Reflow(); Render();
            ScrollHorizontal(static_cast<int>(layout.Left(0, ViewWidth()) + point.x * layout.Width(0) - ViewWidth() / 2.0));
            ScrollTo(layout.Top(0) + static_cast<std::int64_t>(point.y * layout.Height(0)) - ViewHeight() / 2, false);
            int sx = ViewLeft() + layout.Left(0, ViewWidth(), horizontal) + static_cast<int>(point.x * layout.Width(0));
            int sy = ContentTop() + static_cast<int>(layout.Top(0) - scroll + point.y * layout.Height(0)); TextPoint hit;
            if (!PointOnPage(sx, sy, hit) || !LinkAt(hit)) { BenchmarkResult(false); return; }
            point = hit; linkTestHorizontal = horizontal;
            linkTestScroll = scroll; linkStep = 2; ActivateLink(point);
        } else if (kind == Result::LinkFollowed && linkStep == 2) {
            if (target.page != 1 || page != 1 || linkHistory.size() != 1 || scroll <= layout.Top(1)) { BenchmarkResult(false); return; }
            BackFromLink();
            if (page != 0 || std::abs(scroll - linkTestScroll) > 1 || std::abs(horizontal - linkTestHorizontal) > 1 || zoom != 3 || !linkHistory.empty()) { BenchmarkResult(false); return; }
            ++linkChecks;
            auto stale = std::make_unique<Result>(); stale->kind = Result::LinkFollowed; stale->document = document - 1; stale->linkTarget = target;
            Receive(std::move(stale));
            if (page != 0) { BenchmarkResult(false); return; }
            ++linkChecks;
            auto superseded = std::make_unique<Result>(); superseded->kind = Result::LinkFollowed;
            superseded->document = document; superseded->revision = linkEpoch - 1; superseded->linkTarget = target;
            Receive(std::move(superseded));
            if (page != 0) { BenchmarkResult(false); return; }
            auto web = pageLinks[0][2].box;
            ++linkChecks; linkStep = 4; ActivateLink({0, (web.left + web.right) / 2, (web.top + web.bottom) / 2});
        } else if (kind == Result::LinkFollowed && linkStep == 4) {
            if (!target.hit || target.page >= 0 || target.webUrl != L"https://example.invalid" || webOpenAttempts != 1 || page != 0 || !linkHistory.empty()) { BenchmarkResult(false); return; }
            auto late = std::make_unique<Result>(); late->kind = Result::LinkFollowed; late->document = document - 1; late->linkTarget = target;
            Receive(std::move(late));
            auto old = std::make_unique<Result>(); old->kind = Result::LinkFollowed; old->document = document; old->revision = linkEpoch - 1; old->linkTarget = target;
            Receive(std::move(old));
            if (webOpenAttempts != 1) { BenchmarkResult(false); return; }
            ++linkChecks; linkStep = 5; Load(path);
            if (!pageLinks.empty()) { BenchmarkResult(false); return; }
        } else if (kind == Result::LinksReady && linkStep == 6) {
            if (pageLinks[0].size() != 4 || !linkHistory.empty() || webOpenAttempts != 1) { BenchmarkResult(false); return; }
            ++linkChecks; linkStep = 7; BenchmarkResult(true);
        }
    }

    void CheckText(Result::Kind kind, const std::wstring& value = L"") {
        // The diagnostic consumes copy results internally, never touches the clipboard.
        if (!textTest) return;
        if (textStep == 0 && kind == Result::Image) {
            if (pages < 2) { BenchmarkResult(false); return; }
            textStep = 1; SetWindowTextW(query, L"Chucao"); Search();
        } else if (textStep == -1 && kind == Result::Image) {
            textStep = 1; Search();
        } else if (textStep == 1 && kind == Result::Search) {
            if (searchPage != 0 || searchBoxes.empty() || !searchBoxes.front().Valid()) { BenchmarkResult(false); return; }
            testWordStart[0] = searchMatch;
            SaveTestImage(benchmarkReport + L".search.bmp");
            ++textChecks; textStep = 2; NeedText(0);
        } else if (textStep == 2 && kind == Result::Geometry) {
            const auto& boxes = textPages[0];
            int first = testWordStart[0];
            if (first < 0 || boxes.size() < static_cast<size_t>(first + 6) || !boxes[first].Valid() || !boxes[first + 5].Valid()) { BenchmarkResult(false); return; }
            const auto& a = boxes[first]; const auto& b = boxes[first + 5];
            selectionStart = {0, (a.left + a.right) / 2, (a.top + a.bottom) / 2};
            selectionEnd = {0, (b.left + b.right) / 2, (b.top + b.bottom) / 2};
            TextPoint hit;
            int x = ViewLeft() + layout.Left(0, ViewWidth(), horizontal) + static_cast<int>(selectionStart.x * layout.Width(0));
            int y = ContentTop() + static_cast<int>(layout.Top(0) - scroll + selectionStart.y * layout.Height(0));
            if (!PointOnPage(x, y, hit) || NearestCharacter(boxes, hit.x, hit.y, layout.Height(0) / static_cast<double>(layout.Width(0))) != first) { BenchmarkResult(false); return; }
            selected = true; ++selectionRevision; textStep = 3; CopySelection();
        } else if (textStep == 3 && kind == Result::Copied) {
            if (value != L"Chucao") { BenchmarkResult(false); return; }
            ++textChecks; textStep = 4; ScrollHorizontal(layout.MaxHorizontal(ViewWidth())); Search(true);
        } else if (textStep == 4 && kind == Result::Search) {
            if (searchPage != 1 || searchBoxes.empty()) { BenchmarkResult(false); return; }
            int left = layout.Left(1, ViewWidth(), horizontal) + static_cast<int>(searchBoxes.front().left * layout.Width(1));
            if (left < 0 || left >= ViewWidth()) { BenchmarkResult(false); return; }
            testWordStart[1] = searchMatch;
            ++textChecks; textStep = 5; NeedText(1);
        } else if (textStep == 5 && kind == Result::Geometry) {
            const auto& start = textPages[1]; const auto& end = textPages[0];
            if (testWordStart[1] < 0 || start.size() < static_cast<size_t>(testWordStart[1] + 6) || end.empty()) { BenchmarkResult(false); return; }
            const auto& a = start[testWordStart[1] + 5]; const auto& b = end[testWordStart[0]];
            selectionStart = {1, (a.left + a.right) / 2, (a.top + a.bottom) / 2};
            selectionEnd = {0, (b.left + b.right) / 2, (b.top + b.bottom) / 2};
            selected = true; ++selectionRevision; textStep = 6; CopySelection();
        } else if (textStep == 6 && kind == Result::Copied) {
            if (value.size() <= 12 || value.substr(0, 6) != L"Chucao" || value.substr(value.size() - 6) != L"Chucao" || value.find(L"\r\n") == std::wstring::npos || value.find(L"café") == std::wstring::npos) { BenchmarkResult(false); return; }
            crossPageExpected = value; ++textChecks;
            std::swap(selectionStart, selectionEnd); ++selectionRevision; textStep = 7; CopySelection();
        } else if (textStep == 7 && kind == Result::Copied) {
            if (value != crossPageExpected) { BenchmarkResult(false); return; }
            ++textChecks; textStep = 8;
            SaveTestImage(benchmarkReport + L".bmp");
            if (zoom == 0) {
                ClearSelection(); textPages.clear(); pendingText.clear();
                textStep = -1; zoom = 3; zoomMode = ZoomMode::Manual; Reflow(); Render(); return;
            }
            BenchmarkResult(true);
        }
    }

    void CheckNavigation() {
        if (!navigationTest || !pages || benchmarkReport.empty()) return;
        auto current = cache.find(page);
        if (current == cache.end() || current->second.version != viewVersion) return;
        if (cacheBytes > CacheLimit) { BenchmarkResult(false); return; }
        switch (navigationStep) {
        case 0:
            // A native scrollbar can notify a capture change to this same HWND.
            SetCapture(window);
            SendMessageW(window, WM_CAPTURECHANGED, 0, reinterpret_cast<LPARAM>(window));
            EndSelection();
            if (GetCapture() != window) { BenchmarkResult(false); return; }
            SendMessageW(window, WM_VSCROLL, SB_PAGEDOWN, 0);
            if (scroll <= 0 || GetCapture() != window) { BenchmarkResult(false); return; }
            dragging = true;
            SendMessageW(window, WM_CAPTURECHANGED, 0, reinterpret_cast<LPARAM>(window));
            if (!dragging || GetCapture() != window) { BenchmarkResult(false); return; }
            ReleaseCapture();
            if (dragging) { BenchmarkResult(false); return; }
            SetCapture(window); dragging = true; EndSelection();
            if (GetCapture() == window || dragging) { BenchmarkResult(false); return; }
            SendMessageW(window, WM_VSCROLL, SB_TOP, 0);
            if (scroll != 0) { BenchmarkResult(false); return; }
            navigationStep = 1;
            ScrollTo(layout.Top(std::min(1, pages - 1)) + layout.Height(std::min(1, pages - 1)) / 3);
            break;
        case 1: {
            int anchor = layout.PageAt(scroll);
            double before = (scroll - layout.Top(anchor)) / static_cast<double>(layout.Height(anchor));
            navigationStep = 2; Command(Larger);
            double after = (scroll - layout.Top(anchor)) / static_cast<double>(layout.Height(anchor));
            if (std::abs(before - after) > 0.01 && scroll > 0 && scroll < MaxScroll()) { BenchmarkResult(false); return; }
            break;
        }
        case 2: navigationStep = 3; zoom = 4; zoomMode = ZoomMode::Manual; Reflow(); Render(); break;
        case 3: {
            auto before = revision;
            SendMessageW(window, WM_HSCROLL, SB_RIGHT, 0);
            int right = layout.Left(page, ViewWidth(), horizontal) + layout.Width(page);
            if (horizontal <= 0 || horizontal != layout.MaxHorizontal(ViewWidth()) || right > ViewWidth() - PageGap()) { BenchmarkResult(false); return; }
            SaveTestImage(benchmarkReport + L".horizontal.bmp");
            SendMessageW(window, WM_HSCROLL, SB_LEFT, 0);
            if (horizontal != 0 || revision != before) { BenchmarkResult(false); return; }
            ScrollHorizontal(layout.MaxHorizontal(ViewWidth()) / 2);
            int anchor = layout.PageAt(scroll);
            double center = (ViewWidth() / 2.0 - layout.Left(anchor, ViewWidth(), horizontal)) / layout.Width(anchor);
            Command(Smaller);
            double after = (ViewWidth() / 2.0 - layout.Left(anchor, ViewWidth(), horizontal)) / layout.Width(anchor);
            if (std::abs(center - after) > 0.003) { BenchmarkResult(false); return; }
            navigationStep = 4; Command(Fit);
            if (horizontal != 0 || layout.MaxHorizontal(ViewWidth()) != 0) { BenchmarkResult(false); return; }
            break;
        }
        case 4: navigationStep = 5; ChangePage(pages - 1); break;
        case 5:
            // Reuse the last page at the same scale without another render.
            {
                auto before = revision; ChangePage(pages - 1);
                if (revision != before) { BenchmarkResult(false); return; }
                ++navigationHits; navigationStep = 6;
            }
            break;
        case 6: navigationStep = 7; ChangePage(0); break;
        case 7: {
            // Anchor zoom: the document point under an explicit anchor must stay
            // under the same pixel, with horizontal scrolling active too.
            zoom = 2; zoomMode = ZoomMode::Manual; Reflow();
            ScrollTo(layout.Top(0) + layout.Height(0) / 4);
            ScrollHorizontal(layout.MaxHorizontal(ViewWidth()) / 2);
            int cx = ViewLeft() + ViewWidth() / 2;
            int cy = ContentTop() + ViewHeight() / 2;
            TextPoint before;
            if (!PointOnPage(cx, cy, before)) { BenchmarkResult(false); return; }
            double zoomBefore = zoom;
            Zoom(true, cx, cy);
            TextPoint after;
            if (!PointOnPage(cx, cy, after)) { BenchmarkResult(false); return; }
            bool preserved = after.page == before.page &&
                std::abs(after.x - before.x) <= 0.01 && std::abs(after.y - before.y) <= 0.01;
            if (!preserved || !(zoom > zoomBefore) || zoomMode != ZoomMode::Manual) { BenchmarkResult(false); return; }
            navigationStep = 8; break;
        }
        case 8: {
            // Page-number entry: validate the parser and the jump, without mouse.
            bool ok = ParsePageNumber(L"", pages) == 0 &&
                ParsePageNumber(L"abc", pages) == 0 &&
                ParsePageNumber(L"3x", pages) == 0 &&
                ParsePageNumber(L"0", pages) == 1 &&
                ParsePageNumber(L"1", pages) == 1 &&
                ParsePageNumber(L"2", pages) == 2 &&
                ParsePageNumber(L"999999999999", pages) == pages;
            if (!ok) { BenchmarkResult(false); return; }
            int target = ParsePageNumber(L"2", pages);
            if (target < 1 || target > pages) { BenchmarkResult(false); return; }
            ChangePage(target - 1);
            if (page != 1) { BenchmarkResult(false); return; }
            navigationStep = 9; break;
        }
        case 9:
            navigationStep = 10;
            // Reopen with queued work and verify that old-document results are ignored.
            Load(path); break;
        case 10: navigationStep = 11; BenchmarkResult(true); break;
        }
        if (navigationStep < 11) PostMessageW(window, WM_TIMER, 3, 0);
    }

    void CheckFit() {
        if (!fitTest || !pages) return;
        int margin = 2 * PageGap() + 16;
        int expectedWidth = ViewWidth() - margin, expectedHeight = ViewHeight() - margin;
        int width = layout.Width(page), height = layout.Height(page);
        if (fitStep == 0) {
            auto first = cache.find(page);
            bool fits = zoomMode == ZoomMode::TwoThirds && first != cache.end() &&
                first->second.image->width == width && first->second.image->height == height &&
                width <= expectedWidth + 1 && height <= 1.5 * (ViewHeight() - PageGap()) + 1;
            if (!fits) { BenchmarkResult(false); return; }
            fitStep = 1; Command(FitPageCmd); return;
        }
        if (fitStep == 1) {
            bool fits = zoomMode == ZoomMode::FitPage && width <= expectedWidth + 1 && height <= expectedHeight + 1 &&
                (std::abs(width - expectedWidth) <= 2 || std::abs(height - expectedHeight) <= 2);
            if (!fits) { BenchmarkResult(false); return; }
            fitStep = 2; Command(FitHeightCmd); return;
        }
        if (fitStep == 2) {
            bool fits = zoomMode == ZoomMode::FitHeight && std::abs(height - expectedHeight) <= 2;
            if (!fits) { BenchmarkResult(false); return; }
            fitStep = 3; Command(Fit); return;
        }
        if (fitStep == 3) {
            bool fits = zoomMode == ZoomMode::FitWidth && std::abs(width - expectedWidth) <= 2;
            if (!fits) { BenchmarkResult(false); return; }
            auto& image = *cache.at(page).image;
            fitOriginalWidth = image.pageWidth; fitOriginalHeight = image.pageHeight;
            fitStep = 4; Command(RotateCmd); return;
        }
        if (fitStep >= 4 && fitStep <= 7) {
            auto image = cache.find(page);
            if (image == cache.end() || image->second.version != viewVersion) return;
            int turns = (fitStep - 3) % 4;
            double expectedW = turns % 2 ? fitOriginalHeight : fitOriginalWidth;
            double expectedH = turns % 2 ? fitOriginalWidth : fitOriginalHeight;
            bool ok = rotation == turns && std::abs(image->second.image->pageWidth - expectedW) < .01 &&
                std::abs(image->second.image->pageHeight - expectedH) < .01 &&
                image->second.image->width == width && image->second.image->height == height;
            if (!ok || fitStep == 7) { BenchmarkResult(ok); return; }
            ++fitStep; Command(RotateCmd);
        }
    }

    // A page larger than one bitmap must grow with the zoom, sharpen the visible
    // part and follow horizontal scrolling, then drop the detail when it fits again.
    void CheckLargePage() {
        if (!pages || pendingReadingState) return;
        auto detail = details.find(page);
        auto covered = [&] {
            return detail != details.end() && detail->second.version == viewVersion &&
                detail->second.image->region.Contains(RequiredDetail(VisiblePart(page))) &&
                detail->second.image->fullWidth == layout.Width(page) && detail->second.image->fullHeight == layout.Height(page);
        };
        if (largePageStep == 0) {
            largePageStep = 1; zoom = 4; zoomMode = ZoomMode::Manual; Reflow();
            ScrollTo(layout.Top(0) + layout.Height(0) / 2, false); ScrollHorizontal(layout.MaxHorizontal(ViewWidth()) / 2, true);
        } else if (largePageStep == 1) {
            if (!covered()) return;
            const auto& image = *detail->second.image;
            if (std::abs(layout.Width(0) - 4 * image.pageWidth) > 1 || std::abs(layout.Height(0) - 4 * image.pageHeight) > 1) { BenchmarkResult(false); return; }
            SaveTestImage(benchmarkReport + L".detail.bmp");
            largePageStep = 2; ScrollHorizontal(layout.MaxHorizontal(ViewWidth()), true);
        } else if (largePageStep == 2) {
            if (!covered()) return;
            if (detail->second.image->region.left + detail->second.image->region.width != layout.Width(0)) { BenchmarkResult(false); return; }
            largePageStep = 3; zoom = .5; Reflow(); Render();
        } else if (largePageStep == 3) {
            auto image = cache.find(page);
            if (image == cache.end() || image->second.version != viewVersion) return;
            BenchmarkResult(details.empty() && image->second.image->width == layout.Width(page) && image->second.image->height == layout.Height(page));
        }
    }

    void CheckRecents() {
        if (!recentTest || !pages || pendingReadingState || !cache.count(layout.PageAt(scroll))) return;
        RefreshHomeRecents();
        bool ok = homeList && SendMessageW(homeList, LB_GETCOUNT, 0, 0) == static_cast<LRESULT>(recentEntries.size());
        if (recentStep == 0) {
            ok = ok && recentEntries.size() == 3 && SameTab(recentEntries.front().path, path);
            for (const auto& entry : recentEntries) if (!SameTab(entry.path, path)) {
                if (entry.path.find(L"ausente.pdf") != std::wstring::npos) recentMissing = entry.path;
                else recentOther = entry.path;
            }
            ok = ok && !recentOther.empty() && !recentMissing.empty();
        } else ok = ok && SameTab(path, recentOther);
        if (!ok) { BenchmarkResult(false); return; }
        ++recentChecks;
        if (recentStep == 0) { recentStep = 1; OpenRecentForTest(recentOther); }
        else if (recentStep == 1) { recentStep = 2; OpenRecentForTest(recentMissing); }
        else {
            if (!ClearReadingHistory(false) || !ReadingStateStore(readingStateFile).Read().empty() || SaveReadingState()) { BenchmarkResult(false); return; }
            ++recentChecks; recentStep = 4;
            BenchmarkResult(recentEntries.empty() && SendMessageW(homeList, LB_GETCOUNT, 0, 0) == 0);
        }
    }

    void OpenRecentForTest(const std::wstring& target) {
        for (size_t i = 0; i < recentEntries.size(); ++i) if (recentEntries[i].path == target) { Command(RecentBase + static_cast<int>(i)); return; }
        BenchmarkResult(false);
    }

    void CheckReadingState() {
        if (!readingStateTest || !pages || pendingReadingState) return;
        if (readingStateTest == 1 && readingStateStep == 0) {
            readingStateStep = 1;
            ReadingState desired{path, pages, pages - 1, 3, .35, .65, 0, 0, 1};
            ApplyReadingState(desired); Render(); PostMessageW(window, WM_TIMER, 6, 0); return;
        }
        auto image = cache.find(layout.PageAt(scroll));
        if (image == cache.end() || image->second.version != viewVersion) return;
        auto current = CurrentReadingState();
        if (current.rotation != 1 || current.page != pages - 1 || current.zoom != 3 || std::abs(current.vertical - .35) > .005 || std::abs(current.horizontal - .65) > .005) { BenchmarkResult(false); return; }
        ++readingStateChecks;
        if (readingStateTest == 1) {
            if (!SaveReadingState() || !ReadingStateStore(readingStateFile).Find(path, pages)) { BenchmarkResult(false); return; }
        } else if (!readingStateFound) { BenchmarkResult(false); return; }
        ++readingStateChecks; readingStateStep = 2; BenchmarkResult(true);
    }

    void SetTabsTestView(ReadingState& expected, double scale) {
        expected = {path, pages, pages - 1, scale, .3, .65, 0, 0, scale == 3 ? 1 : 3};
        pendingReadingState = expected; ApplyReadingState(expected); Render();
    }

    void RunWindowTest() {
        bool ok = true;
        AppSettings saved{};
        saved.hasWindow = true; saved.windowRect = {120, 90, 1020, 710}; saved.maximized = false;
        ok = ok && SettingsStore(settingsFile).Write(saved);
        bool maximized = PrepareWindowPlacement();
        RECT rc{}; GetWindowRect(window, &rc);
        ok = ok && !maximized && std::abs(rc.left - 120) <= 2 && std::abs(rc.top - 90) <= 2 &&
            std::abs((rc.right - rc.left) - 900) <= 4 && std::abs((rc.bottom - rc.top) - 620) <= 4;
        SetWindowPos(window, nullptr, 150, 120, 1000, 750, SWP_NOZORDER | SWP_NOACTIVATE);
        SaveWindowPlacement();
        auto read = SettingsStore(settingsFile).Read();
        ok = ok && read && read->hasWindow && std::abs(read->windowRect.left - 150) <= 2 &&
            std::abs(read->windowRect.top - 120) <= 2 && !read->maximized;
        // A placement on a monitor that no longer exists must be ignored.
        AppSettings offscreen{}; offscreen.hasWindow = true; offscreen.windowRect = {-30000, -30000, -29000, -29000};
        ok = ok && SettingsStore(settingsFile).Write(offscreen);
        RECT before{}; GetWindowRect(window, &before);
        PrepareWindowPlacement();
        RECT after{}; GetWindowRect(window, &after);
        ok = ok && before.left == after.left && before.top == after.top;
        // The maximized flag survives a round trip.
        AppSettings maximizedSettings{}; maximizedSettings.hasWindow = true;
        maximizedSettings.windowRect = {200, 150, 1100, 850}; maximizedSettings.maximized = true;
        ok = ok && SettingsStore(settingsFile).Write(maximizedSettings);
        ok = ok && PrepareWindowPlacement();
        BenchmarkResult(ok);
    }

    void RunTabsTest() {
        tabsTestMissing = tabsTestA.substr(0, tabsTestA.find_last_of(L"\\/") + 1) + L"unavailable.pdf";
        tabsStep = 0; OpenDocument(tabsTestA);
    }

    void CheckTabsImage() {
        if (!tabsTest || tabsTestFailed || !pages || !viewReady || pendingReadingState) return;
        auto bitmap = cache.find(layout.PageAt(scroll));
        if (bitmap == cache.end() || bitmap->second.version != viewVersion) return;
        switch (tabsStep) {
        case 0:
            if (!TabsCheck(tabs.size() == 1 && activeTab == 0 && SameTab(path, tabsTestA) && pages == 2)) return;
            tabsStep = 1; SetTabsTestView(tabsExpectedA, 3); break;
        case 1:
            if (!TabsCheck(TabViewMatches(tabsExpectedA))) return;
            tabsStep = 2; OpenDocument(tabsTestB); break;
        case 2:
            if (!TabsCheck(tabs.size() == 2 && activeTab == 1 && SameTab(path, tabsTestB) && pages == 4)) return;
            // Keep horizontal panning reachable even before the other page sizes are learned.
            tabsStep = 3; SetTabsTestView(tabsExpectedB, 4); break;
        case 3:
            if (!TabsCheck(TabViewMatches(tabsExpectedB))) return;
            tabsStep = 4; ActivateTab(0); break;
        case 4: {
            if (!TabsCheck(TabViewMatches(tabsExpectedA) && tabs.size() == 2 && activeTab == 0)) return;
            int originalPages = pages; auto generation = document;
            for (auto kind : {Result::Opened, Result::Image, Result::Failure, Result::Password, Result::Closed}) {
                auto stale = std::make_unique<Result>(); stale->kind = kind; stale->document = document - 1; stale->pages = 9999;
                Receive(std::move(stale));
            }
            if (!TabsCheck(pages == originalPages && document == generation && tabsPrompts == 0 && tabsClosed == 0)) return;
            OpenDocument(tabsTestA);
            if (!TabsCheck(tabs.size() == 2 && document == generation)) return;
            tabsStep = 5; ActivateTab(1); break;
        }
        case 5: {
            if (!TabsCheck(TabViewMatches(tabsExpectedB))) return;
            auto generation = document; CloseTab(0);
            if (!TabsCheck(tabs.size() == 1 && activeTab == 0 && document == generation && SameTab(path, tabsTestB))) return;
            tabsStep = 6; CloseTab(0); break;
        }
        case 7:
            if (!TabsCheck(tabs.size() == 1 && activeTab == 0 && page == 0 && zoom == 0 && SameTab(path, tabsTestA))) return;
            tabsStep = 8; OpenDocument(tabsTestMissing); break;
        case 10:
            if (!TabsCheck(tabs.size() == 1 && pages == 2 && SameTab(path, tabsTestA))) return;
            tabsStep = 11; OpenDocument(tabsTestProtected); break;
        case 13: {
            if (!TabsCheck(tabs.size() == 2 && activeTab == 1 && pages == 2 && SameTab(path, tabsTestProtected))) return;
            auto generation = document; OpenDocument(tabsTestProtected);
            if (!TabsCheck(document == generation && tabsPrompts == 2)) return;
            SaveTestImage(benchmarkReport + L".tabs.bmp", window);
            tabsStep = 14; ActivateTab(0); break;
        }
        case 14:
            if (!TabsCheck(SameTab(path, tabsTestA) && pages == 2)) return;
            tabsStep = 16; ActivateTab(1); break;
        case 17: {
            if (!TabsCheck(SameTab(path, tabsTestProtected) && pages == 2 && tabsPrompts == 3)) return;
            auto generation = document; CloseTab(0);
            if (!TabsCheck(tabs.size() == 1 && activeTab == 0 && generation == document)) return;
            tabsStep = 15; CloseTab(0); break;
        }
        }
    }

    void CheckTabsFailure() {
        if (!TabsCheck((tabsStep == 8 || tabsStep == 9) && !openingDocument && !pages && tabs.size() == 2 && SameTab(path, tabsTestMissing))) return;
        auto shown = [&](int id) { return (GetWindowLongPtrW(GetDlgItem(window, id), GWL_STYLE) & WS_VISIBLE) != 0; };
        // The reason takes the place of the recent files, with a way out.
        if (!TabsCheck(ShowsOpenFailure() && shown(RetryOpen) && shown(CloseFailed) && !shown(HomeList) &&
            status.find(openFailure) != std::wstring::npos)) return;
        if (tabsStep == 8) {
            SaveTestImage(benchmarkReport + L".failure.bmp", window);
            auto generation = document; tabsStep = 9; OpenDocument(tabsTestMissing);
            if (document <= generation || tabs.size() != 2) BenchmarkResult(false);
        } else if (!tabsRetried) {
            auto generation = document; tabsRetried = true; Command(RetryOpen);
            if (document <= generation || !openingDocument || ShowsOpenFailure() || shown(RetryOpen)) BenchmarkResult(false);
        } else { tabsStep = 10; Command(CloseFailed); TabsCheck(!shown(RetryOpen) && !shown(CloseFailed)); }
    }

    void CheckTabsPassword(const std::wstring& prompt) {
        if (!TabsCheck((tabsStep == 11 || tabsStep == 12 || tabsStep == 16) && SameTab(path, tabsTestProtected))) return;
        ++tabsPrompts;
        PasswordScript script;
        if (tabsStep == 11) script.action = PasswordScript::Cancel;
        else script.value = L"Chucao-test";
        std::wstring password; EraseSecretOnExit<wchar_t> wipe{password};
        bool accepted = PasswordDialog(window, password, prompt, font, &script);
        if (!TabsCheck(script.verified && accepted == (tabsStep != 11))) return;
        if (!accepted) {
            CancelPasswordOpen();
            if (!TabsCheck(!openingDocument && !pages && tabs.size() == 2 && ShowsOpenFailure())) return;
            tabsStep = 12; OpenDocument(tabsTestProtected);
        } else {
            tabsStep = tabsStep == 12 ? 13 : 17; Load(path, password, true);
        }
    }

    void CheckTabsClosed() {
        if (!TabsCheck((tabsStep == 6 || tabsStep == 15) && tabs.empty() && activeTab == -1 && path.empty() && !pages && cacheBytes == 0)) return;
        ++tabsClosed;
        if (tabsStep == 6) { tabsStep = 7; OpenDocument(tabsTestA); }
        else { tabsStep = 18; BenchmarkResult(tabsClosed == 2 && tabsPrompts == 3); }
    }

    void SaveTestImage(const std::wstring& filename, HWND control = nullptr) {
        RECT rc{}; GetClientRect(control ? control : window, &rc);
        BITMAPINFO info{}; info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = rc.right; info.bmiHeader.biHeight = -rc.bottom;
        info.bmiHeader.biPlanes = 1; info.bmiHeader.biBitCount = 32; info.bmiHeader.biCompression = BI_RGB;
        void* bits = nullptr; HDC dc = CreateCompatibleDC(nullptr);
        HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (!dc || !bitmap) { if (dc) DeleteDC(dc); if (bitmap) DeleteObject(bitmap); return; }
        auto old = SelectObject(dc, bitmap);
        // Owner-drawn buttons ignore WM_PRINT; render them explicitly so the
        // preview images show the same chrome as the visible window.
        auto drawButtons = [&](HDC target) {
            for (HWND child = GetWindow(window, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT)) {
                LONG style = static_cast<LONG>(GetWindowLongPtrW(child, GWL_STYLE));
                if ((style & WS_VISIBLE) == 0 || (style & BS_TYPEMASK) != BS_OWNERDRAW) continue;
                RECT bounds{}; GetWindowRect(child, &bounds); MapWindowPoints(nullptr, window, reinterpret_cast<POINT*>(&bounds), 2);
                DRAWITEMSTRUCT item{}; item.CtlID = GetDlgCtrlID(child); item.hwndItem = child;
                item.rcItem = bounds; item.hDC = target;
                PaintButton(item);
            }
        };
        if (control) {
            if (control == window) Draw(dc, rc, rc);
            else { SetDCBrushColor(dc, UiTheme().bar); FillRect(dc, &rc, reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH))); }
            PaintUiChildren(dc, control);
            if (control == window) drawButtons(dc);
        }
        else { Draw(dc, rc, rc); PaintUiChildren(dc, window); drawButtons(dc); }
        GdiFlush();
        BITMAPFILEHEADER header{}; header.bfType = 0x4d42;
        header.bfOffBits = sizeof(header) + sizeof(BITMAPINFOHEADER);
        DWORD bytes = rc.right * rc.bottom * 4; header.bfSize = header.bfOffBits + bytes;
        HANDLE output = CreateFileW(filename.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (output != INVALID_HANDLE_VALUE) {
            DWORD written = 0; WriteFile(output, &header, sizeof(header), &written, nullptr);
            WriteFile(output, &info.bmiHeader, sizeof(info.bmiHeader), &written, nullptr);
            WriteFile(output, bits, bytes, &written, nullptr); CloseHandle(output);
        }
        SelectObject(dc, old); DeleteObject(bitmap); DeleteDC(dc);
    }
