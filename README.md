# Lector Linux para Lenovo Tab M7 (TB-7305F)

Convierte la tableta en un lector: al encender abre Linux directo, sin interfaz de Android. Es Alpine Linux armv7 con KOReader, un fork de SimpleUI y pantallas propias de WiFi, música, paquetes y brillo. Todo en blanco y negro con un tono crema.

## Cómo está armado

El kernel, `init` y los drivers (`/vendor`) son los de fábrica: el chip MT8321 no tiene soporte libre completo. `init` arranca un único servicio, `lector`, que detiene lo que sobra y abre Alpine en `/data/linux/alpine`. No queda ninguna app ni pantalla de Android.

| Carpeta | Contenido |
|---|---|
| `tablet/` | Sesión, botones, WiFi, sonido, paquetes y tono de pantalla |
| `tablet/tableta.koplugin/` | Pantallas de WiFi, Música y Paquetes para KOReader |
| `tablet/escritorio/` | IceWM, PCManFM, teclado y la barra común |
| `tablet/arranque/` | Servicio de arranque y limpieza de `/system` |
| `simpleui.koplugin/` | Fork de SimpleUI 3.2.0 |
| `gpu/` | Archivo historico: notas del modo GPU descartado (`gpu/LEEME.md`, scripts borrados, siguen en git) y prueba del decodificador OMX (`gpu/omx/`). No se instala |
| `pc/` | Compilar en la PC (`compilar-arm.sh`), desplegar, capturar pantalla y ejecutar órdenes por adb (variable `ADB`); las herramientas de PC estan en Rust (`pc/rs`) |

## Terminal y paquetes

- Botón **Terminal** en el inicio y en el menú (xterm + bash, con teclado en pantalla).
- `pk buscar|instalar|quitar|actualizar|lista|info` instala paquetes de Alpine sin recordar `apk`.

## Navegador

**Badwolf** (WebKitGTK, botón *Internet*): pestañas, barra de URL y botones grandes, apto para tocar. Sin Firefox ni YouTube: la tableta no decodifica video por hardware y no alcanza para reproducirlo.

- **Seguridad:** Badwolf corre como el usuario sin privilegios `navegador` (uid 1001, sin wheel/doas/input/video/audio; solo el grupo `aid_inet` 3003 que Android exige para tener red), con `setpriv --nnp`, perfil y cookies en `/home/navegador` (0700) y `XDG_RUNTIME_DIR` en `/home/navegador/.run`. El sandbox propio de WebKit sigue apagado (bwrap no funciona en el kernel 4.9), así que el aislamiento es el usuario. Acceso a X con `xhost +si:localuser:navegador`; el servidor X no tiene control de acceso global.
- JavaScript viene **apagado** en cada pestaña (es una opción de privacidad de Badwolf); se activa con el botón **JS** a la izquierda de la barra de URL.
- No hay sandbox (`bwrap` no funciona en este kernel) ni GL (no hay DRI3): `tablet/ventana.sh` lo lanza con `WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1` y `WEBKIT_DISABLE_COMPOSITING_MODE=1`.
- Consumo medido (RAM usada del sistema, base 121 MB con KOReader+Xorg+IceWM): página en blanco +40 MB, Wikipedia con JS +72 MB, lanacion.com.ar con JS +200 MB.
- Sitios con video pueden cerrar el proceso web ("Crashed"); recargar la pestaña lo recupera.

## Botones

- **Encendido:** apaga o prende la pantalla. Con batería, además suspende el equipo, salvo que haya música sonando.
- **Volumen + y − juntos, 3 segundos:** reinicia.
- Sin uso, se duerme a los 10 minutos.

## Instalación

Hace falta el bootloader desbloqueado (borra los datos) y un sistema con `adb root`; se usó una imagen genérica de phh-treble. **Antes de empezar, respaldá todas las particiones.**

1. `./armar.sh` en Linux o WSL: baja Alpine y KOReader, y verifica sus sha256.
2. Copiar el contenido de `armado/` a `/data/linux/`.
3. Si `armar.sh` avisó que faltan paquetes, correr en la tableta la orden `apk add` que muestra.
4. `pc/desplegar.sh`: copia los archivos, compila lo necesario y abre el lector.
5. `sh /data/linux/n/instala-arranque.sh`: deja el lector como único inicio.

Si falla más de tres veces seguidas al arrancar, no abre el lector y deja adb activo para repararlo.

