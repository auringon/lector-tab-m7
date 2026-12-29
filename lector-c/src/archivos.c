/* Archivos: explorador propio (reemplaza a pcmanfm/GTK). Carpetas, abrir libros, "ver" con less, borrar y terminal aqui. */
#include "ui.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <dirent.h>
#include <fcntl.h>
#include <limits.h>
#include <strings.h>
#include <sys/stat.h>
#include <libgen.h>
#include <ctype.h>

void term_abrir(const char *cmd, const char *dir);
typedef struct { char nombre[256]; int dir; off_t tam; ino_t ino; } Ent;
static char cwd[700]; static Ent *ent; static int nent; static Despl d_arch;
static char sel[1000]; static ino_t sel_ino;
static struct stat carpeta;
#define FH 72
#define Y0 168

static int cmp(const void *a, const void *b) {
    const Ent *x = a, *y = b; if (x->dir != y->dir) return y->dir - x->dir;
    return strcasecmp(x->nombre, y->nombre);
}
static void listar(void) {
    free(ent); ent = NULL; nent = 0; d_arch.off = 0;
    DIR *d = opendir(cwd); if (!d) { ui_mensaje("No se puede abrir la carpeta"); return; }
    if (fstat(dirfd(d), &carpeta)) { closedir(d); ui_mensaje("No se puede abrir la carpeta"); return; }
    int cap = 0; struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.' && (!e->d_name[1] || (e->d_name[1] == '.' && !e->d_name[2]))) continue;
        if (nent == cap) {
            if (cap > (INT_MAX - Y0 - FH) / FH / 2 || (size_t)cap > SIZE_MAX / sizeof *ent / 2) {
                ui_mensaje("Demasiadas entradas"); break;
            }
            cap = cap ? cap * 2 : 64;
            Ent *nuevas = realloc(ent, (size_t)cap * sizeof *ent);
            if (!nuevas) { ui_mensaje("Memoria insuficiente"); break; }
            ent = nuevas;
        }
        Ent *n = &ent[nent++]; snprintf(n->nombre, sizeof n->nombre, "%s", e->d_name);
        n->ino = e->d_ino;
        struct stat st;
        if (fstatat(dirfd(d), e->d_name, &st, 0)) { n->dir = 0; n->tam = 0; } else { n->dir = S_ISDIR(st.st_mode); n->tam = st.st_size; }
    }
    closedir(d);
    if (ent) qsort(ent, (size_t)nent, sizeof *ent, cmp);
}
static void ir_a(const char *ruta) {
    char r[PATH_MAX]; if (!realpath(ruta, r)) { ui_mensaje("Carpeta no disponible"); return; }
    if (strlen(r) >= sizeof cwd) { ui_mensaje("Ruta demasiado larga"); return; }
    strcpy(cwd, r); listar();
}
static const char *ext(const char *n) { const char *e = strrchr(n, '.'); return e ? e + 1 : ""; }
static int en(const char *e, const char *lista) { /* lista = ".pdf.epub." */ char b[24]; snprintf(b, sizeof b, ".%s.", e); for (char *p = b; *p; p++) *p = (char)tolower((unsigned char)*p); return strstr(lista, b) != NULL; }
static unsigned icono(const Ent *e) {
    if (e->dir) return 0xF07B; const char *x = ext(e->nombre);
    if (en(x, ".pdf.epub.mobi.fb2.cbz.xps.txt.")) return 0xF02D;
    if (en(x, ".mp3.m4a.m4b.aac.ogg.oga.opus.flac.wav.")) return 0xF001;
    return 0xF15B;
}
static void tam_txt(off_t t, char *b, int n) {
    if (t < 1024) snprintf(b, n, "%d B", (int)t); else if (t < 1048576) snprintf(b, n, "%.0f KB", t / 1024.0);
    else if (t < 1073741824) snprintf(b, n, "%.1f MB", t / 1048576.0); else snprintf(b, n, "%.2f GB", t / 1073741824.0);
}

