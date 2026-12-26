/* Akuma's Raging Demon (Shun Goku Satsu), work in progress, step 1.
 *
 * The DOS game has no such move, so the loader directs it with what the game has:
 *  - command, with the super bar full: LP, LP, forward, LK, HP (as on the PlayStation patch), read from the game's
 *    own key state, so keyboard and pads both work;
 *  - the glide is Akuma's real Ashura Senku (teleport) forward, started by pressing its keys for him;
 *  - if he reaches the opponent during the glide: the screen goes black with hit sparks for about a second
 *    and the opponent loses about three quarters of a full health bar (never below 1 for now: no KO yet);
 *  - a miss just spends the bar, like on the PlayStation.
 * Only with akuma_barra_super=1 (the bar has to fill first). */

#define RD_HEALTH  0xd3   /* word: health as the bar shows it (follows RD_LIFE a step per frame) */
#define RD_LIFE    0xd1   /* word: health (below 0 = knocked out when hit) */
#define RD_LIFE2   0xcf   /* word: second copy the game keeps with it */
#define RD_X       0x70   /* word: position on the stage */
#define RD_Y       0x74   /* word: height (40 = on the ground) */


/* The finishing blow, on the game thread between two frames (h_vsync): the game's own "throw slam" hit
   routine (0x1e0e48 in 1.6), called as if Akuma's move code did it, knocks the opponent down; the game then
   handles the fall and, with the health gone, the knock-out. Game addresses for 1.6 (others: not yet). */
#define RD_DAMAGE 64   /* about 44% of the 144 health points, near Super Turbo's strongest super combos */
static volatile int g_rd_job, g_rd_target, g_rd_super_p, g_rd_ko;
/* The game stands still behind the white screen, as in the arcade's dark screen (with the game running, the
   opponent fell and got up behind it). The loader keeps ticking and drawing meanwhile; only the game thread waits. */
static void rd_freeze(int ko)
{
    while (g_rd_black > 0 && !g_quit) { Sleep(4); game_close_check(); }
    if (ko) g_rd_ten = 1;   /* the 天 goes behind the fighters on the game's own SUPER COMBO FINISH screen */
}
static void rd_pose_log(void);
static void rd_pose_tick(void);
static volatile int g_rd_pose[2];
/* After SUPER COMBO FINISH the game counts 280 ticks before TIME / VITAL / BONUS, the time of a win pose. Akuma has
   already struck his 天 behind the rays, so after the Raging Demon it was four seconds of nothing: two of them go.
   0x2dfce0 = ticks, 0x2ddb74 >= 0 = the winner's part of the round. */
