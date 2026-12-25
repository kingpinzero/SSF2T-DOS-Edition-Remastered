/*
 * HLE della libreria CD del gioco (0x1f32a6-0x1f39d2): invece di costruire richieste MSCDEX in memoria DOS,
 * ogni funzione viene sostituita con un'implementazione nativa basata sul .cue.
 * Incluso da loader.c (stesso modulo, usa hook/lg/G()).
 *
 * Mappa delle funzioni (nomi nostri):
 *   0x1f32a6 cd_init()            -> AX = numero unita' (0=A:) oppure 0xFFFE
 *   0x1f349c cd_close_lock()      -> chiude il cassetto e blocca lo sportello
 *   0x1f33af cd_unlock()          -> (uscita) stop + sblocca lo sportello
 *   0x1f3516 cd_status()          -> bit0 sportello aperto, bit9 (0x200) audio in riproduzione
 *   0x1f3626 cd_get_toc(buf)      -> buf[word]: n.tracce, lead-out m,s,f, poi m,s,f per traccia, poi di nuovo il lead-out
 *   0x1f37ab cd_play(m1,s1,f1,m2,s2,f2) -> PLAY AUDIO dall'indirizzo 1 al 2 (MSF assoluti, con i 150 settori di pregap)
 *   0x1f38ac cd_stop()            0x1f38ed cd_pause()          0x1f3927 cd_resume()
 *   0x1f3962 cd_volume(v)
 */
#define MAXTR 100
/* Disc layout written by the setup in audio\disc.txt: track 1 = data (length only), then one WAV per audio track.
 * LBAs are contiguous from 0 (the game only uses the TOC we give it, so any consistent layout works). */
static struct { int num, audio; uint32_t lba, len; HANDLE fh; uint32_t data_off; char *comp; } g_tr[MAXTR];
/* a track in OGG/MP3/FLAC (comp = its path) is decoded whole when it is played, one at a time */
static int g_cd_dec_t = -1; static int16_t *g_cd_dec_pcm; static uint32_t g_cd_dec_bytes;
static uint32_t custom_length(const char *path);
static volatile int g_cd_dec_wait;   /* the track being played is still decoding */
static volatile int g_credits;      /* the ending's staff roll (endseq\credits.dat opened): track 45 -> 46 */   /* setup.h: 44.1 kHz frames, 0 = unreadable */
static int g_ntr;
static uint32_t g_leadout;
static char g_audio_dir[MAX_PATH];

static volatile LONG g_cd_playing;
static uint32_t g_play_from, g_play_len;  /* sectors */
static LONGLONG g_play_t0, g_play_paused_at;
static int g_cd_volume = 255;
static int g_play_fast;
/* 3DO soundtrack (music3do.h): the stage tracks are played from music\3do\<stage>[_fast].wav, looped */
static FILE *g_alt_f;
static uint32_t g_alt_data, g_alt_len, g_alt_pos;
static int g_alt_loop;
static const char *const g_alt_names[16] = { "ryu", "honda", "blanka", "guile", "ken", "chunli", "zangief", "dhalsim",
                                             "bison", "sagat", "balrog", "vega", "cammy", "thawk", "feilong", "deejay" };
/* Custom soundtrack (F1 > Audio > Music: Custom): music\custom\<name>.ogg / .mp3 / .flac / .wav, with the 3DO names
   (ryu, ken, ..., intro, select, vs, continue, winlose; <stage>_fast for the near-KO music) or trackNN for any CD track
   (02 = intro ... 45 = title). Decoded in the background to 44.1 kHz stereo, kept in a small cache so that the rounds
   don't decode it again; a piece that isn't there plays from the CD. */
