/* tinit: init propio (PID 1) de la Lenovo Tab M7 (boot.img con init=/system/bin/tinit).
   Etapa 0: seguridad + marca en el log, y entrega el control al init de Android (/init).
   Reglas de seguridad (nunca debe dejar la tableta sin arrancar):
     - Vol- apretado al encender  -> pasa directo a /init de Android.
     - /cache/tinit.try existe    -> el arranque anterior con tinit no termino: pasa a /init y borra la marca.
     - cualquier error            -> pasa a /init.
   Quien termina un arranque bueno borra /cache/tinit.try (hoy lo hace lector-arranque.sh). */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/reboot.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <linux/input.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <unistd.h>

static int modo1;

static void kmsg(const char *s) {
  int f = open("/dev/kmsg", O_WRONLY);
  if (f < 0) return;
  if (write(f, s, strlen(s))) {}
  close(f);
}

static int vol_abajo(void) {
  mkdir("/dev/input", 0755);
  mknod("/dev/input/event1", S_IFCHR | 0600, makedev(13, 65)); /* mtk-kpd */
  int f = open("/dev/input/event1", O_RDONLY);
  if (f < 0) return 0;
  unsigned char b[(KEY_MAX + 8) / 8];
  memset(b, 0, sizeof b);
  int r = ioctl(f, EVIOCGKEY(sizeof b), b) >= 0 && (b[KEY_VOLUMEDOWN / 8] & (1 << (KEY_VOLUMEDOWN % 8)));
  close(f);
  return r;
}

/* 1 = seguir con tinit; 0 = pasar a Android. Marca el intento en /cache */
static int intento_nuevo(void) {
  mkdir("/dev/block", 0755);
  mknod("/dev/block/mmcblk0p24", S_IFBLK | 0600, makedev(179, 24)); /* cache (ext4) */
  mkdir("/dev/tcache", 0755);
  if (mount("/dev/block/mmcblk0p24", "/dev/tcache", "ext4", MS_NOSUID | MS_NODEV, "") != 0) return 0;
  modo1 = access("/dev/tcache/tinit.modo", F_OK) == 0; /* existe: etapa 1 (Linux directo, sin init de Android) */
  int ok = 0;
  if (access("/dev/tcache/tinit.try", F_OK) == 0) {
    unlink("/dev/tcache/tinit.try"); unlink("/dev/tcache/tinit.modo"); modo1 = 0; /* una etapa 1 fallida no se repite sola */
    kmsg("tinit: el arranque anterior no termino, uso Android\n");
  } else {
    int f = open("/dev/tcache/tinit.try", O_WRONLY | O_CREAT, 0600);
    if (f >= 0) { if (write(f, "1\n", 2)) {} fsync(f); close(f); ok = 1; }
  }
  sync();
  if (!(ok && modo1)) umount("/dev/tcache");
  return ok;
}


/* ---------------- etapa 1: Linux directo, sin init de Android ---------------- */
static FILE *lg;
static void hora(void) { double u = 0; FILE *f = fopen("/proc/uptime", "r"); if (f) { if (fscanf(f, "%lf", &u) != 1) u = 0; fclose(f); } if (lg) fprintf(lg, "[%6.2f] ", u); }
#define LOG(...) do { if (lg) { hora(); fprintf(lg, __VA_ARGS__); fflush(lg); } } while (0)

static void mkdirs(const char *p) {
  char b[256]; snprintf(b, sizeof b, "%s", p);
  for (char *c = b + 1; *c; c++) if (*c == '/') { *c = 0; mkdir(b, 0755); *c = '/'; }
  mkdir(b, 0755);
}

