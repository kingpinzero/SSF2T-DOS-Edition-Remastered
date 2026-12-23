/*
 * Akuma's box on the player select screen (F1 > Cheats > Akuma's box in the roster, ini akuma_casella).
 *
 * The game already knows a 17th roster entry: its cursor table (32 bytes per character: big portrait, name and
 * flag pictures, the cursor position, then the character reached with each direction: +0x14 left, +0x16 right,
 * +0x18 up, +0x1a down) has an entry 16 for
 * Akuma, used when the secret code moves the cursor onto him. The loader gives that entry a place on the screen
 * (a box under the world map, above PLAYER SELECT) and points Up from the top row at it, so the game itself moves
 * the 1P/2P cursor there, shows Akuma's portrait and name and picks him. Down goes back to the column it came from.
 *
 * The box is painted into the select screen's background picture (playsele\world.pic) when the game opens it,
 * so the game's cursors are drawn over it as over any other box. Its art: mods\misc\mugs\akumug.pic (the health
 * bar portrait) if the user has one, otherwise a reduction of Akuma's big select portrait (the game's own black
 * silhouette, or the user's mods\playsele\akuma1.spr). Colours are taken from the roster's own palette range
 * (playsele\playbits.pal, entries 161-221), which stays the same during the whole screen.
 * Included by loader.c after mod_file().
 */
#define BOX_X 146                          /* top-left of the box border, game pixels (roster cells: 28 x 32) */
#define BOX_Y 84

/* ---- RNC ProPack method 1 (the game's packer), own implementation */
typedef struct { const uint8_t *d; size_t n, p; uint64_t buf; int cnt; } RNCBITS;
static uint32_t rnc_lw(RNCBITS *b, size_t q) { uint32_t v = 0; for (int i = 0; i < 4; i++) v |= (uint32_t)(q + i < b->n ? b->d[q + i] : 0) << (8 * i); return v; }
static void rnc_adv(RNCBITS *b, int k)
{
    b->buf >>= k; b->cnt -= k;
    if (b->cnt < 16) { b->p += 2; b->buf |= (uint64_t)rnc_lw(b, b->p) << b->cnt; b->cnt += 16; }
}
static uint32_t rnc_rd(RNCBITS *b, int k) { uint32_t r = (uint32_t)(b->buf & ((1u << k) - 1)); rnc_adv(b, k); return r; }
typedef struct { uint16_t code; uint8_t len, val; } RNCCODE;
static int rnc_table(RNCBITS *b, RNCCODE *t)
{
    int num = rnc_rd(b, 5), n = 0; uint8_t ll[32]; uint32_t code = 0;
    for (int i = 0; i < num; i++) ll[i] = (uint8_t)rnc_rd(b, 4);
    for (int k = 1; k <= 16; k++)
        for (int i = 0; i < num; i++)
            if (ll[i] == k) {
                uint32_t c = code >> (16 - k), m = 0;
                for (int j = 0; j < k; j++) m = (m << 1) | ((c >> j) & 1);
                t[n].code = (uint16_t)m; t[n].len = (uint8_t)k; t[n].val = (uint8_t)i; n++;
                code += 1u << (16 - k);
            }
    return n;
}
static int rnc_get(RNCBITS *b, const RNCCODE *t, int n, uint32_t *out)
{
    for (int i = 0; i < n; i++)
        if ((b->buf & ((1u << t[i].len) - 1)) == t[i].code) {
            rnc_adv(b, t[i].len);
            *out = t[i].val < 2 ? t[i].val : ((1u << (t[i].val - 1)) | rnc_rd(b, t[i].val - 1));
            return 1;
        }
    return 0;
}
/* unpacks in place of a malloc'd buffer when the data is RNC-packed; returns 0 on a damaged file */
static int rnc_unpack(uint8_t **data, size_t *size)
{
    uint8_t *s = *data;
    if (*size < 18 || memcmp(s, "RNC\x01", 4)) return 1;
    uint32_t usize = (uint32_t)s[4] << 24 | s[5] << 16 | s[6] << 8 | s[7];
    if (usize > (16u << 20)) return 0;
    uint8_t *o = malloc(usize + 1); size_t on = 0;
    RNCBITS b = { s + 18, *size - 18, 0, 0, 16 };
    b.buf = rnc_lw(&b, 0);
    rnc_adv(&b, 2);
    RNCCODE raw[32], dist[32], len[32];
    while (on < usize) {
        int nr = rnc_table(&b, raw), nd = rnc_table(&b, dist), nl = rnc_table(&b, len);
        int cnt = (int)rnc_rd(&b, 16);
        for (;;) {
            uint32_t k;
            if (!rnc_get(&b, raw, nr, &k)) { free(o); return 0; }
            if (k) {
                if (on + k > usize || b.p + k > b.n) { free(o); return 0; }
                memcpy(o + on, b.d + b.p, k); on += k; b.p += k;
                b.cnt -= 16; b.buf &= ((uint64_t)1 << b.cnt) - 1;
                b.buf |= (uint64_t)rnc_lw(&b, b.p) << b.cnt; b.cnt += 16;
            }
            if (--cnt <= 0) break;
            uint32_t off, n;
            if (!rnc_get(&b, dist, nd, &off) || !rnc_get(&b, len, nl, &n)) { free(o); return 0; }
            off += 1; n += 2;
            if (off > on) { free(o); return 0; }
            for (uint32_t i = 0; i < n && on < usize; i++, on++) o[on] = o[on - off];
        }
    }
    free(s); *data = o; *size = usize;
    return 1;
}

