#pragma once
// The Reader class: window state, tabs, rendering, input and chrome.
// Internal fragment of main.cpp: include it only from there, after the Windows/PDFium headers.
namespace {
LRESULT CALLBACK OutlineProc(HWND, UINT, WPARAM, LPARAM);
LRESULT CALLBACK ThumbnailProc(HWND, UINT, WPARAM, LPARAM);
LRESULT CALLBACK OutlineTreeProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
LRESULT CALLBACK IconButtonProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
LRESULT CALLBACK HomeListProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
LRESULT CALLBACK FlatButtonProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
INT_PTR CALLBACK SettingsProc(HWND, UINT, WPARAM, LPARAM);

class Reader {
public:
    HWND window = nullptr, query = nullptr, outlineWindow = nullptr, outlineTree = nullptr, outlineLabel = nullptr, thumbnailView = nullptr;
    HWND tooltip = nullptr, findLabel = nullptr, findFeedback = nullptr, pageEdit = nullptr;
    enum class SidePanelMode { Outline, Thumbnails };
    SidePanelMode sidePanelMode = SidePanelMode::Outline;
    struct ThumbEntry { std::unique_ptr<Result> image; unsigned long long used = 0; };
    std::map<int, ThumbEntry> thumbCache;
    std::set<int> pendingThumbs;
    size_t thumbCacheBytes = 0;
    unsigned long long thumbClock = 0, thumbRevision = 0;
    bool thumbBatchActive = false;
    int thumbFirstRequested = -1, thumbLastRequested = -1;
    static constexpr size_t MaxThumbBytes = 12 * 1024 * 1024;
    static constexpr size_t MaxThumbCount = 48;
    int thumbScroll = 0, thumbHover = -1, thumbFocus = -1;
    bool searchVisible = false, outlinePinned = false, outlinePeek = false, outlineAutoShow = true, arranging = false;
    bool interfaceTest = false;
    bool thumbnailStressTest = false;
    int thumbnailStressStage = 0;
    int interfaceStep = 0;
    bool pageEditActive = false;
    int previousContentWidth = 0;
    int dpi = 96;
    int D(int value) const { return MulDiv(value, dpi, 96); }
    bool fullscreen = false, fullscreenOutline = false;
    LONG_PTR windowedStyle = 0;
    WINDOWPLACEMENT windowedPlacement{sizeof(WINDOWPLACEMENT)};
    int FooterPixels() const { return fullscreen ? 0 : D(26); }
    int BarPixels() const { return fullscreen ? 0 : D(52); }
    int PageGap() const { return D(DocumentLayout::Gap); }
    int TabBarHeight() const { return fullscreen || tabs.empty() ? 0 : D(34); }
    int ContentTop() const { return BarPixels() + TabBarHeight(); }
    std::wstring TabKey(const std::wstring& file) const { return ReadingStateStore::NormalizePath(file); }
    bool SameTab(const std::wstring& a, const std::wstring& b) const {
        auto na = TabKey(a), nb = TabKey(b);
        return !na.empty() && na == nb;
    }
    std::wstring TabTitle(const std::wstring& file) const {
        auto slash = file.find_last_of(L"\\/");
        return slash == std::wstring::npos ? file : file.substr(slash + 1);
    }
    DocumentOutline outline;
    bool outlineLoaded = false, outlinePending = false, outlineTest = false;
    std::map<int, PageCoordinates> pageCoordinates;
    std::vector<HTREEITEM> outlineItems;   // tree item of each outline entry
    HTREEITEM outlineHighlight = nullptr;  // row shaded for the section being read
    int outlineChecks = 0, outlineStep = 0;
    HWND outlineFilter = nullptr;
    HWND outlineFilterClear = nullptr;
    bool outlineClickHandled = false;
    int outlineActivations = 0;
    std::wstring outlineFilterQuery;
    bool outlineFilterTest = false;
    int outlineFilterChecks = 0;
    bool destinationsTest = false;
    double testedDestinationZoom = 3;
    bool linksTest = false;
    int linkChecks = 0, linkStep = 0;
    int webOpenAttempts = 0;
    std::int64_t linkTestScroll = 0;
    int linkTestHorizontal = 0;
    bool passwordTest = false, canCopy = false, canPrint = false;
    int passwordStage = 0, passwordAttempts = 0, passwordChecks = 0;
    std::wstring passwordTestRoot;
    HFONT font = nullptr;
    HFONT strongFont = nullptr;
    HFONT welcomeFont = nullptr;
    HBITMAP welcomeImage = nullptr;
    Gdiplus::Bitmap* welcomeLogo = nullptr;
    HDC backDC = nullptr;
    HBITMAP backBitmap = nullptr;
    int backWidth = 0, backHeight = 0;

