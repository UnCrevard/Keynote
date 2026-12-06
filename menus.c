#include "mininote.h"

void mru_update_menu(void)
{
    int i;
    const WCHAR *base;

    if (!g_hFileMenu) return;
    while (GetMenuItemCount(g_hFileMenu) > 8)
        DeleteMenu(g_hFileMenu, 8, MF_BYPOSITION);
    if (g_nMru > 0) {
        menu_sep(g_hFileMenu);
        for (i = 0; i < g_nMru; i++) {
            base = wcsrchr(g_mru[i], L'\\');
            if (!base) base = wcsrchr(g_mru[i], L'/');
            base = base ? base + 1 : g_mru[i];
            menu_item(g_hFileMenu, IDM_MRU_FIRST + i, base);
        }
    }
    menu_sep(g_hFileMenu);
    menu_item(g_hFileMenu, IDM_EXIT, L"&Quitter");
}

/* ------------------------------------------------------------------ */

/* Menus, accelerateurs                                                */
void menu_item(HMENU m, UINT id, const WCHAR *txt)
{
    AppendMenuW(m, MF_STRING | MF_OWNERDRAW, id, (LPWSTR)txt);
}

void menu_sep(HMENU m)
{
    AppendMenuW(m, MF_OWNERDRAW, 0, NULL);
}

/* Enregistre un titre + son popup pour la barre de menus personnalisee */
void menu_popup(HMENU m, const WCHAR *txt)
{
    if (g_nMenuPop >= MENUBAR_MAX) return;
    g_menuPop[g_nMenuPop] = m;
    lstrcpynW(g_menuTxt[g_nMenuPop], txt, 64);
    g_nMenuPop++;
}

/* ------------------------------------------------------------------ */

/* Barre de menus personnalisee (hauteur maitrisee, theme sombre)      */
int menubar_title_width(int i)
{
    SIZE a = {0, 0};
    HDC dc = GetDC(g_hMenuBar);
    HFONT of;

    if (!dc) return 60;
    of = (HFONT)SelectObject(dc, ui_menu_font());
    GetTextExtentPoint32W(dc, g_menuTxt[i], lstrlenW(g_menuTxt[i]), &a);
    SelectObject(dc, of);
    ReleaseDC(g_hMenuBar, dc);
    return a.cx + 18;
}

int menubar_hit(int x)
{
    int i, cx = 4;

    if (x < 0) return -1;
    for (i = 0; i < g_nMenuPop; i++) {
        cx += menubar_title_width(i);
        if (x < cx) return i;
    }
    return -1;
}

int menubar_title_left(int i)
{
    int x = 4, j;

    for (j = 0; j < i; j++) x += menubar_title_width(j);
    return x;
}

