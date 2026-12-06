/*
 * MiniNote - prise de notes hierarchique pour Windows, en C / Win32.
 * Inspire de KeyNote : onglets, chaque onglet contient un arbre de notes,
 * chaque note est du RTF (couleurs, gras, italique, souligne, polices...).
 *
 * Format de fichier : .notes (binaire, cf. doc_save_to / doc_load_from).
 *
 * Compilation MinGW :
 *   x86_64-w64-mingw32-windres resources.rc -O coff -o resources.o
 *   x86_64-w64-mingw32-gcc -O2 -Wall -DUNICODE -D_UNICODE -municode -mwindows \
 *       -o mininote.exe mininote.c resources.o -lcomctl32 -lcomdlg32 -lgdi32 -lshell32 -ldwmapi
 * Compilation MSVC :
 *   cl /O2 /W3 /DUNICODE /D_UNICODE mininote.c /link /SUBSYSTEM:WINDOWS ^
 *       user32.lib gdi32.lib comctl32.lib comdlg32.lib shell32.lib dwmapi.lib
 */

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WINVER       0x0601
#define _WIN32_WINNT 0x0601

#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shlobj.h>
#include <richedit.h>
#include <dwmapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define APP_NAME    L"MiniNote"
#define MAIN_CLASS  L"MiniNoteMainWnd"
#define SPLIT_CLASS L"MiniNoteSplitter"
#define PROMPT_CLASS L"MiniNotePrompt"
#define MENUCLASS    L"MiniNoteMenubar"
#define MENUBAR_MAX  12
#define MENUTIMER    1
#define KNT_MAGIC   "KNT1"
#define KNT_MAGIC2  "KNT2"
#define KNT_MAGIC3  "KNT3"
#define SET_MAGIC   "SET1"
#define MRU_MAX     20
#define IDM_MRU_FIRST 300

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#define NO_PARENT   0xFFFFFFFFu

typedef HRESULT (WINAPI *FN_SETWINDOWTHEME)(HWND, LPCWSTR, LPCWSTR);
#define MENU_H      22
#define TAB_H       24
#define TOOL_H      22
#define SPLIT_W     5
#define PAL_X0      604
#define PAL_W       20
#define ID_EDIT     100
#define PREFS_CLASS L"MiniNotePrefs"
#define IDP_UIFONT  500
#define IDP_NBK     501
#define IDP_NTXT    502
#define IDP_NFONT   503
#define IDP_NRESET  504
#define IDP_TBK     505
#define IDP_TTXT    506
#define IDP_TFONT   507
#define IDP_TRESET  508
#define IDP_PATH    509
#define IDP_BBROWSE 510
#define IDP_BDEF    511
#define IDP_AINDENT 512
#define IDP_ALBL    513
#define IDP_DARK    514
#define IDP_DARKLBL 515
#define IDP_GAP     516
#define IDP_TABFONT 517
#define IDP_TABRESET 518
#define FIND_CLASS  L"MiniNoteFind"
#define IDF_FIND    520
#define IDF_REPL    521
#define IDF_CASE    522
#define IDF_CASEL   523
#define IDF_NEXT    524
#define IDF_PREV    525
#define IDF_REPL1   526
#define IDF_REPLALL 527
#define FILE_FILTER L"Carnet de notes (*.notes)\0*.notes\0Anciens fichiers (*.knt)\0*.knt\0Tous les fichiers (*.*)\0*.*\0"
#define NOTES_FILTER L"Fichiers MiniNote (*.notes)\0*.notes\0Tous les fichiers (*.*)\0*.*\0"

enum {
    IDM_NEWDOC = 200, IDM_OPEN, IDM_IMPORT, IDM_SAVE, IDM_SAVEAS,
    IDM_FILE_CLOSE, IDM_READONLY, IDM_EXIT,
    IDM_EDIT_UNDO, IDM_EDIT_CUT, IDM_EDIT_COPY, IDM_EDIT_PASTE,
    IDM_EDIT_DEL, IDM_EDIT_ALL, IDM_EDIT_SORT, IDM_EDIT_DUP, IDM_EDIT_FIND,
    IDM_TAB_NEW, IDM_TAB_REN, IDM_TAB_DEL, IDM_TAB_NEXT, IDM_TAB_PREV,
    IDM_TAB_EXPORT, IDM_TAB_IMPORT,
    IDM_NOTE_NEW, IDM_NOTE_SUB, IDM_NOTE_REN, IDM_NOTE_DEL,
    IDM_NOTE_UP, IDM_NOTE_DOWN, IDM_NOTE_LEFT, IDM_NOTE_RIGHT,
    IDM_NOTE_INK, IDM_NOTE_FONT, IDM_NOTE_BKG, IDM_NOTE_BGRESET,
    IDM_FMT_BOLD, IDM_FMT_ITAL, IDM_FMT_UND, IDM_FMT_COLOR, IDM_FMT_FONT,
    IDM_FMT_RESET,
    IDM_VIEW_WRAP,
    IDM_ABOUT,
    IDM_PREF_DIALOG
};

enum {
    IDT_FONT = 110, IDT_SIZE, IDT_BOLD, IDT_ITAL, IDT_UND, IDT_STRIKE,
    IDT_ALIGN_L, IDT_ALIGN_C, IDT_ALIGN_R, IDT_INK, IDT_BKG,
    IDT_PAL0, IDT_PAL1, IDT_PAL2, IDT_PAL3, IDT_PAL4,
    IDT_PAL5, IDT_PAL6, IDT_PAL7, IDT_PAL8, IDT_PAL9, IDT_PALADD
};

/* ------------------------------------------------------------------ */
/* Structures                                                          */

typedef struct NOTE {
    struct NOTE *parent, *firstChild, *lastChild, *prev, *next;
    WCHAR  *title;
    BYTE   *rtf;            /* contenu RTF brut de la note            */
    UINT    rtfLen;
    BOOL    expanded;       /* etat d'expansion dans l'arbre          */
    BOOL    ro;             /* note en lecture seule (notes importees) */
    BOOL    hasBg;          /* couleur de fond propre a la note        */
    COLORREF bg;
    HTREEITEM hItem;
    LONG    selStart, selEnd; /* position du curseur dans l'editeur   */
} NOTE;

typedef struct BOOK {
    WCHAR *name;
    NOTE   root;            /* sentinelle : root.firstChild = racines */
    NOTE  *sel;
    COLORREF treeBk, treeText;  /* couleurs d'arbre propres a l'onglet  */
} BOOK;

typedef struct { BYTE *data; UINT len, cap; } RTFBUF;
typedef struct { const BYTE *p; size_t len, pos; } INBUF;
typedef struct { BYTE *p; size_t len, cap; } OUTBUF;

/* ------------------------------------------------------------------ */
/* Globals                                                             */

static HINSTANCE g_hInst;
static HWND   g_hMain, g_hTab, g_hTree, g_hEdit, g_hSplit, g_hPrompt, g_hPrefs, g_hFind;
static HWND   g_hMenuBar;
static HMENU  g_menuPop[MENUBAR_MAX];
static WCHAR  g_menuTxt[MENUBAR_MAX][64];
static int    g_nMenuPop, g_menuHot = -1, g_menuOpen = -1, g_menuTrack;
static int    g_menuNext = -1;
static HACCEL g_hAccel;
static HHOOK  g_menuHook;
static BOOK **g_books;
static int    g_nBooks, g_curBook = -1;
static NOTE  *g_curNote;
static WCHAR  g_file[MAX_PATH];
static BOOL   g_dirty, g_loading, g_treeLock, g_drag, g_promptOk, g_dragTree;
static NOTE  *g_dragNote, *g_dropNote;
static int    g_dropMode;
static int    g_treeWidth = 230;
static BOOL   g_wordWrap = TRUE;
static BOOL   g_autoIndent = TRUE;
static int    g_gap = 0;         /* espacement menu/toolbar/onglets/notes */
static int    g_loadAppend = 0;  /* doc_load_from : ajouter au document */
static WCHAR  g_tabFace[LF_FACESIZE];
static UINT   g_tabHeight;       /* en twips, 0 = police UI */
static DWORD  g_tabEffects;
static HFONT  g_hTabFont;
static HWND   g_hPalBtn[10];
static HWND   g_hPalAdd;
static COLORREF g_palette[10] = {
    RGB(0, 0, 0),       RGB(255, 255, 255), RGB(224, 32, 32), RGB(32, 160, 32),
    RGB(32, 64, 224),   RGB(240, 200, 0),   RGB(0, 160, 160), RGB(176, 32, 176),
    RGB(0, 0, 0),       RGB(0, 0, 0)
};
static int    g_nPalette = 8;
static COLORREF g_lastInk = RGB(0, 0, 0);
static UINT   g_noteCounter;
static COLORREF g_custColors[16];
static WCHAR  g_promptText[256];
static WCHAR  g_iniPath[MAX_PATH];
static WCHAR  g_backupDir[MAX_PATH];
static WCHAR  g_uiFace[LF_FACESIZE];
static UINT   g_uiPts;
static WCHAR  g_mru[MRU_MAX][MAX_PATH];
static int    g_nMru;
static HMENU  g_hFileMenu;
static BOOL   g_dark;
static int    g_darkMode = -1;   /* -1 = suit le systeme, 0 = clair, 1 = sombre */
static HBRUSH g_hbrMain;
static UINT   g_autoNotes = 1, g_autoTree = 1;
static COLORREF g_editBk = RGB(255, 255, 255);
static HWND   g_hFontCombo, g_hSizeCombo;
static HWND   g_hBoldBtn, g_hItalBtn, g_hUndBtn, g_hStrikeBtn;
static HWND   g_hAlignL, g_hAlignC, g_hAlignR, g_hInkBtn, g_hBkgBtn;
static HFONT  g_hFontB, g_hFontI, g_hFontU, g_hFontS;
static BOOL   g_tbBold, g_tbItal, g_tbUnd, g_tbStrike;
static WORD   g_tbAlign;
static HFONT  g_hUiFont, g_hUiFontBold;
static HBRUSH g_hbrTabSel, g_hbrAccent, g_hbrCtl, g_hbrMenu;
static COLORREF g_accent;
static WNDPROC g_tabOldProc;
static BOOL   g_tbSync;
static COLORREF g_defBk = RGB(255, 255, 255);
static COLORREF g_defText = RGB(0, 0, 0);
static WCHAR  g_defFace[LF_FACESIZE];
static UINT   g_defHeight;          /* en twips, 0 = valeur par defaut */
static DWORD  g_defEffects;
static COLORREF g_treeBk, g_treeText;
static WCHAR  g_treeFace[LF_FACESIZE];
static UINT   g_treeHeight;         /* en twips, 0 = valeur par defaut */
static DWORD  g_treeEffects;
static HFONT  g_hTreeFont;

/* ------------------------------------------------------------------ */
/* Prototypes                                                          */

