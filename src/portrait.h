/*
 * portrait.h - custom Akuma portrait from a plain picture.
 *
 * mods\akuma_portrait.png (or .jpg/.bmp/.gif) becomes Akuma's big select-screen portrait: it is fitted into
 * 128 x 112 (bottom-centred, transparency kept), reduced to the 28 colours his block of the select palette has
 * free (playsele\lrgmugs1.pal, block 320-323, colours 4-31) and written in the game's own sprite format.
 * mods\akuma_mug.png is the small face under the health bar (32 x 32, 15 colours, misc\mugs\akumug.pic/.pal);
 * without it the face is cut from the top of the portrait. The roster box (roster.h) is made from the face.
 * The files are made once per run, from the user's own pictures and game files, in %TEMP%; nothing is shipped.
 * Included by loader.c before mod_file().
 */
static int rnc_unpack(uint8_t **data, size_t *size);

/* An opaque picture (sprite rips) has its background as a key colour, often magenta, sometimes in a checkerboard
 * with a second colour: from the edges, the corner's colours that touch the key become transparent. */
static void pt_key(uint8_t *px, UINT w, UINT h)
{
    size_t n = (size_t)w * h;
    for (size_t i = 0; i < n; i++) if (px[i * 4 + 3] < 255) return;   /* it has an alpha channel: kept */
    #define PX(x, y) (*(uint32_t *)(px + ((size_t)(y) * w + (x)) * 4))
    uint32_t k[4] = { PX(0, 0), w > 1 ? PX(1, 0) : PX(0, 0), h > 1 ? PX(0, 1) : PX(0, 0), (w > 1 && h > 1) ? PX(1, 1) : PX(0, 0) };
    uint32_t a = k[0], b = a;
    for (int i = 1; i < 4; i++) if (k[i] != a) { b = k[i]; break; }
    for (int i = 0; i < 4; i++) if (k[i] != a && k[i] != b) return;   /* the corner isn't a flat or checkered background */
    uint8_t *bg = calloc(n, 1); int *st = malloc(sizeof(int) * n * 2); size_t sp = 0;
    if (!bg || !st) { free(bg); free(st); return; }
    #define ISK(x, y) (PX(x, y) == a || PX(x, y) == b)
    for (UINT x = 0; x < w; x++) { st[sp++] = x; st[sp++] = 0; st[sp++] = x; st[sp++] = h - 1; }
    for (UINT y = 0; y < h; y++) { st[sp++] = 0; st[sp++] = y; st[sp++] = w - 1; st[sp++] = y; }
    while (sp) {
        int y = st[--sp], x = st[--sp];
        if (x < 0 || y < 0 || x >= (int)w || y >= (int)h || bg[(size_t)y * w + x] || !ISK(x, y)) continue;
        bg[(size_t)y * w + x] = 1;
        if (sp + 8 <= n * 2) { st[sp++] = x + 1; st[sp++] = y; st[sp++] = x - 1; st[sp++] = y; st[sp++] = x; st[sp++] = y + 1; st[sp++] = x; st[sp++] = y - 1; }
    }
    for (size_t i = 0; i < n; i++) if (bg[i]) px[i * 4 + 3] = 0;
    #undef ISK
    #undef PX
    free(bg); free(st);
}