static int g_rd_wait;
static void rd_wait_tick(void)
{
    if (!g_rd_wait || strncmp(V->name, "1.6", 3)) return;
    if (G16(g_pbase[0] + RD_LIFE) == 144 && G16(g_pbase[1] + RD_LIFE) == 144) { g_rd_wait = 0; return; }
    int t = (int)G32(0x2dfce0);
    if ((int)G32(0x2ddb74) < 0 || t < 0x78) return;
    if (t < 0x100) { G32(0x2dfce0) = G32(0x2dfcec) = 0x100;   /* (and the count at the last picture, or the game takes the jump back) */ lg("raging demon: wait shortened at %ld", (long)g_frames); }
    g_rd_wait = 0;
}
static void raging_game_tick(void)
{
    if (getenv("SF2T_MSGHOLD") && G16(0x2e4856) == 1 && G16(0x2d7aa8) >= 2) {   /* test: a hit message that lasts until the final scene is asked for (scene_wait_patch) */
        static LONG asked; if (G16(0x2e47e8) == 1 && !asked) { asked = g_frames; lg("MSGHOLD: scene asked at %ld, message %d", (long)g_frames, (int16_t)G16(0x2dfcfa)); }
        if (!asked) G16(0x2dfcfa) = (uint16_t)-4;                        /* neither shown nor gone */
        else if ((int16_t)G16(0x2dfcfa) == -4 && g_frames - asked > 30) { G16(0x2dfcfa) = 0xffff; lg("MSGHOLD: message gone at %ld", (long)g_frames); }
    }
    rd_wait_tick();
    rd_pose_log();
    rd_pose_tick();
    int job = g_rd_job; if (!job) return;
    g_rd_job = 0;
    int p = job - 1; uint32_t me = g_pbase[p], op = g_pbase[p ^ 1];
    if (strncmp(V->name, "1.6", 3)) {   /* the hit routine's addresses are known for 1.6 only: health, no fall */
        int v = g_rd_target > 0 ? g_rd_target : 1;
        G16(op + RD_LIFE) = (uint16_t)v; G16(op + RD_LIFE2) = (uint16_t)v;
        rd_freeze(0);
        return;
    }
    const uint32_t CUR = 0x2e48a4, HITID = 0x2e3ffc, SPARK = 0x2e4000, XOFF = 0x2e4004, YOFF = 0x2e4008, PUSH = 0x2e400c, FN = 0x1e0e48;
    uint32_t save = G32(CUR);
    int target = g_rd_target;
    G32(CUR) = (uint32_t)(uintptr_t)G(me);

    G16(HITID) = 0x0f; G8(SPARK) = 2; G16(XOFF) = G8(me + 0xb9) ? 0x26 : 0xffda; G16(YOFF) = 0; G32(PUSH) = 0x1180050;
    ((void (*)(void))G(FN))();
    G32(CUR) = save;
    /* the health it leaves; below zero = knocked out (the hit routine stops at 0, the fall checks for < 0) */
    G16(op + RD_LIFE) = (uint16_t)target; G16(op + RD_LIFE2) = (uint16_t)target;
    /* a knock-out by a super combo: the game's own mark on the loser (+0xa1), which makes it play SUPER COMBO FINISH
       (rays background, voice, bonus) when the round ends, as for the other fighters' supers */
    if (target < 0) g_rd_wait = 1;
    if (target < 0) G8(op + 0xa1) = 1;   /* (0x1683b0 saves by itself all that the end of the finish puts back) */
    lg("raging demon: blow landed at %ld, life now %d", (long)g_frames, (int16_t)G16(op + RD_LIFE));
    rd_freeze(target < 0);
    g_rd_pose[p] = target < 0 ? 1 : 2;   /* his "天" pose: at the win (KO) or right now (rd_pose_tick) */
}
/* Akuma's two win poses are one animation (0x52) in two versions, picked at random by his win routine (0x172ff8 in
   1.6): 0 = facing the opponent (frames 0x49-0x4d), 1 = his back turned with the 天 on it (frames 0x4f-0x56).
   After the Raging Demon it is always the 天 one, as in the arcade:
   - knock-out: when the win routine has picked version 0, the loader starts version 1 instead;
   - opponent still standing: after the white screen he stops gliding and strikes the pose, standing (state 0),
     for about a second, or until the player moves him.
   0x1d753c(fighter, animation, version) is the game's "start animation". */
