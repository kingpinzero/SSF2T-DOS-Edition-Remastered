/*
 * Quick save (F5) and quick load (F8), four slots (F6), kept on disk in saves\. Game 1.6.
 *
 * What the game is at a given moment is its data section, the memory it asked for, and where its only thread is (stack
 * and registers). All of it is copied at a safe point: the end of a fight's picture (h_blit_scroll), called by the game
 * itself, with none of its interrupts half done. Loading happens at the same kind of point, in any screen: the memory
 * is put back and the thread goes on from the saved place, as with setjmp / longjmp but with the stack restored too.
 * With it go the few things the loader remembers about the game (palette, Shin Akuma...); the music is started again
 * only if it isn't the same one.
 *
 * All that memory is full of addresses, so a file can only be read back if everything is where it was. The game's
 * memory (an arena), its stack and the loader's small routines are therefore always asked at the same places, and
 * ssf2t.exe is linked to be loaded always at its own (no ASLR). The stack also holds return addresses of the loader:
 * a file belongs to the build that wrote it (ss_build), and any other refuses it.
 */
#define SS_DATA 0x210000
#define SS_DATA_LEN 0xd6000
#define SS_SLOTS 4
#define ARENA_AT 0x30000000u
#define ARENA_LEN 0x6000000u
#define GAME_AT 0x2e000000u
#define STACK_AT 0x2f000000u
#define STACK_LEN 0x200000u
/* ---- the game's memory: blocks one after the other; the list of them is in the arena too, so it goes with a save */
typedef struct { uint32_t used, n; struct { uint32_t at, len, free; } b[1000]; } ARENA;
static ARENA *g_arena;
static uint8_t *g_gstack;                /* the game's stack */
static int g_fixed_ok;                   /* everything is at its place: saves can go to disk */
static void *fixed_alloc(uint32_t at, SIZE_T n, DWORD prot)
{
    void *p = VirtualAlloc((void *)(uintptr_t)at, n, MEM_RESERVE | MEM_COMMIT, prot);
    if (p) return p;
    lg("memory at %08x is taken: saves stay in memory only", at); g_fixed_ok = 0;
    return VirtualAlloc(NULL, n, MEM_RESERVE | MEM_COMMIT, prot);
}
static void ss_init(void)                /* first thing at start, before anything else takes those places */
{
    g_fixed_ok = 1;
    g_arena = fixed_alloc(ARENA_AT, ARENA_LEN, PAGE_READWRITE);
    if (g_arena) g_arena->used = 0x10000;
    g_gstack = fixed_alloc(STACK_AT, STACK_LEN, PAGE_READWRITE);
    g_thunks = fixed_alloc(0x2f400000, 65536, PAGE_EXECUTE_READWRITE);
    g_dosmem = fixed_alloc(0x2f500000, 0x110000, PAGE_READWRITE);
}
static void *arena_alloc(SIZE_T n)
{
    if (!g_arena) return NULL;
    n = (n + 0xffff) & ~0xffffu;
    for (uint32_t i = 0; i < g_arena->n; i++) if (g_arena->b[i].free && g_arena->b[i].len == n) {
        g_arena->b[i].free = 0; return memset((uint8_t *)g_arena + g_arena->b[i].at, 0, n);
    }
    if (g_arena->n >= 1000 || g_arena->used + n > ARENA_LEN) return NULL;
    uint32_t at = g_arena->used; g_arena->b[g_arena->n].at = at; g_arena->b[g_arena->n].len = n; g_arena->b[g_arena->n++].free = 0; g_arena->used += n;
    return memset((uint8_t *)g_arena + at, 0, n);   /* (after a load there may be something there) */
}
static BOOL WINAPI my_VirtualFree(LPVOID a, SIZE_T n, DWORD t)
{
    if (!(t & MEM_RELEASE)) return TRUE;
    for (uint32_t i = 0; g_arena && i < g_arena->n; i++) if ((uint8_t *)g_arena + g_arena->b[i].at == a) { g_arena->b[i].free = 1; return TRUE; }
    (void)n; return TRUE;
}
/* the game runs on its own stack, as a fiber does; the first exception record on it leads to the thread's */
static EXCEPTION_DISPOSITION __cdecl ss_seh(EXCEPTION_RECORD *e, void *f, CONTEXT *c, void *d) { (void)e; (void)f; (void)c; (void)d; return ExceptionContinueSearch; }
void __cdecl ss_run_on(void *top, void (*fn)(void));
__asm__(".globl _ss_run_on\n_ss_run_on:\n  pushl %ebp\n  movl %esp, %ebp\n  pushl %ebx\n  movl 8(%ebp), %eax\n  movl 12(%ebp), %ecx\n"
        "  movl %esp, %ebx\n  movl %eax, %esp\n  pushl %ebx\n  call *%ecx\n  popl %esp\n  popl %ebx\n  popl %ebp\n  ret\n");