/* the picture fitted into w x h as RGBA: fit = 1 inside (bottom-centred), 0 filling it (centre crop) */
static uint8_t *pt_load(const char *path, int w, int h, int fit)
{
    WCHAR wp[MAX_PATH]; MultiByteToWideChar(CP_ACP, 0, path, -1, wp, MAX_PATH);
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    IWICImagingFactory *fac = NULL; IWICBitmapDecoder *dec = NULL; IWICBitmapFrameDecode *fr = NULL;
    IWICFormatConverter *cv = NULL; UINT iw = 0, ih = 0; uint8_t *src = NULL, *out = NULL;
    if (SUCCEEDED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void **)&fac)) &&
        SUCCEEDED(IWICImagingFactory_CreateDecoderFromFilename(fac, wp, NULL, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &dec)) &&
        SUCCEEDED(IWICBitmapDecoder_GetFrame(dec, 0, &fr)) && SUCCEEDED(IWICBitmapFrameDecode_GetSize(fr, &iw, &ih)) &&
        iw && ih && iw <= 8192 && ih <= 8192 && (src = malloc((size_t)iw * ih * 4)) &&
        SUCCEEDED(IWICImagingFactory_CreateFormatConverter(fac, &cv)) &&
        SUCCEEDED(IWICFormatConverter_Initialize(cv, (IWICBitmapSource *)fr, &GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, NULL, 0, WICBitmapPaletteTypeCustom)) &&
        SUCCEEDED(IWICFormatConverter_CopyPixels(cv, NULL, iw * 4, iw * ih * 4, src))) {
        pt_key(src, iw, ih);
        /* scale (area average) into the target */
        double s = fit ? fmin((double)w / iw, (double)h / ih) : fmax((double)w / iw, (double)h / ih);
        int dw = (int)(iw * s + 0.5), dh = (int)(ih * s + 0.5);
        if (dw < 1) dw = 1;
        if (dh < 1) dh = 1;
        int ox = (w - dw) / 2, oy = fit ? h - dh : (h - dh) / 2;
        out = calloc((size_t)w * h, 4);
        for (int y = 0; out && y < h; y++) for (int x = 0; x < w; x++) {
            int tx = x - ox, ty = y - oy;
            if (tx < 0 || ty < 0 || tx >= dw || ty >= dh) continue;
            int x0 = tx * (int)iw / dw, x1 = (tx + 1) * (int)iw / dw, y0 = ty * (int)ih / dh, y1 = (ty + 1) * (int)ih / dh;
            if (x1 <= x0) x1 = x0 + 1;
            if (y1 <= y0) y1 = y0 + 1;
            double acc[4] = { 0 }; int n = 0;
            for (int yy = y0; yy < y1 && yy < (int)ih; yy++) for (int xx = x0; xx < x1 && xx < (int)iw; xx++) {
                const uint8_t *p = src + ((size_t)yy * iw + xx) * 4;
                double a = p[3] / 255.0;
                acc[0] += p[0] * a; acc[1] += p[1] * a; acc[2] += p[2] * a; acc[3] += p[3]; n++;
            }
            uint8_t *o = out + ((size_t)y * w + x) * 4;
            double at = acc[3] / 255.0;
            if (n && at > 0) for (int c = 0; c < 3; c++) o[c] = (uint8_t)(acc[c] / at + 0.5);
            o[3] = (uint8_t)(n ? acc[3] / n + 0.5 : 0);
        }
    }
    free(src);
    if (cv) IWICFormatConverter_Release(cv);
    if (fr) IWICBitmapFrameDecode_Release(fr);
    if (dec) IWICBitmapDecoder_Release(dec);
    if (fac) IWICImagingFactory_Release(fac);
    return out;
}

/* median cut of the opaque pixels into at most k colours (0-63 per channel); idx gets the colour of each pixel */
static int pt_quant(const uint8_t *rgba, int n, int k, uint8_t pal[][3], uint8_t *idx)
{
    int m = 0, *ix = malloc(sizeof(int) * (n ? n : 1));
    for (int i = 0; i < n; i++) if (rgba[i * 4 + 3] >= 128) ix[m++] = i;
    if (!m) { free(ix); return 0; }
    int bs[64], be[64], nb = 1; bs[0] = 0; be[0] = m;
    #define CH(i, c) (rgba[ix[i] * 4 + (c)] >> 2)
    while (nb < k) {
        int best = -1, bc = 0, br = 0;
        for (int b = 0; b < nb; b++) {
            if (be[b] - bs[b] < 2) continue;
            for (int c = 0; c < 3; c++) {
                int lo = 63, hi = 0;
                for (int i = bs[b]; i < be[b]; i++) { int v = CH(i, c); if (v < lo) lo = v; if (v > hi) hi = v; }
                if (hi - lo > br) { br = hi - lo; best = b; bc = c; }
            }
        }
        if (best < 0 || br == 0) break;
        for (int i = bs[best] + 1; i < be[best]; i++) {   /* insertion sort by the channel (boxes are small enough) */
            int t = ix[i], v = rgba[t * 4 + bc] >> 2, j = i - 1;
            while (j >= bs[best] && CH(j, bc) > v) { ix[j + 1] = ix[j]; j--; }
            ix[j + 1] = t;
        }
        int mid = (bs[best] + be[best]) / 2;
        bs[nb] = mid; be[nb] = be[best]; be[best] = mid; nb++;
    }
    for (int b = 0; b < nb; b++) {
        long s[3] = { 0 };
        for (int i = bs[b]; i < be[b]; i++) for (int c = 0; c < 3; c++) s[c] += CH(i, c);
        for (int c = 0; c < 3; c++) pal[b][c] = (uint8_t)((s[c] + (be[b] - bs[b]) / 2) / (be[b] - bs[b]));
    }
    #undef CH
    for (int i = 0; i < n; i++) {
        int bd = 1 << 30, bi = 0;
        for (int b = 0; b < nb; b++) {
            int d = 0;
            for (int c = 0; c < 3; c++) { int e = (rgba[i * 4 + c] >> 2) - pal[b][c]; d += e * e; }
            if (d < bd) { bd = d; bi = b; }
        }
        idx[i] = (uint8_t)bi;
    }
    free(ix);
    return nb;
}

