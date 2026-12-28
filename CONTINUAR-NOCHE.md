# Traspaso (28/12/2026 ~00:45) — retomar aqui

El usuario se quedo sin saldo de Codex y casi sin Claude. Deja la notebook prendida.
Retomar cuando vuelva el saldo (si no se sabe la hora, probar con un `codex exec` trivial o un mensaje a Claude).
Regla del usuario: decidir y proceder sin preguntar; agentes nuevos con Codex (`codex exec ... < /dev/null`, UNA instancia por archivo de salida); todo nativo (C/Rust), nada interpretado en la tableta; se compila SIEMPRE en la PC (`pc/compilar-arm.sh`) y se despliega con `ADB=~/respaldos-tablet/adbt sh pc/desplegar.sh`. Tras cada reinicio de la tableta: `~/respaldos-tablet/adbt root`.

## Estado
- Tableta con **lector-c** (lector nativo, diseño nuevo) activo por la marca `/root/.usar-lector-c`; KOReader es el respaldo (borrar la marca y desplegar).
- Desplegado: binario `tableta` (arranque/sesion/red/sonido/musica en C), barra en C, botones adaptativo, archivos de control en `/run/tableta`, /dev restrictivo, doas con clave (en `~/respaldos-tablet/emax-clave-tableta.txt`), sin Python ni gcc en la tableta.
- NO instalado a proposito: `lector-arranque` (C) en `/system` (necesita reinicio y prueba; reversa con `kernel/` y `revierte-arranque.sh`).

## HECHO a las 03:15 (28/12): puntos 1 y 2 validados con capturas reales (color OK, Archivos y Navegador se ven, Inicio vuelve al lector; lector-c 12 MB RSS). Queda desde el 4 en adelante.

## Pendiente inmediato (en este orden)
1. **Parches de Codex ya aplicados al arbol pero SIN compilar/commitear/desplegar** (`git status`):
   - `tablet/novt.c`: el copiador del framebuffer pasaba todo a grises (modo viejo); ahora copia a color si existe `/root/.usar-lector-c`.
   - `lector-c/src/ui.c`: swap de canales (bswap) si el visual X es RGB en vez de BGR (si los colores salen invertidos/azulados, revisar esto).
   - `lector-c/src/gfx.c` (+ comentario en gfx.h): portadas ajustadas completas (fmin) en vez de recortadas.
   Hacer: `FORZAR=1 sh pc/compilar-arm.sh`, `sh revisar.sh`, commit, `pc/desplegar.sh`, y mirar `pc/cap.sh` (PNG): debe verse color terracota/papel y portadas completas.
2. **Navegador y Archivos no se veian**: causa = la ventana de lector-c es override-redirect y quedaba encima. Ya publicado y desplegado `793687c` (lector-c oculta su ventana mientras corre la ventana externa). Falta VALIDAR tocando "Archivos" y "Navegador" en Inicio (no con `ventana.sh` a mano: asi no pasa por el lector). Toques: `sh /data/local/tmp/toque.sh` en event2 (ver capturas/ y CONTINUAR.md). Si sigue sin verse, revisar `ui_correr` y el orden de pila (IceWM).
3. Usuario pidio "todo nativo" para navegador y exploradores: Badwolf (WebKitGTK) y pcmanfm (GTK) ya son binarios nativos; el JS esta apagado por defecto. Si no funcionan bien tras (2), evaluar alternativas nativas livianas (p.ej. un visor propio en C sobre MuPDF para archivos; para web: netsurf-fb/dillo ya descartados por JS) — decidir con medicion de RAM.
4. Resultados de Codex por leer/aplicar: `/tmp/cx/revision-final2.txt` (revision general de C: bugs de memoria, cuelgues, rendimiento, seguridad; aplicar parches de gravedad alta/media) y `/tmp/cx/resumen-mejoras.md` (pasos 6+ no hechos: CPU/WiFi power save, min_free_kbytes/read_ahead, sueño de audio y .m4b, uid 61001 + xauth untrusted para el navegador).
5. Sin verificar nunca (necesita al usuario): audio real (golpecitos), botones fisicos, suspension profunda, arranque en frio, rotacion de logs; vigilante de sesion solo sirve con `lector-arranque` en `/system`.
6. Medir antes/despues (bateria en reposo, arranque con 2 reinicios por fastboot) solo con aprobacion del usuario para reiniciar.
7. Cosas viejas: quitar el camino `COMPILAR_EN_TABLETA=1` de `pc/desplegar.sh` y `tablet/reinicia.sh` (ya sin gcc); convertir los atajos `lector.sh/entrar.sh/red.sh/musica.sh` en `exec` y borrar `tablet/respaldo/*-viejo.*` tras un arranque en frio bueno; `.privado-redes.txt` para `revisar.sh`; carta GPL a Lenovo (usuario); `tb-7305x_*.tar.gz` (594 MB) en la raiz del repo se puede borrar.

## Reglas de seguridad
Nada de binarios Lenovo/MediaTek ni boot.img en el repo; nunca los respaldos (`~/respaldos-tablet/`); sin claves ni redes en el repo. El usuario `navegador` (uid 1001) corre Badwolf sin privilegios.

## Archivos utiles
`PLAN.md` (fases), `lector-c/ESTADO.md` y `DISENO-UI.md`, `CONTINUAR.md`, `/tmp/cx/*.txt` (salidas de Codex; /tmp puede borrarse al reiniciar la PC).
