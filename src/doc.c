#include "mininote.h"

/* ------------------------------------------------------------------ */

/* Fichiers recents (MRU)                                              */
void mru_save(void)
{
    int i;
    WCHAR k[16];

    for (i = 0; i < MRU_MAX; i++) {
        swprintf(k, 16, L"File%d", i + 1);
        WritePrivateProfileStringW(L"recent", k, i < g_nMru ? g_mru[i] : L"", g_iniPath);
    }
}

void mru_load(void)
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

void mru_add(const WCHAR *path)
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
void mru_remove(int idx)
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
LRESULT CALLBACK mru_menu_hook(int code, WPARAM wp, LPARAM lp)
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

/* Buffers de serialisation                                            */
void ob_put(OUTBUF *ob, const void *data, size_t n)
{
    if (n == 0) return;
    if (ob->len + n > ob->cap) {
        ob->cap = (ob->len + n) * 2 + 4096;
        ob->p = xrealloc(ob->p, ob->cap);
    }
    memcpy(ob->p + ob->len, data, n);
    ob->len += n;
}

void ob_u32(OUTBUF *ob, UINT v)
{
    BYTE b[4];
    b[0] = (BYTE)(v & 0xFF);           b[1] = (BYTE)((v >> 8) & 0xFF);
    b[2] = (BYTE)((v >> 16) & 0xFF);   b[3] = (BYTE)((v >> 24) & 0xFF);
    ob_put(ob, b, 4);
}

int in_u32(INBUF *in, UINT *v)
{
    if (in->len - in->pos < 4) return 0;
    *v = (UINT)in->p[in->pos] | ((UINT)in->p[in->pos + 1] << 8)
       | ((UINT)in->p[in->pos + 2] << 16) | ((UINT)in->p[in->pos + 3] << 24);
    in->pos += 4;
    return 1;
}

int in_bytes(INBUF *in, const BYTE **p, UINT n)
{
    if ((size_t)n > in->len - in->pos) return 0;
    *p = in->p + in->pos;
    in->pos += n;
    return 1;
}

void doc_clear(void)
{
    int i;
    find_reset();
    for (i = 0; i < g_nBooks; i++) book_free(g_books[i]);
    free(g_books);
    g_books = NULL;
    g_nBooks = 0;
    g_curBook = -1;
    g_curNote = NULL;
    g_dirty = FALSE;
}

void doc_new(void)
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

void ser_note(OUTBUF *ob, NOTE *n, UINT parentIdx, UINT *ctr, NOTE *sel, UINT *selIdx)
{
    UINT idx = (*ctr)++;
    UINT utfLen;
    char *utf;
    NOTE *c;

    if (sel && n == sel && selIdx) *selIdx = idx;

    ob_u32(ob, parentIdx);

    utf = wide_to_utf8(n->title, &utfLen);
    ob_u32(ob, utfLen);
    ob_put(ob, utf, utfLen);
    free(utf);

    ob_u32(ob, (UINT)((n->expanded ? 1u : 0u) | (n->hasBg ? 8u : 0u)));
    ob_u32(ob, n->rtfLen);
    ob_put(ob, n->rtf, n->rtfLen);
    ob_u32(ob, (UINT)n->bg);
    ob_u32(ob, (UINT)n->selStart);
    ob_u32(ob, (UINT)n->selEnd);

    for (c = n->firstChild; c; c = c->next) ser_note(ob, c, idx, ctr, sel, selIdx);
}

/* Versionnage illimite : apres chaque sauvegarde, copie horodatee du fichier
 * dans le dossier configure, sinon a cote du fichier (<fichier>.versions/) */
void version_backup(const WCHAR *path)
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

