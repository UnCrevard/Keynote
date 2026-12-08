#include "mininote.h"

static HWND g_hFindEdit;   /* RichEdit cache : recherche dans toutes les notes */

void set_edit_bg(COLORREF c)
{
    g_editBk = c;
    SendMessageW(g_hEdit, EM_SETBKGNDCOLOR, 0, c);
}

/* ------------------------------------------------------------------ */

/* Boite de dialogue Rechercher / Remplacer                            */
WCHAR *edit_full_text(int *lenOut)
{
    int n;
    WCHAR *buf;

    if (!g_hEdit) return NULL;
    n = GetWindowTextLengthW(g_hEdit);
    buf = xmalloc(((size_t)n + 1) * sizeof(WCHAR));
    GetWindowTextW(g_hEdit, buf, n + 1);
    buf[n] = 0;
    if (lenOut) *lenOut = n;
    return buf;
}

/* Recherche `what` dans text a partir de `from` (avant/arriere) ;
 * renvoie l'indice ou -1 */
int find_from(const WCHAR *text, int len, int from, BOOL down,
                     BOOL matchCase, const WCHAR *what)
{
    int wlen = lstrlenW(what);
    WCHAR *hay, *needle;
    int i, found = -1;

    if (wlen == 0 || wlen > len) return -1;
    if (from < 0) from = 0;
    hay = xmalloc(((size_t)len + 1) * sizeof(WCHAR));
    needle = xmalloc(((size_t)wlen + 1) * sizeof(WCHAR));
    memcpy(hay, text, (size_t)len * sizeof(WCHAR));
    hay[len] = 0;
    memcpy(needle, what, (size_t)wlen * sizeof(WCHAR));
    needle[wlen] = 0;
    if (!matchCase) {
        CharUpperBuffW(hay, len);
        CharUpperBuffW(needle, wlen);
    }
    if (down) {
        for (i = from; i + wlen <= len; i++)
            if (memcmp(hay + i, needle, (size_t)wlen * sizeof(WCHAR)) == 0) { found = i; break; }
    } else {
        if (from > len - wlen) from = len - wlen;
        for (i = from; i >= 0; i--)
            if (memcmp(hay + i, needle, (size_t)wlen * sizeof(WCHAR)) == 0) { found = i; break; }
    }
    free(hay);
    free(needle);
    return found;
}

/* RichEdit cache pour charger le RTF des notes non affichees           */
static HWND find_edit(void)
{
    if (!g_hFindEdit && g_hMain)
        g_hFindEdit = CreateWindowExW(0, L"RICHEDIT50W", L"",
            WS_CHILD | ES_MULTILINE, 0, 0, 8, 8, g_hMain, NULL, g_hInst, NULL);
    return g_hFindEdit;
}

static BOOL find_edit_load(NOTE *n)
{
    INBUF in;
    EDITSTREAM es;
    CHARRANGE cr;

    if (!n || !find_edit()) return FALSE;
    if (n->rtf && n->rtfLen) {
        in.p = n->rtf;
        in.len = n->rtfLen;
        in.pos = 0;
        memset(&es, 0, sizeof(es));
        es.dwCookie = (DWORD_PTR)&in;
        es.pfnCallback = stream_in_cb;
        SendMessageW(g_hFindEdit, EM_STREAMIN, SF_RTF, (LPARAM)&es);
    } else {
        SetWindowTextW(g_hFindEdit, L"");
    }
    cr.cpMin = 0;
    cr.cpMax = 0;
    SendMessageW(g_hFindEdit, EM_EXSETSEL, 0, (LPARAM)&cr);
    return TRUE;
}

static void find_edit_save(NOTE *n)
{
    RTFBUF b;
    EDITSTREAM es;

    memset(&b, 0, sizeof(b));
    memset(&es, 0, sizeof(es));
    es.dwCookie = (DWORD_PTR)&b;
    es.pfnCallback = stream_out_cb;
    SendMessageW(g_hFindEdit, EM_STREAMOUT, SF_RTF, (LPARAM)&es);
    free(n->rtf);
    n->rtf = b.data;
    n->rtfLen = b.data ? b.len : 0;
}

static int find_edit_text(WCHAR **out)
{
    int n;
    WCHAR *buf;

    *out = NULL;
    n = GetWindowTextLengthW(g_hFindEdit);
    if (n <= 0) return 0;
    buf = xmalloc(((size_t)n + 1) * sizeof(WCHAR));
    GetWindowTextW(g_hFindEdit, buf, n + 1);
    buf[n] = 0;
    *out = buf;
    return n;
}

/* Notes du book courant en ordre prefixe                                */
static void doc_flatten(NOTE *p, NOTE ***arr, int *n, int *cap)
{
    NOTE *c;
    for (c = p->firstChild; c; c = c->next) {
        if (*n >= *cap) {
            *cap = *cap ? *cap * 2 : 32;
            *arr = xrealloc(*arr, (size_t)*cap * sizeof(NOTE *));
        }
        (*arr)[(*n)++] = c;
        doc_flatten(c, arr, n, cap);
    }
}

/* Cherche `what` dans les autres notes du book courant ; si trouve,
 * selectionne la note dans l'arbre puis le texte dans l'editeur.        */
static BOOL doc_find(HWND hDlg, BOOL down, const WCHAR *what, BOOL matchCase)
{
    BOOK *b = cur_book();
    NOTE **arr = NULL;
    int n = 0, cap = 0, i, cur = -1, cnt;

    (void)hDlg;
    if (!b) return FALSE;
    doc_flatten(&b->root, &arr, &n, &cap);
    if (!n) { free(arr); return FALSE; }
    for (i = 0; i < n; i++)
        if (arr[i] == g_curNote) { cur = i; break; }
    if (cur < 0) cur = down ? n - 1 : 0;
    for (cnt = 1; cnt < n; cnt++) {
        NOTE *cand;
        WCHAR *text;
        int len, found;
        i = cur + (down ? cnt : -cnt);
        if (i >= n) i -= n;
        if (i < 0) i += n;
        cand = arr[i];
        if (!cand->hItem || !find_edit_load(cand)) continue;
        len = find_edit_text(&text);
        if (len <= 0) { free(text); continue; }
        found = find_from(text, len, down ? 0 : len - 1, down, matchCase, what);
        free(text);
        if (found < 0) continue;
        free(arr);
        TreeView_SelectItem(g_hTree, cand->hItem);
        {
            CHARRANGE cr;
            cr.cpMin = found;
            cr.cpMax = found + lstrlenW(what);
            SendMessageW(g_hEdit, EM_EXSETSEL, 0, (LPARAM)&cr);
            SendMessageW(g_hEdit, EM_SCROLLCARET, 0, 0);
        }
        SetFocus(g_hEdit);
        return TRUE;
    }
    free(arr);
    return FALSE;
}

