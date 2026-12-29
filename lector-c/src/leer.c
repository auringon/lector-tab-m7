/* Lectura: pagina de texto, barras al tocar el centro, hoja de ajustes de lectura, indice y marcadores (ver DISENO-UI.md). */
#include "ui.h"
#include "doc.h"
#include "tapas.h"
#ifdef USA_X
#include <X11/keysym.h>
#else
#define XK_Right 0xff53
#define XK_Left 0xff51
#define XK_Next 0xff56
#define XK_Prior 0xff55
#define XK_space 0x20
#define XK_m 0x6d
#endif
#include <limits.h>
#include <errno.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define PX 40            /* area de texto 520 x 912 en (40,64) */
#define PY0 64
#define PW 520
#define PH 912
static const int SZ[7] = { 17, 19, 21, 23, 26, 29, 33 };

static Doc *doc; static char ruta[600], titulo[256];
static int pag, npag, em, hay_pdf;
static uint8_t *pbuf; static int pw, ph;
static uint8_t *siguiente;
static int pag_lista = -1, sig_w, sig_h, intentar_precarga;
static const char *operacion;
static long long inicio_ms;
static int acierto;

static long long reloj_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

void leer_presentado(void) {
    if (!operacion) return;
    long long fin = reloj_ms();
    fprintf(stderr, "lector: %s t_ms=%lld duracion_ms=%lld pagina=%d/%d precargada=%d\n",
            operacion, fin, fin - inicio_ms, pag + 1, npag, acierto);
    operacion = NULL;
}

static int barras, hoja, modo_indice, pag_sel = -1, brillo_sel = -1;
static Indice *idx; static int nidx; static Despl didx;
static const Pantalla *volver;
static long ult_guardado; static int sin_guardar;
static int arr_que;  /* que arrastra: 0 nada, 1 pagina, 2 slider de pagina, 3 slider de brillo */
static char ult_busqueda[80];
#define MAXM 64
typedef struct { int pagina, total; } Marcador;
static Marcador mk[MAXM]; static int mkpag[MAXM], nmk;

static int snap(int v) { int b = 0; for (int i = 1; i < 7; i++) if (abs(SZ[i] - v) < abs(SZ[b] - v)) b = i; return b; }

static int pagina_guardada(int p, int total) {
    if (p < 0) return 0;
    if (!hay_pdf && total > 1 && total != npag && p < total) {
        int64_t numerador = (int64_t)p * (npag - 1) + (total - 1) / 2;
        p = (int)(numerador / (total - 1));
    }
    return p < npag ? p : npag - 1;
}

