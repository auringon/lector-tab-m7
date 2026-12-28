# Lector Linux para Lenovo Tab M7 (TB-7305F)

Convierte la tableta en un lector: al encender abre Linux directo, sin Android ni servidor X. Es Alpine Linux armv7 (musl) y un lector nativo en C (`lector-c`: MuPDF + FreeType) que dibuja directo en el framebuffer, con biblioteca, historial, audiolibros y música, WiFi, brillo, y una terminal, un explorador de archivos y un navegador de texto propios. Todo en tono papel.

## Cómo está armado

- **`tinit`** (`tablet/init/`): un `init` propio en C (PID 1) que reemplaza al de Android. Monta lo mínimo, restaura el estado que necesitan los daemons cerrados de MediaTek y lanza el lector en ~1,6 s desde que arranca el kernel; el WiFi se prepara en paralelo (~8 s). Respaldo: con Vol− apretado arranca Android; si el arranque con `tinit` no llega a 60 s con el lector vivo, el siguiente arranque usa Android una vez; un perro guardián reinicia si el lector se cuelga.
- **Lector** (`lector-c/`): UI propia sobre el framebuffer y el evdev táctil. Terminal con libvterm + pty, archivos y web (w3m dentro de la terminal) incluidos; no hay Xorg, IceWM, GTK ni KOReader.
- **Procesos que quedan de Android** (binarios cerrados de MediaTek, ~11 MB): `wmt_launcher`, `wlan_assistant`, `fuelgauged`, `thermal` y, solo con adb activado, `adbd`.
- **SSH por WiFi** (dropbear, solo con clave): `pc/ssh-clave.sh`, `pc/tab.sh 'orden'`, `pc/desplegar-ssh.sh`.

| Carpeta | Contenido |
|---|---|
| `tablet/` | Sesión (`t_sesion.c`), botones y táctil (`botones.c`), WiFi, sonido, paquetes, tono de pantalla |
| `tablet/init/` | `tinit` (PID 1) e instalador |
| `tablet/arranque/` | Servicio de arranque, limpieza de `/system`, sepolicy |
| `lector-c/` | El lector (`src/`), tipografías (`fuentes/`) y diseño |
| `pc/` | Compilar en la PC (`compilar-arm.sh`), desplegar (adb o SSH), capturar pantalla, tocar la pantalla de forma sintética |
| `gpu/`, `kernel/` | Notas históricas: modo GPU descartado, kernel |

## Terminal, archivos y web

- **Terminal**: emulador libvterm, 60×32, historial arrastrando, teclado en pantalla con Esc/Tab/Ctrl/^C/flechas y símbolos. Es una shell de root (como `ssh`).
- **Archivos**: carpetas, abrir libros en el lector, audio en Música, el resto con `less`, borrar con confirmación, "terminal aquí".
- **Web**: `w3m` (navegador de texto, ~7 MB) dentro de la terminal, como el usuario sin privilegios `navegador` (uid 1001, solo el grupo de red `aid_inet`, sin nuevos privilegios). Sin JavaScript ni imágenes; sin video.
- `pk buscar|instalar|quitar|actualizar|lista|info` instala paquetes de Alpine.

## Botones

- **Encendido:** apaga o prende la pantalla. Con batería, además suspende el equipo, salvo que haya música sonando.
- **Volumen + y − juntos, 3 segundos:** reinicia. Volumen: música o pasar página.
- Sin uso, se duerme a los 10 minutos.

## Instalación

Hace falta el bootloader desbloqueado (borra los datos) y un sistema con `adb root`; se usó una imagen genérica de phh-treble. **Antes de empezar, respaldá todas las particiones.**

1. `./armar.sh` en Linux: baja Alpine y verifica su sha256; compila en la PC.
2. Copiar `armado/` a `/data/linux/` y correr en la tableta la orden `apk add` de `paquetes.txt`.
3. `pc/ssh-clave.sh` y `pc/desplegar.sh`: copia los archivos y reinicia.
4. `sh /data/linux/n/instala-arranque.sh` y `ADB=... sh tablet/init/instala-tinit.sh activar`: dejan `tinit` y el lector como único inicio. (`activar --adb-root` deja adb de root sin clave: solo para desarrollar.)

### Quitar lo que sobra de Android (opcional)

`dependencias.c` calcula qué archivos de `/system` no se usan y `aparta.sh` los mueve sin borrarlos (ver `tablet/arranque/`). En la tableta de referencia `/system` pasó de 362 MB a 72 MB. **Android se conserva como respaldo de arranque**, no lo borres del todo.

## Medidas

Ver `MEDIDAS.md`: lector a la vista a ~1,6 s del arranque del kernel (era 28 s con Android + KOReader), ~34 MB de RSS en total, 0,09 % de CPU en reposo, ~870 MB libres.

## Estado

- Probado en una sola tableta: arranque, WiFi, SSH, música, terminal, archivos, web (w3m), brillo, reinicio, perro guardián.
- Sin probar con dedo real: el táctil se probó con toques sintéticos (`pc/toque.sh`). Sin probar: Apagar, teclas físicas de volumen en el lector.
- Sin aceleración gráfica: la GPU Mali-400 sólo tiene driver para Android; el modo GPU se descartó (`gpu/LEEME.md`).
- Kernel propio: descartado. Con el kernel de fábrica `tinit` arranca a los ~0,9 s; recompilarlo no ahorra nada medible y un kernel que no arranca no se puede recuperar a distancia (`KERNEL.md`). **El `boot.img` no se publica.**

## Licencia

AGPL-3.0 (`LICENSE`). Ver `CREDITOS.md`.

## Compilar (todo en la PC)

La tableta **no compila nada**: `pc/compilar-arm.sh` arma en la PC un rootfs Alpine armv7 v3.25 en `~/respaldos-tablet/alpine-armv7-build/`, lo ejecuta con `bwrap` (sin root) + `qemu-user`, instala los `-dev` y compila `tableta`, `botones`, `papel`, `lector-arranque`, `dependencias` y `lector-c` con el mismo gcc, musl y librerías que la tableta. Salida: `~/respaldos-tablet/build-arm/` con `SHA256SUMS` y `MANIFIESTO`; los binarios no se suben al repo. `pc/desplegar.sh` (adb) y `pc/desplegar-ssh.sh` (WiFi) la llaman solas.
