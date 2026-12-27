#!/bin/sh
# Revisa que lo versionado no tenga datos privados. Sale con 1 si encuentra algo.
# Escanea lo que se commitearia: archivos rastreados y no ignorados.
# Los nombres de redes NO van en este script: se leen de .privado-redes.txt (ignorado por git).
cd "$(dirname "$0")" || exit 2
LOG=$(mktemp "${TMPDIR:-/tmp}/revisar.XXXXXX") || exit 2
trap 'rm -f "$LOG"' EXIT
falla() { echo "FALLA [$1]: $2" | tee -a "$LOG"; }

# Patrones partidos para que este script no se marque a si mismo.
WIN_USR="C:/Us""ers"; WIN_USR2='C:\\Us''ers'; WIN_USR3='/c/Us''ers/'
TOKENS='ghp_|github_pat_|gho_|AKIA[0-9A-Z]{12}|xox[baprs]-|sk-[A-Za-z0-9]{20}|BEGIN (RSA |OPENSSH |EC )?PRIVATE KEY|api[_-]?key[[:space:]]*[=:]'
SELF=revisar.sh

archivos=$(git ls-files --cached --others --exclude-standard)
[ -n "$archivos" ] || { echo "no hay archivos que revisar"; exit 2; }

esbinario_ok() { case "$1" in *.ttf|*.png|*.raw|*.gz|*.xz|*.zip) return 0 ;; esac; return 1; }

# 1. Archivos que no deben versionarse, y binarios inesperados
for f in $archivos; do
    case "$f" in
        *.img|*.bin|*.dd|*.ext4|*.bak|*.iso|*.tar|*.tar.*|*.xpi|*.apk|*.pit|*.log|*.respaldo|*particion*|*partition*)
            falla archivo "$f (tipo que no debe versionarse)"; continue ;;
    esac
    esbinario_ok "$f" && continue
    [ -s "$f" ] || continue
    grep -Iq . "$f" 2>/dev/null || falla binario "$f (binario inesperado)"
done

# Textos a escanear (los binarios permitidos no se leen; el propio revisor tiene los patrones)
textos=$(for f in $archivos; do esbinario_ok "$f" && continue; [ "$f" = "$SELF" ] && continue; grep -Iq . "$f" 2>/dev/null && echo "$f"; done)

# buscar <etiqueta> <regex ERE> [exclusion ERE]
buscar() {
    [ -n "$textos" ] || return 0
    out=$(printf '%s\n' "$textos" | xargs -d '\n' grep -nHE -- "$2" 2>/dev/null)
    [ -n "$3" ] && out=$(printf '%s\n' "$out" | grep -vE -- "$3")
    [ -n "$out" ] && printf '%s\n' "$out" | head -20 | while IFS= read -r l; do falla "$1" "$l"; done
    return 0
}

# 2. Rutas de usuario de Windows y de Git Bash
buscar ruta-windows "$WIN_USR|$WIN_USR2|$WIN_USR3|[Uu]sers[/\\\\][A-Za-z]+[/\\\\]AppData"
# 3. Correos electronicos (se excluyen identificadores de Firefox, no son correos)
buscar correo '[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\.[A-Za-z]{2,}' '@firefox\.mozilla\.org'
# 4. Claves de WiFi con valor real
buscar clave-wifi '(psk|wep_key[0-9]|password|passphrase)[[:space:]]*=[[:space:]]*"[^"$]{3,}"'
# 5. Direcciones MAC
buscar mac '([0-9A-Fa-f]{2}[:-]){5}[0-9A-Fa-f]{2}'
# 6. IMEI (15 digitos) y numeros de serie
buscar imei '(^|[^0-9])[0-9]{15}([^0-9]|$)'
buscar serie '(serialno|serial[[:space:]]*[=:])[[:space:]]*[A-Za-z0-9]{6,}'
# 7. Tokens y claves privadas
buscar token "$TOKENS"
# 8. IPs publicas (descarta privadas, loopback, reservadas y DNS publicos conocidos)
ips=$(printf '%s\n' "$textos" | xargs -d '\n' grep -noHE '([0-9]{1,3}\.){3}[0-9]{1,3}' 2>/dev/null \
      | grep -vE ':[0-9]+:(10\.|192\.168\.|172\.(1[6-9]|2[0-9]|3[01])\.|127\.|0\.|255\.|169\.254\.|224\.|239\.|1\.1\.1\.1$|8\.8\.8\.8$|8\.8\.4\.4$)')
[ -n "$ips" ] && printf '%s\n' "$ips" | head -20 | while IFS= read -r l; do falla ip-publica "$l"; done

# 9. Nombres de redes: lista local, no versionada
PRIV=.privado-redes.txt
if [ -f "$PRIV" ]; then
    grep -vE '^[[:space:]]*(#|$)' "$PRIV" | while IFS= read -r red; do
        [ -n "$red" ] || continue
        printf '%s\n' "$textos" | xargs -d '\n' grep -liF -- "$red" 2>/dev/null | while IFS= read -r f; do
            falla red-wifi "$f contiene un nombre de red de $PRIV"
        done
        printf '%s\n' "$archivos" | grep -iF -- "$red" | while IFS= read -r f; do
            falla red-wifi "nombre de archivo con nombre de red: $f"
        done
    done
else
    echo "AVISO: no existe $PRIV; el chequeo de nombres de red no se hizo."
fi

if [ -s "$LOG" ]; then
    echo "revisar.sh: FALLO ($(wc -l < "$LOG") hallazgos)"
    exit 1
fi
echo "revisar.sh: OK ($(printf '%s\n' "$archivos" | wc -l) archivos revisados)"