/* ---------- marcadores ---------- */
static void marc_ruta(char *b, size_t n) { snprintf(b, n, "%s/marcadores.tsv", DIRCONF); }
static int marc_leer_pos(const char *s, Marcador *m) {
    long p;
    int total;
    int campos = sscanf(s, "%ld\t%d", &p, &total);
    if (campos != 2) {
        /* En el formato viejo solo los documentos de pagina fija guardaban una pagina. */
        if (campos != 1 || !hay_pdf) return 0;
        total = npag;
    }
    if (p < 0 || p >= total) return 0;
    *m = (Marcador){ (int)p, total };
    return 1;
}
static void marc_resolver(void) {
    for (int i = 0; i < nmk; i++) mkpag[i] = pagina_guardada(mk[i].pagina, mk[i].total);
}
static void marc_cargar(void) {
    nmk = 0; char f[300], l[800]; marc_ruta(f, sizeof f);
    FILE *a = fopen(f, "r"); if (!a) return;
    while (fgets(l, sizeof l, a) && nmk < MAXM) {
        char *t = strchr(l, '\t'); if (!t) continue; *t = 0;
        if (strcmp(l, ruta)) continue;
        if (marc_leer_pos(t + 1, &mk[nmk])) nmk++;
    }
    fclose(a);
    marc_resolver();
}
static void marc_guardar(void) {
    char f[300], tmp[320], l[800]; marc_ruta(f, sizeof f); snprintf(tmp, sizeof tmp, "%s.tmp.XXXXXX", f);
    int fd = mkstemp(tmp); if (fd < 0) return;
    FILE *o = fdopen(fd, "w"); if (!o) { close(fd); unlink(tmp); return; }
    FILE *a = fopen(f, "r");
    int leido = a != NULL || errno == ENOENT;
    if (a) {
        while (fgets(l, sizeof l, a)) {
            char *t = strchr(l, '\t');
            Marcador anterior;
            if (t && (size_t)(t - l) == strlen(ruta) && !strncmp(l, ruta, t - l) &&
                marc_leer_pos(t + 1, &anterior)) continue;
            fputs(l, o);
        }
        leido = !ferror(a);
        fclose(a);
    }
    for (int i = 0; i < nmk; i++) fprintf(o, "%s\t%d\t%d\n", ruta, mk[i].pagina, mk[i].total);
    int ok = leido && !ferror(o) && !fflush(o) && !fsync(fileno(o)); if (fclose(o)) ok = 0;
    if (!ok || rename(tmp, f)) unlink(tmp); /* con el disco lleno no se pisan los marcadores buenos */
}
static int marc_en(int p) { for (int i = 0; i < nmk; i++) if (mkpag[i] == p) return i; return -1; }
static void marc_alternar(void) {
    int i = marc_en(pag);
    if (i >= 0) { memmove(&mk[i], &mk[i + 1], (nmk - i - 1) * sizeof *mk); memmove(&mkpag[i], &mkpag[i + 1], (nmk - i - 1) * sizeof *mkpag); nmk--; ui_mensaje("Marcador quitado"); }
    else if (nmk < MAXM) { mk[nmk] = (Marcador){ pag, npag }; mkpag[nmk++] = pag; ui_mensaje("Marcador guardado"); }
    marc_guardar();
}
static void guardar(int forzar) {
    if (!doc || nhist == 0 || strcmp(hist[0].ruta, ruta)) return;
    Reg *r = &hist[0];
    r->pagina = pag; r->total = npag; r->em = em; r->importado = 0;
    r->pct = npag > 1 ? (double)pag / (npag - 1) : 0; r->t = time(NULL);
    sin_guardar = 1;
    if (forzar || time(NULL) - ult_guardado >= 3) { est_guardar_hist(); ult_guardado = time(NULL); sin_guardar = 0; }
}
static void pintar_pagina(void) {
    acierto = pag == pag_lista;
    if (acierto) {
        uint8_t *anterior = pbuf;
        pbuf = siguiente; siguiente = anterior;
        pw = sig_w; ph = sig_h;
    } else if (!doc_dibujar(doc, pag, pbuf, PW, &pw, &ph)) pw = ph = 0;
    pag_lista = -1;
    intentar_precarga = pag < npag - 1;
}
static void ir_pag(int n) {
    if (n < 0) n = 0;
    if (n >= npag) n = npag - 1;
    if (n == pag) return;
    inicio_ms = reloj_ms(); operacion = "cambio";
    pag = n; pintar_pagina(); guardar(0); redibujar();
}
static const char *capitulo(int p) {
    const char *r = ""; for (int i = 0; i < nidx; i++) if (idx[i].pagina <= p) r = idx[i].titulo; return r;
}
static void cargar_indice(void) { if (idx) doc_indice_liberar(idx, nidx); idx = NULL; nidx = doc_indice(doc, &idx); }

