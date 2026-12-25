/*
 * Akuma's box and the "?" (random) box on the player select screen and in VS CHALLENGE
 * (F1 > Cheats > Akuma and "?" on the select screen, ini akuma_casella).
 *
 * The game keeps a table with an entry for each of its 17 characters (32 bytes: big portrait, name and flag
 * pictures, +0x10/+0x12 the cursor's position, then the character reached with each direction: +0x14 left, +0x16
 * right, +0x18 up, +0x1a down), filled when a select screen opens: arcade (screen 1) and VS (screen 4) use the same
 * table and the same code with other values. Entry 16 is Akuma, reached by the game only with the secret code.
 *
 * Akuma: the loader gives entry 16 a cell of the grid (right of M. Bison; in VS the free corner right of Guile) and
 * points the neighbours at it, so the game itself moves the cursors there, shows him and picks him.
 * "?" (left of Ken; in VS the corner left of Ryu): there is no 18th entry, so while a player is on it his cursor goes
 * round the 16 fighters at random, a few times a second, and the entry of the one he is on is given the "?" cell's
 * position and neighbours: the frame stays on the "?", the portraits spin, and a button takes the fighter of that moment.
 *
 * The two cells are painted into the grid pictures (playsele\mugs1.spr and mugs2.spr) when the game opens them. The
 * "?" is the game's own (last cell of playsele\mugs3.pic); Akuma's art: mods\misc\mugs\akumug.pic (the health bar
 * portrait) if the user has one, otherwise a reduction of his big select portrait (the game's own black silhouette,
 * or the user's mods\playsele\akuma1.spr), in the roster's own palette range (playsele\playbits.pal, 161-221).
 * Included by loader.c after mod_file().
 */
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

/* a 28 x 32 cell with Akuma's picture, in the grid's colours (211 is the cells' border) */
static int box_cell(uint8_t cell[32][28], const uint8_t *pal)
{
    uint8_t rgb[30][26][3], on[30][26];
    if (!box_art(rgb, on)) return 0;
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
        cell[y][x] = c;
    }
    return 1;
}
/* the game's sprites: width, height, then for each row runs of "skip n" (1-127) and "n pixels" (0x80 | n), 0 = end of row */
static int16_t *spr_read(const char *name, int *w, int *h)
{
    size_t n, q = 4; uint8_t *s = box_file(name, &n);
    if (!s || n < 4) { free(s); return NULL; }
    *w = s[0] | s[1] << 8; *h = s[2] | s[3] << 8;
    int16_t *im = *w > 0 && *h > 0 && *w <= 320 && *h <= 200 ? malloc(sizeof(int16_t) * *w * *h) : NULL;
    if (!im) { free(s); return NULL; }
    for (int i = 0; i < *w * *h; i++) im[i] = -1;
    for (int x = 0, y = 0; y < *h && q < n;) {
        uint8_t c = s[q++];
        if (!c) { y++; x = 0; }
        else if (c & 0x80) { for (int i = 0; i < (c & 0x7f) && q < n; i++, x++, q++) if (x < *w) im[y * *w + x] = s[q]; }
        else x += c;
    }
    free(s); return im;
}
static int spr_write(const char *path, const int16_t *im, int w, int h)
{
    FILE *f = fopen(path, "wb"); if (!f) return 0;
    fputc(w & 255, f); fputc(w >> 8, f); fputc(h & 255, f); fputc(h >> 8, f);
    for (int y = 0; y < h; y++) {
        const int16_t *r = im + y * w; int x = 0;
        while (x < w) {
            int e = x, on = r[x] >= 0;
            while (e < w && (r[e] >= 0) == on && e - x < 127) e++;
            if (!on) fputc(e - x, f);   /* (to the end of the row too: the game counts on it) */
            else { fputc(0x80 | (e - x), f); for (int i = x; i < e; i++) fputc(r[i], f); }
            x = e;
        }
        fputc(0, f);
    }
    int ok = !ferror(f); fclose(f); return ok;
}
/* the grid picture k (0 = arcade, 1 = VS) with the two cells added, made once per session into a file of the loader's own */
static const char *box_grid(int k)
{
    static char path[2][MAX_PATH]; static int tried[2];
    if (tried[k]) return path[k][0] ? path[k] : NULL;
    tried[k] = 1;
    size_t pn, mn; int w = 0, h = 0;
    uint8_t *pal = box_file("playsele\\playbits.pal", &pn), *m3 = box_file("playsele\\mugs3.pic", &mn), ak[32][28];
    int16_t *im = spr_read(k ? "playsele\\mugs2.spr" : "playsele\\mugs1.spr", &w, &h), *o = NULL;
    int ok = pal && pn >= 768 && m3 && mn >= 4 + 460 * 32 && (m3[0] | m3[1] << 8) == 460 && im && w == (k ? 320 : 220) && h == (k ? 200 : 63) && box_cell(ak, pal);
    if (ok) {
        /* arcade: the grid (8 x 2 cells of 27 x 31) gets a column on each side; VS: the 1P and 2P labels at the sides of the
           first row (the cursors say it already) make room for the cells */
        int nw = k ? 320 : 272, dx = k ? 0 : 27, qx = k ? 79 : 0, ax = k ? 214 : 243, cy = k ? 28 : 31;
        o = malloc(sizeof(int16_t) * nw * h);
        for (int i = 0; i < nw * h; i++) o[i] = -1;
        for (int y = 0; y < h; y++) for (int x = 0; x < w && x + dx < nw; x++) if (im[y * w + x] >= 0) o[y * nw + x + dx] = im[y * w + x];
        if (k) for (int y = 44; y < 60; y++) { for (int x = 78; x < 106; x++) if (y < 59) o[y * nw + x] = -1; for (int x = 215; x < 244; x++) if (y < 59) o[y * nw + x] = -1; }
        for (int y = 0; y < 32 && cy + y < h; y++) for (int x = 0; x < 28; x++) {
            o[(cy + y) * nw + qx + x] = m3[4 + y * 460 + 432 + x];
            o[(cy + y) * nw + ax + x] = ak[y][x];
        }
        char dir[MAX_PATH]; DWORD n = GetTempPathA(MAX_PATH, dir);
        if (!n || n > MAX_PATH - 32) strcpy(dir, ".\\");
        snprintf(path[k], MAX_PATH, "%sssf2t_mugs%d.spr", dir, k + 1);
        if (!spr_write(path[k], o, nw, h)) path[k][0] = 0;
    }
    lg("akuma box: %s grid with the two cells -> %s", k ? "VS" : "arcade", path[k][0] ? path[k] : "not made");
    free(pal); free(m3); free(im); free(o);
    return path[k][0] ? path[k] : NULL;
}

