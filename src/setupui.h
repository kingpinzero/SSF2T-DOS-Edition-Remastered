/*
 * setupui.h - the installer window: one page drawn with GDI in the style of the game.
 *   1. the user's copy of the game: a disc image or a folder with the game installed (also dragged onto the window)
 *   2. the official patches: the game must end up at version 1.6, otherwise the installer does not finish
 *   3. options: a shortcut on the desktop
 * The work itself is setup_worker() (setup.h). When an installed game is not at 1.6 the loader opens this window
 * at start ("upgrade"): only the patches are applied again.
 * Included by setup.h.
 */
#include <shellapi.h>

#define TX(it, en, pt, es) (g_lang == L_IT ? (it) : g_lang == L_PT ? (pt) : g_lang == L_ES ? (es) : (en))

enum { UI_EDIT, UI_RUN, UI_DONE, UI_FAIL };
static struct {
    HWND wnd; int w, h, mx, my, hot, state, shortcut, upgrade, src_ok, logo;
    char base[MAX_PATH], info[600], err[600], cur_ver[64];
    HFONT f_title, f_sub, f_head, f_body, f_small, f_big;
    SETUPJOB job; HANDLE th;
    RECT btn[24]; int nbtn, btn_id[24];
    char ex[4][MAX_PATH];   /* box front, box back, disc, manual: copied into extra */
    char dest[MAX_PATH];    /* where the game goes (default: next to this ssf2t.exe) */
} U;

enum { B_IMAGE = 1, B_FOLDER, B_PATCH, B_OPEN_PATCHES, B_WIKI, B_SHORTCUT, B_INSTALL, B_PLAY, B_CLOSE, B_BACK, B_EX0, B_EX1, B_EX2, B_EX3, B_MOBY, B_LBOX, B_DEST };

/* ---------------------------------------------------------------- fonts (the menu's, from the resources) */
static void ui_fonts(void)
{
    HMODULE m = GetModuleHandleA(NULL);
    for (int id = 101; id <= 102; id++) {
        HRSRC r = FindResourceA(m, MAKEINTRESOURCEA(id), (LPCSTR)RT_RCDATA);
        if (!r) continue;
        DWORD n = 0; HGLOBAL g = LoadResource(m, r);
        if (g) AddFontMemResourceEx(LockResource(g), SizeofResource(m, r), NULL, &n);
    }
    #define MKF(h, w, face) CreateFontW(-(h), 0, 0, 0, w, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, face)
    U.f_title = MKF(50, FW_NORMAL, L"Anton");
    U.f_big = MKF(30, FW_NORMAL, L"Anton");
    U.f_head = MKF(25, FW_NORMAL, L"Anton");
    U.f_sub = MKF(22, FW_SEMIBOLD, L"Barlow Semi Condensed SemiBold");
    U.f_body = MKF(19, FW_SEMIBOLD, L"Barlow Semi Condensed SemiBold");
    U.f_small = MKF(16, FW_SEMIBOLD, L"Barlow Semi Condensed SemiBold");
}

