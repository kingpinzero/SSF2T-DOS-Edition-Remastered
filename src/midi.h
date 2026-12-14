/*
 * MIDI music (versions 1.5 and later, menu F1 > Audio > Music): the game's own MIDI soundtrack (midi\*.hmp,
 * added by the 1.5 patch) played by the loader instead of the HMI SOS drivers.
 *
 *   General MIDI: the xxx_g.hmp files, sent to the MIDI output device chosen in F1 > Audio > MIDI Device
 *                 (Windows default, or a named system device such as a USB MIDI interface / sound module).
 *   FM (OPL2):    the xxx_f.hmp files, played on an emulated YM3812 (emu8950, MIT) with the game's own
 *                 instrument banks (drv\melodic.bnk, drv\drum.bnk, AdLib format), mixed into the audio output.
 *
 * The game is started with its MIDI argument and its MIDI type word set to the chosen kind (0 = FM files,
 * 1 = GM files), so it asks for the right files itself; the loader replaces its 4 MIDI functions
 * (play, stop, shutdown, fade). HMP: HMI's MIDI variant (delta times with the stop bit on the last byte,
 * 80 ticks per second here, loop between controllers 110 and 111).
 * Included by loader.c before cdaudio.h (cdda_fill mixes the FM output).
 */
#include <math.h>
#include "../third_party/emu8950/emu8950.h"


typedef struct { uint32_t tick, ord; uint8_t st, d1, d2; } MEV;
static struct {
    MEV *ev; int n, pos;
    double t, tps;                     /* song time in ticks, ticks per second */
    uint32_t loop0, loop1; int has_loop;
    int playing, vol;                  /* vol 0..127 (song volume from the game) */
    int fade;                          /* > 0: remaining fade samples/ms */
    double fade_len;
    char name[64]; int is_ko;
} g_song;
static CRITICAL_SECTION g_midics;
static HMIDIOUT g_mo;
static int g_cc7[16];                  /* channel volume as written by the song */

/* ---------- output: FM (OPL2) ---------- */
static OPL *g_opl;
static uint8_t g_bnk_mel[128][30], g_bnk_drm[128][30], g_drm_note[128], g_drm_ok[128];
typedef struct { int on, ch, note, sus; uint32_t age; const uint8_t *ins; int pnote; } FMVOICE;
static FMVOICE g_fv[9];
static uint32_t g_fv_age;
static struct { int prog, bend, sus; } g_mch[16];
static const uint8_t g_opoff[9] = { 0, 1, 2, 8, 9, 10, 16, 17, 18 };

static int bnk_load(const char *path, uint8_t ins[128][30], uint8_t *names_flag, uint8_t *ok)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    static uint8_t b[8192];
    size_t n = fread(b, 1, sizeof b, f); fclose(f);
    if (n < 28 || memcmp(b + 2, "ADLIB-", 6)) return 0;
    uint32_t num = b[10] | b[11] << 8, offn = b[12] | b[13] << 8 | b[14] << 16, offd = b[16] | b[17] << 8 | b[18] << 16;
    for (uint32_t i = 0; i < num && i < 128; i++) {
        const uint8_t *e = b + offn + i * 12;
        if (offn + i * 12 + 12 > n) break;
        uint32_t idx = e[0] | e[1] << 8;
        if (offd + idx * 30 + 30 > n) continue;
        memcpy(ins[i], b + offd + idx * 30, 30);
        if (names_flag) names_flag[i] = e[2];
        if (ok) ok[i] = _strnicmp((const char *)e + 3, "Blank", 5) != 0;
    }
    return 1;
}

static int att_steps(int v)            /* MIDI 0..127 -> OPL attenuation steps (0.75 dB), amplitude ~ v^2 */
{
    if (v >= 127) return 0;
    if (v <= 0) return 63;
    int s = (int)(-40.0 * log10(v / 127.0) / 0.75 + 0.5);
    return s > 63 ? 63 : s;
}

