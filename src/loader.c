/*
 * SSF2T loader - carica SF2TURBO.EXE (PE32 Borland DPMI32) in un processo Win32
 * e sostituisce l'hardware DOS con emulazione/HLE.
 *
 * Milestone 1: caricamento, import, VEH per I/O e DPMI, video 13h in finestra GDI,
 *              IRQ0/IRQ1 emulati iniettandoli nel thread di gioco.
 *
 * Indirizzi "VA originali" = quelli dell'analisi (ImageBase 0x100000); G(x) li traduce.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdarg.h>
#include <stdlib.h>

#define ORIG_BASE 0x100000u

/* ------------------------------------------------------------------ log */
static FILE *g_log;
static CRITICAL_SECTION g_logcs;
static void lg(const char *fmt, ...)
{
    va_list ap;
    EnterCriticalSection(&g_logcs);
    va_start(ap, fmt);
    vfprintf(g_log ? g_log : stderr, fmt, ap);
    va_end(ap);
    fputc('\n', g_log ? g_log : stderr);
    fflush(g_log ? g_log : stderr);
    LeaveCriticalSection(&g_logcs);
}

/* ------------------------------------------------------------------ immagine */
static void akuma_bar_frame(void); static void box_tick(void); static void quotes_frame(void); static void shin_frame(void); static void shin_game_tick(void); static void supers_tick(void); static int shin_fireballs(const uint8_t *src, const uint8_t *pal, uint8_t *dst, uint8_t *dpal); static int g_akuma_box = 1;   /* roster.h: Akuma's box on the select screen (ini akuma_casella) */
static void raging_frame(int ticks);
static void cheats_frame(void);
static void raging_game_tick(void);
static volatile int g_rd_black;   /* Raging Demon: frames left of the white screen */
static volatile int g_rd_ten;   /* Raging Demon knock-out: 1 = draw the 天 on the SUPER COMBO FINISH screen, 2 = drawing it */
static void rd_ten_layer(uint8_t *v, const uint8_t *pal); static int rd_rays_on(const uint8_t *pal);
static uint32_t g_pbase[2];   /* player structures (game addresses), read from the HUD code */
/* player n chose his fighter at the select screen (shin.h; cleared at the title). An Akuma nobody chose is the
   game's own secret boss (no continue up to M.Bison): he is left exactly as in the original, without our name,
   super bar, Raging Demon, poses or Shin Akuma. */
static int g_human[2];
/* the game's own mark of a human player (+0x4d, set at the fight's start from the select screen): the secret boss and
   the Akuma of his entrance scene (he takes player 1's place while he finishes the final boss) are the computer's */
#define HUMAN(p) (g_pbase[p] && G8(g_pbase[p] + 0x4d))
/* 1 while the game plays its secret fight (1.6): Akuma's entrance (he finishes M. Bison), then Akuma himself */
#define AK_ENCOUNTER 0x2c8bc0
static int g_ak_fight;                       /* F1 > Cheats: 0 by chance (the game's own), 1 always at the last fight, 2 at the next fight */
static volatile int g_super_fired[2];        /* the game has started this player's Super Combo */
static volatile int g_macro_on[2];           /* the loader is typing a command for this player: his pad waits */
static uint8_t *g_bar_site[2], g_bar_orig[2][6], *g_name_site[2], g_name_orig[2][2];
static void akuma_boss_frame(void);
static void encounter_frame(void);
static int g_akuma_bar;       /* Akuma's super bar and Raging Demon are on */
static void sync_log(void);
static uint8_t *g_base;          /* indirizzo reale dell'immagine */
static uint32_t g_size;
#define G(x)   ((void *)(g_base + ((uint32_t)(x) - ORIG_BASE)))
#define G8(x)  (*(volatile uint8_t  *)G(x))
#define G16(x) (*(volatile uint16_t *)G(x))
#define G32(x) (*(volatile uint32_t *)G(x))
#include "versions.h"
#include "lang.h"
static uint32_t to_orig(uint32_t real) { return real - (uint32_t)g_base + ORIG_BASE; }
static int in_image(uint32_t real) { return real >= (uint32_t)g_base && real < (uint32_t)g_base + g_size; }

/* ------------------------------------------------------------------ stato VGA */
static uint8_t  g_vga[320 * 200];
static uint8_t  g_pal[256 * 3];      /* 6 bit per componente */
static volatile LONG g_pal_dirty = 1;
static uint8_t  g_dac_w, g_dac_r, g_dac_sub_w, g_dac_sub_r;
static int      g_mode = 3;

/* ------------------------------------------------------------------ stato PIT/PIC/IRQ */
static volatile uint32_t g_pit_div = 0;      /* 0 = 65536 */
static uint8_t  g_pit_latch_lo, g_pit_state;

static volatile uint32_t g_irq_vec[256];     /* handler PM installati via DPMI 0205h */
static volatile uint16_t g_irq_sel[256];
static volatile LONG g_pend_irq0;
static HANDLE g_game_thread;
static uint8_t  g_port60, g_pic_mask = 0;

/* coda scancode tastiera */
#define KQ 256
static volatile uint8_t g_kq[KQ];
static volatile LONG g_kq_r, g_kq_w;
static volatile uint8_t g_scan_down[0x200];   /* keys held, as sent to the game (bit 8 = E0 prefix); read by raging.h */
static volatile DWORD g_last_key_ms;   /* when a key last went down (roster.h: the attract demo presses none) */
static void kq_push(uint8_t sc)
{
    static int e0;
    if (sc != 0xe0 && !(sc & 0x80)) g_last_key_ms = GetTickCount();
    if (sc == 0xe0) e0 = 1;
    else { g_scan_down[(sc & 0x7f) | (e0 ? 0x100 : 0)] = !(sc & 0x80); e0 = 0; }
    LONG w = g_kq_w; g_kq[w % KQ] = sc; InterlockedIncrement(&g_kq_w);
}

/* ------------------------------------------------------------------ memoria "DOS" finta (1 MB) */
static uint8_t *g_dosmem;

/* ------------------------------------------------------------------ hook a livello di funzione */
typedef struct {
    uint32_t eflags, edi, esi, ebp, esp, ebx, edx, ecx, eax;
} REGS;
typedef void (__cdecl *hookfn)(REGS *);
static uint8_t *g_thunks; static int g_nthunks;

static void hook(uint32_t orig_va, hookfn fn, const char *name)
{
    {   /* test: SF2T_SKIPHOOK=name,name leaves those game functions unhooked */
        const char *sk = getenv("SF2T_SKIPHOOK"); size_t n = strlen(name);
        for (const char *q = sk; q && (q = strstr(q, name)); q += n)
            if ((q == sk || q[-1] == ',') && (q[n] == ',' || !q[n])) { lg("hook %s skipped", name); return; }
    }
    uint8_t *t = g_thunks + g_nthunks++ * 32, *p = t;
    *p++ = 0x60;                         /* pushad */
    *p++ = 0x9c;                         /* pushfd */
    *p++ = 0x54;                         /* push esp */
    *p++ = 0xe8; *(int32_t *)p = (int32_t)((uint8_t *)fn - (p + 4)); p += 4;
    *p++ = 0x83; *p++ = 0xc4; *p++ = 0x04;   /* add esp,4 */
    *p++ = 0x9d;                         /* popfd */
    *p++ = 0x61;                         /* popad */
    *p++ = 0xc3;                         /* ret */
    uint8_t *f = G(orig_va);
    DWORD old; VirtualProtect(f, 5, PAGE_EXECUTE_READWRITE, &old);
    f[0] = 0xe9; *(int32_t *)(f + 1) = (int32_t)(t - (f + 5));
    lg("hook %-22s 0x%06x -> %p", name, orig_va, fn);
}
static uint32_t arg(REGS *r, int i) { return ((uint32_t *)r->esp)[1 + i]; }

/* ------------------------------------------------------------------ video HLE */
static LARGE_INTEGER g_qpf, g_t0;
static volatile LONG g_frames;
static HANDLE g_vsync_evt;

static void deliver_pending_sync(void);
static volatile LONG g_vif;
static volatile LONG g_in_irq;
/* Consegna gli IRQ in attesa a un punto sicuro (ingresso di una funzione sostituita). Serve perche' i cicli
 * che non toccano porte ne' la pagina dei contatori non riceverebbero mai interrupt: es. il menu OPTIONS. */
static void deliver_pending_safe(void) { if (g_vif && !g_in_irq) deliver_pending_sync(); }

/* Limitatore di frame: alcune schermate (es. OPTIONS) disegnano in un ciclo senza aspettare il retrace;
 * sui PC veloci dell'epoca andavano a velocita' folle (da cui l'opzione FRAME LOCK del gioco).
 * Se il gioco presenta due schermate intere nello stesso frame a 70 Hz, si aspetta il successivo. */
static volatile LONG g_last_present = -1;
static int g_framelimit = 1;
static uint32_t g_cheat_base;     /* game address of the typed "help ive gone mad" code (its switches sit just before it) */
static int g_ch_regen[2], g_ch_grav, g_ch_fullbar;   /* F1 > Cheats */
static int g_akuma_bar_opt = 1;
static int g_rd_spent[2], g_rd_busy[2]; static volatile int g_rd_started[2], g_rd_want[2];   /* Akuma's leftover super started / the Raging Demon asked for it */   /* Raging Demon: bar emptied by it this frame / move in progress */   /* F1 > Cheats: Akuma's super bar and Raging Demon (ini akuma_barra_super) */
static int g_akuma_easy;          /* F1 > Game > Akuma: 1 = holding Back (pad) or Tab completes the secret code */
static int g_akuma_hold[2];       /* set by the pad code each frame: player n holds Back */
static int g_super_easy;          /* F1 > Game > Super characters: 1 = holding Start (pad) or Backspace while selecting */
static int g_super_hold[2];       /* player n holds Start */
static volatile LONG g_menu_open;   /* menu F1 aperto (menu.h): gioco in pausa */
/* closing the window (X, Alt+F4): the game thread saves the high scores and the configuration (keys and
   options changed in the game's menus) the way "Exit to DOS" does, then quits */
static volatile LONG g_close_req;
static volatile LONG g_restart_req;   /* F1 > Restart: like closing, then the loader starts again */
static void restart_spawn(void)
{
    char exe[MAX_PATH]; GetModuleFileNameA(NULL, exe, MAX_PATH);
    char cmd[2048]; snprintf(cmd, sizeof cmd, "%s", GetCommandLineA());   /* the loader's own command line */
    char dir[MAX_PATH]; snprintf(dir, sizeof dir, "%s", exe);
    char *sl = strrchr(dir, '\\'); if (sl) *sl = 0;
    STARTUPINFOA si = { sizeof si }; PROCESS_INFORMATION pi;
    if (CreateProcessA(exe, cmd, NULL, NULL, FALSE, 0, NULL, dir, &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); lg("restart"); }
    else lg("restart failed (%lu)", GetLastError());
}
static void game_close_check(void)
{
    if (!g_close_req || !V || !g_base) return;
    lg("closing: saving high scores and configuration");
    ((void (*)(void))G(V->fn_save_hiscores))();
    ((void (*)(void))G(V->fn_save_config))();
    lg("closed");
    if (g_restart_req) restart_spawn();
    ExitProcess(0);
}
static void present_limit_ex(int always)
{
    game_close_check();
    while (g_menu_open) { Sleep(5); game_close_check(); }
    if (g_framelimit || always) {
        while (g_frames == g_last_present) { deliver_pending_safe(); WaitForSingleObject(g_vsync_evt, 2); }
    }
    deliver_pending_safe();
    g_last_present = g_frames;
}
static void present_limit(void) { present_limit_ex(0); }

/* the game has a new picture in g_vga: the window thread presents it now (not at its next poll, which
   sometimes came before and sometimes after the game's copy: a frame shown twice and the next one skipped) */
static HANDLE g_ready_evt;
static volatile LONG g_ready_seq;
static void supers_game_tick(void);
static void frame_ready(void) { box_tick(); raging_game_tick(); shin_game_tick(); supers_game_tick(); InterlockedIncrement(&g_ready_seq); if (g_ready_evt) SetEvent(g_ready_evt); }   /* game thread */

static void ss_point(int fight), ss_overlay(void), ss_init(void), ss_run_game(void (*entry)(void)); static void *arena_alloc(SIZE_T n); static volatile LONG g_ss_req; static int g_fixed_ok;   /* state.h */
static BOOL WINAPI my_VirtualFree(LPVOID a, SIZE_T n, DWORD t);
static void wide_blit(void); static volatile int g_wide_show;   /* wide.h */
static void __cdecl h_clear_screen(REGS *r) { (void)r; g_wide_show = 0; memset(g_vga, 0, sizeof g_vga); }

static void __cdecl h_blit_full(REGS *r) { present_limit(); g_wide_show = 0; memcpy(g_vga, (void *)arg(r, 0), 64000); G32(V->blit_src) = arg(r, 0); frame_ready(); ss_point(0); }

