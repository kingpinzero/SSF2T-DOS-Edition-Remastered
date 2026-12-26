/*
 * Gamepad XInput -> tastiera del gioco.
 * Il gioco legge i tasti dei giocatori da due tabelle di codici interni (configurabili nelle opzioni del gioco):
 *   P1: 0x22cfe4..0x22cfed   P2: 0x22cfee..0x22cff7
 *   [0] su  [1] giu'  [2] sinistra  [3] destra  [4..6] pugni (LP MP HP)  [7..9] calci (LK MK HK)
 * Il codice interno viene riconvertito nello scancode con le tabelle dell'handler tastiera
 * (0x21fab1 normali, 0x21fb31 estesi con prefisso E0) e iniettato come un tasto vero:
 * funziona quindi anche nei menu e rispetta la configurazione dei tasti del gioco.
 * Controller 1 -> giocatore 1, controller 2 -> giocatore 2. Incluso da loader.c.
 * Pads: XInput (Xbox and compatible) first, then DirectInput pads that are not XInput (PlayStation
 * DualSense / DualShock 4 over USB or Bluetooth, generic pads), read with the same button names.
 */
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
typedef struct { WORD wButtons; BYTE bLeftTrigger, bRightTrigger; SHORT sThumbLX, sThumbLY, sThumbRX, sThumbRY; } XPAD;
typedef struct { DWORD dwPacketNumber; XPAD Gamepad; } XSTATE;
typedef DWORD (WINAPI *XInputGetState_t)(DWORD, XSTATE *);
static XInputGetState_t pXInputGetState;
typedef struct { WORD l, r; } XVIB;
static DWORD (WINAPI *pXInputSetState)(DWORD, XVIB *);
static int g_rumble = 1, g_pad_x[2] = { -1, -1 };                     /* rumble; each player's XInput pad (training.h) */
static int g_training, g_tr_dummy, g_tr_bar = 1;                      /* now in training; what player 2 does; Super bars always full */

#define XB_UP 0x0001
#define XB_DOWN 0x0002
#define XB_LEFT 0x0004
#define XB_RIGHT 0x0008
#define XB_START 0x0010
#define XB_BACK 0x0020
#define XB_LB 0x0100
#define XB_RB 0x0200
#define XB_A 0x1000
#define XB_B 0x2000
#define XB_X 0x4000
#define XB_Y 0x8000
/* pseudo-pulsanti per i grilletti */
#define XB_LT 0x10000
#define XB_RT 0x20000

#include <math.h>
#include "padmap.h"
static int g_cal_on, g_cal_fake;                    /* the calibration screen (padcal.h); test: a made-up stick */
static void cal_tick(int p);
static void cal_button(uint32_t edge);
static void cal_start(int p);
static int cal_step(void);

/* direzioni fisse (croce + stick) sugli slot 0..3; i 6 colpi (slot 4..9) sono assegnabili dal menu F1.
 * Predefinito stile "Street Fighter su pad moderno": X Y RB = pugni, A B RT = calci. */
static uint32_t g_padbtn[2][6] = {
    { XB_X, XB_Y, XB_RB, XB_A, XB_B, XB_RT },
    { XB_X, XB_Y, XB_RB, XB_A, XB_B, XB_RT },
};
static const uint32_t g_padbtn_def[6] = { XB_X, XB_Y, XB_RB, XB_A, XB_B, XB_RT };
static const uint32_t g_dirmask[4] = { XB_UP, XB_DOWN, XB_LEFT, XB_RIGHT };
static uint32_t g_superbtn[2];               /* the button that does the Super Combo on its own (0 = none) */
static uint32_t slot_mask(int player, int slot) { return slot < 4 ? g_dirmask[slot] : g_padbtn[player][slot - 4]; }

static int g_menu_capture = -1;
static void menu_set_open(int on);
static void menu_move(int dir);
static int menu_extra_back(void);
static void menu_tab(int dir);
static void menu_change(int dir);
static void menu_activate(void);
static void menu_capture_button(int player, uint32_t mask);

