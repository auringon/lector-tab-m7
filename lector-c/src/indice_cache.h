#ifndef INDICE_CACHE_H
#define INDICE_CACHE_H
#include "doc.h"

/* Prefijo privado para una sola revision del EPUB y sus estilos. */
void epub_prefijo(char prefijo[256], const char *ruta, const char *estilo);
int indice_leer(const char *archivo, int paginas, Indice **lista);
void indice_escribir(const char *archivo, const Indice *lista, int n);
#endif
