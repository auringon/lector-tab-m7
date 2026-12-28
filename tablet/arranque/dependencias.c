/* Que hace falta de /system para arrancar Linux (solo lee). Uso: dependencias RAIZ > borrar.txt
 * Compilar en la tableta (gcc esta en paquetes.txt): gcc -O2 -o /tmp/dependencias dependencias.c
 * Sustituye a dependencias.py: mismo algoritmo, sin python. */
#define _GNU_SOURCE
#include <ctype.h>
#include <dirent.h>
#include <glob.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const char *R; static size_t RL;

/* ---- conjunto de cadenas (tabla hash abierta) y listas ---- */
typedef struct { char **v; size_t n, cap; } Lista;
static void lpush(Lista *l, char *s) { if (l->n == l->cap) { l->cap = l->cap ? l->cap * 2 : 64; l->v = realloc(l->v, l->cap * sizeof *l->v); if (!l->v) exit(1); } l->v[l->n++] = s; }
typedef struct { char **t; size_t cap, n; } Set;
static size_t hs(const char *s) { size_t h = 5381; while (*s) h = h * 33 + (unsigned char)*s++; return h; }
static int sadd(Set *s, const char *k) { /* 1 si era nuevo */
    if (s->n * 2 >= s->cap) { Set o = *s; s->cap = o.cap ? o.cap * 2 : 1024; s->t = calloc(s->cap, sizeof *s->t); s->n = 0;
        for (size_t i = 0; i < o.cap; i++) {
            if (o.t && o.t[i]) { size_t j = hs(o.t[i]) % s->cap; while (s->t[j]) j = (j + 1) % s->cap; s->t[j] = o.t[i]; s->n++; }
        }
        free(o.t); }
    size_t j = hs(k) % s->cap;
    while (s->t[j]) { if (!strcmp(s->t[j], k)) return 0; j = (j + 1) % s->cap; }
    s->t[j] = strdup(k); s->n++; return 1;
}
static int shas(Set *s, const char *k) { if (!s->cap) return 0; size_t j = hs(k) % s->cap; while (s->t[j]) { if (!strcmp(s->t[j], k)) return 1; j = (j + 1) % s->cap; } return 0; }

static char *real(const char *p) { char *b = malloc(RL + strlen(p) + 1); strcpy(b, R); strcat(b, p); return b; }

/* normpath de posix para rutas absolutas */
static void normpath(const char *in, char *out) {
    char tmp[PATH_MAX]; strncpy(tmp, in, PATH_MAX - 1); tmp[PATH_MAX - 1] = 0;
    char *seg[512]; int n = 0; char *sp;
    for (char *t = strtok_r(tmp, "/", &sp); t; t = strtok_r(NULL, "/", &sp)) {
        if (!strcmp(t, ".")) continue;
        if (!strcmp(t, "..")) { if (n) n--; continue; }
        if (n < 512) seg[n++] = t;
    }
    out[0] = 0; if (!n) { strcpy(out, "/"); return; }
    for (int i = 0; i < n; i++) { strcat(out, "/"); strcat(out, seg[i]); }
}
static void destino(const char *p, const char *t, char *out) { /* destino absoluto de un enlace en p */
    if (t[0] == '/') { normpath(t, out); return; }
    char d[PATH_MAX]; strncpy(d, p, PATH_MAX - 1); d[PATH_MAX - 1] = 0;
    char *s = strrchr(d, '/'); if (s) *s = 0; else strcpy(d, "");
    char j[2 * PATH_MAX]; snprintf(j, sizeof j, "%s/%s", d, t); normpath(j, out);
}

/* ---- archivos de /system y /vendor ---- */
static Lista todos; static Lista libn, libp; /* nombre -> ruta (listas paralelas) */
static void anda(const char *dir, int sistema) { /* dir es ruta relativa a R */
    char *rd = real(dir); DIR *d = opendir(rd); free(rd); if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char q[PATH_MAX]; snprintf(q, sizeof q, "%s/%s", dir, e->d_name);
        char *rq = real(q); struct stat st, sl;
        if (lstat(rq, &sl)) { free(rq); continue; }
        int esdir = S_ISDIR(sl.st_mode) || (S_ISLNK(sl.st_mode) && !stat(rq, &st) && S_ISDIR(st.st_mode));
        free(rq);
        if (esdir) { if (S_ISDIR(sl.st_mode)) anda(q, sistema); continue; } /* enlaces a carpetas: como os.walk, ni se listan */
        if (sistema) lpush(&todos, strdup(q));
        size_t n = strlen(e->d_name);
        if (strstr(q, "/lib/") && n >= 3 && !strcmp(e->d_name + n - 3, ".so")) { lpush(&libn, strdup(e->d_name)); lpush(&libp, strdup(q)); }
    }
    closedir(d);
}