#define SS_TOP (STACK_LEN - 4096)        /* above it: things of this run, never saved */
static void ss_run_game(void (*entry)(void))
{
    if (!g_gstack || strncmp(V->name, "1.6", 3) || getenv("SF2T_OLDSTACK")) { g_fixed_ok = 0; entry(); return; }
    uint32_t b, l, d, h;
    __asm__("movl %%fs:4, %0" : "=r"(b)); __asm__("movl %%fs:8, %0" : "=r"(l)); __asm__("movl %%fs:0xe0c, %0" : "=r"(d)); __asm__("movl %%fs:0, %0" : "=r"(h));
    uint32_t *rec = (uint32_t *)(g_gstack + SS_TOP + 64); rec[0] = h; rec[1] = (uint32_t)(uintptr_t)ss_seh;
    uint32_t nb = (uint32_t)(uintptr_t)g_gstack + STACK_LEN, nl = (uint32_t)(uintptr_t)g_gstack;
    __asm__ volatile("movl %0, %%fs:4\n\tmovl %1, %%fs:8\n\tmovl %1, %%fs:0xe0c\n\tmovl %2, %%fs:0" : : "r"(nb), "r"(nl), "r"(rec));
    ss_run_on(g_gstack + SS_TOP + 4, entry);   /* (the old stack pointer goes at SS_TOP: not saved) */
    __asm__ volatile("movl %0, %%fs:4\n\tmovl %1, %%fs:8\n\tmovl %2, %%fs:0xe0c\n\tmovl %3, %%fs:0" : : "r"(b), "r"(l), "r"(d), "r"(h));
}

static struct { uint32_t reg[6], seh; uint8_t fpu[108]; } g_ss_ctx;   /* ebx esi edi ebp esp eip */
static struct {
    int ok; uint8_t *data, *mem, *stack; uint32_t stack_at, stack_n, memn;
    uint32_t play_from, play_len; int cd; char song[64]; int song_vol, song_on;
} g_ss;
static struct { void *p; uint32_t n; } g_ss_ldr[] = {   /* the loader's own memory of the game */
    { g_pal, sizeof g_pal }, { g_shin, sizeof g_shin }, { g_ak_btn, sizeof g_ak_btn }, { g_human, sizeof g_human }, { (void *)g_shin2, sizeof g_shin2 },
    { g_s9obj, sizeof g_s9obj }, { g_s9save, sizeof g_s9save }, { (void *)g_irq_vec, sizeof g_irq_vec }, { (void *)&g_wide_show, sizeof g_wide_show }, { g_fin, sizeof g_fin }, { g_fin0, sizeof g_fin0 }, { g_nar, sizeof g_nar }, { &g_wide_nar, sizeof g_wide_nar }, { &g_wide_draw, sizeof g_wide_draw }, { &g_wide_x, sizeof g_wide_x },
    { (void *)&g_pit_div, sizeof g_pit_div }, { &g_training, sizeof g_training } };
