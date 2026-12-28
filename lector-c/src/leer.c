/* Pantalla de lectura: pagina, toques para pasar, menu inferior, indice, posicion guardada por libro. */
#include "ui.h"
#include "doc.h"
#include "estado.h"
#include "tapas.h"
#include <X11/keysym.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <time.h>

#define ST 38          /* franja de arriba */
#define SB 38          /* franja de abajo */
#define AREA_H (AL - ST - SB)
#define PAD 8
#define PANEL_H 430

static Doc *doc; static char ruta[600], titulo[256];
static int pag, npag, em, hay_pdf;
static uint8_t *pbuf; static int pw, ph;
static int menu, modo_indice, pag_sel = -1, brillo_sel = -1;
static Indice *idx; static int nidx; static Despl didx;
static const Pantalla *volver;
static long ult_guardado; static int sin_guardar;
static int arr_x0, arr_y0, arr_que; /* que arrastra: 0 nada, 1 pagina, 2 slider pagina, 3 slider brillo */

static void guardar(int forzar) {
    if (!doc || nhist == 0 || strcmp(hist[0].ruta, ruta)) return;
    Reg *r = &hist[0];
    r->pagina = pag; r->total = npag; r->em = em; r->marca = doc_marca(doc, pag); r->importado = 0;
    r->pct = npag > 1 ? (double)pag / (npag - 1) : 0; r->t = time(NULL);
    sin_guardar = 1;
    if (forzar || time(NULL) - ult_guardado >= 3) { est_guardar_hist(); ult_guardado = time(NULL); sin_guardar = 0; }
}

static void pintar_pagina(void) {
    if (!doc) return;
    if (!doc_dibujar(doc, pag, pbuf, AN, &pw, &ph)) { pw = ph = 0; }
}

static void ir_pag(int n) {
    if (n < 0) n = 0; if (n >= npag) n = npag - 1;
    if (n == pag) return;
    pag = n; pintar_pagina(); guardar(0); redibujar();
}

void abrir_libro(const char *r0) {
    char rr[PATH_MAX], r[600];
    char base[PATH_MAX], pre[PATH_MAX + 2];
    if (!realpath(LIBROS, base)) snprintf(base, sizeof base, "%s", LIBROS);
    snprintf(pre, sizeof pre, "%s/", base);
    if (!realpath(r0, rr) || strncmp(rr, pre, strlen(pre))) { ui_mensaje("Ruta de libro no permitida"); return; }
    snprintf(r, sizeof r, "%s", rr);
    ui_ocupado("Abriendo...");
    Reg *g = est_buscar(r);
    int e = g && g->em >= 12 && !g->importado ? g->em : aj.em;
    Doc *d = doc_abrir(r, AN, AREA_H - 2 * PAD, aj.margen, e);
    if (!d) { ui_mensaje("No se pudo abrir el libro"); return; }
    if (doc) { guardar(1); doc_cerrar(doc); }
    doc = d; em = e; npag = doc_paginas(d); hay_pdf = !doc_reflujo(d);
    snprintf(ruta, sizeof ruta, "%s", r);
    snprintf(titulo, sizeof titulo, "%s", doc_titulo(d)[0] ? doc_titulo(d) : strrchr(r, '/') ? strrchr(r, '/') + 1 : r);
    if (!pbuf) pbuf = malloc((size_t)AN * AREA_H);
    int p = 0;
    if (g) {
        if (g->importado) p = (int)(g->pct * (npag > 1 ? npag - 1 : 0) + .5);
        else if (g->marca != -1 || hay_pdf) p = hay_pdf ? g->pagina : doc_desde_marca(d, (intptr_t)g->marca);
    }
    if (getenv("LECTOR_DEV")) fprintf(stderr, "abrir %s: g=%p imp=%d pct=%.4f pag=%d marca=%ld npag=%d -> p=%d\n", r, (void *)g, g ? g->importado : -1, g ? g->pct : -1, g ? g->pagina : -1, g ? g->marca : -1, npag, p);
    if (p < 0 || p >= npag) p = 0;
    pag = p; Reg *n = est_tocar(r);
    if (!n->total) { n->total = npag; n->em = em; }
    tapa_crear(r, d);
    pintar_pagina(); guardar(1);
    if (actual != &P_leer) volver = actual;
    menu = modo_indice = 0; pag_sel = brillo_sel = -1;
    if (idx) { doc_indice_liberar(idx, nidx); idx = NULL; nidx = 0; }
    ir(&P_leer);
}

static void cerrar_libro(void) {
    guardar(1);
    if (idx) { doc_indice_liberar(idx, nidx); idx = NULL; nidx = 0; }
    doc_cerrar(doc); doc = NULL; menu = 0;
    ir(volver && volver != &P_leer ? volver : &P_inicio);
}