/* ---- ELF32: nombres de librerias que necesita ---- */
static uint32_t u32(const unsigned char *b) { uint32_t v; memcpy(&v, b, 4); return v; }
static uint16_t u16(const unsigned char *b) { uint16_t v; memcpy(&v, b, 2); return v; }
static int necesita(const unsigned char *d, size_t len, Lista *out) {
    if (len < 52 || memcmp(d, "\x7f""ELF", 4) || d[4] != 1) return 0;
    uint32_t off = u32(d + 28); unsigned ent = u16(d + 42), n = u16(d + 44);
    if (ent < 32 || (uint64_t)off + (uint64_t)ent * n > len) return 0;
    const unsigned char *ph = d + off; int dyn = -1;
    for (unsigned i = 0; i < n; i++) if (u32(ph + i * ent) == 2) { dyn = i; break; }
    if (dyn < 0) return 1;
    #define SEG(i, k) u32(ph + (i) * ent + (k) * 4)
    #define ADDR(v, res) do { int ok_ = 0; for (unsigned i_ = 0; i_ < n; i_++) if (SEG(i_, 0) == 1 && SEG(i_, 2) <= (v) && (v) < SEG(i_, 2) + SEG(i_, 4)) { res = (v) - SEG(i_, 2) + SEG(i_, 1); ok_ = 1; break; } if (!ok_) return 1; } while (0)
    uint32_t strt = 0; int tienestr = 0; size_t nt = 0; uint32_t *t = NULL;
    for (size_t i = SEG(dyn, 1); i + 8 <= len; i += 8) {
        int32_t k = (int32_t)u32(d + i); uint32_t v = u32(d + i + 4);
        if (k == 0) break;
        if (k == 5) { ADDR(v, strt); tienestr = 1; }
        if (k == 1) { t = realloc(t, ++nt * sizeof *t); t[nt - 1] = v; }
    }
    if (tienestr) for (size_t i = 0; i < nt; i++) { size_t o = (size_t)strt + t[i]; if (o < len && memchr(d + o, 0, len - o)) lpush(out, strdup((const char *)d + o)); }
    free(t); return 1;
}

