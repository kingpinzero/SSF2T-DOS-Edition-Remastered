/*
 * Applies the game's official patches (Pocket Soft .RTPatch, file format 2.00) found in <loader>\patches.
 *
 * Format notes from rtptool's reverse-engineered specification (https://github.com/bwrsandman/rtptool, MIT),
 * adapted to version 2.00 as used by the 1995 patches: the diff of a MODIFY record is the opcode stream itself
 * (not Huffman/LZSS compressed), type 2 records carry a whole new file, and the record's seek value selects
 * the destination subfolder from the patch's directory table. Checked byte for byte against the original
 * PATCH.EXE (US 1.0 -> 1.5, 198 files; 1.5 -> 1.6).
 *
 * Patches are read as PATCH.RTP files or from inside .zip and .7z archives (also self-extracting PKZIP .exe
 * files and archives inside archives). Included by setup.h.
 */
#include "../third_party/puff.h"
int unpack7z(const unsigned char *buf, size_t n, const char *const *exts, void (*cb)(void *, const char *, unsigned char *, size_t), void *ctx);

typedef struct { char name[16]; uint32_t size, w2; } RTP_ENTRY;
typedef struct {
    int type;                /* 2 = new file, 4 = modify */
    int dir;                 /* index in the directory table, -1 = game root */
    char name[16];
    RTP_ENTRY src, dst;      /* only the first source/destination entry is used (these patches have one) */
    const uint8_t *data; uint32_t len;
} RTP_REC;
typedef struct {
    char from[MAX_PATH];     /* where it came from, for the log */
    uint8_t *buf; size_t n;
    char dirs[8][64]; int ndirs;
    RTP_REC *rec; int nrec;
    int applied;
} RTP_PATCH;

typedef struct { const uint8_t *p, *e; int bad; } RTPR;
static uint32_t rtp_u8(RTPR *r) { if (r->p + 1 > r->e) { r->bad = 1; return 0; } return *r->p++; }
static uint32_t rtp_u16(RTPR *r) { if (r->p + 2 > r->e) { r->bad = 1; return 0; } uint32_t v = r->p[0] | r->p[1] << 8; r->p += 2; return v; }
static uint32_t rtp_u32(RTPR *r) { if (r->p + 4 > r->e) { r->bad = 1; return 0; } uint32_t v = r->p[0] | r->p[1] << 8 | r->p[2] << 16 | (uint32_t)r->p[3] << 24; r->p += 4; return v; }
static const uint8_t *rtp_take(RTPR *r, size_t n) { if ((size_t)(r->e - r->p) < n) { r->bad = 1; return NULL; } const uint8_t *p = r->p; r->p += n; return p; }
static int64_t rtp_vli(RTPR *r)   /* lead byte: sign bit 7, count of 1-bits from bit 6 = extra bytes (little endian) */
{
    uint32_t b = rtp_u8(r); int c = 0;
    for (uint32_t m = 0x40; m && (b & m); m >>= 1) c++;
    int64_t v;
    if (!c) v = b & 0x3f;
    else {
        uint64_t hi = c < 6 ? (b & ((0x40u >> c) - 1)) : 0, t = 0;
        for (int i = 0; i < c; i++) t |= (uint64_t)rtp_u8(r) << (8 * i);
        v = (int64_t)(hi << (8 * c) | t);
    }
    return (b & 0x80) ? -v : v;
}
static void rtp_lps(RTPR *r, char *out, size_t cap)
{
    uint32_t n = rtp_u8(r); if (n == 0xff) n = rtp_u16(r);
    const uint8_t *s = n ? rtp_take(r, n) : NULL;
    if (out) { size_t k = s && n > 1 ? n - 1 : 0; if (k >= cap) k = cap - 1; if (k) memcpy(out, s, k); out[k] = 0; }
}
static void rtp_entry(RTPR *r, RTP_ENTRY *e)
{
    const uint8_t *b = rtp_take(r, 24), *c = rtp_take(r, 10);
    if (!b || !c) return;
    if (e) { memcpy(e->name, b, 13); e->name[13] = 0; e->size = b[16] | b[17] << 8 | b[18] << 16 | (uint32_t)b[19] << 24;
             e->w2 = (c[6] | c[7] << 8 | c[8] << 16 | (uint32_t)c[9] << 24) & 0x3fffffff; }
}

