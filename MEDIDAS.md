# Mediciones en la tableta (28-12-2026)

**Referencia actual.** Las últimas cifras registradas son 1,65 s hasta lanzar el lector (quinta ronda), WiFi en 7,0 s, 26 MB de RSS total y 0,05 % de CPU en reposo (sexta), y 886 MB de MemAvailable (octava). Los tiempos del lector corresponden al marcador de lanzamiento, anterior al primer dibujo.

## Primera ronda (histórica, con Android y X)

Misma tableta, mismo software, dos arranques en frío seguidos; solo cambia la marca `/root/.usar-lector-c` (KOReader vs lector-c). Se midió en reposo en la pantalla de inicio, con la tableta en el cargador. Scripts: `~/respaldos-tablet/medidas/` (fuera del repo).

| | KOReader (antes) | lector-c (después) |
|---|---|---|
| RAM del lector (RSS) | 48,5 MB (luajit) | 11–12 MB en Inicio, 25–29 MB con un libro de 1200 págs. |
| RAM libre al reposar (MemAvailable) | 810 MB | 832–838 MB |
| Lector listo tras el arranque | 27,6 s | 28,0 s (casi todo es el arranque de Android: ~26 s) |
| CPU en reposo, 60 s (suma lector+Xorg+IceWM+botones) | ~19 ticks (0,3 %) | ~12 ticks (0,2 %) medido a los 10 min; 109 ticks (1,8 %) medido a los 2 min del arranque |
| Procesos propios | luajit + plugins Lua | 1 binario en C (96 KB) |

Notas honestas:
- El arranque no es más rápido: lo que tarda es Android (26 s). Lo que se ahorra es RAM y trabajo del lector.
- La CPU en reposo mide distinto según cuánto lleva encendida la tableta (justo tras arrancar hay actividad residual); el valor a los 10 min es el representativo. Una corrección de esta ronda (Inicio releía el archivo de posiciones de audio cada segundo) bajó el consumo de lector-c.
- No se midió batería: con USB conectado la tableta carga y el contador no sirve.

Limpieza de esta ronda: repo de 518 a 508 archivos (scripts viejos y respaldos fuera), paquetes sobrantes quitados de la tableta (tmux, xinput, xrandr, xset), fuentes de C ya no se copian a la tableta.

## Arranque: de 28 s a 12 s (28-12-2026)

`dmesg | grep BOOTPROF` mostró dónde se iba el tiempo (segundos desde el encendido):

| Etapa | Antes | Después |
|---|---|---|
| Kernel + primera etapa de init de Android | 5,0 | 5,0 (no se toca: está en boot.img/system) |
| Montaje de particiones (`Mount_START`→`Mount_END`) | **16,5** (fsck.f2fs de userdata en cada arranque) | **0,5** |
| post-fs → boot de init | 3,7 | 3,7 |
| Lector a la vista (`lector-lanzado`) | 28,0 | **11,9** |

Causa: el chroot de Alpine (procesos + montajes de la misma partición userdata en `/data/linux/alpine`) dejaba `/data` ocupado al apagar. Android no podía desmontarlo, quedaba "sucio" y el siguiente arranque corría `fsck.f2fs` completo (16 s) con cualquier reinicio (`adb reboot`, menú de apagado, Reiniciar).

Arreglo (dos capas):
- `tableta limpiar` (C, `t_arranque.c`): mata los procesos del chroot, sincroniza y desmonta todo lo que cuelga de `/data/linux/alpine`. Lo llama el propio "Apagar/Reiniciar" de la tableta.
- `on shutdown` en `/system/etc/init/lector.rc` (`tablet/arranque/instala-limpieza.sh`, reversible con `revertir`): lo ejecuta init antes de apagar aunque el reinicio venga de afuera (`adb reboot`, botón de encendido largo).

Verificado: tras el cambio `Mount_END` queda en ~6,1 s con `adb reboot` y con Reiniciar desde la pantalla. Un apagón brusco (batería agotada, corte) sigue dejando el fsck una vez.
Lo que queda de Android (~10 s antes de que arranque nuestro código) es kernel, primera etapa de init y `post-fs`; tocarlo exige modificar boot.img o la partición system.

## Qué queda de Android y por qué no se "mata" más

El kernel arranca el `init` de Android (PID 1): es quien monta las particiones, carga SELinux, crea los dispositivos y recién entonces lanza nuestro servicio. No se puede arrancar Linux antes sin reemplazar ese init. Ya se detienen zygote, SurfaceFlinger, netd y demás apenas arranca nuestro código (`servicios-parados` a ~0,2 s). Lo que queda antes (≈10 s):