static uint32_t g_pad_prev[2];
static int g_back_combo[2];
static DWORD g_esc_up_at;   /* rilascio ritardato di Esc: il gioco deve vederlo premuto almeno un frame */
static volatile uint8_t g_pad_shadow[128];   /* codici interni tenuti premuti dal pad come tasti del giocatore */
static int g_pad_present[2];

/* codice interno -> scancode (bit 8 = esteso, serve il prefisso E0); 0 se non trovato */
static int code_to_scan(uint8_t code)
{
    if (!code) return 0;
    for (int sc = 1; sc < 0x80; sc++) if (G8(V->kbd_table + sc) == code) return sc;
    for (int sc = 1; sc < 0x80; sc++) if (G8(V->kbd_table_ext + sc) == code) return 0x100 | sc;
    return 0;
}

static void send_scan(int sc, int down)
{
    if (!sc) return;
    if (sc & 0x100) kq_push(0xe0);
    kq_push((sc & 0x7f) | (down ? 0 : 0x80));
}

static uint32_t pad_read(XSTATE *st, int p)
{
    XPAD *g = &st->Gamepad;
    uint32_t b = g->wButtons & 0xffff;
    if (g->bLeftTrigger > 100) b |= XB_LT;
    if (g->bRightTrigger > 100) b |= XB_RT;
    g_raw[p].x = g->sThumbLX; g_raw[p].y = g->sThumbLY; g_raw[p].dpad = b & XB_DIRS;
    if (!(b & XB_DIRS)) b |= stick_dirs(p, g->sThumbLX, g->sThumbLY);     /* the left stick as a d-pad (padmap.h) */
    return b;
}

/* The shoulder buttons LB and LT (L1 and L2 on a PlayStation pad), when no hit is put on them in F1 > Controls:
   each does what the player chose there (three punches, three kicks, one hit, nothing); LB + LT together = the
   fighter's Super Combo (supers.h; Akuma's Raging Demon in raging.h), unless that is switched off. */
