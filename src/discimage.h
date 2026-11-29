/*
 * Disc image readers: CUE/BIN (also multi-file and WAVE/MP3/OGG/FLAC tracks), Alcohol MDS/MDF, CloneCD CCD/IMG,
 * Nero NRG (v1/v2, DAO and TAO), plain ISO (optionally with separate audio files) and raw BIN/IMG without a sheet.
 * Every format is turned into the same list of tracks; data sectors are read as 2048-byte user data and
 * audio tracks as 16-bit stereo PCM. Included by setup.h.
 */
enum { TF_RAW = 0, TF_WAV, TF_MP3, TF_OGG, TF_FLAC };

typedef struct {
    int num, audio;
    char file[MAX_PATH];
    int ftype;               /* TF_* */
    uint64_t offset;         /* byte offset of the track's first sector (TF_RAW) */
    int sector_size;         /* bytes per sector in the file: 2048, 2336, 2352, 2448 */
    int data_off;            /* where the 2048 user bytes start inside a raw data sector (0, 16, 24) */
    uint32_t sectors;        /* length (0 = until the end of the file) */
    int swap;                /* audio stored big-endian (CUE "MOTOROLA") */
} DTRACK;

typedef struct { DTRACK t[100]; int n; char err[512]; } DISC;

static uint64_t file_size64(const char *p)
{
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (!GetFileAttributesExA(p, GetFileExInfoStandard, &fa)) return 0;
    return ((uint64_t)fa.nFileSizeHigh << 32) | fa.nFileSizeLow;
}
static void path_dir(const char *p, char *dir)
{
    strcpy(dir, p);
    char *a = strrchr(dir, '\\'), *b = strrchr(dir, '/'); if (b > a) a = b;
    if (a) a[1] = 0; else dir[0] = 0;
}
static const char *path_ext(const char *p) { const char *e = strrchr(p, '.'); return e ? e : ""; }
static int ftype_of(const char *p)
{
    const char *e = path_ext(p);
    if (!_stricmp(e, ".wav")) return TF_WAV;
    if (!_stricmp(e, ".mp3")) return TF_MP3;
    if (!_stricmp(e, ".ogg")) return TF_OGG;
    if (!_stricmp(e, ".flac")) return TF_FLAC;
    return TF_RAW;
}
static int file_exists(const char *p) { return GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES; }

/* raw data sectors: mode byte at offset 15 tells MODE1 (user data at 16) or MODE2 (at 24) */
static int raw_data_off(const char *file, uint64_t off)
{
    FILE *f = fopen(file, "rb"); if (!f) return 16;
    uint8_t h[16] = {0};
    _fseeki64(f, (long long)off, SEEK_SET); fread(h, 1, 16, f); fclose(f);
    static const uint8_t sync[12] = {0,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0};
    if (memcmp(h, sync, 12)) return 16;
    return h[15] == 2 ? 24 : 16;
}
static void fix_lengths(DISC *d)
{
    for (int i = 0; i < d->n; i++) {
        DTRACK *t = &d->t[i];
        if (t->ftype != TF_RAW) continue;
        if (!t->sectors) {
            uint64_t end = file_size64(t->file);
            if (i + 1 < d->n && !_stricmp(d->t[i + 1].file, t->file) && d->t[i + 1].ftype == TF_RAW) end = d->t[i + 1].offset;
            t->sectors = end > t->offset ? (uint32_t)((end - t->offset) / t->sector_size) : 0;
        }
        if (!t->audio && t->sector_size >= 2352) t->data_off = raw_data_off(t->file, t->offset);
    }
}

