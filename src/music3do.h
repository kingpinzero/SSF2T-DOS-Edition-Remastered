/*
 * 3DO soundtrack (menu F1 > Audio): the stage music of the 3DO Super Street Fighter II Turbo, imported from the
 * user's own 3DO disc image and played instead of the CD tracks of the stages.
 *
 * The 3DO disc uses the Opera file system; the music is in BGM\00.BGM ... 3E.BGM, AIFF-C files with SDX2
 * compression ("squareroot-delta-exact": one byte per sample, the square of the byte, delta-coded when the
 * byte is odd), 44.1 kHz stereo. For every stage there is a pair: the theme and its fast version for when a
 * fighter is close to KO. Which pair belongs to which fighter was identified by ear (table below).
 * The import writes music\3do\<stage>.wav and <stage>_fast.wav; cdaudio.h plays them, looped, when the game
 * asks for the CD track of a stage (tracks 4-19) from the start (theme) or from its fast part.
 * Included by loader.c after setup.h (disc images, WAV writer).
 */
/* the game's stage order (DOS stage index 0-15) -> file name and 3DO BGM number of the theme (fast = + 1) */
static const struct { const char *name; int bgm; } g_3do_stage[16] = {
    { "ryu", 0x02 }, { "honda", 0x04 }, { "blanka", 0x08 }, { "guile", 0x0c }, { "ken", 0x00 }, { "chunli", 0x06 },
    { "zangief", 0x0a }, { "dhalsim", 0x0e }, { "bison", 0x16 }, { "sagat", 0x14 }, { "balrog", 0x10 }, { "vega", 0x12 },
    { "cammy", 0x1a }, { "thawk", 0x1c }, { "feilong", 0x18 }, { "deejay", 0x1e },
};
/* other screens: DOS CD track -> 3DO BGM (identified by ear); loop = played again and again like the stages */
static const struct { int track, bgm, loop; const char *name; } g_3do_extra[5] = {
    { 2, 0x35, 0, "intro" }, { 3, 0x36, 1, "select" }, { 41, 0x37, 0, "vs" }, { 38, 0x39, 0, "continue" },
    { 39, 0x38, 0, "winlose" },   /* after every match: the winner's quote */
};
/* the stage index follows Capcom's order: 8 = the dictator, 10 = the boxer, 11 = the claw (the game's own level
   folders, levels\vega / bison / balrog, use the Japanese names of the same three). File names here use the
   US names: bison = dictator, balrog = boxer, vega = claw. */

static volatile LONG g_3do_busy;          /* import running */
#define g_3do_msg g_menu_msg                 /* progress shown in the menu's help line */

static uint32_t op_be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

/* finds BGM\<name> on the Opera file system; returns its first block and size */
static int opera_find_bgm(const DTRACK *t, const char *name, uint32_t *blk, uint32_t *size)
{
    uint8_t b[2048];
    if (!disc_read_data(t, 0, 1, b)) return 0;
    if (b[0] != 1 || memcmp(b + 1, "ZZZZZ", 5)) return 0;               /* not a 3DO disc */
    uint32_t dir = op_be32(b + 100);                                    /* first avatar of the root directory */
    const char *want[2] = { "BGM", name };
    for (int level = 0; level < 2; level++) {
        uint32_t cur = dir; int found = 0;
        for (int guard = 0; guard < 64 && !found; guard++) {
            if (!disc_read_data(t, cur, 1, b)) return 0;
            int32_t next = (int32_t)op_be32(b); uint32_t o = op_be32(b + 16), flags = 0;
            while (o + 68 <= 2048) {
                flags = op_be32(b + o);
                uint32_t bsize = op_be32(b + o + 12), bytes = op_be32(b + o + 16), last = op_be32(b + o + 64);
                char nm[33]; memcpy(nm, b + o + 32, 32); nm[32] = 0;
                uint32_t av = op_be32(b + o + 68);
                if (!_stricmp(nm, want[level])) {
                    if (level == 0) dir = av; else { *blk = av * (bsize / 2048 ? bsize / 2048 : 1); *size = bytes; }
                    found = 1; break;
                }
                o += 68 + 4 * (last + 1);
                if (flags & 0xc0000000u) break;
            }
            if (found || next < 0 || (flags & 0x80000000u)) break;
            cur = dir + (uint32_t)next;
        }
        if (!found) return 0;
    }
    return 1;
}

