# Diseño de la interfaz del lector (Lenovo Tab M7, 600x1024)

Especificación para implementar en `lector-c` sin interpretar nada: cada medida, fuente y color sale de las mismas llamadas que dibujan las maquetas PNG (`lector-c/maquetas/`). Fuente de verdad: `pc/ui-maquetas/maquetas.c` (se regenera todo con `sh pc/ui-maquetas/generar.sh`; este archivo es **generado**, no se edita a mano: se edita `pc/ui-maquetas/cabecera.md` o `maquetas.c`).

![hoja de contacto](maquetas/00-hoja-de-contacto.png)

## 1. Principios

1. **Papel, no pantalla**: fondo cálido claro, texto casi negro, un solo acento (terracota). De noche, fondo casi negro marrón y texto ámbar: sin azul, para no cansar la vista.
2. **Un solo acento** (`acc`) para: elemento activo, progreso, botón primario, enlaces. Todo lo demás es neutro.
3. **Plano**: sin sombras, sin degradados. La jerarquía sale de tamaño, peso y de una tarjeta (`surf`) con borde de 1 px (`line`) sobre el fondo (`bg`).
4. **Táctil**: todo lo pulsable mide ≥ 56 px de alto; separación mínima entre objetivos 8 px. Los chips se ven de 48 px pero su área táctil es de 56 (4 px extra arriba y abajo).
5. **Pocas cosas por pantalla**; lectura sin nada encima salvo un pie de 14 px.

## 2. Tipografía (fuentes ya instaladas en la tableta, verificadas con `fc-list` en el chroot)

| Uso | Fuente (archivo en `/usr/share/fonts/…` del chroot) |
|---|---|
| Interfaz | **Inter 18pt** Regular y Bold (`inter/Inter_18pt-Regular.ttf`, `inter/Inter_18pt-Bold.ttf`) |
| Lectura (por defecto) y títulos de portadas | **DejaVu Serif** y Serif Bold (`dejavu/DejaVuSerif.ttf`, `DejaVuSerif-Bold.ttf`) |
| Lectura «Sans» / «Mono» (opciones) | DejaVu Sans (`dejavu/DejaVuSans.ttf`) / DejaVu Sans Mono |
| Iconos | **NotoSans Nerd Font** (`inter/symbols.ttf`), rango Font Awesome U+F000–U+F2E0 |

Noto Sans (la normal) **no** está en la tableta; no se usa. Sin hinting, con antialias en escala de grises y posición de glifo con fracción de píxel (así se dibujaron las maquetas; con FreeType: `FT_LOAD_NO_HINTING`, `FT_Outline_Translate` con la parte fraccionaria, `FT_RENDER_MODE_NORMAL`). Interlineado de la interfaz: una sola línea por caja; la línea base se calcula como `y + h/2 + 0,364·tamaño` (centra la altura de mayúscula de Inter).

### Escala (px)

| Nombre | Fuente | px | Uso |
|---|---|---|---|
| Display | Inter Bold | 40 | solo bienvenida/pantallas vacías |
| Título | Inter Bold | 28 | título de pantalla, fecha de Inicio |
| Subtítulo | Inter Bold | 22 | título de tarjeta grande, nombre de red |
| Sección | Inter Bold | 20 | rótulos de lista («Accesos»), título de hoja |
| Énfasis | Inter Bold | 18 | botones, títulos de fila, rótulos de ajuste |
| Cuerpo | Inter Regular | 17–18 | autor, descripciones |
| Detalle | Inter Regular | 15–16 | metadatos, tiempos |
| Mínimo | Inter Regular/Bold | 14 | etiquetas de la barra inferior, pie de lectura (nada menor) |
| Lectura | DejaVu Serif | 17, 19, 21, **23**, 26, 29, 33 | cuerpo del libro; interlineado = 36 px a 23 px (≈1,57) |

## 3. Color (tokens)

| Token | Papel (claro) | Noche ámbar | Uso |
|---|---|---|---|
| `bg` | `#F6F1E7` | `#15110C` | fondo de pantalla y de lectura |
| `surf` | `#FFFDF8` | `#1F1A13` | tarjetas, barras, hojas, diálogos |
| `card` | `#EDE5D4` | `#2B241A` | botón secundario, campo de búsqueda, pista de interruptor apagado, fila presionada |
| `line` | `#D9CFBB` | `#3D3426` | bordes de 1 px, separadores, pista de progreso |
| `tx` | `#221E18` | `#E8CF9E` | texto principal e iconos |
| `tx2` | `#6A6152` | `#A8946B` | texto secundario, iconos inactivos |
| `acc` | `#B04A22` | `#F2A93B` | único acento |
| `onacc` | `#FFFFFF` | `#15110C` | texto/icono sobre `acc` |
| `accsoft` | `#F8E9DE` | `#40311A` | fondo de selección (pastilla de la barra, círculo de icono) |
| `dis` | `#A39A88` | `#6B5F47` | texto deshabilitado (decorativo, sin exigencia de contraste) |
| `press` | `#8A3917` | `#C98D2A` | `acc` presionado |

Contrastes medidos (WCAG): Papel: `tx`/`bg` 14,7 · `tx2`/`bg` 5,4 · `tx2`/`surf` 6,0 · `tx2`/`card` 4,9 · `acc`/`bg` 4,8 · `onacc`/`acc` 5,5 · `acc`/`accsoft` 4,6. Noche: `tx`/`bg` 12,4 · `tx2`/`bg` 6,4 · `tx2`/`card` 5,2 · `acc`/`bg` 9,4 · `onacc`/`acc` 9,4. Todo texto útil ≥ 4,5.

