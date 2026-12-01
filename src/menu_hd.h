/*
 * The settings menu at the window's own resolution (Direct3D): drawn with GDI into a texture as large as the
 * window, only when the menu changes, with two embedded fonts (SIL OFL: Anton for the title and the tabs,
 * Barlow Semi Condensed for the items). Title and current tab use the "flame" look of the game's own menus:
 * a yellow - orange - red gradient with a dark outline and a shadow. Without Direct3D the 640x400 bitmap
 * menu (menu.h) is used. Included by loader.c after menu.h.
 */
static ID3D11Texture2D *g_t_menu;
static ID3D11ShaderResourceView *g_s_menu_hd;
static int g_menu_w, g_menu_h;
static int g_fonts_ok = -1;

static void hd_fonts_load(void)
{
    if (g_fonts_ok >= 0) return;
    g_fonts_ok = 0;
    for (int id = 101; id <= 102; id++) {
        HRSRC r = FindResourceA(NULL, MAKEINTRESOURCEA(id), (LPCSTR)RT_RCDATA);
        HGLOBAL g = r ? LoadResource(NULL, r) : NULL;
        void *p = g ? LockResource(g) : NULL;
        DWORD n = r ? SizeofResource(NULL, r) : 0, cnt = 0;
        if (p && n && AddFontMemResourceEx(p, n, NULL, &cnt)) g_fonts_ok++;
    }
    lg("menu: %d embedded fonts", g_fonts_ok);
}

typedef struct { uint32_t *px; int w, h; HDC dc; } HDCANVAS;

/* alpha blend of a colour over the canvas */
static void hd_put(HDCANVAS *c, int x, int y, int r, int g, int b, int a)
{
    if (x < 0 || y < 0 || x >= c->w || y >= c->h || a <= 0) return;
    uint32_t *d = &c->px[y * c->w + x];
    int dr = *d & 255, dg = (*d >> 8) & 255, db = (*d >> 16) & 255, da = *d >> 24;
    int dw = da * (255 - a) / 255, oa = a + dw;
    if (oa <= 0) return;
    dr = (r * a + dr * dw) / oa; dg = (g * a + dg * dw) / oa; db = (b * a + db * dw) / oa;
    *d = (uint32_t)dr | (uint32_t)dg << 8 | (uint32_t)db << 16 | (uint32_t)oa << 24;
}
static void hd_rect(HDCANVAS *c, int x, int y, int w, int h, int r, int g, int b, int a)
{
    for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) hd_put(c, i, j, r, g, b, a);
}

/* upper case for UTF-8 text: ASCII letters and the accented Latin-1 lower case letters (U+00E0-U+00FE) */
static void hd_upper(char *d, const char *s)
{
    int n = 0;
    for (; *s && n < 62; s++) {
        unsigned char ch = (unsigned char)*s;
        if (ch >= 'a' && ch <= 'z') d[n++] = (char)(ch - 32);
        else if (ch == 0xc3 && (unsigned char)s[1] >= 0xa0 && (unsigned char)s[1] <= 0xbe && (unsigned char)s[1] != 0xb7) { d[n++] = (char)0xc3; d[n++] = (char)((unsigned char)s[1] - 0x20); s++; }
        else d[n++] = (char)ch;
    }
    d[n] = 0;
}
static HFONT hd_font(int px, const char *face, int weight)
{
    return CreateFontA(-px, 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                       ANTIALIASED_QUALITY, DEFAULT_PITCH, face);
}
static int hd_text_w(HDC dc, HFONT f, const char *s)
{
    WCHAR w[512]; int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, w, 512) - 1;
    SIZE sz = {0, 0}; SelectObject(dc, f); if (n > 0) GetTextExtentPoint32W(dc, w, n, &sz);
    return sz.cx;
}