static Set queda, falta_s; static Lista falta, q;
static void encola(const char *p) { lpush(&q, strdup(p)); }
static void libs_de(const char *nombre) { for (size_t i = 0; i < libn.n; i++) if (!strcmp(libn.v[i], nombre)) encola(libp.v[i]); }
static int enlib(const char *nombre) { for (size_t i = 0; i < libn.n; i++) if (!strcmp(libn.v[i], nombre)) return 1; return 0; }
static int cmp(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
static long long mb(Lista *l) { long long s = 0; for (size_t i = 0; i < l->n; i++) { struct stat st; char *r = real(l->v[i]); if (!lstat(r, &st)) s += st.st_size; free(r); } return s / 1048576; }

static unsigned char *lee(const char *p, size_t *n) {
    char *r = real(p); FILE *f = fopen(r, "rb"); free(r); *n = 0; if (!f) return NULL;
    size_t cap = 1 << 16, l = 0; unsigned char *b = malloc(cap + 1);
    for (;;) { l += fread(b + l, 1, cap - l, f); if (l < cap) break; cap *= 2; b = realloc(b, cap + 1); }
    fclose(f); b[l] = 0; *n = l; return b;
}

int main(int argc, char **argv) {
    if (argc != 2) { fprintf(stderr, "uso: dependencias RAIZ > borrar.txt\n"); return 2; }
    static char raiz[PATH_MAX]; strncpy(raiz, argv[1], PATH_MAX - 1); size_t l = strlen(raiz); while (l > 0 && raiz[l - 1] == '/') raiz[--l] = 0;
    R = raiz; RL = l;
    anda("/system", 1); anda("/vendor", 0);
    const char *BIN = "adbd healthd logd logcat logwrapper servicemanager hwservicemanager vndservicemanager vold vdc vold_prepare_subdirs "
        "lmkd sh toybox toolbox linker linker_asan secilc insmod e2fsck fsck.f2fs fsck_msdos make_f2fs mke2fs resize2fs tune2fs sload_f2fs "
        "e2fsdroid sgdisk blkid tzdatacheck tombstoned crash_dump32 update_verifier lector-arranque.sh awk grep blank_screen "
        "vndk-detect rw-system.sh phh-on-boot.sh phh-securize.sh resetprop reboot start stop getevent newfs_msdos mkfs.f2fs";
    char *bd = strdup(BIN), *sp;
    for (char *t = strtok_r(bd, " \n", &sp); t; t = strtok_r(NULL, " \n", &sp)) { char p[PATH_MAX]; snprintf(p, sizeof p, "/system/bin/%s", t); encola(p); }
    { glob_t g; char *pat = real("/vendor/bin/*"); if (!glob(pat, 0, NULL, &g)) for (size_t i = 0; i < g.gl_pathc; i++) encola(g.gl_pathv[i] + RL); globfree(&g); free(pat); }
    libs_de("libnetd_client.so");
    /* lo que usan ahora mismo los procesos */
    { glob_t g; if (!glob("/proc/[0-9]*/maps", 0, NULL, &g)) for (size_t i = 0; i < g.gl_pathc; i++) {
        FILE *f = fopen(g.gl_pathv[i], "r"); if (!f) continue; char ln[PATH_MAX + 256];
        while (fgets(ln, sizeof ln, f)) { char *c = ln; int campo = 0; /* ruta = 6o campo (0 direcciones, 1 permisos, 2 offset, 3 dev, 4 inodo) */
            while (campo < 5) { while (*c == ' ' || *c == '\t') c++; if (!*c) break; while (*c && *c != ' ' && *c != '\t') c++; campo++; }
            while (*c == ' ' || *c == '\t') c++;
            if (campo == 5 && !strncmp(c, "/system/", 8)) { char *e = c; while (*e && !isspace((unsigned char)*e)) e++; *e = 0; encola(c); } }
        fclose(f); } globfree(&g); }
    while (q.n) {
        char *p = q.v[--q.n];
        if (shas(&queda, p)) { free(p); continue; }
        char *rp = real(p); struct stat st;
        if (lstat(rp, &st)) { free(rp); free(p); continue; }
        sadd(&queda, p);
        if (S_ISLNK(st.st_mode)) { char t[PATH_MAX]; ssize_t n = readlink(rp, t, sizeof t - 1); if (n > 0) { t[n] = 0; char o[PATH_MAX]; destino(p, t, o); encola(o); } free(rp); free(p); continue; }
        if (!S_ISREG(st.st_mode)) { free(rp); free(p); continue; }
        size_t n; unsigned char *d = lee(p, &n);
        if (d) {
            if (n >= 2 && d[0] == '#' && d[1] == '!') { /* guion: lo que nombra */
                for (size_t i = 0; i < n;) { if (isalnum(d[i]) || d[i] == '_' || d[i] == '.' || d[i] == '-') { size_t j = i; while (j < n && (isalnum(d[j]) || d[j] == '_' || d[j] == '.' || d[j] == '-')) j++;
                    char w[PATH_MAX]; if (j - i < 200) { snprintf(w, sizeof w, "/system/bin/%.*s", (int)(j - i), d + i); encola(w); } i = j; } else i++; } }
            Lista need = {0}; necesita(d, n, &need);
            for (size_t i = 0; i < need.n; i++) {
                if (enlib(need.v[i])) libs_de(need.v[i]);
                else { char k[2 * PATH_MAX]; snprintf(k, sizeof k, "%s\t%s", p, need.v[i]); if (sadd(&falta_s, k)) lpush(&falta, strdup(k)); }
                free(need.v[i]); }
            free(need.v); free(d);
        }
        free(rp); free(p);
    }
    Lista borra = {0}, sist = {0};
    for (size_t i = 0; i < todos.n; i++) {
        char *p = todos.v[i];
        if (shas(&queda, p) || !strncmp(p, "/system/etc/", 12) || !strncmp(p, "/system/usr/share/zoneinfo/", 27)) continue;
        if (strncmp(p, "/system/bin/", 12) && strncmp(p, "/system/lib/", 12) && strncmp(p, "/system/xbin/", 13) && strncmp(p, "/system/usr/", 12)) continue;
        char *rp = real(p); struct stat st;
        if (!lstat(rp, &st) && S_ISLNK(st.st_mode)) { char t[PATH_MAX]; ssize_t n = readlink(rp, t, sizeof t - 1);
            if (n > 0) { t[n] = 0; char o[PATH_MAX]; destino(p, t, o); if (shas(&queda, o)) { free(rp); continue; } } }
        free(rp); lpush(&borra, p);
    }
    for (size_t i = 0; i < queda.cap; i++) if (queda.t[i] && !strncmp(queda.t[i], "/system", 7)) lpush(&sist, queda.t[i]);
    qsort(falta.v, falta.n, sizeof *falta.v, cmp); qsort(borra.v, borra.n, sizeof *borra.v, cmp);
    fprintf(stderr, "queda %zu (%lld MB en /system), borra %zu (%lld MB), sin resolver: [", queda.n, mb(&sist), borra.n, mb(&borra));
    for (size_t i = 0; i < falta.n; i++) { char *t = strchr(falta.v[i], '\t'); *t = 0; fprintf(stderr, "%s('%s', '%s')", i ? ", " : "", falta.v[i], t + 1); }
    fprintf(stderr, "]\n");
    for (size_t i = 0; i < borra.n; i++) puts(borra.v[i]);
    return 0;
}
