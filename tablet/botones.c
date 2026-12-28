/* Boton de encendido, reposo por inactividad y reinicio con VOL+ y VOL- 3 s. Uso: botones [seg_inactividad] */
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <linux/uinput.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <sys/wait.h>
#define BR "/sys/class/leds/lcd-backlight/brightness"
#define RUN(n) "/run/tableta/" n /* carpeta de los archivos de control (root, 0700); un solo lugar para cambiarla */
static int kf, tf, dormido, brillo = 150;
static long long ahora(void) {
  struct timespec t; clock_gettime(CLOCK_BOOTTIME, &t);
  return t.tv_sec * 1000LL + t.tv_nsec / 1000000;
}
static int esc(const char *p, const char *v) {
  int f = open(p, O_WRONLY); if (f < 0) return -1;
  int r = write(f, v, strlen(v)); close(f); return r;
}
static int leer(const char *p) {
  char b[32] = {0}; int f = open(p, O_RDONLY); if (f < 0) return -1;
  int r = read(f, b, 31); close(f); return r > 0 ? atoi(b) : -1;
}
/* bloqueos que dejan init y los servicios de fabrica: con uno solo no se puede suspender. Se lee la lista completa
 * (no 512 bytes) y se sueltan solo los ajenos: los que empiezan con "tableta" son nuestros y se respetan. */
