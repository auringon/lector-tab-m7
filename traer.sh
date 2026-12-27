#!/bin/sh
# Copia desde ../sesion (fuente de trabajo) a este repo. Idempotente.
# Solo copia una lista explicita. No pisa pc/ ni los archivos propios del repo.
set -eu
RAIZ=$(cd "$(dirname "$0")" && pwd)
ORIG="${ORIG:-$RAIZ/../sesion}"
[ -d "$ORIG" ] || { echo "No existe $ORIG" >&2; exit 1; }

copiar() {  # copiar <ruta-relativa-en-sesion> <destino-relativo-en-repo>
    src="$ORIG/$1"; dst="$RAIZ/$2"
    if [ ! -f "$src" ]; then echo "omitido (no existe): $1"; return 0; fi
    case "$1" in *-cambios.md) return 0 ;; esac
    mkdir -p "$(dirname "$dst")"
    cp -f "$src" "$dst"
    case "$1" in
        *.po) sed -i -E "s/ ?<[^>[:space:]]*@[^>[:space:]]*>//g" "$dst" ;;
    esac
}

# Archivos sueltos del lector (tablet/)
for f in abrir-lector.sh abrir.sh arrastre.sh botones.c entrar.sh instala-arranque.sh \
         lector.sh musica.sh musica-mpv.lua novt.c papel.c paquetes.sh parche.lua preajustes.lua red-evento.sh red.sh \
         reinicia.sh sesion.sh sonido.sh ventana.sh xorg.conf; do
    copiar "$f" "tablet/$f"
done
copiar patches/2-libros.lua tablet/patches/2-libros.lua

# Arranque unico y limpieza de lo que sobra del sistema de fabrica
for f in lector-arranque.sh lector.rc dependencias.py aparta.sh; do
    copiar "arranque/$f" "tablet/arranque/$f"
done

# Escritorio: todo excepto el instalador de idioma de Firefox (se baja de Mozilla) y herramientas PC
if [ -d "$ORIG/escritorio" ]; then
    ( cd "$ORIG/escritorio" && find . -type f ) | while read -r f; do
        f=${f#./}
        case "$f" in
            firefox/idioma/*|iconos.py|*.DS_Store) continue ;;
        esac
        copiar "escritorio/$f" "tablet/escritorio/$f"
    done
fi

# Tableta: plugin de Lua del lector (tableta.koplugin/*.lua y _meta.lua)
if [ -d "$ORIG/tableta.koplugin" ]; then
    ( cd "$ORIG/tableta.koplugin" && find . -type f -name '*.lua' ) | while read -r f; do
        f=${f#./}
        copiar "tableta.koplugin/$f" "tablet/tableta.koplugin/$f"
    done
fi
copiar tableta.koplugin/_meta.lua tablet/tableta.koplugin/_meta.lua

# SimpleUI fork completo (sin .superpowers, .DS_Store, LICENSE se copia tambien)
if [ -d "$ORIG/simpleui.koplugin" ]; then
    ( cd "$ORIG/simpleui.koplugin" && find . -type f ) | while read -r f; do
        f=${f#./}
        case "$f" in
            .superpowers/*|*/.superpowers/*|*.DS_Store|*-cambios.md) continue ;;
        esac
        copiar "simpleui.koplugin/$f" "simpleui.koplugin/$f"
    done
fi

echo "traer.sh: listo"