void abrir_libro(const char *r0) {
    char rr[PATH_MAX], r[600];
    char base[PATH_MAX], pre[PATH_MAX + 2];
    if (!realpath(LIBROS, base)) snprintf(base, sizeof base, "%s", LIBROS);
    snprintf(pre, sizeof pre, "%s/", base);
    if (!realpath(r0, rr) || strncmp(rr, pre, strlen(pre))) { ui_mensaje("Ruta de libro no permitida"); return; }
    if (strlen(rr) >= sizeof r) { ui_mensaje("Ruta de libro demasiado larga"); return; }
    strcpy(r, rr);
    long long inicio = reloj_ms();
    ui_ocupado("Abriendo...");
    Reg *g = est_buscar(r);
    int e = g && g->em >= 17 && g->em <= 33 && !g->importado ? SZ[snap(g->em)] : SZ[snap(aj.em)];
    Doc *d = doc_abrir(r, PW, PH, 0, e, aj.letra);
    if (!d) { ui_mensaje("No se pudo abrir el libro"); return; }
    if (doc) { guardar(1); doc_cerrar(doc); }
    pag_lista = -1;
    doc = d; em = e; npag = doc_paginas(d); hay_pdf = !doc_reflujo(d);
    snprintf(ruta, sizeof ruta, "%s", r);
    snprintf(titulo, sizeof titulo, "%s", doc_titulo(d)[0] ? doc_titulo(d) : strrchr(r, '/') ? strrchr(r, '/') + 1 : r);
    if (!pbuf) pbuf = XMALLOC((size_t)PW * PH);
    int p = 0;
    if (g) {
        if (g->importado) p = (int)(g->pct * (npag > 1 ? npag - 1 : 0) + .5);
        else p = pagina_guardada(g->pagina, g->total);
    }
    if (p < 0 || p >= npag) p = 0;
    pag = p; Reg *n = est_tocar(r);
    if (!n->total) { n->total = npag; n->em = em; }
    tapa_crear(r, d);
    cargar_indice(); marc_cargar();
    pintar_pagina(); guardar(1);
    if (actual != &P_leer) volver = actual;
    barras = hoja = modo_indice = 0; pag_sel = brillo_sel = -1;
    inicio_ms = inicio; operacion = "apertura";
    ir(&P_leer);
}
static void cerrar_libro(void) {
    guardar(1);
    if (idx) { doc_indice_liberar(idx, nidx); idx = NULL; nidx = 0; }
    free(siguiente); siguiente = NULL; pag_lista = -1; operacion = NULL;
    doc_cerrar(doc); doc = NULL; barras = hoja = 0;
    ir(volver && volver != &P_leer ? volver : &P_inicio);
}

