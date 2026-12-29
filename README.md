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

1. En Linux, ejecutá `sh armar.sh` como usuario normal. Requiere las herramientas de [compilación](#compilar-todo-en-la-pc), incluido `qemu-arm` registrado en `binfmt_misc`. Verifica el minirootfs, compila en la PC e instala los paquetes de ejecución en `armado/alpine` con bubblewrap. Usá el árbol solo si el script termina con éxito.
2. Con Android iniciado y adb root, transferí el árbol a un `/data/linux` nuevo. Desde Bash en la PC, con GNU tar:

   ```bash
   set -o pipefail
   "${ADB:-adb}" shell -T 'mkdir /data/linux' &&
     tar -C armado --exclude=./.armado-lector --owner=0 --group=0 -cf - . |
       "${ADB:-adb}" shell -T 'tar -xpf - -C /data/linux'
   ```

3. Creá el directorio de trabajo que usa w3m. Si querés SSH, ejecutá `sh pc/ssh-clave.sh` en la PC, creá `/data/linux/alpine/root/.ssh` con modo 700 y copiá `~/respaldos-tablet/ssh/tableta.pub` ahí como `authorized_keys` con modo 600. Dropbear se abre al iniciar la sesión si encuentra esa clave.

   ```bash
   "${ADB:-adb}" shell -T 'set -e; d=/data/linux/alpine/home/navegador; mkdir -p "$d"; chown 1001:1001 "$d"; chmod 700 "$d"'
   ```

4. Instalá el servicio desde Android con `"${ADB:-adb}" shell sh /data/linux/n/instala-arranque.sh`. Para el arranque directo, con Android todavía iniciado, ejecutá `sh tablet/init/instala-tinit.sh activar` en la PC para guardar las propiedades e instalar el PID 1. El arranque directo requiere un boot con `init=/system/bin/tinit` en la cmdline. [Guía del boot](kernel/LEEME.md)
5. Al arrancar, configurá el WiFi desde el lector. La biblioteca usa `/data/media/0/Libros`, montado en `/root/libros` dentro de Alpine. Para desarrollar con adb en modo directo, `activar --adb-root` habilita adb de root por USB sin autenticación.

### Respaldo de /data/linux

Con adb root disponible, ejecutá en la PC `sh pc/respaldo.sh`. Requiere Android platform-tools con `adb shell -T`, GNU tar y `sha256sum`. Usa `${ADB:-adb}` y guarda cada copia en su propio directorio bajo `~/respaldos-tablet/`. Podés elegir otra ubicación con `--destino DIRECTORIO`. El archivo `linux.tar.gz` contiene la clave WiFi, tiene modo 600 y se publica con `SHA256SUMS` tras verificar ambos en la PC.

Con el lector iniciado, el respaldo incluye los libros montados en `/root/libros`. Pasá `--sin-libros` para omitirlos. Si el enlace con `/data/media/0/Libros` todavía no está montado, los libros de esa carpeta quedan fuera de `/data/linux`. Se conserva el directorio de cada montaje temporal de Alpine y se omite su contenido. Dejá el lector en reposo y evitá actualizar paquetes o copiar libros durante el respaldo.

Desde el directorio del respaldo, volvé a verificarlo con `sha256sum -c SHA256SUMS` y listá su contenido con `tar -tzf linux.tar.gz`. Conservá en privado tanto el respaldo como su suma.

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
