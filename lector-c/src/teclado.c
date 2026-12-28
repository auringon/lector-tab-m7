/* Teclado en pantalla propio (para claves de WiFi y busquedas). Pantalla completa: campo arriba, teclas abajo. */
#include "ui.h"
#include <string.h>
#include <stdio.h>

#define KY (AL - 430)
static char titulo[80], texto[128]; static int oculto, mayus, simbolos, largo;
static void (*cb_ok)(const char *); static void (*cb_no)(void); static const Pantalla *previa;

static const char *F1[2] = { "qwertyuiop", "1234567890" };
static const char *F2[2] = { "asdfghjklñ", "-/:;()$&@\"" };
static const char *F3[2] = { "zxcvbnm", ".,?!'#%*+=" };
#define NT 10
static int KW = AN / NT;

static void tecla_rect(int fila, int col, int *x, int *y, int *w, int *h, int nf) {
    (void)nf;
    *x = col * KW; *y = KY + 40 + fila * 76; *w = KW; *h = 70;
    if (fila == 2) { *x = KW + col * KW; }
}
static void tecla(int x, int y, int w, int h, const char *t, int fuerte) {
    g_redondo(x + 3, y + 3, w - 6, h - 6, 10, fuerte ? C_TEXTO : C_PANEL);
    { Fuente *f = g_ancho(F_NEG, t) > w - 8 ? F_PEQ : F_NEG; g_texto_c(f, x + w / 2, y + (h - g_alto(f)) / 2, t, fuerte ? C_FONDO : C_TEXTO); }
}
static void k_dibujar(void) {
    g_rect(0, 0, AN, AL, C_FONDO);
    cab_dibujar(titulo, NULL);
    g_redondo_borde(22, 120, AN - 44, 70, 12, 2, C_TEXTO, C_FONDO);
    char v[140]; int n = (int)strlen(texto);
    if (oculto && n) { for (int i = 0; i < n && i < 100; i++) v[i] = '*'; v[n < 100 ? n : 100] = 0; } else snprintf(v, sizeof v, "%s", texto);
    int w = g_ancho(F_UI, v), x = 38; if (w > AN - 100) x = AN - 62 - w;
    g_texto(F_UI, x, 140, v, C_TEXTO); g_rect(x + w + 2, 138, 2, 30, C_TEXTO);
    int s = simbolos;
    const char *r[3] = { F1[s], F2[s], F3[s] };
    for (int f = 0; f < 3; f++) for (int c = 0; r[f][c] || (f == 1 && 0); ) {
        /* caracteres UTF-8 (la enie): avanzar por codepoint */
        unsigned char b = (unsigned char)r[f][c]; int l = b >= 0xf0 ? 4 : b >= 0xe0 ? 3 : b >= 0xc0 ? 2 : 1;
        char t[8]; memcpy(t, r[f] + c, l); t[l] = 0;
        int col = 0; for (int k = 0; k < c; ) { unsigned char bb = (unsigned char)r[f][k]; k += bb >= 0xf0 ? 4 : bb >= 0xe0 ? 3 : bb >= 0xc0 ? 2 : 1; col++; }
        int tx, ty, tw, th; tecla_rect(f, col, &tx, &ty, &tw, &th, 0);
        if (mayus && !s && l == 1) t[0] -= 32;
        tecla(tx, ty, tw, th, t, 0); c += l;
    }
    tecla(0, KY + 40 + 2 * 76, KW, 70, "", mayus);
    g_flecha(KW / 2, KY + 40 + 2 * 76 + 35, 12, 2, mayus ? C_FONDO : C_TEXTO);
    tecla(AN - KW, KY + 40 + 2 * 76, KW, 70, "", 0);
    g_flecha(AN - KW / 2 - 6, KY + 40 + 2 * 76 + 35, 12, 0, C_TEXTO); g_rect(AN - KW / 2 - 4, KY + 40 + 2 * 76 + 33, 18, 4, C_TEXTO);
    int y = KY + 40 + 3 * 76;
    tecla(3, y, 100, 70, simbolos ? "abc" : "123", 0);
    tecla(103, y, AN - 103 - 200 - 3, 70, "espacio", 0);
    tecla(AN - 203, y, 100, 70, "Cancelar", 0); tecla(AN - 103, y, 100, 70, "OK", 1);
}
static void k_tocar(int x, int y) {
    if (y < KY + 40) return;
    int fila = (y - KY - 40) / 76;
    if (fila == 3) {
        if (x < 103) { simbolos = !simbolos; return; }
        if (x >= AN - 103) { ir(previa); if (cb_ok) cb_ok(texto); return; }
        if (x >= AN - 203) { ir(previa); if (cb_no) cb_no(); return; }
        if (largo < 120) { texto[largo++] = ' '; texto[largo] = 0; }
        return;
    }
    if (fila > 2) return;
    if (fila == 2 && x >= AN - KW) { if (largo) { do largo--; while (largo > 0 && (texto[largo] & 0xc0) == 0x80); texto[largo] = 0; } return; }
    if (fila == 2 && x < KW) { mayus = !mayus; return; }
    const char *r[3] = { F1[simbolos], F2[simbolos], F3[simbolos] };
    int col = fila == 2 ? (x - KW) / KW : x / KW; if (fila == 2 && x < KW) return;
    const char *p = r[fila]; int k = 0;
    while (*p && k < col) { unsigned char bb = (unsigned char)*p; p += bb >= 0xf0 ? 4 : bb >= 0xe0 ? 3 : bb >= 0xc0 ? 2 : 1; k++; }
    if (!*p || col < 0) return;
    unsigned char b = (unsigned char)*p; int l = b >= 0xf0 ? 4 : b >= 0xe0 ? 3 : b >= 0xc0 ? 2 : 1;
    if (largo + l > 120) return;
    memcpy(texto + largo, p, l); if (mayus && !simbolos && l == 1) texto[largo] -= 32;
    largo += l; texto[largo] = 0;
    if (mayus) mayus = 0;
}
Pantalla P_teclado = { k_dibujar, k_tocar, NULL, NULL, NULL, NULL };

void teclado_abrir(const char *t, const char *inicial, int clave, void (*ok)(const char *), void (*cancelar)(void)) {
    snprintf(titulo, sizeof titulo, "%s", t); snprintf(texto, sizeof texto, "%s", inicial ? inicial : "");
    largo = (int)strlen(texto); oculto = clave; mayus = simbolos = 0; cb_ok = ok; cb_no = cancelar;
    if (actual != &P_teclado) previa = actual;
    ir(&P_teclado);
}
