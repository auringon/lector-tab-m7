# Lector nativo en C: decision tecnica (E0)

## Objetivo
Reemplazar a KOReader (LuaJIT + SimpleUI + plugin `tableta`) por un solo binario en C en la Lenovo Tab M7
(1 GB de RAM, 4 x Cortex-A7, 600x1024), sin quitar KOReader hasta que el nuevo lo iguale.

## Medidas de partida (en la tableta, 27-12-2026)
| | KOReader | lector-c (E1-E2) |
|---|---|---|
| RSS con un libro abierto | ~54 MB (`luajit`) | 33 MB (EPUB de 1027 paginas con la letra a 22 px) |
| Binario | luajit + ~40 MB de Lua/recursos | ~60-90 KB + `libmupdf.so` (4,6 MB, ya empaquetada) |
| Abrir el EPUB de prueba (888-1027 pag.) | varios s | 2,7 s (maqueta completa) en el Cortex-A7 |
| Dibujar una pagina | — | 13-60 ms (EPUB), 50-80 ms (PDF; el primero 2,5 s por fuentes) |

## Libreria elegida: MuPDF 1.28 (paquete `mupdf-libs` de Alpine v3.25)
- Renderiza PDF, EPUB, FB2, MOBI, XPS y CBZ con el mismo codigo; maqueta EPUB por si misma (reflujo, hifenacion, CSS).
- `fz_make_bookmark` da una posicion estable entre maquetaciones (se guarda por libro: sobrevive a cambiar la letra).
- Memoria acotada: cache del almacen de 12 MB (`fz_new_context(..., 12<<20)`), paginas en grises de 8 bits.
- Descartadas: crengine/libepub (no hay paquete en Alpine; crengine es lo que usa KOReader pero exige compilarlo y su
  arbol de dependencias es mayor); poppler (solo PDF); webkit (demasiada RAM).
- Dibujo propio: lienzo de 32 bits en memoria + FreeType para el texto (Inter, la misma letra que SimpleUI) +
  la fuente de iconos Nerd (`symbols.ttf`) con los mismos codigos que usa `preajustes.lua`.
- Salida: ventana Xlib sin decoracion (`override_redirect`, como `barra.c`) con MIT-SHM; `novt.so` pasa lo dibujado a
  la pantalla en blanco y negro. Sin `/tmp/directo` (esa bandera es solo de KOReader).

## Como se enlaza con la sesion
`sesion.sh` llama a `abrir-lector.sh`; el lector nuevo se elegiria con la marca `/root/.usar-lector-c` (dentro de Alpine,
`/data/linux/alpine/root/.usar-lector-c`): si existe, `abrir-lector.sh` ejecutaria `lector-c`. El boton "Volver a KOReader"
de Ajustes borra la marca y sale; la sesion relanza KOReader. **El cambio en `abrir-lector.sh` todavia no esta hecho**
(solo se hace al desplegar, con respaldo).
Apagar/reiniciar: escribe `apagar|reiniciar` en `/tmp/pedido` (mismo protocolo que el plugin) y sale.
Musica: `tableta musica start` (mpv + demonio de `t_musica.c`), lista en `/tmp/musica.m3u`, orden `script-message tocar`
por el socket `/tmp/musica.sock`. WiFi: socket de wpa_supplicant (`/run/wpa/wlan0`), igual que `wifi.lua`.

## Estructura (lector-c/src)
`gfx.c` lienzo, texto y formas | `ui.c` ventana, toques, barra inferior, dialogos | `doc.c` MuPDF | `estado.c` historial y ajustes
(`/root/.config/lector-c/`, importa la lista y el avance de KOReader la primera vez, solo lectura) | `tapas.c` miniaturas |
`inicio.c`, `listas.c` (biblioteca, historial), `leer.c`, `ajustes.c`, `musica.c`, `wifi.c`, `teclado.c`.

## Pruebas sin tocar la pantalla real
`sh lector-c/pc-probar.sh guion.txt` compila con `-DSIN_X` (dibuja en memoria) y ejecuta un guion (`tap X Y`,
`arrastrar X0 Y0 X1 Y1`, `abrir RUTA`, `ir PANTALLA`, `foto salida.png`). Necesita MuPDF de la PC
(`apt-get download libmupdf-dev libmupdf27.0 libgumbo3 libmujs3` y `dpkg -x` en una carpeta, sin root) y las fuentes en `$PRUEBA/fuentes`.
El binario para la tableta se compila con `pc/compilar-arm.sh` (rootfs Alpine armv7 + qemu); `lector-c/compilar.sh` es la orden de gcc.