static int rtp_parse(RTP_PATCH *p)
{
    RTPR r = { p->buf, p->buf + p->n, 0 };
    const uint8_t *m = rtp_take(&r, 2);
    if (!m || m[0] != 'K' || m[1] != '*') return 0;
    uint32_t ver = rtp_u16(&r), flags = rtp_u16(&r), ext = flags & 0x8000 ? rtp_u32(&r) : 0;
    uint32_t opt = rtp_u16(&r);
    if (ver > 0x209 || (ext & 7) || (ext >> 16 & 1)) return 0;   /* "extra mode" files are not used by these patches */
    rtp_u32(&r); rtp_u32(&r); rtp_u16(&r); rtp_u16(&r);
    uint32_t cmd = rtp_u16(&r); if (cmd & 4) rtp_u32(&r);
    rtp_u32(&r);
    if (flags & 0x0200) { p->ndirs = (int)rtp_u16(&r); for (int i = 0; i < p->ndirs; i++) rtp_lps(&r, i < 8 ? p->dirs[i] : NULL, 64); if (p->ndirs > 8) return 0; }
    int cap = 64; p->rec = calloc(cap, sizeof *p->rec);
    for (;;) {
        uint32_t h = rtp_u16(&r), t = h >> 12 & 15;
        if (r.bad) return 0;
        if (t == 1) break;
        if (p->nrec == cap) { cap *= 2; p->rec = realloc(p->rec, cap * sizeof *p->rec); }
        RTP_REC *x = &p->rec[p->nrec]; memset(x, 0, sizeof *x); x->type = (int)t; x->dir = -1;
        uint32_t o = opt; if (h & 2) o = rtp_u16(&r);
        char fn[64] = ""; if (h & 4) rtp_lps(&r, fn, sizeof fn);
        if (o & 0xc0) x->dir = (int)rtp_vli(&r);
        if (h & 0x80) rtp_vli(&r);
        if (h & 0x100) rtp_u16(&r);
        if ((h & 0x200) && t != 5) { rtp_lps(&r, NULL, 0); rtp_lps(&r, NULL, 0); }
        if (t == 5) { rtp_u32(&r); rtp_u16(&r); }
        rtp_take(&r, 10);
        if (t == 5) { p->nrec++; continue; }
        int64_t sc = 0;
        if (t == 4) { rtp_u16(&r); sc = rtp_vli(&r); }
        int64_t dc = rtp_vli(&r); rtp_u32(&r); uint32_t len = rtp_u32(&r);
        for (int64_t i = 0; i < sc; i++) rtp_entry(&r, i ? NULL : &x->src);
        for (int64_t i = 0; i < dc; i++) rtp_entry(&r, i ? NULL : &x->dst);
        x->data = rtp_take(&r, len); x->len = len;
        if (r.bad || !x->data) return 0;
        strcpy(x->name, fn[0] ? fn : t == 4 ? x->src.name : x->dst.name);
        p->nrec++;
    }
    return p->nrec > 0;
}

static uint32_t rtp_w2(const uint8_t *b, size_t n)   /* 30-bit rolling checksum: w = rotl8(w ^ c) */
{
    uint32_t w = 0;
    for (size_t i = 0; i < n; i++) { w ^= b[i]; w = ((w << 8) | (w >> 22)) & 0x3fffffff; }
    return w;
}

