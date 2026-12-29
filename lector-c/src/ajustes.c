/* Ajustes: brillo, tema, sistema (WiFi, almacenamiento, bateria), apagar y volver a KOReader (ver DISENO-UI.md). */
#include "ui.h"
#include "doc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/statvfs.h>
#include <unistd.h>

const char *wifi_ssid_actual(void);
void wifi_refrescar(void);
static int brillo_arr;

static void a_dibujar(void) {
    char b[100];
    ui_fondo(); ui_titulo("Ajustes");
    g_caja(g_inter(15, 1), 24, 112, 300, 24, 0, "PANTALLA", T->tx2);
    ui_tarjeta(24, 144, 552, 312, 16);
    g_caja(g_inter(18, 1), 44, 156, 300, 32, 0, "Brillo", T->tx);
    snprintf(b, sizeof b, "%d %%", aj.brillo * 100 / 255); g_caja(g_inter(17, 0), 436, 156, 120, 32, 2, b, T->tx2);
    g_icono(0xF185, 56, 224, 14, T->tx2); g_icono(0xF185, 544, 224, 26, T->tx2);
    ui_deslizante(80, 224, 440, (aj.brillo - 1) / 254.0);
    g_rect(25, 256, 550, 1, T->line); g_rect(25, 344, 550, 1, T->line);
    g_caja(g_inter(18, 1), 44, 262, 360, 32, 0, "Noche ámbar automática", T->tx);
    g_caja(g_inter(15, 0), 44, 292, 360, 24, 0, "De 20:00 a 07:00", T->tx2);
    ui_interruptor(492, 278, aj.oscuro == 2);
    g_caja(g_inter(18, 1), 44, 352, 300, 32, 0, "Tema", T->tx);
    const char *tn[3] = { "Papel", "Noche", "Automático" };
    ui_segmentos(44, 392, 512, tn, 3, aj.oscuro);
    g_caja(g_inter(15, 1), 24, 480, 300, 24, 0, "SISTEMA", T->tx2);
    ui_tarjeta(24, 512, 552, 300, 16);
    struct statvfs sv; char libre[40] = "—";
    if (!statvfs(LIBROS, &sv)) snprintf(libre, sizeof libre, "%.1f GB libres", (double)sv.f_bavail * sv.f_frsize / 1073741824.0);
    for (char *c = libre; *c; c++) if (*c == '.') *c = ',';
    char bat[16]; int bt = ui_bateria(); if (bt >= 0) snprintf(bat, sizeof bat, "%d %%", bt); else snprintf(bat, sizeof bat, "—");
    const char *ss = wifi_ssid_actual();
    const char *rot[5] = { "WiFi", "Almacenamiento", "Batería", "Acerca de la tableta", "Paquetes" };
    const char *val[5] = { ss[0] ? ss : "Sin conexión", libre, bat, "Lenovo Tab M7", "" };
    unsigned ico[5] = { 0xF1EB, 0xF07B, 0xF240, 0xF013, 0xF0C9 };
    for (int i = 0; i < 5; i++) {
        int y = 512 + i * 60;
        g_icono(ico[i], 56, y + 30, 22, T->tx2);
        g_caja(g_inter(18, 1), 88, y, 280, 60, 0, rot[i], T->tx);
        g_caja(g_inter(16, 0), 330, y, 190, 60, 2, val[i], T->tx2);
        g_icono(0xF054, 546, y + 30, 16, T->tx);
        if (i < 4) g_rect(88, y + 59, 464, 1, T->line);
    }
    boton(24, 832, 552, 56, "Apagar o reiniciar", B_SEC, 0xF011, 0);
    boton(24, 896, 552, 48, "Volver a KOReader", B_TEXTO, 0, 0);
    nav_dibujar(4);
}
static void korea_si(void) { remove("/root/.usar-lector-c"); ui_salir(0); }
static void a_tocar(int x, int y) {
    if (nav_tocar(x, y)) return;
    if (y >= 140 && y < 250) { double v = (x - 80) / 440.0; if (v < 0) v = 0; if (v > 1) v = 1; est_poner_brillo(1 + (int)(v * 254)); return; }
    if (y >= 262 && y < 320 && x >= 380) { aj.oscuro = aj.oscuro == 2 ? 0 : 2; g_tema(est_noche()); est_guardar_aj(); return; }
    if (y >= 392 && y < 448 && x >= 44 && x < 556) { int k = (x - 48) / 168; if (k > 2) k = 2; if (k < 0) k = 0; aj.oscuro = k; g_tema(est_noche()); est_guardar_aj(); return; }
    if (y >= 512 && y < 812) {
        switch ((y - 512) / 60) {
        case 0: ir(&P_wifi); break;
        case 4: ir(&P_paquetes); break;
        case 3: { char t[200]; snprintf(t, sizeof t, "Lector propio (lector-c). Memoria en uso: %ld MB.", doc_rss_kb() / 1024);
                  ui_dialogo(0xF013, "Lenovo Tab M7", t, "Cerrar", NULL, NULL, NULL); } break;
        }
        return;
    }
    if (y >= 832 && y < 888) { menu_energia(); return; }
    if (y >= 896 && y < 944) ui_dialogo(0xF02D, "¿Volver a KOReader?", "Se reinicia la sesión de lectura.", "Volver", korea_si, NULL, NULL);
}
static void a_arr(int x, int y, int dx, int dy, int fase) {
    (void)dx;
    if (fase == 0) brillo_arr = (y - dy >= 190 && y - dy < 260);
    if (!brillo_arr) return;
    double v = (x - 80) / 440.0; if (v < 0) v = 0; if (v > 1) v = 1;
    est_poner_brillo(1 + (int)(v * 254));
}
static void a_entrar(void) { wifi_refrescar(); }
Pantalla P_ajustes = { a_dibujar, a_tocar, a_arr, NULL, a_entrar, NULL };