/* Remplace toutes les occurrences dans une note non affichee            */
static int doc_replace_in_note(NOTE *n, const WCHAR *what, const WCHAR *repl,
                               BOOL matchCase)
{
    int count = 0, rpos = 0;

    if (!n->hItem || !find_edit_load(n)) return 0;
    for (;;) {
        WCHAR *text;
        int len, f, wlen, rlen;
        CHARRANGE cr;
        wlen = lstrlenW(what);
        rlen = lstrlenW(repl);
        len = find_edit_text(&text);
        if (len <= 0) { free(text); break; }
        f = find_from(text, len, rpos, TRUE, matchCase, what);
        free(text);
        if (f < 0) break;
        cr.cpMin = f;
        cr.cpMax = f + wlen;
        SendMessageW(g_hFindEdit, EM_EXSETSEL, 0, (LPARAM)&cr);
        SendMessageW(g_hFindEdit, EM_REPLACESEL, TRUE, (LPARAM)repl);
        rpos = f + rlen;
        count++;
    }
    if (count) find_edit_save(n);
    return count;
}

BOOL do_find(HWND hDlg, BOOL down)
{
    CHARRANGE cr;
    WCHAR what[256];
    WCHAR *text;
    int len, from, found;
    BOOL matchCase;

    if (!g_hEdit) return FALSE;
    GetWindowTextW(GetDlgItem(hDlg, IDF_FIND), what, 256);
    if (!what[0]) return FALSE;
    matchCase = IsDlgButtonChecked(hDlg, IDF_CASE) == BST_CHECKED;
    text = edit_full_text(&len);
    if (!text) return FALSE;
    SendMessageW(g_hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
    from = down ? cr.cpMax : cr.cpMin - 1;
    found = find_from(text, len, from, down, matchCase, what);
    if (found < 0)
        found = down ? find_from(text, len, 0, TRUE, matchCase, what)
                     : find_from(text, len, len - 1, FALSE, matchCase, what);
    free(text);
    if (found < 0 && IsDlgButtonChecked(hDlg, IDF_DOC) == BST_CHECKED
        && doc_find(hDlg, down, what, matchCase))
        return TRUE;
    if (found < 0) {
        MessageBoxW(hDlg, L"Introuvable.", APP_NAME, MB_ICONINFORMATION);
        return FALSE;
    }
    cr.cpMin = found;
    cr.cpMax = found + lstrlenW(what);
    SendMessageW(g_hEdit, EM_EXSETSEL, 0, (LPARAM)&cr);
    SendMessageW(g_hEdit, EM_SCROLLCARET, 0, 0);
    return TRUE;
}

void do_replace(HWND hDlg)
{
    CHARRANGE cr;
    WCHAR what[256], repl[256];
    WCHAR *text;
    int len, f, wlen, rlen;
    BOOL matchCase;

    if (!g_hEdit) return;
    GetWindowTextW(GetDlgItem(hDlg, IDF_FIND), what, 256);
    GetWindowTextW(GetDlgItem(hDlg, IDF_REPL), repl, 256);
    wlen = lstrlenW(what);
    rlen = lstrlenW(repl);
    if (!wlen) return;
    matchCase = IsDlgButtonChecked(hDlg, IDF_CASE) == BST_CHECKED;
    SendMessageW(g_hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
    if (cr.cpMax - cr.cpMin == wlen) {
        text = edit_full_text(&len);
        if (text) {
            f = find_from(text + cr.cpMin, wlen, 0, TRUE, matchCase, what);
            free(text);
            if (f == 0) {
                SendMessageW(g_hEdit, EM_REPLACESEL, TRUE, (LPARAM)repl);
                cr.cpMax = cr.cpMin + rlen;
                SendMessageW(g_hEdit, EM_EXSETSEL, 0, (LPARAM)&cr);
                g_dirty = TRUE;
                update_title();
            }
        }
    }
    do_find(hDlg, TRUE);
}

void do_replace_all(HWND hDlg)
{
    WCHAR what[256], repl[256];
    WCHAR *text;
    int len, pos = 0, f, wlen, rlen, count = 0;
    BOOL matchCase;
    CHARRANGE cr;

    if (!g_hEdit) return;
    GetWindowTextW(GetDlgItem(hDlg, IDF_FIND), what, 256);
    GetWindowTextW(GetDlgItem(hDlg, IDF_REPL), repl, 256);
    wlen = lstrlenW(what);
    rlen = lstrlenW(repl);
    if (!wlen) return;
    matchCase = IsDlgButtonChecked(hDlg, IDF_CASE) == BST_CHECKED;
    for (;;) {
        text = edit_full_text(&len);
        if (!text) break;
        f = find_from(text, len, pos, TRUE, matchCase, what);
        free(text);
        if (f < 0) break;
        cr.cpMin = f;
        cr.cpMax = f + wlen;
        SendMessageW(g_hEdit, EM_EXSETSEL, 0, (LPARAM)&cr);
        SendMessageW(g_hEdit, EM_REPLACESEL, TRUE, (LPARAM)repl);
        pos = f + rlen;
        count++;
    }
    if (IsDlgButtonChecked(hDlg, IDF_DOC) == BST_CHECKED) {
        BOOK *b = cur_book();
        NOTE **arr = NULL;
        int n = 0, cap = 0, i;
        if (b) {
            doc_flatten(&b->root, &arr, &n, &cap);
            for (i = 0; i < n; i++) {
                int c;
                if (arr[i] == g_curNote) continue;
                c = doc_replace_in_note(arr[i], what, repl, matchCase);
                if (c) count += c;
            }
            free(arr);
        }
    }
    if (!count) {
        MessageBoxW(hDlg, L"Introuvable.", APP_NAME, MB_ICONINFORMATION);
    } else {
        g_dirty = TRUE;
        update_title();
    }
}

LRESULT CALLBACK find_proc(HWND h, UINT msg, WPARAM w, LPARAM l)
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

    case WM_CTLCOLORSTATIC:
        if (g_dark) {
            SetBkMode((HDC)w, TRANSPARENT);
            SetTextColor((HDC)w, RGB(230, 230, 230));
            return (LRESULT)g_hbrMain;
        }
        break;

    case WM_CTLCOLOREDIT:
        if (g_dark && g_hbrCtl) {
            SetBkColor((HDC)w, RGB(43, 43, 43));
            SetTextColor((HDC)w, RGB(240, 240, 240));
            return (LRESULT)g_hbrCtl;
        }
        break;

    case WM_COMMAND:
        switch (LOWORD(w)) {
        case IDOK:
        case IDF_NEXT:  do_find(h, TRUE); return 0;
        case IDF_PREV:  do_find(h, FALSE); return 0;
        case IDF_REPL1: do_replace(h); return 0;
        case IDF_REPLALL: do_replace_all(h); return 0;
        case IDF_CASE:
        case IDF_CASEL: {
            HWND cb = GetDlgItem(h, IDF_CASE);
            BOOL on;
            if (LOWORD(w) == IDF_CASEL) {
                on = (IsDlgButtonChecked(h, IDF_CASE) != BST_CHECKED);
                SendMessageW(cb, BM_SETCHECK, on ? BST_CHECKED : BST_UNCHECKED, 0);
            }
            return 0;
        }
        case IDF_DOC: {
            HWND cb = GetDlgItem(h, IDF_DOC);
            BOOL on = (IsDlgButtonChecked(h, IDF_DOC) != BST_CHECKED);
            SendMessageW(cb, BM_SETCHECK, on ? BST_CHECKED : BST_UNCHECKED, 0);
            return 0;
        }
        case IDCANCEL:
            g_hFind = NULL;
            DestroyWindow(h);
            return 0;
        }
        break;

    case WM_CLOSE:
        g_hFind = NULL;
        DestroyWindow(h);
        return 0;

    case WM_DESTROY:
        if (g_hFind == h) g_hFind = NULL;
        break;
    }
    return DefWindowProcW(h, msg, w, l);
}