static void   layout(void);
static void   gap_apply(void);
static BOOK  *cur_book(void);
static void   note_capture(void);
static void   note_show(NOTE *n);
static void   tree_save_state(void);
static void   tree_rebuild(void);
static BOOL   confirm_discard(void);
static BOOL   cmd_save(void);
static BOOL   cmd_save_as(void);
static void   tab_add(void);
static void   tab_rename(void);
static void   tab_delete(void);
static void   tab_export(void);
static void   tab_import(void);
static void   tab_font_apply(void);
static void   tab_prefs_font(void);
static void   tab_prefs_reset(void);
static void   edit_context_menu(void);
static void   palette_apply(void);
static void   palette_context_menu(int idx);
static void   palette_add_color(void);
static void   fmt_apply_ink(COLORREF c);
static void   fmt_apply_back(COLORREF c);
static void   clipboard_copy_text(const WCHAR *s);
static BOOL   edit_range_text(const CHARRANGE *cr, WCHAR *buf, int max);
static void   prefs_save(void);
static void   note_add(BOOL asChild);
static void   note_rename(void);
static void   note_delete(void);
static void   tree_context_menu(void);
static void   fmt_get(CHARFORMAT2W *cf);
static void   toolbar_sync(void);
static void   fmt_toggle(DWORD mask, DWORD effect);
static void   fmt_color(void);
static void   fmt_reset(void);
static void   fmt_color_all(void);
static void   fmt_font_all(void);
static void   note_bg_pick(void);
static void   fmt_font(void);
static void   prefs_apply(void);
static void   prefs_init_path(void);
static void   settings_open(void);
static BOOL   prefs_pick_color(COLORREF *val);
static FN_SETWINDOWTHEME theme_set_window_theme(void);
static void   find_open(void);
static void   prefs_bgcolor(void);
static void   prefs_textcolor(void);
static void   prefs_font(void);
static void   prefs_reset(void);
static void   prefs_load(void);
static void   prefs_save(void);
static int    tool_y(void);
static void   prefs_uifont(void);
static void   tree_prefs_apply(void);
static void   tree_prefs_font(void);
static void   tree_prefs_reset(void);
static void   mru_add(const WCHAR *path);
static void   menu_item(HMENU m, UINT id, const WCHAR *txt);
static void   menu_sep(HMENU m);
static void   menu_popup(HMENU m, const WCHAR *txt);
static void   fmt_sort_lines(void);
static void   theme_apply(void);
static HFONT  ui_menu_font(void);
static void   menu_update_states(HMENU m);
static void   build_menus(void);
static void   build_accel(void);

/* ------------------------------------------------------------------ */
/* Petites utilites                                                    */

static void *xmalloc(size_t n)
{
    void *p = malloc(n ? n : 1);
    if (!p) { MessageBoxW(NULL, L"Memoire insuffisante", APP_NAME, MB_ICONERROR); exit(1); }
    return p;
}

static void *xrealloc(void *p, size_t n)
{
    void *q = realloc(p, n ? n : 1);
    if (!q) { MessageBoxW(NULL, L"Memoire insuffisante", APP_NAME, MB_ICONERROR); exit(1); }
    return q;
}

static WCHAR *xwcsdup(const WCHAR *s)
{
    size_t n = (wcslen(s) + 1) * sizeof(WCHAR);
    WCHAR *d = xmalloc(n);
    memcpy(d, s, n);
    return d;
}

static WCHAR *utf8_to_wide(const BYTE *s, UINT slen)
{
    int n = MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)slen, NULL, 0);
    WCHAR *w;
    if (n < 0) n = 0;
    w = xmalloc(((size_t)n + 1) * sizeof(WCHAR));
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, (const char *)s, (int)slen, w, n);
    w[n] = 0;
    return w;
}

static char *wide_to_utf8(const WCHAR *s, UINT *outLen)
{
    int n = WideCharToMultiByte(CP_UTF8, 0, s, -1, NULL, 0, NULL, NULL);
    char *b;
    if (n < 1) n = 1;
    b = xmalloc((size_t)n);
    WideCharToMultiByte(CP_UTF8, 0, s, -1, b, n, NULL, NULL);
    *outLen = (UINT)n; /* inclut le terminateur */
    return b;
}

static void update_title(void)
{
    WCHAR t[MAX_PATH + 64];
    const WCHAR *fn = g_file[0] ? g_file : L"Sans titre.notes";
    swprintf(t, MAX_PATH + 64, L"%s%s - %s", g_dirty ? L"*" : L"", APP_NAME, fn);
    SetWindowTextW(g_hMain, t);
}

static void set_edit_bg(COLORREF c)
{
    g_editBk = c;
    SendMessageW(g_hEdit, EM_SETBKGNDCOLOR, 0, c);
}

/* ------------------------------------------------------------------ */
/* Fichiers recents (MRU)                                              */

static void mru_save(void)
{
    int i;
    WCHAR k[16];

    for (i = 0; i < MRU_MAX; i++) {
        swprintf(k, 16, L"File%d", i + 1);
        WritePrivateProfileStringW(L"recent", k, i < g_nMru ? g_mru[i] : L"", g_iniPath);
    }
}

static void mru_load(void)
{
    int i;
    WCHAR k[16];

    g_nMru = 0;
    for (i = 0; i < MRU_MAX; i++) {
        swprintf(k, 16, L"File%d", i + 1);
        GetPrivateProfileStringW(L"recent", k, L"", g_mru[g_nMru], MAX_PATH, g_iniPath);
        if (g_mru[g_nMru][0]) g_nMru++;
    }
}

static void mru_update_menu(void)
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

static void mru_add(const WCHAR *path)
{
    int i, j;

    for (i = 0; i < g_nMru; i++)
        if (lstrcmpiW(g_mru[i], path) == 0) break;
    if (i >= g_nMru) {
        if (g_nMru < MRU_MAX) g_nMru++;
        else i = MRU_MAX - 1;
    }
    for (j = i; j > 0; j--)
        lstrcpynW(g_mru[j], g_mru[j - 1], MAX_PATH);
    lstrcpynW(g_mru[0], path, MAX_PATH);
    mru_save();
    mru_update_menu();
}

/* Retire un fichier de la liste MRU */
static void mru_remove(int idx)
{
    int j;

    if (idx < 0 || idx >= g_nMru) return;
    for (j = idx; j < g_nMru - 1; j++)
        lstrcpynW(g_mru[j], g_mru[j + 1], MAX_PATH);
    g_nMru--;
    mru_save();
    mru_update_menu();
}

/* Hook du menu : clic droit sur un element MRU = le retirer de la liste */
static LRESULT CALLBACK mru_menu_hook(int code, WPARAM wp, LPARAM lp)
{
    const MSG *msg = (const MSG *)lp;

    (void)wp;
    if (code == MSGF_MENU && msg && msg->message == WM_RBUTTONUP) {
        int idx = MenuItemFromPoint(NULL, g_hFileMenu, msg->pt);
        if (idx >= 0) {
            UINT id = GetMenuItemID(g_hFileMenu, idx);
            if (id >= (UINT)IDM_MRU_FIRST && id < (UINT)(IDM_MRU_FIRST + MRU_MAX)) {
                EndMenu();
                mru_remove((int)(id - IDM_MRU_FIRST));
                return 1;
            }
        }
    }
    return CallNextHookEx(g_menuHook, code, wp, lp);
}

/* ------------------------------------------------------------------ */
/* Notes : operations sur l'arbre en memoire                           */

static NOTE *note_new(const WCHAR *title)
{
    NOTE *n = xmalloc(sizeof(NOTE));
    memset(n, 0, sizeof(NOTE));
    n->title = xwcsdup(title);
    return n;
}

static void note_free(NOTE *n)
{
    NOTE *c = n->firstChild, *next;
    while (c) { next = c->next; note_free(c); c = next; }
    free(n->title);
    free(n->rtf);
    free(n);
}

static void note_link_child(NOTE *parent, NOTE *n)
{
    n->parent = parent;
    n->prev = parent->lastChild;
    if (parent->lastChild) parent->lastChild->next = n;
    else parent->firstChild = n;
    parent->lastChild = n;
}

static void note_link_before(NOTE *at, NOTE *n)
{
    n->parent = at->parent;
    n->next = at;
    n->prev = at->prev;
    if (at->prev) at->prev->next = n;
    else if (at->parent) at->parent->firstChild = n;
    at->prev = n;
}

static void note_link_after(NOTE *at, NOTE *n)
{
    n->parent = at->parent;
    n->prev = at;
    n->next = at->next;
    if (at->next) at->next->prev = n;
    else if (at->parent) at->parent->lastChild = n;
    at->next = n;
}

static void note_unlink(NOTE *n)
{
    NOTE *p = n->parent;
    if (n->prev) n->prev->next = n->next; else if (p) p->firstChild = n->next;
    if (n->next) n->next->prev = n->prev; else if (p) p->lastChild = n->prev;
    n->parent = n->prev = n->next = NULL;
}

static int note_count(const NOTE *n)
{
    int c = 0;
    for (n = n->firstChild; n; n = n->next) c += 1 + note_count(n);
    return c;
}

static BOOL note_in_subtree(const NOTE *n, const NOTE *cand)
{
    while (cand) { if (cand == n) return TRUE; cand = cand->parent; }
    return FALSE;
}

/* ------------------------------------------------------------------ */
/* Carnets (onglets)                                                   */

static BOOK *book_new(const WCHAR *name)
{
    BOOK *b = xmalloc(sizeof(BOOK));
    memset(b, 0, sizeof(BOOK));
    b->name = xwcsdup(name);
    b->treeBk = g_treeBk;
    b->treeText = g_treeText;
    return b;
}

static void book_free(BOOK *b)
{
    NOTE *c = b->root.firstChild, *next;
    while (c) { next = c->next; note_free(c); c = next; }
    free(b->name);
    free(b);
}

static BOOK *cur_book(void)
{
    return (g_curBook >= 0 && g_curBook < g_nBooks) ? g_books[g_curBook] : NULL;
}

/* Ajuste les couleurs d'arbre : globals + onglet courant */
static void tree_colors_set(COLORREF bk, COLORREF tx)
{
    BOOK *b = cur_book();

    g_treeBk = bk;
    g_treeText = tx;
    if (b) { b->treeBk = bk; b->treeText = tx; }
}

/* ------------------------------------------------------------------ */
/* Flux RTF (stream in / out du RichEdit)                              */

static DWORD CALLBACK stream_out_cb(DWORD_PTR cookie, LPBYTE p, LONG cb, LONG *pcb)
{
    RTFBUF *b = (RTFBUF *)cookie;
    if (cb > 0) {
        if (b->len + (UINT)cb > b->cap) {
            b->cap = (b->len + (UINT)cb) * 2 + 4096;
            b->data = xrealloc(b->data, b->cap);
        }
        memcpy(b->data + b->len, p, (size_t)cb);
        b->len += (UINT)cb;
    }
    *pcb = cb;
    return 0;
}

static DWORD CALLBACK stream_in_cb(DWORD_PTR cookie, LPBYTE p, LONG cb, LONG *pcb)
{
    INBUF *b = (INBUF *)cookie;
    LONG n = (cb < (LONG)(b->len - b->pos)) ? cb : (LONG)(b->len - b->pos);
    if (n > 0) { memcpy(p, b->p + b->pos, (size_t)n); b->pos += (size_t)n; }
    *pcb = n;
    return 0;
}