/* a game file as the game would get it (mods folder first), unpacked */
static uint8_t *box_file(const char *name, size_t *size)
{
    char mb[MAX_PATH]; const char *m = mod_file(name, mb);
    char b[MAX_PATH]; m = map_path(m, b);
    FILE *f = fopen(m, "rb"); if (!f) return NULL;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = n > 0 ? malloc(n) : NULL;
    if (d && fread(d, 1, n, f) != (size_t)n) { free(d); d = NULL; }
    fclose(f);
    if (!d) return NULL;
    *size = n;
    if (!rnc_unpack(&d, size)) { free(d); return NULL; }
    return d;
}

/* the 26 x 30 picture inside the box, as RGB (0-63) and a mask of what is drawn */
static int box_art(uint8_t rgb[30][26][3], uint8_t on[30][26])
{
    char mb[MAX_PATH]; size_t n, pn;
    if (mod_file("misc\\mugs\\akumug.pic", mb) == mb) {
        uint8_t *p = box_file("misc\\mugs\\akumug.pic", &n), *pal = box_file("misc\\mugs\\akumug.pal", &pn);
        int ok = p && pal && n >= 4 + 32 * 32 && pn >= 48 && p[0] == 32 && p[2] == 32;
        if (ok)
            for (int y = 0; y < 30; y++) for (int x = 0; x < 26; x++) {
                int v = p[4 + (y + 1) * 32 + x + 3];
                for (int c = 0; c < 3; c++) rgb[y][x][c] = pal[(v * 3 + c) % pn] & 63;
                on[y][x] = 1;
            }
        free(p); free(pal);
        if (ok) return 1;
    }
    /* the big select portrait (128 x 112, colours 0-31 of block 320 of lrgmugs1.pal), its head reduced */
    uint8_t *s = box_file("playsele\\akuma1.spr", &n), *pal = box_file("playsele\\lrgmugs1.pal", &pn);
    if (!s || !pal || n < 4 || pn < 321 * 96) { free(s); free(pal); return 0; }
    int w = s[0] | s[1] << 8, h = s[2] | s[3] << 8;
    if (w > 256 || h > 256) { free(s); free(pal); return 0; }
    static int16_t img[256 * 256];
    for (int i = 0; i < w * h; i++) img[i] = -1;
    size_t q = 4; int x = 0, y = 0;
    while (y < h && q < n) {
        uint8_t c = s[q++];
        if (!c) { y++; x = 0; continue; }
        if (c & 0x80) { for (int i = 0; i < (c & 0x7f) && q < n; i++, x++, q++) if (x < w) img[y * w + x] = s[q]; }
        else x += c;
    }
    /* head: x 22-104, y 8-103 of the portrait, averaged into 26 x 30 */
    for (int by = 0; by < 30; by++) for (int bx = 0; bx < 26; bx++) {
        int x0 = 22 + bx * 83 / 26, x1 = 22 + (bx + 1) * 83 / 26, y0 = 8 + by * 96 / 30, y1 = 8 + (by + 1) * 96 / 30;
        int sum[3] = { 0, 0, 0 }, cnt = 0, tot = 0;
        for (int yy = y0; yy < y1; yy++) for (int xx = x0; xx < x1; xx++) {
            tot++;
            if (xx >= w || yy >= h || img[yy * w + xx] < 0) continue;
            const uint8_t *c = pal + 320 * 96 + (img[yy * w + xx] & 31) * 3;
            for (int k = 0; k < 3; k++) sum[k] += c[k] & 63;
            cnt++;
        }
        on[by][bx] = cnt * 2 >= tot;
        for (int k = 0; k < 3; k++) rgb[by][bx][k] = (uint8_t)(cnt ? sum[k] / cnt : 0);
    }
    free(s); free(pal);
    return 1;
}