static uint8_t g_ss_ldrsave[8192 + 2 * sizeof g_fin + sizeof g_nar], g_ss_keys[0x200];
static volatile LONG g_ss_req;                      /* 1 save, 2 load */
static int g_ss_loads;                              /* how many times a state was loaded (for who compares with the picture before) */
static char g_ss_msg[128]; static DWORD g_ss_msg_t;
static void ss_say(int id) { snprintf(g_ss_msg, sizeof g_ss_msg, "%s", T(id)); g_ss_msg_t = GetTickCount() | 1; }

int __cdecl ss_ctx_save(uint32_t *c);
void __cdecl ss_ctx_jump(uint32_t *c, void *scratch, void (*fn)(void));
__asm__(
    ".globl _ss_ctx_save\n_ss_ctx_save:\n"
    "  movl 4(%esp), %eax\n  movl %ebx, 0(%eax)\n  movl %esi, 4(%eax)\n  movl %edi, 8(%eax)\n  movl %ebp, 12(%eax)\n"
    "  leal 4(%esp), %ecx\n  movl %ecx, 16(%eax)\n  movl (%esp), %ecx\n  movl %ecx, 20(%eax)\n  xorl %eax, %eax\n  ret\n"
    ".globl _ss_ctx_jump\n_ss_ctx_jump:\n"          /* on another stack: fn puts the memory back, then the saved registers */
    "  movl 4(%esp), %ebx\n  movl 12(%esp), %ecx\n  movl 8(%esp), %esp\n  call *%ecx\n  movl %ebx, %eax\n"
    "  movl 0(%eax), %ebx\n  movl 4(%eax), %esi\n  movl 8(%eax), %edi\n  movl 12(%eax), %ebp\n  movl 16(%eax), %esp\n"
    "  movl 20(%eax), %ecx\n  movl $1, %eax\n  jmp *%ecx\n");

