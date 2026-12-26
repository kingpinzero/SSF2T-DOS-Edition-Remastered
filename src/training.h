/*
 * TRAINING, in the game's own main menu under VS CHALLENGE, and the pads' rumble. Included by loader.c. Game 1.6 only.
 *
 * Training is VS CHALLENGE where player 1 does everything: once he has chosen, his commands go to player 2's cursor
 * (0x1ec24c and 0x1ec324 read the two players' commands: both end with a useless 8-byte copy, where we step in); the
 * HANDICAP screen is skipped, and he picks the stage as in the original. In the fight the clock stands still, the
 * energy comes back and player 2 does what F1 > Cheats says. Esc goes back to the menu.
 * The idea of both comes from sf2dosdecomp (https://github.com/wootbeer/sf2dosdecomp); the code is ours.
 */
#define TR_S1 0x2c83b4      /* 2/4 = choosing, 8 = chosen, 0x40 = handicap, 0x80 = stage */
#define TR_S2 0x2c83b8
#define TR_CMD(p) G16(g_pbase[p] + 0x64)              /* 1 right, 2 left, 4 down, 8 up, 0x70 punches, 0x700 kicks */

static int g_tr_back;                                 /* left with Esc */

/* ------------------------------------------------------------------ the menu: a fifth line */
static void __cdecl h_menu_text(REGS *r)
{
    static const char tr[] = "TRAINING";
    void (__cdecl *text)(uint32_t, int, int, const char *) = (void *)G(0x148ec5);
    if (g_tr_back) { g_tr_back = 0; r->edi = (r->edi & 0xffff0000u) | 2; }   /* back from a training: on its line */
    if (g_training) G32(0x21ec98) = 0;
    g_training = 0;
    G32(0x2c83c4) = G32(0x2c8fe0);
    const char *s[5] = { (char *)G(0x21a500), (char *)G(0x21a50c), tr, (char *)G(0x21a519), (char *)G(0x21a521) };
    for (int i = 0; i < 5; i++) text(G32(0x2c83bc), 0x78, 0x9a + 8 * i, s[i]);
}
/* on the way out: from our five lines (5 = nobody chose: the demo) back to the numbers that the game expects */
static void __cdecl h_menu_out(REGS *r)
{
    int l = r->edi & 0xffff; const char *t = getenv("SF2T_MENULINE");   /* (test) */
    if (t && l < 5) l = atoi(t);
    G32(TR_S1) = 1;
    g_training = l == 2;
    if (l == 2) *(uint16_t *)(uintptr_t)(r->ebp - 4) = 1;      /* player 1 leads, whoever pressed */
    r->edi = (r->edi & 0xffff0000u) | (l < 2 ? l : l - 1);
    if (g_training) lg("training: chosen in the menu");
}

/* ------------------------------------------------------------------ rumble */
static volatile LONG g_rm_force[2], g_rm_ms[2];
static void rumble_ask(int p, int force, int ms)
{
    if (!g_rumble || !HUMAN(p)) return;
    if (force > g_rm_force[p]) { InterlockedExchange(&g_rm_ms[p], ms); InterlockedExchange(&g_rm_force[p], force); }
}
/* the pads' thread, after they have been read */
static void rumble_poll(void)
{
    static int on[2] = { -1, -1 }, cur[2]; static DWORD until[2];
    if (!pXInputSetState) return;
    for (int p = 0; p < 2; p++) {
        int f = InterlockedExchange(&g_rm_force[p], 0), ms = g_rm_ms[p]; DWORD now = GetTickCount();
        int left = on[p] >= 0 ? (int)(until[p] - now) : 0;
        if (on[p] >= 0 && (left <= 0 || g_menu_open || on[p] != g_pad_x[p])) { XVIB z = { 0, 0 }; pXInputSetState(on[p], &z); on[p] = -1; cur[p] = 0; left = 0; }
        if (!f || g_menu_open || g_pad_x[p] < 0 || (left > 0 && f < cur[p])) continue;
        XVIB v = { (WORD)f, (WORD)(f / 2) };
        pXInputSetState(g_pad_x[p], &v); on[p] = g_pad_x[p]; cur[p] = f; until[p] = now + ms;
    }
}
static void rumble_stop(void) { XVIB z = { 0, 0 }; for (int p = 0; p < 2 && pXInputSetState; p++) if (g_pad_x[p] >= 0) pXInputSetState(g_pad_x[p], &z); }