static void __cdecl h_blit_rect(REGS *r)
{
    g_wide_show = 0;
    uint8_t *src = (uint8_t *)arg(r, 0);
    int x = (int16_t)arg(r, 1), y = (int16_t)arg(r, 2), w = (int16_t)arg(r, 3), h = (int16_t)arg(r, 4);
    G32(V->blit_src) = (uint32_t)src;
    if (w <= 0 || h <= 0) return;
    for (int j = 0; j < h; j++) {
        int off = (y + j) * 320 + x;
        if (off < 0 || off + w > 64000) break;
        memcpy(g_vga + off, src + off, w);
    }
}

static void __cdecl h_blit_scroll(REGS *r)
{
    (void)r;
    if (getenv("SF2T_FIGHTRATE")) {   /* test: pictures per second in fights, and how the game's counters move */
        static LONG n; static DWORD t0; static uint32_t tk0, c0;
        n++;
        if (!t0) { t0 = GetTickCount(); tk0 = G32(0x2dfce0); c0 = G32(0x2dfcec); }
        if (GetTickCount() - t0 >= 1000) {
            lg("FIGHTRATE %ld pictures/s, ticks +%u, counter +%u, frames %ld", n, G32(0x2dfce0) - tk0, G32(0x2dfcec) - c0, (long)g_frames);
            n = 0; t0 = GetTickCount(); tk0 = G32(0x2dfce0); c0 = G32(0x2dfcec);
        }
    }
    /* fights are always paced at 70 Hz: version 1.0 has no other wait in its fight loop, and unpaced it reads
       the controls thousands of times per game tick, so the press of a button is lost (normal attacks fail,
       stage sounds retrigger nonstop) */
    /* When the game itself waited for its timer since the last picture (1.6 at Turbo 1 and 2 does), it is paced
       already: a second wait for the 70 Hz retrace on top made the two beat (65 pictures and game ticks a second
       instead of 75: slower, uneven, inputs felt late). Then only the interrupts are delivered. */
    static uint32_t tick_after;
    uint32_t tk = G32(V->tick_counter);
    if (tk != tick_after && !getenv("SF2T_OLDPACE")) {
        game_close_check();
        while (g_menu_open) { Sleep(5); game_close_check(); }
        deliver_pending_safe();
        g_last_present = g_frames;
    } else present_limit_ex(1);
    tick_after = G32(V->tick_counter);
    uint8_t *src = (uint8_t *)(G32(V->scroll_buf) + 4);
    uint32_t idx = G32(V->scroll_idx);
    src += *(uint32_t *)(G32(V->row_table) + idx * 4);
    src += G32(V->scroll_x) - 0xa0;
    uint32_t ebx = G32(V->scroll_stride);
    ebx = (ebx & 0xffff0000u) | (uint16_t)((uint16_t)ebx - 0x140);
    uint8_t *dst = g_vga;
    for (int row = 0; row < 200; row++) { memcpy(dst, src, 320); dst += 320; src += 320 + ebx; }
    wide_blit();
    frame_ready();
    ss_point(1);
}

static void midi_frame(void);
static void __cdecl h_vsync(REGS *r)
{
    (void)r;
    ss_point(0);
    frame_ready();       /* waiting for the retrace: the frame is complete (screens drawn with blit_rect) */
    game_close_check();
    midi_frame();
    /* aspetta il prossimo "retrace" a 70 Hz, consegnando nel frattempo gli IRQ */
    while (g_menu_open) Sleep(5);     /* menu F1 aperto: gioco in pausa */
    LONG f = g_frames;
    for (;;) {
        deliver_pending_sync();
        if (g_frames != f) break;
        WaitForSingleObject(g_vsync_evt, 2);
    }
}

/* ------------------------------------------------------------------ chiamata di un handler IRQ (termina con iretd) */
static void __attribute__((noinline)) call_iret(uint32_t handler)
{
    __asm__ volatile(
        "pushfl\n\t"
        "pushl %%cs\n\t"
        "call *%0\n\t"
        : : "r"(handler) : "eax", "ecx", "edx", "memory", "cc");
}

/* Trampolini IRQ: l'handler IRQ0 del gioco salva solo EAX e DS (sotto 32RTM ci pensava l'host DPMI),
 * quindi lo si chiama da un trampolino che salva tutti i registri:
 *   pushad; pushfd; push cs; call [g_irq_vec[8+irq]]; popad; iretd */
static uint8_t *g_irq_tramp[2];
static void build_irq_tramps(uint8_t *mem)
{
    for (int i = 0; i < 2; i++) {
        uint8_t *p = g_irq_tramp[i] = mem + i * 32;
        *p++ = 0x60; *p++ = 0x9c; *p++ = 0x0e;
        *p++ = 0xff; *p++ = 0x15; *(uint32_t *)p = (uint32_t)&g_irq_vec[8 + i]; p += 4;
        *p++ = 0x61; *p++ = 0xcf;
    }
}

static void run_irq(int irq)
{
    uint32_t h = (uint32_t)g_irq_tramp[irq];
    if (!g_irq_vec[8 + irq]) return;
    InterlockedExchange(&g_in_irq, 1);
    LONG saved = g_vif; g_vif = 0;
    call_iret(h);
    g_vif = saved ? 1 : g_vif;
    InterlockedExchange(&g_in_irq, 0);
}

static void deliver_pending_sync(void)
{
    while (g_pend_irq0 > 0) { InterlockedDecrement(&g_pend_irq0); run_irq(0); }
    while (g_kq_r != g_kq_w) {
        g_port60 = g_kq[g_kq_r % KQ];
        InterlockedIncrement(&g_kq_r);
        run_irq(1);
    }
}

/* ------------------------------------------------------------------ thread timer: PIT + iniezione IRQ nel thread di gioco */

static int g_noinject;
static double g_turbo = 1;
static DWORD WINAPI timer_thread(LPVOID p)
{
    g_noinject = getenv("SF2T_NOINJECT") != NULL;
    (void)p;
    LARGE_INTEGER now, next; QueryPerformanceCounter(&next);
    double frame_acc = 0;
    timeBeginPeriod(1);
    for (;;) {
        uint32_t div = g_pit_div ? g_pit_div : 65536;
        double hz = 1193182.0 / div;
        { static double turbo = -1; if (turbo < 0) { const char *e = getenv("SF2T_TURBO"); turbo = e ? atof(e) : 1; if (turbo < 1) turbo = 1; }
          hz *= turbo; g_turbo = turbo; }   /* test: the whole game n times faster */
        LONGLONG step = (LONGLONG)(g_qpf.QuadPart / hz);
        next.QuadPart += step;
        for (;;) {
            QueryPerformanceCounter(&now);
            LONGLONG left = next.QuadPart - now.QuadPart;
            if (left <= 0) break;
            if (left > g_qpf.QuadPart / 1000) Sleep(1); else SwitchToThread();
        }
        if (now.QuadPart - next.QuadPart > g_qpf.QuadPart / 4) next = now; /* troppo indietro: risincronizza */
        if (g_irq_vec[8] && !g_menu_open) InterlockedIncrement(&g_pend_irq0);   /* menu aperto: tempo fermo */
        /* retrace a 70 Hz */
        frame_acc += 70.0 * g_turbo / hz;
        while (frame_acc >= 1.0) { frame_acc -= 1.0; InterlockedIncrement(&g_frames); SetEvent(g_vsync_evt); }

        /* IRQ in attesa e il gioco non passa da un punto sicuro (es. ciclo di attesa sui contatori):
         * si arma la pagina dei contatori IRQ (0x2df000) come PAGE_GUARD. Il prossimo accesso del gioco
         * genera un'eccezione sincrona nel suo thread e il VEH consegna l'interrupt li'. Niente SuspendThread. */
        if (getenv("SF2T_DEBUG")) {
            static LONGLONG lastdbg; LARGE_INTEGER t; QueryPerformanceCounter(&t);
            if (t.QuadPart - lastdbg > g_qpf.QuadPart) { lastdbg = t.QuadPart;
                lg("DBG vif=%ld in_irq=%ld pend0=%ld kq=%ld ticks=%u frames=%ld exc=%ld", (long)g_vif, (long)g_in_irq, (long)g_pend_irq0,
                   (long)(g_kq_w - g_kq_r), G32(V->tick_counter), (long)g_frames, 0L); }
        }
        if (!g_noinject && (g_pend_irq0 > 0 || g_kq_r != g_kq_w)) {
            DWORD old;
            VirtualProtect(G(V->tick_counter & ~0xfffu), 0x1000, PAGE_READWRITE | PAGE_GUARD, &old);
        }
    }
    return 0;
}

void save_bmp(const char *path);
static volatile LONG g_exc_count;
static HWND g_hwnd;
#include "gamepad.h"
/* ------------------------------------------------------------------ finestra */
/* Akuma shortcut: while the player holds Back (or Tab on the keyboard) with the cursor on Ryu, the game's own
   code state is set to "complete" (step 9, timer inside the window the game checks), so Jab then selects Akuma
   exactly as if the code had been entered. Steps 0-9 only exist on the player select screen. */
static void akuma_shortcut(void)
{
    if (!g_akuma_easy || !V || !g_base) return;
    int tab = GetForegroundWindow() == g_hwnd && (GetAsyncKeyState(VK_TAB) & 0x8000);
    for (int p = 0; p < 2; p++) {
        if (!(g_akuma_hold[p] || tab)) continue;
        uint32_t step = V->akuma_step + 2 * p, timer = V->akuma_timer + 2 * p;
        if (G32(V->select_cursor + 4 * p) != 0 || G16(step) > 9) continue;
        G16(step) = 9; G16(timer) = 0x500;
    }
}
/* Super shortcut: right after a selection the game listens for the Super code (Jab, 4 directions, Jab, about
   one second). While the player holds Start (or Backspace), the code for the character under the cursor is put in
   the game's own buffer, read from the game's own table: the game then checks it and picks the Super version,
   with its voice sample, exactly as if the code had been typed. */
static void super_shortcut(void)
{
    if (!g_super_easy || !V || !g_base) return;
    int bs = GetForegroundWindow() == g_hwnd && (GetAsyncKeyState(VK_BACK) & 0x8000);
    for (int p = 0; p < 2; p++) {
        if (!(g_super_hold[p] || bs)) continue;
        uint32_t cnt = V->super_count + 2 * p, buf = V->super_count + 0xc + 0xc * p;
        uint32_t ch = G32(V->select_cursor + 4 * p);
        uint16_t n = G16(cnt);
        if (ch > 15 || n == 0 || n == 7 || G16(V->colour + 2 * p) >= 8) continue;
        for (int i = 0; i < 5; i++) G16(buf + 2 + 2 * i) = G8(V->super_table + 5 * ch + i);
        G16(buf + 12) = 0x10;
        G16(cnt) = 7;
        static int nlog; if (nlog++ < 8) lg("Super shortcut: player %d, character %u", p + 1, ch);
    }
}
static int g_scale = 3;
static volatile LONG g_quit;
static int g_sfx_gain;          /* definito in sfx.h */
static char g_base_dir[MAX_PATH];
static volatile int g_credits;   /* cdaudio.h: the ending's staff roll is on (track 45 -> 46) */
#include "video_d3d.h"
#include "wide.h"
#include "artwork.h"
#include "ex_logo.h"
#include "panels.h"
static void rumble_poll(void);   /* training.h */
static void rumble_stop(void);
#include "menu.h"
#include "padcal.h"
#include "menu_hd.h"
#include "midi.h"

static char g_base_dir[MAX_PATH];   /* folder of ssf2t.exe: everything is relative to it */

/* F1 > Game > Skip logos: the GameTek and Eurocom films at start are not played (the game calls this
   function only for them; it returns nothing) */
static uint32_t g_fmv_open, g_fmv_close;   /* the film's own setup / cleanup calls (screen buffer) */
static void fmv_find_calls(void)
{
    /* inside the film function: the first call (allocates the screen buffer the caller then uses) and the
       last call before the epilogue (frees it); read from the game code, the same in every build */
    uint32_t f = V->fn_play_fmv;
    for (uint32_t o = 6; o < 0x30; o++) if (G8(f + o) == 0xe8) { g_fmv_open = f + o + 5 + G32(f + o + 1); break; }
    for (uint32_t o = 0x40; o < 0x140; o++)
        if (G8(f + o) == 0xe8 && G8(f + o + 5) == 0x5f && G8(f + o + 6) == 0x5e && G8(f + o + 7) == 0x5b && G8(f + o + 8) == 0x5d && G8(f + o + 9) == 0xc3) {
            g_fmv_close = f + o + 5 + G32(f + o + 1); break;
        }
    lg("logos: film setup 0x%x, cleanup 0x%x", g_fmv_open, g_fmv_close);
}
static void __cdecl h_skip_fmv(REGS *r)
{
    /* what the film leaves behind, without the film: the screen buffer allocated and freed (the caller
       reuses the pointer), and the tick counter recorded where the game's frame clamp compares it
       (counter + 0xc; without it the clamp keeps pulling the counter back and the game waits for ever) */
    if (g_fmv_open && g_fmv_close) { ((void (*)(void))G(g_fmv_open))(); ((void (*)(void))G(g_fmv_close))(); }
    G32(V->tick_counter + 0xc) = G32(V->tick_counter);
    lg("logo skipped: %s", (const char *)arg(r, 0));
}