/* Sauvegarde le contenu de l'editeur dans la note courante. */
static void note_capture(void)
{
    RTFBUF b;
    EDITSTREAM es;
    if (!g_curNote || g_loading) return;
    memset(&b, 0, sizeof(b));
    memset(&es, 0, sizeof(es));
    es.dwCookie = (DWORD_PTR)&b;
    es.pfnCallback = stream_out_cb;
    SendMessageW(g_hEdit, EM_STREAMOUT, SF_RTF, (LPARAM)&es);
    free(g_curNote->rtf);
    g_curNote->rtf = b.data;
    g_curNote->rtfLen = b.data ? b.len : 0;
    {
        CHARRANGE cr;
        SendMessageW(g_hEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
        g_curNote->selStart = (LONG)cr.cpMin;
        g_curNote->selEnd = (LONG)cr.cpMax;
    }
}

/* Affiche une note dans l'editeur. */
static void note_show(NOTE *n)
{
    if (n && n == g_curNote) return;
    note_capture();
    g_curNote = n;
    g_loading = TRUE;
    if (n && n->rtf && n->rtfLen) {
        INBUF in;
        EDITSTREAM es;
        in.p = n->rtf; in.len = n->rtfLen; in.pos = 0;
        memset(&es, 0, sizeof(es));
        es.dwCookie = (DWORD_PTR)&in;
        es.pfnCallback = stream_in_cb;
        SendMessageW(g_hEdit, EM_STREAMIN, SF_RTF, (LPARAM)&es);
    } else {
        SetWindowTextW(g_hEdit, L"");
        prefs_apply();
    }
    SendMessageW(g_hEdit, EM_SETREADONLY, (WPARAM)(n && n->ro), 0);
    SendMessageW(g_hEdit, EM_SETBKGNDCOLOR, 0,
        (n && n->hasBg) ? n->bg : g_defBk);
    if (n) {
        CHARRANGE cr;
        cr.cpMin = n->selStart;
        cr.cpMax = n->selEnd;
        SendMessageW(g_hEdit, EM_EXSETSEL, 0, (LPARAM)&cr);
        SendMessageW(g_hEdit, EM_SCROLLCARET, 0, 0);
    }
    g_loading = FALSE;
}

/* ------------------------------------------------------------------ */
/* TreeView : (re)construction depuis le carnet courant                */

static void tree_insert(NOTE *n, HTREEITEM hParent)
{
    TVINSERTSTRUCTW tv;
    NOTE *c;
    memset(&tv, 0, sizeof(tv));
    tv.hParent = hParent;
    tv.hInsertAfter = TVI_LAST;
    tv.itemex.mask = TVIF_TEXT | TVIF_PARAM | TVIF_STATE;
    tv.itemex.pszText = n->title;
    tv.itemex.lParam = (LPARAM)n;
    tv.itemex.state = n->expanded ? TVIS_EXPANDED : 0;
    tv.itemex.stateMask = TVIS_EXPANDED;
    n->hItem = TreeView_InsertItem(g_hTree, &tv);
    for (c = n->firstChild; c; c = c->next) tree_insert(c, n->hItem);
}

static void tree_save_state_rec(NOTE *n)
{
    for (; n; n = n->next) {
        if (n->hItem)
            n->expanded = (TreeView_GetItemState(g_hTree, n->hItem, TVIS_EXPANDED) & TVIS_EXPANDED) != 0;
        tree_save_state_rec(n->firstChild);
    }
}

static void tree_save_state(void)
{
    BOOK *b = cur_book();
    HTREEITEM hSel;
    TVITEMW ti;
    if (!b) return;
    if (!b->sel && !b->root.firstChild && !g_loading && g_hEdit
            && GetWindowTextLengthW(g_hEdit) > 0) {
        WCHAR title[64];
        NOTE *n;
        swprintf(title, 64, L"Note %u", ++g_noteCounter);
        n = note_new(title);
        note_link_child(&b->root, n);
        b->sel = n;
        g_curNote = n;   /* note_capture() copiera le contenu de l'editeur */
        g_dirty = TRUE;
        update_title();
    }
    tree_save_state_rec(b->root.firstChild);
    hSel = TreeView_GetSelection(g_hTree);
    if (hSel) {
        memset(&ti, 0, sizeof(ti));
        ti.mask = TVIF_PARAM | TVIF_HANDLE;
        ti.hItem = hSel;
        if (TreeView_GetItem(g_hTree, &ti) && ti.lParam)
            b->sel = (NOTE *)ti.lParam;
    }
}

static void tree_rebuild(void)
{
    BOOK *b = cur_book();
    HTREEITEM hSel = NULL;

    if (b) {
        g_treeBk = b->treeBk;
        g_treeText = b->treeText;
        tree_prefs_apply();
    }
    note_capture();               /* fige le contenu de la note affichee */
    g_treeLock = TRUE;
    g_curNote = NULL;
    TreeView_DeleteAllItems(g_hTree);
    if (b) {
        NOTE *n;
        for (n = b->root.firstChild; n; n = n->next) tree_insert(n, TVI_ROOT);
        hSel = b->sel ? b->sel->hItem : (b->root.firstChild ? b->root.firstChild->hItem : NULL);
    }
    g_treeLock = FALSE;

    if (hSel)
        TreeView_SelectItem(g_hTree, hSel);   /* declenche TVN_SELCHANGED -> note_show */
    else
        note_show(NULL);                      /* aucune note : editeur vide */
}

static NOTE *tree_note_from_item(HTREEITEM hItem)
{
    TVITEMW ti;
    BOOK *b;
    if (!hItem) return NULL;
    b = cur_book();
    if (!b) return NULL;
    memset(&ti, 0, sizeof(ti));
    ti.mask = TVIF_PARAM | TVIF_HANDLE;
    ti.hItem = hItem;
    if (!TreeView_GetItem(g_hTree, &ti) || !ti.lParam) return NULL;
    return (NOTE *)ti.lParam;
}

/* ------------------------------------------------------------------ */
/* Buffers de serialisation                                            */

static void ob_put(OUTBUF *ob, const void *data, size_t n)
{
    if (n == 0) return;
    if (ob->len + n > ob->cap) {
        ob->cap = (ob->len + n) * 2 + 4096;
        ob->p = xrealloc(ob->p, ob->cap);
    }
    memcpy(ob->p + ob->len, data, n);
    ob->len += n;
}

static void ob_u32(OUTBUF *ob, UINT v)
{
    BYTE b[4];
    b[0] = (BYTE)(v & 0xFF);           b[1] = (BYTE)((v >> 8) & 0xFF);
    b[2] = (BYTE)((v >> 16) & 0xFF);   b[3] = (BYTE)((v >> 24) & 0xFF);
    ob_put(ob, b, 4);
}

static int in_u32(INBUF *in, UINT *v)
{
    if (in->len - in->pos < 4) return 0;
    *v = (UINT)in->p[in->pos] | ((UINT)in->p[in->pos + 1] << 8)
       | ((UINT)in->p[in->pos + 2] << 16) | ((UINT)in->p[in->pos + 3] << 24);
    in->pos += 4;
    return 1;
}

static int in_bytes(INBUF *in, const BYTE **p, UINT n)
{
    if ((size_t)n > in->len - in->pos) return 0;
    *p = in->p + in->pos;
    in->pos += n;
    return 1;
}

/* ------------------------------------------------------------------ */
/* Document : nouveau / sauvegarde / chargement                        */

static void tabs_rebuild(void)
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

static void doc_clear(void)
{
    int i;
    for (i = 0; i < g_nBooks; i++) book_free(g_books[i]);
    free(g_books);
    g_books = NULL;
    g_nBooks = 0;
    g_curBook = -1;
    g_curNote = NULL;
    g_dirty = FALSE;
}

static void doc_new(void)
{
    BOOK *b;
    NOTE *n;
    WCHAR t[64];

    doc_clear();
    b = book_new(L"Section 1");
    g_books = xmalloc(sizeof(BOOK *));
    g_books[0] = b;
    g_nBooks = 1;
    g_curBook = 0;

    swprintf(t, 64, L"Note %u", ++g_noteCounter);
    n = note_new(t);
    note_link_child(&b->root, n);
    b->sel = n;

    g_file[0] = 0;
    tabs_rebuild();
    tree_rebuild();
    update_title();
}

static void ser_note(OUTBUF *ob, NOTE *n, UINT parentIdx, UINT *ctr)
{
    UINT idx = (*ctr)++;
    UINT utfLen;
    char *utf;
    NOTE *c;

    ob_u32(ob, parentIdx);

    utf = wide_to_utf8(n->title, &utfLen);
    ob_u32(ob, utfLen);
    ob_put(ob, utf, utfLen);
    free(utf);

    ob_u32(ob, (UINT)((n->expanded ? 1u : 0u) | (n->ro ? 2u : 0u) |
        (n->hasBg ? 8u : 0u)));
    ob_u32(ob, n->rtfLen);
    ob_put(ob, n->rtf, n->rtfLen);
    ob_u32(ob, (UINT)n->bg);

    for (c = n->firstChild; c; c = c->next) ser_note(ob, c, idx, ctr);
}

/* Versionnage illimite : apres chaque sauvegarde, copie horodatee du fichier
 * dans le dossier configure, sinon a cote du fichier (<fichier>.versions/) */

static void version_backup(const WCHAR *path)
{
    const WCHAR *p;
    WCHAR folder[MAX_PATH + 300], vfile[MAX_PATH + 340];
    SYSTEMTIME st;
    int baseLen;

    p = wcsrchr(path, L'\\');
    if (!p) p = wcsrchr(path, L'/');
    if (!p) return;
    baseLen = (int)(p - path);
    if (g_backupDir[0])
        lstrcpynW(folder, g_backupDir, MAX_PATH + 300);
    else
        swprintf(folder, MAX_PATH + 300, L"%.*s\\%s.versions", baseLen, path, p + 1);
    CreateDirectoryW(folder, NULL);
    GetLocalTime(&st);
    swprintf(vfile, MAX_PATH + 340,
        L"%s\\%s-%04u%02u%02u-%02u%02u%02u.notes",
        folder, p + 1, st.wYear, st.wMonth, st.wDay,
        st.wHour, st.wMinute, st.wSecond);
    CopyFileW(path, vfile, FALSE);
}

static BOOL doc_save_to(const WCHAR *path)
{
    OUTBUF ob;
    FILE *f;
    int i;
    BOOL ok;

    note_capture();
    if (g_curBook >= 0) tree_save_state();

    memset(&ob, 0, sizeof(ob));
    ob_put(&ob, KNT_MAGIC3, 4);
    ob_u32(&ob, (UINT)g_nBooks);

    for (i = 0; i < g_nBooks; i++) {
        BOOK *b = g_books[i];
        UINT ctr = 0, cnt, utfLen;
        char *utf;
        NOTE *n;

        utf = wide_to_utf8(b->name, &utfLen);
        ob_u32(&ob, utfLen);
        ob_put(&ob, utf, utfLen);
        free(utf);

        cnt = (UINT)note_count(&b->root);
        ob_u32(&ob, cnt);
        for (n = b->root.firstChild; n; n = n->next) ser_note(&ob, n, NO_PARENT, &ctr);
        ob_u32(&ob, (UINT)b->treeBk);
        ob_u32(&ob, (UINT)b->treeText);
    }

    ob_put(&ob, SET_MAGIC, 4);
    ob_u32(&ob, (UINT)g_defBk);
    ob_u32(&ob, (UINT)g_defText);
    ob_u32(&ob, (UINT)g_treeBk);
    ob_u32(&ob, (UINT)g_treeText);

    f = _wfopen(path, L"wb");
    if (!f) {
        free(ob.p);
        MessageBoxW(g_hMain, L"Impossible d'ouvrir le fichier en ecriture.", APP_NAME, MB_ICONERROR);
        return FALSE;
    }
    ok = fwrite(ob.p, 1, ob.len, f) == ob.len;
    ok = (fclose(f) == 0) && ok;
    free(ob.p);
    if (!ok) {
        MessageBoxW(g_hMain, L"Erreur d'ecriture sur le disque.", APP_NAME, MB_ICONERROR);
        return FALSE;
    }
    wcsncpy(g_file, path, MAX_PATH - 1);
    g_file[MAX_PATH - 1] = 0;
    g_dirty = FALSE;
    update_title();
    mru_add(path);
    version_backup(path);
    return TRUE;
}

static BOOL doc_load_from(const WCHAR *path)
{
    FILE *f = _wfopen(path, L"rb");
    long sz;
    BYTE *data = NULL;
    INBUF in;
    UINT nBooks = 0, i;
    UINT docSet[4];
    BOOL hasSet = FALSE;
    BOOK **books = NULL;
    int nbooks = 0, ok = 1, fmt2 = 0, fmt3 = 0;

    if (!f) {
        MessageBoxW(g_hMain, L"Impossible d'ouvrir le fichier.", APP_NAME, MB_ICONERROR);
        return FALSE;
    }
    fseek(f, 0, SEEK_END);
    sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz < 8 || sz > 0x40000000L) { fclose(f); goto bad; }
    data = xmalloc((size_t)sz);
    if (fread(data, 1, (size_t)sz, f) != (size_t)sz) { fclose(f); goto bad; }
    fclose(f);

    in.p = data; in.len = (size_t)sz; in.pos = 0;
    if (in.len < 8 ||
        (memcmp(in.p, KNT_MAGIC, 4) != 0 && memcmp(in.p, KNT_MAGIC2, 4) != 0 &&
         memcmp(in.p, KNT_MAGIC3, 4) != 0))
        goto bad;
    fmt2 = (memcmp(in.p, KNT_MAGIC, 4) != 0);
    fmt3 = (memcmp(in.p, KNT_MAGIC3, 4) == 0);
    in.pos = 4;
    if (!in_u32(&in, &nBooks) || nBooks == 0 || nBooks > 4096) goto bad;

    books = xmalloc(sizeof(BOOK *) * nBooks);
    for (i = 0; i < nBooks && ok; i++) {
        UINT utfLen, noteCount, j;
        const BYTE *p;
        WCHAR *name;
        BOOK *b;

        if (!in_u32(&in, &utfLen) || !in_bytes(&in, &p, utfLen)) { ok = 0; break; }
        name = utf8_to_wide(p, utfLen);
        b = book_new(name);
        free(name);
        books[nbooks++] = b;

        if (!in_u32(&in, &noteCount) || noteCount > 0x1000000u) { ok = 0; break; }
        {
            NOTE **arr = xmalloc(sizeof(NOTE *) * (noteCount ? noteCount : 1));
            for (j = 0; j < noteCount && ok; j++) {
                UINT parentIdx = NO_PARENT, flags = 0, rtfLen = 0;
                const BYTE *rtf = NULL;
                WCHAR *title;
                NOTE *n;

                if (!in_u32(&in, &parentIdx)) ok = 0;
                else if (parentIdx != NO_PARENT && parentIdx >= j) ok = 0;
                else if (!in_u32(&in, &utfLen) || !in_bytes(&in, &p, utfLen)) ok = 0;

                if (!ok) break;

                title = utf8_to_wide(p, utfLen);
                n = note_new(title);
                free(title);
                arr[j] = n;

                if (!in_u32(&in, &flags)) ok = 0;
                else {
                    n->expanded = (flags & 1) ? TRUE : FALSE;
                    n->ro = (flags & 2) ? TRUE : FALSE;
                    if (!in_u32(&in, &rtfLen) || !in_bytes(&in, &rtf, rtfLen)) ok = 0;
                    else if (rtfLen) {
                        n->rtf = xmalloc(rtfLen);
                        memcpy(n->rtf, rtf, rtfLen);
                        n->rtfLen = rtfLen;
                    }
                }

                if (ok && fmt2) {
                    UINT bgc = 0;
                    if (!in_u32(&in, &bgc)) ok = 0;
                    else if (flags & 8) {
                        n->hasBg = TRUE;
                        n->bg = (COLORREF)bgc;
                    }
                }

                if (ok) {
                    if (parentIdx == NO_PARENT) note_link_child(&b->root, n);
                    else note_link_child(arr[parentIdx], n);
                } else {
                    note_free(n);
                }
            }
            free(arr);
        }
        if (!ok) {
            NOTE *c = b->root.firstChild, *next;
            while (c) { next = c->next; note_free(c); c = next; }
            b->root.firstChild = b->root.lastChild = NULL;
        }
        if (ok && fmt3) {
            UINT cbk = 0, ctx = 0;
            if (!in_u32(&in, &cbk) || !in_u32(&in, &ctx)) ok = 0;
            else { b->treeBk = (COLORREF)cbk; b->treeText = (COLORREF)ctx; }
        }
    }

    if (ok && in.len - in.pos >= 20 && memcmp(in.p + in.pos, SET_MAGIC, 4) == 0) {
        UINT c[4], j;
        BOOL full = TRUE;

        in.pos += 4;
        for (j = 0; j < 4; j++)
            if (!in_u32(&in, &c[j])) { full = FALSE; break; }
        if (full) {
            hasSet = TRUE;
            docSet[0] = c[0]; docSet[1] = c[1]; docSet[2] = c[2]; docSet[3] = c[3];
        }
    }

    free(data);
    if (!ok) {
        for (i = 0; i < (UINT)nbooks; i++) book_free(books[i]);
        free(books);
        MessageBoxW(g_hMain, L"Fichier invalide ou corrompu.", APP_NAME, MB_ICONERROR);
        return FALSE;
    }

    if (g_loadAppend) {
        int oldN = g_nBooks, k;
        if (oldN > 0) {
            g_books = xrealloc(g_books,
                sizeof(BOOK *) * (size_t)(oldN + (int)nbooks));
            for (k = 0; k < (int)nbooks; k++) g_books[oldN + k] = books[k];
            free(books);
            g_nBooks = oldN + (int)nbooks;
            g_curBook = oldN;
        } else {
            g_books = books;
            g_nBooks = (int)nbooks;
            g_curBook = 0;
        }
        g_dirty = TRUE;
        tabs_rebuild();
        TabCtrl_SetCurSel(g_hTab, g_curBook);
        tree_rebuild();
        update_title();
        return TRUE;
    }

    doc_clear();
    g_books = books;
    g_nBooks = (int)nbooks;
    g_curBook = 0;
    g_dirty = FALSE;
    wcsncpy(g_file, path, MAX_PATH - 1);
    g_file[MAX_PATH - 1] = 0;
    if (hasSet) {
        g_defBk = (COLORREF)docSet[0];
        g_defText = (COLORREF)docSet[1];
    }
    if (fmt3 && g_nBooks > 0) {
        g_treeBk = g_books[0]->treeBk;
        g_treeText = g_books[0]->treeText;
    } else if (hasSet) {
        g_treeBk = (COLORREF)docSet[2];
        g_treeText = (COLORREF)docSet[3];
        for (i = 0; i < (UINT)g_nBooks; i++) {
            g_books[i]->treeBk = g_treeBk;
            g_books[i]->treeText = g_treeText;
        }
    }

    tabs_rebuild();
    tree_rebuild();
    set_edit_bg(g_defBk);
    tree_prefs_apply();
    update_title();
    mru_add(path);
    return TRUE;

bad:
    free(data);
    MessageBoxW(g_hMain, L"Fichier invalide ou corrompu.", APP_NAME, MB_ICONERROR);
    return FALSE;
}