/* ------------------------------------------------------------------ CUE */
static int parse_cue(const char *path, DISC *d)
{
    FILE *f = fopen(path, "r"); if (!f) return 0;
    char dir[MAX_PATH], line[1024], cur[MAX_PATH] = ""; int cur_type = TF_RAW, swap = 0;
    path_dir(path, dir);
    DTRACK *t = NULL;
    while (fgets(line, sizeof line, f)) {
        char *p = line; while (*p == ' ' || *p == '\t') p++;
        if (!_strnicmp(p, "FILE", 4)) {
            char name[MAX_PATH] = "", kind[32] = "";
            char *q = strchr(p, '"');
            if (q) { char *e = strchr(q + 1, '"'); if (e) { *e = 0; strcpy(name, q + 1); sscanf(e + 1, "%31s", kind); } }
            else sscanf(p + 4, "%259s %31s", name, kind);
            /* names can be absolute or relative to the .cue */
            if (name[1] == ':' || name[0] == '\\') strcpy(cur, name); else snprintf(cur, MAX_PATH, "%s%s", dir, name);
            if (!file_exists(cur)) {   /* common case: the .cue refers to a different name -> try same base name */
                char alt[MAX_PATH]; strcpy(alt, path); char *e = strrchr(alt, '.');
                if (e) { strcpy(e, path_ext(cur)); if (file_exists(alt)) strcpy(cur, alt); }
            }
            cur_type = !_stricmp(kind, "BINARY") || !_stricmp(kind, "MOTOROLA") ? TF_RAW : ftype_of(cur);
            if (!_stricmp(kind, "WAVE") && ftype_of(cur) == TF_RAW) cur_type = TF_WAV;
            swap = !_stricmp(kind, "MOTOROLA");
        } else if (!_strnicmp(p, "TRACK", 5) && d->n < 100) {
            int n; char mode[32] = "";
            sscanf(p + 5, "%d %31s", &n, mode);
            t = &d->t[d->n++]; memset(t, 0, sizeof *t);
            t->num = n; t->audio = !_stricmp(mode, "AUDIO"); strcpy(t->file, cur); t->ftype = cur_type; t->swap = swap;
            t->sector_size = 2352;
            if (strstr(mode, "/2048")) t->sector_size = 2048;
            else if (strstr(mode, "/2336")) t->sector_size = 2336;
            t->data_off = t->sector_size == 2048 ? 0 : t->sector_size == 2336 ? 8 : 16;
        } else if (!_strnicmp(p, "INDEX", 5) && t) {
            int idx, m, s, fr;
            if (sscanf(p + 5, "%d %d:%d:%d", &idx, &m, &s, &fr) == 4 && idx == 1)
                t->offset = (uint64_t)((m * 60 + s) * 75 + fr) * t->sector_size;
        }
    }
    fclose(f);
    fix_lengths(d);
    return d->n > 0;
}

/* ------------------------------------------------------------------ CloneCD CCD/IMG */
static int parse_ccd(const char *path, DISC *d)
{
    char img[MAX_PATH]; strcpy(img, path); strcpy(strrchr(img, '.'), ".img");
    if (!file_exists(img)) { snprintf(d->err, sizeof d->err, T(S_E_OPEN), img); return 0; }
    for (int n = 1; n <= 99; n++) {
        char sec[32]; snprintf(sec, sizeof sec, "TRACK %d", n);
        int mode = GetPrivateProfileIntA(sec, "MODE", -1, path);
        if (mode < 0) continue;
        int lba = GetPrivateProfileIntA(sec, "INDEX 1", 0, path);
        DTRACK *t = &d->t[d->n++]; memset(t, 0, sizeof *t);
        t->num = n; t->audio = mode == 0; strcpy(t->file, img); t->ftype = TF_RAW;
        t->sector_size = 2352; t->offset = (uint64_t)lba * 2352; t->data_off = mode == 2 ? 24 : 16;
    }
    fix_lengths(d);
    return d->n > 0;
}