LRESULT CALLBACK menubar_proc(HWND h, UINT msg, WPARAM w, LPARAM l)
{
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        RECT rc, rt;
        HFONT of;
        int i, x = 4;

        GetClientRect(h, &rc);
        FillRect(dc, &rc, g_hbrMenu);
        SetBkMode(dc, TRANSPARENT);
        of = (HFONT)SelectObject(dc, ui_menu_font());
        for (i = 0; i < g_nMenuPop; i++) {
            int wd = menubar_title_width(i);
            rt.left = x; rt.top = 0;
            rt.right = x + wd; rt.bottom = rc.bottom;
            if (i == g_menuHot || i == g_menuOpen) {
                HBRUSH br = CreateSolidBrush(g_dark ? RGB(63, 63, 63)
                                                    : RGB(205, 232, 255));
                FillRect(dc, &rt, br);
                DeleteObject(br);
            }
            SetTextColor(dc, g_dark ? RGB(240, 240, 240)
                                    : GetSysColor(COLOR_MENUTEXT));
            DrawTextW(dc, g_menuTxt[i], -1, &rt,
                DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            x += wd;
        }
        SelectObject(dc, of);
        EndPaint(h, &ps);
        return 0;
    }

    case WM_MOUSEMOVE: {
        int i = menubar_hit((short)LOWORD(l));

        if (i != g_menuHot) {
            g_menuHot = i;
            InvalidateRect(h, NULL, FALSE);
        }
        if (!g_menuTrack) {
            TRACKMOUSEEVENT tme;
            memset(&tme, 0, sizeof(tme));
            tme.cbSize = sizeof(tme);
            tme.dwFlags = TME_LEAVE;
            tme.hwndTrack = h;
            g_menuTrack = TrackMouseEvent(&tme);
        }
        return 0;
    }

    case WM_MOUSELEAVE:
        g_menuTrack = FALSE;
        if (g_menuHot != -1) {
            g_menuHot = -1;
            InvalidateRect(h, NULL, FALSE);
        }
        return 0;

    case WM_TIMER:
        if (w == MENUTIMER && g_menuOpen >= 0) {
            POINT pt;
            int i;

            GetCursorPos(&pt);
            ScreenToClient(h, &pt);
            if (pt.y < 0 || pt.y >= MENU_H) return 0;
            i = menubar_hit(pt.x);
            if (i >= 0 && i != g_menuOpen) {
                g_menuNext = i;
                g_menuHot = i;
                InvalidateRect(h, NULL, FALSE);
                EndMenu();
            }
        }
        return 0;

    case WM_LBUTTONDOWN: {
        int i = menubar_hit((short)LOWORD(l));
        POINT pt;
        int cmd;

        if (i < 0) return 0;
        SetForegroundWindow(g_hMain);
        SetTimer(h, MENUTIMER, 50, NULL);
        g_menuHook = SetWindowsHookExW(WH_MSGFILTER, mru_menu_hook, NULL,
            GetCurrentThreadId());
        for (;;) {
            g_menuOpen = i;
            g_menuNext = -1;
            InvalidateRect(h, NULL, FALSE);
            menu_update_states(g_menuPop[i]);
            pt.x = menubar_title_left(i);
            pt.y = MENU_H;
            ClientToScreen(h, &pt);
            cmd = TrackPopupMenu(g_menuPop[i],
                TPM_LEFTBUTTON | TPM_RIGHTBUTTON | TPM_RETURNCMD | TPM_NONOTIFY,
                pt.x, pt.y, 0, g_hMain, NULL);
            g_menuOpen = -1;
            InvalidateRect(h, NULL, FALSE);
            if (cmd) {
                PostMessageW(g_hMain, WM_COMMAND, MAKEWPARAM(cmd, 0), 0);
                break;
            }
            if (g_menuNext < 0) break;
            i = g_menuNext;
        }
        if (g_menuHook) { UnhookWindowsHookEx(g_menuHook); g_menuHook = NULL; }
        KillTimer(h, MENUTIMER);
        return 0;
    }

    case WM_ERASEBKGND:
        return 1;
    }
    return DefWindowProcW(h, msg, w, l);
}

HFONT ui_menu_font(void)
{
    return g_hUiFont ? g_hUiFont : (HFONT)GetStockObject(DEFAULT_GUI_FONT);
}

/* Etats (coches/gris) des items : applique juste avant l'ouverture du
 * popup, car TPM_NONOTIFY empeche la reception de WM_INITMENUPOPUP */
