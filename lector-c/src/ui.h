/* Nucleo de la interfaz: ventana X, toques, pantallas, barra inferior. */
#ifndef UI_H
#define UI_H
#include "gfx.h"

#define NAV_H 89
#define TOP_H 64
typedef struct Pantalla {
    void (*dibujar)(void);
    void (*tocar)(int x, int y);
    void (*arrastrar)(int x, int y, int dx, int dy, int fase); /* fase: 0 empieza, 1 mueve, 2 termina; dx,dy desde el toque inicial */
    void (*reloj)(void);          /* cada ~1 s mientras esta a la vista; puede pedir redibujar() */
    void (*entrar)(void);         /* al mostrarse */
    void (*tecla)(unsigned long keysym); /* teclado fisico (opcional) */
} Pantalla;

extern Fuente *F_UI, *F_PEQ, *F_GRANDE, *F_TIT, *F_NEG, *F_ICO, *F_NAV, *F_MINI;
extern Pantalla P_inicio, P_bib, P_hist, P_leer, P_ajustes, P_musica, P_wifi;
extern const Pantalla *actual;
extern int hay_fin;

void ir(const Pantalla *p);
void redibujar(void);                    /* pide repintar la pantalla actual */
void ui_salir(int codigo);
int ui_correr(const char *cmd);          /* ejecuta y espera (para ventanas externas); luego repinta */
void ui_mensaje(const char *s);          /* aviso corto en pantalla */
void ui_ocupado(const char *s);          /* dibuja un cartel y lo muestra ya (antes de una tarea larga) */
void ui_confirmar(const char *texto, const char *si, void (*accion)(void)); /* dialogo Si/Cancelar */
void ui_hora(char *b, int n);            /* HH:MM */
int ui_bateria(void);                    /* % o -1 */

/* barra inferior: activa 0 inicio, 1 biblioteca, 2 historial, 3 ajustes, -1 ninguna */
void nav_dibujar(int activa);
int nav_tocar(int x, int y);             /* 1 si el toque era de la barra (y ya navego) */
void cab_dibujar(const char *titulo, const char *sub); /* cabecera con titulo */

/* desplazamiento vertical con arrastre */
typedef struct { int off, contenido, visible, ini; } Despl;
void despl_arrastrar(Despl *d, int dy, int fase);
void despl_limitar(Despl *d);
void barra_despl(Despl *d, int y0, int alto);
void barra_progreso(int x, int y, int w, int h, double v);
void boton(int x, int y, int w, int h, const char *t, int relleno);

/* archivos de control compartidos con el resto del sistema (hoy en /tmp; se migraran a /run/tableta cambiando solo esta linea) */
#define RUTA_CONTROL(n) "/tmp/" n
int ctl_escribir(const char *ruta, const char *texto);       /* unlink + O_EXCL|O_NOFOLLOW, 0600 */
int ctl_leer(const char *ruta, char *buf, int n);            /* O_NOFOLLOW, archivo regular de root; borra al leer; devuelve largo o -1 */

/* acciones */
void abrir_libro(const char *ruta);
void leer_guardar_todo(void);
void wifi_vigilar(void);                 /* limpia perfiles WiFi abiertos que ya no se usan (cada pocos segundos) */
void wifi_cerrar(void);
void musica_abrir(int audiolibros);
void teclado_abrir(const char *titulo, const char *inicial, int clave, void (*ok)(const char *), void (*cancelar)(void));
void abrir_ruta_externa(const char *que);   /* navegador | archivos | terminal */
void apagar(const char *orden);             /* apagar | reiniciar */
#endif