static void nodos(const char *dir, mode_t tipo) {
  DIR *d = opendir(dir);
  if (!d) return;
  struct dirent *e;
  while ((e = readdir(d))) {
    if (e->d_name[0] == '.') continue;
    char u[300], l[512], c[4096], ruta[300];
    snprintf(u, sizeof u, "%s/%s/uevent", dir, e->d_name);
    FILE *f = fopen(u, "r");
    if (!f) continue;
    char devname[128] = "", partname[128] = "";
    int ma = 0, mi = 0;
    while (fgets(l, sizeof l, f)) {
      l[strcspn(l, "\n")] = 0;
      if (!strncmp(l, "DEVNAME=", 8)) snprintf(devname, sizeof devname, "%s", l + 8);
      else if (!strncmp(l, "PARTNAME=", 9)) snprintf(partname, sizeof partname, "%s", l + 9);
      else if (!strncmp(l, "MAJOR=", 6)) ma = atoi(l + 6);
      else if (!strncmp(l, "MINOR=", 6)) mi = atoi(l + 6);
    }
    fclose(f);
    (void)c;
    if (!devname[0]) continue;
    if (!strncmp(devname, "fb", 2) && devname[2] >= '0' && devname[2] <= '9') { snprintf(partname, sizeof partname, "graphics/%s", devname); snprintf(devname, sizeof devname, "%s", partname); partname[0] = 0; } /* como ueventd de Android */
    snprintf(ruta, sizeof ruta, "/dev/%s%s", tipo == S_IFBLK && strncmp(devname, "block/", 6) ? "block/" : "", devname);
    char *barra = strrchr(ruta, '/'); *barra = 0; mkdirs(ruta); *barra = '/';
    mode_t m = 0660;
    if (strstr(devname, "null") || !strcmp(devname, "zero") || !strcmp(devname, "full") || !strcmp(devname, "random") ||
        !strcmp(devname, "urandom") || !strcmp(devname, "mali") || !strcmp(devname, "ion") || !strncmp(devname, "pvr", 3) || !strcmp(devname, "tty") || !strcmp(devname, "ptmx")) m = 0666;
    mknod(ruta, tipo | m, makedev(ma, mi));
    chmod(ruta, m);
    if (tipo == S_IFBLK && partname[0]) {
      char v[300]; mkdirs("/dev/block/platform/bootdevice/by-name");
      snprintf(v, sizeof v, "/dev/block/platform/bootdevice/by-name/%s", partname);
      symlink(ruta, v);
    }
  }
  closedir(d);
}
static void coldboot(void) { nodos("/sys/dev/char", S_IFCHR); nodos("/sys/dev/block", S_IFBLK); }

static void insmod(const char *ruta) {
  int f = open(ruta, O_RDONLY | O_CLOEXEC);
  if (f < 0) { LOG("insmod %s: no abre\n", ruta); return; }
  long r = syscall(SYS_finit_module, f, "", 0);
  LOG("insmod %s: %s\n", ruta, r == 0 ? "ok" : strerror(errno));
  close(f);
}

static int escribir_q(const char *ruta, const char *v, int ruidoso) {
  int f = open(ruta, O_WRONLY);
  if (f < 0) { if (ruidoso) LOG("escribir %s: %s\n", ruta, strerror(errno)); return -1; }
  int r = write(f, v, strlen(v)) < 0 ? -1 : 0;
  if (r && ruidoso) LOG("escribir %s: %s\n", ruta, strerror(errno));
  close(f);
  return r;
}
static void escribir(const char *ruta, const char *v) { escribir_q(ruta, v, 1); }

static pid_t correr(char *const a[], int esperar) {
  pid_t p = fork();
  if (p < 0) return -1;
  if (p == 0) {
    if (lg) { int fd = fileno(lg); dup2(fd, 1); dup2(fd, 2); }
    int n = open("/dev/null", O_RDONLY); if (n >= 0) dup2(n, 0);
    execv(a[0], a);
    _exit(127);
  }
  if (esperar) { int st; waitpid(p, &st, 0); LOG("%s: salio %d\n", a[0], WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st)); }
  return p;
}

