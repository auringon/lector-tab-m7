#include "tapas.h"
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include "estado.h"

#define NT 24
#define TW 168
#define TH 252
static Tapa cache[NT]; static int sig;
static Meta metas[64]; static char meta_r[64][600]; static int msig;
static pid_t hijo;

static void archivo(const char *ruta, const char *ext, char *b, size_t n) {
    unsigned h = 2166136261u; for (const char *p = ruta; *p; p++) h = (h ^ (unsigned char)*p) * 16777619u;
    snprintf(b, n, "%s/tapas/%08x.%s", DIRCONF, h, ext);
}
Tapa *tapa_get(const char *ruta) {
    for (int i = 0; i < NT; i++) if (cache[i].d && !strcmp(cache[i].ruta, ruta)) return &cache[i];
    char a[300]; archivo(ruta, "pgm", a, sizeof a);
    FILE *f = fopen(a, "rb"); if (!f) return NULL;
    int w, h;
    if (fscanf(f, "P5 %d %d 255", &w, &h) != 2 || w <= 0 || h <= 0 || w > 400 || h > 400 || fgetc(f) < 0) { fclose(f); return NULL; }
    Tapa *t = &cache[sig++ % NT]; free(t->d);
    t->d = malloc((size_t)w * h); t->w = w; t->h = h; snprintf(t->ruta, sizeof t->ruta, "%s", ruta);
    if (fread(t->d, 1, (size_t)w * h, f) != (size_t)w * h) { free(t->d); t->d = NULL; fclose(f); return NULL; }
    fclose(f); return t;
}
const Meta *meta_get(const char *ruta) {
    for (int i = 0; i < 64; i++) if (metas[i].ok && !strcmp(meta_r[i], ruta)) return &metas[i];
    char a[300]; archivo(ruta, "txt", a, sizeof a);
    FILE *f = fopen(a, "r"); if (!f) return NULL;
    int k = msig++ % 64; Meta *m = &metas[k]; memset(m, 0, sizeof *m);
    if (fgets(m->titulo, sizeof m->titulo, f)) m->titulo[strcspn(m->titulo, "\n")] = 0;
    if (fgets(m->autor, sizeof m->autor, f)) m->autor[strcspn(m->autor, "\n")] = 0;
    fclose(f); snprintf(meta_r[k], sizeof meta_r[k], "%s", ruta); m->ok = 1; return m;
}
void tapa_crear(const char *ruta, Doc *d) {
    char a[300], t[300]; archivo(ruta, "pgm", a, sizeof a); archivo(ruta, "txt", t, sizeof t);
    struct stat st; if (!stat(a, &st) && !stat(t, &st)) return;
    char dir[300]; snprintf(dir, sizeof dir, "%s/tapas", DIRCONF); mkdir(DIRCONF, 0755); mkdir(dir, 0755);
    FILE *f = fopen(t, "w"); if (f) { const char *au = doc_autor(d); if (!strcasecmp(au, "unknown") || !strcasecmp(au, "desconocido")) au = ""; fprintf(f, "%s\n%s\n", doc_titulo(d), au); fclose(f); }
    uint8_t *b = malloc(TW * TH); if (!b) return;
    memset(b, 255, TW * TH);
    int h = doc_tapa(d, b, TW, TH);
    if (h > 0) { f = fopen(a, "wb"); if (f) { fprintf(f, "P5 %d %d 255\n", TW, h); fwrite(b, 1, (size_t)TW * h, f); fclose(f); } }
    free(b);
}
void tapas_fondo(const char **rutas, int n) {
    if (hijo > 0 || n <= 0) return;
    char **copia = malloc(n * sizeof *copia); if (!copia) return;
    for (int i = 0; i < n; i++) copia[i] = strdup(rutas[i]);
    pid_t p = fork();
    if (p == 0) {
        setpriority(PRIO_PROCESS, 0, 19);
        for (int i = 0; i < n; i++) {
            char a[300], t[300]; struct stat st; archivo(copia[i], "pgm", a, sizeof a); archivo(copia[i], "txt", t, sizeof t);
            if (!stat(a, &st) && !stat(t, &st)) continue;
            Doc *d = doc_abrir(copia[i], 360, 600, 0, 14, 0);
            if (d) { tapa_crear(copia[i], d); doc_cerrar(d); }
        }
        _exit(0);
    }
    for (int i = 0; i < n; i++) free(copia[i]);
    free(copia); hijo = p > 0 ? p : 0;
}
int tapas_trabajando(void) {
    if (hijo <= 0) return 0;
    if (waitpid(hijo, NULL, WNOHANG) == hijo) { hijo = 0; for (int i = 0; i < NT; i++) { free(cache[i].d); cache[i].d = NULL; } return 0; }
    return 1;
}
