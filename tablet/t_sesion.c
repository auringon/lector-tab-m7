/* Dentro de Alpine: la sesion. Sin servidor X: arranca botones (tactil/boton de encendido), papel, WiFi, SSH y el lector nativo
 * (lector-c dibuja directo en el framebuffer). Terminal, archivos y web viven dentro del lector. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/inotify.h>
#include <sys/signalfd.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include "tableta.h"

static pid_t kb, kk, kd;   /* botones, lector-c, dropbear */
static sigset_t mascara_previa;

/* lanza un programa con salida a un archivo; devuelve el pid */
static pid_t lanzar_en(char *const argv[], const char *salida) {
  pid_t p = fork();
  if (p < 0) perror(argv[0]);
  if (p != 0) return p;
  if (sigprocmask(SIG_SETMASK, &mascara_previa, NULL) < 0) _exit(127);
  int fd = open(salida ? salida : "/dev/null", O_WRONLY | O_CREAT | O_NOFOLLOW | O_TRUNC | O_APPEND, 0600); /* O_APPEND: rotar_logs puede truncar sin dejar huecos */
  if (fd >= 0) { dup2(fd, 1); dup2(fd, 2); if (fd > 2) close(fd); }
  int n = open("/dev/null", O_RDONLY);
  if (n >= 0) { dup2(n, 0); if (n > 2) close(n); }
  execvp(argv[0], argv);
  _exit(127);
}

static int esperar_listo(const char *ruta, int veces, int ms) {
  for (int i = 0; i < veces && access(ruta, F_OK) != 0; i++) dormir_ms(ms);
  return access(ruta, F_OK) == 0;
}

static pid_t abrir_lector(void) {
  pid_t p = fork();
  if (p != 0) return p;
  if (sigprocmask(SIG_SETMASK, &mascara_previa, NULL) < 0) _exit(127);
  if (chdir("/root") < 0) _exit(127);
  int fd = open("/root/lector-c.txt", O_WRONLY | O_CREAT | O_NOFOLLOW | O_TRUNC | O_APPEND, 0600);
  if (fd >= 0) { dup2(fd, 1); dup2(fd, 2); if (fd > 2) close(fd); }
  execl("/root/lector-c/lector-c", "lector-c", (char *)NULL);
  _exit(127);
}

/* con 1 GB, sacrificar el programa pesado a tiempo antes de que el sistema se congele (reemplaza a earlyoom: 8 despertares por
 * segundo contra 0,3 de esto). Con menos de 8 % de RAM disponible pide cerrar w3m/less (SIGTERM); con menos de 4 %, SIGKILL.
 * El swap (zram) no cuenta. El lector, mpv y los servicios no se tocan. */
static void guardia_memoria(void) {
  long total = 0, disp = -1; char l[128];
  FILE *f = fopen("/proc/meminfo", "r"); if (!f) return;
  while (fgets(l, sizeof l, f)) { sscanf(l, "MemTotal: %ld", &total); sscanf(l, "MemAvailable: %ld", &disp); }
  fclose(f);
  if (total <= 0 || disp < 0 || disp * 100 / total >= 8) return;
  int sig = disp * 100 / total < 4 ? SIGKILL : SIGTERM;
  const char *n[] = { "w3m", "less", NULL };
  for (int i = 0; n[i]; i++) { int p = pid_de(n[i]); if (p > 0) kill(p, sig); }
}

/* SSH por WiFi, solo con clave (/root/.ssh/authorized_keys): dropbear en primer plano para vigilarlo */
static void lanzar_ssh(void) {
  if (access("/root/.ssh/authorized_keys", R_OK) != 0) return; /* sin clave instalada no se abre el puerto */
  mkdir("/etc/dropbear", 0700);
  char *a[] = { "dropbear", "-F", "-E", "-R", "-s", "-p", "22", NULL };
  kd = lanzar_en(a, "/root/dropbear.txt");
}

/* Rotacion de logs: si pasan de 256 KiB se guarda una copia en <log>.1 y el original se vacia (los procesos escriben con
 * O_APPEND y siguen sin huecos). Tambien baja el tamano maximo del .1 a 256 KiB. */
#define LOG_MAX (256 * 1024)
static void rotar_logs(void) {
  static const char *logs[] = { "/root/botones.txt", "/root/lector-c.txt", "/root/dropbear.txt",
    "/root/red.txt", "/root/papel.txt", "/run/tableta/musica.err", "/run/tableta/musica-demonio.err", NULL };
  static char b[65536];
  for (int i = 0; logs[i]; i++) {
    struct stat st;
    if (lstat(logs[i], &st) < 0 || !S_ISREG(st.st_mode) || st.st_size <= LOG_MAX) continue;
    int o = open(logs[i], O_RDWR | O_NOFOLLOW | O_NONBLOCK);
    if (o < 0) continue;
    if (!fstat(o, &st) && S_ISREG(st.st_mode) && st.st_size > LOG_MAX &&
        lseek(o, st.st_size - LOG_MAX, SEEK_SET) >= 0) {
      char d[300];
      snprintf(d, sizeof d, "%s.1", logs[i]);
      int n = open(d, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW | O_NONBLOCK, 0600);
      if (n >= 0) {
        size_t falta = LOG_MAX;
        while (falta) {
          ssize_t k = read(o, b, falta < sizeof b ? falta : sizeof b);
          if (k <= 0 || write(n, b, k) != k) break;
          falta -= k;
        }
        if (!close(n) && !falta && ftruncate(o, 0)) perror("ftruncate");
      }
    }
    close(o);
  }
}

