/*
 * Shin Akuma (as on the Dreamcast and in the Alpha series): chosen on Akuma's box of the select screen with Back
 * held (Tab on the keyboard) while pressing any button. He wears the Alpha series' purple gi and hits harder.
 * Included by loader.c after roster.h.
 */
static int g_ss_loads;                        /* state.h */
static int g_shin[2];
static int g_ak_btn[2];                       /* the button Akuma was chosen with (0-5: Jab, Strong, Fierce, Short, Forward, Roundhouse) */
static int akuma_colour(int p), akuma_colour_ours(int p);               /* player n is Shin Akuma (set when the selection is confirmed) */
#define SHIN_DAMAGE 125             /* % of the damage he deals */

/* ---- the selection: the game's per-player select state (4 = choosing, 8 = chosen; the word after the two
   cursors, P2 = +4) goes to "chosen" with the cursor on Akuma's box and Back held */
static void shin_select(void)
{
    if (!V || !g_base) return;
    static uint32_t prevmode[2], prevcur[2];
    int tab = GetForegroundWindow() == g_hwnd && (GetAsyncKeyState(VK_TAB) & 0x8000);
    for (int p = 0; p < 2; p++) {
        uint32_t mode = G32(V->select_cursor + 0x10 + 4 * p), cur = G32(V->select_cursor + 4 * p);
        if (mode != prevmode[p]) { static int nl; if (nl++ < 30) lg("shin akuma: player %d select state %u -> %u (cursor %u, back %d)", p + 1, prevmode[p], mode, cur, g_akuma_hold[p] || tab); }
        if (mode == 8 && prevmode[p] == 4) {
            if (!g_human[p]) lg("akuma: player %d chose at the select screen", p + 1);
            {   /* test: SF2T_SELSET=addr:word,... written when a player confirms (e.g. the arcade order 21d02a) */
                const char *st = getenv("SF2T_SELSET"); unsigned a, v;
                while (st && sscanf(st, "%x:%x", &a, &v) == 2) { G16(a) = (uint16_t)v; lg("SF2T_SELSET %06x = %04x", a, v); st = strchr(st, ','); if (st) st++; }
            }
            g_human[p] = 1;
            int shin = cur == 16 && g_akuma_box && (g_akuma_hold[p] || tab);
            if (shin != g_shin[p] || shin) lg("shin akuma: player %d %s", p + 1, shin ? "chose Shin Akuma" : "chose a fighter");
            g_shin[p] = shin;
            /* (chosen with the secret code the cursor was not on him before: his own colours) */
            g_ak_btn[p] = cur == 16 && prevcur[p] == 16 ? g_sel_btn[p] : 0;
            if (cur == 16) lg("akuma: player %d chose him with button %d", p + 1, g_ak_btn[p]);
        }
        /* The big portraits have one set of colours for Akuma: with another button's the VS portrait comes out garbled
           (and the presses after a choice can make it a "Super" one, 8 or 9), then the game crashes. So the game's
           colour word (V->colour, P2 = +2; copied into the fighter, +0x55, when the fight starts) is kept at Jab's, 0,
           and the loader gives the fighter the colours of his button itself (akuma_colour). */
        if (mode == 8 && cur == 16 && V->colour && G16(V->colour + 2 * p)) {
            G16(V->colour + 2 * p) = 0;
        }
        if (mode == 8 && cur == 16 && g_pbase[p] && g_human[p] && G8(g_pbase[p] + 0x55) != akuma_colour(p)) G8(g_pbase[p] + 0x55) = (uint8_t)akuma_colour(p);
        prevmode[p] = mode; if (mode != 8) prevcur[p] = cur;
    }
}

/* ---- the purple gi: sprites\akuma.pal with the gi shades (3-7 of each 16-colour set) purple and the skin (9-14)
   a little darker, written once per session to a file of the loader's own */
