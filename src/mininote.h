/*
 * MiniNote - prise de notes hierarchique pour Windows, en C / Win32.
 * Inspire de KeyNote : onglets, chaque onglet contient un arbre de notes,
 * chaque note est du RTF (couleurs, gras, italique, souligne, polices...).
 *
 * Format de fichier : .notes (binaire, cf. doc.c / doc_save_to / doc_load_from).
 *
 * Modules : app.c (noyau/fenetre/theme/toolbar), doc.c (format, MRU, import),
 * edit.c (editeur, liens, recherche), tree.c (notes/arbre/onglets),
 * menus.c (barre de menus custom), prefs.c (reglages).
 * Compilation : cf. Makefile (MinGW natif ou cross-compile Linux).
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
#define KNT_MAGIC4  "KNT4"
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
#define EDIT_PAD    8          /* marge interieure editeur (px)   */
#define TREE_INDENT 24         /* indentation arbre (px)          */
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
#define IDP_ROWPAD  519
#define FIND_CLASS  L"MiniNoteFind"
#define IDF_FIND    520
#define IDF_REPL    521
#define IDF_NEXT    524
#define IDF_PREV    525
#define IDF_REPL1   526
#define IDF_REPLALL 527
#define IDF_LIST    529
#define IDF_PREV2   530
#define FILE_FILTER L"Carnet de notes (*.notes)\0*.notes\0Anciens fichiers (*.knt)\0*.knt\0Tous les fichiers (*.*)\0*.*\0"
#define NOTES_FILTER L"Fichiers MiniNote (*.notes)\0*.notes\0Tous les fichiers (*.*)\0*.*\0"
enum {
    IDM_NEWDOC = 200, IDM_OPEN, IDM_IMPORT, IDM_SAVE, IDM_SAVEAS,
    IDM_FILE_CLOSE, IDM_EXIT,
    IDM_EDIT_UNDO, IDM_EDIT_CUT, IDM_EDIT_COPY, IDM_EDIT_PASTE,
    IDM_EDIT_DEL, IDM_EDIT_ALL, IDM_EDIT_SORT, IDM_EDIT_DUP, IDM_EDIT_FIND,
    IDM_EDIT_DEL_LINE,
    IDM_TAB_NEW, IDM_TAB_REN, IDM_TAB_DEL, IDM_TAB_NEXT, IDM_TAB_PREV,
    IDM_TAB_EXPORT, IDM_TAB_IMPORT,
    IDM_NOTE_NEW, IDM_NOTE_SUB, IDM_NOTE_REN, IDM_NOTE_DEL,
    IDM_NOTE_UP, IDM_NOTE_DOWN, IDM_NOTE_LEFT, IDM_NOTE_RIGHT,
    IDM_NOTE_INK, IDM_NOTE_FONT, IDM_NOTE_BKG, IDM_NOTE_BGRESET,
    IDM_FMT_BOLD, IDM_FMT_ITAL, IDM_FMT_UND, IDM_FMT_COLOR, IDM_FMT_FONT,
    IDM_FMT_RESET,
    IDM_VIEW_WRAP,
    IDM_PREF_DIALOG,
    IDM_FIND_NEXT, IDM_FIND_PREV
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
/* Import ancien format KeyNote 1.x (.knt, fichier texte GFKNT)        */

typedef struct { char *p; size_t len, cap; } KNTBUF;
/* ------------------------------------------------------------------ */
/* Theme (mode sombre / clair du systeme)                              */

typedef BOOL (WINAPI *FN_ALLOWDARK)(BOOL);
#define PREFS_NAME L"mininote.ini"

/* prototypes (generes depuis les definitions) */
void *xmalloc(size_t n);
void *xrealloc(void *p, size_t n);
WCHAR *xwcsdup(const WCHAR *s);
WCHAR *utf8_to_wide(const BYTE *s, UINT slen);
char *wide_to_utf8(const WCHAR *s, UINT *outLen);
void update_title(void);
void set_edit_bg(COLORREF c);
void mru_save(void);
void mru_load(void);
void mru_update_menu(void);
void mru_add(const WCHAR *path);
void mru_remove(int idx);
LRESULT CALLBACK mru_menu_hook(int code, WPARAM wp, LPARAM lp);
NOTE *note_new(const WCHAR *title);
void note_free(NOTE *n);
void note_link_child(NOTE *parent, NOTE *n);
void note_link_before(NOTE *at, NOTE *n);
void note_link_after(NOTE *at, NOTE *n);
void note_unlink(NOTE *n);
int note_count(const NOTE *n);
BOOL note_in_subtree(const NOTE *n, const NOTE *cand);
BOOK *book_new(const WCHAR *name);
void book_free(BOOK *b);
BOOK *cur_book(void);
void tree_colors_set(COLORREF bk, COLORREF tx);
DWORD CALLBACK stream_out_cb(DWORD_PTR cookie, LPBYTE p, LONG cb, LONG *pcb);
DWORD CALLBACK stream_in_cb(DWORD_PTR cookie, LPBYTE p, LONG cb, LONG *pcb);
void note_capture(void);
void note_show(NOTE *n);
void tree_insert(NOTE *n, HTREEITEM hParent);
void tree_save_state_rec(NOTE *n);
void tree_save_state(void);
void tree_rebuild(void);
NOTE *tree_note_from_item(HTREEITEM hItem);
void ob_put(OUTBUF *ob, const void *data, size_t n);
void ob_u32(OUTBUF *ob, UINT v);
int in_u32(INBUF *in, UINT *v);
int in_bytes(INBUF *in, const BYTE **p, UINT n);
void tabs_rebuild(void);
void doc_clear(void);
void doc_new(void);
void ser_note(OUTBUF *ob, NOTE *n, UINT parentIdx, UINT *ctr, NOTE *sel, UINT *selIdx);
void version_backup(const WCHAR *path);
BOOL doc_save_to(const WCHAR *path);
BOOL doc_load_from(const WCHAR *path);
void tab_export(void);
void tab_import(void);
LRESULT CALLBACK prompt_proc(HWND h, UINT msg, WPARAM w, LPARAM l);
void ui_font_create(void);
const WCHAR *prompt(HWND owner, const WCHAR *caption, const WCHAR *label, const WCHAR *def);
void prefs_btn_draw(DRAWITEMSTRUCT *d);
void prefs_path_update(HWND h);
LRESULT CALLBACK prefs_proc(HWND h, UINT msg, WPARAM w, LPARAM l);
HWND prefs_ctl(HWND parent, const WCHAR *cls, const WCHAR *txt, DWORD style, int x, int y, int wd, int ht, UINT id);
void settings_open(void);
WCHAR *edit_full_text(int *lenOut);
int find_from(const WCHAR *text, int len, int from, BOOL down, BOOL matchCase, const WCHAR *what);
void find_search(HWND hDlg);
void find_step(int delta);
void find_reset(void);
void do_replace(HWND hDlg);
void do_replace_all(HWND hDlg);
LRESULT CALLBACK find_proc(HWND h, UINT msg, WPARAM w, LPARAM l);
void find_open(void);
void wrap_apply(void);
void edit_set_wrap(BOOL wrap);
void menu_item(HMENU m, UINT id, const WCHAR *txt);
void menu_sep(HMENU m);
void menu_popup(HMENU m, const WCHAR *txt);
int menubar_title_width(int i);
int menubar_hit(int x);
int menubar_title_left(int i);
LRESULT CALLBACK menubar_proc(HWND h, UINT msg, WPARAM w, LPARAM l);
HFONT ui_menu_font(void);
void menu_update_states(HMENU m);
void clipboard_copy_text(const WCHAR *s);
BOOL edit_range_text(const CHARRANGE *cr, WCHAR *buf, int max);
void open_url(const WCHAR *url);
BOOL edit_url_at(POINT pt, WCHAR *buf, int max);
void edit_context_menu(void);
void palette_frame_rect(RECT *rc);
void palette_apply(void);
void palette_add_color(void);
BOOL palette_has(COLORREF c);
void palette_context_menu(int idx);
void build_menus(void);
void build_accel(void);
BOOL confirm_discard(void);
BOOL cmd_save_as(void);
BOOL cmd_save(void);
void knt_buf_add(KNTBUF *b, const char *s, size_t n);
WCHAR *knt_to_wide(const char *s, size_t len);
void knt_flush_rtf(NOTE *n, KNTBUF *buf, int plain);
void knt_link_pend(BOOK *bk, NOTE **pend, int *pendLvl, int *maxLvl, NOTE **lvl, KNTBUF *buf, int plain);
BOOL knt_has_id(const char *p, long n, const char *id);
BOOL knt_color(const char *s, size_t len, COLORREF *out);
void knt_import(const WCHAR *path);
void cmd_import(void);
BOOL doc_open_path(const WCHAR *path);
void cmd_open(void);
void tab_add(void);
void tab_rename(void);
void tab_switch(int dir);
void tab_delete(void);
void tab_context_menu(void);
int tab_insert_index(int x);
int tab_insert_x(int x);
void tab_drag_paint(HWND h);
void tab_drop(int from, int x);
void note_add(BOOL asChild);
void note_move(int dir);
void note_rename(void);
void note_delete(void);
void tree_context_menu(void);
int CALLBACK font_enum_cb(const LOGFONTW *lf, const TEXTMETRICW *tm, DWORD type, LPARAM lp);
void toolbar_combo_fit(HWND cb);
int tool_y(void);
int tabs_y(void);
int client_y(void);
void toolbar_reposition(void);
void gap_apply(void);
void toolbar_create(HWND parent);
void toolbar_sync(void);
void fmt_align(WORD align);
void fmt_face_from_combo(void);
void fmt_size_from_combo(void);
void fmt_dup_line(void);
void fmt_sort_lines(void);
void edit_delete_line(void);
BOOL autoindent_apply(void);
COLORREF toolbar_ink_color(void);
COLORREF toolbar_bk_color(void);
void fmt_get(CHARFORMAT2W *cf);
void fmt_toggle(DWORD mask, DWORD effect);
void fmt_color(void);
void fmt_apply_ink(COLORREF c);
void fmt_apply_back(COLORREF c);
void fmt_reset(void);
void fmt_color_all(void);
void fmt_font_all(void);
void note_bg_pick(void);
void fmt_back_color(void);
void fmt_font(void);
void allow_dark_mode_app(void);
COLORREF ui_accent_color(void);
FN_SETWINDOWTHEME theme_set_window_theme(void);
BOOL prefs_is_dark(void);
void apply_dark_titlebar(HWND h, BOOL dark);
void theme_apply(void);
LRESULT CALLBACK tab_proc(HWND h, UINT m, WPARAM w, LPARAM l);
void prefs_apply(void);
void prefs_put_color(const WCHAR *sec, const WCHAR *name, COLORREF c);
void prefs_put_uint(const WCHAR *sec, const WCHAR *name, UINT v);
UINT prefs_get_uint(const WCHAR *sec, const WCHAR *name, UINT def);
void prefs_get_str(const WCHAR *sec, const WCHAR *name, WCHAR *out);
COLORREF prefs_get_color(const WCHAR *sec, const WCHAR *name, COLORREF def);
void prefs_save(void);
void prefs_init_path(void);
void prefs_load(void);
BOOL prefs_pick_color(COLORREF *val);
void prefs_bgcolor(void);
void prefs_textcolor(void);
void prefs_font(void);
void ui_font_refresh(void);
void prefs_uifont(void);
void prefs_reset(void);
void tab_font_apply(void);
void tree_prefs_apply(void);
void tree_prefs_font(void);
void tab_prefs_font(void);
void tab_prefs_reset(void);
void tree_prefs_reset(void);
void layout(void);
LRESULT CALLBACK split_proc(HWND h, UINT msg, WPARAM w, LPARAM l);
void tb_button_draw(DRAWITEMSTRUCT *d);
LRESULT CALLBACK main_proc(HWND h, UINT msg, WPARAM w, LPARAM l);

/* variables globales (definitions dans app.c) */
extern HINSTANCE g_hInst;
extern HWND   g_hMain, g_hTab, g_hTree, g_hEdit, g_hSplit, g_hPrompt, g_hPrefs, g_hFind;
extern HWND   g_hMenuBar;
extern HMENU  g_menuPop[MENUBAR_MAX];
extern WCHAR  g_menuTxt[MENUBAR_MAX][64];
extern int    g_nMenuPop, g_menuHot;
extern int    g_menuOpen, g_menuTrack;
extern int    g_menuNext;
extern HACCEL g_hAccel;
extern HHOOK  g_menuHook;
extern BOOK **g_books;
extern int    g_nBooks, g_curBook;
extern NOTE  *g_curNote;
extern WCHAR  g_file[MAX_PATH];
extern BOOL   g_dirty, g_loading, g_treeLock, g_drag, g_promptOk, g_dragTree;
extern NOTE  *g_dragNote, *g_dropNote;
extern int    g_dropMode;
extern int    g_treeWidth;
extern int    g_winX, g_winY, g_winW, g_winH;
extern BOOL   g_winMax;
extern BOOL   g_wordWrap;
extern BOOL   g_autoIndent;
extern int    g_gap;
extern UINT   g_tabHeight;       /* en twips, 0 = police UI */
extern UINT   g_treeRowPad;      /* air vertical des lignes de l'arbre (px) */
extern WCHAR  g_tabFace[LF_FACESIZE];
extern DWORD  g_tabEffects;
extern int    g_loadAppend;      /* doc_load_from : ajouter au document */
extern HBRUSH g_hbrMain;
extern HFONT  g_hTabFont;
extern HWND   g_hPalBtn[10];
extern HWND   g_hPalAdd;
extern COLORREF g_palette[10];
extern int    g_nPalette;
extern COLORREF g_lastInk;
extern UINT   g_noteCounter;
extern COLORREF g_custColors[16];
extern WCHAR  g_promptText[256];
extern WCHAR  g_iniPath[MAX_PATH];
extern WCHAR  g_backupDir[MAX_PATH];
extern WCHAR  g_uiFace[LF_FACESIZE];
extern UINT   g_uiPts;
extern WCHAR  g_mru[MRU_MAX][MAX_PATH];
extern int    g_nMru;
extern HMENU  g_hFileMenu;
extern BOOL   g_dark;
extern int    g_darkMode;
extern UINT   g_autoNotes;
extern UINT   g_autoTree;
extern COLORREF g_editBk;
extern HWND   g_hFontCombo, g_hSizeCombo;
extern HWND   g_hBoldBtn, g_hItalBtn, g_hUndBtn, g_hStrikeBtn;
extern HWND   g_hAlignL, g_hAlignC, g_hAlignR, g_hInkBtn, g_hBkgBtn;
extern HFONT  g_hFontB, g_hFontI, g_hFontU, g_hFontS;
extern BOOL   g_tbBold, g_tbItal, g_tbUnd, g_tbStrike;
extern WORD   g_tbAlign;
extern HFONT  g_hUiFont, g_hUiFontBold;
extern HBRUSH g_hbrTabSel, g_hbrAccent, g_hbrCtl, g_hbrMenu;
extern COLORREF g_accent;
extern WNDPROC g_tabOldProc;
extern BOOL   g_tbSync;
extern COLORREF g_defBk;
extern COLORREF g_defText;
extern WCHAR  g_defFace[LF_FACESIZE];
extern UINT   g_defHeight;          /* en twips, 0 = valeur par defaut */
extern DWORD  g_defEffects;
extern COLORREF g_treeBk, g_treeText;
extern WCHAR  g_treeFace[LF_FACESIZE];
extern UINT   g_treeHeight;         /* en twips, 0 = valeur par defaut */
extern DWORD  g_treeEffects;
extern HFONT  g_hTreeFont;
extern int g_tabDrag;
extern BOOL g_tabDragging;
extern int g_tabDropX;