/* ---------------------------------------------------------------- drawing helpers */
#define COL_GOLD   RGB(240, 186, 52)
#define COL_GOLD_D RGB(150, 118, 50)
#define COL_TEXT   RGB(236, 232, 220)
#define COL_DIM    RGB(150, 150, 165)
#define COL_RED    RGB(222, 46, 34)
#define COL_OK     RGB(140, 214, 120)
#define COL_ERR    RGB(255, 112, 90)
static HDC D;
static void fillr(int x, int y, int w, int h, COLORREF c) { RECT r = { x, y, x + w, y + h }; HBRUSH b = CreateSolidBrush(c); FillRect(D, &r, b); DeleteObject(b); }
static void boxr(int x, int y, int w, int h, COLORREF c, int t) { fillr(x, y, w, t, c); fillr(x, y + h - t, w, t, c); fillr(x, y, t, h, c); fillr(x + w - t, y, t, h, c); }
static int textw(HFONT f, const char *s) { SelectObject(D, f); SIZE z; WCHAR *w = W(s); GetTextExtentPoint32W(D, w, (int)wcslen(w), &z); return z.cx; }
static void textat(HFONT f, int x, int y, const char *s, COLORREF c) { SelectObject(D, f); SetTextColor(D, c); WCHAR *w = W(s); TextOutW(D, x, y, w, (int)wcslen(w)); }
static void textbox(HFONT f, int x, int y, int w, int h, const char *s, COLORREF c, UINT fl)
{
    SelectObject(D, f); SetTextColor(D, c); RECT r = { x, y, x + w, y + h };
    DrawTextW(D, W(s), -1, &r, fl | DT_NOPREFIX);
}
static int button(int id, int x, int y, int w, int h, const char *label, int enabled, int big)
{
    int over = enabled && U.hot == id;
    fillr(x, y, w, h, !enabled ? RGB(28, 30, 44) : over ? RGB(150, 30, 22) : big ? RGB(118, 22, 16) : RGB(30, 40, 92));
    boxr(x, y, w, h, enabled ? COL_GOLD : COL_GOLD_D, big ? 2 : 1);
    textbox(big ? U.f_big : U.f_body, x, y, w, h, label, enabled ? (big ? RGB(255, 226, 120) : COL_TEXT) : COL_DIM, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    if (enabled && U.nbtn < 24) { SetRect(&U.btn[U.nbtn], x, y, x + w, y + h); U.btn_id[U.nbtn++] = id; }
    return 0;
}
static void field(int x, int y, int w, int h, const char *value, const char *placeholder)
{
    fillr(x, y, w, h, RGB(8, 10, 26)); boxr(x, y, w, h, COL_GOLD_D, 1);
    int v = value && value[0];
    textbox(U.f_small, x + 10, y, w - 20, h, v ? value : placeholder, v ? COL_TEXT : COL_DIM,
            DT_VCENTER | DT_SINGLELINE | (v ? DT_PATH_ELLIPSIS : DT_END_ELLIPSIS));
}
static void header(int x, int y, const char *num, const char *label)
{
    textat(U.f_head, x, y, num, COL_RED);
    textat(U.f_head, x + 26, y, label, COL_GOLD);
}

/* background: deep blue to black with diagonal speed lines and a red glow at the bottom */
static void ui_background(void)
{
    BITMAPINFO bi = { { sizeof bi.bmiHeader, U.w, -U.h, 1, 32, BI_RGB } };
    uint32_t *px = malloc((size_t)U.w * U.h * 4);
    for (int y = 0; y < U.h; y++) for (int x = 0; x < U.w; x++) {
        float fy = (float)y / U.h, fx = (float)x / U.w;
        float v = 1.0f - 0.7f * ((fx - 0.5f) * (fx - 0.5f) + (fy - 0.35f) * (fy - 0.35f));
        float r = 8 * v, g = 12 * v, b = (52 - 34 * fy) * v;
        int d = (x + 2 * y) % 46;
        if (d < 2 && fy < 0.27f) { r += 10; g += 14; b += 30; }                /* speed lines behind the title */
        if (fy > 0.82f) { float e = (fy - 0.82f) * 5.5f; r += 90 * e; g += 14 * e; }
        px[y * U.w + x] = (uint32_t)(r > 255 ? 255 : r) << 16 | (uint32_t)(g > 255 ? 255 : g) << 8 | (uint32_t)(b < 0 ? 0 : b);
    }
    {   /* the logo (resource 103: width, height, BGRA) at the top */
        HMODULE m = GetModuleHandleA(NULL); HRSRC r = FindResourceA(m, MAKEINTRESOURCEA(103), (LPCSTR)RT_RCDATA);
        const uint32_t *lg_ = r ? LockResource(LoadResource(m, r)) : NULL;
        if (lg_) {
            int lw = lg_[0], lh = lg_[1], ox = (U.w - lw) / 2, oy = 22; const uint8_t *s = (const uint8_t *)(lg_ + 2);
            for (int y = 0; y < lh && oy + y < U.h; y++) for (int x = 0; x < lw; x++) {
                const uint8_t *c = s + ((size_t)y * lw + x) * 4; int a = c[3]; if (!a) continue;
                uint32_t *d = &px[(oy + y) * U.w + ox + x];
                int db = *d & 255, dg = *d >> 8 & 255, dr = *d >> 16 & 255;
                *d = (uint32_t)((c[2] * a + dr * (255 - a)) / 255) << 16 | (uint32_t)((c[1] * a + dg * (255 - a)) / 255) << 8 | (c[0] * a + db * (255 - a)) / 255;
            }
            U.logo = 1;
        }
    }
    SetDIBitsToDevice(D, 0, 0, U.w, U.h, 0, 0, 0, U.h, px, &bi, DIB_RGB_COLORS);
    free(px);
}

/* ---------------------------------------------------------------- state */
static int patch_files(char *list, size_t n)   /* the files in the patches folder, for the window */
{
    char pat[MAX_PATH]; snprintf(pat, MAX_PATH, "%s\\patches\\*", U.base);
    WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA(pat, &fd); int k = 0;
    list[0] = 0;
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        if (k++ && strlen(list) + 3 < n) strcat(list, ",  ");
        strncat(list, fd.cFileName, n - strlen(list) - 1);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return k;
}
static void set_source(const char *p)
{
    DWORD a = GetFileAttributesA(p);
    U.job.image[0] = U.job.folder[0] = 0; U.err[0] = U.info[0] = 0; U.src_ok = 0;
    if (a == INVALID_FILE_ATTRIBUTES) { snprintf(U.err, sizeof U.err, T(S_E_OPEN), p); return; }
    if (a & FILE_ATTRIBUTE_DIRECTORY) {
        char e[MAX_PATH]; snprintf(e, MAX_PATH, "%s\\SF2TURBO.EXE", p);
        if (GetFileAttributesA(e) == INVALID_FILE_ATTRIBUTES) {
            if (find_image_in(p, U.job.image)) { U.src_ok = 1; return; }   /* a folder with the disc image inside */
            snprintf(U.err, sizeof U.err, "%s", TX("Questa cartella non contiene SF2TURBO.EXE n\xc3\xa9 un'immagine del disco.",
                     "This folder has neither SF2TURBO.EXE nor a disc image.", "Esta pasta n\xc3\xa3o tem SF2TURBO.EXE nem uma imagem de disco.",
                     "Esta carpeta no tiene SF2TURBO.EXE ni una imagen de disco."));
            return;
        }
        snprintf(U.job.folder, MAX_PATH, "%s", p);
        snprintf(U.info, sizeof U.info, "%s", TX("Gioco gi\xc3\xa0 installato: la musica arriva dall'immagine del disco, se la scegli anche.",
                 "Installed game: the music comes from the disc image, if you choose it too.",
                 "Jogo j\xc3\xa1 instalado: a m\xc3\xbasica vem da imagem do disco, se voc\xc3\xaa a escolher tamb\xc3\xa9m.",
                 "Juego ya instalado: la m\xc3\xbasica viene de la imagen del disco, si tambi\xc3\xa9n la eliges."));
    } else snprintf(U.job.image, MAX_PATH, "%s", p);
    U.src_ok = 1;
}
static void on_drop(const char *p)
{
    const char *e = strrchr(p, '.');
    if (e && (!_stricmp(e, ".zip") || !_stricmp(e, ".7z") || !_stricmp(e, ".rtp") || (!_stricmp(e, ".exe") && !strstr(p, "SF2TURBO")))) {
        char d[MAX_PATH], t[MAX_PATH]; snprintf(d, MAX_PATH, "%s\\patches", U.base); mkdirs(d);
        const char *n = strrchr(p, '\\'); snprintf(t, MAX_PATH, "%s\\%s", d, n ? n + 1 : p);
        CopyFileA(p, t, FALSE);
        return;
    }
    if (U.job.folder[0] && GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES && !(GetFileAttributesA(p) & FILE_ATTRIBUTE_DIRECTORY))
        snprintf(U.job.image, MAX_PATH, "%s", p);   /* folder chosen first, then the image for the music */
    else set_source(p);
}
static int pick_patch(char *out)
{
    WCHAR file[MAX_PATH] = L"";
    OPENFILENAMEW o = { sizeof o };
    o.lpstrFilter = L"Patch (*.zip;*.7z;*.exe;*.rtp)\0*.zip;*.7z;*.exe;*.rtp\0*.*\0*.*\0";
    o.lpstrFile = file; o.nMaxFile = MAX_PATH; o.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameW(&o)) return 0;
    WideCharToMultiByte(CP_ACP, 0, file, -1, out, MAX_PATH, NULL, NULL);
    return 1;
}