static const char *shin_redirect(const char *n)
{
    /* Akuma's colours, one 16-colour set each (the fighter's colour byte +0x55 picks the set; akuma_colour_tick):
       0 and 1 the game's own (1 is a shade lighter: the secret fight uses it), 2-12 the loader's, the gi in another
       colour (Shin Akuma's with a darker skin). Written once per session to a file of the loader's own. */
    if (!n || _strnicmp(n, "sprites\\", 8)) return n;
    /* (game thread) each fighter's drawings are loaded just before the game reads his colour byte to load the set:
       the byte must be right by now, or he keeps the colours of the game's own choice for the whole match */
    if (!strncmp(V->name, "1.6", 3)) for (int p = 0; p < 2; p++) if (akuma_colour_ours(p)) G8(g_pbase[p] + 0x55) = (uint8_t)akuma_colour(p);
    if (_stricmp(n, "sprites\\akuma.pal")) return n;
    static char path[MAX_PATH]; static int tried;
    if (!tried) {
        tried = 1;
        char mb[MAX_PATH], b[MAX_PATH]; const char *m = map_path(mod_file(n, mb), b);
        uint8_t pal[768]; FILE *f = fopen(m, "rb");
        int ok = f && fread(pal, 1, 768, f) == 768;
        if (f) fclose(f);
        if (ok) {
            /* darkest shade, lightest shade, darker skin (Shin Akuma) */
            static const uint8_t gi[13][7] = { { 0 }, { 0 },
                { 8, 0, 14, 34, 16, 46, 1 }, { 26, 14, 0, 62, 52, 22, 1 },        /* 2 purple, 3 gold */
                { 22, 22, 24, 54, 54, 56, 0 }, { 12, 0, 2, 46, 8, 12, 0 },       /* 4 light grey, 5 red */
                { 0, 10, 4, 14, 42, 20, 0 }, { 0, 4, 18, 14, 30, 58, 0 },        /* 6 green, 7 blue */
                { 14, 6, 0, 46, 28, 12, 0 }, { 12, 0, 2, 46, 8, 12, 1 },         /* 8 brown, 9 Shin red */
                { 0, 10, 12, 12, 44, 46, 1 }, { 28, 28, 32, 62, 62, 63, 1 },     /* 10 Shin teal, 11 Shin white */
                { 0, 0, 2, 16, 16, 20, 1 } };                                    /* 12 Shin black */
            uint8_t base[48]; memcpy(base, pal, 48);
            for (int s = 2; s < 13; s++) {
                uint8_t *e = pal + s * 48; memcpy(e, base, 48);
                for (int k = 0; k < 5; k++) for (int c = 0; c < 3; c++) e[(3 + k) * 3 + c] = (uint8_t)(gi[s][c] + (gi[s][3 + c] - gi[s][c]) * k / 4);
                if (gi[s][6]) for (int k = 9; k <= 14; k++) {
                    e[k * 3] = (uint8_t)(e[k * 3] * 78 / 100); e[k * 3 + 1] = (uint8_t)(e[k * 3 + 1] * 72 / 100); e[k * 3 + 2] = (uint8_t)(e[k * 3 + 2] * 75 / 100);
                }
            }
            char dir[MAX_PATH]; DWORD k = GetTempPathA(MAX_PATH, dir);
            if (!k || k > MAX_PATH - 32) strcpy(dir, ".\\");
            snprintf(path, MAX_PATH, "%sssf2t_akuma.pal", dir);
            f = fopen(path, "wb");
            if (!f || fwrite(pal, 1, 768, f) != 768) path[0] = 0;
            if (f) fclose(f);
        }
        lg("akuma: colours (his own and eleven more) %s", path[0] ? path : "not made");
    }
    return path[0] ? path : n;
}
/* the colour set each Akuma wears, by the button he was chosen with; the same Akuma in the same colour on both sides:
   player 2 takes the next one, or the player when the other is the computer's (the game's own black) */
static int akuma_colour(int p)
{
    static const uint8_t set[2][6] = { { 0, 4, 5, 6, 7, 8 }, { 2, 3, 9, 10, 11, 12 } };
    { const char *e = getenv("SF2T_AKCOL"); if (e) return atoi(e); }
    int shin = g_shin[p] && HUMAN(p), q = p ^ 1, b = HUMAN(p) ? g_ak_btn[p] : 0, bq = HUMAN(q) ? g_ak_btn[q] : 0;
    int other = g_pbase[q] && G8(g_pbase[q] + 0x4f) == 0x10;
    if (other && (g_shin[q] && HUMAN(q)) == shin && b == bq && (p == 1 || !HUMAN(q))) b = (b + 1) % 6;
    return set[shin][b];
}
/* whose colour the loader sets: the Akuma players, and the secret boss only to tell him apart from a player's Akuma */
static int akuma_colour_ours(int p)
{
    if (!g_pbase[p] || G8(g_pbase[p] + 0x4f) != 0x10) return 0;
    return HUMAN(p) != 0;   /* (against the secret Akuma the player's is told apart by akuma_colour) */
}

/* ---- harder blows: what the opponent of Shin Akuma loses is raised to SHIN_DAMAGE %. Done on the game thread
   (frame_ready), between two game frames, and taken off both health words (+0xd1 and +0xcf) by the same amount:
   the game compares the two to know whether a hit is being dealt with, and making them equal (as a first version
   did, from the other thread) took away the opponents' reaction to every blow. The Raging Demon has its own damage. */
static void shin_damage_tick(void)
{
    static int prev[2] = { -1, -1 }, loads;
    if (!g_pbase[0]) return;
    if (loads != g_ss_loads) { loads = g_ss_loads; prev[0] = prev[1] = -1; }   /* a quick load: not a blow */
    for (int p = 0; p < 2; p++) {
        uint32_t op = g_pbase[p ^ 1];
        int life = (int16_t)G16(op + 0xd1);
        int shin = g_shin[p] && HUMAN(p) && G8(g_pbase[p] + 0x4f) == 0x10 && !getenv("SF2T_NOSHINDMG");
        if (getenv("SF2T_HITLOG") && life != prev[p] && prev[p] > 0) lg("HITLOG p%d life %d -> %d (cf %d)", (p ^ 1) + 1, prev[p], life, (int16_t)G16(op + 0xcf));
        if (shin && prev[p] > 0 && life > 0 && life < prev[p] && prev[p] - life < 80 && !g_rd_busy[p]) {
            int extra = (prev[p] - life) * (SHIN_DAMAGE - 100) / 100; if (extra < 1) extra = 1;
            if (life - extra < 1) extra = life - 1;
            if (extra > 0) {
                G16(op + 0xd1) = (uint16_t)(life - extra);
                G16(op + 0xcf) = (uint16_t)((int16_t)G16(op + 0xcf) - extra);
                life -= extra;
            }
        }
        prev[p] = life;
    }
}
static void shin_frame(void) { shin_select(); }