/* rebuilds the new file from the old one; returns 1 if the opcode stream was well formed */
static int rtp_ops(const uint8_t *ops, size_t n, const uint8_t *src, uint32_t srclen, uint8_t *out, uint32_t size)
{
    RTPR r = { ops, ops + n, 0 };
    uint32_t cur = 0, poke = 0;
    struct { uint32_t at, n; } *gap = NULL; int ng = 0, gcap = 0;
    struct { uint32_t off, n; } *tpl = NULL; int nt = 0, tcap = 0;
#define GAP(a) do { uint32_t g_ = (uint32_t)(a); if (ng == gcap) { gcap = gcap ? gcap * 2 : 256; gap = realloc(gap, gcap * sizeof *gap); } gap[ng].at = cur; gap[ng].n = g_; ng++; cur += g_; } while (0)
#define CHK(c) do { if (!(c) || r.bad) { free(gap); free(tpl); return 0; } } while (0)
    memset(out, 0, size);
    while (r.p < r.e) {
        uint32_t op = rtp_u8(&r);
        if (op == 1) break;
        switch (op) {
        case 2: CHK(rtp_vli(&r) == 0); cur = poke = 0; break;     /* single-source patches only */
        case 4: GAP(rtp_vli(&r)); /* fall through */
        case 3: { int64_t off = rtp_vli(&r), cnt = rtp_vli(&r);
                  CHK(off >= 0 && cnt >= 0 && off + cnt <= srclen && cur + cnt <= size);
                  memcpy(out + cur, src + off, (size_t)cnt); cur += (uint32_t)cnt; break; }
        case 5: GAP(size - cur);
                for (int i = 0; i < ng; i++) { const uint8_t *s = rtp_take(&r, gap[i].n); CHK(s && gap[i].at + gap[i].n <= size); memcpy(out + gap[i].at, s, gap[i].n); }
                ng = 0; break;
        case 6: { poke += (uint32_t)rtp_vli(&r); int8_t d = (int8_t)rtp_u8(&r); CHK(poke < size); out[poke] += d; break; }
        case 7: case 0x0e: { int8_t d = (int8_t)rtp_u8(&r); int64_t k = rtp_vli(&r); poke = 0;
                  for (int64_t i = 0; i < k; i++) { poke += (uint32_t)rtp_vli(&r); CHK(poke < size); out[poke] += d; } break; }
        case 8: { if (nt == tcap) { tcap = tcap ? tcap * 2 : 1024; tpl = realloc(tpl, tcap * sizeof *tpl); } int64_t off = rtp_vli(&r), cnt = rtp_vli(&r); CHK(off >= 0 && cnt >= 0 && off + cnt <= srclen);
                  tpl[nt].off = (uint32_t)off; tpl[nt].n = (uint32_t)cnt; nt++; break; }
        case 0x0a: GAP(rtp_vli(&r)); /* fall through */
        case 9: { int64_t i = rtp_vli(&r); CHK(i >= 0 && i < nt && cur + tpl[i].n <= size);
                  memcpy(out + cur, src + tpl[i].off, tpl[i].n); cur += tpl[i].n; break; }
        case 0x0c: GAP(rtp_vli(&r)); /* fall through */
        case 0x0b: { int64_t k = rtp_vli(&r); CHK(k >= 0 && cur + k <= size); cur += (uint32_t)k; break; }   /* output is zeroed */
        case 0x0d: { int64_t k = rtp_vli(&r); poke = 0;
                  for (int64_t i = 0; i < k; i++) { poke += (uint32_t)rtp_vli(&r); int8_t d = (int8_t)rtp_u8(&r); CHK(poke < size); out[poke] += d; } break; }
        case 0x0f: case 0x10: { int w = op == 0x0f ? 2 : 4; uint32_t d = w == 2 ? rtp_u16(&r) : rtp_u32(&r); int64_t k = rtp_vli(&r); poke = 0;
                  for (int64_t i = 0; i < k; i++) { poke += (uint32_t)rtp_vli(&r); CHK(poke + w <= size);
                      uint32_t v = 0; memcpy(&v, out + poke, w); v += d; memcpy(out + poke, &v, w); } break; }
        case 0x14: case 0x15: case 0x16: GAP(rtp_vli(&r)); /* fall through */
        case 0x11: case 0x12: case 0x13: { int w = (op - 0x11) % 3 == 0 ? 1 : (op - 0x11) % 3 == 1 ? 2 : 4;
                  const uint8_t *pat = rtp_take(&r, w); int64_t k = rtp_vli(&r); CHK(pat && k >= 0 && cur + k * w <= size);
                  for (int64_t i = 0; i < k; i++) { memcpy(out + cur, pat, w); cur += w; } break; }
        default: CHK(0);
        }
        CHK(!r.bad);
    }
    free(gap); free(tpl);
    return 1;
#undef GAP
#undef CHK
}