/* a shortcut to ssf2t.exe on the desktop */
static int make_shortcut(void)
{
    WCHAR exe[MAX_PATH], dir[MAX_PATH], lnk[MAX_PATH];
    MultiByteToWideChar(CP_ACP, 0, U.dest, -1, dir, MAX_PATH);
    swprintf(exe, MAX_PATH, L"%ls\\ssf2t.exe", dir);
    if (FAILED(SHGetFolderPathW(NULL, CSIDL_DESKTOPDIRECTORY, NULL, 0, lnk))) return 0;
    wcscat(lnk, L"\\SSF2T DOS Edition Remastered.lnk");
    IShellLinkW *sl = NULL; IPersistFile *pf = NULL; int ok = 0;
    HRESULT co = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);   /* (the worker thread) */
    if (SUCCEEDED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&sl))) {
        sl->lpVtbl->SetPath(sl, exe);
        sl->lpVtbl->SetWorkingDirectory(sl, dir);
        sl->lpVtbl->SetIconLocation(sl, exe, 0);
        sl->lpVtbl->SetDescription(sl, L"Super Street Fighter II Turbo - DOS Edition Remastered");
        if (SUCCEEDED(sl->lpVtbl->QueryInterface(sl, &IID_IPersistFile, (void **)&pf))) {
            ok = SUCCEEDED(pf->lpVtbl->Save(pf, lnk, TRUE));
            pf->lpVtbl->Release(pf);
        }
        sl->lpVtbl->Release(sl);
    }
    if (SUCCEEDED(co)) CoUninitialize();
    lg("setup: desktop shortcut %s", ok ? "created" : "NOT created");
    return ok;
}

static const char *ex_label(int k)
{
    switch (k) {
    case 0: return TX("Copertina fronte", "Front cover", "Capa", "Portada");
    case 1: return TX("Copertina retro", "Back cover", "Contracapa", "Contraportada");
    case 2: return TX("Disco", "Disc", "Disco", "Disco");
    default: return TX("Manuale", "Manual", "Manual", "Manual");
    }
}
/* the chosen box, disc and manual into extra, with names that give the order and the caption of the F1 menu */
static void ex_copy(void)
{
    char d[MAX_PATH]; snprintf(d, MAX_PATH, "%s\\extra", U.dest);
    for (int k = 0; k < 4; k++) {
        if (!U.ex[k][0]) continue;
        mkdirs(d);
        char nm[80], t[MAX_PATH]; snprintf(nm, sizeof nm, "%s_%s", k == 3 ? "10" : k == 0 ? "01" : k == 1 ? "02" : "03", ex_label(k));
        for (char *c = nm; *c; c++) if (*c == ' ') *c = '_';
        const char *e = strrchr(U.ex[k], '.'); if (!e) e = ".jpg";
        if (!_stricmp(e, ".pdf")) lg("setup: manual %s, %d pages", U.ex[k], pdf_extract_jpegs(U.ex[k], d, nm));
        else { snprintf(t, MAX_PATH, "%s\\%s%s", d, nm, e); CopyFileA(U.ex[k], t, FALSE); lg("setup: %s -> %s", U.ex[k], t); }
    }
}
static int pick_ex(int k, char *out)
{
    WCHAR file[MAX_PATH] = L"";
    OPENFILENAMEW o = { sizeof o };
    o.lpstrFilter = k == 3 ? L"PDF, PNG, JPG\0*.pdf;*.png;*.jpg;*.jpeg\0*.*\0*.*\0" : L"PNG, JPG\0*.png;*.jpg;*.jpeg;*.bmp\0*.*\0*.*\0";
    o.lpstrFile = file; o.nMaxFile = MAX_PATH; o.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    WCHAR title[64]; MultiByteToWideChar(CP_UTF8, 0, ex_label(k), -1, title, 64); o.lpstrTitle = title;
    if (!GetOpenFileNameW(&o)) return 0;
    WideCharToMultiByte(CP_ACP, 0, file, -1, out, MAX_PATH, NULL, NULL);
    return 1;
}

