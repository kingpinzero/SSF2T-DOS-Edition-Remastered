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
/* once per game tick, UI thread */
static void supers_frame(int ticks)
{
    static const SSTEP *cmd[2]; static int at[2], left[2], held[2];
    if (!V || !g_base || !g_pbase[0]) return;
    for (int p = 0; p < 2; p++) {
        uint32_t me = g_pbase[p], op = g_pbase[p ^ 1];
        int ch = G8(me + 0x4f);
        if (g_rd_macro[p] && (ch != 0x10 || !g_akuma_bar)) {   /* (Akuma's is taken by raging.h) */
            g_rd_macro[p] = 0;
            if (ch < 16 && !cmd[p]) { cmd[p] = g_super_cmd[ch]; at[p] = 0; left[p] = cmd[p][0].t; held[p] = -1; lg("super combo hotkey: player %d, fighter %d", p + 1, ch); }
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
            if (!cmd[p][at[p]].t) { for (int k = 0; k < 10; k++) rd_press(p, k, 0); cmd[p] = NULL; break; }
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