enum { SH_3P, SH_3K, SH_LP, SH_MP, SH_HP, SH_LK, SH_MK, SH_HK, SH_NONE, SH_COUNT };
static int g_shoulder[2][2] = { { SH_3P, SH_3K }, { SH_3P, SH_3K } };   /* [player][0 = LB, 1 = LT] */
static int g_super_hotkey = 1;
static volatile int g_rd_macro[2];
static uint32_t shoulder_hits(int player, int f)
{
    const uint32_t *b = g_padbtn[player];
    switch (f) {
    case SH_3P: return b[0] | b[1] | b[2];
    case SH_3K: return b[3] | b[4] | b[5];
    case SH_NONE: return 0;
    default: return b[f - SH_LP];
    }
}
static uint32_t pad_macros(int player, uint32_t now)
{
    uint32_t used = 0;
    for (int i = 0; i < 6; i++) used |= g_padbtn[player][i];
    uint32_t out = now;
    static int both_prev[2];
    int both = g_super_hotkey && (now & XB_LB) && (now & XB_LT) && !(used & (XB_LB | XB_LT));
    if (g_superbtn[player] && (now & g_superbtn[player])) {   /* its own button (F1 > Controls) */
        both = 1; out &= ~g_superbtn[player];
    }
    if (both && !both_prev[player]) g_rd_macro[player] = 1;
    both_prev[player] = both;
    if (both) return g_superbtn[player] && (now & g_superbtn[player]) ? out : out & ~(XB_LB | XB_LT);
    if ((now & XB_LB) && !(used & XB_LB)) out |= shoulder_hits(player, g_shoulder[player][0]);
    if ((now & XB_LT) && !(used & XB_LT)) out |= shoulder_hits(player, g_shoulder[player][1]);
    return out;
}
static void pad_apply(int player, uint32_t now)
{
    now = pad_macros(player, now);
    /* while the loader types a command for him, what he holds on the pad must not get in it (a held direction broke
       the motion, and the Super Combo often did not come out) */
    static int was_macro[2];
    if (g_macro_on[player]) { was_macro[player] = 1; return; }
    if (was_macro[player]) { was_macro[player] = 0; g_pad_prev[player] &= XB_START | XB_BACK; }   /* what he still holds is sent again */
    uint32_t prev = g_pad_prev[player], diff = now ^ prev;
    if (!diff) return;
    static int nlog;
    if (nlog++ < 60) lg("pad %d: pulsanti 0x%05x", player + 1, now);
    uint32_t tbl = player ? V->keys_p2 : V->keys_p1;
    for (int slot = 0; slot < 10; slot++) {
        uint32_t m = slot_mask(player, slot);
        if (!m || !(diff & m)) continue;
        int down = (now & m) != 0;
        uint8_t code = G8(tbl + slot);
        if (code < 128) g_pad_shadow[code] = (uint8_t)down;
        send_scan(code_to_scan(code), down);
    }
    /* I menu (titolo, opzioni) non leggono i tasti del giocatore ma le frecce/tastierino (0x142054):
     * le direzioni del pad inviano anche le frecce, se nessun giocatore le usa nella sua configurazione. */
    {
        static const struct { uint32_t m; int sc; } arrows[] = {
            { XB_UP, 0x148 }, { XB_DOWN, 0x150 }, { XB_LEFT, 0x14b }, { XB_RIGHT, 0x14d } };
        for (int i = 0; i < 4; i++) {
            if (!(diff & arrows[i].m)) continue;
            int used = 0;
            for (int k = 0; k < 20; k++) if (code_to_scan(G8((k < 10 ? V->keys_p1 + k : V->keys_p2 + k - 10))) == arrows[i].sc) used = 1;
            if (!used) send_scan(arrows[i].sc, (now & arrows[i].m) != 0);
        }
    }
    if ((diff & XB_START) && !(now & XB_BACK)) send_scan(0x1c, (now & XB_START) != 0);   /* Start = Enter */
    /* Back + another button (Akuma shortcut) is a combination too: no Esc on release */
    g_akuma_hold[player] = (now & XB_BACK) != 0;
    g_super_hold[player] = (now & XB_START) != 0;
    if ((now & XB_BACK) && (now & ~prev & ~XB_BACK)) g_back_combo[player] = 1;
    /* Back = Esc, inviato al rilascio: cosi' Back+Start (menu F1) non manda Esc al gioco */
    if ((diff & XB_BACK) && !(now & XB_BACK)) {
        if (!g_back_combo[player]) { send_scan(0x01, 1); g_esc_up_at = GetTickCount() + 120; }
        g_back_combo[player] = 0;
    }
    g_pad_prev[player] = now;
}

/* smista il pad tra gioco e menu F1. Back+Start insieme apre/chiude il menu. */
static uint32_t g_pad_menu_prev[2];
static void pad_route(int player, uint32_t now)
{
    uint32_t pm = g_pad_menu_prev[player], edge = now & ~pm;
    g_pad_menu_prev[player] = now;
    if ((now & (XB_BACK | XB_START)) == (XB_BACK | XB_START) && (edge & (XB_BACK | XB_START))) {
        menu_set_open(!g_menu_open);
        g_back_combo[player] = 1;
        g_pad_prev[player] = now;   /* nessun tasto al gioco per questa combinazione */
        return;
    }
    if (g_menu_open) {
        g_pad_prev[player] = now;
        if (g_cal_on) { cal_button(edge); return; }
        if (g_menu_capture >= 0) { if (edge) menu_capture_button(player, edge); return; }
        if (edge & XB_UP) menu_move(-1);
        if (edge & XB_DOWN) menu_move(+1);
        if (edge & XB_LEFT) menu_change(-1);
        if (edge & XB_RIGHT) menu_change(+1);
        if (edge & XB_LB) menu_tab(-1);
        if (edge & XB_RB) menu_tab(+1);
        if (edge & XB_A) menu_activate();
        if (edge & (XB_B | XB_BACK)) { if (!menu_extra_back()) menu_set_open(0); }
        return;
    }
    pad_apply(player, diag_help_at(player, now, ms_now()));
}

