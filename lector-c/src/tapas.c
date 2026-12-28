#define _GNU_SOURCE
#include "tapas.h"
#include <signal.h>
#include <errno.h>
#include <dirent.h>
#include <ctype.h>
#include <fcntl.h>
#include <grp.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <linux/seccomp.h>
#include <linux/filter.h>
#include <linux/audit.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include "estado.h"
#include "ui.h"

#define NT 24
#define TW 168
#define TH 252
static Tapa cache[NT]; static unsigned sig;
static Meta metas[64]; static char meta_r[64][600]; static unsigned msig;

static void archivo(const char *ruta, const char *ext, char *b, size_t n) {
    unsigned h = 2166136261u; for (const char *p = ruta; *p; p++) h = (h ^ (unsigned char)*p) * 16777619u;
    snprintf(b, n, "%s/tapas/%08x.%s", DIRCONF, h, ext);
}
Tapa *tapa_get(const char *ruta) {
    for (int i = 0; i < NT; i++) if (cache[i].d && !strcmp(cache[i].ruta, ruta)) return &cache[i];
    char a[300]; archivo(ruta, "pgm", a, sizeof a);
    FILE *f = fopen(a, "rb"); if (!f) return NULL;
    int w, h, max;
    if (fscanf(f, "P5 %d %d %d", &w, &h, &max) != 3 || max != 255 || w <= 0 || h <= 0 || w > 400 || h > 400 || !isspace(fgetc(f))) { fclose(f); return NULL; }
    Tapa *t = &cache[sig++ % NT]; free(t->d);
    t->d = malloc((size_t)w * h); if (!t->d) { fclose(f); return NULL; } t->w = w; t->h = h; snprintf(t->ruta, sizeof t->ruta, "%s", ruta);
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
static void guardar_tapa(const char *ruta, const char *titulo, const char *autor, const uint8_t *px, int w, int h) {
    char a[300], t[300]; archivo(ruta, "pgm", a, sizeof a); archivo(ruta, "txt", t, sizeof t);
    struct stat st; if (!stat(a, &st) && !stat(t, &st)) return;
    char dir[300]; snprintf(dir, sizeof dir, "%s/tapas", DIRCONF); mkdir(DIRCONF, 0755); mkdir(dir, 0755);
    FILE *f = fopen(t, "w");
    if (f) { if (!strcasecmp(autor, "unknown") || !strcasecmp(autor, "desconocido")) autor = ""; fprintf(f, "%s\n%s\n", titulo, autor); fclose(f); }
    if (h > 0 && w > 0) { f = fopen(a, "wb"); if (f) { fprintf(f, "P5 %d %d 255\n", w, h); fwrite(px, 1, (size_t)w * h, f); fclose(f); } }
}
void tapa_crear(const char *ruta, Doc *d) { /* el libro lo abrio el usuario: ya esta en memoria */
    char a[300], t[300]; archivo(ruta, "pgm", a, sizeof a); archivo(ruta, "txt", t, sizeof t);
    struct stat st; if (!stat(a, &st) && !stat(t, &st)) return;
    uint8_t *b = malloc(TW * TH); if (!b) return;
    memset(b, 255, TW * TH);
    int h = doc_tapa(d, b, TW, TH);
    guardar_tapa(ruta, doc_titulo(d), doc_autor(d), b, TW, h);
    free(b);
}

/* ---- portadas de libros sin abrir: un hijo por libro, sin privilegios y con limites; el padre escribe la cache ----
 * El libro se abre de solo lectura en el padre y el hijo recibe el descriptor. El hijo no escribe nada en disco:
 * devuelve titulo, autor y la miniatura por un pipe. */
#define NOBODY 65534
typedef struct { char titulo[160], autor[100]; int w, h; } Cab;
static char **cola; static int ncola, icola;
static pid_t hijo; static int cambio_pend; static int pfd = -1; static time_t t_hijo; static char r_act[700];
static uint8_t *rb; static size_t rn, rtot;

/* Niega red, ptrace y exec (EPERM). Solo en x86_64 y ARM; en otra arquitectura queda sin filtro. */
static void filtro_seccomp(void) {
#if defined(__x86_64__) || defined(__arm__)
#if defined(__x86_64__)
#define ARQ_AUD AUDIT_ARCH_X86_64
#else
#define ARQ_AUD AUDIT_ARCH_ARM
#endif
    static const int negar[] = { SYS_socket, SYS_connect, SYS_bind, SYS_ptrace, SYS_execve,
#ifdef SYS_execveat
        SYS_execveat,
#endif
#ifdef SYS_socketpair
        SYS_socketpair,
#endif
#ifdef SYS_sendto
        SYS_sendto,
#endif
        SYS_kill };
    enum { N = sizeof negar / sizeof negar[0] };
    struct sock_filter f[4 + N + 2]; int n = 0;
    f[n++] = (struct sock_filter)BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(struct seccomp_data, arch));
    f[n++] = (struct sock_filter)BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, ARQ_AUD, 1, 0);
    f[n++] = (struct sock_filter)BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_KILL);
    f[n++] = (struct sock_filter)BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(struct seccomp_data, nr));
    for (int i = 0; i < N; i++) f[n++] = (struct sock_filter)BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, (unsigned)negar[i], (unsigned char)(N - i), 0);
    f[n++] = (struct sock_filter)BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ALLOW);
    f[n++] = (struct sock_filter)BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ERRNO | EPERM);
    struct sock_fprog p = { (unsigned short)n, f };
    if (prctl(PR_SET_SECCOMP, SECCOMP_MODE_FILTER, &p, 0, 0)) _exit(8);