/* playsele\world.pic with the box painted in, written once per session to a file of the loader's own */
static char g_box_world[MAX_PATH];
static const char *box_world(void)
{
    static int tried;
    if (tried) return g_box_world[0] ? g_box_world : NULL;
    tried = 1;
    size_t n, pn;
    uint8_t *pic = box_file("playsele\\world.pic", &n), *pal = box_file("playsele\\playbits.pal", &pn);
    uint8_t rgb[30][26][3], on[30][26];
    if (!pic || n != 4 + 320 * 200 || !pal || pn < 768 || !box_art(rgb, on)) {
        lg("akuma box: pictures not found, no box");
        free(pic); free(pal); return NULL;
    }
    uint8_t *v = pic + 4;
    /* the roster's colours: 161-221; 211 is the cells' border, 214 a dark fill for what the art leaves empty */
    for (int y = 0; y < 32; y++) for (int x = 0; x < 28; x++) {
        uint8_t c = 211;
        if (y > 0 && y < 31 && x > 0 && x < 27) {
            int by = y - 1, bx = x - 1, best = 1 << 30;
            int r = on[by][bx] ? rgb[by][bx][0] : 6, g = on[by][bx] ? rgb[by][bx][1] : 8, b = on[by][bx] ? rgb[by][bx][2] : 22;
            for (int i = 161; i <= 221; i++) {
                int dr = (pal[i * 3] & 63) - r, dg = (pal[i * 3 + 1] & 63) - g, db = (pal[i * 3 + 2] & 63) - b;
                int d = dr * dr * 3 + dg * dg * 4 + db * db * 2;
                if (d < best) { best = d; c = (uint8_t)i; }
            }
        }
        v[(BOX_Y + y) * 320 + BOX_X + x] = c;
    }
    char dir[MAX_PATH]; DWORD k = GetTempPathA(MAX_PATH, dir);
    if (!k || k > MAX_PATH - 32) strcpy(dir, ".\\");
    snprintf(g_box_world, MAX_PATH, "%sssf2t_world.pic", dir);
    FILE *f = fopen(g_box_world, "wb");
    if (!f || fwrite(pic, 1, n, f) != n) { g_box_world[0] = 0; lg("akuma box: cannot write %s", g_box_world); }
    else lg("akuma box: select background with the box -> %s", g_box_world);
    if (f) fclose(f);
    free(pic); free(pal);
    return g_box_world[0] ? g_box_world : NULL;
}
/* my_CreateFileA: the select background, with the box when it is on */
static const char *box_redirect(const char *n)
{
    if (!g_akuma_box || !n || _stricmp(n, "playsele\\world.pic")) return n;
    const char *w = box_world();
    return w ? w : n;
}