/* ------------------------------------------------------------------ Alcohol 120% MDS/MDF */
static int parse_mds(const char *path, DISC *d)
{
    FILE *f = fopen(path, "rb"); if (!f) return 0;
    _fseeki64(f, 0, SEEK_END); long sz = (long)_ftelli64(f); _fseeki64(f, 0, SEEK_SET);
    uint8_t *m = malloc(sz); fread(m, 1, sz, f); fclose(f);
    int ok = 0;
    if (sz < 0x58 || memcmp(m, "MEDIA DESCRIPTOR", 16)) goto out;
    {
        uint32_t sess = *(uint32_t *)(m + 0x50);
        if (sess + 24 > (uint32_t)sz) goto out;
        int nblocks = m[sess + 10];
        uint32_t blocks = *(uint32_t *)(m + sess + 20);
        int32_t sess_end = *(int32_t *)(m + sess + 4);
        char mdf[MAX_PATH]; strcpy(mdf, path); strcpy(strrchr(mdf, '.'), ".mdf");
        for (int i = 0; i < nblocks; i++) {
            uint8_t *b = m + blocks + i * 80;
            if ((uint8_t *)b + 80 > m + sz) break;
            int point = b[4], mode = b[0];
            if (point < 1 || point > 99) continue;   /* lead-in entries A0/A1/A2 */
            DTRACK *t = &d->t[d->n++]; memset(t, 0, sizeof *t);
            t->num = point; t->audio = mode == 0xa9; t->ftype = TF_RAW;
            t->sector_size = *(uint16_t *)(b + 0x10);
            t->offset = *(uint64_t *)(b + 0x28);
            t->data_off = t->sector_size == 2048 ? 0 : (mode == 0xaa ? 16 : 24);
            t->sectors = 0;
            uint32_t start = *(uint32_t *)(b + 0x24);
            /* file name in the footer ("*.mdf" = same name as the .mds) */
            uint32_t foot = *(uint32_t *)(b + 0x34);
            strcpy(t->file, mdf);
            if (foot && foot + 16 <= (uint32_t)sz) {
                uint32_t noff = *(uint32_t *)(m + foot); int wide = *(uint32_t *)(m + foot + 4);
                char name[MAX_PATH] = "";
                if (noff && noff < (uint32_t)sz) {
                    if (wide) WideCharToMultiByte(CP_ACP, 0, (WCHAR *)(m + noff), -1, name, MAX_PATH, NULL, NULL);
                    else strncpy(name, (char *)(m + noff), MAX_PATH - 1);
                }
                if (name[0] && name[0] != '*') { char dir[MAX_PATH]; path_dir(path, dir); snprintf(t->file, MAX_PATH, "%s%s", dir, name); }
            }
            /* length: next track start or end of session */
            t->sectors = (uint32_t)start;   /* temporary: start sector */
        }
        for (int i = 0; i < d->n; i++) {
            uint32_t start = d->t[i].sectors;
            uint32_t next = i + 1 < d->n ? d->t[i + 1].sectors : (uint32_t)sess_end;
            d->t[i].sectors = next > start ? next - start : 0;
        }
        for (int i = 0; i < d->n; i++) if (!d->t[i].audio && d->t[i].sector_size >= 2352) d->t[i].data_off = raw_data_off(d->t[i].file, d->t[i].offset);
        ok = d->n > 0;
    }
out:
    free(m);
    return ok;
}