#endif
}
static void hijo_correr(int fd, const char *nombre, int salida) {
    struct rlimit l;
    l.rlim_cur = l.rlim_max = 320u << 20; setrlimit(RLIMIT_AS, &l);
    l.rlim_cur = l.rlim_max = 15; setrlimit(RLIMIT_CPU, &l);
    l.rlim_cur = l.rlim_max = 0; setrlimit(RLIMIT_FSIZE, &l);
    l.rlim_cur = l.rlim_max = 16; setrlimit(RLIMIT_NOFILE, &l);
    l.rlim_cur = l.rlim_max = 0; setrlimit(RLIMIT_CORE, &l);
    setpriority(PRIO_PROCESS, 0, 19);
    prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0);
    filtro_seccomp();
    if (geteuid() == 0) { /* soltar privilegios antes de tocar el libro; si no se puede, no se sigue */
        if (setgroups(0, NULL) || setgid(NOBODY) || setuid(NOBODY) || geteuid() == 0 || getuid() == 0 || setuid(0) == 0) _exit(3);
    }
    Doc *d = doc_abrir_fd(fd, nombre, 360, 600, 0, 14, 0);
    if (!d) _exit(4);
    uint8_t *b = malloc(TW * TH); if (!b) _exit(5);
    memset(b, 255, TW * TH);
    Cab c; memset(&c, 0, sizeof c);
    snprintf(c.titulo, sizeof c.titulo, "%s", doc_titulo(d)); snprintf(c.autor, sizeof c.autor, "%s", doc_autor(d));
    c.w = TW; c.h = doc_tapa(d, b, TW, TH);
    if (write(salida, &c, sizeof c) != (ssize_t)sizeof c) _exit(6);
    size_t n = c.h > 0 ? (size_t)TW * c.h : 0, o = 0;
    while (o < n) { ssize_t k = write(salida, b + o, n - o); if (k <= 0) _exit(7); o += (size_t)k; }
    _exit(0);
}
static void terminar_actual(int ok) {
    if (ok && rn >= sizeof(Cab)) {
        Cab c; memcpy(&c, rb, sizeof c);
        size_t n = c.h > 0 && c.h <= TH && c.w == TW ? (size_t)c.w * c.h : 0;
        c.titulo[sizeof c.titulo - 1] = 0; c.autor[sizeof c.autor - 1] = 0;
        if (rn >= sizeof c + n) cambio_pend = 1, guardar_tapa(r_act, c.titulo, c.autor, rb + sizeof c, c.w, n ? c.h : 0);
    }
    if (pfd >= 0) close(pfd);
    pfd = -1; hijo = 0; rn = 0;
}
static void siguiente(void) {
    while (icola < ncola) {
        char *ruta = cola[icola++]; char a[300], t[300]; struct stat st;
        archivo(ruta, "pgm", a, sizeof a); archivo(ruta, "txt", t, sizeof t);
        if (!stat(a, &st) && !stat(t, &st)) continue;
        int fd = open(ruta, O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
        if (fd < 0) continue;
        if (fstat(fd, &st) || !S_ISREG(st.st_mode)) { close(fd); continue; }
        fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) & ~O_NONBLOCK);
        int p[2]; if (pipe2(p, O_CLOEXEC)) { close(fd); continue; }
        pid_t h = fork();
        if (h == 0) {
            /* heredamos todo del padre (X, mpv, wpa, SHM): dejar solo el libro (fd 3) y el pipe (fd 4) */
            int a = fcntl(fd, F_DUPFD, 10), b2 = fcntl(p[1], F_DUPFD, 11);
            ui_soltar_shm();
            if (a < 0 || b2 < 0 || dup2(a, 3) != 3 || dup2(b2, 4) != 4) _exit(10);
            int nul = open("/dev/null", O_RDWR); if (nul < 0) _exit(10);
            if (dup2(nul, 0) < 0 || dup2(nul, 1) < 0 || dup2(nul, 2) < 0) _exit(10);
            /* Cerrar tambien los fd altos sin depender de close_range. */
            DIR *fds = opendir("/proc/self/fd"); if (!fds) _exit(10);
            struct dirent *ent;
            for (;;) {
                errno = 0; ent = readdir(fds);
                if (!ent) { if (errno) _exit(10); break; }
                int heredado = atoi(ent->d_name);
                if (heredado > 4 && heredado != dirfd(fds)) close(heredado);
            }
            closedir(fds);
            const char *b = strrchr(ruta, '/'); hijo_correr(3, b ? b + 1 : ruta, 4);
            _exit(9);
        }
        close(fd); close(p[1]);
        if (h < 0) { close(p[0]); continue; }
        fcntl(p[0], F_SETFL, O_NONBLOCK);
        hijo = h; pfd = p[0]; t_hijo = time(NULL); rn = 0; snprintf(r_act, sizeof r_act, "%s", ruta);
        return;
    }
    for (int i = 0; i < ncola; i++) free(cola[i]);
    free(cola); cola = NULL; ncola = icola = 0;
}
void tapas_fondo(const char **rutas, int n) {
    if (hijo > 0 || n <= 0) return;
    if (!rb) rb = malloc(sizeof(Cab) + (size_t)TW * TH);
    if (!rb) return;
    cola = calloc(n, sizeof *cola);
    if (!cola) return;
    for (int i = 0; i < n; i++) if ((cola[ncola] = strdup(rutas[i]))) ncola++;
    rtot = sizeof(Cab) + (size_t)TW * TH;
    siguiente();
}
int tapas_trabajando(void) {
    if (hijo <= 0) return 0;
    int cambio = 0;
    for (;;) { /* leer lo que haya */
        ssize_t k = read(pfd, rb + rn, rtot - rn);
        if (k > 0) { rn += (size_t)k; if (rn >= rtot) break; continue; }
        break;
    }
    int st; pid_t w = waitpid(hijo, &st, WNOHANG);
    if (w == hijo) {
        for (;;) { ssize_t k = read(pfd, rb + rn, rtot - rn); if (k <= 0) break; rn += (size_t)k; }
        terminar_actual(WIFEXITED(st) && WEXITSTATUS(st) == 0); cambio = 1;
    } else if (time(NULL) - t_hijo > 20) { /* libro que se cuelga o tarda demasiado */
        kill(hijo, SIGKILL); waitpid(hijo, NULL, 0); terminar_actual(0);
    }
    if (hijo <= 0) {
        siguiente();
        if (hijo <= 0) { for (int i = 0; i < NT; i++) { free(cache[i].d); cache[i].d = NULL; } cambio_pend = 1; return 0; } /* cola terminada: refrescar */
    }
    (void)cambio; return 1;
}
int tapas_hubo_cambio(void) { int c = cambio_pend; cambio_pend = 0; return c; }