/* ---- the table (1.6). g_box_on: the grid the game loaded has the cells (the option counts from the next screen) */
#define BOX_TAB 0x2c9040
#define BOX_SCREEN 0x2c903c                /* 1 arcade select, 2 arcade map, 4 VS */
#define BOX_VS 0x21d060                    /* the game's own values for VS: 17 words each of x, y, left, right, up, down */
#define BOX_AR 0x21d12c                    /* arcade: left, right, up and down (positions are computed) */
static int g_box_on[2], g_rnd[2], g_sel_btn[2];          /* g_rnd: player n is on the "?"; g_sel_btn: the last button he pressed, 0-5 */
static int box_16(void) { return V && !strncmp(V->name, "1.6", 3); }
static void box_byte(uint32_t a, uint8_t v)
{
    if (G8(a) == v) return;
    DWORD old; VirtualProtect(G(a), 1, PAGE_EXECUTE_READWRITE, &old); G8(a) = v; FlushInstructionCache(GetCurrentProcess(), G(a), 1);
}
/* my_CreateFileA: the grid pictures, with the cells when the option is on */
static const char *box_redirect(const char *n)
{
    int k = !n ? -1 : !_stricmp(n, "playsele\\mugs1.spr") ? 0 : !_stricmp(n, "playsele\\mugs2.spr") ? 1 : -1;
    if (k < 0 || !box_16()) return n;
    const char *w = g_akuma_box ? box_grid(k) : NULL;
    g_box_on[k] = w != NULL;
    if (!k && G8(0x152480) == 0x6a) {   /* arcade (all "push" of a constant): the grid's x, and the flags and countries a little higher */
        static const uint32_t flag[2] = { 0x1515b9, 0x1519b2 }, text[2] = { 0x1515dd, 0x1519d3 };
        box_byte(0x152481, w ? 0x33 - 27 : 0x33);
        for (int p = 0; p < 2; p++) {
            if (G8(flag[p]) == 0x68) box_byte(flag[p] + 1, w ? 0x94 - 3 : 0x94);
            if (G8(text[p]) == 0x68) box_byte(text[p] + 1, w ? 0xa4 - 5 : 0xa4);
        }
    }
    return w ? w : n;
}