/* Exporte l'onglet courant dans un fichier .notes autonome */
static void tab_export(void)
{
    BOOK *b = cur_book();
    OPENFILENAMEW ofn;
    WCHAR buf[MAX_PATH];
    OUTBUF ob;
    FILE *f;
    UINT ctr = 0, cnt, utfLen;
    char *utf;
    NOTE *n;
    BOOL ok;

    if (!b) return;
    buf[0] = 0;
    _snwprintf(buf, MAX_PATH - 1, L"%s.notes", b->name);
    buf[MAX_PATH - 1] = 0;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hMain;
    ofn.lpstrFilter = NOTES_FILTER;
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = L"notes";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    if (!GetSaveFileNameW(&ofn)) return;

    memset(&ob, 0, sizeof(ob));
    ob_put(&ob, KNT_MAGIC3, 4);
    ob_u32(&ob, 1);
    utf = wide_to_utf8(b->name, &utfLen);
    ob_u32(&ob, utfLen);
    ob_put(&ob, utf, utfLen);
    free(utf);
    cnt = (UINT)note_count(&b->root);
    ob_u32(&ob, cnt);
    for (n = b->root.firstChild; n; n = n->next)
        ser_note(&ob, n, NO_PARENT, &ctr);
    ob_u32(&ob, (UINT)b->treeBk);
    ob_u32(&ob, (UINT)b->treeText);
    ob_put(&ob, SET_MAGIC, 4);
    ob_u32(&ob, (UINT)g_defBk);
    ob_u32(&ob, (UINT)g_defText);
    ob_u32(&ob, (UINT)g_treeBk);
    ob_u32(&ob, (UINT)g_treeText);

    f = _wfopen(buf, L"wb");
    if (!f) {
        free(ob.p);
        MessageBoxW(g_hMain, L"Impossible d'ouvrir le fichier en ecriture.",
            APP_NAME, MB_ICONERROR);
        return;
    }
    ok = fwrite(ob.p, 1, ob.len, f) == ob.len;
    ok = (fclose(f) == 0) && ok;
    free(ob.p);
    if (!ok)
        MessageBoxW(g_hMain, L"Erreur d'ecriture sur le disque.",
            APP_NAME, MB_ICONERROR);
}

/* Importe un fichier .notes comme nouveaux onglets du document courant */
static void tab_import(void)
{
    OPENFILENAMEW ofn;
    WCHAR buf[MAX_PATH];

    buf[0] = 0;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hMain;
    ofn.lpstrFilter = NOTES_FILTER;
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    if (!GetOpenFileNameW(&ofn)) return;
    note_capture();
    tree_save_state();
    g_loadAppend = 1;
    doc_load_from(buf);
    g_loadAppend = 0;
}

/* ------------------------------------------------------------------ */
/* Boite de saisie modale (renommer un onglet)                         */

/* Renvoie le texte saisi (buffer statique) ou NULL si annule. */
static LRESULT CALLBACK prompt_proc(HWND h, UINT msg, WPARAM w, LPARAM l)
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

static void ui_font_create(void)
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

static const WCHAR *prompt(HWND owner, const WCHAR *caption, const WCHAR *label, const WCHAR *def)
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
/* Boite de dialogue Parametres                                        */

static void prefs_btn_draw(DRAWITEMSTRUCT *d)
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

static void prefs_path_update(HWND h)
{
    SetWindowTextW(GetDlgItem(h, IDP_PATH),
        g_backupDir[0] ? g_backupDir : L"(a cote du fichier)");
}

static LRESULT CALLBACK prefs_proc(HWND h, UINT msg, WPARAM w, LPARAM l)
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

static HWND prefs_ctl(HWND parent, const WCHAR *cls, const WCHAR *txt,
                      DWORD style, int x, int y, int wd, int ht, UINT id)
{
    HWND c = CreateWindowExW(0, cls, txt, WS_CHILD | WS_VISIBLE | style,
        x, y, wd, ht, parent, (HMENU)(INT_PTR)id, g_hInst, NULL);
    SendMessageW(c, WM_SETFONT,
        (WPARAM)(g_hUiFont ? g_hUiFont : (HFONT)GetStockObject(DEFAULT_GUI_FONT)), TRUE);
    return c;
}

static void settings_open(void)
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

    prefs_ctl(g_hPrefs, L"BUTTON", L"Fermer",
        WS_TABSTOP | BS_DEFPUSHBUTTON, 336, 588, 98, 30, IDCANCEL);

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

/* ------------------------------------------------------------------ */
/* Boite de dialogue Rechercher / Remplacer                            */

static WCHAR *edit_full_text(int *lenOut)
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

static int find_from(const WCHAR *text, int len, int from, BOOL down,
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

static BOOL do_find(HWND hDlg, BOOL down)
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

static void do_replace(HWND hDlg)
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

static void do_replace_all(HWND hDlg)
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
    if (!count) {
        MessageBoxW(hDlg, L"Introuvable.", APP_NAME, MB_ICONINFORMATION);
    } else {
        g_dirty = TRUE;
        update_title();
    }
}

static LRESULT CALLBACK find_proc(HWND h, UINT msg, WPARAM w, LPARAM l)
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

static void find_open(void)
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

/* Retour automatique a la ligne dans l'editeur */

static void wrap_apply(void)
{
    /* 0,0 = wrap a la largeur de la fenetre ; 0,1 = pas de wrap */
    SendMessageW(g_hEdit, EM_SETTARGETDEVICE, 0, g_wordWrap ? 0 : 1);
    InvalidateRect(g_hEdit, NULL, TRUE);
}

/* ------------------------------------------------------------------ */
/* Menus, accelerateurs                                                */

static void menu_item(HMENU m, UINT id, const WCHAR *txt)
{
    AppendMenuW(m, MF_STRING | MF_OWNERDRAW, id, (LPWSTR)txt);
}

static void menu_sep(HMENU m)
{
    AppendMenuW(m, MF_OWNERDRAW, 0, NULL);
}

/* Enregistre un titre + son popup pour la barre de menus personnalisee */

static void menu_popup(HMENU m, const WCHAR *txt)
{
    if (g_nMenuPop >= MENUBAR_MAX) return;
    g_menuPop[g_nMenuPop] = m;
    lstrcpynW(g_menuTxt[g_nMenuPop], txt, 64);
    g_nMenuPop++;
}

/* ------------------------------------------------------------------ */
/* Barre de menus personnalisee (hauteur maitrisee, theme sombre)      */