/* adb root sin autenticacion (igual que el Android de esta tablet): solo con el marcador /cache/tinit.adb y si functionfs monto bien */
static void usb_adb(void) {
  if (access("/cache/tinit.adb", F_OK) != 0) { LOG("adb: apagado (falta /cache/tinit.adb)\n"); return; }
  escribir("/sys/module/musb_hdrc/parameters/kernel_init_done", "1");
  const char *g = "/config/usb_gadget/g1";
  char r[200];
#define P(x) (snprintf(r, sizeof r, "%s/%s", g, x), r)
  mkdirs("/dev/usb-ffs/adb");
  mkdir(g, 0770); mkdir(P("strings/0x409"), 0770); mkdir(P("configs/b.1"), 0770); mkdir(P("configs/b.1/strings/0x409"), 0770);
  mkdir(P("functions/ffs.adb"), 0770);
  escribir(P("idVendor"), "0x0E8D"); escribir(P("idProduct"), "0x201d"); escribir(P("bcdUSB"), "0x0200");
  escribir(P("strings/0x409/serialnumber"), "0123456789ABCDEF"); escribir(P("strings/0x409/manufacturer"), "tableta");
  escribir(P("strings/0x409/product"), "tableta"); escribir(P("configs/b.1/MaxPower"), "500");
  escribir(P("configs/b.1/strings/0x409/configuration"), "adb");
  char o[200]; snprintf(o, sizeof o, "%s/functions/ffs.adb", g); snprintf(r, sizeof r, "%s/configs/b.1/f1", g);
  if (symlink(o, r)) LOG("symlink ffs: %s\n", strerror(errno));
  if (mount("adb", "/dev/usb-ffs/adb", "functionfs", 0, "uid=0,gid=0")) { LOG("mount ffs: %s; no lanzo adbd\n", strerror(errno)); return; }
  setenv("ANDROID_SOCKET_adbd", "", 1); unsetenv("ANDROID_SOCKET_adbd");
  char *a[] = { "/system/bin/adbd", NULL };
  pid_t adb = correr(a, 0);
  sleep(1);
  { int st; pid_t w = waitpid(adb, &st, WNOHANG); LOG("adbd pid %d %s\n", adb, w == adb ? "MURIO" : "vivo"); }
  /* el nombre real del controlador */
  DIR *d = opendir("/sys/class/udc"); struct dirent *e;
  char udc[64] = "";
  while (d && (e = readdir(d))) if (e->d_name[0] != '.') { snprintf(udc, sizeof udc, "%s", e->d_name); break; }
  if (d) closedir(d);
  P("UDC");
  for (int i = 0; udc[0] && i < 20; i++) { if (escribir_q(r, udc, i == 19) == 0) { LOG("UDC %s: ok (%d)\n", udc, i); close(open("/dev/tinit-canal", O_WRONLY | O_CREAT, 0600)); break; } usleep(500000); }
}

static int etapa1(void) {
  mount("proc", "/proc", "proc", 0, "");
  mount("sysfs", "/sys", "sysfs", 0, "");
  mkdirs("/dev/pts"); mount("devpts", "/dev/pts", "devpts", 0, "");
  mkdirs("/dev/socket");
  mount("none", "/config", "configfs", 0, "");
  mount(NULL, "/", NULL, MS_REMOUNT, NULL); /* raiz de escritura: la etapa 1 necesita crear puntos de montaje */
  mkdirs("/cache");
  if (mount("/dev/block/mmcblk0p24", "/cache", "ext4", MS_NOSUID | MS_NODEV | MS_NOATIME, "")) kmsg("tinit: sin /cache\n");
  umount("/dev/tcache");
  lg = fopen("/cache/tinit.log", "a");
  LOG("---- tinit etapa 1 ----\n");
  setenv("PATH", "/system/bin:/system/xbin:/vendor/bin", 1);
  setenv("LD_CONFIG_FILE", "/system/etc/ld.config.28.txt", 1);
  setenv("ANDROID_ROOT", "/system", 1); setenv("ANDROID_DATA", "/data", 1);
  coldboot();
  LOG("coldboot: ok\n");
  mkdirs("/vendor"); mkdirs("/data"); mkdirs("/mnt/vendor/nvdata"); mkdirs("/mnt/vendor/protect_f"); mkdirs("/mnt/vendor/protect_s");
  const char *bn = "/dev/block/platform/bootdevice/by-name/";
  char b[200];
  snprintf(b, sizeof b, "%svendor", bn);   if (mount(b, "/vendor", "ext4", MS_RDONLY | MS_NOATIME, "")) LOG("vendor: %s\n", strerror(errno));
  snprintf(b, sizeof b, "%suserdata", bn); if (mount(b, "/data", "f2fs", MS_NOSUID | MS_NODEV | MS_NOATIME, "")) { LOG("data: %s\n", strerror(errno)); return 0; }
  snprintf(b, sizeof b, "%snvdata", bn);   if (mount(b, "/mnt/vendor/nvdata", "ext4", MS_NOSUID | MS_NODEV | MS_NOATIME, "")) LOG("nvdata: %s\n", strerror(errno));
  snprintf(b, sizeof b, "%sprotect1", bn); if (mount(b, "/mnt/vendor/protect_f", "ext4", MS_NOSUID | MS_NODEV | MS_NOATIME, "")) LOG("protect1: %s\n", strerror(errno));
  snprintf(b, sizeof b, "%sprotect2", bn); if (mount(b, "/mnt/vendor/protect_s", "ext4", MS_NOSUID | MS_NODEV | MS_NOATIME, "")) LOG("protect2: %s\n", strerror(errno));
  LOG("montajes: ok\n");
  usb_adb();
  LOG("usb/adb: listo\n");
  /* conectividad (WiFi) */
  insmod("/vendor/lib/modules/wmt_drv.ko");
  coldboot();
  { char *a[] = { "/vendor/bin/wmt_launcher", "-p", "/vendor/firmware/", NULL }; correr(a, 0); }
  { char *a[] = { "/vendor/bin/wmt_loader", NULL }; pid_t l = correr(a, 0); int st = 0;
    for (int i = 0; i < 300 && waitpid(l, &st, WNOHANG) != l; i++) usleep(100000);
    LOG("wmt_loader terminado\n"); }
  insmod("/vendor/lib/modules/wmt_chrdev_wifi.ko");
  insmod("/vendor/lib/modules/wlan_drv_gen2.ko");
  coldboot();
  { char *a[] = { "/vendor/bin/wlan_assistant", NULL }; correr(a, 0); }
  { char *a[] = { "/vendor/bin/fuelgauged", NULL }; correr(a, 0); }
  { char *a[] = { "/vendor/bin/thermal", NULL }; correr(a, 0); }
  LOG("conectividad: lanzada\n");
  return 1;
}

