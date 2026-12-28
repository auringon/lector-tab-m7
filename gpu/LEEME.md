# GPU Mali-400 desde Alpine (musl) con libhybris

> **DESCONTINUADO (27-12-2026).** La tableta ya no tiene el stack GPU instalado (`/opt/hybris`, `/opt/mali`, `/opt/wlr`,
> `/data/linux/hal-libs`, binds de `/vendor` y `/system`, cage, XWayland, elogind): el modo funcionaba, pero no rendia mas que
> Xorg+fbdev con KOReader y solo costaba RAM y espacio. El codigo queda aqui como referencia; los scripts de arranque de la
> tableta estan en `gpu/tablet/` (antes `tablet/gpu/`) y `tablet/lector.sh` ya no los llama. Para reactivarlo hay que
> reconstruir todo desde estos scripts y volver a poner el bloque `modo-gpu` en `lector.sh`.

**Resultado (27-12-2026): funciona.** Un programa EGL/GLES2 corriendo en Alpine (musl, armv7) carga el driver Mali de Android
mediante libhybris y dibuja con la GPU: `GL_RENDERER=Mali-400 MP`, `GL_VERSION=OpenGL ES 2.0`, pixel leído correcto.
Falta todavía un compositor (wlroots/cage sobre hwcomposer) para ver algo en pantalla; hoy sólo se dibuja fuera de pantalla.

## Piezas
| Archivo | Para qué |
|---|---|
| `construir-hybris.sh` | Arma en la PC (como root) un chroot Alpine armv7 con qemu y las herramientas de compilación |
| `bajar-fuentes.sh` | Sin root: baja libhybris, cabeceras `halium-9.0` y los scripts de brtwrs fijados por SHA y aplica `libhybris-musl.diff` |
| `iterar.sh` | Compila libhybris en ese chroot: `pkexec sh gpu/iterar.sh RUTA/src [configure]`. Root solo monta y corre `apk`; compila con tu uid, con un `/dev` mínimo |
| `libhybris-musl.diff` | Todo lo que cambió sobre `7079712` (postmarketOS + brtwrs + arreglos propios: hooks de `*64`, `fpos_t`, `pthread_cond_clockwait`, `basename`, etc.) |
| `desplegar-hybris.sh` | Copia el paquete a la tableta, monta `/vendor` y `/system` dentro de Alpine y deja `/opt/hybris/env.sh` |
| `ion.c`, `hm.c` | Reemplazos mínimos de `libion.so` y `libhidlmemory.so` (la limpieza de `/system` las borró); compilar con el NDK |
| `prueba-egl-hybris.c` | Prueba EGL/GLES2 fuera de pantalla (compilar en la tableta con `-DUSE_OZONE -lEGL -lGLESv2`) |

## Pasos en la PC
```sh
pkexec sh gpu/construir-hybris.sh                 # una vez: chroot Alpine armv7
sh gpu/bajar-fuentes.sh ~/hybris-musl             # fuentes fijadas por SHA + parche
pkexec sh gpu/iterar.sh ~/hybris-musl/src configure
```