/* ---- finding patches: PATCH.RTP files, or inside zip archives (nested, self-extracting too) ---- */
static RTP_PATCH g_rtp[32]; static int g_nrtp; static char g_rtp_base[MAX_PATH];

static void rtp_add(const char *from, uint8_t *buf, size_t n)
{
    if (g_nrtp >= 32) { free(buf); return; }
    RTP_PATCH *p = &g_rtp[g_nrtp]; memset(p, 0, sizeof *p);
    snprintf(p->from, sizeof p->from, "%s", from); p->buf = buf; p->n = n;
    for (int i = 0; i < g_nrtp; i++)                     /* the same patch can come in two archives */
        if (g_rtp[i].n == n && !memcmp(g_rtp[i].buf, buf, n)) { lg("patch: %s = %s", from, g_rtp[i].from); free(buf); return; }
    if (!rtp_parse(p)) { lg("patch: %s is not a usable RTPatch file", from); free(p->rec); free(buf); return; }
    lg("patch: %s (%d files)", from, p->nrec); g_nrtp++;
}
static int ends_with(const char *s, const char *ext) { size_t a = strlen(s), b = strlen(ext); return a >= b && !_stricmp(s + a - b, ext); }

static void zip_scan(const char *from, const uint8_t *z, size_t n, int depth)
{
    if (depth > 3 || n < 22) return;
    size_t e = n - 22, lim = n > 65557 ? n - 65557 : 0;     /* end of central directory, possibly after a comment */
    while (e > lim && !(z[e] == 'P' && z[e + 1] == 'K' && z[e + 2] == 5 && z[e + 3] == 6)) e--;
    if (z[e] != 'P' || z[e + 1] != 'K' || z[e + 2] != 5 || z[e + 3] != 6) return;
    uint32_t cnt = z[e + 10] | z[e + 11] << 8, cdsz = *(uint32_t *)(z + e + 12), cdoff = *(uint32_t *)(z + e + 16);
    size_t shift = e >= cdsz && e - cdsz >= cdoff ? e - cdsz - cdoff : 0;   /* self-extractors: data after an exe stub */
    size_t c = cdoff + shift;
    for (uint32_t i = 0; i < cnt && c + 46 <= n && !memcmp(z + c, "PK\1\2", 4); i++) {
        uint32_t meth = z[c + 10] | z[c + 11] << 8, csz = *(uint32_t *)(z + c + 20), usz = *(uint32_t *)(z + c + 24);
        uint32_t nl = z[c + 28] | z[c + 29] << 8, xl = z[c + 30] | z[c + 31] << 8, cl = z[c + 32] | z[c + 33] << 8, lho = *(uint32_t *)(z + c + 42);
        char nm[260]; snprintf(nm, sizeof nm, "%.*s", (int)(nl < 259 ? nl : 259), (const char *)z + c + 46);
        c += 46 + nl + xl + cl;
        int want = ends_with(nm, ".rtp") || ends_with(nm, ".zip") || ends_with(nm, ".exe");
        size_t l = lho + shift;
        if (!want || l + 30 > n || memcmp(z + l, "PK\3\4", 4) || usz > (64u << 20)) continue;
        size_t d = l + 30 + (z[l + 26] | z[l + 27] << 8) + (z[l + 28] | z[l + 29] << 8);
        if (d + csz > n) continue;
        uint8_t *out = malloc(usz + 1); unsigned long ol = usz, il = csz;
        int ok = meth == 0 ? (memcpy(out, z + d, usz), csz == usz) : meth == 8 ? puff(out, &ol, z + d, &il) == 0 && ol == usz : 0;
        if (!ok) { lg("patch: %s > %s: cannot unpack (method %u)", from, nm, meth); free(out); continue; }
        char sub[MAX_PATH]; snprintf(sub, sizeof sub, "%s > %s", from, nm);
        if (ends_with(nm, ".rtp")) rtp_add(sub, out, usz);
        else { zip_scan(sub, out, usz, depth + 1); free(out); }
    }
}