/* ---------- dibujo ---------- */
static void pie_pagina(void) {
    char b[64];
    g_caja(g_inter(14, 0), 40, 20, 520, 24, 0, capitulo(pag), T->tx2);
    snprintf(b, sizeof b, "pág. %d de %d", pag + 1, npag);
    g_caja(g_inter(14, 0), 40, 992, 300, 24, 0, b, T->tx2);
    snprintf(b, sizeof b, "%d %%", npag > 1 ? pag * 100 / (npag - 1) : 100);
    g_caja(g_inter(14, 0), 460, 992, 100, 24, 2, b, T->tx2);
    g_rect(0, 1021, AN, 3, T->line); g_rect(0, 1021, npag > 1 ? AN * pag / (npag - 1) : AN, 3, T->acc);
}
static void barras_dibujar(void) {
    char b[120]; int ps = pag_sel >= 0 ? pag_sel : pag;
    g_rect(0, 0, AN, 72, T->surf); g_rect(0, 72, AN, 1, T->line);
    g_icono(0xF053, 36, 36, 22, T->tx);
    g_caja(g_inter(18, 1), 80, 0, 376, 72, 1, titulo, T->tx);
    g_icono(0xF02E, 492, 36, 22, marc_en(pag) >= 0 ? T->acc : T->tx2);
    g_icono(0xF03A, 548, 36, 22, T->tx);
    g_rect(0, 856, AN, 168, T->surf); g_rect(0, 856, AN, 1, T->line);
    ui_deslizante(24, 892, 552, npag > 1 ? (double)ps / (npag - 1) : 0);
    const char *cp = capitulo(ps);
    snprintf(b, sizeof b, "%s%spág. %d de %d", cp, cp[0] ? " · " : "", ps + 1, npag);
    g_caja(g_inter(15, 0), 24, 920, 440, 24, 0, b, T->tx2);
    snprintf(b, sizeof b, "%d %%", npag > 1 ? ps * 100 / (npag - 1) : 100);
    g_caja(g_inter(15, 1), 476, 920, 100, 24, 2, b, T->tx);
    const char *et[4] = { "Índice", "Buscar", "Brillo", "Texto" }; unsigned ic[4] = { 0xF03A, 0xF002, 0xF185, 0xF031 };
    for (int i = 0; i < 4; i++) {
        u32 c = i == 3 ? T->acc : T->tx;
        g_icono(ic[i], 75 + i * 150, 972, 24, c);
        g_caja(g_inter(14, 0), i * 150, 994, 150, 20, 1, et[i], i == 3 ? T->acc : T->tx2);
    }
}
static void hoja_dibujar(void) {
    char b[40];
    g_velo(0, 0, AN, 520, 115);
    g_rr_arriba(0, 520, AN, 504, 24, T->surf);
    g_rr(276, 531, 48, 5, 3, T->line);
    g_caja(g_inter(20, 1), 24, 548, 400, 44, 0, "Ajustes de lectura", T->tx);
    g_icono(0xF00D, 548, 570, 22, T->tx2);
    int bs = brillo_sel >= 0 ? brillo_sel : aj.brillo;
    g_caja(g_inter(17, 1), 24, 600, 300, 28, 0, "Brillo", T->tx);
    snprintf(b, sizeof b, "%d %%", bs * 100 / 255); g_caja(g_inter(17, 0), 436, 600, 140, 28, 2, b, T->tx2);
    g_icono(0xF185, 36, 654, 14, T->tx2); g_icono(0xF185, 564, 654, 26, T->tx2);
    ui_deslizante(64, 654, 472, (bs - 1) / 254.0);
    g_caja(g_inter(17, 1), 24, 692, 300, 28, 0, "Tamaño de letra", T->tx);
    snprintf(b, sizeof b, "%d px", em); g_caja(g_inter(17, 0), 436, 692, 140, 28, 2, b, T->tx2);
    g_rr_borde(24, 722, 72, 56, 12, T->card, T->line); g_caja(g_inter(18, 1), 24, 722, 72, 56, 1, "A−", T->tx);
    g_rr_borde(504, 722, 72, 56, 12, T->card, T->line); g_caja(g_inter(24, 1), 504, 722, 72, 56, 1, "A+", T->tx);
    int a = snap(em);
    for (int k = 0; k < 7; k++) { int cx = (int)(128 + 57.33 * k + .5); if (k == a) g_rr(cx - 9, 750 - 9, 18, 18, 9, T->acc); else g_rr(cx - 4, 746, 8, 8, 4, T->line); }
    g_caja(g_inter(17, 1), 24, 796, 300, 28, 0, "Tipografía", T->tx);
    const char *fn[3] = { "Serif", "Sans", "Mono" }; int x = 24;
    for (int i = 0; i < 3; i++) x += ui_chip(x, 828, fn[i], aj.letra == i) + 26;
    g_caja(g_inter(17, 1), 24, 892, 300, 28, 0, "Tema", T->tx);
    const char *tn[3] = { "Papel", "Noche ámbar", "Automático" };
    ui_segmentos(24, 924, 552, tn, 3, aj.oscuro);
}
static void indice_dibujar(void) {
    ui_fondo();
    g_icono(0xF053, 36, 76, 22, T->tx);
    g_caja(g_inter(18, 1), 80, 48, 440, 56, 1, "Índice", T->tx);
    int y0 = 112, vis = AL - y0, RH = 72, nm = nmk;
    int tot = (nm ? 36 + nm * RH : 0) + (nidx ? (nm ? 36 : 0) + nidx * RH : 0);
    didx.contenido = tot; didx.visible = vis; despl_limitar(&didx);
    int y = y0 - didx.off;
    if (nm) { g_caja(g_inter(15, 1), 24, y, 300, 36, 0, "MARCADORES", T->tx2); y += 36;
        for (int i = 0; i < nm; i++, y += RH) if (y + RH > y0 && y < AL) {
            char b[40]; snprintf(b, sizeof b, "Página %d", mkpag[i] + 1);
            g_icono(0xF02E, 44, y + 36, 20, T->acc); g_caja(g_inter(18, 1), 76, y, 400, RH, 0, b, T->tx);
            g_caja(g_inter(15, 0), 476, y, 100, RH, 2, capitulo(mkpag[i]), T->tx2); g_rect(24, y + RH - 1, 552, 1, T->line); } }
    if (nidx) { if (nm) { g_caja(g_inter(15, 1), 24, y, 300, 36, 0, "CAPÍTULOS", T->tx2); y += 36; }
        for (int i = 0; i < nidx; i++, y += RH) if (y + RH > y0 && y < AL) {
            int act = idx[i].pagina <= pag && (i + 1 >= nidx || idx[i + 1].pagina > pag);
            if (act) g_rr(12, y + 4, AN - 24, RH - 8, 12, T->accsoft);
            int sang = idx[i].nivel * 20; if (sang > 60) sang = 60;
            g_caja(g_inter(18, act), 24 + sang, y, 410 - sang, RH, 0, idx[i].titulo, act ? T->acc : T->tx);
            char n[16]; snprintf(n, sizeof n, "%d", idx[i].pagina + 1);
            g_caja(g_inter(16, 0), 476, y, 100, RH, 2, n, T->tx2);
            if (!act) g_rect(24, y + RH - 1, 552, 1, T->line); } }
    if (!nm && !nidx) g_caja(g_inter(18, 0), 24, 400, 552, 40, 1, "Este libro no tiene índice", T->tx2);
    g_rect(0, 0, AN, 112, T->bg); ui_estado();
    g_icono(0xF053, 36, 76, 22, T->tx); g_caja(g_inter(18, 1), 80, 48, 440, 56, 1, "Índice", T->tx);
    barra_despl(&didx, y0, vis);
}
static void leer_dibujar(void) {
    if (modo_indice) { indice_dibujar(); return; }
    g_rect(0, 0, AN, AL, T->bg);
    if (pw) {
        int ox = PX + (PW - pw) / 2, oy = hay_pdf ? PY0 + (PH - ph) / 2 : PY0;
        g_gris(pbuf, pw, ph, PW, ox, oy, pw, ph, T->bg, T->tx, 0);
    } else g_caja(g_inter(18, 0), 40, 400, 520, 40, 1, "No se pudo dibujar la página", T->tx2);
    pie_pagina();
    if (barras) barras_dibujar();
    if (hoja) hoja_dibujar();
}