static void rd_anim(uint32_t me, int anim, int ver)
{
    uint32_t cur = G32(0x2e48a4);
    G32(0x2e48a4) = (uint32_t)(uintptr_t)G(me);
    ((void (__cdecl *)(void *, int, int))G(0x1d753c))(G(me), anim, ver);
    G32(0x2e48a4) = cur;
}
static void rd_pose_tick(void)
{
    static int t[2];
    if (!g_pbase[0] || strncmp(V->name, "1.6", 3)) return;
    for (int p = 0; p < 2; p++) {
        uint32_t me = g_pbase[p], op = g_pbase[p ^ 1];
        if (!g_rd_pose[p]) continue;
        if (G16(op + RD_LIFE) == 144 && G16(me + RD_LIFE) == 144) { g_rd_pose[p] = 0; continue; }   /* a new round */
        int fr = G8(me + 0x116);
        if (g_rd_pose[p] == 1) {   /* knock-out: wait for the win routine's choice */
            if (G8(me + 0x10f) == 0x10 && G8(me + 0x110) == 8 && fr >= 0x49 && fr <= 0x4d) {
                G8(me + 0xb9) = 0; rd_anim(me, 0x52, 1);
                lg("raging demon: player %d, the 天 win pose", p + 1);
                g_rd_pose[p] = 0;
            } else if (G8(me + 0x10f) == 0x10 && G8(me + 0x110) == 8 && fr >= 0x4f && fr <= 0x56) g_rd_pose[p] = 0;   /* (already the 天 one) */
            continue;
        }
        if (g_rd_pose[p] == 2) {   /* still standing: the pose now */
            G8(me + 0x10e) = 2; G8(me + 0x10f) = 0; G8(me + 0x110) = 2;
            rd_anim(me, 0x52, 1);
            lg("raging demon: player %d strikes the 天 pose", p + 1);
            g_rd_pose[p] = 3; t[p] = 0;
            continue;
        }
        /* 3: posing; back to his stance after about a second, unless he already moved */
        if (G8(me + 0x10f) != 0 || fr < 0x4f || fr > 0x56) { g_rd_pose[p] = 0; continue; }
        if (++t[p] > 75) { G8(me + 0x110) = 0; g_rd_pose[p] = 0; }
    }
}

/* (diagnosis) Akuma's animation states once his opponent is knocked out: the win pose, logged to learn its frames */
static void rd_pose_log(void)
{
    static int n, prev[2]; static uint8_t seen[2][256];
    if (!g_pbase[0] || n > 400) return;
    for (int p = 0; p < 2; p++) {
        uint32_t me = g_pbase[p], op = g_pbase[p ^ 1];
        if (G8(me + 0x4f) != 0x10 || (int16_t)G16(op + RD_LIFE) > 0 || (G16(op + RD_LIFE) == 0 && G16(me + RD_LIFE) == 0)) { prev[p] = -1; continue; }
        int k = G8(me + 0x10e) << 24 | G8(me + 0x10f) << 16 | G8(me + 0x110) << 8 | G8(me + 0x116);
        if ((k ^ prev[p]) & 0xffffff00) memset(seen[p], 0, 256);   /* a new state: its frames are new */
        if (k != prev[p] && !seen[p][k & 255]) { seen[p][k & 255] = 1; prev[p] = k; n++; lg("akuma pose: player %d state %02x %02x %02x frame %02x (y %d)", p + 1, k >> 24 & 255, k >> 16 & 255, k >> 8 & 255, k & 255, (int16_t)G16(me + RD_Y)); }
    }
}
/* The knock-out screen, as on the Dreamcast: a huge black 天 over the super finish rays (yellow, orange, red),
   drawn by the loader in the game's 320x200. The kanji is built from four brush strokes (no font needed). */