Escrim (diálogos y hojas): negro puro con opacidad 45 % (hoja) o 55 % (diálogo) sobre la pantalla. Portadas sin imagen: rectángulo gris cálido (8 tonos rotativos, ver `maquetas.c`: `CT_L`/`CT_D`), borde 1 px `line`, título en DejaVu Serif Bold 20 (o 15 en portadas pequeñas) centrado bajo un filete de 2 px.

## 4. Rejilla, forma y movimiento

- Rejilla de **8 px**; margen lateral de pantalla **24 px** (ancho útil 552); separación entre tarjetas 12–16 px; relleno interno de tarjeta 16 px.
- Radios: tarjeta/botón/campo **12–16**, hoja inferior y diálogo **24**, chip/pastilla = mitad del alto, portada grande 8, portada pequeña 4, interruptor y perilla redondos.
- Bordes: 1 px `line`; foco: 3 px `acc`; seleccionado sin borde.
- **Sombras: ninguna.** Perfecto para LCD barato y evita repintar.
- Movimiento: ninguno obligatorio; cambios de pantalla instantáneos (la tableta es lenta); la hoja y el diálogo aparecen de golpe.

## 5. Estados

| Estado | Primario | Secundario | Texto |
|---|---|---|---|
| Normal | fondo `acc`, texto `onacc` | fondo `card`, borde 1 `line`, texto `tx` | texto `acc`, sin fondo |
| Presionado | fondo `press` | fondo `line` | fondo `accsoft` |
| Deshabilitado | fondo `card`, texto `dis` | fondo `card`, borde `card`, texto `dis` | texto `dis` |

Fila de lista presionada: fondo `card`. Elemento enfocado (teclado/mando): borde 3 px `acc`. Activo en pestañas/segmentos/chips: relleno `acc` + texto `onacc` (chips y segmentos) o pastilla `accsoft` + icono y etiqueta `acc` (barra inferior). Interruptor: pista 56x32 (`acc` encendido; `card` con borde `line` apagado), perilla 24 (`onacc` / `tx2`), área táctil 80x56. Deslizante: pista 6 px, relleno `acc`, perilla de 28 px con aro de 3 px del color de fondo, área táctil 56 de alto.

## 6. Iconos

Todos de **NotoSans Nerd Font** (Font Awesome), un solo trazo relleno, tamaño 22 px en barras, 32 px en tarjetas de acceso, 34 px en el reproductor, 14–26 en contexto. Color `tx` o `tx2` (inactivo) o `acc` (activo/destacado). Puntos de código: inicio F015, biblioteca F02D, escuchar F025, historial F1DA, ajustes F013, wifi F1EB, brillo F185, navegador F0AC, archivos F07B, terminal F120, apagar F011, música F001, play F04B, pausa F04C, anterior F048, siguiente F051, retroceder 30 s F0E2 (con «30» encima), adelantar 30 s F01E, atrás F053, adelante F054, buscar F002, lista F03A, grilla F00A, tamaño de texto F031, batería F240, marcador F02E, luna F186, candado F023, cerrar F00D, check F00C, actualizar F021.

## 7. Estructura común

- **Barra de estado** (y 0–40): hora a la izquierda (Inter Bold 16), wifi + porcentaje + batería a la derecha. No se muestra en lectura.
- **Título de pantalla** (y 48–104): Inter Bold 28 a la izquierda; acciones a la derecha, objetivo 56x56.
- **Barra inferior** (y 952–1024, 5 pestañas de 120x72): Inicio, Biblioteca, Escuchar, Historial, Ajustes. WiFi, Brillo, Apagar, Navegador, Archivos y Terminal salen de Inicio (Accesos) y de Ajustes. No aparece en lectura, reproductor a pantalla completa de lectura ni diálogos.
- **Jerarquía por pantalla**: Inicio = continuar leyendo (lo más grande) > escuchando > accesos. Biblioteca = portadas. Lectura = solo texto; barras al tocar el centro. Escuchar = portada > título > progreso > botón de pausa (88 px, único elemento lleno de acento).
- **Gestos de la lectura**: tocar el tercio izquierdo/derecho = página anterior/siguiente; tocar el centro = mostrar/ocultar barras. (El centro es x 200–400.)

## 8. Maquetas

| Archivo | Pantalla |
|---|---|
| `00-hoja-de-contacto.png` | todas |
| `01-inicio.png` | Inicio |
| `02-biblioteca-grilla.png`, `03-biblioteca-lista.png` | Biblioteca |
| `04-lectura.png`, `05-lectura-barras.png`, `06-lectura-ajustes.png` | Lectura, con barras, brillo y tamaño de letra |
| `07-escuchar-reproductor.png`, `08-escuchar-biblioteca.png` | Música/Audiolibros: reproductor y «Retomar» |
| `09-wifi.png` | WiFi |
| `10-ajustes.png` | Brillo y ajustes del sistema |
| `11-apagar.png` | Apagar (confirmación) |
| `12-historial.png` | Historial |
| `13-componentes.png`, `14-sistema.png` | Estados de componentes, paleta y escala tipográfica |
| `15`–`20-*-noche.png` | Variantes Noche ámbar de Inicio, Lectura, Escuchar, Biblioteca, Ajustes de lectura, Componentes |

Pendiente de maquetar (fuera de este alcance, se resuelve con los mismos componentes): teclado en pantalla para la clave de WiFi y la terminal; Navegador, Archivos y Terminal (aplicaciones externas a pantalla completa, solo cambian el tema del marco); pantalla de «Música» (pestaña) con el mismo diseño de filas de audiolibros.
