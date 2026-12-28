/* Reservas de memoria que no pueden fallar en silencio: sin memoria el lector termina limpio (codigo 12) y la
   sesion lo vuelve a abrir (o, tras 3 caidas, cae a KOReader) en vez de escribir por un puntero nulo. */
#ifndef MEMO_H
#define MEMO_H
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
static inline void *mem_ok(void *p) { if (!p) { static const char m[] = "lector-c: sin memoria\n"; if (write(2, m, sizeof m - 1)) {} _exit(12); } return p; }
#define XMALLOC(n) mem_ok(malloc(n))
#define XCALLOC(a, b) mem_ok(calloc((a), (b)))
#define XREALLOC(p, n) mem_ok(realloc((p), (n)))
#endif
