/*
 * extra.h - the EXTRA tab of the settings menu: the box, the disc and the manual, from the "extra" folder next to
 * ssf2t.exe (PNG / JPG, or a scanned manual in PDF: its pages, one JPEG each, are extracted the first time).
 * Thumbnails in a grid, a full-screen view with zoom. The pictures are the user's own: the project has none
 * (MobyGames and LaunchBox show them). Pictures are decoded with WIC (as the artwork). Included by menu_hd.h.
 */
#define EX_MAX 64
#define EX_COLS 5
static char g_ex_name[EX_MAX][MAX_PATH];
static uint32_t *g_ex_px[EX_MAX]; static int g_ex_w[EX_MAX], g_ex_h[EX_MAX];
static int g_ex_n = -1, g_ex_sel, g_ex_top, g_ex_view, g_ex_zoom;
static double g_ex_x = 0.5, g_ex_y;

#include "openjpeg.h"
/* scanned manuals in PDF hold one picture per page, JPEG or JPEG 2000: extracted as <base>_p01.jpg / .jp2 ...
   into outdir (in the order of the file; masks and other pictures that are not pages are skipped by size) */
static int pdf_extract_jpegs(const char *pdf, const char *outdir, const char *base)
{
    FILE *f = fopen(pdf, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = malloc(n + 1); if (!d || fread(d, 1, n, f) != (size_t)n) { fclose(f); free(d); return 0; }
    fclose(f);
    int pages = 0;
    for (long i = 0; i + 10 < n; i++) {
        int jpx = !memcmp(d + i, "JPXDecode", 9);
        if (!jpx && memcmp(d + i, "DCTDecode", 9)) continue;
        long s = i; while (s + 6 < n && memcmp(d + s, "stream", 6)) s++;
        if (s + 6 >= n) break;
        s += 6; if (d[s] == '\r') s++; if (d[s] == '\n') s++;
        long e = s; while (e + 9 < n && memcmp(d + e, "endstream", 9)) e++;
        if (e + 9 >= n) break;
        long len = e - s; while (len > 0 && (d[s + len - 1] == '\n' || d[s + len - 1] == '\r')) len--;
        int ok = jpx ? len > 12 && (!memcmp(d + s, "\0\0\0\x0cjP", 6) || (d[s] == 0xFF && d[s + 1] == 0x4F)) : len > 4 && d[s] == 0xFF && d[s + 1] == 0xD8;
        if (ok && len > 20000) {   /* (a page scan, not a small logo or mask) */
            char p[MAX_PATH]; snprintf(p, MAX_PATH, "%s\\%s_p%02d.%s", outdir, base, ++pages, jpx ? "jp2" : "jpg");
            FILE *o = fopen(p, "wb"); if (o) { fwrite(d + s, 1, len, o); fclose(o); }
        }
        i = e + 9;
    }
    free(d);
    return pages;
}

static int ex_is(const char *n, const char *ext) { size_t a = strlen(n), b = strlen(ext); return a > b && !_stricmp(n + a - b, ext); }
static int ex_cmp(const void *a, const void *b) { return _stricmp((const char *)a, (const char *)b); }
static void extra_scan(void)
{
    for (int i = 0; i < EX_MAX; i++) { free(g_ex_px[i]); g_ex_px[i] = NULL; }
    g_ex_n = 0; g_ex_sel = g_ex_top = g_ex_view = 0;
    char dir[MAX_PATH], pat[MAX_PATH]; snprintf(dir, MAX_PATH, "%s\\extra", g_base_dir); snprintf(pat, MAX_PATH, "%s\\*", dir);
    WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {   /* a PDF put in by hand: its pages the first time */
        if (!ex_is(fd.cFileName, ".pdf")) continue;
        char base[MAX_PATH], chk[MAX_PATH], pdf[MAX_PATH];
        snprintf(base, MAX_PATH, "%.*s", (int)strlen(fd.cFileName) - 4, fd.cFileName);
        snprintf(chk, MAX_PATH, "%s\\%s_p01.jpg", dir, base); snprintf(pdf, MAX_PATH, "%s\\%s", dir, fd.cFileName);
        char chk2[MAX_PATH]; snprintf(chk2, MAX_PATH, "%s\\%s_p01.jp2", dir, base);
        if (GetFileAttributesA(chk) == INVALID_FILE_ATTRIBUTES && GetFileAttributesA(chk2) == INVALID_FILE_ATTRIBUTES) lg("extra: %s, %d pages", fd.cFileName, pdf_extract_jpegs(pdf, dir, base));
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do
        if (g_ex_n < EX_MAX && (ex_is(fd.cFileName, ".png") || ex_is(fd.cFileName, ".jpg") || ex_is(fd.cFileName, ".jpeg") || ex_is(fd.cFileName, ".bmp") || ex_is(fd.cFileName, ".jp2")))
            snprintf(g_ex_name[g_ex_n++], MAX_PATH, "%s", fd.cFileName);
    while (FindNextFileA(h, &fd));
    FindClose(h);
    qsort(g_ex_name, g_ex_n, MAX_PATH, ex_cmp);
    lg("extra: %d pictures", g_ex_n);
}
/* the picture as RGBA, at most 2048 rows (big scans would take a lot of memory) */
/* JPEG 2000 (OpenJPEG; Windows cannot read it) to RGBA, at most 2048 rows */
static uint32_t *jp2_load(const char *path, int *w, int *h)
{
    FILE *f = fopen(path, "rb"); if (!f) return NULL;
    uint8_t sig[12] = { 0 }; fread(sig, 1, 12, f); fclose(f);
    opj_codec_t *c = opj_create_decompress(sig[0] == 0xFF && sig[1] == 0x4F ? OPJ_CODEC_J2K : OPJ_CODEC_JP2);
    opj_dparameters_t prm; opj_set_default_decoder_parameters(&prm);
    opj_stream_t *st = opj_stream_create_default_file_stream(path, OPJ_TRUE);
    opj_image_t *im = NULL; uint32_t *out = NULL;
    if (c && st && opj_setup_decoder(c, &prm) && opj_read_header(st, c, &im)) {
        int red = 0; while (((im->y1 - im->y0) >> red) > 4096) red++;   /* very big scans: a smaller resolution level */
        if (red) opj_set_decoded_resolution_factor(c, red);
        if (opj_decode(c, st, im) && opj_end_decompress(c, st) && im->numcomps >= 1) {
            opj_image_comp_t *k = im->comps;
            int iw = k[0].w, ih = k[0].h, rgb = im->numcomps >= 3 && k[1].w == (OPJ_UINT32)iw && k[2].w == (OPJ_UINT32)iw;
            int sc = ih > 2048 ? (ih + 2047) / 2048 : 1, ow = iw / sc, oh = ih / sc, sh = k[0].prec > 8 ? k[0].prec - 8 : 0;
            out = malloc((size_t)ow * oh * 4);
            for (int y = 0; out && y < oh; y++) for (int x = 0; x < ow; x++) {
                size_t q = (size_t)y * sc * iw + x * sc;
                int r = k[0].data[q] >> sh, g = rgb ? k[1].data[q] >> sh : r, b = rgb ? k[2].data[q] >> sh : r;
                r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; b = b < 0 ? 0 : b > 255 ? 255 : b;
                out[(size_t)y * ow + x] = (uint32_t)r | (uint32_t)g << 8 | (uint32_t)b << 16 | 0xFF000000u;
            }
            *w = ow; *h = oh;
        }
    }
    if (im) opj_image_destroy(im);
    if (st) opj_stream_destroy(st);
    if (c) opj_destroy_codec(c);
    return out;
}
static const uint32_t *extra_pic(int i, int *w, int *h)
{
    if (i < 0 || i >= g_ex_n) return NULL;
    if (!g_ex_px[i] && ex_is(g_ex_name[i], ".jp2")) {
        char p[MAX_PATH]; snprintf(p, MAX_PATH, "%s\\extra\\%s", g_base_dir, g_ex_name[i]);
        g_ex_px[i] = jp2_load(p, &g_ex_w[i], &g_ex_h[i]);
        if (!g_ex_px[i]) return NULL;
    }
    if (!g_ex_px[i]) {
        char p[MAX_PATH]; snprintf(p, MAX_PATH, "%s\\extra\\%s", g_base_dir, g_ex_name[i]);
        WCHAR wp[MAX_PATH]; MultiByteToWideChar(CP_ACP, 0, p, -1, wp, MAX_PATH);
        CoInitializeEx(NULL, COINIT_MULTITHREADED);
        IWICImagingFactory *fac = NULL; IWICBitmapDecoder *dec = NULL; IWICBitmapFrameDecode *fr = NULL; IWICFormatConverter *cv = NULL;
        IWICBitmapScaler *sc = NULL; UINT iw = 0, ih = 0;
        if (SUCCEEDED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void **)&fac)) &&
            SUCCEEDED(IWICImagingFactory_CreateDecoderFromFilename(fac, wp, NULL, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &dec)) &&
            SUCCEEDED(IWICBitmapDecoder_GetFrame(dec, 0, &fr)) && SUCCEEDED(IWICBitmapFrameDecode_GetSize(fr, &iw, &ih)) && iw && ih) {
            UINT ow = iw, oh = ih; if (oh > 2048) { ow = (UINT)((uint64_t)iw * 2048 / ih); oh = 2048; }
            IWICBitmapSource *src = (IWICBitmapSource *)fr;
            if ((ow != iw || oh != ih) && SUCCEEDED(IWICImagingFactory_CreateBitmapScaler(fac, &sc)) &&
                SUCCEEDED(IWICBitmapScaler_Initialize(sc, src, ow, oh, WICBitmapInterpolationModeFant))) src = (IWICBitmapSource *)sc;
            else { ow = iw; oh = ih; }
            uint32_t *px = malloc((size_t)ow * oh * 4);
            if (px && SUCCEEDED(IWICImagingFactory_CreateFormatConverter(fac, &cv)) &&
                SUCCEEDED(IWICFormatConverter_Initialize(cv, src, &GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, NULL, 0, WICBitmapPaletteTypeCustom)) &&
                SUCCEEDED(IWICFormatConverter_CopyPixels(cv, NULL, ow * 4, ow * oh * 4, (BYTE *)px))) {
                g_ex_px[i] = px; g_ex_w[i] = ow; g_ex_h[i] = oh;
            } else free(px);
        }
        if (cv) IWICFormatConverter_Release(cv);
        if (sc) IWICBitmapScaler_Release(sc);
        if (fr) IWICBitmapFrameDecode_Release(fr);
        if (dec) IWICBitmapDecoder_Release(dec);
        if (fac) IWICImagingFactory_Release(fac);
        if (!g_ex_px[i]) return NULL;
    }
    *w = g_ex_w[i]; *h = g_ex_h[i];
    return g_ex_px[i];
}
static void extra_caption(int i, char *o, size_t n)   /* "01_Copertina_fronte.jpg" -> "Copertina fronte" */
{
    const char *s = g_ex_name[i];
    while (*s >= '0' && *s <= '9') s++;
    while (*s == '_' || *s == '-' || *s == ' ') s++;
    size_t k = 0;
    for (const char *dot = strrchr(s, '.'); *s && s != dot && k + 1 < n; s++) o[k++] = *s == '_' ? ' ' : *s;
    o[k] = 0;
}