/* ---------- DirectInput pads ---------- */
#define DI_MAX 4
static LPDIRECTINPUT8A g_di;
static LPDIRECTINPUTDEVICE8A g_did[DI_MAX];
static int g_ndi, g_di_sony[DI_MAX];
static volatile LONG g_di_rescan;                   /* WM_DEVICECHANGE: a device was plugged or unplugged */
static DWORD g_xi_ids[16]; static int g_nxi_ids;      /* VID/PID of XInput devices (read through XInput) */

static void di_xinput_ids(void)
{
    g_nxi_ids = 0;
    UINT n = 0;
    if (GetRawInputDeviceList(NULL, &n, sizeof(RAWINPUTDEVICELIST)) != 0 || !n) return;
    RAWINPUTDEVICELIST *l = malloc(n * sizeof *l);
    if (!l) return;
    n = GetRawInputDeviceList(l, &n, sizeof(RAWINPUTDEVICELIST));
    for (UINT i = 0; i < n && i < 256 && g_nxi_ids < 16; i++) {
        if (l[i].dwType != RIM_TYPEHID) continue;
        char name[512]; UINT sz = sizeof name;
        if (GetRawInputDeviceInfoA(l[i].hDevice, RIDI_DEVICENAME, name, &sz) == (UINT)-1) continue;
        if (!strstr(name, "IG_") && !strstr(name, "ig_")) continue;
        const char *v = strstr(name, "VID_"), *p = strstr(name, "PID_");
        if (!v) v = strstr(name, "vid_");
        if (!p) p = strstr(name, "pid_");
        if (v && p) g_xi_ids[g_nxi_ids++] = (DWORD)strtoul(p + 4, NULL, 16) << 16 | (DWORD)strtoul(v + 4, NULL, 16);
    }
    free(l);
}

static BOOL CALLBACK di_enum_cb(LPCDIDEVICEINSTANCEA inst, LPVOID ctx)
{
    (void)ctx;
    if (g_ndi >= DI_MAX) return DIENUM_STOP;
    DWORD id = inst->guidProduct.Data1;                 /* PID << 16 | VID */
    for (int i = 0; i < g_nxi_ids; i++) if (g_xi_ids[i] == id) return DIENUM_CONTINUE;   /* read by XInput */
    LPDIRECTINPUTDEVICE8A d = NULL;
    if (FAILED(IDirectInput8_CreateDevice(g_di, &inst->guidInstance, &d, NULL)) || !d) return DIENUM_CONTINUE;
    if (FAILED(IDirectInputDevice8_SetDataFormat(d, &c_dfDIJoystick2))) { IDirectInputDevice8_Release(d); return DIENUM_CONTINUE; }
    IDirectInputDevice8_SetCooperativeLevel(d, g_hwnd, DISCL_BACKGROUND | DISCL_NONEXCLUSIVE);
    DIPROPRANGE pr; memset(&pr, 0, sizeof pr);
    pr.diph.dwSize = sizeof pr; pr.diph.dwHeaderSize = sizeof pr.diph; pr.diph.dwHow = DIPH_BYOFFSET;
    pr.lMin = -32768; pr.lMax = 32767;
    pr.diph.dwObj = DIJOFS_X; IDirectInputDevice8_SetProperty(d, DIPROP_RANGE, &pr.diph);
    pr.diph.dwObj = DIJOFS_Y; IDirectInputDevice8_SetProperty(d, DIPROP_RANGE, &pr.diph);
    IDirectInputDevice8_Acquire(d);
    g_di_sony[g_ndi] = (id & 0xffff) == 0x054c;
    g_did[g_ndi++] = d;
    lg("gamepad DirectInput: %s (VID %04lx PID %04lx)%s", inst->tszProductName, id & 0xffff, id >> 16, g_di_sony[g_ndi - 1] ? ", PlayStation layout" : "");
    return DIENUM_CONTINUE;
}

