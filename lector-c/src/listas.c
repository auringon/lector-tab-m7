/* Biblioteca (grilla y lista, busqueda, filtros) e Historial (ver DISENO-UI.md). */
#define _GNU_SOURCE
#include "ui.h"
#include "tapas.h"
#include <ctype.h>
#include <limits.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>

typedef struct { char ruta[700], titulo[160], autor[100], ext[8]; int estado; double pct; } Libro; /* estado: 0 sin leer, 1 leyendo, 2 terminado */
static Libro *libs; static int nlibs, caplibs;
static int *vista, nvista;           /* indices filtrados */
static int modo_lista, filtro, cuentas[3];
static char consulta[80];
static Despl d_bib, d_hist;
int audio_historial(char *ruta, int n, char *titulo, int nt, double *frac, int i);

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
            if (x != y) return x < y ? -1 : 1;
            a = ea; b = eb; continue;
        }
        int ca = tolower((unsigned char)*a), cb = tolower((unsigned char)*b);
        if (ca != cb) return ca < cb ? -1 : 1;
        a++; b++;
    }
    return *a ? 1 : *b ? -1 : 0;
}
static int cmp_libro(const void *p, const void *q) { return ncmp(((const Libro *)p)->titulo, ((const Libro *)q)->titulo); }

static void recorrer(const char *dir, int nivel) {
    DIR *d = opendir(dir); if (!d || nivel > 6) { if (d) closedir(d); return; }
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        if (nivel == 0 && (!strcmp(e->d_name, "Musica") || !strcmp(e->d_name, "Audiolibros"))) continue;
        char r[700]; if (snprintf(r, sizeof r, "%s/%s", dir, e->d_name) >= (int)sizeof r) continue;
        struct stat st; if (stat(r, &st)) continue;
        if (S_ISDIR(st.st_mode)) { recorrer(r, nivel + 1); continue; }
        if (!S_ISREG(st.st_mode) || !es_libro(e->d_name)) continue;
        char rp[PATH_MAX]; const char *ruta = realpath(r, rp) ? rp : r;
        if (strlen(ruta) >= sizeof libs[0].ruta) continue;
        if (nlibs == caplibs) { caplibs = caplibs ? caplibs * 2 : 64; libs = XREALLOC(libs, caplibs * sizeof *libs); }
        Libro *l = &libs[nlibs++]; memset(l, 0, sizeof *l);
        strcpy(l->ruta, ruta);
        ui_titulo_libro(l->ruta, l->titulo, sizeof l->titulo);
        snprintf(l->autor, sizeof l->autor, "%s", ui_autor_libro(l->ruta));
        const char *x = strrchr(e->d_name, '.'); snprintf(l->ext, sizeof l->ext, "%s", x ? x + 1 : "");
        for (char *c = l->ext; *c; c++) *c = toupper((unsigned char)*c);
        Reg *g = est_buscar(l->ruta);
        if (g) { l->pct = pct_de(g); l->estado = l->pct >= 0.98 ? 2 : 1; }
        cuentas[l->estado]++;
    }
    closedir(d);
}
static int cuenta(int estado) { return estado < 0 ? nlibs : cuentas[estado]; }
static void filtrar(void) {
    free(vista); vista = XMALLOC((nlibs + 1) * sizeof *vista); nvista = 0;
    for (int i = 0; i < nlibs; i++) {
        if (filtro == 1 && libs[i].estado != 1) continue;
        if (filtro == 2 && libs[i].estado != 0) continue;
        if (filtro == 3 && libs[i].estado != 2) continue;
        if (consulta[0] && !strcasestr(libs[i].titulo, consulta) && !strcasestr(libs[i].autor, consulta)) continue;
        vista[nvista++] = i;
    }
    d_bib.off = 0;
}
static void escanear(void) {
    nlibs = 0; memset(cuentas, 0, sizeof cuentas); recorrer(LIBROS, 0);
    if (nlibs > 1) qsort(libs, nlibs, sizeof *libs, cmp_libro);
    filtrar();
    const char **rs = XMALLOC((nlibs + 1) * sizeof *rs); int n = 0;
    for (int i = 0; i < nlibs; i++) rs[n++] = libs[i].ruta;
    tapas_fondo(rs, n); free(rs);
}
static void bib_entrar(void) { escanear(); }