### Quitar lo que sobra de Android (opcional)

`dependencias.c` (C, precompilado en la PC: `build-arm/dependencias`, lo copia `desplegar.sh` a `/root` de Alpine) calcula en la tableta qué archivos de `/system` no se usan, y `aparta.sh` los mueve sin borrarlos:

```sh
sh /data/linux/entrar.sh '/root/dependencias /proc/1/root > /tmp/borrar.txt'
sh /data/linux/n/arranque/aparta.sh /data/linux/alpine/tmp/borrar.txt
# reiniciar y probar todo; si algo falla: aparta.sh volver
sh /data/linux/n/arranque/aparta.sh borrar   # definitivo
```

En la tableta de referencia `/system` pasó de 362 MB a 72 MB.

## Estado

- Probado en una sola tableta: arranque, WiFi, música, navegador (Badwolf), archivos, brillo y reinicio.
- `armar.sh` y la instalación desde cero no se probaron de punta a punta.
- Falta probar la suspensión con batería, los auriculares y los botones de volumen.
- Sin aceleración gráfica: la GPU Mali-400 sólo tiene driver para Android; el modo GPU se probó y se descartó (`gpu/LEEME.md`).

## Compartir: qué funciona y qué se descartó

**Funciona:** arranque directo al lector, WiFi, música, navegador Badwolf, archivos, brillo, reinicio por botones. `/system` pasó de 362 MB a 72 MB.

**Descartado, con números:**

- **GPU (Mali-400, modo libhybris + cage):** funcionaba, pero en reposo cage + composer gastaban ~22 % de un núcleo, no convivía con `botones` (apagado de pantalla) y exige el init de Android. Ver `gpu/LEEME.md`.
- **Decodificador de video de MediaTek (OMX):** decodifica H.264 sólo hasta ~928x522 y no mejora al decodificador por software; por eso se quitó YouTube.
- **Kernel propio:** no hay fuente verificada y el ahorro estimado es ~20-50 MB de 975 MB (2-5 %, estimación, no medición). Se recomienda reempaquetar el `boot.img` con el mismo kernel (`kernel/LEEME.md`, `KERNEL.md`). **El `boot.img` no se publica** (kernel GPLv2 sin fuente nuestra; sin probar).

**Instalar desde cero:** ver *Instalación* (respaldar todas las particiones antes). **Restaurar:** `fastboot flash boot boot-ANTES.img` (o `dd` con adb root); si no arranca, modo BROM con mtkclient (`kernel/LEEME.md`).

**Binarios:** en *Releases* están `botones`, `papel`, `barra` y `novt.so` (compilados de `tablet/*.c` en la PC con `pc/compilar-arm.sh` (gcc/musl armhf de Alpine v3.25 bajo qemu-user); sha256 en el Release). Sirven sólo en Alpine armv7 musl.

## Licencia

AGPL-3.0 (`LICENSE`), salvo `simpleui.koplugin/`, que es GPL-3.0. Ver `CREDITOS.md`.

## Compilar (todo en la PC)

La tableta **no compila nada**: `pc/compilar-arm.sh` arma en la PC un rootfs Alpine armv7 v3.25 (el mismo `minirootfs` de `armar.sh`, sha256 fijado) en `~/respaldos-tablet/alpine-armv7-build/`, lo ejecuta con `bwrap` (sin root) + `qemu-user`, instala los `-dev` y compila `tableta`, `botones`, `papel`, `barra`, `novt.so`, `lector-arranque`, `dependencias` y `lector-c` con el mismo gcc, musl y librerías (mismas versiones) que la tableta. Salida: `~/respaldos-tablet/build-arm/` con `SHA256SUMS` y `MANIFIESTO` (commit, versiones, tiempos); los binarios no se suben al repo. `pc/desplegar.sh` la llama sola y copia los binarios con `adb push`; `reinicia.sh` verifica el sha256 y los instala, sin invocar gcc. Camino de respaldo: `COMPILAR_EN_TABLETA=1 sh pc/desplegar.sh` (necesita `gcc`, `musl-dev`, `linux-headers` en la tableta y `tablet/cabeceras.sh`).
Con esto `gcc`, `musl-dev` y `linux-headers` (~95 MB) ya no hacen falta para `reinicia.sh`, `armar.sh` ni `dependencias`; se pueden quitar de la tableta y de `paquetes.txt` cuando `lector-c/probar.sh` tambien compile en la PC.
