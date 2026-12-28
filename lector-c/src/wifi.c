#include "ui.h"
static void d(void) { g_rect(0, 0, AN, AL, C_FONDO); cab_dibujar("WiFi", NULL); g_texto(F_UI, 22, 100, "Pendiente (E3)", C_TENUE); nav_dibujar(-1); }
static void t(int x, int y) { if (!nav_tocar(x, y)) ir(&P_inicio); }
Pantalla P_wifi = { d, t, NULL, NULL, NULL, NULL };