static void cabecera_bib(void) {
    g_rect(0, 0, AN, 244, T->bg); ui_estado();
    ui_titulo("Biblioteca");
    g_rr_borde(464, 48, 112, 56, 12, T->card, T->line);
    g_rr(modo_lista ? 520 : 468, 52, 52, 48, 8, T->accsoft);
    g_icono(0xF00A, 494, 76, 22, modo_lista ? T->tx2 : T->acc);
    g_icono(0xF03A, 548, 76, 22, modo_lista ? T->acc : T->tx2);
    g_rr_borde(24, 112, 552, 56, 12, T->card, T->line);
    g_icono(0xF002, 52, 140, 20, T->tx2);
    g_caja(g_inter(18, 0), 80, 112, 480, 56, 0, consulta[0] ? consulta : "Buscar título o autor", consulta[0] ? T->tx : T->tx2);
    const char *nom[4] = { "Todos", "Leyendo", "Sin leer", "Terminados" }; int ns[4] = { -1, 1, 0, 2 };
    int x = 24;
    for (int i = 0; i < 4; i++) { char b[40]; snprintf(b, sizeof b, "%s %d", nom[i], cuenta(ns[i])); x += ui_chip(x, 184, b, filtro == i) + 8; }
}
static const char *estado_txt[3] = { "Sin leer", "Leyendo", "Terminado" };
static void bib_dibujar(void) {
    g_rect(0, 0, AN, AL, T->bg);
    int y0 = 252, vis = NAV_Y - y0;
    int pitch = modo_lista ? 96 : 334, cols = modo_lista ? 1 : 3;
    int filas = (nvista + cols - 1) / cols;
    d_bib.visible = vis; d_bib.contenido = filas * pitch + (modo_lista ? 0 : 0); despl_limitar(&d_bib);
    int primera = d_bib.off / pitch;
    for (int k = (primera > 0 ? primera - 1 : 0) * cols; k < nvista; k++) {
        Libro *l = &libs[vista[k]]; int fila = k / cols, col = k % cols;
        int y = y0 + fila * pitch - d_bib.off; if (y > NAV_Y) break;
        if (y + pitch < y0 - 16) continue;
        if (!modo_lista) {
            int x = 24 + col * 192;
            ui_portada(x, y, 168, 252, 8, l->ruta, l->titulo, l->autor, vista[k]);
            if (l->estado == 1) { ui_barra(x + 8, y + 252 - 14, 152, 4, l->pct); }
            if (l->estado == 0) { g_rr(x + 8, y + 9, g_ancho(g_inter(14, 1), "Nuevo") + 24, 24, 12, T->acc); g_caja(g_inter(14, 1), x + 8, y + 9, g_ancho(g_inter(14, 1), "Nuevo") + 24, 24, 1, "Nuevo", T->onacc); }
            g_parrafo(g_inter(16, 1), x, y + 260, 168, 20, 0, l->titulo, T->tx, 2);
            g_caja(g_inter(14, 0), x, y + 300, 168, 18, 0, l->autor, T->tx2);
        } else {
            ui_portada(24, y + 2, 56, 84, 4, l->ruta, l->titulo, l->autor, vista[k]);
            if (l->estado == 1) ui_barra(28, y + 2 + 84 - 10, 48, 4, l->pct);
            g_caja(g_inter(19, 1), 96, y + 8, 392, 28, 0, l->titulo, T->tx);
            g_caja(g_inter(16, 0), 96, y + 36, 392, 24, 0, l->autor, T->tx2);
            char m[60]; snprintf(m, sizeof m, "%s · %s", l->ext, estado_txt[l->estado]);
            g_caja(g_inter(15, 0), 96, y + 60, 392, 22, 0, m, T->tx2);
            if (l->estado == 2) g_icono(0xF00C, 560, y + 22, 20, T->tx2);
            else if (l->estado) { char p[16]; snprintf(p, sizeof p, "%d %%", (int)(l->pct * 100 + .5)); g_caja(g_inter(17, 1), 496, y + 8, 80, 28, 2, p, T->acc); }
            g_rect(96, y + 95, AN - 96 - 24, 1, T->line);
        }
    }
    if (!nvista) g_caja(g_inter(18, 0), 24, 400, 552, 40, 1, nlibs ? "Ningún libro coincide" : "No hay libros en la biblioteca", T->tx2);
    cabecera_bib();
    nav_dibujar(1);
}
static void buscar_ok(const char *t) { snprintf(consulta, sizeof consulta, "%s", t); filtrar(); redibujar(); }
static void bib_tocar(int x, int y) {
    if (nav_tocar(x, y)) return;
    if (y >= 48 && y < 104 && x >= 464 && x < 576) { modo_lista = x >= 520; d_bib.off = 0; return; }
    if (y >= 112 && y < 168) { teclado_abrir("Buscar libro", consulta, 0, buscar_ok, NULL); return; }
    if (y >= 180 && y < 240) {
        const char *nom[4] = { "Todos", "Leyendo", "Sin leer", "Terminados" }; int ns[4] = { -1, 1, 0, 2 }, cx = 24;
        for (int i = 0; i < 4; i++) {
            char b[40]; snprintf(b, sizeof b, "%s %d", nom[i], cuenta(ns[i])); int w = g_ancho(g_inter(17, 1), b) + 32;
            if (x >= cx - 4 && x < cx + w + 4) { filtro = i; filtrar(); return; }
            cx += w + 8;
        }
        return;
    }
    if (y < 252 || y >= NAV_Y) return;
    int pitch = modo_lista ? 96 : 334, cols = modo_lista ? 1 : 3;
    int fila = (y - 252 + d_bib.off) / pitch, col = modo_lista ? 0 : (x - 24) / 192;
    if (!modo_lista && (x - 24) % 192 >= 168) return;
    int k = fila * cols + col;
    if (col < 0 || col >= cols || k < 0 || k >= nvista) return;
    char r[700]; snprintf(r, sizeof r, "%s", libs[vista[k]].ruta); abrir_libro(r);
}
static void bib_arr(int x, int y, int dx, int dy, int fase) { (void)x; (void)y; (void)dx; despl_arrastrar(&d_bib, dy, fase); }
static void bib_reloj(void) { /* portadas nuevas / libros nuevos (el avance del hijo lo hace el bucle principal) */
    if (tapas_hubo_cambio()) redibujar();
    static time_t visto; struct stat st; if (stat(LIBROS, &st)) return;
    if (visto && st.st_mtime != visto) { escanear(); redibujar(); }
    visto = st.st_mtime;
}
Pantalla P_bib = { bib_dibujar, bib_tocar, bib_arr, bib_reloj, bib_entrar, NULL };