static void parar(pid_t p, int ms) {
  if (p <= 0) return;
  kill(p, SIGTERM);
  for (int i = 0; i < ms / 50; i++) {
    pid_t q = waitpid(p, NULL, WNOHANG);
    if (q == p || (q < 0 && errno == ECHILD)) return;
    dormir_ms(50);
  }
  kill(p, SIGKILL);
}

int cmd_sesion(int argc, char **argv) {
  (void)argc; (void)argv;
  char res[64] = "falla";
  if (sigprocmask(SIG_SETMASK, NULL, &mascara_previa) < 0) return 1;
  sethostname("tableta", 7);
  if (chdir("/root") < 0) perror("chdir");
  setenv("TZ", "<-03>3", 1); setenv("LANG", "es_ES.UTF-8", 1); setenv("XDG_RUNTIME_DIR", "/tmp/run", 1);
  if (dir_control("/tmp/run")) { perror("/tmp/run"); return 1; }
  if (dir_control(CONTROL)) { perror("/run/tableta"); return 1; }
  unlink("/run/tableta/pedido"); unlink("/run/tableta/listo"); unlink("/run/tableta/vivo");
  unlink("/dev/input/tactil");
  { char *a[] = { "/root/tableta", "musica", "stop", NULL }; lanzar(a, 1); }
  { char *a[] = { "/root/papel", NULL }; lanzar_en(a, "/root/papel.txt"); } /* tono papel en paralelo */
  { FILE *f = fopen("/root/.brillo", "r"); char b[32];
    if (f) { if (fgets(b, sizeof b, f) && b[0] > ' ') escribir("/sys/class/leds/lcd-backlight/brightness", b); fclose(f); } }
  { char *a[] = { "/root/botones", getenv("REPOSO") ? getenv("REPOSO") : "600", NULL }; kb = lanzar_en(a, "/root/botones.txt"); }
  if (kb <= 0 || !esperar_listo("/dev/input/tactil", 20, 200)) goto cerrar;
  marca("sin-x");
  if (access("/etc/wifi/apagado", F_OK) != 0 && access("/etc/wifi/sin-hw", F_OK) != 0) { char *a[] = { "/root/tableta", "red", "si", NULL }; lanzar_en(a, "/root/red.txt"); }
  lanzar_ssh();

  sigset_t m;
  sigemptyset(&m); sigaddset(&m, SIGCHLD);
  sigprocmask(SIG_BLOCK, &m, NULL);
  int sf = signalfd(-1, &m, SFD_CLOEXEC);
  int in = inotify_init1(IN_CLOEXEC);
  inotify_add_watch(in, CONTROL, IN_CLOSE_WRITE | IN_MOVED_TO);

  int fallas = 0;
  long long tic = 0;
  while (fallas < 3) {
    if ((kk = abrir_lector()) <= 0) { perror("fork lector"); goto cerrar; }
    long long t0 = uptime_ms();
    marca("lector-lanzado"); close(open("/run/tableta/listo", O_WRONLY | O_CREAT, 0600)); /* tinit lo mira */
    int pedido = 0;
    for (;;) {
      pid_t q;
      while ((q = waitpid(-1, NULL, WNOHANG)) > 0) {
        if (q == kk) kk = 0;
        else if (q == kb) kb = 0;
        else if (q == kd) kd = 0;
      }
      FILE *f = fopen("/run/tableta/pedido", "r");
      if (f) {
        char b[64];
        if (fgets(b, sizeof b, f)) {
          b[strcspn(b, "\r\n")] = 0;
          if (!strcmp(b, "apagar") || !strcmp(b, "reiniciar")) { strcpy(res, b); pedido = 1; }
        }
        fclose(f);
      }
      if (pedido || kk <= 0 || kb <= 0) break;
      /* memoria cada 3 s; cada 30 s: rota logs y relanza dropbear si murio */
      guardia_memoria();
      if (uptime_ms() >= tic) { tic = uptime_ms() + 30000; rotar_logs(); if (kd <= 0) lanzar_ssh(); }
      long long espera = tic - uptime_ms();
      if (espera > 3000) espera = 3000;
      if (espera < 0) espera = 0;
      struct pollfd pf[2] = { { sf, POLLIN, 0 }, { in, POLLIN, 0 } };
      if (poll(pf, 2, espera) > 0) {
        char b[4096];
        if (pf[0].revents & POLLIN) { struct signalfd_siginfo si; if (read(sf, &si, sizeof si) < 0) ; }
        if (pf[1].revents & POLLIN) { if (read(in, b, sizeof b) < 0) ; }
      }
    }
    if (pedido) { parar(kk, 2000); kk = 0; break; }
    if (kk > 0) { parar(kk, 2000); kk = 0; }
    if (kb <= 0) break; /* botones murio: la sesion termina como "falla" y lector-arranque la relanza entera */
    if (uptime_ms() - t0 < 20000) fallas++; else fallas = 0;
  }
cerrar:
  sigprocmask(SIG_SETMASK, &mascara_previa, NULL);
  { char *a[] = { "/root/tableta", "musica", "stop", NULL }; lanzar(a, 1); }
  if (kb > 0) kill(kb, SIGTERM);
  if (kd > 0) kill(kd, SIGTERM);
  dormir_ms(1000);
  sync();
  char r2[80];
  snprintf(r2, sizeof r2, "%s\n", res);
  int fd = open("/root/resultado", O_WRONLY | O_CREAT | O_TRUNC, 0600);
  if (fd < 0) { perror("resultado"); return 1; }
  int ok = write(fd, r2, strlen(r2)) == (ssize_t)strlen(r2);
  if (close(fd) < 0 || !ok) return 1;
  return 0;
}
