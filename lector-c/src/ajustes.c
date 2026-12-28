/* Ajustes: brillo, tema, letra, margenes, WiFi, volver a KOReader, apagar y reiniciar. */
#include "ui.h"
#include "estado.h"
#include "doc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

void menu_energia(void);
void menu_reiniciar(void);
#define SX 40
#define SW (AN - 80)
static int brillo_arr;

static void slider(int x, int y, int w, double v) {
    g_redondo(x, y + 8, w, 6, 3, C_LINEA);
    int a = (int)(w * v); if (a < 6) a = 6;
    g_redondo(x, y + 8, a, 6, 3, C_TEXTO);
    g_redondo(x + (int)(w * v) - 14, y - 3, 28, 28, 14, C_TEXTO);
    g_redondo(x + (int)(w * v) - 10, y + 1, 20, 20, 10, C_FONDO);
}
static void fila(int y, const char *t) { g_texto(F_PEQ, 40, y, t, C_TENUE); }

static void a_dibujar(void) {
    char b[100];
    g_rect(0, 0, AN, AL, C_FONDO);
    cab_dibujar("Ajustes", NULL);
    fila(90, "BRILLO"); slider(SX, 126, SW, (aj.brillo - 1) / 254.0);
    snprintf(b, sizeof b, "%d", aj.brillo); g_texto(F_PEQ, AN - 40 - g_ancho(F_PEQ, b), 90, b, C_TEXTO);
    fila(184, "TEMA");
    boton(40, 214, 250, 56, "Claro", !aj.oscuro); boton(AN - 40 - 250, 214, 250, 56, "Oscuro", aj.oscuro);
    fila(298, "TAMAÑO DE LETRA (EPUB)");
    boton(40, 328, 120, 56, "A −", 0); boton(AN - 160, 328, 120, 56, "A +", 0);
    snprintf(b, sizeof b, "%d", aj.em); g_texto_c(F_GRANDE, AN / 2, 336, b, C_TEXTO);
    fila(412, "MÁRGENES (EPUB)");
    boton(40, 442, 120, 56, "−", 0); boton(AN - 160, 442, 120, 56, "+", 0);
    snprintf(b, sizeof b, "%d px", aj.margen); g_texto_c(F_UI, AN / 2, 457, b, C_TEXTO);
    fila(526, "SISTEMA");
    boton(40, 556, 250, 56, "WiFi", 0); boton(AN - 40 - 250, 556, 250, 56, "Música", 0);
    boton(40, 626, 250, 56, "Reiniciar", 0); boton(AN - 40 - 250, 626, 250, 56, "Apagar", 0);
    boton(40, 696, AN - 80, 56, "Volver a KOReader", 0);
    snprintf(b, sizeof b, "Memoria de este lector: %ld MB", doc_rss_kb() / 1024);
    g_texto(F_MINI, 40, 776, b, C_TENUE);
    nav_dibujar(3);
}
static void korea_si(void) { remove("/root/.usar-lector-c"); ui_salir(0); }
static void a_tocar(int x, int y) {
    if (nav_tocar(x, y)) return;
    if (y >= 214 && y < 270) { aj.oscuro = x > AN / 2; g_tema(aj.oscuro); est_guardar_aj(); }
    else if (y >= 328 && y < 384) { if (x < 200 && aj.em > 12) aj.em -= 2; else if (x > AN - 200 && aj.em < 48) aj.em += 2; est_guardar_aj(); }
    else if (y >= 442 && y < 498) { if (x < 200 && aj.margen > 0) aj.margen -= 10; else if (x > AN - 200 && aj.margen < 80) aj.margen += 10; est_guardar_aj(); }
    else if (y >= 556 && y < 612) { if (x < AN / 2) ir(&P_wifi); else ir(&P_musica); }
    else if (y >= 626 && y < 682) { if (x < AN / 2) menu_reiniciar(); else menu_energia(); }
    else if (y >= 696 && y < 752) ui_confirmar("¿Volver a KOReader? Se reinicia la sesión de lectura.", "Volver", korea_si);
}
static void a_arr(int x, int y, int dx, int dy, int fase) {
    if (fase == 0) brillo_arr = (y - dy >= 110 && y - dy < 170);
    if (!brillo_arr) return;
    double v = (x - SX) / (double)SW; if (v < 0) v = 0; if (v > 1) v = 1;
    est_poner_brillo(1 + (int)(v * 254));
    (void)dx;
}
Pantalla P_ajustes = { a_dibujar, a_tocar, a_arr, NULL, NULL, NULL };
