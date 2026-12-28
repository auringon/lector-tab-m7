# Estado de lector-c (28-12-2026)

## Funciona (probado en la PC con capturas PNG; en la tableta solo hasta E2, ver abajo)
- Abrir PDF y EPUB (MuPDF), tocar a la derecha/izquierda o deslizar para pasar pagina, posicion guardada por libro
  (marca estable + pagina + %), menu con barra de pagina, brillo, letra A-/A+ (re-maqueta conservando el lugar), margen, tema, indice.
- Inicio (Leyendo actualmente, Continuar, accesos), Biblioteca (carpetas, orden natural, % leido), Historial.
- Importa de KOReader la lista de libros y el % leido la primera vez (solo lectura; abre cerca del mismo lugar).
- Musica y Audiolibros (mpv por su socket; retomar posicion guardada), WiFi (wpa_supplicant, teclado propio para la clave),
  Ajustes (brillo, tema, letra, margenes, reiniciar/apagar con confirmacion, volver a KOReader).
- Una prueba en la tableta (RSS 33 MB con un EPUB de 1027 paginas abierto; KOReader ~54 MB) antes de que se prohibieran
  mas pruebas graficas: abrio, mostro la tapa y avanzo de pagina; la captura se mezclo con KOReader por escribir a la vez
  en la pantalla (artefacto de probar en paralelo, no del lector).

## Falta
- **Rediseno visual** segun `DISENO-UI.md` (pendiente de otro agente): el aspecto actual es provisional.
- Miniaturas de tapas solo se crean al abrir el libro (idea: proceso hijo nice que las genere todas).
- PDF: sin zoom ni desplazamiento (se ajusta al ancho); sin buscar texto, sin subrayados, sin enlaces internos tocables.
- Boton de volumen para pasar pagina; modo suspension; autor/titulo de metadatos en el inicio.
- Probar en la tableta: musica real (mpv), WiFi real, apagar/reiniciar, `abrir-lector.sh` con la marca `/root/.usar-lector-c`.
- Compilar para armv7 con `pc/compilar-arm.sh` (esta pendiente incluir `lector-c/compilar.sh`).

## Como probar
`sh lector-c/pc-probar.sh ruta/guion.txt` (ver DISENO.md). No dibujar sobre la pantalla real sin permiso.

## Limitaciones de WiFi (redes abiertas)
- Los perfiles de redes abiertas no se guardan nunca: `guardar_config()` los borra antes de `SAVE_CONFIG` y no guarda si no pudo
  borrarlos o no pudo saber el tipo de algun perfil. Cada perfil abierto queda fijado al AP elegido (`bssid`).
- Se borran al dejar de usarse (`wifi_vigilar`, cada 5 s desde cualquier pantalla) y al cerrar el lector. Si el lector se cierra de golpe
  (kill -9, caida) un perfil abierto puede quedar **solo en memoria** de wpa_supplicant hasta que se reinicie la red; en disco no llega
  (salvo que otro programa haga SAVE_CONFIG). No se toco `t_red.c`/`red-evento`.
- Redes con varios AP: se muestra el AP en uso (BSSID del STATUS) o el de mas senal.

## Diseño visual (Fase 3) — implementado según `DISENO-UI.md`

- Paleta Papel / Noche ámbar (Ajustes: Papel, Noche, Automático 20:00–07:00), Inter + DejaVu Serif (lectura: Serif/Sans/Mono, 7 tamaños 17–33 px), iconos de `symbols.ttf`, formas con bordes suaves, texto sin hinting.
- Pantallas: Inicio, Biblioteca (grilla/lista, búsqueda con teclado, filtros; portadas de libros sin abrir creadas por un proceso hijo con `nice 19`), Lectura (solo texto; centro = barras; hoja de ajustes; índice + marcadores; búsqueda de texto), Escuchar (Audiolibros/Música, Retomar, reproductor con velocidad, temporizador de sueño y volumen), Historial (libros y audio), WiFi, Ajustes, diálogo Apagar/Reiniciar.
- Diseñadas aquí (no estaban en las maquetas, mismos componentes): **teclado en pantalla** (campo + 4 filas, ⇧, ⌫, 123, OK; cerrar con ×), **pestaña Música** (misma pantalla que Audiolibros con el selector segmentado), **marco de Navegador/Archivos/Terminal** (pantalla «Abriendo …» mientras arranca la ventana externa).
- Añadidos que el diseño no tenía: control de volumen en el reproductor; «Volver a KOReader» en Ajustes.
- Archivos de control: todo bajo `RUTA_CONTROL` = `/run/tableta/` (incluye `musica.sock` y el socket cliente de wpa).
- Límites: el historial de audio no tiene fecha (se ordena por el archivo de posiciones); el «Retomar»/mini reproductor toma lo que suena o la última posición guardada; las portadas de EPUB son la primera página renderizada.
- Pruebas solo en PC (`pc-probar.sh`, variables `LECTOR_HORA/BAT/POS`); capturas en `~/.cache/lector-c-prueba/capturas` (fuera del repo).

### Portadas en segundo plano (seguridad)
Los libros son datos no confiables y el lector corre como root, así que las portadas de libros sin abrir se generan en un hijo por libro (`tapas.c`):
- el padre abre el libro de solo lectura (`O_NOFOLLOW`, archivo regular) y pasa el descriptor; el hijo no abre rutas;
- el hijo fija `RLIMIT_AS` 320 MB, `CPU` 15 s, `FSIZE` 0 (no puede escribir archivos), `NOFILE` 16, `CORE` 0, `nice 19` y `PR_SET_NO_NEW_PRIVS`;
- si es root, hace `setgroups(0)`, `setgid(65534)`, `setuid(65534)` (uid numérico, no necesita /etc/passwd) y comprueba que no puede volver a root; si falla, termina sin abrir el libro;
- devuelve título, autor y miniatura por un pipe; el padre (root) valida tamaños y escribe la caché;
- el padre mata al hijo a los 20 s. Un libro a la vez.
Verificado en la PC (usuario normal: límites y pipe); el cambio de uid solo se puede probar en la tableta (el hijo requiere poder leer `/usr/share/fonts/dejavu` y libmupdf, que son de lectura pública).
- Descriptores y memoria: el hijo reubica el libro en el fd 3 y el pipe en el 4, cierra todo lo demás (bucle hasta 1024; `close_range` no está en todos los kernels/musl), apunta 0/1/2 a /dev/null y hace `shmdt` del SHM de X antes de tocar el libro.
- seccomp (x86_64 y ARM, BPF a mano, sin dependencias): niega con EPERM `socket, connect, bind, socketpair, sendto, ptrace, execve, execveat, kill`; arquitectura distinta = KILL. En otras arquitecturas no hay filtro (limitación). Solo se probó en la PC (x86_64); en ARM compila pero no se ha ejecutado.