static void screenshot(void)
{
    char nm[MAX_PATH]; SYSTEMTIME t; GetLocalTime(&t);
    snprintf(nm, MAX_PATH, "%s\\screenshots", g_base_dir); CreateDirectoryA(nm, NULL);
    snprintf(nm, MAX_PATH, "%s\\screenshots\\ssf2t_%04d%02d%02d_%02d%02d%02d.bmp", g_base_dir, t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    if (g_d3d_ok) d3d_capture(nm); else save_bmp(nm);
    lg("screenshot: %s", nm);
}

static uint8_t sc_from_lparam(LPARAM lp, int *ext) { *ext = (lp >> 24) & 1; return (lp >> 16) & 0x7f; }

static LRESULT CALLBACK wndproc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    switch (m) {
    case WM_DEVICECHANGE: g_di_rescan = 1; break;
    case WM_APP + 3: if (g_menu_open) { char m[160]; strcpy(m, g_menu_msg); menu_build(); strcpy(g_menu_msg, m); menu_draw(); } return 0;
    case WM_CLOSE:
        lg("window closed"); rumble_stop();
        if (V && g_base && !g_close_req) { g_close_req = 1; SetTimer(h, 77, 2000, NULL); return 0; }   /* the game thread saves and exits */
        g_quit = 1; ExitProcess(0);
    case WM_TIMER: if (w == 77) { lg("closing: the game did not answer, quitting without saving"); if (g_restart_req) restart_spawn(); ExitProcess(0); } break;
    case WM_KEYDOWN: case WM_SYSKEYDOWN: case WM_KEYUP: case WM_SYSKEYUP: {
        int isdown = (m == WM_KEYDOWN || m == WM_SYSKEYDOWN);
        if (isdown && w == VK_F1 && !(l & 0x40000000)) { menu_set_open(!g_menu_open); return 0; }
        if (isdown && (w == VK_F5 || w == VK_F6 || w == VK_F8) && !(l & 0x40000000) && !g_menu_open) { InterlockedExchange(&g_ss_req, w == VK_F5 ? 1 : w == VK_F6 ? 3 : 2); return 0; }
        if (isdown && w == VK_F12 && !(l & 0x40000000)) { screenshot(); return 0; }
        if (m == WM_SYSKEYDOWN && w == VK_RETURN && !(l & 0x40000000)) { set_fullscreen(!g_fullscreen); cfg_save(); return 0; }
        if (m == WM_SYSKEYDOWN && w == VK_F4) { PostMessageA(h, WM_CLOSE, 0, 0); return 0; }
        if (w == VK_F1 || w == VK_F12 || w == VK_F5 || w == VK_F6 || w == VK_F8) return 0;
        if (g_menu_open) { if (isdown) menu_vk((int)w); return 0; }
        if (w == VK_PAUSE) return 0;   /* not passed on: sending the game its pause code broke version 1.0's controls */
        int ext; uint8_t sc = sc_from_lparam(l, &ext);
        int up = (m == WM_KEYUP || m == WM_SYSKEYUP);
        if ((m == WM_KEYDOWN || m == WM_SYSKEYDOWN) && (l & 0x40000000)) return 0;   /* autorepeat: il gioco legge lo stato */
        if (ext) kq_push(0xe0);
        kq_push(sc | (up ? 0x80 : 0));
        return 0;
    }
    /* Alt+letter would reach DefWindowProc as a menu shortcut and Windows would ding: the game reads Alt itself */
    case WM_SYSCHAR: case WM_CHAR: return 0;
    case WM_MENUCHAR: return MAKELRESULT(0, MNC_CLOSE);
    case WM_SYSCOMMAND: if ((w & 0xfff0) == SC_KEYMENU) return 0; break;
    case WM_PAINT: { PAINTSTRUCT ps; BeginPaint(h, &ps); EndPaint(h, &ps); return 0; }
    }
    return DefWindowProcA(h, m, w, l);
}

static DWORD WINAPI ui_thread(LPVOID p)
{
    (void)p;
    WNDCLASSA wc = {0};
    wc.lpfnWndProc = wndproc; wc.hInstance = GetModuleHandleA(NULL);
    wc.lpszClassName = "SSF2T"; wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIconA(wc.hInstance, MAKEINTRESOURCEA(1));
    wc.hbrBackground = GetStockObject(BLACK_BRUSH);
    RegisterClassA(&wc);
    cfg_load();
    RECT rc = {0, 0, 320 * g_scale, 240 * g_scale};   /* 4:3 */
    AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE);
    g_hwnd = CreateWindowA("SSF2T", "Super Street Fighter II Turbo - loader", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                           CW_USEDEFAULT, CW_USEDEFAULT, rc.right - rc.left, rc.bottom - rc.top, NULL, NULL, wc.hInstance, NULL);
    struct { BITMAPINFOHEADER h; RGBQUAD c[256]; } bmi = {0};
    bmi.h.biSize = sizeof bmi.h; bmi.h.biWidth = 320; bmi.h.biHeight = -200; bmi.h.biPlanes = 1;
    bmi.h.biBitCount = 8; bmi.h.biCompression = BI_RGB; bmi.h.biClrUsed = 256;
    LONG last = -1;
    pad_init();
    g_d3d_ok = d3d_init(g_hwnd);
    art_load();
    if (g_fullscreen) set_fullscreen(1);
    int final_shots = getenv("SF2T_SHOTFINAL") != NULL;
    static uint32_t comp[640 * 400];   /* GDI: immagine + menu composti */
    /* opzioni di test: SF2T_SHOT=n salva uno screenshot ogni n frame, SF2T_EXIT=s esce dopo s secondi */
    int shot_every = getenv("SF2T_SHOT") ? atoi(getenv("SF2T_SHOT")) : 0;
    int exit_after = getenv("SF2T_EXIT") ? atoi(getenv("SF2T_EXIT")) : 0;
    for (;;) {
        MSG msg;
        {   /* test: SF2T_MEMDUMP=frame,frame,... writes the game's data area (0x210000-0x2f0000) to memdump_<frame>.bin */
            static const char *md; static int md_init; if (!md_init) { md = getenv("SF2T_MEMDUMP"); md_init = 1; }
            if (md && last >= 0) for (const char *q = md; *q; ) {
                long f = strtol(q, (char **)&q, 10); if (*q == ',') q++;
                if (f > last && f <= g_frames) {
                    char nm[64]; sprintf(nm, "memdump_%05ld.bin", f); FILE *o = fopen(nm, "wb");
                    if (o) { if (getenv("SF2T_MEMDUMPALL")) fwrite(G(0x110000), 1, 0x1e0000, o); else fwrite(G(0x210000), 1, 0xf0000, o); fclose(o); }
                }
                if (!f) break;
            }
        }
        {   /* test: SF2T_DUMPFIRE=n dumps the data area (memdump_fire_<frame>.bin) the first n times many projectile
               colours (224-233) are on screen, at least 20 frames apart */
            static int left = -1; static LONG lastd = -100;
            if (left < 0) left = getenv("SF2T_DUMPFIRE") ? atoi(getenv("SF2T_DUMPFIRE")) : 0;
            if (left > 0 && g_frames - lastd > 20 && V && g_base && g_pbase[0] && G8(g_pbase[0] + 0x4f) == 0x10 && G16(g_pbase[0] + 0xd1) > 0 && G8(g_pbase[0] + 0xbc)) {
                int cnt = 0; for (int k = 40 * 320; k < 190 * 320; k++) if (g_vga[k] >= 224 && g_vga[k] <= 233) cnt++;
                if (cnt > 300) {
                    char nm[64]; sprintf(nm, "memdump_fire_%05ld.bin", (long)g_frames); FILE *o = fopen(nm, "wb");
                    if (o) { fwrite(G(0x210000), 1, 0xf0000, o); fclose(o); }
                    { char sn[64]; sprintf(sn, "fire_%05ld.bmp", (long)g_frames); save_bmp(sn); }
                    lg("DUMPFIRE f%ld (%d pixels), base %p", (long)g_frames, cnt, (void *)g_base);
                    left--; lastd = g_frames;
                }
            }
        }
        if (shot_every && g_frames / shot_every != last / shot_every && last >= 0) {
            char nm[64]; sprintf(nm, "shot_%05ld.bmp", (long)g_frames); save_bmp(nm);
            if (g_frames % 10 == 0) sync_log();
        }
        {   /* test: SF2T_CLOSEAT=frame closes the window like the X button */
            static long ca = -2; if (ca == -2) { const char *e = getenv("SF2T_CLOSEAT"); ca = e ? atol(e) : -1; }
            if (ca > 0 && g_frames >= ca) { ca = -1; PostMessageA(g_hwnd, WM_CLOSE, 0, 0); }
        }
        {   /* test: SF2T_WATCH=addr,addr,... logs every change of those game bytes, with the frame */
            static uint32_t wa[16]; static int wn = -1; static int wv[16];
            if (wn < 0) { wn = 0; const char *e = getenv("SF2T_WATCH");
                while (e && *e && wn < 16) { char *q; wa[wn] = strtoul(e, &q, 16); wv[wn++] = -1; if (q == e) break; e = *q == ',' ? q + 1 : q; } }
            if (V && g_base) for (int i = 0; i < wn; i++) { int v = G8(wa[i]); if (v != wv[i]) { wv[i] = v; lg("WATCH f%ld %06x=%02x", (long)g_frames, wa[i], v); } }
        }
        {   /* test: SF2T_POKE=frame:addr:word,... writes a game word at that frame */
            static long pf[32]; static uint32_t pa[32], pv[32]; static int pn = -1, pi;
            if (pn < 0) { pn = 0; const char *e = getenv("SF2T_POKE");
                while (e && *e && pn < 32) { char *q; pf[pn] = strtol(e, &q, 10); if (*q != ':') break; pa[pn] = strtoul(q + 1, &q, 16); if (*q != ':') break;
                    pv[pn++] = strtoul(q + 1, &q, 16); e = *q == ',' ? q + 1 : q; } }
            while (V && g_base && pi < pn && g_frames >= pf[pi]) { G16(pa[pi]) = (uint16_t)pv[pi]; lg("POKE f%ld %06x=%04x", (long)g_frames, pa[pi], pv[pi]); pi++; }
        }
        {   /* test: SF2T_RAWSC=frame:byte,... pushes raw keyboard bytes (no automatic release) */
            static long rf[64]; static int rb[64], rn = -1, ri;
            if (rn < 0) { rn = 0; const char *e = getenv("SF2T_RAWSC");
                while (e && *e && rn < 64) { char *q; rf[rn] = strtol(e, &q, 10); if (*q != ':') break; rb[rn++] = (int)strtol(q + 1, &q, 16); e = *q == ',' ? q + 1 : q; } }
            while (ri < rn && g_frames >= rf[ri]) kq_push((uint8_t)rb[ri++]);
        }
        /* test: SF2T_AUTOKEY=frame:scancode,... preme e rilascia un tasto (scancode set 1, esadecimale) */
        {
            static long ak_f[64]; static int ak_sc[64], ak_n = -1, ak_i;
            if (ak_n < 0) {
                ak_n = 0;
                const char *e = getenv("SF2T_AUTOKEY");
                while (e && *e && ak_n < 64) {
                    char *q; ak_f[ak_n] = strtol(e, &q, 10);
                    if (*q != ':') break;
                    ak_sc[ak_n++] = (int)strtol(q + 1, &q, 16);
                    e = (*q == ',') ? q + 1 : q;
                }
            }
            while (ak_i < ak_n && g_frames >= ak_f[ak_i]) {
                kq_push(ak_sc[ak_i]); kq_push(ak_sc[ak_i] | 0x80);
                lg("AUTOKEY frame %ld: scancode 0x%02x", (long)g_frames, ak_sc[ak_i]); ak_i++;
            }
        }
        if (exit_after && g_frames > exit_after * 70) { lg("SF2T_EXIT: uscita dopo %d s (frame %ld, eccezioni %ld)", exit_after, (long)g_frames, (long)g_exc_count); save_bmp("ultimo_frame.bmp"); ExitProcess(0); }
        while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageA(&msg); }
        /* test: SF2T_AUTOVK=frame:vk,... simula tasti alla finestra (es. F1 = 70, frecce 26/28/25/27, Invio 0d) */
        {
            static long av_f[64]; static int av_vk[64], av_n = -1, av_i;
            if (av_n < 0) {
                av_n = 0; const char *e = getenv("SF2T_AUTOVK");
                while (e && *e && av_n < 64) {
                    char *q; av_f[av_n] = strtol(e, &q, 10); if (*q != ':') break;
                    av_vk[av_n++] = (int)strtol(q + 1, &q, 16); e = (*q == ',') ? q + 1 : q;
                }
            }
            while (av_i < av_n && g_frames >= av_f[av_i]) {
                PostMessageA(g_hwnd, WM_KEYDOWN, av_vk[av_i], 1); PostMessageA(g_hwnd, WM_KEYUP, av_vk[av_i], 0xC0000001);
                lg("AUTOVK frame %ld: vk 0x%02x", (long)g_frames, av_vk[av_i]); av_i++;
            }
        }
        LONG f = g_frames;
        if (g_d3d_ok) {
            /* a new picture from the game (once per 70 Hz tick), the menu, or a tick without any picture
               (palette-only screens) */
            static LONG last_seq, last_shown;
            LONG seq = g_ready_seq;
            int ready = seq != last_seq && f != last_shown;
            if (ready || g_ovl_dirty || f - last_shown >= 2) {
                int newf = f != last; last = f;
                last_seq = seq; last_shown = f;
                if (g_rd_ten && g_rd_black <= 0 && rd_rays_on(g_pal)) {   /* Raging Demon knock-out: 天 behind the fighters */
                    static uint8_t kv[320 * 200];
                    memcpy(kv, g_vga, sizeof kv); rd_ten_layer(kv, g_pal); g_rd_ten = 2;
                    present_any(kv, g_pal, 0);
                } else {
                if (g_rd_ten == 2) g_rd_ten = 0;   /* the screen is over */
                if (g_rd_black > 0) {   /* Raging Demon: white screen with hit sparks */
                    static uint8_t bv[320 * 200], bp[768];
                    /* as on the Dreamcast: white, with cyan sparks and the odd black one */
                    memset(bv, 0, sizeof bv); memset(bp, 0, sizeof bp);
                    bp[0] = 63; bp[1] = 63; bp[2] = 63; bp[3] = 0; bp[4] = 52; bp[5] = 50; bp[6] = 20; bp[7] = 60; bp[8] = 58; bp[9] = 0; bp[10] = 0; bp[11] = 0;
                    for (int n = 0; n < 3; n++) {
                        unsigned r = (unsigned)(g_rd_black * 7919 + n * 104729) * 2654435761u;
                        int cx = 120 + (r >> 8) % 90, cy = 70 + (r >> 16) % 70, sz = 3 + (r >> 24) % 5;
                        for (int a = -sz; a <= sz; a++) {
                            int pts[4][2] = { { cx + a, cy }, { cx, cy + a }, { cx + a, cy + a }, { cx + a, cy - a } };
                            for (int q = 0; q < 4; q++) if (pts[q][0] >= 0 && pts[q][0] < 320 && pts[q][1] >= 0 && pts[q][1] < 200)
                                bv[pts[q][1] * 320 + pts[q][0]] = (uint8_t)(n == 2 && (g_rd_black & 8) ? 3 : (a == 0 ? 2 : 1));
                        }
                    }
                    present_any(bv, bp, 1);
                } else
                {
                    static uint8_t sv[320 * 200], sp[768];
                    if (shin_fireballs(g_vga, g_pal, sv, sp)) present_any(sv, sp, 0);   /* Shin Akuma's purple fireballs */
                    else if (ex_logo(g_vga, sv)) present_any(sv, g_pal, 0);
                    else present_any(g_vga, g_pal, 0);
                }
                }
                if (getenv("SF2T_PRESENTLOG")) {   /* test: presents per second and frames skipped */
                    static LONG cnt, skipped, prevf; static DWORD t0; cnt++; if (prevf && f - prevf > 1) skipped += f - prevf - 1; prevf = f;
                    if (!t0) t0 = GetTickCount();
                    if (GetTickCount() - t0 >= 2000) { lg("present: %ld in 2 s, %ld ticks without a picture", cnt, skipped); cnt = skipped = 0; t0 = GetTickCount(); }
                }
                {   /* test: SF2T_FINALAT=frame,frame,... captures the final picture once at (or just after) each frame */
                    static const char *fa; static int fa_init; static long fa_last = -1;
                    if (!fa_init) { fa = getenv("SF2T_FINALAT"); fa_init = 1; }
                    if (fa && newf) for (const char *q = fa; *q; ) { long t = strtol(q, (char **)&q, 10); if (*q == ',') q++;
                        if (t > fa_last && t <= f) { char nm[64]; sprintf(nm, "final_%05ld.bmp", t); d3d_capture(nm); }
                        if (!t) break; }
                    if (newf) fa_last = f;
                }
                if (final_shots && shot_every && newf && f % shot_every == 0) { char nm[64]; sprintf(nm, "final_%05ld.bmp", (long)f); d3d_capture(nm); }
            }
        } else if (f != last) {
            last = f;
            for (int i = 0; i < 256; i++) {
                bmi.c[i].rgbRed   = (g_pal[i * 3 + 0] & 63) * 255 / 63;
                bmi.c[i].rgbGreen = (g_pal[i * 3 + 1] & 63) * 255 / 63;
                bmi.c[i].rgbBlue  = (g_pal[i * 3 + 2] & 63) * 255 / 63;
            }
            RECT cr; GetClientRect(g_hwnd, &cr);
            int vx, vy, vw, vh; view_rect(cr.right, cr.bottom, g_vid.scale, &vx, &vy, &vw, &vh);
            HDC dc = GetDC(g_hwnd);
            SetStretchBltMode(dc, COLORONCOLOR);
            if (vx > 0) { RECT a = {0, 0, vx, cr.bottom}, b = {vx + vw, 0, cr.right, cr.bottom}; FillRect(dc, &a, GetStockObject(BLACK_BRUSH)); FillRect(dc, &b, GetStockObject(BLACK_BRUSH)); }
            if (vy > 0) { RECT a = {0, 0, cr.right, vy}, b = {0, vy + vh, cr.right, cr.bottom}; FillRect(dc, &a, GetStockObject(BLACK_BRUSH)); FillRect(dc, &b, GetStockObject(BLACK_BRUSH)); }
            if (g_menu_open) {   /* GDI: compone immagine 2x + menu */
                for (int y = 0; y < 400; y++) for (int x = 0; x < 640; x++) {
                    RGBQUAD c = bmi.c[g_vga[(y / 2) * 320 + x / 2]];
                    uint32_t o = g_ovl[y * 640 + x], a = o >> 24;
                    uint32_t r = (c.rgbRed * (255 - a) + (o & 255) * a) / 255, g = (c.rgbGreen * (255 - a) + ((o >> 8) & 255) * a) / 255,
                             b = (c.rgbBlue * (255 - a) + ((o >> 16) & 255) * a) / 255;
                    comp[y * 640 + x] = b | (g << 8) | (r << 16);
                }
                BITMAPINFOHEADER h32 = { sizeof h32, 640, -400, 1, 32, BI_RGB, 0, 0, 0, 0, 0 };
                StretchDIBits(dc, vx, vy, vw, vh, 0, 0, 640, 400, comp, (BITMAPINFO *)&h32, DIB_RGB_COLORS, SRCCOPY);
            } else
                StretchDIBits(dc, vx, vy, vw, vh, 0, 0, 320, 200, g_vga, (BITMAPINFO *)&bmi, DIB_RGB_COLORS, SRCCOPY);
            ReleaseDC(g_hwnd, dc);
        }
        pad_poll(); rumble_poll(); ss_overlay();
        akuma_shortcut();
        akuma_bar_frame();
        quotes_frame();
        shin_frame();
        supers_tick();
        cheats_frame();
        akuma_boss_frame();
        encounter_frame();
        super_shortcut();
        MsgWaitForMultipleObjects(g_ready_evt ? 1 : 0, &g_ready_evt, FALSE, 5, QS_ALLINPUT);
    }
    return 0;
}