static CRITICAL_SECTION g_cdcs;          /* (cdda_out.h) */
static int16_t *g_alt_mem;              /* the custom piece being played (owned by the cache) */
static int g_alt_pending;               /* still decoding: silence meanwhile */
static LONG g_alt_serial;
static struct { char path[MAX_PATH]; int16_t *pcm; uint32_t bytes; } g_alt_cache[4];
static int g_alt_cache_next;
static int custom_decode(const char *path, int16_t **pcm, uint32_t *frames);   /* setup.h (decoders) */
typedef struct { char path[MAX_PATH]; LONG serial; int loop; } ALTJOB;
static DWORD WINAPI alt_decode_thread(LPVOID p)
{
    ALTJOB *j = p; int16_t *pcm = NULL; uint32_t fr = 0;
    int ok = custom_decode(j->path, &pcm, &fr);
    EnterCriticalSection(&g_cdcs);
    if (ok) {
        int i = g_alt_cache_next++ & 3;
        if (g_alt_cache[i].pcm == g_alt_mem && g_alt_mem) i = g_alt_cache_next++ & 3;   /* never the one playing */
        free(g_alt_cache[i].pcm);
        strcpy(g_alt_cache[i].path, j->path); g_alt_cache[i].pcm = pcm; g_alt_cache[i].bytes = fr * 4;
        if (j->serial == g_alt_serial) { g_alt_mem = pcm; g_alt_len = fr * 4; g_alt_pos = 0; g_alt_loop = j->loop; }
    }
    if (j->serial == g_alt_serial) g_alt_pending = 0;
    LeaveCriticalSection(&g_cdcs);
    lg("custom music: %s %s (%.1f s)", j->path, ok ? "ready" : "could not be decoded", fr / 44100.0);
    free(j);
    return 0;
}
static int alt_custom(int track, int fast, const char *name, int loop, const char *dir)
{
    static const char *const ext[] = { "ogg", "mp3", "flac", "wav" };
    char p[MAX_PATH], found[MAX_PATH] = "";
    for (int pass = 0; pass < 3 && !found[0]; pass++) {   /* <name>_fast, <name>, trackNN */
        if (pass == 0 && !fast) continue;
        for (int e = 0; e < 4 && !found[0]; e++) {
            if (pass < 2 && name) snprintf(p, sizeof p, "%s\\music\\%s\\%s%s.%s", g_base_dir, dir, name, pass ? "" : "_fast", ext[e]);
            else if (pass == 2) snprintf(p, sizeof p, "%s\\music\\%s\\track%02d.%s", g_base_dir, dir, track, ext[e]);
            else continue;
            if (GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES) strcpy(found, p);
        }
    }
    if (!found[0]) return 0;
    for (int i = 0; i < 4; i++)
        if (g_alt_cache[i].pcm && !strcmp(g_alt_cache[i].path, found)) {
            g_alt_mem = g_alt_cache[i].pcm; g_alt_len = g_alt_cache[i].bytes; g_alt_pos = 0; g_alt_loop = loop;
            lg("custom music: %s", found);
            return 1;
        }
    ALTJOB *j = malloc(sizeof *j); strcpy(j->path, found); j->serial = g_alt_serial; j->loop = loop;
    g_alt_pending = 1;
    HANDLE h = CreateThread(NULL, 0, alt_decode_thread, j, 0, NULL);
    if (h) CloseHandle(h); else { free(j); g_alt_pending = 0; return 0; }
    return 1;
}
static void alt_open(int track, int fast)
{
    if (g_alt_f) { fclose(g_alt_f); g_alt_f = NULL; }
    g_alt_mem = NULL; g_alt_pending = 0; g_alt_serial++;
    if (g_music_active == MUS_CUSTOM && track > 0) {
        static const struct { int track, loop; const char *name; } oth[] = { { 2, 0, "intro" }, { 3, 1, "select" }, { 41, 0, "vs" }, { 38, 0, "continue" }, { 39, 0, "winlose" } };
        const char *name = NULL; int loop = 1;
        if (track >= 4 && track <= 19) name = g_alt_names[track - 4];
        else { loop = 0; for (int i = 0; i < 5; i++) if (oth[i].track == track) { name = oth[i].name; loop = oth[i].loop; } }
        alt_custom(track, track >= 4 && track <= 19 && fast, name, loop, "custom");
        return;
    }
    if (g_music_active != MUS_3DO) return;
    /* stages (looped) and the other screens identified on the 3DO disc (intro, select (looped), VS, continue) */
    static const struct { int track, loop; const char *name; } other[] = { { 2, 0, "intro" }, { 3, 1, "select" }, { 41, 0, "vs" }, { 38, 0, "continue" }, { 39, 0, "winlose" } };
    const char *name = NULL; int loop = 1;
    if (track >= 4 && track <= 19) name = g_alt_names[track - 4];
    else for (int i = 0; i < 5; i++) if (other[i].track == track) { name = other[i].name; loop = other[i].loop; fast = 0; }
    if (!name) return;
    char p[MAX_PATH]; snprintf(p, sizeof p, "%s\\music\\3do\\%s%s.wav", g_base_dir, name, fast ? "_fast" : "");
    FILE *f = fopen(p, "rb");
    if (!f) { if (alt_custom(track, fast, name, loop, "3do")) lg("3DO: %s%s (compressed)", name, fast ? " (fast)" : ""); return; }   /* .ogg / .mp3 / .flac */
    uint8_t h[12]; uint32_t len = 0, off = 0;
    if (fread(h, 1, 12, f) == 12 && !memcmp(h, "RIFF", 4)) {
        uint8_t c[8];
        while (fread(c, 1, 8, f) == 8) {
            uint32_t l = c[4] | c[5] << 8 | c[6] << 16 | (uint32_t)c[7] << 24;
            if (!memcmp(c, "data", 4)) { off = (uint32_t)ftell(f); len = l; break; }
            fseek(f, (long)(l + (l & 1)), SEEK_CUR);
        }
    }
    if (!len) { fclose(f); return; }
    g_alt_f = f; g_alt_data = off; g_alt_len = len & ~3u; g_alt_pos = 0; g_alt_loop = loop;
    lg("3DO: %s%s", name, fast ? " (fast)" : "");
}
/* reads looping PCM of the 3DO track (called by the audio output with g_cdcs held) */
static DWORD alt_read(void *buf, DWORD n)
{
    DWORD got = 0;
    if (g_alt_mem) {
        while (got < n && g_alt_len) {
            if (g_alt_pos >= g_alt_len) { if (!g_alt_loop) break; g_alt_pos = 0; }
            DWORD k = n - got; if (k > g_alt_len - g_alt_pos) k = g_alt_len - g_alt_pos;
            memcpy((uint8_t *)buf + got, (uint8_t *)g_alt_mem + g_alt_pos, k);
            got += k; g_alt_pos += k;
        }
        return got;
    }
    while (got < n && g_alt_f && g_alt_len) {
        if (g_alt_pos >= g_alt_len) { if (!g_alt_loop) break; g_alt_pos = 0; }
        DWORD k = n - got; if (k > g_alt_len - g_alt_pos) k = g_alt_len - g_alt_pos;
        fseek(g_alt_f, (long)(g_alt_data + g_alt_pos), SEEK_SET);
        DWORD r = (DWORD)fread((uint8_t *)buf + got, 1, k, g_alt_f);
        if (!r) break;
        got += r; g_alt_pos += r;
    }
    return got;
}                   /* the current play is the fast (near KO) part of the stage music */

