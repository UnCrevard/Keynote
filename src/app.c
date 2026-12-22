#include "mininote.h"

/* definitions des variables globales partagees */
/* ------------------------------------------------------------------ */

/* Globals                                                             */
HINSTANCE g_hInst;

HWND   g_hMain, g_hTab, g_hTree, g_hEdit, g_hSplit, g_hPrompt, g_hPrefs, g_hFind;

HWND   g_hMenuBar;

HMENU  g_menuPop[MENUBAR_MAX];

WCHAR  g_menuTxt[MENUBAR_MAX][64];

int    g_nMenuPop, g_menuHot = -1, g_menuOpen = -1, g_menuTrack;

int    g_menuNext = -1;

HACCEL g_hAccel;

HHOOK  g_menuHook;

BOOK **g_books;

int    g_nBooks, g_curBook = -1;

NOTE  *g_curNote;

WCHAR  g_file[MAX_PATH];

BOOL   g_dirty, g_loading, g_treeLock, g_drag, g_promptOk, g_dragTree;

NOTE  *g_dragNote, *g_dropNote;

int    g_dropMode;

int    g_treeWidth = 230;

int    g_winX = CW_USEDEFAULT, g_winY = CW_USEDEFAULT;
int    g_winW = 980, g_winH = 680;
BOOL   g_winMax = FALSE;

BOOL   g_wordWrap = TRUE;

BOOL   g_autoIndent = TRUE;

int    g_gap = 0;         /* espacement menu/toolbar/onglets/notes */
int    g_loadAppend = 0;  /* doc_load_from : ajouter au document */
WCHAR  g_tabFace[LF_FACESIZE];

UINT   g_tabHeight;       /* en twips, 0 = police UI */
UINT   g_treeRowPad = 8;  /* air vertical des lignes de l'arbre (px) */
DWORD  g_tabEffects;

HFONT  g_hTabFont;

HWND   g_hPalBtn[10];

HWND   g_hPalAdd;

COLORREF g_palette[10] ={
    RGB(0, 0, 0),       RGB(255, 255, 255), RGB(224, 32, 32), RGB(32, 160, 32),
    RGB(32, 64, 224),   RGB(240, 200, 0),   RGB(0, 160, 160), RGB(176, 32, 176),
    RGB(0, 0, 0),       RGB(0, 0, 0)
};

int    g_nPalette = 8;

COLORREF g_lastInk = RGB(0, 0, 0);

UINT   g_noteCounter;

COLORREF g_custColors[16];

WCHAR  g_promptText[256];

WCHAR  g_iniPath[MAX_PATH];

WCHAR  g_backupDir[MAX_PATH];

WCHAR  g_uiFace[LF_FACESIZE];

UINT   g_uiPts;

WCHAR  g_mru[MRU_MAX][MAX_PATH];

int    g_nMru;

HMENU  g_hFileMenu;

BOOL   g_dark;

int    g_darkMode = -1;   /* -1 = suit le systeme, 0 = clair, 1 = sombre */
HBRUSH g_hbrMain;

UINT   g_autoNotes = 1, g_autoTree = 1;

COLORREF g_editBk = RGB(255, 255, 255);

HWND   g_hFontCombo, g_hSizeCombo;

HWND   g_hBoldBtn, g_hItalBtn, g_hUndBtn, g_hStrikeBtn;

HWND   g_hAlignL, g_hAlignC, g_hAlignR, g_hInkBtn, g_hBkgBtn;

HFONT  g_hFontB, g_hFontI, g_hFontU, g_hFontS;

BOOL   g_tbBold, g_tbItal, g_tbUnd, g_tbStrike;

WORD   g_tbAlign;

HFONT  g_hUiFont, g_hUiFontBold;

HBRUSH g_hbrTabSel, g_hbrAccent, g_hbrCtl, g_hbrMenu;

COLORREF g_accent;

WNDPROC g_tabOldProc;

BOOL   g_tbSync;

COLORREF g_defBk = RGB(255, 255, 255);

COLORREF g_defText = RGB(0, 0, 0);

WCHAR  g_defFace[LF_FACESIZE];

UINT   g_defHeight;          /* en twips, 0 = valeur par defaut */
DWORD  g_defEffects;

COLORREF g_treeBk, g_treeText;

WCHAR  g_treeFace[LF_FACESIZE];

UINT   g_treeHeight;         /* en twips, 0 = valeur par defaut */
DWORD  g_treeEffects;

HFONT  g_hTreeFont;

/* Menu contextuel des onglets (clic droit) */
int g_tabDrag = -1;

BOOL g_tabDragging = FALSE;

int g_tabDropX = -1;

/* ------------------------------------------------------------------ */

/* Petites utilites                                                    */
void *xmalloc(size_t n)
{
    void *p = malloc(n ? n : 1);
    if (!p) { MessageBoxW(NULL, L"Memoire insuffisante", APP_NAME, MB_ICONERROR); exit(1); }
    return p;
}

void *xrealloc(void *p, size_t n)
{
    void *q = realloc(p, n ? n : 1);
    if (!q) { MessageBoxW(NULL, L"Memoire insuffisante", APP_NAME, MB_ICONERROR); exit(1); }
    return q;
}

WCHAR *xwcsdup(const WCHAR *s)
{
    size_t n = (wcslen(s) + 1) * sizeof(WCHAR);
    WCHAR *d = xmalloc(n);
    memcpy(d, s, n);
    return d;
}

WCHAR *utf8_to_wide(const BYTE *s, UINT slen)
{
    int n = MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)slen, NULL, 0);
    WCHAR *w;
    if (n < 0) n = 0;
    w = xmalloc(((size_t)n + 1) * sizeof(WCHAR));
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)slen, w, n);
    w[n] = 0;
    return w;
}

char *wide_to_utf8(const WCHAR *s, UINT *outLen)
{
    int n = WideCharToMultiByte(CP_UTF8, 0, s, -1, NULL, 0, NULL, NULL);
    char *b;
    if (n < 1) n = 1;
    b = xmalloc((size_t)n);
    WideCharToMultiByte(CP_UTF8, 0, s, -1, b, n, NULL, NULL);
    *outLen = (UINT)n; /* inclut le terminateur */
    return b;
}

void update_title(void)
{
    WCHAR t[MAX_PATH + 64];
    const WCHAR *fn = g_file[0] ? g_file : L"Sans titre.notes";
    swprintf(t, MAX_PATH + 64, L"%s%s - %s", g_dirty ? L"*" : L"", APP_NAME, fn);
    SetWindowTextW(g_hMain, t);
}

/* ------------------------------------------------------------------ */

/* Document : nouveau / sauvegarde / chargement                        */
void tabs_rebuild(void)
{
    int i;
    TabCtrl_DeleteAllItems(g_hTab);
    for (i = 0; i < g_nBooks; i++) {
        TCITEMW ti;
        memset(&ti, 0, sizeof(ti));
        ti.mask = TCIF_TEXT;
        ti.pszText = g_books[i]->name;
        TabCtrl_InsertItem(g_hTab, i, &ti);
    }
    if (g_nBooks > 0) TabCtrl_SetCurSel(g_hTab, g_curBook);
}

/* ------------------------------------------------------------------ */

/* Boite de saisie modale (renommer un onglet)                         */


/* Renvoie le texte saisi (buffer statique) ou NULL si annule. */
LRESULT CALLBACK prompt_proc(HWND h, UINT msg, WPARAM w, LPARAM l)
{
    switch (msg) {
    case WM_COMMAND:
        if (LOWORD(w) == IDOK) {
            GetWindowTextW(GetDlgItem(h, ID_EDIT), g_promptText, 256);
            g_promptOk = TRUE;
            g_hPrompt = NULL;
            DestroyWindow(h);
            return 0;
        }
        if (LOWORD(w) == IDCANCEL) {
            g_hPrompt = NULL;
            DestroyWindow(h);
            return 0;
        }
        break;
    case WM_CLOSE:
        g_hPrompt = NULL;
        DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        if (g_hPrompt == h) g_hPrompt = NULL;
        break;
    }
    return DefWindowProcW(h, msg, w, l);
}

void ui_font_create(void)
{
    LOGFONTW lf;
    HDC hdc = GetDC(NULL);
    int dpi = GetDeviceCaps(hdc, LOGPIXELSY);

    ReleaseDC(NULL, hdc);
    memset(&lf, 0, sizeof(lf));
    lf.lfHeight = -MulDiv(g_uiPts ? (int)g_uiPts : 9, dpi, 72);
    lf.lfWeight = FW_NORMAL;
    lf.lfCharSet = DEFAULT_CHARSET;
    if (g_uiFace[0]) lstrcpynW(lf.lfFaceName, g_uiFace, LF_FACESIZE);
    else lstrcpynW(lf.lfFaceName, L"Segoe UI", LF_FACESIZE);
    g_hUiFont = CreateFontIndirectW(&lf);
    lf.lfWeight = FW_BOLD;
    g_hUiFontBold = CreateFontIndirectW(&lf);
}

