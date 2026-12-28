#ifndef TAPAS_H
#define TAPAS_H
#include <stdint.h>
#include "doc.h"
typedef struct { uint8_t *d; int w, h; char ruta[600]; } Tapa;
typedef struct { char titulo[160], autor[100]; int ok; } Meta;
Tapa *tapa_get(const char *ruta);          /* de memoria o disco; NULL si aun no se hizo */
const Meta *meta_get(const char *ruta);    /* titulo y autor guardados; ok = 0 si todavia no se leyeron */
void tapa_crear(const char *ruta, Doc *d); /* al abrir el libro: guarda tapa (pagina 1) y metadatos */
void tapas_fondo(const char **rutas, int n); /* proceso hijo de baja prioridad: crea las que falten */
int tapas_trabajando(void);                  /* 1 mientras el hijo sigue; al terminar devuelve 0 una vez mas con *cambio */
int tapas_hubo_cambio(void);                /* hay portadas nuevas desde la ultima vez (pedir repintar) */
#endif
