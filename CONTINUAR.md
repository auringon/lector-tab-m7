# Seguir desde otra PC

Estado al 27-12-2026. La tableta ya tiene todo instalado; no hace falta reinstalar nada.

## Preparar la PC

1. Instalar Git, Rust (`cargo`, para las herramientas de `pc/rs`), `bwrap` y `qemu-user` (para `pc/compilar-arm.sh`) y `adb` (Android platform-tools). No hace falta Python.
2. `git clone https://github.com/auringon/lector-tab-m7`
3. Conectar la tableta por USB y correr `adb wait-for-device; adb root; adb devices`.

Si `adb` no está en el PATH: `export ADB=/ruta/a/adb`. En Git Bash, para usar `adb` a mano: `export MSYS_NO_PATHCONV=1`.

## Trabajar

Este repo es la fuente (`traer.sh` se borró: copiaba desde una carpeta de la PC original y pisaba cambios).

| Para | Orden |
|---|---|
| Subir cambios a la tableta y relanzar el lector | `sh pc/desplegar.sh` |
| Capturar la pantalla en `capturas/` | `sh pc/cap.sh nombre` |
| Ejecutar una orden dentro de Alpine | `adb shell "sh /data/linux/entrar.sh 'orden'"` |
| Simular un toque (pantalla de 600x1024) | `adb shell "sh /data/linux/n/toque.sh X Y"` |
| Revisar antes de publicar | `sh revisar.sh` |

- El tono crema se aplica en el chip de pantalla: no sale en las capturas.
- `/tmp` de Alpine está en RAM: no guardar ahí archivos grandes.
- `revisar.sh` busca además los textos de `.privado-redes.txt` (uno por línea, no se sube). Crearlo en cada PC con los nombres de las redes WiFi propias.

## Pendiente

- [ ] Escuchar el sonido por el altavoz y con auriculares.
- [ ] Suspensión real sin cable y vuelta con el botón de encendido.
- [ ] Botones físicos de volumen (simulados funcionan).
- [ ] Conectar a otra red con clave y "Olvidar" una red.
- [ ] Paquetes: "Actualizar lista" y "Actualizar todo".
- [ ] Apagar desde la interfaz.
- [ ] Rehacer el respaldo completo de `/data/linux` (el último es anterior a Música y Paquetes). Mandarlo directo a la PC, no a `/tmp`. Contiene la clave WiFi: no subirlo.
- [ ] `armar.sh` y la instalación desde cero.

## Recortes (27-12-2026)

- Navegador: Badwolf (WebKitGTK). Se quitaron Firefox, YouTube (`yt`, yt-dlp), NetSurf y el modo GPU; ver README.
- Seguridad del navegador: Badwolf corre como `navegador` (uid 1001, grupo `aid_inet`, `setpriv --nnp`), definido en `usuarios.sh` y lanzado en `ventana.sh`; sin sandbox de WebKit por el kernel 4.9.
- Se quitaron también git, perl, neovim, nmap, zsh y demás herramientas de consola; queda lo que figura en `paquetes.txt`.
- Compilacion (27-12-2026, tarde): TODO se compila en la PC (`pc/compilar-arm.sh`: rootfs Alpine armv7 + bwrap sin root + qemu-user; salida en `~/respaldos-tablet/build-arm/` con `SHA256SUMS` y `MANIFIESTO`). `pc/desplegar.sh` copia los binarios y `reinicia.sh` los instala sin invocar gcc; `COMPILAR_EN_TABLETA=1` mantiene el camino viejo (usa `tablet/cabeceras.sh`). `gcc`, `musl-dev` y `linux-headers` (~95 MB) ya no hacen falta en la tableta ni en `paquetes.txt`; se desinstalaron de la tableta el 28-12-2026 (fase 5). La tableta no lleva Python.
- `/opt/glibc` **no** se puede borrar: es el cargador que usa el `luajit` de KOReader.

## Lo que no está en el repo

Los respaldos de las particiones originales de la tableta quedaron sólo en la PC original. Hacen falta para volver a Android o recuperarla si no arranca. Tienen identificadores únicos del equipo: copiarlos por USB, nunca publicarlos.