static void sz_found(void *ctx, const char *name, unsigned char *data, size_t n)
{
    char sub[MAX_PATH]; snprintf(sub, sizeof sub, "%s > %s", (const char *)ctx, name);
    if (ends_with(name, ".rtp")) rtp_add(sub, data, n);
    else { zip_scan(sub, data, n, 1); free(data); }
}

static void rtp_scan_dir(const char *dir, int depth)
{
    char pat[MAX_PATH]; snprintf(pat, MAX_PATH, "%s\\*", dir);
    WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (fd.cFileName[0] == '.') continue;
        char p[MAX_PATH]; snprintf(p, MAX_PATH, "%s\\%s", dir, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (depth < 4) rtp_scan_dir(p, depth + 1); continue; }
        int rtp = ends_with(p, ".rtp"), zip = ends_with(p, ".zip") || ends_with(p, ".exe"), sz = ends_with(p, ".7z");
        if (!rtp && !zip && !sz) continue;
        FILE *f = fopen(p, "rb"); if (!f) continue;
        fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
        if (n <= 0 || n > (64 << 20)) { fclose(f); continue; }
        uint8_t *b = malloc(n); size_t got = fread(b, 1, n, f); fclose(f);
        const char *rel = p + strlen(g_rtp_base) + 1;
        if (rtp) rtp_add(rel, b, got);
        else if (sz) {
            static const char *const ex[] = { ".rtp", ".zip", ".exe", NULL };
            if (unpack7z(b, got, ex, sz_found, (void *)rel) < 0) lg("patch: %s: cannot read the 7z archive", rel);
            free(b);
        } else { zip_scan(rel, b, got, 0); free(b); }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

/* ---- applying ---- */
typedef struct { char path[MAX_PATH]; char name[16]; } GFILE;
static GFILE *g_gf; static int g_ngf, g_gfcap;
static void game_index(const char *dir)
{
    char pat[MAX_PATH]; snprintf(pat, MAX_PATH, "%s\\*", dir);
    WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (fd.cFileName[0] == '.') continue;
        char p[MAX_PATH]; snprintf(p, MAX_PATH, "%s\\%s", dir, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { game_index(p); continue; }
        if (g_ngf == g_gfcap) { g_gfcap = g_gfcap ? g_gfcap * 2 : 2048; g_gf = realloc(g_gf, g_gfcap * sizeof *g_gf); }
        strcpy(g_gf[g_ngf].path, p); snprintf(g_gf[g_ngf].name, 16, "%s", fd.cFileName); g_ngf++;
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}
static uint8_t *read_all(const char *p, size_t *n)
{
    FILE *f = fopen(p, "rb"); if (!f) return NULL;
    fseek(f, 0, SEEK_END); long l = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc(l > 0 ? l : 1); *n = fread(b, 1, l > 0 ? l : 0, f); fclose(f);
    return b;
}
/* the game file a MODIFY record applies to: same name, same size and checksum as the patch's source */
static int rtp_find(const RTP_REC *x, uint8_t **data)
{
    for (int i = 0; i < g_ngf; i++) {
        if (_stricmp(g_gf[i].name, x->name)) continue;
        size_t n; uint8_t *b = read_all(g_gf[i].path, &n);
        if (b && n == x->src.size && rtp_w2(b, n) == x->src.w2) { *data = b; return i; }
        free(b);
    }
    return -1;
}
/* applies one patch if every file it modifies is present in the right version; returns files written.
   All modified files are rebuilt and checked in memory first: a patch is applied whole or not at all. */
static int rtp_apply(RTP_PATCH *p, const char *game)
{
    uint8_t **out = calloc(p->nrec, sizeof *out); int *at = calloc(p->nrec, sizeof *at), ok = 1;
    for (int i = 0; i < p->nrec && ok; i++) {
        RTP_REC *x = &p->rec[i];
        if (x->type != 4) continue;
        uint8_t *src = NULL; at[i] = rtp_find(x, &src);
        if (at[i] < 0) { ok = 0; break; }
        out[i] = malloc(x->dst.size + 1);
        if (!rtp_ops(x->data, x->len, src, x->src.size, out[i], x->dst.size) || rtp_w2(out[i], x->dst.size) != x->dst.w2) {
            lg("patch: %s: %s could not be rebuilt", p->from, x->name); ok = 0;
        }
        free(src);
    }
    int done = 0;
    for (int i = 0; i < p->nrec && ok; i++) {
        RTP_REC *x = &p->rec[i];
        if (x->type == 4) { if (write_file(g_gf[at[i]].path, out[i], x->dst.size)) done++; }
        else if (x->type == 2) {
            char path[MAX_PATH];
            if (x->dir >= 0 && x->dir < p->ndirs) snprintf(path, MAX_PATH, "%s\\%s\\%s", game, p->dirs[x->dir], x->name);
            else snprintf(path, MAX_PATH, "%s\\%s", game, x->name);
            if (write_file(path, x->data, x->len)) {
                done++;
                if (g_ngf == g_gfcap) { g_gfcap = g_gfcap ? g_gfcap * 2 : 2048; g_gf = realloc(g_gf, g_gfcap * sizeof *g_gf); }
                strcpy(g_gf[g_ngf].path, path); snprintf(g_gf[g_ngf].name, 16, "%s", x->name); g_ngf++;
            }
        }
    }
    for (int i = 0; i < p->nrec; i++) free(out[i]);
    free(out); free(at);
    return done;
}

/* applies, in chain, every patch in <base>\patches that fits the installed files (1.0 -> 1.5 -> 1.6);
   patches for other files or versions are left alone. Returns the number of patches applied. */
static int patches_apply(const char *base, const char *game)
{
    char dir[MAX_PATH]; snprintf(dir, MAX_PATH, "%s\\patches", base);
    if (!(GetFileAttributesA(dir) & FILE_ATTRIBUTE_DIRECTORY) || GetFileAttributesA(dir) == INVALID_FILE_ATTRIBUTES) return 0;
    snprintf(g_rtp_base, MAX_PATH, "%s", base);
    g_nrtp = 0; rtp_scan_dir(dir, 0);
    if (!g_nrtp) return 0;
    g_ngf = 0; game_index(game);
    int applied = 0;
    for (int progress = 1; progress; ) {
        progress = 0;
        for (int i = 0; i < g_nrtp; i++) {
            if (g_rtp[i].applied) continue;
            int n = rtp_apply(&g_rtp[i], game);
            if (n > 0) { g_rtp[i].applied = 1; progress = 1; applied++; lg("patch applied: %s (%d files)", g_rtp[i].from, n); }
        }
    }
    for (int i = 0; i < g_nrtp; i++) { if (!g_rtp[i].applied) lg("patch not needed or not for these files: %s", g_rtp[i].from); free(g_rtp[i].buf); free(g_rtp[i].rec); }
    free(g_gf); g_gf = NULL; g_ngf = g_gfcap = 0;
    return applied;
}