/* ---- purple fireballs. Projectiles are fighter-like objects (0x767 bytes, like the players) in a row of slots
   below the players, +0x1e the owner (pointer to his player structure), +0x70 the position. All projectiles share
   the game's colours 224-233 (light blue), and so do hit sparks and the ROUND texts, so the palette can't simply
   change. While a projectile of Shin Akuma is moving and the opponent has none, the pixels of the fighting area
   in 224-233 are moved to colours the picture doesn't use at the moment, set to the same shades turned purple
   (with both on screen, nothing changes). Only the picture sent to the screen: the game's own picture and palette
   stay as they are. Returns 1 when it changed something. */
static int shin_fireballs(const uint8_t *src, const uint8_t *pal, uint8_t *dst, uint8_t *dpal)
{
    if (!(g_shin[0] || g_shin[1]) || !g_pbase[0]) return 0;
    static int16_t lastx[24]; static uint8_t still[24]; static LONG lastseq;
    int newpic = g_ready_seq != lastseq; lastseq = g_ready_seq;
    int mine = 0, theirs = 0;
    uint32_t first = g_pbase[0] - 0x8f67 - 3 * 0x767;   /* (1.6: the slot of a first projectile is 0x2ce799) */
    for (int k = 0; k < 24; k++) {
        uint32_t s = first + k * 0x767;
        if (s + 0x767 > g_pbase[0]) break;
        uint32_t own = G32(s + 0x1e);
        int16_t x = (int16_t)G16(s + 0x70);
        if (newpic) { if (x != lastx[k]) still[k] = 0; else if (still[k] < 255) still[k]++; lastx[k] = x; }
        if (still[k] >= 3) continue;   /* (a projectile that stopped is gone; its slot keeps the old values) */
        for (int p = 0; p < 2; p++)
            if (own == (uint32_t)(uintptr_t)G(g_pbase[p])) { if (g_shin[p]) mine = 1; else theirs = 1; }
    }
    if (!mine || theirs) return 0;
    uint32_t used[8] = { 0 };
    if (g_wide_show) for (int i = 0; i < WIDE_W * 200; i++) used[g_wvga[i] >> 5] |= 1u << (g_wvga[i] & 31);   /* the sides too */
    for (int i = 0; i < 64000; i++) used[src[i] >> 5] |= 1u << (src[i] & 31);
    int spare[10], ns = 0;
    for (int i = 255; i > 0 && ns < 10; i--) if (!(used[i >> 5] & (1u << (i & 31))) && (i < 224 || i > 233)) spare[ns++] = i;
    if (ns < 10) { static int nl; if (nl++ < 3) lg("shin akuma: no free colours for the purple fireball"); return 0; }
    memcpy(dst, src, 64000); memcpy(dpal, pal, 768);
    for (int c = 0; c < 10; c++) {
        const uint8_t *o = pal + (224 + c) * 3; uint8_t *n = dpal + spare[c] * 3;
        int r = o[0] & 63, g = o[1] & 63, b = o[2] & 63;
        int nr = b * 62 / 100; if (r * 85 / 100 > nr) nr = r * 85 / 100;
        n[0] = (uint8_t)nr; n[1] = (uint8_t)(g * 38 / 100); n[2] = (uint8_t)b;
    }
    for (int k = 40 * 320; k < 182 * 320; k++) if (dst[k] >= 224 && dst[k] <= 233) dst[k] = (uint8_t)spare[dst[k] - 224];
    for (int c = 0; c < 10; c++) g_side_map[c] = (uint8_t)spare[c];
    g_side_on = 1;      /* present_any does the same at the sides of a wide picture */
    return 1;
}

/* ---- the double air fireball. A fighter has one projectile at a time: the game keeps it in his player structure
   (+0x58) and its routine 0x16fa8c(kind) makes no new one while that is set; it takes slot "kind" of the fighter's
   13 projectile slots. Akuma's air Gou Hadoken is kind 10 (0x1d6758 in 1.6: +0x60 = 1, +0x1a = 10,
   +0x1c = strength + 6, position +0x6e/+0x72, facing +0xb9, owner +0x1e).
   The game has room for a second projectile per fighter, +0x5c: it moves it (0x16fc38), places and draws it and
   checks it against the opponent like the first. A moment after Shin Akuma throws one in the air, the loader has
   the game make a second one the same way in slot 9 (Akuma uses 10 air fireball, 11 ground fireball, 12 Shakunetsu;
   slot 11 was a mistake: his next ground fireball found it changed and crashed) and puts it in +0x5c.
   One catch: a projectile that ends clears its owner's +0x58, whichever it is. So the loop that moves the
   projectiles (0x16fc38) is replaced by the same loop, which moves the second one with +0x58 pointing at it and
   then puts the first one back. */
