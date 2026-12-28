# Recuperación del lector

`tableta sesion` relanza `lector-c`. Tres salidas consecutivas en menos de 20 segundos cada una hacen fallar la sesión. `lector-arranque.sh` intenta `lector.sh` hasta tres veces y sale. En modo directo, `tinit` relanza el script y pide reiniciar a la tercera salida (si el script duró más de 120 s, reinicia primero el contador).

Vol− al encender cede el control al init de Android. Si al arrancar sin Vol− queda `/cache/tinit.try` del intento anterior, `tinit` borra esa marca y `/cache/tinit.modo`: los siguientes arranques usan el init de Android hasta reactivar el modo directo. A los 60 s, `lector-arranque.sh` borra la marca de intento aunque ya no esté `lector-c`; solo el contador `/data/linux/intentos` depende de que lo encuentre vivo.

A los 150 s, el vigilante de `tinit` pide reiniciar si falta la marca de lanzamiento `/run/tableta/listo` de Alpine o, con adb habilitado, la marca del canal USB. Después compara cada 15 s la fecha de `/run/tableta/vivo`. Cinco intervalos consecutivos sin cambios en un latido existente provocan el reinicio.
