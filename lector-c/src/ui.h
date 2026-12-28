/* Nucleo de la interfaz: ventana X, toques, pantallas, barra inferior y componentes (ver DISENO-UI.md). */
#ifndef UI_H
#define UI_H
#include "gfx.h"
#include "memo.h"
#include "estado.h"

/* USA_X: ventana X (Xlib). SOLO_FB: sin X, framebuffer + evdev (produccion en la tablet). SIN_X: simulacion sin pantalla (pruebas). */
#if !defined(SIN_X) && !defined(SOLO_FB)
#define USA_X 1
#endif

#define NAV_H 72            /* barra inferior: y 952..1024 */
#define NAV_Y (AL - NAV_H)
#define CONT_Y 112          /* donde empieza el contenido bajo el titulo */
typedef struct Pantalla {
    void (*dibujar)(void);
    void (*tocar)(int x, int y);
    void (*arrastrar)(int x, int y, int dx, int dy, int fase); /* fase: 0 empieza, 1 mueve, 2 termina; dx,dy desde el toque inicial */
    void (*reloj)(void);          /* cada ~1 s mientras esta a la vista; puede pedir redibujar() */
    void (*entrar)(void);         /* al mostrarse */
    void (*tecla)(unsigned long keysym); /* teclado fisico (opcional) */
} Pantalla;

extern Pantalla P_inicio, P_bib, P_hist, P_leer, P_ajustes, P_musica, P_reprod, P_wifi, P_arch, P_term;
extern const Pantalla *actual;

void ir(const Pantalla *p);
void redibujar(void);                    /* pide repintar la pantalla actual */
void ui_salir(int codigo);
int ui_correr(const char *cmd);          /* ejecuta y espera (para ventanas externas); luego repinta */
void ui_mensaje(const char *s);          /* aviso corto en pantalla */
void ui_ocupado(const char *s);          /* dibuja un cartel y lo muestra ya (antes de una tarea larga) */
/* dialogo modal: icono (glifo U+F...), titulo, texto, boton principal, boton secundario opcional (NULL = no), y siempre Cancelar */
void ui_dialogo(unsigned icono, const char *titulo, const char *texto, const char *si, void (*accion)(void), const char *si2, void (*accion2)(void));
void ui_confirmar(const char *texto, const char *si, void (*accion)(void)); /* dialogo simple Si/Cancelar */
void ui_hora(char *b, int n);            /* HH:MM */
int ui_bateria(void);                    /* % o -1 */

/* ---- componentes ---- */
void ui_fondo(void);                     /* fondo + barra de estado */
void ui_titulo(const char *t);           /* titulo de pantalla (Inter Bold 28 en 24,48) */
void ui_estado(void);                    /* hora, wifi, bateria (y 0..40) */
/* barra inferior: activa 0 inicio, 1 biblioteca, 2 escuchar, 3 historial, 4 ajustes, -1 ninguna */
void nav_dibujar(int activa);
int nav_tocar(int x, int y);             /* 1 si el toque era de la barra (y ya navego) */
enum { B_PRIM, B_SEC, B_TEXTO };
void boton(int x, int y, int w, int h, const char *t, int estilo, unsigned icono, int apretado);
void ui_barra(int x, int y, int w, int h, double v);             /* progreso (pista + relleno) */
void ui_deslizante(int x, int y, int w, double v);               /* pista de 6 px con centro en y y perilla de 28 */
void ui_interruptor(int x, int y, int on);                       /* 56x32 */
int ui_chip(int x, int y, const char *t, int activo);            /* alto 48; devuelve el ancho */
void ui_tarjeta(int x, int y, int w, int h, int r);              /* surf con borde line */
void ui_segmentos(int x, int y, int w, const char **t, int n, int activo); /* control segmentado de alto 56 */
/* portada: la real si existe (ruta), si no una gris con titulo y autor; tono 0..7 rota el gris */
void ui_portada(int x, int y, int w, int h, int r, const char *ruta, const char *titulo, const char *autor, int tono);
const char *ui_titulo_libro(const char *ruta, char *b, size_t n);  /* titulo guardado o nombre del archivo */
const char *ui_autor_libro(const char *ruta);

/* desplazamiento vertical con arrastre */
typedef struct { int off, contenido, visible, ini; } Despl;
void despl_arrastrar(Despl *d, int dy, int fase);
void despl_limitar(Despl *d);
void barra_despl(Despl *d, int y0, int alto);

/* archivos de control compartidos con el resto del sistema (hoy en /tmp; se migraran a /run/tableta cambiando solo esta linea) */
#define RUTA_CONTROL(n) "/run/tableta/" n
int ctl_escribir(const char *ruta, const char *texto);       /* unlink + O_EXCL|O_NOFOLLOW, 0600 */
int ctl_leer(const char *ruta, char *buf, int n);            /* O_NOFOLLOW, archivo regular de root; borra al leer; devuelve largo o -1 */

/* acciones */
void abrir_libro(const char *ruta);
void ui_soltar_shm(void);                /* en procesos hijos: suelta la pantalla/tactil (y la memoria compartida con X) */
void leer_guardar_todo(void);
void leer_ir_pagina(int n);              /* pruebas: salta a la pagina n (1..) */
void wifi_vigilar(void);                 /* limpia perfiles WiFi abiertos que ya no se usan (cada pocos segundos) */
void wifi_cerrar(void);
void musica_abrir(int audiolibros);
void musica_tick(void);                  /* cada segundo desde el bucle principal (temporizador de sueno) */
int musica_volumen(int d);              /* cambia el volumen de la musica (+-) y devuelve el nuevo */
void teclado_abrir(const char *titulo, const char *inicial, int clave, void (*ok)(const char *), void (*cancelar)(void));
void term_abrir(const char *cmd, const char *dir);  /* terminal propia (cmd NULL = shell) */
void term_abrir_web(const char *cmd);               /* igual, pero como el usuario sin privilegios "navegador" (internet) */
extern int ui_fd_extra; extern void (*ui_extra_leer)(void); /* un fd mas que vigila el bucle principal */
void apagar(const char *orden);             /* apagar | reiniciar */
void menu_energia(void);                    /* dialogo de apagar/reiniciar */
double pct_de(const Reg *r);
#endif