/* screenshot su richiesta (F12) e automatica per i test */
void save_bmp(const char *path)
{
    FILE *f = fopen(path, "wb"); if (!f) return;
    uint32_t pal[256];
    for (int i = 0; i < 256; i++)
        pal[i] = ((g_pal[i*3+2]&63)*255/63) | (((g_pal[i*3+1]&63)*255/63) << 8) | (((g_pal[i*3]&63)*255/63) << 16);
    BITMAPFILEHEADER fh = {0}; BITMAPINFOHEADER ih = {0};
    fh.bfType = 0x4d42; fh.bfOffBits = sizeof fh + sizeof ih + 1024; fh.bfSize = fh.bfOffBits + 64000;
    ih.biSize = sizeof ih; ih.biWidth = 320; ih.biHeight = -200; ih.biPlanes = 1; ih.biBitCount = 8; ih.biClrUsed = 256;
    fwrite(&fh, sizeof fh, 1, f); fwrite(&ih, sizeof ih, 1, f); fwrite(pal, 1024, 1, f); fwrite(g_vga, 64000, 1, f);
    fclose(f);
}

/* ------------------------------------------------------------------ porte I/O */
static int g_port_logged[0x10000 / 8 * 0 + 1];
static uint8_t g_seen_in[0x10000 / 8], g_seen_out[0x10000 / 8];

static uint32_t g_cur_eip;   /* EIP (originale) dell'istruzione emulata, per i log */
static uint32_t port_in(uint16_t port, int size)
{
    uint32_t v = 0xffffffffu;
    switch (port) {
    case 0x3da: { static int t; t ^= 1; v = t ? 0x09 : 0x00; break; }  /* retrace alternato */
    case 0x3c9: v = g_pal[g_dac_r * 3 + g_dac_sub_r]; if (++g_dac_sub_r == 3) { g_dac_sub_r = 0; g_dac_r++; } break;
    case 0x3c7: v = 0; break;
    case 0x60: v = g_port60; break;
    case 0x61: v = 0x00; break;
    case 0x21: v = g_pic_mask; break;
    case 0x201: v = 0xf0; break;   /* nessun joystick: assi gia' a 0, pulsanti non premuti */
    }
    if (!(g_seen_in[port >> 3] & (1 << (port & 7)))) { g_seen_in[port >> 3] |= 1 << (port & 7); lg("IN  porta 0x%03x (size %d) -> 0x%x  [prima volta, da 0x%06x]", port, size, v, g_cur_eip); }
    return size == 1 ? (v & 0xff) : size == 2 ? (v & 0xffff) : v;
}

static void port_out(uint16_t port, uint32_t v, int size)
{
    (void)g_port_logged;
    switch (port) {
    case 0x3c8: g_dac_w = (uint8_t)v; g_dac_sub_w = 0; if (size == 2) goto dac_data_hi; return;
    case 0x3c7: g_dac_r = (uint8_t)v; g_dac_sub_r = 0; return;
    case 0x3c9:
        g_pal[g_dac_w * 3 + g_dac_sub_w] = (uint8_t)v & 63;
        if (++g_dac_sub_w == 3) { g_dac_sub_w = 0; g_dac_w++; }
        g_pal_dirty = 1;
        return;
    case 0x43: g_pit_state = 0; return;
    case 0x40:
        if (g_pit_state == 0) { g_pit_latch_lo = (uint8_t)v; g_pit_state = 1; }
        else { g_pit_div = g_pit_latch_lo | ((v & 0xff) << 8); g_pit_state = 0;
               lg("PIT: divisore %u -> %.2f Hz", g_pit_div, 1193182.0 / (g_pit_div ? g_pit_div : 65536)); }
        return;
    case 0x21: g_pic_mask = (uint8_t)v; return;
    case 0x20: case 0x61: return;
    }
    if (!(g_seen_out[port >> 3] & (1 << (port & 7)))) { g_seen_out[port >> 3] |= 1 << (port & 7); lg("OUT porta 0x%03x <- 0x%x (size %d)  [prima volta, da 0x%06x]", port, v, size, g_cur_eip); }
    return;
dac_data_hi:
    port_out(0x3c9, (v >> 8) & 0xff, 1);
}

/* ------------------------------------------------------------------ DPMI / interrupt software */
#define CF(c,on) do { if (on) (c)->EFlags |= 1; else (c)->EFlags &= ~1u; } while (0)
static uint8_t *g_dummy_iret;  /* vettori "vecchi" restituiti dalla 0204h */

static void set_mode(int mode)
{
    g_mode = mode & 0x7f;
    if (!(mode & 0x80)) memset(g_vga, 0, sizeof g_vga);
    lg("INT 10h: modo video 0x%02x", mode);
}

static int int10(CONTEXT *c)
{
    uint8_t ah = (c->Eax >> 8) & 0xff;
    if (ah == 0x00) { set_mode(c->Eax & 0xff); return 1; }
    if (ah == 0x0f) { c->Eax = (c->Eax & 0xffff0000u) | (40 << 8) | g_mode; return 1; }
    lg("INT 10h AX=%04x non gestito", c->Eax & 0xffff);
    return 1;
}

/* MSCDEX (INT 2Fh, AH=15h) chiamato in real mode tramite DPMI 0300h.
 * rm[] = struttura DPMI: 0 EDI,1 ESI,2 EBP,3 -,4 EBX,5 EDX,6 ECX,7 EAX, poi flags/segmenti a word */
static char g_cd_letter = 'Q';
static char g_cd_dir[MAX_PATH];
static void mscdex_rm(uint32_t *rm)
{
    uint16_t ax = rm[7] & 0xffff;
    uint16_t *flags = (uint16_t *)&rm[8];
    switch (ax) {
    case 0x1500:   /* installazione: BX = numero unita', CX = prima unita' (0 = A:) */
        rm[4] = (rm[4] & 0xffff0000u) | (g_cd_dir[0] ? 1 : 0);
        rm[6] = (rm[6] & 0xffff0000u) | (uint16_t)(g_cd_letter - 'A');
        lg("MSCDEX 1500h: %d unita', lettera %c:", g_cd_dir[0] ? 1 : 0, g_cd_letter);
        break;
    case 0x150b:   /* verifica unita': AX!=0 se CD, BX=ADADh */
        rm[7] = (rm[7] & 0xffff0000u) | (((rm[6] & 0xffff) == (uint16_t)(g_cd_letter - 'A')) ? 0x5ad4 : 0);
        rm[4] = (rm[4] & 0xffff0000u) | 0xadad;
        break;
    case 0x150c:   /* versione 2.23 */
        rm[4] = (rm[4] & 0xffff0000u) | 0x0217;
        break;
    default:
        lg("MSCDEX %04xh non gestita (ES:BX=%04x:%04x)", ax, ((uint16_t *)&rm[8])[1], rm[4] & 0xffff);
        *flags |= 1;
        break;
    }
}

