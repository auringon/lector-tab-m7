# Seguir desde otra PC

Notas de continuidad. La tableta ya tiene todo instalado; no hace falta reinstalar nada.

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
| Respaldar `/data/linux` por USB | `sh pc/respaldo.sh` (opcional `--sin-libros`) |
| Revisar antes de publicar | `sh revisar.sh` |

- El tono crema se aplica en el chip de pantalla: no sale en las capturas.
- `/tmp` de Alpine está en RAM: no guardar ahí archivos grandes.
- `revisar.sh` busca además los textos de `.privado-redes.txt` (uno por línea, no se sube). Crearlo en cada PC con los nombres de las redes WiFi propias.

## Pendiente

Requiere al usuario.

- [ ] Escuchar el sonido por el altavoz y con auriculares.
- [ ] Probar la suspensión sin cable y la vuelta con el botón de encendido.
- [ ] Probar los botones físicos de volumen.
- [ ] Probar la pantalla táctil con el dedo.
- [ ] Probar «Apagar» desde la interfaz.
- [ ] Conectar a una red WiFi nueva con clave y probar «Olvidar».
- [ ] Probar el armado y la instalación desde cero. [Instalación](README.md#instalación)

### Hecho el 29/12/2026

- Audio: temporizador Dormir de 0, 15, 30 o 45 min y soporte para `.m4b`.
- Lectura: precarga de página (cambio en 14–29 ms) y caché del índice EPUB (reapertura en 135 ms en la misma sesión de caché). La posición y los marcadores EPUB sobreviven a reinicios.
- Paquetes: «Actualizar lista» y «Actualizar todo», con la actualización de la lista y el plan de actualización probados.
- WiFi: acción «Olvidar» y nombres de red escapados.
- Respaldo: `pc/respaldo.sh` probado.
- Suspensión a `mem` activa por defecto. La marca `/run/tableta/no-suspender` la desactiva.

## Compilación y respaldo

`pc/compilar-arm.sh` compila todo en la PC con Alpine armv7, bubblewrap y qemu-user. Deja `SHA256SUMS` y `MANIFIESTO` en `~/respaldos-tablet/build-arm/`. `pc/desplegar.sh` copia los binarios y `reinicia.sh` los instala. Para una instalación nueva, `armar.sh` prepara también los paquetes de ejecución en la PC.

`pc/respaldo.sh` transmite `/data/linux` directo a la PC con adb root y verifica el archivo. Usá `sha256sum -c SHA256SUMS` dentro del directorio de la copia para repetir la verificación. El archivo es privado porque contiene la clave WiFi. [Alcance y opciones](README.md#respaldo-de-datalinux)

## Lo que no está en el repo

Los respaldos de las particiones originales de la tableta quedaron sólo en la PC original. Hacen falta para volver a Android o recuperarla si no arranca. Tienen identificadores únicos del equipo: copiarlos por USB, nunca publicarlos.

## Todo en C: binario `tableta` (28-12-2026)

El binario estático `tableta` prepara Alpine, inicia la sesión y maneja la red y el sonido. `lector.sh`, `entrar.sh`, `red.sh` y `musica.sh` son atajos al binario. `lector-c` se inicia en forma directa y dibuja en el framebuffer. La terminal, los archivos y w3m están integrados al lector. `paquetes.sh` ejecuta las operaciones de apk solicitadas desde la interfaz.

`arranque/lector-arranque.c` compila y su instalación en `/system` sigue pendiente. La instalación documentada usa `lector-arranque.sh`.

## Limpieza (fase 5, 28-12-2026)

- Repo: se borró el modo GPU (scripts, parches y pruebas de `gpu/`, quedan en git: ver `gpu/LEEME.md`, último commit que los contiene `19be123`), `traer.sh` y capturas viejas. Los atajos son `exec` al binario `tableta`.
- Tableta: `apk del gcc musl-dev linux-headers` (10 paquetes), `/usr/lib/firefox-esr` (resto de Firefox), locales salvo es/en, `/root/inc`. De 347 a 337 paquetes y ~148 MB libres (`/`: 6 627 488 → 6 476 132 KB usados). Respaldo de la lista: `~/respaldos-tablet/apk-antes-limpieza.txt` y `world-antes-limpieza`.

## Seguridad y control (28-12-2026)
- Archivos de control entre procesos (pedido, abrir, ir, directo, pan, dormido, sonando, musica.*): `/run/tableta` (tmpfs propio, root 0700, noexec).
  Lo monta `preparar()` (t_arranque.c) y lo verifica `dir_control()`; wpa/udhcpc siguen usando `/run` normal.
- /dev del chroot: solo null/zero/full/random/urandom/tty/ptmx son 0666; fb0, input, snd, rtc0, mtk_disp_mgr 0600 root (sin mali/ion).
- doas: `permit persist :wheel as root` (pide clave). La clave se guarda fuera del repo (PC, modo 600). Acceso root de emergencia: `adb root`/`adb shell`.
- La sesión rota logs mayores de 256 KiB, vigila dropbear y cierra w3m o less si falta memoria. Si caen los botones o el lector sale tres veces seguidas antes de los 20 segundos, falla la sesión. [Recuperación](tablet/LEEME.md)
- Marcas de tiempo `T <ms> etapa ram=` en /data/linux/lector.txt.