static void vigilante(void) { /* si en 90 s no hay pantalla, reinicia: el proximo arranque usa Android (marca /cache/tinit.try) */
  if (fork() == 0) {
    sleep(150);
    /* sin pantalla o sin canal de control (adb por USB) no hay forma de arreglar nada a distancia: vuelve a Android */
    if (access("/data/linux/alpine/tmp/.X11-unix/X0", F_OK) != 0 || access("/dev/tinit-canal", F_OK) != 0) { LOG("vigilante: sin X o sin canal, reinicio\n"); sync(); reboot(RB_AUTOBOOT); }
    _exit(0);
  }
}

static void supervisar(void) {
  vigilante();
  int fallas = 0;
  for (;;) {
    char *a[] = { "/system/bin/sh", "/system/bin/lector-arranque.sh", NULL };
    pid_t p = correr(a, 0);
    int st;
    pid_t q;
    while ((q = wait(&st)) != p) if (q < 0 && errno != EINTR) break;
    LOG("lector-arranque salio (%d)\n", WIFEXITED(st) ? WEXITSTATUS(st) : -1);
    { char *c[] = { "/system/bin/sh", "-c", "for f in /data/linux/arranque.txt /data/linux/alpine/root/xorg.out /data/linux/alpine/root/xorg.log /data/linux/alpine/root/lector-c.txt /data/linux/alpine/root/botones.txt /data/linux/alpine/root/icewm.txt; do echo == $f; tail -n 40 $f; done >> /cache/tinit.log 2>&1", NULL }; correr(c, 1); }
    if (++fallas >= 3) { sync(); reboot(RB_AUTOBOOT); }
    sleep(3);
  }
}

int main(int argc, char **argv) {
  (void)argc;
  mount("tmpfs", "/dev", "tmpfs", MS_NOSUID, "mode=0755");
  mknod("/dev/kmsg", S_IFCHR | 0600, makedev(1, 11));
  kmsg("tinit: vivo\n");
  if (vol_abajo()) kmsg("tinit: Vol- apretado, uso Android\n");
  else if (!intento_nuevo()) kmsg("tinit: sin intento nuevo, uso Android\n");
  else if (modo1) {
    kmsg("tinit: etapa 1 (Linux directo)\n");
    if (etapa1()) supervisar();
    kmsg("tinit: etapa 1 fallo, reinicio\n");
    sync(); reboot(RB_AUTOBOOT);
  } else kmsg("tinit: etapa 0, paso a /init\n");
  argv[0] = (char *)"/init";
  execv("/init", argv);
  kmsg("tinit: no pude ejecutar /init\n");
  for (;;) sleep(60);
}