/* keys of the tab (menu.h): 1 = used */
static int extra_nav(int dx, int dy)
{
    if (g_ex_view) {
        if (g_ex_zoom) {
            g_ex_x += dx * 0.12; g_ex_y += dy * 0.10;
            g_ex_x = g_ex_x < 0 ? 0 : g_ex_x > 1 ? 1 : g_ex_x; g_ex_y = g_ex_y < 0 ? 0 : g_ex_y > 1 ? 1 : g_ex_y;
        } else if (dx && g_ex_n) g_ex_sel = (g_ex_sel + dx + g_ex_n) % g_ex_n;
        return 1;
    }
    if (g_ex_n <= 0) return 0;
    int s = g_ex_sel + dx + dy * EX_COLS;
    if (s < 0) s = dy ? g_ex_sel : 0;
    if (s >= g_ex_n) s = dy > 0 ? g_ex_n - 1 : g_ex_sel;
    g_ex_sel = s;
    return 1;
}
static int extra_enter(void)
{
    if (g_ex_n <= 0) return 0;
    if (!g_ex_view) { g_ex_view = 1; g_ex_zoom = 0; } else { g_ex_zoom = !g_ex_zoom; g_ex_x = 0.5; g_ex_y = 0; }
    return 1;
}
static int extra_back(void) { if (!g_ex_view) return 0; g_ex_view = 0; return 1; }