static void fm_freq(int v)
{
    FMVOICE *fv = &g_fv[v];
    double semis = fv->pnote - 69 + (g_mch[fv->ch].bend - 8192) / 4096.0;
    double f = 440.0 * pow(2.0, semis / 12.0);
    int block = 0; double fn = 0;
    for (block = 0; block < 8; block++) { fn = f * (double)(1 << (20 - block)) / 49716.0; if (fn < 1024) break; }
    if (block > 7) { block = 7; fn = 1023; }
    int fnum = (int)(fn + 0.5); if (fnum > 1023) fnum = 1023;
    OPL_writeReg(g_opl, 0xa0 + v, fnum & 0xff);
    OPL_writeReg(g_opl, 0xb0 + v, (fv->on ? 0x20 : 0) | block << 2 | fnum >> 8);
}

static void fm_level(int v, int vel)
{
    FMVOICE *fv = &g_fv[v];
    const uint8_t *m = fv->ins + 2, *c = fv->ins + 15;
    int extra = att_steps(vel) + att_steps(g_cc7[fv->ch]) + att_steps(g_song.vol);
    int lc = c[8] + extra; if (lc > 63) lc = 63;
    OPL_writeReg(g_opl, 0x40 + g_opoff[v] + 3, c[0] << 6 | lc);
    int lm = m[8] + (m[12] ? extra : 0); if (lm > 63) lm = 63;     /* additive: the modulator is heard too */
    OPL_writeReg(g_opl, 0x40 + g_opoff[v], m[0] << 6 | lm);
}

static void fm_keyoff(int v) { g_fv[v].on = 0; g_fv[v].sus = 0; fm_freq(v); }

static void fm_note_on(int ch, int note, int vel)
{
    const uint8_t *ins; int pnote = note;
    if (ch == 9) { if (!g_drm_ok[note]) return; ins = g_bnk_drm[note]; pnote = g_drm_note[note]; }
    else ins = g_bnk_mel[g_mch[ch].prog & 127];
    int v = -1; uint32_t best = 0xffffffffu;
    for (int i = 0; i < 9; i++) if (!g_fv[i].on && g_fv[i].age < best) { best = g_fv[i].age; v = i; }
    if (v < 0) { for (int i = 0; i < 9; i++) if (g_fv[i].age < best) { best = g_fv[i].age; v = i; } fm_keyoff(v); }
    FMVOICE *fv = &g_fv[v];
    fv->ch = ch; fv->note = note; fv->pnote = pnote; fv->ins = ins; fv->age = ++g_fv_age; fv->sus = 0;
    const uint8_t *m = ins + 2, *c = ins + 15;
    int mo = g_opoff[v], co = mo + 3;
    OPL_writeReg(g_opl, 0xb0 + v, 0);                                   /* restart the envelope */
    OPL_writeReg(g_opl, 0x20 + mo, m[9] << 7 | m[10] << 6 | m[5] << 5 | m[11] << 4 | (m[1] & 15));
    OPL_writeReg(g_opl, 0x20 + co, c[9] << 7 | c[10] << 6 | c[5] << 5 | c[11] << 4 | (c[1] & 15));
    OPL_writeReg(g_opl, 0x60 + mo, (m[3] & 15) << 4 | (m[6] & 15));
    OPL_writeReg(g_opl, 0x60 + co, (c[3] & 15) << 4 | (c[6] & 15));
    OPL_writeReg(g_opl, 0x80 + mo, (m[4] & 15) << 4 | (m[7] & 15));
    OPL_writeReg(g_opl, 0x80 + co, (c[4] & 15) << 4 | (c[7] & 15));
    OPL_writeReg(g_opl, 0xe0 + mo, ins[28] & 3);
    OPL_writeReg(g_opl, 0xe0 + co, ins[29] & 3);
    OPL_writeReg(g_opl, 0xc0 + v, (m[2] & 7) << 1 | (m[12] & 1));
    fm_level(v, vel);
    fv->on = 1;
    fm_freq(v);
}

static void fm_note_off(int ch, int note)
{
    for (int v = 0; v < 9; v++)
        if (g_fv[v].on && g_fv[v].ch == ch && g_fv[v].note == note) {
            if (g_mch[ch].sus) g_fv[v].sus = 1; else fm_keyoff(v);
        }
}

static void fm_all_off(void) { for (int v = 0; v < 9; v++) if (g_fv[v].on) fm_keyoff(v); }

