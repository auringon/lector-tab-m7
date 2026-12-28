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

## tinit etapa 1 (EXPERIMENTAL, apagada por defecto)
`tablet/init/tinit.c`: con el archivo `/cache/tinit.modo` arranca Linux directo (sin init de Android): monta /dev, particiones, modulos WiFi, gadget USB/adb y lanza `lector-arranque.sh`. Sin ese archivo cede a `/init` de Android.
Hecho: coldboot de /dev, montajes, wmt_loader/launcher/wlan_assistant, chroot + Xorg. Pendiente: el gadget USB no se enlaza (`UDC: No such device`), asi que sin adb; /dev/graphics/fb0 recien corregido y sin verificar.
adb solo con el marcador `/cache/tinit.adb` (root sin autenticacion, como el Android actual); sin adb el vigilante vuelve a Android. Salvaguardas: una etapa 1 fallida deja `/cache/tinit.try` y el siguiente arranque usa Android y borra `tinit.modo`; Vol- al encender fuerza Android; vigilante reinicia a los 150 s si no hay X o canal. Log en `/cache/tinit.log`.
Si la tablet queda sin responder en este modo: mantener el boton de encendido 10-15 s (vuelve a Android solo).

Resultado de la primera prueba real de la etapa 1 (28-12-2026): /dev, montajes y chroot+Xorg+lector arrancaron (pantalla ok). Dos bloqueos que exigen el servicio de propiedades de Android: `wmt_loader` no termina (se cortó a los 30 s, WiFi inutilizable) y el gadget USB no se enlaza (`UDC: No such device`), asi que sin adb ni WiFi. Resolverlos implica emular property_service (areas /dev/__properties__ + socket) para los demonios bionic; no se hizo. Decision: la etapa 1 queda como experimento apagado; el arranque de produccion sigue siendo Android recortado (5,2 s). Para volver a probar: `echo 1 > /cache/tinit.modo` y `touch /cache/tinit.adb` (sin acceso fisico a la tablet NO hacerlo).