static void rd_fill_poly(uint8_t *m, const float (*pt)[2], int n)
{
    for (int y = 0; y < 200; y++) {
        float xs[16]; int k = 0;
        for (int i = 0; i < n; i++) {
            const float *a = pt[i], *b = pt[(i + 1) % n];
            if ((a[1] <= y + 0.5f) != (b[1] <= y + 0.5f) && k < 16) xs[k++] = a[0] + (y + 0.5f - a[1]) * (b[0] - a[0]) / (b[1] - a[1]);
        }
        for (int i = 1; i < k; i++) for (int j = i; j > 0 && xs[j] < xs[j - 1]; j--) { float t = xs[j]; xs[j] = xs[j - 1]; xs[j - 1] = t; }
        for (int i = 0; i + 1 < k; i += 2)
            for (int x = (int)(xs[i] + 0.5f); x < (int)(xs[i + 1] + 0.5f); x++) if (x >= 0 && x < 320) m[y * 320 + x] = 1;
    }
}
static void rd_ten_layer(uint8_t *v, const uint8_t *pal)
{
    /* Akuma's 天, drawn by the loader as four brush strokes in the game's 320 x 200 */
    static uint8_t mask[320 * 200]; static int built;
    if (!built) {
        built = 1;
        static const float top[][2] = { { 108, 44 }, { 112, 33 }, { 127, 29 }, { 159, 26 }, { 190, 24 }, { 212, 23 }, { 216, 26 },
                                        { 209, 31 }, { 185, 38 }, { 153, 44 }, { 127, 49 }, { 114, 50 } };
        static const float mid[][2] = { { 78, 110 }, { 98, 99 }, { 127, 89 }, { 159, 81 }, { 190, 75 }, { 214, 71 }, { 225, 74 },
                                        { 220, 81 }, { 190, 90 }, { 159, 99 }, { 127, 110 }, { 98, 118 }, { 85, 118 } };
        static const float left[][2] = { { 139, 58 }, { 165, 56 }, { 168, 69 }, { 165, 95 }, { 158, 115 }, { 143, 136 }, { 122, 154 },
                                         { 95, 171 }, { 74, 179 }, { 69, 174 }, { 87, 161 }, { 108, 143 }, { 126, 122 }, { 135, 97 }, { 139, 76 } };
        static const float right[][2] = { { 165, 106 }, { 183, 104 }, { 198, 121 }, { 220, 138 }, { 246, 152 }, { 278, 161 }, { 296, 166 },
                                          { 292, 176 }, { 254, 176 }, { 220, 167 }, { 195, 152 }, { 176, 131 }, { 165, 118 } };
        rd_fill_poly(mask, top, 12); rd_fill_poly(mask, mid, 13); rd_fill_poly(mask, left, 15); rd_fill_poly(mask, right, 13);
    }
    /* the darkest colour of the moment */
    int blk = 0, best = 1 << 30;
    for (int i = 0; i < 256; i++) { int d = pal[i * 3] + pal[i * 3 + 1] + pal[i * 3 + 2]; if (d < best) { best = d; blk = i; } }
    /* only over the rays (colours 17-31): fighters, HUD and texts stay in front */
    for (int k = 0; k < 320 * 200; k++) if (mask[k] && v[k] >= 17 && v[k] <= 31) v[k] = (uint8_t)blk;
}
/* the game's SUPER COMBO FINISH background is on screen: its rays fill colours 16-31, white to red */
static int rd_rays_on(const uint8_t *pal)
{
    for (int i = 16 * 3; i < 19 * 3; i++) if ((pal[i] & 63) < 60) return 0;   /* (the rays turn by cycling 19-31; 16-18 stay white) */
    return 1;
}
static int rd_key(int p, int slot)
{
    /* not the game's key table: its page is the IRQ trap page (PAGE_GUARD), off limits for this thread */
    uint8_t code = G8((p ? V->keys_p2 : V->keys_p1) + slot);
    int sc = code_to_scan(code);
    return sc && g_scan_down[sc & 0x1ff];
}
/* Only what changes is sent: the game takes the keyboard one byte at a time, and releasing all ten keys at every step
   filled the queue, so parts of the motion were lost (down-forward most of all) and Super Combos did not come out. */
static uint8_t g_rd_down[2][10];
static void rd_sync(int p) { for (int s = 0; s < 10; s++) g_rd_down[p][s] = rd_key(p, s) != 0; }   /* a command starts: what is held now */
static void rd_press(int p, int slot, int down)
{
    if (g_rd_down[p][slot] == (down != 0)) return;
    g_rd_down[p][slot] = down != 0;
    uint8_t code = G8((p ? V->keys_p2 : V->keys_p1) + slot);
    send_scan(code_to_scan(code), down);
}

