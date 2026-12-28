# Créditos y licencias

Este repositorio combina software de terceros con código propio. Cada parte conserva su licencia.

## Proyectos de terceros

| Proyecto | Uso aquí | Licencia | Fuente |
|---|---|---|---|
| KOReader | Lector de libros (binario oficial armhf, sin modificar) | AGPL-3.0 | https://github.com/koreader/koreader |
| SimpleUI (Doctor Hetfield y colaboradores) | Plugin de interfaz, incluido como fork en `simpleui.koplugin/` (versión 3.2.0) | GPL-3.0 | https://github.com/doctorhetfield-cmd/simpleui.koplugin |
| Alpine Linux (minirootfs armv7 3.25.1) | Sistema base; se descarga en `armar.sh` | Varias (principalmente MIT, GPL, etc. por paquete) | https://alpinelinux.org |
| Paquetes de Alpine listados en `paquetes.txt` | Xorg, icewm, pcmanfm, badwolf (WebKitGTK), svkbd, mpv, python3, etc. | Cada paquete tiene su licencia (ver `apk info -L` o `/usr/share/doc`) | https://pkgs.alpinelinux.org |
| Badwolf (navegador) y WebKitGTK | Navegador liviano; viene de los paquetes de Alpine | BSD-3-Clause / LGPL-2.1 | https://hacktivis.me/projects/badwolf |
| Inter (The Inter Project Authors) | Tipografía, `simpleui.koplugin/fonts/inter/` | SIL OFL 1.1 (`OFL.txt` incluido en la fuente) | https://github.com/rsms/inter |
| Geist Pixel (The Geist Project Authors) | Tipografía, `simpleui.koplugin/fonts/Geist_Pixel/` | SIL OFL 1.1 (`OFL.txt` incluido) | https://github.com/vercel/geist-font |
| Nerd Fonts (símbolos) | Iconos de KOReader; se copia desde el binario de KOReader | MIT (ver licencias incluidas en KOReader) | https://www.nerdfonts.com |
| Streamline (iconos) | Iconos de `simpleui.koplugin/icons/`, según el autor de SimpleUI | Licencia Streamline (requiere atribución) | https://streamlinehq.com |

## Cambios propios sobre terceros

- `simpleui.koplugin/`: copia de SimpleUI 3.2.0 con ajustes para la tableta. Se quitaron correos electrónicos de los encabezados de traducción (`locale/*.po`); los nombres de los traductores se conservan. Los archivos de `.superpowers/` y `.DS_Store` no se incluyen.
- `tablet/tableta.koplugin/`, `tablet/escritorio/`, `tablet/*.sh`, `tablet/*.c`, `tablet/*.lua`: código propio para el lector (ver README).

## Código propio

Los scripts, configuraciones y el plugin `tableta.koplugin` son del autor del repositorio y se publican bajo AGPL-3.0 (archivo `LICENSE`), salvo que el archivo indique otra cosa.

## Pendientes de revisión

- Origen de los recursos de `simpleui.koplugin/modules/critter/assets` (PNG): vienen así en SimpleUI, sin origen documentado.
- Iconos de `simpleui.koplugin/icons/` distintos de `author.svg`: el estilo es de Streamline pero no hay atribución explícita en el archivo.
- `tablet/escritorio/abriendo.raw`: imagen de pantalla de arranque creada por el autor (texto "Abriendo el lector…").
- `svkbd-mobile-intl`: nombre de binario verificado dentro del paquete `svkbd` de Alpine; la licencia del paquete debe confirmarse.