enum { HD_FLAT, HD_FLAME };
/* text at (x, y) = top left; flat colour, or flame gradient with outline and shadow */
static int hd_text(HDCANVAS *c, HFONT f, const char *s, int x, int y, int style, int r, int g, int b)
{
    WCHAR w[512]; int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, w, 512) - 1;
    if (n <= 0) return 0;
    SelectObject(c->dc, f);
    SIZE sz; GetTextExtentPoint32W(c->dc, w, n, &sz);
    int pad = style == HD_FLAME ? sz.cy / 14 + 2 : 1;
    int bw = sz.cx + pad * 2 + 4, bh = sz.cy + pad * 2 + 4;
    BITMAPINFO bi = {{ sizeof(BITMAPINFOHEADER), bw, -bh, 1, 32, BI_RGB, 0, 0, 0, 0, 0 }};
    void *bits = NULL;
    HDC dc = CreateCompatibleDC(NULL);
    HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!bm) { DeleteDC(dc); return sz.cx; }
    HGDIOBJ ob = SelectObject(dc, bm), of = SelectObject(dc, f);
    memset(bits, 0, (size_t)bw * bh * 4);
    SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(255, 255, 255));
    TextOutW(dc, pad + 1, pad + 1, w, n);
    GdiFlush();
    const uint32_t *m = bits;
    #define COV(i, j) ((i) < 0 || (j) < 0 || (i) >= bw || (j) >= bh ? 0 : (int)(m[(j) * bw + (i)] & 255))
    int ox = x - pad - 1, oy = y - pad - 1;
    if (style == HD_FLAME) {
        int ol = sz.cy / 26 > 1 ? sz.cy / 26 : 1, sh = ol + 1;
        /* shadow, then outline (dilated mask), then the gradient */
        for (int j = 0; j < bh; j++) for (int i = 0; i < bw; i++) { int a = COV(i - sh, j - sh); if (a) hd_put(c, ox + i, oy + j, 0, 0, 0, a * 3 / 5); }
        for (int j = 0; j < bh; j++) for (int i = 0; i < bw; i++) {
            int a = 0;
            for (int dj = -ol; dj <= ol && a < 255; dj++) for (int di = -ol; di <= ol; di++) {
                if (di * di + dj * dj > ol * ol + ol) continue;
                int v = COV(i + di, j + dj); if (v > a) a = v;
            }
            if (a) hd_put(c, ox + i, oy + j, 60, 12, 0, a);
        }
        int top = pad + 1 + sz.cy / 6, bot = pad + 1 + sz.cy * 5 / 6;   /* the letters' own height, not the line's */
        for (int j = 0; j < bh; j++) {
            double t = bot > top ? (double)(j - top) / (bot - top) : 0; if (t < 0) t = 0; if (t > 1) t = 1;
            int R, G, B;   /* pale yellow -> gold -> orange -> red */
            if (t < 0.35) { double k = t / 0.35; R = 255; G = (int)(250 - 40 * k); B = (int)(170 - 130 * k); }
            else if (t < 0.7) { double k = (t - 0.35) / 0.35; R = 255; G = (int)(210 - 90 * k); B = (int)(40 - 25 * k); }
            else { double k = (t - 0.7) / 0.3; R = (int)(255 - 35 * k); G = (int)(120 - 80 * k); B = (int)(15 + 5 * k); }
            for (int i = 0; i < bw; i++) { int a = COV(i, j); if (a) hd_put(c, ox + i, oy + j, R, G, B, a); }
        }
    } else {
        for (int j = 0; j < bh; j++) for (int i = 0; i < bw; i++) { int a = COV(i, j); if (a) hd_put(c, ox + i, oy + j, r, g, b, a); }
    }
    #undef COV
    SelectObject(dc, of); SelectObject(dc, ob); DeleteObject(bm); DeleteDC(dc);
    return sz.cx;
}

