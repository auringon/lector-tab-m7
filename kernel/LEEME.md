# Reempaquetar el boot.img (mismo kernel, otra cmdline / ramdisk)

Ruta recomendada en `../KERNEL.md`: **no** recompilar el kernel; reempaquetar el `boot.img` propio.

## El boot.img NO se publica

Ni este repositorio ni sus Releases incluyen `boot.img`, kernel, DTB ni particiones de la tableta.
Motivos: el kernel es GPLv2 y no tenemos el codigo fuente correspondiente para ofrecerlo; y la imagen
reempaquetada aun no esta probada en hardware. Cada quien arma la suya a partir de **su propia copia**
con estos scripts. Solo se publicara como asset de un Release cuando (a) este probada en la tableta del
autor y (b) exista una oferta de codigo fuente.

## Archivos

- `reempaquetar-boot.sh` (usa el binario Rust de `pc/rs`, se compila solo): toma tu boot.img, conserva kernel+DTB, cabecera v1,
  page size 2048, direcciones, os_version y el pie AVB (el hash del descriptor NO se recalcula: solo
  sirve con bootloader desbloqueado, estado orange). Sin opciones el resultado es identico byte a byte.
  Rehusa escribir dentro del repositorio.
- `verificar-boot.sh`: compara cabecera, tamano <= 16 MiB y sha256 del kernel con el original.

## Uso

```sh
# 1) Tu copia del boot (solo lectura, con adb root)
adb exec-out "dd if=/dev/block/by-name/boot bs=65536" > ~/respaldos-tablet/boot-ANTES.img
sha256sum ~/respaldos-tablet/boot-ANTES.img
# 2) Validar la logica: debe dar IDENTICO
./reempaquetar-boot.sh ~/respaldos-tablet/boot-ANTES.img ~/respaldos-tablet/boot-idem.img
cmp ~/respaldos-tablet/boot-ANTES.img ~/respaldos-tablet/boot-idem.img && echo IDENTICO
# 3) Imagen nueva (la cmdline del boot.img es corta; el bootloader LK anexa el resto: root=, console=...)
./reempaquetar-boot.sh ~/respaldos-tablet/boot-ANTES.img ~/respaldos-tablet/boot-nuevo.img --agregar "quiet loglevel=3"
./verificar-boot.sh ~/respaldos-tablet/boot-ANTES.img ~/respaldos-tablet/boot-nuevo.img
```
Opciones: `--cmdline`, `--agregar`, `--ramdisk archivo.cpio.gz`, `--extraer DIR`, `--info`.
No cambies `root=`, `skip_initramfs` ni `vmalloc`; con `skip_initramfs` el kernel ignora el ramdisk.
La cmdline real en marcha esta en `/proc/cmdline`; la del boot.img solo es su parte inicial.

## Probar y restaurar (todo manual, con la tableta a mano)

Flashear (con fastboot; el bootloader debe estar desbloqueado):
```sh
adb reboot bootloader
fastboot flash boot ~/respaldos-tablet/boot-nuevo.img
fastboot reboot
```
O sin fastboot, con adb root: `adb push boot-nuevo.img /data/local/tmp/ && adb shell "dd if=/data/local/tmp/boot-nuevo.img of=/dev/block/by-name/boot bs=65536"`.

Restaurar:
```sh
fastboot flash boot ~/respaldos-tablet/boot-ANTES.img      # o dd como arriba
```
Si no arranca ni da fastboot: modo BROM (apagada, mantener Vol+ y Vol- y conectar USB; aparece `0e8d:0003`)
y [mtkclient](https://github.com/bkerler/mtkclient): `python mtk w boot boot-ANTES.img`
(soporte de MT8321 sin confirmar). No toques lk, preloader ni seccfg.

## Backups de lectura recomendados antes de probar (fuera del repositorio, chmod 600)

recovery, vbmeta, dtbo, lk, seccfg, nvram, nvdata, proinfo, protect1/2 y los preloader `mmcblk0boot0/1`
(`adb exec-out "dd if=/dev/block/by-name/NOMBRE bs=65536"`; toybox no acepta `bs=1M`). nvram/nvdata/proinfo
contienen IMEI/MAC/calibracion: **nunca** los subas a ningun sitio.

## fastboot en la TB-7305F
- Entrar sin botones (con tinit): programa de 5 lineas con `syscall(SYS_reboot, MAGIC1, MAGIC2, LINUX_REBOOT_CMD_RESTART2, "bootloader")`.
- `fastboot boot IMG` NO aplica la imagen (el LK arranca la guardada); usar `fastboot flash boot IMG` con respaldo previo de la particion (`dd if=/dev/block/mmcblk0p7`).
- Para cambiar la cmdline: `kernel/reempaquetar-boot.sh ACTUAL.img SALIDA.img --agregar "vmalloc=256M loglevel=0"` (salida fuera del repo).