const WCHAR *prompt(HWND owner, const WCHAR *caption, const WCHAR *label, const WCHAR *def)
{
    static BOOL registered = FALSE;
    RECT rc;
    HFONT hf = g_hUiFont ? g_hUiFont : (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    HWND ctl;
    MSG msg;

    g_promptText[0] = 0;
    g_promptOk = FALSE;

    if (!registered) {
        WNDCLASSW wc;
        memset(&wc, 0, sizeof(wc));
        wc.lpfnWndProc = prompt_proc;
        wc.hInstance = g_hInst;
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = PROMPT_CLASS;
        RegisterClassW(&wc);
        registered = TRUE;
    }

    rc.left = 0; rc.top = 0; rc.right = 360; rc.bottom = 120;
    AdjustWindowRectEx(&rc, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, FALSE, 0);

    g_hPrompt = CreateWindowExW(0, PROMPT_CLASS, caption,
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
        CW_USEDEFAULT, CW_USEDEFAULT, rc.right - rc.left, rc.bottom - rc.top,
        owner, NULL, g_hInst, NULL);
    if (!g_hPrompt) return NULL;

    ctl = CreateWindowExW(0, L"STATIC", label, WS_CHILD | WS_VISIBLE,
        12, 12, 320, 20, g_hPrompt, NULL, g_hInst, NULL);
    SendMessageW(ctl, WM_SETFONT, (WPARAM)hf, TRUE);

    ctl = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", def,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
        12, 36, 320, 24, g_hPrompt, (HMENU)(INT_PTR)ID_EDIT, g_hInst, NULL);
    SendMessageW(ctl, WM_SETFONT, (WPARAM)hf, TRUE);
    SetFocus(ctl);
    SendMessageW(ctl, EM_SETSEL, 0, -1);

    ctl = CreateWindowExW(0, L"BUTTON", L"OK",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
        148, 74, 88, 28, g_hPrompt, (HMENU)(INT_PTR)IDOK, g_hInst, NULL);
    SendMessageW(ctl, WM_SETFONT, (WPARAM)hf, TRUE);

    ctl = CreateWindowExW(0, L"BUTTON", L"Annuler",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP,
        244, 74, 88, 28, g_hPrompt, (HMENU)(INT_PTR)IDCANCEL, g_hInst, NULL);
    SendMessageW(ctl, WM_SETFONT, (WPARAM)hf, TRUE);

    EnableWindow(owner, FALSE);
    ShowWindow(g_hPrompt, SW_SHOW);

    while (g_hPrompt && GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (!IsDialogMessageW(g_hPrompt, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    EnableWindow(owner, TRUE);
    SetActiveWindow(owner);
    return g_promptOk ? g_promptText : NULL;
}

/* ------------------------------------------------------------------ */

/* Barre d'outils                                                      */
int CALLBACK font_enum_cb(const LOGFONTW *lf, const TEXTMETRICW *tm,
                                 DWORD type, LPARAM lp)
{
    HWND cb = (HWND)lp;

    (void)tm; (void)type;
    if (SendMessageW(cb, CB_FINDSTRINGEXACT, -1, (LPARAM)lf->lfFaceName) == CB_ERR)
        SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)lf->lfFaceName);
    return 1;
}

/* Force la hauteur du champ visible des combobox a la bande outil (22 px) */
void toolbar_combo_fit(HWND cb)
{
    RECT rc;
    int field = TOOL_H - 4;

    if (!cb) return;
    GetWindowRect(cb, &rc);
    SendMessageW(cb, CB_SETITEMHEIGHT, (WPARAM)-1, field);
    SendMessageW(cb, CB_SETITEMHEIGHT, 0, field);
    SetWindowPos(cb, NULL, 0, 0, rc.right - rc.left, TOOL_H + 200,
        SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

/* Positions verticales avec espacement reglable entre les bandes */
int tool_y(void)   { return MENU_H + g_gap; }

int tabs_y(void)   { return MENU_H + g_gap + TOOL_H + g_gap; }

int client_y(void) { return tabs_y() + TAB_H + g_gap; }

void toolbar_reposition(void)
{
    HWND list[22];
    int i, y = tool_y();

    list[0] = g_hFontCombo; list[1] = g_hSizeCombo;
    list[2] = g_hBoldBtn;   list[3] = g_hItalBtn;
    list[4] = g_hUndBtn;    list[5] = g_hStrikeBtn;
    list[6] = g_hAlignL;    list[7] = g_hAlignC;  list[8] = g_hAlignR;
    list[9] = g_hInkBtn;    list[10] = g_hBkgBtn;
    for (i = 0; i < 10; i++) list[11 + i] = g_hPalBtn[i];
    list[21] = g_hPalAdd;
    for (i = 0; i < 22; i++) {
        RECT rc;
        POINT pt;
        if (!list[i]) continue;
        GetWindowRect(list[i], &rc);
        pt.x = rc.left; pt.y = rc.top;
        ScreenToClient(g_hMain, &pt);
        SetWindowPos(list[i], NULL, pt.x, y, 0, 0,
            SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

void gap_apply(void)
{
    toolbar_reposition();
    layout();
    InvalidateRect(g_hMain, NULL, FALSE);
}

/* Survol des boutons owner-draw de la toolbar                          */
static int g_tbHot = -1;

static void tb_hot_colors(COLORREF *hover, COLORREF *press)
{
    *hover = g_dark ? RGB(50, 60, 70) : RGB(226, 240, 252);
    *press = g_dark ? RGB(63, 73, 84) : RGB(204, 228, 247);
}

static LRESULT CALLBACK tb_btn_proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    WNDPROC old = (WNDPROC)GetWindowLongPtrW(h, GWLP_USERDATA);
    int id = (int)GetDlgCtrlID(h);

    switch (m) {
    case WM_MOUSEMOVE:
        if (g_tbHot != id) {
            HWND prev;
            int prevHot = g_tbHot;
            g_tbHot = id;
            InvalidateRect(h, NULL, TRUE);
            prev = (prevHot >= 0) ? GetDlgItem(GetParent(h), prevHot) : NULL;
            if (prev) InvalidateRect(prev, NULL, TRUE);
        }
        if (!GetPropW(h, L"tbTrack")) {
            TRACKMOUSEEVENT tme;
            memset(&tme, 0, sizeof(tme));
            tme.cbSize = sizeof(tme);
            tme.dwFlags = TME_LEAVE;
            tme.hwndTrack = h;
            if (TrackMouseEvent(&tme)) SetPropW(h, L"tbTrack", (HANDLE)1);
        }
        break;
    case WM_MOUSELEAVE:
        RemovePropW(h, L"tbTrack");
        if (g_tbHot == id) {
            g_tbHot = -1;
            InvalidateRect(h, NULL, TRUE);
        }
        return 0;
    }
    return CallWindowProcW(old, h, m, w, l);
}

static void tb_btn_subclass(HWND h)
{
    WNDPROC old = (WNDPROC)SetWindowLongPtrW(h, GWLP_WNDPROC,
        (LONG_PTR)(INT_PTR)tb_btn_proc);
    SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)(INT_PTR)old);
}

void toolbar_create(HWND parent)
{
    HDC hdc;
    LOGFONTW lf, bf;
    HFONT gui = g_hUiFont ? g_hUiFont : (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    static const int sizes[] = { 8, 9, 10, 11, 12, 14, 16, 18, 20, 22, 24, 28, 36, 48, 72 };
    WCHAR buf[16];
    int i;

    g_hFontCombo = CreateWindowExW(0, L"COMBOBOX", NULL,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST | CBS_SORT,
        4, tool_y(), 210, 240, parent, (HMENU)(INT_PTR)IDT_FONT, g_hInst, NULL);
    g_hSizeCombo = CreateWindowExW(0, L"COMBOBOX", NULL,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWN,
        220, tool_y(), 56, 240, parent, (HMENU)(INT_PTR)IDT_SIZE, g_hInst, NULL);

    g_hBoldBtn = CreateWindowExW(0, L"BUTTON", L"B",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
        284, tool_y(), 26, 22, parent, (HMENU)(INT_PTR)IDT_BOLD, g_hInst, NULL);
    g_hItalBtn = CreateWindowExW(0, L"BUTTON", L"I",
        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        312, tool_y(), 26, 22, parent, (HMENU)(INT_PTR)IDT_ITAL, g_hInst, NULL);
    g_hUndBtn = CreateWindowExW(0, L"BUTTON", L"U",
        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        340, tool_y(), 26, 22, parent, (HMENU)(INT_PTR)IDT_UND, g_hInst, NULL);
    g_hStrikeBtn = CreateWindowExW(0, L"BUTTON", L"S",
        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        368, tool_y(), 26, 22, parent, (HMENU)(INT_PTR)IDT_STRIKE, g_hInst, NULL);

    g_hAlignL = CreateWindowExW(0, L"BUTTON", L"\x2190",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
        404, tool_y(), 26, 22, parent, (HMENU)(INT_PTR)IDT_ALIGN_L, g_hInst, NULL);
    g_hAlignC = CreateWindowExW(0, L"BUTTON", L"\x2261",
        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        432, tool_y(), 26, 22, parent, (HMENU)(INT_PTR)IDT_ALIGN_C, g_hInst, NULL);
    g_hAlignR = CreateWindowExW(0, L"BUTTON", L"\x2192",
        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        460, tool_y(), 26, 22, parent, (HMENU)(INT_PTR)IDT_ALIGN_R, g_hInst, NULL);

    g_hInkBtn = CreateWindowExW(0, L"BUTTON", L"A",
        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        496, tool_y(), 46, 22, parent, (HMENU)(INT_PTR)IDT_INK, g_hInst, NULL);
    g_hBkgBtn = CreateWindowExW(0, L"BUTTON", L"F",
        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        546, tool_y(), 46, 22, parent, (HMENU)(INT_PTR)IDT_BKG, g_hInst, NULL);

    for (i = 0; i < 10; i++) {
        g_hPalBtn[i] = CreateWindowExW(0, L"BUTTON", L"",
            WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
            PAL_X0 + i * PAL_W, tool_y(), 16, 22, parent,
            (HMENU)(INT_PTR)(IDT_PAL0 + i), g_hInst, NULL);
    }
    g_hPalAdd = CreateWindowExW(0, L"BUTTON", L"+",
        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        PAL_X0 + g_nPalette * PAL_W, tool_y(), 16, 22, parent,
        (HMENU)(INT_PTR)IDT_PALADD, g_hInst, NULL);
    palette_apply();

    tb_btn_subclass(g_hBoldBtn);
    tb_btn_subclass(g_hItalBtn);
    tb_btn_subclass(g_hUndBtn);
    tb_btn_subclass(g_hStrikeBtn);
    tb_btn_subclass(g_hAlignL);
    tb_btn_subclass(g_hAlignC);
    tb_btn_subclass(g_hAlignR);
    tb_btn_subclass(g_hInkBtn);
    tb_btn_subclass(g_hBkgBtn);
    for (i = 0; i < 10; i++) tb_btn_subclass(g_hPalBtn[i]);
    tb_btn_subclass(g_hPalAdd);

    hdc = GetDC(NULL);
    memset(&lf, 0, sizeof(lf));
    lf.lfCharSet = DEFAULT_CHARSET;
    EnumFontFamiliesExW(hdc, &lf, font_enum_cb, (LPARAM)g_hFontCombo, 0);
    ReleaseDC(NULL, hdc);

    for (i = 0; i < (int)(sizeof(sizes) / sizeof(sizes[0])); i++) {
        swprintf(buf, 16, L"%d", sizes[i]);
        SendMessageW(g_hSizeCombo, CB_ADDSTRING, 0, (LPARAM)buf);
    }

    GetObjectW(gui, sizeof(LOGFONTW), &bf);
    bf.lfWeight = FW_BOLD;
    g_hFontB = CreateFontIndirectW(&bf);
    GetObjectW(gui, sizeof(LOGFONTW), &bf);
    bf.lfItalic = TRUE;
    g_hFontI = CreateFontIndirectW(&bf);
    GetObjectW(gui, sizeof(LOGFONTW), &bf);
    bf.lfUnderline = TRUE;
    g_hFontU = CreateFontIndirectW(&bf);
    GetObjectW(gui, sizeof(LOGFONTW), &bf);
    bf.lfStrikeOut = TRUE;
    g_hFontS = CreateFontIndirectW(&bf);

    SendMessageW(g_hFontCombo, WM_SETFONT, (WPARAM)gui, TRUE);
    SendMessageW(g_hSizeCombo, WM_SETFONT, (WPARAM)gui, TRUE);
    toolbar_combo_fit(g_hFontCombo);
    toolbar_combo_fit(g_hSizeCombo);
    SendMessageW(g_hBoldBtn, WM_SETFONT, (WPARAM)g_hFontB, TRUE);
    SendMessageW(g_hItalBtn, WM_SETFONT, (WPARAM)g_hFontI, TRUE);
    SendMessageW(g_hUndBtn, WM_SETFONT, (WPARAM)g_hFontU, TRUE);
    SendMessageW(g_hStrikeBtn, WM_SETFONT, (WPARAM)g_hFontS, TRUE);
    SendMessageW(g_hAlignL, WM_SETFONT, (WPARAM)gui, TRUE);
    SendMessageW(g_hAlignC, WM_SETFONT, (WPARAM)gui, TRUE);
    SendMessageW(g_hAlignR, WM_SETFONT, (WPARAM)gui, TRUE);
}

void toolbar_sync(void)
{
    CHARFORMAT2W cf;
    PARAFORMAT pf;
    int idx, pts;
    WCHAR buf[16];

    if (!g_hFontCombo || !g_hEdit) return;
    g_tbSync = TRUE;
    fmt_get(&cf);
    idx = (int)SendMessageW(g_hFontCombo, CB_FINDSTRINGEXACT, -1, (LPARAM)cf.szFaceName);
    SendMessageW(g_hFontCombo, CB_SETCURSEL, (idx >= 0) ? (WPARAM)idx : (WPARAM)-1, 0);
    pts = (int)((cf.yHeight + 10) / 20);
    if (pts > 0) {
        swprintf(buf, 16, L"%d", pts);
        SetWindowTextW(g_hSizeCombo, buf);
    }
    g_tbBold = (cf.dwEffects & CFE_BOLD) != 0;
    g_tbItal = (cf.dwEffects & CFE_ITALIC) != 0;
    g_tbUnd = (cf.dwEffects & CFE_UNDERLINE) != 0;
    g_tbStrike = (cf.dwEffects & CFE_STRIKEOUT) != 0;
    memset(&pf, 0, sizeof(pf));
    pf.cbSize = sizeof(pf);
    SendMessageW(g_hEdit, EM_GETPARAFORMAT, 0, (LPARAM)&pf);
    g_tbAlign = pf.wAlignment;
    InvalidateRect(g_hBoldBtn, NULL, TRUE);
    InvalidateRect(g_hItalBtn, NULL, TRUE);
    InvalidateRect(g_hUndBtn, NULL, TRUE);
    InvalidateRect(g_hStrikeBtn, NULL, TRUE);
    InvalidateRect(g_hAlignL, NULL, TRUE);
    InvalidateRect(g_hAlignC, NULL, TRUE);
    InvalidateRect(g_hAlignR, NULL, TRUE);
    g_tbSync = FALSE;
}

COLORREF toolbar_ink_color(void)
{
    CHARFORMAT2W cf;

    fmt_get(&cf);
    if (cf.dwEffects & CFE_AUTOCOLOR) return g_dark ? RGB(220, 220, 220) : RGB(0, 0, 0);
    return cf.crTextColor;
}

COLORREF toolbar_bk_color(void)
{
    CHARFORMAT2W cf;

    fmt_get(&cf);
    if (cf.dwEffects & CFE_AUTOBACKCOLOR) return g_editBk;
    return cf.crBackColor;
}

void allow_dark_mode_app(void)
{
    static BOOL done;
    HMODULE m;

    if (done) return;
    done = TRUE;
    m = LoadLibraryW(L"uxtheme.dll");
    if (m) {
        FN_ALLOWDARK f = (FN_ALLOWDARK)(void *)GetProcAddress(m, MAKEINTRESOURCEA(135));
        if (f) f(TRUE);
    }
}

COLORREF ui_accent_color(void)
{
    HKEY k;
    DWORD v = 0, type = 0, sz = sizeof(v);

    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\DWM",
            0, KEY_QUERY_VALUE, &k) == ERROR_SUCCESS) {
        if (RegQueryValueExW(k, L"AccentColor", NULL, &type, (BYTE *)&v, &sz) != ERROR_SUCCESS
                || type != REG_DWORD)
            v = 0;
        RegCloseKey(k);
    }
    if (!v) return g_dark ? RGB(76, 194, 255) : RGB(0, 120, 215);
    return RGB(v & 0xFF, (v >> 8) & 0xFF, (v >> 16) & 0xFF);
}

FN_SETWINDOWTHEME theme_set_window_theme(void)
{
    static FN_SETWINDOWTHEME fn;
    HMODULE m;

    if (!fn) {
        m = LoadLibraryW(L"uxtheme.dll");
        if (m) fn = (FN_SETWINDOWTHEME)(void *)GetProcAddress(m, "SetWindowTheme");
    }
    return fn;
}

BOOL prefs_is_dark(void)
{
    HKEY k;
    DWORD v = 1, type = 0, sz = sizeof(v);

    if (RegOpenKeyExW(HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
            0, KEY_QUERY_VALUE, &k) == ERROR_SUCCESS) {
        if (RegQueryValueExW(k, L"AppsUseLightTheme", NULL, &type, (BYTE *)&v, &sz) != ERROR_SUCCESS
                || type != REG_DWORD)
            v = 1;
        RegCloseKey(k);
    }
    return v == 0;
}

void apply_dark_titlebar(HWND h, BOOL dark)
{
    BOOL on = dark;

    if (DwmSetWindowAttribute(h, DWMWA_USE_IMMERSIVE_DARK_MODE, &on, sizeof(on)) != S_OK)
        DwmSetWindowAttribute(h, 19, &on, sizeof(on));
}

void theme_apply(void)
{
    FN_SETWINDOWTHEME swt;

    allow_dark_mode_app();
    if (g_hbrMain) DeleteObject(g_hbrMain);
    g_hbrMain = CreateSolidBrush(g_dark ? RGB(32, 32, 32) : GetSysColor(COLOR_BTNFACE));
    if (g_hbrTabSel) DeleteObject(g_hbrTabSel);
    if (g_hbrAccent) DeleteObject(g_hbrAccent);
    if (g_hbrCtl) DeleteObject(g_hbrCtl);
    if (g_hbrMenu) DeleteObject(g_hbrMenu);
    g_hbrTabSel = CreateSolidBrush(g_dark ? RGB(38, 62, 89) : RGB(229, 241, 251));
    g_hbrMenu = CreateSolidBrush(g_dark ? RGB(32, 32, 32) : GetSysColor(COLOR_BTNFACE));
    g_accent = ui_accent_color();
    g_hbrAccent = CreateSolidBrush(g_accent);
    g_hbrCtl = g_dark ? CreateSolidBrush(RGB(43, 43, 43)) : NULL;
    if (g_hMain) apply_dark_titlebar(g_hMain, g_dark);
    if (g_autoNotes) {
        g_defBk = g_dark ? RGB(30, 30, 30) : RGB(255, 255, 255);
        g_defText = g_dark ? RGB(220, 220, 220) : RGB(0, 0, 0);
    }
    if (g_autoTree) {
        tree_colors_set(g_dark ? RGB(32, 32, 32) : GetSysColor(COLOR_WINDOW),
            g_dark ? RGB(200, 200, 200) : GetSysColor(COLOR_WINDOWTEXT));
    }
    if (!g_hTree || !g_hEdit) return;
    swt = theme_set_window_theme();
    if (swt) {
        swt(g_hTree, g_dark ? L"DarkMode_Explorer" : L"Explorer", NULL);
        if (g_hFontCombo) {
            HWND ce;
            swt(g_hFontCombo, g_dark ? L"DarkMode_CFD" : L"", NULL);
            swt(g_hSizeCombo, g_dark ? L"DarkMode_CFD" : L"", NULL);
            ce = GetWindow(g_hFontCombo, GW_CHILD);
            if (ce) swt(ce, g_dark ? L"DarkMode_Explorer" : L"", NULL);
            ce = GetWindow(g_hSizeCombo, GW_CHILD);
            if (ce) swt(ce, g_dark ? L"DarkMode_Explorer" : L"", NULL);
        }
    }
    set_edit_bg(g_defBk);
    tree_prefs_apply();
    if (g_hMain) InvalidateRect(g_hMain, NULL, TRUE);
    if (g_hTab) InvalidateRect(g_hTab, NULL, TRUE);
    if (g_hMenuBar) InvalidateRect(g_hMenuBar, NULL, TRUE);
}

/* Sauvegarde la position/taille de la fenetre principale dans l'INI   */
static void win_rect_save(void)
{
    WINDOWPLACEMENT wp;

    wp.length = sizeof(wp);
    if (!GetWindowPlacement(g_hMain, &wp)) return;
    prefs_put_uint(L"window", L"X",  (UINT)wp.rcNormalPosition.left);
    prefs_put_uint(L"window", L"Y",  (UINT)wp.rcNormalPosition.top);
    prefs_put_uint(L"window", L"CX", (UINT)(wp.rcNormalPosition.right - wp.rcNormalPosition.left));
    prefs_put_uint(L"window", L"CY", (UINT)(wp.rcNormalPosition.bottom - wp.rcNormalPosition.top));
    prefs_put_uint(L"window", L"Max", (wp.showCmd == SW_SHOWMAXIMIZED) ? 1 : 0);
}

LRESULT CALLBACK tab_proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    switch (m) {
    case WM_ERASEBKGND: {
        RECT rc;
        GetClientRect(h, &rc);
        FillRect((HDC)w, &rc, g_hbrMain);
        return 1;
    }
    case WM_LBUTTONDOWN: {
        TCHITTESTINFO ht;
        LRESULT r;

        r = CallWindowProcW(g_tabOldProc, h, m, w, l);
        memset(&ht, 0, sizeof(ht));
        ht.pt.x = (short)LOWORD(l);
        ht.pt.y = (short)HIWORD(l);
        g_tabDrag = (int)SendMessageW(h, TCM_HITTEST, 0, (LPARAM)&ht);
        g_tabDragging = FALSE;
        g_tabDropX = -1;
        if (g_tabDrag >= 0 && g_nBooks > 1) SetCapture(h);
        else g_tabDrag = -1;
        return r;
    }
    case WM_MOUSEMOVE: {
        if (g_tabDrag >= 0 && (w & MK_LBUTTON)) {
            RECT r1;
            POINT pt;

            pt.x = (short)LOWORD(l);
            pt.y = (short)HIWORD(l);
            TabCtrl_GetItemRect(g_hTab, g_tabDrag, &r1);
            if (!g_tabDragging &&
                (pt.x < r1.left - 8 || pt.x > r1.right + 8))
                g_tabDragging = TRUE;
            if (g_tabDragging) {
                g_tabDropX = tab_insert_x(pt.x);
                InvalidateRect(h, NULL, TRUE);
                UpdateWindow(h);
                tab_drag_paint(h);
            }
            return 0;
        }
        break;
    }
    case WM_LBUTTONUP: {
        int from = g_tabDrag;

        if (from < 0) break;
        g_tabDrag = -1;
        if (!g_tabDragging) {
            g_tabDropX = -1;
            ReleaseCapture();
            break;
        }
        g_tabDragging = FALSE;
        g_tabDropX = -1;
        InvalidateRect(h, NULL, TRUE);
        ReleaseCapture();
        tab_drop(from, (short)LOWORD(l));
        return 0;
    }
    case WM_CAPTURECHANGED:
        if (!(HWND)l) break;
        g_tabDrag = -1;
        g_tabDragging = FALSE;
        g_tabDropX = -1;
        InvalidateRect(h, NULL, TRUE);
        break;
    }
    return CallWindowProcW(g_tabOldProc, h, m, w, l);
}

/* ------------------------------------------------------------------ */

/* Mise en page                                                        */
void layout(void)
{
    RECT rc;
    int y, h, tw, ew;
    if (!g_hMain || !g_hTab) return;
    GetClientRect(g_hMain, &rc);
    MoveWindow(g_hTab, 0, tabs_y(), rc.right, TAB_H, TRUE);
    y = client_y();
    h = rc.bottom - y;
    if (h < 0) h = 0;
    tw = g_treeWidth;
    if (tw < 60) tw = 60;
    if (tw > rc.right - 120 - SPLIT_W) tw = rc.right - 120 - SPLIT_W;
    if (tw < 0) tw = 0;
    g_treeWidth = tw;
    ew = rc.right - tw - SPLIT_W;
    if (ew < 0) ew = 0;
    MoveWindow(g_hTree, 0, y, tw, h, TRUE);
    MoveWindow(g_hSplit, tw, y, SPLIT_W, h, TRUE);
    MoveWindow(g_hEdit, tw + SPLIT_W, y, ew, h, TRUE);
    GetClientRect(g_hEdit, &rc);
    if (rc.right - rc.left > 2 * EDIT_PAD && rc.bottom - rc.top > 2 * EDIT_PAD) {
        rc.left += EDIT_PAD;  rc.right -= EDIT_PAD;
        rc.top += EDIT_PAD;   rc.bottom -= EDIT_PAD;
        SendMessageW(g_hEdit, EM_SETRECT, 0, (LPARAM)&rc);
    }
    /* la largeur de wrap depend de la taille du client : reapply */
    wrap_apply();
}

LRESULT CALLBACK split_proc(HWND h, UINT msg, WPARAM w, LPARAM l)
{
    switch (msg) {
    case WM_LBUTTONDOWN:
        SetCapture(h);
        g_drag = TRUE;
        return 0;
    case WM_MOUSEMOVE:
        if (g_drag) {
            POINT pt;
            GetCursorPos(&pt);
            ScreenToClient(g_hMain, &pt);
            g_treeWidth = pt.x;
            layout();
        }
        return 0;
    case WM_LBUTTONUP:
        if (g_drag) { g_drag = FALSE; ReleaseCapture(); }
        return 0;
    case WM_SETCURSOR:
        SetCursor(LoadCursorW(NULL, IDC_SIZEWE));
        return TRUE;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(h, &ps);
        RECT rc;
        GetClientRect(h, &rc);
        FillRect(hdc, &rc, g_hbrMain);
        EndPaint(h, &ps);
        return 0;
    }
    }
    return DefWindowProcW(h, msg, w, l);
}