static uint8_t *pt_game_file(const char *n, size_t *size)
{
    FILE *f = fopen(n, "rb"); if (!f) return NULL;
    fseek(f, 0, SEEK_END); long fn = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = fn > 0 ? malloc(fn) : NULL;
    if (d && fread(d, 1, fn, f) != (size_t)fn) { free(d); d = NULL; }
    fclose(f);
    *size = fn;
    if (d && !rnc_unpack(&d, size)) { free(d); d = NULL; }
    return d;
}
static int pt_write(const char *p, const void *d, size_t n)
{
    FILE *f = fopen(p, "wb"); if (!f) return 0;
    int ok = fwrite(d, 1, n, f) == n; fclose(f); return ok;
}

/* the picture with any of the usual extensions in mods\ */
static int pt_find(const char *dir, const char *name, char *out)
{
    static const char *const ext[] = { "png", "jpg", "jpeg", "bmp", "gif" };
    for (int i = 0; i < 5; i++) {
        snprintf(out, MAX_PATH, "%s%s.%s", dir, name, ext[i]);
        if (GetFileAttributesA(out) != INVALID_FILE_ATTRIBUTES) return 1;
    }
    return 0;
}

/* 0 akuma1.spr, 1 lrgmugs1.pal, 2 akumug.pic, 3 akumug.pal */
static char g_pt_path[4][MAX_PATH];
static void pt_make(const char *dir)
{
    char src[MAX_PATH], tmp[MAX_PATH]; GetTempPathA(MAX_PATH, tmp);
    uint8_t *por = NULL, pidx[128 * 112];
    if (pt_find(dir, "akuma_portrait", src) && (por = pt_load(src, 128, 112, 1))) {
        uint8_t pal[28][3]; int nc = pt_quant(por, 128 * 112, 28, pal, pidx);
        size_t ln; uint8_t *lrg = pt_game_file("playsele\\lrgmugs1.pal", &ln);
        if (nc && lrg && ln >= 324 * 96) {
            for (int b = 320; b < 324; b++) for (int i = 0; i < 28; i++) memcpy(lrg + b * 96 + (4 + i) * 3, pal[i], 3);
            /* the sprite: per row, runs of transparent (n < 128) and of colours (0x80 | n, then the colours), 0 ends it */
            uint8_t *s = malloc(4 + 112 * (128 + 128 / 64 + 4) * 2), *q = s;
            *q++ = 128; *q++ = 0; *q++ = 112; *q++ = 0;
            for (int y = 0; y < 112; y++) {
                int x = 0;
                while (x < 128) {
                    int op = por[(y * 128 + x) * 4 + 3] >= 128, e = x;
                    while (e < 128 && e - x < 127 && (por[(y * 128 + e) * 4 + 3] >= 128) == op) e++;
                    if (op) { *q++ = (uint8_t)(0x80 | (e - x)); for (int i = x; i < e; i++) *q++ = (uint8_t)(4 + pidx[y * 128 + i]); }
                    else *q++ = (uint8_t)(e - x);
                    x = e;
                }
                *q++ = 0;
            }
            snprintf(g_pt_path[0], MAX_PATH, "%sssf2t_pt_0.bin", tmp);
            snprintf(g_pt_path[1], MAX_PATH, "%sssf2t_pt_1.bin", tmp);
            if (!pt_write(g_pt_path[0], s, q - s) || !pt_write(g_pt_path[1], lrg, ln)) g_pt_path[0][0] = g_pt_path[1][0] = 0;
            else lg("akuma portrait: %s -> 128 x 112, %d colours", src, nc);
            free(s);
        } else lg("akuma portrait: %s not usable (or playsele\\lrgmugs1.pal missing)", src);
        free(lrg);
    }
    /* the face: its own picture, or the top of the portrait */
    uint8_t *mug = NULL;
    if (pt_find(dir, "akuma_mug", src)) mug = pt_load(src, 32, 32, 0);
    else if (por) {
        int x0 = 128, x1 = -1, y0 = 112;
        for (int y = 0; y < 112; y++) for (int x = 0; x < 128; x++) if (por[(y * 128 + x) * 4 + 3] >= 128) {
            if (x < x0) x0 = x;
            if (x > x1) x1 = x;
            if (y < y0) y0 = y;
        }
        if (x1 >= x0) {
            int side = (x1 - x0 + 1) * 11 / 20; if (side < 16) side = 16;
            if (side > 112) side = 112;
            long sx = 0, cnt = 0;   /* centred on the top of the figure (the head) */
            for (int y = y0; y < y0 + side / 2 && y < 112; y++) for (int x = 0; x < 128; x++) if (por[(y * 128 + x) * 4 + 3] >= 128) { sx += x; cnt++; }
            int cx = cnt ? (int)(sx / cnt) : (x0 + x1) / 2, bx = cx - side / 2, by = y0;
            if (bx < 0) bx = 0;
            if (bx + side > 128) bx = 128 - side;
            if (by + side > 112) by = 112 - side;
            mug = malloc(32 * 32 * 4);
            for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
                int sx2 = bx + x * side / 32, sy2 = by + y * side / 32;
                memcpy(mug + (y * 32 + x) * 4, por + (sy2 * 128 + sx2) * 4, 4);
            }
            lg("akuma portrait: face cut from the portrait (%d px at %d,%d)", side, bx, by);
        }
    }
    if (mug) {
        /* like the game's own faces: a 1-pixel grey frame (colour 0) around the picture on their blue (colour 1) */
        static const uint8_t frame[3] = { 49, 49, 49 }, blue[3] = { 20, 33, 49 };
        uint8_t in[30 * 30 * 4];
        for (int y = 0; y < 30; y++) for (int x = 0; x < 30; x++) {
            const uint8_t *p = mug + ((1 + y) * 32 + 1 + x) * 4; uint8_t *o = in + (y * 30 + x) * 4; int a = p[3];
            for (int c = 0; c < 3; c++) o[c] = (uint8_t)((p[c] * a + blue[c] * 4 * (255 - a)) / 255);
            o[3] = 255;
        }
        uint8_t pal[13][3], idx[30 * 30]; int nc = pt_quant(in, 30 * 30, 13, pal, idx);
        FILE *f = fopen("misc\\mugs\\ryumug.pal", "rb"); uint8_t gp[768] = { 0 };
        if (f) { if (fread(gp, 1, 768, f) != 768) memset(gp, 0, 768); fclose(f); }
        if (nc) {
            memcpy(gp, frame, 3); memcpy(gp + 3, blue, 3);
            for (int i = 0; i < 13; i++) memcpy(gp + (2 + i) * 3, pal[i < nc ? i : 0], 3);
            uint8_t pic[4 + 1024] = { 32, 0, 32, 0 };
            for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++)
                pic[4 + y * 32 + x] = (x == 0 || y == 0 || x == 31 || y == 31) ? 0 : (uint8_t)(2 + idx[(y - 1) * 30 + x - 1]);
            snprintf(g_pt_path[2], MAX_PATH, "%sssf2t_pt_2.bin", tmp);
            snprintf(g_pt_path[3], MAX_PATH, "%sssf2t_pt_3.bin", tmp);
            if (!pt_write(g_pt_path[2], pic, sizeof pic) || !pt_write(g_pt_path[3], gp, 768)) g_pt_path[2][0] = g_pt_path[3][0] = 0;
            else lg("akuma face: 32 x 32 with frame, %d colours", nc + 2);
        }
        free(mug);
    }
    free(por);
}
/* the made file for a game file, or NULL */
static const char *portrait_file(const char *n, const char *dir)
{
    static const char *const names[4] = { "playsele\\akuma1.spr", "playsele\\lrgmugs1.pal", "misc\\mugs\\akumug.pic", "misc\\mugs\\akumug.pal" };
    static int done;
    int k = 0; while (k < 4 && _stricmp(n, names[k])) k++;
    if (k == 4) return NULL;
    if (!done) { done = 1; pt_make(dir); }
    return g_pt_path[k][0] ? g_pt_path[k] : NULL;
}
