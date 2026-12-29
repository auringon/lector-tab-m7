#!/bin/sh
unset LC_ALL LD_LIBRARY_PATH LD_PRELOAD
export LC_ALL=C
umask 077

dir=${PAQUETES_DIR:-/run/tableta/paquetes}
db=${PAQUETES_DB:-/lib/apk/db/installed}
world=${PAQUETES_WORLD:-/etc/apk/world}
orden=$1 id=$2 arg=$3 anterior=$4
nombre_valido() {
    case "$1" in ''|[!a-zA-Z0-9]*|*[!a-zA-Z0-9+_.-]*) return 1;; esac
}
case "$id" in ''|*[!0-9-]*) exit 2;; esac
case "$orden" in
    detalle|plan-add|plan-del|hacer-add|hacer-del) nombre_valido "$arg" || exit 2;;
    instalados|buscar|indices|plan-upgrade|hacer-upgrade) [ -z "$arg" ] || exit 2;;
    *) exit 2;;
esac
case "$orden" in hacer-*) case "$anterior" in ''|*[!0-9-]*) exit 2;; esac;; esac

mkdir "$dir" 2>/dev/null || [ -d "$dir" ] || exit 1
[ ! -L "$dir" ] && [ "$(stat -c '%u:%a' "$dir")" = "$(id -u):700" ] || exit 1
lock=$dir/candado
base=$dir/trabajo.$id
trap 'rm -f "$dir/busqueda.$id"' EXIT

# El campo 22 de /proc/PID/stat distingue un proceso de otro que reutilizó su PID.
inicio() {
    sed -n 's/^.*) //p' "/proc/$1/stat" 2>/dev/null | awk '$1 != "Z" { print $20 }'
}
propio=$$.$(inicio "$$")
[ "$propio" != "$$." ] || exit 1
if ! mkdir "$lock" 2>/dev/null; then
    set -- "$lock"/*
    if [ -d "$1" ]; then
        [ "$#" -eq 1 ] || exit 1
        viejo=${1##*/}
        [ "$(inicio "${viejo%%.*}")" != "${viejo#*.}" ] || exit 1
        for marca in "$1"/*; do
            [ -d "$marca" ] || continue
            hijo=${marca##*/}
            [ "$(inicio "${hijo%%.*}")" != "${hijo#*.}" ] || exit 1
            rmdir "$marca" 2>/dev/null || exit 1
        done
        # Solo quien borra la marca del dueño anterior puede liberar el candado.
        rmdir "$1" 2>/dev/null || exit 1
    else
        ahora=$(date +%s)
        desde=$(stat -c %Y "$lock" 2>/dev/null) || exit 1
        [ "$((ahora - desde))" -ge 10 ] || exit 1
    fi
    rmdir "$lock" 2>/dev/null && mkdir "$lock" 2>/dev/null || exit 1