/* ------------------------------------------------------------------ Nero NRG */
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static uint64_t be64(const uint8_t *p) { return (uint64_t)be32(p) << 32 | be32(p + 4); }
static uint16_t be16(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }
static int parse_nrg(const char *path, DISC *d)
{
    uint64_t fsz = file_size64(path);
    FILE *f = fopen(path, "rb"); if (!f || fsz < 16) { if (f) fclose(f); return 0; }
    uint8_t tail[12]; _fseeki64(f, (long long)fsz - 12, SEEK_SET); fread(tail, 1, 12, f);
    uint64_t chunks; int v2;
    if (!memcmp(tail, "NER5", 4)) { chunks = be64(tail + 4); v2 = 1; }
    else if (!memcmp(tail + 4, "NERO", 4)) { chunks = be32(tail + 8); v2 = 0; }
    else { fclose(f); return 0; }
    size_t clen = (size_t)(fsz - chunks); uint8_t *c = malloc(clen);
    _fseeki64(f, (long long)chunks, SEEK_SET); fread(c, 1, clen, f); fclose(f);
    size_t p = 0;
    while (p + 8 <= clen) {
        const uint8_t *id = c + p; uint32_t len = be32(c + p + 4); const uint8_t *b = c + p + 8;
        if (!memcmp(id, "END!", 4)) break;
        if (!memcmp(id, "DAOX", 4) || !memcmp(id, "DAOI", 4)) {
            int x = id[3] == 'X', first = b[20], last = b[21], rec = x ? 42 : 30;
            for (int k = 0; k <= last - first && d->n < 100; k++) {
                const uint8_t *r = b + 22 + k * rec;
                if (r + rec > b + len) break;
                DTRACK *t = &d->t[d->n++]; memset(t, 0, sizeof *t);
                t->num = first + k; strcpy(t->file, path); t->ftype = TF_RAW;
                t->sector_size = be16(r + 12);
                int mode = be16(r + 14);
                t->audio = mode == 0x0700 || mode == 0x0007;
                uint64_t i1 = x ? be64(r + 26) : be32(r + 22), end = x ? be64(r + 34) : be32(r + 26);
                t->offset = i1; t->sectors = (uint32_t)((end - i1) / (t->sector_size ? t->sector_size : 2352));
                t->data_off = t->sector_size == 2048 ? 0 : 16;
            }
        } else if (!memcmp(id, "ETN2", 4) || !memcmp(id, "ETNF", 4)) {
            int x = id[3] == '2', rec = x ? 32 : 20;
            for (uint32_t q = 0; q + rec <= len && d->n < 100; q += rec) {
                const uint8_t *r = b + q;
                DTRACK *t = &d->t[d->n++]; memset(t, 0, sizeof *t);
                t->num = d->n; strcpy(t->file, path); t->ftype = TF_RAW;
                uint64_t off = x ? be64(r) : be32(r), size = x ? be64(r + 8) : be32(r + 4);
                uint32_t mode = be32(r + (x ? 16 : 8));
                t->audio = mode == 7;
                t->sector_size = t->audio ? 2352 : (mode == 0 || mode == 2 || mode == 3 ? 2048 : 2352);
                t->offset = off; t->sectors = (uint32_t)(size / t->sector_size);
                t->data_off = t->sector_size == 2048 ? 0 : 16;
            }
        }
        p += 8 + len;
    }
    free(c);
    for (int i = 0; i < d->n; i++) if (!d->t[i].audio && d->t[i].sector_size >= 2352) d->t[i].data_off = raw_data_off(path, d->t[i].offset);
    (void)v2;
    return d->n > 0;
}

