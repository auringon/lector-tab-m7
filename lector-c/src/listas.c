/* Biblioteca (carpetas y libros de /root/libros) e Historial. */
#include "ui.h"
#include "estado.h"
#include <ctype.h>
#include <time.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

double pct_de(const Reg *r);
#define RAIZ LIBROS
#define RH 78
typedef struct { char nombre[300]; char ruta[700]; int dir; long tam; } Ent;
static Ent *ents; static int nents, cap_ents;
static char dir_act[700];
static Despl d_bib, d_hist;

static const char *EXTS[] = { "epub", "pdf", "cbz", "xps", "fb2", "mobi", "txt", "html", "htm", NULL };
static int es_libro(const char *n) {
    const char *e = strrchr(n, '.'); if (!e) return 0; e++;
    for (int i = 0; EXTS[i]; i++) if (!strcasecmp(e, EXTS[i])) return 1;
    return 0;
}
static int ncmp(const char *a, const char *b) { /* orden natural: "Vol 2" antes que "Vol 10" */
    while (*a && *b) {
        if (*a >= '0' && *a <= '9' && *b >= '0' && *b <= '9') {
            char *ea, *eb; unsigned long x = strtoul(a, &ea, 10), y = strtoul(b, &eb, 10);
            if (x != y) return x < y ? -1 : 1; a = ea; b = eb; continue;
        }
        int ca = tolower((unsigned char)*a), cb = tolower((unsigned char)*b);
        if (ca != cb) return ca < cb ? -1 : 1; a++; b++;
    }
    return *a ? 1 : *b ? -1 : 0;
}
static int cmp_ent(const void *p, const void *q) {
    const Ent *a = p, *b = q; if (a->dir != b->dir) return b->dir - a->dir; return ncmp(a->nombre, b->nombre);
}
static void escanear(void) {
    nents = 0; DIR *d = opendir(dir_act); if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        if (!strcmp(dir_act, RAIZ) && (!strcmp(e->d_name, "Musica") || !strcmp(e->d_name, "Audiolibros"))) continue;
        Ent t; memset(&t, 0, sizeof t);
        snprintf(t.ruta, sizeof t.ruta, "%s/%s", dir_act, e->d_name);
        struct stat st; if (stat(t.ruta, &st)) continue;
        t.dir = S_ISDIR(st.st_mode); t.tam = st.st_size;
        if (!t.dir && !es_libro(e->d_name)) continue;
        snprintf(t.nombre, sizeof t.nombre, "%s", e->d_name);
        if (!t.dir) { char *x = strrchr(t.nombre, '.'); if (x) *x = 0; }
        if (nents == cap_ents) { cap_ents = cap_ents ? cap_ents * 2 : 64; ents = realloc(ents, cap_ents * sizeof *ents); }
        ents[nents++] = t;
    }
    closedir(d); qsort(ents, nents, sizeof *ents, cmp_ent);
}
static void bib_entrar(void) { if (!dir_act[0]) snprintf(dir_act, sizeof dir_act, "%s", RAIZ); escanear(); d_bib.off = 0; }

static void tam_txt(long t, char *b, size_t n) {
    if (t > 1 << 20) snprintf(b, n, "%.1f MB", t / 1048576.0); else snprintf(b, n, "%ld KB", t / 1024 + 1);
}
static void fila_libro(int y, const char *titulo, const char *sub, double pct, int con_pct) {
    g_texto_ajustado(F_UI, 22, y + 10, AN - 120, titulo, C_TEXTO);
    g_texto_ajustado(F_PEQ, 22, y + 42, AN - 120, sub, C_TENUE);
    if (con_pct) { char s[16]; snprintf(s, sizeof s, "%d %%", (int)(pct * 100)); g_texto(F_PEQ, AN - 22 - g_ancho(F_PEQ, s), y + 14, s, C_TEXTO); }
    g_rect(22, y + RH - 1, AN - 44, 1, C_LINEA);
}