void find_open(void)
{
    static BOOL registered = FALSE;
    RECT rc;
    HWND c;
    MSG msg;
    CHARRANGE cr;
    WCHAR sel[256];

    if (g_hFind) {
        SetForegroundWindow(g_hFind);
        return;
    }
    if (!g_hMain || !g_hEdit) return;

    if (!registered) {
        WNDCLASSW wc;
        memset(&wc, 0, sizeof(wc));
        wc.lpfnWndProc = find_proc;
        wc.hInstance = g_hInst;
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        wc.hbrBackground = NULL;
        wc.lpszClassName = FIND_CLASS;
        RegisterClassW(&wc);
        registered = TRUE;
    }

    rc.left = 0; rc.top = 0; rc.right = 384; rc.bottom = 184;
    AdjustWindowRectEx(&rc, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, FALSE, 0);

    g_hFind = CreateWindowExW(0, FIND_CLASS, L"Rechercher / Remplacer",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
        CW_USEDEFAULT, CW_USEDEFAULT, rc.right - rc.left, rc.bottom - rc.top,
        g_hMain, NULL, g_hInst, NULL);
    if (!g_hFind) return;

    prefs_ctl(g_hFind, L"STATIC", L"Rechercher :", 0, 14, 16, 90, 18, 0);
    c = prefs_ctl(g_hFind, L"EDIT", L"",
        WS_TABSTOP | ES_AUTOHSCROLL, 110, 12, 260, 24, IDF_FIND);
    prefs_ctl(g_hFind, L"STATIC", L"Remplacer par :", 0, 14, 46, 90, 18, 0);
    prefs_ctl(g_hFind, L"EDIT", L"",
        WS_TABSTOP | ES_AUTOHSCROLL, 110, 42, 260, 24, IDF_REPL);
    c = prefs_ctl(g_hFind, L"BUTTON", L"",
        WS_TABSTOP | BS_AUTOCHECKBOX, 14, 76, 20, 18, IDF_CASE);
    {
        FN_SETWINDOWTHEME swt = theme_set_window_theme();
        if (swt && g_dark) swt(c, L"DarkMode_Explorer", NULL);
    }
    prefs_ctl(g_hFind, L"STATIC", L"Respecter la casse",
        SS_NOTIFY, 42, 77, 180, 18, IDF_CASEL);
    c = prefs_ctl(g_hFind, L"BUTTON", L"",
        WS_TABSTOP | BS_AUTOCHECKBOX, 232, 76, 20, 18, IDF_DOC);
    {
        FN_SETWINDOWTHEME swt = theme_set_window_theme();
        if (swt && g_dark) swt(c, L"DarkMode_Explorer", NULL);
    }
    prefs_ctl(g_hFind, L"STATIC", L"Dans tout l'onglet",
        SS_NOTIFY, 260, 77, 110, 18, IDF_DOC);

    prefs_ctl(g_hFind, L"BUTTON", L"Suivant",
        WS_TABSTOP | BS_OWNERDRAW | BS_DEFPUSHBUTTON, 14, 104, 110, 28, IDF_NEXT);
    prefs_ctl(g_hFind, L"BUTTON", L"Precedent",
        WS_TABSTOP | BS_OWNERDRAW, 130, 104, 110, 28, IDF_PREV);
    prefs_ctl(g_hFind, L"BUTTON", L"Remplacer",
        WS_TABSTOP | BS_OWNERDRAW, 246, 104, 124, 28, IDF_REPL1);
    prefs_ctl(g_hFind, L"BUTTON", L"Remplacer tout",
        WS_TABSTOP | BS_OWNERDRAW, 14, 140, 110, 28, IDF_REPLALL);
    prefs_ctl(g_hFind, L"BUTTON", L"Fermer",
        WS_TABSTOP | BS_OWNERDRAW, 246, 140, 124, 28, IDCANCEL);

    SendMessageW(g_hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
    if (cr.cpMax > cr.cpMin && cr.cpMax - cr.cpMin < 256) {
        sel[0] = 0;
        if (SendMessageW(g_hEdit, EM_GETSELTEXT, 0, (LPARAM)sel))
            SetWindowTextW(GetDlgItem(g_hFind, IDF_FIND), sel);
    }
    SetFocus(GetDlgItem(g_hFind, IDF_FIND));
    SendMessageW(GetDlgItem(g_hFind, IDF_FIND), EM_SETSEL, 0, -1);

    EnableWindow(g_hMain, FALSE);
    ShowWindow(g_hFind, SW_SHOW);

    while (g_hFind && GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (!IsDialogMessageW(g_hFind, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    EnableWindow(g_hMain, TRUE);
    SetActiveWindow(g_hMain);
    SetFocus(g_hEdit);
}

/* Retour automatique a la ligne dans l'editeur : EM_SETTARGETDEVICE
   pilote seul la largeur de formatage (EM_SETRECT ne fait que decaler
   l'origine) ; il faut donc lui passer client - 2*EDIT_PAD en twips.  */
void wrap_apply(void)
{
    RECT rc;
    HDC dc;
    int ppx, w = 1;

    if (g_wordWrap) {
        GetClientRect(g_hEdit, &rc);
        w = rc.right - rc.left - 2 * EDIT_PAD;
        if (w < 1) w = 1;
        dc = GetDC(g_hEdit);
        ppx = GetDeviceCaps(dc, LOGPIXELSX);
        ReleaseDC(g_hEdit, dc);
        w = MulDiv(w, 1440, ppx);
    }
    /* 0,largeur = wrap a largeur donnee ; 0,1 = pas de wrap */
    SendMessageW(g_hEdit, EM_SETTARGETDEVICE, 0,
        g_wordWrap ? (LPARAM)w : 1);
    InvalidateRect(g_hEdit, NULL, TRUE);
}

/* Copie une chaine dans le presse-papiers (CF_UNICODETEXT) */
void clipboard_copy_text(const WCHAR *s)
{
    int n = lstrlenW(s);
    HGLOBAL g;
    void *p;

    if (n <= 0) return;
    g = GlobalAlloc(GMEM_MOVEABLE, (size_t)(n + 1) * sizeof(WCHAR));
    if (!g) return;
    p = GlobalLock(g);
    if (!p) { GlobalFree(g); return; }
    memcpy(p, s, (size_t)(n + 1) * sizeof(WCHAR));
    GlobalUnlock(g);
    if (OpenClipboard(g_hMain)) {
        EmptyClipboard();
        SetClipboardData(CF_UNICODETEXT, g);
        CloseClipboard();
    } else {
        GlobalFree(g);
    }
}

/* Extrait le texte d'une plage de l'editeur */
BOOL edit_range_text(const CHARRANGE *cr, WCHAR *buf, int max)
{
    TEXTRANGEW tr;
    int n;

    if (!g_hEdit || !cr || cr->cpMax <= cr->cpMin) return FALSE;
    n = cr->cpMax - cr->cpMin;
    if (n >= max) n = max - 1;
    tr.chrg.cpMin = cr->cpMin;
    tr.chrg.cpMax = cr->cpMin + n;
    tr.lpstrText = buf;
    buf[0] = 0;
    return SendMessageW(g_hEdit, EM_GETTEXTRANGE, 0, (LPARAM)&tr) > 0;
}

/* Ouvre une URL dans le navigateur par defaut */
void open_url(const WCHAR *url)
{
    WCHAR full[2080];

    if (!url[0]) return;
    if (wcsnicmp(url, L"http://", 7) && wcsnicmp(url, L"https://", 8) &&
        wcsnicmp(url, L"mailto:", 7) && wcsnicmp(url, L"ftp://", 6) &&
        wcsnicmp(url, L"file://", 7))
        _snwprintf(full, 2080, L"http://%s", url);
    else
        _snwprintf(full, 2080, L"%s", url);
    full[2079] = 0;
    ShellExecuteW(g_hMain, L"open", full, NULL, NULL, SW_SHOWNORMAL);
}

/* Detecte une URL sous un point (coords client editeur) : token contigu
 * sans espace, reconnaissant http/https/ftp/mailto ou www./ftp. */
BOOL edit_url_at(POINT pt, WCHAR *buf, int max)
{
    static const WCHAR *seps = L" \t\r\n<>\"()[]{}|";
    WCHAR win[640];
    TEXTRANGEW tr;
    POINTL ptl;
    LRESULT total;
    int idx, from, len, c, s, e;

    if (!g_hEdit) return FALSE;
    total = SendMessageW(g_hEdit, WM_GETTEXTLENGTH, 0, 0);
    if (total <= 0) return FALSE;
    ptl.x = pt.x;
    ptl.y = pt.y;
    idx = (int)SendMessageW(g_hEdit, EM_CHARFROMPOS, 0, (LPARAM)&ptl);
    if (idx < 0 || idx >= (int)total) return FALSE;
    from = idx - 300;
    if (from < 0) from = 0;
    len = (int)total - from;
    if (len > 600) len = 600;
    if (idx < from || idx >= from + len) return FALSE;
    tr.chrg.cpMin = from;
    tr.chrg.cpMax = from + len;
    tr.lpstrText = win;
    win[0] = 0;
    if (SendMessageW(g_hEdit, EM_GETTEXTRANGE, 0, (LPARAM)&tr) <= 0)
        return FALSE;
    c = idx - from;
    s = c;
    while (s > 0 && !wcschr(seps, win[s - 1])) s--;
    e = c;
    while (e < len && !wcschr(seps, win[e])) e++;
    if (e <= s || e - s >= max) return FALSE;
    memcpy(buf, win + s, (size_t)(e - s) * sizeof(WCHAR));
    buf[e - s] = 0;
    if (wcsnicmp(buf, L"http://", 7) && wcsnicmp(buf, L"https://", 8) &&
        wcsnicmp(buf, L"ftp://", 6) && wcsnicmp(buf, L"mailto:", 7) &&
        wcsnicmp(buf, L"www.", 4) && wcsnicmp(buf, L"ftp.", 4))
        return FALSE;
    return TRUE;
}

/* Menu contextuel de l'editeur (clic droit dans une note) */
void edit_context_menu(void)
{
    HMENU m;
    POINT pt, ptc;
    WCHAR url[2048];
    BOOL onUrl;
    int cmd;

    if (!g_hEdit) return;
    GetCursorPos(&pt);
    ptc = pt;
    ScreenToClient(g_hEdit, &ptc);
    onUrl = edit_url_at(ptc, url, 2048);
    m = CreatePopupMenu();
    if (onUrl) {
        AppendMenuW(m, MF_STRING, 9001, L"Ouvrir le lien");
        AppendMenuW(m, MF_STRING, 9002, L"Copier le lien");
        AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    }
    AppendMenuW(m, MF_STRING, IDM_EDIT_UNDO, L"Annuler");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING, IDM_EDIT_CUT, L"Couper");
    AppendMenuW(m, MF_STRING, IDM_EDIT_COPY, L"Copier");
    AppendMenuW(m, MF_STRING, IDM_EDIT_PASTE, L"Coller");
    AppendMenuW(m, MF_STRING, IDM_EDIT_DEL, L"Supprimer");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING, IDM_EDIT_ALL, L"Tout selectionner");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING, IDM_FMT_COLOR, L"Couleur de l'encre...");
    AppendMenuW(m, MF_STRING, IDT_BKG, L"Fond du texte...");
    AppendMenuW(m, MF_STRING, IDM_FMT_FONT, L"Police...");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING, IDM_NOTE_INK, L"Encre de la note...");
    AppendMenuW(m, MF_STRING, IDM_NOTE_FONT, L"Police de la note...");
    AppendMenuW(m, MF_STRING, IDM_NOTE_BKG, L"Fond de la note...");
    AppendMenuW(m, MF_STRING, IDM_NOTE_BGRESET, L"Fond de la note par defaut");
    menu_update_states(m);
    SetForegroundWindow(g_hMain);
    cmd = TrackPopupMenu(m,
        TPM_RIGHTBUTTON | TPM_RETURNCMD | TPM_NONOTIFY,
        pt.x, pt.y, 0, g_hMain, NULL);
    DestroyMenu(m);
    if (cmd == 9001) {
        open_url(url);
        return;
    }
    if (cmd == 9002) {
        clipboard_copy_text(url);
        return;
    }
    if (cmd)
        PostMessageW(g_hMain, WM_COMMAND, MAKEWPARAM(cmd, 0), 0);
}