static void menu_hd_build(uint32_t *out, int W, int H)
{
    memset(out, 0, (size_t)W * H * 4);
    HDCANVAS c = { out, W, H, CreateCompatibleDC(NULL) };
    hd_fonts_load();
    const char *fT = g_fonts_ok ? "Anton" : "Arial Black", *fB = g_fonts_ok ? "Barlow Semi Condensed SemiBold" : "Segoe UI";
    double u = H / 100.0; if (W / 150.0 < u) u = W / 150.0;
    int pw = (int)(140 * u), ph = (int)(88 * u); if (pw > W - 8) pw = W - 8;
    int px = (W - pw) / 2, py = (H - ph) / 2;
    /* backdrop, panel, gold lines */
    hd_rect(&c, 0, 0, W, H, 0, 0, 0, 120);
    hd_rect(&c, px, py, pw, ph, 12, 12, 30, 238);
    int gl = (int)(0.35 * u) + 1;
    hd_rect(&c, px, py, pw, gl, 240, 180, 40, 255); hd_rect(&c, px, py + ph - gl, pw, gl, 240, 180, 40, 255);
    /* title (flame) and game build */
    HFONT ft = hd_font((int)(6.2 * u), fT, FW_NORMAL);
    const char *title = T(S_MENU_TITLE);
    hd_text(&c, ft, title, px + (pw - hd_text_w(c.dc, ft, title)) / 2, py + (int)(2.2 * u), HD_FLAME, 0, 0, 0);
    HFONT fs = hd_font((int)(2.4 * u), fB, FW_NORMAL);
    if (V) {
        char bld[32], *sp; snprintf(bld, sizeof bld, "%s", V->name); if ((sp = strchr(bld, ' '))) *sp = 0;
        char s[64]; snprintf(s, sizeof s, T(S_BUILD), bld);
        hd_text(&c, fs, s, px + pw - (int)(2 * u) - hd_text_w(c.dc, fs, s), py + (int)(2.0 * u), HD_FLAT, 150, 160, 190);
    }
    /* tabs */
    static const int tabs[TAB_COUNT] = { S_TAB_VIDEO, S_TAB_ART, S_TAB_AUDIO, S_TAB_CHEATS, S_TAB_CONTROLS, S_TAB_SYSTEM };
    int tsz = (int)(3.4 * u), tw, gap;
    HFONT fTab;
    for (;;) {
        fTab = hd_font(tsz, fT, FW_NORMAL);
        tw = 0; for (int i = 0; i < TAB_COUNT; i++) { char up[64]; hd_upper(up, T(tabs[i])); tw += hd_text_w(c.dc, fTab, up); }
        gap = (int)(3.5 * u);
        if (tw + gap * (TAB_COUNT - 1) <= pw - 6 * u || tsz <= 10) break;
        DeleteObject(fTab); tsz--;
    }
    int tx = px + (pw - (tw + gap * (TAB_COUNT - 1))) / 2, ty = py + (int)(11.5 * u);
    for (int i = 0; i < TAB_COUNT; i++) {
        char up[64]; hd_upper(up, T(tabs[i]));
        int wdt = hd_text_w(c.dc, fTab, up);
        if (i == g_menu_tab) {
            hd_text(&c, fTab, up, tx, ty, HD_FLAME, 0, 0, 0);
            hd_rect(&c, tx, ty + tsz * 5 / 4 + (int)(0.5 * u), wdt, (int)(0.45 * u) + 1, 240, 180, 40, 255);
        } else hd_text(&c, fTab, up, tx, ty, HD_FLAT, 140, 142, 170);
        tx += wdt + gap;
    }
    int ly = ty + tsz * 5 / 4 + (int)(1.8 * u);
    hd_rect(&c, px + (int)(3 * u), ly, pw - (int)(6 * u), 1 + (int)(0.12 * u), 70, 72, 110, 255);
    /* items */
    int y0 = ly + (int)(2.2 * u), y1 = py + ph - (int)(7.5 * u);
    int rowh = (int)(5.0 * u);
    if (g_nitems * rowh > y1 - y0) rowh = (y1 - y0) / (g_nitems ? g_nitems : 1);
    if (rowh < (int)(3.4 * u)) rowh = (int)(3.4 * u);
    int lines = (y1 - y0) / rowh;
    if (g_menu_sel < g_menu_top) g_menu_top = g_menu_sel;
    if (g_menu_sel >= g_menu_top + lines) g_menu_top = g_menu_sel - lines + 1;
    if (g_menu_top < 0) g_menu_top = 0;
    int isz = rowh * 56 / 100; if (isz > (int)(2.9 * u)) isz = (int)(2.9 * u);
    HFONT fi = hd_font(isz, fB, FW_NORMAL);
    int lx = px + (int)(6 * u), rx = px + pw - (int)(6 * u);
    for (int k = 0; k < lines && g_menu_top + k < g_nitems; k++) {
        int i = g_menu_top + k; ITEM *it = &g_items[i];
        int y = y0 + k * rowh, ty2 = y + (rowh - isz) / 2 - isz / 8;
        if (it->type == IT_HDR) { hd_text(&c, fi, it->label, lx - (int)(2 * u), ty2, HD_FLAT, 110, 170, 255); continue; }
        int sel = i == g_menu_sel;
        if (sel) {
            hd_rect(&c, lx - (int)(3 * u), y + rowh / 10, rx - lx + (int)(6 * u), rowh - rowh / 5, 55, 62, 130, 235);
            hd_rect(&c, lx - (int)(3 * u), y + rowh / 10, (int)(0.6 * u) + 1, rowh - rowh / 5, 255, 150, 30, 255);
        }
        hd_text(&c, fi, it->label, lx, ty2, HD_FLAT, sel ? 255 : 205, sel ? 255 : 205, sel ? 255 : 215);
        char v[64]; menu_value(it, v);
        if (v[0]) {
            char s[96];
            if (it->type == IT_CHOICE || it->type == IT_PERC) snprintf(s, sizeof s, "\xe2\x80\xb9  %s  \xe2\x80\xba", v); else snprintf(s, sizeof s, "%s", v);
            hd_text(&c, fi, s, rx - hd_text_w(c.dc, fi, s), ty2, HD_FLAT, sel ? 255 : 230, sel ? 215 : 185, sel ? 90 : 80);
        }
    }
    /* scroll marks */
    if (g_menu_top > 0) hd_text(&c, fs, "\xe2\x96\xb2", rx, y0 - (int)(2.2 * u), HD_FLAT, 150, 150, 180);
    if (g_menu_top + lines < g_nitems) hd_text(&c, fs, "\xe2\x96\xbc", rx, y1, HD_FLAT, 150, 150, 180);
    /* help line or message */
    const char *help = g_menu_msg[0] ? g_menu_msg : T(S_MENU_HELP_TABS);
    HFONT fh = hd_font((int)(2.3 * u), fB, FW_NORMAL);
    int hw = hd_text_w(c.dc, fh, help);
    if (hw > pw - 4 * u) { DeleteObject(fh); fh = hd_font((int)(2.3 * u * (pw - 4 * u) / hw), fB, FW_NORMAL); hw = hd_text_w(c.dc, fh, help); }
    hd_text(&c, fh, help, px + (pw - hw) / 2, py + ph - (int)(5.0 * u), HD_FLAT, g_menu_msg[0] ? 255 : 165, g_menu_msg[0] ? 220 : 165, g_menu_msg[0] ? 90 : 190);
    DeleteObject(ft); DeleteObject(fs); DeleteObject(fTab); DeleteObject(fi); DeleteObject(fh);
    DeleteDC(c.dc);
}