static void bib_dibujar(void) {
    g_rect(0, 0, AN, AL, C_FONDO);
    if (!dir_act[0]) snprintf(dir_act, sizeof dir_act, "%s", RAIZ);
    const char *n = strrchr(dir_act, '/'); n = n && strcmp(dir_act, RAIZ) ? n + 1 : "Biblioteca";
    cab_dibujar(n, NULL);
    int y0 = TOP_H, vis = AL - NAV_H - y0, sube = strcmp(dir_act, RAIZ) != 0;
    g_rect(0, y0 - 1, AN, 1, C_LINEA);
    d_bib.visible = vis; d_bib.contenido = (nents + sube) * RH; despl_limitar(&d_bib);
    for (int k = 0; k < nents + sube; k++) {
        int y = y0 + k * RH - d_bib.off; if (y + RH < y0 || y > y0 + vis) continue;
        if (sube && k == 0) { g_texto(F_UI, 22, y + 26, "◂  Subir", C_TENUE); g_rect(22, y + RH - 1, AN - 44, 1, C_LINEA); continue; }
        Ent *e = &ents[k - sube];
        if (e->dir) { g_texto_ajustado(F_NEG, 22, y + 24, AN - 70, e->nombre, C_TEXTO); g_texto(F_UI, AN - 36, y + 24, "▸", C_TENUE); g_rect(22, y + RH - 1, AN - 44, 1, C_LINEA); }
        else {
            char sub[80], t[24]; const char *x = strrchr(e->ruta, '.'); tam_txt(e->tam, t, sizeof t);
            snprintf(sub, sizeof sub, "%s  ·  %s", x ? x + 1 : "", t);
            for (char *c = sub; *c && *c != ' '; c++) *c = toupper((unsigned char)*c);
            Reg *r = est_buscar(e->ruta);
            fila_libro(y, e->nombre, sub, r ? pct_de(r) : 0, r != NULL);
        }
    }
    if (!nents && !sube) g_texto_c(F_UI, AN / 2, 300, "No hay libros en la biblioteca", C_TENUE);
    barra_despl(&d_bib, y0, vis);
    g_rect(0, y0 - TOP_H, 0, 0, C_FONDO);
    nav_dibujar(1);
}
static void bib_tocar(int x, int y) {
    if (nav_tocar(x, y)) return;
    int sube = strcmp(dir_act, RAIZ) != 0, k = (y - TOP_H + d_bib.off) / RH;
    if (y < TOP_H || k < 0 || k >= nents + sube) return;
    if (sube && k == 0) {
        char *s = strrchr(dir_act, '/'); if (s && s != dir_act) *s = 0;
        escanear(); d_bib.off = 0; return;
    }
    Ent *e = &ents[k - sube];
    if (e->dir) { snprintf(dir_act, sizeof dir_act, "%s", e->ruta); escanear(); d_bib.off = 0; }
    else { char r[700]; snprintf(r, sizeof r, "%s", e->ruta); abrir_libro(r); }
}
static void bib_arr(int x, int y, int dx, int dy, int fase) { (void)x; (void)y; (void)dx; despl_arrastrar(&d_bib, dy, fase); }
static void bib_reloj(void) { /* si aparecen archivos (cable, navegador) se actualiza solo */
    static time_t visto; struct stat st; if (stat(dir_act, &st)) return;
    if (visto && st.st_mtime != visto) { escanear(); redibujar(); }
    visto = st.st_mtime;
}
Pantalla P_bib = { bib_dibujar, bib_tocar, bib_arr, bib_reloj, bib_entrar, NULL };

/* ---------- historial ---------- */
static void hist_dibujar(void) {
    g_rect(0, 0, AN, AL, C_FONDO);
    cab_dibujar("Historial", NULL);
    int y0 = TOP_H, vis = AL - NAV_H - y0;
    g_rect(0, y0 - 1, AN, 1, C_LINEA);
    d_hist.visible = vis; d_hist.contenido = nhist * RH; despl_limitar(&d_hist);
    for (int i = 0; i < nhist; i++) {
        int y = y0 + i * RH - d_hist.off; if (y + RH < y0 || y > y0 + vis) continue;
        char t[300], sub[120]; const char *p = strrchr(hist[i].ruta, '/'); snprintf(t, sizeof t, "%s", p ? p + 1 : hist[i].ruta);
        char *x = strrchr(t, '.'); if (x) *x = 0;
        time_t tt = hist[i].t; struct tm *m = localtime(&tt); char f[40]; strftime(f, sizeof f, "%d/%m %H:%M", m);
        snprintf(sub, sizeof sub, "%s", f);
        fila_libro(y, t, sub, pct_de(&hist[i]), 1);
    }
    if (!nhist) g_texto_c(F_UI, AN / 2, 300, "Todavía no abriste ningún libro", C_TENUE);
    barra_despl(&d_hist, y0, vis);
    nav_dibujar(2);
}
static void hist_tocar(int x, int y) {
    if (nav_tocar(x, y)) return;
    int k = (y - TOP_H + d_hist.off) / RH;
    if (y < TOP_H || k < 0 || k >= nhist) return;
    char r[700]; snprintf(r, sizeof r, "%s", hist[k].ruta); abrir_libro(r);
}
static void hist_arr(int x, int y, int dx, int dy, int fase) { (void)x; (void)y; (void)dx; despl_arrastrar(&d_hist, dy, fase); }
static void hist_entrar(void) { d_hist.off = 0; }
Pantalla P_hist = { hist_dibujar, hist_tocar, hist_arr, NULL, hist_entrar, NULL };