| Etapa | s | Se puede quitar |
|---|---|---|
| Kernel y drivers (MediaTek) | 1,0 | no |
| Primera etapa de init: compila la política SELinux (`secilc`) esperando entropía | 3,9 | ≈1,9 s con una `precompiled_sepolicy` válida en `/vendor` (hoy el hash no coincide con el sistema Phh y se recompila en cada arranque). Requiere escribir en la partición vendor: copia hecha en `particiones-20261227/vendor.img` |
| early-init, mounts | 1,1 | no |
| `post-fs` (zram, ext4 cache/protect, USB gadget, vold) | 3,3 | parcial, sin identificar el causante exacto |
| Hasta nuestro servicio | 0,4 | no |

Reemplazar el init de Android por uno propio en C (en boot.img) bajaría el arranque a ~5 s, pero hay que arrancar a mano los daemons MediaTek (WiFi, batería, térmico, USB) y es fácil dejar la tableta sin arrancar; en esa ronda aún no se había hecho.

## Segunda ronda de arranque: 11,9 s -> 9,4 s (28-12-2026)

Los marcadores en `init.rc` (escritos al log del kernel) mostraron que el bloque `on post-fs` de Android duraba 3 s sin que ningún comando de Android lo explicara. Era `/system/etc/init/vndk.rc` y `twrp.rc` de la GSI de Phh: ejecutaban `rw-system.sh` (466 líneas, retoques de teléfono: keymaster, teclados, audio...) y `twrp.sh` de forma síncrona. Con ambos comentados (`tablet/arranque/acelera-arranque.sh`, reversible con `revertir`), `post-fs` pasa de 3,3 a 0,7 s y el lector aparece a los **9,4 s** (de 28 s al principio). WiFi, adb root, batería y lector siguen bien.

Lo que queda: kernel 1,0 s + primera etapa de init 3,9 s (1,9 s son la compilación de la política SELinux, que sólo se evita escribiendo `precompiled_sepolicy` en /vendor) + early-init/montajes 1,1 s + post-fs 0,7 s.
`tinit` (init propio, `tablet/init/tinit.c`) ya arranca como PID 1 con salvaguardas (Vol-, marca en /cache) y cede a Android; reemplazar por completo lo que hace Android quedaba para la cuarta ronda.

## Tercera ronda: 9,4 s -> 5,2 s (28-12-2026)

- `precompiled_sepolicy` válida en `/vendor` (`tablet/arranque/instala-sepolicy.sh`, copia del original en `.orig`, backup de la partición en `particiones-20261227/vendor.img`): init ya no recompila SELinux ni espera entropía. `early-init` pasa de 5,2 s a 2,0 s y `boot` de 7,4 s a 4,1 s. SELinux sigue en Enforcing.
- `xrdb` (recursos de X para IceWM/Badwolf) ya no se espera antes de abrir el lector: el lector se lanza 1,06 s antes.

Resultado final: el lector se lanza a los **5,2 s** del encendido (28,0 s al empezar). WiFi conectado a los ~8 s, en paralelo. Queda del arranque de Android: kernel 1 s, init hasta `boot` ~3 s, nuestro servicio ~0,6 s.

## Cuarta ronda: sin Android y sin servidor X (28-12-2026)

`tinit` (PID 1 propio) reemplaza al init de Android, y `lector-c` ahora dibuja directo en el framebuffer (`-DSOLO_FB`, sin libX11/libXext) y lee el tactil del evdev virtual que arma `botones`. En esa ronda, `tableta ventana ...` aún arrancaba Xorg e IceWM solo mientras había una ventana externa (navegador, archivos, terminal) y los paraba al cerrarla.

| | Android + KOReader (inicio) | Android recortado + lector-c/X | tinit + lector-c (cuarta ronda) |
|---|---|---|---|
| Lector a la vista | 28,0 s | 5,2 s | **4,3 s** |
| WiFi conectado | — | ~8 s | **9,5 s** |
| RSS total de todos los procesos | — | ~90 MB | **44 MB** |
| RAM del lector en Inicio / con libro | 48,5 MB | 11-12 / 25-29 MB | **8,7 / 17,8 MB** |
| MemAvailable en reposo | 810 MB | 852 MB | **862 MB** |
| CPU en reposo (30 s) | ~0,3 % | 0,13 % | **0,11 %** |
| Procesos que corren de Android | ~25 | 5 + init | 5 (adbd, wmt_launcher, wlan_assistant, fuelgauged, thermal; ~11 MB) |

Faltaba en el WiFi: `wmt_launcher` no encontraba `/dev/stpwmt` porque el nodo lo crea `wmt_loader` y no habia coldboot despues; ahora el WiFi levanta en el primer intento y sin esperas fijas.
La recuperación vigente se describe en `tablet/LEEME.md`.