static void fm_event(int st, int d1, int d2)
{
    int ch = st & 15;
    switch (st & 0xf0) {
    case 0x90: if (d2) { fm_note_on(ch, d1, d2); break; } /* fall through: velocity 0 = note off */
    case 0x80: fm_note_off(ch, d1); break;
    case 0xc0: g_mch[ch].prog = d1; break;
    case 0xe0: g_mch[ch].bend = d1 | d2 << 7;
        for (int v = 0; v < 9; v++) if (g_fv[v].on && g_fv[v].ch == ch) fm_freq(v);
        break;
    case 0xb0:
        if (d1 == 7) { g_cc7[ch] = d2; }
        else if (d1 == 64) { g_mch[ch].sus = d2 >= 64; if (!g_mch[ch].sus) for (int v = 0; v < 9; v++) if (g_fv[v].sus && g_fv[v].ch == ch) fm_keyoff(v); }
        else if (d1 == 123 || d1 == 120) { for (int v = 0; v < 9; v++) if (g_fv[v].on && g_fv[v].ch == ch) fm_keyoff(v); }
        break;
    }
}

static int fm_init(void)
{
    if (!bnk_load("drv\\melodic.bnk", g_bnk_mel, NULL, NULL) || !bnk_load("drv\\drum.bnk", g_bnk_drm, g_drm_note, g_drm_ok)) {
        lg("MIDI FM: drv\\melodic.bnk / drv\\drum.bnk not found"); return 0;
    }
    g_opl = OPL_new(3579545, 44100);
    if (!g_opl) return 0;
    OPL_setChipType(g_opl, 2);
    OPL_reset(g_opl);
    OPL_writeReg(g_opl, 0x01, 0x20);      /* waveform select on */
    OPL_writeReg(g_opl, 0x08, 0x00);
    OPL_writeReg(g_opl, 0xbd, 0x00);      /* melodic mode */
    for (int c = 0; c < 16; c++) { g_mch[c].bend = 8192; g_cc7[c] = 127; }
    return 1;
}

/* ---------- output: General MIDI (Windows synthesizer) ---------- */
static int gm_scaled_vol(int ch) { return g_cc7[ch] * g_song.vol / 127 * g_music_vol / 100; }
static void gm_send(int st, int d1, int d2)
{
    if (!g_mo) return;
    if ((st & 0xf0) == 0xb0 && d1 == 7) { g_cc7[st & 15] = d2; d2 = gm_scaled_vol(st & 15); if (d2 > 127) d2 = 127; }
    midiOutShortMsg(g_mo, (DWORD)(st | d1 << 8 | d2 << 16));
}
static void gm_volumes(void) { for (int c = 0; c < 16; c++) { int v = gm_scaled_vol(c); midiOutShortMsg(g_mo, (DWORD)(0xb0 | c | 7 << 8 | (v > 127 ? 127 : v) << 16)); } }
static void gm_all_off(void)
{
    if (!g_mo) return;
    for (int c = 0; c < 16; c++) { midiOutShortMsg(g_mo, (DWORD)(0xb0 | c | 64 << 8)); midiOutShortMsg(g_mo, (DWORD)(0xb0 | c | 123 << 8)); }
}

/* ---------- sequencer ---------- */
static void mus_event(int st, int d1, int d2) { if (g_music_active == MUS_FM) fm_event(st, d1, d2); else gm_send(st, d1, d2); }
static void mus_all_off(void) { if (g_music_active == MUS_FM) fm_all_off(); else gm_all_off(); }

/* plays the song up to tick 'to' (called with g_midics held) */
static void seq_run(double to)
{
    while (g_song.playing) {
        if (g_song.has_loop && to >= g_song.loop1) {
            while (g_song.pos < g_song.n && g_song.ev[g_song.pos].tick < g_song.loop1) {
                MEV *e = &g_song.ev[g_song.pos++]; mus_event(e->st, e->d1, e->d2);
            }
            mus_all_off();
            int p = 0; while (p < g_song.n && g_song.ev[p].tick < g_song.loop0) p++;
            g_song.pos = p;
            to -= g_song.loop1 - g_song.loop0;
            continue;
        }
        while (g_song.pos < g_song.n && g_song.ev[g_song.pos].tick <= to) {
            MEV *e = &g_song.ev[g_song.pos++]; mus_event(e->st, e->d1, e->d2);
        }
        if (g_song.pos >= g_song.n) { g_song.playing = 0; mus_all_off(); lg("MIDI: end of %s", g_song.name); }
        break;
    }
    g_song.t = to;
}