/* ------------------------------------------------------------------ ISO (+ loose audio files), raw BIN/IMG */
static int track_number_in_name(const char *name)
{
    int num = -1;
    const char *ext = strrchr(name, '.');   /* the extension does not count (".mp3") */
    for (const char *p = name; *p && p != ext; p++) if (*p >= '0' && *p <= '9') { num = atoi(p); while (p[1] >= '0' && p[1] <= '9') p++; }
    return num;
}
static int parse_iso(const char *path, DISC *d)
{
    DTRACK *t = &d->t[d->n++]; memset(t, 0, sizeof *t);
    t->num = 1; strcpy(t->file, path); t->ftype = TF_RAW;
    /* raw 2352 image (bin/img without sheet) or cooked 2048 ISO */
    FILE *f = fopen(path, "rb"); uint8_t h[12] = {0}; if (f) { fread(h, 1, 12, f); fclose(f); }
    static const uint8_t sync[12] = {0,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0};
    t->sector_size = memcmp(h, sync, 12) ? 2048 : 2352;
    fix_lengths(d);
    /* audio tracks as separate files next to the image: any name containing the track number (02..99) */
    char dir[MAX_PATH], pat[MAX_PATH]; path_dir(path, dir); snprintf(pat, MAX_PATH, "%s*", dir);
    WIN32_FIND_DATAA fd; HANDLE fh = FindFirstFileA(pat, &fd);
    if (fh != INVALID_HANDLE_VALUE) {
        do {
            int ft = ftype_of(fd.cFileName);
            if (ft == TF_RAW) continue;
            int n = track_number_in_name(fd.cFileName);
            if (n < 2 || n > 99) continue;
            int dup = 0; for (int i = 0; i < d->n; i++) if (d->t[i].num == n) dup = 1;
            if (dup || d->n >= 100) continue;
            DTRACK *a = &d->t[d->n++]; memset(a, 0, sizeof *a);
            a->num = n; a->audio = 1; a->ftype = ft; snprintf(a->file, MAX_PATH, "%s%s", dir, fd.cFileName);
        } while (FindNextFileA(fh, &fd));
        FindClose(fh);
    }
    /* order by track number */
    for (int i = 1; i < d->n; i++) for (int j = i; j > 0 && d->t[j].num < d->t[j - 1].num; j--) { DTRACK x = d->t[j]; d->t[j] = d->t[j - 1]; d->t[j - 1] = x; }
    return 1;
}

static int disc_open(const char *path, DISC *d)
{
    memset(d, 0, sizeof *d);
    const char *e = path_ext(path);
    int ok;
    if (!_stricmp(e, ".cue")) ok = parse_cue(path, d);
    else if (!_stricmp(e, ".ccd")) ok = parse_ccd(path, d);
    else if (!_stricmp(e, ".mds")) ok = parse_mds(path, d);
    else if (!_stricmp(e, ".nrg")) ok = parse_nrg(path, d);
    else if (!_stricmp(e, ".mdf")) { char m[MAX_PATH]; strcpy(m, path); strcpy(strrchr(m, '.'), ".mds"); ok = file_exists(m) ? parse_mds(m, d) : parse_iso(path, d); }
    else if (!_stricmp(e, ".img")) { char c[MAX_PATH]; strcpy(c, path); strcpy(strrchr(c, '.'), ".ccd"); ok = file_exists(c) ? parse_ccd(c, d) : parse_iso(path, d); }
    else if (!_stricmp(e, ".bin")) { char c[MAX_PATH]; strcpy(c, path); strcpy(strrchr(c, '.'), ".cue"); ok = file_exists(c) ? parse_cue(c, d) : parse_iso(path, d); }
    else if (!_stricmp(e, ".iso")) ok = parse_iso(path, d);
    else { snprintf(d->err, sizeof d->err, T(S_E_FORMAT), path); return 0; }
    if (!ok && !d->err[0]) snprintf(d->err, sizeof d->err, T(S_E_FORMAT), path);
    return ok;
}

/* reads 'count' user-data sectors (2048 bytes each) of a data track */
static int disc_read_data(const DTRACK *t, uint32_t lba, uint32_t count, uint8_t *out)
{
    FILE *f = fopen(t->file, "rb"); if (!f) return 0;
    int ok = 1;
    if (t->sector_size == 2048) {
        _fseeki64(f, (long long)(t->offset + (uint64_t)lba * 2048), SEEK_SET);
        ok = fread(out, 2048, count, f) == count;
    } else {
        uint8_t *raw = malloc(t->sector_size);
        for (uint32_t i = 0; i < count && ok; i++) {
            _fseeki64(f, (long long)(t->offset + (uint64_t)(lba + i) * t->sector_size), SEEK_SET);
            ok = fread(raw, 1, t->sector_size, f) == (size_t)t->sector_size;
            memcpy(out + i * 2048, raw + t->data_off, 2048);
        }
        free(raw);
    }
    fclose(f);
    return ok;
}
