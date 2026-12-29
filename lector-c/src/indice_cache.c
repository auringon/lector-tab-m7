#include "indice_cache.h"
#include "estado.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

static uint64_t mezclar(uint64_t h, const char *s) {
    do { h = (h ^ (unsigned char)*s) * UINT64_C(1099511628211); } while (*s++);
    return h;
}

void epub_prefijo(char prefijo[256], const char *ruta, const char *estilo) {
    struct stat st;
    const char *ext = strrchr(ruta, '.');
    if (!ext || strcasecmp(ext, ".epub") || stat(ruta, &st) || !S_ISREG(st.st_mode)) return;
    char dir[224], revision[192];
    snprintf(dir, sizeof dir, "%s/layout", DIRCONF);
    if (mkdir(dir, 0700) && errno != EEXIST) return;
    snprintf(revision, sizeof revision, "%llu/%llu/%lld/%lld/%ld/%lld/%ld/%d",
             (unsigned long long)st.st_dev, (unsigned long long)st.st_ino, (long long)st.st_size,
             (long long)st.st_mtim.tv_sec, st.st_mtim.tv_nsec, (long long)st.st_ctim.tv_sec,
             st.st_ctim.tv_nsec, getenv("LECTOR_SIN_CSS_DOC") != NULL);
    uint64_t h = mezclar(UINT64_C(14695981039346656037), ruta);
    h = mezclar(mezclar(h, revision), estilo);
    const char *fuentes = getenv("LECTOR_FUENTES_LECTURA");
    snprintf(prefijo, 256, "%s/%016llx", dir, (unsigned long long)mezclar(h, fuentes ? fuentes : ""));
}

#define MAX_ENTRADAS 16384
#define MAX_BYTES (2 * 1024 * 1024)

int indice_leer(const char *archivo, int paginas, Indice **lista) {
    FILE *f = fopen(archivo, "rb");
    if (!f) return -1;
    struct stat st;
    int n, i = 0, res = -1;
    Indice *l = NULL;
    if (fstat(fileno(f), &st) || st.st_size > MAX_BYTES ||
        fread(&n, sizeof n, 1, f) != 1 || n < 0 || n > MAX_ENTRADAS) goto fin;
    l = calloc(n, sizeof *l);
    if (n && !l) goto fin;
    while (i < n) {
        int fila[3]; /* nivel, pagina, bytes del titulo */
        if (fread(fila, sizeof fila, 1, f) != 1 || fila[0] < 0 || fila[0] > MAX_ENTRADAS ||
            fila[1] < 0 || fila[1] >= paginas || fila[2] < 0 || fila[2] > MAX_BYTES) goto fin;
        Indice *e = &l[i++];
        e->nivel = fila[0]; e->pagina = fila[1];
        e->titulo = malloc((size_t)fila[2] + 1);
        if (!e->titulo || fread(e->titulo, 1, fila[2], f) != (size_t)fila[2]) goto fin;
        e->titulo[fila[2]] = 0;
    }
    if (fgetc(f) == EOF && !ferror(f)) { *lista = l; l = NULL; res = n; }
fin:
    if (l) doc_indice_liberar(l, i);
    fclose(f);
    return res;
}

void indice_escribir(const char *archivo, const Indice *lista, int n) {
    if (n > MAX_ENTRADAS) return;
    char tmp[384];
    snprintf(tmp, sizeof tmp, "%s.XXXXXX", archivo);
    int fd = mkstemp(tmp);
    if (fd < 0) return;
    FILE *f = fdopen(fd, "wb");
    if (!f) { close(fd); unlink(tmp); return; }
    int ok = fwrite(&n, sizeof n, 1, f) == 1;
    size_t total = sizeof n;
    for (int i = 0; ok && i < n; i++) {
        size_t len = strlen(lista[i].titulo);
        int fila[3] = { lista[i].nivel, lista[i].pagina, 0 };
        total += sizeof fila + len;
        if (total > MAX_BYTES) { ok = 0; break; }
        fila[2] = (int)len;
        ok = fwrite(fila, sizeof fila, 1, f) == 1 && fwrite(lista[i].titulo, 1, len, f) == len;
    }
    if (fclose(f) || !ok || rename(tmp, archivo)) unlink(tmp);
}
