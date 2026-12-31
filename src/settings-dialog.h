#pragma once
// Options dialog procedure.
// Internal fragment of main.cpp: include it only from there, after the Windows/PDFium headers.
namespace {
void ShowSettingsHelp(HWND button, bool show) {
    HWND dialog = GetParent(button);
    HWND tooltip = reinterpret_cast<HWND>(GetPropW(dialog, L"ChucaoSettingsHelp"));
    if (!tooltip) return;
    KillTimer(button, 1);
    if (!show && GetPropW(dialog, L"ChucaoActiveHelp") != button) return;
    TOOLINFOW tool{sizeof(tool)}; tool.hwnd = dialog;
    tool.uFlags = TTF_IDISHWND | TTF_TRACK | TTF_ABSOLUTE;
    tool.uId = reinterpret_cast<UINT_PTR>(button);
    if (show) {
        SetPropW(dialog, L"ChucaoActiveHelp", button);
        SetTimer(button, 1, 5000, nullptr);
        RECT bounds{}; GetWindowRect(button, &bounds);
        SendMessageW(tooltip, TTM_TRACKPOSITION, 0, MAKELPARAM(bounds.left, bounds.bottom + 6));
    }
    SendMessageW(tooltip, TTM_TRACKACTIVATE, show, reinterpret_cast<LPARAM>(&tool));
    if (!show) RemovePropW(dialog, L"ChucaoActiveHelp");
}
LRESULT CALLBACK SettingsHelpProc(HWND button, UINT message, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR) {
    if (message == WM_MOUSEMOVE) {
        if (!GetPropW(button, L"ChucaoHelpHover")) {
            SetPropW(button, L"ChucaoHelpHover", reinterpret_cast<HANDLE>(1));
            TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, button, 0}; TrackMouseEvent(&track);
            ShowSettingsHelp(button, true); InvalidateRect(button, nullptr, FALSE);
        }
    }
    if (message == WM_SETFOCUS) { ShowSettingsHelp(button, true); InvalidateRect(button, nullptr, FALSE); }
    if (message == WM_KILLFOCUS || message == WM_MOUSELEAVE) {
        if (message == WM_MOUSELEAVE) RemovePropW(button, L"ChucaoHelpHover");
        ShowSettingsHelp(button, false);
        InvalidateRect(button, nullptr, FALSE);
    }
    if (message == WM_SETCURSOR) { SetCursor(LoadCursorW(nullptr, IDC_HAND)); return TRUE; }
    if (message == WM_TIMER && wp == 1) { ShowSettingsHelp(button, false); return 0; }
    if (message == WM_GETDLGCODE && lp) {
        auto key = reinterpret_cast<MSG*>(lp);
        if (key->message == WM_KEYDOWN && key->wParam == VK_ESCAPE &&
            GetPropW(GetParent(button), L"ChucaoActiveHelp") == button) return DLGC_WANTMESSAGE;
    }
    if (message == WM_KEYDOWN && wp == VK_ESCAPE) { ShowSettingsHelp(button, false); return 0; }
    if (message == WM_NCDESTROY) {
        KillTimer(button, 1);
        RemovePropW(button, L"ChucaoHelpHover"); RemovePropW(button, L"ChucaoHelpTarget"); RemoveWindowSubclass(button, SettingsHelpProc, 1);
    }
    return DefSubclassProc(button, message, wp, lp);
}
INT_PTR CALLBACK SettingsProc(HWND dialog, UINT message, WPARAM wp, LPARAM lp) {
    auto app = reinterpret_cast<Reader*>(GetWindowLongPtrW(dialog, DWLP_USER));
    auto syncTheme = [&](HWND dlg) {
        for (int id : {IDC_SETTINGS_THEME_SYSTEM, IDC_SETTINGS_THEME_LIGHT, IDC_SETTINGS_THEME_DARK}) {
            bool chosen = id == IDC_SETTINGS_THEME_SYSTEM ? app->followSystemTheme :
                !app->followSystemTheme && (id == IDC_SETTINGS_THEME_DARK ? app->darkTheme : !app->darkTheme);
            SetSettingChecked(dlg, id, chosen);
            HWND button = GetDlgItem(dlg, id);
            auto style = GetWindowLongPtrW(button, GWL_STYLE);
            SetWindowLongPtrW(button, GWL_STYLE, chosen ? style | WS_TABSTOP : style & ~WS_TABSTOP);
        }
    };
    auto syncAutoUpdate = [&](HWND dlg) {
        bool installed = IsInstalledCopy();
        bool enabled = installed && SettingChecked(dlg, IDC_SETTINGS_UPDATES);
        SetSettingChecked(dlg, IDC_SETTINGS_AUTO_UPDATE, enabled && app->autoUpdate);

        if (HWND control = GetDlgItem(dlg, IDC_SETTINGS_AUTO_UPDATE)) {
            EnableWindow(control, enabled ? TRUE : FALSE);
            InvalidateRect(control, nullptr, FALSE);
        }
    };
    if (message == WM_INITDIALOG) {
        app = reinterpret_cast<Reader*>(lp); SetWindowLongPtrW(dialog, DWLP_USER, lp);
        syncTheme(dialog);
        SetSettingChecked(dialog, IDC_SETTINGS_RESTORE, app->restoreLastSession);
        SetSettingChecked(dialog, IDC_SETTINGS_OUTLINE, app->autoShowOutline);
        SetSettingChecked(dialog, IDC_SETTINGS_UPDATES, app->checkUpdates);
        SetSettingChecked(dialog, IDC_SETTINGS_AUTO_UPDATE, app->autoUpdate);
        SetSettingChecked(dialog, IDC_SETTINGS_ASSOCIATE,
            AssociationState(FileAssociationTarget{}) == FileAssociationState::Default);
        SetAccessibleName(GetDlgItem(dialog, IDC_SETTINGS_RESTORE), L"Reabrir última sesión");
        SetAccessibleName(GetDlgItem(dialog, IDC_SETTINGS_OUTLINE), L"Mostrar el índice");
        SetAccessibleName(GetDlgItem(dialog, IDC_SETTINGS_UPDATES), L"Buscar actualizaciones");
        SetAccessibleName(GetDlgItem(dialog, IDC_SETTINGS_AUTO_UPDATE), L"Actualizar automáticamente");
        SetAccessibleName(GetDlgItem(dialog, IDC_SETTINGS_ASSOCIATE), L"Abrir los PDF con Chucao");
        SetAccessibleName(GetDlgItem(dialog, IDC_SETTINGS_THEME_SYSTEM), L"Tema igual que el sistema");
        SetAccessibleName(GetDlgItem(dialog, IDC_SETTINGS_THEME_LIGHT), L"Tema claro");
        SetAccessibleName(GetDlgItem(dialog, IDC_SETTINGS_THEME_DARK), L"Tema oscuro");
        SetAccessibleName(GetDlgItem(dialog, IDC_SETTINGS_CHECK_NOW), L"Buscar actualizaciones ahora");
        for (int id : {IDC_SETTINGS_THEME_SYSTEM, IDC_SETTINGS_THEME_LIGHT, IDC_SETTINGS_THEME_DARK,
                IDC_SETTINGS_RESTORE, IDC_SETTINGS_OUTLINE, IDC_SETTINGS_UPDATES, IDC_SETTINGS_AUTO_UPDATE,
                IDC_SETTINGS_ASSOCIATE, IDC_SETTINGS_CHECK_NOW, IDC_SETTINGS_DEFAULTAPPS}) {
            HWND button = GetDlgItem(dialog, id);
            SetWindowTheme(button, L"", L"");
            SetWindowSubclass(button, FlatButtonProc, 1, 0);
            InvalidateRect(button, nullptr, FALSE);
        }
        syncAutoUpdate(dialog);
        HWND help = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP | TTS_BALLOON | TTS_NOANIMATE | TTS_NOFADE,
            CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, dialog, nullptr, GetModuleHandleW(nullptr), nullptr);
        SetPropW(dialog, L"ChucaoSettingsHelp", help);
        SendMessageW(help, TTM_SETMAXTIPWIDTH, 0, app->D(290));
        struct Help { int id; const wchar_t* name; const wchar_t* text; };
        const Help hints[] = {
            {IDC_SETTINGS_HELP_THEME, L"Ayuda sobre el tema", L"Sistema usa el tema de Windows."},
            {IDC_SETTINGS_HELP_RESTORE, L"Ayuda sobre la última sesión", L"Retoma tus PDF donde los dejaste al abrir Chucao."},
            {IDC_SETTINGS_HELP_OUTLINE, L"Ayuda sobre el índice", L"También podés mostrarlo con Ctrl+B o desde el borde izquierdo."},
            {IDC_SETTINGS_HELP_ASSOCIATE, L"Ayuda para abrir PDF con Chucao", L"Elegí Chucao para los PDF desde Aplicaciones predeterminadas."},
            {IDC_SETTINGS_HELP_UPDATES, L"Ayuda sobre las actualizaciones", L"Busca nuevas versiones al abrir Chucao."},
            {IDC_SETTINGS_HELP_AUTO_UPDATE, L"Ayuda sobre la actualización automática", L"Descarga la nueva versión por vos. Disponible en la versión instalada, con la búsqueda de actualizaciones activada."}
        };
        for (const auto& hint : hints) {
            HWND button = GetDlgItem(dialog, hint.id);
            SetWindowTheme(button, L"", L"");
            SetWindowSubclass(button, SettingsHelpProc, 1, 0);
            const int targets[] = {IDC_SETTINGS_THEME_LABEL, IDC_SETTINGS_RESTORE, IDC_SETTINGS_OUTLINE, IDC_SETTINGS_ASSOCIATE, IDC_SETTINGS_UPDATES, IDC_SETTINGS_AUTO_UPDATE};
            int target = targets[hint.id - IDC_SETTINGS_HELP_THEME];
            if (target) {
                HWND option = GetDlgItem(dialog, target);
                RECT bounds{}; GetWindowRect(option, &bounds);
                MapWindowPoints(nullptr, dialog, reinterpret_cast<POINT*>(&bounds), 2);
                HDC dc = GetDC(option);
                auto old = SelectObject(dc, reinterpret_cast<HFONT>(SendMessageW(option, WM_GETFONT, 0, 0)));
                RECT textRect{}; auto label = Text(option);
                DrawTextW(dc, label.c_str(), -1, &textRect, DT_SINGLELINE | DT_NOPREFIX | DT_CALCRECT);
                SelectObject(dc, old); ReleaseDC(option, dc);
                int dialogDpi = WindowDpi(dialog);
                int textWidth = textRect.right - textRect.left;
                int x = bounds.left + textWidth + MulDiv(6, dialogDpi, 96);
                if (hint.id != IDC_SETTINGS_HELP_THEME) {
                    // Checkbox reserves 25 logical px before the label and 4 px after it in WM_DRAWITEM;
                    // size the control to fit the full label cleanly and place '?' right after it with no overlap.
                    int optionWidth = MulDiv(25, dialogDpi, 96) + textWidth + MulDiv(6, dialogDpi, 96);
                    SetWindowPos(option, nullptr, 0, 0, optionWidth, bounds.bottom - bounds.top,
                        SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
                    x = bounds.left + optionWidth + MulDiv(2, dialogDpi, 96);
                }
                RECT helpBounds{}; GetClientRect(button, &helpBounds);
                SetWindowPos(button, nullptr, x, bounds.top, helpBounds.right, bounds.bottom - bounds.top, SWP_NOZORDER | SWP_NOACTIVATE);
                SetPropW(button, L"ChucaoHelpTarget", option);
            }

            SetAccessibleName(button, hint.name);
            TOOLINFOW tool{sizeof(tool)}; tool.hwnd = dialog;
            tool.uFlags = TTF_IDISHWND | TTF_TRACK | TTF_ABSOLUTE;
            tool.uId = reinterpret_cast<UINT_PTR>(button); tool.lpszText = const_cast<wchar_t*>(hint.text);
            SendMessageW(help, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&tool));
        }
        ApplyWindowTheme(dialog, UiDark());
        RECT owner{}, bounds{}; GetWindowRect(app->window, &owner); GetWindowRect(dialog, &bounds);
        SetWindowPos(dialog, nullptr, owner.left + ((owner.right - owner.left) - (bounds.right - bounds.left)) / 2,
            owner.top + ((owner.bottom - owner.top) - (bounds.bottom - bounds.top)) / 2, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
        SetFocus(GetDlgItem(dialog, app->followSystemTheme ? IDC_SETTINGS_THEME_SYSTEM :
            app->darkTheme ? IDC_SETTINGS_THEME_DARK : IDC_SETTINGS_THEME_LIGHT));
        return FALSE;
    }
    if (!app) return FALSE;
    if (message == WM_ACTIVATE && LOWORD(wp) == WA_INACTIVE) {
        HWND active = reinterpret_cast<HWND>(GetPropW(dialog, L"ChucaoActiveHelp"));
        if (active) ShowSettingsHelp(active, false);
    }
    // The dialog paints its own background with the current palette. Relying on the
    // default erase made the dialog keep the old (dark) background after switching
    // to light, while its children repainted light.
    if (message == WM_ERASEBKGND) {
        RECT client{}; GetClientRect(dialog, &client);
        FillRect(reinterpret_cast<HDC>(wp), &client, UiBackgroundBrush());
        SetWindowLongPtrW(dialog, DWLP_MSGRESULT, 1); return TRUE;
    }
    if (message == WM_CTLCOLORDLG || message == WM_CTLCOLORSTATIC || message == WM_CTLCOLORBTN || message == WM_CTLCOLORLISTBOX) {
        if (message != WM_CTLCOLORDLG) { SetTextColor(reinterpret_cast<HDC>(wp), UiTheme().ink); SetBkColor(reinterpret_cast<HDC>(wp), UiTheme().bar); }
        return reinterpret_cast<INT_PTR>(UiBackgroundBrush());
    }
    if (message == WM_DRAWITEM) {
        auto item = reinterpret_cast<DRAWITEMSTRUCT*>(lp);
        if (!item) return FALSE;
        if (item->CtlID >= IDC_SETTINGS_HELP_THEME && item->CtlID <= IDC_SETTINGS_HELP_AUTO_UPDATE) {
            HDC dc = item->hDC; RECT rect = item->rcItem;
            FillRect(dc, &rect, UiBackgroundBrush());
            bool active = GetPropW(item->hwndItem, L"ChucaoHelpHover") || (item->itemState & ODS_FOCUS);
            COLORREF ink = active ? UiTheme().accent : UiTheme().muted;
            int saved = SaveDC(dc);
            HWND target = reinterpret_cast<HWND>(GetPropW(item->hwndItem, L"ChucaoHelpTarget"));
            HFONT textFont = reinterpret_cast<HFONT>(SendMessageW(target, WM_GETFONT, 0, 0));
            SelectObject(dc, textFont);
            TEXTMETRICW textMetrics{}; GetTextMetricsW(dc, &textMetrics);
            MAT2 identity{}; identity.eM11.value = identity.eM22.value = 1;
            GLYPHMETRICS capital{};
            GetGlyphOutlineW(dc, L'H', GGO_METRICS, &capital, 0, nullptr, &identity);
            int baseline = rect.top + (rect.bottom - rect.top - textMetrics.tmHeight) / 2 + textMetrics.tmAscent;
            int center = baseline - capital.gmptGlyphOrigin.y + static_cast<int>(capital.gmBlackBoxY) / 2;

            RestoreDC(dc, saved);
            Gdiplus::Graphics graphics(dc);
            graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            float diameter = static_cast<float>(app->D(14));
            float x = (rect.left + rect.right - diameter) / 2.0f;
            float y = center - diameter / 2.0f;
            graphics.TranslateTransform(x, y);
            graphics.ScaleTransform(diameter / 14.0f, diameter / 14.0f);
            Gdiplus::SolidBrush circle(UiDraw::Color(ink));
            Gdiplus::SolidBrush cutout(UiDraw::Color(UiTheme().bar));
            graphics.FillEllipse(&circle, 0.0f, 0.0f, 14.0f, 14.0f);
            Gdiplus::GraphicsPath question;
            question.AddBezier(4.2f, 4.8f, 4.3f, 2.6f, 9.0f, 2.7f, 8.9f, 4.9f);
            question.AddBezier(8.9f, 4.9f, 8.9f, 6.2f, 6.7f, 6.6f, 6.7f, 8.2f);
            Gdiplus::Pen stroke(UiDraw::Color(UiTheme().bar), 1.7f);
            stroke.SetStartCap(Gdiplus::LineCapRound);
            stroke.SetEndCap(Gdiplus::LineCapRound);
            graphics.DrawPath(&stroke, &question);
            graphics.FillEllipse(&cutout, 5.8f, 9.7f, 1.8f, 1.8f);
            return TRUE;
        }
        if (item->CtlID == IDC_SETTINGS_RESTORE || item->CtlID == IDC_SETTINGS_OUTLINE ||
            item->CtlID == IDC_SETTINGS_UPDATES || item->CtlID == IDC_SETTINGS_AUTO_UPDATE ||
            item->CtlID == IDC_SETTINGS_ASSOCIATE) {
            HDC dc = item->hDC;
            RECT rect = item->rcItem;
            SetDCBrushColor(dc, UiTheme().bar);
            FillRect(dc, &rect, reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
            bool checked = SettingChecked(dialog, static_cast<int>(item->CtlID));
            bool disabled = (item->itemState & ODS_DISABLED) != 0;
            int dpi = WindowDpi(dialog);
            int boxSize = MulDiv(15, dpi, 96);
            int boxTop = rect.top + (rect.bottom - rect.top - boxSize) / 2;
            RECT box{rect.left + MulDiv(2, dpi, 96), boxTop,
                rect.left + MulDiv(2, dpi, 96) + boxSize, boxTop + boxSize};
            COLORREF boxFill = disabled ? (UiDark() ? RGB(0x36, 0x3D, 0x4B) : UiTheme().field) :
                checked ? UiTheme().accent : (UiDark() ? RGB(0x47, 0x50, 0x63) : UiTheme().field);
            COLORREF boxBorder = disabled ? UiTheme().line :
                checked ? UiTheme().accent : (UiDark() ? RGB(0x4C, 0x56, 0x6A) : UiTheme().line);
            UiRoundRect(dc, box, boxFill, boxBorder, MulDiv(3, dpi, 96));
            if (checked) {
                Gdiplus::Graphics graphics(dc);
                if (graphics.GetLastStatus() == Gdiplus::Ok) {
                    graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
                    float scale = static_cast<float>(dpi) / 96.0f;
                    Gdiplus::Pen check(UiDraw::Color(disabled ? UiTheme().muted : (UiDark() ? UiTheme().bar : RGB(255, 255, 255))),
                        std::max(1.6f, 2.0f * scale));
                    check.SetLineCap(Gdiplus::LineCapRound, Gdiplus::LineCapRound, Gdiplus::DashCapRound);
                    float left = static_cast<float>(box.left), top = static_cast<float>(box.top);
                    float w = static_cast<float>(box.right - box.left), h = static_cast<float>(box.bottom - box.top);
                    graphics.DrawLine(&check, left + w * 0.23f, top + h * 0.52f, left + w * 0.43f, top + h * 0.72f);
                    graphics.DrawLine(&check, left + w * 0.43f, top + h * 0.72f, left + w * 0.78f, top + h * 0.29f);
                }
            }
            if (HFONT font = reinterpret_cast<HFONT>(SendMessageW(item->hwndItem, WM_GETFONT, 0, 0))) SelectObject(dc, font);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, disabled ? UiTheme().muted : UiTheme().ink);
            std::wstring label = Text(item->hwndItem);
            RECT text{box.right + MulDiv(8, dpi, 96), rect.top, rect.right - MulDiv(4, dpi, 96), rect.bottom};
            DrawTextW(dc, label.c_str(), -1, &text, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
            if ((item->itemState & ODS_FOCUS) &&
                !(SendMessageW(GetAncestor(dialog, GA_ROOT), WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS)) {
                RECT ring = box; InflateRect(&ring, MulDiv(2, dpi, 96), MulDiv(2, dpi, 96));
                DrawFocusRect(dc, &ring);
            }
            return TRUE;
        }
        if (item->CtlID == IDC_SETTINGS_THEME_SYSTEM || item->CtlID == IDC_SETTINGS_THEME_LIGHT ||
            item->CtlID == IDC_SETTINGS_THEME_DARK) {
            int choice = item->CtlID == IDC_SETTINGS_THEME_SYSTEM ? 0 :
                item->CtlID == IDC_SETTINGS_THEME_LIGHT ? 1 : 2;
            int current = app->followSystemTheme ? 0 : app->darkTheme ? 2 : 1;
            bool selected = choice == current;
            POINT cursor{}; RECT windowRect{};
            GetCursorPos(&cursor); GetWindowRect(item->hwndItem, &windowRect);
            bool hovered = PtInRect(&windowRect, cursor) != FALSE;
            HDC dc = item->hDC;
            RECT rect = item->rcItem;
            COLORREF fill = selected ? UiTheme().accent : hovered ? UiTheme().hover : UiTheme().field;
            UiRoundRect(dc, rect, fill, UiTheme().line, MulDiv(6, WindowDpi(dialog), 96));
            if (HFONT font = reinterpret_cast<HFONT>(SendMessageW(item->hwndItem, WM_GETFONT, 0, 0))) SelectObject(dc, font);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, selected ? RGB(255, 255, 255) : UiTheme().ink);
            std::wstring label = Text(item->hwndItem);
            DrawTextW(dc, label.c_str(), -1, &rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
            if ((item->itemState & ODS_FOCUS) &&
                !(SendMessageW(GetAncestor(dialog, GA_ROOT), WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS))
                DrawFocusRect(dc, &rect);
            return TRUE;
        }
        if (item->CtlID != IDC_SETTINGS_DEFAULTAPPS && item->CtlID != IDC_SETTINGS_CHECK_NOW) return FALSE;
        HDC dc = item->hDC;
        RECT rect = item->rcItem;
        SetDCBrushColor(dc, UiTheme().bar);
        FillRect(dc, &rect, reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        if (HFONT font = reinterpret_cast<HFONT>(SendMessageW(item->hwndItem, WM_GETFONT, 0, 0))) SelectObject(dc, font);
        SetBkMode(dc, TRANSPARENT);
        bool disabled = (item->itemState & ODS_DISABLED) != 0;
        bool hovered = GetPropW(item->hwndItem, L"ChucaoLinkHover") != nullptr;
        COLORREF linkColor = disabled ? UiTheme().muted : hovered ? UiTheme().ink : UiTheme().accent;
        SetTextColor(dc, linkColor);
        std::wstring label = Text(item->hwndItem);
        RECT text = rect; text.left += app->D(2); text.right -= app->D(2);
        DrawTextW(dc, label.c_str(), -1, &text, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
        SIZE extent{};
        if (GetTextExtentPoint32W(dc, label.c_str(), static_cast<int>(label.size()), &extent)) {
            int y = rect.top + (rect.bottom - rect.top + extent.cy) / 2 + app->D(1);
            RECT underline{text.left, y, std::min<int>(text.left + extent.cx, text.right), y + 1};
            SetDCBrushColor(dc, linkColor);
            FillRect(dc, &underline, reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        }
        if ((item->itemState & ODS_FOCUS) &&
            !(SendMessageW(GetAncestor(dialog, GA_ROOT), WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS))
            DrawFocusRect(dc, &rect);
        return TRUE;
    }
    if (message == WM_DESTROY) {
        RemovePropW(dialog, L"ChucaoActiveHelp");
        HWND help = reinterpret_cast<HWND>(RemovePropW(dialog, L"ChucaoSettingsHelp"));
        if (help) DestroyWindow(help);
        KillTimer(dialog, 1);
        if (app->updateChecks) app->updateChecks->Cancel(app->manualUpdateTicket);
        app->manualUpdateTicket = 0;
    }
    if (message == WM_TIMER && wp == 1) {
        auto info = app->updateChecks->Take(app->manualUpdateTicket);
        if (!info) return TRUE;
        KillTimer(dialog, 1);
        app->manualUpdateTicket = 0;
        if (HWND button = GetDlgItem(dialog, IDC_SETTINGS_CHECK_NOW)) {
            EnableWindow(button, TRUE);
            InvalidateRect(button, nullptr, FALSE);
        }
        if (!info->checked) {
            SetDlgItemTextW(dialog, IDC_SETTINGS_STATUS, L"No se pudo comprobar si hay actualizaciones.");
        } else if (info->newer) {
            SetDlgItemTextW(dialog, IDC_SETTINGS_STATUS,
                (info->downloaded ? L"Actualización descargada y lista (" + info->latest + L")."
                    : L"Hay una nueva versión disponible (" + info->latest + L").").c_str());
            app->HandleUpdateResult(*info, dialog);
        } else {
            SetDlgItemTextW(dialog, IDC_SETTINGS_STATUS, L"Estás usando la última versión de Chucao.");
        }
        return TRUE;
    }
    if (message == WM_COMMAND) {
        int id = LOWORD(wp);
        if (id >= IDC_SETTINGS_HELP_THEME && id <= IDC_SETTINGS_HELP_AUTO_UPDATE && HIWORD(wp) == BN_CLICKED) {
            ShowSettingsHelp(GetDlgItem(dialog, id), true); return TRUE;
        }
        if (id == IDOK || id == IDCANCEL) { EndDialog(dialog, id); return TRUE; }
        if (id == IDC_SETTINGS_CHECK_NOW && HIWORD(wp) == BN_CLICKED) {
            if (HWND button = GetDlgItem(dialog, IDC_SETTINGS_CHECK_NOW)) {
                EnableWindow(button, FALSE);
                InvalidateRect(button, nullptr, FALSE);
            }
            SetDlgItemTextW(dialog, IDC_SETTINGS_STATUS,
                app->ShouldAutoDownloadUpdate() ? L"Buscando y descargando actualizaciones…" : L"Buscando actualizaciones…");
            app->manualUpdateTicket = app->BeginUpdateCheck(true);
            SetTimer(dialog, 1, 100, nullptr);
            return TRUE;
        }
        if (id == IDC_SETTINGS_DEFAULTAPPS && HIWORD(wp) == BN_CLICKED) {
            if (reinterpret_cast<INT_PTR>(ShellExecuteW(dialog, L"open", L"ms-settings:defaultapps", nullptr, nullptr, SW_SHOWNORMAL)) <= 32)
                SetDlgItemTextW(dialog, IDC_SETTINGS_STATUS, L"No se pudo abrir la configuración de Windows.");
            return TRUE;
        }
        if (id == IDC_SETTINGS_ASSOCIATE && HIWORD(wp) == BN_CLICKED) {
            bool want = !SettingChecked(dialog, IDC_SETTINGS_ASSOCIATE);
            SetSettingChecked(dialog, IDC_SETTINGS_ASSOCIATE, want);
            std::wstring error;
            bool ok = want ? RegisterFileAssociation(ExecutablePath(), FileAssociationTarget{}, error) :
                UnregisterFileAssociation(FileAssociationTarget{}, error);
            auto state = AssociationState(FileAssociationTarget{});
            SetSettingChecked(dialog, IDC_SETTINGS_ASSOCIATE,
                state == FileAssociationState::Default);
            SetDlgItemTextW(dialog, IDC_SETTINGS_STATUS, !ok ? L"No se pudo cambiar la asociación de PDF." :
                want && state != FileAssociationState::Default ?
                L"Chucao quedó registrado. Si Windows mantiene otra app, elegí Chucao en Configuración > Aplicaciones predeterminadas." :
                want ? L"Chucao quedó asociado a los PDF." : L"Asociación quitada.");
            return TRUE;
        }
        // Write only what the user changed in this dialog; the rest stays as saved,
        // possibly by another window.
        auto changedOptions = [&](AppSettings& value) {
            bool restore = SettingChecked(dialog, IDC_SETTINGS_RESTORE), outline = SettingChecked(dialog, IDC_SETTINGS_OUTLINE);
            bool updates = SettingChecked(dialog, IDC_SETTINGS_UPDATES), automatic = SettingChecked(dialog, IDC_SETTINGS_AUTO_UPDATE);
            if (restore != app->restoreLastSession) value.restoreSession = restore;
            if (outline != app->autoShowOutline) value.autoShowOutline = outline;
            if (updates != app->checkUpdates) value.checkUpdates = updates;
            if (IsWindowEnabled(GetDlgItem(dialog, IDC_SETTINGS_AUTO_UPDATE)) && automatic != app->autoUpdate) value.autoUpdate = automatic;
        };
        auto store = [&](const std::function<void(AppSettings&)>& change) -> std::optional<AppSettings> {
            if (!app->ConfigureSettings()) return {};
            return SettingsStore(app->settingsFile).Update(app->CollectSettings(), change);
        };
        auto saveOptions = [&]() {
            auto stored = store(changedOptions);
            if (!stored) {
                SetSettingChecked(dialog, IDC_SETTINGS_RESTORE, app->restoreLastSession);
                SetSettingChecked(dialog, IDC_SETTINGS_OUTLINE, app->autoShowOutline);
                SetSettingChecked(dialog, IDC_SETTINGS_UPDATES, app->checkUpdates);
                SetSettingChecked(dialog, IDC_SETTINGS_AUTO_UPDATE, app->autoUpdate);
                syncAutoUpdate(dialog);
                SetDlgItemTextW(dialog, IDC_SETTINGS_STATUS, L"No se pudieron guardar las opciones."); return;
            }
            const auto& value = *stored;
            bool wasRestoring = app->restoreLastSession;
            app->restoreLastSession = value.restoreSession;
            app->autoShowOutline = value.autoShowOutline; // applies from the next document on
            app->checkUpdates = value.checkUpdates;
            app->autoUpdate = value.autoUpdate;
            syncAutoUpdate(dialog);
            bool saved = value.restoreSession ? app->SaveSession() : !wasRestoring || SessionStore(app->SessionFile()).Write({});
            SetDlgItemTextW(dialog, IDC_SETTINGS_STATUS, saved ? L"" : L"No se pudo actualizar la sesión guardada.");
            // No palette work and no reader redraw: these flags do not alter the
            // current document, so repainting the main window only caused a flash.
        };
        auto applyThemeChoice = [&](int choice) {
            bool system = choice == 0;
            auto stored = store([&](AppSettings& value) {
                value.dark = system ? SystemPrefersDark() : choice == 2;
                value.followSystem = system;
                changedOptions(value);
            });
            if (!stored) {
                for (int themeId : {IDC_SETTINGS_THEME_SYSTEM, IDC_SETTINGS_THEME_LIGHT, IDC_SETTINGS_THEME_DARK})
                    InvalidateRect(GetDlgItem(dialog, themeId), nullptr, FALSE);
                SetSettingChecked(dialog, IDC_SETTINGS_RESTORE, app->restoreLastSession);
                SetSettingChecked(dialog, IDC_SETTINGS_OUTLINE, app->autoShowOutline);
                SetSettingChecked(dialog, IDC_SETTINGS_UPDATES, app->checkUpdates);
                SetSettingChecked(dialog, IDC_SETTINGS_AUTO_UPDATE, app->autoUpdate);
                syncAutoUpdate(dialog);
                SetDlgItemTextW(dialog, IDC_SETTINGS_STATUS, L"No se pudieron guardar las opciones."); return;
            }
            const auto& value = *stored;
            bool wasRestoring = app->restoreLastSession;
            app->restoreLastSession = value.restoreSession; app->followSystemTheme = value.followSystem;
            app->autoShowOutline = value.autoShowOutline; // applies from the next document on
            app->checkUpdates = value.checkUpdates;
            app->autoUpdate = value.autoUpdate;
            syncAutoUpdate(dialog);
            SendMessageW(dialog, WM_SETREDRAW, FALSE, 0);
            app->ApplyPalette(value.dark, false);
            syncTheme(dialog);
            SendMessageW(dialog, WM_SETREDRAW, TRUE, 0);
            bool saved = value.restoreSession ? app->SaveSession() : !wasRestoring || SessionStore(app->SessionFile()).Write({});
            SetDlgItemTextW(dialog, IDC_SETTINGS_STATUS, saved ? L"" : L"No se pudo actualizar la sesión guardada.");
            ApplyWindowTheme(dialog, UiDark());
            RefreshWindowCaption(dialog);
            // This small modal dialog does need its background erased with the new palette;
            // the main window's redraw (which must not erase) is handled in ApplyPalette.
            RedrawWindow(dialog, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN);
        };
        if (id == IDC_SETTINGS_THEME_SYSTEM || id == IDC_SETTINGS_THEME_LIGHT || id == IDC_SETTINGS_THEME_DARK) {
            if (HIWORD(wp) == BN_CLICKED)
                applyThemeChoice(id == IDC_SETTINGS_THEME_SYSTEM ? 0 : id == IDC_SETTINGS_THEME_LIGHT ? 1 : 2);
            return TRUE;
        }
        if ((id == IDC_SETTINGS_RESTORE || id == IDC_SETTINGS_OUTLINE || id == IDC_SETTINGS_UPDATES ||
             id == IDC_SETTINGS_AUTO_UPDATE) && HIWORD(wp) == BN_CLICKED) {
            SetSettingChecked(dialog, id, !SettingChecked(dialog, id));
            saveOptions();
            return TRUE;
        }
    }
    return FALSE;
}
} // namespace