/* ---------- dibujo ---------- */
static void slider(int x, int y, int w, double v) {
    g_redondo(x, y + 8, w, 6, 3, C_LINEA);
    g_redondo(x, y + 8, (int)(w * v) < 6 ? 6 : (int)(w * v), 6, 3, C_TEXTO);
    g_redondo(x + (int)(w * v) - 13, y - 2, 26, 26, 13, C_TEXTO);
    g_redondo(x + (int)(w * v) - 9, y + 2, 18, 18, 9, C_FONDO);
}
#define SL_X 40
#define SL_W (AN - 80)
#define PY (AL - PANEL_H)

static void menu_dibujar(void) {
    g_rect(0, PY, AN, PANEL_H, C_PANEL); g_rect(0, PY, AN, 2, C_TEXTO);
    char b[120]; int ps = pag_sel >= 0 ? pag_sel : pag;
    snprintf(b, sizeof b, "Página %d de %d  ·  %d %%", ps + 1, npag, npag > 1 ? ps * 100 / (npag - 1) : 100);
    g_texto(F_UI, 40, PY + 18, b, C_TEXTO);
    slider(SL_X, PY + 62, SL_W, npag > 1 ? (double)ps / (npag - 1) : 0);
    int bs = brillo_sel >= 0 ? brillo_sel : aj.brillo;
    g_texto(F_PEQ, 40, PY + 112, "Brillo", C_TENUE);
    slider(SL_X, PY + 146, SL_W, (bs - 1) / 254.0);
    if (!hay_pdf) {
        g_texto(F_PEQ, 40, PY + 196, "Tamaño de letra", C_TENUE);
        snprintf(b, sizeof b, "%d", em); g_texto_c(F_NEG, AN / 2, PY + 232, b, C_TEXTO);
        boton(40, PY + 218, 150, 54, "A −", 0); boton(AN - 40 - 150, PY + 218, 150, 54, "A +", 0);
    } else g_texto(F_PEQ, 40, PY + 196, "PDF: se ajusta al ancho de la pantalla", C_TENUE);
    int by = PY + 300, bw = (AN - 80 - 3 * 12) / 4;
    boton(40, by, bw, 56, "Índice", 0);
    boton(40 + (bw + 12), by, bw, 56, aj.oscuro ? "Claro" : "Oscuro", 0);
    boton(40 + 2 * (bw + 12), by, bw, 56, "Margen", 0);
    boton(40 + 3 * (bw + 12), by, bw, 56, "Cerrar", 1);
    g_texto_c(F_MINI, AN / 2, PY + 372, "Tocá fuera del menú para seguir leyendo", C_TENUE);
}

static void indice_dibujar(void) {
    g_rect(0, 0, AN, AL, C_FONDO);
    cab_dibujar("Índice", NULL);
    g_rect(0, TOP_H - 1, AN, 1, C_LINEA);
    int y0 = TOP_H, vis = AL - y0 - 70, RH = 62;
    didx.contenido = nidx * RH; didx.visible = vis; despl_limitar(&didx);
    for (int i = 0; i < nidx; i++) {
        int y = y0 + i * RH - didx.off; if (y + RH < y0 || y > y0 + vis) continue;
        int act = (i + 1 >= nidx || idx[i + 1].pagina > pag) && idx[i].pagina <= pag;
        if (act) g_rect(0, y, AN, RH, C_SEL);
        g_texto_ajustado(act ? F_NEG : F_UI, 22 + idx[i].nivel * 24, y + 10, AN - 130 - idx[i].nivel * 24, idx[i].titulo, C_TEXTO);
        char n[16]; snprintf(n, sizeof n, "%d", idx[i].pagina + 1);
        g_texto(F_PEQ, AN - 22 - g_ancho(F_PEQ, n), y + 14, n, C_TENUE);
        g_rect(22, y + RH - 1, AN - 44, 1, C_LINEA);
    }
    if (!nidx) g_texto_c(F_UI, AN / 2, 300, "Este libro no tiene índice", C_TENUE);
    g_rect(0, AL - 70, AN, 70, C_FONDO); g_rect(0, AL - 70, AN, 1, C_LINEA);
    boton(AN / 2 - 110, AL - 64, 220, 54, "Volver al libro", 1);
    barra_despl(&didx, y0, vis);
}

static void leer_dibujar(void) {
    g_rect(0, 0, AN, AL, C_FONDO);
    if (modo_indice) { indice_dibujar(); return; }
    int ox = (AN - pw) / 2, oy = ST + PAD;
    if (hay_pdf) oy = ST + (AREA_H - ph) / 2;
    if (pw) g_gris(pbuf, pw, ph, AN, ox, oy, aj.oscuro);
    else g_texto_c(F_UI, AN / 2, 400, "No se pudo dibujar la página", C_TENUE);
    /* franjas */
    char h[16], b[64]; ui_hora(h, sizeof h);
    g_texto_ajustado(F_MINI, 18, 10, AN - 110, titulo, C_TENUE);
    g_texto(F_MINI, AN - 18 - g_ancho(F_MINI, h), 10, h, C_TENUE);
    snprintf(b, sizeof b, "%d / %d", pag + 1, npag);
    g_texto(F_MINI, 18, AL - SB + 12, b, C_TENUE);
    snprintf(b, sizeof b, "%d %%", npag > 1 ? pag * 100 / (npag - 1) : 100);
    g_texto(F_MINI, AN - 18 - g_ancho(F_MINI, b), AL - SB + 12, b, C_TENUE);
    g_rect(0, AL - 3, AN, 3, C_LINEA); g_rect(0, AL - 3, npag > 1 ? AN * pag / (npag - 1) : AN, 3, C_TEXTO);
    if (menu) menu_dibujar();
}

