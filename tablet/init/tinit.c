#define _GNU_SOURCE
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
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/reboot.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <linux/input.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <time.h>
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

/* espera a que el proceso tenga abierto un archivo (ruta exacta del enlace en /proc/PID/fd) */
static int espera_fd(pid_t pid, const char *ruta, int ms) {
  for (int t = 0; t <= ms; t += 50) {
    char d[64], l[256]; snprintf(d, sizeof d, "/proc/%d/fd", pid);
    DIR *q = opendir(d);
    if (q) { struct dirent *e;
      while ((e = readdir(q))) { char f[300]; snprintf(f, sizeof f, "%s/%s", d, e->d_name); ssize_t n = readlink(f, l, sizeof l - 1);
        if (n > 0) { l[n] = 0; if (!strcmp(l, ruta)) { closedir(q); return 1; } } }
      closedir(q); }
    usleep(50000);
  }
  return 0;
}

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
/* Cambia el valor de una propiedad en las areas de /dev/__properties__ (sin servicio de propiedades): prop_info = serial(4) +
   valor(92) + nombre; el byte alto del serial es el largo del valor. Los lectores (bionic) ven el cambio por mmap compartido. */
static int propset(const char *nombre, const char *valor) {
  DIR *d = opendir("/dev/__properties__");
  if (!d) return -1;
  struct dirent *e; int hechos = 0;
  size_t nl = strlen(nombre), vl = strlen(valor);
  static char buf[140000];
  if (vl > 91) { closedir(d); return -1; }
  while ((e = readdir(d))) {
    if (e->d_name[0] == '.') continue;
    char t[300]; snprintf(t, sizeof t, "/dev/__properties__/%s", e->d_name);
    int f = open(t, O_RDWR);
    if (f < 0) continue;
    ssize_t k = pread(f, buf, sizeof buf, 0);
    if (k < 100) { close(f); continue; }
    for (char *q = buf + 96; (q = memmem(q, (size_t)(buf + k - q), nombre, nl + 1)); q++) {  /* memmem: 250 areas de 140 KB */
      ssize_t i = q - buf;
      uint32_t ser; memcpy(&ser, buf + i - 96, 4);
      char nuevo[96]; memset(nuevo, 0, sizeof nuevo);
      ser = ((uint32_t)vl << 24) | (((ser & 0xffffff) + 2) & 0xfffffe);
      memcpy(nuevo, &ser, 4); memcpy(nuevo + 4, valor, vl);
      if (pwrite(f, nuevo, 96, i - 96) == 96) hechos++;
    }
    close(f);
  }
  closedir(d);
  LOG("prop %s=%s (%d)\n", nombre, valor, hechos);
  return hechos ? 0 : -1;
}

/* restaura la copia de propiedades de Android (snapshot-props.sh) en /dev/__properties__ */
static void restaurar_props(void) {
  DIR *d = opendir("/data/linux/props");
  if (!d) { LOG("props: sin copia\n"); return; }
  mkdir("/dev/__properties__", 0711);
  struct dirent *e; int n = 0;
  char buf[65536];
  while ((e = readdir(d))) {
    if (e->d_name[0] == '.') continue;
    char o[300], t[300];
    snprintf(o, sizeof o, "/data/linux/props/%s", e->d_name); snprintf(t, sizeof t, "/dev/__properties__/%s", e->d_name);
    int a = open(o, O_RDONLY), b = open(t, O_WRONLY | O_CREAT | O_TRUNC, 0444);
    if (a >= 0 && b >= 0) { /* los archivos son casi todo ceros: solo se escriben los bloques de 4 KiB con datos */
      ssize_t k; off_t fin = 0;
      while ((k = read(a, buf, sizeof buf)) > 0) {
        for (ssize_t i = 0; i < k; i += 4096) {
          ssize_t m = k - i < 4096 ? k - i : 4096; int cero = 1;
          static const char Z[4096];
          if (memcmp(buf + i, Z, (size_t)m)) cero = 0;
          if (!cero && pwrite(b, buf + i, m, fin + i) != m) break;
        }
        fin += k;
      }
      if (ftruncate(b, fin)) {}
      n++;
    }
    if (a >= 0) close(a);
    if (b >= 0) { fchmod(b, 0444); close(b); }
  }
  closedir(d);
  LOG("props: %d archivos\n", n);
  propset("vendor.connsys.driver.ready", "no"); propset("sys.usb.ffs.ready", "0");
}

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
  close(open("/dev/tinit-modo", O_WRONLY | O_CREAT, 0600)); /* tableta lo mira: aqui el WiFi lo enciende el kernel despues del launcher */
  if (fork() != 0) return 1; /* el padre sigue YA con la sesion (el lector no necesita propiedades ni USB ni WiFi); este hijo prepara todo eso en paralelo */
  restaurar_props();
  /* conectividad (WiFi) */
  insmod("/vendor/lib/modules/wmt_drv.ko");
  coldboot();
  /* sin ueventd nadie contesta al "user helper" del kernel para firmware opcional (WMT_STEP.cfg): wmt_loader esperaria 60 s */
  escribir("/sys/class/firmware/timeout", "1");
  { char *a[] = { "/vendor/bin/wmt_loader", NULL }; pid_t l = correr(a, 0); int st = 0;
    for (int i = 0; i < 300 && waitpid(l, &st, WNOHANG) != l; i++) usleep(100000);
    LOG("wmt_loader terminado\n"); }
  propset("vendor.connsys.driver.ready", "yes"); /* lo hace wmt_loader con property_set; aqui no hay servicio */
  coldboot(); /* el loader registra /dev/stpwmt (major 190): sin este nodo el launcher se queda esperando */
  /* el launcher va DESPUES del loader (como en Android): es quien le dice al kernel el modo STP y la interfaz HIF */
  { char *a[] = { "/vendor/bin/wmt_launcher", "-p", "/vendor/firmware/", NULL }; pid_t lp = correr(a, 0);
    LOG("launcher abre stpwmt: %d\n", espera_fd(lp, "/dev/stpwmt", 10000)); }
  usleep(700000); /* ya abierto, el kernel tarda un instante en registrar modo STP e interfaz HIF */ /* el launcher fija el modo STP/HIF en 1-2 s (mas con la sesion arrancando en paralelo); encender el WiFi antes deja al driver en mal estado */
  insmod("/vendor/lib/modules/wmt_chrdev_wifi.ko");
  insmod("/vendor/lib/modules/wlan_drv_gen2.ko");
  coldboot();
  /* wlan_assistant y thermal no se lanzan: probado que el WiFi (arranque, apagar/encender, reconexion) y la temperatura no los necesitan */
  { char *a[] = { "/vendor/bin/fuelgauged", NULL }; correr(a, 0); }
  LOG("conectividad: lanzada\n");
  close(open("/dev/tinit-wmt-listo", O_WRONLY | O_CREAT, 0600));
  usb_adb(); /* al final: el WiFi (lo que mas tarda) no espera por el USB */
  LOG("usb/adb: listo\n");
  _exit(0);
}

