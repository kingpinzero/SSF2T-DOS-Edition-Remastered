/*
 * Widescreen in fights (F1 > Video, ini widescreen; game 1.6).
 *
 * In a fight the game draws the whole scene into a picture as wide as the stage (0x21ecac: 384 to 640 pixels), kept
 * within a clipping rectangle of 320 around the camera (0x21d974, its centre), then copies those 320 columns to the
 * screen. The loader widens the rectangle to 426 (16:9) while the game draws, and copies 426 columns to a wide screen
 * of its own. Only drawing changes: the camera, the walls and the rules are the game's, and the rectangle is put back
 * before the game goes on, so a fight goes exactly as in 4:3. At the ends of the stage the wide view stops at the last
 * column, so the play area is then to one side; bars and texts are moved to stay in the middle.
 * A few things are not sprites: Ryu's clouds, the floors, some far layers, the back of Vega's stage. The game copies them
 * 320 columns at a time, so those are done here.
 */
#define WIDE_W 426
#define WIDE_CAM 0x21d974
#define WIDE_CL 0x21d986
#define WIDE_CR 0x21d98a
#define WIDE_STRIDE 0x2dd9a4
#define WIDE_STAGE(n) ((WIDE_STAGES >> (n) & 1) != 0)
#define WIDE_STAGES 0xffff
static int g_wide_opt, g_wide_draw, g_wide_x;      /* the option; the game is drawing wide now; first column shown */
static volatile int g_wide_show;                   /* the last picture is wide (g_wvga) */
static uint8_t g_wvga[WIDE_W * 200];
static void (__cdecl *g_w_render)(void), (__cdecl *g_w_hud)(void), (__cdecl *g_w_finish)(void);
/* SUPER COMBO FINISH: the game leaves the stage for a picture of rays of its own (0x21edb8), 320 columns wide, drawing
   straight into it, and goes back to the stage at the end (0x168330 puts back all that 0x1683b0 changed). In a wide fight
   it gets a copy with 53 more columns on each side. The rays all start from the middle and have one colour each, so a new
   column takes the colour found on the way to the middle. */
#define FIN_H 224
static uint8_t g_fin[4 + WIDE_W * FIN_H], g_fin0[4 + WIDE_W * FIN_H];   /* g_fin0: clean, see wide_render */
static int wide_ok(int stride);
static void __cdecl wide_finish(void)
{
    int stage = G32(WIDE_STRIDE), was = (int16_t)G16(0x2dfcf8);
    g_w_finish();
    if (was == -1 && G16(0x2dfcf8) == 0) lg("super combo finish at %ld", (long)g_frames);
    if (!wide_ok(stage) || was != -1 || G16(0x2dfcf8) != 0 || G32(WIDE_STRIDE) != 320) return;
    const uint8_t *s = (const uint8_t *)(uintptr_t)G32(0x21ecac); int m = (WIDE_W - 320) / 2;
    memcpy(g_fin, s, 4); g_fin[0] = WIDE_W & 255; g_fin[1] = WIDE_W >> 8;
    for (int y = 0; y < FIN_H; y++) {
        uint8_t *d = g_fin + 4 + y * WIDE_W; const uint8_t *r = s + 4;
        memcpy(d + m, r + y * 320, 320);
        for (int x = 0; x < m; x++) {   /* m - x columns outside: the point of the same ray on the picture's edge */
            int yy = 100 + (y - 100) * 160 / (160 + m - x);
            d[x] = r[yy * 320]; d[WIDE_W - 1 - x] = r[yy * 320 + 319];
        }
    }
    memcpy(g_fin0, g_fin, sizeof g_fin);
    G32(0x21ecac) = (uint32_t)(uintptr_t)g_fin;
    G32(WIDE_STRIDE) = WIDE_W; G16(0x2dd99c) = WIDE_W;
    G16(WIDE_CL) = 0; G16(WIDE_CR) = WIDE_W;
    G16(0x2df71e) = (uint16_t)(G16(0x2df71e) - m);          /* where the stage's columns fall on the picture */
    ((void (__cdecl *)(void))G(0x1ea998))();                 /* the game's table of the rows, for the new width */
    /* the strip of floor (320 x 16 at row 182) that the game puts back at every picture: taken again from the copy, or it
       would go into the game's own picture with the wrong width, and spoil it for the next time */
    ((void (__cdecl *)(uint32_t, uint32_t, int, int, int, int))G(0x167da4))(G32(0x21ecac), G32(0x21edbc), m, 182, 320, 16);
}

