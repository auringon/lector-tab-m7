/* Pantalla de inicio: Leyendo actualmente, Continuar y accesos (musica, wifi, internet...). */
#include "ui.h"
#include "estado.h"
#include "tapas.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void musica_abrir(int audiolibros);
static const char *nombre_corto(const char *ruta, char *b, size_t n) {
    const char *p = strrchr(ruta, '/'); p = p ? p + 1 : ruta;
    snprintf(b, n, "%s", p);
    char *e = strrchr(b, '.'); if (e && strlen(e) <= 6) *e = 0;
    return b;
}
double pct_de(const Reg *r) { return r->pct < 0 ? 0 : r->pct > 1 ? 1 : r->pct; }

typedef struct { const char *txt; int id; } Tile;
static const Tile TILES[8] = { { "Música", 0 }, { "Audiolibros", 1 }, { "WiFi", 2 }, { "Internet", 3 },
                               { "Archivos", 4 }, { "Terminal", 5 }, { "Brillo", 6 }, { "Apagar", 7 } };
#define TX(i) (22 + ((i) % 4) * 141)
#define TY(i) (676 + ((i) / 4) * 118)
#define TW_ 131
#define TH_ 106
#define CARD_Y 104
#define ROW_Y 346
#define ROW_H 68
#define NROWS 4

static void apagar_si(void) { apagar("apagar"); }
static void reiniciar_si(void) { apagar("reiniciar"); }
void menu_energia(void) { ui_confirmar("¿Apagar la tableta?", "Apagar", apagar_si); }
void menu_reiniciar(void) { ui_confirmar("¿Reiniciar la tableta?", "Reiniciar", reiniciar_si); }

static void dibujar_tapa(const char *ruta, int x, int y, int w, int h, const char *tit) {
    Tapa *t = tapa_get(ruta);
    g_rect(x, y, w, h, C_PANEL);
    if (t) {
        g_gris(t->d, t->w < w ? t->w : w, t->h < h ? t->h : h, t->w, x + (w - (t->w < w ? t->w : w)) / 2, y, aj.oscuro);
    } else {
        g_texto_c(F_GRANDE, x + w / 2, y + h / 2 - 20, (tit && *tit) ? (char[]){ tit[0], 0 } : "?", C_TENUE);
    }
    g_marco(x, y, w, h, 1, C_LINEA);
}

static void inicio_dibujar(void) {
    char b[700], s[200];
    g_rect(0, 0, AN, AL, C_FONDO);
    cab_dibujar("Inicio", NULL);
    g_texto(F_PEQ, 22, 78, "LEYENDO ACTUALMENTE", C_TENUE);
    if (nhist > 0) {
        Reg *r = &hist[0]; nombre_corto(r->ruta, b, sizeof b);
        dibujar_tapa(r->ruta, 22, CARD_Y + 8, 130, 190, b);
        int lin = g_parrafo(F_GRANDE, 172, CARD_Y + 8, AN - 194, b, C_TEXTO, 4);
        int y = CARD_Y + 8 + lin * g_alto(F_GRANDE) + 8;
        if (r->total > 0) snprintf(s, sizeof s, "Página %d de %d", r->importado ? (int)(r->pct * r->total) + 1 : r->pagina + 1, r->total);
        else snprintf(s, sizeof s, "%d %% leído", (int)(pct_de(r) * 100));
        g_texto(F_PEQ, 172, y, s, C_TENUE);
        barra_progreso(172, y + 30, AN - 194, 8, pct_de(r));
        snprintf(s, sizeof s, "%d %%", (int)(pct_de(r) * 100)); g_texto(F_PEQ, 172, y + 46, s, C_TEXTO);
        boton(172, CARD_Y + 198 - 54, 200, 54, "Continuar", 1);
    } else {
        g_texto(F_UI, 22, CARD_Y + 20, "Todavía no abriste ningún libro.", C_TENUE);
        boton(22, CARD_Y + 70, 260, 54, "Ir a la biblioteca", 1);
    }
    g_texto(F_PEQ, 22, ROW_Y - 28, "CONTINUAR", C_TENUE);
    for (int i = 1; i <= NROWS && i < nhist; i++) {
        Reg *r = &hist[i]; int y = ROW_Y + (i - 1) * ROW_H;
        nombre_corto(r->ruta, b, sizeof b);
        g_texto_ajustado(F_UI, 22, y + 6, AN - 150, b, C_TEXTO);
        barra_progreso(22, y + 42, AN - 44 - 70, 6, pct_de(r));
        snprintf(s, sizeof s, "%d %%", (int)(pct_de(r) * 100));
        g_texto(F_PEQ, AN - 22 - g_ancho(F_PEQ, s), y + 34, s, C_TENUE);
        g_rect(22, y + ROW_H - 4, AN - 44, 1, C_LINEA);
    }
    g_texto(F_PEQ, 22, 648, "ACCESOS", C_TENUE);
    for (int i = 0; i < 8; i++) {
        g_redondo_borde(TX(i), TY(i), TW_, TH_, 14, 2, C_LINEA, C_PANEL);
        g_texto_c(F_NEG, TX(i) + TW_ / 2, TY(i) + TH_ / 2 - g_alto(F_NEG) / 2, TILES[i].txt, C_TEXTO);
    }
    nav_dibujar(0);
}

static void inicio_tocar(int x, int y) {
    if (nav_tocar(x, y)) return;
    if (y >= CARD_Y && y < CARD_Y + 210) {
        if (nhist > 0) abrir_libro(hist[0].ruta); else ir(&P_bib);
        return;
    }
    for (int i = 1; i <= NROWS && i < nhist; i++) {
        int yy = ROW_Y + (i - 1) * ROW_H;
        if (y >= yy && y < yy + ROW_H) { char r[600]; snprintf(r, sizeof r, "%s", hist[i].ruta); abrir_libro(r); return; }
    }
    for (int i = 0; i < 8; i++) {
        if (x >= TX(i) && x < TX(i) + TW_ && y >= TY(i) && y < TY(i) + TH_) {
            switch (TILES[i].id) {
            case 0: musica_abrir(0); break;
            case 1: musica_abrir(1); break;
            case 2: ir(&P_wifi); break;
            case 3: abrir_ruta_externa("navegador"); break;
            case 4: abrir_ruta_externa("archivos"); break;
            case 5: abrir_ruta_externa("terminal"); break;
            case 6: ir(&P_ajustes); break;
            case 7: menu_energia(); break;
            }
            return;
        }
    }
}

static void inicio_reloj(void) { static char ult[8]; char h[8]; ui_hora(h, sizeof h); if (strcmp(h, ult)) { strcpy(ult, h); redibujar(); } }
Pantalla P_inicio = { inicio_dibujar, inicio_tocar, NULL, inicio_reloj, NULL, NULL };