/* ---------- toques ---------- */
static void ver_indice(void) {
    if (!idx && !nidx) { nidx = doc_indice(doc, &idx); }
    modo_indice = 1; menu = 0;
    didx.off = 0;
    for (int i = 0; i < nidx; i++) if (idx[i].pagina <= pag) didx.off = i * 62 - 200;
    despl_limitar(&didx);
}
static void cambiar_letra(int d) {
    int n = em + d; if (n < 12 || n > 48) return;
    ui_ocupado("Maquetando...");
    intptr_t m = doc_marca(doc, pag); em = n; aj.em = n;
    doc_maquetar(doc, em); npag = doc_paginas(doc); pag = doc_desde_marca(doc, m);
    if (idx) { doc_indice_liberar(idx, nidx); idx = NULL; nidx = 0; }
    pintar_pagina(); guardar(1); est_guardar_aj();
}
static void cambiar_margen(void) {
    ui_ocupado("Maquetando...");
    aj.margen = aj.margen >= 60 ? 0 : aj.margen + 20; est_guardar_aj();
    char r[600]; snprintf(r, sizeof r, "%s", ruta);
    int p = pag; (void)p; guardar(1);
    doc_cerrar(doc); doc = NULL;
    abrir_libro(r); menu = 1;
}

static void leer_tocar(int x, int y) {
    if (modo_indice) {
        if (y >= AL - 70) { modo_indice = 0; return; }
        if (y < TOP_H) return;
        int RH = 62, i = (y - TOP_H + didx.off) / RH;
        if (i >= 0 && i < nidx) { modo_indice = 0; ir_pag(idx[i].pagina); }
        return;
    }
    if (menu) {
        if (y < PY) { menu = 0; redibujar(); return; }
        int by = PY + 300, bw = (AN - 80 - 3 * 12) / 4;
        if (!hay_pdf && y >= PY + 218 && y < PY + 272) { if (x < 200) cambiar_letra(-2); else if (x > AN - 200) cambiar_letra(2); return; }
        if (y >= by && y < by + 56) {
            int k = (x - 40) / (bw + 12);
            if (k == 0) ver_indice();
            else if (k == 1) { aj.oscuro = !aj.oscuro; g_tema(aj.oscuro); est_guardar_aj(); }
            else if (k == 2) { if (!hay_pdf) cambiar_margen(); }
            else if (k == 3) cerrar_libro();
        }
        return;
    }
    if (x < AN * 35 / 100) ir_pag(pag - 1);
    else if (x > AN * 65 / 100) ir_pag(pag + 1);
    else { menu = 1; redibujar(); }
}

static void leer_arrastrar(int x, int y, int dx, int dy, int fase) {
    if (modo_indice) { despl_arrastrar(&didx, dy, fase); return; }
    if (fase == 0) {
        arr_x0 = x - dx; arr_y0 = y - dy; arr_que = 1;
        if (menu && arr_y0 >= PY) {
            if (arr_y0 >= PY + 40 && arr_y0 < PY + 100) arr_que = 2;
            else if (arr_y0 >= PY + 124 && arr_y0 < PY + 184) arr_que = 3;
            else arr_que = 0;
        } else if (menu) arr_que = 0;
    }
    if (arr_que == 2 || arr_que == 3) {
        double v = (x - SL_X) / (double)SL_W; if (v < 0) v = 0; if (v > 1) v = 1;
        if (arr_que == 2) {
            pag_sel = (int)(v * (npag - 1) + .5);
            if (fase == 2) { int n = pag_sel; pag_sel = -1; ir_pag(n); }
        } else {
            brillo_sel = 1 + (int)(v * 254);
            est_poner_brillo(brillo_sel);
            if (fase == 2) brillo_sel = -1;
        }
        return;
    }
    if (arr_que == 1 && fase == 2 && abs(dx) > 70 && abs(dx) > abs(dy) * 2) ir_pag(pag + (dx < 0 ? 1 : -1));
}

static void leer_tecla(unsigned long k) {
    if (k == XK_Right || k == XK_Next || k == XK_space) ir_pag(pag + 1);
    else if (k == XK_Left || k == XK_Prior) ir_pag(pag - 1);
    else if (k == XK_m) { menu = !menu; redibujar(); }
}
static void leer_reloj(void) { if (sin_guardar && time(NULL) - ult_guardado >= 3) guardar(1); }
static void leer_entrar(void) { }

Pantalla P_leer = { leer_dibujar, leer_tocar, leer_arrastrar, leer_reloj, leer_entrar, leer_tecla };
void leer_guardar_todo(void) { if (doc) guardar(1); }