static int menubar_title_width(int i)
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

static int menubar_hit(int x)
{
    int i, cx = 4;

    if (x < 0) return -1;
    for (i = 0; i < g_nMenuPop; i++) {
        cx += menubar_title_width(i);
        if (x < cx) return i;
    }
    return -1;
}

static int menubar_title_left(int i)
{
    int x = 4, j;

    for (j = 0; j < i; j++) x += menubar_title_width(j);
    return x;
}

static LRESULT CALLBACK menubar_proc(HWND h, UINT msg, WPARAM w, LPARAM l)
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

static HFONT ui_menu_font(void)
{
    return g_hUiFont ? g_hUiFont : (HFONT)GetStockObject(DEFAULT_GUI_FONT);
}

/* Etats (coches/gris) des items : applique juste avant l'ouverture du
 * popup, car TPM_NONOTIFY empeche la reception de WM_INITMENUPOPUP */
static void menu_update_states(HMENU m)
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

/* Copie une chaine dans le presse-papiers (CF_UNICODETEXT) */
static void clipboard_copy_text(const WCHAR *s)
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
static BOOL edit_range_text(const CHARRANGE *cr, WCHAR *buf, int max)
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
static void open_url(const WCHAR *url)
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
static BOOL edit_url_at(POINT pt, WCHAR *buf, int max)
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
static void edit_context_menu(void)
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
static void palette_frame_rect(RECT *rc)
{
    rc->left = PAL_X0 - 4;
    rc->top = tool_y();
    rc->right = PAL_X0 + 11 * PAL_W;
    rc->bottom = tool_y() + TOOL_H;
}

/* Rend visibles les gouttes de la palette configurees + le bouton d'ajout */
static void palette_apply(void)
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
static void palette_add_color(void)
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

static BOOL palette_has(COLORREF c)
{
    int i;
    for (i = 0; i < g_nPalette; i++)
        if (g_palette[i] == c) return TRUE;
    return FALSE;
}

/* Menu contextuel d'une goutte de la palette de la barre d'outils */
static void palette_context_menu(int idx)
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

static void build_menus(void)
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

static void build_accel(void)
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

/* ------------------------------------------------------------------ */
/* Fichiers (dialogues)                                                */

static BOOL confirm_discard(void)
{
    if (!g_dirty) return TRUE;
    switch (MessageBoxW(g_hMain,
        L"Le document a ete modifie.\nEnregistrer les modifications ?",
        APP_NAME, MB_YESNOCANCEL | MB_ICONQUESTION)) {
    case IDYES: return cmd_save();
    case IDNO:  return TRUE;
    default:    return FALSE;
    }
}

static BOOL cmd_save_as(void)
{
    OPENFILENAMEW ofn;
    WCHAR buf[MAX_PATH];

    buf[0] = 0;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hMain;
    ofn.lpstrFilter = FILE_FILTER;
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = L"notes";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    if (!GetSaveFileNameW(&ofn)) return FALSE;
    return doc_save_to(buf);
}

static BOOL cmd_save(void)
{
    if (!g_file[0]) return cmd_save_as();
    return doc_save_to(g_file);
}

/* ------------------------------------------------------------------ */
/* Import ancien format KeyNote 1.x (.knt, fichier texte GFKNT)        */

typedef struct { char *p; size_t len, cap; } KNTBUF;

static void knt_buf_add(KNTBUF *b, const char *s, size_t n)
{
    if (b->len + n + 2 > b->cap) {
        b->cap = (b->len + n + 2) * 2;
        b->p = xrealloc(b->p, b->cap);
    }
    memcpy(b->p + b->len, s, n);
    b->len += n;
}

static WCHAR *knt_to_wide(const char *s, size_t len)
{
    int n = MultiByteToWideChar(CP_ACP, 0, s, (int)len, NULL, 0);
    WCHAR *w = xmalloc(((size_t)n + 1) * sizeof(WCHAR));
    MultiByteToWideChar(CP_ACP, 0, s, (int)len, w, n);
    w[n] = 0;
    return w;
}

static void knt_flush_rtf(NOTE *n, KNTBUF *buf, int plain)
{
    free(n->rtf);
    n->rtf = NULL;
    n->rtfLen = 0;
    if (buf->len) {
        if (plain) {
            static const char hdr[] =
                "{\\rtf1\\ansi\\deff0{\\fonttbl{\\f0\\fcharset0 Arial;}}\\fs20 ";
            size_t hl = sizeof(hdr) - 1;
            n->rtf = xmalloc(buf->len + hl + 1);
            memcpy(n->rtf, hdr, hl);
            memcpy(n->rtf + hl, buf->p, buf->len);
            n->rtfLen = (UINT)(hl + buf->len);
        } else {
            n->rtf = xmalloc(buf->len);
            memcpy(n->rtf, buf->p, buf->len);
            n->rtfLen = (UINT)buf->len;
        }
    }
    buf->len = 0;
}

static void knt_link_pend(BOOK *bk, NOTE **pend, int *pendLvl,
    int *maxLvl, NOTE **lvl, KNTBUF *buf, int plain)
{
    int i;

    if (!*pend || !bk) return;
    knt_flush_rtf(*pend, buf, plain);
    i = *pendLvl;
    if (i > 63) i = 63;
    if (i > *maxLvl + 1) i = *maxLvl + 1;
    note_link_child(i == 0 || !lvl[i - 1] ? &bk->root : lvl[i - 1], *pend);
    lvl[i] = *pend;
    if (i > *maxLvl) *maxLvl = i;
    *pend = NULL;
}

static BOOL knt_has_id(const char *p, long n, const char *id)
{
    long i, il = (long)strlen(id);

    if (n > 12) n = 12;
    if (n < il) return FALSE;
    for (i = 0; i + il <= n; i++)
        if (memcmp(p + i, id, (size_t)il) == 0) return TRUE;
    return FALSE;
}

static BOOL knt_color(const char *s, size_t len, COLORREF *out)
{
    static const struct { const char *name; COLORREF c; } named[] = {
        { "clBlack", RGB(0,0,0) },       { "clMaroon", RGB(128,0,0) },
        { "clGreen", RGB(0,128,0) },     { "clOlive", RGB(128,128,0) },
        { "clNavy", RGB(0,0,128) },      { "clPurple", RGB(128,0,128) },
        { "clTeal", RGB(0,128,128) },    { "clGray", RGB(128,128,128) },
        { "clSilver", RGB(192,192,192) },{ "clRed", RGB(255,0,0) },
        { "clLime", RGB(0,255,0) },      { "clYellow", RGB(255,255,0) },
        { "clBlue", RGB(0,0,255) },      { "clFuchsia", RGB(255,0,255) },
        { "clAqua", RGB(0,255,255) },    { "clWhite", RGB(255,255,255) },
        { "clMoneyGreen", RGB(192,220,192) },
        { "clSkyBlue", RGB(166,202,240) },
        { "clCream", RGB(240,230,140) },
        { "clMedGray", RGB(160,160,164) }
    };
    static const struct { const char *name; int sys; } sysc[] = {
        { "clScrollBar", COLOR_SCROLLBAR },
        { "clBackground", COLOR_BACKGROUND },
        { "clActiveCaption", COLOR_ACTIVECAPTION },
        { "clInactiveCaption", COLOR_INACTIVECAPTION },
        { "clMenu", COLOR_MENU },
        { "clWindow", COLOR_WINDOW },
        { "clWindowFrame", COLOR_WINDOWFRAME },
        { "clMenuText", COLOR_MENUTEXT },
        { "clWindowText", COLOR_WINDOWTEXT },
        { "clCaptionText", COLOR_CAPTIONTEXT },
        { "clActiveBorder", COLOR_ACTIVEBORDER },
        { "clInactiveBorder", COLOR_INACTIVEBORDER },
        { "clAppWorkSpace", COLOR_APPWORKSPACE },
        { "clHighlight", COLOR_HIGHLIGHT },
        { "clHighlightText", COLOR_HIGHLIGHTTEXT },
        { "clBtnFace", COLOR_BTNFACE },
        { "clBtnShadow", COLOR_BTNSHADOW },
        { "clGrayText", COLOR_GRAYTEXT },
        { "clBtnText", COLOR_BTNTEXT },
        { "clInactiveCaptionText", COLOR_INACTIVECAPTIONTEXT },
        { "clBtnHighlight", COLOR_BTNHIGHLIGHT },
        { "cl3DDkShadow", COLOR_3DDKSHADOW },
        { "cl3DLight", COLOR_3DLIGHT },
        { "clInfoText", COLOR_INFOTEXT },
        { "clInfoBk", COLOR_INFOBK }
    };
    char buf[64];
    size_t i;
    unsigned long v;

    if (!s || len == 0 || len >= sizeof(buf)) return FALSE;
    memcpy(buf, s, len);
    buf[len] = 0;
    if (_stricmp(buf, "clNone") == 0 || _stricmp(buf, "clDefault") == 0)
        return FALSE;
    for (i = 0; i < sizeof(named) / sizeof(named[0]); i++)
        if (_stricmp(buf, named[i].name) == 0) { *out = named[i].c; return TRUE; }
    for (i = 0; i < sizeof(sysc) / sizeof(sysc[0]); i++)
        if (_stricmp(buf, sysc[i].name) == 0) {
            *out = GetSysColor(sysc[i].sys);
            return TRUE;
        }
    if (buf[0] == '$')
        v = strtoul(buf + 1, NULL, 16);
    else
        v = strtoul(buf, NULL, 10);
    *out = RGB(v & 0xFF, (v >> 8) & 0xFF, (v >> 16) & 0xFF);
    return TRUE;
}