fi
mkdir "$lock/$propio" 2>/dev/null || exit 1
set -- "$lock"/*
if [ "$#" -ne 1 ]; then rmdir "$lock/$propio"; exit 1; fi
trap 'rm -f "$base".* "$dir/busqueda.$id"; rmdir "$lock/$propio"/* 2>/dev/null; rmdir "$lock/$propio" 2>/dev/null && rmdir "$lock" 2>/dev/null' EXIT

publicar() {
    {
        printf '%s\n' "$id" "$orden" "$1" "$arg" "$propio" "$2"
        if [ -n "$3" ]; then cat "$3"; fi
    } > "$base.estado" && mv -f "$base.estado" "$dir/estado"
}

error_apk() {
    mensaje='No se pudo completar la operación.'
    if grep -Eqi 'no space left|disk full|not enough (free )?space' "$base.log"; then
        mensaje='No hay espacio suficiente.'
    elif grep -Eqi 'temporary error|network (is )?unreachable|network error|bad address|dns|resolve|timed? out|connection (refused|reset)|connection error' "$base.log"; then
        mensaje='No hay conexión con el repositorio. Revisá el WiFi e intentá de nuevo.'
    elif grep -Eqi 'no such package|package not found' "$base.log"; then
        mensaje='El paquete no existe en los repositorios habilitados.'
    elif grep -Eqi 'conflict|breaks:|unable to select|unsatisfiable|satisfies:' "$base.log"; then
        mensaje='Hay un conflicto de paquetes o dependencias.'
    fi
    publicar error "$mensaje" "$base.log"
}

instalados() {
    awk '
        FILENAME == ARGV[1] {
            if (/^P:/) p = substr($0, 3)
            if (/^V:/) { v = substr($0, 3); version[p] = v }
            if (/^p:/) {
                n = split(substr($0, 3), alias, " ")
                for (i = 1; i <= n; i++) {
                    split(alias[i], a, "=")
                    if (a[2] != "") prov[a[1]] = a[2]
                }
            }
            next
        }
        { split($0, a, /[@<>=~]/); p = a[1] }
        p ~ /^[a-zA-Z0-9][a-zA-Z0-9+_.-]*$/ && !visto[p]++ {
            v = (p in version ? version[p] : prov[p])
            print p "\t" (v != "" ? v : "Versión no disponible")
        }
    ' "$db" "$world" > "$base.instalados" &&
        mv -f "$base.instalados" "$dir/instalados"
}

protegido() {
    case "$1" in
        alpine-base|busybox|musl|apk-tools|wpa_supplicant|dropbear|libvterm|w3m|less|mupdf-libs|freetype|font*|mpv|alsa*|ncurses-terminfo-base) return 0;;
        *) return 1;;
    esac
}

simular() {
    if [ "$op" = del ] && protegido "$arg"; then
        publicar error "No se puede quitar $arg. La tablet lo necesita."
        return 1
    fi
    apk --simulate "$@" > "$base.log" 2>&1 || { error_apk; return 1; }
    if [ "$op" = upgrade ] && grep -Eq '^WARNING: (opening|updating|fetching|ignoring) ' "$base.log"; then
        error_apk
        return 1
    fi
    # Validar las acciones de apk antes de usar el plan para una confirmación.
    awk -v op="$op" '
        /^[[:space:]]*\([0-9]+\/[0-9]+\)[[:space:]]/ {
            if ($3 !~ /^[a-zA-Z0-9][a-zA-Z0-9+_.-]*$/ ||
                $2 !~ /^(Installing|Purging|Removing|Upgrading|Downgrading|Reinstalling|Replacing)$/) bad = 1
            if (op == "del" && $2 !~ /^(Purging|Removing)$/) bad = 1
            sub(/^[[:space:]]*\([^)]*\)[[:space:]]+/, "")
            print
            next
        }
        /^OK:/ { ok = 1; next }
        /^Executing [a-zA-Z0-9+_.-]+\.trigger$/ { next }
        /^WARNING:/ { next }
        NF { bad = 1 }
        END { if (bad || !ok) exit 1 }
    ' "$base.log" > "$base.acciones" || {
        publicar error 'No se pudo interpretar la simulación de apk.' "$base.log"
        return 1
    }
    while read -r accion paquete resto; do
        case "$accion" in Purging|Removing)
            if protegido "$paquete"; then
                publicar error "El cambio quitaría $paquete. La tablet lo necesita."
                return 1
            fi;;
        esac
    done < "$base.acciones"
    {
        if [ "$op" = upgrade ]; then
            printf 'Actualizar todo puede tardar y cambiar programas.\n\n'
        fi
        awk '
            BEGIN {
                a["Installing"]="Agregar"; a["Purging"]="Quitar"; a["Removing"]="Quitar"
                a["Upgrading"]="Actualizar"; a["Downgrading"]="Bajar de versión"
                a["Reinstalling"]="Reinstalar"; a["Replacing"]="Reemplazar"
            }
            { sub(/^[^ ]+/, a[$1] ":"); print }
            END { if (!NR) print "No hay cambios de paquetes pendientes." }
        ' "$base.acciones" || return 1
        actual=$(awk '/^I:[0-9]+$/ { n += substr($0, 3) } END { print n + 0 }' "$db" 2>/dev/null)
        awk -v actual="$actual" '
            BEGIN { unidad["B"] = 1; unidad["KiB"] = 1024; unidad["MiB"] = 1048576
                    unidad["GiB"] = 1073741824; unidad["TiB"] = 1099511627776 }
            /^OK:/ && match($0, /[0-9]+([.][0-9]+)?[[:space:]]+(KiB|MiB|GiB|TiB|B)([^[:alpha:]]|$)/) {
                s = substr($0, RSTART, RLENGTH); sub(/[^[:alpha:]]$/, "", s)
                print "\nTamaño instalado total estimado: " s; visto = 1
                split(s, t, " ")
                if (actual > 0 && t[1] + 0 > 0) {
                    printf "Cambio aproximado en disco: %+.1f MiB\n", (t[1] * unidad[t[2]] - actual) / unidad["MiB"]
                }
            }
            END { if (!visto) print "\nTamaño estimado: apk no lo informó." }
        ' "$base.log"
    } > "$base.plan"
}

correr() {
    # apk conserva una marca propia aunque muera el proceso que publica el progreso.
    sh -c '
        inicio=$(sed -n "s/^.*) //p" "/proc/$$/stat" | awk "{ print \$20 }")
        [ -n "$inicio" ] && mkdir "$1/$$.$inicio" || exit 1
        shift
        exec apk "$@"
    ' sh "$lock/$propio" "$@" > "$base.log" 2>&1 &
    pid=$!
    while kill -0 "$pid" 2>/dev/null; do
        linea=$(tail -c 8192 "$base.log" | tr '\r' '\n' | awk 'NF { s = $0 } END { print s }')
        paso=$(printf '%s\n' "$linea" | sed -n 's/^\(([^)]*)\).*/\1/p')
        publicar activo "$mensaje ${paso:-…}"
        sleep 1
    done
    wait "$pid"
}