/* (the page of the interrupt counters may be guarded by the loader: made plain before copying) */
static void ss_unguard(void) { DWORD old; VirtualProtect(G(V->tick_counter & ~0xfffu), 0x1000, PAGE_EXECUTE_READWRITE, &old); }
static void ss_put_back(void)
{
    ss_unguard();
    memcpy(G(SS_DATA), g_ss.data, SS_DATA_LEN);
    memcpy(g_arena, g_ss.mem, g_ss.memn);
    memcpy((void *)(uintptr_t)g_ss.stack_at, g_ss.stack, g_ss.stack_n);
    uint32_t o = 0; for (unsigned i = 0; i < sizeof g_ss_ldr / sizeof *g_ss_ldr; i++) { memcpy(g_ss_ldr[i].p, g_ss_ldrsave + o, g_ss_ldr[i].n); o += g_ss_ldr[i].n; }
    __asm__ volatile("movl %0, %%fs:0\n\tfrstor %1" : : "r"(g_ss_ctx.seh), "m"(g_ss_ctx.fpu));
}
static void ss_music(void)
{
    REGS r; uint32_t st[8] = { 0 }; memset(&r, 0, sizeof r); r.esp = (uint32_t)(uintptr_t)st;
    h_snd_stop_all(&r);
    if (g_ss.cd && (!g_cd_playing || g_play_from != g_ss.play_from)) {
        uint32_t a = g_ss.play_from + 150, e = a + g_ss.play_len;
        st[1] = a / 4500; st[2] = a / 75 % 60; st[3] = a % 75; st[4] = e / 4500; st[5] = e / 75 % 60; st[6] = e % 75;
        h_cd_play(&r);
    }
    if (g_ss.song_on && (!g_song.playing || strcmp(g_song.name, g_ss.song))) { st[1] = (uint32_t)(uintptr_t)g_ss.song; st[2] = 0; st[3] = (uint32_t)g_ss.song_vol * 2; h_midi_play(&r); }
}
/* the keys: the game remembers those held when it was saved, not now. It gets what changed */
static void ss_keys(void)
{
    for (int k = 0; k < 0x200; k++) if (!g_scan_down[k] != !g_ss_keys[k]) { if (k & 0x100) kq_push(0xe0); kq_push((uint8_t)((k & 0x7f) | (g_scan_down[k] ? 0 : 0x80))); }
}
/* ---- on disk: saves\slot1.sav ... */
typedef struct {
    char magic[8]; uint32_t build, base, arena, gstack, memn, stack_at, stack_n, ldr_n; SYSTEMTIME when; uint8_t who[2], pad[2];
    uint32_t reg[6], seh; uint8_t fpu[108]; uint32_t play_from, play_len; int cd; char song[64]; int song_vol, song_on; uint32_t sum;
} SSHEAD;
static int g_ss_slot; static HANDLE g_ss_th; static SSHEAD g_ss_h;
static void ss_path(char *p, int slot) { snprintf(p, MAX_PATH, "%s\\saves\\slot%d.sav", g_base_dir, slot + 1); }
static uint32_t ss_sum(uint32_t h, const void *p, uint32_t n) { const uint32_t *q = p; for (n /= 4; n--; q++) h = (h ^ *q) * 16777619u; return h; }
static uint32_t ss_build(void)           /* which program this is: a sum of its code */
{
    static uint32_t h; if (h) return h;
    uint8_t *m = (uint8_t *)GetModuleHandleA(NULL); IMAGE_NT_HEADERS32 *nt = (IMAGE_NT_HEADERS32 *)(m + ((IMAGE_DOS_HEADER *)m)->e_lfanew);
    IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt);
    h = ss_sum(2166136261u ^ (uint32_t)(uintptr_t)m, m + s->VirtualAddress, s->Misc.VirtualSize); if (!h) h = 1;
    return h;
}
static uint32_t ss_ldr_n(void) { uint32_t o = 0; for (unsigned i = 0; i < sizeof g_ss_ldr / sizeof *g_ss_ldr; i++) o += g_ss_ldr[i].n; return o; }
static uint32_t ss_sum_all(const SSHEAD *h)
{
    uint32_t c = ss_sum(ss_sum(2166136261u, g_ss.data, SS_DATA_LEN), g_ss.mem, h->memn);
    return ss_sum(ss_sum(c, g_ss.stack, h->stack_n), g_ss_ldrsave, h->ldr_n);
}
static DWORD WINAPI ss_write_thread(LPVOID a)
{
    char p[MAX_PATH], t[MAX_PATH + 8]; snprintf(p, sizeof p, "%s\\saves", g_base_dir); CreateDirectoryA(p, NULL);
    ss_path(p, (int)(intptr_t)a); snprintf(t, sizeof t, "%s.tmp", p);
    SSHEAD *h = &g_ss_h; h->sum = ss_sum_all(h);
    FILE *f = fopen(t, "wb"); int ok = f != NULL;
    if (f) {
        ok = fwrite(h, sizeof *h, 1, f) == 1 && fwrite(g_ss.data, SS_DATA_LEN, 1, f) == 1 && fwrite(g_ss.mem, h->memn, 1, f) == 1
          && fwrite(g_ss.stack, h->stack_n, 1, f) == 1 && fwrite(g_ss_ldrsave, h->ldr_n, 1, f) == 1 && fwrite(g_ss_keys, sizeof g_ss_keys, 1, f) == 1;
        if (fclose(f)) ok = 0;
    }
    ok = ok && MoveFileExA(t, p, MOVEFILE_REPLACE_EXISTING);
    if (!ok) { DeleteFileA(t); ss_say(S_SS_NODISK); }
    lg("quick save: %s %s", p, ok ? "written" : "NOT written");
    return 0;
}
static void ss_disk_wait(void) { if (g_ss_th) { WaitForSingleObject(g_ss_th, 10000); CloseHandle(g_ss_th); g_ss_th = NULL; } }
static void ss_write(void)
{
    SSHEAD *h = &g_ss_h; memset(h, 0, sizeof *h);
    memcpy(h->magic, "SSF2TSV1", 8); h->build = ss_build(); h->base = (uint32_t)(uintptr_t)g_base; h->arena = (uint32_t)(uintptr_t)g_arena; h->gstack = (uint32_t)(uintptr_t)g_gstack;
    h->memn = g_ss.memn; h->stack_at = g_ss.stack_at; h->stack_n = g_ss.stack_n; h->ldr_n = ss_ldr_n(); GetLocalTime(&h->when);
    for (int p = 0; p < 2; p++) h->who[p] = G8(g_pbase[p] + 0x4f);
    memcpy(h->reg, g_ss_ctx.reg, sizeof h->reg); h->seh = g_ss_ctx.seh; memcpy(h->fpu, g_ss_ctx.fpu, sizeof h->fpu);
    h->play_from = g_ss.play_from; h->play_len = g_ss.play_len; h->cd = g_ss.cd; memcpy(h->song, g_ss.song, sizeof h->song); h->song_vol = g_ss.song_vol; h->song_on = g_ss.song_on;
    g_ss_th = CreateThread(NULL, 0, ss_write_thread, (LPVOID)(intptr_t)g_ss_slot, 0, NULL);
}
/* 1 = this program can use it; 0 = there is none; -1 = of another version (or everything isn't at its place) */
static int ss_head_ok(const SSHEAD *h)
{
    if (memcmp(h->magic, "SSF2TSV1", 8)) return -1;
    return g_fixed_ok && h->build == ss_build() && h->base == (uint32_t)(uintptr_t)g_base && h->arena == (uint32_t)(uintptr_t)g_arena && h->gstack == (uint32_t)(uintptr_t)g_gstack
        && h->memn <= ARENA_LEN && h->ldr_n == ss_ldr_n() && h->stack_n < SS_TOP && h->stack_at >= h->gstack && h->stack_at + h->stack_n == h->gstack + SS_TOP ? 1 : -1;
}
static int ss_read(void)
{
    char p[MAX_PATH]; ss_path(p, g_ss_slot); SSHEAD h; FILE *f = fopen(p, "rb"); if (!f) return 0;
    int r = fread(&h, sizeof h, 1, f) == 1 ? ss_head_ok(&h) : -1;
    if (r == 1) {
        g_ss.ok = 0; free(g_ss.mem); free(g_ss.stack); if (!g_ss.data) g_ss.data = malloc(SS_DATA_LEN);
        g_ss.mem = malloc(h.memn); g_ss.stack = malloc(h.stack_n);
        if (!g_ss.data || !g_ss.mem || !g_ss.stack || fread(g_ss.data, SS_DATA_LEN, 1, f) != 1 || fread(g_ss.mem, h.memn, 1, f) != 1 || fread(g_ss.stack, h.stack_n, 1, f) != 1
            || fread(g_ss_ldrsave, h.ldr_n, 1, f) != 1 || fread(g_ss_keys, sizeof g_ss_keys, 1, f) != 1 || ss_sum_all(&h) != h.sum) { r = -1; lg("quick load: %s is damaged", p); }
        else {
            g_ss.memn = h.memn; g_ss.stack_at = h.stack_at; g_ss.stack_n = h.stack_n; memcpy(g_ss_ctx.reg, h.reg, sizeof h.reg); g_ss_ctx.seh = h.seh; memcpy(g_ss_ctx.fpu, h.fpu, sizeof h.fpu);
            g_ss.play_from = h.play_from; g_ss.play_len = h.play_len; g_ss.cd = h.cd; memcpy(g_ss.song, h.song, sizeof h.song); g_ss.song_vol = h.song_vol; g_ss.song_on = h.song_on;
            g_ss.ok = 1; lg("quick load: %s read", p);
        }
    } else lg("quick load: %s is of another version, or the memory is elsewhere (%d)", p, g_fixed_ok);
    fclose(f); return r;
}
static const char *ss_name(int id)       /* the fighter's number in a fight (+0x4f), another order than the select screen's */
{
    static const uint8_t sel[17] = { 0, 1, 2, 3, 8, 9, 10, 11, 15, 7, 6, 14, 12, 4, 5, 13, 16 };
    int c = id < 17 ? sel[id] : 0;
    if (g_jp_names) { if (c == 6) return "M. Bison"; if (c == 14) return "Balrog"; if (c == 15) return "Vega"; if (c == 16) return "Gouki"; }
    return g_moves[c].name;
}
/* F6: the next slot, with what is in it */
static void ss_next_slot(void)
{
    g_ss_slot = (g_ss_slot + 1) % SS_SLOTS; g_ss.ok = 0; ini_set("casella", g_ss_slot);
    char p[MAX_PATH], w[80]; ss_path(p, g_ss_slot); SSHEAD h; FILE *f = fopen(p, "rb"); int r = f && fread(&h, sizeof h, 1, f) == 1 ? ss_head_ok(&h) : f ? -1 : 0; if (f) fclose(f);
    if (r == 1) snprintf(w, sizeof w, "%s - %s, %02d/%02d %02d:%02d", ss_name(h.who[0]), ss_name(h.who[1]), h.when.wDay, h.when.wMonth, h.when.wHour, h.when.wMinute);
    else snprintf(w, sizeof w, "%s", T(r ? S_SS_OLD : S_SS_FREE));
    snprintf(g_ss_msg, sizeof g_ss_msg, "%s %d: %s", T(S_SS_SLOT), g_ss_slot + 1, w); g_ss_msg_t = GetTickCount() | 1;
}
/* (test) addresses in the saved memory that lead outside what is always at the same place: they would be wrong in another run */
static void ss_ptr_scan(void)
{
    struct { const char *what; uint8_t *p; uint32_t n; } a[3] = { { "data", g_ss.data, SS_DATA_LEN }, { "arena", g_ss.mem, g_ss.memn }, { "stack", g_ss.stack, g_ss.stack_n } };
    static uint8_t kind[0x80000];   /* a page's kind: 1 = always there, 2 = this run's, 3 = nothing */
    memset(kind, 3, sizeof kind);
    MEMORY_BASIC_INFORMATION m; uint32_t at = 0x10000;
    while (at < 0x7fff0000u && VirtualQuery((void *)(uintptr_t)at, &m, sizeof m)) {
        uint32_t ab = (uint32_t)(uintptr_t)m.AllocationBase, e = at + m.RegionSize;
        int k = m.State != MEM_COMMIT ? 3 : ab == (uint32_t)(uintptr_t)g_base || (ab >= GAME_AT && ab < ARENA_AT + ARENA_LEN) || ab == 0x400000 ? 1 : 2;
        for (uint32_t q = at >> 12; q < e >> 12 && q < sizeof kind; q++) kind[q] = (uint8_t)k;
        if (e <= at) break;
        at = e;
    }
    for (int i = 0; i < 3; i++) {
        int n = 0;
        for (uint32_t o = 0; o + 4 <= a[i].n; o++) {
            uint32_t v = *(uint32_t *)(a[i].p + o);
            if (v < 0x10000 || v >= 0x7fff0000u || kind[v >> 12] != 2 || !(v & 0xffff)) continue;
            int asc = 0; for (int b = 0; b < 4; b++) { int c = v >> b * 8 & 255; asc += c >= 0x20 && c < 0x7f; } if (asc >= 3) continue;
            if (i && (o & 3)) continue;
            if (n++ < 60) lg("PTR %s +%06x = %08x", a[i].what, i == 0 ? o + SS_DATA : o, v);
        }
        lg("PTR %s: %d", a[i].what, n);
    }
}
/* game thread, at the end of a picture; fight = in h_blit_scroll */
static void __attribute__((noinline)) ss_point(int fight)
{
    static uint8_t scratch[65536] __attribute__((aligned(16)));
    LONG req = InterlockedExchange(&g_ss_req, 0);
    if (!req || g_in_irq || strncmp(V->name, "1.6", 3) || !g_arena) return;
    ss_disk_wait();
    if (req == 3) { ss_next_slot(); return; }
    if (req == 2) {
        if (!g_ss.ok) { int r = ss_read(); if (r != 1) { ss_say(r ? S_SS_OLD : S_SS_EMPTY); return; } }
        ss_ctx_jump(g_ss_ctx.reg, scratch + sizeof scratch - 64, ss_put_back);
    }
    if (!fight || g_rd_busy[0] || g_rd_busy[1] || g_rd_ten) { ss_say(S_SS_NOTNOW); return; }
    LARGE_INTEGER t0, t1; QueryPerformanceCounter(&t0);
    g_ss.ok = 0;
    uint32_t top; __asm__("movl %%fs:4, %0" : "=r"(top)); __asm__("movl %%fs:0, %0" : "=r"(g_ss_ctx.seh));
    if (top == (uint32_t)(uintptr_t)g_gstack + STACK_LEN) top = (uint32_t)(uintptr_t)g_gstack + SS_TOP;
    __asm__ volatile("fnsave %0\n\tfrstor %0" : "=m"(g_ss_ctx.fpu));
    if (!g_ss.data) g_ss.data = malloc(SS_DATA_LEN);
    free(g_ss.mem); g_ss.memn = g_arena->used; g_ss.mem = malloc(g_ss.memn);
    g_ss.cd = g_cd_playing; g_ss.play_from = g_play_from; g_ss.play_len = g_play_len;
    g_ss.song_on = g_song.playing; g_ss.song_vol = g_song.vol; memcpy(g_ss.song, g_song.name, sizeof g_ss.song);
    if (ss_ctx_save(g_ss_ctx.reg)) {   /* comes back here from a load */
        g_ss_loads++; g_vif = 1; g_pend_irq0 = 0;
        ss_music(); ss_keys(); ss_say(S_SS_LOADED);
        lg("quick load: done (%d)", g_ss_loads);
        return;
    }
    g_ss.stack_at = g_ss_ctx.reg[4]; g_ss.stack_n = top - g_ss.stack_at;
    free(g_ss.stack); g_ss.stack = malloc(g_ss.stack_n);
    if (!g_ss.stack || !g_ss.data || !g_ss.mem) { ss_say(S_SS_NOTNOW); lg("quick save: out of memory"); return; }
    ss_unguard();
    memcpy(g_ss.data, G(SS_DATA), SS_DATA_LEN);
    memcpy(g_ss.mem, g_arena, g_ss.memn);
    uint32_t o = 0; for (unsigned i = 0; i < sizeof g_ss_ldr / sizeof *g_ss_ldr; i++) { memcpy(g_ss_ldrsave + o, g_ss_ldr[i].p, g_ss_ldr[i].n); o += g_ss_ldr[i].n; }
    memcpy(g_ss_keys, (const void *)g_scan_down, sizeof g_ss_keys);
    g_ss.ok = 1;
    memcpy(g_ss.stack, (void *)(uintptr_t)g_ss.stack_at, g_ss.stack_n);
    snprintf(g_ss_msg, sizeof g_ss_msg, T(S_SS_SAVED), g_ss_slot + 1); g_ss_msg_t = GetTickCount() | 1;
    if (g_fixed_ok) ss_write();
    QueryPerformanceCounter(&t1);
    lg("quick save: slot %d, %u KB, stack %u bytes, %.1f ms", g_ss_slot + 1, g_ss.memn / 1024, g_ss.stack_n, (t1.QuadPart - t0.QuadPart) * 1000.0 / g_qpf.QuadPart);
    if (getenv("SF2T_PTRSCAN")) ss_ptr_scan();
}
/* UI thread: the message on the picture for a moment */
static void ss_overlay(void)
{
    static DWORD shown; DWORD m = g_ss_msg_t;
    if (g_menu_open) { shown = 0; return; }
    if (m && m != shown) {
        shown = m; memset(g_ovl, 0, sizeof g_ovl);
        int w = text_w(g_ss_msg); ovl_rect((OVL_W - w) / 2 - 8, OVL_H - 62, w + 16, FONT_H + 8, RGBA(0, 0, 0, 170));
        ovl_text((OVL_W - w) / 2, OVL_H - 58, g_ss_msg, RGBA(255, 220, 90, 255)); g_ovl_dirty = 1;
    } else if (m && GetTickCount() - m > 2200) { g_ss_msg_t = 0; shown = 0; memset(g_ovl, 0, sizeof g_ovl); g_ovl_dirty = 1; }
}
