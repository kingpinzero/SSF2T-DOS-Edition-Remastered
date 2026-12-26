/*
 * F1 > Controls > Calibrate the stick: the player lets go of it, turns it all around, does a few quarter circles, and the
 * loader takes from that the centre, the reach, the dead zone and how wide a diagonal has to be for him (padmap.h).
 * Drawn on the 640 x 400 layer of the bitmap menu, which is quick: the pad must be read all the time while it moves.
 * Included by loader.c after menu.h.
 */
enum { CAL_REST = 1, CAL_TURN, CAL_MOVES, CAL_TEST };
static struct {
    int step, p, n; double t0, sx, sy; PADCAL c;
    double turn, last_a; int have_a, hi_x, lo_x, hi_y, lo_y;
    int sw_n; struct { float t, r, a; } sw[400]; int sw_on, sw_from; double sw_t;      /* the quarter circle being done */
    int moves, dpad_moves, dpad_missed; double dwell[7][8], rmin[8];                   /* for each one: ms on the diagonal, for each width */
    uint32_t dp_last; int dp_diag; double dp_t;
    int was; uint32_t trail[14]; int ntrail; double draw;
    float tx[48], ty[48]; int nt;
} C;
#define CAL_W(i) (40 + (i) * 5)
#define CAL_MOVES_N 6

static void cal_start(int p)
{
    memset(&C, 0, sizeof C); C.p = p; C.step = CAL_REST; C.t0 = ms_now(); C.c = g_cal_def; C.was = -1;
    g_cal_on = 1; g_menu_msg[0] = 0; lg("calibration: player %d", p + 1);
}
static int cal_step(void) { return C.step; }
static void cal_end(int keep)
{
    if (keep) { g_cal[C.p] = C.c; cfg_save(); }
    lg("calibration: %s: centre %d %d, reach %d %d, dead zone %d%%, diagonals %d degrees; d-pad: %d moves, %d without the diagonal", keep ? "kept" : "left", C.c.cx, C.c.cy, C.c.rx, C.c.ry, C.c.dead, C.c.diag, C.dpad_moves, C.dpad_missed);
    g_cal_on = 0; menu_draw();
}
static void cal_next(int step) { C.step = step; C.t0 = ms_now(); C.sw_on = 0; }

