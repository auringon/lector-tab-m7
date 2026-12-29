#include "estado.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

Reg hist[MAXH];
int nhist;
Ajustes aj = { 23, 0, 0, 0, 0 };
const char *LIBROS = "/root/libros";
char DIRCONF[200] = "/root/.config/lector-c";
#define DIR DIRCONF
#define BR "/sys/class/leds/lcd-backlight/brightness"

static void ruta_de(char *b, size_t n, const char *f) { snprintf(b, n, "%s/%s", DIR, f); }

static void escribir_atomico(const char *f, void (*escribe)(FILE *)) {
    char a[300], b[310]; ruta_de(a, sizeof a, f); snprintf(b, sizeof b, "%s.n", a);
    FILE *o = fopen(b, "w"); if (!o) return;
    escribe(o);
    int ok = !ferror(o) && !fflush(o) && !fsync(fileno(o)); /* si el disco se llena no se pisa el archivo bueno */
    if (fclose(o) != 0) ok = 0;
    if (!ok || rename(b, a)) unlink(b);
}
static void w_hist(FILE *o) {
    for (int i = 0; i < nhist; i++)
        fprintf(o, "%s\t%ld\t%d\t%d\t%d\t-1\t%.6f\t%d\n", hist[i].ruta, hist[i].t, hist[i].pagina, hist[i].total, hist[i].em,
                hist[i].pct, hist[i].importado);
}
static void w_aj(FILE *o) { fprintf(o, "em=%d\noscuro=%d\nmargen=%d\nletra=%d\n", aj.em, aj.oscuro, aj.margen, aj.letra); }
void est_guardar_hist(void) { escribir_atomico("historial.tsv", w_hist); }
void est_guardar_aj(void) { escribir_atomico("ajustes.txt", w_aj); }

/* Primera vez: toma de KOReader la lista de libros y cuanto llevaba leido de cada uno (solo lectura). */
static double limitar_pct(double p) { return !(p >= 0) ? 0 : p > 1 ? 1 : p; }

static void importar_koreader(void) {
    FILE *f = fopen("/root/.config/koreader/history.lua", "r"); if (!f) return;
    char l[1400]; long t = 0;
    while (fgets(l, sizeof l, f) && nhist < MAXH) {
        long v;
        if (sscanf(l, " [\"time\"] = %ld", &v) == 1) t = v;
        char *p = strstr(l, "[\"file\"] = \"");
        if (!p) continue;
        p += 12; char *q = strrchr(p, '"'); if (!q) continue; *q = 0;
        if (access(p, R_OK)) continue;
        Reg *r = &hist[nhist++]; memset(r, 0, sizeof *r);
        snprintf(r->ruta, sizeof r->ruta, "%s", p); r->t = t; r->importado = 1;
        char *pt = strrchr(p, '.'), meta[1400];
        snprintf(meta, sizeof meta, "/root/.config/koreader/docsettings%.*s.sdr/metadata%s.lua",
                 pt ? (int)(pt - p) : (int)strlen(p), p, pt ? pt : "");
        FILE *m = fopen(meta, "r");
        if (m) { char s[600]; while (fgets(s, sizeof s, m)) { double d; if (sscanf(s, " [\"percent_finished\"] = %lf", &d) == 1) r->pct = limitar_pct(d); } fclose(m); }
    }
    fclose(f);
}

int est_noche(void) {
    if (aj.oscuro == 2) { time_t t = time(NULL); struct tm *m = localtime(&t); return m && (m->tm_hour >= 20 || m->tm_hour < 7); }
    return aj.oscuro == 1;
}
void est_cargar(void) {
    char b[300]; const char *e;
    if ((e = getenv("LECTOR_LIBROS"))) LIBROS = e;
    if ((e = getenv("LECTOR_CONF"))) snprintf(DIRCONF, sizeof DIRCONF, "%s", e);
    else mkdir("/root/.config", 0755);
    mkdir(DIR, 0755);
    ruta_de(b, sizeof b, "ajustes.txt");
    FILE *f = fopen(b, "r");
    if (f) { char l[100]; int v; while (fgets(l, sizeof l, f)) {
        if (sscanf(l, "em=%d", &v) == 1 && v >= 17 && v <= 33) aj.em = v;
        if (sscanf(l, "letra=%d", &v) == 1 && v >= 0 && v <= 2) aj.letra = v;
        if (sscanf(l, "oscuro=%d", &v) == 1 && v >= 0 && v <= 2) aj.oscuro = v;
        if (sscanf(l, "margen=%d", &v) == 1 && v >= 0 && v <= 80) aj.margen = v; } fclose(f); }
    aj.brillo = est_leer_brillo();
    ruta_de(b, sizeof b, "historial.tsv");
    f = fopen(b, "r");
    if (!f) { if (!getenv("LECTOR_CONF")) importar_koreader(); est_guardar_hist(); return; }
    char l[1400];
    while (fgets(l, sizeof l, f) && nhist < MAXH) {
        Reg *r = &hist[nhist]; memset(r, 0, sizeof *r);
        char *tab = strchr(l, '\t'); if (!tab) continue; *tab = 0;
        snprintf(r->ruta, sizeof r->ruta, "%s", l);
        /* La columna de la marca de MuPDF se conserva por compatibilidad. */
        if (sscanf(tab + 1, "%ld\t%d\t%d\t%d\t%*[^\t]\t%lf\t%d", &r->t, &r->pagina, &r->total, &r->em, &r->pct, &r->importado) >= 5) {
            r->pct = limitar_pct(r->pct);
            if (r->total <= 0 || r->pagina < 0) r->pagina = 0;
            else if (r->pagina >= r->total) r->pagina = r->total - 1;
            nhist++;
        }
    }
    fclose(f);
}

Reg *est_buscar(const char *ruta) {
    for (int i = 0; i < nhist; i++) if (!strcmp(hist[i].ruta, ruta)) return &hist[i];
    return NULL;
}
Reg *est_tocar(const char *ruta) {
    Reg *r = est_buscar(ruta), tmp;
    if (r) { tmp = *r; memmove(&hist[1], &hist[0], (size_t)(r - hist) * sizeof *r); hist[0] = tmp; }
    else {
        if (nhist < MAXH) nhist++;
        memmove(&hist[1], &hist[0], (size_t)(nhist - 1) * sizeof *r);
        memset(&hist[0], 0, sizeof hist[0]); snprintf(hist[0].ruta, sizeof hist[0].ruta, "%s", ruta);
    }
    hist[0].t = time(NULL);
    return &hist[0];
}
void est_quitar(const char *ruta) {
    Reg *r = est_buscar(ruta); if (!r) return;
    memmove(r, r + 1, (size_t)(nhist - 1 - (r - hist)) * sizeof *r); nhist--; est_guardar_hist();
}

int est_leer_brillo(void) {
    FILE *f = fopen(BR, "r"); int v = 150; if (f) { if (fscanf(f, "%d", &v) != 1) v = 150; fclose(f); } return v;
}
void est_poner_brillo(int v) {
    if (v < 1) v = 1;
    if (v > 255) v = 255;
    aj.brillo = v;
    if (getenv("LECTOR_CONF")) return;
    FILE *f = fopen(BR, "w"); if (f) { fprintf(f, "%d", v); fclose(f); }
    f = fopen("/root/.brillo", "w"); if (f) { fprintf(f, "%d", v); fclose(f); }
    aj.brillo = v;
}
