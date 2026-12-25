/*
 * Akuma's names as pictures: Gouki / Shin Gouki (F1 > System > Japanese names) and Shin Akuma, under the health
 * bar (misc\akunam.spr) and, Gouki only, on the select and VS screens (playsele\dumm.spr, the big name the game
 * loads for Akuma once per select screen, so it can't follow the Shin choice).
 * The game has no such pictures: they are put together from the letters of the other fighters' names, cut out of
 * the game's own name pictures (each letter is a run of joined pixels; its shadow goes with the nearest letter)
 * and written, once per session, to files of the loader's own. "Shin Akuma" needs the user's own Akuma name
 * (mods\misc\akunam.spr): the game has no capital A.
 * Included by loader.c after roster.h (rnc_unpack, box_file).
 */
typedef struct { int w, h; int16_t px[16 * 128]; } NPIC;   /* -1 = transparent */

static int npic_load(const char *name, NPIC *o)
{
    size_t n; uint8_t *s = box_file(name, &n);
    if (!s || n < 4) { free(s); return 0; }
    int w = s[0] | s[1] << 8, h = s[2] | s[3] << 8;
    if (w > 128 || h > 16 || w <= 0 || h <= 0) { free(s); return 0; }
    o->w = w; o->h = h;
    for (int i = 0; i < w * h; i++) o->px[i] = -1;
    size_t q = 4; int x = 0, y = 0;
    while (y < h && q < n) {
        uint8_t c = s[q++];
        if (!c) { y++; x = 0; continue; }
        if (c & 0x80) { for (int i = 0; i < (c & 0x7f) && q < n; i++, x++, q++) if (x < w) o->px[y * w + x] = s[q]; }
        else x += c;
    }
    free(s);
    return 1;
}
/* letter k (0 = leftmost) of a name picture, as its own picture; several indexes joined (a split letter, a dot) */
static int npic_letter(const NPIC *p, const int *idx, int nidx, int shadow1, int shadow2, NPIC *o, int *ox)
{
    static int lab[16 * 128];
    int w = p->w, h = p->h, nl = 0;
    int x0s[64], x1s[64];
    for (int i = 0; i < w * h; i++) lab[i] = 0;
    /* the letters' bodies: 4-connected runs of non-shadow pixels */
    for (int i = 0; i < w * h && nl < 63; i++) {
        int v = p->px[i];
        if (v < 0 || v == shadow1 || v == shadow2 || lab[i]) continue;
        nl++; x0s[nl] = 1 << 20; x1s[nl] = -1;
        int st[16 * 128], sp = 0; st[sp++] = i; lab[i] = nl;
        while (sp) {
            int c = st[--sp], cx = c % w, cy = c / w;
            if (cx < x0s[nl]) x0s[nl] = cx;
            if (cx > x1s[nl]) x1s[nl] = cx;
            const int nb[4] = { cx > 0 ? c - 1 : -1, cx < w - 1 ? c + 1 : -1, cy > 0 ? c - w : -1, cy < h - 1 ? c + w : -1 };
            for (int k = 0; k < 4; k++) {
                int d = nb[k]; if (d < 0 || lab[d]) continue;
                int dv = p->px[d]; if (dv < 0 || dv == shadow1 || dv == shadow2) continue;
                lab[d] = nl; st[sp++] = d;
            }
        }
    }
    /* shadows: each takes the label of the nearest body pixel (grown outwards, step by step) */
    for (int pass = 0; pass < 8; pass++)
        for (int i = 0; i < w * h; i++) {
            if (lab[i] || p->px[i] < 0) continue;
            int cx = i % w, cy = i / w;
            for (int dy = -1; dy <= 1 && !lab[i]; dy++) for (int dx = -1; dx <= 1 && !lab[i]; dx++) {
                int xx = cx + dx, yy = cy + dy;
                if (xx >= 0 && xx < w && yy >= 0 && yy < h && lab[yy * w + xx] > 0) lab[i] = -lab[yy * w + xx];
            }
            if (lab[i] < 0) lab[i] = -lab[i];
        }
    /* order the letters by their left edge (then right edge), as the python study did */
    int ord[64], no = 0;
    for (int l = 1; l <= nl; l++) {
        int cnt = 0; for (int i = 0; i < w * h; i++) if (lab[i] == l) cnt++;
        if (cnt < 4) continue;
        int k = no++;
        while (k > 0 && (x0s[ord[k - 1]] > x0s[l] || (x0s[ord[k - 1]] == x0s[l] && x1s[ord[k - 1]] > x1s[l]))) { ord[k] = ord[k - 1]; k--; }
        ord[k] = l;
    }
    int want[8], minx = 1 << 20, maxx = -1;
    for (int j = 0; j < nidx; j++) { int k = idx[j] < 0 ? no + idx[j] : idx[j]; if (k < 0 || k >= no) return 0; want[j] = ord[k]; }   /* (negative: from the right) */
    for (int i = 0; i < w * h; i++) for (int j = 0; j < nidx; j++) if (lab[i] == want[j]) { int x = i % w; if (x < minx) minx = x; if (x > maxx) maxx = x; }
    if (maxx < 0) return 0;
    o->w = maxx - minx + 1; o->h = h;
    for (int i = 0; i < o->w * h; i++) o->px[i] = -1;
    for (int i = 0; i < w * h; i++) for (int j = 0; j < nidx; j++)
        if (lab[i] == want[j]) o->px[(i / w) * o->w + (i % w) - minx] = p->px[i];
    *ox = minx;
    return 1;
}
typedef struct { char c; const char *file; int idx[2], n; } NGLYPH;
static const NGLYPH g_small[] = {   /* misc\*nam.spr, health bar font */
    { 'G', "misc\\guinam.spr", { 0 }, 1 }, { 'o', "misc\\honnam.spr", { 3 }, 1 }, { 'u', "misc\\guinam.spr", { 1 }, 1 },
    { 'k', "misc\\hawnam.spr", { -1 }, 1 }, { 'i', "misc\\guinam.spr", { 2, 3 }, 2 }, { 'S', "misc\\sagnam.spr", { 0, 1 }, 2 },
    { 'h', "misc\\chunam.spr", { 1, 2 }, 2 }, { 'n', "misc\\chunam.spr", { 4, 5 }, 2 },
};
static const NGLYPH g_big[] = {     /* playsele\*t.spr, select and VS font (slanted) */
    { 'G', "playsele\\guilt.spr", { 0 }, 1 }, { 'o', "playsele\\ehont.spr", { 3 }, 1 }, { 'u', "playsele\\guilt.spr", { 1 }, 1 },
    { 'k', "playsele\\thawt.spr", { -1 }, 1 }, { 'i', "playsele\\guilt.spr", { 2 }, 1 },
};
/* a word from glyphs ('@' = the user's whole Akuma name picture); big = the slanted font */
static int name_build(const char *word, int big, NPIC *out)
{
    const NGLYPH *tab = big ? g_big : g_small; int nt = big ? 5 : 8;
    int sh1 = big ? 129 : 218, sh2 = big ? 129 : 219;
    int H = big ? 16 : 0, x = 0;
    NPIC *parts = calloc(16, sizeof(NPIC)); int px[16], np = 0;
    if (!parts) return 0;
    for (const char *c = word; *c && np < 16; c++) {
        if (*c == ' ') { x += big ? 8 : 5; continue; }
        if (*c == '@') {
            if (!npic_load("misc\\akunam.spr", &parts[np])) { free(parts); return 0; }
            px[np] = x; x += parts[np].w; if (parts[np].h > H) H = parts[np].h; np++; continue;
        }
        const NGLYPH *g = NULL; for (int i = 0; i < nt; i++) if (tab[i].c == *c) g = &tab[i];
        NPIC src; int ox;
        if (!g || !npic_load(g->file, &src) || !npic_letter(&src, g->idx, g->n, sh1, sh2, &parts[np], &ox)) { lg("akuma names: letter '%c' not found", *c); free(parts); return 0; }
        if (np && big) x -= 1;                     /* slanted letters overlap a little, as in the game's names */
        px[np] = x; x += parts[np].w; if (parts[np].h > H) H = parts[np].h; np++;
    }
    if (!np || x > 128) { free(parts); return 0; }
    out->w = x; out->h = H;
    for (int i = 0; i < x * H; i++) out->px[i] = -1;
    for (int k = 0; k < np; k++)
        for (int y = 0; y < parts[k].h; y++) for (int xx = 0; xx < parts[k].w; xx++) {
            int v = parts[k].px[y * parts[k].w + xx];
            if (v >= 0) out->px[y * x + px[k] + xx] = (int16_t)v;
        }
    free(parts);
    return 1;
}
/* written as the game's raw .spr: per row, skips (< 0x80) and literal runs (0x80 | n), the trailing skip too, 0 */
static int npic_write(const NPIC *p, const char *path)
{
    FILE *f = fopen(path, "wb"); if (!f) return 0;
    uint8_t hd[4] = { (uint8_t)p->w, (uint8_t)(p->w >> 8), (uint8_t)p->h, (uint8_t)(p->h >> 8) };
    fwrite(hd, 1, 4, f);
    for (int y = 0; y < p->h; y++) {
        int x = 0;
        while (x < p->w) {
            int s = x; while (x < p->w && p->px[y * p->w + x] < 0 && x - s < 127) x++;
            if (x > s) { fputc(x - s, f); continue; }
            s = x; while (x < p->w && p->px[y * p->w + x] >= 0 && x - s < 127) x++;
            fputc(0x80 | (x - s), f);
            for (int i = s; i < x; i++) fputc(p->px[y * p->w + i], f);
        }
        fputc(0, f);
    }
    fclose(f);
    return 1;
}
/* the file to give the game for these names, NULL = the game's own */
static const char *name_file(const char *word, int big, const char *tag)
{
    static struct { char tag[24]; char path[MAX_PATH]; int ok; } cache[6]; static int nc;
    for (int i = 0; i < nc; i++) if (!strcmp(cache[i].tag, tag)) return cache[i].ok ? cache[i].path : NULL;
    if (nc >= 6) return NULL;
    int i = nc++;
    snprintf(cache[i].tag, sizeof cache[i].tag, "%s", tag);
    NPIC *p = calloc(1, sizeof(NPIC));
    char dir[MAX_PATH]; DWORD k = GetTempPathA(MAX_PATH, dir);
    if (!k || k > MAX_PATH - 40) strcpy(dir, ".\\");
    snprintf(cache[i].path, MAX_PATH, "%sssf2t_%s.spr", dir, tag);
    if (p && !*word) { p->w = 1; p->h = 1; p->px[0] = -1; }   /* an empty picture */
    cache[i].ok = p && (!*word || name_build(word, big, p)) && npic_write(p, cache[i].path);
    lg("akuma names: \"%s\" %s", word, cache[i].ok ? cache[i].path : "could not be made");
    free(p);
    return cache[i].ok ? cache[i].path : NULL;
}
static int g_akuma_name_lifted;            /* the health bar shows a name picture for Akuma (akuma_hud_patch) */
static const char *names_redirect(const char *n)
{
    if (!n) return n;
    if (!_stricmp(n, "misc\\akunam.spr")) {
        /* asked once for each Akuma, player 1's first */
        static int second; int ak[2], p;
        for (int k = 0; k < 2; k++) ak[k] = g_pbase[k] && G8(g_pbase[k] + 0x4f) == 0x10;
        if (ak[0] && ak[1]) { p = second; second ^= 1; } else { p = ak[1]; second = 0; }
        int shin = g_shin[p] && (g_human[p] || HUMAN(p));
        char mb[MAX_PATH]; int own = mod_file(n, mb) == mb;
        const char *r = NULL;
        if (g_jp_names) r = shin ? name_file("Shin Gouki", 0, "shingouki") : name_file("Gouki", 0, "gouki");
        else if (shin && own) r = name_file("Shin @", 0, "shinakuma");
        else if (!own && g_akuma_name_lifted) r = name_file("", 0, "noname");   /* (no picture: nothing, not Ryu's) */
        return r ? r : n;
    }
    if (!_stricmp(n, "playsele\\dumm.spr") && g_jp_names) { const char *r = name_file("Gouki", 1, "gouki_big"); return r ? r : n; }
    return n;
}