/* called by d3d_present while the menu is open: 1 = the HD menu texture is ready */
static int menu_hd_update(void)
{
    if (getenv("SF2T_OLDMENU")) return 0;
    if (!g_t_menu || g_menu_w != g_bb_w || g_menu_h != g_bb_h) {
        if (g_s_menu_hd) { ID3D11ShaderResourceView_Release(g_s_menu_hd); g_s_menu_hd = NULL; }
        if (g_t_menu) { ID3D11Texture2D_Release(g_t_menu); g_t_menu = NULL; }
        g_t_menu = d3d_tex(g_bb_w, g_bb_h, DXGI_FORMAT_R8G8B8A8_UNORM, &g_s_menu_hd);
        g_menu_w = g_bb_w; g_menu_h = g_bb_h; g_menu_hd_dirty = 1;
    }
    if (!g_t_menu || !g_s_menu_hd) return 0;
    if (InterlockedExchange(&g_menu_hd_dirty, 0)) {
        uint32_t *buf = malloc((size_t)g_bb_w * g_bb_h * 4);
        if (!buf) return 0;
        menu_hd_build(buf, g_bb_w, g_bb_h);
        d3d_upload(g_t_menu, buf, g_bb_w * 4, g_bb_h);
        free(buf);
    }
    return 1;
}
