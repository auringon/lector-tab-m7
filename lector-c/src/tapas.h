#ifndef TAPAS_H
#define TAPAS_H
#include <stdint.h>
#include "doc.h"
typedef struct { uint8_t *d; int w, h; char ruta[600]; } Tapa;
Tapa *tapa_get(const char *ruta);          /* de memoria o disco; NULL si aun no se hizo */
void tapa_crear(const char *ruta, Doc *d); /* se llama al abrir el libro: guarda la miniatura de la pagina 1 */
#endif