static volatile uint32_t g_shin2[2];
static void __cdecl h_proj_tick(REGS *r)
{
    (void)r;
    uint32_t *cur = (uint32_t *)G(0x2e48a4), *idx = (uint32_t *)G(0x2e3f78);
    void (*tick)(void) = (void (*)(void))(uintptr_t)G(0x16fb2c);
    static const int order[4][2] = { { 0, 0x58 }, { 1, 0x58 }, { 0, 0x5c }, { 1, 0x5c } };
    static const uint32_t num[4] = { 1, 3, 2, 4 };
    for (int i = 0; i < 4; i++) {
        int p = order[i][0];
        uint8_t *me = (uint8_t *)G(g_pbase[p]);
        uint32_t *slot = (uint32_t *)(me + order[i][1]);
        if (!*slot) continue;
        *idx = num[i];
        uint32_t pr = *slot;
        if (order[i][1] == 0x5c && pr == g_shin2[p]) {
            uint32_t *first = (uint32_t *)(me + 0x58), save = *first;
            *first = pr; *cur = pr;
            tick();
            int ended = *first == 0;
            *first = save;
            if (ended) { *slot = 0; g_shin2[p] = 0; }
            continue;
        }
        *cur = pr;
        tick();
    }
}
static void shin_proj_patch(void)
{
    static const uint8_t pat[] = { 0x55, 0x8b, 0xec, 0x83, 0x3d, 0x58, 0x77 };
    if (strncmp(V->name, "1.6", 3) || memcmp(G(0x16fc38), pat, sizeof pat)) { lg("shin akuma: projectile loop not found"); return; }
    hook(0x16fc38, h_proj_tick, "proj_tick");
}

/* Shin Akuma's stance and walk run a little faster, as in the Alpha games. The fighter's animation frame is at
   +0x116 and the ticks left on it at +0x186; on Akuma's stance (frames 0x6e-0x73), walk forward (0x74-0x79)
   and walk back (0x7a-0x7f) one tick in SHIN_ANIM_EVERY is taken off, never the last one, so the game still
   changes the frame itself. 4 = a quarter faster. */
#define SHIN_ANIM_EVERY 4
static void shin_anim_tick(int p)
{
    static int every = -1, n[2], owed[2];
    if (every < 0) { const char *e = getenv("SF2T_SHINANIM"); every = e ? atoi(e) : SHIN_ANIM_EVERY; }
    if (every <= 0) return;
    uint8_t *me = (uint8_t *)G(g_pbase[p]);
    int fr = me[0x116];
    int ok = me[0x10e] == 2 && fr >= 0x6e && fr <= 0x7f;
    if (!ok) { n[p] = owed[p] = 0; return; }
    if (++n[p] >= every) { n[p] = 0; if (owed[p] < 2) owed[p]++; }
    if (owed[p] && me[0x186] > 1) { me[0x186]--; owed[p]--; }   /* (the tick is owed until a frame has one to spare) */
}


/* ---- the game's "put back a saved rectangle" (0x1560b5 in 1.6, buffer: destination dword, width word, rows
   word, the bytes). After an interrupted super (Akuma's teleport and Raging Demon start the super effects without
   the game's own "in super" state) one of its buffers can be put back without ever having been saved: its
   destination is garbage and the copy crashes (0x156125). The same routine, in C, that skips a buffer whose
   destination is not memory the game can write. */
static int mem_ok(const void *p, size_t n)
{
    MEMORY_BASIC_INFORMATION mi; const uint8_t *a = p, *e = a + n;
    while (a < e) {
        if (!VirtualQuery(a, &mi, sizeof mi) || mi.State != MEM_COMMIT || (mi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) ||
            !(mi.Protect & (PAGE_READWRITE | PAGE_EXECUTE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_WRITECOPY))) return 0;
        a = (const uint8_t *)mi.BaseAddress + mi.RegionSize;
    }
    return 1;
}
static int g_wide_nar; static uint8_t g_nar[];  /* wide.h */
#define IN_NAR(p) ((uint8_t *)(p) >= g_nar && (uint8_t *)(p) < g_nar + 448 * 226 + 4)
static void __cdecl h_restore(REGS *r)
{
    const uint8_t *s = (const uint8_t *)(uintptr_t)arg(r, 0);
    if (!s || !mem_ok(s, 8)) return;
    uint8_t *d = (uint8_t *)(uintptr_t)*(const uint32_t *)s;
    unsigned w = *(const uint16_t *)(s + 4); if (!w) return;
    unsigned rows = *(const uint16_t *)(s + 6); if (!rows) return;
    unsigned stride = G16(0x2dd99c);
    if (g_wide_nar && !IN_NAR(d)) stride = 384;   /* saved from the game's own scene, before the wide one was used */
    if (stride < w || !mem_ok(d, (size_t)(rows - 1) * stride + w) || !mem_ok(s, 8 + (size_t)w * rows)) {
        static int nl; if (nl++ < 10) lg("restore: buffer %p with destination %p (%ux%u) not saved, skipped", s, d, w, rows);
        return;
    }
    s += 8;
    for (unsigned y = 0; y < rows; y++, s += w, d += stride) memcpy(d, s, w);
}
/* The game uploads a whole palette with 768 OUTSB to port 0x3c9 (0x15669a, 0x149150): every one of them is a
 * trapped privileged instruction, about 800 exceptions per upload, and stages that change palette every frame
 * (Las Vegas) lost frames on Windows. The two loops now copy the 256 colours in one go. */
