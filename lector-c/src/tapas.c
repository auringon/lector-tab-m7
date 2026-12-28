#include "tapas.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "estado.h"

#define NT 8
#define TW 130
#define TH 190
static Tapa cache[NT]; static int sig;
static char DIR[260];

static void archivo(const char *ruta, char *b, size_t n) {
    snprintf(DIR, sizeof DIR, "%s/tapas", DIRCONF);
    unsigned h = 2166136261u; for (const char *p = ruta; *p; p++) h = (h ^ (unsigned char)*p) * 16777619u;
    snprintf(b, n, "%s/%08x.pgm", DIR, h);
}
Tapa *tapa_get(const char *ruta) {
    for (int i = 0; i < NT; i++) if (cache[i].d && !strcmp(cache[i].ruta, ruta)) return &cache[i];
    char a[200]; archivo(ruta, a, sizeof a);
    FILE *f = fopen(a, "rb"); if (!f) return NULL;
    int w, h;
    if (fscanf(f, "P5 %d %d 255", &w, &h) != 2 || w <= 0 || h <= 0 || w > 400 || h > 400 || fgetc(f) < 0) { fclose(f); return NULL; }
    Tapa *t = &cache[sig++ % NT]; free(t->d);
    t->d = malloc((size_t)w * h); t->w = w; t->h = h; snprintf(t->ruta, sizeof t->ruta, "%s", ruta);
    if (fread(t->d, 1, (size_t)w * h, f) != (size_t)w * h) { free(t->d); t->d = NULL; fclose(f); return NULL; }
    fclose(f); return t;
}
void tapa_crear(const char *ruta, Doc *d) {
    char a[200]; archivo(ruta, a, sizeof a);
    struct stat st; if (!stat(a, &st)) return;
    mkdir(DIRCONF, 0755); mkdir(DIR, 0755);
    uint8_t *b = malloc(TW * TH); if (!b) return;
    memset(b, 255, TW * TH);
    int h = doc_tapa(d, b, TW, TH);
    if (h > 0) {
        /* ancho real: doc_tapa llena filas de TW; recortar no hace falta, se guarda TW x h */
        FILE *f = fopen(a, "wb");
        if (f) { fprintf(f, "P5 %d %d 255\n", TW, h); fwrite(b, 1, (size_t)TW * h, f); fclose(f); }
    }
    free(b);
}