static void knt_import(const WCHAR *path)
{
    FILE *f = _wfopen(path, L"rb");
    KNTBUF buf = { NULL, 0, 0 };
    char *data = NULL;
    BOOK *bk = NULL;
    NOTE *cur = NULL, *pend = NULL, *lvl[64];
    int inTree = 0, inRTF = 0, plain = 0, maxLvl = -1;
    int pendLvl = 0, i;
    long sz;
    size_t pos, ls, le, ll;
    char line[8192];

    if (!f) {
        MessageBoxW(g_hMain, L"Impossible d'ouvrir le fichier.", APP_NAME, MB_ICONERROR);
        return;
    }
    fseek(f, 0, SEEK_END);
    sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz > 0) {
        data = xmalloc((size_t)sz + 1);
        if (fread(data, 1, (size_t)sz, f) != (size_t)sz) sz = 0;
        data[sz] = 0;
    }
    fclose(f);
    if (sz < 12) {
        free(data);
        MessageBoxW(g_hMain, L"Fichier KeyNote invalide.", APP_NAME, MB_ICONERROR);
        return;
    }
    if (knt_has_id(data, sz, "GFKNE")) {
        free(data);
        MessageBoxW(g_hMain,
            L"Ce fichier KeyNote est chiffre : l'import n'est pas possible.",
            APP_NAME, MB_ICONWARNING);
        return;
    }
    if (!knt_has_id(data, sz, "GFKNT")) {
        free(data);
        MessageBoxW(g_hMain,
            L"Ce fichier n'est pas au format KeyNote (.knt non chiffre).",
            APP_NAME, MB_ICONERROR);
        return;
    }
    memset(lvl, 0, sizeof(lvl));

    doc_clear();
    g_file[0] = 0;

    pos = 0;
    while (pos < (size_t)sz) {
        const char *key, *val;

        le = pos;
        while (le < (size_t)sz && data[le] != '\n') le++;
        ls = pos;
        ll = le - ls;
        if (ll && data[ls + ll - 1] == '\r') ll--;
        if (ll >= sizeof(line)) ll = sizeof(line) - 1;
        memcpy(line, data + ls, ll);
        line[ll] = 0;
        pos = le + 1;

        if (ll == 0) {
            if (inRTF) knt_buf_add(&buf, "\r\n", 2);
            continue;
        }
        if (line[0] == '#' && !inRTF) continue;

        if (line[0] == '%' && (ll == 1 || line[1] == '+')) {
            if (cur) knt_flush_rtf(cur, &buf, plain);
            knt_link_pend(bk, &pend, &pendLvl, &maxLvl, lvl, &buf, plain);
            if (ll == 1 || line[1] != '+') {
                inTree = 0;
                bk = book_new(L"Import");
                g_books = xrealloc(g_books,
                    sizeof(BOOK *) * (size_t)(g_nBooks + 1));
                g_books[g_nBooks++] = bk;
                cur = note_new(L"Import");
                cur->ro = TRUE;
                note_link_child(&bk->root, cur);
            } else {
                inTree = 1;
                bk = book_new(L"Import");
                g_books = xrealloc(g_books,
                    sizeof(BOOK *) * (size_t)(g_nBooks + 1));
                g_books[g_nBooks++] = bk;
                cur = NULL;
                maxLvl = -1;
                memset(lvl, 0, sizeof(lvl));
            }
            inRTF = 0;
            plain = 0;
            continue;
        }

        if (ll == 2 && line[0] == '%' && line[1] == '%') {
            if (cur) knt_flush_rtf(cur, &buf, plain);
            knt_link_pend(bk, &pend, &pendLvl, &maxLvl, lvl, &buf, plain);
            break;
        }

        if (ll == 2 && line[0] == '%' && line[1] == ':') {
            inRTF = 1;
            continue;
        }

        if (ll == 2 && line[0] == '%' && line[1] == '-') {
            if (cur) knt_flush_rtf(cur, &buf, plain);
            knt_link_pend(bk, &pend, &pendLvl, &maxLvl, lvl, &buf, plain);
            pend = note_new(L"Noeud");
            pend->ro = TRUE;
            pendLvl = 0;
            inRTF = 0;
            continue;
        }

        if (inRTF) {
            if (plain) {
                char esc[2 * sizeof(line) + 8];
                size_t j, k = 0;
                if (line[0] == ';') j = 1;
                else j = 0;
                for (; j < ll; j++) {
                    if (line[j] == '\\' || line[j] == '{' || line[j] == '}')
                        esc[k++] = '\\';
                    esc[k++] = line[j];
                }
                esc[k++] = '\\';
                esc[k++] = 'p';
                esc[k++] = 'a';
                esc[k++] = 'r';
                knt_buf_add(&buf, esc, k);
            } else {
                knt_buf_add(&buf, line, ll);
            }
            knt_buf_add(&buf, "\r\n", 2);
            continue;
        }

        if (line[2] == '=' && ll > 3 && bk) {
            size_t vl = ll - 3;
            key = line;
            val = line + 3;

            if (key[0] == 'N' && key[1] == 'N') {
                WCHAR *w = knt_to_wide(val, vl);
                free(bk->name);
                bk->name = xwcsdup(w);
                if (!inTree && cur) {
                    free(cur->title);
                    cur->title = xwcsdup(w);
                }
                free(w);
            } else if (key[0] == 'L' && key[1] == 'V' && pend) {
                pendLvl = atoi(val);
                if (pendLvl < 0) pendLvl = 0;
            } else if (key[0] == 'N' && key[1] == 'D' && pend) {
                WCHAR *w = knt_to_wide(val, vl);
                free(pend->title);
                pend->title = xwcsdup(w);
                free(w);
            } else if (key[0] == 'N' && key[1] == 'F' && pend) {
                if (vl > 6 && val[6] == '1') pend->expanded = TRUE;
            } else if (key[0] == 'F' && key[1] == 'L') {
                plain = (vl > 5 && val[5] == '1');
            } else if (key[0] == 'B' && key[1] == 'G' && cur) {
                COLORREF c;
                if (knt_color(val, vl, &c)) { cur->bg = c; cur->hasBg = TRUE; }
            } else if (key[0] == 'B' && key[1] == 'C' && pend) {
                COLORREF c;
                if (knt_color(val, vl, &c)) { pend->bg = c; pend->hasBg = TRUE; }
            } else if (key[0] == 'T' && key[1] == 'B') {
                COLORREF c;
                if (knt_color(val, vl, &c)) { g_treeBk = c; bk->treeBk = c; }
            } else if (key[0] == 'T' && key[1] == 'C') {
                COLORREF c;
                if (knt_color(val, vl, &c)) { g_treeText = c; bk->treeText = c; }
            }
        }
    }

    if (cur) knt_flush_rtf(cur, &buf, plain);
    knt_link_pend(bk, &pend, &pendLvl, &maxLvl, lvl, &buf, plain);
    free(buf.p);
    free(data);

    if (g_nBooks == 0) {
        doc_new();
        MessageBoxW(g_hMain, L"Aucune note importee depuis ce fichier.",
            APP_NAME, MB_ICONWARNING);
        return;
    }
    tabs_rebuild();
    g_curBook = 0;
    TabCtrl_SetCurSel(g_hTab, 0);
    tree_prefs_apply();
    tree_rebuild();
    mru_add(path);
    g_dirty = TRUE;
    update_title();
}

static void cmd_import(void)
{
    OPENFILENAMEW ofn;
    WCHAR buf[MAX_PATH];

    if (!confirm_discard()) return;
    buf[0] = 0;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hMain;
    ofn.lpstrFilter = L"Fichiers KeyNote (*.knt)\0*.knt\0Tous les fichiers (*.*)\0*.*\0";
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;
    if (GetOpenFileNameW(&ofn)) knt_import(buf);
}

static BOOL doc_open_path(const WCHAR *path)
{
    int n = lstrlenW(path);

    if (n > 4 && lstrcmpiW(path + n - 4, L".knt") == 0) {
        knt_import(path);
        return TRUE;
    }
    return doc_load_from(path);
}

static void cmd_open(void)
{
    OPENFILENAMEW ofn;
    WCHAR buf[MAX_PATH];

    if (!confirm_discard()) return;
    buf[0] = 0;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hMain;
    ofn.lpstrFilter = FILE_FILTER;
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    if (GetOpenFileNameW(&ofn))
        doc_open_path(buf);
}

/* ------------------------------------------------------------------ */
/* Commandes : onglets                                                 */

static void tab_add(void)
{
    BOOK *b;
    WCHAR name[64];
    TCITEMW ti;
    int i = g_nBooks;

    tree_save_state();
    swprintf(name, 64, L"Section %d", i + 1);
    b = book_new(name);
    g_books = xrealloc(g_books, sizeof(BOOK *) * (size_t)(g_nBooks + 1));
    g_books[i] = b;
    g_nBooks++;
    g_curBook = i;

    memset(&ti, 0, sizeof(ti));
    ti.mask = TCIF_TEXT;
    ti.pszText = b->name;
    TabCtrl_InsertItem(g_hTab, i, &ti);
    TabCtrl_SetCurSel(g_hTab, i);
    tree_rebuild();
    g_dirty = TRUE;
    update_title();
}

static void tab_rename(void)
{
    BOOK *b = cur_book();
    const WCHAR *s;
    TCITEMW ti;
    if (!b) return;
    s = prompt(g_hMain, L"Renommer l'onglet", L"Nom de l'onglet :", b->name);
    if (!s || !s[0]) return;
    free(b->name);
    b->name = xwcsdup(s);
    memset(&ti, 0, sizeof(ti));
    ti.mask = TCIF_TEXT;
    ti.pszText = b->name;
    TabCtrl_SetItem(g_hTab, g_curBook, &ti);
    g_dirty = TRUE;
}

/* Onglet suivant / precedent (Ctrl+Tab, Ctrl+Maj+Tab) */

static void tab_switch(int dir)
{
    int i = TabCtrl_GetCurSel(g_hTab);

    if (!g_hTab || g_nBooks <= 1 || i < 0) return;
    tree_save_state();
    i = (i + dir + g_nBooks) % g_nBooks;
    TabCtrl_SetCurSel(g_hTab, i);
    g_curBook = i;
    tree_rebuild();
}

static void tab_delete(void)
{
    BOOK *b = cur_book();
    int i;
    if (!b) return;
    if (g_nBooks <= 1) {
        MessageBoxW(g_hMain, L"Un carnet doit contenir au moins un onglet.", APP_NAME, MB_ICONINFORMATION);
        return;
    }
    if (MessageBoxW(g_hMain, L"Supprimer cet onglet et toutes ses notes ?",
        APP_NAME, MB_YESNO | MB_ICONQUESTION) != IDYES) return;

    i = g_curBook;
    TabCtrl_DeleteItem(g_hTab, i);
    book_free(b);
    memmove(&g_books[i], &g_books[i + 1], sizeof(BOOK *) * (size_t)(g_nBooks - i - 1));
    g_nBooks--;
    g_curNote = NULL;
    if (g_curBook >= g_nBooks) g_curBook = g_nBooks - 1;
    TabCtrl_SetCurSel(g_hTab, g_curBook);
    tree_rebuild();
    g_dirty = TRUE;
    update_title();
}

/* Menu contextuel des onglets (clic droit) */

static int g_tabDrag = -1;
static BOOL g_tabDragging = FALSE;
static int g_tabDropX = -1;

static void tab_context_menu(void)
{
    HMENU m;
    POINT pt;
    TCHITTESTINFO ht;
    int i;

    if (!g_hTab || g_nBooks <= 0) return;
    GetCursorPos(&pt);
    memset(&ht, 0, sizeof(ht));
    ht.pt = pt;
    ScreenToClient(g_hTab, &ht.pt);
    i = (int)SendMessageW(g_hTab, TCM_HITTEST, 0, (LPARAM)&ht);
    if (i >= 0 && i != g_curBook) {
        tree_save_state();
        g_curBook = i;
        TabCtrl_SetCurSel(g_hTab, i);
        tree_rebuild();
    }
    m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING, IDM_TAB_REN, L"Renommer");
    AppendMenuW(m, MF_STRING | (g_nBooks > 1 ? 0 : MF_GRAYED),
        IDM_TAB_DEL, L"Supprimer");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING, IDM_TAB_EXPORT, L"Exporter l'onglet...");
    AppendMenuW(m, MF_STRING, IDM_TAB_IMPORT, L"Importer un onglet...");
    SetForegroundWindow(g_hMain);
    TrackPopupMenu(m, TPM_RIGHTBUTTON, pt.x, pt.y, 0, g_hMain, NULL);
    DestroyMenu(m);
}

/* Drag & drop des onglets : reordonner les carnets */

static int tab_insert_index(int x)
{
    RECT r;
    int i;

    for (i = 0; i < g_nBooks; i++) {
        TabCtrl_GetItemRect(g_hTab, i, &r);
        if (x < (r.left + r.right) / 2) return i;
    }
    return g_nBooks;
}

static int tab_insert_x(int x)
{
    RECT r;
    int i = tab_insert_index(x);

    if (i < g_nBooks) {
        TabCtrl_GetItemRect(g_hTab, i, &r);
        return r.left;
    }
    TabCtrl_GetItemRect(g_hTab, g_nBooks - 1, &r);
    return r.right;
}

static void tab_drag_paint(HWND h)
{
    HDC dc;
    RECT rc;
    HPEN pen, old;

    if (g_tabDropX < 0) return;
    dc = GetDC(h);
    GetClientRect(h, &rc);
    pen = CreatePen(PS_SOLID, 2,
        g_dark ? RGB(102, 180, 255) : RGB(0, 102, 204));
    old = (HPEN)SelectObject(dc, pen);
    MoveToEx(dc, g_tabDropX, 2, NULL);
    LineTo(dc, g_tabDropX, rc.bottom - 2);
    SelectObject(dc, old);
    DeleteObject(pen);
    ReleaseDC(h, dc);
}

static void tab_drop(int from, int x)
{
    BOOK *b;
    int to, dst;

    if (from < 0 || g_nBooks <= 1) return;
    to = tab_insert_index(x);
    dst = (from < to) ? to - 1 : to;
    if (dst < 0 || dst >= g_nBooks || dst == from) return;
    tree_save_state();
    b = g_books[from];
    if (from < dst)
        memmove(&g_books[from], &g_books[from + 1],
            sizeof(BOOK *) * (size_t)(dst - from));
    else
        memmove(&g_books[dst + 1], &g_books[dst],
            sizeof(BOOK *) * (size_t)(from - dst));
    g_books[dst] = b;
    tabs_rebuild();
    g_curBook = dst;
    TabCtrl_SetCurSel(g_hTab, dst);
    tree_rebuild();
    g_dirty = TRUE;
    update_title();
}