static void di_scan(void)
{
    for (int i = 0; i < g_ndi; i++) { IDirectInputDevice8_Unacquire(g_did[i]); IDirectInputDevice8_Release(g_did[i]); }
    g_ndi = 0;
    if (!g_di || !g_hwnd) return;
    di_xinput_ids();
    IDirectInput8_EnumDevices(g_di, DI8DEVCLASS_GAMECTRL, di_enum_cb, NULL, DIEDFL_ATTACHEDONLY);
}

/* DirectInput state -> the same bits as an Xbox pad. PlayStation (and most generic pads in DirectInput):
   0 Square = X, 1 Cross = A, 2 Circle = B, 3 Triangle = Y, 4 L1 = LB, 5 R1 = RB, 6 L2 = LT, 7 R2 = RT,
   8 Share/Create = Back, 9 Options = Start; d-pad on the POV hat, left stick = d-pad. */
static int di_read(int i, uint32_t *out, int p)
{
    LPDIRECTINPUTDEVICE8A d = g_did[i];
    DIJOYSTATE2 js;
    if (FAILED(IDirectInputDevice8_Poll(d))) { IDirectInputDevice8_Acquire(d); IDirectInputDevice8_Poll(d); }
    HRESULT hr = IDirectInputDevice8_GetDeviceState(d, sizeof js, &js);
    if (hr == DIERR_INPUTLOST || hr == DIERR_NOTACQUIRED) { IDirectInputDevice8_Acquire(d); hr = IDirectInputDevice8_GetDeviceState(d, sizeof js, &js); }
    if (FAILED(hr)) return 0;
    static const uint32_t map[10] = { XB_X, XB_A, XB_B, XB_Y, XB_LB, XB_RB, XB_LT, XB_RT, XB_BACK, XB_START };
    uint32_t b = 0;
    for (int k = 0; k < 10; k++) if (js.rgbButtons[k] & 0x80) b |= map[k];
    DWORD pov = js.rgdwPOV[0];
    if (LOWORD(pov) != 0xffff) {
        if (pov >= 31500 || pov <= 4500) b |= XB_UP;
        if (pov >= 4500 && pov <= 13500) b |= XB_RIGHT;
        if (pov >= 13500 && pov <= 22500) b |= XB_DOWN;
        if (pov >= 22500 && pov <= 31500) b |= XB_LEFT;
    }
    g_raw[p].x = js.lX; g_raw[p].y = -js.lY - 1; g_raw[p].dpad = b & XB_DIRS;      /* (DirectInput: Y grows downwards) */
    if (!(b & XB_DIRS)) b |= stick_dirs(p, g_raw[p].x, g_raw[p].y);
    *out = b;
    return 1;
}

static void pad_init(void)
{
    if (FAILED(DirectInput8Create(GetModuleHandleA(NULL), DIRECTINPUT_VERSION, &IID_IDirectInput8A, (void **)&g_di, NULL))) g_di = NULL;
    else di_scan();
    const char *dlls[] = { "xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll" };
    for (int i = 0; i < 3 && !pXInputGetState; i++) {
        HMODULE m = LoadLibraryA(dlls[i]);
        if (m) { pXInputGetState = (XInputGetState_t)GetProcAddress(m, "XInputGetState"); if (pXInputGetState) { lg("gamepad: %s", dlls[i]); pXInputSetState = (void *)GetProcAddress(m, "XInputSetState"); } }
    }
    if (!pXInputGetState) lg("gamepad: XInput non disponibile");
}

