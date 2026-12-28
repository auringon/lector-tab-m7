/* Dibujo propio: lienzo de 32 bits, formas con bordes suaves, texto con FreeType, iconos, portadas. */
#ifndef GFX_H
#define GFX_H
#include <stdint.h>
#include <stddef.h>
#include <sys/time.h>
typedef uint32_t u32;
#define AN 600
#define AL 1024

typedef struct Fuente Fuente;
typedef struct { u32 bg, surf, card, line, tx, tx2, acc, onacc, accsoft, dis, press; } Tema;
extern u32 *lienzo;                 /* AN x AL */
extern const Tema *T;               /* colores del tema vigente (ver DISENO-UI.md, seccion 3) */
extern int sucio0, sucio1;          /* filas modificadas desde el ultimo envio a pantalla */

void g_iniciar(const char *dir_fuentes);
void g_tema(int noche);
void g_marcar(int y0, int y1);
Fuente *g_fuente(const char *ruta, int px);
Fuente *g_inter(int px, int negrita);   /* Inter Regular/Bold de ese tamano (con cache) */
Fuente *g_serif(int px, int negrita);   /* DejaVu Serif */
Fuente *g_mono(int px, int negrita);    /* DejaVu Sans Mono (terminal) */
Fuente *g_iconos(int px);               /* symbols.ttf */
/* celda de terminal: bg 0xff000000 = no rellenar */
void g_celda(Fuente *f, int x, int y, int cw, int ch, u32 cp, u32 fg, u32 bg, int subr);
int g_alto(Fuente *f);
int g_ancho(Fuente *f, const char *s);
/* Texto dentro de una caja (x,y,w,h): centrado en vertical por la altura de mayuscula; align 0 izq 1 centro 2 der; recorta con ... */
void g_caja(Fuente *f, int x, int y, int w, int h, int align, const char *s, u32 c);
/* Varias lineas por palabras; devuelve lineas dibujadas (y = arriba de la primera, paso = interlineado) */
int g_parrafo(Fuente *f, int x, int y, int w, int paso, int align, const char *s, u32 c, int max_lineas);
int g_lineas(Fuente *f, int w, const char *s, int max); /* cuantas lineas ocupa (sin dibujar) */
void g_icono(unsigned cp, int cx, int cy, int px, u32 c);       /* glifo centrado en (cx,cy) */
void g_rect(int x, int y, int w, int h, u32 c);
void g_rr(int x, int y, int w, int h, int r, u32 c);            /* rectangulo redondeado suave */
void g_rr_borde(int x, int y, int w, int h, int r, u32 relleno, u32 borde); /* con borde de 1 px */
void g_rr_arriba(int x, int y, int w, int h, int r, u32 c);     /* solo esquinas de arriba redondeadas */
void g_velo(int x, int y, int w, int h, int alfa255);           /* negro translucido */
u32 g_mezcla(u32 a, u32 b, int t);
/* Pega una imagen en grises (0 = tinta, 255 = papel) tenida entre papel y tinta, escalada para rellenar dw x dh (recorta lo que sobra) */
void g_gris(const uint8_t *src, int sw, int sh, int sstride, int dx, int dy, int dw, int dh, u32 papel, u32 tinta, int r);
#endif