static int dpmi(CONTEXT *c)
{
    uint16_t ax = c->Eax & 0xffff;
    uint8_t bl = c->Ebx & 0xff;
    switch (ax) {
    case 0x0002:   /* segmento real-mode -> selettore (solo A000h, gestito via hook video) */
        lg("DPMI 0002h seg=%04x -> selettore finto", c->Ebx & 0xffff);
        c->Eax = (c->Eax & 0xffff0000u) | (c->SegDs & 0xffff); CF(c, 0); return 1;
    case 0x0204:
        c->Ecx = (c->Ecx & 0xffff0000u) | (c->SegCs & 0xffff);
        c->Edx = g_irq_vec[bl] ? g_irq_vec[bl] : (uint32_t)g_dummy_iret; CF(c, 0); return 1;
    case 0x0205:
        g_irq_vec[bl] = c->Edx; g_irq_sel[bl] = c->Ecx & 0xffff;
        if (c->Edx == (uint32_t)g_dummy_iret) g_irq_vec[bl] = 0;
        lg("DPMI 0205h: INT %02xh -> 0x%06x", bl, g_irq_vec[bl] ? to_orig(c->Edx) : 0); CF(c, 0); return 1;
    case 0x0001:   /* libera descrittore LDT */
        CF(c, 0); return 1;
    case 0x0006:   /* base del segmento: i selettori Win32 sono piatti -> 0 */
        c->Ecx &= 0xffff0000u; c->Edx &= 0xffff0000u; CF(c, 0); return 1;
    case 0x0600: case 0x0601: case 0x0602: case 0x0603: CF(c, 0); return 1;
    case 0x0900: c->Eax = (c->Eax & 0xffffff00u) | (g_vif ? 1 : 0); g_vif = 0; CF(c, 0); return 1;
    case 0x0901: c->Eax = (c->Eax & 0xffffff00u) | (g_vif ? 1 : 0); g_vif = 1; CF(c, 0); return 1;
    case 0x0902: c->Eax = (c->Eax & 0xffffff00u) | (g_vif ? 1 : 0); CF(c, 0); return 1;
    case 0x0400: c->Eax = 0x0009; c->Ebx = 0x0003; c->Ecx = 0x0003; c->Edx = 0x0870; CF(c, 0); return 1;
    case 0x0300: {   /* simula interrupt real-mode: struttura in ES:EDI (ES = DS piatto) */
        uint32_t *rm = (uint32_t *)c->Edi;
        lg("DPMI 0300h: INT %02xh real-mode AX=%04x", bl, rm[7] & 0xffff);
        if (bl == 0x10) { CONTEXT t = *c; t.Eax = rm[7]; t.Ebx = rm[4]; int10(&t); rm[7] = t.Eax; }
        else if (bl == 0x2f) mscdex_rm(rm);
        CF(c, 0); return 1;
    }
    }
    lg("DPMI %04xh NON gestita (BX=%04x CX=%04x DX=%04x) da 0x%06x", ax, c->Ebx & 0xffff, c->Ecx & 0xffff, c->Edx & 0xffff, to_orig(c->Eip));
    CF(c, 1);
    return 1;
}

static int soft_int(CONTEXT *c, uint8_t n)
{
    switch (n) {
    case 0x31: return dpmi(c);
    case 0x10: return int10(c);
    case 0x21: {
        uint8_t ah = (c->Eax >> 8) & 0xff;
        lg("INT 21h AH=%02x da 0x%06x", ah, to_orig(c->Eip));
        if (ah == 0x62) { c->Ebx = c->SegDs; return 1; }
        CF(c, 1); return 1;
    }
    case 0x2f: lg("INT 2Fh AX=%04x da 0x%06x", c->Eax & 0xffff, to_orig(c->Eip));
        if ((c->Eax & 0xffff) == 0x1600) c->Eax &= 0xffff0000u;   /* Windows non presente */
        return 1;
    }
    lg("INT %02xh AX=%04x non gestito da 0x%06x", n, c->Eax & 0xffff, to_orig(c->Eip));
    return 1;
}

/* ------------------------------------------------------------------ VEH */

/* consegna un IRQ nel thread di gioco modificando il CONTEXT di un'eccezione: equivale a un interrupt
 * hardware tra due istruzioni (frame per iretd: EIP, CS, EFLAGS) */
static void deliver_in_context(CONTEXT *c)
{
    if (!g_vif || g_in_irq) return;
    int irq = -1;
    if (g_pend_irq0 > 0 && g_irq_vec[8]) { InterlockedDecrement(&g_pend_irq0); irq = 0; }
    else if (g_kq_r != g_kq_w && g_irq_vec[9]) { g_port60 = g_kq[g_kq_r % KQ]; InterlockedIncrement(&g_kq_r); irq = 1; }
    if (irq < 0) return;
    uint32_t *sp = (uint32_t *)c->Esp;
    *--sp = c->EFlags; *--sp = c->SegCs; *--sp = c->Eip;
    c->Esp = (uint32_t)sp; c->Eip = (uint32_t)g_irq_tramp[irq];
    g_vif = 0;   /* l'handler lo riabilita con DPMI 0901h prima di iretd */
}

