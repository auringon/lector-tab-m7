/* Lado Android: reemplaza a lector.sh y entrar.sh. Corre como root fuera del chroot. */
#include <dirent.h>
#include <errno.h>
#include <sys/reboot.h>
#include <fcntl.h>
#include <ftw.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <sys/mount.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <sys/time.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>
#include "tableta.h"

#define R ALPINE

/* setprop por el socket del servicio de propiedades de Android (protocolo v2) */
static int propiedad(const char *k, const char *v) {
  int s = socket(AF_UNIX, SOCK_STREAM, 0);
  struct sockaddr_un a = { AF_UNIX };
  uint32_t cmd = 0x00020001, kl = strlen(k), vl = strlen(v);
  int32_t r = -1;
  if (s < 0) return -1;
  struct timeval tv = { 2, 0 };
  if (setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv) ||
      setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv)) { close(s); return -1; }
  strcpy(a.sun_path, "/dev/socket/property_service");
  if (connect(s, (void *)&a, sizeof a) == 0 &&
      send(s, &cmd, 4, MSG_NOSIGNAL) == 4 && send(s, &kl, 4, MSG_NOSIGNAL) == 4 &&
      send(s, k, kl, MSG_NOSIGNAL) == (ssize_t)kl && send(s, &vl, 4, MSG_NOSIGNAL) == 4 &&
      send(s, v, vl, MSG_NOSIGNAL) == (ssize_t)vl)
    if (read(s, &r, 4) != 4) r = -1;
  close(s);
  return r;
}

/* Nodos del chroot: solo null, zero, full, random, urandom, tty y ptmx son 0666; fb0, input, audio, rtc0 y
 * mtk_disp_mgr son 0600 root: Badwolf (uid navegador) no debe leer la pantalla ni los eventos de entrada.
 * Root (tableta, botones, lector-c, mpv) sigue funcionando igual. */
static void nodo(const char *origen, const char *destino, mode_t modo) {
  struct stat st;
  if (stat(origen, &st) < 0 || !S_ISCHR(st.st_mode)) return;
  if (mknod(destino, S_IFCHR | modo, st.st_rdev) == 0 || errno == EEXIST) chmod(destino, modo);
}

/* copia los nodos /dev/<sub>/<prefijo>* a <raiz>/dev/<sub>/ */
static void nodos_de(const char *raiz, const char *sub, const char *prefijo) {
  char d[300], o[700], t[700];
  struct dirent *e;
  snprintf(d, sizeof d, "/dev/%s", sub);
  DIR *dir = opendir(d);
  if (!dir) return;
  while ((e = readdir(dir)))
    if (!strncmp(e->d_name, prefijo, strlen(prefijo))) {
      snprintf(o, sizeof o, "%s/%s", d, e->d_name);
      snprintf(t, sizeof t, "%s/dev/%s/%s", raiz, sub, e->d_name);
      nodo(o, t, 0600);
    }
  closedir(dir);
}

/* idempotente: deja los nodos ya montados con los modos restrictivos y quita los del modo GPU */
static void endurecer_devs(const char *raiz) {
  static const char *r600[] = { "fb0", "rtc0", "mtk_disp_mgr", NULL };
  static const char *r666[] = { "null", "zero", "full", "random", "urandom", "tty", "ptmx", NULL };
  char t[300];
  for (int i = 0; r600[i]; i++) { snprintf(t, sizeof t, "%s/dev/%s", raiz, r600[i]); chmod(t, 0600); }
  for (int i = 0; r666[i]; i++) { snprintf(t, sizeof t, "%s/dev/%s", raiz, r666[i]); chmod(t, 0666); }
  snprintf(t, sizeof t, "%s/dev/mali", raiz); unlink(t);
  snprintf(t, sizeof t, "%s/dev/ion", raiz); unlink(t);
  static const char *subs[] = { "input", "snd" };
  for (int i = 0; i < 2; i++) {
    char d[300]; struct dirent *e;
    snprintf(d, sizeof d, "%s/dev/%s", raiz, subs[i]);
    chmod(d, 0700);
    DIR *dir = opendir(d);
    if (!dir) continue;
    while ((e = readdir(dir))) if (e->d_name[0] != '.') { snprintf(t, sizeof t, "%s/%s", d, e->d_name); chmod(t, 0600); }
    closedir(dir);
  }
}

