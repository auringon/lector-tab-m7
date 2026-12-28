# Viabilidad: regenerar el kernel de la Lenovo Tab M7 TB-7305F

Informe de solo lectura (2026-12-27). No se flasheó, escribió ni reinició nada.

## 1. Verificado en la tableta (evidencia directa)

- Kernel: `Linux 4.9.117+ #2 SMP PREEMPT Tue Dec 27 21:51:16 CST 2022`, armv7l, compilado con
  `gcc 4.9.x 20150123 (prerelease)` por `ci@ts_15530_docker`. El host "ci@ts_15530_docker" y la fecha
  indican un kernel construido por terceros, no el kernel de stock de Lenovo.
- SoC: `Hardware: MT8321M` (CPU Cortex-A7 x4, plataforma `mt6580`, `CONFIG_ARCH_MTK_PROJECT="mt8321_GO"`).
- Android 9 GSI de Phh (`treble_a64_bvN/phhgsi_a64_ab:9/PQ3B.190801.002`), userdebug, boot naranja
  (`verifiedbootstate=orange`, bootloader desbloqueado).
- cmdline: `console=tty0 console=ttyMT0,921600n1 vmalloc=496M androidboot.hardware=mt6580
  firmware_class.path=/vendor/firmware loop.max_part=7 skip_initramfs ro rootwait init=/init
  root=PARTUUID=... androidboot.verifiedbootstate=orange bootopt=64S3,32S1,32S1 buildvariant=user ...`
  El rootfs es la particion system (system-as-root); no hay ramdisk en boot.
- `/proc/config.gz` existe y esta extraido (4267 lineas). Claves:
  - Si: ZRAM (+LZ4), PREEMPT, HZ=300, CGROUPS, MEMCG(+SWAP), SECCOMP, FUSE_FS, EXT4, VFAT, TUN,
    MODULES (con MODVERSIONS, sin firma), SND_SOC + `MT_SND_SOC_6580`, SND_USB_AUDIO, USB gadget
    configfs, binder (`binder,hwbinder,vndbinder`), ION/MTK_ION, Mali utgard r9p0 (`MTK_GPU_SUPPORT`),
    SELinux (con DEVELOP), Microtrust TEE, DM_VERITY, MTK_FB, camara ISP, COMBO (WMT/BT/GPS/FM/WIFI),
    CCCI, DEBUG_FS, FTRACE, PROFILING, KALLSYMS, PANIC_ON_OOPS, governor cpufreq `interactive`.
  - No: `CUSE`, `NAMESPACES` (sin contenedores, solo chroot), `DEVTMPFS`, `ZSWAP`, `KSM`, `SQUASHFS`, `NTFS`.
  - 120 opciones `CONFIG_MTK_*` activas.
- Modulos cargados (`/vendor/lib/modules`): wlan_drv_gen2, wmt_chrdev_wifi, wmt_drv, gps_drv,
  fmradio_drv, bt_drv. El WiFi depende de que esos .ko coincidan con el kernel (vermagic/MODVERSIONS):
  si se recompila el kernel, hay que recompilar tambien estos modulos o reutilizar exactamente el
  mismo arbol y config.
- Memoria: MemTotal 975936 kB; con el sistema actual MemFree ~214 MB, MemAvailable ~790 MB; zram0 de ~715 MB;
  swappiness 100; 198 procesos.
- Particiones (eMMC mmcblk0, 15 GB): proinfo p1, nvram p2, protect1/2 p3/p4, seccfg p5 (256 KB),
  lk p6 (384 KB), **boot p7 (16 MB)**, **recovery p8 (16 MB)**, para p9, logo p10, dtbo p11 (8 MB),
  **vbmeta p12 (8 MB)**, expdb p13, vendor p14 (200 MB), frp, tee1/tee2, nvdata p18, metadata p19,
  oemkeystore, secro, keystore, system p23 (1.6 GB), cache p24, userdata p25 (13 GB), otp, flashinfo.
  El preloader vive en mmcblk0boot0/1 (4 MB cada una).