/* ------------------------------------------------------------------ */
/* Commandes : notes                                                   */

static void note_add(BOOL asChild)
{
    BOOK *b = cur_book();
    NOTE *sel, *parent, *n, *p;
    WCHAR title[64];

    if (!b) return;
    tree_save_state();
    sel = g_curNote;
    parent = &b->root;
    if (sel) parent = asChild ? sel : sel->parent;

    swprintf(title, 64, L"Note %u", ++g_noteCounter);
    n = note_new(title);
    note_link_child(parent, n);

    for (p = n->parent; p != &b->root; p = p->parent) p->expanded = TRUE;
    n->expanded = TRUE;

    b->sel = n;
    tree_rebuild();
    SetFocus(g_hTree);
    g_dirty = TRUE;
    update_title();
}

/* Deplace la note selectionnee : 0 = monter, 1 = descendre,
 * 2 = diminuer le niveau, 3 = augmenter le niveau */

static void note_move(int dir)
{
    BOOK *b = cur_book();
    NOTE *n, *t, *p;

    if (!b) return;
    tree_save_state();
    n = b->sel;
    if (!n) return;
    t = (dir == 2) ? n->parent : n->prev;
    if (dir == 1) t = n->next;
    if (!t || t == &b->root) return;
    note_unlink(n);
    if (dir == 0) note_link_before(t, n);
    else if (dir == 1) note_link_after(t, n);
    else if (dir == 2) note_link_after(t, n);
    else note_link_child(t, n);
    for (p = n->parent; p != &b->root; p = p->parent) p->expanded = TRUE;
    b->sel = n;
    tree_rebuild();
    SetFocus(g_hTree);
    g_dirty = TRUE;
    update_title();
}

static void note_rename(void)
{
    NOTE *n = g_curNote;
    if (n && n->hItem) {
        SetFocus(g_hTree);
        TreeView_EditLabel(g_hTree, n->hItem);
    }
}

static void note_delete(void)
{
    BOOK *b = cur_book();
    NOTE *n = g_curNote;
    HTREEITEM h;

    if (!b || !n) return;
    if (MessageBoxW(g_hMain, L"Supprimer cette note et toutes ses sous-notes ?",
        APP_NAME, MB_YESNO | MB_ICONQUESTION) != IDYES) return;

    if (b->sel && note_in_subtree(n, b->sel)) b->sel = NULL;
    g_curNote = NULL;

    note_unlink(n);
    g_treeLock = TRUE;
    TreeView_DeleteItem(g_hTree, n->hItem);
    g_treeLock = FALSE;
    note_free(n);

    h = TreeView_GetSelection(g_hTree);
    if (!h) h = TreeView_GetRoot(g_hTree);
    if (h) TreeView_SelectItem(g_hTree, h);
    else note_show(NULL);

    g_dirty = TRUE;
    update_title();
}

static void tree_context_menu(void)
{
    HMENU m = CreatePopupMenu();
    POINT pt;
    TVHITTESTINFO ht;

    GetCursorPos(&pt);
    memset(&ht, 0, sizeof(ht));
    ht.pt = pt;
    ScreenToClient(g_hTree, &ht.pt);
    if (TreeView_HitTest(g_hTree, &ht) && ht.hItem && (ht.flags & TVHT_ONITEM))
        TreeView_SelectItem(g_hTree, ht.hItem);

    AppendMenuW(m, MF_STRING, IDM_NOTE_NEW, L"Nouvelle note");
    AppendMenuW(m, MF_STRING, IDM_NOTE_SUB, L"Nouvelle sous-note");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING, IDM_NOTE_REN, L"Renommer");
    AppendMenuW(m, MF_STRING, IDM_NOTE_DEL, L"Supprimer");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING, IDM_NOTE_UP, L"Monter");
    AppendMenuW(m, MF_STRING, IDM_NOTE_DOWN, L"Descendre");
    AppendMenuW(m, MF_STRING, IDM_NOTE_LEFT, L"Diminuer le niveau");
    AppendMenuW(m, MF_STRING, IDM_NOTE_RIGHT, L"Augmenter le niveau");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING, IDM_NOTE_INK, L"Encre de la note...");
    AppendMenuW(m, MF_STRING, IDM_NOTE_FONT, L"Police de la note...");
    AppendMenuW(m, MF_STRING, IDM_NOTE_BKG, L"Fond de la note...");
    AppendMenuW(m, MF_STRING, IDM_NOTE_BGRESET, L"Fond de la note par defaut");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING, 9201, L"Fond de l'arbre...");
    AppendMenuW(m, MF_STRING, 9202, L"Texte de l'arbre...");
    AppendMenuW(m, MF_STRING, 9203, L"Police de l'arbre...");
    TrackPopupMenu(m, TPM_RIGHTBUTTON, pt.x, pt.y, 0, g_hMain, NULL);
    DestroyMenu(m);
}

/* ------------------------------------------------------------------ */
/* Barre d'outils                                                      */

static int CALLBACK font_enum_cb(const LOGFONTW *lf, const TEXTMETRICW *tm,
                                 DWORD type, LPARAM lp)
{
    HWND cb = (HWND)lp;

    (void)tm; (void)type;
    if (SendMessageW(cb, CB_FINDSTRINGEXACT, -1, (LPARAM)lf->lfFaceName) == CB_ERR)
        SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)lf->lfFaceName);
    return 1;
}

/* Force la hauteur du champ visible des combobox a la bande outil (22 px) */
static void toolbar_combo_fit(HWND cb)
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
static int tool_y(void)   { return MENU_H + g_gap; }
static int tabs_y(void)   { return MENU_H + g_gap + TOOL_H + g_gap; }
static int client_y(void) { return tabs_y() + TAB_H + g_gap; }

static void toolbar_reposition(void)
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

static void gap_apply(void)
{
    toolbar_reposition();
    layout();
    InvalidateRect(g_hMain, NULL, FALSE);
}

static void toolbar_create(HWND parent)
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

static void toolbar_sync(void)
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

static void fmt_align(WORD align)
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

static void fmt_face_from_combo(void)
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

static void fmt_size_from_combo(void)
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

static void fmt_dup_line(void)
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

static void fmt_sort_lines(void)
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

static BOOL autoindent_apply(void)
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

static COLORREF toolbar_ink_color(void)
{
    CHARFORMAT2W cf;

    fmt_get(&cf);
    if (cf.dwEffects & CFE_AUTOCOLOR) return g_dark ? RGB(220, 220, 220) : RGB(0, 0, 0);
    return cf.crTextColor;
}

static COLORREF toolbar_bk_color(void)
{
    CHARFORMAT2W cf;

    fmt_get(&cf);
    if (cf.dwEffects & CFE_AUTOBACKCOLOR) return g_editBk;
    return cf.crBackColor;
}

/* ------------------------------------------------------------------ */
/* Format (RTF)                                                        */

static void fmt_get(CHARFORMAT2W *cf)
{
    memset(cf, 0, sizeof(*cf));
    cf->cbSize = sizeof(*cf);
    SendMessageW(g_hEdit, EM_GETCHARFORMAT, SCF_SELECTION, (LPARAM)cf);
}

static void fmt_toggle(DWORD mask, DWORD effect)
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

static void fmt_color(void)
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
static void fmt_apply_ink(COLORREF c)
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
static void fmt_apply_back(COLORREF c)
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
static void fmt_reset(void)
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
static void fmt_color_all(void)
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
static void fmt_font_all(void)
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
static void note_bg_pick(void)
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

static void fmt_back_color(void)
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

static void fmt_font(void)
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

/* ------------------------------------------------------------------ */
/* Theme (mode sombre / clair du systeme)                              */

typedef BOOL (WINAPI *FN_ALLOWDARK)(BOOL);

static void allow_dark_mode_app(void)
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

static COLORREF ui_accent_color(void)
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

static FN_SETWINDOWTHEME theme_set_window_theme(void)
{
    static FN_SETWINDOWTHEME fn;
    HMODULE m;

    if (!fn) {
        m = LoadLibraryW(L"uxtheme.dll");
        if (m) fn = (FN_SETWINDOWTHEME)(void *)GetProcAddress(m, "SetWindowTheme");
    }
    return fn;
}

static BOOL prefs_is_dark(void)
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

static void apply_dark_titlebar(HWND h, BOOL dark)
{
    BOOL on = dark;

    if (DwmSetWindowAttribute(h, DWMWA_USE_IMMERSIVE_DARK_MODE, &on, sizeof(on)) != S_OK)
        DwmSetWindowAttribute(h, 19, &on, sizeof(on));
}

static void theme_apply(void)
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
    g_hbrMenu = CreateSolidBrush(g_dark ? RGB(43, 43, 43) : GetSysColor(COLOR_MENU));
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

/* Onglets : dessin plat moderne + fond suit le theme */

static LRESULT CALLBACK tab_proc(HWND h, UINT m, WPARAM w, LPARAM l)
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
/* Parametres : style par defaut des notes                             */

#define PREFS_NAME L"mininote.ini"

static void prefs_apply(void)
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

static void prefs_put_color(const WCHAR *sec, const WCHAR *name, COLORREF c)
{
    WCHAR buf[8];

    swprintf(buf, 8, L"%02X%02X%02X", GetRValue(c), GetGValue(c), GetBValue(c));
    WritePrivateProfileStringW(sec, name, buf, g_iniPath);
}

static void prefs_put_uint(const WCHAR *sec, const WCHAR *name, UINT v)
{
    WCHAR buf[16];

    swprintf(buf, 16, L"%u", v);
    WritePrivateProfileStringW(sec, name, buf, g_iniPath);
}

static UINT prefs_get_uint(const WCHAR *sec, const WCHAR *name, UINT def)
{
    return GetPrivateProfileIntW(sec, name, def, g_iniPath);
}

static void prefs_get_str(const WCHAR *sec, const WCHAR *name, WCHAR *out)
{
    GetPrivateProfileStringW(sec, name, L"", out, LF_FACESIZE, g_iniPath);
}

static COLORREF prefs_get_color(const WCHAR *sec, const WCHAR *name, COLORREF def)
{
    WCHAR buf[16];
    unsigned r, g, b;

    GetPrivateProfileStringW(sec, name, L"", buf, 16, g_iniPath);
    if (swscanf(buf, L"%2x%2x%2x", &r, &g, &b) == 3) return RGB(r, g, b);
    return def;
}

static void prefs_save(void)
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

static void prefs_init_path(void)
{
    WCHAR *p;
    DWORD n = GetModuleFileNameW(NULL, g_iniPath, MAX_PATH);

    if (n == 0 || n >= MAX_PATH) { g_iniPath[0] = 0; return; }
    p = g_iniPath + n;
    while (p > g_iniPath && p[-1] != L'\\' && p[-1] != L'/') p--;
    lstrcpynW(p, PREFS_NAME, (int)(MAX_PATH - (p - g_iniPath)));
}

static void prefs_load(void)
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
    g_backupDir[0] = 0;
    g_autoIndent = TRUE;
    g_darkMode = (int)prefs_get_uint(L"theme", L"DarkMode", 2);
    if (g_darkMode > 1) g_darkMode = -1;
    g_dark = (g_darkMode >= 0) ? g_darkMode : prefs_is_dark();
    g_autoNotes = prefs_get_uint(L"theme", L"AutoNotes", 1);
    g_autoTree = prefs_get_uint(L"theme", L"AutoTree", 1);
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

static BOOL prefs_pick_color(COLORREF *val)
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

static void prefs_bgcolor(void)
{
    if (prefs_pick_color(&g_defBk)) {
        g_autoNotes = 0;
        prefs_apply();
        prefs_save();
        g_dirty = TRUE;
        update_title();
    }
}