static uint32_t box_rand(void)
{
    static uint32_t s; if (!s) s = GetTickCount() * 2654435761u | 1;
    s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s >> 3;
}
/* Game thread (frame_ready), between two frames of the select screens. */
static void box_tick(void)
{
    static uint32_t prevc[2] = { 99, 99 }, next, spin[2], wait[2];
    if (!box_16()) return;
    int scr = G16(BOX_SCREEN), vs = scr == 4;
    if ((scr != 1 && !vs) || !g_box_on[vs]) { g_rnd[0] = g_rnd[1] = 0; return; }
    /* what the table should say: x, y, left, right, up, down; 17 = the "?" (the direction towards it) */
    int16_t t[18][6];
    for (int i = 0; i < 17; i++) for (int k = 0; k < 6; k++)
        t[i][k] = vs ? (int16_t)(G16(BOX_VS + k * 34 + i * 2) + (k == 0 ? 0x4f : k == 1 ? 0x1c : 0))
                     : k == 0 ? 50 + 27 * (i % 8) : k == 1 ? 137 + 31 * (i / 8) : (int16_t)G16(BOX_AR + (k > 4 ? 2 : k - 2) * 34 + i * 2);
    int16_t cells[2][2][6] = {   /* "?", Akuma */
        { { 23, 168, 16, 8, 0, 0 }, { 266, 168, 15, 17, 7, 7 } },
        { { 78, 28, 16, 0, 14, 6 }, { 213, 28, 3, 17, 15, 7 } } };
    memcpy(t[17], cells[vs][0], 12); memcpy(t[16], cells[vs][1], 12);
    if (vs) { t[0][2] = 17; t[3][3] = 16; t[6][4] = 17; t[7][4] = 16; t[14][5] = 17; t[15][5] = 16; }
    else { t[8][2] = 17; t[15][3] = 16; }

    static uint32_t was[2];
    for (int p = 0; p < 2 && g_pbase[p]; p++) {   /* the fighter's input word: Jab 0x10, Strong 0x20, Fierce 0x40, kicks 0x100-0x400; two together count as Jab, as in the game */
        int b = G16(g_pbase[p] + 0x64) & 0x770;
        if (b && was[p] == 4) {
            g_sel_btn[p] = 0;
            for (int k = 0; k < 6; k++) if (b == (k < 3 ? 0x10 << k : 0x100 << (k - 3))) g_sel_btn[p] = k;
        }
        was[p] = G32(V->select_cursor + 0x10 + 4 * p);
    }
    int nokey = GetTickCount() - g_last_key_ms > 1500 && G32(AK_ENCOUNTER) != 1;
    for (int p = 0; p < 2; p++) {
        uint32_t cp = V->select_cursor + 4 * p, c = G32(cp), pc = prevc[p];
        int choosing = G32(V->select_cursor + 0x10 + 4 * p) == 4;
        if (!choosing || c > 16) { if (g_rnd[p] && c <= 16) lg("random: player %d gets fighter %u", p + 1, c); g_rnd[p] = 0; prevc[p] = c; continue; }
        int in = 0;
        if (g_rnd[p] && c != spin[p]) g_rnd[p] = 0;   /* the game moved him off the "?" */
        else if (!g_rnd[p] && c != pc && pc <= 16 && c == next)
            for (int d = 2; d < 6; d++) if (t[pc][d] == 17) { g_rnd[p] = in = 1; spin[p] = c; wait[p] = 0; }
        if (nokey && pc < 16 && (c == 16 || in)) {
            /* nobody pressed anything: the attract demo's computer moved into a box. Akuma is secret and has no stage
               of his own (the game would stop with "Unable to Open File"): back where it came from */
            G32(cp) = pc; g_rnd[p] = 0;
            static int nd; if (nd++ < 10) lg("akuma box: player %d, the demo moved into the box: back to %u", p + 1, pc);
            continue;
        }
        if (g_rnd[p]) {
            uint32_t oc = G32(V->select_cursor + 4 * (p ^ 1));
            if (++wait[p] >= 5 || c == oc) {
                uint32_t r; do r = box_rand() % 16; while (r == c || r == oc);
                wait[p] = 0; spin[p] = c = r; G32(cp) = r;
            }
        }
        if (c != pc && (c == 16 || pc == 16)) { static int nl; if (nl++ < 40) lg("akuma box: player %d cursor %u -> %u", p + 1, pc, c); }
        prevc[p] = c;
    }
    /* only while somebody is choosing, and once more after the last choice: the HANDICAP screen after VS puts its flags'
       positions in this same table, and moves from stage to stage with its directions: the game's own by then
       (Akuma has no stage) */
    static int busy; int now = G32(V->select_cursor + 0x10) == 4 || G32(V->select_cursor + 0x14) == 4;
    if (!now && !busy) return;
    busy = now;
    if (!now) for (int i = 0; i < 16; i++) for (int k = 2; k < 6; k++)
        t[i][k] = (int16_t)(vs ? G16(BOX_VS + k * 34 + i * 2) : G16(BOX_AR + (k > 4 ? 2 : k - 2) * 34 + i * 2));
    /* the fighter that a move to the "?" lands on first: one that no neighbour of the "?" reaches with another direction */
    do next = box_rand() % 16; while (next == G32(V->select_cursor) || next == G32(V->select_cursor + 4)
        || (vs ? next == 0 || next == 1 || next == 3 || next == 4 || next == 6 || next == 8 || next == 14 || next == 2 || next == 7
               : next == 8 || next == 9 || next == 0 || next == 15 || next == 7));
    for (int i = 0; i < 17; i++) {
        const int16_t *e = (g_rnd[0] && spin[0] == (uint32_t)i) || (g_rnd[1] && spin[1] == (uint32_t)i) ? t[17] : t[i];
        for (int k = 0; k < 6; k++) {
            uint16_t v = (uint16_t)(k > 1 && e[k] == 17 ? (int)next : e[k]);
            if (G16(BOX_TAB + i * 32 + 0x10 + 2 * k) != v) G16(BOX_TAB + i * 32 + 0x10 + 2 * k) = v;
        }
    }
}
