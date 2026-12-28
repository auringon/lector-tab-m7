# Créditos y licencias

Este repositorio combina software de terceros con código propio. Cada parte conserva su licencia.

## Proyectos de terceros

| Proyecto | Uso aquí | Licencia | Fuente |
|---|---|---|---|
| Alpine Linux (minirootfs armv7 3.25.1) | Sistema base; se descarga en `armar.sh` | Varias (principalmente MIT, GPL, etc. por paquete) | https://alpinelinux.org |
| MuPDF (Artifex) | Motor de documentos, `mupdf-libs` | GNU AGPLv3 (también disponible con licencia comercial) | https://mupdf.com |
| FreeType | Rasterización de tipografías | FreeType License o GPLv2 | https://freetype.org |
| libvterm (Paul Evans) | Emulador de terminal | MIT | https://www.leonerd.org.uk/code/libvterm/ |
| DejaVu Fonts | Fuentes de lectura y monoespaciadas de `font-dejavu` | Licencia Bitstream Vera y avisos de los glifos incorporados | https://dejavu-fonts.github.io |
| Paquetes de Alpine de `paquetes.txt` y sus dependencias | mpv, w3m, less, Dropbear (SSH), wpa_supplicant y herramientas del sistema | Por paquete. En Alpine, el campo `L:` de `/lib/apk/db/installed` identifica la licencia declarada para cada nombre `P:`. | https://pkgs.alpinelinux.org |
| Inter (The Inter Project Authors, 2020) | Tipografía de interfaz | SIL OFL 1.1, texto en `lector-c/fuentes/OFL-Inter.txt` | https://github.com/rsms/inter |
| Noto Sans Regular Nerd Font Complete (Noto Sans, © 2015 Google Inc., diseño de Monotype Design Team) | `lector-c/fuentes/symbols.ttf`, con iconos de Font Awesome integrados por Nerd Fonts | La fuente declara SIL OFL 1.1. Falta identificar la versión del parche y los avisos de todos los juegos de glifos incorporados. | https://www.nerdfonts.com |
| Linux y componentes Lenovo/MediaTek de la tableta | Kernel de fábrica y binarios de dispositivo usados por `tinit` | Kernel GPLv2; los binarios de fabricante se obtienen de la propia tableta | Ver `kernel/LEEME.md` |

## Código propio

Los scripts, configuraciones y el lector `lector-c` son del autor del repositorio y se publican bajo AGPL-3.0 (archivo `LICENSE`), salvo que el archivo indique otra cosa.