static uint32_t g_palup_ptr[2];
static void pal_upload(const uint8_t *src)
{
    if (!mem_ok((void *)src, 768)) return;
    for (int i = 0; i < 768; i++) g_pal[i] = src[i] & 63;
    g_dac_w = 0; g_dac_sub_w = 0; g_pal_dirty = 1;
}
static void __cdecl h_palup0(REGS *r) { (void)r; pal_upload((const uint8_t *)(uintptr_t)G32(g_palup_ptr[0])); }
static void __cdecl h_palup1(REGS *r) { (void)r; pal_upload((const uint8_t *)(uintptr_t)G32(g_palup_ptr[1])); }
static void palup_one(uint32_t at, uint32_t end, void (__cdecl *fn)(REGS *))
{
    uint8_t *t = g_thunks + g_nthunks++ * 32, *p = t, *f = (uint8_t *)G(at);
    *p++ = 0x60; *p++ = 0x9c; *p++ = 0x54;
    *p++ = 0xe8; *(int32_t *)p = (int32_t)((uint8_t *)fn - (p + 4)); p += 4;
    *p++ = 0x83; *p++ = 0xc4; *p++ = 0x04; *p++ = 0x9d; *p++ = 0x61; *p++ = 0xc3;
    DWORD old; VirtualProtect(f, end - at, PAGE_EXECUTE_READWRITE, &old);
    f[0] = 0xe8; *(int32_t *)(f + 1) = (int32_t)(t - (f + 5));          /* call the copy */
    f[5] = 0xe9; *(int32_t *)(f + 6) = (int32_t)((uint8_t *)G(end) - (f + 10));    /* then on after the loop */
}
static void palup_patch(void)
{
    /* the pointer the loop reads: mov esi,[addr] at +9 */
    uint8_t *a = (uint8_t *)G(0x15669a), *b = (uint8_t *)G(0x149150);
    if (a[0] != 0xba || a[9] != 0x8b || a[10] != 0x35 || b[0] != 0xba || b[9] != 0x8b || b[10] != 0x35) { lg("palette upload: code not as expected, left alone"); return; }
    g_palup_ptr[0] = *(uint32_t *)(a + 11) - (uint32_t)g_base + ORIG_BASE;
    g_palup_ptr[1] = *(uint32_t *)(b + 11) - (uint32_t)g_base + ORIG_BASE;
    palup_one(0x15669a, 0x1566b7, h_palup0);
    palup_one(0x149150, 0x14916f, h_palup1);
}

/* The second fireball borrows the first one's picture buffers (+0x172..0x189). Slot 9's own pointers are kept
 * here and put back when it ends, and always before the game frees the object's buffers (0x16b904): otherwise
 * the shared ones were freed twice and slot 9's own never ("Out Of Memory" at the win quotes). */
static uint8_t g_s9save[2][0x18], *g_s9obj[2];
static void s9_restore(int p)
{
    if (g_s9obj[p]) { memcpy(g_s9obj[p] + 0x172, g_s9save[p], sizeof g_s9save[p]); g_s9obj[p] = NULL; }
}
static void __cdecl h_objfree_pre(REGS *r)
{
    uint8_t *o = (uint8_t *)(uintptr_t)arg(r, 0);
    for (int p = 0; p < 2; p++) if (o && o == g_s9obj[p]) s9_restore(p);
}
static void objfree_patch(void)
{
    uint8_t *t = g_thunks + g_nthunks++ * 32, *p = t, *f = G(0x16b904);
    *p++ = 0x60; *p++ = 0x9c; *p++ = 0x54;
    *p++ = 0xe8; *(int32_t *)p = (int32_t)((uint8_t *)h_objfree_pre - (p + 4)); p += 4;
    *p++ = 0x83; *p++ = 0xc4; *p++ = 0x04; *p++ = 0x9d; *p++ = 0x61;
    memcpy(p, f, 7); p += 7;                       /* push ebp; mov ebp,esp; push ebx; mov 8(%ebp),%ebx */
    *p++ = 0xe9; *(int32_t *)p = (int32_t)((f + 7) - (p + 4)); p += 4;
    DWORD old; VirtualProtect(f, 7, PAGE_EXECUTE_READWRITE, &old);
    f[0] = 0xe9; *(int32_t *)(f + 1) = (int32_t)(t - (f + 5)); f[5] = f[6] = 0x90;
}
/* The game's free (0x13bcc0) stops everything with "Attempt to free non-allocated block" (shown as Out Of Memory)
 * when the pointer isn't in its table. Seen at Shin Akuma's win screen: the block is now left alone (a tiny leak)
 * and the game goes on; the log says who asked. */
