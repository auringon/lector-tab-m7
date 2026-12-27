# GPU Mali-400 desde Alpine (musl) con libhybris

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