/* ------------------------------------------------------------------ once for every step of the fight (game thread) */
static void fight_step(void)
{
    static int life[2]; static uint32_t last, quiet[2];
    uint32_t t = G32(0x2dfcec); int fresh = t - last > 30; last = t;   /* another fight, or a saved one */
    for (int p = 0; p < 2; p++) {
        int l = (int16_t)G16(g_pbase[p] + 0xd1); if (l < 0) l = 0;   /* (144 = full; just below zero = down) */
        int d = life[p] - l;
        quiet[p] = d || fresh ? 0 : quiet[p] + 1;
        if (!fresh && d > 0) {
            int ko = l == 0, f = ko ? 0xffff : 0x2800 + d * 0x480, ms = ko ? 500 : 100 + d * 6;
            if (f > 0xffff) f = 0xffff;
            rumble_ask(p, f, ms); rumble_ask(p ^ 1, f / 3, ms);
            if (getenv("SF2T_TRLOG")) lg("hit: player %d loses %d, %d left, rumble %04x for %d ms", p + 1, d, l, f, ms);
        }
        if (g_training && l < 144 && (l < 80 || quiet[p] > 45)) {
            /* its three copies (the last is the one drawn), and the two bars drawn again, as the game does when it refills them */
            for (int k = 0xcf; k <= 0xd3; k += 2) G16(g_pbase[p] + k) = 144;
            l = 144;
            ((void (__cdecl *)(int))G(0x15f8f8))((int16_t)G16(g_pbase[0] + 0xd3)); ((void (__cdecl *)(int))G(0x15f94c))((int16_t)G16(g_pbase[1] + 0xd3));
        }
        life[p] = l;
    }
    if (!g_training) return;
    G16(0x2e481a) = 99; G32(0x21ec98) = 1;   /* the clock, and the game's own switch that stops it */
    uint16_t cmd = 0;
    int away = (int16_t)G16(g_pbase[1] + 0x70) > (int16_t)G16(g_pbase[0] + 0x70) ? 1 : 2;
    if (g_tr_dummy == 1) cmd = 4;
    if (g_tr_dummy == 2) cmd = 8;
    if (g_tr_dummy == 3) cmd = (int16_t)G16(g_pbase[0] + 0x74) > 44 ? away : away | 4;   /* on his feet against jumps */
    if (!TR_CMD(1)) TR_CMD(1) = cmd;      /* (a second pad, if there is one, wins) */
    volatile uint8_t *ks = (volatile uint8_t *)G(V->key_state);
    for (int c = 1; c < 0x7e; c++) if (ks[c] && code_to_scan(c) == 1) { G32(0x21fa64) = 1; G32(0x21fa68) = 0; if (!g_tr_back) lg("training: left with Esc"); g_tr_back = 1; break; }
}

/* the two players' commands, just read */
static uint16_t g_tr_from1; static int g_tr_wait;
static void __cdecl h_cmd1(REGS *r)
{
    if (!g_pbase[0] || r->ebx != (uint32_t)(uintptr_t)G(g_pbase[0])) return;
    g_tr_from1 = 0;
    if (!g_training) return;
    uint32_t a = G32(TR_S1), b = G32(TR_S2);
    if (G16(0x2c903c) == 4 && a == 8 && (b == 2 || b == 4)) {   /* player 1 has chosen: now he moves player 2 */
        uint16_t v = TR_CMD(0);
        if (g_tr_wait && !(v & 0x770)) g_tr_wait = 0;            /* (not with the same press) */
        g_tr_from1 = g_tr_wait ? v & 0xf : v; TR_CMD(0) = 0;
    } else g_tr_wait = 1;
    if (a == 0x40) TR_CMD(0) = (GetTickCount() / 60) & 1 ? 0x10 : 0;   /* no handicap: straight to the stage */
}
static void __cdecl h_cmd2(REGS *r)
{
    if (!g_pbase[1] || r->ebx != (uint32_t)(uintptr_t)G(g_pbase[1])) return;
    if (*(uint32_t *)(uintptr_t)(r->ebp + 4) == (uint32_t)(uintptr_t)G(0x168608)) { fight_step(); return; }
    if (!g_training) return;
    if (g_tr_from1) TR_CMD(1) = g_tr_from1;
    if (G32(TR_S2) == 0x40) TR_CMD(1) = (GetTickCount() / 60) & 1 ? 0x10 : 0;
}

