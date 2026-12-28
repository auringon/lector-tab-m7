# Créditos y licencias

Este repositorio combina software de terceros con código propio. Cada parte conserva su licencia.

## Proyectos de terceros

| Proyecto | Uso aquí | Licencia | Fuente |
|---|---|---|---|
| Alpine Linux (minirootfs armv7 3.25.1) | Sistema base; se descarga en `armar.sh` | Varias (principalmente MIT, GPL, etc. por paquete) | https://alpinelinux.org |
| Paquetes de Alpine listados en `paquetes.txt` | mpv, w3m, less, libvterm (emulador de terminal), dropbear (SSH), wpa_supplicant, etc. | Cada paquete tiene su licencia (ver `apk info -L` o `/usr/share/doc`) | https://pkgs.alpinelinux.org |
| Inter (The Inter Project Authors) | Tipografía del lector, `lector-c/fuentes/` | SIL OFL 1.1 (`OFL.txt` incluido en la fuente) | https://github.com/rsms/inter |
| Nerd Fonts (símbolos) | Iconos del lector, `lector-c/fuentes/symbols.ttf` | MIT | https://www.nerdfonts.com |

## Cambios propios sobre terceros

- `tablet/*.sh`, `tablet/*.c`, `lector-c/`: código propio para el lector (ver README).

## Código propio

Los scripts, configuraciones y el lector `lector-c` son del autor del repositorio y se publican bajo AGPL-3.0 (archivo `LICENSE`), salvo que el archivo indique otra cosa.
