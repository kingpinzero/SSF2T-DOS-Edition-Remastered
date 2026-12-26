/*
 * From the stick to the game's eight directions. Included by gamepad.h (the calibration screen is in padcal.h).
 *
 * The game only knows keys: up, down, left, right, and a diagonal is two keys together. Reading each axis on its own
 * (more than 40% = pressed) makes the dead zone a square: with the stick at half travel neither axis gets there on a
 * diagonal, so there were no diagonals at all. Here the dead zone is a circle and the direction is the angle.
 */
typedef struct { int cx, cy, rx, ry, dead, diag; } PADCAL;   /* centre; reach of each axis; dead zone (% of the reach); width of a diagonal in degrees */
static const PADCAL g_cal_def = { 0, 0, 30000, 30000, 38, 50 };
static PADCAL g_cal[2] = { { 0, 0, 30000, 30000, 38, 50 }, { 0, 0, 30000, 30000, 38, 50 } };
static int g_diag_help = 1;
static struct { int x, y; uint32_t dpad; } g_raw[2];          /* as the pad gives them (y upwards), for the calibration */
#define XB_DIRS 15u

static void stick_polar(const PADCAL *c, int x, int y, double *r, double *a)   /* r: 1 = the whole reach; a: degrees, 0 = right, 90 = up */
{
    double dx = (double)(x - c->cx) / c->rx, dy = (double)(y - c->cy) / c->ry;
    *r = sqrt(dx * dx + dy * dy); *a = atan2(dy, dx) * 57.29577951; if (*a < 0) *a += 360;
}
static int angle_dir(double a, double diag, int was)          /* 0 = right, 1 = up-right, 2 = up ... 7; was = the one before, that holds on for 3 more degrees */
{
    if (was >= 0) {
        double d = a - was * 45.0; while (d > 180) d -= 360; while (d < -180) d += 360;
        if (fabs(d) <= (was & 1 ? diag : 90 - diag) / 2 + 3) return was;
    }
    int q = (int)(a / 90) & 3; double m = a - q * 90, e = (90 - diag) / 2;
    return m < e ? q * 2 : m > 90 - e ? (q * 2 + 2) & 7 : q * 2 + 1;
}
static const uint32_t g_dir_bits[8] = { XB_RIGHT, XB_RIGHT | XB_UP, XB_UP, XB_UP | XB_LEFT, XB_LEFT, XB_LEFT | XB_DOWN, XB_DOWN, XB_DOWN | XB_RIGHT };
static uint32_t stick_dirs(int p, int x, int y)
{
    static int was[2] = { -1, -1 };
    double r, a; stick_polar(&g_cal[p], x, y, &r, &a);
    if (r * 100 < g_cal[p].dead * (was[p] >= 0 ? 0.85 : 1.0)) { was[p] = -1; return 0; }
    was[p] = angle_dir(a, g_cal[p].diag, was[p]);
    return g_dir_bits[was[p]];
}

/* Help with the diagonals: the game looks at the keys 60 times a second, and a diagonal crossed quickly can fall between
   two looks, or never be there (d-pads often go from down to forward without it): the Hadoken does not come out. A
   direction stays for at least one look, a diagonal for two, and a jump from a side to the next one passes through the
   diagonal in between. What comes after waits its turn, the buttons too, so that the order is kept. */
static int one_dir(uint32_t d) { return d == XB_UP || d == XB_DOWN || d == XB_LEFT || d == XB_RIGHT; }
static int two_dirs(uint32_t d) { return d == (XB_UP | XB_LEFT) || d == (XB_UP | XB_RIGHT) || d == (XB_DOWN | XB_LEFT) || d == (XB_DOWN | XB_RIGHT); }
static struct { uint32_t out, last, q[8]; int n; double since; } g_help[2];
static uint32_t diag_help_at(int p, uint32_t now, double ms)
{
    if (!g_diag_help) { g_help[p].n = 0; return g_help[p].out = g_help[p].last = now; }
    if (now != g_help[p].last) {
        uint32_t a = g_help[p].last & XB_DIRS, b = now & XB_DIRS;
        if (a != b && one_dir(a) && one_dir(b) && two_dirs(a | b) && g_help[p].n < 7) g_help[p].q[g_help[p].n++] = (g_help[p].last & ~XB_DIRS) | a | b;
        if (g_help[p].n == 8) g_help[p].q[7] = now; else g_help[p].q[g_help[p].n++] = now;
        g_help[p].last = now;
    }
    while (g_help[p].n) {
        uint32_t o = g_help[p].out & XB_DIRS, w = g_help[p].q[0] & XB_DIRS;
        if (o != w) {
            if (o && ms - g_help[p].since < (two_dirs(o) ? 34 : 17)) break;
            g_help[p].since = ms;
        }
        g_help[p].out = g_help[p].q[0];
        memmove(g_help[p].q, g_help[p].q + 1, --g_help[p].n * sizeof g_help[p].q[0]);
    }
    return g_help[p].out;
}
static double ms_now(void) { LARGE_INTEGER f, c; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&c); return c.QuadPart * 1000.0 / f.QuadPart; }