    bool readingStateEnabled = true, readingStateWrites = true, stateConfigured = false, viewReady = false;
    std::wstring readingStateFile;
    bool settingsEnabled = true, settingsConfigured = false, forceDarkTheme = false;
    bool forceHighContrast = false, darkTheme = false, applyingPalette = false, paletteReady = false;
    bool followSystemTheme = false, autoShowOutline = true, checkUpdates = false, autoUpdate = false;
    long long updatesLastCheck = 0;
    std::wstring settingsFile;
    bool updatesTest = false;
    std::wstring updatesTestFile;
    std::optional<ReadingState> pendingReadingState;
    int readingStateTest = 0, readingStateStep = 0, readingStateChecks = 0;
    bool readingStateFound = false;
    int stateAuthenticationAttempts = 0;
    bool savedOnClose = false;
    bool suppressCurrentState = false;
    std::vector<ReadingState> recentEntries;
    HWND homeList = nullptr;
    HWND statusBar = nullptr;
    std::wstring announcedStatus;
    // Why the current document is not open; shown in place of the home screen.
    std::wstring openFailureTitle, openFailure;
    // Short-lived message over the document, for problems the user must not miss.
    std::wstring notice;
    bool noticeWarning = false;
    bool restoreLastSession = false, sessionWrites = true;
    int sessionTest = 0, sessionStep = 0, sessionChecks = 0;
    std::wstring sessionTestA, sessionTestB;
    bool recentTest = false;
    bool themeTest = false;
    bool startupTest = false;
    bool dpiTest = false;
    bool keysTest = false;
    bool hcTest = false;
    bool rapidTest = false;
    int rapidPages = 0;
    bool fitTest = false;
    bool largePageTest = false;
    int largePageStep = 0;
    double fitOriginalWidth = 0, fitOriginalHeight = 0;
    int fitStep = 0;
    bool tabsTest = false;
    bool windowTest = false;
    bool tabsTestFailed = false, tabsRetried = false;
    std::wstring tabsTestA, tabsTestB, tabsTestProtected, tabsTestMissing;
    int tabsStep = 0, tabsChecks = 0, tabsPrompts = 0, tabsClosed = 0;
    ReadingState tabsExpectedA, tabsExpectedB;
    bool openingDocument = false;
    bool loadingFailed = false, loadingTimer = false;
    int spinAngle = 0;
    int startupStage = 0, startupPage = -1;
    double startupRenderMs = 0, startupBitmapMs = 0, startupComposeMs = 0;
    int recentStep = 0, recentChecks = 0;
    std::wstring recentOther, recentMissing;
    std::unique_ptr<PdfWorker> worker;
    struct CachedPage { std::unique_ptr<Result> image; unsigned long long version = 0, used = 0; };
    std::map<int, CachedPage> cache;
    DocumentLayout layout;
    std::vector<int> planned;
    unsigned long long viewVersion = 0, plannedVersion = 0, useClock = 0;
    int renderWidth = 0, renderHeight = 0;
    double renderZoom = -1;
    ZoomMode renderMode = ZoomMode::FitWidth;
    size_t cacheBytes = 0;
    // Visible part of pages too large for one bitmap, at full resolution. The page
    // in `cache` stays underneath as a preview while a detail is on its way.
    struct DetailView { std::unique_ptr<Result> image; unsigned long long version = 0; };
    std::map<int, DetailView> details;
    std::map<int, PixelRect> pendingDetails; // asked for in the current batch
    std::set<int> failedPages;
    static constexpr size_t CacheLimit = 96u * 1024u * 1024u;
    unsigned long long document = 0, revision = 0;
    int page = 0, pages = 0;
    std::int64_t scroll = 0;
    int horizontal = 0;
    double zoom = 0;
    ZoomMode zoomMode = ZoomMode::FitWidth;
    bool searching = false, printing = false;
    std::wstring printingName;
    int rotation = 0, testRotation = 0;
    struct TextPoint { int page = 0; double x = 0, y = 0; };
    struct Endpoint { int page = 0, character = -1; };
    std::map<int, std::vector<TextBox>> textPages;
    std::set<int> pendingText;
    std::map<int, std::vector<PageLink>> pageLinks;
    std::set<int> pendingLinks;
    struct ReadingPosition { int page; double fraction, horizontal; double zoom; ZoomMode mode; };
    std::vector<ReadingPosition> linkHistory;
    unsigned long long linkEpoch = 0;
    TextPoint selectionStart, selectionEnd;
    POINT dragStart{};
    bool dragging = false, selected = false, copyWhenReady = false;
    unsigned long long selectionRevision = 0;
    // Word (double click) or line/paragraph (triple click) selections keep an
    // explicit character range instead of deriving it from the two click points.
    bool selectionExplicit = false;
    Endpoint selectionExplicitFirst{}, selectionExplicitLast{};
    std::map<int, std::vector<unsigned int>> textPageChars;
    int documentClickCount = 0;
    DWORD lastDocumentClickTime = 0;
    int lastDocumentClickX = 0, lastDocumentClickY = 0;
    struct PendingMultiClick { bool active = false; int page = 0; double x = 0, y = 0; int level = 1; } pendingMultiClick;
    int searchPage = -1;
    int searchMatch = -1;
    SearchOptions searchOptions;
    unsigned long long searchRevision = 0;
    std::wstring activeSearchQuery;
    int searchTotal = -1, searchOrdinal = 0;
    bool searchCountComplete = false;
    std::map<int, std::vector<TextBox>> searchHighlights;
    std::set<int> pendingSearchHighlights;
    int testWordStart[2]{0, 0};
    std::vector<TextBox> searchBoxes;
    std::wstring path, status = L"Abrí un PDF para empezar · Ctrl+O";
    struct DocumentTab { std::wstring path; std::optional<ReadingState> reading; };
    std::vector<DocumentTab> tabs;
    int activeTab = -1, hoverTab = -1;
    bool hoverTabClose = false, homeActive = false, hoverHomeTab = false, hoverOverflowTab = false;
    struct TabLayout { RECT bounds{}, close{}; };
    std::vector<TabLayout> tabLayout;
    std::vector<int> visibleTabIndices;
    RECT homeTabBounds{}, overflowTabBounds{};
    std::wstring benchmarkReport;
    bool navigationTest = false;
    bool textTest = false;
    int textStep = 0, textChecks = 0;
    std::wstring crossPageExpected;
    int navigationStep = 0;
    size_t navigationHits = 0;
    std::chrono::steady_clock::time_point started;
    double shellMs = 0, openedMs = 0;
    int OutlineWidth() const { RECT rc{}; GetClientRect(window, &rc); return std::min(D(280), std::max(D(240), static_cast<int>(rc.right / 4))); }
    int ViewLeft() const { return outlinePinned ? OutlineWidth() : !fullscreen && outlineLoaded && !outline.entries.empty() ? D(18) : 0; }
    HWND IconButton(HWND parent, int id, const wchar_t* title) {
        HWND button = CreateWindowW(L"BUTTON", title, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW | BS_FLAT,
            0, 0, D(36), D(36), parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), nullptr, nullptr);
        // The native button theme would leave a light frame around the custom
        // painting in the dark theme. The button draws its own background.
        SetWindowTheme(button, L"", L"");
        SetWindowSubclass(button, IconButtonProc, 1, 0);
        TOOLINFOW tip{sizeof(tip)}; tip.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
        tip.hwnd = parent; tip.uId = reinterpret_cast<UINT_PTR>(button); tip.lpszText = const_cast<wchar_t*>(title);
        SendMessageW(tooltip, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&tip));
        return button;
    }
    void PaintButton(const DRAWITEMSTRUCT& item) {
        if (item.CtlID == NavigationModeCmd || item.CtlID == ThumbnailsCmd) {
            HDC dc = item.hDC; RECT bounds = item.rcItem;
            int saved = SaveDC(dc);
            SetDCBrushColor(dc, UiTheme().bar);
            FillRect(dc, &bounds, reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
            bool activeTabMode = (item.CtlID == NavigationModeCmd && sidePanelMode == SidePanelMode::Outline) ||
                (item.CtlID == ThumbnailsCmd && sidePanelMode == SidePanelMode::Thumbnails);
            bool hovered = GetPropW(item.hwndItem, L"ChucaoHover") != nullptr;
            if (hovered && !activeTabMode) {
                RECT pill{bounds.left + D(2), bounds.top + D(2), bounds.right - D(2), bounds.bottom - D(2)};
                UiRoundRect(dc, pill, UiTheme().hover, UiTheme().hover, D(6));
            }
            SelectObject(dc, activeTabMode ? strongFont : font);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, activeTabMode ? UiTheme().ink : (hovered ? UiTheme().ink : UiTheme().muted));
            const wchar_t* label = item.CtlID == NavigationModeCmd ? L"Índice" : L"Miniaturas";
            DrawTextW(dc, label, -1, &bounds, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            if (activeTabMode) {
                RECT underline{bounds.left + D(6), bounds.bottom - D(3), bounds.right - D(6), bounds.bottom - D(1)};
                SetDCBrushColor(dc, UiTheme().accent);
                FillRect(dc, &underline, reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
            }
            if ((item.itemState & (ODS_FOCUS | ODS_NOFOCUSRECT)) == ODS_FOCUS) DrawFocusRect(dc, &bounds);
            RestoreDC(dc, saved); return;
        }
        if (item.CtlID == RetryOpen || item.CtlID == CloseFailed) {
            HDC dc = item.hDC; RECT bounds = item.rcItem;
            int saved = SaveDC(dc);
            SetDCBrushColor(dc, UiTheme().canvas);
            FillRect(dc, &bounds, reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
            bool hovered = GetPropW(item.hwndItem, L"ChucaoHover") != nullptr;
            bool focused = (item.itemState & (ODS_FOCUS | ODS_NOFOCUSRECT)) == ODS_FOCUS;
            InflateRect(&bounds, -1, -1); // Keeps the whole outline inside the control.
            UiRoundRect(dc, bounds, hovered ? UiTheme().hover : UiTheme().bar, focused || hovered || item.CtlID == RetryOpen ? UiTheme().accent : UiTheme().line, D(10));
            SelectObject(dc, item.CtlID == RetryOpen ? strongFont : font);
            SetBkMode(dc, TRANSPARENT); SetTextColor(dc, UiTheme().ink);
            DrawTextW(dc, item.CtlID == RetryOpen ? L"Reintentar" : L"Cerrar pestaña", -1, &bounds, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            if (focused) { InflateRect(&bounds, -D(4), -D(4)); DrawFocusRect(dc, &bounds); }
            RestoreDC(dc, saved); return;
        }
        if (item.CtlID == ForgetHistory) {
            HDC dc = item.hDC; RECT bounds = item.rcItem;
            int saved = SaveDC(dc);
            SetDCBrushColor(dc, UiTheme().bar);
            FillRect(dc, &bounds, reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
            SelectObject(dc, font); SetBkMode(dc, TRANSPARENT);
            bool hovered = GetPropW(item.hwndItem, L"ChucaoHover") != nullptr;
            SetTextColor(dc, hovered ? UiTheme().ink : UiTheme().muted);
            DrawTextW(dc, L"Borrar historial", -1, &bounds, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            if (hovered) {
                SIZE text{}; GetTextExtentPoint32W(dc, L"Borrar historial", lstrlenW(L"Borrar historial"), &text);
                int y = bounds.top + (bounds.bottom - bounds.top + text.cy) / 2;
                RECT underline{bounds.right - text.cx, y, bounds.right, y + 1};
                SetDCBrushColor(dc, UiTheme().ink);
                FillRect(dc, &underline, reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
            }
            if ((item.itemState & (ODS_FOCUS | ODS_NOFOCUSRECT)) == ODS_FOCUS) DrawFocusRect(dc, &bounds);
            RestoreDC(dc, saved); return;
        }
        if (item.CtlID == HomeList) {
            auto paintItem = [&](HDC dc, RECT bounds) {
                SetDCBrushColor(dc, UiTheme().bar); FillRect(dc, &bounds, reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
                if (item.itemID >= recentEntries.size()) return;
                RECT row = bounds; InflateRect(&row, -D(2), -D(2));
                if (item.itemState & ODS_SELECTED) UiRoundRect(dc, row, UiTheme().hover, UiTheme().hover, D(10));
                const auto& file = recentEntries[item.itemID].path;
                auto slash = file.find_last_of(L"\\/");
                auto name = file.substr(slash == std::wstring::npos ? 0 : slash + 1);
                auto folder = slash == std::wstring::npos ? L"" : file.substr(0, slash);
                int saved = SaveDC(dc); SetBkMode(dc, TRANSPARENT);
                RECT title{row.left + D(16), row.top + D(6), row.right - D(16), row.top + D(27)};
                SelectObject(dc, strongFont); SetTextColor(dc, UiTheme().ink);
                DrawTextW(dc, name.c_str(), -1, &title, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
                RECT pathBox{title.left, row.top + D(27), title.right, row.bottom - D(4)};
                SelectObject(dc, font); SetTextColor(dc, UiTheme().muted);
                DrawTextW(dc, folder.c_str(), -1, &pathBox, DT_SINGLELINE | DT_VCENTER | DT_PATH_ELLIPSIS | DT_NOPREFIX);
                if ((item.itemState & (ODS_FOCUS | ODS_NOFOCUSRECT)) == ODS_FOCUS) DrawFocusRect(dc, &row);
                RestoreDC(dc, saved);
            };
            // Owner-drawn list rows are composed in a memory DC and presented in
            // one blit, so the list background never flashes between rows.
            int width = std::max(1L, item.rcItem.right - item.rcItem.left);
            int height = std::max(1L, item.rcItem.bottom - item.rcItem.top);
            HDC memory = CreateCompatibleDC(item.hDC);
            HBITMAP bitmap = memory ? CreateCompatibleBitmap(item.hDC, width, height) : nullptr;
            if (memory && bitmap) {
                HGDIOBJ old = SelectObject(memory, bitmap);
                paintItem(memory, {0, 0, width, height});
                BitBlt(item.hDC, item.rcItem.left, item.rcItem.top, width, height, memory, 0, 0, SRCCOPY);
                SelectObject(memory, old); DeleteObject(bitmap); DeleteDC(memory);
            } else {
                if (bitmap) DeleteObject(bitmap);
                if (memory) DeleteDC(memory);
                paintItem(item.hDC, item.rcItem);
            }
            return;
        }
        auto px = [&](int value) { return D(value); };
        UiIcon icon = UiIcon::Folder; bool active = false;
        switch (item.CtlID) {
        case Previous: case FindPrevious: case OutlineClose: icon = UiIcon::Previous; break;
        case Next: case FindNext: case OutlineRail: icon = UiIcon::Next; break;
        case Smaller: icon = UiIcon::Minus; break;
        case Larger: icon = UiIcon::Plus; break;
        case Fit: icon = UiIcon::Fit; break;
        case RotateCmd: icon = UiIcon::Rotate; break;
        case Outline: icon = UiIcon::Outline; active = outlinePinned; break;
        case Find: icon = UiIcon::Search; active = searchVisible; break;
        case FindOptionsCmd: icon = UiIcon::Options; active = HasActiveSearchOptions(); break;
        case Print: icon = UiIcon::Printer; break;
        case FindClose: icon = UiIcon::Close; break;
        case OutlineFilterClear: icon = UiIcon::Close; break;
        case OutlinePin: icon = UiIcon::Pin; active = outlinePinned; break;
        case Theme: icon = UiIcon::Gear; break;
        case About: icon = UiIcon::Info; break;
        }
        POINT mouse{}; GetCursorPos(&mouse); RECT rect{}; GetWindowRect(item.hwndItem, &rect);
        bool disabled = !pages && (item.CtlID == Outline || item.CtlID == Find ||
            item.CtlID == Previous || item.CtlID == Next || item.CtlID == Smaller ||
            item.CtlID == Larger || item.CtlID == Fit || item.CtlID == RotateCmd || item.CtlID == Print);
        bool hovered = !disabled && PtInRect(&rect, mouse) != FALSE;
        bool pressed = !disabled && (item.itemState & ODS_SELECTED) != 0;
        bool focused = (item.itemState & (ODS_FOCUS | ODS_NOFOCUSRECT)) == ODS_FOCUS;
        int width = std::max(1L, item.rcItem.right - item.rcItem.left);
        int height = std::max(1L, item.rcItem.bottom - item.rcItem.top);
        HDC memory = CreateCompatibleDC(item.hDC);
        HBITMAP bitmap = memory ? CreateCompatibleBitmap(item.hDC, width, height) : nullptr;
        if (memory && bitmap) {
            HGDIOBJ old = SelectObject(memory, bitmap);
            DrawUiIcon(memory, {0, 0, width, height}, icon, active, hovered, pressed, focused, disabled);
            BitBlt(item.hDC, item.rcItem.left, item.rcItem.top, width, height, memory, 0, 0, SRCCOPY);
            SelectObject(memory, old); DeleteObject(bitmap); DeleteDC(memory);
        } else {
            if (bitmap) DeleteObject(bitmap);
            if (memory) DeleteDC(memory);
            DrawUiIcon(item.hDC, item.rcItem, icon, active, hovered, pressed, focused, disabled);
        }
    }
    void ArrangeChrome() {
        if (arranging) return;
        arranging = true;
        RECT rc{}; GetClientRect(window, &rc);
        HDWP hdwp = BeginDeferWindowPos(20);
        auto place = [&](HWND target, int x, int y, int width, int height) {
            if (!target) return;
            if (hdwp) {
                HDWP next = DeferWindowPos(hdwp, target, nullptr, x, y, width, height,
                    SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW | SWP_NOCOPYBITS);
                if (next) { hdwp = next; return; }
                hdwp = nullptr;
            }
            MoveWindow(target, x, y, width, height, FALSE);
        };
        struct ToolbarItem { int id, x, width; };
        const ToolbarItem toolbar[] = {{OpenMenu, 16, 36}, {Outline, 76, 36}, {Find, 116, 36},
            {Previous, 184, 36}, {Next, 332, 36}, {Smaller, 400, 36}, {Larger, 508, 36},
            {Fit, 548, 36}, {RotateCmd, 588, 36}, {Print, 640, 36}, {Theme, 692, 36}};
        int aboutX = std::max(D(16), static_cast<int>(rc.right) - D(54));
        int toolbarLimit = aboutX - D(12);
        for (const auto& item : toolbar) {
            HWND control = GetDlgItem(window, item.id);
            int x = D(item.x), width = D(item.width);
            bool visible = !fullscreen && x + width <= toolbarLimit;
            if (control) ShowWindow(control, visible ? SW_SHOWNA : SW_HIDE);
            if (visible) place(control, x, D(8), width, D(36));
        }
        place(GetDlgItem(window, About), aboutX, D(8), D(36), D(36));
        ShowWindow(GetDlgItem(window, About), fullscreen ? SW_HIDE : SW_SHOWNA);
        ShowWindow(pageEdit, fullscreen ? SW_HIDE : (pageEditActive ? SW_SHOWNA : SW_HIDE));
        ShowWindow(statusBar, fullscreen ? SW_HIDE : SW_SHOWNA);
        RECT pageField = PageFieldRect();
        place(pageEdit, pageField.left, pageField.top, pageField.right - pageField.left, pageField.bottom - pageField.top);
        int left = ViewLeft(), bottom = static_cast<int>(rc.bottom) - FooterPixels();
        int panelBottom = outlinePinned ? bottom : BarPixels() + ViewHeight();
        place(outlineWindow, 0, ContentTop(), OutlineWidth(), std::max(1, panelBottom - ContentTop()));
        HWND rail = GetDlgItem(window, OutlineRail);
        place(rail, 0, ContentTop(), D(18), ViewHeight());
        int y = bottom - D(44), width = std::max(D(120), std::min(D(320), static_cast<int>(rc.right) - left - D(360)));
        place(query, left + D(50), y + D(12), width, D(22));
        int x = left + D(78) + width;
        for (int id : {FindPrevious, FindNext, FindOptionsCmd, FindClose}) { place(GetDlgItem(window, id), x, y + D(4), D(36), D(36)); x += D(36); }
        place(findFeedback, x + D(8), y + D(13), std::max(1, static_cast<int>(rc.right) - x - D(16)), D(22));
        place(statusBar, D(16), bottom + D(2), std::max(1, static_cast<int>(rc.right) - D(32)), D(22));
        if (hdwp) EndDeferWindowPos(hdwp);
        ShowWindow(outlineWindow, (pages && (outlinePinned || outlinePeek)) ? SW_SHOWNA : SW_HIDE);
        SyncSidePanelControls();
        ShowWindow(rail, !fullscreen && !outlinePinned && outlineLoaded && !outline.entries.empty() && !outlinePeek ? SW_SHOWNA : SW_HIDE);
        if (outlinePeek) SetWindowPos(outlineWindow, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        for (HWND control : {query, findLabel, findFeedback, GetDlgItem(window, FindPrevious), GetDlgItem(window, FindNext), GetDlgItem(window, FindOptionsCmd), GetDlgItem(window, FindClose)})
            ShowWindow(control, searchVisible ? SW_SHOWNA : SW_HIDE);
        ShowWindow(findLabel, SW_HIDE);
        Reflow(true, previousContentWidth); previousContentWidth = ViewWidth();
        InvalidateRect(GetDlgItem(window, Outline), nullptr, FALSE);
        InvalidateRect(GetDlgItem(window, Find), nullptr, FALSE);
        ArrangeHome();
        RedrawWindow(window, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
        arranging = false;
    }
    void ShowSearch(bool focus = true) {
        if (!pages) {
            if (searchVisible) HideSearch();
            return;
        }
        if (!searchVisible) { searchVisible = true; ArrangeChrome(); Render(); }
        if (focus) { SetFocus(query); SendMessageW(query, EM_SETSEL, 0, -1); }
    }
    bool HasActiveSearchOptions() const {
        return searchOptions.matchCase || searchOptions.wholeWords || searchOptions.ignoreAccents || searchOptions.highlightAll;
    }
    void ClearSearchState(bool clearFeedback = true) {
        searching = false; searchPage = -1; searchMatch = -1; searchBoxes.clear();
        searchHighlights.clear(); pendingSearchHighlights.clear();
        searchTotal = -1; searchOrdinal = 0; searchCountComplete = false;
        activeSearchQuery.clear();
        if (clearFeedback && findFeedback) SetWindowTextW(findFeedback, L"");
    }
    void UpdateSearchFeedback() {
        if (!findFeedback) return;
        if (searchTotal > 0) {
            auto countText = std::to_wstring(searchOrdinal) + L" de " + std::to_wstring(searchTotal) + (searchCountComplete ? L"" : L"+");
            SetWindowTextW(findFeedback, countText.c_str());
            if (searchPage >= 0) {
                status = L"Coincidencia " + countText + L" · Página " + std::to_wstring(searchPage + 1) + L". F3: siguiente.";
                SyncStatus();
            }
        } else if (searchPage >= 0) {
            auto feedback = L"Página " + std::to_wstring(searchPage + 1);
            SetWindowTextW(findFeedback, feedback.c_str());
        } else if (searchTotal == 0 && searchCountComplete) {
            SetWindowTextW(findFeedback, L"Sin resultados");
        }
    }
    void RequestSearchHighlights() {
        if (!pages || !searchVisible || !searchOptions.highlightAll || !searchRevision || activeSearchQuery.empty() || !worker) return;
        int first = layout.PageAt(scroll), last = layout.PageAt(scroll + ViewHeight());
        for (int i = first; i <= last; ++i) {
            if (searchHighlights.find(i) == searchHighlights.end() && pendingSearchHighlights.insert(i).second)
                worker->PageMatches(i, activeSearchQuery, searchOptions, document, searchRevision);
        }
    }
    void ShowSearchOptionsMenu() {
        HMENU menu = CreatePopupMenu();
        if (!menu) return;
        AppendMenuW(menu, MF_STRING | (searchOptions.matchCase ? MF_CHECKED : 0), 1, L"Distinguir mayúsculas y minúsculas");
        AppendMenuW(menu, MF_STRING | (searchOptions.wholeWords ? MF_CHECKED : 0), 2, L"Palabras completas");
        AppendMenuW(menu, MF_STRING | (searchOptions.ignoreAccents ? MF_CHECKED : 0), 3, L"Ignorar acentos");
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING | (searchOptions.highlightAll ? MF_CHECKED : 0), 4, L"Resaltar todas las coincidencias");
        RECT buttonRect{};
        HWND button = GetDlgItem(window, FindOptionsCmd);
        if (button) GetWindowRect(button, &buttonRect);
        int chosen = TrackPopupMenu(menu, TPM_LEFTALIGN | TPM_BOTTOMALIGN | TPM_RETURNCMD | TPM_RIGHTBUTTON,
            buttonRect.left, buttonRect.top, 0, window, nullptr);
        DestroyMenu(menu);
        if (!chosen) return;
        bool queryOptionChanged = false;
        if (chosen == 1) { searchOptions.matchCase = !searchOptions.matchCase; queryOptionChanged = true; }
        else if (chosen == 2) { searchOptions.wholeWords = !searchOptions.wholeWords; queryOptionChanged = true; }
        else if (chosen == 3) { searchOptions.ignoreAccents = !searchOptions.ignoreAccents; queryOptionChanged = true; }
        else if (chosen == 4) { searchOptions.highlightAll = !searchOptions.highlightAll; }
        if (button) InvalidateRect(button, nullptr, FALSE);
        if (chosen == 4) {
            if (searchOptions.highlightAll) RequestSearchHighlights();
            else { searchHighlights.clear(); pendingSearchHighlights.clear(); }
            Redraw();
            return;
        }
        if (queryOptionChanged) {
            bool hadQuery = query && GetWindowTextLengthW(query) > 0;
            ClearSearchState(!hadQuery);
            if (worker) worker->CancelSearch();
            if (hadQuery && pages) Search(false);
            else Redraw();
        }
    }
    void HideSearch() {
        if (!searchVisible) return;
        searchVisible = false; ClearSearchState(true);
        KillTimer(window, 9);
        if (worker) worker->CancelSearch();
        SetFocus(window); PageStatus(); ArrangeChrome(); Render();
    }
    int ThumbCellHeight() const { return D(176); }
    int MaxThumbScroll() const {
        if (!thumbnailView || pages <= 0) return 0;
        RECT rc{}; GetClientRect(thumbnailView, &rc);
        return std::max(0, pages * ThumbCellHeight() - static_cast<int>(rc.bottom));
    }
    int ThumbHitTest(int y) const {
        if (pages <= 0) return -1;
        int cell = ThumbCellHeight();
        if (cell <= 0) return -1;
        int index = (thumbScroll + y) / cell;
        return index >= 0 && index < pages ? index : -1;
    }
    bool ThumbnailsVisible() const {
        return pages > 0 && sidePanelMode == SidePanelMode::Thumbnails && (outlinePinned || outlinePeek) && thumbnailView != nullptr;
    }
    void ClearThumbnails(bool cancelWorker = true) {
        thumbBatchActive = false;
        if (cancelWorker && worker) worker->CancelThumbnails();
        thumbCache.clear(); pendingThumbs.clear(); thumbCacheBytes = 0;
        thumbScroll = 0; thumbHover = -1; thumbFocus = -1;
        SyncThumbScrollBar();
        if (thumbnailView) InvalidateRect(thumbnailView, nullptr, FALSE);
    }
    void SyncThumbScrollBar() {
        if (!thumbnailView) return;
        RECT rc{}; GetClientRect(thumbnailView, &rc);
        int cell = ThumbCellHeight();
        int total = std::max(0, pages * cell);
        int maxScroll = std::max(0, total - static_cast<int>(rc.bottom));
        thumbScroll = std::max(0, std::min(thumbScroll, maxScroll));
        SCROLLINFO info{sizeof(info), SIF_RANGE | SIF_PAGE | SIF_POS | SIF_DISABLENOSCROLL};
        info.nMin = 0;
        info.nMax = std::max(0, total - 1);
        info.nPage = std::max(1, static_cast<int>(rc.bottom));
        info.nPos = thumbScroll;
        SetScrollInfo(thumbnailView, SB_VERT, &info, TRUE);
    }
    void ScrollThumbnails(int next) {
        int clamped = std::max(0, std::min(next, MaxThumbScroll()));
        if (clamped == thumbScroll) return;
        thumbScroll = clamped;
        SyncThumbScrollBar();
        RequestVisibleThumbnails();
        if (thumbnailView) InvalidateRect(thumbnailView, nullptr, FALSE);
    }
    void EnsureThumbIndexVisible(int index) {
        if (!thumbnailView || index < 0 || index >= pages) return;
        RECT rc{}; GetClientRect(thumbnailView, &rc);
        int cell = ThumbCellHeight();
        int top = index * cell, bottom = top + cell;
        if (top < thumbScroll) ScrollThumbnails(top);
        else if (bottom > thumbScroll + rc.bottom) ScrollThumbnails(bottom - static_cast<int>(rc.bottom));
    }
    void TrimThumbCache(int firstVisible, int lastVisible) {
        while (thumbCache.size() > MaxThumbCount || thumbCacheBytes > MaxThumbBytes) {
            auto victim = thumbCache.end();
            for (auto it = thumbCache.begin(); it != thumbCache.end(); ++it) {
                if (it->first >= firstVisible && it->first <= lastVisible) continue;
                if (victim == thumbCache.end() || it->second.used < victim->second.used) victim = it;
            }
            if (victim == thumbCache.end()) {
                for (auto it = thumbCache.begin(); it != thumbCache.end(); ++it)
                    if (victim == thumbCache.end() || it->second.used < victim->second.used) victim = it;
            }
            if (victim == thumbCache.end()) break;
            if (victim->second.image) thumbCacheBytes -= victim->second.image->pixels.size();
            thumbCache.erase(victim);
        }
    }
    void RequestVisibleThumbnails() {
        if (!ThumbnailsVisible() || !worker) return;
        RECT rc{}; GetClientRect(thumbnailView, &rc);
        if (rc.right <= 0 || rc.bottom <= 0) return;
        int cell = ThumbCellHeight();
        int first = std::max(0, thumbScroll / cell);
        int last = std::min(pages - 1, (thumbScroll + static_cast<int>(rc.bottom)) / cell);
        if (!thumbBatchActive || first != thumbFirstRequested || last != thumbLastRequested) {
            thumbRevision = worker->StartThumbnailBatch(); thumbBatchActive = true;
            thumbFirstRequested = first; thumbLastRequested = last;
            pendingThumbs.clear();
        }
        int maxW = std::max(D(64), static_cast<int>(rc.right) - D(36));
        int maxH = D(132);
        std::vector<int> order;
        for (int i = first; i <= last; ++i) order.push_back(i);
        for (int delta : {1, 2, -1, -2}) {
            int p = (delta > 0 ? last : first) + delta;
            if (p >= 0 && p < pages) order.push_back(p);
        }
        for (int i : order) {
            auto found = thumbCache.find(i);
            if (found != thumbCache.end()) {
                found->second.used = ++thumbClock;
                continue;
            }
            if (pendingThumbs.insert(i).second)
                worker->RenderThumbnail(i, maxW, maxH, document, thumbRevision);
        }
    }
    void PaintThumbnails(HDC target, RECT rc) {
        int w = std::max<LONG>(1, rc.right), h = std::max<LONG>(1, rc.bottom);
        HDC dc = CreateCompatibleDC(target);
        HBITMAP bitmap = dc ? CreateCompatibleBitmap(target, w, h) : nullptr;
        HGDIOBJ old = (dc && bitmap) ? SelectObject(dc, bitmap) : nullptr;
        HDC paintDc = (dc && bitmap) ? dc : target;
        SetDCBrushColor(paintDc, UiTheme().bar);
        FillRect(paintDc, &rc, reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        if (pages > 0) {
            int cell = ThumbCellHeight();
            int first = std::max(0, thumbScroll / cell);
            int last = std::min(pages - 1, (thumbScroll + h) / cell);
            int maxW = std::max(D(64), w - D(36));
            int maxH = D(132);
            bool focused = GetFocus() == thumbnailView && !(SendMessageW(window, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS);
            SetStretchBltMode(paintDc, HALFTONE); SetBrushOrgEx(paintDc, 0, 0, nullptr);
            for (int i = first; i <= last; ++i) {
                int y0 = i * cell - thumbScroll;
                RECT card{D(6), y0 + D(4), w - D(6), y0 + cell - D(6)};
                bool current = (i == page);
                bool hovered = (i == thumbHover);
                if (current) UiRoundRect(paintDc, card, UiTheme().active, UiTheme().accent, D(8));
                else if (hovered) UiRoundRect(paintDc, card, UiTheme().hover, UiTheme().hover, D(8));
                int imgW = D(96), imgH = D(124);
                auto found = thumbCache.find(i);
                if (found != thumbCache.end() && found->second.image) {
                    imgW = found->second.image->width;
                    imgH = found->second.image->height;
                    double fit = std::min(1.0, std::min(maxW / static_cast<double>(std::max(1, imgW)), maxH / static_cast<double>(std::max(1, imgH))));
                    imgW = std::max(1, static_cast<int>(std::round(imgW * fit)));
                    imgH = std::max(1, static_cast<int>(std::round(imgH * fit)));
                } else {
                    double pw = layout.Width(i), ph = layout.Height(i);
                    if (pw > 0 && ph > 0) {
                        double fit = std::min(maxW / pw, maxH / ph);
                        imgW = std::max(D(24), static_cast<int>(std::round(pw * fit)));
                        imgH = std::max(D(24), static_cast<int>(std::round(ph * fit)));
                    }
                }
                int ix = (w - imgW) / 2;
                int iy = card.top + D(8) + (maxH - imgH) / 2;
                RECT shadow{ix + D(1), iy + D(2), ix + imgW + D(2), iy + imgH + D(2)};
                SetDCBrushColor(paintDc, UiTheme().shadow);
                FillRect(paintDc, &shadow, reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
                RECT sheet{ix, iy, ix + imgW, iy + imgH};
                SetDCBrushColor(paintDc, UiTheme().sheet);
                FillRect(paintDc, &sheet, reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
                if (found != thumbCache.end() && found->second.image) {
                    const auto& img = found->second.image;
                    BITMAPINFO info{}; info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
                    info.bmiHeader.biWidth = img->width; info.bmiHeader.biHeight = -img->height;
                    info.bmiHeader.biPlanes = 1; info.bmiHeader.biBitCount = 32; info.bmiHeader.biCompression = BI_RGB;
                    StretchDIBits(paintDc, ix, iy, imgW, imgH, 0, 0, img->width, img->height,
                        img->pixels.data(), &info, DIB_RGB_COLORS, SRCCOPY);
                } else {
                    SelectObject(paintDc, font); SetBkMode(paintDc, TRANSPARENT); SetTextColor(paintDc, UiTheme().muted);
                    DrawTextW(paintDc, L"…", -1, &sheet, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                }
                RECT labelRect{card.left + D(4), card.bottom - D(24), card.right - D(4), card.bottom - D(4)};
                SelectObject(paintDc, current ? strongFont : font);
                SetBkMode(paintDc, TRANSPARENT);
                SetTextColor(paintDc, current ? UiTheme().accent : UiTheme().muted);
                auto pageNum = std::to_wstring(i + 1);
                DrawTextW(paintDc, pageNum.c_str(), -1, &labelRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                if (focused && i == thumbFocus) {
                    RECT focusRc{card.left + D(2), card.top + D(2), card.right - D(2), card.bottom - D(2)};
                    DrawFocusRect(paintDc, &focusRc);
                }
            }
        }
        if (dc && bitmap) {
            BitBlt(target, 0, 0, w, h, dc, 0, 0, SRCCOPY);
            SelectObject(dc, old); DeleteObject(bitmap); DeleteDC(dc);
        } else {
            if (bitmap) DeleteObject(bitmap);
            if (dc) DeleteDC(dc);
        }
    }
    void SyncSidePanelControls() {
        if (!outlineWindow) return;
        bool showOutline = sidePanelMode == SidePanelMode::Outline;
        if (outlineFilter) ShowWindow(outlineFilter, showOutline ? SW_SHOWNA : SW_HIDE);
        if (HWND clear = GetDlgItem(outlineWindow, OutlineFilterClear))
            ShowWindow(clear, (showOutline && !outlineFilterQuery.empty()) ? SW_SHOWNA : SW_HIDE);
        if (outlineTree) ShowWindow(outlineTree, showOutline ? SW_SHOWNA : SW_HIDE);
        if (outlineLabel) ShowWindow(outlineLabel, showOutline ? SW_SHOWNA : SW_HIDE);
        if (thumbnailView) ShowWindow(thumbnailView, showOutline ? SW_HIDE : SW_SHOWNA);
        if (HWND tab = GetDlgItem(outlineWindow, NavigationModeCmd)) InvalidateRect(tab, nullptr, FALSE);
        if (HWND tab = GetDlgItem(outlineWindow, ThumbnailsCmd)) InvalidateRect(tab, nullptr, FALSE);
        if (ThumbnailsVisible()) {
            SyncThumbScrollBar();
            RequestVisibleThumbnails();
            InvalidateRect(thumbnailView, nullptr, FALSE);
        }
    }
    void SetSidePanelMode(SidePanelMode mode) {
        if (sidePanelMode == mode) {
            if (ThumbnailsVisible()) RequestVisibleThumbnails();
            return;
        }
        sidePanelMode = mode;
        if (mode == SidePanelMode::Outline) {
            thumbBatchActive = false;
            if (worker) worker->CancelThumbnails();
            pendingThumbs.clear();
            RequestOutline();
        }
        SyncSidePanelControls();
        if (ThumbnailsVisible()) {
            EnsureThumbIndexVisible(page);
            RequestVisibleThumbnails();
        }
    }
    void SetOutlinePinned(bool value) {
        outlinePinned = value; outlinePeek = false; outlineAutoShow = false; KillTimer(window, 7);
        if (!outlinePinned) { thumbBatchActive = false; if (worker) worker->CancelThumbnails(); pendingThumbs.clear(); }
        ArrangeChrome(); Render();
    }
    bool UsingHighContrast() const { return forceHighContrast || HighContrastActive(); }
    void StyleOutline() {
        if (!outlineTree) return;
        SendMessageW(outlineTree, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        if (outlineLabel) SendMessageW(outlineLabel, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        if (outlineFilter) SendMessageW(outlineFilter, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        TreeView_SetBkColor(outlineTree, UiTheme().bar);
        TreeView_SetTextColor(outlineTree, UiTheme().ink);
        TreeView_SetExtendedStyle(outlineTree, TVS_EX_DOUBLEBUFFER, TVS_EX_DOUBLEBUFFER);
        SetWindowTheme(outlineTree, UsingHighContrast() ? L"" : (UiDark() ? L"DarkMode_Explorer" : L"Explorer"), nullptr);
        TreeView_SetItemHeight(outlineTree, D(32));
        TreeView_SetIndent(outlineTree, D(16));
    }
    void StyleNativeBars() {
        const wchar_t* theme = UsingHighContrast() ? L"" : (darkTheme ? L"DarkMode_Explorer" : L"Explorer");
        if (window) SetWindowTheme(window, theme, nullptr);
        if (homeList) SetWindowTheme(homeList, theme, nullptr);
        if (outlineTree) SetWindowTheme(outlineTree, theme, nullptr);
        if (thumbnailView) SetWindowTheme(thumbnailView, theme, nullptr);
        // SetWindowTheme can reset the DWM caption colors; apply them last.
        if (window) ApplyWindowTheme(window, UsingHighContrast() ? false : darkTheme);
        if (outlineWindow) ApplyWindowTheme(outlineWindow, UsingHighContrast() ? false : darkTheme);
    }
    void ApplyFonts() {
        for (HWND control : {query, findLabel, findFeedback, statusBar, pageEdit})
            if (control) SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        StyleOutline();
    }
    void CreateFonts() {
        auto make = [&](int points, int weight) {
            return CreateFontW(-D(points), 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        };
        HFONT regular = make(14, FW_NORMAL), strong = make(14, FW_SEMIBOLD), welcome = make(28, FW_SEMIBOLD);
        if (!regular || !strong || !welcome) {
            if (regular) DeleteObject(regular);
            if (strong) DeleteObject(strong);
            if (welcome) DeleteObject(welcome);
            return;
        }
        HFONT oldRegular = font, oldStrong = strongFont, oldWelcome = welcomeFont;
        font = regular; strongFont = strong; welcomeFont = welcome;
        ApplyFonts();
        if (oldRegular) DeleteObject(oldRegular);
        if (oldStrong) DeleteObject(oldStrong);
        if (oldWelcome) DeleteObject(oldWelcome);
    }
    bool ConfigureSettings() {
        if (!settingsEnabled) return false;
        if (settingsConfigured) return !settingsFile.empty();
        settingsConfigured = true;
        if (!settingsFile.empty()) return true;
        PWSTR folder = nullptr;
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &folder))) {
            settingsFile = std::wstring(folder) + L"\\ChucaoPDFReader\\settings.dat"; CoTaskMemFree(folder);
        }
        return !settingsFile.empty();
    }
    AppSettings CollectSettings() const {
        AppSettings value{darkTheme, restoreLastSession, followSystemTheme, autoShowOutline};
        value.checkUpdates = checkUpdates;
        value.autoUpdate = autoUpdate;
        value.updatesLastCheck = updatesLastCheck;
        if (window) {
            WINDOWPLACEMENT placement{}; placement.length = sizeof(placement);
            if (fullscreen ? (placement = windowedPlacement, true) : GetWindowPlacement(window, &placement)) {
                value.hasWindow = true;
                value.windowRect = placement.rcNormalPosition;
                value.maximized = placement.showCmd == SW_SHOWMAXIMIZED || (!fullscreen && IsZoomed(window) != 0) ||
                    (placement.flags & WPF_RESTORETOMAXIMIZED) != 0;
            }
        }
        return value;
    }
    void SaveWindowPlacement() {
        if (fullscreen) return;
        if (!settingsEnabled || !ConfigureSettings()) return;
        auto current = CollectSettings();
        SettingsStore(settingsFile).Update(current, [&](AppSettings& value) {
            if (!current.hasWindow) return;
            value.hasWindow = true; value.windowRect = current.windowRect; value.maximized = current.maximized;
        });
    }
    // Another window may have changed the options since this one read them. The
    // theme is left alone: it only changes here when the user picks it here.
    void RefreshSharedSettings() {
        if (!settingsEnabled || !ConfigureSettings()) return;
        auto settings = SettingsStore(settingsFile).Read();
        if (!settings) return;
        restoreLastSession = settings->restoreSession; autoShowOutline = settings->autoShowOutline;
        checkUpdates = settings->checkUpdates; autoUpdate = settings->autoUpdate;
        updatesLastCheck = settings->updatesLastCheck;
    }
    bool PrepareWindowPlacement() {
        if (!settingsEnabled || !ConfigureSettings()) return false;
        auto settings = SettingsStore(settingsFile).Read();
        if (!settings || !settings->hasWindow) return false;
        RECT bounds = settings->windowRect;
        if (bounds.right - bounds.left < 200 || bounds.bottom - bounds.top < 150) return false;
        if (!MonitorFromRect(&bounds, MONITOR_DEFAULTTONULL)) return false;
        SetWindowPos(window, nullptr, bounds.left, bounds.top, bounds.right - bounds.left, bounds.bottom - bounds.top,
            SWP_NOZORDER | SWP_NOACTIVATE);
        return settings->maximized;
    }
    void ApplyPalette(bool dark, bool persist) {
        if (applyingPalette) return;
        bool highContrast = UsingHighContrast();
        const UiPalette* desired = highContrast ? &HighContrastPalette() : dark ? &DarkPalette() : &LightPalette();
        // Checkbox changes only update flags; they must not repaint the reader.
        if (paletteReady && CurrentPalette() == desired && darkTheme == dark) return;
        applyingPalette = true;
        bool windowWasVisible = window && IsWindowVisible(window);
        bool outlineWasVisible = outlineWindow && IsWindowVisible(outlineWindow);
        if (windowWasVisible) SendMessageW(window, WM_SETREDRAW, FALSE, 0);
        if (outlineWasVisible) SendMessageW(outlineWindow, WM_SETREDRAW, FALSE, 0);
        darkTheme = dark;
        if (highContrast) CurrentPalette() = &HighContrastPalette(); else SetUiTheme(dark);
        if (window) {
            // A light/high-contrast window resets the DWM caption colors.
            ApplyWindowTheme(window, highContrast ? false : dark);
            SetWindowTheme(window, highContrast ? L"" : (dark ? L"DarkMode_Explorer" : L"Explorer"), nullptr);
        }
        if (outlineWindow) {
            ApplyWindowTheme(outlineWindow, highContrast ? false : dark);
            SetWindowTheme(outlineWindow, highContrast ? L"" : (dark ? L"DarkMode_Explorer" : L"Explorer"), nullptr);
        }
        DisableOwnerDrawThemes(window);
        if (outlineWindow) DisableOwnerDrawThemes(outlineWindow);
        if (outlineTree) StyleOutline();
        StyleNativeBars();
        if (persist && ConfigureSettings()) SettingsStore(settingsFile).Update(CollectSettings(), [&](AppSettings& value) {
            value.dark = darkTheme; value.followSystem = followSystemTheme;
        });
        if (windowWasVisible) {
            SendMessageW(window, WM_SETREDRAW, TRUE, 0);
            RefreshWindowCaption(window);
        }
        if (outlineWasVisible) {
            SendMessageW(outlineWindow, WM_SETREDRAW, TRUE, 0);
            SetWindowPos(outlineWindow, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
        }
        paletteReady = true;
        if (!window) { applyingPalette = false; return; }
        // One final invalidation; no RDW_ERASE, which is what produced the flash.
        RedrawWindow(window, nullptr, nullptr, RDW_INVALIDATE | RDW_FRAME | RDW_ALLCHILDREN);
        if (outlineWasVisible) RedrawWindow(outlineWindow, nullptr, nullptr, RDW_INVALIDATE | RDW_FRAME | RDW_ALLCHILDREN);
        applyingPalette = false;
    }
    void LoadTheme() {
        restoreLastSession = false; followSystemTheme = false; autoShowOutline = outlineAutoShow = true; checkUpdates = false; autoUpdate = false; updatesLastCheck = 0;
        if (forceHighContrast) { ApplyPalette(false, false); return; }
        if (forceDarkTheme) { ApplyPalette(true, false); return; }
        if (ConfigureSettings()) {
            if (auto settings = SettingsStore(settingsFile).Read()) {
                restoreLastSession = settings->restoreSession; followSystemTheme = settings->followSystem;
                autoShowOutline = outlineAutoShow = settings->autoShowOutline;
                checkUpdates = settings->checkUpdates;
                autoUpdate = settings->autoUpdate;
                updatesLastCheck = settings->updatesLastCheck;
                ApplyPalette(followSystemTheme ? SystemPrefersDark() : settings->dark, false); return;
            }
        }
        ApplyPalette(false, false);
    }
    // Ctrl+D is an explicit choice, so it stops following the system.
    void ToggleTheme() { followSystemTheme = false; ApplyPalette(!darkTheme, true); }
    // The UI polls an owned worker. The worker never accesses a window.
    #include "reader-diagnostics.h"
    std::unique_ptr<UpdateChecks> updateChecks;
    unsigned long long automaticUpdateTicket = 0, manualUpdateTicket = 0;
    std::wstring AppDataDir() {
        if (!ConfigureSettings()) return {};
        auto slash = settingsFile.find_last_of(L"\\/");
        return slash == std::wstring::npos ? L"" : settingsFile.substr(0, slash);
    }
    std::wstring UpdatesDir() {
        auto dir = AppDataDir();
        return dir.empty() ? L"" : dir + L"\\updates";
    }
    std::wstring PendingUpdateFile() {
        auto dir = AppDataDir();
        return dir.empty() ? L"" : dir + L"\\pending-update.dat";
    }
    std::wstring UpdateReopenFile() {
        auto dir = AppDataDir();
        return dir.empty() ? L"" : dir + L"\\update-reopen.dat";
    }
    bool ShouldAutoDownloadUpdate() const {
        return checkUpdates && autoUpdate && IsInstalledCopy();
    }
    unsigned long long BeginUpdateCheck(bool allowDownload = true) {
        KillTimer(window, 11);
        if (!updateChecks) updateChecks = std::make_unique<UpdateChecks>();
        bool download = allowDownload && ShouldAutoDownloadUpdate();
        return updateChecks->Start(download, download ? UpdatesDir() : L"");
    }
    void StartUpdateCheck() {
        if (!IsWindow(window) || !benchmarkReport.empty()) return;
        RefreshSharedSettings();
        if (!checkUpdates) return;
        // At most one check per day: remember when it was attempted. A saved time in
        // the future (clock rollback) is ignored so the check is not blocked.
        long long now = std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
        if (updatesLastCheck > 0 && updatesLastCheck <= now && now - updatesLastCheck < 24 * 60 * 60) return;
        updatesLastCheck = now;
        if (ConfigureSettings()) SettingsStore(settingsFile).Update(CollectSettings(),
            [&](AppSettings& value) { value.updatesLastCheck = now; });
        automaticUpdateTicket = BeginUpdateCheck(true);
        SetTimer(window, 11, 100, nullptr);
    }
    void SaveUpdateReopenSession() {
        SaveReadingState();
        SaveWindowPlacement();
        auto file = UpdateReopenFile();
        if (file.empty()) return;
        SavedSession saved;
        for (size_t i = 0; i < tabs.size() && i < 64; ++i) saved.paths.push_back(tabs[i].path);
        saved.active = std::max(0, activeTab);
        if (saved.active >= static_cast<int>(saved.paths.size()) && !saved.paths.empty()) {
            saved.paths.back() = tabs[activeTab].path; saved.active = static_cast<int>(saved.paths.size()) - 1;
        }
        SessionStore(file).Write(saved);
    }
    bool RestoreUpdateReopenSession() {
        if (!settingsEnabled || !tabs.empty()) return false;
        auto file = UpdateReopenFile();
        if (file.empty()) return false;
        auto saved = SessionStore(file).Read();
        DeleteFileW(file.c_str());
        if (saved.paths.empty()) return false;
        for (const auto& item : saved.paths) tabs.push_back({item, {}});
        activeTab = saved.active; Load(tabs[activeTab].path); return true;
    }
    void HandleUpdateResult(const UpdateInfo& info, HWND owner = nullptr) {
        if (!info.checked || !info.newer || !IsWindow(window)) return;
        HWND parent = owner ? owner : window;
        if (info.downloaded && !info.installerPath.empty() && IsInstalledCopy()) {
            std::wstring message = L"Se descargó Chucao " + info.latest +
                L".\n\n¿Querés cerrar Chucao e instalarla ahora?\nSi elegís No, se instalará la próxima vez que abras Chucao.";
            if (MessageBoxW(parent, message.c_str(), L"Chucao — actualización lista",
                MB_YESNO | MB_ICONINFORMATION) == IDYES) {
                PendingUpdateStore(PendingUpdateFile()).Clear();
                SaveUpdateReopenSession();
                if (LaunchSilentInstaller(info.installerPath, CurrentExeDirectory())) {
                    if (owner && owner != window) EndDialog(owner, IDOK);
                    savedOnClose = true;
                    PostMessageW(window, WM_CLOSE, 0, 0);
                    return;
                }
                std::wstring fallback = L"No se pudo iniciar el instalador de Chucao " + info.latest +
                    L".\n\n¿Abrir la página de descargas en el navegador?";
                if (MessageBoxW(parent, fallback.c_str(), L"Chucao — actualización disponible",
                    MB_YESNO | MB_ICONWARNING) == IDYES)
                    OpenWebLink(info.url);
                return;
            }
            PendingUpdateStore(PendingUpdateFile()).Write({info.latest, info.installerPath, info.sha256});
            CleanupOldInstallers(UpdatesDir(), info.installerPath);
            return;
        }
        std::wstring message = L"Hay una nueva versión de Chucao disponible (" + info.latest +
            L").\n\n¿Abrir la página de descargas en el navegador?";
        if (MessageBoxW(parent, message.c_str(), L"Chucao — actualización disponible",
            MB_YESNO | MB_ICONINFORMATION) == IDYES)
            OpenWebLink(info.url);
    }
    void OnUpdateChecked(UpdateInfo* payload) {
        std::unique_ptr<UpdateInfo> info(payload);
        if (!info) return;
        HandleUpdateResult(*info, window);
    }
    // Offline diagnostic: evaluate a local releases/latest payload with the same
    // parser and version comparison the live check uses, without any network.

    std::wstring SessionFile() {
        if (!ConfigureSettings()) return {};
        return settingsFile.substr(0, settingsFile.find_last_of(L"\\/") + 1) + L"last-session.dat";
    }
    bool SaveSession() {
        if (!sessionWrites || !restoreLastSession || !settingsEnabled) return true;
        SavedSession saved;
        for (size_t i = 0; i < tabs.size() && i < 64; ++i) saved.paths.push_back(tabs[i].path);
        saved.active = std::max(0, activeTab);
        if (saved.active >= static_cast<int>(saved.paths.size()) && !saved.paths.empty()) {
            saved.paths.back() = tabs[activeTab].path; saved.active = static_cast<int>(saved.paths.size()) - 1;
        }
        return SessionStore(SessionFile()).Write(saved);
    }
    bool RestoreSession() {
        if (!settingsEnabled || !restoreLastSession || !tabs.empty()) return false;
        auto saved = SessionStore(SessionFile()).Read();
        if (saved.paths.empty()) return false;
        for (const auto& file : saved.paths) tabs.push_back({file, {}});
        activeTab = saved.active; Load(tabs[activeTab].path); return true;
    }
    void RefreshHomeRecents() {
        std::optional<ReadingState> current;
        if (pages && viewReady && !pendingReadingState && !suppressCurrentState) current = CurrentReadingState();
        recentEntries = ConfigureReadingState() ? RecentFiles(ReadingStateStore(readingStateFile).Read(), current) : std::vector<ReadingState>{};
        if (homeList) {
            SendMessageW(homeList, LB_RESETCONTENT, 0, 0);
            for (const auto& entry : recentEntries) SendMessageW(homeList, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(entry.path.c_str()));
        }
        ArrangeHome(); Redraw();
    }
    // The bird grows with the window but always leaves room for the heading and at
    // least three rows of recent files (up to 200 dip, never below the old 96).
    int HomeImageSize() const {
        RECT rc{}; GetClientRect(window, &rc);
        int reserved = D(16) + D(78) + D(56) * 3 + D(50);
        return std::clamp(static_cast<int>(rc.bottom) - ContentTop() - reserved, D(96), D(200));
    }
    int HomeListTop() const { return ContentTop() + D(16) + HomeImageSize() + D(78); }
    void ArrangeHome() {
        ArrangeOpenFailure();
        if (!homeList) return;
        RECT rc{}; GetClientRect(window, &rc);
        int width = std::min(D(660), std::max(D(100), static_cast<int>(rc.right) - D(48)));
        MoveWindow(homeList, (rc.right - width) / 2, HomeListTop(), width, std::max(D(56), static_cast<int>(rc.bottom) - D(50) - HomeListTop()), FALSE);
        SendMessageW(homeList, LB_SETITEMHEIGHT, 0, D(56)); SendMessageW(homeList, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        bool visible = !pages && !openingDocument && !ShowsOpenFailure() && !recentEntries.empty();
        ShowWindow(homeList, visible ? SW_SHOWNA : SW_HIDE);
        if (HWND clear = GetDlgItem(window, ForgetHistory)) {
            MoveWindow(clear, (rc.right + width) / 2 - D(128), HomeListTop() - D(30), D(112), D(30), FALSE);
            if (!visible && GetFocus() == clear) SetFocus(window);
            ShowWindow(clear, visible ? SW_SHOWNA : SW_HIDE);
            InvalidateRect(clear, nullptr, FALSE);
        }
    }



    void ToggleFullscreen() {
        EndPageEdit(false);
        if (!fullscreen) {
            SaveWindowPlacement();
            windowedPlacement = {sizeof(WINDOWPLACEMENT)};
            GetWindowPlacement(window, &windowedPlacement);
            windowedStyle = GetWindowLongPtrW(window, GWL_STYLE);
            MONITORINFO monitor{sizeof(monitor)};
            if (!GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor)) return;
            fullscreenOutline = outlinePinned;
            fullscreen = true; outlinePinned = outlinePeek = false;
            tabLayout.clear(); visibleTabIndices.clear(); homeTabBounds = overflowTabBounds = {};
            SetWindowLongPtrW(window, GWL_STYLE, windowedStyle & ~WS_OVERLAPPEDWINDOW);
            SetWindowPos(window, HWND_TOP, monitor.rcMonitor.left, monitor.rcMonitor.top,
                monitor.rcMonitor.right - monitor.rcMonitor.left, monitor.rcMonitor.bottom - monitor.rcMonitor.top,
                SWP_FRAMECHANGED | SWP_NOACTIVATE);
        } else {
            fullscreen = false; outlinePinned = fullscreenOutline;
            SetWindowLongPtrW(window, GWL_STYLE, windowedStyle);
            SetWindowPlacement(window, &windowedPlacement);
            SetWindowPos(window, nullptr, 0, 0, 0, 0,
                SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED | SWP_NOACTIVATE);
        }
        ArrangeChrome(); Reflow(); Render(); SetFocus(window);
    }
    void CycleFocus() {
        if (GetFocus() == window) {
            if (outlinePinned && sidePanelMode == SidePanelMode::Thumbnails && thumbnailView) SetFocus(thumbnailView);
            else if (outlinePinned && outlineTree) SetFocus(outlineTree);
            else if (HWND first = GetDlgItem(window, OpenMenu)) SetFocus(first);
        } else SetFocus(window);
    }



    void PeekOutline() {
        if (fullscreen || outlinePinned || outlinePeek || dragging || GetCapture() == window || outline.entries.empty()) return;
        outlinePeek = true; ArrangeChrome(); SetTimer(window, 7, 200, nullptr);
    }

    void UpdateOutlinePeek(bool inside) {
        if (!inside && !IsChild(outlineWindow, GetFocus())) { outlinePeek = false; KillTimer(window, 7); ArrangeChrome(); }
    }

    void PopulateOutline() {
        if (!outlineTree) return;
        auto foldedQuery = FoldText(outlineFilterQuery);
        std::vector<bool> visible(outline.entries.size(), false);
        int matches = 0;
        if (foldedQuery.empty()) {
            std::fill(visible.begin(), visible.end(), true);
            matches = static_cast<int>(outline.entries.size());
        } else {
            for (size_t i = 0; i < outline.entries.size(); ++i) {
                if (FoldText(outline.entries[i].title).find(foldedQuery) == std::wstring::npos) continue;
                visible[i] = true; ++matches;
                for (int parent = outline.entries[i].parent; parent >= 0 && parent < static_cast<int>(visible.size());
                    parent = outline.entries[parent].parent) visible[parent] = true;
            }
        }
        SendMessageW(outlineTree, WM_SETREDRAW, FALSE, 0);
        TreeView_DeleteAllItems(outlineTree);
        outlineHighlight = nullptr;
        outlineItems.assign(outline.entries.size(), nullptr);
        for (size_t i = 0; i < outline.entries.size(); ++i) {
            if (!visible[i]) continue;
            const auto& entry = outline.entries[i];
            auto label = entry.title + (entry.page >= 0 ? L"  ·  " + std::to_wstring(entry.page + 1) : L"");
            TVINSERTSTRUCTW item{};
            item.hParent = entry.parent >= 0 && outlineItems[entry.parent] ? outlineItems[entry.parent] : TVI_ROOT;
            item.hInsertAfter = TVI_LAST; item.item.mask = TVIF_TEXT | TVIF_PARAM;
            item.item.pszText = &label[0]; item.item.lParam = static_cast<LPARAM>(i);
            outlineItems[i] = TreeView_InsertItem(outlineTree, &item);
        }
        for (size_t i = 0; i < outlineItems.size(); ++i) {
            if (!outlineItems[i]) continue;
            // While filtering, expand everything so the matches are visible.
            if (outline.entries[i].parent < 0 || !foldedQuery.empty())
                TreeView_Expand(outlineTree, outlineItems[i], TVE_EXPAND);
        }
        SendMessageW(outlineTree, WM_SETREDRAW, TRUE, 0); InvalidateRect(outlineTree, nullptr, FALSE);
        const wchar_t* label = !outlineLoaded ? (outlinePending ? L"Cargando índice…" : L"Abrí un PDF para consultar su índice.") :
            outline.entries.empty() ? L"Este documento no tiene índice." :
            outline.limited ? L"Índice limitado. Clic o Enter para ir." : L"Clic o Enter para ir al capítulo.";
        SetWindowTextW(outlineLabel, label);
        if (outlineLoaded && !outline.entries.empty()) {
            std::wstring summary;
            if (!foldedQuery.empty())
                summary = std::to_wstring(matches) + L" de " + std::to_wstring(outline.entries.size()) +
                    (outline.entries.size() == 1 ? L" sección" : L" secciones");
            else
                summary = std::to_wstring(outline.entries.size()) +
                    (outline.entries.size() == 1 ? L" sección" : L" secciones");
            if (outline.limited) summary += L" · Índice parcial";
            SetWindowTextW(outlineLabel, summary.c_str());
            UpdateOutlineHighlight();
        }
    }
    // Choose the nearest preceding destination in visual document coordinates,
    // rather than the last bookmark on the current page (or in outline order).
    int CurrentOutlineEntry() const {
        if (!pages || !outlineLoaded || outline.entries.empty() || layout.Count() == 0) return -1;
        auto reading = scroll + std::min(D(40), ViewHeight() / 2);
        return OutlineEntryAt(outline, layout, pageCoordinates, reading);
    }
    // Shades the row of the section being read. A section inside a collapsed chapter
    // shades the nearest visible ancestor; the user's expand/collapse state is untouched.
    void UpdateOutlineHighlight(bool scrollIntoView = true) {
        if (!outlineTree || outlineItems.size() != outline.entries.size()) return;
        HTREEITEM target = nullptr;
        int entry = CurrentOutlineEntry();
        if (entry >= 0) {
            std::vector<int> chain;
            for (int i = entry; i >= 0 && chain.size() < 70; i = outline.entries[i].parent) chain.push_back(i);
            std::reverse(chain.begin(), chain.end());
            for (int index : chain) {
                if (index < 0 || index >= static_cast<int>(outlineItems.size()) || !outlineItems[index]) continue;
                if (!target) { target = outlineItems[index]; continue; }
                if (!(TreeView_GetItemState(outlineTree, target, TVIS_EXPANDED) & TVIS_EXPANDED)) break;
                target = outlineItems[index];
            }
        }
        if (target == outlineHighlight) return;
        outlineHighlight = target;
        InvalidateRect(outlineTree, nullptr, FALSE);
        if (!target || !scrollIntoView || GetFocus() == outlineTree) return;
        POINT cursor{}; RECT bounds{}; GetCursorPos(&cursor); GetWindowRect(outlineTree, &bounds);
        if (IsWindowVisible(outlineTree) && PtInRect(&bounds, cursor)) return; // the user is browsing the index
        TreeView_EnsureVisible(outlineTree, target);
    }
    COLORREF OutlineTint() const {
        int percent = UiDark() ? 24 : 16; COLORREF a = UiTheme().bar, b = UiTheme().accent;
        return RGB((GetRValue(a) * (100 - percent) + GetRValue(b) * percent) / 100,
                   (GetGValue(a) * (100 - percent) + GetGValue(b) * percent) / 100,
                   (GetBValue(a) * (100 - percent) + GetBValue(b) * percent) / 100);
    }
    // Custom-draw each outline row so reading highlight, selection, hover, dark
    // theme and high contrast never conflict with Explorer's native selection box
    // or hide text on selected+focused rows.
    bool PaintOutlineItem(const NMTVCUSTOMDRAW& draw) {
        auto item = reinterpret_cast<HTREEITEM>(draw.nmcd.dwItemSpec);
        if (!outlineTree || !item) return false;
        RECT row{}, label{}, client{};
        GetClientRect(outlineTree, &client);
        if (!TreeView_GetItemRect(outlineTree, item, &row, FALSE)) return false;
        if (!TreeView_GetItemRect(outlineTree, item, &label, TRUE)) return false;
        row.left = 0; row.right = client.right;
        if (row.right <= row.left || row.bottom <= row.top) return true;

        HDC dc = draw.nmcd.hdc;
        bool highlighted = item == outlineHighlight;
        bool rowSelected = (draw.nmcd.uItemState & CDIS_SELECTED) != 0;
        bool hot = (draw.nmcd.uItemState & CDIS_HOT) != 0;
        bool focused = GetFocus() == outlineTree;
        bool highContrast = UsingHighContrast();

        COLORREF bg = UiTheme().bar;
        COLORREF fg = UiTheme().ink;
        if (highContrast) {
            if (highlighted || (rowSelected && focused)) {
                bg = GetSysColor(COLOR_HIGHLIGHT);
                fg = GetSysColor(COLOR_HIGHLIGHTTEXT);
            } else {
                bg = GetSysColor(COLOR_WINDOW);
                fg = GetSysColor(COLOR_WINDOWTEXT);
            }
        } else {
            if (highlighted) bg = OutlineTint();
            else if ((rowSelected && focused) || hot) bg = UiTheme().hover;
        }

        SetDCBrushColor(dc, bg);
        FillRect(dc, &row, reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));

        int barW = std::max(2, D(3));
        int minContentLeft = highlighted ? barW + D(2) : 0;

        int saved = SaveDC(dc);
        IntersectClipRect(dc, minContentLeft, row.top, std::max<LONG>(minContentLeft, client.right - D(4)), row.bottom);

        if (TreeView_GetChild(outlineTree, item) != nullptr) {
            int indent = std::max(D(16), static_cast<int>(TreeView_GetIndent(outlineTree)));
            float cx = static_cast<float>(label.left) - indent * 0.5f;
            float cy = (row.top + row.bottom) * 0.5f;
            if (cx > static_cast<float>(minContentLeft)) {
                bool expanded = (TreeView_GetItemState(outlineTree, item, TVIS_EXPANDED) & TVIS_EXPANDED) != 0;
                COLORREF chevronColor = highContrast ? fg : (highlighted ? UiTheme().accent : UiTheme().muted);
                Gdiplus::Graphics graphics(dc);
                if (graphics.GetLastStatus() == Gdiplus::Ok) {
                    graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
                    Gdiplus::Pen pen(UiDraw::Color(chevronColor), std::max(1.3f, static_cast<float>(D(16)) / 10.0f));
                    pen.SetLineCap(Gdiplus::LineCapRound, Gdiplus::LineCapRound, Gdiplus::DashCapRound);
                    pen.SetLineJoin(Gdiplus::LineJoinRound);
                    float r = std::max(3.0f, static_cast<float>(D(35)) / 10.0f);
                    if (expanded) {
                        graphics.DrawLine(&pen, cx - r, cy - r * 0.45f, cx, cy + r * 0.55f);
                        graphics.DrawLine(&pen, cx, cy + r * 0.55f, cx + r, cy - r * 0.45f);
                    } else {
                        graphics.DrawLine(&pen, cx - r * 0.45f, cy - r, cx + r * 0.55f, cy);
                        graphics.DrawLine(&pen, cx + r * 0.55f, cy, cx - r * 0.45f, cy + r);
                    }
                }
            }
        }

        wchar_t text[1100]{};
        TVITEMW info{}; info.mask = TVIF_TEXT; info.hItem = item; info.pszText = text; info.cchTextMax = 1100;
        if (TreeView_GetItem(outlineTree, &info)) {
            auto oldFont = SelectObject(dc, font);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, fg);
            RECT textRect{label.left + D(2), row.top, std::max<LONG>(label.left + D(2), client.right - D(6)), row.bottom};
            DrawTextW(dc, text, -1, &textRect, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
            SelectObject(dc, oldFont);
        }
        RestoreDC(dc, saved);

        if (highlighted) {
            RECT edge{0, row.top + D(4), barW, row.bottom - D(4)};
            SetDCBrushColor(dc, highContrast ? GetSysColor(COLOR_HIGHLIGHTTEXT) : UiTheme().accent);
            FillRect(dc, &edge, reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        }

        bool showFocus = focused && rowSelected && !(SendMessageW(window, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS);
        if (showFocus) {
            RECT focusRc{highlighted ? barW + D(1) : D(1), row.top + D(1), client.right - D(1), row.bottom - D(1)};
            if (focusRc.right > focusRc.left && focusRc.bottom > focusRc.top) {
                SetTextColor(dc, fg); SetBkColor(dc, bg);
                DrawFocusRect(dc, &focusRc);
            }
        }
        return true;
    }
    void ApplyOutlineFilter() {
        outlineFilterQuery = outlineFilter ? Text(outlineFilter) : std::wstring{};
        if (HWND clear = outlineWindow ? GetDlgItem(outlineWindow, OutlineFilterClear) : nullptr)
            ShowWindow(clear, outlineFilterQuery.empty() ? SW_HIDE : SW_SHOW);
        PopulateOutline();
    }
    bool ClearOutlineFilterText() {
        bool had = !outlineFilterQuery.empty() || (outlineFilter && GetWindowTextLengthW(outlineFilter) > 0);
        if (!had) return false;
        outlineFilterQuery.clear();
        if (outlineFilter) SetWindowTextW(outlineFilter, L"");
        if (HWND clear = outlineWindow ? GetDlgItem(outlineWindow, OutlineFilterClear) : nullptr)
            ShowWindow(clear, SW_HIDE);
        PopulateOutline();
        return true;
    }
    void FocusOutlineTree() {
        if (!outlineTree) return;
        SetFocus(outlineTree);
        if (!TreeView_GetSelection(outlineTree)) {
            auto first = TreeView_GetRoot(outlineTree);
            if (first) TreeView_SelectItem(outlineTree, first);
        }
    }
    void NavigateFirstOutlineMatch() {
        auto folded = FoldText(outlineFilterQuery);
        for (size_t i = 0; i < outline.entries.size(); ++i) {
            if (i >= outlineItems.size() || !outlineItems[i]) continue;
            if (folded.empty() || FoldText(outline.entries[i].title).find(folded) != std::wstring::npos) {
                TreeView_SelectItem(outlineTree, outlineItems[i]);
                NavigateOutline();
                return;
            }
        }
    }

    void RequestOutline() {
        if (pages && !outlineLoaded && !outlinePending) {
            outlinePending = true; PopulateOutline(); worker->LoadOutline(document);
        }
    }
    void ToggleOutline() {
        if (!pages) {
            if (outlinePinned) SetOutlinePinned(false);
            return;
        }
        RequestOutline(); SetOutlinePinned(!outlinePinned);
        if (outlinePinned) SetFocus(sidePanelMode == SidePanelMode::Thumbnails && thumbnailView ? thumbnailView : outlineTree);
        else SetFocus(window);
    }
    void NavigateOutline() {
        auto selectedItem = TreeView_GetSelection(outlineTree);
        TVITEMW item{}; item.mask = TVIF_PARAM; item.hItem = selectedItem;
        if (!selectedItem || !TreeView_GetItem(outlineTree, &item)) return;
        ++linkEpoch;
        int index = static_cast<int>(item.lParam);
        if (index >= 0 && index < static_cast<int>(outline.entries.size()) && outline.entries[index].page >= 0) {
            pendingReadingState.reset(); ClearSelection();
            worker->FollowDestination(outline.entries[index].destination, document, linkEpoch, NavigationViewport());
        }
        else Notify(L"Esta entrada no tiene un destino dentro del documento.");
    }
    void ActivateOutlineItem(HTREEITEM item) {
        if (item) {
            ++outlineActivations;
            TreeView_SelectItem(outlineTree, item); NavigateOutline();
            if (outlinePeek) SetFocus(window);
        }
    }


    void ComposeFrame() {
        RECT rc{}; GetClientRect(window, &rc);
        if (rc.right <= 0 || rc.bottom <= 0) return;
        HDC target = CreateCompatibleDC(nullptr);
        HBITMAP bitmap = target ? CreateCompatibleBitmap(target, rc.right, rc.bottom) : nullptr;
        if (!target || !bitmap) { if (bitmap) DeleteObject(bitmap); if (target) DeleteDC(target); return; }
        auto old = SelectObject(target, bitmap);
        Draw(target, rc, rc);
        SelectObject(target, old); DeleteObject(bitmap); DeleteDC(target);
    }









    // Problems that need attention: the status line alone is easy to miss, and it is
    // hidden in full screen. It still gets the text, for screen readers.
    void Notify(const std::wstring& message, bool warning = true) {
        status = notice = message; noticeWarning = warning;
        SetTimer(window, 12, 8000, nullptr); Redraw();
    }
    void DismissNotice() { KillTimer(window, 12); notice.clear(); Redraw(); }
    // Screen readers follow the status line through a real control: changing its
    // text raises an accessibility event only when the message actually changed.
    void SyncStatus() {
        if (!statusBar || status == announcedStatus) return;
        announcedStatus = status;
        SetWindowTextW(statusBar, status.c_str());
        NotifyWinEvent(EVENT_OBJECT_NAMECHANGE, statusBar, OBJID_CLIENT, CHILDID_SELF);
    }
    bool IsLoading() const { return !loadingFailed && (openingDocument || (pages > 0 && !viewReady && failedPages.empty())); }
    void UpdateLoadingAnimation() {
        bool loading = IsLoading();
        if (loading && !loadingTimer) { SetTimer(window, 5, 40, nullptr); loadingTimer = true; }
        else if (!loading && loadingTimer) { KillTimer(window, 5); loadingTimer = false; }
    }
    void TickLoading() {
        if (!IsLoading()) { KillTimer(window, 5); loadingTimer = false; return; }
        spinAngle = (spinAngle + 15) % 360;
        RECT card = LoadingCardRect();
        InflateRect(&card, D(6), D(6));
        InvalidateRect(window, &card, FALSE);
    }
    void Redraw() { UpdateLoadingAnimation(); SyncStatus(); InvalidateRect(window, nullptr, FALSE); }
    bool ClearReadingHistory(bool confirm = true, HWND owner = nullptr) {
        if (!readingStateWrites || !ConfigureReadingState() || (!confirm && !recentTest)) return false;
        if (confirm && MessageBoxW(owner ? owner : window, L"¿Olvidar la lista de recientes y las posiciones guardadas?", L"Historial de Chucao", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) return false;
        if (!ReadingStateStore(readingStateFile).Clear()) { Notify(L"No se pudo guardar el cambio del historial. Se conserva el archivo anterior."); return false; }
        recentEntries.clear(); suppressCurrentState = true; pendingReadingState.reset();
        for (auto& tab : tabs) tab.reading.reset();
        if (settingsEnabled && sessionWrites) { auto file = SessionFile(); if (!file.empty()) SessionStore(file).Write({}); }
        status = L"Historial y posiciones olvidados."; RefreshHomeRecents(); return true;
    }



    bool ConfigureReadingState() {
        if (!readingStateEnabled) return false;
        if (stateConfigured) return !readingStateFile.empty();
        stateConfigured = true;
        if (!readingStateFile.empty()) return true;
        PWSTR folder = nullptr;
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &folder))) {
            readingStateFile = std::wstring(folder) + L"\\ChucaoPDFReader\\reading-state.dat"; CoTaskMemFree(folder);
        }
        return !readingStateFile.empty();
    }
    ReadingState CurrentReadingState() const {
        ReadingState state; state.path = path; state.pages = pages;
        state.page = layout.PageAt(scroll); state.zoom = zoom;
        state.zoomMode = static_cast<int>(zoomMode); state.rotation = rotation;
        auto offset = scroll - layout.Top(state.page); int height = layout.Height(state.page);
        state.vertical = std::max(0.0, std::min(1.0, offset / static_cast<double>(height)));
        state.gap = offset < 0 ? static_cast<int>(offset) : offset > height ? static_cast<int>(offset - height) : 0;
        state.horizontal = std::max(0.0, std::min(1.0, (ViewWidth() / 2.0 - layout.Left(state.page, ViewWidth(), horizontal)) / layout.Width(state.page)));
        return state;
    }
    bool SaveReadingState() {
        if (suppressCurrentState || !readingStateEnabled || !readingStateWrites || !pages || !viewReady || pendingReadingState || !cache.count(layout.PageAt(scroll)) || !ConfigureReadingState()) return false;
        return ReadingStateStore(readingStateFile).Update(CurrentReadingState());
    }
    void SetViewRotation(int value) {
        if (value < 0 || value > 3 || value == rotation || !worker || !pages) return;
        if ((value - rotation) % 2) layout.Rotate();
        rotation = value; worker->SetRotation(rotation, document);
        ++viewVersion; ++linkEpoch; ++selectionRevision;
        cache.clear(); cacheBytes = 0; planned.clear(); pageCoordinates.clear();
        details.clear(); pendingDetails.clear(); failedPages.clear();
        EndSelection(); ClearSelection(); textPages.clear(); textPageChars.clear(); pendingText.clear();
        pageLinks.clear(); pendingLinks.clear(); linkHistory.clear();
        ClearSearchState(true);
        ClearThumbnails(false);
        if (ThumbnailsVisible()) RequestVisibleThumbnails();
    }
    void RotateView() {
        if (!pages) return;
        int anchor = layout.PageAt(scroll);
        pendingReadingState.reset();
        SetViewRotation((rotation + 1) % 4);
        layout.Rebuild(ViewWidth(), ViewHeight(), zoom, zoomMode, PageGap());
        ScrollHorizontal(0); ScrollTo(layout.Top(anchor), false);
        PageStatus(); Render();
        // Save the deliberate change even if the user closes before rendering finishes.
        auto state = CurrentReadingState();
        for (auto& tab : tabs) if (SameTab(tab.path, path)) { tab.reading = state; break; }
        if (readingStateEnabled && readingStateWrites && !suppressCurrentState && ConfigureReadingState())
            ReadingStateStore(readingStateFile).Update(state);
    }
    void ApplyReadingState(const ReadingState& state) {
        SetViewRotation(state.rotation);
        if (state.zoomMode == static_cast<int>(ZoomMode::FitPage)) { zoomMode = ZoomMode::FitPage; zoom = 0; }
        else if (state.zoomMode == static_cast<int>(ZoomMode::FitHeight)) { zoomMode = ZoomMode::FitHeight; zoom = 0; }
        else if (state.zoomMode == static_cast<int>(ZoomMode::TwoThirds)) { zoomMode = ZoomMode::TwoThirds; zoom = 0; }
        else if (state.zoomMode == static_cast<int>(ZoomMode::FitWidth) || state.zoom <= 0) { zoomMode = ZoomMode::FitWidth; zoom = 0; }
        else { zoomMode = ZoomMode::Manual; zoom = state.zoom; }
        layout.Rebuild(ViewWidth(), ViewHeight(), zoom, zoomMode, PageGap());
        ScrollTo(layout.Top(state.page) + static_cast<std::int64_t>(state.vertical * layout.Height(state.page)) + state.gap, false);
        ScrollHorizontal(static_cast<int>(layout.Left(state.page, ViewWidth()) + state.horizontal * layout.Width(state.page) - ViewWidth() / 2.0));
        PageStatus();
    }
    void RememberTabView() {
        if (suppressCurrentState || !pages || !viewReady || pendingReadingState || !cache.count(layout.PageAt(scroll))) return;
        for (auto& tab : tabs) if (SameTab(tab.path, path)) { tab.reading = CurrentReadingState(); break; }
    }
    std::optional<ReadingState> SessionTabView() const {
        for (const auto& tab : tabs) if (SameTab(tab.path, path) && tab.reading && tab.reading->pages == pages) return tab.reading;
        return {};
    }
    bool PathHasTab() const {
        return activeTab >= 0 && activeTab < static_cast<int>(tabs.size()) && SameTab(tabs[activeTab].path, path);
    }
    bool ShowsOpenFailure() const { return !pages && !openingDocument && !openFailure.empty(); }
    void ShowOpenFailure(const std::wstring& title, const std::wstring& reason) {
        openingDocument = false; openFailureTitle = title; openFailure = reason;
        status = TabTitle(path) + L": " + reason;
        ArrangeHome(); Redraw();
        // Enter retries, unless the user is already doing something else.
        if (GetFocus() == window) SetFocus(GetDlgItem(window, RetryOpen));
    }
    void CancelPasswordOpen() {
        ShowOpenFailure(L"Apertura cancelada", L"El documento está protegido y hace falta su contraseña para verlo.");
    }
    RECT OpenFailureRect() const {
        RECT rc{}; GetClientRect(window, &rc);
        int top = ContentTop(), bottom = static_cast<int>(rc.bottom) - FooterPixels();
        int width = std::min(D(560), static_cast<int>(rc.right) - D(48)), height = D(224);
        int y = std::max(top, top + (bottom - top - height) / 2);
        return {(rc.right - width) / 2, y, (rc.right + width) / 2, y + height};
    }
    void ArrangeOpenFailure() {
        HWND retry = GetDlgItem(window, RetryOpen), close = GetDlgItem(window, CloseFailed);
        if (!retry || !close) return;
        bool visible = ShowsOpenFailure(), closable = visible && PathHasTab();
        RECT card = OpenFailureRect();
        int width = D(140), gap = D(12), y = card.bottom - D(50);
        int x = (card.left + card.right - width * (closable ? 2 : 1) - (closable ? gap : 0)) / 2;
        MoveWindow(retry, x, y, width, D(36), FALSE);
        MoveWindow(close, x + width + gap, y, width, D(36), FALSE);
        HWND focus = GetFocus();
        if ((focus == retry && !visible) || (focus == close && !closable)) SetFocus(window);
        ShowWindow(retry, visible ? SW_SHOWNA : SW_HIDE); ShowWindow(close, closable ? SW_SHOWNA : SW_HIDE);
        InvalidateRect(retry, nullptr, FALSE); InvalidateRect(close, nullptr, FALSE);
    }
    bool PointOnPage(int x, int y, TextPoint& point, bool clamp = false) {
        if (!pages || (!clamp && (x < ViewLeft() || x >= ViewLeft() + ViewWidth() || y < ContentTop() || y >= ContentTop() + ViewHeight()))) return false;
        auto documentY = scroll + y - ContentTop();
        int index = layout.PageAt(documentY);
        int left = ViewLeft() + layout.Left(index, ViewWidth(), horizontal);
        double px = (x - left) / static_cast<double>(layout.Width(index));
        double py = (documentY - layout.Top(index)) / static_cast<double>(layout.Height(index));
        if (!clamp && (px < 0 || px > 1 || py < 0 || py > 1)) return false;
        point = {index, std::max(0.0, std::min(1.0, px)), std::max(0.0, std::min(1.0, py))}; return true;
    }
    void NeedText(int index) {
        if (textPages.count(index) || pendingText.count(index)) return;
        if (pendingText.size() >= 4) return;
        pendingText.insert(index); worker->TextGeometry(index, document);
    }
    void SelectionText() {
        NeedText(selectionStart.page); NeedText(selectionEnd.page);
        int low = std::min(selectionStart.page, selectionEnd.page), high = std::max(selectionStart.page, selectionEnd.page);
        int first = layout.PageAt(scroll), last = layout.PageAt(scroll + ViewHeight());
        for (int i = std::max(low, first); i <= std::min(high, last); ++i) NeedText(i);
    }
    bool SelectionRange(Endpoint& first, Endpoint& last) {
        if (!selected) return false;
        if (selectionExplicit) {
            first = selectionExplicitFirst; last = selectionExplicitLast;
            return first.character >= 0 && last.character >= 0;
        }
        auto a = textPages.find(selectionStart.page), b = textPages.find(selectionEnd.page);
        if (a == textPages.end() || b == textPages.end()) return false;
        first = {selectionStart.page, NearestCharacter(a->second, selectionStart.x, selectionStart.y, layout.Height(selectionStart.page) / static_cast<double>(layout.Width(selectionStart.page)))};
        last = {selectionEnd.page, NearestCharacter(b->second, selectionEnd.x, selectionEnd.y, layout.Height(selectionEnd.page) / static_cast<double>(layout.Width(selectionEnd.page)))};
        if (first.character < 0 || last.character < 0) return false;
        if (first.page > last.page || (first.page == last.page && first.character > last.character)) std::swap(first, last);
        return true;
    }
    void ClearSelection() { selected = false; selectionExplicit = false; copyWhenReady = false; ++selectionRevision; ++linkEpoch; Redraw(); }
    bool LinkAt(const TextPoint& point) const {
        auto found = pageLinks.find(point.page); if (found == pageLinks.end()) return false;
        for (const auto& link : found->second) if (point.x >= link.box.left && point.x <= link.box.right && point.y >= link.box.top && point.y <= link.box.bottom) return true;
        return false;
    }
    void HoverLinks(int x, int y) {
        if (dragging) return;
        TextPoint point;
        if (PointOnPage(x, y, point) && !pageLinks.count(point.page) && !pendingLinks.count(point.page) && pendingLinks.size() < 2) {
            pendingLinks.insert(point.page); worker->LoadLinks(point.page, document);
        }
    }
    DestinationViewport NavigationViewport() const {
        int anchorPage = layout.PageAt(scroll);
        if (anchorPage < 0 || layout.Width(anchorPage) <= 0 || layout.Height(anchorPage) <= 0) return {};
        return {anchorPage, (PageGap() - layout.Left(anchorPage, ViewWidth(), horizontal)) / static_cast<double>(layout.Width(anchorPage)),
            (scroll + PageGap() - layout.Top(anchorPage)) / static_cast<double>(layout.Height(anchorPage))};
    }
    void ActivateLink(const TextPoint& point) { worker->FollowLink(point.page, point.x, point.y, document, linkEpoch, NavigationViewport()); }
    void OpenWebLink(const std::wstring& url) {
        if (!IsWebUrl(url)) return;
        // Diagnostics exercise dispatch without opening an external application.
        INT_PTR result = 0;
        if (linksTest) { ++webOpenAttempts; result = 33; }
        else if (benchmarkReport.empty()) result = reinterpret_cast<INT_PTR>(ShellExecuteW(window, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
        if (result > 32) { status = L"Enlace enviado al navegador."; Redraw(); }
        else Notify(L"No se pudo abrir el navegador para este enlace.");
    }
    void BackFromLink() {
        ++linkEpoch;
        if (linkHistory.empty() || !pages) return;
        auto previous = linkHistory.back(); linkHistory.pop_back();
        ClearSelection(); zoom = previous.zoom;
        zoomMode = previous.mode;
        Reflow();
        ScrollTo(layout.Top(previous.page) + static_cast<std::int64_t>(previous.fraction * layout.Height(previous.page)));
        ScrollHorizontal(static_cast<int>(layout.Left(previous.page, ViewWidth()) + previous.horizontal * layout.Width(previous.page) - ViewWidth() / 2.0), true);
        PageStatus();
    }
    void BeginSelection(int x, int y) {
        pendingReadingState.reset();
        TextPoint point;
        if (!PointOnPage(x, y, point)) { ClearSelection(); SetFocus(window); return; }
        ClearSelection(); selectionStart = selectionEnd = point; dragStart = {x, y}; dragging = true;
        SetFocus(window); SetCapture(window); SetTimer(window, 4, 35, nullptr);
        if (!LinkAt(point)) NeedText(point.page);
    }
    void MoveSelection(int x, int y) {
        if (!dragging) return;
        TextPoint point; if (!PointOnPage(x, y, point, true)) return;
        if (std::abs(x - dragStart.x) + std::abs(y - dragStart.y) >= 3 || point.page != selectionStart.page) selected = true;
        selectionEnd = point; copyWhenReady = false; ++selectionRevision;
        if (selected) SelectionText(); Redraw();
    }
    void EndSelection(bool release = true) {
        // The same HWND also owns capture during native scrollbar tracking.
        if (!dragging) return;
        dragging = false; KillTimer(window, 4);
        if (release && GetCapture() == window) ReleaseCapture();
    }
    void FinishSelection(int x, int y) {
        if (!dragging) return;
        MoveSelection(x, y); bool clicked = !selected; TextPoint point;
        bool onPage = PointOnPage(x, y, point); EndSelection();
        if (clicked && onPage) ActivateLink(point);
    }
    // Counts rapid clicks at (almost) the same spot. Windows sends WM_LBUTTONDBLCLK
    // for the second click but the third may arrive as WM_LBUTTONDOWN, so both
    // handlers share this counter. 2 = word, 3+ = line/paragraph.
    int TrackDocumentClick(int x, int y) {
        DWORD now = GetMessageTime();
        int dx = std::max(1, GetSystemMetrics(SM_CXDOUBLECLK) / 2);
        int dy = std::max(1, GetSystemMetrics(SM_CYDOUBLECLK) / 2);
        bool sameSpot = std::abs(x - lastDocumentClickX) <= dx && std::abs(y - lastDocumentClickY) <= dy;
        if (lastDocumentClickTime && now - lastDocumentClickTime <= GetDoubleClickTime() && sameSpot) ++documentClickCount;
        else documentClickCount = 1;
        lastDocumentClickTime = now; lastDocumentClickX = x; lastDocumentClickY = y;
        return documentClickCount;
    }
    // Double click selects the word; a third click selects the visual line/paragraph.
    // Text geometry loads on demand, so a click before it is ready is remembered and
    // applied when the geometry arrives.
    void SelectWordOrLine(int x, int y, int level) {
        TextPoint point;
        if (!PointOnPage(x, y, point)) { ClearSelection(); return; }
        if (!textPages.count(point.page) || !textPageChars.count(point.page)) {
            pendingMultiClick = {true, point.page, point.x, point.y, level};
            NeedText(point.page);
            return;
        }
        ApplyMultiClick(point.page, point.x, point.y, level);
    }
    void ApplyMultiClick(int targetPage, double x, double y, int level) {
        auto boxesIt = textPages.find(targetPage);
        auto charsIt = textPageChars.find(targetPage);
        if (boxesIt == textPages.end() || charsIt == textPageChars.end()) return;
        const auto& boxes = boxesIt->second; const auto& chars = charsIt->second;
        if (boxes.empty() || chars.empty()) return;
        double aspect = layout.Width(targetPage) > 0 ? layout.Height(targetPage) / static_cast<double>(layout.Width(targetPage)) : 1.0;
        int index = NearestCharacter(boxes, x, y, aspect);
        if (index < 0 || index >= static_cast<int>(chars.size())) return;
        int first = index, last = index;
        TextGeometry::MultiClickRange(chars, index, level, first, last);
        while (first < last && TextGeometry::IsSpaceChar(chars[first])) ++first;
        while (last > first && TextGeometry::IsSpaceChar(chars[last])) --last;
        selectionExplicit = true;
        selectionExplicitFirst = {targetPage, first};
        selectionExplicitLast = {targetPage, last};
        selectionStart = selectionEnd = {targetPage, x, y};
        selected = true; copyWhenReady = false; pendingMultiClick.active = false;
        ++selectionRevision; ++linkEpoch;
        Redraw();
    }
    void ShowTextMenu(POINT screen) {
        HMENU menu = CreatePopupMenu();
        if (!menu) return;
        // Enable the item only when there is a selection. CopySelection itself
        // reports permission or pending-text limitations after the click.
        AppendMenuW(menu, MF_STRING | (selected ? MF_ENABLED : MF_GRAYED), Copy, L"Copiar\tCtrl+C");
        SetForegroundWindow(window);
        int command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_LEFTALIGN | TPM_TOPALIGN,
            screen.x, screen.y, 0, window, nullptr);
        DestroyMenu(menu);
        // Required by the classic TrackPopupMenu contract so the next click is
        // delivered to the reader instead of the dismissed menu.
        PostMessageW(window, WM_NULL, 0, 0);
        if (command) Command(command);
    }
    void ShowTextMenuAtSelection() {
        if (!pages) return;
        int x = ViewLeft() + ViewWidth() / 2, y = ContentTop() + ViewHeight() / 2;
        if (selected) {
            int selectionPage = selectionStart.page;
            x = ViewLeft() + layout.Left(selectionPage, ViewWidth(), horizontal) + static_cast<int>(selectionStart.x * layout.Width(selectionPage));
            y = ContentTop() + static_cast<int>(layout.Top(selectionPage) - scroll + selectionStart.y * layout.Height(selectionPage));
            if (x < ViewLeft() || x >= ViewLeft() + ViewWidth() || y < ContentTop() || y >= ContentTop() + ViewHeight()) {
                x = ViewLeft() + ViewWidth() / 2; y = ContentTop() + ViewHeight() / 2;
            }
        }
        POINT screen{x, y}; ClientToScreen(window, &screen);
        ShowTextMenu(screen);
    }
    void CopySelection() {
        if (!selected) return;
        if (!canCopy) { Notify(L"El documento no permite copiar texto con esta contraseña."); return; }
        Endpoint first, last;
        if (!SelectionRange(first, last)) {
            if (!pendingText.empty()) { copyWhenReady = true; status = L"Preparando texto…"; }
            else Notify(L"No hay texto seleccionable en esta zona.");
            Redraw(); return;
        }
        copyWhenReady = false;
        worker->CopyText(first.page, first.character, last.page, last.character, document, selectionRevision);
    }
    void SetClipboardText(const std::wstring& value) {
        if (value.empty()) { Notify(L"La selección no contiene texto."); return; }
        size_t bytes = (value.size() + 1) * sizeof(wchar_t);
        HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
        void* destination = memory ? GlobalLock(memory) : nullptr;
        if (!destination) { if (memory) GlobalFree(memory); Notify(L"No hay memoria para copiar el texto."); return; }
        memcpy(destination, value.c_str(), bytes); GlobalUnlock(memory);
        if (!OpenClipboard(window)) { GlobalFree(memory); Notify(L"El portapapeles está ocupado. Intentá copiar otra vez."); }
        else {
            if (EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, memory)) { memory = nullptr; status = L"Texto copiado."; }
            else Notify(L"No se pudo copiar el texto.");
            CloseClipboard(); if (memory) GlobalFree(memory);
        }
        Redraw();
    }
    int ViewHeight() const { RECT rc{}; GetClientRect(window, &rc); return std::max<int>(1, rc.bottom - ContentTop() - FooterPixels() - (searchVisible ? D(44) : 0)); }
    int ViewWidth() const { RECT rc{}; GetClientRect(window, &rc); return std::max<int>(1, rc.right - ViewLeft()); }
    std::int64_t MaxScroll() const { return std::max<std::int64_t>(0, layout.Total() - ViewHeight()); }
    void ScrollHorizontal(int value, bool request = false) {
        horizontal = std::max(0, std::min(value, layout.MaxHorizontal(ViewWidth())));
        SCROLLINFO info{sizeof(info), SIF_RANGE | SIF_PAGE | SIF_POS | SIF_DISABLENOSCROLL};
        info.nMax = layout.HorizontalExtent(ViewWidth()) - 1;
        info.nPage = ViewWidth(); info.nPos = horizontal;
        SetScrollInfo(window, SB_HORZ, &info, TRUE); Redraw();
        if (request) Render(); // Only large pages need it: the rest are already complete.
    }
    void PageStatus() {
        if (pages) status = L"Página " + std::to_wstring(page + 1) + L" de " + std::to_wstring(pages);
        SyncStatus();
    }
    void ScrollTo(std::int64_t value, bool request = true) {
        RECT rc{}; GetClientRect(window, &rc);
        ScrollHorizontal(horizontal);
        scroll = std::max<std::int64_t>(0, std::min(value, MaxScroll()));
        int previous = page;
        if (pages) page = layout.PageAt(scroll + std::min(D(40), ViewHeight() / 2));
        if (page != previous) {
            PageStatus();
            if (ThumbnailsVisible()) { EnsureThumbIndexVisible(page); InvalidateRect(thumbnailView, nullptr, FALSE); }
        }
        UpdateOutlineHighlight();
        SCROLLINFO info{sizeof(info), SIF_RANGE | SIF_PAGE | SIF_POS};
        info.nMin = 0;
        if (layout.Total() < 1000000000) {
            info.nMax = static_cast<int>(std::max<std::int64_t>(0, layout.Total() - 1));
            info.nPage = ViewHeight(); info.nPos = static_cast<int>(scroll);
        } else {
            info.nMax = 1000000000;
            info.nPage = std::max(1u, static_cast<unsigned int>(1000000000.0 * ViewHeight() / layout.Total()));
            info.nPos = MaxScroll() ? static_cast<int>((info.nMax - info.nPage + 1.0) * scroll / MaxScroll()) : 0;
        }
        SetScrollInfo(window, SB_VERT, &info, TRUE); Redraw();
        if (request) Render();
        if (selected && worker) SelectionText();
    }
    void Reflow(bool keepAnchor = true, int oldWidth = 0) {
        int anchor = pages ? layout.PageAt(scroll) : 0;
        double fraction = pages && layout.Count() ? (scroll - layout.Top(anchor)) / static_cast<double>(layout.Height(anchor)) : 0;
        int beforeWidth = oldWidth > 0 ? oldWidth : ViewWidth();
        double center = pages && layout.Count() ? (beforeWidth / 2.0 - layout.Left(anchor, beforeWidth, horizontal)) / layout.Width(anchor) : 0.5;
        layout.Rebuild(ViewWidth(), ViewHeight(), zoom, zoomMode, PageGap());
        if (keepAnchor && pages) scroll = layout.Top(anchor) + static_cast<std::int64_t>(fraction * layout.Height(anchor));
        if (keepAnchor && pages) horizontal = static_cast<int>(layout.Left(anchor, ViewWidth()) + center * layout.Width(anchor) - ViewWidth() / 2.0);
        ScrollTo(scroll, false);
        if (pages) zoom = zoomMode == ZoomMode::FitWidth || zoomMode == ZoomMode::TwoThirds ? 0 :
            zoomMode == ZoomMode::Manual ? zoom : layout.Scale(page);
    }
    void TrimCache() {
        int first = pages ? layout.PageAt(scroll) : 0, last = pages ? layout.PageAt(scroll + ViewHeight()) : 0;
        while (cacheBytes > CacheLimit && cache.size() > 1) {
            auto victim = cache.end();
            for (auto i = cache.begin(); i != cache.end(); ++i) {
                if (i->first >= first && i->first <= last) continue;
                if (victim == cache.end() || i->second.used < victim->second.used) victim = i;
            }
            // Very short pages can make many pages visible: the cap still applies.
            if (victim == cache.end()) {
                for (auto i = cache.begin(); i != cache.end(); ++i)
                    if (i->first != page && (victim == cache.end() || i->second.used < victim->second.used)) victim = i;
            }
            if (victim == cache.end()) break;
            cacheBytes -= victim->second.image->pixels.size(); cache.erase(victim);
        }
    }
    // Part of an oversize page that is on screen, in the pixels of its layout. Empty
    // for normal pages, whose single bitmap is already exact.
    PixelRect VisiblePart(int index) const {
        if (!layout.Oversize(index) || !layout.Known(index)) return {};
        int left = std::max(0, -layout.Left(index, ViewWidth(), horizontal));
        int right = std::min(layout.Width(index), ViewWidth() - layout.Left(index, ViewWidth(), horizontal));
        int top = static_cast<int>(std::max<std::int64_t>(0, scroll - layout.Top(index)));
        int bottom = static_cast<int>(std::min<std::int64_t>(layout.Height(index), scroll + ViewHeight() - layout.Top(index)));
        return {left, top, right - left, bottom - top};
    }
    // The preview of an oversize page does not depend on the zoom: keep it, so each
    // zoom step only renders what is on screen.
    bool PreviewStillServes(int index, const Result& image) const {
        if (!layout.Oversize(index) || !layout.Known(index)) return false;
        auto preview = ScreenRenderSize(layout.PageWidth(index), layout.PageHeight(index), layout.Scale(index));
        return image.width >= preview.width && image.height >= preview.height;
    }
    void Render() {
        KillTimer(window, 1); // An immediate render supersedes a pending resize render.
        if (!pages) return;
        int width = ViewWidth(), height = ViewHeight();
        if (renderWidth != width || renderHeight != height || renderZoom != zoom || renderMode != zoomMode) {
            renderWidth = width; renderHeight = height; renderZoom = zoom; renderMode = zoomMode; ++viewVersion;
        }
        int first = layout.PageAt(scroll), last = layout.PageAt(scroll + ViewHeight());
        std::vector<int> wanted;
        for (int i = first; i <= last; ++i) wanted.push_back(i);
        if (benchmarkReport.empty() || navigationTest) {
            if (last + 1 < pages) wanted.push_back(last + 1);
            if (first > 0) wanted.push_back(first - 1);
        }
        RequestSearchHighlights();
        bool sameView = plannedVersion == viewVersion;
        if (!sameView) pendingDetails.clear();
        for (auto i = details.begin(); i != details.end();) {
            if (i->first < first || i->first > last || !layout.Oversize(i->first)) i = details.erase(i); else ++i;
        }
        std::vector<DetailRequest> missingDetails;
        bool newDetail = false;
        for (int i = first; i <= last; ++i) {
            auto required = RequiredDetail(VisiblePart(i));
            if (required.Empty()) continue;
            auto found = details.find(i);
            if (found != details.end() && found->second.version == viewVersion && found->second.image->region.Contains(required)) continue;
            auto pending = pendingDetails.find(i);
            if (pending == pendingDetails.end() || !pending->second.Contains(required)) newDetail = true;
            missingDetails.push_back({i, DetailRegion(required, layout.Width(i), layout.Height(i)), layout.Width(i), layout.Height(i)});
        }
        if (wanted == planned && sameView && !newDetail) return;
        planned = wanted; plannedVersion = viewVersion;
        std::vector<int> missing;
        for (int i : wanted) {
            auto found = cache.find(i);
            if (found != cache.end()) {
                found->second.used = ++useClock;
                if (PreviewStillServes(i, *found->second.image)) found->second.version = viewVersion;
            }
            if (found == cache.end() || found->second.version != viewVersion) missing.push_back(i);
        }
        // Even an empty batch cancels work from a view that is no longer visible.
        pendingDetails.clear();
        for (const auto& detail : missingDetails) pendingDetails[detail.page] = detail.region;
        revision = worker->Render(std::move(missing), width, height, zoom, zoomMode, PageGap(), document, viewVersion, std::move(missingDetails));
        Redraw();
    }
    void ResetDocument(const std::wstring& file) {
        EndPageEdit(false);
        RememberTabView(); openingDocument = false; loadingFailed = false; openFailure.clear();
        SaveReadingState(); viewReady = false; pendingReadingState.reset();
        outlinePinned = outlinePeek = false; outlineAutoShow = autoShowOutline; KillTimer(window, 7);
        suppressCurrentState = false;
        pageLinks.clear(); pendingLinks.clear(); linkHistory.clear();
        outlineFilterQuery.clear();
        if (outlineFilter) SetWindowTextW(outlineFilter, L"");
        if (HWND clear = outlineWindow ? GetDlgItem(outlineWindow, OutlineFilterClear) : nullptr)
            ShowWindow(clear, SW_HIDE);
        outline = {}; pageCoordinates.clear(); outlineLoaded = outlinePending = false; PopulateOutline();
        EndSelection(); ClearSelection(); textPages.clear(); textPageChars.clear(); pendingText.clear(); pendingMultiClick = {}; ClearSearchState(true); ClearThumbnails(false);
        path = file; ++document; pages = 0; canCopy = canPrint = false; page = 0; scroll = 0; horizontal = 0; zoom = 0;
        zoomMode = ZoomMode::FitWidth; rotation = 0; searching = false;
        cache.clear(); cacheBytes = 0; details.clear(); pendingDetails.clear(); failedPages.clear(); layout.Reset(0); layout.Rebuild(ViewWidth(), ViewHeight(), zoom, zoomMode, PageGap());
        planned.clear(); renderWidth = renderHeight = 0; renderZoom = -1; renderMode = ZoomMode::FitWidth; ++viewVersion;
        ScrollHorizontal(0);
        ArrangeChrome();
    }
    void Load(const std::wstring& file, const std::wstring& password = L"", bool retry = false) {
        homeActive = false;
        if (!worker) worker = std::make_unique<PdfWorker>(window);
        if (!retry) ResetDocument(file);
        openingDocument = true; openFailure.clear(); status = L"Abriendo documento…"; ArrangeHome(); Redraw(); worker->Load(path, password, document, retry);
    }
    void OpenDocument(const std::wstring& file) {
        if (file.empty()) return;
        for (int i = 0; i < static_cast<int>(tabs.size()); ++i)
            if (SameTab(tabs[i].path, file)) { ActivateTab(i); return; }
        tabs.push_back({file, {}});
        activeTab = static_cast<int>(tabs.size()) - 1;
        SaveSession(); Load(file);
    }
    void ActivateTab(int index) {
        if (index < 0 || index >= static_cast<int>(tabs.size())) return;
        if (index == activeTab && !homeActive && (pages || openingDocument)) return;
        homeActive = false;
        activeTab = index;
        SaveSession(); Load(tabs[index].path);
    }
    void CloseTab(int index) {
        if (index < 0 || index >= static_cast<int>(tabs.size())) return;
        bool wasActive = index == activeTab;
        tabs.erase(tabs.begin() + index);
        if (tabs.empty()) { activeTab = -1; homeActive = false; SaveSession(); CloseDocument(); return; }
        if (wasActive) {
            int next = std::min(index, static_cast<int>(tabs.size()) - 1);
            activeTab = next;
            SaveSession();
            if (!homeActive) Load(tabs[next].path);
        } else { if (index < activeTab) --activeTab; SaveSession(); }
        ArrangeChrome(); Redraw();
    }
    void NextTab(int delta) {
        if (tabs.empty()) return;
        if (tabs.size() == 1) { ActivateTab(0); return; }
        ActivateTab((activeTab + delta + static_cast<int>(tabs.size())) % static_cast<int>(tabs.size()));
    }
    void CloseDocument() {
        if (searchVisible) HideSearch();
        ResetDocument(L"");
        if (worker) worker->Close(document);
        SetWindowTextW(window, L"Chucao PDF Reader");
        status = L"Abrí un PDF para empezar · Ctrl+O";
        RefreshHomeRecents();
        Redraw();
    }
    void ShowHome() {
        if (tabs.empty() || homeActive) return;
        // Keep the document tabs and their saved positions; only unload the
        // current PDF and return to the recents screen represented by the
        // small home tab at the start of the tab strip.
        homeActive = true;
        CloseDocument();
        SaveSession();
        SetFocus(window);
    }
    bool TabsCheck(bool ok) {
        if (tabsTestFailed) return false;
        if (!ok) { tabsTestFailed = true; BenchmarkResult(false); return false; }
        ++tabsChecks; return true;
    }
    bool TabViewMatches(const ReadingState& expected) const {
        auto actual = CurrentReadingState();
        return actual.rotation == expected.rotation && actual.page == expected.page && actual.zoom == expected.zoom &&
            std::abs(actual.vertical - expected.vertical) < .01 && std::abs(actual.horizontal - expected.horizontal) < .01;
    }







    void ChooseFile() {
        wchar_t filename[32768]{};
        OPENFILENAMEW ofn{}; ofn.lStructSize = sizeof(ofn); ofn.hwndOwner = window;
        ofn.lpstrFilter = L"Documentos PDF\0*.pdf\0Todos los archivos\0*.*\0";
        ofn.lpstrFile = filename; ofn.nMaxFile = 32768; ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
        if (GetOpenFileNameW(&ofn)) OpenDocument(filename);
    }
    void ChangePage(int target) {
        if (!pages) return;
        target = std::max(0, std::min(pages - 1, target));
        page = target; PageStatus(); ScrollTo(std::max<std::int64_t>(0, layout.Top(target) - PageGap()));
    }
    // Parses a 1-based page number from the field. Returns the clamped target in
    // [1, pages], or 0 when the text is empty or not a whole number (cancel).
    static int ParsePageNumber(const std::wstring& text, int pages) {
        if (text.empty() || pages <= 0) return 0;
        long long value = 0;
        for (wchar_t c : text) {
            if (c < L'0' || c > L'9') return 0;
            value = value * 10 + (c - L'0');
            if (value > pages) value = pages;
        }
        return static_cast<int>(std::max(1LL, std::min<long long>(pages, value)));
    }
    RECT PageFieldRect() const { return { D(226), D(11), D(324), D(41) }; }
    RECT ZoomFieldRect() const { return { D(440), D(11), D(500), D(41) }; }
    bool PageFieldClick(int x, int y) {
        if (fullscreen || !pages) return false;
        RECT field = PageFieldRect();
        if (x < field.left || x >= field.right || y < field.top || y >= field.bottom) return false;
        ShowPageEdit(); return true;
    }
    bool ZoomFieldClick(int x, int y) {
        if (fullscreen || !pages) return false;
        RECT field = ZoomFieldRect();
        if (x < field.left || x >= field.right || y < field.top || y >= field.bottom) return false;
        ShowZoomMenu(); return true;
    }
    void ShowZoomMenu() {
        HMENU menu = CreatePopupMenu();
        if (!menu) return;
        auto add = [&](UINT id, const wchar_t* label, bool checked) {
            AppendMenuW(menu, MF_STRING | (checked ? MF_CHECKED : 0), id, label);
        };
        add(Fit, L"Ajustar al ancho\tCtrl+0", zoomMode == ZoomMode::FitWidth);
        add(FitPageCmd, L"Ajustar a la página\tCtrl+1", zoomMode == ZoomMode::FitPage);
        add(FitHeightCmd, L"Ajustar al alto\tCtrl+2", zoomMode == ZoomMode::FitHeight);
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        static constexpr int presets[] = {50, 75, 100, 125, 150, 200};
        for (int i = 0; i < 6; ++i) {
            std::wstring label = std::to_wstring(presets[i]) + L"%";
            bool checked = zoomMode == ZoomMode::Manual && static_cast<int>(std::round(zoom * 100)) == presets[i];
            add(static_cast<UINT>(ZoomPresetBase + i), label.c_str(), checked);
        }
        RECT field = ZoomFieldRect();
        POINT anchor{field.left, field.bottom + D(2)};
        ClientToScreen(window, &anchor);
        UINT chosen = TrackPopupMenuEx(menu, TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RETURNCMD | TPM_RIGHTBUTTON,
            anchor.x, anchor.y, window, nullptr);
        DestroyMenu(menu);
        if (chosen) Command(static_cast<int>(chosen));
    }
    // The page indicator is drawn by hand; clicking it reveals a numeric EDIT
    // over the field with the current page preselected.
    void ShowPageEdit() {
        if (!pages || !pageEdit) return;
        pageEditActive = true;
        SetWindowTextW(pageEdit, std::to_wstring(page + 1).c_str());
        ShowWindow(pageEdit, SW_SHOW);
        SetFocus(pageEdit);
        SendMessageW(pageEdit, EM_SETSEL, 0, -1);
    }
    void EndPageEdit(bool focusWindow) {
        if (!pageEditActive) return;
        pageEditActive = false;
        if (pageEdit) ShowWindow(pageEdit, SW_HIDE);
        if (focusWindow) SetFocus(window);
        Redraw();
    }
    void CommitPageEdit() {
        if (!pageEditActive) return;
        int target = ParsePageNumber(Text(pageEdit), pages);
        if (target > 0) ChangePage(target - 1);
        EndPageEdit(true);
    }
    void CancelPageEdit(bool focusWindow = true) { EndPageEdit(focusWindow); }
    void Search(bool backwards = false) {
        KillTimer(window, 9);
        if (!pages || searching) return;
        auto value = Text(query); if (value.empty()) { SetFocus(query); return; }
        ClearSelection(); searching = true; activeSearchQuery = value;
        if (searchTotal < 0) { status = L"Buscando…"; SetWindowTextW(findFeedback, L"Buscando…"); }
        Redraw();
        searchRevision = worker->Search(value, page, document, backwards, searchOptions);
    }
    void PrintFile() {
        if (!pages) return;
        if (printing) { Notify(L"Todavía se está imprimiendo «" + printingName + L"»."); return; }
        if (!canPrint) { Notify(L"El documento no permite imprimir con esta contraseña."); return; }
        PRINTDLGW pd{}; pd.lStructSize = sizeof(pd); pd.hwndOwner = window;
        pd.Flags = PD_RETURNDC | PD_NOSELECTION | PD_USEDEVMODECOPIESANDCOLLATE;
        pd.nMinPage = 1; pd.nMaxPage = static_cast<WORD>(std::min(pages, 65535));
        pd.nFromPage = 1; pd.nToPage = pd.nMaxPage; pd.nCopies = 1;
        if (PrintDlgW(&pd)) {
            int first = pd.Flags & PD_PAGENUMS ? pd.nFromPage - 1 : 0;
            int last = pd.Flags & PD_PAGENUMS ? pd.nToPage - 1 : pages - 1;
            if (first >= 0 && last >= first && last < pages) {
                printing = true; printingName = TabTitle(path); status = L"Preparando impresión…"; Redraw();
                worker->PrintDocument(pd.hDC, first, last, document);
            } else { DeleteDC(pd.hDC); MessageBoxW(window, L"El rango de páginas no es válido.", L"Chucao", MB_OK | MB_ICONWARNING); }
        }
        if (pd.hDevMode) GlobalFree(pd.hDevMode);
        if (pd.hDevNames) GlobalFree(pd.hDevNames);
    }
    // Zooms in or out. With an anchor point (client coordinates) the document
    // point under the anchor stays under the same pixel after the zoom; without
    // one the view keeps the existing top/center anchoring from Reflow, exactly
    // as the +/− buttons and the +/− keys always did.
    static constexpr double ZoomStep = 1.2;
    void Zoom(bool larger, int anchorX = -1, int anchorY = -1) { ZoomBy(larger ? ZoomStep : 1 / ZoomStep, anchorX, anchorY); }
    void ZoomBy(double factor, int anchorX = -1, int anchorY = -1) {
        if (!pages || !(factor > 0) || factor == 1) return;
        // Any manual zoom leaves the fit modes and uses the current effective scale.
        if (zoomMode != ZoomMode::Manual) {
            zoom = pages ? layout.Scale(page) : 0;
            zoomMode = ZoomMode::Manual;
        }
        if (!zoom) {
            auto found = cache.find(page);
            zoom = found != cache.end() ? found->second.image->scale : 1.0;
        }
        int anchorPage = -1;
        double fy = 0, fx = 0;
        int cx = 0, cy = 0;
        if (pages && anchorX >= 0) {
            cx = anchorX - ViewLeft();
            cy = anchorY - ContentTop();
            // Outside the document area there is no page under the pointer, so
            // fall back to the default top/center anchoring of Reflow.
            if (cx >= 0 && cx < ViewWidth() && cy >= 0 && cy < ViewHeight()) {
                anchorPage = layout.PageAt(scroll + cy);
                fy = (scroll + cy - layout.Top(anchorPage)) / static_cast<double>(layout.Height(anchorPage));
                fx = (cx - layout.Left(anchorPage, ViewWidth(), horizontal)) / static_cast<double>(layout.Width(anchorPage));
            }
        }
        zoom = std::max(0.25, std::min(4.0, zoom * factor));
        Reflow();
        if (anchorPage >= 0) {
            // Re-anchor: keep the same page and fractions under the pointer.
            ScrollTo(layout.Top(anchorPage) + static_cast<std::int64_t>(fy * layout.Height(anchorPage)) - cy, false);
            ScrollHorizontal(static_cast<int>(layout.Left(anchorPage, ViewWidth()) + fx * layout.Width(anchorPage) - cx));
        }
        Render();
    }
    void Command(int id) {
        if (id == About) {
            // DialogBoxParam returns -1 when the template cannot be created (for
            // example, a missing Common Controls v6 activation context). Surface
            // that instead of leaving the user with a button that does nothing.
            if (DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_ABOUT), window, AboutProc, 0) == -1)
                MessageBoxW(window, L"Chucao PDF Reader " CHUCAO_WIDE(CHUCAO_VERSION_STRING)
                    L"\n\nNo se pudo abrir el cuadro Acerca de.\n" CHUCAO_WIDE(CHUCAO_REPOSITORY),
                    L"Acerca de Chucao", MB_OK | MB_ICONINFORMATION);
            return;
        }
        if (id == OpenMenu) { ChooseFile(); return; }
        if (id == ForgetHistory) { ClearReadingHistory(); return; }
        if (id == RetryOpen) { if (ShowsOpenFailure()) { auto file = path; SetFocus(window); Load(file); } return; }
        if (id == CloseFailed) { if (ShowsOpenFailure() && PathHasTab()) { SetFocus(window); CloseTab(activeTab); } return; }
        pendingReadingState.reset();
        ++linkEpoch;
        if (id >= ZoomPresetBase && id < ZoomPresetBase + 6) {
            if (!pages) return;
            static constexpr double presets[] = {0.5, 0.75, 1.0, 1.25, 1.5, 2.0};
            zoomMode = ZoomMode::Manual;
            zoom = presets[id - ZoomPresetBase];
            Reflow(); Render();
            return;
        }
        if (id >= RecentBase && id < RecentBase + static_cast<int>(recentEntries.size())) {
            auto selectedPath = recentEntries[id - RecentBase].path; SetFocus(window); OpenDocument(selectedPath); return;
        }
        switch (id) {
        case Open: ChooseFile(); break;
        case Previous: ChangePage(page - 1); break;
        case Next: ChangePage(page + 1); break;
        case Fit: if (!pages) break; zoomMode = ZoomMode::FitWidth; zoom = 0; Reflow(); Render(); break;
        case FitPageCmd: if (!pages) break; zoomMode = ZoomMode::FitPage; zoom = 0; Reflow(); Render(); break;
        case FitHeightCmd: if (!pages) break; zoomMode = ZoomMode::FitHeight; zoom = 0; Reflow(); Render(); break;
        case Larger: case Smaller: Zoom(id == Larger); break;
        case Find: ShowSearch(); break;
        case FindNext: ShowSearch(false); Search(); break;
        case FindPrevious: ShowSearch(false); Search(true); break;
        case FindOptionsCmd: ShowSearchOptionsMenu(); break;
        case FindClose: HideSearch(); break;
        case Copy: CopySelection(); break;
        case Outline: case OutlineRail: ToggleOutline(); break;
        case NavigationModeCmd: SetSidePanelMode(SidePanelMode::Outline); break;
        case ThumbnailsCmd: SetSidePanelMode(SidePanelMode::Thumbnails); break;
        case OutlineClose: SetOutlinePinned(false); SetFocus(window); break;
        case OutlinePin:
            if (outlinePinned) { SetOutlinePinned(false); PeekOutline(); }
            else SetOutlinePinned(true);
            break;
        case RotateCmd: RotateView(); break;
        case FullscreenCmd: ToggleFullscreen(); break;
        case Print: PrintFile(); break;
        case OutlineFilterClear: ClearOutlineFilterText(); if (outlineFilter) SetFocus(outlineFilter); break;
        case Theme:
            RefreshSharedSettings();
            if (DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_SETTINGS), window, SettingsProc, reinterpret_cast<LPARAM>(this)) == -1)
                MessageBoxW(window, L"No se pudieron abrir las opciones. Reiniciá Chucao e intentá de nuevo.",
                    L"Chucao", MB_OK | MB_ICONWARNING);
            else SetFocus(window);
            break;
        case NewTabCmd: ChooseFile(); break;
        case CloseTabCmd:
            // The home view behaves like a closable tab: Ctrl+W returns to the
            // last document instead of deleting a document tab.
            if (homeActive) {
                if (activeTab >= 0 && activeTab < static_cast<int>(tabs.size())) ActivateTab(activeTab);
            } else CloseTab(activeTab);
            break;
        case NextTabCmd: NextTab(1); break;
        case PrevTabCmd: NextTab(-1); break;
        }
    }
    void Receive(std::unique_ptr<Result> result) {
        if (result->kind == Result::Printed) {
            // Printing goes on while another tab is open: always report how it ended.
            printing = false;
            Notify(result->document == document || printingName.empty() ? result->message : printingName + L": " + result->message,
                result->message != std::wstring(PrintedMessage));
            if (passwordTest && passwordStage == 10) {
                if (result->message != L"El documento no permite imprimir con esta contraseña.") BenchmarkResult(false);
                else { ++passwordChecks; passwordStage = 11; BenchmarkResult(true); }
            }
            return;
        }
        if (result->document != document) return;
        if (result->rotation != rotation && (result->kind == Result::Image || result->kind == Result::Detail || result->kind == Result::Search ||
            result->kind == Result::SearchHighlights || result->kind == Result::Thumbnail ||
            result->kind == Result::Geometry || result->kind == Result::LinksReady ||
            result->kind == Result::LinkFollowed || result->kind == Result::OutlineFollowed)) return;
        if (result->kind == Result::Failure && result->revision && result->revision != revision) return;
        switch (result->kind) {
        case Result::Opened:
            openingDocument = false;
            canCopy = result->copyAllowed; canPrint = result->printAllowed;
            openedMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
            pages = result->pages; layout.Reset(pages); ArrangeHome();
            if (rapidTest) rapidPages = result->pages;
            pendingReadingState = SessionTabView();
            if (!pendingReadingState && ConfigureReadingState()) pendingReadingState = ReadingStateStore(readingStateFile).Find(path, pages);
            readingStateFound = pendingReadingState.has_value();
            if (pendingReadingState) ApplyReadingState(*pendingReadingState);
            else {
                zoomMode = ZoomMode::TwoThirds;
                layout.Rebuild(ViewWidth(), ViewHeight(), zoom, zoomMode, PageGap());
                ScrollTo(0, false);
            }
            if (testRotation) { SetViewRotation(testRotation); Reflow(); }
            SetWindowTextW(window, (L"Chucao — " + path.substr(path.find_last_of(L"\\/") + 1)).c_str()); PageStatus();
            // Resolve the outline before requesting the first page. The worker is
            // single-threaded, so queueing LoadOutline first guarantees the panel
            // is pinned before the first bitmap is rendered; for documents with
            // bookmarks the index is visible from the start instead of appearing
            // after page 1. With auto-show disabled the page can render at once.
            if (!outlineAutoShow) Render();
            RequestOutline();
            if (outlineAutoShow && !outlinePending) Render();
            break;
        case Result::OutlineReady:
            outlinePending = false; outlineLoaded = true; outline = std::move(result->outline); PopulateOutline();
            if (outlineAutoShow) { outlinePinned = !outline.entries.empty(); outlinePeek = false; }
            ArrangeChrome(); Render();
            if (!result->message.empty()) { status = result->message; Redraw(); }
            if (outlineFilterTest) CheckOutlineFilter();
            else if (interfaceTest) CheckInterface();
            else if (outlineTest) CheckOutline();
            break;
        case Result::LinksReady: {
            pendingLinks.erase(result->page); pageLinks[result->page] = std::move(result->links);
            if (pageLinks.size() > 16) {
                auto victim = pageLinks.begin();
                for (auto i = pageLinks.begin(); i != pageLinks.end(); ++i) if (std::abs(i->first - page) > std::abs(victim->first - page)) victim = i;
                pageLinks.erase(victim);
            }
            POINT screen{}; GetCursorPos(&screen); POINT pointer = screen; ScreenToClient(window, &pointer); TextPoint point;
            // Update only our cursor, without activating or moving any window.
            if (!dragging && WindowFromPoint(screen) == window && PointOnPage(pointer.x, pointer.y, point))
                SetCursor(LoadCursor(nullptr, LinkAt(point) ? IDC_HAND : IDC_IBEAM));
            CheckLinks(Result::LinksReady);
            break;
        }
        case Result::OutlineFollowed:
        case Result::LinkFollowed:
            if (result->revision != linkEpoch || selected || dragging) break;
            if (result->linkTarget.page >= 0) {
                int anchor = layout.PageAt(scroll);
                if (linkHistory.size() == 64) linkHistory.erase(linkHistory.begin());
                linkHistory.push_back({anchor, (scroll - layout.Top(anchor)) / static_cast<double>(layout.Height(anchor)),
                    (ViewWidth() / 2.0 - layout.Left(anchor, ViewWidth(), horizontal)) / layout.Width(anchor), zoom, zoomMode});
                auto target = result->linkTarget;
                if (target.coordinates.valid) pageCoordinates[target.page] = target.coordinates;
                ClearSelection(); layout.Learn(target.page, target.width, target.height);
                // A chapter in the outline is a navigation shortcut, not a request
                // to change the reading scale: keep the user's zoom and fit mode.
                // Internal page links still honor the destination's view/zoom.
                if (result->kind == Result::LinkFollowed) {
                    double currentScale = zoomMode == ZoomMode::TwoThirds ? layout.Scale(anchor) : zoom;
                    zoom = DestinationZoom(target, ViewWidth(), ViewHeight(), currentScale, D(48));
                    zoomMode = ZoomMode::Manual;
                }
                Reflow();
                // A retained axis still navigates to the target page. Use the old
                // PDF coordinate transformed onto that page, not the old global scroll.
                if (target.retainedPosition || !target.preserveY)
                    ScrollTo(layout.Top(target.page) + static_cast<std::int64_t>(target.y * layout.Height(target.page)) - PageGap());
                // Whole-width modes center the page; rectangles and vertical fits anchor on their left edge.
                bool centered = target.view == PDFDEST_VIEW_FIT || target.view == PDFDEST_VIEW_FITB || target.view == PDFDEST_VIEW_FITBH;
                if (target.retainedPosition || !target.preserveX)
                    ScrollHorizontal(static_cast<int>(layout.Left(target.page, ViewWidth()) +
                        (centered ? layout.Width(target.page) / 2.0 - ViewWidth() / 2.0 : target.x * layout.Width(target.page) - PageGap())), true);
                PageStatus();
            } else if (!result->message.empty()) Notify(result->message);
            else if (!result->linkTarget.webUrl.empty()) OpenWebLink(result->linkTarget.webUrl);
            else if (result->linkTarget.hit) {
                Notify(result->kind == Result::OutlineFollowed ? L"No se pudo acceder al destino de esta entrada del índice." :
                    L"Este enlace no es compatible. Se admiten destinos internos y direcciones HTTP/HTTPS.");
            }
            if (result->kind == Result::OutlineFollowed) CheckOutlineNavigation(result->linkTarget);
            else CheckLinks(Result::LinkFollowed, result->linkTarget);
            break;
        case Result::Image:
            // A completed bitmap from the same zoom/width is useful even if the
            // scroll position has changed since it was queued.
            if (result->viewVersion != viewVersion) return;
            {
                int index = result->page;
                if (result->coordinates.valid) pageCoordinates[index] = result->coordinates;
                double renderMilliseconds = result->milliseconds;
                layout.Learn(index, result->pageWidth, result->pageHeight);
                if (pendingReadingState) {
                    ApplyReadingState(*pendingReadingState);
                    if (index == pendingReadingState->page) pendingReadingState.reset();
                } else Reflow();
                auto& entry = cache[index];
                if (entry.image) cacheBytes -= entry.image->pixels.size();
                cacheBytes += result->pixels.size(); entry = {std::move(result), viewVersion, ++useClock};
                if (!pendingReadingState) viewReady = true;
                loadingFailed = false; failedPages.erase(index);
                ScrollTo(scroll, false); TrimCache(); Render();
                if (startupTest && startupStage == 0) {
                    startupStage = 1; startupPage = index; startupRenderMs = renderMilliseconds;
                    startupBitmapMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
                    ComposeFrame();
                    startupComposeMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
                    BenchmarkResult(true);
                }
                else if (rapidTest) {
                    // A late result from the first document must not replace the second.
                    int before = pages;
                    auto stale = std::make_unique<Result>(); stale->kind = Result::Opened;
                    stale->document = document - 1; stale->pages = 9999;
                    Receive(std::move(stale));
                    BenchmarkResult(pages == before && pages == rapidPages && rapidPages > 0);
                }
                else if (sessionTest) CheckSessionImage();
                else if (tabsTest) CheckTabsImage();
                else if (thumbnailStressTest) CheckThumbnailStress();
                else if (fitTest) CheckFit();
                else if (largePageTest) CheckLargePage();
                else if (textTest) CheckText(Result::Image);
                else if (navigationTest) { PostMessageW(window, WM_TIMER, 3, 0); }
                else if (interfaceTest) { /* Wait for the outline and search diagnostics. */ }
                else if (outlineTest) { if (!outlineWindow) ToggleOutline(); }
                else if (linksTest) CheckLinks(Result::Image);
                else if (passwordTest) CheckPasswordImage();
                else if (readingStateTest) CheckReadingState();
                else if (recentTest) CheckRecents();
                else BenchmarkResult(true);
            }
            break;
        case Result::Password: {
            if (tabsTest) { CheckTabsPassword(result->message); break; }
            if (readingStateTest) {
                if (++stateAuthenticationAttempts > 1) { BenchmarkResult(false); break; }
                PasswordScript script; script.value = L"Chucao-test";
                std::wstring password; EraseSecretOnExit<wchar_t> wipe{password};
                if (!PasswordDialog(window, password, result->message, font, &script) || !script.verified) { BenchmarkResult(false); break; }
                ++readingStateChecks; Load(path, password, true); break;
            }
            if (passwordTest) { TestPasswordPrompt(result->message); break; }
            if (!benchmarkReport.empty()) { BenchmarkResult(false); break; }
            std::wstring password;
            if (PasswordDialog(window, password, result->message, font)) Load(path, password, true);
            else CancelPasswordOpen();
            if (!password.empty()) SecureZeroMemory(&password[0], password.size() * sizeof(wchar_t));
            break;
        }
        case Result::Search:
            if (result->revision != searchRevision) break;
            searching = false;
            if (!searchVisible && !textTest) break;
            if (result->text != Text(query)) break;
            searchBoxes.clear(); searchPage = -1;
            if (result->match >= 0) {
                layout.Learn(result->page, result->pageWidth, result->pageHeight); Reflow();
                searchPage = result->page; searchMatch = result->match; searchBoxes = std::move(result->boxes);
                double top = searchBoxes.empty() ? 0 : searchBoxes.front().top;
                ScrollTo(layout.Top(searchPage) + static_cast<std::int64_t>(top * layout.Height(searchPage)) - ViewHeight() / 3);
                if (!searchBoxes.empty()) ScrollHorizontal(static_cast<int>(layout.Left(searchPage, ViewWidth()) + searchBoxes.front().left * layout.Width(searchPage) - ViewWidth() / 3.0), true);
                status = L"Coincidencia en página " + std::to_wstring(result->page + 1) + L". F3: siguiente.";
                UpdateSearchFeedback();
                if (worker) worker->CountMatches(result->text, searchOptions, document, searchRevision, searchPage, searchMatch);
                if (searchOptions.highlightAll) RequestSearchHighlights();
            } else {
                bool failed = !result->message.empty(); // Not the same as finding nothing.
                searchTotal = failed ? -1 : 0; searchOrdinal = 0; searchCountComplete = !failed;
                searchHighlights.clear(); pendingSearchHighlights.clear();
                status = failed ? result->message : L"No se encontró el texto.";
                SetWindowTextW(findFeedback, failed ? L"" : L"Sin resultados");
            }
            Redraw(); CheckText(Result::Search); if (interfaceTest) CheckInterface(true); break;
        case Result::SearchCount:
            if ((!searchVisible && !textTest) || result->revision != searchRevision || result->text != activeSearchQuery) break;
            searchTotal = result->match; searchOrdinal = result->ordinal; searchCountComplete = result->complete;
            UpdateSearchFeedback(); Redraw(); if (interfaceTest) CheckInterface(true); break;
        case Result::SearchHighlights:
            if (!searchVisible || !searchOptions.highlightAll || result->revision != searchRevision || result->text != activeSearchQuery) break;
            pendingSearchHighlights.erase(result->page);
            searchHighlights[result->page] = std::move(result->boxes);
            if (searchHighlights.size() > 24) {
                auto victim = searchHighlights.begin();
                for (auto it = searchHighlights.begin(); it != searchHighlights.end(); ++it)
                    if (std::abs(it->first - page) > std::abs(victim->first - page)) victim = it;
                searchHighlights.erase(victim);
            }
            Redraw(); if (interfaceTest) CheckInterface(true); break;
        case Result::Thumbnail: {
            if (result->revision != thumbRevision) break;
            int index = result->page;
            pendingThumbs.erase(index);
            auto& entry = thumbCache[index];
            if (entry.image) thumbCacheBytes -= entry.image->pixels.size();
            thumbCacheBytes += result->pixels.size();
            entry = {std::move(result), ++thumbClock};
            if (thumbnailView) {
                RECT rc{}; GetClientRect(thumbnailView, &rc);
                int cell = ThumbCellHeight();
                int first = std::max(0, thumbScroll / cell);
                int last = std::min(pages - 1, (thumbScroll + static_cast<int>(rc.bottom)) / cell);
                TrimThumbCache(first, last);
                InvalidateRect(thumbnailView, nullptr, FALSE);
            }
            if (interfaceTest) CheckInterface(false, true);
            if (thumbnailStressTest) CheckThumbnailStress();
            break;
        }
        case Result::Geometry: {
            pendingText.erase(result->page);
            textPages[result->page] = std::move(result->boxes);
            textPageChars[result->page] = std::move(result->chars);
            auto pageBytes = [&](int p) {
                size_t n = 0;
                auto b = textPages.find(p); if (b != textPages.end()) n += b->second.size() * sizeof(TextBox);
                auto c = textPageChars.find(p); if (c != textPageChars.end()) n += c->second.size() * sizeof(unsigned int);
                return n;
            };
            size_t bytes = 0; for (const auto& item : textPages) bytes += pageBytes(item.first);
            while (bytes > 16u * 1024u * 1024u) {
                auto victim = textPages.end(); int distance = -1;
                for (auto i = textPages.begin(); i != textPages.end(); ++i) {
                    if (i->first == selectionStart.page || i->first == selectionEnd.page) continue;
                    if (std::abs(i->first - page) > distance) { victim = i; distance = std::abs(i->first - page); }
                }
                if (victim == textPages.end()) break;
                bytes -= pageBytes(victim->first);
                textPageChars.erase(victim->first);
                textPages.erase(victim);
            }
            if (!result->message.empty()) status = result->message;
            if (pendingMultiClick.active && pendingMultiClick.page == result->page)
                ApplyMultiClick(pendingMultiClick.page, pendingMultiClick.x, pendingMultiClick.y, pendingMultiClick.level);
            if (dragging || selected) { NeedText(selectionStart.page); NeedText(selectionEnd.page); }
            if (copyWhenReady) CopySelection();
            Redraw(); CheckText(Result::Geometry); break;
        }
        case Result::Copied:
            if (result->revision != selectionRevision) break;
            if (passwordTest && passwordStage == 9) {
                if (!result->text.empty() || result->message != L"El documento no permite copiar texto con esta contraseña.") { BenchmarkResult(false); break; }
                ++passwordChecks;
                PrintFile();
                if (printing || status != L"El documento no permite imprimir con esta contraseña." || notice != status) { BenchmarkResult(false); break; }
                SaveTestImage(benchmarkReport + L".notice.bmp", window);
                { HDC dc = GetDC(window); RECT box = NoticeRect(dc); ReleaseDC(window, dc);
                  if (!NoticeClick(box.left + 1, box.top + 1) || !notice.empty()) { BenchmarkResult(false); break; } }
                ++passwordChecks; passwordStage = 10; worker->PrintDocument(nullptr, 0, 0, document); break;
            }
            if (textTest) { if (!result->message.empty()) BenchmarkResult(false); else CheckText(Result::Copied, result->text); break; }
            if (!result->message.empty()) Notify(result->message);
            else SetClipboardText(result->text);
            break;
        case Result::Detail:
            if (result->viewVersion != viewVersion || !layout.Oversize(result->page)) break;
            if (result->pixels.empty()) { status = result->message; Redraw(); break; }
            {
                int index = result->page;
                // A newer region may already be on its way; do not ask for it twice.
                auto pending = pendingDetails.find(index);
                if (pending != pendingDetails.end() && result->region.Contains(pending->second)) pendingDetails.erase(pending);
                details[index] = {std::move(result), viewVersion};
                Render(); Redraw();
                if (largePageTest) CheckLargePage();
            }
            break;
        case Result::Failure: {
            openingDocument = false;
            // A damaged page says nothing about the rest of the document.
            if (result->revision) failedPages.insert(result->page); else loadingFailed = true;
            if (pages) { status = TabTitle(path) + L": " + result->message; Redraw(); }
            else ShowOpenFailure(L"No se pudo abrir el documento", result->message);
            if (tabsTest) CheckTabsFailure();
            else if (recentTest && recentStep == 2 && path == recentMissing) {
                RefreshHomeRecents();
                bool retained = false;
                for (const auto& entry : recentEntries) if (entry.path == recentMissing) retained = true;

                if (!retained) { BenchmarkResult(false); break; }
                ++recentChecks; recentStep = 3; OpenRecentForTest(recentOther);
            } else BenchmarkResult(false);
            break;
        }
        case Result::Closed:
            if (tabsTest) CheckTabsClosed();
            break;
        }
    }
    void ComputeTabs(const RECT& rc) {
        tabLayout.clear();
        visibleTabIndices.clear();
        homeTabBounds = {};
        overflowTabBounds = {};
        if (fullscreen || tabs.empty()) return;
        int height = TabBarHeight(), x = D(8), gap = D(4), closeW = D(26);
        int homeW = D(30), overflowW = D(30);
        int count = static_cast<int>(tabs.size());
        int available = std::max(0, static_cast<int>(rc.right) - D(16) - homeW);
        int tabW = std::max(D(56), std::min(D(220), (available - gap * count) / count));
        int maxVisible = std::max(0, (available + gap) / (tabW + gap));
        bool overflow = maxVisible < count;
        if (overflow) {
            int availableWithOverflow = std::max(0, available - overflowW - gap);
            tabW = std::max(D(56), std::min(D(220), (availableWithOverflow - gap * std::max(1, maxVisible)) / std::max(1, maxVisible)));
            maxVisible = std::max(0, (availableWithOverflow + gap) / (tabW + gap));
        }
        int visibleCount = std::min(count, maxVisible);
        for (int i = 0; i < visibleCount; ++i) visibleTabIndices.push_back(i);
        // Keep the active tab visible even when tabs overflow by placing it in the last visible slot.
        if (overflow && visibleCount > 0 && activeTab >= visibleCount && activeTab < count)
            visibleTabIndices.back() = activeTab;
        for (int i = 0; i < visibleCount; ++i) {
            TabLayout t;
            t.bounds = {x, BarPixels() + D(3), x + tabW, BarPixels() + height - D(2)};
            t.close = {t.bounds.right - closeW, t.bounds.top + D(3), t.bounds.right - D(6), t.bounds.bottom - D(3)};
            tabLayout.push_back(t);
            x += tabW + gap;
        }
        if (overflow) {
            overflowTabBounds = {x, BarPixels() + D(3), std::min<int>(x + overflowW, static_cast<int>(rc.right) - D(8) - homeW - gap), BarPixels() + height - D(2)};
            x = overflowTabBounds.right + gap;
        }
        homeTabBounds = {x, BarPixels() + D(3), std::min<int>(x + homeW, static_cast<int>(rc.right) - D(8)), BarPixels() + height - D(2)};
    }
    bool HomeTabHitTest(int x, int y) {
        if (tabs.empty()) return false;
        RECT rc{}; GetClientRect(window, &rc); ComputeTabs(rc);
        return x >= homeTabBounds.left && x < homeTabBounds.right &&
            y >= homeTabBounds.top && y < homeTabBounds.bottom;
    }
    bool OverflowTabHitTest(int x, int y) {
        if (tabs.empty()) return false;
        RECT rc{}; GetClientRect(window, &rc); ComputeTabs(rc);
        return overflowTabBounds.right > overflowTabBounds.left &&
            x >= overflowTabBounds.left && x < overflowTabBounds.right &&
            y >= overflowTabBounds.top && y < overflowTabBounds.bottom;
    }
    int TabHitTest(int x, int y, bool& close) {
        close = false;
        if (tabs.empty()) return -1;
        RECT rc{}; GetClientRect(window, &rc);
        ComputeTabs(rc);
        for (size_t i = 0; i < tabLayout.size(); ++i) {
            const auto& t = tabLayout[i];
            if (x >= t.bounds.left && x < t.bounds.right && y >= t.bounds.top && y < t.bounds.bottom) {
                close = x >= t.close.left;
                return visibleTabIndices[i];
            }
        }
        return -1;
    }
    void ShowTabOverflowMenu() {
        if (tabs.empty()) return;
        HMENU menu = CreatePopupMenu();
        if (!menu) return;
        for (size_t i = 0; i < tabs.size(); ++i) {
            bool visible = std::find(visibleTabIndices.begin(), visibleTabIndices.end(), static_cast<int>(i)) != visibleTabIndices.end();
            if (visible) continue;
            auto title = TabTitle(tabs[i].path);
            UINT flags = MF_STRING | (!homeActive && static_cast<int>(i) == activeTab ? MF_CHECKED : 0);
            AppendMenuW(menu, flags, static_cast<UINT_PTR>(i + 1), title.c_str());
        }
        if (GetMenuItemCount(menu) == 0) { DestroyMenu(menu); return; }
        POINT anchor{overflowTabBounds.left, overflowTabBounds.bottom + D(2)};
        ClientToScreen(window, &anchor);
        UINT chosen = TrackPopupMenuEx(menu, TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RETURNCMD | TPM_RIGHTBUTTON,
            anchor.x, anchor.y, window, nullptr);
        DestroyMenu(menu);
        if (chosen > 0 && chosen <= tabs.size()) ActivateTab(static_cast<int>(chosen - 1));
    }
    bool TabClick(int x, int y) {
        if (HomeTabHitTest(x, y)) { ShowHome(); return true; }
        if (OverflowTabHitTest(x, y)) { ShowTabOverflowMenu(); return true; }
        if (tabs.empty()) return false;
        bool close = false;
        int index = TabHitTest(x, y, close);
        if (index < 0) return false;
        if (close) CloseTab(index);
        else ActivateTab(index);
        return true;
    }
    void DrawTabs(HDC dc, const RECT& rc) {
        if (tabs.empty()) return;
        ComputeTabs(rc);
        SetBkMode(dc, TRANSPARENT);
        // Mini '+' tab at the end of the strip to return to the recents screen.
        COLORREF homeFill = homeActive ? UiTheme().canvas : hoverHomeTab ? UiTheme().hover : UiTheme().bar;
        UiRoundRect(dc, homeTabBounds, homeFill, UiTheme().line, D(8));
        if (homeActive) {
            RECT underline{homeTabBounds.left + D(6), homeTabBounds.bottom - D(2), homeTabBounds.right - D(6), homeTabBounds.bottom - D(1)};
            SetDCBrushColor(dc, UiTheme().accent);
            FillRect(dc, &underline, reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        }
        SelectObject(dc, strongFont); SetTextColor(dc, homeActive ? UiTheme().ink : UiTheme().muted);
        RECT plus = homeTabBounds;
        DrawTextW(dc, L"+", -1, &plus, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        if (overflowTabBounds.right > overflowTabBounds.left) {
            COLORREF overflowFill = hoverOverflowTab ? UiTheme().hover : UiTheme().bar;
            UiRoundRect(dc, overflowTabBounds, overflowFill, UiTheme().line, D(8));
            SelectObject(dc, strongFont); SetTextColor(dc, UiTheme().muted);
            RECT arrow = overflowTabBounds;
            DrawTextW(dc, L"▾", -1, &arrow, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        }
        SelectObject(dc, font);
        for (size_t i = 0; i < tabLayout.size(); ++i) {
            const auto& t = tabLayout[i];
            int tabIndex = visibleTabIndices[i];
            bool active = !homeActive && tabIndex == activeTab;
            bool hovered = tabIndex == hoverTab;
            COLORREF fill = active ? UiTheme().canvas : hovered ? UiTheme().hover : UiTheme().bar;
            UiRoundRect(dc, t.bounds, fill, UiTheme().line, D(8));
            if (active) {
                RECT underline{t.bounds.left + D(6), t.bounds.bottom - D(2), t.bounds.right - D(6), t.bounds.bottom - D(1)};
                SetDCBrushColor(dc, UiTheme().accent);
                FillRect(dc, &underline, reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
            }
            SetTextColor(dc, active ? UiTheme().ink : UiTheme().muted);
            RECT text{t.bounds.left + D(10), t.bounds.top, t.close.left - D(4), t.bounds.bottom};
            auto title = TabTitle(tabs[tabIndex].path);
            DrawTextW(dc, title.c_str(), -1, &text, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
            // Small close cross with GDI+ so it stays crisp at every DPI.
            Gdiplus::Graphics graphics(dc);
            if (graphics.GetLastStatus() == Gdiplus::Ok) {
                graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
                float scale = static_cast<float>(dpi) / 96.0f;
                Gdiplus::Pen pen(UiDraw::Color(hovered && hoverTabClose ? UiTheme().accent : UiTheme().muted),
                    std::max(1.4f, 1.6f * scale));
                pen.SetLineCap(Gdiplus::LineCapRound, Gdiplus::LineCapRound, Gdiplus::DashCapRound);
                float cx = (t.close.left + t.close.right) / 2.0f, cy = (t.close.top + t.close.bottom) / 2.0f;
                float r = std::min(4.0f * scale, (t.close.right - t.close.left) / 2.0f);
                graphics.DrawLine(&pen, cx - r, cy - r, cx + r, cy + r);
                graphics.DrawLine(&pen, cx - r, cy + r, cx + r, cy - r);
            }
        }
    }
    RECT LoadingCardRect() const {
        int width = ViewWidth(), height = ViewHeight();
        int cardWidth = std::min(D(400), std::max(D(220), width - D(48)));
        int cardHeight = D(154);
        int cx = ViewLeft() + width / 2, cy = ContentTop() + height / 2;
        return {cx - cardWidth / 2, cy - cardHeight / 2, cx + cardWidth / 2, cy + cardHeight / 2};
    }
    void DrawLoading(HDC dc) {
        int width = ViewWidth(), height = ViewHeight();
        if (width < D(160) || height < D(100)) return;
        RECT card = LoadingCardRect();
        int cx = (card.left + card.right) / 2;
        UiRoundRect(dc, card, UiTheme().bar, UiTheme().line, D(16));
        float scale = static_cast<float>(dpi) / 96.0f;
        float size = static_cast<float>(D(34));
        float sx = cx - size / 2, sy = static_cast<float>(card.top + D(22));
        Gdiplus::Graphics graphics(dc);
        if (graphics.GetLastStatus() == Gdiplus::Ok) {
            graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            float penWidth = std::max(2.0f, 3.0f * scale);
            Gdiplus::Pen track(UiDraw::Color(UiTheme().line), penWidth);
            graphics.DrawEllipse(&track, sx, sy, size, size);
            Gdiplus::Pen arc(UiDraw::Color(UiTheme().accent), penWidth);
            arc.SetStartCap(Gdiplus::LineCapRound);
            arc.SetEndCap(Gdiplus::LineCapRound);
            graphics.DrawArc(&arc, sx, sy, size, size, static_cast<float>(spinAngle), 110.0f);
        }
        SetBkMode(dc, TRANSPARENT);
        SelectObject(dc, strongFont); SetTextColor(dc, UiTheme().ink);
        auto title = pages > 0 ? L"Cargando la primera página…" : L"Abriendo documento…";
        RECT titleRect{card.left + D(18), card.top + D(66), card.right - D(18), card.top + D(92)};
        DrawTextW(dc, title, -1, &titleRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        SelectObject(dc, font); SetTextColor(dc, UiTheme().muted);
        auto name = TabTitle(path);
        RECT nameRect{card.left + D(18), card.top + D(94), card.right - D(18), card.top + D(122)};
        DrawTextW(dc, name.c_str(), -1, &nameRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
    void DrawWarningSign(HDC dc, int centerX, int top, int size) {
        Gdiplus::Graphics graphics(dc);
        if (graphics.GetLastStatus() != Gdiplus::Ok) return;
        graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        auto color = UiDraw::Color(UsingHighContrast() ? UiTheme().accent : UiDark() ? RGB(245, 179, 66) : RGB(180, 95, 6));
        float s = static_cast<float>(size), x = static_cast<float>(centerX), y = static_cast<float>(top), width = std::max(1.6f, s / 13);
        Gdiplus::Pen pen(color, width); pen.SetLineJoin(Gdiplus::LineJoinRound);
        Gdiplus::PointF corners[] = {{x, y + s * .08f}, {x + s * .48f, y + s * .9f}, {x - s * .48f, y + s * .9f}};
        graphics.DrawPolygon(&pen, corners, 3);
        pen.SetLineCap(Gdiplus::LineCapRound, Gdiplus::LineCapRound, Gdiplus::DashCapRound);
        graphics.DrawLine(&pen, x, y + s * .38f, x, y + s * .6f);
        Gdiplus::SolidBrush dot(color); graphics.FillEllipse(&dot, x - width * .65f, y + s * .71f, width * 1.3f, width * 1.3f);
    }
    void DrawOpenFailure(HDC dc) {
        RECT card = OpenFailureRect();
        UiRoundRect(dc, card, UiTheme().canvas, UiTheme().line, D(16));
        DrawWarningSign(dc, (card.left + card.right) / 2, card.top + D(16), D(38));
        SetBkMode(dc, TRANSPARENT);
        int left = card.left + D(24), right = card.right - D(24);
        SelectObject(dc, strongFont); SetTextColor(dc, UiTheme().ink);
        RECT title{left, card.top + D(62), right, card.top + D(86)};
        DrawTextW(dc, openFailureTitle.c_str(), -1, &title, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        SelectObject(dc, font);
        RECT reason{left, card.top + D(90), right, card.top + D(130)};
        DrawTextW(dc, openFailure.c_str(), -1, &reason, DT_CENTER | DT_WORDBREAK | DT_END_ELLIPSIS | DT_NOPREFIX);
        SetTextColor(dc, UiTheme().muted);
        RECT file{left, card.top + D(134), right, card.top + D(158)};
        DrawTextW(dc, path.c_str(), -1, &file, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_PATH_ELLIPSIS | DT_NOPREFIX);
    }
    // Empty when there is nothing to show. The text wraps, so its height varies.
    RECT NoticeRect(HDC dc, RECT* textArea = nullptr) const {
        if (notice.empty()) return {};
        int available = std::min(D(620), ViewWidth() - D(32)), icon = noticeWarning ? D(30) : 0;
        RECT text{0, 0, std::max(D(60), available - D(32) - icon), 0};
        auto old = SelectObject(dc, font);
        DrawTextW(dc, notice.c_str(), -1, &text, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
        SelectObject(dc, old);
        int width = text.right + D(32) + icon, height = text.bottom + D(24);
        int left = ViewLeft() + (ViewWidth() - width) / 2, top = ContentTop() + D(12);
        if (textArea) *textArea = {left + D(16) + icon, top + D(12), left + width - D(16), top + height - D(12)};
        return {left, top, left + width, top + height};
    }
    bool NoticeClick(int x, int y) {
        if (notice.empty()) return false;
        HDC dc = GetDC(window); RECT box = NoticeRect(dc); ReleaseDC(window, dc);
        if (!PtInRect(&box, {x, y})) return false;
        DismissNotice(); return true;
    }
    void DrawNotice(HDC dc) {
        RECT text{}, box = NoticeRect(dc, &text);
        UiRoundRect(dc, box, UiTheme().bar, UiTheme().accent, D(10));
        if (noticeWarning) DrawWarningSign(dc, box.left + D(26), (box.top + box.bottom - D(20)) / 2, D(20));
        SelectObject(dc, font); SetBkMode(dc, TRANSPARENT); SetTextColor(dc, UiTheme().ink);
        DrawTextW(dc, notice.c_str(), -1, &text, DT_WORDBREAK | DT_NOPREFIX);
    }
    void Draw(HDC target, RECT rc, RECT dirty) {
        int surfaceWidth = std::max<LONG>(1, rc.right), surfaceHeight = std::max<LONG>(1, rc.bottom);
        if (!backBitmap || backWidth != surfaceWidth || backHeight != surfaceHeight) {
            if (backDC) { DeleteDC(backDC); backDC = nullptr; }
            if (backBitmap) { DeleteObject(backBitmap); backBitmap = nullptr; }
            backDC = CreateCompatibleDC(target);
            if (!backDC) return;
            backBitmap = CreateCompatibleBitmap(target, surfaceWidth, surfaceHeight);
            backWidth = surfaceWidth; backHeight = surfaceHeight;
            dirty = rc;
            if (backBitmap) SelectObject(backDC, backBitmap);
        }
        if (!backBitmap) return;
        HDC dc = backDC;
        int savedClip = SaveDC(dc);
        IntersectClipRect(dc, dirty.left, dirty.top, dirty.right, dirty.bottom);
        HBRUSH background = CreateSolidBrush(UiTheme().canvas); FillRect(dc, &rc, background); DeleteObject(background);
        SetDCBrushColor(dc, UiTheme().bar);
        RECT bar{0, 0, rc.right, BarPixels()}; FillRect(dc, &bar, reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        SelectObject(dc, font); SetBkMode(dc, TRANSPARENT); SetTextColor(dc, UiTheme().muted);
        bool loading = IsLoading();
        if (pages) {
            IntersectClipRect(dc, ViewLeft(), ContentTop(), rc.right, ContentTop() + ViewHeight());
            int first = layout.PageAt(scroll), last = layout.PageAt(scroll + ViewHeight());
            SetStretchBltMode(dc, COLORONCOLOR); // Quick preview while a new zoom is rendered.
            for (int i = first; i <= last; ++i) {
                int width = layout.Width(i), height = layout.Height(i);
                int x = ViewLeft() + layout.Left(i, ViewWidth(), horizontal);
                int y = ContentTop() + static_cast<int>(layout.Top(i) - scroll);
                RECT sheet{x, y, x + width, y + height};
                RECT shadow{x + D(2), y + D(3), x + width + D(2), y + height + D(3)};
                SetDCBrushColor(dc, UiTheme().shadow); FillRect(dc, &shadow, reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
                SetDCBrushColor(dc, UiTheme().sheet); FillRect(dc, &sheet, reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
                auto found = cache.find(i);
                if (found != cache.end()) {
                    const auto& image = found->second.image;
                    BITMAPINFO info{}; info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
                    info.bmiHeader.biWidth = image->width; info.bmiHeader.biHeight = -image->height;
                    info.bmiHeader.biPlanes = 1; info.bmiHeader.biBitCount = 32; info.bmiHeader.biCompression = BI_RGB;
                    StretchDIBits(dc, x, y, width, height, 0, 0, image->width, image->height, image->pixels.data(), &info, DIB_RGB_COLORS, SRCCOPY);
                    auto detail = details.find(i);
                    if (detail != details.end() && layout.Oversize(i)) {
                        // Exact at the current zoom; scaled for an instant after changing it.
                        const auto& sharp = *detail->second.image;
                        auto across = [&](int value) { return x + static_cast<int>(static_cast<std::int64_t>(value) * width / sharp.fullWidth); };
                        auto down = [&](int value) { return y + static_cast<int>(static_cast<std::int64_t>(value) * height / sharp.fullHeight); };
                        int left = across(sharp.region.left), top = down(sharp.region.top);
                        info.bmiHeader.biWidth = sharp.width; info.bmiHeader.biHeight = -sharp.height;
                        StretchDIBits(dc, left, top, across(sharp.region.left + sharp.width) - left, down(sharp.region.top + sharp.height) - top,
                            0, 0, sharp.width, sharp.height, sharp.pixels.data(), &info, DIB_RGB_COLORS, SRCCOPY);
                    }
                    Endpoint selectionFirst, selectionLast;
                    auto text = textPages.find(i);
                    bool selectingHere = text != textPages.end() && SelectionRange(selectionFirst, selectionLast) && i >= selectionFirst.page && i <= selectionLast.page;
                    if (searchVisible && searchOptions.highlightAll && !selectingHere) {
                        auto hl = searchHighlights.find(i);
                        if (hl != searchHighlights.end()) Highlight(dc, x, y, width, height, hl->second, RGB(255, 232, 128));
                    }
                    if (i == searchPage && !selectingHere) Highlight(dc, x, y, width, height, searchBoxes, RGB(255, 193, 24));
                    if (selectingHere) {
                        int firstChar = i == selectionFirst.page ? selectionFirst.character : 0;
                        int lastChar = i == selectionLast.page ? selectionLast.character : static_cast<int>(text->second.size()) - 1;
                        Highlight(dc, x, y, width, height, SelectionBoxes(text->second, firstChar, lastChar), RGB(65, 130, 245));
                    }
                } else {
                    auto label = loadingFailed || failedPages.count(i) ? L"No se pudo cargar la página" :
                        L"Página " + std::to_wstring(i + 1) + L" · Cargando…";
                    sheet.top += D(24); DrawTextW(dc, label.c_str(), -1, &sheet, DT_CENTER | DT_TOP | DT_SINGLELINE);
                }
            }
            SelectClipRgn(dc, nullptr);
        } else if (loading || ShowsOpenFailure()) {
            RECT empty{0, ContentTop(), rc.right, rc.bottom - FooterPixels()};
            SetDCBrushColor(dc, UiTheme().bar); FillRect(dc, &empty, reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        } else if (!pages) {
            RECT empty{0, ContentTop(), rc.right, rc.bottom - FooterPixels()};
            SetDCBrushColor(dc, UiTheme().bar); FillRect(dc, &empty, reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
            int size = HomeImageSize(), top = ContentTop() + D(16);
            if (!welcomeLogo) welcomeLogo = LoadPngResource(IDB_CHUCAO_LOGO);
            if (welcomeLogo) {
                Gdiplus::Graphics graphics(dc);
                if (graphics.GetLastStatus() == Gdiplus::Ok) {
                    // The source PNG has an opaque white margin around the dark
                    // rounded card. Crop to the card and clip its rounded shape so
                    // no white square survives the dark theme.
                    float x = static_cast<float>((rc.right - size) / 2);
                    Gdiplus::GraphicsPath clip;
                    UiDraw::RoundedRectPath(clip, x, static_cast<float>(top), static_cast<float>(size),
                        static_cast<float>(size), static_cast<float>(size) * 0.13f);
                    graphics.SetClip(&clip);
                    graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
                    graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
                    // The card spans pixels 19..236 of the 256 px PNG and pixel 237 is
                    // its light antialiased edge, so crop strictly inside the card
                    // (20..235) to avoid a light line on the right and bottom.
                    graphics.DrawImage(welcomeLogo, Gdiplus::RectF(x, static_cast<float>(top),
                        static_cast<float>(size), static_cast<float>(size)), 20, 20, 216, 216, Gdiplus::UnitPixel);
                    graphics.ResetClip();
                }
            } else {
                if (!welcomeImage) welcomeImage = static_cast<HBITMAP>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDB_CHUCAO_HOME), IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION));
                if (welcomeImage) {
                    HDC picture = CreateCompatibleDC(dc); auto oldPicture = SelectObject(picture, welcomeImage);
                    BITMAP bitmap{}; GetObjectW(welcomeImage, sizeof(bitmap), &bitmap);
                    SetStretchBltMode(dc, HALFTONE); SetBrushOrgEx(dc, 0, 0, nullptr);
                    StretchBlt(dc, (rc.right - size) / 2, top, size, size, picture, 0, 0, bitmap.bmWidth, bitmap.bmHeight, SRCCOPY);
                    SelectObject(picture, oldPicture); DeleteDC(picture);
                }
            }
            RECT title{D(24), top + size + D(6), rc.right - D(24), top + size + D(42)};
            SelectObject(dc, welcomeFont); SetTextColor(dc, UiTheme().ink);
            DrawTextW(dc, L"Chucao", -1, &title, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            int width = std::min(D(660), std::max(D(100), static_cast<int>(rc.right) - D(48)));
            RECT heading{(rc.right - width) / 2 + D(16), HomeListTop() - D(30), (rc.right + width) / 2, HomeListTop()};
            SelectObject(dc, strongFont); SetTextColor(dc, UiTheme().muted);
            DrawTextW(dc, L"Recientes", -1, &heading, DT_SINGLELINE | DT_VCENTER);
            if (recentEntries.empty()) {
                RECT hint{heading.left, HomeListTop() + D(12), heading.right, HomeListTop() + D(48)};
                SelectObject(dc, font);
                DrawTextW(dc, L"Todavía no hay PDF recientes. Abrí uno con la carpeta o Ctrl+O.", -1, &hint, DT_WORDBREAK);
            }
        }
        if (loading) DrawLoading(dc);
        else if (ShowsOpenFailure()) DrawOpenFailure(dc);
        if (!notice.empty()) DrawNotice(dc);
        if (!fullscreen) {
        HPEN separator = CreatePen(PS_SOLID, 1, UiTheme().line); auto oldPen = SelectObject(dc, separator);
        MoveToEx(dc, 0, BarPixels() - 1, nullptr); LineTo(dc, rc.right, BarPixels() - 1);
        SelectObject(dc, oldPen); DeleteObject(separator);
        DrawTabs(dc, rc);
        SelectObject(dc, font); SetTextColor(dc, UiTheme().ink);
        int aboutX = std::max(D(16), static_cast<int>(rc.right) - D(54));
        int toolbarLimit = aboutX - D(12);
        for (int x : {D(60), D(164), D(384), D(628)}) {
            if (x >= toolbarLimit) break;
            RECT rule{x, D(17), x + std::max(1, D(1)), D(35)}; SetDCBrushColor(dc, UiTheme().line);
            FillRect(dc, &rule, reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        }
        // About sits on the far right; give it its own separator before the field.
        RECT aboutRule{aboutX - D(8), D(17), aboutX - D(8) + std::max(1, D(1)), D(35)};
        SetDCBrushColor(dc, UiTheme().line);
        FillRect(dc, &aboutRule, reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        RECT pageField = PageFieldRect();
        if (pageField.right <= toolbarLimit) {
            UiRoundRect(dc, pageField, UiTheme().field, UiTheme().field, D(10));
            auto pageLabel = pages ? std::to_wstring(page + 1) + L" / " + std::to_wstring(pages) : L"— / —";
            SelectObject(dc, strongFont); DrawTextW(dc, pageLabel.c_str(), -1, &pageField, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }
        RECT zoomField = ZoomFieldRect();
        if (zoomField.right <= toolbarLimit) {
            auto zoomLabel = zoomMode == ZoomMode::FitWidth ? std::wstring(L"Ancho") :
                zoomMode == ZoomMode::FitPage ? std::wstring(L"Página") :
                zoomMode == ZoomMode::FitHeight ? std::wstring(L"Alto") :
                zoomMode == ZoomMode::TwoThirds ? std::wstring(L"⅔ pág.") :
                zoom > 0 ? std::to_wstring(static_cast<int>(std::round(zoom * 100))) + L"%" : std::wstring(L"Ancho");
            SelectObject(dc, font); SetTextColor(dc, UiTheme().muted);
            DrawTextW(dc, zoomLabel.c_str(), -1, &zoomField, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        }
        if (searchVisible) {
            RECT findBar{ViewLeft(), ContentTop() + ViewHeight(), rc.right, rc.bottom - FooterPixels()};
            SetDCBrushColor(dc, UiTheme().bar);
            FillRect(dc, &findBar, reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
            int width = std::max(D(120), std::min(D(320), static_cast<int>(rc.right) - ViewLeft() - D(360)));
            RECT field{ViewLeft() + D(12), findBar.top + D(6), ViewLeft() + D(60) + width, findBar.top + D(38)};
            UiRoundRect(dc, field, UiTheme().field, GetFocus() == query ? UiTheme().accent : UiTheme().line, D(10));
            {
                Gdiplus::Graphics graphics(dc);
                graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
                Gdiplus::Pen iconPen(UiDraw::Color(UiTheme().muted), static_cast<float>(std::max(1, D(2))));
                iconPen.SetLineCap(Gdiplus::LineCapRound, Gdiplus::LineCapRound, Gdiplus::DashCapRound);
                float x = static_cast<float>(field.left + D(12)), y = static_cast<float>(field.top + D(8));
                graphics.DrawEllipse(&iconPen, x, y, static_cast<float>(D(12)), static_cast<float>(D(12)));
                graphics.DrawLine(&iconPen, x + D(10), y + D(10), x + D(17), y + D(17));
            }
            RECT rule{findBar.left, findBar.top, findBar.right, findBar.top + std::max(1, D(1))};
            SetDCBrushColor(dc, UiTheme().line); FillRect(dc, &rule, reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        }
        if (!fullscreen) {
        RECT footerBar{0, rc.bottom - D(26), rc.right, rc.bottom};
        SetDCBrushColor(dc, UiTheme().bar); FillRect(dc, &footerBar, reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        RECT footer{D(16), rc.bottom - D(24), rc.right - D(16), rc.bottom};
        SelectObject(dc, font); SetTextColor(dc, UiTheme().muted);
        if (!statusBar) DrawTextW(dc, status.c_str(), -1, &footer, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
        }
        RestoreDC(dc, savedClip);
        if (dirty.right > dirty.left && dirty.bottom > dirty.top)
            BitBlt(target, dirty.left, dirty.top, dirty.right - dirty.left, dirty.bottom - dirty.top,
                dc, dirty.left, dirty.top, SRCCOPY);
    }
    void Paint() {
        PAINTSTRUCT ps{}; HDC target = BeginPaint(window, &ps); RECT rc{}; GetClientRect(window, &rc);
        Draw(target, rc, ps.rcPaint); EndPaint(window, &ps);
    }

};
} // namespace