/* Boutons de la barre d'outils : survol/appui arrondis, coche = liseret */
void tb_button_draw(DRAWITEMSTRUCT *d)
{
    WCHAR glyph[2];
    HFONT f, of;
    RECT rc = d->rcItem, bar;
    BOOL checked = FALSE, press, hot;
    COLORREF tx, hover, pressc;
    HBRUSH br, obr;
    HPEN pen, open;

    glyph[1] = 0;
    f = g_hUiFont;
    switch (d->CtlID) {
    case IDT_BOLD:    checked = g_tbBold;   glyph[0] = L'B'; f = g_hFontB; break;
    case IDT_ITAL:    checked = g_tbItal;   glyph[0] = L'I'; f = g_hFontI; break;
    case IDT_UND:     checked = g_tbUnd;    glyph[0] = L'U'; f = g_hFontU; break;
    case IDT_STRIKE:  checked = g_tbStrike; glyph[0] = L'S'; f = g_hFontS; break;
    case IDT_ALIGN_L: checked = (g_tbAlign != PFA_CENTER && g_tbAlign != PFA_RIGHT); glyph[0] = 0x2190; break;
    case IDT_ALIGN_C: checked = (g_tbAlign == PFA_CENTER); glyph[0] = 0x2261; break;
    case IDT_ALIGN_R: checked = (g_tbAlign == PFA_RIGHT);  glyph[0] = 0x2192; break;
    default:          glyph[0] = L'?'; break;
    }

    tb_hot_colors(&hover, &pressc);
    press = (d->itemState & ODS_SELECTED) != 0;
    hot = (g_tbHot == (int)d->CtlID) && !press;

    br = CreateSolidBrush(g_dark ? RGB(32, 32, 32) : GetSysColor(COLOR_BTNFACE));
    FillRect(d->hDC, &rc, br);
    DeleteObject(br);
    if (press || hot || checked) {
        tx = press ? pressc : hover;
        br = CreateSolidBrush(tx);
        pen = CreatePen(PS_SOLID, 1, tx);
        obr = (HBRUSH)SelectObject(d->hDC, br);
        open = (HPEN)SelectObject(d->hDC, pen);
        RoundRect(d->hDC, rc.left, rc.top, rc.right, rc.bottom, 9, 9);
        SelectObject(d->hDC, obr);
        SelectObject(d->hDC, open);
        DeleteObject(pen);
        DeleteObject(br);
    }
    if (checked) {
        bar = rc;
        bar.left += 5;
        bar.right -= 5;
        bar.top = bar.bottom - 4;
        FillRect(d->hDC, &bar, g_hbrAccent);
    }
    tx = checked ? g_accent : (g_dark ? RGB(220, 220, 220) : RGB(30, 30, 30));
    SetTextColor(d->hDC, tx);
    SetBkMode(d->hDC, TRANSPARENT);
    of = (HFONT)SelectObject(d->hDC, f ? f : ui_menu_font());
    DrawTextW(d->hDC, glyph, 1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(d->hDC, of);
}

/* ------------------------------------------------------------------ */

/* Glisser une note vers un autre onglet                                */
static int g_dropBook = -1;

/* Onglets : dessin d'un item (custom draw) ; la largeur reste calculee
   par le controle d'apres le texte, on ne change que les couleurs.
   Texte clippe au rect : jamais de debordement sur l'onglet voisin.   */
static void tab_item_paint(HWND htab, HDC dc, int i, RECT rc)
{
    WCHAR txt[128];
    TCITEMW ti;
    BOOL sel = TabCtrl_GetCurSel(htab) == i;
    HFONT cf, of;
    HBRUSH br;

    cf = (HFONT)SendMessageW(htab, WM_GETFONT, 0, 0);
    of = (HFONT)SelectObject(dc, cf);
    FillRect(dc, &rc, g_hbrMain);
    if (sel) {
        RECT bar;
        FillRect(dc, &rc, g_hbrTabSel);
        bar = rc;
        bar.bottom = bar.top + 6;
        FillRect(dc, &bar, g_hbrAccent);
    }
    if (g_dragTree && g_dropBook == i) {
        br = CreateSolidBrush(g_accent);
        FrameRect(dc, &rc, br);
        DeleteObject(br);
    }
    memset(&ti, 0, sizeof(ti));
    ti.mask = TCIF_TEXT;
    ti.pszText = txt;
    ti.cchTextMax = 128;
    txt[0] = 0;
    if (TabCtrl_GetItem(htab, i, &ti)) {
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, sel ? (g_dark ? RGB(250, 250, 250) : RGB(0, 0, 0))
                             : (g_dark ? RGB(150, 150, 150) : RGB(85, 85, 85)));
        SaveDC(dc);
        IntersectClipRect(dc, rc.left, rc.top, rc.right, rc.bottom);
        DrawTextW(dc, txt, -1, &rc,
            DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        RestoreDC(dc, -1);
    }
    SelectObject(dc, of);
}

/* Bulle flottante : titre de la note glissee                           */
#define DRAGTIP_CLASS L"MiniNoteDragTip"
static HWND g_dragTip;

static LRESULT CALLBACK drag_tip_proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    switch (m) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        RECT rc;
        HFONT of, f;
        HBRUSH br;

        GetClientRect(h, &rc);
        br = CreateSolidBrush(g_treeText);
        FillRect(dc, &rc, br);
        DeleteObject(br);
        br = CreateSolidBrush(g_accent);
        FrameRect(dc, &rc, br);
        DeleteObject(br);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, g_treeBk);
        f = g_hTreeFont ? g_hTreeFont : g_hUiFont;
        of = (HFONT)SelectObject(dc, f);
        DrawTextW(dc, g_dragNote ? g_dragNote->title : L"", -1, &rc,
            DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_END_ELLIPSIS);
        SelectObject(dc, of);
        EndPaint(h, &ps);
        return 0;
    }
    }
    return DefWindowProcW(h, m, w, l);
}