/* A stage narrower than the wide view (Cammy's: 384): for the time of a picture the game draws in a scene of the loader's,
   32 columns wider on each side. The game's scene is copied in the middle and its edges go on mirrored; the game keeps
   its own columns, those on the left are before its first one. */
#define NAR_M 32
#define NAR_W (384 + 2 * NAR_M)
static uint8_t g_nar[4 + NAR_W * 226];
static int g_wide_nar, g_nar_ok;                   /* drawing there now; the routines for it were found */
static int wide_ok(int stride) { return g_wide_opt && WIDE_STAGE(G16(0x2d85ce)) && (stride >= WIDE_W || (stride == 384 && g_nar_ok)); }
static void wide_mirror(int y0, int y1)
{
    if (y0 < 0) y0 = 0;
    if (y1 > 224) y1 = 224;
    for (int y = y0; y < y1; y++) { uint8_t *d = g_nar + 4 + NAR_M + y * NAR_W; for (int x = 0; x < NAR_M; x++) { d[-1 - x] = d[x]; d[384 + x] = d[383 - x]; } }
}
static void wide_stride(int n) { G32(WIDE_STRIDE) = n; G16(0x2dd99c) = (uint16_t)n; ((void (__cdecl *)(void))G(0x1ea998))(); }
static void __cdecl wide_render(void)
{
    int stride = G32(WIDE_STRIDE), cam = G32(WIDE_CAM), cl = G16(WIDE_CL), cr = G16(WIDE_CR); uint32_t scene = G32(0x21ecac);
    int fin = stride == WIDE_W && scene == (uint32_t)(uintptr_t)g_fin, nar = 0;
    g_wide_draw = fin || (wide_ok(stride) && cr - cl == 320);
    if (g_wide_draw) {
        /* the columns the camera can show in 4:3, from wall to wall: the wide view stays within them when there are enough */
        int reach = 160 + (int)(200 * *(float *)G(0x2df724)), lo = 0, hi = stride;
        if (!fin && 2 * reach >= WIDE_W && 2 * reach < stride) { lo = stride / 2 - reach; hi = stride / 2 + reach; }
        if (!fin && stride < WIDE_W) { nar = 1; lo = -NAR_M; hi = 384 + NAR_M; }
        int x = cam - WIDE_W / 2; if (x > hi - WIDE_W) x = hi - WIDE_W; if (x < lo) x = lo;
        if (fin) {   /* (the game's strip leaves out the sides: the shadows there are wiped here, with the whole picture) */
            G32(WIDE_CAM) = WIDE_W / 2; memcpy(g_fin, g_fin0, sizeof g_fin);
        }
        if (nar) {
            for (int y = 0; y < 224; y++) memcpy(g_nar + 4 + NAR_M + y * NAR_W, (uint8_t *)(uintptr_t)scene + 4 + y * 384, 384);
            wide_mirror(0, 224);
            G32(0x21ecac) = (uint32_t)(uintptr_t)(g_nar + NAR_M); wide_stride(NAR_W);
        }
        g_wide_nar = nar; g_wide_x = x; G16(WIDE_CL) = (uint16_t)x; G16(WIDE_CR) = (uint16_t)(x + WIDE_W);
    }
    g_w_render();
    g_wide_nar = 0;
    if (nar) { G32(0x21ecac) = scene; wide_stride(384); }
    /* (the last picture of the finish has put the stage's rectangle back itself) */
    if (g_wide_draw && fin && G32(WIDE_STRIDE) != WIDE_W) { G32(WIDE_CAM) = cam; g_wide_draw = 0; }
    if (g_wide_draw) { G32(WIDE_CAM) = cam; G16(WIDE_CL) = (uint16_t)cl; G16(WIDE_CR) = (uint16_t)cr; g_wide_draw = 0; }
}
/* The game's drawing routines take a column as a positive word: in the narrow stage's scene they get it counted from the
   scene's first column (the margin's) instead of the game's. to, picture, x, y, width, height (the last two not always) */
