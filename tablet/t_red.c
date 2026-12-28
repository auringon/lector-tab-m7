/* WiFi sin Android: reemplaza a red.sh y red-evento.sh (wpa_supplicant, wpa_cli, udhcpc y ntpd siguen siendo binarios externos). */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include "tableta.h"

static void matar(const char *pidfile) {
  FILE *f = fopen(pidfile, "r");
  if (f) { int p = 0; if (fscanf(f, "%d", &p) == 1 && p > 1) kill(p, SIGTERM); fclose(f); }
  unlink(pidfile);
}

static void limpiar_env(void) { unsetenv("LC_ALL"); unsetenv("LD_LIBRARY_PATH"); unsetenv("LD_PRELOAD"); }

/* ¿hay una regla de ip que empiece con "1:"? (ip rule | grep -q '^1:') */
static int hay_regla_1(void) {
  int p[2], si = 0;
  if (pipe(p) < 0) return 0;
  pid_t c = fork();
  if (c == 0) {
    dup2(p[1], 1); close(p[0]); close(p[1]);
    execlp("ip", "ip", "rule", (char *)NULL);
    _exit(127);
  }
  close(p[1]);
  FILE *f = fdopen(p[0], "r");
  char l[256];
  while (f && fgets(l, sizeof l, f)) if (l[0] == '1' && l[1] == ':') si = 1;
  if (f) fclose(f);
  waitpid(c, NULL, 0);
  return si;
}

int cmd_red(int argc, char **argv) {
  limpiar_env();
  int si = argc > 1 && !strcmp(argv[1], "si");
  if (argc < 2 || (!si && strcmp(argv[1], "no"))) { fprintf(stderr, "uso: tableta red si|no\n"); return 2; }
  matar("/run/wpa_cli.pid"); matar("/run/udhcpc.pid"); matar("/run/wpa.pid");
  dormir_ms(500);
  if (!si) {
    char *a[] = { "ip", "addr", "flush", "dev", "wlan0", NULL }, *b[] = { "ip", "link", "set", "wlan0", "down", NULL };
    lanzar(a, 1); lanzar(b, 1);
    close(open("/etc/wifi/apagado", O_CREAT | O_WRONLY, 0644));
    return 0;
  }
  unlink("/etc/wifi/apagado"); mkdir("/run/wpa", 0755); unlink("/run/wpa/wlan0");
  for (int i = 0; i < 60 && access("/sys/class/net/wlan0", F_OK) != 0; i++) dormir_ms(500); /* el chip se enciende en paralelo al arranque */
  { char *a[] = { "ip", "link", "set", "wlan0", "up", NULL }; if (lanzar(a, 1)) return 1; }
  if (!hay_regla_1()) { /* las reglas de Android rechazan todo lo que no arme su propio servicio de red */
    char *a[] = { "ip", "rule", "add", "pref", "1", "lookup", "main", NULL }; lanzar(a, 1); }
  { char *a[] = { "wpa_supplicant", "-B", "-P", "/run/wpa.pid", "-i", "wlan0", "-D", "nl80211", "-c", "/etc/wifi/redes.conf", NULL };
    if (lanzar(a, 1)) return 1; }
  /* wpa_cli llama a la accion con (interfaz, evento): un enlace a este mismo binario */
  unlink("/root/red-evento"); symlink("/root/tableta", "/root/red-evento");
  { char *a[] = { "wpa_cli", "-p", "/run/wpa", "-i", "wlan0", "-B", "-P", "/run/wpa_cli.pid", "-a", "/root/red-evento", NULL };
    return lanzar(a, 1) ? 1 : 0; }
}

/* tableta red-evento <interfaz> CONNECTED|DISCONNECTED   (lo llama wpa_cli) */
int cmd_red_evento(int argc, char **argv) {
  limpiar_env();
  matar("/run/udhcpc.pid");
  if (argc > 2 && !strcmp(argv[2], "CONNECTED")) {
    pid_t p = fork();
    if (p == 0) {
      int fd = open("/root/dhcp.txt", O_WRONLY | O_CREAT | O_TRUNC, 0666);
      if (fd >= 0) { dup2(fd, 1); dup2(fd, 2); }
      execlp("udhcpc", "udhcpc", "-b", "-i", "wlan0", "-t", "10", "-T", "1", "-p", "/run/udhcpc.pid", (char *)NULL);
      _exit(127);
    }
    waitpid(p, NULL, 0);
    /* hora por NTP (maximo 40 s) y al reloj de hardware, sin bloquear a wpa_cli */
    if (fork() == 0) {
      setsid();
      if (fork() != 0) _exit(0);
      int fd = open("/root/hora.txt", O_WRONLY | O_CREAT | O_TRUNC, 0666);
      if (fd >= 0) { dup2(fd, 1); dup2(fd, 2); }
      pid_t n = fork();
      if (n == 0) { execlp("ntpd", "ntpd", "-n", "-q", "-p", "pool.ntp.org", (char *)NULL); _exit(127); }
      int st = -1;
      for (int i = 0; i < 400; i++) {
        if (waitpid(n, &st, WNOHANG) == n) break;
        dormir_ms(100);
        if (i == 399) { kill(n, SIGKILL); waitpid(n, &st, 0); st = 1; }
      }
      if (WIFEXITED(st) && WEXITSTATUS(st) == 0) {
        char *a[] = { "hwclock", "-w", "-u", "-f", "/dev/rtc0", NULL };
        execvp(a[0], a);
      }
      _exit(1);
    }
  } else {
    char *a[] = { "ip", "addr", "flush", "dev", "wlan0", NULL };
    lanzar(a, 1);
  }
  return 0;
}