## Quinta ronda: sin X, terminal/archivos propios y arranque en paralelo (28-12-2026)

Cambios: `lector-c` trae terminal (libvterm), archivos y la web (w3m en la terminal); se quitaron Xorg, IceWM, GTK, pcmanfm, badwolf, svkbd, xterm y KOReader. `tinit` arranca la sesión apenas montó `/data` y deja props, WiFi y USB para un proceso hijo en paralelo.

| | Ronda anterior (sin X, X a pedido) | Ahora |
|---|---|---|
| Lector a la vista (desde el kernel) | 4,3 s | **1,65 s** |
| WiFi conectado | 9,5 s | **8,5 s** |
| RSS total de todos los procesos | 44 MB | **34 MB** |
| MemAvailable en reposo | 862 MB | **872 MB** |
| CPU en reposo (30 s) | 0,11 % | **0,09 %** |
| Navegador abierto (RSS) | badwolf+WebKit ~240 MB | **w3m ~7 MB** |
| Ventana externa (archivos/terminal) | 8-10 s (arranca Xorg) | **instantánea** |

El kernel tarda ~0,9 s hasta `tinit` (PID 1); lo que sigue es nuestro. Recompilar el kernel solo podría recortar parte de ese 0,9 s: no vale el riesgo (no hay forma de recuperar un kernel que no arranca sin tocar la tableta).
Perro guardián: el kernel no expone `/dev/watchdog`; `tinit` vigila el latido `/run/tableta/vivo` que actualiza el bucle del lector (5 muestras de 15 s iguales = reinicio). Probado enviando SIGSTOP al proceso lector-c: reinició a los ~90 s.

## Sexta ronda: WiFi, despertares y procesos de MediaTek

| | Antes | Ahora |
|---|---|---|
| WiFi conectado | 8,5 s | **7,0 s** |
| RSS total de todos los procesos | 34 MB | **26 MB** |
| CPU en reposo (30 s) | 0,09 % | **0,05 %** |
| MemAvailable en reposo | 872 MB | **872 MB** |
| `earlyoom` | 8 despertares/s | **quitado** (lo reemplaza `guardia_memoria()` en la sesion, ~0,3/s) |
| `thermal`, `wlan_assistant` | corriendo | **quitados** (WiFi y temperatura probados sin ellos) |

Se mantienen `fuelgauged` (bateria) y `wmt_launcher` (chip WiFi). El DHCP no se acelera: el router contesta ~2 s despues de asociar.
Con la pantalla apagada el lector espera hasta 5 s entre eventos con inotify activo.

Intento descartado: reemplazar `mpv` (arrastra LLVM, ffmpeg completo, X) por un `mpv` de solo audio compilado a medida. Compila, pero con alsa-lib 1.2.16 + musl aborta en `audio_write` (el canario de pila falla al reproducir). No se publica; se queda el `mpv` de Alpine.

## Septima ronda: frecuencia de CPU

El kernel dejaba la CPU en 1,0 GHz aunque el gobernador fuera `performance` y el maximo 1,3 GHz (otro limite interno de MediaTek). Escribir `1300000` en `/proc/cpufreq/cpufreq_freq` la fija en 1,3 GHz.

| | Antes | Ahora |
|---|---|---|
| Prueba de CPU (awk, 400 000 iteraciones) | 3,8 s | **2,9 s** (-23 %) |
| Temperatura con 4 nucleos al 100 % durante 85 s | 45 -> 41 C | sin cambio |

Se aplica en `ajustes()` de `tableta arranque` (salvo con `/data/linux/modo-ahorro`). Probado tras reinicio. No se toco `hps` (ya tiene los 4 nucleos fijos) ni `vmalloc` (requiere cambiar el boot.img).

## Octava ronda: cmdline del kernel

`fastboot boot` en este modelo (LK de MediaTek) arranca pero ignora la imagen temporal; para probar hay que escribir la partición `boot` (ver `kernel/LEEME.md`). Se entra a fastboot sin botones mediante la llamada al sistema `reboot` con `LINUX_REBOOT_CMD_RESTART2` y el argumento `"bootloader"`. Se agrego `vmalloc=256M loglevel=0` a la cmdline (el ultimo valor gana sobre el de fabrica `vmalloc=496M`).

| | Antes | Ahora |
|---|---|---|
| Memoria baja del kernel (`LowTotal`) | 496 MB | **741 MB** |
| Espacio vmalloc | 496 MB | 256 MB |
| MemAvailable en reposo | 872 MB | **886 MB** |

Arranca igual (adb a los ~21 s, lector, WiFi y SSH sin cambios). Imagen vigente respaldada fuera del repo antes de escribir.
