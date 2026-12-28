# Lector Linux para Lenovo Tab M7 (TB-7305F)

Convierte la tableta en un lector: al encender abre Linux directo, sin Android ni servidor X. Es Alpine Linux armv7 (musl) y un lector nativo en C (`lector-c`: MuPDF + FreeType) que dibuja directo en el framebuffer, con biblioteca, historial, audiolibros y música, WiFi, brillo, y una terminal, un explorador de archivos y un navegador de texto (w3m). Todo en tono papel.

## Cómo está armado

- **`tinit`** (`tablet/init/`): un `init` propio en C (PID 1) que reemplaza al de Android. Monta lo mínimo, restaura el estado que necesitan los daemons cerrados de MediaTek y lanza el lector en ~1,65 s desde que arranca el kernel; el WiFi se prepara en paralelo (~7 s). Respaldo: con Vol− apretado arranca Android; si queda la marca de intento pendiente, el siguiente arranque sin Vol− desactiva el modo directo (ver `tablet/LEEME.md`); un perro guardián reinicia si el lector se cuelga.
- **Lector** (`lector-c/`): UI propia sobre el framebuffer y el evdev táctil. Terminal con libvterm + pty, archivos y web (w3m dentro de la terminal) incluidos.
- **Procesos que quedan de Android** en modo directo: `wmt_launcher`, `fuelgauged` y, solo con adb activado, `adbd`.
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
- **Archivos**: carpetas, abrir libros compatibles de la biblioteca en el lector, ir a Música o Audiolibros desde un archivo de audio, el resto con `less`, borrar con confirmación, "terminal aquí".
- **Web**: `w3m` (navegador de texto, ~7 MB) dentro de la terminal, como el usuario sin privilegios `navegador` (uid/gid 1001, grupo suplementario `aid_inet`). Sin JavaScript ni imágenes; sin video.
- `pk buscar|instalar|quitar|actualizar|lista|info` instala paquetes de Alpine.

## Botones

- **Encendido:** apaga o prende la pantalla. Con batería, además suspende el equipo, salvo que haya música sonando.
- **Volumen + y − juntos, 3 segundos:** reinicia. Volumen: música o pasar página.
- Sin uso, apaga la pantalla a los 10 minutos por defecto.

## Instalación

Hace falta el bootloader desbloqueado (borra los datos) y un sistema con `adb root`; se usó una imagen genérica de phh-treble. **Antes de empezar, respaldá todas las particiones.**

1. `sh armar.sh` en Linux: baja Alpine y verifica su sha256; compila en la PC.
2. Copiar el contenido de `armado/` a `/data/linux/`. Con `qemu-arm-static`, `armar.sh` instala los paquetes mediante `chroot` (requiere permisos para ello). Si falta, ejecutar desde `/data/linux` en la tableta la orden que imprime el script.
3. `pc/ssh-clave.sh` y `sh pc/desplegar.sh` en la PC: instalan la clave y relanzan la sesión (con `tinit`, reinician la tableta).
4. En la tableta, `sh /data/linux/n/instala-arranque.sh` instala el servicio. Con Android iniciado y adb root, ejecutar en la PC `sh tablet/init/instala-tinit.sh activar` para guardar las propiedades e instalar el PID 1. El arranque directo requiere además que el boot propio incluya `init=/system/bin/tinit` en la cmdline (ver `kernel/LEEME.md`). (`activar --adb-root` deja adb de root sin clave: solo para desarrollar.)

### Quitar lo que sobra de Android (opcional)

`dependencias.c` lista candidatos de `/system` y `aparta.sh LISTA` los mueve a `/system/_fuera` (ver `tablet/arranque/`). El traslado dentro de la misma partición no libera espacio. Conservá una copia recuperable de `/system` para el arranque de respaldo.

## Medidas

Ver `MEDIDAS.md`: las últimas cifras registradas son 1,65 s hasta lanzar el lector desde el arranque del kernel, 7,0 s hasta conectar WiFi, 26 MB de RSS total, 0,05 % de CPU en reposo y 886 MB de memoria disponible (`MemAvailable`).

## Estado

- Probado en una sola tableta: arranque, WiFi, SSH, música, terminal, archivos, web (w3m), brillo, reinicio, perro guardián.
- Sin probar con dedo real: el táctil se probó con toques sintéticos (`pc/toque.sh`). Sin probar: Apagar, teclas físicas de volumen en el lector.
- Sin aceleración gráfica: la GPU Mali-400 sólo tiene driver para Android; el modo GPU se descartó (`gpu/LEEME.md`).
- Kernel propio: descartado. Con el kernel de fábrica `tinit` arranca a los ~0,9 s; no se midió el ahorro de recompilarlo y un kernel que no arranca no se puede recuperar a distancia (`KERNEL.md`). **El `boot.img` no se publica.**

## Licencia

AGPL-3.0 (`LICENSE`). Ver `CREDITOS.md`.

## Compilar (todo en la PC)

La tableta **no compila nada**: `pc/compilar-arm.sh` arma en la PC un rootfs Alpine armv7 v3.25 en `~/respaldos-tablet/alpine-armv7-build/`, lo ejecuta con `bwrap` (sin root) + `qemu-user`, instala los `-dev` y compila `tableta`, `botones`, `papel`, `lector-arranque`, `dependencias` y `lector-c` para el ABI armv7 hard-float de Alpine. Salida: `~/respaldos-tablet/build-arm/` con `SHA256SUMS` y `MANIFIESTO`; los binarios no se suben al repo. `pc/desplegar.sh` (adb) y `pc/desplegar-ssh.sh` (WiFi) la llaman solas.