static void drag_tip_create(void)
{
    static BOOL registered = FALSE;
    WNDCLASSW wc;

    if (!registered) {
        memset(&wc, 0, sizeof(wc));
        wc.lpfnWndProc = drag_tip_proc;
        wc.hInstance = g_hInst;
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        wc.hbrBackground = NULL;
        wc.lpszClassName = DRAGTIP_CLASS;
        wc.style = CS_DROPSHADOW;
        RegisterClassW(&wc);
        registered = TRUE;
    }
    if (!g_dragTip)
        g_dragTip = CreateWindowExW(
            WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
            DRAGTIP_CLASS, NULL, WS_POPUP,
            0, 0, 10, 10, g_hMain, NULL, g_hInst, NULL);
}

static void drag_tip_position(void)
{
    POINT pt;
    HDC dc;
    HFONT of, f;
    SIZE sz;
    int wdt;

    if (!g_dragTip || !g_dragNote || !g_dragNote->title) return;
    f = g_hTreeFont ? g_hTreeFont : g_hUiFont;
    dc = GetDC(g_dragTip);
    of = (HFONT)SelectObject(dc, f);
    GetTextExtentPoint32W(dc, g_dragNote->title,
        lstrlenW(g_dragNote->title), &sz);
    SelectObject(dc, of);
    ReleaseDC(g_dragTip, dc);
    wdt = sz.cx + 14;
    if (wdt > 320) wdt = 320;
    GetCursorPos(&pt);
    SetWindowPos(g_dragTip, HWND_TOPMOST,
        pt.x + 14, pt.y + 18, wdt, sz.cy + 8,
        SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

static void drag_tip_hide(void)
{
    if (g_dragTip) ShowWindow(g_dragTip, SW_HIDE);
}

static int tab_drop_hit(POINT pt)
{
    TCHITTESTINFO tt;
    int idx;

    if (!g_hTab || pt.y < tabs_y() || pt.y >= tabs_y() + TAB_H) return -1;
    memset(&tt, 0, sizeof(tt));
    tt.pt.x = pt.x;
    tt.pt.y = pt.y - tabs_y();
    idx = (int)SendMessageW(g_hTab, TCM_HITTEST, 0, (LPARAM)&tt);
    return idx;
}

static void tab_drop_set(int idx)
{
    if (idx == g_dropBook) return;
    if (g_dropBook >= 0 || idx >= 0) InvalidateRect(g_hTab, NULL, TRUE);
    g_dropBook = idx;
}

/* Fenetre principale                                                  */
LRESULT CALLBACK main_proc(HWND h, UINT msg, WPARAM w, LPARAM l)
{
    switch (msg) {
    case WM_CREATE: {
        HFONT hf;
        RECT rc;
        LPCWSTR richCls = L"RICHEDIT50W";
        GetClientRect(h, &rc);
        ui_font_create();
        hf = g_hUiFont ? g_hUiFont : (HFONT)GetStockObject(DEFAULT_GUI_FONT);

        g_hMenuBar = CreateWindowExW(0, MENUCLASS, NULL,
            WS_CHILD | WS_VISIBLE,
            0, 0, rc.right, MENU_H, h, (HMENU)(INT_PTR)9, g_hInst, NULL);

        g_hTab = CreateWindowExW(0, WC_TABCONTROLW, NULL,
            WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | TCS_RAGGEDRIGHT,
            0, tabs_y(), rc.right, TAB_H, h, (HMENU)(INT_PTR)1, g_hInst, NULL);
        if (g_hTab) {
            FN_SETWINDOWTHEME swt = theme_set_window_theme();
            g_tabOldProc = (WNDPROC)(INT_PTR)SetWindowLongPtrW(g_hTab, GWLP_WNDPROC,
                (LONG_PTR)(INT_PTR)tab_proc);
            SendMessageW(g_hTab, TCM_SETPADDING, 0, MAKELPARAM(8, 3));
            SendMessageW(g_hTab, TCM_SETMINTABWIDTH, 0, 0);
            if (swt) swt(g_hTab, L"", L"");   /* metriques classiques : largeur = texte + padding */
        }

        g_hTree = CreateWindowExW(0, WC_TREEVIEWW, NULL,
            WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS |
            TVS_HASBUTTONS | TVS_LINESATROOT | TVS_SHOWSELALWAYS | TVS_EDITLABELS,
            0, client_y(), g_treeWidth, rc.bottom - client_y(),
            h, (HMENU)(INT_PTR)2, g_hInst, NULL);

        g_hSplit = CreateWindowExW(0, SPLIT_CLASS, NULL,
            WS_CHILD | WS_VISIBLE,
            g_treeWidth, client_y(), SPLIT_W, rc.bottom - client_y(),
            h, NULL, g_hInst, NULL);

        if (!LoadLibraryW(L"Msftedit.dll")) {
            LoadLibraryW(L"Riched20.dll");
            richCls = L"RichEdit20W";
        }
        g_hEdit = CreateWindowExW(0, richCls, NULL,
            WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_VSCROLL | WS_HSCROLL |
            ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | ES_NOHIDESEL,
            g_treeWidth + SPLIT_W, client_y(),
            (rc.right > g_treeWidth + SPLIT_W) ? rc.right - g_treeWidth - SPLIT_W : 0,
            rc.bottom - client_y(),
            h, (HMENU)(INT_PTR)3, g_hInst, NULL);

        if (!g_hTab || !g_hTree || !g_hSplit || !g_hEdit) return -1;

        toolbar_create(h);

        tab_font_apply();
        SendMessageW(g_hTree, WM_SETFONT, (WPARAM)hf, TRUE);
        SendMessageW(g_hEdit, EM_SETEVENTMASK, 0,
            ENM_CHANGE | ENM_SELCHANGE | ENM_KEYEVENTS | ENM_LINK);
        SendMessageW(g_hEdit, EM_AUTOURLDETECT, TRUE, 0);
        SendMessageW(g_hEdit, EM_EXLIMITTEXT, 0, 0x7FFFFFF0);
        wrap_apply();
        prefs_apply();
        tree_prefs_apply();
        toolbar_sync();
        return 0;
    }

    case WM_SIZE:
        if (w != SIZE_MINIMIZED) layout();
        return 0;

    case WM_ERASEBKGND: {
        HDC hdc = (HDC)w;
        RECT rc, pf;
        GetClientRect(h, &rc);
        FillRect(hdc, &rc, g_hbrMain);
        palette_frame_rect(&pf);
        FrameRect(hdc, &pf, (HBRUSH)GetStockObject(GRAY_BRUSH));
        return 1;
    }

    case WM_CTLCOLORLISTBOX:
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
        if (g_dark && g_hbrCtl) {
            SetBkColor((HDC)w, RGB(43, 43, 43));
            SetTextColor((HDC)w, RGB(240, 240, 240));
            return (LRESULT)g_hbrCtl;
        }
        break;

    case WM_SETTINGCHANGE:
        if (g_darkMode < 0 && l &&
            lstrcmpiW((LPCWSTR)l, L"ImmersiveColorSet") == 0) {
            BOOL dark = prefs_is_dark();
            if (dark != g_dark) {
                g_dark = dark;
                theme_apply();
            }
        }
        break;

    case WM_SETFOCUS:
        SetFocus(g_hEdit);
        return 0;

    case WM_ACTIVATE:
        if (LOWORD(w) == WA_INACTIVE && g_file[0] && g_dirty && !g_loading)
            cmd_save();
        break;

    case WM_GETMINMAXINFO:
        ((MINMAXINFO *)l)->ptMinTrackSize.x = 480;
        ((MINMAXINFO *)l)->ptMinTrackSize.y = 320;
        return 0;

    case WM_INITMENUPOPUP:
        menu_update_states((HMENU)w);
        break;

    case WM_CONTEXTMENU: {
        int cid;
        if ((HWND)w == g_hEdit) {
            edit_context_menu();
            return 0;
        }
        cid = (HWND)w ? GetDlgCtrlID((HWND)w) : 0;
        if (cid >= IDT_PAL0 && cid <= IDT_PAL9) {
            palette_context_menu(cid - IDT_PAL0);
            return 0;
        }
        break;
    }

    case WM_COMMAND:
        switch (LOWORD(w)) {
        case IDM_NEWDOC:   if (confirm_discard()) doc_new(); break;
        case IDM_OPEN:     cmd_open(); break;
        case IDM_IMPORT:   cmd_import(); break;
        case IDM_SAVE:     cmd_save(); break;
        case IDM_SAVEAS:   cmd_save_as(); break;
        case IDM_FILE_CLOSE: if (confirm_discard()) doc_new(); break;
        case IDM_EXIT:     SendMessageW(h, WM_CLOSE, 0, 0); break;
        case IDM_TAB_NEW:  tab_add(); break;
        case IDM_TAB_REN:  tab_rename(); break;
        case IDM_TAB_DEL:  tab_delete(); break;
        case IDM_TAB_NEXT: tab_switch(1); break;
        case IDM_TAB_PREV: tab_switch(-1); break;
        case IDM_NOTE_NEW: note_add(FALSE); break;
        case IDM_NOTE_SUB: note_add(TRUE); break;
        case IDM_NOTE_REN: note_rename(); break;
        case IDM_NOTE_DEL:
            if (HIWORD(w) == 1 && GetFocus() != g_hTree) break;
            note_delete();
            break;
        case IDM_NOTE_UP: note_move(0); break;
        case IDM_NOTE_DOWN: note_move(1); break;
        case IDM_NOTE_LEFT: note_move(2); break;
        case IDM_NOTE_RIGHT: note_move(3); break;
        case IDM_NOTE_INK:  fmt_color_all(); break;
        case IDM_NOTE_FONT: fmt_font_all(); break;
        case IDM_NOTE_BKG:  note_bg_pick(); break;
        case IDM_NOTE_BGRESET:
            if (g_curNote) {
                g_curNote->hasBg = FALSE;
                set_edit_bg(g_defBk);
                g_dirty = TRUE;
            }
            break;
        case IDM_FMT_BOLD:  fmt_toggle(CFM_BOLD, CFE_BOLD); break;
        case IDM_FMT_ITAL:  fmt_toggle(CFM_ITALIC, CFE_ITALIC); break;
        case IDM_FMT_UND:   fmt_toggle(CFM_UNDERLINE, CFE_UNDERLINE); break;
        case IDM_EDIT_UNDO: SendMessageW(g_hEdit, WM_UNDO, 0, 0); break;
        case IDM_EDIT_CUT:  SendMessageW(g_hEdit, WM_CUT, 0, 0); break;
        case IDM_EDIT_COPY: SendMessageW(g_hEdit, WM_COPY, 0, 0); break;
        case IDM_EDIT_PASTE: SendMessageW(g_hEdit, WM_PASTE, 0, 0); break;
        case IDM_EDIT_DEL:  SendMessageW(g_hEdit, WM_CLEAR, 0, 0); break;
        case IDM_EDIT_ALL: {
            CHARRANGE cr;
            cr.cpMin = 0;
            cr.cpMax = -1;
            SendMessageW(g_hEdit, EM_EXSETSEL, 0, (LPARAM)&cr);
            break;
        }
        case IDM_EDIT_SORT: fmt_sort_lines(); break;
        case IDM_EDIT_DUP: fmt_dup_line(); break;
        case IDM_EDIT_FIND: find_open(); break;
        case IDM_FIND_NEXT: find_step(1); break;
        case IDM_FIND_PREV: find_step(-1); break;
        case IDM_VIEW_WRAP: g_wordWrap = !g_wordWrap; wrap_apply(); break;
        case IDM_FMT_COLOR: fmt_color(); break;
        case IDM_FMT_FONT:  fmt_font(); break;
        case IDM_FMT_RESET: fmt_reset(); break;
        case IDT_BOLD:   fmt_toggle(CFM_BOLD, CFE_BOLD); break;
        case IDT_ITAL:   fmt_toggle(CFM_ITALIC, CFE_ITALIC); break;
        case IDT_UND:    fmt_toggle(CFM_UNDERLINE, CFE_UNDERLINE); break;
        case IDT_STRIKE: fmt_toggle(CFM_STRIKEOUT, CFE_STRIKEOUT); break;
        case IDT_ALIGN_L: fmt_align(PFA_LEFT); break;
        case IDT_ALIGN_C: fmt_align(PFA_CENTER); break;
        case IDT_ALIGN_R: fmt_align(PFA_RIGHT); break;
        case IDT_INK:    fmt_color(); break;
        case IDT_BKG:   fmt_back_color(); break;
        case IDT_PAL0: case IDT_PAL1: case IDT_PAL2: case IDT_PAL3:
        case IDT_PAL4: case IDT_PAL5: case IDT_PAL6: case IDT_PAL7:
        case IDT_PAL8: case IDT_PAL9:
            fmt_apply_ink(g_palette[LOWORD(w) - IDT_PAL0]);
            break;
        case IDT_PALADD: palette_add_color(); break;
        case 9201:
            if (prefs_pick_color(&g_treeBk)) {
                g_autoTree = 0;
                tree_colors_set(g_treeBk, g_treeText);
                tree_prefs_apply();
                prefs_save();
                g_dirty = TRUE;
                update_title();
            }
            break;
        case 9202:
            if (prefs_pick_color(&g_treeText)) {
                g_autoTree = 0;
                tree_colors_set(g_treeBk, g_treeText);
                tree_prefs_apply();
                prefs_save();
                g_dirty = TRUE;
                update_title();
            }
            break;
        case 9203: tree_prefs_font(); break;
        case IDM_TAB_EXPORT: tab_export(); break;
        case IDM_TAB_IMPORT: tab_import(); break;
        case IDM_PREF_DIALOG: settings_open(); break;
        case IDM_ABOUT:
            MessageBoxW(h,
                L"MiniNote - notes hierarchiques en RTF.\n\n"
                L"Onglets, arbre de notes, editeur RichEdit (RTF).\n"
                L"Inspire de KeyNote.",
                APP_NAME, MB_OK | MB_ICONINFORMATION);
            break;
        default:
            if ((HWND)l == g_hFontCombo && HIWORD(w) == CBN_SELCHANGE) {
                fmt_face_from_combo();
            } else if ((HWND)l == g_hSizeCombo &&
                       (HIWORD(w) == CBN_SELCHANGE || HIWORD(w) == CBN_EDITCHANGE)) {
                fmt_size_from_combo();
            } else if (LOWORD(w) >= IDM_MRU_FIRST && LOWORD(w) < IDM_MRU_FIRST + MRU_MAX) {
                int idx = LOWORD(w) - IDM_MRU_FIRST;
                WCHAR path[MAX_PATH];
                if (idx < g_nMru && confirm_discard()) {
                    lstrcpynW(path, g_mru[idx], MAX_PATH);
                    doc_open_path(path);
                }
            } else if (HIWORD(w) == EN_CHANGE && (HWND)l == g_hEdit && !g_loading) {
                g_dirty = TRUE;
                update_title();
            }
            break;
        }
        return 0;

    case WM_MEASUREITEM: {
        MEASUREITEMSTRUCT *mi = (MEASUREITEMSTRUCT *)l;
        if (mi->CtlType != ODT_MENU) break;
        if (mi->itemData) {
            const WCHAR *txt = (const WCHAR *)mi->itemData;
            const WCHAR *tb = wcsrchr(txt, L'\t');
            HDC dc = GetDC(g_hMain);
            HFONT of = (HFONT)SelectObject(dc, ui_menu_font());
            SIZE a = {0, 0}, b = {0, 0};
            GetTextExtentPoint32W(dc, txt, tb ? (int)(tb - txt) : lstrlenW(txt), &a);
            if (tb) GetTextExtentPoint32W(dc, tb + 1, lstrlenW(tb + 1), &b);
            SelectObject(dc, of);
            ReleaseDC(g_hMain, dc);
            mi->itemWidth = txt[0] ? (a.cx + b.cx + 40) : 4000;
            mi->itemHeight = (a.cy > b.cy ? a.cy : b.cy) + 5;
        } else {
            mi->itemWidth = 280;
            mi->itemHeight = 9;
        }
        return TRUE;
    }

    case WM_DRAWITEM: {
        DRAWITEMSTRUCT *d = (DRAWITEMSTRUCT *)l;
        COLORREF c, tx;
        HBRUSH br;
        RECT rc2;
        WCHAR ch = L'A';

        if (d->CtlType == ODT_MENU) {
            const WCHAR *txt = (const WCHAR *)d->itemData;
            BOOL bar = (HMENU)d->hwndItem == GetMenu(h);
            BOOL hot = (d->itemState & ODS_SELECTED) != 0;
            BOOL gray = (d->itemState & (ODS_GRAYED | ODS_DISABLED)) != 0;
            BOOL chk = (d->itemState & ODS_CHECKED) != 0;
            RECT rc3 = d->rcItem;
            HFONT of;

            if (!bar) {
                InflateRect(&rc3, 2, 2);
                rc3.right += 60;
            }
            br = CreateSolidBrush(g_dark ? RGB(43, 43, 43) : GetSysColor(COLOR_MENU));
            FillRect(d->hDC, &rc3, br);
            DeleteObject(br);
            if (!txt) {
                rc3.top = (rc3.top + rc3.bottom) / 2;
                rc3.bottom = rc3.top + 1;
                rc3.left += 10;
                rc3.right -= 10;
                br = CreateSolidBrush(g_dark ? RGB(70, 70, 70) : GetSysColor(COLOR_GRAYTEXT));
                FillRect(d->hDC, &rc3, br);
                DeleteObject(br);
                return TRUE;
            }
            if (hot && !gray) {
                br = CreateSolidBrush(g_dark ? RGB(63, 63, 63) : RGB(205, 232, 255));
                FillRect(d->hDC, &rc3, br);
                DeleteObject(br);
            }
            tx = gray ? (g_dark ? RGB(120, 120, 120) : GetSysColor(COLOR_GRAYTEXT))
                      : (g_dark ? RGB(240, 240, 240) : GetSysColor(COLOR_MENUTEXT));
            SetBkMode(d->hDC, TRANSPARENT);
            SetTextColor(d->hDC, tx);
            of = (HFONT)SelectObject(d->hDC, ui_menu_font());
            if (bar) {
                DrawTextW(d->hDC, txt, -1, &rc3, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            } else {
                const WCHAR *tb = wcsrchr(txt, L'\t');
                RECT ri = d->rcItem, ra = d->rcItem;
                if (chk) {
                    RECT ck = rc3;
                    ck.left += 8;
                    ck.right = ck.left + 20;
                    DrawTextW(d->hDC, L"\x2713", 1, &ck, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                }
                ri.left += 30;
                ri.right -= 10;
                DrawTextW(d->hDC, txt, tb ? (int)(tb - txt) : -1, &ri,
                    DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                if (tb) {
                    ra.right -= 10;
                    DrawTextW(d->hDC, tb + 1, -1, &ra, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
                }
            }
            if (!bar && (UINT_PTR)d->itemID > 0x10000) {
                RECT rv = d->rcItem;
                rv.right -= 12;
                SetTextColor(d->hDC, g_dark ? RGB(150, 150, 150) : RGB(90, 90, 90));
                DrawTextW(d->hDC, L"\x25B8", 1, &rv, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            }
            SelectObject(d->hDC, of);
            return TRUE;
        }
        if (d->CtlType != ODT_BUTTON) break;
        if (d->CtlID >= IDT_PAL0 && d->CtlID <= IDT_PAL9) {
            RECT rc3 = d->rcItem;
            COLORREF framec;
            InflateRect(&rc3, -3, -3);
            br = CreateSolidBrush(g_palette[d->CtlID - IDT_PAL0]);
            FillRect(d->hDC, &rc3, br);
            DeleteObject(br);
            framec = ((d->itemState & ODS_SELECTED) || g_tbHot == (int)d->CtlID)
                ? g_accent : (g_dark ? RGB(96, 96, 96) : RGB(160, 160, 160));
            br = CreateSolidBrush(framec);
            FrameRect(d->hDC, &rc3, br);
            DeleteObject(br);
            return TRUE;
        }
        if (d->CtlID == IDT_PALADD) {
            HFONT of2;
            COLORREF hover, pressc;
            tb_hot_colors(&hover, &pressc);
            br = CreateSolidBrush(g_dark ? RGB(32, 32, 32)
                                         : GetSysColor(COLOR_BTNFACE));
            FillRect(d->hDC, &d->rcItem, br);
            DeleteObject(br);
            if ((d->itemState & ODS_SELECTED) || g_tbHot == (int)d->CtlID) {
                br = CreateSolidBrush((d->itemState & ODS_SELECTED) ? pressc : hover);
                FillRect(d->hDC, &d->rcItem, br);
                DeleteObject(br);
            }
            SetTextColor(d->hDC, g_dark ? RGB(220, 220, 220) : RGB(30, 30, 30));
            SetBkMode(d->hDC, TRANSPARENT);
            of2 = (HFONT)SelectObject(d->hDC, ui_menu_font());
            DrawTextW(d->hDC, L"+", 1, &d->rcItem,
                DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SelectObject(d->hDC, of2);
            return TRUE;
        }
        if (d->CtlID != IDT_INK && d->CtlID != IDT_BKG) {
            tb_button_draw(d);
            return TRUE;
        }
        if (d->CtlID == IDT_INK) c = toolbar_ink_color();
        else c = toolbar_bk_color();
        rc2 = d->rcItem;
        InflateRect(&rc2, -3, -3);
        br = CreateSolidBrush(c);
        FillRect(d->hDC, &rc2, br);
        DeleteObject(br);
        {
            COLORREF framec = ((d->itemState & ODS_SELECTED) || g_tbHot == (int)d->CtlID)
                ? g_accent : (g_dark ? RGB(96, 96, 96) : RGB(120, 120, 120));
            br = CreateSolidBrush(framec);
            FrameRect(d->hDC, &rc2, br);
            DeleteObject(br);
        }
        tx = (GetRValue(c) * 2 + GetGValue(c) * 5 + GetBValue(c) > 382)
            ? RGB(0, 0, 0) : RGB(255, 255, 255);
        SetTextColor(d->hDC, tx);
        SetBkMode(d->hDC, TRANSPARENT);
        DrawTextW(d->hDC, &ch, 1, &rc2, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        return TRUE;
    }

    case WM_NOTIFY: {
        NMHDR *nm = (NMHDR *)l;
        if (nm->hwndFrom == g_hEdit) {
            if (nm->code == EN_SELCHANGE) toolbar_sync();
            else if (nm->code == EN_MSGFILTER) {
                MSGFILTER *mf = (MSGFILTER *)l;
                if (mf->msg == WM_KEYDOWN && mf->wParam == VK_RETURN) {
                    if (g_autoIndent && autoindent_apply()) return TRUE;
                }
            } else if (nm->code == EN_LINK) {
                ENLINK *el = (ENLINK *)l;
                WCHAR url[2048];
                if ((el->msg == WM_LBUTTONUP || el->msg == WM_LBUTTONDBLCLK) &&
                    edit_range_text(&el->chrg, url, 2048)) {
                    open_url(url);
                    return 1;
                }
                if (el->msg == WM_RBUTTONUP) {
                    edit_context_menu();
                    return 1;
                }
            }
        } else if (nm->hwndFrom == g_hTab) {
            if (nm->code == NM_CUSTOMDRAW) {
                NMCUSTOMDRAW *ncd = (NMCUSTOMDRAW *)l;
                if (ncd->dwDrawStage == CDDS_PREPAINT) {
                    RECT rc;
                    int i, n = TabCtrl_GetItemCount(g_hTab);
                    GetClientRect(g_hTab, &rc);
                    FillRect(ncd->hdc, &rc, g_hbrMain);
                    for (i = 0; i < n; i++) {
                        RECT ri;
                        if (TabCtrl_GetItemRect(g_hTab, i, &ri))
                            tab_item_paint(g_hTab, ncd->hdc, i, ri);
                    }
                    SetWindowLongPtrW(h, DWLP_MSGRESULT, CDRF_SKIPDEFAULT);
                } else
                    SetWindowLongPtrW(h, DWLP_MSGRESULT, CDRF_DODEFAULT);
                return TRUE;
            } else if (nm->code == TCN_SELCHANGE) {
                int i = TabCtrl_GetCurSel(g_hTab);
                if (i >= 0 && i != g_curBook) {
                    tree_save_state();
                    g_curBook = i;
                    tree_rebuild();
                }
            } else if (nm->code == NM_DBLCLK) {
                tab_rename();
            } else if (nm->code == NM_RCLICK) {
                tab_context_menu();
            }
        } else if (nm->hwndFrom == g_hTree) {
            if (nm->code == TVN_SELCHANGED) {
                NMTREEVIEWW *ntv = (NMTREEVIEWW *)l;
                if (!g_treeLock && ntv->itemNew.lParam)
                    note_show((NOTE *)ntv->itemNew.lParam);
            } else if (nm->code == TVN_ENDLABELEDIT) {
                LPNMTVDISPINFOW di = (LPNMTVDISPINFOW)l;
                if (di->item.pszText && di->item.pszText[0]) {
                    NOTE *n = (NOTE *)di->item.lParam;
                    free(n->title);
                    n->title = xwcsdup(di->item.pszText);
                    TreeView_SetItem(g_hTree, &di->item);
                    g_dirty = TRUE;
                    SetWindowLongPtrW(h, DWLP_MSGRESULT, TRUE);
                } else {
                    SetWindowLongPtrW(h, DWLP_MSGRESULT, FALSE);
                }
                return TRUE;
            } else if (nm->code == TVN_KEYDOWN) {
                NMTVKEYDOWN *kd = (NMTVKEYDOWN *)l;
                BOOL shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                if (kd->wVKey == VK_SPACE) {
                    note_rename();
                    return 1;
                }
                if (kd->wVKey == VK_DELETE && g_curNote) {
                    note_delete();
                    return 1;
                }
                if (shift) {
                    if (kd->wVKey == VK_UP)    { note_move(0); return 1; }
                    if (kd->wVKey == VK_DOWN)  { note_move(1); return 1; }
                    if (kd->wVKey == VK_LEFT)  { note_move(2); return 1; }
                    if (kd->wVKey == VK_RIGHT) { note_move(3); return 1; }
                }
            } else if (nm->code == NM_RCLICK) {
                tree_context_menu();
                return 0;
            } else if (nm->code == NM_DBLCLK) {
                note_rename();
                return 1;
            } else if (nm->code == NM_CUSTOMDRAW) {
                NMTVCUSTOMDRAW *cd = (NMTVCUSTOMDRAW *)l;
                if (cd->nmcd.dwDrawStage == CDDS_PREPAINT)
                    return CDRF_NOTIFYITEMDRAW;
                if (cd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
                    TVITEMW ti;
                    memset(&ti, 0, sizeof(ti));
                    ti.mask = TVIF_PARAM;
                    ti.hItem = (HTREEITEM)cd->nmcd.dwItemSpec;
                    if (TreeView_GetItem(g_hTree, &ti) &&
                        (NOTE *)ti.lParam == g_curNote) {
                        cd->clrText = g_treeBk;
                        cd->clrTextBk = g_treeText;
                    }
                    return CDRF_NEWFONT;
                }
                return CDRF_DODEFAULT;
            } else if (nm->code == TVN_BEGINDRAG) {
                NMTREEVIEWW *ntv = (NMTREEVIEWW *)l;
                g_dragTree = TRUE;
                g_dragNote = (NOTE *)ntv->itemNew.lParam;
                g_dropNote = NULL;
                g_dropMode = 0;
                g_dropBook = -1;
                TreeView_SetInsertMarkColor(g_hTree, g_accent);
                SetCapture(h);
                drag_tip_create();
                drag_tip_position();
                return 0;
            }
        }
        break;
    }

    case WM_MOUSEMOVE:
        if (g_dragTree && g_dragNote) {
            TVHITTESTINFO ht;
            NOTE *t;
            RECT rc;
            POINT pt, mp;
            drag_tip_position();
            pt.x = (short)LOWORD(l);
            pt.y = (short)HIWORD(l);
            mp = pt;
            MapWindowPoints(h, g_hTree, &mp, 1);
            memset(&ht, 0, sizeof(ht));
            ht.pt = mp;
            SendMessageW(g_hTree, TVM_HITTEST, 0, (LPARAM)&ht);
            t = tree_note_from_item(ht.hItem);
            if (t && t != g_dragNote && !note_in_subtree(g_dragNote, t)) {
                g_dropNote = t;
                tab_drop_set(-1);
                if (!t->firstChild || t->expanded) {
                    g_dropMode = 0;
                    TreeView_SetInsertMark(g_hTree, NULL, FALSE);
                } else {
                    TreeView_GetItemRect(g_hTree, ht.hItem, &rc, FALSE);
                    g_dropMode = (mp.y > (rc.top + rc.bottom) / 2) ? 2 : 1;
                    TreeView_SetInsertMark(g_hTree, ht.hItem, g_dropMode == 2);
                }
            } else {
                g_dropNote = NULL;
                g_dropMode = 0;
                TreeView_SetInsertMark(g_hTree, NULL, FALSE);
                tab_drop_set(tab_drop_hit(pt));
            }
        }
        return 0;

    case WM_LBUTTONUP:
        if (g_dragTree && g_dragNote) {
            NOTE *n = g_dragNote, *t = g_dropNote;
            int mode = g_dropMode;
            int db = g_dropBook;
            g_dragTree = FALSE;
            g_dragNote = NULL;
            g_dropNote = NULL;
            g_dropMode = 0;
            g_dropBook = -1;
            ReleaseCapture();
            drag_tip_hide();
            TreeView_SetInsertMark(g_hTree, NULL, FALSE);
            InvalidateRect(g_hTab, NULL, TRUE);
            if (db >= 0 && db != g_curBook) {
                BOOK *src = cur_book(), *dst = g_books[db];
                NOTE *r;
                if (src->sel == n || note_in_subtree(n, src->sel)) {
                    r = n->prev ? n->prev : (n->next ? n->next : src->root.firstChild);
                    src->sel = (r == n) ? NULL : r;
                }
                note_unlink(n);
                note_link_child(&dst->root, n);
                dst->sel = n;
                g_dirty = TRUE;
                update_title();
                TabCtrl_SetCurSel(g_hTab, db);
                g_curBook = db;
                tree_rebuild();
            } else if (t && t != n && !note_in_subtree(n, t)) {
                note_unlink(n);
                if (mode == 0) note_link_child(t, n);
                else if (mode == 1) note_link_before(t, n);
                else note_link_after(t, n);
                cur_book()->sel = n;
                g_dirty = TRUE;
                update_title();
                tree_rebuild();
            }
        }
        return 0;

    case WM_CAPTURECHANGED:
        if (g_dragTree) {
            g_dragTree = FALSE;
            g_dragNote = NULL;
            g_dropNote = NULL;
            g_dropMode = 0;
            g_dropBook = -1;
            drag_tip_hide();
            TreeView_SetInsertMark(g_hTree, NULL, FALSE);
            InvalidateRect(g_hTab, NULL, TRUE);
        }
        return 0;

    case WM_CLOSE:
        if (confirm_discard()) {
            win_rect_save();
            DestroyWindow(h);
        }
        return 0;

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, w, l);
}

/* ------------------------------------------------------------------ */

/* main                                                                */
int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE hPrev, PWSTR lpCmdLine, int nShow)
{
    WNDCLASSW wc;
    MSG msg;
    HWND hMain = NULL;

    g_hInst = hInst;
    (void)hPrev; (void)lpCmdLine;

    CreateMutexW(NULL, TRUE, L"MiniNote.Instance");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND prev = FindWindowW(MAIN_CLASS, NULL);
        if (prev) {
            if (IsIconic(prev)) PostMessageW(prev, WM_SYSCOMMAND, SC_RESTORE, 0);
            SetForegroundWindow(prev);
        }
        return 0;
    }

    {
        INITCOMMONCONTROLSEX icc;
        icc.dwSize = sizeof(icc);
        icc.dwICC = ICC_TAB_CLASSES | ICC_TREEVIEW_CLASSES | ICC_STANDARD_CLASSES;
        InitCommonControlsEx(&icc);
    }

    memset(&wc, 0, sizeof(wc));
    wc.hInstance = hInst;
    wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(1));
    if (!wc.hIcon) wc.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = NULL;

    wc.lpfnWndProc = main_proc;
    wc.lpszClassName = MAIN_CLASS;
    if (!RegisterClassW(&wc)) return 1;

    wc.lpfnWndProc = split_proc;
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpszClassName = SPLIT_CLASS;
    RegisterClassW(&wc);

    wc.lpfnWndProc = menubar_proc;
    wc.style = 0;
    wc.lpszClassName = MENUCLASS;
    RegisterClassW(&wc);

    build_accel();
    build_menus();
    prefs_init_path();
    prefs_load();
    mru_load();
    theme_apply();

    if (g_winX != CW_USEDEFAULT && g_winW >= 200 && g_winH >= 150) {
        RECT wr;
        wr.left = g_winX; wr.top = g_winY;
        wr.right = g_winX + g_winW; wr.bottom = g_winY + g_winH;
        if (MonitorFromRect(&wr, MONITOR_DEFAULTTONULL))
            hMain = CreateWindowExW(0, MAIN_CLASS, APP_NAME,
                WS_OVERLAPPEDWINDOW,
                g_winX, g_winY, g_winW, g_winH,
                NULL, NULL, hInst, NULL);
    }
    if (!hMain)
        hMain = CreateWindowExW(0, MAIN_CLASS, APP_NAME,
            WS_OVERLAPPEDWINDOW,
            CW_USEDEFAULT, CW_USEDEFAULT, 980, 680,
            NULL, NULL, hInst, NULL);
    if (!hMain) return 1;
    g_hMain = hMain;

    SendMessageW(hMain, WM_SETICON, ICON_BIG, (LPARAM)LoadImageW(hInst,
        MAKEINTRESOURCEW(1), IMAGE_ICON,
        GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR));
    SendMessageW(hMain, WM_SETICON, ICON_SMALL, (LPARAM)LoadImageW(hInst,
        MAKEINTRESOURCEW(1), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR));

    doc_new();
    if (g_nMru > 0 && GetFileAttributesW(g_mru[0]) != INVALID_FILE_ATTRIBUTES)
        doc_open_path(g_mru[0]);
    layout();
    ShowWindow(hMain, g_winMax ? SW_SHOWMAXIMIZED : nShow);
    UpdateWindow(hMain);

    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (!TranslateAcceleratorW(hMain, g_hAccel, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    if (g_hAccel) DestroyAcceleratorTable(g_hAccel);
    return (int)msg.wParam;
}