static void seq_fade(double ms)
{
    if (g_song.fade <= 0) return;
    g_song.fade -= (int)ms; if (g_song.fade < 0) g_song.fade = 0;
    int v = (int)(g_song.vol * g_song.fade / g_song.fade_len);
    if (g_song.fade == 0) { g_song.playing = 0; mus_all_off(); return; }
    int keep = g_song.vol; g_song.vol = v;
    if (g_music_active == MUS_GM) gm_volumes();
    g_song.vol = keep;
}

static int mev_cmp(const void *a, const void *b)
{
    const MEV *x = a, *y = b;
    if (x->tick != y->tick) return x->tick < y->tick ? -1 : 1;
    return x->ord < y->ord ? -1 : x->ord > y->ord;     /* same tick: track order, then file order */
}

/* HMP file -> one time-ordered event list */
static int hmp_load(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = malloc(n > 0 ? n : 1);
    if (!d || fread(d, 1, n, f) != (size_t)n || n < 0x400 || memcmp(d, "HMIMIDIP", 8)) { fclose(f); free(d); return 0; }
    fclose(f);
    #define RD32(o) ((uint32_t)d[o] | (uint32_t)d[(o) + 1] << 8 | (uint32_t)d[(o) + 2] << 16 | (uint32_t)d[(o) + 3] << 24)
    uint32_t ntr = RD32(0x30), tps = RD32(0x38);
    long p = !memcmp(d + 8, "013195", 6) ? 0x388 : 0x308;
    int cap = 4096, cnt = 0; MEV *ev = malloc(cap * sizeof(MEV));
    uint32_t loop0 = 0, loop1 = 0; int l0 = 0, l1 = 0; uint32_t seq = 0;
    for (uint32_t t = 0; t < ntr && t < 64 && p + 12 <= n; t++) {
        uint32_t len = RD32(p + 4);
        long i = p + 12, end = p + len; if (end > n) end = n;
        p += len;
        if (len < 12) break;
        uint32_t tick = 0; int run = 0;
        while (i < end) {
            uint32_t v = 0; int sh = 0;
            while (i < end) { uint8_t b = d[i++]; v |= (uint32_t)(b & 0x7f) << sh; sh += 7; if (b & 0x80) break; }
            tick += v;
            if (i >= end) break;
            int st = d[i];
            if (st & 0x80) { i++; run = st; } else st = run;
            if (st == 0xff) { if (i + 1 >= end) break; int ty = d[i], l = d[i + 1]; i += 2 + l; if (ty == 0x2f) break; continue; }
            if (st == 0xf0 || st == 0xf7) { uint32_t l = 0; int s2 = 0; while (i < end) { uint8_t b = d[i++]; l |= (uint32_t)(b & 0x7f) << s2; s2 += 7; if (!(b & 0x80)) break; } i += l; continue; }
            int hi = st & 0xf0, d1 = i < end ? d[i] : 0, d2 = 0;
            if (hi == 0xc0 || hi == 0xd0) i += 1; else { d2 = i + 1 < end ? d[i + 1] : 0; i += 2; }
            if (hi == 0xb0 && d1 >= 102 && d1 <= 119) {          /* HMI controllers: loop markers, not sent */
                if (d1 == 110 && !l0) { loop0 = tick; l0 = 1; }
                if (d1 == 111 && l0 && !l1 && tick > loop0) { loop1 = tick; l1 = 1; }
                continue;
            }
            if (cnt == cap) { cap *= 2; MEV *ne = realloc(ev, cap * sizeof(MEV)); if (!ne) break; ev = ne; }
            ev[cnt].tick = tick; ev[cnt].st = (uint8_t)st; ev[cnt].d1 = (uint8_t)d1; ev[cnt].d2 = (uint8_t)d2;
            ev[cnt].ord = seq++; cnt++;
        }
    }
    #undef RD32
    free(d);
    qsort(ev, cnt, sizeof(MEV), mev_cmp);
    free(g_song.ev);
    g_song.ev = ev; g_song.n = cnt; g_song.pos = 0; g_song.t = 0;
    g_song.tps = tps ? tps : 80;
    g_song.has_loop = l0 && l1; g_song.loop0 = loop0; g_song.loop1 = loop1;
    return cnt > 0;
}