static void tr_call(uint32_t at, hookfn fn, int len)   /* a call to fn in place of len bytes */
{
    uint8_t *t = g_thunks + g_nthunks++ * 32, *p = t, *f = (uint8_t *)G(at); DWORD old;
    *p++ = 0x60; *p++ = 0x9c; *p++ = 0x54;
    *p++ = 0xe8; *(int32_t *)p = (int32_t)((uint8_t *)fn - (p + 4)); p += 4;
    *p++ = 0x83; *p++ = 0xc4; *p++ = 0x04; *p++ = 0x9d; *p++ = 0x61; *p++ = 0xc3;
    VirtualProtect(f, len, PAGE_EXECUTE_READWRITE, &old);
    memset(f, 0x90, len); f[0] = 0xe8; *(int32_t *)(f + 1) = (int32_t)(t - (f + 5));
    FlushInstructionCache(GetCurrentProcess(), f, len);
}
static void training_patch(void)
{
    static const struct { uint32_t at; uint8_t was[6], now[6]; int n; } e[] = {
        { 0x1405eb, { 0x66, 0x83, 0xff, 4 }, { 0x66, 0x83, 0xff, 5 }, 4 },                          /* down from the last line */
        { 0x140607, { 0x66, 0xbf, 3, 0 }, { 0x66, 0xbf, 4, 0 }, 4 },                                /* up from the first */
        { 0x140610, { 0x66, 0x83, 0xff, 2 }, { 0x66, 0x83, 0xff, 3 }, 4 },                          /* OPTIONS */
        { 0x140671, { 0x66, 0x83, 0xff, 1, 0x75, 0x34 }, { 0x66, 0x83, 0xff, 2, 0x77, 0x34 }, 6 },  /* the lines that a player's button chooses */
        { 0x140819, { 0x66, 0x83, 0xff, 1, 0x75, 0x62 }, { 0x66, 0x83, 0xff, 2, 0x77, 0x62 }, 6 },  /* the pad's check before a fight */
        { 0x1407e0, { 0x66, 0xbf, 4, 0 }, { 0x66, 0xbf, 5, 0 }, 4 },                                /* nobody chose */
    };
    static const uint8_t copy[8] = { 0x66, 0x8b, 0x43, 0x64, 0x66, 0x89, 0x43, 0x64 };
    int ok = !strncmp(V->name, "1.6", 3) && !memcmp(G(0x1ec318), copy, 8) && !memcmp(G(0x1ec3f0), copy, 8);
    for (unsigned i = 0; i < sizeof e / sizeof *e && ok; i++) ok = !memcmp(G(e[i].at), e[i].was, e[i].n);
    uint8_t *o = (uint8_t *)G(0x1408fb), *m = (uint8_t *)G(0x1409d4);
    if (!ok || o[0] != 0xc7 || o[1] != 5 || m[0] != 0x55 || m[1] != 0x8b) { lg("training: not this version of the game"); return; }
    for (unsigned i = 0; i < sizeof e / sizeof *e; i++) {
        DWORD old; uint8_t *f = (uint8_t *)G(e[i].at);
        VirtualProtect(f, e[i].n, PAGE_EXECUTE_READWRITE, &old); memcpy(f, e[i].now, e[i].n); FlushInstructionCache(GetCurrentProcess(), f, e[i].n);
    }
    hook(0x1409d4, h_menu_text, "menu_text");
    tr_call(0x1408fb, h_menu_out, 10);
    tr_call(0x1ec318, h_cmd1, 8); tr_call(0x1ec3f0, h_cmd2, 8);
}
