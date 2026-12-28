/* Dentro de Alpine: reemplaza a sesion.sh y abrir-lector.sh (Xorg + botones + IceWM + KOReader). */
#define _GNU_SOURCE
#include <errno.h>
#include <dirent.h>
#include <sys/un.h>
#include <sys/socket.h>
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

static pid_t kx, kb, ki, kk;   /* Xorg, botones, icewm, KOReader */
static int estado_kk;

/* lanza un programa con salida a un archivo; devuelve el pid */
static pid_t lanzar_en(char *const argv[], const char *salida) {
  pid_t p = fork();
  if (p < 0) perror(argv[0]);
  if (p != 0) return p;
  int fd = open(salida ? salida : "/dev/null", O_WRONLY | O_CREAT | O_TRUNC | O_APPEND, 0600); /* O_APPEND: rotar_logs puede truncar sin dejar huecos */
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

static void aviso_pan(void) {
  int f = open("/run/tableta/pan", O_RDWR | O_NONBLOCK);
  if (f >= 0) { if (write(f, "x", 1) < 0) ; close(f); }
}

/* abrir-lector.sh: logo en pantalla y KOReader al frente (dibuja directo en la pantalla) */
static pid_t abrir_lector(int nativo) {
  if (nativo) {
    /* lector nativo: es un cliente X normal (Xorg + novt copian a la pantalla), no usa el modo directo */
    unlink("/run/tableta/directo");
    aviso_pan();
    pid_t p = fork();
    if (p != 0) return p;
    unsetenv("LD_PRELOAD");
    if (chdir("/root") < 0) _exit(127);
    int fd = open("/root/lector-c.txt", O_WRONLY | O_CREAT | O_TRUNC | O_APPEND, 0600);
    if (fd >= 0) { dup2(fd, 1); dup2(fd, 2); if (fd > 2) close(fd); }
    execl("/root/lector-c/lector-c", "lector-c", (char *)NULL);
    _exit(127);
  }
  close(open("/run/tableta/directo", O_CREAT | O_WRONLY, 0600));
  dormir_ms(50);
  int r = open("/root/abriendo.raw", O_RDONLY), f = open("/dev/fb0", O_WRONLY);
  if (r >= 0 && f >= 0) {
    static char b[65536];
    ssize_t n;
    while ((n = read(r, b, sizeof b)) > 0) if (write(f, b, n) != n) break;
  }
  if (r >= 0) close(r);
  if (f >= 0) close(f);
  aviso_pan();
  pid_t p = fork();
  if (p != 0) return p;
  setenv("SDL_FULLSCREEN", "1", 1); setenv("SDL_VIDEO_DRIVER", "x11", 1);
  setenv("SDL_RENDER_DRIVER", "software", 1); setenv("KO_TABLETA", "1", 1);
  setenv("LC_ALL", "en_US.UTF-8", 1); setenv("KO_MULTIUSER", "1", 1);
  if (chdir("/opt/koreader/lib/koreader") < 0) _exit(127);
  int fd = open("/root/ko.txt", O_WRONLY | O_CREAT | O_TRUNC | O_APPEND, 0600);
  if (fd >= 0) { dup2(fd, 1); dup2(fd, 2); if (fd > 2) close(fd); }
  execl("./reader.lua", "reader.lua", (char *)NULL);
  _exit(127);
}

/* con 1 GB, matar el navegador a tiempo antes de que el sistema se congele. Avisa a 8 % de RAM libre y mata a 4 %; el swap
 * (zram) no cuenta (-s 100). Solo se prefiere al navegador: mpv, xterm y el lector no se sacrifican antes que el navegador */
static void lanzar_earlyoom(void) {
  char *a[] = { "earlyoom", "-m", "8,4", "-s", "100,100", "-r", "0", "--prefer", "^(badwolf|WebKit.*)$",
                "--avoid", "^(luajit|lector-c|Xorg|icewm|botones|tableta|mpv|wpa_supplicant|udhcpc|adbd|healthd)$", NULL };
  lanzar_en(a, "/root/earlyoom.txt");
}

/* Rotacion de logs: si pasan de 256 KiB se guarda una copia en <log>.1 y el original se vacia (los procesos escriben con
 * O_APPEND y siguen sin huecos). Tambien baja el tamano maximo del .1 a 256 KiB. */
#define LOG_MAX (256 * 1024)
static void rotar_logs(void) {
  static const char *logs[] = { "/root/botones.txt", "/root/ko.txt", "/root/lector-c.txt", "/root/xorg.out", "/root/icewm.txt",
    "/root/red.txt", "/root/earlyoom.txt", "/root/papel.txt", "/run/tableta/musica.err", "/run/tableta/musica-demonio.err", NULL };
  static char b[65536];
  for (int i = 0; logs[i]; i++) {
    struct stat st;
    if (stat(logs[i], &st) < 0 || st.st_size <= LOG_MAX) continue;
    char d[300];
    snprintf(d, sizeof d, "%s.1", logs[i]);
    int o = open(logs[i], O_RDONLY), n = open(d, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (o >= 0 && n >= 0) {
      ssize_t k;
      lseek(o, st.st_size - LOG_MAX, SEEK_SET); /* solo la cola */
      while ((k = read(o, b, sizeof b)) > 0) if (write(n, b, k) != k) break;
      if (truncate(logs[i], 0)) perror("truncate");
    }
    if (o >= 0) close(o);
    if (n >= 0) close(n);
  }
}

static void lanzar_icewm(void) {
  char *a[] = { "icewm", NULL };
  ki = lanzar_en(a, "/root/icewm.txt");
}

/* pid de un proceso de ROOT con ese nombre (comm): el nombre solo no basta, cualquier usuario puede ponerselo a un proceso suyo */
static int pid_root(const char *nombre) {
  DIR *d = opendir("/proc"); struct dirent *e; int r = 0;
  while (d && (e = readdir(d))) {
    int p = atoi(e->d_name); if (p <= 0) continue;
    char ruta[64], c[64] = ""; struct stat st;
    snprintf(ruta, sizeof ruta, "/proc/%d", p); if (stat(ruta, &st) || st.st_uid != 0) continue;
    snprintf(ruta, sizeof ruta, "/proc/%d/comm", p);
    FILE *f = fopen(ruta, "r"); if (!f) continue;
    if (fgets(c, sizeof c, f)) c[strcspn(c, "\n")] = 0;
    fclose(f);
    if (!strcmp(c, nombre)) { r = p; break; }
  }
  if (d) closedir(d);
  return r;
}
/* el que escucha en el socket X0 es root (SO_PEERCRED) */
static int socket_de_root(void) {
  int s = socket(AF_UNIX, SOCK_STREAM, 0); if (s < 0) return 0;
  struct sockaddr_un a = { AF_UNIX }; struct ucred u; socklen_t n = sizeof u; int ok = 0;
  strcpy(a.sun_path, "/tmp/.X11-unix/X0");
  if (connect(s, (void *)&a, sizeof a) == 0 && getsockopt(s, SOL_SOCKET, SO_PEERCRED, &u, &n) == 0 && u.uid == 0) ok = 1;
  close(s); return ok;
}

/* Xorg + IceWM bajo demanda (modo sin X: solo mientras hay una ventana externa: navegador, archivos, terminal). */
void x_parar(void);
int x_iniciar(void) {
  /* no basta con que exista el socket: debe ser de root, con un Xorg de root detras y escuchando un proceso de root */
  { struct stat sk;
    if (pid_root("Xorg") > 0 && !lstat("/tmp/.X11-unix/X0", &sk) && S_ISSOCK(sk.st_mode) && sk.st_uid == 0 && socket_de_root()) return 0; }
  x_parar(); /* limpia cualquier Xorg/socket que no sea de confianza antes de arrancar el propio */
  char *a[] = { "/usr/libexec/Xorg", ":0", "vt7", "-nocursor", "-noreset", "-sharevts", "-novtswitch", "-keeptty",
                "-nolisten", "tcp", "-config", "/root/xorg.conf", "-logfile", "/root/xorg.log", NULL };
  setenv("LD_PRELOAD", "/root/novt.so", 1);
  pid_t k = lanzar_en(a, "/root/xorg.out");
  unsetenv("LD_PRELOAD");
  setenv("DISPLAY", ":0", 1);
  if (k <= 0 || !esperar_listo("/tmp/.X11-unix/X0", 100, 100)) return -1;
  { struct stat sk; if (lstat("/tmp/.X11-unix/X0", &sk) || !S_ISSOCK(sk.st_mode) || sk.st_uid != 0 || !socket_de_root()) return -1; }
  { char *b[] = { "timeout", "-k", "1", "5", "xrdb", "-nocpp", "-merge", "/root/.Xresources", NULL }; lanzar(b, 1); }
  { char *c[] = { "icewm", NULL }; lanzar_en(c, "/root/icewm.txt"); }
  return 1;
}
void x_parar(void) {
  const char *n[] = { "icewm", "Xorg", NULL };
  for (int i = 0; n[i]; i++) { int p = pid_root(n[i]); if (p > 0) { kill(p, SIGTERM); for (int j = 0; j < 40 && kill(p, 0) == 0; j++) dormir_ms(50); if (kill(p, 0) == 0) kill(p, SIGKILL); } }
  unlink("/tmp/.X11-unix/X0"); unlink("/tmp/.X0-lock");
}

static void parar(pid_t p, int ms) {
  if (p <= 0) return;
  kill(p, SIGTERM);
  for (int i = 0; i < ms / 50; i++) { if (waitpid(p, NULL, WNOHANG) == p || kill(p, 0) < 0) return; dormir_ms(50); }
}

int cmd_sesion(int argc, char **argv) {
  (void)argc; (void)argv;
  char res[64] = "falla";
  sethostname("tableta", 7);
  if (chdir("/root") < 0) perror("chdir");
  setenv("TZ", "<-03>3", 1); setenv("LANG", "es_ES.UTF-8", 1); setenv("XDG_RUNTIME_DIR", "/tmp/run", 1);
  mkdir("/tmp/run", 0700);
  if (dir_control(CONTROL)) { perror("/run/tableta"); return 1; }
  unlink("/run/tableta/pedido"); unlink("/run/tableta/directo"); unlink("/tmp/.X0-lock"); unlink("/tmp/.X11-unix/X0");
  unlink("/dev/input/tactil"); unlink("/run/tableta/pan");
  mkfifo("/run/tableta/pan", 0600);
  { char *a[] = { "/root/tableta", "musica", "stop", NULL }; lanzar(a, 1); }
  { int viejo = pid_de("earlyoom"); if (viejo > 0) { kill(viejo, SIGTERM); dormir_ms(100); } } /* relanzar con los umbrales actuales */
  lanzar_earlyoom();
  { char *a[] = { "/root/papel", NULL }; lanzar_en(a, "/root/papel.txt"); } /* tono papel en paralelo */
  { FILE *f = fopen("/root/.brillo", "r"); char b[32];
    if (f) { if (fgets(b, sizeof b, f) && b[0] > ' ') escribir("/sys/class/leds/lcd-backlight/brightness", b); fclose(f); } }
  { char *a[] = { "/root/botones", getenv("REPOSO") ? getenv("REPOSO") : "600", NULL }; kb = lanzar_en(a, "/root/botones.txt"); }
  if (kb <= 0 || !esperar_listo("/dev/input/tactil", 20, 200)) goto cerrar;
  int sinx = access("/root/.sin-x", F_OK) == 0; /* produccion: lector-c dibuja en el framebuffer, sin servidor X */
  if (!sinx) {
    char *a[] = { "/usr/libexec/Xorg", ":0", "vt7", "-nocursor", "-noreset", "-sharevts", "-novtswitch", "-keeptty",
                  "-nolisten", "tcp", "-config", "/root/xorg.conf", "-logfile", "/root/xorg.log", NULL };
    setenv("LD_PRELOAD", "/root/novt.so", 1);
    kx = lanzar_en(a, "/root/xorg.out");
    unsetenv("LD_PRELOAD");
  }
  if (!sinx) {
    setenv("DISPLAY", ":0", 1);
    if (kx <= 0 || !esperar_listo("/tmp/.X11-unix/X0", 100, 100)) goto cerrar;
  }
  marca(sinx ? "sin-x" : "xorg-listo");
  if (access("/etc/wifi/apagado", F_OK) != 0 && access("/etc/wifi/sin-hw", F_OK) != 0) { char *a[] = { "/root/tableta", "red", "si", NULL }; lanzar_en(a, "/root/red.txt"); }
  if (!sinx) lanzar_icewm();
  if (!sinx && access("/root/.config/koreader/.tablet-5", F_OK) != 0) {
    char *a[] = { "timeout", "-k", "1", "10", "/bin/sh", "-c", "cd /opt/koreader/lib/koreader && exec ./luajit /root/preajustes.lua", NULL };
    pid_t p = lanzar_en(a, "/root/preajustes.txt");
    if (p > 0) waitpid(p, NULL, 0);
  }

  sigset_t m;
  sigemptyset(&m); sigaddset(&m, SIGCHLD);
  sigprocmask(SIG_BLOCK, &m, NULL);
  int sf = signalfd(-1, &m, SFD_CLOEXEC);
  int in = inotify_init1(IN_CLOEXEC);
  inotify_add_watch(in, CONTROL, IN_CLOSE_WRITE | IN_MOVED_TO);

  int fallas = 0, respaldo = 0, nativo = 0, xrdb_hecho = 0;
  long tic = 0;
  long icewm_en = sinx || ki > 0 ? 0 : uptime_ms() + 1000; /* 0 = nada pendiente */
  while (fallas < 3) {
    int usar_c = !respaldo && !access("/root/.usar-lector-c", F_OK) && !access("/root/lector-c/lector-c", X_OK);
    if (usar_c != nativo) fallas = 0;
    nativo = usar_c;
    for (int i = 0; (kk = abrir_lector(nativo)) <= 0; i++) {
      perror("fork lector");
      if (i == 2) goto cerrar;
      dormir_ms(500);
    }
    long t0 = uptime_ms();
    marca("lector-lanzado"); close(open("/run/tableta/listo", O_WRONLY | O_CREAT, 0600)); /* tinit lo mira */
    if (!sinx && !xrdb_hecho) { /* recursos X para IceWM/xterm/Badwolf: no hacen falta para el lector, asi no demoran su aparicion */
      char *a[] = { "timeout", "-k", "1", "5", "xrdb", "-nocpp", "-merge", "/root/.Xresources", NULL }; lanzar(a, 0); xrdb_hecho = 1;
    }
    int pedido = 0;
    for (;;) {
      /* eventos pendientes */
      int w;
      pid_t q;
      while ((q = waitpid(-1, &w, WNOHANG)) > 0) {
        if (q == kk) { kk = 0; estado_kk = w; }
        else if (q == kx) kx = 0;
        else if (q == ki) { ki = 0; icewm_en = uptime_ms() + 1000; }
        else if (q == kb) kb = 0;
      }
      if (icewm_en && !sinx && kx > 0 && uptime_ms() >= icewm_en) {
        lanzar_icewm();
        icewm_en = ki > 0 ? 0 : uptime_ms() + 1000;
      }
      FILE *f = fopen("/run/tableta/pedido", "r");
      if (f) {
        char b[64] = "";
        if (fgets(b, sizeof b, f) && b[0] > ' ') { b[strcspn(b, "\r\n")] = 0; strcpy(res, b); pedido = 1; }
        fclose(f);
      }
      /* vigilancia cada 30 s: rota logs y relanza earlyoom si murio */
      if (uptime_ms() >= tic) { tic = uptime_ms() + 30000; rotar_logs(); if (!pid_de("earlyoom")) lanzar_earlyoom(); }
      if (pedido || kk <= 0 || (!sinx && kx <= 0) || kb <= 0) break;
      long espera = tic - uptime_ms();
      if (icewm_en && icewm_en - uptime_ms() < espera) espera = icewm_en - uptime_ms();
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
    if ((!sinx && kx <= 0) || kb <= 0) break; /* Xorg o botones murieron: la sesion termina como "falla" y lector-arranque la relanza entera */

    if (uptime_ms() - t0 < 20000) fallas++; else fallas = 0;
    if (!nativo && WIFEXITED(estado_kk) && WEXITSTATUS(estado_kk) == 85) dormir_ms(250);
    if (nativo && fallas == 3) {
      /* Ignorar .usar-lector-c solo por esta sesion. KOReader tiene sus propios tres intentos. */
      respaldo = 1;
      fallas = 0;
    }
  }
cerrar:
  { char *a[] = { "/root/tableta", "musica", "stop", NULL }; lanzar(a, 1); }
  if (kb > 0) kill(kb, SIGTERM);
  if (kx > 0) kill(kx, SIGTERM);
  dormir_ms(1000);
  sync();
  char r2[80];
  snprintf(r2, sizeof r2, "%s\n", res);
  int fd = open("/root/resultado", O_WRONLY | O_CREAT | O_TRUNC, 0600);
  if (fd >= 0) { if (write(fd, r2, strlen(r2)) < 0) ; close(fd); }
  return 0;
}