/* ---------- historial ---------- */
typedef struct { char ruta[700], titulo[160], detalle[120]; double pct; int audio; int grupo; long t; } Fila;
static Fila *filas; static int nfilas; static int hfiltro;
static const char *GRUPOS[4] = { "Hoy", "Ayer", "Esta semana", "Antes" };
static const char *DSEM[7] = { "domingo", "lunes", "martes", "miércoles", "jueves", "viernes", "sábado" };
static void armar_historial(void) {
    free(filas); filas = XCALLOC(nhist + 64, sizeof *filas); nfilas = 0;
    time_t ahora = time(NULL), t0 = ahora; struct tm *local = localtime(&ahora);
    if (local) { struct tm hoy = *local; hoy.tm_hour = hoy.tm_min = hoy.tm_sec = 0; t0 = mktime(&hoy); }
    for (int i = 0; i < nhist && hfiltro != 2; i++) {
        Reg *r = &hist[i]; Fila *f = &filas[nfilas++];
        snprintf(f->ruta, sizeof f->ruta, "%s", r->ruta); ui_titulo_libro(r->ruta, f->titulo, sizeof f->titulo);
        f->pct = pct_de(r); f->t = r->t;
        char cuando[40];
        time_t rt = r->t; struct tm *m = localtime(&rt);
        if (!m) { snprintf(cuando, sizeof cuando, "—"); f->grupo = 3; }
        else if (r->t >= t0) { long d = r->t > ahora ? 0 : (long)difftime(ahora, rt); if (d < 3600) snprintf(cuando, sizeof cuando, "hace %ld min", d / 60 + 1); else snprintf(cuando, sizeof cuando, "hace %ld h", d / 3600); f->grupo = 0; }
        else if (r->t >= t0 - 86400) { snprintf(cuando, sizeof cuando, "ayer %02d:%02d", m->tm_hour, m->tm_min); f->grupo = 1; }
        else if (r->t >= t0 - 6 * 86400) { snprintf(cuando, sizeof cuando, "%s", DSEM[m->tm_wday]); f->grupo = 2; }
        else { snprintf(cuando, sizeof cuando, "%d/%d", m->tm_mday, m->tm_mon + 1); f->grupo = 3; }
        int pg = r->importado ? (int)(r->pct * (r->total > 1 ? r->total - 1 : 0)) + 1 : r->pagina + 1;
        if (f->pct >= 0.98) snprintf(f->detalle, sizeof f->detalle, "Terminado · %s", cuando);
        else if (r->total > 0) snprintf(f->detalle, sizeof f->detalle, "Pág. %d de %d · %s", pg, r->total, cuando);
        else snprintf(f->detalle, sizeof f->detalle, "%s", cuando);
    }
    for (int i = 0; hfiltro != 1; i++) {
        double fr; Fila *f = &filas[nfilas];
        if (nfilas >= nhist + 64 || !audio_historial(f->ruta, sizeof f->ruta, f->titulo, sizeof f->titulo, &fr, i)) break;
        fr = !(fr >= 0) ? 0 : fr > 1 ? 1 : fr;
        f->pct = fr; f->audio = 1; f->grupo = 4; snprintf(f->detalle, sizeof f->detalle, "Audio · %d %%", (int)(fr * 100 + .5)); nfilas++;
    }
}
static void hist_entrar(void) { d_hist.off = 0; armar_historial(); }
static void hist_dibujar(void) {
    g_rect(0, 0, AN, AL, T->bg);
    int y0 = 176, vis = NAV_Y - y0, y = y0 - d_hist.off, total = 0, g_ant = -1;
    for (int i = 0; i < nfilas; i++) {
        Fila *f = &filas[i];
        if (f->grupo != g_ant) {
            g_ant = f->grupo; const char *gn = f->grupo == 4 ? "Audio" : GRUPOS[f->grupo];
            if (y + 36 > y0 - 40 && y < NAV_Y) g_caja(g_inter(15, 1), 24, y, 400, 36, 0, gn, T->tx2);
            y += 36; total += 36;
        }
        if (y + 88 > y0 - 40 && y < NAV_Y) {
            if (f->audio) ui_portada(24, y + 12, 64, 64, 4, NULL, "", "", i); else ui_portada(28, y + 8, 48, 72, 4, f->ruta, f->titulo, "", i);
            g_caja(g_inter(18, 1), 104, y + 10, 380, 28, 0, f->titulo, T->tx);
            g_caja(g_inter(15, 0), 104, y + 40, 380, 24, 0, f->detalle, T->tx2);
            char p[16]; snprintf(p, sizeof p, "%d %%", (int)(f->pct * 100 + .5));
            if (f->pct < 0.98) g_caja(g_inter(17, 1), 496, y + 10, 80, 28, 2, p, T->acc); else g_icono(0xF00C, 560, y + 24, 20, T->tx2);
            g_rect(104, y + 87, 472, 1, T->line);
        }
        y += 88; total += 88;
    }
    d_hist.visible = vis; d_hist.contenido = total; despl_limitar(&d_hist);
    if (!nfilas) g_caja(g_inter(18, 0), 24, 400, 552, 40, 1, "Todavía no abriste nada", T->tx2);
    g_rect(0, 0, AN, y0, T->bg); ui_estado(); ui_titulo("Historial");
    const char *fn[3] = { "Todo", "Libros", "Audio" }; int x = 24;
    for (int i = 0; i < 3; i++) x += ui_chip(x, 112, fn[i], hfiltro == i) + 8;
    nav_dibujar(3);
}
static void hist_tocar(int x, int y) {
    if (nav_tocar(x, y)) return;
    if (y >= 108 && y < 168) {
        const char *fn[3] = { "Todo", "Libros", "Audio" }; int cx = 24;
        for (int i = 0; i < 3; i++) { int w = g_ancho(g_inter(17, 1), fn[i]) + 32; if (x >= cx - 4 && x < cx + w + 4) { hfiltro = i; armar_historial(); d_hist.off = 0; return; } cx += w + 8; }
        return;
    }
    if (y < 176 || y >= NAV_Y) return;
    int yy = 176 - d_hist.off, g_ant = -1;
    for (int i = 0; i < nfilas; i++) {
        if (filas[i].grupo != g_ant) { g_ant = filas[i].grupo; yy += 36; }
        if (y >= yy && y < yy + 88) {
            if (filas[i].audio) musica_abrir(1); else { char r[700]; snprintf(r, sizeof r, "%s", filas[i].ruta); abrir_libro(r); }
            return;
        }
        yy += 88;
    }
}
static void hist_arr(int x, int y, int dx, int dy, int fase) { (void)x; (void)y; (void)dx; despl_arrastrar(&d_hist, dy, fase); }
Pantalla P_hist = { hist_dibujar, hist_tocar, hist_arr, NULL, hist_entrar, NULL };