if [ "${orden#hacer-}" != "$orden" ]; then
    # El plan tiene que ser el último publicado y corresponder a esta misma orden.
    {
        IFS= read -r plan_id && IFS= read -r plan_orden && IFS= read -r fase &&
            IFS= read -r plan_arg && IFS= read -r dueno && IFS= read -r resumen &&
            cat > "$base.confirmado"
    } < "$dir/estado" || exit 1
    if [ "$plan_id:$plan_orden:$fase:$plan_arg" != "$anterior:plan-${orden#hacer-}:plan:$arg" ]; then
        publicar error 'El plan ya no está vigente. Volvé a revisar la operación.'
        exit 1
    fi
fi

publicar activo 'Preparando…' || exit 1
case "$orden" in
    instalados)
        if instalados; then publicar listo 'Lista de instalados al día.'
        else publicar error 'No se pudo leer la lista de instalados.'; fi;;
    buscar)
        IFS= read -r consulta < "$dir/busqueda.$id" && [ -n "$consulta" ] ||
            { publicar error 'Escribí qué querés buscar.'; exit 1; }
        apk search -v -d '*' > "$base.log" 2>&1 || { error_apk; exit 1; }
        CONSULTA=$consulta awk '
            BEGIN { q = tolower(ENVIRON["CONSULTA"]) }
            {
                sep = index($0, " - ")
                if (!sep) next
                nv = substr($0, 1, sep - 1); d = substr($0, sep + 3)
                p = nv; sub(/-[0-9][^-]*(-r[0-9]+)?$/, "", p)
                if (p != nv && (index(tolower(p), q) || index(tolower(d), q)) && !visto[p]++)
                {
                    n = tolower(p); r = n == q ? 0 : index(n, q) == 1 ? 1 : index(n, q) ? 2 : 3
                    print r "\t" p "\t" substr(nv, length(p) + 2) " · " d
                }
            }
        ' "$base.log" | sort | cut -f 2- > "$base.lista"
        publicar listo 'Búsqueda lista.' "$base.lista";;
    detalle)
        apk info -d -s "$arg" > "$base.log" 2>&1 || { error_apk; exit 1; }
        if [ ! -s "$base.log" ]; then publicar error 'No se encontró el paquete.'; exit 1; fi
        sed 's/ description:$/ — descripción/; s/ installed size:$/ — tamaño instalado/' "$base.log" > "$base.detalle"
        publicar listo "$arg" "$base.detalle";;
    indices)
        mensaje='Actualizando la lista'
        if correr update && ! grep -Eq '^WARNING: (opening|updating|fetching|ignoring) ' "$base.log"; then
            publicar listo 'Lista de paquetes actualizada.'
        else error_apk; fi;;
    plan-*|hacer-*)
        op=${orden#*-}
        set -- "$op"
        # apk 3 puede actualizarse y recalcular el resto en un segundo paso.
        # La simulación y la ejecución deben usar una sola transacción.
        [ "$op" != upgrade ] || set -- "$@" --preupgrade=no
        [ -z "$arg" ] || set -- "$@" "$arg"
        simular "$@" || exit 1
        case "$orden" in
            plan-*) publicar plan 'Revisá los cambios.' "$base.plan";;
            hacer-*)
                if ! cmp -s "$base.confirmado" "$base.plan"; then
                    publicar error 'Cambió la simulación. Volvé a revisar la operación.' "$base.plan"
                    exit 1
                fi
                case "$op" in
                    add) mensaje='Instalando'; listo='Instalación terminada.';;
                    del) mensaje='Quitando paquetes'; listo='Se quitaron los paquetes.';;
                    upgrade) mensaje='Actualizando programas'; listo='Actualización terminada.';;
                esac
                if correr "$@"; then
                    instalados || listo="$listo No se pudo refrescar la lista de instalados."
                    publicar listo "$listo" "$base.plan"
                else
                    instalados
                    error_apk
                fi;;
        esac;;
esac
