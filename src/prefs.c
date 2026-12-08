#include "mininote.h"

/* ------------------------------------------------------------------ */

/* Boite de dialogue Parametres                                        */
void prefs_btn_draw(DRAWITEMSTRUCT *d)
{
    WCHAR txt[128];
    HFONT f, of;
    RECT rc = d->rcItem;
    HBRUSH br;

    GetWindowTextW(d->hwndItem, txt, 128);
    br = CreateSolidBrush(g_dark ? ((d->itemState & ODS_SELECTED) ? RGB(60, 60, 60)
                                 : RGB(48, 48, 48)) : GetSysColor(COLOR_BTNFACE));
    FillRect(d->hDC, &rc, br);
    DeleteObject(br);
    FrameRect(d->hDC, &rc, (HBRUSH)GetStockObject(GRAY_BRUSH));
    SetTextColor(d->hDC, g_dark ? RGB(230, 230, 230) : RGB(0, 0, 0));
    SetBkMode(d->hDC, TRANSPARENT);
    f = g_hUiFont ? g_hUiFont : (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    of = (HFONT)SelectObject(d->hDC, f);
    DrawTextW(d->hDC, txt, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(d->hDC, of);
    if (d->itemState & ODS_FOCUS) DrawFocusRect(d->hDC, &d->rcItem);
}

void prefs_path_update(HWND h)
{
    SetWindowTextW(GetDlgItem(h, IDP_PATH),
        g_backupDir[0] ? g_backupDir : L"(a cote du fichier)");
}

LRESULT CALLBACK prefs_proc(HWND h, UINT msg, WPARAM w, LPARAM l)
{
    switch (msg) {
    case WM_ERASEBKGND:
        if (g_dark) {
            RECT rc;
            GetClientRect(h, &rc);
            FillRect((HDC)w, &rc, g_hbrMain);
            return 1;
        }
        break;

    case WM_DRAWITEM:
        prefs_btn_draw((DRAWITEMSTRUCT *)l);
        return TRUE;

    case WM_CTLCOLORLISTBOX:
    case WM_CTLCOLOREDIT:
        if (g_dark && g_hbrCtl) {
            SetBkColor((HDC)w, RGB(43, 43, 43));
            SetTextColor((HDC)w, RGB(240, 240, 240));
            return (LRESULT)g_hbrCtl;
        }
        break;

    case WM_CTLCOLORSTATIC:
        if (g_dark) {
            SetBkMode((HDC)w, TRANSPARENT);
            SetTextColor((HDC)w, RGB(230, 230, 230));
            return (LRESULT)g_hbrMain;
        }
        break;

    case WM_COMMAND:
        switch (LOWORD(w)) {
        case IDP_UIFONT: prefs_uifont(); return 0;
        case IDP_NBK:    prefs_bgcolor(); return 0;
        case IDP_NTXT:   prefs_textcolor(); return 0;
        case IDP_NFONT:  prefs_font(); return 0;
        case IDP_NRESET: prefs_reset(); return 0;
        case IDP_TBK:
            if (prefs_pick_color(&g_treeBk)) {
                g_autoTree = 0;
                tree_colors_set(g_treeBk, g_treeText);
                tree_prefs_apply();
                prefs_save();
                g_dirty = TRUE;
                update_title();
            }
            return 0;
        case IDP_TTXT:
            if (prefs_pick_color(&g_treeText)) {
                g_autoTree = 0;
                tree_colors_set(g_treeBk, g_treeText);
                tree_prefs_apply();
                prefs_save();
                g_dirty = TRUE;
                update_title();
            }
            return 0;
        case IDP_TFONT:  tree_prefs_font(); return 0;
        case IDP_TRESET: tree_prefs_reset(); return 0;
        case IDP_TABFONT:  tab_prefs_font(); return 0;
        case IDP_TABRESET: tab_prefs_reset(); return 0;
        case IDP_BBROWSE: {
            BROWSEINFOW bi;
            LPITEMIDLIST pidl;
            WCHAR buf[MAX_PATH];

            memset(&bi, 0, sizeof(bi));
            bi.hwndOwner = h;
            bi.lpszTitle = L"Dossier des versions";
            bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
            pidl = SHBrowseForFolderW(&bi);
            if (pidl) {
                if (SHGetPathFromIDListW(pidl, buf)) {
                    lstrcpynW(g_backupDir, buf, MAX_PATH);
                    prefs_save();
                }
                CoTaskMemFree(pidl);
            }
            prefs_path_update(h);
            return 0;
        }
        case IDP_BDEF:
            g_backupDir[0] = 0;
            prefs_save();
            prefs_path_update(h);
            return 0;
        case IDP_AINDENT:
        case IDP_ALBL: {
            HWND cb = GetDlgItem(h, IDP_AINDENT);
            BOOL on;
            if (LOWORD(w) == IDP_ALBL) {
                on = (IsDlgButtonChecked(h, IDP_AINDENT) != BST_CHECKED);
                SendMessageW(cb, BM_SETCHECK, on ? BST_CHECKED : BST_UNCHECKED, 0);
            } else {
                on = (IsDlgButtonChecked(h, IDP_AINDENT) == BST_CHECKED);
            }
            g_autoIndent = on;
            prefs_save();
            return 0;
        }
        case IDP_GAP:
            if (HIWORD(w) == CBN_SELCHANGE) {
                static const int vals[] = { 0, 2, 4, 6, 8, 10, 12, 16 };
                int idx = (int)SendMessageW(GetDlgItem(h, IDP_GAP),
                    CB_GETCURSEL, 0, 0);
                if (idx >= 0 && idx < 8) {
                    g_gap = vals[idx];
                    gap_apply();
                    prefs_save();
                }
            }
            return 0;
        case IDP_ROWPAD:
            if (HIWORD(w) == CBN_SELCHANGE) {
                static const int vals[] = { 0, 2, 4, 6, 8, 10, 12, 16 };
                int idx = (int)SendMessageW(GetDlgItem(h, IDP_ROWPAD),
                    CB_GETCURSEL, 0, 0);
                if (idx >= 0 && idx < 8) {
                    g_treeRowPad = (UINT)vals[idx];
                    tree_prefs_apply();
                    prefs_save();
                }
            }
            return 0;
        case IDP_DARK:
        case IDP_DARKLBL: {
            HWND cb = GetDlgItem(h, IDP_DARK);
            BOOL on;
            if (LOWORD(w) == IDP_DARKLBL) {
                on = (IsDlgButtonChecked(h, IDP_DARK) != BST_CHECKED);
                SendMessageW(cb, BM_SETCHECK, on ? BST_CHECKED : BST_UNCHECKED, 0);
            } else {
                on = (IsDlgButtonChecked(h, IDP_DARK) == BST_CHECKED);
            }
            g_darkMode = on ? 1 : 0;
            if (on != g_dark) {
                g_dark = on;
                theme_apply();
            }
            prefs_save();
            return 0;
        }
        case IDOK:
        case IDCANCEL:
            g_hPrefs = NULL;
            DestroyWindow(h);
            return 0;
        }
        break;

    case WM_CLOSE:
        g_hPrefs = NULL;
        DestroyWindow(h);
        return 0;

    case WM_DESTROY:
        if (g_hPrefs == h) g_hPrefs = NULL;
        break;
    }
    return DefWindowProcW(h, msg, w, l);
}

HWND prefs_ctl(HWND parent, const WCHAR *cls, const WCHAR *txt,
                      DWORD style, int x, int y, int wd, int ht, UINT id)
{
    HWND c = CreateWindowExW(0, cls, txt, WS_CHILD | WS_VISIBLE | style,
        x, y, wd, ht, parent, (HMENU)(INT_PTR)id, g_hInst, NULL);
    SendMessageW(c, WM_SETFONT,
        (WPARAM)(g_hUiFont ? g_hUiFont : (HFONT)GetStockObject(DEFAULT_GUI_FONT)), TRUE);
    return c;
}

void settings_open(void)
{
    static BOOL registered = FALSE;
    RECT rc;
    HFONT hf;
    HWND c;
    MSG msg;

    if (g_hPrefs) {
        SetForegroundWindow(g_hPrefs);
        return;
    }
    if (!g_hMain) return;
    hf = g_hUiFont ? g_hUiFont : (HFONT)GetStockObject(DEFAULT_GUI_FONT);

    if (!registered) {
        WNDCLASSW wc;
        memset(&wc, 0, sizeof(wc));
        wc.lpfnWndProc = prefs_proc;
        wc.hInstance = g_hInst;
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        wc.hbrBackground = NULL;
        wc.lpszClassName = PREFS_CLASS;
        RegisterClassW(&wc);
        registered = TRUE;
    }

    rc.left = 0; rc.top = 0; rc.right = 450; rc.bottom = 660;
    AdjustWindowRectEx(&rc, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, FALSE, 0);

    g_hPrefs = CreateWindowExW(0, PREFS_CLASS, L"Parametres",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
        CW_USEDEFAULT, CW_USEDEFAULT, rc.right - rc.left, rc.bottom - rc.top,
        g_hMain, NULL, g_hInst, NULL);
    if (!g_hPrefs) return;

    c = prefs_ctl(g_hPrefs, L"STATIC", L"Interface", 0, 14, 12, 200, 20, 0);
    SendMessageW(c, WM_SETFONT, (WPARAM)(g_hUiFontBold ? g_hUiFontBold : hf), TRUE);
    prefs_ctl(g_hPrefs, L"BUTTON", L"Police de l'interface...",
        WS_TABSTOP | BS_OWNERDRAW, 24, 36, 200, 28, IDP_UIFONT);
    c = prefs_ctl(g_hPrefs, L"BUTTON", L"",
        WS_TABSTOP | BS_AUTOCHECKBOX, 234, 38, 20, 22, IDP_DARK);
    SendMessageW(c, BM_SETCHECK,
        (g_darkMode < 0 ? (int)g_dark : g_darkMode) ? BST_CHECKED : BST_UNCHECKED, 0);
    {
        FN_SETWINDOWTHEME swt = theme_set_window_theme();
        if (swt && g_dark) swt(c, L"DarkMode_Explorer", NULL);
    }
    prefs_ctl(g_hPrefs, L"STATIC", L"Mode sombre",
        SS_NOTIFY, 262, 40, 160, 20, IDP_DARKLBL);

    c = prefs_ctl(g_hPrefs, L"STATIC", L"Edition", 0, 14, 74, 200, 20, 0);
    SendMessageW(c, WM_SETFONT, (WPARAM)(g_hUiFontBold ? g_hUiFontBold : hf), TRUE);
    c = prefs_ctl(g_hPrefs, L"BUTTON", L"",
        WS_TABSTOP | BS_AUTOCHECKBOX, 24, 98, 20, 22, IDP_AINDENT);
    SendMessageW(c, BM_SETCHECK, g_autoIndent ? BST_CHECKED : BST_UNCHECKED, 0);
    {
        FN_SETWINDOWTHEME swt = theme_set_window_theme();
        if (swt && g_dark) swt(c, L"DarkMode_Explorer", NULL);
    }
    prefs_ctl(g_hPrefs, L"STATIC", L"Indentation automatique (Entree)",
        SS_NOTIFY, 52, 100, 300, 20, IDP_ALBL);

    c = prefs_ctl(g_hPrefs, L"STATIC", L"Notes (style par defaut)", 0, 14, 132, 250, 20, 0);
    SendMessageW(c, WM_SETFONT, (WPARAM)(g_hUiFontBold ? g_hUiFontBold : hf), TRUE);
    prefs_ctl(g_hPrefs, L"BUTTON", L"Couleur de fond...",
        WS_TABSTOP | BS_OWNERDRAW, 24, 156, 200, 28, IDP_NBK);
    prefs_ctl(g_hPrefs, L"BUTTON", L"Couleur du texte...",
        WS_TABSTOP | BS_OWNERDRAW, 234, 156, 200, 28, IDP_NTXT);
    prefs_ctl(g_hPrefs, L"BUTTON", L"Police...",
        WS_TABSTOP | BS_OWNERDRAW, 24, 192, 200, 28, IDP_NFONT);
    prefs_ctl(g_hPrefs, L"BUTTON", L"Reinitialiser",
        WS_TABSTOP | BS_OWNERDRAW, 234, 192, 200, 28, IDP_NRESET);

    c = prefs_ctl(g_hPrefs, L"STATIC", L"Arbre", 0, 14, 238, 200, 20, 0);
    SendMessageW(c, WM_SETFONT, (WPARAM)(g_hUiFontBold ? g_hUiFontBold : hf), TRUE);
    prefs_ctl(g_hPrefs, L"BUTTON", L"Couleur de fond...",
        WS_TABSTOP | BS_OWNERDRAW, 24, 262, 200, 28, IDP_TBK);
    prefs_ctl(g_hPrefs, L"BUTTON", L"Couleur du texte...",
        WS_TABSTOP | BS_OWNERDRAW, 234, 262, 200, 28, IDP_TTXT);
    prefs_ctl(g_hPrefs, L"BUTTON", L"Police...",
        WS_TABSTOP | BS_OWNERDRAW, 24, 298, 200, 28, IDP_TFONT);
    prefs_ctl(g_hPrefs, L"BUTTON", L"Reinitialiser",
        WS_TABSTOP | BS_OWNERDRAW, 234, 298, 200, 28, IDP_TRESET);

    c = prefs_ctl(g_hPrefs, L"STATIC", L"Sauvegarde des versions (illimitees)", 0, 14, 344, 320, 20, 0);
    SendMessageW(c, WM_SETFONT, (WPARAM)(g_hUiFontBold ? g_hUiFontBold : hf), TRUE);
    prefs_ctl(g_hPrefs, L"STATIC", L"Dossier des versions :",
        0, 24, 372, 200, 18, 0);
    c = prefs_ctl(g_hPrefs, L"EDIT", L"",
        WS_TABSTOP | ES_READONLY | ES_AUTOHSCROLL, 24, 394, 280, 24, IDP_PATH);
    SendMessageW(c, EM_SETREADONLY, TRUE, 0);
    prefs_ctl(g_hPrefs, L"BUTTON", L"Parcourir...",
        WS_TABSTOP | BS_OWNERDRAW, 314, 392, 120, 28, IDP_BBROWSE);
    prefs_ctl(g_hPrefs, L"BUTTON", L"A cote du fichier",
        WS_TABSTOP | BS_OWNERDRAW, 24, 426, 160, 28, IDP_BDEF);
    prefs_path_update(g_hPrefs);

    c = prefs_ctl(g_hPrefs, L"STATIC", L"Affichage", 0, 14, 470, 200, 20, 0);
    SendMessageW(c, WM_SETFONT, (WPARAM)(g_hUiFontBold ? g_hUiFontBold : hf), TRUE);
    prefs_ctl(g_hPrefs, L"STATIC", L"Espacement des barres :",
        0, 24, 498, 180, 18, 0);
    c = prefs_ctl(g_hPrefs, L"COMBOBOX", L"",
        WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST,
        214, 494, 120, 200, IDP_GAP);
    {
        static const int vals[] = { 0, 2, 4, 6, 8, 10, 12, 16 };
        FN_SETWINDOWTHEME swt = theme_set_window_theme();
        WCHAR buf[8];
        int i, sel = 0;
        if (swt && g_dark) swt(c, L"DarkMode_CFD", NULL);
        for (i = 0; i < 8; i++) {
            swprintf(buf, 8, L"%d px", vals[i]);
            SendMessageW(c, CB_ADDSTRING, 0, (LPARAM)buf);
            if (vals[i] == g_gap) sel = i;
        }
        SendMessageW(c, CB_SETCURSEL, (WPARAM)sel, 0);
    }
    prefs_ctl(g_hPrefs, L"BUTTON", L"Police des onglets...",
        WS_TABSTOP | BS_OWNERDRAW, 24, 530, 200, 28, IDP_TABFONT);
    prefs_ctl(g_hPrefs, L"BUTTON", L"Reinitialiser",
        WS_TABSTOP | BS_OWNERDRAW, 234, 530, 200, 28, IDP_TABRESET);

    prefs_ctl(g_hPrefs, L"STATIC", L"Hauteur de ligne arbre :",
        0, 24, 566, 180, 18, 0);
    c = prefs_ctl(g_hPrefs, L"COMBOBOX", L"",
        WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST,
        214, 562, 120, 200, IDP_ROWPAD);
    {
        static const int vals[] = { 0, 2, 4, 6, 8, 10, 12, 16 };
        FN_SETWINDOWTHEME swt = theme_set_window_theme();
        WCHAR buf[8];
        int i, sel = 0;
        if (swt && g_dark) swt(c, L"DarkMode_CFD", NULL);
        for (i = 0; i < 8; i++) {
            swprintf(buf, 8, L"+%d px", vals[i]);
            SendMessageW(c, CB_ADDSTRING, 0, (LPARAM)buf);
            if (vals[i] == (int)g_treeRowPad) sel = i;
        }
        SendMessageW(c, CB_SETCURSEL, (WPARAM)sel, 0);
    }

    prefs_ctl(g_hPrefs, L"BUTTON", L"Fermer",
        WS_TABSTOP | BS_DEFPUSHBUTTON, 336, 600, 98, 30, IDCANCEL);

    EnableWindow(g_hMain, FALSE);
    ShowWindow(g_hPrefs, SW_SHOW);

    while (g_hPrefs && GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (!IsDialogMessageW(g_hPrefs, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    EnableWindow(g_hMain, TRUE);
    SetActiveWindow(g_hMain);
}

void prefs_apply(void)
{
    CHARFORMAT2W cf;

    set_edit_bg(g_defBk);
    memset(&cf, 0, sizeof(cf));
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_COLOR;
    cf.crTextColor = g_defText;
    if (g_defFace[0]) {
        cf.dwMask |= CFM_FACE | CFM_SIZE | CFM_BOLD | CFM_ITALIC |
                     CFM_UNDERLINE | CFM_STRIKEOUT;
        lstrcpynW(cf.szFaceName, g_defFace, LF_FACESIZE);
        cf.yHeight = g_defHeight ? (LONG)g_defHeight : 220;
        cf.dwEffects = g_defEffects;
    }
    SendMessageW(g_hEdit, EM_SETCHARFORMAT, SCF_DEFAULT, (LPARAM)&cf);
    SendMessageW(g_hEdit, EM_SETCHARFORMAT, SCF_ALL, (LPARAM)&cf);
}

void prefs_put_color(const WCHAR *sec, const WCHAR *name, COLORREF c)
{
    WCHAR buf[8];

    swprintf(buf, 8, L"%02X%02X%02X", GetRValue(c), GetGValue(c), GetBValue(c));
    WritePrivateProfileStringW(sec, name, buf, g_iniPath);
}

void prefs_put_uint(const WCHAR *sec, const WCHAR *name, UINT v)
{
    WCHAR buf[16];

    swprintf(buf, 16, L"%u", v);
    WritePrivateProfileStringW(sec, name, buf, g_iniPath);
}

UINT prefs_get_uint(const WCHAR *sec, const WCHAR *name, UINT def)
{
    return GetPrivateProfileIntW(sec, name, def, g_iniPath);
}

void prefs_get_str(const WCHAR *sec, const WCHAR *name, WCHAR *out)
{
    GetPrivateProfileStringW(sec, name, L"", out, LF_FACESIZE, g_iniPath);
}

COLORREF prefs_get_color(const WCHAR *sec, const WCHAR *name, COLORREF def)
{
    WCHAR buf[16];
    unsigned r, g, b;

    GetPrivateProfileStringW(sec, name, L"", buf, 16, g_iniPath);
    if (swscanf(buf, L"%2x%2x%2x", &r, &g, &b) == 3) return RGB(r, g, b);
    return def;
}

void prefs_save(void)
{
    prefs_put_uint(L"theme", L"DarkMode", g_darkMode < 0 ? 2 : (UINT)g_darkMode);
    prefs_put_uint(L"theme", L"AutoNotes", g_autoNotes);
    prefs_put_uint(L"theme", L"AutoTree", g_autoTree);
    prefs_put_color(L"notes", L"BkColor",    g_defBk);
    prefs_put_color(L"notes", L"TextColor",  g_defText);
    WritePrivateProfileStringW(L"notes", L"FontFace", g_defFace, g_iniPath);
    prefs_put_uint(L"notes", L"FontHeight",  g_defHeight);
    prefs_put_uint(L"notes", L"FontEffects", g_defEffects);
    prefs_put_color(L"tree", L"BkColor",    g_treeBk);
    prefs_put_color(L"tree", L"TextColor",  g_treeText);
    WritePrivateProfileStringW(L"tree", L"FontFace", g_treeFace, g_iniPath);
    prefs_put_uint(L"tree", L"FontHeight",  g_treeHeight);
    prefs_put_uint(L"tree", L"FontEffects", g_treeEffects);
    prefs_put_uint(L"tree", L"RowPad", g_treeRowPad);
    WritePrivateProfileStringW(L"tab", L"FontFace", g_tabFace, g_iniPath);
    prefs_put_uint(L"tab", L"FontHeight",  g_tabHeight);
    prefs_put_uint(L"tab", L"FontEffects", g_tabEffects);
    prefs_put_uint(L"palette", L"Count", (UINT)g_nPalette);
    {
        WCHAR key[8];
        int i;
        for (i = 0; i < 10; i++) {
            swprintf(key, 8, L"C%d", i);
            prefs_put_color(L"palette", key, g_palette[i]);
        }
    }
    WritePrivateProfileStringW(L"ui", L"FontFace", g_uiFace, g_iniPath);
    prefs_put_uint(L"ui", L"FontPts", g_uiPts);
    prefs_put_uint(L"ui", L"Gap", (UINT)g_gap);
    prefs_put_uint(L"editor", L"AutoIndent", g_autoIndent);
    WritePrivateProfileStringW(L"backup", L"Dir", g_backupDir, g_iniPath);
}

void prefs_init_path(void)
{
    WCHAR *p;
    DWORD n = GetModuleFileNameW(NULL, g_iniPath, MAX_PATH);

    if (n == 0 || n >= MAX_PATH) { g_iniPath[0] = 0; return; }
    p = g_iniPath + n;
    while (p > g_iniPath && p[-1] != L'\\' && p[-1] != L'/') p--;
    lstrcpynW(p, PREFS_NAME, (int)(MAX_PATH - (p - g_iniPath)));
}

void prefs_load(void)
{
    g_defBk = RGB(255, 255, 255);
    g_defText = RGB(0, 0, 0);
    g_defFace[0] = 0;
    g_defHeight = 0;
    g_defEffects = 0;
    g_treeBk = GetSysColor(COLOR_WINDOW);
    g_treeText = GetSysColor(COLOR_WINDOWTEXT);
    g_treeFace[0] = 0;
    g_treeHeight = 0;
    g_treeEffects = 0;
    g_treeRowPad = 8;
    g_backupDir[0] = 0;
    g_autoIndent = TRUE;
    g_winX = CW_USEDEFAULT;
    g_winY = CW_USEDEFAULT;
    g_winW = 980;
    g_winH = 680;
    g_winMax = FALSE;
    g_darkMode = (int)prefs_get_uint(L"theme", L"DarkMode", 2);
    if (g_darkMode > 1) g_darkMode = -1;
    g_dark = (g_darkMode >= 0) ? g_darkMode : prefs_is_dark();
    g_autoNotes = prefs_get_uint(L"theme", L"AutoNotes", 1);
    g_autoTree = prefs_get_uint(L"theme", L"AutoTree", 1);
    g_winX = (int)prefs_get_uint(L"window", L"X", (UINT)CW_USEDEFAULT);
    g_winY = (int)prefs_get_uint(L"window", L"Y", (UINT)CW_USEDEFAULT);
    g_winW = (int)prefs_get_uint(L"window", L"CX", 980);
    g_winH = (int)prefs_get_uint(L"window", L"CY", 680);
    g_winMax = prefs_get_uint(L"window", L"Max", 0) != 0;
    if (g_autoNotes) {
        g_defBk = g_dark ? RGB(30, 30, 30) : RGB(255, 255, 255);
        g_defText = g_dark ? RGB(220, 220, 220) : RGB(0, 0, 0);
    }
    if (g_autoTree) {
        g_treeBk = g_dark ? RGB(32, 32, 32) : GetSysColor(COLOR_WINDOW);
        g_treeText = g_dark ? RGB(200, 200, 200) : GetSysColor(COLOR_WINDOWTEXT);
    }
    if (GetFileAttributesW(g_iniPath) == INVALID_FILE_ATTRIBUTES) {
        prefs_save();
        return;
    }
    if (!g_autoNotes) {
        g_defBk = prefs_get_color(L"notes", L"BkColor", RGB(255, 255, 255));
        g_defText = prefs_get_color(L"notes", L"TextColor", RGB(0, 0, 0));
    }
    if (!g_autoTree) {
        g_treeBk = prefs_get_color(L"tree", L"BkColor", GetSysColor(COLOR_WINDOW));
        g_treeText = prefs_get_color(L"tree", L"TextColor", GetSysColor(COLOR_WINDOWTEXT));
    }
    g_defHeight = prefs_get_uint(L"notes", L"FontHeight", 0);
    g_defEffects = prefs_get_uint(L"notes", L"FontEffects", 0);
    prefs_get_str(L"notes", L"FontFace", g_defFace);
    g_treeBk = prefs_get_color(L"tree", L"BkColor", GetSysColor(COLOR_WINDOW));
    g_treeText = prefs_get_color(L"tree", L"TextColor", GetSysColor(COLOR_WINDOWTEXT));
    g_treeHeight = prefs_get_uint(L"tree", L"FontHeight", 0);
    g_treeEffects = prefs_get_uint(L"tree", L"FontEffects", 0);
    prefs_get_str(L"tree", L"FontFace", g_treeFace);
    g_treeRowPad = prefs_get_uint(L"tree", L"RowPad", 8);
    g_tabHeight = prefs_get_uint(L"tab", L"FontHeight", 0);
    g_tabEffects = prefs_get_uint(L"tab", L"FontEffects", 0);
    prefs_get_str(L"tab", L"FontFace", g_tabFace);
    {
        static const COLORREF defPal[10] = {
            RGB(0, 0, 0),       RGB(255, 255, 255), RGB(224, 32, 32),
            RGB(32, 160, 32),   RGB(32, 64, 224),   RGB(240, 200, 0),
            RGB(0, 160, 160),   RGB(176, 32, 176),  RGB(0, 0, 0),
            RGB(0, 0, 0)
        };
        WCHAR key[8];
        int i, n;
        n = (int)prefs_get_uint(L"palette", L"Count", 8);
        if (n < 0) n = 0;
        if (n > 10) n = 10;
        for (i = 0; i < 10; i++) {
            swprintf(key, 8, L"C%d", i);
            g_palette[i] = prefs_get_color(L"palette", key, defPal[i]);
        }
        g_nPalette = n;
    }
    prefs_get_str(L"ui", L"FontFace", g_uiFace);
    g_uiPts = prefs_get_uint(L"ui", L"FontPts", 0);
    if (g_uiPts > 72) g_uiPts = 72;
    g_gap = (int)prefs_get_uint(L"ui", L"Gap", 0);
    if (g_gap < 0) g_gap = 0;
    if (g_gap > 16) g_gap = 16;
    GetPrivateProfileStringW(L"backup", L"Dir", L"", g_backupDir, MAX_PATH, g_iniPath);
    g_autoIndent = prefs_get_uint(L"editor", L"AutoIndent", g_autoIndent);
}

BOOL prefs_pick_color(COLORREF *val)
{
    CHOOSECOLORW cc;

    memset(&cc, 0, sizeof(cc));
    cc.lStructSize = sizeof(cc);
    cc.hwndOwner = g_hMain;
    cc.rgbResult = *val;
    cc.lpCustColors = g_custColors;
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (!ChooseColorW(&cc)) return FALSE;
    *val = cc.rgbResult;
    return TRUE;
}

void prefs_bgcolor(void)
{
    if (prefs_pick_color(&g_defBk)) {
        g_autoNotes = 0;
        prefs_apply();
        prefs_save();
        g_dirty = TRUE;
        update_title();
    }
}

void prefs_textcolor(void)
{
    if (prefs_pick_color(&g_defText)) {
        g_autoNotes = 0;
        prefs_apply();
        prefs_save();
        g_dirty = TRUE;
        update_title();
    }
}

void prefs_font(void)
{
    LOGFONTW lf;
    CHOOSEFONTW chf;
    HDC hdc;
    int dpi;

    hdc = GetDC(NULL);
    dpi = GetDeviceCaps(hdc, LOGPIXELSY);
    ReleaseDC(NULL, hdc);

    memset(&lf, 0, sizeof(lf));
    if (g_defFace[0]) {
        lf.lfHeight = g_defHeight ? -MulDiv((LONG)g_defHeight, dpi, 1440) : -MulDiv(11, dpi, 72);
        lf.lfWeight = (g_defEffects & CFE_BOLD) ? FW_BOLD : FW_NORMAL;
        lf.lfItalic = (g_defEffects & CFE_ITALIC) ? TRUE : FALSE;
        lf.lfUnderline = (g_defEffects & CFE_UNDERLINE) ? TRUE : FALSE;
        lf.lfStrikeOut = (g_defEffects & CFE_STRIKEOUT) ? TRUE : FALSE;
        lstrcpynW(lf.lfFaceName, g_defFace, LF_FACESIZE);
    } else if (g_hEdit) {
        CHARFORMAT2W cf;
        memset(&cf, 0, sizeof(cf));
        cf.cbSize = sizeof(cf);
        SendMessageW(g_hEdit, EM_GETCHARFORMAT, SCF_DEFAULT, (LPARAM)&cf);
        if (cf.szFaceName[0]) {
            lf.lfHeight = cf.yHeight ? -MulDiv(cf.yHeight, dpi, 1440) : -MulDiv(11, dpi, 72);
            lf.lfWeight = (cf.dwEffects & CFE_BOLD) ? FW_BOLD : FW_NORMAL;
            lf.lfItalic = (cf.dwEffects & CFE_ITALIC) ? TRUE : FALSE;
            lf.lfUnderline = (cf.dwEffects & CFE_UNDERLINE) ? TRUE : FALSE;
            lf.lfStrikeOut = (cf.dwEffects & CFE_STRIKEOUT) ? TRUE : FALSE;
            lstrcpynW(lf.lfFaceName, cf.szFaceName, LF_FACESIZE);
        }
    }

    memset(&chf, 0, sizeof(chf));
    chf.lStructSize = sizeof(chf);
    chf.hwndOwner = g_hMain;
    chf.lpLogFont = &lf;
    chf.Flags = CF_SCREENFONTS | CF_EFFECTS | CF_INITTOLOGFONTSTRUCT | CF_SCALABLEONLY;
    if (!ChooseFontW(&chf)) return;

    lstrcpynW(g_defFace, lf.lfFaceName, LF_FACESIZE);
    g_defHeight = (UINT)MulDiv(-lf.lfHeight, 1440, dpi);
    if (!g_defHeight) g_defHeight = 220;
    g_defEffects = 0;
    if (lf.lfWeight >= FW_BOLD) g_defEffects |= CFE_BOLD;
    if (lf.lfItalic) g_defEffects |= CFE_ITALIC;
    if (lf.lfUnderline) g_defEffects |= CFE_UNDERLINE;
    if (lf.lfStrikeOut) g_defEffects |= CFE_STRIKEOUT;
    prefs_apply();
    prefs_save();
}

void ui_font_refresh(void)
{
    LOGFONTW lf;
    HFONT old, oldb, *fb[4];

    old = g_hUiFont;
    oldb = g_hUiFontBold;
    ui_font_create();
    if (!g_hUiFont) g_hUiFont = old;
    if (g_hUiFont != old && old) DeleteObject(old);
    if (g_hUiFontBold != oldb && oldb) DeleteObject(oldb);

    if (!g_hTab) return;
    tab_font_apply();
    SendMessageW(g_hFontCombo, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);
    SendMessageW(g_hSizeCombo, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);
    toolbar_combo_fit(g_hFontCombo);
    toolbar_combo_fit(g_hSizeCombo);
    if (GetObjectW(g_hUiFont, sizeof(LOGFONTW), &lf)) {
        int i;
        fb[0] = &g_hFontB; fb[1] = &g_hFontI; fb[2] = &g_hFontU; fb[3] = &g_hFontS;
        for (i = 0; i < 4; i++) {
            LOGFONTW t = lf;
            if (i == 0) t.lfWeight = FW_BOLD;
            else if (i == 1) t.lfItalic = TRUE;
            else if (i == 2) t.lfUnderline = TRUE;
            else t.lfStrikeOut = TRUE;
            if (*fb[i]) DeleteObject(*fb[i]);
            *fb[i] = CreateFontIndirectW(&t);
        }
    }
    SendMessageW(g_hBoldBtn, WM_SETFONT, (WPARAM)g_hFontB, TRUE);
    SendMessageW(g_hItalBtn, WM_SETFONT, (WPARAM)g_hFontI, TRUE);
    SendMessageW(g_hUndBtn, WM_SETFONT, (WPARAM)g_hFontU, TRUE);
    SendMessageW(g_hStrikeBtn, WM_SETFONT, (WPARAM)g_hFontS, TRUE);
    SendMessageW(g_hAlignL, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);
    SendMessageW(g_hAlignC, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);
    SendMessageW(g_hAlignR, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);
    tree_prefs_apply();
    if (g_hMenuBar) InvalidateRect(g_hMenuBar, NULL, TRUE);
    InvalidateRect(g_hMain, NULL, TRUE);
}

void prefs_uifont(void)
{
    LOGFONTW lf;
    CHOOSEFONTW chf;
    HDC hdc;
    int dpi;

    hdc = GetDC(NULL);
    dpi = GetDeviceCaps(hdc, LOGPIXELSY);
    ReleaseDC(NULL, hdc);

    memset(&lf, 0, sizeof(lf));
    if (g_hUiFont) GetObjectW(g_hUiFont, sizeof(LOGFONTW), &lf);
    else lf.lfHeight = -MulDiv(9, dpi, 72);

    memset(&chf, 0, sizeof(chf));
    chf.lStructSize = sizeof(chf);
    chf.hwndOwner = g_hMain;
    chf.lpLogFont = &lf;
    chf.Flags = CF_SCREENFONTS | CF_EFFECTS | CF_INITTOLOGFONTSTRUCT | CF_SCALABLEONLY;
    if (!ChooseFontW(&chf)) return;

    lstrcpynW(g_uiFace, lf.lfFaceName, LF_FACESIZE);
    g_uiPts = (UINT)MulDiv(-lf.lfHeight, 72, dpi);
    if (!g_uiPts) g_uiPts = 9;
    prefs_save();
    ui_font_refresh();
}

void prefs_reset(void)
{
    g_autoNotes = 1;
    g_defBk = g_dark ? RGB(30, 30, 30) : RGB(255, 255, 255);
    g_defText = g_dark ? RGB(220, 220, 220) : RGB(0, 0, 0);
    g_defFace[0] = 0;
    g_defHeight = 0;
    g_defEffects = 0;
    prefs_apply();
    prefs_save();
}

/* Style de l'arbre (TreeView)                                        */


/* Police des onglets : propre ou police UI par defaut */
void tab_font_apply(void)
{
    LOGFONTW lf;
    HDC hdc;
    int dpi;

    if (!g_hTab) return;
    if (g_hTabFont) { DeleteObject(g_hTabFont); g_hTabFont = NULL; }
    if (g_tabFace[0]) {
        hdc = GetDC(NULL);
        dpi = GetDeviceCaps(hdc, LOGPIXELSY);
        ReleaseDC(NULL, hdc);
        memset(&lf, 0, sizeof(lf));
        lf.lfHeight = g_tabHeight
            ? -MulDiv((LONG)g_tabHeight, dpi, 1440) : -MulDiv(11, dpi, 72);
        lf.lfWeight = (g_tabEffects & CFE_BOLD) ? FW_BOLD : FW_NORMAL;
        lf.lfItalic = (g_tabEffects & CFE_ITALIC) ? TRUE : FALSE;
        lf.lfUnderline = (g_tabEffects & CFE_UNDERLINE) ? TRUE : FALSE;
        lf.lfStrikeOut = (g_tabEffects & CFE_STRIKEOUT) ? TRUE : FALSE;
        lf.lfCharSet = DEFAULT_CHARSET;
        lstrcpynW(lf.lfFaceName, g_tabFace, LF_FACESIZE);
        g_hTabFont = CreateFontIndirectW(&lf);
    }
    SendMessageW(g_hTab, WM_SETFONT,
        (WPARAM)(g_hTabFont ? g_hTabFont : g_hUiFont), TRUE);
    SendMessageW(g_hTab, TCM_SETMINTABWIDTH, 0, 0);
}

void tree_prefs_apply(void)
{
    LOGFONTW lf;
    HFONT hf;
    HDC hdc;
    int dpi;

    if (g_hTreeFont) { DeleteObject(g_hTreeFont); g_hTreeFont = NULL; }
    TreeView_SetBkColor(g_hTree, g_treeBk);
    TreeView_SetTextColor(g_hTree, g_treeText);
    if (g_treeFace[0]) {
        hdc = GetDC(NULL);
        dpi = GetDeviceCaps(hdc, LOGPIXELSY);
        ReleaseDC(NULL, hdc);
        memset(&lf, 0, sizeof(lf));
        lf.lfHeight = g_treeHeight ? -MulDiv((LONG)g_treeHeight, dpi, 1440) : -MulDiv(11, dpi, 72);
        lf.lfWeight = (g_treeEffects & CFE_BOLD) ? FW_BOLD : FW_NORMAL;
        lf.lfItalic = (g_treeEffects & CFE_ITALIC) ? TRUE : FALSE;
        lf.lfUnderline = (g_treeEffects & CFE_UNDERLINE) ? TRUE : FALSE;
        lf.lfStrikeOut = (g_treeEffects & CFE_STRIKEOUT) ? TRUE : FALSE;
        lf.lfCharSet = DEFAULT_CHARSET;
        lstrcpynW(lf.lfFaceName, g_treeFace, LF_FACESIZE);
        g_hTreeFont = CreateFontIndirectW(&lf);
    }
    hf = g_hTreeFont ? g_hTreeFont : g_hUiFont;
    SendMessageW(g_hTree, WM_SETFONT, (WPARAM)hf, TRUE);
    TreeView_SetIndent(g_hTree, TREE_INDENT);
    {
        HDC dc = GetDC(g_hTree);
        HFONT of = (HFONT)SelectObject(dc, hf);
        TEXTMETRICW tm;
        GetTextMetricsW(dc, &tm);
        TreeView_SetItemHeight(g_hTree,
            tm.tmHeight + tm.tmExternalLeading + (int)g_treeRowPad);
        SelectObject(dc, of);
        ReleaseDC(g_hTree, dc);
    }
    InvalidateRect(g_hTree, NULL, TRUE);
}

void tree_prefs_font(void)
{
    LOGFONTW lf;
    CHOOSEFONTW chf;
    HDC hdc;
    int dpi;

    hdc = GetDC(NULL);
    dpi = GetDeviceCaps(hdc, LOGPIXELSY);
    ReleaseDC(NULL, hdc);

    memset(&lf, 0, sizeof(lf));
    if (!GetObjectW(g_hTreeFont ? g_hTreeFont : g_hUiFont,
            sizeof(LOGFONTW), &lf))
        lf.lfHeight = -MulDiv(11, dpi, 72);

    memset(&chf, 0, sizeof(chf));
    chf.lStructSize = sizeof(chf);
    chf.hwndOwner = g_hMain;
    chf.lpLogFont = &lf;
    chf.Flags = CF_SCREENFONTS | CF_EFFECTS | CF_INITTOLOGFONTSTRUCT | CF_SCALABLEONLY;
    if (!ChooseFontW(&chf)) return;

    lstrcpynW(g_treeFace, lf.lfFaceName, LF_FACESIZE);
    g_treeHeight = (UINT)MulDiv(-lf.lfHeight, 1440, dpi);
    if (!g_treeHeight) g_treeHeight = 220;
    g_treeEffects = 0;
    if (lf.lfWeight >= FW_BOLD) g_treeEffects |= CFE_BOLD;
    if (lf.lfItalic) g_treeEffects |= CFE_ITALIC;
    if (lf.lfUnderline) g_treeEffects |= CFE_UNDERLINE;
    if (lf.lfStrikeOut) g_treeEffects |= CFE_STRIKEOUT;
    tree_prefs_apply();
    prefs_save();
}

void tab_prefs_font(void)
{
    LOGFONTW lf;
    CHOOSEFONTW chf;
    HDC hdc;
    int dpi;

    hdc = GetDC(NULL);
    dpi = GetDeviceCaps(hdc, LOGPIXELSY);
    ReleaseDC(NULL, hdc);

    memset(&lf, 0, sizeof(lf));
    if (!GetObjectW(g_hTabFont ? g_hTabFont : g_hUiFont,
            sizeof(LOGFONTW), &lf))
        lf.lfHeight = -MulDiv(11, dpi, 72);

    memset(&chf, 0, sizeof(chf));
    chf.lStructSize = sizeof(chf);
    chf.hwndOwner = g_hMain;
    chf.lpLogFont = &lf;
    chf.Flags = CF_SCREENFONTS | CF_EFFECTS | CF_INITTOLOGFONTSTRUCT | CF_SCALABLEONLY;
    if (!ChooseFontW(&chf)) return;

    lstrcpynW(g_tabFace, lf.lfFaceName, LF_FACESIZE);
    g_tabHeight = (UINT)MulDiv(-lf.lfHeight, 1440, dpi);
    if (!g_tabHeight) g_tabHeight = 220;
    g_tabEffects = 0;
    if (lf.lfWeight >= FW_BOLD) g_tabEffects |= CFE_BOLD;
    if (lf.lfItalic) g_tabEffects |= CFE_ITALIC;
    if (lf.lfUnderline) g_tabEffects |= CFE_UNDERLINE;
    if (lf.lfStrikeOut) g_tabEffects |= CFE_STRIKEOUT;
    tab_font_apply();
    prefs_save();
}

void tab_prefs_reset(void)
{
    g_tabFace[0] = 0;
    g_tabHeight = 0;
    g_tabEffects = 0;
    tab_font_apply();
    prefs_save();
}

void tree_prefs_reset(void)
{
    g_autoTree = 1;
    tree_colors_set(g_dark ? RGB(32, 32, 32) : GetSysColor(COLOR_WINDOW),
        g_dark ? RGB(200, 200, 200) : GetSysColor(COLOR_WINDOWTEXT));
    g_treeFace[0] = 0;
    g_treeHeight = 0;
    g_treeEffects = 0;
    tree_prefs_apply();
    prefs_save();
}