static void __cdecl h_free_bad(REGS *r)
{
    static int n;
    uint32_t ret = mem_ok((void *)(r->ebp + 4), 8) ? *(uint32_t *)(r->ebp + 4) : 0, ptr = ret ? *(uint32_t *)(r->ebp + 8) : 0;
    if (n++ < 20) lg("free of a block the game never allocated: 0x%08x, from 0x%06x (skipped)", ptr, ret - (uint32_t)g_base + ORIG_BASE);
}
static void free_bad_patch(void)
{
    uint8_t *t = g_thunks + g_nthunks++ * 32, *p = t, *f = G(0x13be2f);
    *p++ = 0x60; *p++ = 0x9c; *p++ = 0x54;
    *p++ = 0xe8; *(int32_t *)p = (int32_t)((uint8_t *)h_free_bad - (p + 4)); p += 4;
    *p++ = 0x83; *p++ = 0xc4; *p++ = 0x04; *p++ = 0x9d; *p++ = 0x61;
    *p++ = 0xe9; *(int32_t *)p = (int32_t)((uint8_t *)G(0x13be51) - (p + 4)); p += 4;   /* return 0 */
    DWORD old; VirtualProtect(f, 5, PAGE_EXECUTE_READWRITE, &old);
    f[0] = 0xe9; *(int32_t *)(f + 1) = (int32_t)(t - (f + 5));
}
/* Diagnosis: the game's fatal-error routine (0x1eaa78) logs who called it and with what, then runs as before. */
static void __cdecl h_fatal_log(REGS *r)
{
    uint32_t ret = arg(r, -1), a0 = arg(r, 0), a1 = arg(r, 1), up = mem_ok((void *)(r->ebp + 4), 4) ? *(uint32_t *)(r->ebp + 4) : 0;
    char s[64] = "";
    if (mem_ok((void *)a0, 1)) { const char *q = (const char *)a0; int k = 0; while (k < 63 && mem_ok(q + k, 1) && q[k] >= 32 && q[k] < 127) { s[k] = q[k]; k++; } s[k] = 0; }
    lg("FATAL game: type %u, arg 0x%08x \"%s\", called from 0x%06x (caller's caller 0x%06x)", a1, a0, s,
       ret - (uint32_t)g_base + ORIG_BASE, up - (uint32_t)g_base + ORIG_BASE);
}
static void fatal_log_patch(void)
{
    uint8_t *t = g_thunks + g_nthunks++ * 32, *p = t, *f = G(0x1eaa78);
    *p++ = 0x60; *p++ = 0x9c; *p++ = 0x54;
    *p++ = 0xe8; *(int32_t *)p = (int32_t)((uint8_t *)h_fatal_log - (p + 4)); p += 4;
    *p++ = 0x83; *p++ = 0xc4; *p++ = 0x04; *p++ = 0x9d; *p++ = 0x61;
    memcpy(p, f, 5); p += 5;                       /* push ebp; mov ebp,esp; push ebx; push esi */
    *p++ = 0xe9; *(int32_t *)p = (int32_t)((f + 5) - (p + 4)); p += 4;
    DWORD old; VirtualProtect(f, 5, PAGE_EXECUTE_READWRITE, &old);
    f[0] = 0xe9; *(int32_t *)(f + 1) = (int32_t)(t - (f + 5));
}
static void restore_patch(void)
{
    static const uint8_t pat[] = { 0x55, 0x8b, 0xec, 0x06, 0x57, 0x56, 0x51, 0x50, 0x8b, 0x45, 0x08 };
    if (strncmp(V->name, "1.6", 3) || memcmp(G(0x1560b5), pat, sizeof pat)) { lg("restore: routine not found"); return; }
    hook(0x1560b5, h_restore, "restore_rect");
}

/* A bug of the original game: the function that moves the computer's Akuma in his special moves loads the 16-bit x
   velocity without extending its sign (its twin for the player, 0x1cffec, does it right). Facing left, 8 pixels forward
   (-8) became 248 backwards, until the edge of the screen stopped him. Same 11 bytes, with the sign. */
static void akuma_sign_patch(void);
static void scene_wait_patch(void);
static void akuma_sign_patch(void)
{
    static const uint8_t bad[]  = { 0x66, 0x89, 0x1a, 0xc1, 0x22, 0x08, 0x8b, 0x1a, 0x01, 0x58, 0x6e };
    static const uint8_t good[] = { 0x0f, 0xbf, 0xdb, 0xc1, 0xe3, 0x08, 0x89, 0x1a, 0x01, 0x58, 0x6e };
    uint8_t *f = (uint8_t *)G(0x1d712f); DWORD old;
    if (strncmp(V->name, "1.6", 3) || memcmp(f, bad, sizeof bad)) { lg("akuma: special move code not found"); return; }
    VirtualProtect(f, sizeof good, PAGE_EXECUTE_READWRITE, &old);
    memcpy(f, good, sizeof good); FlushInstructionCache(GetCurrentProcess(), f, sizeof good);
}

/* Another one of the original game: the computer's Akuma can throw the air fireball with no vertical speed and no gravity
   left (feet on the ground, or nearly). The last step of the move ends only when he falls to the ground, so he kept the
   falling pose, sliding about, until something hit or threw him. He gets his gravity back and lands at once. */
static void akuma_landing_tick(void)
{
    static int still[2]; static uint16_t last[2];
    if (!g_pbase[0] || strncmp(V->name, "1.6", 3)) return;
    for (int p = 0; p < 2; p++) {
        uint32_t me = g_pbase[p];
        if (HUMAN(p) || !G8(me + 0x4a) || G8(me + 0x10e) != 2 || G8(me + 0x10f) != 0x0a) { still[p] = 0; continue; }
        /* the same pose (frames 0xea-0xf3) kept on the ground: his move was replaced halfway, so nothing ends it */
        uint16_t fr = G16(me + 0x116);
        still[p] = fr >= 0xea && fr <= 0xf3 && fr == last[p] && (int16_t)G16(me + 0x74) <= 40 ? still[p] + 1 : 0; last[p] = fr;
        if (still[p] > 90) { still[p] = 0; G8(me + 0x2cd) = 1; G8(me + 0xbe) = 8; G8(me + 0x110) = 6; G16(me + 0x94) = G16(me + 0x96) = 0; }
        if (G8(me + 0x110) != 6) continue;
        if (!G8(me + 0x2cd) || G8(me + 0xbe) != 8 || G16(me + 0x94) || G16(me + 0x96)) continue;
        G16(me + 0x96) = 0x50;
        static int n; if (n++ < 10) lg("akuma: air fireball without gravity (x %d y %d): landing", (int16_t)G16(me + 0x70), (int16_t)G16(me + 0x74));
    }
}