static void prefs_textcolor(void)
{
    if (prefs_pick_color(&g_defText)) {
        g_autoNotes = 0;
        prefs_apply();
        prefs_save();
        g_dirty = TRUE;
        update_title();
    }
}

static void prefs_font(void)
{
    LOGFONTW lf;
    CHOOSEFONTW chf;
    HDC hdc;
    int dpi;

    hdc = GetDC(NULL);
    dpi = GetDeviceCaps(hdc, LOGPIXELSY);
    ReleaseDC(NULL, hdc);

    memset(&lf, 0, sizeof(lf));
    lf.lfHeight = g_defHeight ? -MulDiv((LONG)g_defHeight, dpi, 1440) : -MulDiv(11, dpi, 72);
    lf.lfWeight = (g_defEffects & CFE_BOLD) ? FW_BOLD : FW_NORMAL;
    lf.lfItalic = (g_defEffects & CFE_ITALIC) ? TRUE : FALSE;
    lf.lfUnderline = (g_defEffects & CFE_UNDERLINE) ? TRUE : FALSE;
    lf.lfStrikeOut = (g_defEffects & CFE_STRIKEOUT) ? TRUE : FALSE;
    if (g_defFace[0]) lstrcpynW(lf.lfFaceName, g_defFace, LF_FACESIZE);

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

static void ui_font_refresh(void)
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

static void prefs_uifont(void)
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

static void prefs_reset(void)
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
static void tab_font_apply(void)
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
}

static void tree_prefs_apply(void)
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
    InvalidateRect(g_hTree, NULL, TRUE);
}

static void tree_prefs_font(void)
{
    LOGFONTW lf;
    CHOOSEFONTW chf;
    HDC hdc;
    int dpi;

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
    if (g_treeFace[0]) lstrcpynW(lf.lfFaceName, g_treeFace, LF_FACESIZE);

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

static void tab_prefs_font(void)
{
    LOGFONTW lf;
    CHOOSEFONTW chf;
    HDC hdc;
    int dpi;

    hdc = GetDC(NULL);
    dpi = GetDeviceCaps(hdc, LOGPIXELSY);
    ReleaseDC(NULL, hdc);

    memset(&lf, 0, sizeof(lf));
    lf.lfHeight = g_tabHeight ? -MulDiv((LONG)g_tabHeight, dpi, 1440)
                              : -MulDiv(11, dpi, 72);
    lf.lfWeight = (g_tabEffects & CFE_BOLD) ? FW_BOLD : FW_NORMAL;
    lf.lfItalic = (g_tabEffects & CFE_ITALIC) ? TRUE : FALSE;
    lf.lfUnderline = (g_tabEffects & CFE_UNDERLINE) ? TRUE : FALSE;
    lf.lfStrikeOut = (g_tabEffects & CFE_STRIKEOUT) ? TRUE : FALSE;
    lf.lfCharSet = DEFAULT_CHARSET;
    if (g_tabFace[0]) lstrcpynW(lf.lfFaceName, g_tabFace, LF_FACESIZE);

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

static void tab_prefs_reset(void)
{
    g_tabFace[0] = 0;
    g_tabHeight = 0;
    g_tabEffects = 0;
    tab_font_apply();
    prefs_save();
}

static void tree_prefs_reset(void)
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

/* ------------------------------------------------------------------ */
/* Mise en page                                                        */

static void layout(void)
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
}

static LRESULT CALLBACK split_proc(HWND h, UINT msg, WPARAM w, LPARAM l)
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

/* Boutons de la barre d'outils : dessin plat suit le theme */

static void tb_button_draw(DRAWITEMSTRUCT *d)
{
    WCHAR glyph[2];
    HFONT f, of;
    RECT rc = d->rcItem;
    BOOL checked = FALSE;
    COLORREF tx;
    HBRUSH br;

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

    br = CreateSolidBrush(g_dark ? RGB(32, 32, 32) : GetSysColor(COLOR_BTNFACE));
    FillRect(d->hDC, &rc, br);
    DeleteObject(br);
    if (d->itemState & ODS_SELECTED) {
        br = CreateSolidBrush(g_dark ? RGB(60, 60, 60) : RGB(200, 200, 200));
        FillRect(d->hDC, &rc, br);
        DeleteObject(br);
    }
    if (checked) {
        br = CreateSolidBrush(g_accent);
        FrameRect(d->hDC, &rc, br);
        DeleteObject(br);
    }
    tx = checked ? g_accent : (g_dark ? RGB(220, 220, 220) : RGB(30, 30, 30));
    SetTextColor(d->hDC, tx);
    SetBkMode(d->hDC, TRANSPARENT);
    of = (HFONT)SelectObject(d->hDC, f ? f : ui_menu_font());
    DrawTextW(d->hDC, glyph, 1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(d->hDC, of);
    if (d->itemState & ODS_FOCUS) DrawFocusRect(d->hDC, &rc);
}

/* ------------------------------------------------------------------ */
/* Fenetre principale                                                  */

static LRESULT CALLBACK main_proc(HWND h, UINT msg, WPARAM w, LPARAM l)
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
            WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | TCS_OWNERDRAWFIXED,
            0, tabs_y(), rc.right, TAB_H, h, (HMENU)(INT_PTR)1, g_hInst, NULL);
        if (g_hTab) {
            g_tabOldProc = (WNDPROC)(INT_PTR)SetWindowLongPtrW(g_hTab, GWLP_WNDPROC,
                (LONG_PTR)(INT_PTR)tab_proc);
            SendMessageW(g_hTab, TCM_SETPADDING, 0, MAKELPARAM(12, 3));
        }

        g_hTree = CreateWindowExW(0, WC_TREEVIEWW, NULL,
            WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS |
            TVS_HASBUTTONS | TVS_SHOWSELALWAYS | TVS_EDITLABELS,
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
        FrameRect(hdc, &pf,
            (HBRUSH)GetStockObject(g_dark ? GRAY_BRUSH : BLACK_BRUSH));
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
        case IDM_VIEW_WRAP: g_wordWrap = !g_wordWrap; wrap_apply(); break;
        case IDM_READONLY:
            if (g_curNote) {
                note_capture();
                g_curNote->ro = !g_curNote->ro;
                SendMessageW(g_hEdit, EM_SETREADONLY,
                    (WPARAM)g_curNote->ro, 0);
                g_dirty = TRUE;
            }
            break;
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
        if (d->CtlType == ODT_TAB) {
            WCHAR txt[128];
            TCITEMW ti;
            BOOL sel = (d->itemState & ODS_SELECTED) != 0;
            RECT rc3 = d->rcItem, bar;
            HFONT cf, of;
            cf = (HFONT)SendMessageW(d->hwndItem, WM_GETFONT, 0, 0);
            of = (HFONT)SelectObject(d->hDC,
                (sel && g_hUiFontBold) ? g_hUiFontBold : cf);
            FillRect(d->hDC, &rc3, g_hbrMain);
            if (sel) {
                FillRect(d->hDC, &rc3, g_hbrTabSel);
                bar = rc3;
                bar.top = bar.bottom - 4;
                FillRect(d->hDC, &bar, g_hbrAccent);
            }
            memset(&ti, 0, sizeof(ti));
            ti.mask = TCIF_TEXT;
            ti.pszText = txt;
            ti.cchTextMax = 128;
            txt[0] = 0;
            if (TabCtrl_GetItem(d->hwndItem, d->itemID, &ti)) {
                SetBkMode(d->hDC, TRANSPARENT);
                SetTextColor(d->hDC, sel ? (g_dark ? RGB(250, 250, 250) : RGB(0, 0, 0))
                                         : (g_dark ? RGB(150, 150, 150) : RGB(85, 85, 85)));
                DrawTextW(d->hDC, txt, -1, &d->rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            }
            SelectObject(d->hDC, of);
            return TRUE;
        }
        if (d->CtlType != ODT_BUTTON) break;
        if (d->CtlID >= IDT_PAL0 && d->CtlID <= IDT_PAL9) {
            RECT rc3 = d->rcItem;
            InflateRect(&rc3, -3, -3);
            br = CreateSolidBrush(g_palette[d->CtlID - IDT_PAL0]);
            FillRect(d->hDC, &rc3, br);
            DeleteObject(br);
            FrameRect(d->hDC, &rc3, (HBRUSH)GetStockObject(GRAY_BRUSH));
            if (d->itemState & ODS_SELECTED)
                FrameRect(d->hDC, &rc3, (HBRUSH)GetStockObject(BLACK_BRUSH));
            if (d->itemState & ODS_FOCUS) DrawFocusRect(d->hDC, &d->rcItem);
            return TRUE;
        }
        if (d->CtlID == IDT_PALADD) {
            HFONT of2;
            br = CreateSolidBrush(g_dark ? RGB(32, 32, 32)
                                         : GetSysColor(COLOR_BTNFACE));
            FillRect(d->hDC, &d->rcItem, br);
            DeleteObject(br);
            SetTextColor(d->hDC, g_dark ? RGB(220, 220, 220) : RGB(30, 30, 30));
            SetBkMode(d->hDC, TRANSPARENT);
            of2 = (HFONT)SelectObject(d->hDC, ui_menu_font());
            DrawTextW(d->hDC, L"+", 1, &d->rcItem,
                DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SelectObject(d->hDC, of2);
            if (d->itemState & ODS_FOCUS) DrawFocusRect(d->hDC, &d->rcItem);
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
        FrameRect(d->hDC, &rc2, (HBRUSH)GetStockObject(BLACK_BRUSH));
        tx = (GetRValue(c) * 2 + GetGValue(c) * 5 + GetBValue(c) > 382)
            ? RGB(0, 0, 0) : RGB(255, 255, 255);
        SetTextColor(d->hDC, tx);
        SetBkMode(d->hDC, TRANSPARENT);
        DrawTextW(d->hDC, &ch, 1, &rc2, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        if (d->itemState & ODS_FOCUS) DrawFocusRect(d->hDC, &d->rcItem);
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
            if (nm->code == TCN_SELCHANGE) {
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
                TreeView_SetInsertMarkColor(g_hTree, g_accent);
                SetCapture(h);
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
            POINT pt;
            pt.x = (short)LOWORD(l);
            pt.y = (short)HIWORD(l);
            MapWindowPoints(h, g_hTree, &pt, 1);
            memset(&ht, 0, sizeof(ht));
            ht.pt = pt;
            SendMessageW(g_hTree, TVM_HITTEST, 0, (LPARAM)&ht);
            t = tree_note_from_item(ht.hItem);
            if (t && t != g_dragNote && !note_in_subtree(g_dragNote, t)) {
                g_dropNote = t;
                if (!t->firstChild || t->expanded) {
                    g_dropMode = 0;
                    TreeView_SetInsertMark(g_hTree, NULL, FALSE);
                } else {
                    TreeView_GetItemRect(g_hTree, ht.hItem, &rc, FALSE);
                    g_dropMode = (pt.y > (rc.top + rc.bottom) / 2) ? 2 : 1;
                    TreeView_SetInsertMark(g_hTree, ht.hItem, g_dropMode == 2);
                }
            } else {
                g_dropNote = NULL;
                g_dropMode = 0;
                TreeView_SetInsertMark(g_hTree, NULL, FALSE);
            }
        }
        return 0;

    case WM_LBUTTONUP:
        if (g_dragTree && g_dragNote) {
            NOTE *n = g_dragNote, *t = g_dropNote;
            int mode = g_dropMode;
            g_dragTree = FALSE;
            g_dragNote = NULL;
            g_dropNote = NULL;
            g_dropMode = 0;
            ReleaseCapture();
            TreeView_SetInsertMark(g_hTree, NULL, FALSE);
            if (t && t != n && !note_in_subtree(n, t)) {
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
            TreeView_SetInsertMark(g_hTree, NULL, FALSE);
        }
        return 0;

    case WM_CLOSE:
        if (confirm_discard()) DestroyWindow(h);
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
    HWND hMain;

    g_hInst = hInst;
    (void)hPrev; (void)lpCmdLine;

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
    ShowWindow(hMain, nShow);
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