# GPU Mali-400 con libhybris + cage (archivo historico, DESCONTINUADO)

Se probo en 27-12-2026 y se descarto: la tableta ya no tiene el stack (`/opt/hybris`, `/opt/wlr`, `/data/linux/hal-libs`, cage, XWayland).
Los scripts, parches y pruebas de este modo se **borraron del arbol de trabajo**; siguen en el historial de git.
Ultimo commit que los contiene: `19be123` (recuperar un archivo: `git show 19be123:gpu/NOMBRE`; todo: `git checkout 19be123 -- gpu/`).

## Que se logro
- Un programa EGL/GLES2 en Alpine (musl, armv7) cargo el driver Mali de Android con libhybris (`GL_RENDERER=Mali-400 MP`, GLES 2.0).
- wlroots + cage (backend hwcomposer) y KOReader como cliente XWayland se vieron en pantalla con tactil (libinput).
- Hizo falta: hooks pthread con `timespec` de 64 bits, librerias de Android de una imagen Halium 9 propia, `/dev/__properties__`, `WLR_NO_PARTIAL_UPDATE=1`, un parche de wlroots (el Mali no tiene `GL_EXT_unpack_subimage`) y bloquear SIGUSR1 en cage.

## Por que se descarto
- No rendia mas que Xorg+fbdev con KOReader y solo costaba RAM y espacio.
- No convivia con `botones` (botones fisicos, apagado de pantalla); en reposo cage + composer gastaban ~22 % de un nucleo (Xorg ~4 %).
- Para reactivarlo habria que reconstruir todo desde el historial.

## Lo que queda en esta carpeta
`omx/`: prueba del decodificador de video OMX de MediaTek (ver `omx/LEEME.md`; necesita el libhybris del historial): decodifica H.264 solo hasta ~928x522; por eso no hay video.
