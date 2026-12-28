/* Ventanas externas del lector y utilidades de escritorio: reemplaza a ventana.sh, abrir.sh y teclado.sh.
   tableta ventana navegador|archivos|terminal : abre la ventana, la barra inferior y espera a que se cierre
   tableta teclado                              : muestra u oculta el teclado en pantalla
   tableta abrir RUTA                           : (desde Archivos) deja el libro elegido para el lector y cierra Archivos */
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include "tableta.h"

#define UID_NAV 1001

static void entorno_x(void) {
  unsetenv("LC_ALL"); unsetenv("LD_LIBRARY_PATH"); unsetenv("LD_PRELOAD");
  unsetenv("SDL_FULLSCREEN"); unsetenv("SDL_VIDEO_DRIVER"); unsetenv("SDL_RENDER_DRIVER");
  setenv("DISPLAY", ":0", 1);
}

static void a_archivo(const char *ruta) {
  int fd = open(ruta, O_WRONLY | O_CREAT | O_TRUNC | O_APPEND, 0600);
  if (fd >= 0) { dup2(fd, 1); dup2(fd, 2); if (fd > 2) close(fd); }
}

int cmd_teclado(int argc, char **argv) {
  (void)argc; (void)argv;
  int p = pid_de("svkbd-mobile-intl");
  if (p > 0) { kill(p, SIGTERM); return 0; }
  execlp("svkbd-mobile-intl", "svkbd-mobile-intl", "-d", "-fn", "Inter 18pt:pixelsize=24", "-g", "600x330+0+605", (char *)NULL);
  return 1;
}

int cmd_abrir(int argc, char **argv) {
  if (argc < 2) return 2;
  dir_control(CONTROL);
  int fd = open(CONTROL "/abrir", O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW, 0600);
  if (fd < 0) return 1;
  size_t n = strlen(argv[1]);
  if (write(fd, argv[1], n) != (ssize_t)n) { close(fd); return 1; }
  close(fd);
  int p = pid_de("pcmanfm");
  if (p > 0) kill(p, SIGTERM);
  return 0;
}

/* Badwolf sin privilegios: usuario navegador (uid 1001, grupo aid_inet para la red), sin nuevos privilegios, entorno limpio. WebKit sin sandbox
   (bwrap no funciona en el kernel 4.9) y sin GL (no hay DRI3): el aislamiento es el usuario + no-new-privs. */
static void navegador(void) {
  char *x[] = { "xhost", "+si:localuser:navegador", NULL };
  pid_t h = fork();
  if (h == 0) { a_archivo("/dev/null"); execvp(x[0], x); _exit(127); }
  if (h > 0) waitpid(h, NULL, 0);
  a_archivo("/root/navegador.txt");
  if (initgroups("navegador", UID_NAV) || setgid(UID_NAV) || setuid(UID_NAV)) { perror("setuid"); _exit(1); }
  if (prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0)) _exit(1);
  /* desde aqui todo corre sin privilegios: nada de root dentro de un directorio que controla el usuario navegador */
  char *r[] = { "rm", "-rf", "/home/navegador/.run", NULL };
  lanzar(r, 1);
  if (mkdir("/home/navegador/.run", 0700)) { perror("mkdir .run"); _exit(1); }
  clearenv();
  setenv("PATH", "/usr/bin:/bin", 1); setenv("HOME", "/home/navegador", 1); setenv("USER", "navegador", 1); setenv("DISPLAY", ":0", 1);
  setenv("XDG_RUNTIME_DIR", "/home/navegador/.run", 1); setenv("GSETTINGS_BACKEND", "memory", 1); setenv("LANG", "es_ES.UTF-8", 1);
  setenv("WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS", "1", 1); setenv("WEBKIT_DISABLE_COMPOSITING_MODE", "1", 1);
  setenv("WEBKIT_DISABLE_DMABUF_RENDERER", "1", 1);
  if (chdir("/home/navegador")) _exit(1);
  execlp("badwolf", "badwolf", "https://html.duckduckgo.com/html", (char *)NULL);
  _exit(127);
}

int cmd_ventana(int argc, char **argv) {
  if (argc < 2) { fprintf(stderr, "uso: tableta ventana navegador|archivos|terminal\n"); return 2; }
  entorno_x();
  if (chdir("/root")) return 1;
  int propia = x_iniciar(); /* con el lector sin X, Xorg vive solo mientras dure esta ventana */
  if (propia < 0) { x_parar(); return 1; }
  unlink(CONTROL "/abrir");
  const char *que = argv[1], *clase;
  pid_t p = fork();
  if (p < 0) return 1;
  if (!strcmp(que, "navegador")) { clase = "badwolf"; if (p == 0) navegador(); }
  else if (!strcmp(que, "archivos")) { clase = "pcmanfm"; if (p == 0) { execlp("pcmanfm", "pcmanfm", "/root/libros", (char *)NULL); _exit(127); } }
  else if (!strcmp(que, "terminal")) {
    clase = "xterm";
    if (p == 0) {
      if (fork() == 0) { sleep(2); char *t[] = { "/root/tableta", "teclado", NULL }; execv(t[0], t); _exit(127); }
      execlp("xterm", "xterm", "-fa", "DejaVu Sans Mono", "-fs", "10", "-e", "su", "-l", "emax", "-s", "/bin/bash", (char *)NULL);
      _exit(127);
    }
  } else { if (p == 0) _exit(1); waitpid(p, NULL, 0); if (propia) x_parar(); return 1; }
  char pid_s[16]; snprintf(pid_s, sizeof pid_s, "%d", p);
  pid_t b = fork();
  if (b == 0) { char *a[] = { "/root/barra", pid_s, (char *)clase, NULL }; execv(a[0], a); _exit(127); }
  int st;
  while (waitpid(p, &st, 0) < 0 && errno == EINTR) ;
  if (b > 0) kill(b, SIGTERM);
  if (!strcmp(que, "navegador")) { /* cierra el acceso a X del usuario navegador y termina lo que haya dejado */
    char *q[] = { "pkill", "-KILL", "-u", "navegador", NULL }; lanzar(q, 1);
    char *x[] = { "xhost", "-si:localuser:navegador", NULL }; lanzar(x, 1);
  }
  int k = pid_de("svkbd-mobile-intl");
  if (k > 0) kill(k, SIGTERM);
  if (propia) x_parar();
  return 0;
}