#include "sfx.h"
#include "cdda_out.h"

static uint32_t msf2lba(int m, int s, int f) { return (uint32_t)(m * 4500 + s * 75 + f); }

/* opens a WAV and finds its PCM data (RIFF chunks); returns data size or 0 */
static uint32_t wav_open(const char *path, HANDLE *fh, uint32_t *data_off)
{
    *fh = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (*fh == INVALID_HANDLE_VALUE) return 0;
    uint8_t h[12]; DWORD got;
    if (!ReadFile(*fh, h, 12, &got, NULL) || got < 12 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4)) goto bad;
    uint32_t pos = 12;
    for (;;) {
        uint8_t c[8];
        if (!ReadFile(*fh, c, 8, &got, NULL) || got < 8) goto bad;
        uint32_t sz = *(uint32_t *)(c + 4);
        if (!memcmp(c, "data", 4)) { *data_off = pos + 8; return sz; }
        pos += 8 + sz + (sz & 1);
        SetFilePointer(*fh, pos, NULL, FILE_BEGIN);
    }
bad:
    CloseHandle(*fh); *fh = INVALID_HANDLE_VALUE; return 0;
}

static int disc_load(const char *dir)
{
    char p[MAX_PATH]; snprintf(p, MAX_PATH, "%s\\disc.txt", dir);
    FILE *f = fopen(p, "r");
    if (!f) return 0;
    strcpy(g_audio_dir, dir);
    char line[512]; uint32_t lba = 0;
    while (fgets(line, sizeof line, f) && g_ntr < MAXTR) {
        int n; char name[400]; uint32_t len;
        if (sscanf(line, "data %u", &len) == 1) {
            g_tr[g_ntr].num = 1; g_tr[g_ntr].audio = 0; g_tr[g_ntr].lba = lba; g_tr[g_ntr].len = len;
            g_tr[g_ntr].fh = INVALID_HANDLE_VALUE; lba += len; g_ntr++;
        } else if (sscanf(line, "track %d %399[^\r\n]", &n, name) == 2) {
            char wp[MAX_PATH]; snprintf(wp, MAX_PATH, "%s\\%s", dir, name);
            HANDLE fh = INVALID_HANDLE_VALUE; uint32_t off = 0; uint32_t sz = 0; char *comp = NULL;
            const char *x = strrchr(name, '.');
            if (x && (!_stricmp(x, ".ogg") || !_stricmp(x, ".mp3") || !_stricmp(x, ".flac"))) {
                uint32_t fr = custom_length(wp);
                if (fr) { sz = fr * 4; comp = _strdup(wp); }
            } else sz = wav_open(wp, &fh, &off);
            if (!sz) { lg("CD: %s missing or unreadable: track %d silent", wp, n); sz = 2352 * 75; }
            g_tr[g_ntr].num = n; g_tr[g_ntr].audio = 1; g_tr[g_ntr].lba = lba;
            g_tr[g_ntr].len = (sz + 2351) / 2352; g_tr[g_ntr].fh = fh; g_tr[g_ntr].data_off = off; g_tr[g_ntr].comp = comp;
            lba += g_tr[g_ntr].len; g_ntr++;
        }
    }
    fclose(f);
    g_leadout = lba;
    lg("CD: %d tracks, lead-out LBA %u (%s)", g_ntr, g_leadout, dir);
    return g_ntr > 0;
}

