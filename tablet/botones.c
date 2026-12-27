/* Boton de encendido, reposo por inactividad y reinicio con VOL+ y VOL- 3 s. Uso: botones [seg_inactividad] */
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
#define BR "/sys/class/leds/lcd-backlight/brightness"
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
/* bloqueos que dejan init y los servicios de fabrica: con uno solo no se puede suspender */
static void liberar(void) {
  char b[512]; int f = open("/sys/power/wake_lock", O_RDONLY); if (f < 0) return;
  int r = read(f, b, 511); close(f); if (r <= 0) return;
  b[r] = 0;
  for (char *q = strtok(b, " \n"); q; q = strtok(NULL, " \n")) esc("/sys/power/wake_unlock", q);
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
  uf = open("/dev/uinput", O_WRONLY | O_NONBLOCK);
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
static int cargando(void) { return leer("/sys/class/power_supply/usb/online") > 0 || leer("/sys/class/power_supply/ac/online") > 0; }
static void dormir(void) {
  int b = leer(BR); if (b > 0) brillo = b;
  soltar(); close(open("/tmp/dormido", O_CREAT | O_WRONLY, 0600));
  esc(BR, "0"); esc("/sys/class/graphics/fb0/blank", "4");
  dormido = 1; puts("duerme");
}
static void despertar(void) {
  char b[16]; esc("/sys/class/graphics/fb0/blank", "0");
  int f = open("/dev/fb0", O_RDWR);
  if (f >= 0) {
    struct fb_var_screeninfo v;
    if (!ioctl(f, FBIOGET_VSCREENINFO, &v)) ioctl(f, FBIOPAN_DISPLAY, &v);
    close(f);
  }
  if (system("/root/papel")) puts("sin tono papel"); /* la tabla gamma puede perderse con la pantalla apagada */
  usleep(80000); sprintf(b, "%d", brillo); esc(BR, b);
  unlink("/tmp/dormido"); dormido = 0; puts("despierta");
  f = open("/tmp/pan", O_WRONLY | O_NONBLOCK); /* que el escritorio muestre lo que cambio durmiendo */
  if (f >= 0) { if (write(f, "x", 1) < 0) perror("pan"); close(f); }
}
int main(int c, char **v) {
  long long lim = (c > 1 ? atoi(v[1]) : 600) * 1000LL, ult = ahora(), dos = 0, prox = 0;
  int up = 0, dn = 0, ant = 9;
  setvbuf(stdout, 0, _IOLBF, 0);
  kf = open("/dev/input/event1", O_RDONLY | O_NONBLOCK);
  tf = open("/dev/input/event2", O_RDONLY | O_NONBLOCK);
  if (kf < 0 || tf < 0) { perror("input"); return 1; }
  unlink("/tmp/dormido");
  if (crear()) { perror("tactil"); return 1; }
  ioctl(tf, EVIOCGRAB, 1); puts("tactil listo");
  struct pollfd p[2] = {{kf, POLLIN, 0}, {tf, POLLIN, 0}};
  struct input_event e[32];
  for (;;) {
    poll(p, 2, 500);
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
        FILE *f = fopen("/tmp/pedido", "w");
        if (f) { fputs("reiniciar\n", f); fclose(f); }
        puts("reiniciar"); dos = t + 60000;
      }
    } else dos = 0;
    if (!dormido && lim > 0 && t - ult > lim) { dormir(); prox = t + 1500; }
    if (dormido && t >= prox && !cargando() && access("/tmp/sonando", F_OK)) { /* con musica no se suspende */
      /* enchufada solo apaga la pantalla: si no, el USB la despierta en bucle */
      liberar();
      int r = esc("/sys/power/state", "mem");
      if (r != ant) { printf("suspender: %d\n", r); ant = r; }
      prox = ahora() + 2000;
    }
  }
}
