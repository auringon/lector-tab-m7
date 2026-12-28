/* Historial de lectura y ajustes, en /root/.config/lector-c/ (texto plano, una linea por libro). */
#ifndef ESTADO_H
#define ESTADO_H
#include <stdint.h>
#define MAXH 200
extern const char *LIBROS;   /* /root/libros (o $LECTOR_LIBROS en pruebas) */
extern char DIRCONF[200];    /* /root/.config/lector-c (o $LECTOR_CONF) */
typedef struct {
    char ruta[600];
    long t;          /* ultima lectura (epoch) */
    int pagina, total, em;
    long marca;      /* posicion estable (doc_marca) */
    double pct;      /* avance 0..1 (si viene de KOReader, sirve para abrir en el mismo lugar) */
    int importado;   /* 1 = posicion solo aproximada (pct) */
} Reg;
extern Reg hist[MAXH];
extern int nhist;
typedef struct { int em, oscuro, margen, brillo, letra; } Ajustes; /* oscuro: 0 papel, 1 noche amber, 2 automatico; letra: 0 serif 1 sans 2 mono */
extern Ajustes aj;

void est_cargar(void);
int est_noche(void);                       /* tema efectivo (resuelve el automatico: noche de 20:00 a 07:00) */
Reg *est_buscar(const char *ruta);
Reg *est_tocar(const char *ruta);          /* lo crea o lo sube al primero */
void est_guardar_hist(void);
void est_guardar_aj(void);
void est_poner_brillo(int v);              /* 1..255, tambien en /root/.brillo */
int est_leer_brillo(void);
void est_quitar(const char *ruta);
#endif