/* ---------- acciones ---------- */
static void ver_indice(void) {
    modo_indice = 1; barras = hoja = 0; didx.off = 0; int fila = 0;
    for (int i = 0; i < nidx; i++) if (idx[i].pagina <= pag) fila = i;
    didx.off = (nmk ? 36 + nmk * 72 + 36 : 0) + fila * 72 - 220; if (didx.off < 0) didx.off = 0;
    didx.contenido = 100000; didx.visible = 0;
}
static void cambiar_letra(int paso) {
    int n = snap(em) + paso; if (n < 0 || n > 6 || SZ[n] == em) return;
    ui_ocupado("Maquetando...");
    intptr_t m = doc_marca(doc, pag); int total = npag; em = SZ[n]; aj.em = em;
    pag_lista = -1;
    doc_maquetar(doc, em); npag = doc_paginas(doc);
    int p = doc_desde_marca(doc, m);
    pag = p >= 0 ? p : pagina_guardada(pag, total);
    cargar_indice(); marc_resolver();
    pintar_pagina(); guardar(1); est_guardar_aj();
}
static void cambiar_tipografia(int f) {
    if (f == aj.letra) return;
    aj.letra = f; est_guardar_aj();
    if (hay_pdf) return;
    char r[600]; snprintf(r, sizeof r, "%s", ruta);
    guardar(1); doc_cerrar(doc); doc = NULL; abrir_libro(r);
    if (doc) hoja = 1;
    else cerrar_libro();
}
static void buscar_ok(const char *q) {
    if (!q[0]) { redibujar(); return; }
    snprintf(ult_busqueda, sizeof ult_busqueda, "%s", q);
    ui_ocupado("Buscando...");
    int p = doc_buscar(doc, pag, q);
    if (p < 0) ui_mensaje("No se encontró el texto");
    else { barras = 0; ir_pag(p); char b[60]; snprintf(b, sizeof b, "Encontrado en la pág. %d", p + 1); ui_mensaje(b); }
}
static void sheet_brillo(int x) {
    double v = (x - 64) / 472.0; if (v < 0) v = 0; if (v > 1) v = 1;
    brillo_sel = 1 + (int)(v * 254); est_poner_brillo(brillo_sel);
}