/* the files of one folder (not its subfolders) into another */
static void copy_files(const char *from, const char *to)
{
    char pat[MAX_PATH]; snprintf(pat, MAX_PATH, "%s\\*", from);
    WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    mkdirs(to);
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        char a[MAX_PATH], b[MAX_PATH]; snprintf(a, MAX_PATH, "%s\\%s", from, fd.cFileName); snprintf(b, MAX_PATH, "%s\\%s", to, fd.cFileName);
        CopyFileA(a, b, FALSE);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}
/* another destination: the program, its documents, the example artwork and the patches go there first */
static int install_program(void)
{
    if (!_stricmp(U.dest, U.base)) return 1;
    if (!mkdirs(U.dest) && GetFileAttributesA(U.dest) == INVALID_FILE_ATTRIBUTES) return 0;
    char me[MAX_PATH], t[MAX_PATH], a[MAX_PATH], b[MAX_PATH];
    GetModuleFileNameA(NULL, me, MAX_PATH);
    snprintf(t, MAX_PATH, "%s\\ssf2t.exe", U.dest);
    if (!CopyFileA(me, t, FALSE)) return 0;
    static const char *docs[] = { "README.md", "README.it.md", "LICENSE", "THIRD_PARTY.md", "CHANGELOG.md" };
    for (int i = 0; i < 5; i++) { snprintf(a, MAX_PATH, "%s\\%s", U.base, docs[i]); snprintf(b, MAX_PATH, "%s\\%s", U.dest, docs[i]); CopyFileA(a, b, FALSE); }
    static const char *dirs[] = { "artwork", "patches", "mods", "disc\\DOS", "disc\\3DO" };
    for (int i = 0; i < 5; i++) { snprintf(a, MAX_PATH, "%s\\%s", U.base, dirs[i]); snprintf(b, MAX_PATH, "%s\\%s", U.dest, dirs[i]); copy_files(a, b); }
    lg("setup: program copied to %s", U.dest);
    return 1;
}

static DWORD WINAPI ui_worker(LPVOID p)
{
    (void)p;
    SETUPJOB *j = &U.job;
    if (!install_program()) {
        j->ok = 0;
        snprintf(j->err, sizeof j->err, TX("Non riesco a scrivere in %s: scegli un'altra cartella.", "Cannot write to %s: choose another folder.",
                 "N\xc3\xa3o consigo gravar em %s: escolha outra pasta.", "No puedo escribir en %s: elige otra carpeta."), U.dest);
        U.state = UI_FAIL; PostMessageA(U.wnd, WM_APP, 0, 0);
        return 0;
    }
    strcpy(j->base, U.dest);
    if (U.upgrade) {   /* game already here: only the patches */
        char game[MAX_PATH]; snprintf(game, MAX_PATH, "%s\\game", j->base);
        setup_status("%s", T(S_SETUP_STEP_PATCH)); g_setup_prog = 0.5f;
        j->patches = patches_apply(j->base, game);
        j->ok = game_version(j->base, j->ver) != NULL;
        if (!j->ok) snprintf(j->err, sizeof j->err, T(S_E_NOGAME), "SF2TURBO.EXE");
    } else setup_worker(j);
    if (j->ok) snprintf(U.cur_ver, sizeof U.cur_ver, "%s", j->ver);
    if (j->ok && strncmp(j->ver, "1.6", 3)) {   /* the remaster supports 1.6 only */
        j->ok = 0;
        snprintf(j->err, sizeof j->err, TX(
            "Il gioco \xc3\xa8 alla versione %s, ma serve la 1.6. Aggiungi le patch ufficiali (1.5 e 1.6, si trovano gratis su PCGamingWiki) e premi di nuovo Installa.",
            "The game is at version %s, but 1.6 is needed. Add the official patches (1.5 and 1.6, free on PCGamingWiki) and press Install again.",
            "O jogo est\xc3\xa1 na vers\xc3\xa3o %s, mas \xc3\xa9 necess\xc3\xa1ria a 1.6. Adicione os patches oficiais (1.5 e 1.6, gr\xc3\xa1tis no PCGamingWiki) e pressione Instalar de novo.",
            "El juego est\xc3\xa1 en la versi\xc3\xb3n %s, pero hace falta la 1.6. A\xc3\xb1" "ade los parches oficiales (1.5 y 1.6, gratis en PCGamingWiki) y pulsa Instalar otra vez."), j->ver);
        U.upgrade = 1;   /* the game files are there now: next time only the patches */
    }
    if (j->ok) ex_copy();
    if (j->ok && U.shortcut) make_shortcut();
    g_setup_prog = 1;
    U.state = j->ok ? UI_DONE : UI_FAIL;
    lg("setup %s: %s", j->ok ? "OK" : "FAILED", j->ok ? j->ver : j->err);
    PostMessageA(U.wnd, WM_APP, 0, 0);
    return 0;
}

