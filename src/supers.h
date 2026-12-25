/*
 * Super Combo hotkey (LB + LT on a pad, see gamepad.h): the loader types the fighter's Super Combo command for
 * him, through the same keys the game reads, so the game itself checks the bar and does the move. Charge moves
 * hold back for a second first. Akuma's Raging Demon is the loader's own move (raging.h).
 * The commands of Super Street Fighter II Turbo, by fighter number (the order of the game's file names).
 * Included by loader.c after raging.h.
 */
enum { SD_F = 1, SD_B = 2, SD_U = 4, SD_D = 8, SD_P = 16, SD_K = 32 };
typedef struct { uint8_t m, t; } SSTEP;                     /* what is held (relative to the facing) and for how long */
#define SQCF  { SD_D, 3 }, { SD_D | SD_F, 3 }, { SD_F, 3 }
#define SQCB  { SD_D, 3 }, { SD_D | SD_B, 3 }, { SD_B, 3 }
#define CHG  { SD_B, 62 }
#define CHGD { SD_D | SD_B, 62 }
#define FBF  { SD_F, 3 }, { SD_B, 3 }, { SD_F, 3 }
#define SPIN { SD_F, 1 }, { SD_D | SD_F, 1 }, { SD_D, 1 }, { SD_D | SD_B, 1 }, { SD_B, 1 }, { SD_U | SD_B, 1 }, { SD_U, 1 }, { SD_U | SD_F, 1 }
static const SSTEP s_qcfqcf_p[] = { SQCF, SQCF, { SD_F | SD_P, 4 }, { 0, 0 } };
static const SSTEP s_qcfqcf_k[] = { SQCF, SQCF, { SD_F | SD_K, 4 }, { 0, 0 } };
static const SSTEP s_qcbqcb_p[] = { SQCB, SQCB, { SD_B | SD_P, 4 }, { 0, 0 } };
static const SSTEP s_chg_p[] = { CHG, FBF, { SD_F | SD_P, 4 }, { 0, 0 } };
static const SSTEP s_chg_k[] = { CHG, FBF, { SD_F | SD_K, 4 }, { 0, 0 } };
static const SSTEP s_chgd_k[] = { CHGD, { SD_D | SD_F, 2 }, { SD_D | SD_B, 2 }, { SD_U | SD_F | SD_K, 4 }, { 0, 0 } };
static const SSTEP s_720_p[] = { SPIN, SPIN, { SD_P, 3 }, { 0, 0 } };
static const SSTEP *const g_super_cmd[16] = {
    s_qcfqcf_p,   /*  0 Ryu: Shinku Hadoken */
    s_chg_p,      /*  1 E. Honda: Oni Muso */
    s_chg_p,      /*  2 Blanka: Ground Shave Rolling */
    s_chgd_k,     /*  3 Guile: Double Somersault */
    s_qcfqcf_p,   /*  4 Ken: Shoryureppa */
    s_chg_k,      /*  5 Chun-Li: Senretsu Kyaku */
    s_720_p,      /*  6 Zangief: Final Atomic Buster */
    s_qcbqcb_p,   /*  7 Dhalsim: Yoga Inferno */
    s_chg_k,      /*  8 M. Bison (Vega in Japan): Knee Press Nightmare */
    s_qcfqcf_k,   /*  9 Sagat: Tiger Genocide */
    s_chg_p,      /* 10 Balrog (M. Bison in Japan): Crazy Buffalo */
    s_chgd_k,     /* 11 Vega (Balrog in Japan): Rolling Izuna Drop */
    s_qcfqcf_k,   /* 12 Cammy: Spin Drive Smasher */
    s_720_p,      /* 13 T. Hawk: Double Typhoon */
    s_qcfqcf_p,   /* 14 Fei Long: Rekka Shinken */
    s_chg_k,      /* 15 Dee Jay: Sobat Carnival */
};
/* 1.6: each fighter's own Super Combo motion reader in the player structure: the word that says how much of the motion
   has been done, its value when only the button is missing, its time left, and the button. With the motion marked as
   done the game does the Super Combo on the press, charge and full circles included: nothing to type, nothing to miss. */