static void leer_tocar(int x, int y) {
    if (modo_indice) {
        if (y < 112) { if (x < 80 || y > 60) modo_indice = 0; return; }
        int yy = 112 - didx.off, nm = nmk;
        if (nm) { yy += 36; for (int i = 0; i < nm; i++, yy += 72) if (y >= yy && y < yy + 72) { modo_indice = 0; ir_pag(mkpag[i]); return; } }
        if (nidx) { if (nm) yy += 36; for (int i = 0; i < nidx; i++, yy += 72) if (y >= yy && y < yy + 72) { modo_indice = 0; ir_pag(idx[i].pagina); return; } }
        return;
    }
    if (hoja) {
        if (y < 520) { hoja = 0; redibujar(); return; }
        if (y < 596 && x >= 480) { hoja = 0; return; }
        if (y >= 722 && y < 778) {
            if (x < 100) cambiar_letra(-1); else if (x >= 500) cambiar_letra(1);
            else for (int k = 0; k < 7; k++) { int cx = (int)(128 + 57.33 * k + .5); if (abs(x - cx) < 28) { cambiar_letra(k - snap(em)); break; } }
            return;
        }
        if (y >= 636 && y < 672) { sheet_brillo(x); brillo_sel = -1; return; }
        if (y >= 824 && y < 880) {
            const char *fn[3] = { "Serif", "Sans", "Mono" }; int cx = 24;
            for (int i = 0; i < 3; i++) { int w = g_ancho(g_inter(17, 1), fn[i]) + 32; if (x >= cx && x < cx + w + 13) { cambiar_tipografia(i); break; } cx += w + 26; }
            return;
        }
        if (y >= 924 && y < 980) { int k = (x - 28) / 181; if (k < 0) k = 0; if (k > 2) k = 2; aj.oscuro = k; g_tema(est_noche()); est_guardar_aj(); }
        return;
    }
    if (barras) {
        if (y < 72) {
            if (x < 72) cerrar_libro();
            else if (x >= 464 && x < 520) { marc_alternar(); }
            else if (x >= 520) ver_indice();
            else { barras = 0; }
            return;
        }
        if (y >= 856) {
            if (y >= 940) { int k = x / 150; if (k > 3) k = 3; if (k == 0) ver_indice(); else if (k == 1) teclado_abrir("Buscar en el libro", ult_busqueda, 0, buscar_ok, NULL); else { hoja = 1; barras = 0; } }
            return;
        }
        barras = 0; redibujar(); return;
    }
    if (x < AN * 35 / 100) ir_pag(pag - 1);
    else if (x > AN * 65 / 100) ir_pag(pag + 1);
    else { barras = 1; redibujar(); }
}
static void leer_arrastrar(int x, int y, int dx, int dy, int fase) {
    if (modo_indice) { despl_arrastrar(&didx, dy, fase); return; }
    if (fase == 0) {
        int y0 = y - dy; arr_que = 1;
        if (hoja) arr_que = (y0 >= 630 && y0 < 680) ? 3 : 0;
        else if (barras) arr_que = (y0 >= 870 && y0 < 915) ? 2 : 0;
    }
    if (arr_que == 2) {
        double v = (x - 24) / 552.0; if (v < 0) v = 0; if (v > 1) v = 1;
        pag_sel = (int)(v * (npag - 1) + .5);
        if (fase == 2) { int n = pag_sel; pag_sel = -1; ir_pag(n); }
    } else if (arr_que == 3) { sheet_brillo(x); if (fase == 2) brillo_sel = -1; }
    else if (arr_que == 1 && fase == 2 && abs(dx) > 70 && abs(dx) > abs(dy) * 2) ir_pag(pag + (dx < 0 ? 1 : -1));
}
static void leer_tecla(unsigned long k) {
    if (k == XK_Right || k == XK_Next || k == XK_space) ir_pag(pag + 1);
    else if (k == XK_Left || k == XK_Prior) ir_pag(pag - 1);
    else if (k == XK_m) { barras = !barras; redibujar(); }
}
static void leer_reloj(void) {
    if (sin_guardar && time(NULL) - ult_guardado >= 3) guardar(1);
    if (!intentar_precarga || operacion || barras || hoja || modo_indice || !doc) return;
    intentar_precarga = 0;
    if (!siguiente) siguiente = malloc((size_t)PW * PH);
    if (siguiente && doc_dibujar(doc, pag + 1, siguiente, PW, &sig_w, &sig_h))
        pag_lista = pag + 1;
}
Pantalla P_leer = { leer_dibujar, leer_tocar, leer_arrastrar, leer_reloj, NULL, leer_tecla };
void leer_guardar_todo(void) { if (doc) guardar(1); }
void leer_ir_pagina(int n) { if (doc) { ir_pag(n - 1); barras = hoja = 0; } }