static LONG CALLBACK veh(EXCEPTION_POINTERS *ep)
{
    DWORD code = ep->ExceptionRecord->ExceptionCode;
    CONTEXT *c = ep->ContextRecord;
    if (code == STATUS_GUARD_PAGE_VIOLATION) {
        /* la guardia si e' gia' tolta da sola: l'istruzione verra' rieseguita */
        if (in_image(c->Eip)) deliver_in_context(c);
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (code != EXCEPTION_PRIV_INSTRUCTION && code != EXCEPTION_ACCESS_VIOLATION && code != EXCEPTION_ILLEGAL_INSTRUCTION)
        return EXCEPTION_CONTINUE_SEARCH;
    if (!in_image(c->Eip)) goto fail;
    uint8_t *ip = (uint8_t *)c->Eip, *p = ip;
    int opsz = 4, rep = 0;
    for (;; p++) {
        if (*p == 0x66) opsz = 2;
        else if (*p == 0xf3 || *p == 0xf2) rep = 1;
        else if (*p == 0x2e || *p == 0x3e || *p == 0x26 || *p == 0x36 || *p == 0x64 || *p == 0x65) ;
        else break;
    }
    InterlockedIncrement(&g_exc_count);
    g_cur_eip = to_orig(c->Eip);
    uint16_t dx = c->Edx & 0xffff;
    switch (*p) {
    case 0xe4: c->Eax = (c->Eax & ~0xffu) | port_in(p[1], 1); p += 2; break;
    case 0xe5: { uint32_t v = port_in(p[1], opsz); c->Eax = opsz == 2 ? (c->Eax & ~0xffffu) | v : v; p += 2; break; }
    case 0xe6: port_out(p[1], c->Eax & 0xff, 1); p += 2; break;
    case 0xe7: port_out(p[1], opsz == 2 ? c->Eax & 0xffff : c->Eax, opsz); p += 2; break;
    case 0xec: c->Eax = (c->Eax & ~0xffu) | port_in(dx, 1); p++; break;
    case 0xed: { uint32_t v = port_in(dx, opsz); c->Eax = opsz == 2 ? (c->Eax & ~0xffffu) | v : v; p++; break; }
    case 0xee: port_out(dx, c->Eax & 0xff, 1); p++; break;
    case 0xef: port_out(dx, opsz == 2 ? c->Eax & 0xffff : c->Eax, opsz); p++; break;
    case 0x6e: case 0x6f: {    /* outsb / outsd */
        int sz = *p == 0x6e ? 1 : opsz;
        uint32_t n = rep ? c->Ecx : 1;
        for (uint32_t i = 0; i < n; i++) {
            uint32_t v = sz == 1 ? *(uint8_t *)c->Esi : sz == 2 ? *(uint16_t *)c->Esi : *(uint32_t *)c->Esi;
            port_out(dx, v, sz); c->Esi += (c->EFlags & 0x400) ? -sz : sz;
        }
        if (rep) c->Ecx = 0;
        p++; break;
    }
    case 0x6c: case 0x6d: {    /* insb / insd */
        int sz = *p == 0x6c ? 1 : opsz;
        uint32_t n = rep ? c->Ecx : 1;
        for (uint32_t i = 0; i < n; i++) {
            uint32_t v = port_in(dx, sz);
            if (sz == 1) *(uint8_t *)c->Edi = v; else if (sz == 2) *(uint16_t *)c->Edi = v; else *(uint32_t *)c->Edi = v;
            c->Edi += (c->EFlags & 0x400) ? -sz : sz;
        }
        if (rep) c->Ecx = 0;
        p++; break;
    }
    case 0xfa: g_vif = 0; p++; break;    /* cli */
    case 0xfb: g_vif = 1; p++; break;    /* sti */
    case 0xf4: p++; Sleep(0); break;      /* hlt */
    case 0xcd: soft_int(c, p[1]); p += 2; break;
    default: goto fail;
    }
    c->Eip = (DWORD)p;
    deliver_in_context(c);   /* punto sicuro: consegna eventuali IRQ in attesa */
    return EXCEPTION_CONTINUE_EXECUTION;
fail:
    {
        static volatile LONG once;
        if (InterlockedExchange(&once, 1) == 0) {
            lg("ECCEZIONE 0x%08lx a EIP=%08lx (orig 0x%06x) addr=%08lx", code, c->Eip,
               in_image(c->Eip) ? to_orig(c->Eip) : 0,
               ep->ExceptionRecord->NumberParameters > 1 ? (unsigned long)ep->ExceptionRecord->ExceptionInformation[1] : 0);
            lg("  EAX=%08lx EBX=%08lx ECX=%08lx EDX=%08lx ESI=%08lx EDI=%08lx EBP=%08lx ESP=%08lx",
               c->Eax, c->Ebx, c->Ecx, c->Edx, c->Esi, c->Edi, c->Ebp, c->Esp);
            lg("  CS=%04lx DS=%04lx ES=%04lx FS=%04lx GS=%04lx SS=%04lx", c->SegCs, c->SegDs, c->SegEs, c->SegFs, c->SegGs, c->SegSs);
            if (in_image(c->Eip)) { char b[64] = {0}; for (int i = 0; i < 12; i++) sprintf(b + i * 3, "%02x ", ((uint8_t *)c->Eip)[i]); lg("  byte: %s", b); }
            uint32_t *sp = (uint32_t *)c->Esp;
            for (int i = 0; i < 16; i++) { uint32_t v = sp[i]; if (in_image(v)) lg("  stack[%d] = 0x%06x", i, to_orig(v)); }
            if (getenv("SF2T_DUMP")) {   /* es. SF2T_DUMP=21d87c:4,21d88c:2 */
                char tmp[512]; strncpy(tmp, getenv("SF2T_DUMP"), 511); tmp[511] = 0;
                for (char *t = strtok(tmp, ","); t; t = strtok(NULL, ",")) {
                    uint32_t a = strtoul(t, NULL, 16); int sz = strchr(t, ':') ? atoi(strchr(t, ':') + 1) : 4;
                    uint32_t v = sz == 1 ? G8(a) : sz == 2 ? G16(a) : G32(a);
                    lg("  [0x%06x] = 0x%x (%d)%s", a, v, sz == 2 ? (int16_t)v : (int)v, (sz == 4 && in_image(v)) ? " -> immagine" : "");
                }
            }
            save_bmp("crash.bmp");
        }
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

/* ------------------------------------------------------------------ import: wrapper */
static char g_user_args[512];
static FARPROC WINAPI my_GetProcAddress(HMODULE h, LPCSTR name)
{
    if ((uintptr_t)name > 0xffff && !strcmp(name, "Borland32")) { lg("GetProcAddress(\"Borland32\") -> simulato 32RTM"); return (FARPROC)g_dummy_iret; }
    return GetProcAddress(h, name);
}
/* unita' CD virtuale: "Q:\..." -> cartella con i file estratti dalla traccia dati */
static const char *map_path(const char *n, char *buf)
{
    if (n && g_cd_dir[0] && n[0] && n[1] == ':' && (n[0] & ~0x20) == g_cd_letter) {
        snprintf(buf, MAX_PATH, "%s%s", g_cd_dir, n + 2);
        return buf;
    }
    return n;
}
/* F1 > System > Boss names = Japanese: the three bosses' name pictures are handed to the game swapped, so the
   boxer is called M. Bison, the claw Balrog and the dictator Vega, as in Japan. The pictures are the game's
   own: misc\*nam.spr under the health bar (files named the Japanese way, holding the Western names) and
   playsele\*t.spr on the player select and VS screens (files named the Western way). */
static const char *jp_name_file(const char *n)
{
    static const char *const sw[][2] = {
        { "misc\\bisnam.spr", "misc\\vegnam.spr" }, { "misc\\balnam.spr", "misc\\bisnam.spr" }, { "misc\\vegnam.spr", "misc\\balnam.spr" },
        { "playsele\\balrt.spr", "playsele\\mbist.spr" }, { "playsele\\vegat.spr", "playsele\\balrt.spr" }, { "playsele\\mbist.spr", "playsele\\vegat.spr" },
    };
    if (!g_jp_names) return n;
    for (int i = 0; i < 6; i++) if (!_stricmp(n, sw[i][0])) return sw[i][1];
    return n;
}
/* mods\ next to ssf2t.exe: a file there with the same relative path as a game file (e.g. mods\misc\mugs\akumug.pic)
   is handed to the game in its place. Files are only read from the user's own folder; nothing is shipped. */
static int rnc_unpack(uint8_t **data, size_t *size);
#include "portrait.h"
static const char *mod_file(const char *n, char *buf)
{
    static char dir[MAX_PATH]; static int init, have;
    if (!init) {
        init = 1; GetModuleFileNameA(NULL, dir, MAX_PATH);
        char *e = strrchr(dir, '\\'); if (e) e[1] = 0;
        strncat(dir, "mods\\", MAX_PATH - strlen(dir) - 1);
        have = GetFileAttributesA(dir) != INVALID_FILE_ATTRIBUTES;
    }
    if (!n || !n[0] || n[1] == ':' || n[0] == '\\') return n;
    if (have) {
        const char *pp = portrait_file(n, dir);   /* mods\akuma_portrait.png and akuma_mug.png, converted */
        if (pp) { snprintf(buf, MAX_PATH, "%s", pp); return buf; }
        snprintf(buf, MAX_PATH, "%s%s", dir, n);
        DWORD at = GetFileAttributesA(buf);
        if (at != INVALID_FILE_ATTRIBUTES && !(at & FILE_ATTRIBUTE_DIRECTORY)) return buf;
    }
    return n;
}
#include "roster.h"
#include "quotes.h"
#include "shin.h"
#include "training.h"
#include "names.h"
/* Akuma under the health bar: the HUD code skips the name picture when the fighter is Akuma (id 0x10):
       movsbl <fighter id>,%eax ; cmp $0x10,%eax ; je skip ; mov (%esi),%eax ; add $0x1e,%eax ...
   once for each player. The game's own misc\akunam.spr is a copy of Ryu's name, so the check is only lifted when
   the user has put an Akuma name picture in mods\misc\akunam.spr. Found by pattern, so it works on every build. */
/* Akuma's super bar: the HUD skips drawing the bar for Akuma:
       cmp $0x10,%eax ; je <past the bar> ; cmpb $0,<player flag>
   (one per player). Lifted with akuma_barra_super=1 in ssf2t.ini (work in progress: the Raging Demon is not there yet). */
static void find_player_bases(void)
{
    static const uint8_t pat[] = { 0x0f, 0xbe, 0x05, 0, 0, 0, 0, 0x83, 0xf8, 0x10, 0x74, 0x00, 0x8b, 0x06, 0x83, 0xc0, 0x1e };
    uint8_t *c = G(0x110000), *e = G(0x210000) - sizeof pat; int n = 0;
    for (uint8_t *q = c; q < e && n < 2; q++) {
        int ok = 1; for (unsigned i = 0; i < sizeof pat; i++) if ((i < 3 || i > 6) && i != 11 && q[i] != pat[i]) { ok = 0; break; }
        if (ok) { uint32_t v = *(uint32_t *)(q + 3); g_pbase[n++] = v - (uint32_t)(uintptr_t)g_base + ORIG_BASE - 0x4f; }
    }
    lg("player structures: %06x %06x", g_pbase[0], g_pbase[1]);
}
/* Akuma's leftover super: with the bar on and full, some of his move code still runs the game's "start the super"
   routine (meter to 0, flash and sound, in-super flag at +0x11e). Akuma has no super art, so the game later restores
   screen buffers that were never saved and crashes (0x156125). That leftover super is the very glide the Raging
   Demon uses, so it must start: the routine is replaced by the same steps, leaving the in-super flag off for Akuma. */
static uint32_t g_ss_cur, g_ss_var, g_ss_fn; static volatile LONG g_akuma_seen[2] = { -100000, -100000 };
static void __cdecl h_super_start(REGS *r)
{
    (void)r;
    uint8_t *o = (uint8_t *)(uintptr_t)*(uint32_t *)(uintptr_t)g_ss_cur;
    int ak = o[0x4f] == 0x10;   /* (during his moves the byte can read 0, Ryu's number: the last frame it read Akuma counts too) */
    for (int p = 0; p < 2; p++) if (o == (uint8_t *)G(g_pbase[p]) && g_frames - g_akuma_seen[p] < 300) ak = 1;
    int ap = -1; for (int p = 0; p < 2; p++) if (o == (uint8_t *)G(g_pbase[p])) ap = p;
    if (ap >= 0 && !HUMAN(ap)) ak = 0;   /* the secret boss: the game's own routine, in-super flag included */
    /* (a plain Ashura Senku with the bar full comes here too: it needs the whole routine, flash and sound included,
       or Akuma stays frozen in his stance; the bar is put back by akuma_bar_frame) */
    *(uint16_t *)(o + 0x212) = 8; o[0x1f5] = 0;
    *(uint32_t *)(uintptr_t)g_ss_var = 0xc900ca;
    ((void (*)(void))(uintptr_t)g_ss_fn)();
    o = (uint8_t *)(uintptr_t)*(uint32_t *)(uintptr_t)g_ss_cur;
    if (ak) {
        if (ap >= 0) { g_rd_started[ap] = 1; g_rd_want[ap] = 0; }
        static int n; if (n++ < 20) lg("akuma super bar: Akuma's leftover super started, without the in-super flag");
        return;
    }
    *(uint32_t *)(o + 0x11e) = 1;
    if (ap >= 0) g_super_fired[ap] = 1;
    { static int n; if (n++ < 20) lg("super combo: started (fighter %d)", o[0x4f]); }
}
static void super_start_patch(void)
{
    static const uint8_t pat[] = { 0x55, 0x8b, 0xec, 0xa1, 0, 0, 0, 0, 0x66, 0xc7, 0x80, 0x12, 0x02, 0x00, 0x00, 0x08, 0x00,
                                   0xc6, 0x80, 0xf5, 0x01, 0x00, 0x00, 0x00, 0xc7, 0x05, 0, 0, 0, 0, 0xca, 0x00, 0xc9, 0x00, 0xe8 };
    uint8_t *c = G(0x110000), *e = G(0x210000) - 64;
    for (uint8_t *q = c; q < e; q++) {
        int ok = 1; for (unsigned i = 0; i < sizeof pat; i++) if (!((i >= 4 && i <= 7) || (i >= 26 && i <= 29)) && q[i] != pat[i]) { ok = 0; break; }
        if (!ok) continue;
        g_ss_cur = *(uint32_t *)(q + 4); g_ss_var = *(uint32_t *)(q + 26);
        g_ss_fn = (uint32_t)(uintptr_t)(q + 39) + *(int32_t *)(q + 35);
        hook((uint32_t)(q - c) + 0x110000, h_super_start, "super_start");
        return;
    }
    lg("akuma super bar: super start routine not found");
}
static void akuma_bar_patch(void)
{
    find_player_bases();
    if (!g_ini_path[0]) ini_path_init();
    if (!(g_akuma_bar_opt = ini_get("akuma_barra_super", 1))) return;
    static const uint8_t pat[] = { 0x83, 0xf8, 0x10, 0x0f, 0x84, 0, 0, 0, 0, 0x80, 0x3d };
    uint8_t *c = G(0x110000), *e = G(0x210000) - sizeof pat; int n = 0;
    for (uint8_t *q = c; q < e && n < 2; q++) {
        int ok = 1; for (unsigned i = 0; i < sizeof pat; i++) if ((i < 5 || i > 8) && q[i] != pat[i]) { ok = 0; break; }
        if (ok) { memcpy(g_bar_orig[n], q + 3, 6); g_bar_site[n] = q + 3; memset(q + 3, 0x90, 6); n++; lg("akuma super bar: drawn for player %d (code %06x)", n, (unsigned)(q - c) + 0x110000); }
    }
    g_akuma_bar = (n == 2 && g_pbase[0] && g_pbase[1]);
    if (g_akuma_bar) super_start_patch();
    shin_proj_patch();
    restore_patch(); akuma_sign_patch(); scene_wait_patch(); wide_patch(); training_patch();
    fatal_log_patch();
    free_bad_patch();
    objfree_patch();
    palup_patch();
}
/* Akuma's moves never add to the super bar (the other fighters' special moves call the game's "add to bar" routine
   with an amount when they start). With the bar on, the loader does it: when Akuma's special-move flag (+0xbc) goes
   on, the amount Ryu gets for the same move (move number at +0xb8) is added, capped at full (0x30). */
static void akuma_bar_frame(void)
{
    static int prev[2]; static LONG lastf = -1;
    if (!g_akuma_bar || g_frames == lastf) return;   /* once per game tick (the caller loops faster) */
    LONG now = g_frames; int ticks = lastf < 0 ? 1 : (int)(now - lastf); if (ticks > 10) ticks = 10;
    lastf = now;
    static int prevm[2];
    for (int p = 0; p < 2; p++) {
        uint32_t b = g_pbase[p];
        /* his Ashura Senku empties the bar (a leftover: Akuma had no bar in the arcade), so it is put back */
        if (G8(b + 0x4f) == 0x10 && HUMAN(p)) g_akuma_seen[p] = g_frames;
        int m0 = (int8_t)G8(b + 0x1f5), tele = 0;
        if (G8(b + 0x4f) == 0x10 && HUMAN(p) && m0 == 0 && prevm[p] > 0 && G8(b + 0xbc) && !g_rd_spent[p]) {
            G8(b + 0x1f5) = (uint8_t)prevm[p]; m0 = prevm[p]; tele = 1;
            lg("akuma super bar: player %d, the teleport emptied the bar, put back %d", p + 1, m0);
        }
        g_rd_spent[p] = 0;
        prevm[p] = m0;
        int on = G8(b + 0x4f) == 0x10 && HUMAN(p) && G8(b + 0xbc);
        if (on && !prev[p] && !g_rd_busy[p] && !tele) {   /* (the teleport gives nothing) */
            int id = G8(b + 0xb8), add = id == 1 ? 7 : id == 2 ? 2 : id == 3 ? 6 : 4;
            int m = (int8_t)G8(b + 0x1f5) + add; if (m > 0x30) m = 0x30;
            G8(b + 0x1f5) = (uint8_t)m;
            lg("akuma super bar: player %d move %d +%d -> %d", p + 1, id, add, m);
        }
        prev[p] = on;
    }    raging_frame(ticks);
}
/* The game's own cheat code: type "help ive gone mad" in a fight, then a digit: 1-4 player 1 health refills slowly,
   normally, fast, instantly; 5-8 the same for player 2; 9 / 0 knock player 1 / 2 out; and the key after 0 on the
   top-left (` on US keyboards, \ on Italian ones), never documented: moon gravity. Each switch toggles a variable
   kept just before the code's letters, which F1 > Cheats sets directly. The letters are found from the game's own
   key table, so every build works. */
static void cheats_find(void)
{
    static const uint8_t scan[] = { 0x23, 0x12, 0x26, 0x19, 0x39, 0x17, 0x2f, 0x12, 0x39, 0x22, 0x18, 0x31, 0x12, 0x39, 0x32, 0x1e, 0x20 };
    uint8_t seq[sizeof scan];
    for (unsigned i = 0; i < sizeof scan; i++) seq[i] = G8(V->kbd_table + scan[i]);
    uint8_t *c = G(0x200000), *e = G(0x2f0000) - sizeof seq;
    for (uint8_t *q = c; q < e; q++)
        if (q[0] == seq[0] && !memcmp(q, seq, sizeof seq)) { g_cheat_base = (uint32_t)(q - c) + 0x200000; break; }
    lg("game cheats: %s %06x", g_cheat_base ? "found at" : "not found", g_cheat_base);
}
static void cheats_frame(void)
{
    static LONG lastf = -1; static int had_regen[2], had_grav;
    if (g_frames == lastf) return;
    lastf = g_frames;
    if (g_cheat_base) {
        static const int rate[5] = { 0, 0x14, 0xf, 0xa, 1 };
        for (int p = 0; p < 2; p++) {
            int v = g_ch_regen[p];
            if (v || had_regen[p]) {
                G32(g_cheat_base - (p ? 0x0e : 0x12)) = v ? 1 : 0;          /* switch on */
                if (v) G32(g_cheat_base - (p ? 0x16 : 0x1a)) = rate[v];     /* frames between refills */
                had_regen[p] = v;
            }
        }
        if (g_ch_grav || had_grav) { G32(g_cheat_base - 0x1e) = g_ch_grav ? 1 : 0; had_grav = g_ch_grav; }
    }
    for (int p = 0; p < 2; p++)
        if (g_pbase[p] && ((g_ch_fullbar & (1 << p)) || (g_training && g_tr_bar)) && !g_rd_busy[p] && !g_rd_want[p]) G8(g_pbase[p] + 0x1f5) = 0x30;
}
/* The secret boss (an Akuma nobody chose): the HUD checks that skip his name and bar are put back while he is on */
static void akuma_boss_frame(void)
{
    static int was[2] = { 0, 0 };
    if (!V || !g_pbase[0] || !g_pbase[1]) return;
    for (int i = 0; i < 2; i++) {   /* (one check for each player in the HUD, in the players' order) */
        int boss = G8(g_pbase[i] + 0x4f) == 0x10 && !HUMAN(i);
        if (!boss && was[i] && G8(g_pbase[i] + 0x4a) && !HUMAN(i)) boss = 1;   /* (his number reads 0 while the game moves him) */
        if (boss == was[i]) continue;
        was[i] = boss;
        lg("akuma: player %d is %s", i + 1, boss ? "the computer's: name and super bar as in the original" : "not the computer's any more");
        if (g_bar_site[i]) { if (boss) memcpy(g_bar_site[i], g_bar_orig[i], 6); else memset(g_bar_site[i], 0x90, 6); }
        if (g_name_site[i]) { if (boss) memcpy(g_name_site[i], g_name_orig[i], 2); else memset(g_name_site[i], 0x90, 2); }
    }
}
/* The secret fight. After the last VS screen, with one human player against M. Bison (0x146113 in 1.6), the game takes
   a random number modulo (0x2c8bb2 + 2): on 0 Akuma comes in. That counter starts at 10, goes down one for each fight won
   and up five for each continue, so without continues the chance is one in two (nothing to do with perfects or time).
   F1 > Cheats can make it certain, and also bring the last fight forward: every other opponent is marked as beaten when
   the map picks the next one (0x1520b0). */
static void __cdecl h_map_pick(REGS *r)
{
    (void)r;
    if (g_ak_fight != 2 && !getenv("SF2T_LASTFIGHT")) return;   /* (test: SF2T_LASTFIGHT, without making Akuma certain) */
    for (int i = 0; i < 11; i++) G16(0x21d042 + 2 * i) = 1;
    lg("secret fight: straight to the last opponent");
}
static void encounter_frame(void)
{
    static int applied = -1, ok = -1; static uint8_t orig[6];
    if (!V || !g_base) return;
    uint8_t *q = (uint8_t *)G(0x146176), *m = (uint8_t *)G(0x1520b0);
    if (ok < 0) {
        ok = !strncmp(V->name, "1.6", 3) && q[0] == 0x0f && q[1] == 0x85 && m[0] == 0x66 && m[1] == 0xc7 && m[2] == 0x05;
        if (getenv("SF2T_AKFIGHT")) g_ak_fight = atoi(getenv("SF2T_AKFIGHT"));
        if (!ok) { lg("secret fight: not this version of the game"); return; }
        DWORD old; VirtualProtect(q, 6, PAGE_EXECUTE_READWRITE, &old); memcpy(orig, q, 6);
        uint8_t *t = g_thunks + g_nthunks++ * 32, *p = t;
        *p++ = 0x60; *p++ = 0x9c; *p++ = 0x54;
        *p++ = 0xe8; *(int32_t *)p = (int32_t)((uint8_t *)h_map_pick - (p + 4)); p += 4;
        *p++ = 0x83; *p++ = 0xc4; *p++ = 0x04; *p++ = 0x9d; *p++ = 0x61;
        memcpy(p, m, 9); p += 9;                  /* movw $0xf,(the last opponent) */
        *p++ = 0xe9; *(int32_t *)p = (int32_t)((m + 9) - (p + 4)); p += 4;
        VirtualProtect(m, 9, PAGE_EXECUTE_READWRITE, &old);
        *(int32_t *)(m + 1) = (int32_t)(t - (m + 5)); m[0] = 0xe9;
    }
    if (!ok) return;
    if (applied != (g_ak_fight != 0)) {
        applied = g_ak_fight != 0;
        if (applied) memset(q, 0x90, 6); else memcpy(q, orig, 6);
        lg("secret fight: %s", applied ? "always" : "by chance, as in the original");
    }
    static uint32_t was; uint32_t e = G32(AK_ENCOUNTER);
    {   /* test: SF2T_SHOTSPR=lo-hi saves the picture each time the computer's Akuma shows a new frame in that range */
        static int lo = -2, hi, last, n; if (lo == -2) { const char *ev = getenv("SF2T_SHOTSPR"); lo = -1; if (ev) sscanf(ev, "%x-%x", &lo, &hi); }
        if (lo >= 0 && n < 400) for (int p = 0; p < 2; p++) if (g_pbase[p] && e == 1 && G8(g_pbase[p] + 0x4f) == 0x10 && !HUMAN(p)) {
            int f = G16(g_pbase[p] + 0x116); static LONG lf;
            if (f >= lo && f <= hi && (f != last || g_frames - lf > 3)) { char nm[80]; sprintf(nm, "spr_%05ld_p%d_%02x_st%02x_x%d_y%d.bmp", (long)g_frames, p + 1, f, G8(g_pbase[p] + 0x10f), (int16_t)G16(g_pbase[p] + 0x70), (int16_t)G16(g_pbase[p] + 0x74)); save_bmp(nm); last = f; lf = g_frames; n++; }
        }
    }
    if (e != was) { was = e; if (e == 1) lg("secret fight: Akuma is coming (counter %d)", (int16_t)G16(0x2c8bb2)); }
}
static void akuma_hud_patch(void)
{
    cheats_find();
    akuma_bar_patch();
    quotes_install();
    /* the name picture is always lifted: the user's mods\misc\akunam.spr, Gouki with the Japanese names, or an empty
       picture when there is none (names.h): the game's own akunam.spr is Ryu's name */
    static const uint8_t pat[] = { 0x83, 0xf8, 0x10, 0x74, 0x00, 0x8b, 0x06, 0x83, 0xc0, 0x1e };
    uint8_t *c = G(0x110000), *e = G(0x210000) - sizeof pat; int n = 0;
    for (uint8_t *q = c; q < e && n < 2; q++) {
        int ok = 1; for (unsigned i = 0; i < sizeof pat; i++) if (i != 4 && q[i] != pat[i]) { ok = 0; break; }
        if (ok) { memcpy(g_name_orig[n], q + 3, 2); g_name_site[n] = q + 3; q[3] = 0x90; q[4] = 0x90; n++; lg("akuma name: shown for player %d (code %06x)", n, (unsigned)(q - c) + 0x110000); }
    }
    g_akuma_name_lifted = n == 2;
}
static HANDLE WINAPI my_CreateFileA(LPCSTR n, DWORD a, DWORD s, LPSECURITY_ATTRIBUTES sa, DWORD d, DWORD f, HANDLE t)
{
    char mb[MAX_PATH];
    {   /* test: SF2T_TRACEFILE=text logs the game code addresses on the stack when a file containing text is opened */
        static const char *tf; static int tfi; if (!tfi) { tf = getenv("SF2T_TRACEFILE"); tfi = 1; }
        if (tf && n && strstr(n, tf)) {
            uint32_t *sp = (uint32_t *)__builtin_frame_address(0);
            for (int i = 0; i < 400; i++) {
                uint32_t v = sp[i]; uint32_t o = v - (uint32_t)(uintptr_t)g_base + ORIG_BASE;
                if (g_base && v >= (uint32_t)(uintptr_t)g_base && o >= 0x110000 && o < 0x210000) lg("TRACE %s sp+%d -> %06x", n, i * 4, o);
            }
        }
    }
    if (!(a & GENERIC_WRITE)) { const char *bx = box_redirect(n); if (bx == n) bx = shin_redirect(n); if (bx == n) bx = names_redirect(n); if (bx != n) n = bx; else { n = jp_name_file(n); n = mod_file(n, mb); } }
    char b[MAX_PATH]; const char *m = map_path(n, b);
    if (m != n && (a & GENERIC_WRITE)) {   /* il CD e' di sola lettura (il gioco lo verifica con sf2test.tst) */
        lg("CreateFile(\"%s\", W) -> negato: CD in sola lettura", n);
        SetLastError(ERROR_WRITE_PROTECT);
        return INVALID_HANDLE_VALUE;
    }
    HANDLE r = CreateFileA(m, a, s, sa, d, f, t);
    if (!g_credits && strstr(n, "credits.dat")) g_credits = 1;
    {   /* test: SF2T_STAGEDUMP dumps the game data at each new stage (memdump_stage_<n>.bin); SF2T_STAGESET=addr:val
           writes a byte at the first one (to start the arcade further on) */
        static char last[32]; static int ns;
        if (!_strnicmp(n, "levels\\", 7) && g_base) {
            const char *e = strchr(n + 7, '\\'); size_t l = e ? (size_t)(e - n) : strlen(n);
            if (l < sizeof last && (strlen(last) != l || _strnicmp(last, n, l))) {
                memcpy(last, n, l); last[l] = 0; ns++;
                if (getenv("SF2T_STAGEDUMP")) { char nm[64]; sprintf(nm, "memdump_stage_%02d.bin", ns); FILE *o = fopen(nm, "wb");
                    if (o) { static uint8_t z[4096]; uint8_t *gp = V ? (uint8_t *)G(V->tick_counter & ~0xfffu) : NULL;   /* (the guarded page: zeros) */
                             for (uint32_t a = 0x110000; a < 0x2f0000; a += 4096) { uint8_t *q = (uint8_t *)G(a); fwrite(q == gp ? z : q, 1, 4096, o); }
                             fclose(o); } lg("stage %d: %s (dumped)", ns, last); }
                const char *st = getenv("SF2T_STAGESET");
                if (st && ns == 1) { unsigned a, v; while (st && sscanf(st, "%x:%x", &a, &v) == 2) { G8(a) = (uint8_t)v; lg("SF2T_STAGESET %06x = %02x", a, v); st = strchr(st, ','); if (st) st++; } }
            }
        }
    }
    lg("CreateFile(\"%s\"%s%s, %s) -> %s", n, m != n ? " => " : "", m != n ? m : "", (a & GENERIC_WRITE) ? "W" : "R",
       r == INVALID_HANDLE_VALUE ? "NON TROVATO" : "ok");
    return r;
}
static HANDLE WINAPI my_FindFirstFileA(LPCSTR n, LPWIN32_FIND_DATAA fd)
{
    char b[MAX_PATH]; const char *m = map_path(n, b);
    HANDLE r = FindFirstFileA(m, fd);
    lg("FindFirstFile(\"%s\"%s%s) -> %s", n, m != n ? " => " : "", m != n ? m : "", r == INVALID_HANDLE_VALUE ? "nessuno" : fd->cFileName);
    return r;
}
static DWORD WINAPI my_GetFileAttributesA(LPCSTR n)
{
    char b[MAX_PATH]; const char *m = map_path(n, b);
    DWORD r = GetFileAttributesA(m);
    lg("GetFileAttributes(\"%s\") -> 0x%lx", n, r);
    return r;
}
static VOID WINAPI my_ExitProcess(UINT code)
{
    lg("ExitProcess(%u) chiamato dal gioco", code);
    save_bmp("ultimo_frame.bmp");
    ExitProcess(code);
}
static int WINAPI my_MessageBoxA(HWND h, LPCSTR t, LPCSTR c, UINT f)
{
    lg("MessageBox: %s / %s", c ? c : "", t ? t : "");
    return MessageBoxA(h, t, c, f);
}
static BOOL WINAPI my_WriteFile(HANDLE h, LPCVOID b, DWORD n, LPDWORD w, LPOVERLAPPED o)
{
    if (h == GetStdHandle(STD_OUTPUT_HANDLE) || h == GetStdHandle(STD_ERROR_HANDLE)) {
        char tmp[512]; DWORD k = n < 511 ? n : 511; memcpy(tmp, b, k); tmp[k] = 0;
        for (DWORD i = 0; i < k; i++) if (tmp[i] == '\r' || tmp[i] == '\n') tmp[i] = ' ';
        lg("console: %s", tmp);
    }
    return WriteFile(h, b, n, w, o);
}

/* 32RTM non distingue riserva e commit: tutta la memoria richiesta e' subito utilizzabile */
static LPVOID WINAPI my_VirtualAlloc(LPVOID a, SIZE_T n, DWORD type, DWORD prot)
{
    /* le nuove regioni hanno 1 MB di margine gia' utilizzabile: sotto DOS le scritture oltre la fine
     * di un buffer finivano su altra memoria valida (es. blit degli sprite dell'intro a 0x156ca8) */
    LPVOID r;
    if (!a)                     r = arena_alloc(n + 0x100000);   /* state.h */
    else if (type & MEM_RESERVE) r = VirtualAlloc(a, n, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);  /* fallisce sul margine: ok */
    else                        r = VirtualAlloc(a, n, MEM_COMMIT, PAGE_READWRITE);
    if (!r && a) r = VirtualAlloc(a, n, MEM_COMMIT, PAGE_READWRITE);
    static int cnt; if ((type & MEM_RESERVE) || cnt++ < 3) lg("VirtualAlloc(%p, %lu, 0x%lx) -> %p", a, (unsigned long)n, type, r);
    (void)prot;
    return r;
}

/* riga di comando per il gioco: gli argomenti dell'utente (es. NOSFX, NOMUSIC). Gli effetti ora sono emulati
 * (sfx.h), quindi non serve piu' forzare NOSFX; SF2T_NOSFX lo rimette per confronto. */
static LPSTR WINAPI my_GetCommandLineA(void)
{
    static char cl[1024];
    if (!cl[0]) {
        snprintf(cl, sizeof cl, "SF2TURBO.EXE %s%s%s", g_user_args, getenv("SF2T_NOSFX") ? " NOSFX" : "", (g_music_active == MUS_GM || g_music_active == MUS_FM) ? " MIDI" : "");
        lg("riga di comando per il gioco: %s", cl);
    }
    return cl;
}

static void *resolve(const char *dll, const char *name)
{
    if (!strcmp(name, "GetCommandLineA")) return my_GetCommandLineA;
    if (!strcmp(name, "VirtualAlloc")) return my_VirtualAlloc;
    if (!strcmp(name, "VirtualFree")) return my_VirtualFree;
    if (!strcmp(name, "GetProcAddress")) return my_GetProcAddress;
    if (!strcmp(name, "CreateFileA")) return my_CreateFileA;
    if (!strcmp(name, "FindFirstFileA")) return my_FindFirstFileA;
    if (!strcmp(name, "GetFileAttributesA")) return my_GetFileAttributesA;
    if (!strcmp(name, "ExitProcess")) return my_ExitProcess;
    if (!strcmp(name, "MessageBoxA")) return my_MessageBoxA;
    if (!strcmp(name, "WriteFile")) return my_WriteFile;
    HMODULE m = LoadLibraryA(dll);
    return m ? (void *)GetProcAddress(m, name) : NULL;
}

#include "cdaudio.h"
#include "raging.h"
#include "supers.h"
#include "state.h"
static void sync_log(void) { if (g_cdda_dump) lg("SYNC f%ld dump %u", (long)g_frames, g_cdda_dumped); }

/* ------------------------------------------------------------------ caricamento PE */
static int load_pe(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) { lg("impossibile aprire %s", path); return 0; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = malloc(n); fread(d, 1, n, f); fclose(f);
    IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *)d;
    IMAGE_NT_HEADERS32 *nt = (IMAGE_NT_HEADERS32 *)(d + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) { lg("not a PE file"); return 0; }
    V = version_detect(d, n);
    if (!V) {
        lg("unknown SF2TURBO.EXE: %ld bytes, CRC32 %08x", n, crc32_buf(d, n));
        char m[512]; snprintf(m, sizeof m, T(S_ERR_VERSION), n, crc32_buf(d, n));
        MessageBoxA(NULL, m, "SSF2T", MB_ICONERROR);
        return 0;
    }
    lg("game version: %s", V->name);
    g_size = nt->OptionalHeader.SizeOfImage;
    /* always the same place, for the saves on disk; not the one it was made for (0x100000), which Windows often has taken */
    g_base = VirtualAlloc((void *)0x2e000000, g_size, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    if (!g_base) { g_fixed_ok = 0; g_base = VirtualAlloc((void *)ORIG_BASE, g_size, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE); }
    if (!g_base) g_base = VirtualAlloc(NULL, g_size, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    lg("immagine: %u byte a %p (originale 0x%x), entry RVA 0x%lx", g_size, g_base, ORIG_BASE, nt->OptionalHeader.AddressOfEntryPoint);
    memcpy(g_base, d, nt->OptionalHeader.SizeOfHeaders);
    IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++) {
        uint32_t raw = s[i].SizeOfRawData;
        if (s[i].PointerToRawData + raw > (uint32_t)n) raw = n - s[i].PointerToRawData;
        memcpy(g_base + s[i].VirtualAddress, d + s[i].PointerToRawData, raw);
        lg("  sezione %-8.8s RVA 0x%06lx vsize 0x%06lx raw 0x%06x", s[i].Name, s[i].VirtualAddress, s[i].Misc.VirtualSize, raw);
    }
    /* rilocazioni */
    int32_t delta = (int32_t)((uint32_t)g_base - nt->OptionalHeader.ImageBase);
    IMAGE_DATA_DIRECTORY *rd = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
    int nrel = 0;
    if (delta && rd->VirtualAddress) {
        uint8_t *p = g_base + rd->VirtualAddress, *end = p + rd->Size;
        while (p < end) {
            IMAGE_BASE_RELOCATION *b = (IMAGE_BASE_RELOCATION *)p;
            if (!b->SizeOfBlock) break;
            uint16_t *e = (uint16_t *)(b + 1);
            int cnt = (b->SizeOfBlock - sizeof *b) / 2;
            for (int i = 0; i < cnt; i++) {
                if ((e[i] >> 12) == IMAGE_REL_BASED_HIGHLOW) { *(uint32_t *)(g_base + b->VirtualAddress + (e[i] & 0xfff)) += delta; nrel++; }
            }
            p += b->SizeOfBlock;
        }
    }
    lg("rilocazioni applicate: %d (delta 0x%x)", nrel, delta);
    /* import */
    IMAGE_DATA_DIRECTORY *id = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    IMAGE_IMPORT_DESCRIPTOR *imp = (IMAGE_IMPORT_DESCRIPTOR *)(g_base + id->VirtualAddress);
    int nimp = 0, miss = 0;
    for (; imp->Name || imp->FirstThunk; imp++) {
        const char *dll = (const char *)(g_base + imp->Name);
        uint32_t *lookup = (uint32_t *)(g_base + (imp->OriginalFirstThunk ? imp->OriginalFirstThunk : imp->FirstThunk));
        uint32_t *iat = (uint32_t *)(g_base + imp->FirstThunk);
        for (; *lookup; lookup++, iat++) {
            const char *nm = (const char *)(g_base + *lookup + 2);
            void *fn = resolve(dll, nm);
            if (!fn) { lg("  import mancante: %s!%s", dll, nm); miss++; }
            *iat = (uint32_t)fn; nimp++;
        }
    }
    lg("import risolti: %d (mancanti %d)", nimp, miss);
    free(d);
    return 1;
}

/* ------------------------------------------------------------------ main */

/* RESOURCE.CFG is written by the game's DOS setup (sound card choice). A copy of DEFAULT.CFG says "no sound card",
   which turns off both the effects and the CD music; the loader always provides a sound card, so the two
   device blocks (digital + music, bytes 1-10) get the values the DOS setup writes for a Sound Blaster. */
static void fix_resource_cfg(void)
{
    uint8_t c[256]; size_t n = 0;
    FILE *f = fopen("RESOURCE.CFG", "rb");
    if (!f) f = fopen("DEFAULT.CFG", "rb");
    if (f) { n = fread(c, 1, sizeof c, f); fclose(f); }
    if (n < 11) { lg("RESOURCE.CFG/DEFAULT.CFG missing or too short"); return; }
    static const uint8_t sb[10] = { 0x04, 0xdc, 0x00, 0x07, 0x01, 0x04, 0xdc, 0x00, 0x07, 0x01 };
    int empty = 1; for (int i = 1; i <= 10; i++) if (c[i]) empty = 0;
    FILE *chk = fopen("RESOURCE.CFG", "rb"); int exists = chk != NULL; if (chk) fclose(chk);
    if (!empty && exists) return;
    if (empty) memcpy(c + 1, sb, 10);
    f = fopen("RESOURCE.CFG", "wb");
    if (f) { fwrite(c, 1, n, f); fclose(f); lg("RESOURCE.CFG: sound card set (was %s)", exists ? "none" : "missing"); }
}

#include "setup.h"
#include "music3do.h"

int main(int argc, char **argv)
{
    InitializeCriticalSection(&g_logcs);
    GetModuleFileNameA(NULL, g_base_dir, MAX_PATH);
    { char *sl = strrchr(g_base_dir, '\\'); if (sl) *sl = 0; }
    char game_dir[MAX_PATH], cd_dir[MAX_PATH], audio_dir[MAX_PATH], logp[MAX_PATH];
    snprintf(game_dir, MAX_PATH, "%s\\game", g_base_dir);
    snprintf(cd_dir, MAX_PATH, "%s\\cd", g_base_dir);
    snprintf(audio_dir, MAX_PATH, "%s\\audio", g_base_dir);
    snprintf(logp, MAX_PATH, "%s\\ssf2t.log", g_base_dir);
    g_log = fopen(logp, "w");
    lg("SSF2T loader (%s %s) in %s", __DATE__, __TIME__, g_base_dir);
    ss_init();
    if (getenv("SF2T_PERTURB")) for (int i = 0; i < 300; i++) if (!malloc(7000 + i * 613)) break;   /* test: the loader's own memory falls elsewhere */
    lang_init();

    /* setup: on first run (no game\SF2TURBO.EXE) or when asked with --setup [image or folder] */
    int force_setup = 0; const char *setup_src = NULL;
    for (int i = 1; i < argc; i++) {
        if (!_stricmp(argv[i], "--setup")) { force_setup = 1; if (i + 1 < argc && argv[i + 1][0] != '-') setup_src = argv[++i]; continue; }
        strncat(g_user_args, argv[i], sizeof g_user_args - strlen(g_user_args) - 2); strcat(g_user_args, " ");
    }
    char exe_path[MAX_PATH]; snprintf(exe_path, MAX_PATH, "%s\\SF2TURBO.EXE", game_dir);
    if (force_setup || GetFileAttributesA(exe_path) == INVALID_FILE_ATTRIBUTES) {
        if (!setup_main(g_base_dir, setup_src)) return 1;
        if (getenv("SF2T_SETUP_ONLY")) return 0;
    }
    {   /* patches dropped in later are applied at the next start, no new setup needed */
        int n = patches_apply(g_base_dir, game_dir);
        if (n) lg("%d patch(es) applied at start", n);
    }
    {   /* the remaster supports 1.6 only: an older installation opens the installer, which applies the patches */
        char ver[64] = "";
        while (game_version(g_base_dir, ver) && strncmp(ver, "1.6", 3) && !getenv("SF2T_ANY_VERSION")) {
            lg("installed game: version %s, 1.6 needed", ver);
            if (!setup_gui(g_base_dir, 1, ver)) return 1;
        }
    }
    SetCurrentDirectoryA(game_dir);
    fix_resource_cfg();
    QueryPerformanceFrequency(&g_qpf); QueryPerformanceCounter(&g_t0);
    g_vsync_evt = CreateEventA(NULL, FALSE, FALSE, NULL);
    g_ready_evt = CreateEventA(NULL, FALSE, FALSE, NULL);
    g_dummy_iret = g_thunks + 60000; g_dummy_iret[0] = 0xcf;   /* iretd */
    build_irq_tramps(g_thunks + 61000);
    g_vif = 1;
    if (!load_pe(exe_path)) return 1;

    /* virtual CD drive Q: -> cd\ (root files of the disc; the game only checks that it exists and is read-only) */
    strcpy(g_cd_dir, cd_dir);
    if (getenv("SF2T_CDLETTER")) g_cd_letter = getenv("SF2T_CDLETTER")[0] & ~0x20;
    lg("virtual CD %c: -> %s", g_cd_letter, g_cd_dir);

    /* hook video (le uniche 4 funzioni che scrivono in A000h) e vertical retrace */
    hook(V->fn_clear_screen, h_clear_screen, "clear_screen");
    hook(V->fn_blit_scroll, h_blit_scroll,  "blit_scroll");
    hook(V->fn_blit_full, h_blit_full,    "blit_full");
    hook(V->fn_blit_rect, h_blit_rect,    "blit_rect");
    hook(V->fn_wait_vretrace, h_vsync,        "wait_vretrace");
    cd_install(audio_dir);
    akuma_hud_patch();
    hook(V->fn_menu_key, h_menu_key,     "menu_key");
    midi_setup();
    if (getenv("SF2T_IMPORT3DO")) { snprintf(g_3do_image, sizeof g_3do_image, "%s", getenv("SF2T_IMPORT3DO")); import3do_thread(NULL); }   /* test */
    if (!g_ini_path[0]) ini_path_init();
    if (ini_get("salta_loghi", 1) && V->fn_play_fmv) {
        fmv_find_calls();
        if (g_fmv_open && g_fmv_close) hook(V->fn_play_fmv, h_skip_fmv, "play_fmv (logos skipped)");
    }

    AddVectoredExceptionHandler(1, veh);
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &g_game_thread, 0, FALSE, DUPLICATE_SAME_ACCESS);
    CreateThread(NULL, 0, ui_thread, NULL, 0, NULL);
    CreateThread(NULL, 0, timer_thread, NULL, 0, NULL);

    /* il gioco parte dall'entry point Borland come se fosse caricato da 32RTM */
    IMAGE_NT_HEADERS32 *nt = (IMAGE_NT_HEADERS32 *)(g_base + ((IMAGE_DOS_HEADER *)g_base)->e_lfanew);
    void (*entry)(void) = (void (*)(void))(g_base + nt->OptionalHeader.AddressOfEntryPoint);
    lg("salto all'entry point %p", entry);
    g_ss_slot = ini_get("casella", 0) & 3;
    ss_run_game(entry);
    lg("entry point ritornato");
    return 0;
}