/* part (sx0, sy0, sw, sh) of an RGBA picture into (x0, y0, w, h) of the canvas, averaging for strong reductions */
static void ex_blit(HDCANVAS *c, const uint32_t *px, int iw, int ih, double sx0, double sy0, double sw, double sh, int x0, int y0, int w, int h)
{
    int ss = (int)(sw / (w ? w : 1) + 0.5); if (ss < 1) ss = 1; if (ss > 4) ss = 4;
    for (int y = 0; y < h; y++) {
        if (y0 + y < 0 || y0 + y >= c->h) continue;
        for (int x = 0; x < w; x++) {
            if (x0 + x < 0 || x0 + x >= c->w) continue;
            int r = 0, g = 0, b = 0;
            for (int j = 0; j < ss; j++) for (int i = 0; i < ss; i++) {
                int sx = (int)(sx0 + (x + (i + 0.5) / ss) * sw / w), sy = (int)(sy0 + (y + (j + 0.5) / ss) * sh / h);
                sx = sx < 0 ? 0 : sx >= iw ? iw - 1 : sx; sy = sy < 0 ? 0 : sy >= ih ? ih - 1 : sy;
                uint32_t q = px[sy * iw + sx]; r += q & 255; g += (q >> 8) & 255; b += (q >> 16) & 255;
            }
            int k = ss * ss;
            c->px[(y0 + y) * c->w + x0 + x] = (uint32_t)(r / k) | (uint32_t)(g / k) << 8 | (uint32_t)(b / k) << 16 | 0xFF000000u;
        }
    }
}
static int hd_text(HDCANVAS *c, HFONT f, const char *s, int x, int y, int style, int r, int g, int b);
static int hd_text_w(HDC dc, HFONT f, const char *s);
static HFONT hd_font(int size, const char *face, int weight);

