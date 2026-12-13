/*
 * Akuma's win quotes. After a match the game shows the winner with a quote of up to three lines, taken from a
 * table of 21 quotes (three line pointers each); Akuma's entry, the last one, is made of blank lines. The loader
 * points it at its own lines, a different quote at every round.
 *
 * The quotes: mods\akuma_quotes.txt if the user has one (one quote per line, '|' forces a new line, # starts a
 * comment), otherwise a few written for this project. Lines are wrapped at 25 characters, at most three, in the
 * game's font: capitals, digits and ' , . ! ? (anything else becomes a space).
 * Included by loader.c after mod_file().
 */
static const char *const g_akuma_quotes_def[] = {
    "THE FIST HAS SPOKEN. YOU WERE NOT LISTENING.",
    "YOU FOUGHT TO SURVIVE. I FIGHT TO END IT.",
    "NO MERCY. NO REGRET. NO RIVAL.",
    "YOUR HESITATION WAS YOUR DEFEAT.",
    "COME BACK WHEN YOU KNOW THE MEANING OF FEAR.",
};
#define QMAX 64
static char g_q[QMAX][3][26];
static int g_nq;
static uint32_t g_q_slot;   /* orig address of Akuma's three line pointers */

static void quote_add(const char *s)
{
    if (g_nq >= QMAX) return;
    char w[256]; int n = 0;
    for (; *s && n < 255; s++) {
        char c = *s;
        if (c >= 'a' && c <= 'z') c -= 32;
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || strchr(" ',.!?|", c))) c = ' ';
        w[n++] = c;
    }
    w[n] = 0;
    char (*q)[26] = g_q[g_nq];
    memset(q, 0, sizeof g_q[0]);
    int line = 0, len = 0;
    for (char *t = strtok(w, " "); t; t = strtok(NULL, " ")) {
        if (!strcmp(t, "|")) { if (len) { line++; len = 0; } if (line > 2) break; continue; }
        int tl = (int)strlen(t);
        if (tl > 25) { tl = 25; t[25] = 0; }
        if (len && len + 1 + tl > 25) { line++; len = 0; }
        if (line > 2) break;
        if (len) q[line][len++] = ' ';
        memcpy(q[line] + len, t, tl); len += tl;
    }
    if (q[0][0]) g_nq++;
}
static void quotes_load(void)
{
    g_nq = 0;
    char mb[MAX_PATH]; const char *m = mod_file("akuma_quotes.txt", mb);
    FILE *f = m == mb ? fopen(m, "r") : NULL;
    if (f) {
        char l[512];
        while (fgets(l, sizeof l, f)) {
            char *p = l; while (*p == ' ' || *p == '\t') p++;
            if (*p == '#' || *p == '\n' || *p == '\r' || !*p) continue;
            p[strcspn(p, "\r\n")] = 0;
            /* '|' inside a quote: split into separate words around it so the wrapper sees the break */
            char s[600]; int k = 0;
            for (char *c = p; *c && k < 590; c++) { if (*c == '|') { s[k++] = ' '; s[k++] = '|'; s[k++] = ' '; } else s[k++] = *c; }
            s[k] = 0;
            quote_add(s);
        }
        fclose(f);
        lg("akuma quotes: %d from mods\\akuma_quotes.txt", g_nq);
    }
    if (!g_nq) for (unsigned i = 0; i < sizeof g_akuma_quotes_def / sizeof *g_akuma_quotes_def; i++) quote_add(g_akuma_quotes_def[i]);
}
/* finds the quote table from its first line (Ryu's) and points Akuma's entry (the 21st) at a quote */
static void quotes_pick(void)
{
    if (!g_q_slot || !g_nq) return;
    static int last = -1;
    int i = g_nq > 1 ? rand() % g_nq : 0;
    if (g_nq > 1 && i == last) i = (i + 1) % g_nq;
    last = i;
    for (int l = 0; l < 3; l++) {
        static char blank[2] = " ";
        G32(g_q_slot + 4 * l) = (uint32_t)(uintptr_t)(g_q[i][l][0] ? g_q[i][l] : blank);
    }
}
static void quotes_install(void)
{
    static const char first[] = "YOU MUST DEFEAT SHENG";
    uint8_t *c = G(0x200000), *e = G(0x2f0000) - 64, *s = NULL;
    for (uint8_t *q = c; q < e; q++) if (q[0] == 'Y' && !memcmp(q, first, sizeof first - 1)) { s = q; break; }
    if (!s) { lg("akuma quotes: quote table not found"); return; }
    uint32_t a = (uint32_t)(uintptr_t)s;
    for (uint8_t *q = c; q < e; q += 4)
        if (*(uint32_t *)q == a) {
            uint32_t t = (uint32_t)(q - c) + 0x200000, slot = t + 20 * 12;
            /* Akuma's entry: three lines of spaces */
            const char *l0 = (const char *)(uintptr_t)G32(slot);
            if ((uintptr_t)l0 < (uintptr_t)c || (uintptr_t)l0 >= (uintptr_t)e || l0[0] != ' ' || l0[5] != ' ') break;
            g_q_slot = slot;
            break;
        }
    lg("akuma quotes: %s %06x", g_q_slot ? "Akuma's entry at" : "Akuma's entry not found", g_q_slot);
    if (!g_q_slot) return;
    quotes_load();
    srand(GetTickCount());
    quotes_pick();
}
/* once per tick: a new quote when a round starts (both health bars full again) */
static void quotes_frame(void)
{
    if (!g_q_slot || !g_pbase[0]) return;
    static int full_prev;
    int full = G16(g_pbase[0] + 0xd1) == 144 && G16(g_pbase[1] + 0xd1) == 144;
    if (full && !full_prev) quotes_pick();
    full_prev = full;
}