/* GM: the sequencer runs on its own thread with a 1 ms clock */
static DWORD WINAPI gm_thread(LPVOID p)
{
    (void)p;
    timeBeginPeriod(1);
    LARGE_INTEGER f, a, b; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a);
    int was_menu = 0;
    for (;;) {
        Sleep(1);
        QueryPerformanceCounter(&b);
        double dt = (double)(b.QuadPart - a.QuadPart) / f.QuadPart; a = b;
        EnterCriticalSection(&g_midics);
        if (g_menu_open) { if (!was_menu) gm_all_off(); was_menu = 1; }
        else {
            if (was_menu) gm_volumes();
            was_menu = 0;
            if (g_song.playing) { seq_fade(dt * 1000); if (g_song.playing) seq_run(g_song.t + dt * g_song.tps); }
        }
        LeaveCriticalSection(&g_midics);
    }
    return 0;
}

/* FM: rendered inside the audio output (cdda_fill), 32-sample steps for the sequencer */
static void midi_mix(int16_t *out, int frames)
{
    if (g_music_active != MUS_FM || !g_opl || g_menu_open) return;
    EnterCriticalSection(&g_midics);
    int gain = g_music_vol * 4;                              /* /200: OPL2 output is quiet next to CD audio */
    static int dc_x, dc_y;                                   /* DC blocker (the chip output is not centred) */
    for (int i = 0; i < frames; i += 32) {
        int n = frames - i < 32 ? frames - i : 32;
        if (g_song.playing) { seq_fade(n * 1000.0 / 44100); if (g_song.playing) seq_run(g_song.t + n * g_song.tps / 44100.0); }
        for (int k = 0; k < n; k++) {
            int x = OPL_calc(g_opl) * gain / 200;
            dc_y = x - dc_x + dc_y * 255 / 256; dc_x = x;
            int s = dc_y;
            int l = out[(i + k) * 2] + s, r = out[(i + k) * 2 + 1] + s;
            out[(i + k) * 2] = (int16_t)(l > 32767 ? 32767 : l < -32768 ? -32768 : l);
            out[(i + k) * 2 + 1] = (int16_t)(r > 32767 ? 32767 : r < -32768 ? -32768 : r);
        }
    }
    LeaveCriticalSection(&g_midics);
}

/* ---------- the game's MIDI functions ---------- */
static void __cdecl h_midi_play(REGS *r)
{
    const char *path = (const char *)arg(r, 0);
    int vol = (int)(arg(r, 2) & 0xff) / 2;
    EnterCriticalSection(&g_midics);
    mus_all_off(); g_song.playing = 0; g_song.fade = 0;
    for (int c = 0; c < 16; c++) { g_cc7[c] = 127; g_mch[c].prog = 0; g_mch[c].bend = 8192; g_mch[c].sus = 0; }
    if (path && hmp_load(path)) {
        snprintf(g_song.name, sizeof g_song.name, "%s", path);
        g_song.is_ko = strstr(path, "_ko") || strstr(path, "_KO");
        g_song.vol = vol; g_song.playing = 1;
        if (g_music_active == MUS_GM && g_mo) { midiOutReset(g_mo); gm_volumes(); }
        lg("MIDI: %s (%d events, %s, volume %d)", path, g_song.n, g_song.has_loop ? "loop" : "once", vol);
    } else lg("MIDI: %s not found", path ? path : "(null)");
    LeaveCriticalSection(&g_midics);
}
static void __cdecl h_midi_stop(REGS *r)
{
    (void)r;
    EnterCriticalSection(&g_midics);
    if (g_song.playing) { g_song.playing = 0; mus_all_off(); }
    g_song.is_ko = 0;
    LeaveCriticalSection(&g_midics);
}
static void __cdecl h_midi_fade(REGS *r)
{
    (void)r;
    EnterCriticalSection(&g_midics);
    if (g_song.playing && g_song.fade <= 0) { g_song.fade = 1500; g_song.fade_len = 1500; }
    LeaveCriticalSection(&g_midics);
}

