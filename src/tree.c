#include "mininote.h"

/* ------------------------------------------------------------------ */

/* Notes : operations sur l'arbre en memoire                           */
NOTE *note_new(const WCHAR *title)
{
    NOTE *n = xmalloc(sizeof(NOTE));
    memset(n, 0, sizeof(NOTE));
    n->title = xwcsdup(title);
    return n;
}

void note_free(NOTE *n)
{
    NOTE *c = n->firstChild, *next;
    while (c) { next = c->next; note_free(c); c = next; }
    free(n->title);
    free(n->rtf);
    free(n);
}

void note_link_child(NOTE *parent, NOTE *n)
{
    n->parent = parent;
    n->prev = parent->lastChild;
    if (parent->lastChild) parent->lastChild->next = n;
    else parent->firstChild = n;
    parent->lastChild = n;
}

void note_link_before(NOTE *at, NOTE *n)
{
    n->parent = at->parent;
    n->next = at;
    n->prev = at->prev;
    if (at->prev) at->prev->next = n;
    else if (at->parent) at->parent->firstChild = n;
    at->prev = n;
}

void note_link_after(NOTE *at, NOTE *n)
{
    n->parent = at->parent;
    n->prev = at;
    n->next = at->next;
    if (at->next) at->next->prev = n;
    else if (at->parent) at->parent->lastChild = n;
    at->next = n;
}

void note_unlink(NOTE *n)
{
    NOTE *p = n->parent;
    if (n->prev) n->prev->next = n->next; else if (p) p->firstChild = n->next;
    if (n->next) n->next->prev = n->prev; else if (p) p->lastChild = n->prev;
    n->parent = n->prev = n->next = NULL;
}

int note_count(const NOTE *n)
{
    int c = 0;
    for (n = n->firstChild; n; n = n->next) c += 1 + note_count(n);
    return c;
}

BOOL note_in_subtree(const NOTE *n, const NOTE *cand)
{
    while (cand) { if (cand == n) return TRUE; cand = cand->parent; }
    return FALSE;
}

/* ------------------------------------------------------------------ */

/* Carnets (onglets)                                                   */
BOOK *book_new(const WCHAR *name)
{
    BOOK *b = xmalloc(sizeof(BOOK));
    memset(b, 0, sizeof(BOOK));
    b->name = xwcsdup(name);
    b->treeBk = g_treeBk;
    b->treeText = g_treeText;
    return b;
}

void book_free(BOOK *b)
{
    NOTE *c = b->root.firstChild, *next;
    while (c) { next = c->next; note_free(c); c = next; }
    free(b->name);
    free(b);
}

BOOK *cur_book(void)
{
    return (g_curBook >= 0 && g_curBook < g_nBooks) ? g_books[g_curBook] : NULL;
}

/* Ajuste les couleurs d'arbre : globals + onglet courant */
void tree_colors_set(COLORREF bk, COLORREF tx)
{
    BOOK *b = cur_book();

    g_treeBk = bk;
    g_treeText = tx;
    if (b) { b->treeBk = bk; b->treeText = tx; }
}

/* ------------------------------------------------------------------ */

/* Flux RTF (stream in / out du RichEdit)                              */
DWORD CALLBACK stream_out_cb(DWORD_PTR cookie, LPBYTE p, LONG cb, LONG *pcb)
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

DWORD CALLBACK stream_in_cb(DWORD_PTR cookie, LPBYTE p, LONG cb, LONG *pcb)
{
    INBUF *b = (INBUF *)cookie;
    LONG n = (cb < (LONG)(b->len - b->pos)) ? cb : (LONG)(b->len - b->pos);
    if (n > 0) { memcpy(p, b->p + b->pos, (size_t)n); b->pos += (size_t)n; }
    *pcb = n;
    return 0;
}

/* Sauvegarde le contenu de l'editeur dans la note courante. */
void note_capture(void)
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
void note_show(NOTE *n)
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
    SendMessageW(g_hEdit, EM_SETBKGNDCOLOR, 0,
        (n && n->hasBg) ? n->bg : g_defBk);
    wrap_apply();   /* le chargement RTF peut reinitialiser la mise en page */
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
void tree_insert(NOTE *n, HTREEITEM hParent)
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

void tree_save_state_rec(NOTE *n)
{
    for (; n; n = n->next) {
        if (n->hItem)
            n->expanded = (TreeView_GetItemState(g_hTree, n->hItem, TVIS_EXPANDED) & TVIS_EXPANDED) != 0;
        tree_save_state_rec(n->firstChild);
    }
}

void tree_save_state(void)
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

void tree_rebuild(void)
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

NOTE *tree_note_from_item(HTREEITEM hItem)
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

/* Commandes : onglets                                                 */
void tab_add(void)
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

void tab_rename(void)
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
void tab_switch(int dir)
{
    int i = TabCtrl_GetCurSel(g_hTab);

    if (!g_hTab || g_nBooks <= 1 || i < 0) return;
    tree_save_state();
    i = (i + dir + g_nBooks) % g_nBooks;
    TabCtrl_SetCurSel(g_hTab, i);
    g_curBook = i;
    tree_rebuild();
}

void tab_delete(void)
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

    find_reset();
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

void tab_context_menu(void)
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
int tab_insert_index(int x)
{
    RECT r;
    int i;

    for (i = 0; i < g_nBooks; i++) {
        TabCtrl_GetItemRect(g_hTab, i, &r);
        if (x < (r.left + r.right) / 2) return i;
    }
    return g_nBooks;
}

int tab_insert_x(int x)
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

void tab_drag_paint(HWND h)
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

void tab_drop(int from, int x)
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
void note_add(BOOL asChild)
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
void note_move(int dir)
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

void note_rename(void)
{
    NOTE *n = g_curNote;
    if (n && n->hItem) {
        SetFocus(g_hTree);
        TreeView_EditLabel(g_hTree, n->hItem);
    }
}

void note_delete(void)
{
    BOOK *b = cur_book();
    NOTE *n = g_curNote;
    HTREEITEM h;

    if (!b || !n) return;
    if (MessageBoxW(g_hMain, L"Supprimer cette note et toutes ses sous-notes ?",
        APP_NAME, MB_YESNO | MB_ICONQUESTION) != IDYES) return;

    find_reset();
    if (b->sel && note_in_subtree(n, b->sel)) b->sel = NULL;
    g_curNote = NULL;

    note_unlink(n);
    g_treeLock = TRUE;
    TreeView_DeleteItem(g_hTree, n->hItem);
    g_treeLock = FALSE;
    note_free(n);

    h = TreeView_GetSelection(g_hTree);
    if (!h) h = TreeView_GetRoot(g_hTree);
    if (h) {
        NOTE *next = tree_note_from_item(h);
        if (next) {
            TreeView_SelectItem(g_hTree, h);
            note_show(next);
        } else {
            note_show(NULL);
        }
    } else {
        note_show(NULL);
    }

    g_dirty = TRUE;
    update_title();
}

void tree_context_menu(void)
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