/* the grid in (x0, y0, w, h) */
static void extra_gallery(HDCANVAS *c, int x0, int y0, int w, int h, double u, HFONT fi, HFONT fs)
{
    if (g_ex_n < 0) extra_scan();
    if (!g_ex_n) {
        char t[1200]; snprintf(t, sizeof t, "%s", T(S_EXTRA_EMPTY));
        int y = y0 + (int)(2 * u), k = 0;
        for (char *l = strtok(t, "\n"); l; l = strtok(NULL, "\n"), k++, y += (int)(4.2 * u))
            hd_text(c, fi, l, x0, y, HD_FLAT, k == 1 ? 255 : 210, k == 1 ? 210 : 205, k == 1 ? 110 : 225);
        return;
    }
    int cw = w / EX_COLS, th = (int)(cw * 1.1), ch = th + (int)(3.6 * u), rows = h / ch; if (rows < 1) rows = 1;
    int r = g_ex_sel / EX_COLS; if (r < g_ex_top) g_ex_top = r; if (r >= g_ex_top + rows) g_ex_top = r - rows + 1;
    for (int k = 0; k < rows * EX_COLS; k++) {
        int i = g_ex_top * EX_COLS + k; if (i >= g_ex_n) break;
        int cx = x0 + (k % EX_COLS) * cw, cy = y0 + (k / EX_COLS) * ch, bw = cw - (int)(2 * u), bh = th - (int)(u);
        if (i == g_ex_sel) hd_rect(c, cx - (int)(0.6 * u), cy - (int)(0.6 * u), bw + (int)(1.2 * u), bh + (int)(1.2 * u), 240, 180, 40, 255);
        hd_rect(c, cx, cy, bw, bh, 10, 6, 20, 255);
        int iw, ih; const uint32_t *px = extra_pic(i, &iw, &ih);
        if (px) {
            double k2 = (double)iw / ih > (double)bw / bh ? (double)bw / iw : (double)bh / ih;
            int dw = (int)(iw * k2), dh = (int)(ih * k2);
            ex_blit(c, px, iw, ih, 0, 0, iw, ih, cx + (bw - dw) / 2, cy + (bh - dh) / 2, dw, dh);
        }
        char cap[128]; extra_caption(i, cap, sizeof cap);
        hd_text(c, fs, cap, cx, cy + bh + (int)(0.6 * u), HD_FLAT, i == g_ex_sel ? 255 : 190, i == g_ex_sel ? 215 : 185, i == g_ex_sel ? 90 : 210);
    }
    if (g_ex_top > 0) hd_text(c, fs, "\xe2\x96\xb2", x0 + w, y0 - (int)(2.2 * u), HD_FLAT, 150, 150, 180);
    if ((g_ex_top + rows) * EX_COLS < g_ex_n) hd_text(c, fs, "\xe2\x96\xbc", x0 + w, y0 + h - (int)(2 * u), HD_FLAT, 150, 150, 180);
}
/* the full-screen view, over the whole canvas */
static void extra_viewer(HDCANVAS *c, double u, const char *fB)
{
    int W = c->w, H = c->h;
    for (int i = 0; i < W * H; i++) c->px[i] = 0xF0100602u;
    int iw, ih; const uint32_t *px = extra_pic(g_ex_sel, &iw, &ih);
    int aw = W - (int)(4 * u), ah = H - (int)(9 * u);
    if (px) {
        double k = (double)iw / ih > (double)aw / ah ? (double)aw / iw : (double)ah / ih; if (g_ex_zoom) k *= 2.2;
        double sw = aw / k, sh = ah / k; if (sw > iw) sw = iw; if (sh > ih) sh = ih;
        int dw = (int)(sw * k), dh = (int)(sh * k);
        ex_blit(c, px, iw, ih, (iw - sw) * g_ex_x, (ih - sh) * g_ex_y, sw, sh, (W - dw) / 2, (int)(2 * u) + (ah - dh) / 2, dw, dh);
    }
    HFONT f = hd_font((int)(2.6 * u), fB, FW_NORMAL);
    char cap[128], l[400]; extra_caption(g_ex_sel, cap, sizeof cap);
    snprintf(l, sizeof l, "%s   (%d / %d)      %s", cap, g_ex_sel + 1, g_ex_n, T(g_ex_zoom ? S_EXTRA_ZOOM : S_EXTRA_VIEW));
    hd_text(c, f, l, (W - hd_text_w(c->dc, f, l)) / 2, H - (int)(5.5 * u), HD_FLAT, 230, 230, 240);
    DeleteObject(f);
}