/* reads PCM bytes at an absolute disc position (bytes from LBA 0), across track files; returns bytes read */
static DWORD cd_read(uint64_t pos, void *buf, DWORD n)
{
    uint8_t *out = buf; DWORD done = 0;
    while (done < n) {
        uint32_t lba = (uint32_t)(pos / 2352);
        int t = -1;
        for (int i = 0; i < g_ntr; i++) if (lba >= g_tr[i].lba && lba < g_tr[i].lba + g_tr[i].len) t = i;
        if (t < 0) break;
        uint64_t toff = pos - (uint64_t)g_tr[t].lba * 2352, tend = (uint64_t)g_tr[t].len * 2352;
        DWORD chunk = (DWORD)((tend - toff) < (n - done) ? (tend - toff) : (n - done)), got = 0;
        if (g_tr[t].audio && g_tr[t].comp) {
            if (g_cd_dec_t == t && toff < g_cd_dec_bytes) {
                got = (DWORD)(g_cd_dec_bytes - toff < chunk ? g_cd_dec_bytes - toff : chunk);
                memcpy(out + done, (uint8_t *)g_cd_dec_pcm + toff, got);
            }
        } else if (g_tr[t].audio && g_tr[t].fh != INVALID_HANDLE_VALUE) {
            LARGE_INTEGER o; o.QuadPart = g_tr[t].data_off + toff;
            SetFilePointerEx(g_tr[t].fh, o, NULL, FILE_BEGIN);
            ReadFile(g_tr[t].fh, out + done, chunk, &got, NULL);
        }
        if (got < chunk) memset(out + done + got, 0, chunk - got);
        done += chunk; pos += chunk;
    }
    return done;
}

static int track_of(uint32_t lba)
{
    int t = -1;
    for (int i = 0; i < g_ntr; i++) if (g_tr[i].lba <= lba) t = i;
    return t;
}

static LONGLONG now_qpc(void) { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart; }

static void cd_update(void)
{
    if (g_ntr) return;   /* with audio files the audio thread decides when a track ends */
    if (g_cd_playing && !g_play_paused_at) {
        double el = (double)(now_qpc() - g_play_t0) / g_qpf.QuadPart;
        if (el * 75.0 >= g_play_len) { g_cd_playing = 0; lg("CD: fine riproduzione"); }
    }
}