/* AIFF-C (SDX2 or uncompressed) -> 16-bit stereo; returns frames */
static int16_t *aifc_decode(const uint8_t *d, uint32_t n, uint64_t *frames)
{
    if (n < 12 || memcmp(d, "FORM", 4) || (memcmp(d + 8, "AIFC", 4) && memcmp(d + 8, "AIFF", 4))) return NULL;
    int ch = 0, sdx2 = 0, bits = 16; uint32_t nf = 0; const uint8_t *ss = NULL; uint32_t sslen = 0;
    for (uint32_t o = 12; o + 8 <= n; ) {
        uint32_t len = op_be32(d + o + 4);
        if (!memcmp(d + o, "COMM", 4) && o + 8 + 18 <= n) {
            ch = d[o + 8] << 8 | d[o + 9]; nf = op_be32(d + o + 10); bits = d[o + 14] << 8 | d[o + 15];
            sdx2 = len >= 22 && !memcmp(d + o + 26, "SDX2", 4);
        } else if (!memcmp(d + o, "SSND", 4)) { ss = d + o + 16; sslen = len >= 8 ? len - 8 : 0; }
        o += 8 + len + (len & 1);
    }
    if (!ss || ch < 1 || ch > 2) return NULL;
    if (ss + sslen > d + n) sslen = (uint32_t)(d + n - ss);
    uint32_t per = sdx2 ? 1 : (uint32_t)(bits / 8);
    if ((uint64_t)nf * ch * per > sslen) nf = sslen / (ch * per);
    int16_t *out = malloc((size_t)nf * 4 + 4);
    if (!out) return NULL;
    int prev[2] = { 0, 0 };
    for (uint32_t i = 0; i < nf; i++) for (int c = 0; c < 2; c++) {
        int k = c < ch ? c : 0, v;
        if (sdx2) {
            int8_t x = (int8_t)ss[(size_t)i * ch + k];
            int sq = x * (x < 0 ? -x : x) * 2;
            v = (x & 1) ? prev[k] + sq : sq;
            if (v > 32767) v = 32767;
            if (v < -32768) v = -32768;
            if (c < ch) prev[k] = v;
        } else v = (int16_t)(ss[((size_t)i * ch + k) * 2] << 8 | ss[((size_t)i * ch + k) * 2 + 1]);
        out[i * 2 + c] = (int16_t)v;
    }
    *frames = nf;
    return out;
}

