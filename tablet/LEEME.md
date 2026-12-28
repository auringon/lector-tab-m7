# Recuperación del lector

`tableta sesion` inicia `lector-c` (el lector nativo). Si termina tres veces seguidas en menos de 20 segundos por intento, la sesión
falla; `lector-arranque.sh` la reintenta y, tras tres fallas, reinicia. Si el arranque con `tinit` no llega a 60 s con el lector vivo,
el siguiente arranque usa Android una vez (ver `init/` y `CONTINUAR-NOCHE.md`).

No hay respaldo gráfico (KOReader/X se quitaron): el respaldo es Android. Además `tinit` vigila el latido del lector
(`/run/tableta/vivo`): si el bucle se cuelga 75 s, reinicia la tableta.