static void liberar(void) {
  static char b[8192]; int f = open("/sys/power/wake_lock", O_RDONLY); if (f < 0) return;
  int r = read(f, b, sizeof b - 1); close(f); if (r <= 0) return;
  b[r] = 0;
  for (char *q = strtok(b, " \n"); q; q = strtok(NULL, " \n")) {
    if (!strncmp(q, "tableta", 7)) continue;
    if (esc("/sys/power/wake_unlock", q) > 0) printf("wake_lock liberado: %s\n", q);
  }
}
/* Tactil: el panel habla multitactil tipo A sin ranuras; se traduce a tipo B, que Xorg entrega como toque real. */
static int uf = -1, abajo, espera, sig;
static int nc, cx[10], cy[10], ci[10], px, py, pid;
static int ran[10] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
static void emitir(int t, int c, int v) {
  struct input_event e; memset(&e, 0, sizeof e); e.type = t; e.code = c; e.value = v;
  if (write(uf, &e, sizeof e) < 0) perror("uinput");
}
static void quitar(int s) { emitir(EV_ABS, ABS_MT_SLOT, s); emitir(EV_ABS, ABS_MT_TRACKING_ID, -1); ran[s] = -1; }
static void soltar(void) {
  if (!abajo) return;
  for (int s = 0; s < 10; s++) if (ran[s] >= 0) quitar(s);
  emitir(EV_KEY, BTN_TOUCH, 0); emitir(EV_SYN, SYN_REPORT, 0); abajo = 0;
}
static void trama(void) {
  int i, s;
  if (!nc) { soltar(); espera = 0; return; }
  if (dormido) { espera = 1; return; } /* el dedo que estaba apoyado al despertar no cuenta */
  if (espera) return;
  for (s = 0; s < 10; s++) if (ran[s] >= 0) {
    for (i = 0; i < nc && ci[i] != ran[s]; i++);
    if (i == nc) quitar(s);
  }
  for (i = 0; i < nc; i++) {
    for (s = 0; s < 10 && ran[s] != ci[i]; s++);
    int nuevo = s == 10;
    if (nuevo) { for (s = 0; s < 10 && ran[s] >= 0; s++); if (s == 10) continue; }
    emitir(EV_ABS, ABS_MT_SLOT, s);
    if (nuevo) { ran[s] = ci[i]; emitir(EV_ABS, ABS_MT_TRACKING_ID, sig = (sig + 1) & 0x7fff); }
    emitir(EV_ABS, ABS_MT_POSITION_X, cx[i]); emitir(EV_ABS, ABS_MT_POSITION_Y, cy[i]);
  }
  emitir(EV_ABS, ABS_X, cx[0]); emitir(EV_ABS, ABS_Y, cy[0]);
  if (!abajo) { emitir(EV_KEY, BTN_TOUCH, 1); abajo = 1; }
  emitir(EV_SYN, SYN_REPORT, 0);
}
static void tocar(struct input_event *e) {
  static int hay;
  if (e->type == EV_ABS) {
    if (e->code == ABS_MT_POSITION_X) { px = e->value; hay = 1; }
    else if (e->code == ABS_MT_POSITION_Y) { py = e->value; hay = 1; }
    else if (e->code == ABS_MT_TRACKING_ID) pid = e->value;
  } else if (e->type == EV_SYN && e->code == SYN_MT_REPORT) {
    if (hay && nc < 10) { cx[nc] = px; cy[nc] = py; ci[nc++] = pid; }
    hay = 0;
  } else if (e->type == EV_SYN && e->code == SYN_REPORT) { trama(); nc = 0; hay = 0; }
}
static int crear(void) {
  struct uinput_user_dev u; char s[64], q[128]; int ma, mi; DIR *d; struct dirent *x;
  mknod("/dev/uinput", S_IFCHR | 0600, makedev(10, 223));
  uf = open("/dev/uinput", O_WRONLY | O_NONBLOCK | O_CLOEXEC);
  if (uf < 0) return -1;
  ioctl(uf, UI_SET_EVBIT, EV_KEY); ioctl(uf, UI_SET_KEYBIT, BTN_TOUCH);
  ioctl(uf, UI_SET_EVBIT, EV_ABS); ioctl(uf, UI_SET_ABSBIT, ABS_X); ioctl(uf, UI_SET_ABSBIT, ABS_Y);
  ioctl(uf, UI_SET_ABSBIT, ABS_MT_SLOT); ioctl(uf, UI_SET_ABSBIT, ABS_MT_TRACKING_ID);
  ioctl(uf, UI_SET_ABSBIT, ABS_MT_POSITION_X); ioctl(uf, UI_SET_ABSBIT, ABS_MT_POSITION_Y);
  ioctl(uf, UI_SET_PROPBIT, INPUT_PROP_DIRECT);
  memset(&u, 0, sizeof u); strcpy(u.name, "tactil-lector"); u.id.bustype = BUS_VIRTUAL;
  u.absmax[ABS_X] = 599; u.absmax[ABS_Y] = 1023;
  u.absmax[ABS_MT_SLOT] = 9; u.absmax[ABS_MT_TRACKING_ID] = 0x7fff;
  u.absmax[ABS_MT_POSITION_X] = 599; u.absmax[ABS_MT_POSITION_Y] = 1023;
  if (write(uf, &u, sizeof u) != sizeof u || ioctl(uf, UI_DEV_CREATE)) return -1;
  memset(s, 0, sizeof s);
  if (ioctl(uf, UI_GET_SYSNAME(sizeof s - 1), s) < 0) return -1;
  snprintf(q, sizeof q, "/sys/devices/virtual/input/%s", s);
  if (!(d = opendir(q))) return -1;
  while ((x = readdir(d))) if (!strncmp(x->d_name, "event", 5)) {
    snprintf(q, sizeof q, "/sys/devices/virtual/input/%s/%.20s/dev", s, x->d_name);
    FILE *f = fopen(q, "r");
    if (f && fscanf(f, "%d:%d", &ma, &mi) == 2) {
      fclose(f); closedir(d); unlink("/dev/input/tactil");
      return mknod("/dev/input/tactil", S_IFCHR | 0600, makedev(ma, mi));
    }
    if (f) fclose(f);
  }
  closedir(d); return -1;
}
/* escribe el pedido en un temporal y lo renombra: quien lo lee nunca ve un archivo a medias */
static void pedir(const char *txt) {
  char t[128]; snprintf(t, sizeof t, "%s.n", RUN("pedido"));
  int f = open(t, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW, 0600);
  if (f < 0) return;
  int ok = write(f, txt, strlen(txt)) == (ssize_t)strlen(txt);
  if (close(f) || !ok || rename(t, RUN("pedido"))) unlink(t);
}
/* mpv vivo de verdad: el aviso "sonando" que queda de un mpv muerto no debe impedir suspender */
static int suena(void) {
  if (access(RUN("sonando"), F_OK)) return 0;
  int p = 0; FILE *f = fopen(RUN("musica.pid"), "r");
  if (f) { if (fscanf(f, "%d", &p) != 1) p = 0; fclose(f); }
  char q[64], c[32] = ""; snprintf(q, sizeof q, "/proc/%d/comm", p);
  if (p > 1 && (f = fopen(q, "r"))) { if (!fgets(c, sizeof c, f)) c[0] = 0; fclose(f); }
  if (!strncmp(c, "mpv", 3)) return 1;
  unlink(RUN("sonando")); return 0;
}
static int cargando(void) { return leer("/sys/class/power_supply/usb/online") > 0 || leer("/sys/class/power_supply/ac/online") > 0; }
static void dormir(void) {
  int b = leer(BR); if (b > 0) brillo = b;
  soltar(); close(open(RUN("dormido"), O_CREAT | O_WRONLY, 0600));
  esc(BR, "0"); esc("/sys/class/graphics/fb0/blank", "4");
  dormido = 1; puts("duerme");
}
static void despertar(void) {
  char b[16];
  if (esc("/sys/class/graphics/fb0/blank", "0") != 1) { perror("unblank"); exit(1); }
  int f = open("/dev/fb0", O_RDWR);
  if (f >= 0) {
    struct fb_var_screeninfo v;
    if (!ioctl(f, FBIOGET_VSCREENINFO, &v)) ioctl(f, FBIOPAN_DISPLAY, &v);
    close(f);
  }
  /* Reponer la gamma sin esperar al controlador ni acumular hijos si se cuelga. */
  static pid_t gamma;
  if (gamma <= 0 || (waitpid(gamma, NULL, WNOHANG) < 0 && errno == ECHILD)) {
    gamma = fork();
    if (gamma < 0) perror("fork papel");
    if (gamma == 0) { execl("/root/papel", "papel", (char *)NULL); perror("papel"); _exit(127); }
  }
  usleep(80000); snprintf(b, sizeof b, "%d", brillo);
  if (esc(BR, b) != (int)strlen(b) && esc(BR, "150") != 3) { perror("brillo"); exit(1); }
  unlink(RUN("dormido")); dormido = 0; puts("despierta");
  f = open(RUN("pan"), O_WRONLY | O_NONBLOCK); /* que el escritorio muestre lo que cambio durmiendo */
  if (f >= 0) { if (write(f, "x", 1) < 0) perror("pan"); close(f); }
}
/* Pruebas desde la PC (pc/toque.sh): "x y" = toque; "x0 y0 x1 y1" = arrastre. Entran por el mismo dispositivo virtual que el panel. */
static int ff = -1;
static void sintetico(void) {
  char b[128]; ssize_t n = read(ff, b, sizeof b - 1);
  if (n <= 0) return;
  b[n] = 0;
  if (b[0] == 'd') { if (dormido) despertar(); return; } /* "despertar": como el boton de encendido */
  int puntos[4], k = 0;
  char *p = b, *fin;
  while (k < 4) {
    errno = 0;
    long v = strtol(p, &fin, 10);
    if (fin == p) break;
    if (errno == ERANGE || v < INT_MIN || v > INT_MAX) return;
    puntos[k++] = (int)v;
    p = fin;
  }
  if (k != 2 && k != 4) return;
  int x0 = puntos[0], y0 = puntos[1];
  int x1 = k == 4 ? puntos[2] : x0, y1 = k == 4 ? puntos[3] : y0;
  /* tipo B con ranura 0, igual que "trama": lo necesitan Xorg (ventanas externas) y lector-c (ABS_X/ABS_Y + BTN_TOUCH) */
  emitir(EV_ABS, ABS_MT_SLOT, 0); emitir(EV_ABS, ABS_MT_TRACKING_ID, sig = (sig + 1) & 0x7fff);
  emitir(EV_ABS, ABS_MT_POSITION_X, x0); emitir(EV_ABS, ABS_MT_POSITION_Y, y0);
  emitir(EV_ABS, ABS_X, x0); emitir(EV_ABS, ABS_Y, y0); emitir(EV_KEY, BTN_TOUCH, 1); emitir(EV_SYN, SYN_REPORT, 0);
  for (int i = 1; k == 4 && i <= 8; i++) {
    usleep(20000); int x = x0 + ((long long)x1 - x0) * i / 8, y = y0 + ((long long)y1 - y0) * i / 8;
    emitir(EV_ABS, ABS_MT_POSITION_X, x); emitir(EV_ABS, ABS_MT_POSITION_Y, y); emitir(EV_ABS, ABS_X, x); emitir(EV_ABS, ABS_Y, y); emitir(EV_SYN, SYN_REPORT, 0);
  }
  usleep(60000);
  emitir(EV_ABS, ABS_MT_SLOT, 0); emitir(EV_ABS, ABS_MT_TRACKING_ID, -1); emitir(EV_KEY, BTN_TOUCH, 0); emitir(EV_SYN, SYN_REPORT, 0);
}
int main(int c, char **v) {
  long long lim = (c > 1 ? atoi(v[1]) : 600) * 1000LL, ult = ahora(), dos = 0, prox = 0;
  int up = 0, dn = 0, ant = 9;
  signal(SIGCHLD, SIG_IGN); /* papel se recoge aunque no haya otro despertar */
  signal(SIGPIPE, SIG_IGN); /* el lector del FIFO pan puede cerrar tras el open */
  setvbuf(stdout, 0, _IOLBF, 0);
  kf = open("/dev/input/event1", O_RDONLY | O_NONBLOCK | O_CLOEXEC);
  tf = open("/dev/input/event2", O_RDONLY | O_NONBLOCK | O_CLOEXEC);
  if (kf < 0 || tf < 0) { perror("input"); return 1; }
  unlink(RUN("dormido"));
  if (crear()) { perror("tactil"); return 1; }
  ioctl(tf, EVIOCGRAB, 1); puts("tactil listo");
  mkfifo(RUN("toque"), 0600); ff = open(RUN("toque"), O_RDWR | O_NONBLOCK | O_CLOEXEC);
  struct pollfd p[3] = {{kf, POLLIN, 0}, {tf, POLLIN, 0}, {ff, POLLIN, 0}};
  struct input_event e[32];
  for (;;) {
    /* despierta solo cuando hay algo que hacer: toque o tecla, fin del reposo, siguiente intento de suspender, o
       el seguimiento de VOL+ y VOL- (antes un poll fijo de 500 ms = 7200 despertares por hora con la pantalla apagada) */
    long long pp = -1, a0 = ahora();
    if (dormido) pp = prox > a0 ? prox - a0 : 0;
    else if (lim > 0) pp = ult + lim - a0 + 1 > 1 ? ult + lim - a0 + 1 : 1;
    if (up && dn && (pp < 0 || pp > 250)) pp = 250;
    if (pp > 60000) pp = 60000;
    if (poll(p, ff >= 0 ? 3 : 2, (int)pp) < 0) {
      if (errno == EINTR) continue;
      perror("poll"); return 1;
    }
    if ((p[0].revents | p[1].revents) & (POLLERR | POLLHUP | POLLNVAL)) {
      fputs("dispositivo de entrada desconectado\n", stderr); return 1;
    }
    if (ff >= 0 && (p[2].revents & POLLIN)) { sintetico(); ult = ahora(); }
    int n; long long t = ahora();
    while ((n = read(tf, e, sizeof e)) > 0) {
      if (!dormido) ult = t;
      for (int i = 0; i < n / (int)sizeof *e; i++) tocar(&e[i]);
    }
    while ((n = read(kf, e, sizeof e)) > 0)
      for (int i = 0; i < n / (int)sizeof *e; i++) {
        if (e[i].type != EV_KEY) continue;
        if (e[i].value != 2) printf("tecla %d %d\n", e[i].code, e[i].value);
        if (!dormido) ult = t;
        if (e[i].code == KEY_VOLUMEUP) up = e[i].value != 0;
        if (e[i].code == KEY_VOLUMEDOWN) dn = e[i].value != 0;
        if (e[i].code == KEY_POWER && e[i].value == 1) {
          if (dormido) { despertar(); ult = t; } else { dormir(); prox = t + 1500; }
        }
      }
    if (up && dn) {
      if (!dos) dos = t;
      else if (t - dos > 3000) {
        pedir("reiniciar\n");
        puts("reiniciar"); dos = t + 60000;
      }
    } else dos = 0;
    if (!dormido && lim > 0 && t - ult > lim) { dormir(); prox = t + 1500; }
    if (dormido && t >= prox) {
      if (cargando() || suena()) { prox = ahora() + 5000; continue; }
      /* con musica o cargador solo se apaga la pantalla (el USB la despertaria en bucle) */
      liberar();
      int r = esc("/sys/power/state", "mem");
      if (r != ant) { printf("suspender: %d\n", r); ant = r; }
      prox = ahora() + (r < 0 ? 5000 : 2000);
    }
  }
}