## Necesario en la tableta
- bionic parcheado de Halium 9 (`libc.so`, `libm.so`, `libdl.so`) en `/opt/hybris/android/lib`: `scripts/fetch-halium.sh` de [brtwrs/lenovo-m7-linux](https://github.com/brtwrs/lenovo-m7-linux).
- `/vendor` y `/system` visibles dentro de Alpine (bind mounts; `entrar.sh` todavía no los monta solo).
- Variables de `env.sh`: `HYBRIS_LD_LIBRARY_PATH`, `LIBEGL`/`LIBGLESV2` apuntando a `libGLES_mali.so`.
- Aviso inocuo: `library "libpq_cust_base.so" not found`.

## Lo que sigue
Compositor Wayland (wlroots + cage con los parches de brtwrs, backend hwcomposer) y adaptar KOReader/escritorio. Ver `../README.md`.

## Estado (27/12/2026): cage + foot en pantalla con la GPU

`probar-cage.sh` (se corre en la tableta, con adb) levanta el HWC2 de Android a mano y ejecuta
`cage -r -- foot` desde Alpine/musl con el backend `hwcomposer` de wlroots. Resultado: el
compositor usa `GL renderer: Mali-400 MP` y `foot` se ve (verificado con `grim`).

Lo que hizo falta, por orden de aparicion:
- plazos `timespec` de Bionic (32 bits) convertidos a 64 bits de musl en los hooks pthread (`libhybris-musl.diff`);
- librerias de Android que el HWC2 pide y que la poda de `/system` habia borrado (libfmq, libion, libpower, android.hardware.power@1.x, android.hidl.memory@1.0, libGLESv1_CM, ...), sacadas de una imagen Halium 9 propia (no se publican);
- dentro del /dev del chroot: `binder hwbinder vndbinder ion mali ashmem`, y montar `/dev/__properties__` (sin eso `waitForHwServiceManager` espera para siempre) y `/dev/socket` (logs de Android);
- `WLR_NO_PARTIAL_UPDATE=1` (parche en `bajar-wlr.sh`): `eglSetDamageRegionKHR` falla con el Mali.

Pendiente: integrar en el arranque normal (hoy la prueba apaga el servicio `lector`), rotacion, entrada tactil,
y adaptar KOReader/IceWM/Firefox al compositor (XWayland).

## Estado (27/12/2026, noche): KOReader dentro de cage, con la GPU

`probar-koreader.sh` corre KOReader (SDL en modo X11, sin `KO_TABLETA`) como cliente de XWayland dentro de cage:
se ve la pantalla de inicio completa en 600x1024, con tactil (libinput + udevd dentro del chroot).
KOReader con el driver Wayland de SDL3 NO dibuja (nunca adjunta un buffer): usar XWayland.

Arreglos que hicieron falta ademas de los anteriores:
- `udevd` + `udevadm trigger` dentro del chroot (si no, libinput dice "no input devices"); nodos `/dev/input/event*`;
- `cage` bloquea SIGUSR1 en `main()` (parche en `bajar-wlr.sh`): XWayland avisa con esa señal y los hilos de Android no la bloquean, asi que mataba a cage;
- `wlroots-sin-unpack.diff`: el Mali-400 no tiene `GL_EXT_unpack_subimage`; las texturas se suben con copia compacta (antes salian torcidas y con errores de `glPixelStorei`);
- wlroots y cage con XWayland (`xwayland`, `xcb-util-wm`, `xcb-util-renderutil`, `xcb-util-image`, `xcb-util-errors` en la tableta);
- sin `-r` en cage: queda vertical.

Pendiente: sesion de arranque opcional (diseno de Codex: `arranque-gpu.sh` con marca `/data/linux/modo-gpu`, vuelve al modo normal si cage cae antes de 10 s), medir rendimiento frente a Xorg+fbdev, Firefox y botones fisicos.

## Modo GPU de arranque (opcional)

Se activa con `touch /data/linux/modo-gpu` (como root, por adb) y se reinicia; se desactiva con `rm /data/linux/modo-gpu`.
`tablet/lector.sh` lo detecta y llama a `tablet/gpu/arranque-gpu.sh`, que mantiene `logd`/`servicemanager`/`hwservicemanager`,
lanza el composer HWC2 de Android, monta lo necesario en el chroot y corre `sesion-gpu.sh` (cage + XWayland + `cliente-gpu.sh` = IceWM + KOReader).
Si la sesion dura menos de 15 s o no deja resultado, borra la marca y arranca la sesion normal (Xorg). Verificado: KOReader, Firefox (Wikipedia) y xterm
se ven y se redibujan; el tactil funciona por libinput.

Requisitos que NO estan en el repo (se arman con los scripts de `gpu/` y una imagen Halium 9 propia): `/opt/hybris` y `/opt/wlr` dentro de Alpine y `/data/linux/hal-libs` en la tableta.

Limitaciones conocidas: no corre `botones` (botones fisicos y apagado de pantalla por inactividad); en reposo cage + composer gastan ~22 % de un nucleo (Xorg ~4 %) porque el bucle de frames
no se detiene del todo (`cage-reposo.diff` lo reduce pero no lo elimina); el modo normal sigue siendo el recomendado para leer con bateria.