static int montar_devs(const char *raiz) {
  char t[300], o[300];
  static const char *basicos[] = { "null", "zero", "full", "random", "urandom", "tty", "ptmx" };
  snprintf(t, sizeof t, "%s/dev", raiz);
  if (mount("tmpfs", t, "tmpfs", 0, "mode=755")) return -1;
  static const char *subs[] = { "pts", "shm", "input", "snd" };
  for (int i = 0; i < 4; i++) { snprintf(t, sizeof t, "%s/dev/%s", raiz, subs[i]); mkdir(t, 0755); }
  snprintf(t, sizeof t, "%s/dev/pts", raiz);
  mount("devpts", t, "devpts", 0, NULL);
  for (int i = 0; i < 7; i++) {
    snprintf(o, sizeof o, "/dev/%s", basicos[i]); snprintf(t, sizeof t, "%s/dev/%s", raiz, basicos[i]);
    nodo(o, t, 0666);
  }
  snprintf(t, sizeof t, "%s/dev/fb0", raiz); nodo("/dev/graphics/fb0", t, 0600);
  static const char *otros[] = { "rtc0", "mtk_disp_mgr" }; /* sin mali ni ion: el modo GPU esta descontinuado */
  for (int i = 0; i < 2; i++) {
    snprintf(o, sizeof o, "/dev/%s", otros[i]); snprintf(t, sizeof t, "%s/dev/%s", raiz, otros[i]);
    nodo(o, t, 0600);
  }
  nodos_de(raiz, "input", "event");
  nodos_de(raiz, "snd", "controlC");
  nodos_de(raiz, "snd", "pcm");
  nodos_de(raiz, "snd", "timer");
  snprintf(t, sizeof t, "%s/dev/fd", raiz);
  symlink("/proc/self/fd", t);
  return 0;
}

/* deja listo el rootfs (idempotente). raiz: ALPINE o una raiz de prueba */
static int preparar(const char *raiz) {
  char t[300];
  if (!es_montado(raiz)) {
    if (mount(raiz, raiz, NULL, MS_BIND, NULL)) return -1;
    /* nodev y noatime; sin MS_NOSUID: /data es nosuid y sin la bandera doas/su funcionan */
    if (mount(NULL, raiz, NULL, MS_REMOUNT | MS_BIND | MS_NODEV | MS_NOATIME, NULL)) {
      int err = errno; umount(raiz); errno = err; return -1;
    }
  }
  snprintf(t, sizeof t, "%s/proc", raiz);
  if (!es_montado(t) && mount("proc", t, "proc", 0, NULL)) return -1;
  snprintf(t, sizeof t, "%s/sys", raiz);
  if (!es_montado(t) && mount("sysfs", t, "sysfs", 0, NULL)) return -1;
  snprintf(t, sizeof t, "%s/tmp", raiz);
  if (!es_montado(t) && mount("tmpfs", t, "tmpfs", MS_NOSUID | MS_NODEV, "mode=1777,size=128m")) return -1;
  /* archivos de control: tmpfs propio en /run/tableta (root 0700). Solo ese directorio: wpa_supplicant y udhcpc siguen
   * usando /run del chroot y no se pierden sus pidfiles ni sockets al relanzar la sesion */
  snprintf(t, sizeof t, "%s/run/tableta", raiz);
  if (dir_control(t)) return -1;
  if (!es_montado(t) && mount("tmpfs", t, "tmpfs", MS_NOSUID | MS_NODEV | MS_NOEXEC, "mode=0700,size=4m")) return -1;
  snprintf(t, sizeof t, "%s/dev", raiz);
  if (!es_montado(t) && montar_devs(raiz)) return -1;
  endurecer_devs(raiz);
  return 0;
}

int ejecutar_chroot(const char *raiz, const char *cmd) {
  static char *env[] = { "HOME=/root", "TERM=linux", "PATH=/usr/sbin:/usr/bin:/sbin:/bin", NULL };
  if (chroot(raiz) < 0 || chdir("/") < 0) { perror("chroot"); return 2; }
  if (cmd) execle("/bin/sh", "sh", "-c", cmd, (char *)NULL, env);
  else execle("/bin/sh", "sh", "-l", (char *)NULL, env);
  perror("/bin/sh");
  return 2;
}

/* tableta entrar [orden]  (raiz de prueba: TABLETA_RAIZ, solo prepara si TABLETA_SOLO_PREPARAR) */
int cmd_entrar(int argc, char **argv) {
  const char *raiz = getenv("TABLETA_RAIZ") ? getenv("TABLETA_RAIZ") : R;
  if (preparar(raiz)) { perror("preparar"); return 2; }
  if (getenv("TABLETA_SOLO_PREPARAR")) return 0;
  return ejecutar_chroot(raiz, argc > 1 ? argv[1] : NULL);
}

