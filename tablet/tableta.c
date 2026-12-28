/* tableta: despachador y utilidades. Uso: tableta <subcomando> [args]. Ver CONTINUAR.md */
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "tableta.h"

int escribir(const char *ruta, const char *texto) {
  int fd = open(ruta, O_WRONLY | O_TRUNC | O_CLOEXEC);
  if (fd < 0) return -1;
  size_t n = strlen(texto);
  int r = write(fd, texto, n) == (ssize_t)n ? 0 : -1;
  close(fd);
  return r;
}

int es_montado(const char *punto) {
  FILE *f = fopen("/proc/mounts", "r");
  char l[1024], a[512], b[512];
  int si = 0;
  if (!f) return 0;
  while (fgets(l, sizeof l, f))
    if (sscanf(l, "%511s %511s", a, b) == 2 && !strcmp(b, punto)) { si = 1; break; }
  fclose(f);
  return si;
}

void dormir_ms(long ms) {
  struct timespec t = { ms / 1000, (ms % 1000) * 1000000L };
  while (nanosleep(&t, &t) < 0 && errno == EINTR) ;
}

long long uptime_ms(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return t.tv_sec * 1000LL + t.tv_nsec / 1000000L;
}

/* marca de tiempo para medir el arranque: "T <ms desde el arranque> <etiqueta> ram=<usada MiB>" */
/* crea (si falta) el directorio de control, root 0700; devuelve 0 si queda bien. Rechaza enlaces o duenos ajenos */
int dir_control(const char *ruta) {
  struct stat st;
  if (mkdir(ruta, 0700) < 0 && errno != EEXIST) return -1;
  int fd = open(ruta, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
  if (fd < 0) return -1;
  int r = fstat(fd, &st);
  if (!r && st.st_uid != 0) { errno = EPERM; r = -1; }
  if (!r) r = fchmod(fd, 0700);
  int err = errno;
  close(fd);
  errno = err;
  return r;
}

void marca(const char *etiqueta) {
  long total = 0, disp = 0, libre = 0, bufs = 0, cache = 0;
  FILE *f = fopen("/proc/meminfo", "r");
  char l[128];
  if (f) {
    while (fgets(l, sizeof l, f)) {
      sscanf(l, "MemTotal: %ld", &total); sscanf(l, "MemAvailable: %ld", &disp);
      sscanf(l, "MemFree: %ld", &libre); sscanf(l, "Buffers: %ld", &bufs); sscanf(l, "Cached: %ld", &cache);
    }
    fclose(f);
  }
  if (!disp) disp = libre + bufs + cache;
  printf("T %lld %s ram=%ldMiB\n", uptime_ms(), etiqueta, (total - disp) / 1024);
  fflush(stdout);
}

int lanzar(char *const argv[], int esperar) {
  pid_t p = fork();
  if (p < 0) return -1;
  if (p == 0) { execvp(argv[0], argv); _exit(127); }
  if (!esperar) return p;
  int st;
  while (waitpid(p, &st, 0) < 0) if (errno != EINTR) return -1;
  return WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st);
}

int pid_de(const char *nombre) {
  DIR *d = opendir("/proc");
  struct dirent *e;
  int res = 0;
  if (!d) return 0;
  while ((e = readdir(d))) {
    if (!isdigit((unsigned char)e->d_name[0])) continue;
    char ruta[300], c[64] = "";
    snprintf(ruta, sizeof ruta, "/proc/%s/comm", e->d_name);
    FILE *f = fopen(ruta, "r");
    if (!f) continue;
    if (fgets(c, sizeof c, f)) c[strcspn(c, "\n")] = 0;
    fclose(f);
    if (!strcmp(c, nombre)) { res = atoi(e->d_name); break; }
  }
  closedir(d);
  return res;
}

static const struct { const char *n; int (*f)(int, char **); } CMDS[] = {
  { "entrar", cmd_entrar }, { "arranque", cmd_arranque }, { "limpiar", cmd_limpiar }, { "sesion", cmd_sesion },
  { "red", cmd_red }, { "red-evento", cmd_red_evento }, { "sonido", cmd_sonido },
  { "musica", cmd_musica }, { "musica-demonio", cmd_musica_demonio }, { "musica-ipc", cmd_musica_ipc },
};

int main(int argc, char **argv) {
  /* invocado por un enlace (p. ej. /root/red-evento, que llama wpa_cli): el nombre elige el subcomando */
  const char *base = strrchr(argv[0], '/');
  base = base ? base + 1 : argv[0];
  for (size_t i = 0; i < sizeof CMDS / sizeof *CMDS; i++)
    if (!strcmp(base, CMDS[i].n)) return CMDS[i].f(argc, argv);
  if (argc >= 2)
    for (size_t i = 0; i < sizeof CMDS / sizeof *CMDS; i++)
      if (!strcmp(argv[1], CMDS[i].n)) return CMDS[i].f(argc - 1, argv + 1);
  fprintf(stderr, "uso: tableta entrar|arranque|sesion|red|red-evento|sonido|musica|musica-demonio ...\n");
  return 2;
}
