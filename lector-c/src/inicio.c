/* Inicio: saludo, Continuar leyendo, reproductor mini y accesos (ver DISENO-UI.md, "Inicio"). */
#include "ui.h"
#include "tapas.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

double pct_de(const Reg *r) { return r->pct < 0 ? 0 : r->pct > 1 ? 1 : r->pct; }

typedef struct { const char *txt; unsigned ico; int id; } Acceso;
static const Acceso ACC[9] = {
    { "Biblioteca", 0xF02D, 0 }, { "Audiolibros", 0xF025, 1 }, { "Música", 0xF001, 2 },
    { "WiFi", 0xF1EB, 3 }, { "Brillo", 0xF185, 4 }, { "Web", 0xF0AC, 5 },
    { "Archivos", 0xF07B, 6 }, { "Terminal", 0xF120, 7 }, { "Apagar", 0xF011, 8 } };
#define AX(i) (24 + ((i) % 3) * 188)
#define AY(i) (548 + ((i) / 3) * 124)

static void apagar_si(void) { apagar("apagar"); }
static void reiniciar_si(void) { apagar("reiniciar"); }
void menu_energia(void) { ui_dialogo(0xF011, "¿Apagar la tableta?", "Se guardará la posición de lectura y la música se detendrá.", "Apagar", apagar_si, "Reiniciar", reiniciar_si); }

int musica_resumen(char *titulo, int nt, char *detalle, int nd, double *frac, int *sonando, char *ruta, int nr);
void musica_alternar(void);

static const char *DIAS[7] = { "Domingo", "Lunes", "Martes", "Miércoles", "Jueves", "Viernes", "Sábado" };
static const char *MESES[12] = { "enero", "febrero", "marzo", "abril", "mayo", "junio", "julio", "agosto", "septiembre", "octubre", "noviembre", "diciembre" };

static char mp_t[160], mp_d[100], mp_r[700]; static double mp_f; static int mp_on, mp_hay;
static void mini_leer(void) { mp_hay = musica_resumen(mp_t, sizeof mp_t, mp_d, sizeof mp_d, &mp_f, &mp_on, mp_r, sizeof mp_r); }

static void inicio_dibujar(void) {
    char b[700], s[200];
    ui_fondo();
    time_t tt = time(NULL); struct tm *m = localtime(&tt);
    const char *saludo = !m ? "" : m->tm_hour >= 6 && m->tm_hour < 13 ? "Buenos días" : m->tm_hour >= 13 && m->tm_hour < 20 ? "Buenas tardes" : "Buenas noches";
    s[0] = 0;
    if (m) snprintf(s, sizeof s, "%s %d de %s", DIAS[m->tm_wday], m->tm_mday, MESES[m->tm_mon]);
    g_caja(g_inter(18, 0), 24, 52, 400, 30, 0, saludo, T->tx2);
    g_caja(g_inter(28, 1), 24, 80, 552, 44, 0, s, T->tx);
    ui_tarjeta(24, 144, 552, 232, 16);
    if (nhist > 0) {
        Reg *r = &hist[0]; const char *tit = ui_titulo_libro(r->ruta, b, sizeof b);
        const char *autor = ui_autor_libro(r->ruta);
        ui_portada(40, 160, 120, 180, 8, r->ruta, tit, autor, 5);
        g_caja(g_inter(15, 1), 184, 160, 376, 24, 0, "Continuar leyendo", T->acc);
        g_caja(g_inter(22, 1), 184, 188, 376, 32, 0, tit, T->tx);
        g_caja(g_inter(17, 0), 184, 220, 376, 28, 0, autor, T->tx2);
        ui_barra(184, 262, 376, 6, pct_de(r));
        int pg = r->importado ? (int)(r->pct * (r->total > 1 ? r->total - 1 : 0)) + 1 : r->pagina + 1;
        if (r->total > 0) snprintf(s, sizeof s, "Pág. %d de %d · %d %%", pg, r->total, (int)(pct_de(r) * 100 + .5));
        else snprintf(s, sizeof s, "%d %%", (int)(pct_de(r) * 100 + .5));
        g_caja(g_inter(16, 0), 184, 274, 376, 24, 0, s, T->tx2);
        boton(184, 304, 376, 56, "Continuar", B_PRIM, 0xF04B, 0);
    } else {
        g_caja(g_inter(22, 1), 40, 168, 520, 32, 0, "Todavía no abriste ningún libro", T->tx);
        g_caja(g_inter(17, 0), 40, 204, 520, 28, 0, "Elegí uno de la biblioteca para empezar.", T->tx2);
        boton(40, 304, 520, 56, "Ir a la biblioteca", B_PRIM, 0xF02D, 0);
    }
    if (mp_hay) {
        ui_tarjeta(24, 392, 552, 96, 16);
        ui_portada(40, 408, 64, 64, 8, NULL, "", "", 0);
        g_caja(g_inter(18, 1), 120, 404, 370, 30, 0, mp_t, T->tx);
        g_caja(g_inter(15, 0), 120, 430, 370, 26, 0, mp_d, T->tx2);
        ui_barra(120, 461, 370, 4, mp_f);
        g_rr(504, 412, 56, 56, 28, T->acc);
        g_icono(mp_on ? 0xF04C : 0xF04B, 532 + (mp_on ? 0 : 1), 440, 22, T->onacc);
    }
    g_caja(g_inter(20, 1), 24, 504, 300, 32, 0, "Accesos", T->tx);
    for (int i = 0; i < 9; i++) {
        ui_tarjeta(AX(i), AY(i), 176, 112, 16);
        g_icono(ACC[i].ico, AX(i) + 36, AY(i) + 40, 32, i == 8 ? T->acc : T->tx);
        g_caja(g_inter(17, 1), AX(i) + 16, AY(i) + 68, 150, 28, 0, ACC[i].txt, T->tx);
    }
    nav_dibujar(0);
}

static void inicio_tocar(int x, int y) {
    if (nav_tocar(x, y)) return;
    if (y >= 144 && y < 376) { if (nhist > 0) abrir_libro(hist[0].ruta); else ir(&P_bib); return; }
    if (mp_hay && y >= 392 && y < 488) {
        if (x >= 496) { musica_alternar(); mini_leer(); redibujar(); } else ir(&P_reprod);
        return;
    }
    for (int i = 0; i < 9; i++) {
        if (x >= AX(i) && x < AX(i) + 176 && y >= AY(i) && y < AY(i) + 112) {
            switch (ACC[i].id) {
            case 0: ir(&P_bib); break;
            case 1: musica_abrir(1); break;
            case 2: musica_abrir(0); break;
            case 3: ir(&P_wifi); break;
            case 4: ir(&P_ajustes); break;
            case 5: term_abrir_web("w3m -o confirm_qq=0 https://html.duckduckgo.com/html/"); break;
            case 6: ir(&P_arch); break;
            case 7: term_abrir(NULL, NULL); break;
            case 8: menu_energia(); break;
            }
            return;
        }
    }
}

static void inicio_entrar(void) { mini_leer(); }
static void inicio_reloj(void) {
    static char ult[8]; char h[8]; ui_hora(h, sizeof h);
    double f = mp_f; int on = mp_on; mini_leer();
    if (strcmp(h, ult) || f != mp_f || on != mp_on) { snprintf(ult, sizeof ult, "%s", h); redibujar(); }
}
Pantalla P_inicio = { inicio_dibujar, inicio_tocar, NULL, inicio_reloj, inicio_entrar, NULL };