/* a quarter circle (or a half one) done with the stick: from about down to about a side, either way */
static void cal_swipe_end(void)
{
    if (C.sw_n < 3 || C.moves >= CAL_MOVES_N) return;
    int k = C.moves; double rm = 9; for (int w = 0; w < 7; w++) C.dwell[w][k] = 0;
    for (int i = 0; i + 1 < C.sw_n; i++) {
        double m = fmod(C.sw[i].a, 90), dt = C.sw[i + 1].t - C.sw[i].t;
        if (m > 15 && m < 75 && C.sw[i].r < rm) rm = C.sw[i].r;
        for (int w = 0; w < 7; w++) if (fabs(m - 45) <= CAL_W(w) / 2.0) C.dwell[w][k] += dt;
    }
    if (rm > 5) return;
    C.rmin[k] = rm; C.moves++;
}
static void cal_result(void)
{
    double rm = 9; int best = 6;
    for (int k = 0; k < C.moves; k++) if (C.rmin[k] < rm) rm = C.rmin[k];
    /* the narrowest diagonal in which nearly all his moves (all but one) stayed for two and a half looks of the game */
    for (int w = 6; w >= 0; w--) { int bad = 0; for (int k = 0; k < C.moves; k++) if (C.dwell[w][k] < 42) bad++; if (bad > 1) break; best = w; }
    if (C.moves) {
        C.c.diag = CAL_W(best);
        if (C.c.diag < 45) C.c.diag = 45;
        int d = (int)(rm * 80); if (d < C.c.dead) C.c.dead = d < 20 ? 20 : d;
    }
}
static void cal_tick(int p)          /* at every reading of the pad (about 200 times a second) */
{
    if (!g_cal_on || p != C.p) return;
    double t = ms_now(); int x = g_raw[p].x, y = g_raw[p].y;
    if (C.step == CAL_REST && t - C.t0 > 900) {           /* (the time to read, and to let go) */
        if (abs(x) > 14000 || abs(y) > 14000) { C.t0 = t - 400; C.n = 0; C.sx = C.sy = 0; }
        else { C.sx += x; C.sy += y; C.n++; }
        if (t - C.t0 > 2200 && C.n > 20) { C.c.cx = (int)(C.sx / C.n); C.c.cy = (int)(C.sy / C.n); C.hi_x = C.lo_x = C.c.cx; C.hi_y = C.lo_y = C.c.cy; cal_next(CAL_TURN); }
    } else if (C.step == CAL_TURN) {
        if (x > C.hi_x) C.hi_x = x;
        if (x < C.lo_x) C.lo_x = x;
        if (y > C.hi_y) C.hi_y = y;
        if (y < C.lo_y) C.lo_y = y;
        double r, a; stick_polar(&C.c, x, y, &r, &a);
        if (r > 0.45) {
            if (C.have_a) { double d = a - C.last_a; while (d > 180) d -= 360; while (d < -180) d += 360; C.turn += d; }
            C.last_a = a; C.have_a = 1;
        } else C.have_a = 0;
        if (fabs(C.turn) >= 1080) {
            int a1 = C.hi_x - C.c.cx, a2 = C.c.cx - C.lo_x, b1 = C.hi_y - C.c.cy, b2 = C.c.cy - C.lo_y;
            C.c.rx = (a1 < a2 ? a1 : a2) * 97 / 100; C.c.ry = (b1 < b2 ? b1 : b2) * 97 / 100;
            if (C.c.rx < 8000) C.c.rx = 8000;
            if (C.c.ry < 8000) C.c.ry = 8000;
            cal_next(CAL_MOVES);
        }
        if (g_raw[p].dpad) cal_next(CAL_MOVES);            /* he plays with the d-pad */
    } else if (C.step == CAL_MOVES) {
        double r, a; stick_polar(&C.c, x, y, &r, &a);
        int down = r > 0.3 && fabs(a - 270) < 25, side = r > 0.3 && (a < 20 || a > 340 || fabs(a - 180) < 20);
        if (down && !C.sw_on) { C.sw_on = 1; C.sw_n = 0; C.sw_t = t; }
        if (C.sw_on) {
            if (down) { C.sw_n = 0; C.sw_t = t; }           /* (still there: it starts when he leaves) */
            if (C.sw_n < 400) { C.sw[C.sw_n].t = (float)(t - C.sw_t); C.sw[C.sw_n].r = (float)r; C.sw[C.sw_n].a = (float)a; C.sw_n++; }
            if (side) { cal_swipe_end(); C.sw_on = 0; }
            else if (t - C.sw_t > 700) C.sw_on = 0;
        }
        uint32_t d = g_raw[p].dpad;                         /* the same with the d-pad: was the diagonal there, and for two looks? */
        if (d != C.dp_last) {
            if (d == XB_DOWN) { C.dp_diag = 0; C.dp_t = t; }
            else if (C.dp_t && (d == (XB_DOWN | XB_LEFT) || d == (XB_DOWN | XB_RIGHT))) { C.dp_diag = 1; C.sx = t; }
            else if (C.dp_t && (d == XB_LEFT || d == XB_RIGHT)) { C.dpad_moves++; if (!C.dp_diag || t - C.sx < 34) C.dpad_missed++; C.dp_t = 0; }
            else if (d) C.dp_t = 0;
            C.dp_last = d;
        }
        if (C.moves + C.dpad_moves >= CAL_MOVES_N) { cal_result(); if (C.dpad_missed) g_diag_help = 1; cal_next(CAL_TEST); C.was = -1; }
    }
    /* what the game would get with these settings */
    { double r, a; stick_polar(&C.c, x, y, &r, &a); uint32_t o = g_raw[p].dpad;
      if (!o) { if (r * 100 < C.c.dead * (C.was >= 0 ? 0.85 : 1.0)) C.was = -1; else { C.was = angle_dir(a, C.c.diag, C.was); o = g_dir_bits[C.was]; } }
      if (C.step >= CAL_MOVES && o && (!C.ntrail || C.trail[C.ntrail - 1] != o)) { if (C.ntrail == 14) memmove(C.trail, C.trail + 1, 13 * sizeof *C.trail), C.ntrail--; C.trail[C.ntrail++] = o; } }
    if (t - C.draw > 30) {
        C.draw = t;
        if (C.nt == 48) { memmove(C.tx, C.tx + 1, 47 * sizeof *C.tx); memmove(C.ty, C.ty + 1, 47 * sizeof *C.ty); C.nt--; }
        C.tx[C.nt] = (float)(x - C.c.cx) / C.c.rx; C.ty[C.nt++] = (float)(y - C.c.cy) / C.c.ry;
        menu_draw();
    }
}
static void cal_button(uint32_t edge)
{
    if (edge & (XB_B | XB_BACK)) { cal_end(0); return; }
    if (edge & XB_A) { if (C.step == CAL_TEST) { cal_end(1); return; } if (C.step == CAL_MOVES && C.moves + C.dpad_moves > 0) { cal_result(); cal_next(CAL_TEST); } }
    if (edge & XB_X) cal_start(C.p);
}