void menu_update_states(HMENU m)
{
    BOOL bookOk = cur_book() != NULL;
    BOOL selOk = g_curNote != NULL;
    int i;

    for (i = 0; i < g_nMru; i++)
        EnableMenuItem(m, IDM_MRU_FIRST + i,
            GetFileAttributesW(g_mru[i]) != INVALID_FILE_ATTRIBUTES
                ? MF_ENABLED : MF_GRAYED);
    EnableMenuItem(m, IDM_TAB_REN, bookOk ? MF_ENABLED : MF_GRAYED);
    EnableMenuItem(m, IDM_TAB_DEL, (bookOk && g_nBooks > 1) ? MF_ENABLED : MF_GRAYED);
    EnableMenuItem(m, IDM_NOTE_NEW, bookOk ? MF_ENABLED : MF_GRAYED);
    EnableMenuItem(m, IDM_NOTE_SUB, selOk ? MF_ENABLED : MF_GRAYED);
    EnableMenuItem(m, IDM_NOTE_REN, selOk ? MF_ENABLED : MF_GRAYED);
    EnableMenuItem(m, IDM_NOTE_DEL, selOk ? MF_ENABLED : MF_GRAYED);
    EnableMenuItem(m, IDM_NOTE_UP, selOk ? MF_ENABLED : MF_GRAYED);
    EnableMenuItem(m, IDM_NOTE_DOWN, selOk ? MF_ENABLED : MF_GRAYED);
    EnableMenuItem(m, IDM_NOTE_LEFT, selOk ? MF_ENABLED : MF_GRAYED);
    EnableMenuItem(m, IDM_NOTE_RIGHT, selOk ? MF_ENABLED : MF_GRAYED);
    EnableMenuItem(m, IDM_FMT_BOLD, selOk ? MF_ENABLED : MF_GRAYED);
    EnableMenuItem(m, IDM_FMT_ITAL, selOk ? MF_ENABLED : MF_GRAYED);
    EnableMenuItem(m, IDM_FMT_UND, selOk ? MF_ENABLED : MF_GRAYED);
    EnableMenuItem(m, IDM_FMT_COLOR, selOk ? MF_ENABLED : MF_GRAYED);
    EnableMenuItem(m, IDM_FMT_FONT, selOk ? MF_ENABLED : MF_GRAYED);
    EnableMenuItem(m, IDM_FMT_RESET, selOk ? MF_ENABLED : MF_GRAYED);
    CheckMenuItem(m, IDM_VIEW_WRAP, g_wordWrap ? MF_CHECKED : MF_UNCHECKED);
    EnableMenuItem(m, IDM_READONLY, g_curNote ? MF_ENABLED : MF_GRAYED);
    CheckMenuItem(m, IDM_READONLY,
        (g_curNote && g_curNote->ro) ? MF_CHECKED : MF_UNCHECKED);
    if (g_hEdit) {
        CHARRANGE cr;
        BOOL hasSel;
        SendMessageW(g_hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
        hasSel = cr.cpMax > cr.cpMin;
        EnableMenuItem(m, IDM_EDIT_UNDO,
            SendMessageW(g_hEdit, EM_CANUNDO, 0, 0) ? MF_ENABLED : MF_GRAYED);
        EnableMenuItem(m, IDM_EDIT_CUT,  hasSel ? MF_ENABLED : MF_GRAYED);
        EnableMenuItem(m, IDM_EDIT_COPY, hasSel ? MF_ENABLED : MF_GRAYED);
        EnableMenuItem(m, IDM_EDIT_DEL,  hasSel ? MF_ENABLED : MF_GRAYED);
        EnableMenuItem(m, IDM_EDIT_PASTE,
            SendMessageW(g_hEdit, EM_CANPASTE, 0, 0) ? MF_ENABLED : MF_GRAYED);
        EnableMenuItem(m, IDM_EDIT_ALL, g_curNote ? MF_ENABLED : MF_GRAYED);
        EnableMenuItem(m, IDM_EDIT_DUP, g_curNote ? MF_ENABLED : MF_GRAYED);
        EnableMenuItem(m, IDM_EDIT_FIND, g_curNote ? MF_ENABLED : MF_GRAYED);
        EnableMenuItem(m, IDM_EDIT_SORT, hasSel ? MF_ENABLED : MF_GRAYED);
    }
}

void build_menus(void)
{
    HMENU m;

    m = CreatePopupMenu();
    menu_item(m, IDM_NEWDOC,  L"&Nouveau");
    menu_item(m, IDM_OPEN,    L"&Ouvrir...\tCtrl+O");
    menu_item(m, IDM_FILE_CLOSE, L"&Fermer");
    menu_item(m, IDM_IMPORT,  L"&Importer KeyNote (.knt)...");
    menu_item(m, IDM_SAVE,    L"&Enregistrer\tCtrl+S");
    menu_item(m, IDM_SAVEAS,  L"Enregistrer &sous...");
    menu_sep(m);
    menu_item(m, IDM_READONLY, L"Lecture seule");
    menu_popup(m, L"&Fichier");
    g_hFileMenu = m;
    mru_update_menu();

    m = CreatePopupMenu();
    menu_item(m, IDM_EDIT_UNDO,  L"&Annuler\tCtrl+Z");
    menu_sep(m);
    menu_item(m, IDM_EDIT_CUT,   L"Cu&t\tCtrl+X");
    menu_item(m, IDM_EDIT_COPY,  L"&Copier\tCtrl+C");
    menu_item(m, IDM_EDIT_PASTE, L"Col&ler\tCtrl+V");
    menu_item(m, IDM_EDIT_DEL,   L"&Supprimer");
    menu_sep(m);
    menu_item(m, IDM_EDIT_FIND,  L"&Rechercher / Remplacer...\tCtrl+F");
    menu_item(m, IDM_EDIT_ALL,   L"Tout &selectionner\tCtrl+A");
    menu_item(m, IDM_EDIT_DUP,   L"&Dupliquer la ligne\tCtrl+D");
    menu_item(m, IDM_EDIT_SORT,  L"&Trier les lignes...");
    menu_popup(m, L"&Edition");

    m = CreatePopupMenu();
    menu_item(m, IDM_TAB_NEXT, L"Onglet suivant\tCtrl+Tab");
    menu_item(m, IDM_TAB_PREV, L"Onglet precedent\tCtrl+Maj+Tab");
    menu_sep(m);
    menu_item(m, IDM_TAB_NEW, L"Nouvel onglet\tCtrl+T");
    menu_item(m, IDM_TAB_REN, L"&Renommer l'onglet...");
    menu_item(m, IDM_TAB_DEL, L"&Supprimer l'onglet");
    menu_popup(m, L"&Onglets");

    m = CreatePopupMenu();
    menu_item(m, IDM_NOTE_NEW, L"Nouvelle &note\tCtrl+N");
    menu_item(m, IDM_NOTE_SUB, L"Nouvelle &sous-note\tCtrl+Maj+N");
    menu_item(m, IDM_NOTE_REN, L"&Renommer\tEspace");
    menu_item(m, IDM_NOTE_DEL, L"&Supprimer\tSuppr");
    menu_sep(m);
    menu_item(m, IDM_NOTE_UP,    L"&Monter\tAlt+Haut");
    menu_item(m, IDM_NOTE_DOWN,  L"&Descendre\tAlt+Bas");
    menu_item(m, IDM_NOTE_LEFT,  L"&Diminuer le niveau\tAlt+Gauche");
    menu_item(m, IDM_NOTE_RIGHT, L"Au&menter le niveau\tAlt+Droite");
    menu_popup(m, L"&Notes");

    m = CreatePopupMenu();
    menu_item(m, IDM_FMT_BOLD,  L"&Gras\tCtrl+B");
    menu_item(m, IDM_FMT_ITAL,  L"&Italique\tCtrl+I");
    menu_item(m, IDM_FMT_UND,   L"&Souligne\tCtrl+U");
    menu_sep(m);
    menu_item(m, IDM_FMT_COLOR, L"&Couleur...");
    menu_item(m, IDM_FMT_FONT,  L"&Police...");
    menu_item(m, IDM_FMT_RESET, L"Reinitialiser le style\tCtrl+R");
    menu_popup(m, L"Fo&rmat");

    m = CreatePopupMenu();
    menu_item(m, IDM_VIEW_WRAP, L"Retour a la ligne automatique\tCtrl+W");
    menu_popup(m, L"Afficha&ge");

    m = CreatePopupMenu();
    menu_item(m, IDM_PREF_DIALOG, L"&Parametres...");
    menu_popup(m, L"Param&etres");

    m = CreatePopupMenu();
    menu_item(m, IDM_ABOUT, L"&A propos de MiniNote...");
    menu_popup(m, L"&?");
}

void build_accel(void)
{
    static ACCEL acc[] = {
        { FVIRTKEY | FCONTROL,        'N',       IDM_NOTE_NEW },
        { FVIRTKEY | FCONTROL | FSHIFT, 'N',     IDM_NOTE_SUB },
        { FVIRTKEY | FCONTROL,        'T',       IDM_TAB_NEW },
        { FVIRTKEY | FCONTROL,        'S',       IDM_SAVE },
        { FVIRTKEY | FCONTROL,        'O',       IDM_OPEN },
        { FVIRTKEY | FCONTROL,        'B',       IDM_FMT_BOLD },
        { FVIRTKEY | FCONTROL,        'I',       IDM_FMT_ITAL },
        { FVIRTKEY | FCONTROL,        'U',       IDM_FMT_UND },
        { FVIRTKEY | FCONTROL,        'W',       IDM_VIEW_WRAP },
        { FVIRTKEY | FCONTROL,        VK_TAB,    IDM_TAB_NEXT },
        { FVIRTKEY | FCONTROL | FSHIFT, VK_TAB,  IDM_TAB_PREV },
        { FVIRTKEY | FCONTROL,        'Z',       IDM_EDIT_UNDO },
        { FVIRTKEY | FCONTROL,        'X',       IDM_EDIT_CUT },
        { FVIRTKEY | FCONTROL,        'C',       IDM_EDIT_COPY },
        { FVIRTKEY | FCONTROL,        'V',       IDM_EDIT_PASTE },
        { FVIRTKEY | FCONTROL,        'A',       IDM_EDIT_ALL },
        { FVIRTKEY | FCONTROL,        'D',       IDM_EDIT_DUP },
        { FVIRTKEY | FCONTROL,        'F',       IDM_EDIT_FIND },
        { FVIRTKEY | FCONTROL,        'R',       IDM_FMT_RESET },
        { FVIRTKEY | FALT,            VK_UP,     IDM_NOTE_UP },
        { FVIRTKEY | FALT,            VK_DOWN,   IDM_NOTE_DOWN },
        { FVIRTKEY | FALT,            VK_LEFT,   IDM_NOTE_LEFT },
        { FVIRTKEY | FALT,            VK_RIGHT,  IDM_NOTE_RIGHT },
    };
    g_hAccel = CreateAcceleratorTableW(acc, sizeof(acc) / sizeof(acc[0]));
}