/* ---------------------------------------------------------------- the page */
static void ui_draw(void)
{
    U.nbtn = 0;
    ui_background();
    SetBkMode(D, TRANSPARENT);
    boxr(12, 12, U.w - 24, U.h - 24, COL_GOLD, 2);
    boxr(18, 18, U.w - 36, U.h - 36, RGB(120, 24, 18), 1);
    /* title: the logo (drawn with the background), or text without it */
    if (!U.logo) {
        const char *t1 = "SUPER STREET FIGHTER II", *t2 = "TURBO";
        int w1 = textw(U.f_title, t1), w2 = textw(U.f_title, t2), tx = (U.w - (w1 + 16 + w2)) / 2;
        textat(U.f_title, tx + 3, 56 + 3, t1, RGB(110, 20, 10)); textat(U.f_title, tx, 56, t1, RGB(255, 214, 60));
        textat(U.f_title, tx + w1 + 16 + 3, 56 + 3, t2, RGB(40, 0, 0)); textat(U.f_title, tx + w1 + 16, 56, t2, COL_RED);
    }
    const char *sub = TX("installazione", "setup", "instala\xc3\xa7\xc3\xa3o", "instalaci\xc3\xb3n");
    textat(U.f_small, (U.w - textw(U.f_small, sub)) / 2, 148, sub, COL_DIM);

    int edit = U.state == UI_EDIT, x0 = 48, fw = U.w - 96, y;
    /* 1: the game */
    y = 174;
    header(x0, y, "1", TX("La tua copia del gioco", "Your copy of the game", "A sua c\xc3\xb3pia do jogo", "Tu copia del juego"));
    if (U.upgrade) {
        char m[300]; snprintf(m, sizeof m, TX("Gi\xc3\xa0 installato in questa cartella (versione %s).", "Already installed in this folder (version %s).",
                                              "J\xc3\xa1 instalado nesta pasta (vers\xc3\xa3o %s).", "Ya instalado en esta carpeta (versi\xc3\xb3n %s)."), U.cur_ver);
        textat(U.f_body, x0 + 2, y + 40, m, COL_OK);
    } else {
        const char *v = U.job.folder[0] ? U.job.folder : U.job.image;
        field(x0, y + 38, fw - 336, 36, v, TX("trascina qui l'immagine del CD o la cartella del gioco",
              "drag here the CD image or the game folder",
              "arraste aqui a imagem do CD ou a pasta do jogo",
              "arrastra aqu\xc3\xad la imagen del CD o la carpeta del juego"));
        button(B_IMAGE, x0 + fw - 326, y + 38, 160, 36, TX("Immagine CD...", "CD image...", "Imagem do CD...", "Imagen del CD..."), edit, 0);
        button(B_FOLDER, x0 + fw - 158, y + 38, 158, 36, TX("Cartella...", "Folder...", "Pasta...", "Carpeta..."), edit, 0);
        if (U.err[0]) textbox(U.f_small, x0 + 2, y + 80, fw, 20, U.err, COL_ERR, DT_SINGLELINE | DT_END_ELLIPSIS);
        else if (U.job.folder[0] && U.job.image[0]) textbox(U.f_small, x0 + 2, y + 80, fw, 20, U.job.image, COL_OK, DT_SINGLELINE | DT_PATH_ELLIPSIS);
        else if (U.info[0]) textbox(U.f_small, x0 + 2, y + 80, fw, 20, U.info, COL_DIM, DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    /* 2: the patches */
    y = 288;
    header(x0, y, "2", TX("Patch ufficiali (obbligatorie: versione 1.6)", "Official patches (required: version 1.6)",
                          "Patches oficiais (obrigat\xc3\xb3rios: vers\xc3\xa3o 1.6)", "Parches oficiales (obligatorios: versi\xc3\xb3n 1.6)"));
    char list[700]; int np = patch_files(list, sizeof list);
    field(x0, y + 38, fw - 336, 36, list, TX("nessuna patch: trascina qui ssf2t.zip (1.5) e SF2TUSC6.ZIP (1.6)",
          "no patches: drag here ssf2t.zip (1.5) and SF2TUSC6.ZIP (1.6)",
          "nenhum patch: arraste aqui ssf2t.zip (1.5) e SF2TUSC6.ZIP (1.6)",
          "ning\xc3\xban parche: arrastra aqu\xc3\xad ssf2t.zip (1.5) y SF2TUSC6.ZIP (1.6)"));
    button(B_PATCH, x0 + fw - 326, y + 38, 160, 36, TX("Aggiungi...", "Add...", "Adicionar...", "A\xc3\xb1" "adir..."), edit, 0);
    button(B_OPEN_PATCHES, x0 + fw - 158, y + 38, 158, 36, TX("Apri cartella", "Open folder", "Abrir pasta", "Abrir carpeta"), 1, 0);
    {
        const char *hint = TX("Gratis su PCGamingWiki. Il setup le applica da solo, nell'ordine giusto.",
                              "Free on PCGamingWiki. The setup applies them by itself, in the right order.",
                              "Gr\xc3\xa1tis no PCGamingWiki. O setup os aplica sozinho, na ordem certa.",
                              "Gratis en PCGamingWiki. El setup los aplica solo, en el orden correcto.");
        textbox(U.f_small, x0 + 2, y + 80, fw - 170, 20, hint, np ? COL_DIM : COL_GOLD, DT_SINGLELINE | DT_END_ELLIPSIS);
        int over = U.hot == B_WIKI;
        textat(U.f_small, x0 + fw - 150, y + 80, "PCGamingWiki", over ? RGB(255, 230, 140) : COL_GOLD);
        if (U.nbtn < 24) { SetRect(&U.btn[U.nbtn], x0 + fw - 150, y + 78, x0 + fw, y + 100); U.btn_id[U.nbtn++] = B_WIKI; }
    }

    /* 3: options */
    y = 402;
    header(x0, y, "3", TX("Opzioni", "Options", "Op\xc3\xa7\xc3\xb5" "es", "Opciones"));
    if (!U.upgrade) {
        textat(U.f_body, x0, y + 44, TX("Installa in:", "Install to:", "Instalar em:", "Instalar en:"), COL_TEXT);
        int lw = textw(U.f_body, TX("Installa in:", "Install to:", "Instalar em:", "Instalar en:")) + 14;
        field(x0 + lw, y + 38, fw - lw - 168, 36, U.dest, "");
        button(B_DEST, x0 + fw - 158, y + 38, 158, 36, TX("Sfoglia...", "Browse...", "Procurar...", "Examinar..."), edit, 0);
        y += 46;
    }
    {
        int cx = x0, cy = y + 40, over = edit && U.hot == B_SHORTCUT;
        fillr(cx, cy, 22, 22, RGB(8, 10, 26)); boxr(cx, cy, 22, 22, edit ? COL_GOLD : COL_GOLD_D, 1);
        if (U.shortcut) fillr(cx + 5, cy + 5, 12, 12, COL_RED);
        const char *l = TX("Crea un collegamento sul desktop", "Create a desktop shortcut", "Criar um atalho na \xc3\xa1rea de trabalho", "Crear un acceso directo en el escritorio");
        textat(U.f_body, cx + 32, cy, l, over ? RGB(255, 240, 200) : COL_TEXT);
        if (edit && U.nbtn < 24) { SetRect(&U.btn[U.nbtn], cx, cy, cx + 40 + textw(U.f_body, l), cy + 24); U.btn_id[U.nbtn++] = B_SHORTCUT; }
    }

    /* 4: box, disc and manual */
    y = U.upgrade ? 486 : 532;
    header(x0, y, "4", TX("Copertina, disco e manuale (facoltativo)", "Box, disc and manual (optional)", "Caixa, disco e manual (opcional)", "Caja, disco y manual (opcional)"));
    {
        int bw = (fw - 30) / 4;
        for (int k = 0; k < 4; k++) {
            int bx = x0 + k * (bw + 10);
            button(B_EX0 + k, bx, y + 38, bw, 36, ex_label(k), edit, 0);
            if (U.ex[k][0]) fillr(bx + 8, y + 38 + 14, 8, 8, COL_OK);
        }
        char st[900] = "";
        for (int k = 0; k < 4; k++) if (U.ex[k][0]) {
            const char *b = strrchr(U.ex[k], '\\'); b = b ? b + 1 : U.ex[k];
            snprintf(st + strlen(st), sizeof st - strlen(st), "%s%s: %s", st[0] ? "    " : "", ex_label(k), b);
        }
        button(B_MOBY, x0, y + 82, 150, 32, "MobyGames", 1, 0);
        button(B_LBOX, x0 + 160, y + 82, 150, 32, "LaunchBox", 1, 0);
        textbox(U.f_small, x0 + 326, y + 80, fw - 326, 38, st[0] ? st : TX(
            "Clic destro sull'immagine, \"Salva immagine con nome\". Manuale: PDF o immagini, anche di un'altra versione. Un altro clic su un pulsante toglie la scelta.",
            "Right click on the picture, \"Save image as\". Manual: PDF or pictures, even of another version. Another click on a button removes the choice.",
            "Clique direito na imagem, \"Salvar imagem como\". Manual: PDF ou imagens, mesmo de outra vers\xc3\xa3o. Outro clique num bot\xc3\xa3o tira a escolha.",
            "Clic derecho en la imagen, \"Guardar imagen como\". Manual: PDF o im\xc3\xa1genes, aunque sea de otra versi\xc3\xb3n. Otro clic en un bot\xc3\xb3n quita la elecci\xc3\xb3n."),
            st[0] ? COL_OK : COL_DIM, DT_WORDBREAK | DT_END_ELLIPSIS);
    }

    /* bottom */
    int by = U.h - 118;
    if (U.state == UI_EDIT) {
        button(B_INSTALL, U.w / 2 - 150, by + 10, 300, 58, TX("INSTALLA", "INSTALL", "INSTALAR", "INSTALAR"), U.upgrade || U.src_ok, 1);
    } else {
        float pr = g_setup_prog < 0 ? 0 : g_setup_prog;
        fillr(x0, by, fw, 14, RGB(8, 10, 26));
        fillr(x0, by, (int)(fw * pr), 14, U.state == UI_FAIL ? RGB(120, 40, 30) : RGB(214, 150, 36));
        boxr(x0, by, fw, 14, COL_GOLD_D, 1);
        const char *line = U.state == UI_FAIL ? U.job.err : U.state == UI_DONE ? TX("Fatto: buon divertimento!", "Done: have fun!", "Pronto: divirta-se!", "Listo: \xc2\xa1que te diviertas!") : g_setup_status;
        textbox(U.f_small, x0, by + 20, fw - 180, 72, line, U.state == UI_FAIL ? COL_ERR : U.state == UI_DONE ? COL_OK : COL_TEXT, DT_WORDBREAK);
        if (U.state == UI_DONE) {
            button(B_PLAY, U.w - 48 - 310, by + 26, 150, 48, TX("GIOCA", "PLAY", "JOGAR", "JUGAR"), 1, 1);
            button(B_CLOSE, U.w - 48 - 150, by + 26, 150, 48, TX("Chiudi", "Close", "Fechar", "Cerrar"), 1, 0);
        } else if (U.state == UI_FAIL)
            button(B_BACK, U.w - 48 - 150, by + 26, 150, 48, TX("Indietro", "Back", "Voltar", "Atr\xc3\xa1s"), 1, 0);
    }
}

static void ui_shot(const char *shot)
{
    HDC dc = GetDC(U.wnd), mem = CreateCompatibleDC(dc); HBITMAP bm = CreateCompatibleBitmap(dc, U.w, U.h); SelectObject(mem, bm);
    D = mem; ui_draw();
    BITMAPINFOHEADER bh = { sizeof bh, U.w, -U.h, 1, 32, BI_RGB }; uint32_t *px = malloc((size_t)U.w * U.h * 4);
    GetDIBits(mem, bm, 0, U.h, px, (BITMAPINFO *)&bh, DIB_RGB_COLORS);
    FILE *f = fopen(shot, "wb");
    if (f) {
        BITMAPFILEHEADER fh = { 0x4d42, sizeof fh + sizeof bh + (DWORD)U.w * U.h * 4, 0, 0, sizeof fh + sizeof bh };
        fwrite(&fh, sizeof fh, 1, f); fwrite(&bh, sizeof bh, 1, f); fwrite(px, 4, (size_t)U.w * U.h, f); fclose(f);
    }
    free(px); DeleteObject(bm); DeleteDC(mem); ReleaseDC(U.wnd, dc);
}

static int g_ui_result;   /* 1: play, 0: close */
static void ui_click(int id)
{
    char p[MAX_PATH];
    switch (id) {
    case B_IMAGE: if (pick_image(p)) { if (U.job.folder[0]) snprintf(U.job.image, MAX_PATH, "%s", p); else set_source(p); } break;
    case B_FOLDER: if (pick_folder(p)) set_source(p); break;
    case B_PATCH: if (pick_patch(p)) on_drop(p); break;
    case B_OPEN_PATCHES: { char d[MAX_PATH]; snprintf(d, MAX_PATH, "%s\\patches", U.base); mkdirs(d); ShellExecuteA(NULL, "open", d, NULL, NULL, SW_SHOWNORMAL); break; }
    case B_WIKI: ShellExecuteA(NULL, "open", "https://www.pcgamingwiki.com/wiki/Super_Street_Fighter_II_Turbo", NULL, NULL, SW_SHOWNORMAL); break;
    case B_SHORTCUT: U.shortcut = !U.shortcut; break;
    case B_DEST: if (pick_folder(p)) {   /* a folder chosen: the game goes into SSF2T inside it, unless it is already empty or ours */
            char t[MAX_PATH]; snprintf(t, MAX_PATH, "%s\\ssf2t.exe", p);
            WIN32_FIND_DATAA fd; char pat[MAX_PATH]; snprintf(pat, MAX_PATH, "%s\\*", p);
            HANDLE h = FindFirstFileA(pat, &fd); int n = 0;
            if (h != INVALID_HANDLE_VALUE) { do if (strcmp(fd.cFileName, ".") && strcmp(fd.cFileName, "..")) n++; while (FindNextFileA(h, &fd)); FindClose(h); }
            if (n && GetFileAttributesA(t) == INVALID_FILE_ATTRIBUTES) snprintf(U.dest, MAX_PATH, "%s%sSSF2T", p, p[strlen(p) - 1] == '\\' ? "" : "\\");
            else snprintf(U.dest, MAX_PATH, "%s", p);
        } break;
    case B_EX0: case B_EX1: case B_EX2: case B_EX3: { int k = id - B_EX0; if (U.ex[k][0]) U.ex[k][0] = 0; else pick_ex(k, U.ex[k]); break; }
    case B_MOBY: ShellExecuteA(NULL, "open", "https://www.mobygames.com/game/1159/super-street-fighter-ii-turbo/", NULL, NULL, SW_SHOWNORMAL); break;
    case B_LBOX: ShellExecuteA(NULL, "open", "https://gamesdb.launchbox-app.com/games/details/28790-super-street-fighter-ii-turbo", NULL, NULL, SW_SHOWNORMAL); break;
    case B_INSTALL:
        U.state = UI_RUN; g_setup_prog = 0; U.job.ok = 0; U.job.err[0] = 0;
        U.th = CreateThread(NULL, 0, ui_worker, NULL, 0, NULL);
        break;
    case B_PLAY:
        if (_stricmp(U.dest, U.base)) {   /* installed elsewhere: start it there */
            char e[MAX_PATH]; snprintf(e, MAX_PATH, "%s\\ssf2t.exe", U.dest);
            ShellExecuteA(NULL, "open", e, NULL, U.dest, SW_SHOWNORMAL);
            g_ui_result = 0;
        } else g_ui_result = 1;
        DestroyWindow(U.wnd); break;
    case B_CLOSE: g_ui_result = 0; DestroyWindow(U.wnd); break;
    case B_BACK: U.state = UI_EDIT; break;
    }
    InvalidateRect(U.wnd, NULL, FALSE);
}

static LRESULT CALLBACK ui_wndproc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    switch (m) {
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
        HDC mem = CreateCompatibleDC(dc); HBITMAP bm = CreateCompatibleBitmap(dc, U.w, U.h); HGDIOBJ old = SelectObject(mem, bm);
        D = mem; ui_draw();
        BitBlt(dc, 0, 0, U.w, U.h, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old); DeleteObject(bm); DeleteDC(mem);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_MOUSEMOVE: {
        U.mx = (short)LOWORD(l); U.my = (short)HIWORD(l);
        int hot = 0; POINT pt = { U.mx, U.my };
        for (int i = 0; i < U.nbtn; i++) if (PtInRect(&U.btn[i], pt)) hot = U.btn_id[i];
        if (hot != U.hot) { U.hot = hot; InvalidateRect(h, NULL, FALSE); }
        SetCursor(LoadCursor(NULL, hot ? IDC_HAND : IDC_ARROW));
        return 0;
    }
    case WM_SETCURSOR: if (LOWORD(l) == HTCLIENT) { SetCursor(LoadCursor(NULL, U.hot ? IDC_HAND : U.state == UI_RUN ? IDC_APPSTARTING : IDC_ARROW)); return TRUE; } break;
    case WM_LBUTTONUP: {
        POINT pt = { (short)LOWORD(l), (short)HIWORD(l) };
        for (int i = 0; i < U.nbtn; i++) if (PtInRect(&U.btn[i], pt)) { ui_click(U.btn_id[i]); break; }
        return 0;
    }
    case WM_DROPFILES: {
        WCHAR f[MAX_PATH]; char a[MAX_PATH];
        int n = DragQueryFileW((HDROP)w, 0xFFFFFFFF, NULL, 0);
        if (U.state == UI_EDIT) for (int i = 0; i < n; i++) {
            DragQueryFileW((HDROP)w, i, f, MAX_PATH); WideCharToMultiByte(CP_ACP, 0, f, -1, a, MAX_PATH, NULL, NULL);
            on_drop(a);
        }
        DragFinish((HDROP)w); InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    case WM_APP:
        InvalidateRect(h, NULL, FALSE);
        if (getenv("SF2T_SETUP_AUTO") && (U.state == UI_DONE || U.state == UI_FAIL)) {
            if (getenv("SF2T_SETUP_SHOT")) ui_shot(getenv("SF2T_SETUP_SHOT"));
            g_ui_result = U.state == UI_DONE; DestroyWindow(h);
        }
        return 0;
    case WM_TIMER: if (U.state == UI_RUN) InvalidateRect(h, NULL, FALSE); return 0;
    case WM_CLOSE: if (U.state != UI_RUN) { g_ui_result = 0; DestroyWindow(h); } return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

/* the installer window; upgrade = the game is installed but not at 1.6. Returns 1 to start the game. */
static int setup_gui(const char *base, int upgrade, const char *cur_ver)
{
    memset(&U, 0, sizeof U);
    strcpy(U.base, base); U.upgrade = upgrade; U.shortcut = !upgrade; U.w = 860; U.h = 806; strcpy(U.dest, base);
    if (cur_ver) snprintf(U.cur_ver, sizeof U.cur_ver, "%s", cur_ver);
    char dd[MAX_PATH]; snprintf(dd, MAX_PATH, "%s\\disc\\DOS", base);
    if (!upgrade && find_image_in(dd, U.job.image)) U.src_ok = 1;
    if (upgrade) snprintf(U.job.err, sizeof U.job.err, "%s", "");
    ui_fonts();
    WNDCLASSW wc = { 0 }; wc.lpfnWndProc = ui_wndproc; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = L"SSF2TInstaller";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.hIcon = LoadIconW(wc.hInstance, MAKEINTRESOURCEW(1));
    RegisterClassW(&wc);
    DWORD st = WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT r = { 0, 0, U.w, U.h }; AdjustWindowRect(&r, st, FALSE);
    U.wnd = CreateWindowExW(WS_EX_ACCEPTFILES, L"SSF2TInstaller", W(T(S_SETUP_TITLE)), st,
                            (GetSystemMetrics(SM_CXSCREEN) - (r.right - r.left)) / 2, (GetSystemMetrics(SM_CYSCREEN) - (r.bottom - r.top)) / 2,
                            r.right - r.left, r.bottom - r.top, NULL, NULL, wc.hInstance, NULL);
    g_setup_wnd = U.wnd; g_setup_text = NULL;
    SetTimer(U.wnd, 1, 100, NULL);
    ShowWindow(U.wnd, SW_SHOW); UpdateWindow(U.wnd);
    /* test hooks: SF2T_SETUP_SRC (source), SF2T_SETUP_AUTO (install, then close), SF2T_SETUP_SHOT=file.bmp (picture of the
       window, then close; with AUTO at the end) */
    if (getenv("SF2T_SETUP_SRC")) set_source(getenv("SF2T_SETUP_SRC"));
    if (getenv("SF2T_SETUP_DEST")) snprintf(U.dest, MAX_PATH, "%s", getenv("SF2T_SETUP_DEST"));
    if (getenv("SF2T_SETUP_MAN")) snprintf(U.ex[3], MAX_PATH, "%s", getenv("SF2T_SETUP_MAN"));
    if (getenv("SF2T_SETUP_FRONT")) snprintf(U.ex[0], MAX_PATH, "%s", getenv("SF2T_SETUP_FRONT"));
    if (getenv("SF2T_SETUP_AUTO")) { if (U.src_ok || U.upgrade) ui_click(B_INSTALL); }
    else if (getenv("SF2T_SETUP_SHOT")) { ui_shot(getenv("SF2T_SETUP_SHOT")); DestroyWindow(U.wnd); }
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    g_setup_wnd = NULL;
    if (U.th) { WaitForSingleObject(U.th, INFINITE); CloseHandle(U.th); }
    return g_ui_result;
}
