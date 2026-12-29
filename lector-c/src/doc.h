/* Documento (PDF/EPUB/XPS/CBZ/FB2...) sobre MuPDF: abrir, maquetar, dibujar una pagina en grises. */
#ifndef DOC_H
#define DOC_H
#include <stdint.h>

typedef struct Doc Doc;
typedef struct { char *titulo; int nivel, pagina; } Indice;

Doc *doc_abrir(const char *ruta, int ancho, int alto, int margen, int em, int familia); /* familia: 0 serif 1 sans 2 mono */ /* area de lectura ancho x alto; el texto reflujo usa ancho-2*margen */
Doc *doc_abrir_fd(int fd, const char *nombre, int ancho, int alto, int margen, int em, int familia);
void doc_cerrar(Doc *d);
int doc_reflujo(Doc *d);            /* 1 si es EPUB/FB2/HTML (el texto se vuelve a maquetar) */
void doc_maquetar(Doc *d, int em);  /* cambia el tamano de letra (solo reflujo) */
int doc_paginas(Doc *d);
const char *doc_titulo(Doc *d);
const char *doc_autor(Doc *d);
/* Dibuja la pagina n (0..) en grises (255 = blanco) dentro de buf (stride = ancho de la fila).
 * Devuelve el ancho y alto realmente usados (centrados en el area). */
int doc_dibujar(Doc *d, int n, uint8_t *buf, int stride, int *w, int *h);
intptr_t doc_marca(Doc *d, int n);  /* solo valida para esta instancia de Doc */
int doc_desde_marca(Doc *d, intptr_t m); /* pagina o -1 si no se resuelve */
int doc_indice(Doc *d, Indice **lista); /* cantidad; liberar con doc_indice_liberar */
void doc_indice_liberar(Indice *l, int n);
/* Miniatura de la tapa (pagina 0) en grises, ancho tw; devuelve alto (o 0) */
int doc_tapa(Doc *d, uint8_t *buf, int tw, int thmax);
int doc_buscar(Doc *d, int desde, const char *aguja); /* pagina siguiente que contiene el texto, o -1 */
long doc_rss_kb(void);
#endif