/* ---- the cursor table */
static uint32_t g_box_tab;                 /* orig address of entry 0, 0 = not found */
static int16_t g_box_saved[8], g_box_saved16[6];
static void box_find(void)
{
    /* the neighbour words of the 16 entries: left, right, then the other row twice (top row 0-7, bottom row 8-15) */
    uint8_t *c = G(0x200000), *e = G(0x2f0000) - 32 * 17;
    /* (the page of the game's IRQ counters is armed as PAGE_GUARD by the loader now and then: touching it from
       this thread disarms it or faults, so the scan steps over it) */
    uint8_t *gp = G(V->tick_counter & ~0xfffu);
    for (uint8_t *q = c; q < e; q += 2) {
        if (q + 32 * 17 > gp && q < gp + 0x1000) { q = gp + 0x1000 - 2; continue; }
        int ok = 1;
        for (int i = 0; i < 16 && ok; i++) {
            const int16_t *nb = (const int16_t *)(q + i * 32 + 0x14);
            int row = i / 8, col = i % 8;
            if (nb[0] != row * 8 + (col + 7) % 8 || nb[1] != row * 8 + (col + 1) % 8 || nb[2] != (i ^ 8) || nb[3] != (i ^ 8)) ok = 0;
        }
        if (ok) { g_box_tab = (uint32_t)(q - c) + 0x200000; break; }
    }
    { static int nl; if (g_box_tab || !nl++) lg("akuma box: cursor table %s %06x", g_box_tab ? "at" : "not found yet", g_box_tab); }
    if (!g_box_tab) return;
    for (int i = 0; i < 8; i++) g_box_saved[i] = (int16_t)G16(g_box_tab + i * 32 + 0x18);
    for (int i = 0; i < 6; i++) g_box_saved16[i] = (int16_t)G16(g_box_tab + 16 * 32 + 0x10 + 2 * i);
}
/* once per tick, UI thread: the table follows the option; Down from the box returns to the column it came from */
static void box_frame(void)
{
    if (!V) return;
    if (!g_box_tab) {   /* the table is filled when the game sets up its screens: looked for again now and then */
        static int wait; if (++wait < 70) return;
        wait = 0; box_find(); if (!g_box_tab) return;
    }
    static int applied = -1; static uint32_t prevc[2] = { 99, 99 };
    uint32_t e16 = g_box_tab + 16 * 32;
    if (applied != g_akuma_box) {
        applied = g_akuma_box;
        for (int i = 0; i < 8; i++) G16(g_box_tab + i * 32 + 0x18) = (uint16_t)(g_akuma_box ? 16 : g_box_saved[i]);   /* Up */
        if (g_akuma_box) {
            G16(e16 + 0x10) = BOX_X - 1; G16(e16 + 0x12) = BOX_Y;   /* (the cursor sits one pixel left of the border) */
            G16(e16 + 0x14) = 16; G16(e16 + 0x16) = 16; G16(e16 + 0x18) = 16; G16(e16 + 0x1a) = 3;   /* Down: see below */
        } else for (int i = 0; i < 6; i++) G16(e16 + 0x10 + 2 * i) = (uint16_t)g_box_saved16[i];
        lg("akuma box: %s", g_akuma_box ? "on" : "off");
    }
    if (!g_akuma_box) return;
    for (int p = 0; p < 2; p++) {
        uint32_t c = G32(V->select_cursor + 4 * p);
        if (c == 16 && prevc[p] < 16 && GetTickCount() - g_last_key_ms > 1500) {
            /* nobody pressed anything: the attract demo's computer moved Up into the box. Akuma is secret and has
               no stage of his own (the game would stop with "Unable to Open File"): back where it came from */
            G32(V->select_cursor + 4 * p) = prevc[p];
            static int nd; if (nd++ < 10) lg("akuma box: player %d, the demo moved into the box: back to %u", p + 1, prevc[p]);
            continue;
        }
        if (c == 16 && prevc[p] < 8) G16(e16 + 0x1a) = (uint16_t)prevc[p];
        if (c != prevc[p] && (c == 16 || prevc[p] == 16)) { static int nl; if (nl++ < 40) lg("akuma box: player %d cursor %u -> %u", p + 1, prevc[p], c); }
        prevc[p] = c;
    }
}
