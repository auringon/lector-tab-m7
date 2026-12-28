/* Dibujo propio: lienzo de 32 bits, rectangulos, texto con FreeType, bloques en grises. */
#ifndef GFX_H
#define GFX_H
#include <stdint.h>
#include <stddef.h>
#include <sys/time.h>
typedef uint32_t u32;
#define AN 600
#define AL 1024

typedef struct Fuente Fuente;
extern u32 *lienzo;                 /* AN x AL */
extern u32 C_FONDO, C_TEXTO, C_TENUE, C_LINEA, C_PANEL, C_SEL; /* colores del tema vigente */
extern int sucio0, sucio1;          /* filas modificadas desde el ultimo envio a pantalla */

void g_iniciar(void);
void g_tema(int oscuro);
void g_marcar(int y0, int y1);
Fuente *g_fuente(const char *ruta, int px);
int g_alto(Fuente *f);                                  /* alto de linea */
int g_ancho(Fuente *f, const char *s);                  /* ancho en px (UTF-8) */
int g_ancho_n(Fuente *f, const char *s, int n);         /* ancho de los primeros n bytes */
int g_texto(Fuente *f, int x, int y, const char *s, u32 c);        /* y = arriba de la linea; devuelve el ancho */
void g_texto_c(Fuente *f, int cx, int y, const char *s, u32 c);    /* centrado en cx */
void g_texto_ajustado(Fuente *f, int x, int y, int w, const char *s, u32 c); /* recorta con ... */
int g_parrafo(Fuente *f, int x, int y, int w, const char *s, u32 c, int max_lineas); /* devuelve lineas */
void g_rect(int x, int y, int w, int h, u32 c);
void g_marco(int x, int y, int w, int h, int e, u32 c);
void g_redondo(int x, int y, int w, int h, int r, u32 c);          /* relleno */
void g_redondo_borde(int x, int y, int w, int h, int r, int e, u32 c, u32 relleno);
void g_gris(const uint8_t *src, int sw, int sh, int sstride, int dx, int dy, int invertir); /* pega grises */
u32 g_mezcla(u32 a, u32 b, int t); /* t 0..255: a->b */
void g_flecha(int cx, int cy, int r, int dir, u32 c); /* dir 0 izq 1 der 2 arriba 3 abajo */
#endif