/* game thread, once per frame: the speed-up bug in MIDI mode too. At a new round the game clears its fast
   flag but keeps the fast song and both "started" flags, so the stage music never comes back; clearing them
   makes the game start the stage song again, and lets the fast one start again when needed. */
static void midi_frame(void)
{
    if ((g_music_active != MUS_GM && g_music_active != MUS_FM) || !V->midi_stage_on) return;
    if (g_song.is_ko && !G32(V->music_fast)) {
        g_song.is_ko = 0;
        G32(V->midi_stage_on) = 0; G32(V->midi_stage_on + 4) = 0;
        lg("MIDI: new round, stage music again");
    }
}

/* at start (before the game reads its command line): checks what the chosen music needs */
static void midi_setup(void)
{
    InitializeCriticalSection(&g_midics);
    g_music_active = MUS_CD;
    if (!g_ini_path[0]) ini_path_init();
    g_music_mode = ini_get("musica", 0);          /* the UI thread reads the ini later */
    GetPrivateProfileStringA("ssf2t", "midi_device", "", g_midi_dev_name, sizeof g_midi_dev_name, g_ini_path);
    if (g_music_mode == MUS_CD) return;
    if (g_music_mode == MUS_CUSTOM) {   /* music\custom: the pieces that are there replace the CD tracks (cdaudio.h) */
        g_music_active = MUS_CUSTOM; lg("music: custom soundtrack (music\\custom), CD music for the rest");
        return;
    }
    if (g_music_mode == MUS_3DO) {
        if (music3do_present()) { g_music_active = MUS_3DO; lg("music: 3DO soundtrack for the stages (music\\3do)"); }
        else lg("music: 3DO soundtrack not imported, CD music");
        return;
    }
    if (!V->fn_midi_play) { lg("MIDI: not in this version of the game (1.5 patch needed), CD music"); return; }
    const char *probe = g_music_mode == MUS_FM ? "midi\\ryu_f.hmp" : "midi\\ryu_g.hmp";
    if (GetFileAttributesA(probe) == INVALID_FILE_ATTRIBUTES) { lg("MIDI: %s missing, CD music", probe); return; }
    if (g_music_mode == MUS_FM) { if (!fm_init()) return; }
    else {
        /* resolve the saved device name to a current device id; fall back to the Windows default */
        UINT dev = MIDI_MAPPER;
        if (g_midi_dev_name[0]) {
            UINT num = midiOutGetNumDevs();
            for (UINT i = 0; i < num; i++) {
                MIDIOUTCAPSA caps;
                if (midiOutGetDevCapsA(i, &caps, sizeof caps) == MMSYSERR_NOERROR &&
                    !strcmp(g_midi_dev_name, caps.szPname)) { dev = i; break; }
            }
            if (dev == MIDI_MAPPER) lg("MIDI: device '%s' not found, Windows default", g_midi_dev_name);
        }
        MMRESULT e = midiOutOpen(&g_mo, dev, 0, 0, CALLBACK_NULL);
        if (e != MMSYSERR_NOERROR && dev != MIDI_MAPPER) {
            lg("MIDI: midiOutOpen('%s') failed (%u), Windows default", g_midi_dev_name, (unsigned)e);
            e = midiOutOpen(&g_mo, MIDI_MAPPER, 0, 0, CALLBACK_NULL);
        }
        if (e != MMSYSERR_NOERROR) { lg("MIDI: midiOutOpen failed (%u), CD music", (unsigned)e); g_mo = NULL; return; }
        CreateThread(NULL, 0, gm_thread, NULL, 0, NULL);
    }
    g_music_active = g_music_mode;
    hook(V->fn_midi_play, h_midi_play, "midi_play");
    hook(V->fn_midi_stop, h_midi_stop, "midi_stop");
    hook(V->fn_midi_shutdown, h_midi_stop, "midi_shutdown");
    hook(V->fn_midi_fade, h_midi_fade, "midi_fade");
    lg("music: %s", g_music_active == MUS_FM ? "MIDI FM (OPL2 emulated, drv\\*.bnk)" :
       g_midi_dev_name[0] ? "General MIDI (selected MIDI device)" : "General MIDI (Windows default device)");
}