/* Game thread (frame_ready), between two game frames. */
static void shin_game_tick(void)
{
    akuma_landing_tick();
    if (g_pbase[1] && G8(g_pbase[1] + 0x4f) == 0x10 && !strncmp(V->name, "1.6", 3) && G32(0x2df718) == 0 && G32(0x21ed3c)) {
        /* where player 2's name goes under his health bar: the game's table (0x21d9ae) has 0 for Akuma, who never was
           player 2 with his name shown, so it covered player 1's. Its right end where the others' is */
        const uint8_t *spr = (const uint8_t *)(uintptr_t)G32(0x21ed3c);
        int w = spr[0] | spr[1] << 8;
        if (w > 0 && w < 200) G32(0x2df718) = (uint32_t)(286 - w);
    }
    shin_damage_tick();
    for (int p = 0; p < 2 && g_pbase[0]; p++)   /* (and in the fight, whatever path chose him: see shin_select) */
        if (akuma_colour_ours(p) && G8(g_pbase[p] + 0x55) != akuma_colour(p)) G8(g_pbase[p] + 0x55) = (uint8_t)akuma_colour(p);
    if (getenv("SF2T_NOTIME") && !strncmp(V->name, "1.6", 3)) G16(0x2e481a) = 0x50;   /* test: the round clock stands still */
    if (getenv("SF2T_HARD") && !strncmp(V->name, "1.6", 3)) { G32(0x21fa60) = (uint32_t)atoi(getenv("SF2T_HARD")) << 16; G16(0x2e3f44) = 15; }   /* test: the computer's level */
    if (getenv("SF2T_P1FULL") && g_pbase[0]) {   /* test: player 1's health kept full by the loader (not the game's cheat) */
        for (int k = 0xcf; k <= 0xd3; k += 2) if ((int16_t)G16(g_pbase[0] + k) > 0 && (int16_t)G16(g_pbase[0] + k) < 144) G16(g_pbase[0] + k) = 144;
    }
    if (getenv("SF2T_P2LIFE") && g_pbase[1]) {   /* test: the opponent's health is kept at most this */
        int v = atoi(getenv("SF2T_P2LIFE"));
        for (int k = 0xcf; k <= 0xd3; k += 2) if ((int16_t)G16(g_pbase[1] + k) > v) G16(g_pbase[1] + k) = v;
    }
    {   /* (diagnosis) ini shin_dump=1: both fighters' structures, every game frame while Akuma (or Shin) fights, into
           shin_dump.bin next to ssf2t.exe (at most 9000 frames, about 2 minutes) */
        static int on = -1, nd; static FILE *sd;
        if (on < 0) on = ini_get("shin_dump", 0);
        if (on && nd < 9000 && g_pbase[0] && (sd || G8(g_pbase[0] + 0x4f) == 0x10 || G8(g_pbase[1] + 0x4f) == 0x10)) {
            if (!sd) { char p[MAX_PATH]; snprintf(p, MAX_PATH, "%s\\shin_dump.bin", g_base_dir); sd = fopen(p, "wb"); lg("shin dump: %s", sd ? p : "cannot write"); }
            if (sd) { fwrite(G(g_pbase[0]), 1, 0x767, sd); fwrite(G(g_pbase[1]), 1, 0x767, sd); if (!(++nd % 70)) fflush(sd); if (nd == 9000) { fclose(sd); lg("shin dump: done"); } }
        }
    }
    {   static FILE *pd; static int pn;   /* test: SF2T_PDUMP=file writes player 1's structure each game frame */
        const char *e = getenv("SF2T_PDUMP");
        if (e && g_pbase[0] && pn < (getenv("SF2T_PDUMPBOSS") ? 40000 : 6000) && (!getenv("SF2T_PDUMPBOSS") || G32(AK_ENCOUNTER) == 1)) { if (!pd) pd = fopen(e, "wb"); if (pd) { fwrite(G(g_pbase[0]), 1, 0x767, pd); fwrite(G(g_pbase[1]), 1, 0x767, pd); pn++; if (!(pn % 100)) fflush(pd); } }
    }
    if (!(g_shin[0] || g_shin[1]) || !g_pbase[0] || strncmp(V->name, "1.6", 3)) return;
    static uint32_t prevproj[2], first[2]; static int wait[2];
    for (int p = 0; p < 2; p++) {
        uint32_t pb = g_pbase[p];
        uint32_t proj = G32(pb + 0x58);
        if (g_shin2[p] && G32(pb + 0x5c) != g_shin2[p]) g_shin2[p] = 0;
        if (!g_shin2[p]) s9_restore(p);   /* (cleared by the game, new round) */
        int air = (int16_t)G16(pb + 0x74) > 44;
        if (!g_shin[p] || !HUMAN(p) || G8(pb + 0x4f) != 0x10) { prevproj[p] = proj; wait[p] = 0; continue; }
        shin_anim_tick(p);
        if (proj && proj != prevproj[p] && air && G16((uint32_t)to_orig(proj) + 0x1a) == 10) { wait[p] = 1; first[p] = proj; }   /* a new air fireball */
        prevproj[p] = proj;
        if (!wait[p] || ++wait[p] < 9) continue;   /* about 8 frames after the first */
        wait[p] = 0;
        if (G32(pb + 0x5c)) continue;
        if (G16(0x2e4856)) continue;           /* the round is over */
        const uint8_t *f = (const uint8_t *)(uintptr_t)first[p];
        if (!*(const uint32_t *)(f + 0x172) || !*(const uint32_t *)(f + 0x17e) || !*(const uint32_t *)(f + 0x182)) continue;
        uint8_t *me = (uint8_t *)G(pb);
        uint32_t save = G32(pb + 0x58), cur = G32(0x2e48a4);
        G32(pb + 0x58) = 0;
        G32(0x2e48a4) = (uint32_t)(uintptr_t)me;
        uint8_t *o = (uint8_t *)(uintptr_t)((uint32_t (__cdecl *)(int))G(0x16fa8c))(9);
        if (o) {
            o[0x60] = 1;
            *(uint16_t *)(o + 0x1a) = 10;
            *(int16_t *)(o + 0x1c) = (int16_t)((int8_t)me[0xbf] + 6);
            *(uint32_t *)(o + 0x6e) = *(uint32_t *)(me + 0x6e);
            *(uint32_t *)(o + 0x72) = *(uint32_t *)(me + 0x72);
            o[0xb9] = me[0xb9];
            *(uint32_t *)(o + 0x1e) = (uint32_t)(uintptr_t)me;
            {   /* slot 9 has no pictures of its own for Akuma: it takes the first fireball's object number and animation
                   state, so it draws the air fireball (fire11). From the first one's slot, not from +0x58: the first may
                   have hit already and +0x58 be empty, and with no pictures at all the game crashed (0x16c306) */
                o[0x4f] = f[0x4f];
                memcpy(o + 0x116, f + 0x116, 2);
                if (!g_s9obj[p]) { memcpy(g_s9save[p], o + 0x172, sizeof g_s9save[p]); g_s9obj[p] = o; }   /* its own, given back later */
                memcpy(o + 0x172, f + 0x172, 0x18a - 0x172);
            }
            g_shin2[p] = (uint32_t)(uintptr_t)o;
            /* the game puts back the background under each projectile (0x1560b5) before drawing it again, from a
               buffer it filled the frame before: this one has none yet, so it is marked empty (width 0) */
            uint32_t bg = G32(p ? 0x21edb4 : 0x21edac);
            if (bg) *(uint16_t *)(uintptr_t)(bg + 4) = 0;
            G32(pb + 0x5c) = g_shin2[p];
        }
        G32(pb + 0x58) = save;
        G32(0x2e48a4) = cur;
        static int nl; if (nl++ < 20) lg("shin akuma: player %d second air fireball %s", p + 1, o ? "made" : "refused");
    }
    static int dn; if (getenv("SF2T_SHINLOG") && g_shin2[0] && dn++ < 400) {
        uint8_t *b = (uint8_t *)(uintptr_t)g_shin2[0];
        uint8_t *a = (uint8_t *)(uintptr_t)G32(g_pbase[0] + 0x58);
        if (a && (dn % 10) == 5) { char t[4000]; int k = 0;
            for (int i = 0; i < 0x767 && k < 3900; i++) if (a[i] != b[i]) k += sprintf(t + k, " %x:%02x/%02x", i, a[i], b[i]);
            lg("shin diff:%s", t); }
    }
}