static const struct { uint16_t step, timer; uint8_t done, kick; } g_super_ready[16] = {
    { 0x20a, 0x20c, 0x0c, 0 }, { 0x2e4, 0x2e2, 0x0c, 0 }, { 0x346, 0x34c, 0x0c, 0 }, { 0x3bb, 0x3c1, 0x0c, 1 },
    { 0x3f7, 0x3f9, 0x0a, 0 }, { 0x421, 0x423, 0x0c, 1 }, { 0x46b, 0x46f, 0x10, 0 }, { 0x4cd, 0x4cf, 0x12, 0 },
    { 0x50f, 0x515, 0x0c, 1 }, { 0x56f, 0x571, 0x0a, 0 }, { 0x5b5, 0x5b7, 0x0c, 0 }, { 0x671, 0x673, 0x0c, 1 },
    { 0x6a3, 0x6a5, 0x0a, 1 }, { 0x6c5, 0x6c9, 0x10, 0 }, { 0x6ed, 0x6ef, 0x0c, 0 }, { 0x717, 0x719, 0x0c, 1 },
};
static volatile int g_sup_ready[2];   /* the game thread keeps the motion done while this is on */
static void supers_game_tick(void)
{
    for (int p = 0; p < 2; p++) {
        if (!g_sup_ready[p] || !g_pbase[p]) continue;
        int ch = G8(g_pbase[p] + 0x4f); if (ch > 15) continue;
        G16(g_pbase[p] + g_super_ready[ch].step) = g_super_ready[ch].done; G16(g_pbase[p] + g_super_ready[ch].timer) = 10;
    }
}
/* returns 1 while it is at work */
static int super_now(int p, int ch, int start, int ticks)
{
    static int t[2];
    if (start) { t[p] = 1; g_super_fired[p] = 0; rd_sync(p); g_macro_on[p] = 1; for (int k = 0; k < 10; k++) rd_press(p, k, 0); g_sup_ready[p] = 1; return 1; }
    if (!t[p]) return 0;
    t[p] += ticks;
    if (G8(g_pbase[p] + 0x10e) == 2 && G8(g_pbase[p] + 0x10f) == 0x0c) g_super_fired[p] = 1;   /* (Vega leaps to the wall first: the bar goes only when he strikes) */
    int over = g_super_fired[p] || t[p] > 50 || ch > 15;   /* (about 0.7 s: it also comes out right after landing or getting up) */
    if (over) {
        lg("super combo hotkey: player %d, fighter %d, %s after %d ticks", p + 1, ch, g_super_fired[p] ? "out" : "not possible now", t[p]);
        g_sup_ready[p] = 0; t[p] = 0;
        for (int k = 0; k < 10; k++) rd_press(p, k, 0);
        g_macro_on[p] = 0;
        return 0;
    }
    rd_press(p, g_super_ready[ch].kick ? 9 : 6, t[p] % 8 >= 2 && t[p] % 8 < 6);
    return 1;
}
/* once per game tick, UI thread */
static void supers_frame(int ticks)
{
    static const SSTEP *cmd[2]; static int at[2], left[2], held[2], pend[2], again[2], check[2];
    if (!V || !g_base || !g_pbase[0]) return;
    for (int p = 0; p < 2; p++) {
        uint32_t me = g_pbase[p], op = g_pbase[p ^ 1];
        int ch = G8(me + 0x4f);
        if (!strncmp(V->name, "1.6", 3)) {
            if (super_now(p, ch, 0, ticks)) { g_rd_macro[p] = 0; continue; }
            if (g_rd_macro[p] && ch < 16) {
                g_rd_macro[p] = 0;
                if (!HUMAN(p)) continue;
                if ((int8_t)G8(me + 0x1f5) < 0x30) lg("super combo hotkey: player %d, bar not full", p + 1);
                else super_now(p, ch, 1, 0);
                continue;
            }
        }
        if (g_rd_macro[p] && (ch != 0x10 || !g_akuma_bar)) {   /* (Akuma's is taken by raging.h) */
            g_rd_macro[p] = 0;
            if (ch < 16 && !cmd[p] && !check[p]) {
                if ((int8_t)G8(me + 0x1f5) < 0x30) lg("super combo hotkey: player %d, bar not full", p + 1);
                else { pend[p] = 60; again[p] = g_super_cmd[ch] == s_720_p ? 0 : 2; }
            }
        }
        if (check[p] && (check[p] -= ticks) <= 0) {   /* the bar is still full: it did not come out, once more */
            check[p] = 0;
            if ((int8_t)G8(me + 0x1f5) >= 0x30 && again[p]-- > 0) { pend[p] = 60; lg("super combo hotkey: player %d, again", p + 1); }
        }
        if (pend[p] && !cmd[p]) {   /* in the air the command would be lost: he lands first */
            if ((int16_t)G16(me + RD_Y) > 44) { pend[p] -= ticks; if (pend[p] < 0) pend[p] = 0; }
            else if (ch < 16) { pend[p] = 0; cmd[p] = g_super_cmd[ch]; at[p] = 0; left[p] = cmd[p][0].t; held[p] = -1; rd_sync(p); g_macro_on[p] = 1; lg("super combo hotkey: player %d, fighter %d", p + 1, ch); }
            else pend[p] = 0;
        }
        if (!cmd[p]) continue;
        for (int t = 0; t < ticks && cmd[p]; t++) {
            const SSTEP *s = &cmd[p][at[p]];
            if (held[p] != at[p]) {   /* this step starts: press what it holds, release the rest */
                int right = (int16_t)G16(me + 0x70) < (int16_t)G16(op + 0x70);
                int fwd = right ? 3 : 2, back = right ? 2 : 3;
                int down[10] = { 0 };
                if (s->m & SD_U) down[0] = 1;
                if (s->m & SD_D) down[1] = 1;
                if (s->m & SD_F) down[fwd] = 1;
                if (s->m & SD_B) down[back] = 1;
                if (s->m & SD_P) down[6] = 1;   /* Heavy Punch / Heavy Kick: the Super Combo takes any strength */
                if (s->m & SD_K) down[9] = 1;
                for (int k = 0; k < 10; k++) rd_press(p, k, down[k]);
                held[p] = at[p];
            }
            if (--left[p] > 0) continue;
            at[p]++;
            if (!cmd[p][at[p]].t) { for (int k = 0; k < 10; k++) rd_press(p, k, 0); cmd[p] = NULL; g_macro_on[p] = 0; check[p] = 14; break; }
            left[p] = cmd[p][at[p]].t;
        }
    }
}
static void supers_tick(void)
{
    static LONG lastf = -1;
    if (g_frames == lastf) return;
    int ticks = lastf < 0 ? 1 : (int)(g_frames - lastf); if (ticks > 10) ticks = 10;
    lastf = g_frames;
    supers_frame(ticks);
}