static void __cdecl h_cd_init(REGS *r)
{
    if (!g_ntr) { r->eax = (r->eax & 0xffff0000u) | 0xfffe; G16(V->cd_drive) = 0; lg("cd_init: nessun CD"); return; }
    uint16_t drv = (uint16_t)(g_cd_letter - 'A');
    G16(V->cd_drive) = drv;
    r->eax = (r->eax & 0xffff0000u) | drv;
    lg("cd_init -> unita' %c:", g_cd_letter);
}
static void __cdecl h_cd_ok(REGS *r) { r->eax &= 0xffff0000u; }
static void __cdecl h_cd_status(REGS *r)
{
    deliver_pending_safe();
    cd_update();
    /* 1995 bug: when a player is close to KO the game switches the CD to the fast part of the music, and at the
       next round it clears its flag but lets the CD go on, so the fast music lasts into the following rounds.
       When the flag goes back to 0 the fast part is stopped: the game then starts the normal music again. */
    if (g_play_fast && !G32(V->music_fast)) {
        EnterCriticalSection(&g_cdcs);
        g_play_fast = 0;
        if (g_cd_playing) { g_cd_playing = 0; lg("CD: new round, fast music stopped"); }
        LeaveCriticalSection(&g_cdcs);
    }
    r->eax = (r->eax & 0xffff0000u) | ((g_cd_playing && !g_play_paused_at) ? 0x200 : 0);
}
static void __cdecl h_cd_get_toc(REGS *r)
{
    uint16_t *b = (uint16_t *)arg(r, 0);
    int first = g_tr[0].num, last = g_tr[g_ntr - 1].num;
    uint32_t lo = g_leadout + 150;
    b[0] = (uint16_t)(last - first + 1);
    b[1] = lo / 4500; b[2] = (lo / 75) % 60; b[3] = lo % 75;
    uint16_t *p = b + 4;
    for (int i = 0; i < g_ntr; i++) {
        uint32_t a = g_tr[i].lba + 150;
        p[0] = a / 4500; p[1] = (a / 75) % 60; p[2] = a % 75; p += 3;
    }
    p[0] = b[1]; p[1] = b[2]; p[2] = b[3];
    G32(V->cd_toc_ptr) = (uint32_t)b;
    r->eax &= 0xffff0000u;
    lg("cd_get_toc: %d tracce, lead-out %02u:%02u:%02u", b[0], b[1], b[2], b[3]);
}
/* A compressed CD track is decoded on a thread of its own: the game goes on, the track plays from its start when ready */
static volatile LONG g_dec_req;
static DWORD WINAPI cd_decode_thread(LPVOID p)
{
    int t = (int)((intptr_t)p & 0xff); LONG req = (LONG)((intptr_t)p >> 8);
    int16_t *pcm = NULL; uint32_t fr = 0;
    if (!custom_decode(g_tr[t].comp, &pcm, &fr)) lg("CD: cannot decode %s", g_tr[t].comp);
    EnterCriticalSection(&g_cdcs);
    if (req == g_dec_req) {
        free(g_cd_dec_pcm); g_cd_dec_pcm = pcm; g_cd_dec_bytes = pcm ? fr * 4 : 0; g_cd_dec_t = pcm ? t : -1;
        g_play_pos = 0; g_play_t0 = now_qpc(); g_cd_dec_wait = 0;
    } else free(pcm);
    LeaveCriticalSection(&g_cdcs);
    return 0;
}
static void cd_decode_async(int t)
{
    EnterCriticalSection(&g_cdcs);
    LONG req = ++g_dec_req; g_cd_dec_wait = 1;
    LeaveCriticalSection(&g_cdcs);
    HANDLE h = CreateThread(NULL, 0, cd_decode_thread, (LPVOID)(((intptr_t)req << 8) | t), 0, NULL);
    if (h) CloseHandle(h); else g_cd_dec_wait = 0;
}
static void __cdecl h_cd_play(REGS *r)
{
    uint32_t a = msf2lba(arg(r, 0), arg(r, 1), arg(r, 2)), e = msf2lba(arg(r, 3), arg(r, 4), arg(r, 5));
    if (e < a) { r->eax = (r->eax & 0xffff0000u) | 0xfff3; return; }
    {   /* staff roll: its own piece (CD track 46, or music\custom|3do\credits.*) in place of the title's track 45 */
        int t0 = track_of(a - 150), num = t0 >= 0 ? g_tr[t0].num : -1;
        if (num == 2 || (num == 45 && !g_credits)) g_human[0] = g_human[1] = 0;   /* intro, title: a new game */
        if (num != 45) g_credits = 0;
        else if (g_credits) {
            if (g_credits == 2 && g_cd_playing) { r->eax &= 0xffff0000u; return; }   /* ours is still playing: the game's replay is ignored */
            if (g_music_active == MUS_CUSTOM || g_music_active == MUS_3DO) {
                EnterCriticalSection(&g_cdcs);
                alt_open(-1, 0);
                int ok = alt_custom(46, 0, "credits", 1, g_music_active == MUS_CUSTOM ? "custom" : "3do");
                if (ok) { g_play_from = a - 150; g_play_len = e - a; g_play_pos = 0; g_play_t0 = now_qpc(); g_play_paused_at = 0; g_cd_playing = 1; g_play_fast = 0; g_credits = 2; }
                LeaveCriticalSection(&g_cdcs);
                if (ok) { lg("staff roll: credits music (looped)"); r->eax &= 0xffff0000u; return; }
            }
            for (int i = 0; i < g_ntr; i++) if (g_tr[i].num == 46 && g_tr[i].audio) {
                a = g_tr[i].lba + 150; e = a + g_tr[i].len; g_credits = 2;
                lg("staff roll: CD track 46 in place of 45");
                break;
            }
        }
    }
    EnterCriticalSection(&g_cdcs);
    g_play_from = a - 150; g_play_len = e - a; g_play_pos = 0;
    g_play_t0 = now_qpc(); g_play_paused_at = 0; g_cd_playing = 1;
    g_play_fast = G32(V->music_fast) != 0;
    LeaveCriticalSection(&g_cdcs);
    int t = track_of(g_play_from);
    if (t >= 0 && g_tr[t].comp && g_cd_dec_t != t) cd_decode_async(t);
    else { EnterCriticalSection(&g_cdcs); g_dec_req++; g_cd_dec_wait = 0; LeaveCriticalSection(&g_cdcs); }   /* a pending decode is no longer wanted */
    EnterCriticalSection(&g_cdcs);
    alt_open(t >= 0 ? g_tr[t].num : -1, t >= 0 && g_play_from > g_tr[t].lba);
    LeaveCriticalSection(&g_cdcs);
    lg("cd_play f%ld: traccia %d (+%u settori) per %.1f s%s", (long)g_frames, t >= 0 ? g_tr[t].num : -1, t >= 0 ? g_play_from - g_tr[t].lba : 0, g_play_len / 75.0, g_play_fast ? " (fast)" : "");
    r->eax &= 0xffff0000u;
}
static void __cdecl h_cd_stop(REGS *r)
{
    EnterCriticalSection(&g_cdcs);
    if (g_cd_playing) {
        if (!g_play_paused_at) { g_play_paused_at = now_qpc(); lg("CD: stop f%ld, by %06x", (long)g_frames, to_orig(arg(r, -1))); }   /* the first STOP of MSCDEX is a pause */
        else g_cd_playing = 0;
    }
    LeaveCriticalSection(&g_cdcs);
    r->eax &= 0xffff0000u;
}
static void __cdecl h_cd_pause(REGS *r)
{
    cd_update();
    if (g_cd_playing && !g_play_paused_at) { g_play_paused_at = now_qpc(); r->eax &= 0xffff0000u; }
    else r->eax = (r->eax & 0xffff0000u) | 0xfff3;
}
static void __cdecl h_cd_resume(REGS *r)
{
    if (g_cd_playing && g_play_paused_at) { g_play_t0 += now_qpc() - g_play_paused_at; g_play_paused_at = 0; lg("CD: resume f%ld", (long)g_frames); }
    r->eax &= 0xffff0000u;
}
static void __cdecl h_cd_volume(REGS *r) { int v = arg(r, 0) & 0xff; if (v != g_cd_volume && (!v || !g_cd_volume)) lg("CD: volume %d f%ld, by %06x", v, (long)g_frames, to_orig(arg(r, -1))); g_cd_volume = v; r->eax &= 0xffff0000u; }

static void cd_install(const char *audio_dir)
{
    if (!disc_load(audio_dir)) lg("WARNING: %s\\disc.txt not found: no CD music (run the setup again)", audio_dir);
    sfx_install();
    cdda_start();
    hook(V->fn_cd_init, h_cd_init,    "cd_init");
    hook(V->fn_cd_close_lock, h_cd_ok,      "cd_close_lock");
    hook(V->fn_cd_unlock, h_cd_ok,      "cd_unlock");
    hook(V->fn_cd_status, h_cd_status,  "cd_status");
    hook(V->fn_cd_get_toc, h_cd_get_toc, "cd_get_toc");
    hook(V->fn_cd_play, h_cd_play,    "cd_play");
    hook(V->fn_cd_stop, h_cd_stop,    "cd_stop");
    hook(V->fn_cd_pause, h_cd_pause,   "cd_pause");
    hook(V->fn_cd_resume, h_cd_resume,  "cd_resume");
    hook(V->fn_cd_volume, h_cd_volume,  "cd_volume");
}