static void cal_arrow(int cx, int cy, uint32_t d, uint32_t col)
{
    int k = -1; for (int i = 0; i < 8; i++) if (g_dir_bits[i] == d) k = i;
    if (k < 0) return;
    double a = k * 0.785398, ux = cos(a), uy = -sin(a);
    for (int j = -10; j <= 10; j++) for (int i = -10; i <= 10; i++) {
        double u = i * ux + j * uy, v = fabs(-i * uy + j * ux);
        if ((u > -9 && u < 1 && v < 2.2) || (u >= 1 && u < 9.5 && v < (9.5 - u) * 0.75)) ovl_rect(cx + i, cy + j, 1, 1, col);
    }
}
static void cal_draw(void)
{
    static const int txt[5] = { 0, S_CAL_REST, S_CAL_TURN, S_CAL_MOVES, S_CAL_TEST };
    int px = 30, py = 30, pw = 580, ph = 340, cx = 172, cy = 206, R = 112, p = C.p;
    ovl_rect(0, 0, OVL_W, OVL_H, RGBA(0, 0, 0, 120));
    ovl_rect(px, py, pw, ph, RGBA(34, 12, 50, 245));
    ovl_rect(px, py, pw, 2, RGBA(240, 180, 40, 255)); ovl_rect(px, py + ph - 2, pw, 2, RGBA(240, 180, 40, 255));
    ovl_rect(px, py, 2, ph, RGBA(240, 180, 40, 255)); ovl_rect(px + pw - 2, py, 2, ph, RGBA(240, 180, 40, 255));
    char s[160]; snprintf(s, sizeof s, "%s - %s", T(S_CAL), T(p ? S_HDR_PAD2 : S_HDR_PAD1));
    ovl_text(px + (pw - text_w(s)) / 2, py + 12, s, RGBA(255, 210, 60, 0));
    /* the eight directions, the dead zone, where the stick is */
    double rr, aa; stick_polar(&C.c, g_raw[p].x, g_raw[p].y, &rr, &aa);
    int now = C.was; if (g_raw[p].dpad) { now = -1; for (int i = 0; i < 8; i++) if (g_dir_bits[i] == g_raw[p].dpad) now = i; }
    for (int j = -R; j <= R; j++) for (int i = -R - 14; i <= R + 14; i++) {      /* (the layer's points are taller than wide) */
        double r = sqrt(i / 110.0 * i / 110.0 + j / 92.0 * j / 92.0); if (r > 1.12) continue;
        double a = atan2(-j / 92.0, i / 110.0) * 57.29577951; if (a < 0) a += 360;
        int k = angle_dir(a, C.c.diag, -1); uint32_t c;
        if (r * 100 < C.c.dead) c = RGBA(20, 8, 30, 255);
        else if (k == now) c = k & 1 ? RGBA(255, 120, 40, 255) : RGBA(240, 180, 40, 255);
        else c = k & 1 ? RGBA(116, 36, 74, 255) : RGBA(62, 40, 104, 255);
        g_ovl[(cy + j) * OVL_W + cx + i] = c;
    }
    for (int i = 0; i < C.nt; i++) { int X = cx + (int)(C.tx[i] * 110), Y = cy - (int)(C.ty[i] * 92); if (X > px + 4 && X < 304 && Y > py + 40 && Y < py + ph - 40) ovl_rect(X - 1, Y - 1, 2, 2, RGBA(150, 220, 255, 255)); }
    if (C.nt) { int X = cx + (int)(C.tx[C.nt - 1] * 110), Y = cy - (int)(C.ty[C.nt - 1] * 92); if (X > px + 6 && X < 302 && Y > py + 40 && Y < py + ph - 40) { ovl_rect(X - 5, Y - 5, 10, 10, RGBA(0, 0, 0, 255)); ovl_rect(X - 4, Y - 4, 8, 8, RGBA(255, 255, 255, 255)); } }
    /* what to do now (the text's lines are divided by |) */
    int tx = 312, ty = py + 58;
    if (C.step <= CAL_MOVES) { snprintf(s, sizeof s, "%d / 3", C.step); ovl_text(tx, ty, s, RGBA(110, 170, 255, 0)); }
    ty += 24;
    char b[400]; snprintf(b, sizeof b, "%s", g_pad_present[p] || g_cal_fake ? T(txt[C.step]) : T(S_CAL_NOPAD));
    for (char *q = b; q; ) { char *e = strchr(q, '|'); if (e) *e = 0; ovl_text(tx, ty, q, RGBA(255, 255, 255, 0)); ty += 18; q = e ? e + 1 : NULL; }
    double f = C.step == CAL_REST ? (ms_now() - C.t0 - 900) / 1300 : C.step == CAL_TURN ? fabs(C.turn) / 1080 : C.step == CAL_MOVES ? (double)(C.moves + C.dpad_moves) / CAL_MOVES_N : 1;
    if (f < 0) f = 0;
    if (f > 1) f = 1;
    if (C.step != CAL_TEST) { ovl_rect(tx, ty + 10, 270, 10, RGBA(60, 40, 90, 255)); ovl_rect(tx, ty + 10, (int)(270 * f), 10, RGBA(240, 180, 40, 255)); }
    else {
        snprintf(s, sizeof s, T(S_CAL_R1), C.c.dead); ovl_text(tx, ty + 8, s, RGBA(230, 190, 80, 0));
        snprintf(s, sizeof s, T(S_CAL_R2), C.c.diag); ovl_text(tx, ty + 26, s, RGBA(230, 190, 80, 0));
        if (C.dpad_moves) { snprintf(s, sizeof s, T(S_CAL_R3), C.dpad_missed, C.dpad_moves); ovl_text(tx, ty + 44, s, RGBA(230, 190, 80, 0)); }
    }
    if (C.step >= CAL_MOVES) for (int i = 0; i < C.ntrail; i++) cal_arrow(tx + 8 + i * 20, py + ph - 66, C.trail[i], two_dirs(C.trail[i]) ? RGBA(255, 130, 50, 255) : RGBA(255, 220, 90, 255));
    const char *h = T(C.step == CAL_TEST ? S_CAL_KEYS2 : S_CAL_KEYS);
    ovl_text(px + (pw - text_w(h)) / 2, py + ph - 24, h, RGBA(170, 170, 190, 0));
}