/* mtime del latido que escribe lector-c cada segundo (0 si no existe) */
static time_t latido_mtime(void) { struct stat st; return stat("/data/linux/alpine/run/tableta/vivo", &st) ? 0 : st.st_mtime; }

static void vigilante(void) { /* si en 150 s no hay pantalla, reinicia (el proximo arranque usa Android: marca /cache/tinit.try); despues vigila el latido del lector */
  if (fork() == 0) {
    sleep(150);
    /* sin lector en pantalla, o (con adb activado) sin canal de control, no hay forma de arreglar nada a distancia: vuelve a Android */
    if (access("/data/linux/alpine/run/tableta/listo", F_OK) != 0 || (access("/cache/tinit.adb", F_OK) == 0 && access("/dev/tinit-canal", F_OK) != 0)) { LOG("vigilante: sin lector o sin canal, reinicio\n"); sync(); reboot(RB_AUTOBOOT); }
    /* perro guardian de software: el kernel de esta tablet no expone /dev/watchdog (solo reinicia si el propio kernel se cuelga). Si el lector
     * esta vivo pero su bucle se colgo, el latido deja de cambiar: 5 muestras seguidas (75 s) iguales = reinicio limpio */
    time_t ult = latido_mtime(); int iguales = 0;
    for (;;) {
      sleep(15);
      time_t m = latido_mtime();
      if (m && m == ult) { if (++iguales >= 5) { LOG("vigilante: el lector no late hace 75 s, reinicio\n"); sync(); reboot(RB_AUTOBOOT); } }
      else iguales = 0;
      ult = m;
    }
  }
}

static void supervisar(void) {
  vigilante();
  int fallas = 0;
  for (;;) {
    /* marcador para no tocar el WiFi mientras se prueba (el driver MTK entra en panico del kernel si no esta inicializado) */
  if (access("/cache/tinit.nowifi", F_OK) == 0) close(open("/data/linux/alpine/etc/wifi/sin-hw", O_WRONLY | O_CREAT, 0644)); else unlink("/data/linux/alpine/etc/wifi/sin-hw");
    char *a[] = { "/system/bin/sh", "/system/bin/lector-arranque.sh", NULL };
    pid_t p = correr(a, 0); time_t t0 = time(NULL);
    int st;
    pid_t q;
    while ((q = wait(&st)) != p) if (q < 0 && errno != EINTR) break;
    LOG("lector-arranque salio (%d)\n", WIFEXITED(st) ? WEXITSTATUS(st) : -1);
    { char *c[] = { "/system/bin/sh", "-c", "for f in /data/linux/arranque.txt /data/linux/alpine/root/lector-c.txt /data/linux/alpine/root/botones.txt; do echo == $f; tail -n 40 $f; done >> /cache/tinit.log 2>&1", NULL }; correr(c, 1); }
    if (time(NULL) - t0 > 120) fallas = 0; /* una caida tras mucho uso no cuenta como arranque fallido */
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