#define NAR_PRIM(n) static void (__cdecl *g_w_p##n)(uint32_t, uint32_t, int, int, int, int); \
    static void __cdecl wide_p##n(uint32_t to, uint32_t pic, int x, int y, int w, int h) \
    { \
        if (!g_wide_nar || to != (uint32_t)(uintptr_t)(g_nar + NAR_M)) { g_w_p##n(to, pic, x, y, w, h); return; } \
        G16(WIDE_CL) += NAR_M; G16(WIDE_CR) += NAR_M; g_w_p##n(to - NAR_M, pic, x + NAR_M, y, w, h); G16(WIDE_CL) -= NAR_M; G16(WIDE_CR) -= NAR_M; \
    }
NAR_PRIM(0) NAR_PRIM(1) NAR_PRIM(2) NAR_PRIM(3) NAR_PRIM(4)
/* a picture as wide as the narrow stage (Cammy's sky): its edges go on mirrored too */
static void (__cdecl *g_w_pic)(uint32_t, const uint16_t *, int, int);
static void __cdecl wide_pic(uint32_t to, const uint16_t *pic, int x, int y)
{
    g_w_pic(to, pic, x, y);
    if (g_wide_nar && x == 0 && pic[0] == 384) wide_mirror(y, y + pic[1]);
}
/* Vega's stage puts the background behind the net back by rows, 320 columns around the centre (0x157597: row, rows) */
static void __cdecl h_rows(REGS *r)
{
    int y = (uint16_t)arg(r, 0), n = (uint16_t)arg(r, 1), stride = G16(0x2dd99c), x = g_wide_draw ? g_wide_x : (int)G32(WIDE_CAM) - 160, w = g_wide_draw ? WIDE_W : 320;
    uint8_t *d = (uint8_t *)(uintptr_t)G32(0x21ecac) + G32(0x2e403c + y * 4) + x; const uint8_t *s = (const uint8_t *)(uintptr_t)G32(0x21ecc8) + 4 + G32(0x2e403c + y * 4) + x;
    if (g_wide_draw && y == 0) n = 0x3c;   /* (the rows of the top bars are saved with them, but 320 columns only) */
    for (; n > 0; n--, d += stride, s += stride) memcpy(d, s, w);
}
/* What is behind the texts of the fight (the top bars, ROUND, TIME / VITAL / BONUS...) is saved here, before the HUD is
   drawn, from the same centre: near the walls the wide view's centre isn't the camera's, and with two different ones
   the edges of the texts were left on the wall. */
static void (__cdecl *g_w_under)(void);
static void __cdecl wide_under(void)
{
    uint32_t cam = G32(WIDE_CAM);
    if (g_wide_draw) G32(WIDE_CAM) = g_wide_x + WIDE_W / 2;
    g_w_under();
    G32(WIDE_CAM) = cam;
}
static void __cdecl wide_hud(void)
{
    if (g_wide_draw) G32(WIDE_CAM) = g_wide_x + WIDE_W / 2;
    g_w_hud();
}
/* Ryu's sky (0x155e3e): 112 rows of clouds, 512 wide, going round one column every 8 ticks */
static void __cdecl h_sky(REGS *r)
{
    (void)r;
    int x0 = g_wide_draw ? g_wide_x : (int)G32(WIDE_CAM) - 160, w = g_wide_draw ? WIDE_W : 320, dx = (G16(0x2dfce4) >> 3) & 511;
    uint8_t *d = (uint8_t *)(uintptr_t)(G32(0x21ecac) + 4); const uint8_t *s = (const uint8_t *)(uintptr_t)(G32(0x21ecb8) + 0xa04);
    for (int y = 0; y < 112; y++, d += 512, s += 512)
        for (int x = x0; x < x0 + w; ) { int c = (x + dx) & 511, n = 512 - c; if (n > x0 + w - x) n = x0 + w - x; memcpy(d + x, s + c, n); x += n; }
}
/* one row of a floor drawn in perspective (0x155fe4: where in the scene, where in the floor's picture) */
static void __cdecl h_floor(REGS *r)
{
    int to = (int)arg(r, 0), from = (int)arg(r, 1), pw = G16(0x2dd9a2);
    uint8_t *d = (uint8_t *)(uintptr_t)(G32(0x21ecac) + 4) + to; const uint8_t *s = (const uint8_t *)(uintptr_t)(G32(0x2de508) + 4) + from + pw / 2 - 160;
    memcpy(d, s, 320);
    if (!g_wide_draw) return;
    int l = (int)G32(WIDE_CAM) - 160 - g_wide_x, rr = WIDE_W - 320 - l, c = (from + pw / 2 - 160) % pw; if (c < 0) c += pw;
    int nl = l < c ? l : c, nr = pw - c - 320; if (nr > rr) nr = rr; if (nr < 0) nr = 0;
    if (l > 0) { memcpy(d - nl, s - nl, nl); memset(d - l, s[-nl], l - nl); }
    if (rr > 0) { memcpy(d + 320, s + 320, nr); memset(d + 320 + nr, s[319 + nr], rr - nr); }
}
/* a far layer with holes in it (0x15733f: scene, picture, runs, rows, x, y). For each row the runs say how many columns to
   draw and how many (0x8000) to leave; the game did it for its 320 columns, here for those in view. A picture that ends
   before the wide view does goes on mirrored. */
static void __cdecl h_far(REGS *r)
{
    uint8_t *d = (uint8_t *)(uintptr_t)arg(r, 0) + 4; const uint8_t *pic = (const uint8_t *)(uintptr_t)arg(r, 1); const uint16_t *run = (const uint16_t *)(uintptr_t)arg(r, 2);
    int rows = (int16_t)arg(r, 3), sx = (int)arg(r, 4), sy = (int16_t)arg(r, 5), pw = *(const uint16_t *)pic, stride = G32(WIDE_STRIDE);
    int x0 = g_wide_draw ? g_wide_x : (int)G32(WIDE_CAM) - 160, x1 = x0 + (g_wide_draw ? WIDE_W : 320), o = ((pw - stride) >> 1) - sx;
    const uint8_t *s = pic + 4 + (sy > 0 ? sy * pw : 0);
    for (; rows > 0; rows--, d += stride, s += pw) {
        int x = 0, w = pw;
        while (g_wide_draw && w > pw - 40 && !s[w - 1]) w--;   /* (empty columns at the end, never seen in 4:3) */
        for (; *run; run++) {
            int n = *run & 0x7fff;
            if (!(*run & 0x8000)) {
                int a = x < x0 ? x0 : x, b = x + n > x1 ? x1 : x + n;
                for (; a < b && a + o < 0; a++) d[a] = s[-(a + o) < pw ? -(a + o) : 0];
                int m = (b < w - o ? b : w - o) - a; if (m > 0) { memcpy(d + a, s + a + o, m); a += m; }
                for (; a < b; a++) { int c = 2 * w - 2 - (a + o); d[a] = s[c > 0 && c < w ? c : w - 1]; }
            }
            x += n;
        }
        run++;
    }
}
/* after the game's copy to the screen: the wide one */
static void wide_blit(void)
{
    if (g_wide_draw) {
        const uint8_t *s = (const uint8_t *)(uintptr_t)(G32(V->scroll_buf) + 4) + *(uint32_t *)(uintptr_t)(G32(V->row_table) + G32(V->scroll_idx) * 4) + g_wide_x;
        for (int y = 0; y < 200; y++) memcpy(g_wvga + y * WIDE_W, s + y * G32(WIDE_STRIDE), WIDE_W);
    }
    g_wide_show = g_wide_draw;
    { static int st = -1; if (G16(0x2d85ce) != st) { st = G16(0x2d85ce); lg("stage %d: scene %d wide, %s", st, G32(WIDE_STRIDE), g_wide_draw ? "16:9" : "4:3"); } }
}
static void *wide_detour(uint32_t a, const uint8_t *head, int n, void *fn)
{
    uint8_t *f = (uint8_t *)G(a), *t = g_thunks + g_nthunks++ * 32; DWORD old;
    memcpy(t, head, n); t[n] = 0xe9; *(int32_t *)(t + n + 1) = (int32_t)(f + n - (t + n + 5));
    VirtualProtect(f, n, PAGE_EXECUTE_READWRITE, &old);
    f[0] = 0xe9; *(int32_t *)(f + 1) = (int32_t)((uint8_t *)fn - (f + 5));
    return t;
}
static void wide_patch(void)
{
    if (getenv("SF2T_STAGE")) for (int i = 0; i < 17; i++) G8(0x21cfc7 + i) = (uint8_t)atoi(getenv("SF2T_STAGE"));   /* test: every fight there */
    static const uint8_t a[] = { 0x55, 0x8b, 0xec, 0x83, 0xc4, 0xf8 }, b[] = { 0x55, 0x8b, 0xec, 0x51, 0x53, 0x56, 0x57 }, fi[] = { 0x55, 0x8b, 0xec, 0x51, 0x53 }, un[] = { 0x55, 0x8b, 0xec, 0x83, 0xc4, 0xe8 };
    static const uint8_t rw[] = { 0x55, 0x8b, 0xec, 0x06, 0x56, 0x57, 0x66, 0x50, 0x66, 0x51, 0x66, 0x52 }, pc[] = { 0x55, 0x8b, 0xec, 0x8b, 0x45, 0x14 };
    static const uint8_t far_[] = { 0x55, 0x8b, 0xec, 0x06, 0x56, 0x57, 0x50, 0x53, 0x51, 0x52 };
    static const uint8_t sky[] = { 0x06, 0x56, 0x57, 0x50, 0x53, 0x51, 0x52 }, fl[] = { 0x55, 0x8b, 0xec, 0x06, 0x57, 0x56, 0x51, 0x50 };
    if (strncmp(V->name, "1.6", 3) || memcmp(G(0x166174), a, sizeof a) || memcmp(G(0x1634c4), b, sizeof b)
        || memcmp(G(0x1683b0), fi, sizeof fi) || memcmp(G(0x164994), un, sizeof un) || memcmp(G(0x155e3e), sky, sizeof sky) || memcmp(G(0x155fe4), fl, sizeof fl) || memcmp(G(0x15733f), far_, sizeof far_) || memcmp(G(0x157597), rw, sizeof rw) || memcmp(G(0x166b88), pc, sizeof pc)) { lg("widescreen: drawing code not found"); return; }
    g_w_render = (void (__cdecl *)(void))wide_detour(0x166174, a, sizeof a, wide_render);
    g_w_hud = (void (__cdecl *)(void))wide_detour(0x1634c4, b, sizeof b, wide_hud);
    g_w_under = (void (__cdecl *)(void))wide_detour(0x164994, un, sizeof un, wide_under);
    g_w_finish = (void (__cdecl *)(void))wide_detour(0x1683b0, fi, sizeof fi, wide_finish);
    hook(0x155e3e, h_sky, "ryu_sky"); hook(0x155fe4, h_floor, "floor_row"); hook(0x15733f, h_far, "far_layer"); hook(0x157597, h_rows, "back_rows");
    g_w_pic = (void (__cdecl *)(uint32_t, const uint16_t *, int, int))wide_detour(0x166b88, pc, sizeof pc, wide_pic);
    static const struct { uint32_t at; int n; uint8_t b[6]; void *fn; void *orig; } pr[] = {
        { 0x15696a, 5, { 0x55, 0x8b, 0xec, 0x06, 0x57 }, wide_p0, &g_w_p0 }, { 0x156d69, 5, { 0x55, 0x8b, 0xec, 0x06, 0x57 }, wide_p1, &g_w_p1 }, { 0x1561cb, 5, { 0x55, 0x8b, 0xec, 0x06, 0x57 }, wide_p2, &g_w_p2 },
        { 0x1567a1, 5, { 0x55, 0x8b, 0xec, 0x06, 0x57 }, wide_p3, &g_w_p3 }, { 0x166ba8, 6, { 0x55, 0x8b, 0xec, 0x83, 0xc4, 0xec }, wide_p4, &g_w_p4 } };
    g_nar_ok = 1;
    for (int i = 0; i < 5; i++) if (memcmp(G(pr[i].at), pr[i].b, pr[i].n)) g_nar_ok = 0;
    for (int i = 0; g_nar_ok && i < 5; i++) *(void **)pr[i].orig = wide_detour(pr[i].at, pr[i].b, pr[i].n, pr[i].fn);
    lg("widescreen: ready%s", g_nar_ok ? "" : " (not for the narrow stage)");
}
/* the picture for the window: v (320 x 200, already with the loader's effects) or, in a wide fight, the wide one with v in the middle */
static int g_src_w = 320, g_vsync_on;
static void d3d_present(const uint8_t *vga, const uint8_t *pal6, int ovl_on, int vsync);
static uint8_t g_side_map[10]; static int g_side_on;      /* colours 224-233 become these (Shin Akuma's purple fireballs, shin.h) */
static void present_any(const uint8_t *v, const uint8_t *pal, int flat)
{
    int side = g_side_on; g_side_on = 0;
    static uint8_t w[WIDE_W * 200];
    if (!g_wide_show) { g_src_w = 320; d3d_present(v, pal, 1, g_vsync_on); return; }
    g_src_w = WIDE_W;
    if (flat) memset(w, 0, sizeof w); else memcpy(w, g_wvga, sizeof w);
    if (v != g_vga) for (int y = 0; y < 200; y++) memcpy(w + y * WIDE_W + (WIDE_W - 320) / 2, v + y * 320, 320);
    if (side) for (int y = 40; y < 182; y++) for (int x = 0; x < WIDE_W; x++) {
        if (x == (WIDE_W - 320) / 2) x += 320;
        uint8_t *q = w + y * WIDE_W + x; if (*q >= 224 && *q <= 233) *q = g_side_map[*q - 224];
    }
    d3d_present(w, pal, 1, g_vsync_on);
}