/* Cadre fixe autour de la zone reservee de la palette (10 slots + bouton +) */
void palette_frame_rect(RECT *rc)
{
    rc->left = PAL_X0 - 4;
    rc->top = tool_y();
    rc->right = PAL_X0 + 11 * PAL_W;
    rc->bottom = tool_y() + TOOL_H;
}

/* Rend visibles les gouttes de la palette configurees + le bouton d'ajout */
void palette_apply(void)
{
    int i;
    RECT pf;

    for (i = 0; i < 10; i++) {
        if (!g_hPalBtn[i]) continue;
        ShowWindow(g_hPalBtn[i], (i < g_nPalette) ? SW_SHOWNOACTIVATE : SW_HIDE);
        InvalidateRect(g_hPalBtn[i], NULL, TRUE);
    }
    if (g_hPalAdd) {
        SetWindowPos(g_hPalAdd, NULL, PAL_X0 + g_nPalette * PAL_W, tool_y(),
            0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        ShowWindow(g_hPalAdd, (g_nPalette < 10) ? SW_SHOWNOACTIVATE : SW_HIDE);
    }
    palette_frame_rect(&pf);
    InvalidateRect(g_hMain, &pf, TRUE);
}

/* Bouton + de la palette : ajoute une couleur via le selecteur */
void palette_add_color(void)
{
    CHOOSECOLORW cc;

    if (g_nPalette >= 10) return;
    memset(&cc, 0, sizeof(cc));
    cc.lStructSize = sizeof(cc);
    cc.hwndOwner = g_hMain;
    cc.rgbResult = g_lastInk;
    cc.lpCustColors = g_custColors;
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (!ChooseColorW(&cc)) return;
    g_palette[g_nPalette++] = cc.rgbResult;
    g_lastInk = cc.rgbResult;
    palette_apply();
    prefs_save();
}

BOOL palette_has(COLORREF c)
{
    int i;
    for (i = 0; i < g_nPalette; i++)
        if (g_palette[i] == c) return TRUE;
    return FALSE;
}

/* Menu contextuel d'une goutte de la palette de la barre d'outils */
void palette_context_menu(int idx)
{
    HMENU m;
    POINT pt;
    int cmd;

    if (idx < 0 || idx >= 10 || idx >= g_nPalette) return;
    GetCursorPos(&pt);
    m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING, 1, L"Appliquer comme encre");
    AppendMenuW(m, MF_STRING, 2, L"Appliquer comme fond");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING | ((g_nPalette < 10 && !palette_has(g_lastInk))
        ? 0 : MF_GRAYED), 3, L"Ajouter la couleur encre actuelle");
    AppendMenuW(m, MF_STRING, 4, L"Supprimer");
    SetForegroundWindow(g_hMain);
    cmd = TrackPopupMenu(m,
        TPM_RIGHTBUTTON | TPM_RETURNCMD | TPM_NONOTIFY,
        pt.x, pt.y, 0, g_hMain, NULL);
    DestroyMenu(m);
    switch (cmd) {
    case 1: fmt_apply_ink(g_palette[idx]); break;
    case 2: fmt_apply_back(g_palette[idx]); break;
    case 3:
        g_palette[g_nPalette++] = g_lastInk;
        palette_apply();
        prefs_save();
        break;
    case 4: {
        int k;
        for (k = idx; k < g_nPalette - 1; k++) g_palette[k] = g_palette[k + 1];
        g_nPalette--;
        palette_apply();
        prefs_save();
        break;
    }
    }
}