static const char *PARAR[] = {
  "netd", "surfaceflinger", "zygote", "zygote_secondary",
  "cameraserver", "camerahalserver", "media", "mediacodec", "mediadrm", "mediaextractor", "mediametrics",
  "drm", "incidentd", "statsd", "storaged", "perfprofd", "audioserver", "mnld", "bluetooth-1-0", "wificond",
  "wpa_supplicant", "installd", "vr_hwc", "gatekeeperd", "vendor.drm-widevine-hal-1-1",
  "vendor.drm-clearkey-hal-1-1", "vendor.cas-hal-1-0", "sensors-hal-1-0", "bootanim", "vendor.hwcomposer-2-1",
  "keystore", "vendor.keymaster-3-0", "vendor.gatekeeper-1-0", "vendor.audio-hal-4-0", "vendor.configstore-hal",
  "light-hal-2-0", "vendor.usb-hal-1-1", "vendor.wifi_hal_legacy", "merged_hal_service", "dms-hal-1-0",
  "nvram-hidl-1-1", "pq-2-1", "netdagent", "netd", "thermalservice", "hidl_memory", "health-hal-2-0",
  "tombstoned", "istorageproxyd", "storage_proinfo", "lmkd", "vold", "vndservicemanager",
  "hwservicemanager", "servicemanager", "logd", NULL };

static void ajustes(void) {
  if (access("/data/linux/modo-ahorro", F_OK) == 0) {
    escribir("/proc/hps/num_base_perf_serv", "3");
    escribir("/sys/devices/system/cpu/cpu0/cpufreq/scaling_min_freq", "1001000");
  } else {
    /* Rendimiento: 4 nucleos siempre encendidos, 1.1 GHz minimo, zram agresivo, cache de archivos */
    escribir("/proc/hps/num_base_perf_serv", "4");
    escribir("/sys/devices/system/cpu/cpu0/cpufreq/scaling_min_freq", "1105000");
    escribir("/proc/hps/up_threshold", "40");
    /* Frecuencia fija al maximo: el gobernador se quedaba en 1.0 GHz; esto da ~23 % mas de velocidad (medido), sin subir la temperatura */
    escribir("/proc/cpufreq/cpufreq_freq", "1300000");
    escribir("/proc/sys/vm/swappiness", "100");
    escribir("/proc/sys/vm/vfs_cache_pressure", "50");
    escribir("/proc/sys/vm/min_free_kbytes", "8192");
    escribir("/proc/sys/vm/page-cluster", "0");
    escribir("/sys/block/mmcblk0/queue/scheduler", "noop");
  }
  escribir("/sys/block/mmcblk0/queue/read_ahead_kb", "512");
  FILE *f = fopen("/sys/power/wake_lock", "r");
  if (f) {
    char l[2048];
    size_t n = fread(l, 1, sizeof l - 1, f);
    fclose(f);
    l[n] = 0;
    for (char *p = strtok(l, " \t\r\n"); p; p = strtok(NULL, " \t\r\n")) escribir("/sys/power/wake_unlock", p);
  }
}

static int dueno(const char *ruta, const struct stat *st, int tipo, struct FTW *w) {
  (void)st; (void)tipo; (void)w;
  lchown(ruta, 1023, 1023); /* media_rw */
  return 0;
}

/* al arrancar sin Android nadie enciende el chip WiFi; tarda ~3 s y corre en paralelo con la sesion */
static void wifi_encender(void) {
  int i = 0;
  /* con tinit (sin Android) el chip WMT se inicializa en paralelo: esperar a que termine antes de encender */
  for (int w = 0; access("/dev/tinit-modo", F_OK) == 0 && access("/dev/tinit-wmt-listo", F_OK) != 0 && w < 300; w++) dormir_ms(100);
  while (access("/sys/class/net/wlan0", F_OK) != 0 && i < 15) {
    escribir("/dev/wmtWifi", "1");
    if (access("/sys/class/net/wlan0", F_OK) == 0) { i++; break; }
    sleep(1);
    i++;
  }
  printf("wifi: %d intentos\n", i);
  marca("wifi-listo");
}


/* Cierre limpio: sin procesos ni montajes de Alpine /data se desmonta bien y el proximo arranque no hace fsck de 16 s
   (Android arrancaba el fsck.f2fs de userdata cada vez porque el chroot dejaba /data ocupado). */