/* A 1995 bug: the game hung after the last fight (Guile and the others whose ending begins in the stage, M. Bison still
   there). After a KO the game waits for the hit messages to go ("5 HIT COMBO", 200 ticks), in a loop that never ends as
   long as the final scene is asked for (0x2e47e8 == 1); and it is the winner's pose that asks for it. When the pose came
   before the message had gone, as after a win by Super Combo, the loop waited for a scene that only what follows the
   loop could play. Without that check the loop ends with the messages, and the scene goes on as it should. */
static void scene_wait_patch(void)
{
    static const uint8_t bad[] = { 0x66, 0x83, 0x3d, 0xe8, 0x47, 0xd2, 0x01, 0x01, 0x74, 0x96 };   /* cmpw $1,0x2e47e8; je (the loop's start) */
    uint8_t *f = (uint8_t *)G(0x16a0dc); DWORD old;
    if (strncmp(V->name, "1.6", 3) || memcmp(f, bad, 3) || f[7] != 1 || f[8] != 0x74 || f[9] != 0x96) { lg("final scene: code not found"); return; }
    if (getenv("SF2T_NOSCENEFIX")) return;
    VirtualProtect(f + 8, 2, PAGE_EXECUTE_READWRITE, &old);
    f[8] = f[9] = 0x90; FlushInstructionCache(GetCurrentProcess(), f, 10);
}
