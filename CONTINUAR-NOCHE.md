# Estado y pendientes (28/12/2026, tarde)

Reglas del usuario: decidir y proceder sin preguntar; **todo con Claude (ya no Codex)**; todo nativo (C/Rust), nada interpretado en la tableta; se compila SIEMPRE en la PC (`pc/compilar-arm.sh`) y se despliega con `ADB=~/respaldos-tablet/adbt sh pc/desplegar.sh`. Tras cada reinicio de la tableta: `~/respaldos-tablet/adbt root`.

## Estado (todo validado por el usuario o con capturas)
- **lector-c** activo por la marca `/root/.usar-lector-c` (KOReader = respaldo; tras 3 caidas seguidas la sesion vuelve sola a KOReader).
- Color OK, portadas completas, Archivos/Navegador visibles y vuelta a Inicio, arranque en frio OK, botones de volumen OK (pagina en el libro, volumen fuera), audio sin golpecitos, escritura atomica del historial/ajustes.
- Binario `tableta` (arranque/sesion/red/musica), barra y botones en C, control en `/run/tableta`, /dev restrictivo, doas, sin Python ni gcc en la tableta. Fuentes del lector 755/644.
- La tableta no compila nada; el camino `COMPILAR_EN_TABLETA` ya no existe.
- NO instalado a proposito: `lector-arranque` (C) en `/system` (necesita reinicio; reversa con `kernel/` y `revierte-arranque.sh`). Sin el, no hay vigilante de sesion.
- Instalado en `/system/etc/init/lector.rc` el bloque `on shutdown` (cierre limpio, `tablet/arranque/instala-limpieza.sh`; revertir con `sh instala-limpieza.sh revertir`).
- Cambios en Android para arrancar rapido (todos reversibles con `revertir` o los `.orig`): `acelera-arranque.sh` (sin rw-system.sh/twrp.sh de Phh), `instala-sepolicy.sh` (politica SELinux precompilada en /vendor), `tinit` (init propio etapa 0, `init=/system/bin/tinit` en boot.img; salvaguardas Vol- y /cache/tinit.try). Si algo no arranca: mantener Vol- al encender, o flashear `boot-nuevo-20261227.img` / `particiones-20261227/vendor.img`.

## Pendiente
1. Revision de Codex: HECHOS 6 (reservas de memoria y SHM comprobadas, `memo.h`), 7 (marcadores acotados), 8 (los timeouts de WiFi ya estaban acotados) y 10 (escrituras atomicas con fsync). NO hechos: 9 (LUT de grises/redibujos: sin medicion que lo justifique), ahorro de CPU/WiFi, `min_free_kbytes`/`read_ahead`, sueño de audio/.m4b, navegador con uid 61001 + xauth untrusted.
2. (hecho) Arranque medido: 28 s -> 5,2 s (cierre limpio + sin rw-system.sh + sepolicy precompilada + xrdb diferido; ver MEDIDAS.md). Falta medir bateria.
3. (hecho) Atajos convertidos en `exec` y `tablet/respaldo/` borrado tras dos arranques en frio buenos.
4. Usuario: carta GPL a Lenovo (version `TB-7305F_S100093_221227_ROW`), decidir `lector-arranque` en `/system`, cambiar clave de `emax` si quiere.

## Reglas de seguridad
Nada de binarios Lenovo/MediaTek ni boot.img en el repo; nunca los respaldos (`~/respaldos-tablet/`); sin claves ni redes en el repo (`.privado-redes.txt` local, git-ignored, lo usa `revisar.sh`).

Archivos utiles: `PLAN.md`, `lector-c/ESTADO.md`, `lector-c/DISENO-UI.md`, `CONTINUAR.md`.