## Todo en C: binario `tableta` (28-12-2026)

Lo que corre en la tableta pasa de scripts sh a un solo binario estatico `tableta` (`tablet/tableta.c` + `t_*.c`, se compila en la PC con `pc/compilar-arm.sh` y `reinicia.sh` lo instala; no se sube el binario). Subcomandos: `arranque` y `entrar` (lado Android: paradas de servicios por el socket de propiedades, montajes, `/dev`, WiFi en paralelo), `sesion` (Xorg, botones, IceWM, KOReader, sin sondeo de 1 s), `red`/`red-evento`, `sonido` (ioctl ALSA, sin amixer), `musica` y `musica-demonio` (posiciones de mpv, sin Lua).
Los scripts viejos quedan como respaldo (`tablet/respaldo/`, `sesion.sh`, `abrir-lector.sh`, `sonido.sh`, `musica-mpv.lua`, `red-evento.sh`) hasta probar un arranque en frio; `lector.sh`, `entrar.sh`, `red.sh` y `musica.sh` son atajos de 3 lineas que usan el binario y, si falta o falla antes de abrir la sesion, el script viejo.
`arranque/lector-arranque.c` (reemplazo de `/system/bin/lector-arranque.sh`) esta escrito y compila, pero NO instalado: `instala-arranque-c.sh` / `revierte-arranque.sh`.
Falta: `ventana.sh`/`abrir.sh`/`paquetes.sh` (otro frente) y probar un reinicio completo.

## Limpieza (fase 5, 28-12-2026)

- Repo: se borró el modo GPU (scripts, parches y pruebas de `gpu/`, quedan en git: ver `gpu/LEEME.md`, último commit que los contiene `19be123`), `traer.sh` y capturas viejas. Se conservan los atajos y los `tablet/respaldo/*-viejo.sh` hasta probar un arranque en frío con el binario `tableta`.
- Tableta: `apk del gcc musl-dev linux-headers` (10 paquetes), `/usr/lib/firefox-esr` (resto de Firefox), locales salvo es/en, `/root/inc`. De 347 a 337 paquetes y ~148 MB libres (`/`: 6 627 488 → 6 476 132 KB usados). Respaldo de la lista: `~/respaldos-tablet/apk-antes-limpieza.txt` y `world-antes-limpieza`.
- No se tocó: `/opt/glibc` (cargador del luajit de KOReader), mesa/llvm (los exigen xorg-server, mpv y webkit2gtk), DejaVu/Inter, `/root/libros` (5,3 GB de libros).

## Seguridad y control (28-12-2026)
- Archivos de control entre procesos (pedido, abrir, ir, directo, pan, dormido, sonando, musica.*): `/run/tableta` (tmpfs propio, root 0700, noexec).
  Lo monta `preparar()` (t_arranque.c) y lo verifica `dir_control()`; wpa/udhcpc siguen usando `/run` normal. Se despliegan juntos `tableta`, `botones`, `novt.so`, `barra`, `lector-c`.
- /dev del chroot: solo null/zero/full/random/urandom/tty/ptmx son 0666; fb0, input, snd, rtc0, mtk_disp_mgr 0600 root (sin mali/ion).
- doas: `permit persist :wheel as root` (pide clave). La clave de emax NO esta en el repo: `~/respaldos-tablet/emax-clave-tableta.txt` (PC, modo 600). Acceso root de emergencia: `adb root`/`adb shell`.
- earlyoom `-m 8,4 -s 100,100` prefiere solo badwolf/WebKit; `/tmp` del chroot tmpfs 128 MiB nosuid,nodev.
- Sesion (t_sesion.c): rota logs >256 KiB cada 30 s, relanza earlyoom; si mueren Xorg o botones la sesion termina como "falla" (lo relanza lector-arranque).
- `/root/.usar-lector-c` activa lector-c (sin la marca arranca KOReader). Si lector-c termina tres veces seguidas antes de cumplir 20 s por intento, la sesion ignora la marca y abre KOReader. La proxima sesion vuelve a intentar lector-c. Ver [recuperacion](tablet/LEEME.md).
- Marcas de tiempo `T <ms> etapa ram=` en /data/linux/lector.txt.