BOOL doc_save_to(const WCHAR *path)
{
    OUTBUF ob;
    FILE *f;
    int i;
    BOOL ok;

    note_capture();
    if (g_curBook >= 0) tree_save_state();

    memset(&ob, 0, sizeof(ob));
    ob_put(&ob, KNT_MAGIC4, 4);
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
        {
            UINT selIdx = NO_PARENT;
            for (n = b->root.firstChild; n; n = n->next)
                ser_note(&ob, n, NO_PARENT, &ctr, b->sel, &selIdx);
            ob_u32(&ob, selIdx);
        }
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

BOOL doc_load_from(const WCHAR *path)
{
    FILE *f = _wfopen(path, L"rb");
    long sz;
    BYTE *data = NULL;
    INBUF in;
    UINT nBooks = 0, i;
    UINT docSet[4];
    BOOL hasSet = FALSE;
    BOOK **books = NULL;
    int nbooks = 0, ok = 1, fmt2 = 0, fmt3 = 0, fmt4 = 0;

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
         memcmp(in.p, KNT_MAGIC3, 4) != 0 && memcmp(in.p, KNT_MAGIC4, 4) != 0))
        goto bad;
    fmt2 = (memcmp(in.p, KNT_MAGIC, 4) != 0);
    fmt3 = (memcmp(in.p, KNT_MAGIC3, 4) == 0 || memcmp(in.p, KNT_MAGIC4, 4) == 0);
    fmt4 = (memcmp(in.p, KNT_MAGIC4, 4) == 0);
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

                if (ok && fmt4) {
                    UINT ss = 0, se = 0;
                    if (!in_u32(&in, &ss) || !in_u32(&in, &se)) ok = 0;
                    else { n->selStart = (LONG)ss; n->selEnd = (LONG)se; }
                }

                if (ok) {
                    if (parentIdx == NO_PARENT) note_link_child(&b->root, n);
                    else note_link_child(arr[parentIdx], n);
                } else {
                    note_free(n);
                }
            }
            if (ok && fmt4) {
                UINT selIdx = NO_PARENT;
                if (!in_u32(&in, &selIdx)) ok = 0;
                else if (selIdx != NO_PARENT) {
                    if (selIdx < noteCount) b->sel = arr[selIdx];
                    else ok = 0;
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
void tab_export(void)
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
    ob_put(&ob, KNT_MAGIC4, 4);
    ob_u32(&ob, 1);
    utf = wide_to_utf8(b->name, &utfLen);
    ob_u32(&ob, utfLen);
    ob_put(&ob, utf, utfLen);
    free(utf);
    cnt = (UINT)note_count(&b->root);
    ob_u32(&ob, cnt);
    {
        UINT selIdx = NO_PARENT;
        for (n = b->root.firstChild; n; n = n->next)
            ser_note(&ob, n, NO_PARENT, &ctr, b->sel, &selIdx);
        ob_u32(&ob, selIdx);
    }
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
void tab_import(void)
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

/* Fichiers (dialogues)                                                */
BOOL confirm_discard(void)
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

BOOL cmd_save_as(void)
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

BOOL cmd_save(void)
{
    if (!g_file[0]) return cmd_save_as();
    return doc_save_to(g_file);
}

void knt_buf_add(KNTBUF *b, const char *s, size_t n)
{
    if (b->len + n + 2 > b->cap) {
        b->cap = (b->len + n + 2) * 2;
        b->p = xrealloc(b->p, b->cap);
    }
    memcpy(b->p + b->len, s, n);
    b->len += n;
}

WCHAR *knt_to_wide(const char *s, size_t len)
{
    int n = MultiByteToWideChar(CP_ACP, 0, s, (int)len, NULL, 0);
    WCHAR *w = xmalloc(((size_t)n + 1) * sizeof(WCHAR));
    MultiByteToWideChar(CP_ACP, 0, s, (int)len, w, n);
    w[n] = 0;
    return w;
}

void knt_flush_rtf(NOTE *n, KNTBUF *buf, int plain)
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

void knt_link_pend(BOOK *bk, NOTE **pend, int *pendLvl,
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

BOOL knt_has_id(const char *p, long n, const char *id)
{
    long i, il = (long)strlen(id);

    if (n > 12) n = 12;
    if (n < il) return FALSE;
    for (i = 0; i + il <= n; i++)
        if (memcmp(p + i, id, (size_t)il) == 0) return TRUE;
    return FALSE;
}

BOOL knt_color(const char *s, size_t len, COLORREF *out)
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

void knt_import(const WCHAR *path)
{
    FILE *f = _wfopen(path, L"rb");
    KNTBUF buf = { NULL, 0, 0 };
    char *data = NULL;
    BOOK *bk = NULL;
    NOTE *cur = NULL, *pend = NULL, *lvl[64];
    int inTree = 0, inRTF = 0, plain = 0, maxLvl = -1;
    int pendLvl = 0;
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

void cmd_import(void)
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

BOOL doc_open_path(const WCHAR *path)
{
    int n = lstrlenW(path);

    if (n > 4 && lstrcmpiW(path + n - 4, L".knt") == 0) {
        knt_import(path);
        return TRUE;
    }
    return doc_load_from(path);
}

void cmd_open(void)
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