- boot.img: magic `ANDROID!`, **header version 1**, page size 2048, kernel_size 6.970.684 B
  (zImage + DTB anexado, kernel_addr 0x80008000), ramdisk_size 0, tags 0x8e000000, os_version
  Android 9; ocupa 7 MB de 16 MB (hay holgura de ~9 MB).
- **Backup hecho**: `~/respaldos-tablet/boot-ANTES-20261227.img` (16.777.216 B),
  sha256 `e175b5a0b2e3942405750bc09f26cfe7c999d049e947584074bacd8f5c4ad0f1`; verificado contra la lectura
  directa en la tableta (coincide). Hay `.sha256` junto al archivo. NO esta en el repo.
- Init propio: `/system/etc/init/lector.rc` para el zygote y arranca `lector-arranque.sh` (Alpine en
  `/data/linux`) en `on nonencrypted`. Depende de init de Android, de SELinux (`phhsu_daemon`) y de /system.
- Herramientas en la PC: `fastboot` instalado; no hay cross-compiler ARM ni mtkclient instalados.
  Ubuntu ofrece `gcc-arm-linux-gnueabihf` 15.2 (apt). El disco raiz tiene solo ~1.1 GB libres.

## 2. No verificado

- **Codigo fuente**: no se pudo confirmar ninguna liberacion GPL del TB-7305F. `opensource.lenovo.com`
  no fue accesible desde el entorno (error DNS) y las busquedas web no devolvieron ningun repo para
  TB-7305/MT8321 con kernel 4.9. Lo que se encontro (sin verificar que sirva): kernels 3.18 de MT6580
  (p.ej. github.com/docs007/MT6580-Kernel-3.18), fuentes de otros Lenovo MTK, y postmarketOS que cataloga
  MT8321 como variante tablet de MT6580. **Sin el arbol exacto (drivers MTK de pantalla, touch, PMIC,
  WMT, sonido) no hay forma de reconstruir el kernel**; solo con `config.gz` no alcanza.
- Que el tarball de Lenovo, si existe, compile con ese config (y si es la misma base que el kernel
  "ci@ts_15530_docker" actual, que parece de un port comunitario de GSI para MT6580/MT8321).
- Compilacion con GCC moderno: los kernels 4.9 MTK con GCC 4.9 suelen fallar con GCC 10+ (warnings como
  errores, `-fno-common`, inline asm); lo habitual es usar GCC 4.9 de AOSP prebuilt (arm-eabi-4.9) o
  GCC 6-9. Es una estimacion, no probada aqui.
- Si la tableta expone fastboot (el bootloader LK de MTK normalmente si, `fastboot flash boot`); NO se ejecuto
  `adb reboot bootloader`, queda por probar con el usuario presente. Tampoco si mtkclient soporta
  exactamente MT8321 (MT6580 si se menciona; MT8321 es un MT6580 renombrado, sin confirmar).
- Si seccfg bloquea la escritura con bootloader desbloqueado en este LK con vbmeta (orange sugiere que no).

## 3. Beneficios realistas (estimaciones, no medidas)

- RAM: quitar camara ISP, ION si no hay GPU Android, binder, BT/GPS/FM/WMT extras, SELinux, debug (FTRACE,
  PROFILING, DEBUG_FS), `mtprof`, ram_console, etc. ahorraria **~10-30 MB** de kernel+slab y reduciria
  `vmalloc=496M` (se podria bajar a ~256M para recuperar espacio de lowmem). Ganancia total estimada:
  **20-50 MB de 975 MB (2-5 %)**. Ya se borro la mayor parte de userland Android, que era el gran ahorro.
- Arranque: ahora ~?s hasta lector (no medido). Un kernel menor ahorraria **2-4 s** (menos drivers
  que inicializar); lo grande sigue siendo init de Android + preloader/LK. Para ganar mas hay que sustituir
  init (ramdisk propio con Alpine init), estimado **-10 a -15 s**, pero eso se logra tambien SIN recompilar
  kernel (cambiando solo ramdisk/boot.img con el kernel existente).
- Funciones utiles: CUSE, ZSWAP, NAMESPACES, DEVTMPFS, se podrian activar. Pero **NAMESPACES/CUSE se
  pueden obtener tambien si ya hay modulos**, no; la config actual lo tiene todo built-in, asi que hace
  falta recompilar. Con zram ya activo, ZSWAP aporta poco.
