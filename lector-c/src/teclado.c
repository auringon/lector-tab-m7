/* Teclado en pantalla propio (para claves de WiFi y busquedas). Campo arriba, teclas abajo (ver ESTADO.md, "Teclado"). */
#include "ui.h"
#include <string.h>
#include <stdio.h>

#define KY 696          /* arriba de la primera fila */
#define KP 72           /* paso entre filas */
static char titulo[80], texto[128]; static int oculto, mayus, simbolos, largo;
static void (*cb_ok)(const char *); static void (*cb_no)(void); static const Pantalla *previa;

static const char *F1[2] = { "qwertyuiop", "1234567890" };
static const char *F2[2] = { "asdfghjklñ", "-/:;()$&@\"" };
static const char *F3[2] = { "zxcvbnm", ".,?!'#%*+=" };
#define CW 58.4

static int ulen(unsigned char b) { return b >= 0xf0 ? 4 : b >= 0xe0 ? 3 : b >= 0xc0 ? 2 : 1; }
/* x de la tecla col de la fila f; ancho 54 */
static int kx(int fila, int col) { return (int)(8 + (fila == 2 ? 1.5 * CW : 0) + col * CW + 2); }
static void tecla(int x, int y, int w, int h, const char *t, unsigned ico, int tipo) { /* tipo 0 normal, 1 funcion, 2 principal */
    u32 fondo = tipo == 2 ? T->acc : tipo == 1 ? T->line : T->card;
    g_rr_borde(x, y, w, h, 12, fondo, tipo == 2 ? T->acc : T->line);
    u32 c = tipo == 2 ? T->onacc : T->tx;
    if (ico) g_icono(ico, x + w / 2, y + h / 2, 22, c);
    else g_caja(g_inter(g_ancho(g_inter(22, 0), t) > w - 10 ? 17 : 22, tipo != 0), x, y, w, h, 1, t, c);
}
static void k_dibujar(void) {
    ui_fondo();
    g_icono(0xF00D, 36, 76, 22, T->tx);
    g_caja(g_inter(18, 1), 80, 48, 440, 56, 1, titulo, T->tx);
    g_rr_borde(24, 112, 552, 72, 12, T->card, T->acc); g_rr_borde(25, 113, 550, 70, 11, T->card, T->acc);
    int n = (int)strlen(texto), w, x = 44;
    if (oculto) {
        int pts = 0; for (int i = 0; i < n; ) { i += ulen((unsigned char)texto[i]); pts++; }
        int mx = (552 - 40 - 4) / 18; int ini = pts > mx ? pts - mx : 0;
        for (int i = ini; i < pts; i++) g_rr(x + (i - ini) * 18, 142, 12, 12, 6, T->tx);
        w = (pts - ini) * 18;
    } else {
        Fuente *f = g_inter(22, 0); w = g_ancho(f, texto);
        if (w > 552 - 40 - 6) x = 576 - 20 - 6 - w;
        g_caja(f, x, 112, w + 4, 72, 0, texto, T->tx);
    }
    g_rect(x + w + 3, 132, 2, 32, T->acc);
    g_rect(0, KY - 8, AN, AL - KY + 8, T->surf); g_rect(0, KY - 8, AN, 1, T->line);
    const char *r[3] = { F1[simbolos], F2[simbolos], F3[simbolos] };
    for (int f = 0; f < 3; f++) for (int c = 0, col = 0; r[f][c]; col++) {
        int l = ulen((unsigned char)r[f][c]); char t[8]; memcpy(t, r[f] + c, l); t[l] = 0;
        if (mayus && !simbolos && l == 1) t[0] -= 32;
        else if (mayus && !simbolos && !memcmp(t, "ñ", 2)) memcpy(t, "Ñ", 3);
        tecla(kx(f, col), KY + f * KP, 54, 64, t, 0, 0); c += l;
    }
    tecla(10, KY + 2 * KP, 84, 64, "", 0xF062, mayus ? 2 : 1);
    tecla(kx(2, 7), KY + 2 * KP, 84, 64, "", 0xF177, 1);
    int y = KY + 3 * KP;
    tecla(10, y, 92, 64, simbolos ? "abc" : "123", 0, 1);
    tecla(108, y, 600 - 108 - 10 - 134, 64, "espacio", 0, 0);
    tecla(600 - 10 - 128, y, 128, 64, "OK", 0, 2);
}
static void salir_teclado(void (*f)(const char *), int ok) { void (*no)(void) = cb_no;
    int borrar = oculto;
    ir(previa); if (ok) { if (f) f(texto); } else if (no) no();
    if (borrar) { volatile char *p = texto; for (size_t i = 0; i < sizeof texto; i++) p[i] = 0; largo = 0; }
}
static void k_tocar(int x, int y) {
    if (y < 112 && x < 80 && y > 40) { salir_teclado(NULL, 0); return; }
    if (y < KY - 8) return;
    int fila = (y - KY) / KP; if (fila < 0 || fila > 3 || (y - KY) % KP >= 66) return;
    if (fila == 3) {
        if (x < 104) { simbolos = !simbolos; return; }
        if (x >= 600 - 140) { salir_teclado(cb_ok, 1); return; }
        if (largo < 120) { texto[largo++] = ' '; texto[largo] = 0; }
        return;
    }
    if (fila == 2 && x < 98) { mayus = !mayus; return; }
    if (fila == 2 && x >= kx(2, 7) - 2) { if (largo) { do largo--; while (largo > 0 && (texto[largo] & 0xc0) == 0x80); texto[largo] = 0; } return; }
    const char *r[3] = { F1[simbolos], F2[simbolos], F3[simbolos] };
    int col = (int)((x - 8 - (fila == 2 ? 1.5 * CW : 0)) / CW); if (col < 0) return;
    const char *p = r[fila]; int k = 0;
    while (*p && k < col) { p += ulen((unsigned char)*p); k++; }
    if (!*p) return;
    int l = ulen((unsigned char)*p);
    if (largo + l > 120) return;
    memcpy(texto + largo, p, l);
    if (mayus && !simbolos) { if (l == 1) texto[largo] -= 32; else if (!memcmp(p, "ñ", 2)) memcpy(texto + largo, "Ñ", 2); }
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