/* chiamata dal thread della finestra a ogni giro (~5 ms) */
static void pad_poll(void)
{
    if (g_esc_up_at && (LONG)(GetTickCount() - g_esc_up_at) >= 0) { send_scan(0x01, 0); g_esc_up_at = 0; }
    /* test: SF2T_FAKEPAD=frame:pulsantiHex,... simula il controller 1 */
    static long fk_f[256]; static uint32_t fk_b[256]; static int fk_n = -1, fk_i; static uint32_t fk_cur;
    if (fk_n < 0) {
        fk_n = 0;
        const char *e = getenv("SF2T_FAKEPAD");
        while (e && *e && fk_n < 256) {
            char *q; fk_f[fk_n] = strtol(e, &q, 10);
            if (*q != ':') break;
            fk_b[fk_n++] = (uint32_t)strtoul(q + 1, &q, 16);
            e = (*q == ',') ? q + 1 : q;
        }
    }
    {   /* test: SF2T_FAKEPAD2, the same for player 2 */
        static const char *e2; static int on = -1; static uint32_t cur2;
        if (on < 0) { e2 = getenv("SF2T_FAKEPAD2"); on = e2 != NULL; }
        if (on) {
            long f; unsigned b;
            while (e2 && sscanf(e2, "%ld:%x", &f, &b) == 2 && g_frames >= f) { cur2 = b; e2 = strchr(e2, ','); if (e2) e2++; }
            pad_route(1, cur2);
        }
    }
    if (fk_n > 0) {
        while (fk_i < fk_n && g_frames >= fk_f[fk_i]) { fk_cur = fk_b[fk_i++]; lg("FAKEPAD frame %ld: 0x%x", (long)g_frames, fk_cur); }
        static long aj = -2; if (aj == -2) { const char *e = getenv("SF2T_AUTOJAB"); aj = e ? atol(e) : -1; }
        if (aj >= 0 && g_frames >= aj && fk_i >= fk_n && getenv("SF2T_AUTORND")) {   /* test: random directions and buttons */
            static uint32_t rb, seed = 12345; static long nx; static const uint32_t dirs[8] = { 0, 4, 8, 8, 4, 2, 9, 5 }, bt[6] = { 0x4000, 0x8000, 0x200, 0x1000, 0x2000, 0x20000 };
            if (g_frames >= nx) { seed = seed * 1103515245u + 12345; uint32_t r = seed >> 16; nx = g_frames + 6 + (r & 15); rb = dirs[(r >> 4) & 7] | ((r & 0x300) ? 0 : bt[(r >> 10) % 6]); }
            if (atoi(getenv("SF2T_AUTORND")) == 2) {   /* fireballs, towards the opponent */
                int c = (int)(g_frames % 110), right = g_pbase[0] && (int16_t)G16(g_pbase[0] + 0x70) < (int16_t)G16(g_pbase[1] + 0x70); uint32_t f = right ? 8 : 4;
                rb = c < 5 ? 2 : c < 10 ? 2 | f : c < 14 ? f : c < 20 ? f | 0x4000 : 0;
            }
            if (atoi(getenv("SF2T_AUTORND")) == 3) {   /* the same without the diagonal, as many d-pads do */
                int c = (int)(g_frames % 110), right = g_pbase[0] && (int16_t)G16(g_pbase[0] + 0x70) < (int16_t)G16(g_pbase[1] + 0x70); uint32_t f = right ? 8 : 4;
                rb = c < 5 ? 2 : c < 9 ? f : c < 14 ? f | 0x4000 : 0;
            }
            if (atoi(getenv("SF2T_AUTORND")) == 4) {   /* air fireballs: jump, and the motion on the way down */
                static long t; static int was; int st = G8(g_pbase[0] + 0x10f), c, right = (int16_t)G16(g_pbase[0] + 0x70) < (int16_t)G16(g_pbase[1] + 0x70); uint32_t f = right ? 8 : 4;
                if (st == 4 && was != 4) t = g_frames;
                was = st; c = (int)(g_frames - t) - (int)(g_frames / 200 % 4) * 3;
                rb = st != 4 ? (g_frames % 10 < 5 ? 1 : 0) : c < 0 ? 0 : c < 3 ? 2 : c < 6 ? 2 | f : c < 9 ? f : c < 15 ? f | 0x4000 : 0;
            }
            pad_route(0, rb); return;
        }
        if (aj >= 0 && g_frames >= aj && fk_i >= fk_n) { pad_route(0, (g_frames % 12) < 5 ? 0x4000 : 0); return; }   /* test: jab forever */
        pad_route(0, fk_cur);
        return;
    }
    if (getenv("SF2T_FAKESTICK")) {   /* test: a worn stick for the calibration: off centre, 80% of the reach, quick quarter circles that cut the corner */
        double t = fmod(ms_now() / 1000, 1000), a = 0, r = 0; static double t0; static int st; g_cal_fake = 1;
        if (!g_cal_on) { static int c; if (g_frames > 300 && !c) { c = 1; menu_set_open(1); cal_start(0); } }
        int s2 = g_cal_on ? cal_step() : 0; if (s2 != st) { st = s2; t0 = t; }
        if (st == 2) { a = -(t - t0) * 7; r = 0.8; }
        if (st >= 3) { double q = fmod(t - t0, 0.7) / 0.11; if (q < 1.6) { q = q < 0.3 ? 0 : q > 1.3 ? 1 : q - 0.3; a = -1.5708 + 1.5708 * q; r = 0.8 - 0.35 * sin(q * 3.14159); } }
        g_raw[0].x = (int)(2100 + r * 32767 * cos(a)); g_raw[0].y = (int)(-1500 + r * 32767 * sin(a)); g_raw[0].dpad = 0;
        cal_tick(0); pad_route(0, g_cal_on ? 0 : stick_dirs(0, g_raw[0].x, g_raw[0].y)); return;
    }
    /* the connected pads in order: XInput 1-4, then DirectInput; the first two are players 1 and 2 */
    uint32_t state[2] = { 0, 0 }; int np = 0;
    g_pad_x[0] = g_pad_x[1] = -1;
    for (int x = 0; x < 4 && np < 2 && pXInputGetState; x++) {
        XSTATE st; memset(&st, 0, sizeof st);
        if (pXInputGetState(x, &st) == 0) { state[np] = pad_read(&st, np); g_pad_x[np++] = x; }
    }
    if (g_di) {
        if (g_di_rescan) { g_di_rescan = 0; int had = g_ndi; di_scan(); if (g_ndi != had) lg("gamepad DirectInput: %d", g_ndi); }
        for (int i = 0; i < g_ndi && np < 2; i++) { uint32_t b; if (di_read(i, &b, np)) state[np++] = b; }
    }
    for (int p = 0; p < 2; p++) {
        int ok = p < np;
        if (ok != g_pad_present[p]) {
            g_pad_present[p] = ok;
            lg("gamepad %d %s", p + 1, ok ? "collegato -> giocatore" : "scollegato");
            if (!ok) pad_apply(p, 0);   /* rilascia tutto */
        }
        if (ok) { pad_route(p, state[p]); cal_tick(p); }
    }
}

/* 0x1420f8 menu_key(): i menu accettano un tasto solo se e' l'UNICO premuto (scansione di 0x2dfbc0).
 * Col pad la direzione preme sia il tasto del giocatore sia la freccia: qui si ignorano i tasti "ombra"
 * del pad quando c'e' anche un altro tasto premuto. Con la sola tastiera il comportamento e' identico. */
static void __cdecl h_menu_key(REGS *r)
{
    deliver_pending_safe();   /* il menu OPTIONS cicla senza punti sicuri: gli IRQ (tasti, timer) arrivano qui */
    volatile uint8_t *ks = (volatile uint8_t *)G(V->key_state);
    int n = 0, last = 0, n2 = 0, last2 = 0;
    for (int c = 0; c < 0x7e; c++) {
        if (!ks[c]) continue;
        n++; last = c;
        if (!g_pad_shadow[c]) { n2++; last2 = c; }
    }
    int res = (n == 1) ? last : (n2 == 1 ? last2 : 0);
    r->eax = (r->eax & 0xffff0000u) | (uint16_t)res;
}