- Alternativa casi sin riesgo: reempaquetar boot.img con el MISMO kernel y otra cmdline / ramdisk propio
  (`mkbootimg`, hay 9 MB de holgura), sin tocar el codigo.

## 4. Riesgos

Bateria/carga (driver `bat_thread_kthr`, `chr_control_interface UNSUPPORT` ya se queja en dmesg), WiFi/WMT
(modulos con vermagic exacto), touch, pantalla MTK_FB/LCM, sonido `mt-snd`, thermal/HPS (CPU hotplug),
TEE Microtrust, DTB anexado y cmdline de LK. Un solo driver mal configurado puede dejar la pantalla
negra, sin WiFi o sin carga. Con bootloader desbloqueado y backup, el riesgo de ladrillo duro es bajo,
pero real si se toca lk/preloader/seccfg (NO tocar).

## 5. Flasheo y recuperacion (documentado, no ejecutado)

1. Backup hecho: boot (arriba). Faltan: recovery, vbmeta, dtbo, lk, seccfg, nvram/nvdata/proinfo/protect1-2
   (IMEI/MAC/calibracion; guardarlos antes de cualquier prueba).
2. Flasheo: `fastboot flash boot boot-nuevo.img` (si LK expone fastboot) o `dd` desde root con adb
   a `/dev/block/by-name/boot`. Para pruebas sin escribir: `fastboot boot boot-nuevo.img` (no siempre
   soportado en LK MTK).
3. Recuperacion: reescribir el backup con fastboot/dd; si no arranca ni da fastboot, modo BROM
   (apagada, mantener Vol-/Vol+ y conectar USB, aparece `0e8d:0003`) con **mtkclient**
   (https://github.com/bkerler/mtkclient: `python mtk r boot,recovery` / `python mtk w boot boot-ANTES.img`)
   o SP Flash Tool con scatter de MT6580 (a verificar para MT8321). En la PC hacen falta: python3,
   pyusb/libusb, regla udev para `0e8d`, y desinstalar/pausar ModemManager.
4. Dejar la particion recovery (p8) intacta como segunda via de arranque.

## 6. Recomendacion

**NO por ahora** compilar un kernel completo: no hay fuente verificada, el beneficio de RAM es pequeno
(~2-5 %) y el riesgo/trabajo es alto. **SI** a la ruta intermedia, reversible y barata:
reempaquetar boot.img (mismo kernel, cmdline y ramdisk propios) y, mas adelante, si aparece una fuente GPL
exacta, probar un kernel con config recortada.

## Plan con puntos de retorno

1. (Hecho) Backup de boot, con sha256. Retorno: `dd`/fastboot del backup.
2. Respaldar recovery, vbmeta, dtbo, lk, seccfg y nvram/nvdata/proinfo/protect. Retorno: nada cambia.
3. Instalar mtkclient en la PC (venv, ~1 GB libre limitado: liberar disco) y probar lectura BROM
   (`mtk printgpt`) para confirmar soporte de MT8321. Retorno: solo lectura.
4. Probar fastboot con el usuario presente (`adb reboot bootloader`). Retorno: reiniciar.
5. Extraer boot.img (unpack: kernel+DTB) y crear boot con ramdisk propio y cmdline ajustada; probar con
   `fastboot boot` si existe, luego flash. Retorno: backup (paso 1) via fastboot/mtkclient.
6. Buscar la fuente GPL: pedirla a Lenovo (GPL source request) o al autor del kernel 4.9.117+ ci@ts_15530;
   si aparece, compilar con `arm-linux-gnueabihf-gcc` 6-9 o AOSP arm-eabi-4.9, `make mt8321_defconfig`
   o config.gz, y recompilar WMT/WLAN. Retorno: backup.
7. Recortar config (sin ISP/camara, BT, GPS, FM, ION, binder, debug) de a una tanda y medir MemFree
   y tiempo de arranque tras cada paso.

Las cifras de RAM y tiempo de arranque son estimaciones, no mediciones.
