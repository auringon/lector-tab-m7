#include "ui.h"
void musica_abrir(int a) { (void)a; ui_mensaje("Música: pendiente (E3)"); }
static void d(void) { g_rect(0, 0, AN, AL, C_FONDO); cab_dibujar("Música", NULL); nav_dibujar(-1); }
static void t(int x, int y) { if (!nav_tocar(x, y)) ir(&P_inicio); }
Pantalla P_musica = { d, t, NULL, NULL, NULL, NULL };