static void matar_chroot(int sig) {
  DIR *d = opendir("/proc"); struct dirent *e; if (!d) return;
  while ((e = readdir(d))) {
    int pid = atoi(e->d_name); if (pid <= 1 || pid == getpid()) continue;
    char l[64], r[256]; snprintf(l, sizeof l, "/proc/%d/root", pid);
    ssize_t n = readlink(l, r, sizeof r - 1); if (n <= 0) continue; r[n] = 0;
    if (!strncmp(r, ALPINE, sizeof ALPINE - 1) && (r[sizeof ALPINE - 1] == 0 || r[sizeof ALPINE - 1] == '/')) kill(pid, sig);
  }
  closedir(d);
}
static int montajes_alpine(char (*v)[300], int max) {
  FILE *f = fopen("/proc/mounts", "r"); char l[600]; int n = 0; if (!f) return 0;
  while (fgets(l, sizeof l, f) && n < max) {
    char *a = strchr(l, ' '); if (!a) continue; a++; char *b = strchr(a, ' '); if (!b) continue; *b = 0;
    if (!strncmp(a, ALPINE, sizeof ALPINE - 1) && (a[sizeof ALPINE - 1] == 0 || a[sizeof ALPINE - 1] == '/')) snprintf(v[n++], 300, "%s", a);
  }
  fclose(f); return n;
}
int cmd_limpiar(int argc, char **argv) {
  (void)argc; (void)argv;
  matar_chroot(SIGTERM); usleep(300000); matar_chroot(SIGKILL); usleep(200000);
  sync();
  static char v[64][300];
  for (int pasada = 0; pasada < 4; pasada++) {
    int n = montajes_alpine(v, 64); if (!n) break;
    for (int i = n - 1; i >= 0; i--) if (umount(v[i]) != 0 && pasada >= 2) umount2(v[i], MNT_DETACH);
  }
  sync();
  printf("limpiar: %d montajes restantes\n", montajes_alpine(v, 64));
  return 0;
}

/* Reemplaza a lector.sh. Salida: 0 = apagar/reiniciar en curso, 1 = la sesion termino mal, 2 = no se pudo preparar */
int cmd_arranque(int argc, char **argv) {
  (void)argc; (void)argv;
  long long t0 = uptime_ms();
  marca("arranque-inicio");
  setvbuf(stdout, NULL, _IOLBF, 0);
  escribir(R "/root/resultado", "falla\n");
  for (int i = 0; PARAR[i]; i++) propiedad("ctl.stop", PARAR[i]);
  printf("stop: %lld ms\n", uptime_ms() - t0);
  marca("servicios-parados");
  mkdir("/data/media/0/Libros", 0770);
  if (preparar(R) || dir_control(R CONTROL)) { perror("preparar"); return 2; }
  mkdir(R "/root/libros", 0755);
  if (!es_montado(R "/root/libros"))
    mount("/data/media/0/Libros", R "/root/libros", NULL, MS_BIND, NULL);
  escribir("/sys/class/graphics/fb0/blank", "0");
  escribir("/sys/class/leds/lcd-backlight/brightness", "150");
  ajustes();
  printf("preparado: %lld ms\n", uptime_ms() - t0);
  marca("chroot-preparado");
  fflush(stdout);
  pid_t wifi = 0;
  if (access(R "/etc/wifi/apagado", F_OK) != 0 && access(R "/etc/wifi/sin-hw", F_OK) != 0 && (wifi = fork()) == 0) { wifi_encender(); _exit(0); }
  marca("sesion-lanzada");
  pid_t s = fork();
  if (s < 0) return 2;
  if (s == 0) _exit(ejecutar_chroot(R, getenv("TABLETA_SESION") ? getenv("TABLETA_SESION") : "/root/tableta sesion"));
  int st;
  pid_t q;
  while ((q = waitpid(-1, &st, 0)) != s) if (q < 0 && errno != EINTR) break;
  (void)wifi;
  if (q != s || !WIFEXITED(st) || WEXITSTATUS(st) != 0) return 2; /* sesion C fallo: el shim usa el script viejo */
  char r[64] = "falla";
  FILE *f = fopen(R "/root/resultado", "r");
  if (f) { if (fgets(r, sizeof r, f)) r[strcspn(r, "\n")] = 0; fclose(f); }
  printf("resultado: %s\n", r);
  marca("sesion-terminada");
  nftw("/data/media/0/Libros", dueno, 16, FTW_PHYS);
  if (!strcmp(r, "apagar") || !strcmp(r, "reiniciar")) cmd_limpiar(0, NULL);
  sync();
  /* con init de Android: servicio de propiedades; con tinit (sin Android) no existe y se llama directo al kernel */
  if (!strcmp(r, "apagar")) { if (propiedad("sys.powerctl", "shutdown") != 0) { sync(); reboot(RB_POWER_OFF); } return 0; }
  if (!strcmp(r, "reiniciar")) { if (propiedad("sys.powerctl", "reboot") != 0) { sync(); reboot(RB_AUTOBOOT); } return 0; }
  return 1; /* lector-arranque.sh reintenta */
}