static char g_3do_image[MAX_PATH];
static DWORD WINAPI import3do_thread(LPVOID p)
{
    (void)p;
    DISC d; int ok = 0, done = 0;
    if (!disc_open(g_3do_image, &d) || d.n < 1 || d.t[0].audio) { snprintf(g_3do_msg, sizeof g_3do_msg, "%s", T(S_3DO_NOTDISC)); goto end; }
    char dir[MAX_PATH]; snprintf(dir, sizeof dir, "%s\\music", g_base_dir); CreateDirectoryA(dir, NULL);
    snprintf(dir, sizeof dir, "%s\\music\\3do", g_base_dir); CreateDirectoryA(dir, NULL);
    for (int s = 0; s < 16; s++) for (int fast = 0; fast < 2; fast++) {
        char nm[16]; snprintf(nm, sizeof nm, "%02X.BGM", g_3do_stage[s].bgm + fast);
        uint32_t blk, size;
        if (!opera_find_bgm(&d.t[0], nm, &blk, &size) || size > 64u << 20) { if (!s && !fast) { snprintf(g_3do_msg, sizeof g_3do_msg, "%s", T(S_3DO_NOTDISC)); goto end; } continue; }
        uint8_t *buf = malloc(((size + 2047) & ~2047u) + 16);
        if (!buf) continue;
        if (disc_read_data(&d.t[0], blk, (size + 2047) / 2048, buf)) {
            uint64_t frames = 0; int16_t *pcm = aifc_decode(buf, size, &frames);
            if (pcm) {
                char out[MAX_PATH]; snprintf(out, sizeof out, "%s\\%s%s.wav", dir, g_3do_stage[s].name, fast ? "_fast" : "");
                if (wav_write(out, pcm, frames)) done++;
                free(pcm);
            }
        }
        free(buf);
        snprintf(g_3do_msg, sizeof g_3do_msg, T(S_3DO_PROGRESS), done, 37);
        g_menu_hd_dirty = 1; g_ovl_dirty = 1;
    }
    for (int x = 0; x < 5; x++) {
        char nm[16]; snprintf(nm, sizeof nm, "%02X.BGM", g_3do_extra[x].bgm);
        uint32_t blk, size;
        if (!opera_find_bgm(&d.t[0], nm, &blk, &size) || size > 64u << 20) continue;
        uint8_t *buf = malloc(((size + 2047) & ~2047u) + 16);
        if (!buf) continue;
        if (disc_read_data(&d.t[0], blk, (size + 2047) / 2048, buf)) {
            uint64_t frames = 0; int16_t *pcm = aifc_decode(buf, size, &frames);
            if (pcm) {
                char out[MAX_PATH]; snprintf(out, sizeof out, "%s\\%s.wav", dir, g_3do_extra[x].name);
                if (wav_write(out, pcm, frames)) done++;
                free(pcm);
            }
        }
        free(buf);
        snprintf(g_3do_msg, sizeof g_3do_msg, T(S_3DO_PROGRESS), done, 37);
        g_menu_hd_dirty = 1; g_ovl_dirty = 1;
    }
    ok = done >= 32;
    snprintf(g_3do_msg, sizeof g_3do_msg, "%s", ok ? T(S_3DO_DONE) : T(S_3DO_NOTDISC));
    lg("3DO import: %d of 37 files from %s", done, g_3do_image);
end:
    if (!ok && !done) lg("3DO import: %s is not a 3DO SSF2T disc", g_3do_image);
    InterlockedExchange(&g_3do_busy, 0);
    if (g_hwnd && IsWindow(g_hwnd)) PostMessageA(g_hwnd, WM_APP + 3, 0, 0);   /* the window thread rebuilds the menu (3DO now available) */
    return 0;
}

/* menu action: pick the 3DO disc image and import in the background */
static void import3do_start(void)
{
    if (g_3do_busy) return;
    char d3[MAX_PATH]; snprintf(d3, MAX_PATH, "%s\\disc\\3DO", g_base_dir);
    if (!find_image_in(d3, g_3do_image)) {                /* not in disc\3DO: ask */
        if (g_fullscreen) set_fullscreen(0);              /* the file dialog needs a normal window */
        if (!pick_image(g_3do_image)) return;
    }
    InterlockedExchange(&g_3do_busy, 1);
    snprintf(g_3do_msg, sizeof g_3do_msg, T(S_3DO_PROGRESS), 0, 37);
    CreateThread(NULL, 0, import3do_thread, NULL, 0, NULL);
}

static int music3do_present(void)
{
    static const char *const ext[] = { "wav", "ogg", "mp3", "flac" };
    for (int i = 0; i < 4; i++) {
        char p[MAX_PATH]; snprintf(p, sizeof p, "%s\\music\\3do\\ryu.%s", g_base_dir, ext[i]);
        if (GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES) return 1;
    }
    return 0;
}