static int total_filas(void) { return nent + (strcmp(cwd, "/") ? 1 : 0); }
static void arch_dibujar(void) {
    g_rect(0, 0, AN, AL, T->bg);
    int arriba = strcmp(cwd, "/") != 0, n = total_filas(), vis = NAV_Y - Y0;
    d_arch.visible = vis; d_arch.contenido = n * FH; despl_limitar(&d_arch);
    for (int i = 0; i < n; i++) {
        int y = Y0 + i * FH - d_arch.off; if (y + FH <= Y0 || y >= NAV_Y) continue;
        if (arriba && i == 0) { g_icono(0xF062, 48, y + FH / 2, 24, T->tx2); g_caja(g_inter(19, 1), 84, y, 400, FH, 0, "Carpeta superior", T->tx2); }
        else {
            const Ent *e = &ent[i - arriba]; char t[40] = "";
            g_icono(icono(e), 48, y + FH / 2, 26, e->dir ? T->acc : T->tx);
            if (e->dir) g_caja(g_inter(19, 1), 84, y, 410, FH, 0, e->nombre, T->tx); else g_caja(g_inter(19, 0), 84, y + 8, 410, 30, 0, e->nombre, T->tx);
            if (!e->dir) { tam_txt(e->tam, t, sizeof t); g_caja(g_inter(15, 0), 84, y + 38, 300, 24, 0, t, T->tx2); }
        }
        g_rect(84, y + FH - 1, 492, 1, T->line);
    }
    if (!nent) g_caja(g_inter(18, 0), 24, 400, 552, 40, 1, "Carpeta vacía", T->tx2);
    barra_despl(&d_arch, Y0, vis);
    g_rect(0, 0, AN, Y0, T->bg); ui_estado(); ui_titulo("Archivos");
    boton(472, 52, 104, 48, "", B_SEC, 0xF120, 0);
    const char *p = cwd, *u = strrchr(cwd, '/'); if (u && u != cwd && g_ancho(g_inter(16, 0), cwd) > 540) p = u;
    g_caja(g_inter(16, 0), 24, 112, 552, 32, 0, p, T->tx2);
    g_rect(0, Y0 - 1, AN, 1, T->line);
    nav_dibujar(-1);
}
static void abrir_sel(void) {
    const char *x = ext(sel);
    size_t base = strlen(LIBROS);
    if (en(x, ".pdf.epub.mobi.fb2.cbz.xps.") && base && !strncmp(sel, LIBROS, base) &&
        (LIBROS[base - 1] == '/' || sel[base] == '/')) { abrir_libro(sel); return; }
    if (en(x, ".mp3.m4a.m4b.aac.ogg.oga.opus.flac.wav.")) { musica_abrir(strstr(sel, "udiolibros") != NULL); return; }
    if (strchr(sel, '\'')) { ui_mensaje("Nombre con comilla: usá la terminal"); return; }
    char c[1100]; snprintf(c, sizeof c, "less -R '%s'", sel);
    term_abrir(c, cwd);
}
static void borrar_sel(void) {
    int fd = open(cwd, O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
    const char *nombre = strrchr(sel, '/') + 1;
    struct stat st;
    int ok = fd >= 0 && !fstat(fd, &st) && st.st_dev == carpeta.st_dev && st.st_ino == carpeta.st_ino &&
             !fstatat(fd, nombre, &st, AT_SYMLINK_NOFOLLOW) && st.st_dev == carpeta.st_dev &&
             st.st_ino == sel_ino && !unlinkat(fd, nombre, 0);
    if (fd >= 0) close(fd);
    if (ok) { listar(); ui_mensaje("Borrado"); } else ui_mensaje("No se pudo borrar");
}
static void confirmar_borrado(void) { ui_confirmar("No se puede deshacer.", "Borrar", borrar_sel); }
static void arch_tocar(int x, int y) {
    if (nav_tocar(x, y)) return;
    if (y >= 48 && y < 104 && x >= 468) { term_abrir(NULL, cwd); return; }
    if (y < Y0 || y >= NAV_Y) return;
    int i = (y - Y0 + d_arch.off) / FH, arriba = strcmp(cwd, "/") != 0;
    if (i < 0 || i >= total_filas()) return;
    if (arriba && i == 0) { char r[sizeof cwd + 3]; snprintf(r, sizeof r, "%s/..", cwd); ir_a(r); return; }
    const Ent *e = &ent[i - arriba];
    snprintf(sel, sizeof sel, "%s%s%s", cwd, strcmp(cwd, "/") ? "/" : "", e->nombre); sel_ino = e->ino;
    if (e->dir) { ir_a(sel); return; }
    char t[40]; tam_txt(e->tam, t, sizeof t);
    ui_dialogo(icono(e), e->nombre, t, "Abrir", abrir_sel, "Borrar", confirmar_borrado);
}
static void arch_arr(int x, int y, int dx, int dy, int fase) { (void)x; (void)y; (void)dx; despl_arrastrar(&d_arch, dy, fase); }
static void arch_entrar(void) { if (!cwd[0]) ir_a(LIBROS); else listar(); }
Pantalla P_arch = { arch_dibujar, arch_tocar, arch_arr, NULL, arch_entrar, NULL };
