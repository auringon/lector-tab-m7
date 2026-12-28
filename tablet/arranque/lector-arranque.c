/* Lo ejecuta init (lector.rc) en lugar de lector-arranque.sh. Misma logica, sin shell:
   cuenta intentos de arranque, lanza /data/linux/lector.sh (hasta 3 veces) y, si algo falla,
   deja la tablet prendida con adb para repararla. Compilar estatico (musl) en la tableta:
   gcc -O2 -static -o lector-arranque lector-arranque.c */
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define L "/data/linux"

static void propiedad(const char *k, const char *v) {
  int s = socket(AF_UNIX, SOCK_STREAM, 0);
  struct sockaddr_un a = { AF_UNIX };
  uint32_t cmd = 0x00020001, kl = strlen(k), vl = strlen(v);
  int32_t r;
  if (s < 0) return;
  strcpy(a.sun_path, "/dev/socket/property_service");
  if (connect(s, (void *)&a, sizeof a) == 0 && write(s, &cmd, 4) == 4 && write(s, &kl, 4) == 4 &&
      write(s, k, kl) == (ssize_t)kl && write(s, &vl, 4) == 4 && write(s, v, vl) == (ssize_t)vl)
    if (read(s, &r, 4) < 0) ;
  close(s);
}

static void escribir(const char *ruta, const char *t) {
  int fd = open(ruta, O_WRONLY | O_CREAT | O_TRUNC, 0644);
  if (fd >= 0) { if (write(fd, t, strlen(t)) < 0) ; close(fd); }
}

static int pid_de(const char *nombre) {
  char c[64], r[64];
  for (int p = 2; p < 40000; p++) {
    snprintf(r, sizeof r, "/proc/%d/comm", p);
    FILE *f = fopen(r, "r");
    if (!f) continue;
    if (fgets(c, sizeof c, f)) c[strcspn(c, "\n")] = 0;
    fclose(f);
    if (!strcmp(c, nombre)) return p;
  }
  return 0;
}

int main(void) {
  setenv("PATH", "/sbin:/system/sbin:/system/bin:/system/xbin:/vendor/bin:/vendor/xbin", 1);
  int fd = open(L "/arranque.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
  if (fd >= 0) { dup2(fd, 1); dup2(fd, 2); }
  setvbuf(stdout, NULL, _IOLBF, 0);
  time_t t = time(NULL);
  printf("%s", ctime(&t));
  { FILE *f = fopen("/proc/uptime", "r"); char b[64]; if (f) { if (fgets(b, sizeof b, f)) fputs(b, stdout); fclose(f); } }
  propiedad("sys.usb.config", "adb");
  int n = 0;
  { FILE *f = fopen(L "/intentos", "r"); if (f) { if (fscanf(f, "%d", &n) != 1) n = 0; fclose(f); } }
  n++;
  printf("arranque %d\n", n);
  /* 3 reinicios seguidos sin llegar a 60 s de uso: este arranque no abre Linux */
  if (n > 3) { escribir(L "/intentos", "0\n"); sync(); puts("demasiadas fallas"); return 1; }
  char s[16];
  snprintf(s, sizeof s, "%d\n", n);
  escribir(L "/intentos", s); sync();
  if (fork() == 0) { /* a los 60 s con la pantalla viva, el arranque cuenta como bueno */
    sleep(60);
    if (pid_de("Xorg") || pid_de("cage")) escribir(L "/intentos", "0\n");
    sync();
    _exit(0);
  }
  for (int v = 0; v < 3;) {
    pid_t p = fork();
    if (p == 0) { execl("/system/bin/sh", "sh", L "/lector.sh", (char *)NULL); _exit(127); }
    int st = -1;
    waitpid(p, &st, 0);
    if (WIFEXITED(st) && WEXITSTATUS(st) == 0) { sleep(60); return 0; } /* 0 = apagar o reiniciar en curso */
    v++;
    printf("falla %d\n", v);
    sleep(3);
  }
  return 1;
}
