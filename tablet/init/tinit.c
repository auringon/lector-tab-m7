/* tinit: init propio (PID 1) de la Lenovo Tab M7 (boot.img con init=/system/bin/tinit).
   Etapa 0: seguridad + marca en el log, y entrega el control al init de Android (/init).
   Reglas de seguridad (nunca debe dejar la tableta sin arrancar):
     - Vol- apretado al encender  -> pasa directo a /init de Android.
     - /cache/tinit.try existe    -> el arranque anterior con tinit no termino: pasa a /init y borra la marca.
     - cualquier error            -> pasa a /init.
   Quien termina un arranque bueno borra /cache/tinit.try (hoy lo hace lector-arranque.sh). */
#include <fcntl.h>
#include <linux/input.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <unistd.h>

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
  mkdir("/mnt", 0755);
  mkdir("/mnt/tcache", 0755);
  if (mount("/dev/block/mmcblk0p24", "/mnt/tcache", "ext4", MS_NOSUID | MS_NODEV, "") != 0) return 0;
  int ok = 0;
  if (access("/mnt/tcache/tinit.try", F_OK) == 0) {
    unlink("/mnt/tcache/tinit.try");
    kmsg("tinit: el arranque anterior no termino, uso Android\n");
  } else {
    int f = open("/mnt/tcache/tinit.try", O_WRONLY | O_CREAT, 0600);
    if (f >= 0) { if (write(f, "1\n", 2)) {} fsync(f); close(f); ok = 1; }
  }
  sync();
  umount("/mnt/tcache");
  return ok;
}

int main(int argc, char **argv) {
  (void)argc;
  mount("tmpfs", "/dev", "tmpfs", MS_NOSUID, "mode=0755");
  mknod("/dev/kmsg", S_IFCHR | 0600, makedev(1, 11));
  kmsg("tinit: vivo\n");
  if (vol_abajo()) kmsg("tinit: Vol- apretado, uso Android\n");
  else if (!intento_nuevo()) kmsg("tinit: sin intento nuevo, uso Android\n");
  else kmsg("tinit: etapa 0, paso a /init\n");
  argv[0] = (char *)"/init";
  execv("/init", argv);
  kmsg("tinit: no pude ejecutar /init\n");
  for (;;) sleep(60);
}
