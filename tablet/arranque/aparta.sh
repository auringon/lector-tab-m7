#!/system/bin/sh
# aparta.sh LISTA: mueve a /system/_fuera lo que sobra (reversible). volver: lo devuelve. borrar: lo elimina para siempre
F=/system/_fuera
mount -o remount,rw / || exit 1
trap 'sync; mount -o remount,ro /' EXIT
if [ "$1" = volver ]; then
  cd $F && find . ! -type d | while IFS= read -r p; do mv "$p" "/system/$p"; done
elif [ "$1" = borrar ]; then
  rm -rf $F
  find /system/bin /system/lib /system/xbin /system/usr -depth -type d -exec rmdir {} \; 2>/dev/null
else
  while IFS= read -r p; do
    case "$p/" in */../*|*/./*) continue;; esac
    case "$p" in /system/bin/*|/system/lib/*|/system/xbin/*|/system/usr/*) ;; *) continue;; esac
    d=$F/${p#/system/}; mkdir -p "${d%/*}"; mv "$p" "$d" || echo "no: $p"
  done < "$1"
fi
sync; mount -o remount,ro / || exit 1
trap - EXIT
echo "apartados: $(find $F ! -type d 2>/dev/null | wc -l)"
