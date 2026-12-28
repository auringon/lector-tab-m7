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