## tinit etapa 1: Linux directo, SIN init de Android (activa desde 28-12-2026)
`tablet/init/tinit.c` es el PID 1 (boot.img con `init=/system/bin/tinit`). Con `/cache/tinit.modo` hace todo lo que hacia Android para este uso:
monta /proc /sys /dev (coldboot desde /sys/dev, fb en /dev/graphics, by-name), /vendor, /data, nvdata, protect; restaura una copia de las propiedades de Android
en /dev/__properties__ (`tablet/arranque/snapshot-props.sh`; los demonios bionic las leen sin property_service; `propset` cambia valores a mano);
gadget USB configfs + functionfs + `adbd` (solo con `/cache/tinit.adb`), WiFi (wmt_drv, wmt_loader con firmware timeout=1, wmt_launcher DESPUES del loader, 3 s, modulos WiFi, wlan_assistant),
fuelgauged y thermal, y lanza `lector-arranque.sh`. `tableta` reinicia/apaga con reboot(2) si no hay property_service. Lector a los ~4,3 s (Android recortado: 5,2 s); WiFi a ~11 s; sin init, ueventd, healthd ni zygote.
Instalar/quitar: `ADB=~/respaldos-tablet/adbt sh tablet/init/instala-tinit.sh activar [--adb-root]|desactivar` (hay que rehacer el snapshot si cambian las propiedades de Android).
Salvaguardas: Vol- al encender = Android; un arranque con tinit que no llega a 60 s de Xorg vivo deja `/cache/tinit.try` y el siguiente usa Android y borra `tinit.modo` (probado); el vigilante reinicia a los 150 s si no hay X, o no hay adb cuando `tinit.adb` esta activado (adb root sin autenticacion: solo con `instala-tinit.sh activar --adb-root`); 3 caidas del script = reinicio. Log en `/cache/tinit.log`.
Si la tablet queda colgada: boton de encendido 10-15 s (vuelve a Android sola). Reiniciar desde adb: `adb reboot` no funciona sin property_service; usar `tableta limpiar; sync; echo u > /proc/sysrq-trigger; echo b > /proc/sysrq-trigger`.
Probado: Reiniciar desde el lector (reboot(2), cierre limpio, sin fsck). Sin probar: Apagar (RB_POWER_OFF; no se puede volver a encender a distancia).
Cosas que NO hay en este modo: bateria en Android UI, MTP, servicios de Android (no hacen falta), cargador apagado (el cargado lo hace el kernel; fuelgauged corre).

## Sin X ni Android (produccion desde el 28-12-2026)
`lector-c` (`-DSOLO_FB`) dibuja en /dev/graphics/fb0 (0xAABBGGRR, PAN_DISPLAY) y lee /dev/input/tactil (evdev virtual de `botones`). Terminal (`term.c`, libvterm+pty), archivos (`archivos.c`) y web (w3m en la terminal) estan dentro del lector; no existen Xorg, IceWM, GTK, pcmanfm, badwolf ni KOReader.
Pruebas desde la PC: `pc/toque.sh X Y` / `X0 Y0 X1 Y1` (botones lee /run/tableta/toque), `pc/cap.sh nombre` (lee el fb por adb), SIGUSR1 -> /run/tableta/captura.png.
`tinit` arranca la sesion apenas monta /data (lector a ~1,65 s); props, USB y WiFi van en un hijo en paralelo. Perro guardian: `/run/tableta/vivo` (lo toca el lector cada segundo); 5 muestras de 15 s iguales = reinicio.
SSH: dropbear (puerto 22, solo clave `~/respaldos-tablet/ssh/tableta`, authorized_keys la sube desplegar.sh). `pc/tab.sh 'orden'`, `pc/desplegar-ssh.sh` (copia a Alpine y reinicio limpio; no toca entrar.sh/lector.sh/tinit/system: eso requiere adb).
Cerrar adb del todo: `sh tablet/init/instala-tinit.sh activar` SIN `--adb-root` (usa adb una ultima vez) -> luego solo SSH; para reabrir adb: `pc/tab.sh 'touch /cache/tinit.adb'` no llega (/cache no esta en Alpine): reinstalar tinit con adb o desde Android.
Sin probar: dedo real, Apagar, teclas fisicas de volumen en el lector.