void fmt_align(WORD align)
{
    PARAFORMAT pf;

    memset(&pf, 0, sizeof(pf));
    pf.cbSize = sizeof(pf);
    pf.dwMask = PFM_ALIGNMENT;
    pf.wAlignment = align;
    SendMessageW(g_hEdit, EM_SETPARAFORMAT, 0, (LPARAM)&pf);
    g_dirty = TRUE;
    update_title();
    toolbar_sync();
}

void fmt_face_from_combo(void)
{
    WCHAR face[LF_FACESIZE];
    CHARFORMAT2W cf;

    if (!g_hEdit || g_tbSync) return;
    if (GetWindowTextW(g_hFontCombo, face, LF_FACESIZE) <= 0) return;
    memset(&cf, 0, sizeof(cf));
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_FACE | CFM_CHARSET;
    lstrcpynW(cf.szFaceName, face, LF_FACESIZE);
    cf.bCharSet = DEFAULT_CHARSET;
    SendMessageW(g_hEdit, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
    g_dirty = TRUE;
    update_title();
}

void fmt_size_from_combo(void)
{
    WCHAR buf[16];
    CHARFORMAT2W cf;
    int pts, idx;

    if (!g_hEdit || g_tbSync) return;
    idx = (int)SendMessageW(g_hSizeCombo, CB_GETCURSEL, 0, 0);
    if (idx >= 0) {
        buf[0] = 0;
        SendMessageW(g_hSizeCombo, CB_GETLBTEXT, idx, (LPARAM)buf);
    } else {
        GetWindowTextW(g_hSizeCombo, buf, 16);
    }
    pts = _wtoi(buf);
    if (pts < 1 || pts > 1000) return;
    memset(&cf, 0, sizeof(cf));
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_SIZE;
    cf.yHeight = pts * 20;
    SendMessageW(g_hEdit, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
    g_dirty = TRUE;
    update_title();
    toolbar_sync();
}

/* Duplique la ligne du curseur (Ctrl+D) */
void fmt_dup_line(void)
{
    CHARRANGE cr;
    WCHAR *line, *ins;
    int ln, ls, len, got;
    LRESULT pos;

    if (!g_hEdit) return;
    SendMessageW(g_hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
    ln = (int)SendMessageW(g_hEdit, EM_LINEFROMCHAR, (WPARAM)cr.cpMax, 0);
    ls = (int)SendMessageW(g_hEdit, EM_LINEINDEX, (WPARAM)ln, 0);
    if (ls < 0) return;
    len = (int)SendMessageW(g_hEdit, EM_LINELENGTH, (WPARAM)ls, 0);
    if (len < 0) len = 0;
    line = xmalloc(((size_t)len + 2) * sizeof(WCHAR));
    ins = xmalloc(((size_t)len + 3) * sizeof(WCHAR));
    *(WORD *)line = (WORD)len;
    got = (int)SendMessageW(g_hEdit, EM_GETLINE, (WPARAM)ln, (LPARAM)line);
    if (got < 0) got = 0;
    line[got] = 0;
    ins[0] = L'\r';
    memcpy(ins + 1, line, ((size_t)got + 1) * sizeof(WCHAR));
    pos = ls + got;
    SendMessageW(g_hEdit, EM_SETSEL, (WPARAM)pos, (LPARAM)pos);
    SendMessageW(g_hEdit, EM_REPLACESEL, TRUE, (LPARAM)ins);
    SendMessageW(g_hEdit, EM_SETSEL, (WPARAM)(pos + 1 + got), (LPARAM)(pos + 1 + got));
    g_dirty = TRUE;
    update_title();
    free(line);
    free(ins);
}

/* Tri les lignes de la selection (ordre alphabetique, insensible a la casse) */
void fmt_sort_lines(void)
{
    CHARRANGE cr;
    LRESULT n;
    WCHAR *txt, *out, *p;
    const WCHAR **lines;
    int cnt = 0, i, j;
    size_t total;

    if (!g_hEdit) return;
    SendMessageW(g_hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
    if (cr.cpMax <= cr.cpMin) return;
    n = cr.cpMax - cr.cpMin;
    txt = xmalloc(((size_t)n + 1) * sizeof(WCHAR));
    if (!SendMessageW(g_hEdit, EM_GETSELTEXT, 0, (LPARAM)txt)) {
        free(txt);
        return;
    }
    lines = xmalloc(((size_t)n + 2) * sizeof(WCHAR *));
    p = txt;
    while (*p) {
        lines[cnt++] = p;
        p = wcschr(p, L'\r');
        if (!p) break;
        *p = 0;
        p++;
        if (*p == L'\n') p++;
    }
    for (i = 1; i < cnt; i++) {
        const WCHAR *k = lines[i];
        j = i - 1;
        while (j >= 0 && lstrcmpiW(lines[j], k) > 0) {
            lines[j + 1] = lines[j];
            j--;
        }
        lines[j + 1] = k;
    }
    total = 1;
    for (i = 0; i < cnt; i++) total += wcslen(lines[i]) + 1;
    out = xmalloc(total * sizeof(WCHAR));
    out[0] = 0;
    for (i = 0; i < cnt; i++) {
        if (i) lstrcatW(out, L"\r");
        lstrcatW(out, lines[i]);
    }
    SendMessageW(g_hEdit, EM_EXSETSEL, 0, (LPARAM)&cr);
    SendMessageW(g_hEdit, EM_REPLACESEL, TRUE, (LPARAM)out);
    g_dirty = TRUE;
    update_title();
    free(txt);
    free(lines);
    free(out);
}

/* Copie l'indentation (espaces/tabulations) de la ligne precedente
 * au debut de la nouvelle ligne apres un appui sur Entree */
BOOL autoindent_apply(void)
{
    CHARRANGE cr;
    WCHAR *line, buf[260];
    int ln, ls, len, got, limit, i, n = 0;

    if (!g_hEdit) return FALSE;
    SendMessageW(g_hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
    if (cr.cpMax <= 0 || cr.cpMin != cr.cpMax) return FALSE;
    ln = (int)SendMessageW(g_hEdit, EM_LINEFROMCHAR, (WPARAM)cr.cpMax, 0);
    ls = (int)SendMessageW(g_hEdit, EM_LINEINDEX, (WPARAM)ln, 0);
    if (ls < 0 || ls > cr.cpMax) return FALSE;
    len = (int)SendMessageW(g_hEdit, EM_LINELENGTH, (WPARAM)ls, 0);
    if (len < 0) len = 0;
    line = xmalloc(((size_t)len + 2) * sizeof(WCHAR));
    *(WORD *)line = (WORD)len;
    got = (int)SendMessageW(g_hEdit, EM_GETLINE, (WPARAM)ln, (LPARAM)line);
    if (got < 0) got = 0;
    line[got] = 0;
    limit = (int)(cr.cpMax - ls);
    if (limit > got) limit = got;
    for (i = 0; i < limit; i++) {
        if (line[i] != L' ' && line[i] != L'\t') break;
    }
    for (n = 0; n < i && n < 255; n++) buf[n] = line[n];
    free(line);
    if (n == 0) return FALSE;
    memmove(buf + 1, buf, (size_t)n * sizeof(WCHAR));
    buf[0] = L'\r';
    buf[n + 1] = 0;
    SendMessageW(g_hEdit, EM_REPLACESEL, TRUE, (LPARAM)buf);
    return TRUE;
}

/* ------------------------------------------------------------------ */

/* Format (RTF)                                                        */
void fmt_get(CHARFORMAT2W *cf)
{
    memset(cf, 0, sizeof(*cf));
    cf->cbSize = sizeof(*cf);
    SendMessageW(g_hEdit, EM_GETCHARFORMAT, SCF_SELECTION, (LPARAM)cf);
}

void fmt_toggle(DWORD mask, DWORD effect)
{
    CHARFORMAT2W cf;
    fmt_get(&cf);
    cf.dwMask |= mask;
    if (cf.dwEffects & effect) cf.dwEffects &= ~effect;
    else cf.dwEffects |= effect;
    SendMessageW(g_hEdit, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
    g_dirty = TRUE;
    toolbar_sync();
}

void fmt_color(void)
{
    CHOOSECOLORW cc;
    CHARFORMAT2W cf;

    fmt_get(&cf);
    memset(&cc, 0, sizeof(cc));
    cc.lStructSize = sizeof(cc);
    cc.hwndOwner = g_hMain;
    cc.rgbResult = (cf.dwEffects & CFE_AUTOCOLOR) ? RGB(0, 0, 0) : cf.crTextColor;
    cc.lpCustColors = g_custColors;
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (!ChooseColorW(&cc)) return;

    memset(&cf, 0, sizeof(cf));
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_COLOR;
    cf.crTextColor = cc.rgbResult;
    SendMessageW(g_hEdit, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
    g_lastInk = cc.rgbResult;
    g_dirty = TRUE;
    toolbar_sync();
}

/* Applique une couleur d'encre directe (palette de la barre d'outils) */
void fmt_apply_ink(COLORREF c)
{
    CHARFORMAT2W cf;

    memset(&cf, 0, sizeof(cf));
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_COLOR;
    cf.crTextColor = c;
    SendMessageW(g_hEdit, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
    g_lastInk = c;
    g_dirty = TRUE;
    toolbar_sync();
}

/* Applique une couleur de fond de selection directe */
void fmt_apply_back(COLORREF c)
{
    CHARFORMAT2W cf;

    memset(&cf, 0, sizeof(cf));
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_BACKCOLOR;
    cf.crBackColor = c;
    SendMessageW(g_hEdit, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
    g_dirty = TRUE;
    toolbar_sync();
}

/* Ctrl+R : remet la selection au style et aux couleurs par defaut */
void fmt_reset(void)
{
    CHARFORMAT2W cf, def;
    PARAFORMAT pf;
    COLORREF noteBg;

    memset(&def, 0, sizeof(def));
    def.cbSize = sizeof(def);
    SendMessageW(g_hEdit, EM_GETCHARFORMAT, SCF_DEFAULT, (LPARAM)&def);

    memset(&cf, 0, sizeof(cf));
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_BOLD | CFM_ITALIC | CFM_UNDERLINE | CFM_STRIKEOUT |
        CFM_COLOR | CFM_BACKCOLOR;
    cf.dwEffects = def.dwEffects & (CFE_BOLD | CFE_ITALIC |
        CFE_UNDERLINE | CFE_STRIKEOUT);
    cf.crTextColor = (def.dwEffects & CFE_AUTOCOLOR) ? g_defText : def.crTextColor;
    noteBg = (g_curNote && g_curNote->hasBg) ? g_curNote->bg : g_defBk;
    cf.crBackColor = noteBg;
    if (def.szFaceName[0]) {
        cf.dwMask |= CFM_FACE;
        lstrcpynW(cf.szFaceName, def.szFaceName, LF_FACESIZE);
    } else if (g_defFace[0]) {
        cf.dwMask |= CFM_FACE;
        lstrcpynW(cf.szFaceName, g_defFace, LF_FACESIZE);
    }
    if (def.yHeight > 0) {
        cf.dwMask |= CFM_SIZE;
        cf.yHeight = def.yHeight;
    } else if (g_defHeight) {
        cf.dwMask |= CFM_SIZE;
        cf.yHeight = (LONG)g_defHeight;
    }
    SendMessageW(g_hEdit, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);

    memset(&pf, 0, sizeof(pf));
    pf.cbSize = sizeof(pf);
    pf.dwMask = PFM_ALIGNMENT;
    pf.wAlignment = PFA_LEFT;
    SendMessageW(g_hEdit, EM_SETPARAFORMAT, 0, (LPARAM)&pf);

    g_dirty = TRUE;
    toolbar_sync();
}

/* Encre de toute la note (menu contextuel) */
void fmt_color_all(void)
{
    CHOOSECOLORW cc;
    CHARFORMAT2W cf;

    memset(&cc, 0, sizeof(cc));
    cc.lStructSize = sizeof(cc);
    cc.hwndOwner = g_hMain;
    cc.rgbResult = g_lastInk;
    cc.lpCustColors = g_custColors;
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (!ChooseColorW(&cc)) return;

    memset(&cf, 0, sizeof(cf));
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_COLOR;
    cf.crTextColor = cc.rgbResult;
    SendMessageW(g_hEdit, EM_SETCHARFORMAT, SCF_ALL, (LPARAM)&cf);
    g_lastInk = cc.rgbResult;
    g_dirty = TRUE;
    toolbar_sync();
}

/* Police de toute la note (garde gras/italique par segment) */
void fmt_font_all(void)
{
    LOGFONTW lf;
    CHOOSEFONTW chf;
    CHARFORMAT2W cf;
    HDC hdc;
    int dpi;

    hdc = GetDC(NULL);
    dpi = GetDeviceCaps(hdc, LOGPIXELSY);
    ReleaseDC(NULL, hdc);
    memset(&lf, 0, sizeof(lf));
    lf.lfCharSet = DEFAULT_CHARSET;
    lf.lfHeight = -MulDiv(11, dpi, 72);
    memset(&chf, 0, sizeof(chf));
    chf.lStructSize = sizeof(chf);
    chf.hwndOwner = g_hMain;
    chf.lpLogFont = &lf;
    chf.Flags = CF_SCREENFONTS | CF_EFFECTS | CF_SCALABLEONLY;
    if (!ChooseFontW(&chf)) return;

    memset(&cf, 0, sizeof(cf));
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_FACE | CFM_SIZE;
    lstrcpynW(cf.szFaceName, lf.lfFaceName, LF_FACESIZE);
    cf.yHeight = (LONG)MulDiv(-lf.lfHeight, 1440, dpi);
    if (cf.yHeight <= 0) cf.yHeight = 220;
    SendMessageW(g_hEdit, EM_SETCHARFORMAT, SCF_ALL, (LPARAM)&cf);
    g_dirty = TRUE;
    toolbar_sync();
}

/* Fond propre a la note courante (menu contextuel) */
void note_bg_pick(void)
{
    COLORREF c;

    if (!g_curNote) return;
    c = g_curNote->hasBg ? g_curNote->bg : g_defBk;
    if (!prefs_pick_color(&c)) return;
    g_curNote->hasBg = TRUE;
    g_curNote->bg = c;
    set_edit_bg(c);
    g_dirty = TRUE;
    update_title();
}

void fmt_back_color(void)
{
    CHOOSECOLORW cc;
    CHARFORMAT2W cf;

    fmt_get(&cf);
    memset(&cc, 0, sizeof(cc));
    cc.lStructSize = sizeof(cc);
    cc.hwndOwner = g_hMain;
    cc.rgbResult = (cf.dwEffects & CFE_AUTOBACKCOLOR) ? g_editBk : cf.crBackColor;
    cc.lpCustColors = g_custColors;
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (!ChooseColorW(&cc)) return;

    memset(&cf, 0, sizeof(cf));
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_BACKCOLOR;
    cf.crBackColor = cc.rgbResult;
    SendMessageW(g_hEdit, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
    g_dirty = TRUE;
    toolbar_sync();
}

void fmt_font(void)
{
    CHARFORMAT2W cf, out;
    LOGFONTW lf;
    CHOOSEFONTW chf;
    HDC hdc;
    int dpi;

    if (!g_hEdit) return;
    hdc = GetDC(NULL);
    dpi = GetDeviceCaps(hdc, LOGPIXELSY);
    ReleaseDC(NULL, hdc);

    fmt_get(&cf);
    memset(&lf, 0, sizeof(lf));
    lf.lfHeight = cf.yHeight ? -MulDiv(cf.yHeight, dpi, 1440) : -MulDiv(11, dpi, 72);
    lf.lfWeight = (cf.dwEffects & CFE_BOLD) ? FW_BOLD : FW_NORMAL;
    lf.lfItalic = (cf.dwEffects & CFE_ITALIC) ? TRUE : FALSE;
    lf.lfUnderline = (cf.dwEffects & CFE_UNDERLINE) ? TRUE : FALSE;
    lf.lfStrikeOut = (cf.dwEffects & CFE_STRIKEOUT) ? TRUE : FALSE;
    lf.lfCharSet = cf.bCharSet;
    if (cf.szFaceName[0]) lstrcpynW(lf.lfFaceName, cf.szFaceName, LF_FACESIZE);

    memset(&chf, 0, sizeof(chf));
    chf.lStructSize = sizeof(chf);
    chf.hwndOwner = g_hMain;
    chf.lpLogFont = &lf;
    chf.iPointSize = cf.yHeight ? cf.yHeight / 2 : 110;
    chf.Flags = CF_SCREENFONTS | CF_EFFECTS | CF_INITTOLOGFONTSTRUCT | CF_SCALABLEONLY;
    chf.rgbColors = (cf.dwEffects & CFE_AUTOCOLOR) ? RGB(0, 0, 0) : cf.crTextColor;
    if (!ChooseFontW(&chf)) return;

    memset(&out, 0, sizeof(out));
    out.cbSize = sizeof(out);
    out.dwMask = CFM_FACE | CFM_SIZE | CFM_BOLD | CFM_ITALIC | CFM_UNDERLINE |
                 CFM_STRIKEOUT | CFM_COLOR | CFM_CHARSET;
    lstrcpynW(out.szFaceName, lf.lfFaceName, LF_FACESIZE);
    out.bCharSet = lf.lfCharSet;
    out.bPitchAndFamily = lf.lfPitchAndFamily;
    out.yHeight = MulDiv(-lf.lfHeight, 1440, dpi);
    if (out.yHeight <= 0) out.yHeight = 220;
    out.dwEffects = 0;
    if (lf.lfWeight >= FW_BOLD) out.dwEffects |= CFE_BOLD;
    if (lf.lfItalic) out.dwEffects |= CFE_ITALIC;
    if (lf.lfUnderline) out.dwEffects |= CFE_UNDERLINE;
    if (lf.lfStrikeOut) out.dwEffects |= CFE_STRIKEOUT;
    out.crTextColor = chf.rgbColors;
    SendMessageW(g_hEdit, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&out);
    g_dirty = TRUE;
    toolbar_sync();
}

