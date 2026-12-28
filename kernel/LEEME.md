# Reempaquetar el boot.img (mismo kernel, otra cmdline / ramdisk)

Ruta recomendada en `../KERNEL.md`: **no** recompilar el kernel; reempaquetar el `boot.img` propio.

## El boot.img NO se publica

El repositorio contiene las herramientas. Cada quien arma la imagen a partir de **su propia copia** de la partición. No se dispone aquí del código fuente correspondiente al kernel GPLv2. La prueba de cmdline en la tableta de referencia está registrada en la octava ronda de `../MEDIDAS.md`.

## Archivos

- `reempaquetar-boot.sh` (usa el binario Rust de `pc/rs`, se compila solo): toma tu boot.img, conserva kernel+DTB, cabecera v1,
  page size 2048, direcciones, os_version y el pie AVB (el hash del descriptor NO se recalcula: solo
  sirve con bootloader desbloqueado, estado orange). El tamaño de salida por defecto es 16 MiB. Comprobá la reconstrucción sin cambios con `cmp` antes de usar una imagen modificada.
  El script rechaza la imagen de salida dentro del repositorio. Para `--extraer`, elegí también una carpeta externa.
- `verificar-boot.sh`: compara cabecera, tamano <= 16 MiB y sha256 del kernel con el original.

## Uso

```sh
# Desde la raíz del repositorio, con Android iniciado y adb root.
# Usá nombres nuevos para conservar las copias previas.
umask 077
# 1) Tu copia del boot
adb exec-out "dd if=/dev/block/by-name/boot bs=65536" > ~/respaldos-tablet/boot-ANTES.img
sha256sum ~/respaldos-tablet/boot-ANTES.img
# 2) Validar la logica: debe dar IDENTICO
kernel/reempaquetar-boot.sh ~/respaldos-tablet/boot-ANTES.img ~/respaldos-tablet/boot-idem.img
cmp ~/respaldos-tablet/boot-ANTES.img ~/respaldos-tablet/boot-idem.img && echo IDENTICO
# 3) Imagen nueva (la cmdline del boot.img es corta; el bootloader LK anexa el resto: root=, console=...)
kernel/reempaquetar-boot.sh ~/respaldos-tablet/boot-ANTES.img ~/respaldos-tablet/boot-nuevo.img --agregar "quiet loglevel=3"
kernel/verificar-boot.sh ~/respaldos-tablet/boot-ANTES.img ~/respaldos-tablet/boot-nuevo.img
```
Opciones: `--cmdline`, `--agregar`, `--ramdisk archivo.cpio.gz`, `--tam BYTES` (0 conserva el tamaño original), `--extraer DIR`, `--info`.
No cambies `root=` ni `skip_initramfs`; con `skip_initramfs` el kernel ignora el ramdisk.
La cmdline real en marcha esta en `/proc/cmdline`; la del boot.img solo es su parte inicial.

## Probar y restaurar (todo manual, con la tableta a mano)

Flashear (con fastboot; el bootloader debe estar desbloqueado):
```sh
adb reboot bootloader
fastboot flash boot ~/respaldos-tablet/boot-nuevo.img
fastboot reboot
```
O sin fastboot, con adb root: `adb push ~/respaldos-tablet/boot-nuevo.img /data/local/tmp/ && adb shell "dd if=/data/local/tmp/boot-nuevo.img of=/dev/block/by-name/boot bs=65536"`.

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
- Entrar sin botones (con tinit): llamada al sistema con `syscall(SYS_reboot, MAGIC1, MAGIC2, LINUX_REBOOT_CMD_RESTART2, "bootloader")`.
- `fastboot boot IMG` NO aplica la imagen (el LK arranca la guardada); usar `fastboot flash boot IMG` con respaldo previo de la particion (`dd if=/dev/block/mmcblk0p7`).
- Para cambiar la cmdline: `kernel/reempaquetar-boot.sh ACTUAL.img SALIDA.img --agregar "vmalloc=256M loglevel=0"` (salida fuera del repo).