/* a hit sound: the biggest sample the game started in the frames where someone lost health */
static struct { const uint8_t *p; uint32_t size, rate, vol; } g_rd_hit;
static void rd_learn_hit_sound(void)
{
    static int prevh[2] = { -1, -1 };
    for (int p = 0; p < 2; p++) {
        int h = (int16_t)G16(g_pbase[p] + RD_HEALTH);
        if (prevh[p] >= 0 && h > prevh[p] + 20) g_rd_hit.p = NULL;   /* new round or fight: samples may be reloaded */
        if (prevh[p] >= 0 && h < prevh[p] && h > 0 && !g_rd_black) {   /* someone was hit */
            long best = -1; int bi = -1;
            for (int i = 0; i < 8; i++)
                if (g_snd_recent[i].p && g_snd_recent[i].size < 12000 && (long)g_frames - g_snd_recent[i].frame <= 2 && g_snd_recent[i].frame > best)
                    { best = g_snd_recent[i].frame; bi = i; }
            if (bi >= 0) {
                g_rd_hit.p = g_snd_recent[bi].p; g_rd_hit.size = g_snd_recent[bi].size;
                g_rd_hit.rate = g_snd_recent[bi].rate; g_rd_hit.vol = g_snd_recent[bi].vol;
            }
        }
        prevh[p] = h;
    }
}
static void rd_countdown(void)   /* one game tick of the white screen; the 天 waits at most about 30 s for its screen */
{
    { static int wait; if (g_rd_ten == 1) { if (++wait > 2100) { g_rd_ten = 0; wait = 0; } } else wait = 0; }
    if (g_rd_black > 0) {
        g_rd_black--;
        if (!g_rd_black && g_rd_super_p) { G32(g_pbase[g_rd_super_p - 1] + 0x11e) = 0; g_rd_super_p = 0; }
        /* the hits in the dark: a burst at the start, then a few more */
        static const int at[] = { 86, 82, 78, 72, 66, 60, 52, 44, 34 };
        for (unsigned i = 0; i < sizeof at / sizeof at[0]; i++)
            if (g_rd_black == at[i]) { if (g_rd_hit.p) sfx_start(g_rd_hit.p, g_rd_hit.size, g_rd_hit.rate, g_rd_hit.vol); if (i == 0) lg("raging demon: hit sound %s (%u bytes)", g_rd_hit.p ? "yes" : "none learnt yet", g_rd_hit.size); }
    }
}
static void raging_frame(int ticks)
{
    static int step[2], timer[2], prevk[2], inj[2], watch[2], fwd_slot[2], glided[2], tries[2], x0[2], air[2], thr[2], life0[2];
    if (!g_akuma_bar) return;
    rd_learn_hit_sound();
    for (int t = 0; t < ticks; t++) rd_countdown();   /* (the loop can be slower than the ticks: none is lost) */
    for (int p = 0; p < 2; p++) {
        uint32_t me = g_pbase[p], op = g_pbase[p ^ 1];
        if (G8(me + 0x4f) != 0x10 || !HUMAN(p)) { step[p] = 0; if (inj[p]) { inj[p] = 0; g_macro_on[p] = 0; } continue; }
        int fwd = (int16_t)G16(me + RD_X) < (int16_t)G16(op + RD_X) ? 3 : 2;   /* slot 3 = right, 2 = left */

        /* pressing the Ashura Senku keys for him: forward, down, down-forward + the three punches */
        g_rd_busy[p] = inj[p] || watch[p] || g_rd_black > 0;
        if (!inj[p] && !watch[p]) g_rd_want[p] = 0;
        /* the glide has started when he moves fast along the stage (the special-move flag can still be on from an
           earlier move, so it can't tell) */
        if ((inj[p] || watch[p]) && !glided[p]) {
            /* a Shoryuken from the same keys moves him too, but off the ground: what it moved is not counted */
            if ((int16_t)G16(me + RD_Y) > 44) air[p] = 1;
            else if (air[p]) { air[p] = 0; x0[p] = (int16_t)G16(me + RD_X); }
            int dx = (int16_t)G16(me + RD_X) - x0[p]; if (dx < 0) dx = -dx;
            if (dx > 24 && !air[p]) {
                glided[p] = 1; g_rd_spent[p] = 1;
                G8(me + 0x1f5) = 0;                                      /* the bar is spent only now, hit or miss */
                lg("raging demon: player %d glides", p + 1);
            }
        }
        if (inj[p]) {
            if (!g_macro_on[p]) rd_sync(p);
            g_macro_on[p] = 1;
            int t = 20 - inj[p]--;
            int f = fwd_slot[p];
            if (t == 0) { for (int s = 0; s < 10; s++) rd_press(p, s, 0); rd_press(p, f, 1); }
            if (t == 4) { rd_press(p, f, 0); rd_press(p, 1, 1); }
            if (t == 8) { rd_press(p, f, 1); }
            if (t == 10) { rd_press(p, 4, 1); rd_press(p, 5, 1); rd_press(p, 6, 1); }
            if (t == 18) { for (int s = 0; s < 10; s++) rd_press(p, s, 0); }
            /* typed by hand, the command ends on HP, so he is still throwing that punch and the game ignores the
               teleport keys: press them again until the glide starts (about a second at most) */
            if (!inj[p] && !glided[p] && tries[p] < 6) { inj[p] = 20; tries[p]++; }
            if (!inj[p]) g_macro_on[p] = 0;
            if (!inj[p] && !glided[p] && tries[p] >= 6) { watch[p] = 0; lg("raging demon: player %d, the glide never started (bar kept)", p + 1); }
            continue;
        }
        if (watch[p]) {
            watch[p]--;
            int d = (int16_t)G16(me + RD_X) - (int16_t)G16(op + RD_X); if (d < 0) d = -d;
            /* the blow lands as he glides through the opponent (his own throw can't be used: the glide goes past) */
            if (glided[p] && !thr[p] && (d < 48 || getenv("SF2T_RDHIT"))) {   /* (test: SF2T_RDHIT lands it whatever the distance) */
                thr[p] = 1; life0[p] = (int16_t)G16(op + RD_LIFE);
            }
            if (thr[p] && --thr[p] == 0) {
                int h = life0[p], nh = h - (getenv("SF2T_RDDMG") ? atoi(getenv("SF2T_RDDMG")) : RD_DAMAGE);   /* (test: SF2T_RDDMG) */   
                if (g_training && nh < 1) nh = 1;            /* nobody is knocked out in training */
                g_rd_target = nh; g_rd_job = p + 1;          /* the game thread lands the hit (raging_game_tick) */
                g_rd_black = 90;
                watch[p] = 0;
                lg("raging demon: player %d hits (distance %d), life %d -> %d", p + 1, d, h, nh);
            } else if (!watch[p]) {
                lg("raging demon: player %d missed%s", p + 1, glided[p] ? "" : " (the glide never started)");
            }
            continue;
        }

        /* command: LP, LP, forward, LK, HP (edges), each within about half a second of the last */
        int k = 0;
        if (rd_key(p, 4)) k |= 1;
        if (rd_key(p, fwd)) k |= 2;
        if (rd_key(p, 7)) k |= 4;
        if (rd_key(p, 6)) k |= 8;
        int edge = k & ~prevk[p]; prevk[p] = k;
        if (step[p] && ++timer[p] > 36) step[p] = 0;
        static const int want[5] = { 1, 1, 2, 4, 8 };
        if (edge) {
            if (edge & want[step[p]]) { step[p]++; timer[p] = 0; }
            else if (edge & 1) { step[p] = 1; timer[p] = 0; }
            else step[p] = 0;
        }
        if (g_rd_macro[p]) { g_rd_macro[p] = 0; step[p] = 5; lg("raging demon: player %d hotkey", p + 1); }
        if (step[p] == 5) {
            step[p] = 0;
            if ((int8_t)G8(me + 0x1f5) < 0x30) { lg("raging demon: player %d command, bar not full", p + 1); continue; }
            if ((int16_t)G16(me + RD_Y) > 44) { lg("raging demon: player %d command in the air, ignored", p + 1); continue; }   /* ground only, as in the arcade */
            g_rd_started[p] = 0; g_rd_want[p] = 1; air[p] = 0; thr[p] = 0;

            fwd_slot[p] = fwd; inj[p] = 20; watch[p] = 60; glided[p] = 0; tries[p] = 0; x0[p] = (int16_t)G16(me + RD_X);
            lg("raging demon: player %d command, gliding", p + 1);
        }
    }
}
