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

---

# Medidas por pantalla

Generado por `pc/ui-maquetas/maquetas.c` a partir de las mismas llamadas que dibujan las maquetas PNG: lo que dice aquí es exactamente lo que se ve en `lector-c/maquetas/`. Origen (0,0) arriba a la izquierda, píxeles lógicos de 600x1024. Texto: la caja (x,y,w,h) se centra en vertical por la altura de mayúscula (línea base = y + h/2 + 0,364·tamaño); `izq`/`centro`/`der` alinean dentro de la caja y se recorta con «…» si no cabe. Iconos: el glifo se centra por su caja en el punto indicado. Las pantallas en tema noche usan los mismos tokens con la paleta Noche ámbar.

## Inicio — `01-inicio.png`
| barra-estado-hora | 24,0 | 100x40 | Inter Bold 16px | #221E18 `tx` | "21:47" izq |
| barra-estado-wifi | centro 462,20 | 18px | icono U+F1EB | #221E18 `tx` | |
| barra-estado-bateria-% | 482,0 | 64x40 | Inter Regular 16px | #221E18 `tx` | "86 %" der |
| barra-estado-bateria-icono | centro 566,20 | 22px | icono U+F240 | #221E18 `tx` | |

**Cabecera**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| saludo | 24,52 | 400x28 | Inter Regular 18px | #6A6152 `tx2` | "Buenas noches" izq |
| fecha | 24,80 | 552x44 | Inter Bold 28px | #221E18 `tx` | "Domingo 27 de diciembre" izq |

**Tarjeta Continuar leyendo**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| tarjeta-continuar | 24,144 | 552x232 | r16 | #FFFDF8 `surf` | #D9CFBB |
| tarjeta-portada | 40,160 | 120x180 | r8 | portada real o gris `#CFC8BA` (rotar 8 tonos) | borde 1px `line`; progreso no |
| tarjeta-rotulo | 184,160 | 376x24 | Inter Bold 15px | #B04A22 `acc` | "Continuar leyendo" izq |
| tarjeta-titulo | 184,188 | 376x32 | Inter Bold 22px | #221E18 `tx` | "Don Quijote de la Mancha" izq |
| tarjeta-autor | 184,220 | 376x26 | Inter Regular 17px | #6A6152 `tx2` | "Miguel de Cervantes" izq |
| tarjeta-progreso | 184,262 | 376x6 | r3 | #D9CFBB `line` | - |
| tarjeta-detalle | 184,274 | 376x24 | Inter Regular 16px | #6A6152 `tx2` | "Capítulo 7 · 42 %" izq |
| tarjeta-boton-continuar | 184,304 | 376x56 | r12 | #B04A22 `acc` | - |
| tarjeta-boton-continuar-icono | centro 323.872,332 | 20px | icono U+F04B | #FFFFFF `onacc` | |
| tarjeta-boton-continuar-texto | 343.872,304 | 90.2559x56 | Inter Bold 18px | #FFFFFF `onacc` | "Continuar" izq |

**Mini reproductor**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| mini-fondo | 24,392 | 552x96 | r16 | #FFFDF8 `surf` | #D9CFBB |
| mini-portada | 40,408 | 64x64 | r4 | portada real o gris `#AFA99B` (rotar 8 tonos) | borde 1px `line`; progreso no |
| mini-titulo | 120,404 | 370x28 | Inter Bold 18px | #221E18 `tx` | "Cartas desde el faro" izq |
| mini-detalle | 120,432 | 370x24 | Inter Regular 15px | #6A6152 `tx2` | "Cap. 3 · quedan 3 h 41 min" izq |
| mini-progreso | 120,462 | 370x4 | r2 | #D9CFBB `line` | - |
| mini-boton-play | 504,412 | 56x56 | r28 | #B04A22 `acc` | - |
| mini-icono-play | centro 534,440 | 22px | icono U+F04B | #FFFFFF `onacc` | |

**Accesos (cuadrícula 3x3, tarjeta 176x112, separación 12)**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| accesos-rotulo | 24,504 | 300x32 | Inter Bold 20px | #221E18 `tx` | "Accesos" izq |
| acceso-Biblioteca | 24,548 | 176x112 | r16 | #FFFDF8 `surf` | #D9CFBB |
| acceso-Biblioteca-icono | centro 60,588 | 32px | icono U+F02D | #221E18 `tx` | |
| acceso-Biblioteca-etiqueta | 40,616 | 144x28 | Inter Bold 17px | #221E18 `tx` | "Biblioteca" izq |
| acceso-Audiolibros | 212,548 | 176x112 | r16 | #FFFDF8 `surf` | #D9CFBB |
| acceso-Audiolibros-icono | centro 248,588 | 32px | icono U+F025 | #221E18 `tx` | |
| acceso-Audiolibros-etiqueta | 228,616 | 144x28 | Inter Bold 17px | #221E18 `tx` | "Audiolibros" izq |
| acceso-Música | 400,548 | 176x112 | r16 | #FFFDF8 `surf` | #D9CFBB |
| acceso-Música-icono | centro 436,588 | 32px | icono U+F001 | #221E18 `tx` | |
| acceso-Música-etiqueta | 416,616 | 144x28 | Inter Bold 17px | #221E18 `tx` | "Música" izq |
| acceso-WiFi | 24,672 | 176x112 | r16 | #FFFDF8 `surf` | #D9CFBB |
| acceso-WiFi-icono | centro 60,712 | 32px | icono U+F1EB | #221E18 `tx` | |
| acceso-WiFi-etiqueta | 40,740 | 144x28 | Inter Bold 17px | #221E18 `tx` | "WiFi" izq |
| acceso-Brillo | 212,672 | 176x112 | r16 | #FFFDF8 `surf` | #D9CFBB |
| acceso-Brillo-icono | centro 248,712 | 32px | icono U+F185 | #221E18 `tx` | |
| acceso-Brillo-etiqueta | 228,740 | 144x28 | Inter Bold 17px | #221E18 `tx` | "Brillo" izq |
| acceso-Navegador | 400,672 | 176x112 | r16 | #FFFDF8 `surf` | #D9CFBB |
| acceso-Navegador-icono | centro 436,712 | 32px | icono U+F0AC | #221E18 `tx` | |
| acceso-Navegador-etiqueta | 416,740 | 144x28 | Inter Bold 17px | #221E18 `tx` | "Navegador" izq |
| acceso-Archivos | 24,796 | 176x112 | r16 | #FFFDF8 `surf` | #D9CFBB |
| acceso-Archivos-icono | centro 60,836 | 32px | icono U+F07B | #221E18 `tx` | |
| acceso-Archivos-etiqueta | 40,864 | 144x28 | Inter Bold 17px | #221E18 `tx` | "Archivos" izq |
| acceso-Terminal | 212,796 | 176x112 | r16 | #FFFDF8 `surf` | #D9CFBB |
| acceso-Terminal-icono | centro 248,836 | 32px | icono U+F120 | #221E18 `tx` | |
| acceso-Terminal-etiqueta | 228,864 | 144x28 | Inter Bold 17px | #221E18 `tx` | "Terminal" izq |
| acceso-Apagar | 400,796 | 176x112 | r16 | #FFFDF8 `surf` | #D9CFBB |
| acceso-Apagar-icono | centro 436,836 | 32px | icono U+F011 | #B04A22 `acc` | |
| acceso-Apagar-etiqueta | 416,864 | 144x28 | Inter Bold 17px | #221E18 `tx` | "Apagar" izq |

**Barra inferior (5 pestañas, 120x72, fija)**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| nav-fondo | 0,952 | 600x72 | - | #FFFDF8 `surf` | línea superior 1px `line` |
| nav-0-pastilla-activa | 28,959 | 64x32 | r16 | #F8E9DE `accsoft` | - |
| nav-0-icono | centro 60,975 | 22px | icono U+F015 | #B04A22 `acc` | |
| nav-0-etiqueta | 0,994 | 120x20 | Inter Bold 14px | #B04A22 `acc` | "Inicio" centro |
| nav-1-icono | centro 180,975 | 22px | icono U+F02D | #6A6152 `tx2` | |
| nav-1-etiqueta | 120,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Biblioteca" centro |
| nav-2-icono | centro 300,975 | 22px | icono U+F025 | #6A6152 `tx2` | |
| nav-2-etiqueta | 240,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Escuchar" centro |
| nav-3-icono | centro 420,975 | 22px | icono U+F1DA | #6A6152 `tx2` | |
| nav-3-etiqueta | 360,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Historial" centro |
| nav-4-icono | centro 540,975 | 22px | icono U+F013 | #6A6152 `tx2` | |
| nav-4-etiqueta | 480,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Ajustes" centro |

## Biblioteca (grilla) — `02-biblioteca-grilla.png`
| barra-estado-hora | 24,0 | 100x40 | Inter Bold 16px | #221E18 `tx` | "21:47" izq |
| barra-estado-wifi | centro 462,20 | 18px | icono U+F1EB | #221E18 `tx` | |
| barra-estado-bateria-% | 482,0 | 64x40 | Inter Regular 16px | #221E18 `tx` | "86 %" der |
| barra-estado-bateria-icono | centro 566,20 | 22px | icono U+F240 | #221E18 `tx` | |
| titulo-pantalla | 24,48 | 360x56 | Inter Bold 28px | #221E18 `tx` | "Biblioteca" izq |

**Cabecera**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| alternar-vista | 464,48 | 112x56 | r12 | #EDE5D4 `card` | #D9CFBB |
| alternar-activo | 468,52 | 52x48 | r8 | #F8E9DE `accsoft` | - |
| alternar-icono-grilla | centro 494,76 | 22px | icono U+F00A | #B04A22 `acc` | |
| alternar-icono-lista | centro 548,76 | 22px | icono U+F03A | #6A6152 `tx2` | |
| busqueda | 24,112 | 552x56 | r12 | #EDE5D4 `card` | #D9CFBB |
| busqueda-icono | centro 52,140 | 20px | icono U+F002 | #6A6152 `tx2` | |
| busqueda-texto | 80,112 | 480x56 | Inter Regular 18px | #6A6152 `tx2` | "Buscar título o autor" izq |

**Filtros (chips 48 de alto, área táctil 56)**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| filtro-0 | 24,184 | 109x48 | r24 | #B04A22 `acc` | - |
| filtro-1 | 141,184 | 116x48 | r24 | #EDE5D4 `card` | #D9CFBB |
| filtro-2 | 265,184 | 113x48 | r24 | #EDE5D4 `card` | #D9CFBB |
| filtro-3 | 386,184 | 143x48 | r24 | #EDE5D4 `card` | #D9CFBB |

**Grilla de portadas (3 columnas de 168x252, separación horizontal 24, vertical 16; título 2 líneas + autor)**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| grilla-0-portada | 24,252 | 168x252 | r8 | portada real o gris `#CFC8BA` (rotar 8 tonos) | borde 1px `line`; progreso barra 4px |
| grilla-0-titulo | 24,512 | 168x40 | Inter Bold 16px, interlineado 20 | #221E18 `tx` | máx 2 líneas, izq |
| grilla-0-autor | 24,552 | 168x18 | Inter Regular 14px | #6A6152 `tx2` | "Miguel de Cervantes" izq |
| grilla-1-portada | 216,252 | 168x252 | r8 | portada real o gris `#BDB6A8` (rotar 8 tonos) | borde 1px `line`; progreso barra 4px |
| grilla-1-titulo | 216,512 | 168x40 | Inter Bold 16px, interlineado 20 | #221E18 `tx` | máx 2 líneas, izq |
| grilla-1-autor | 216,552 | 168x18 | Inter Regular 14px | #6A6152 `tx2` | "Ismael Duarte" izq |
| grilla-2-portada | 408,252 | 168x252 | r8 | portada real o gris `#D9D3C6` (rotar 8 tonos) | borde 1px `line`; progreso no |
| grilla-2-titulo | 408,512 | 168x40 | Inter Bold 16px, interlineado 20 | #221E18 `tx` | máx 2 líneas, izq |
| grilla-2-autor | 408,552 | 168x18 | Inter Regular 14px | #6A6152 `tx2` | "Lía Ferraz" izq |
| grilla-3-portada | 24,586 | 168x252 | r8 | portada real o gris `#AFA99B` (rotar 8 tonos) | borde 1px `line`; progreso barra 4px |
| grilla-3-titulo | 24,846 | 168x40 | Inter Bold 16px, interlineado 20 | #221E18 `tx` | máx 2 líneas, izq |
| grilla-3-autor | 24,886 | 168x18 | Inter Regular 14px | #6A6152 `tx2` | "Tomás Arce" izq |
| grilla-4-portada | 216,586 | 168x252 | r8 | portada real o gris `#E0DACD` (rotar 8 tonos) | borde 1px `line`; progreso no |
| grilla-4-titulo | 216,846 | 168x40 | Inter Bold 16px, interlineado 20 | #221E18 `tx` | máx 2 líneas, izq |
| grilla-4-autor | 216,886 | 168x18 | Inter Regular 14px | #6A6152 `tx2` | "Irene Valdés" izq |
| grilla-5-portada | 408,586 | 168x252 | r8 | portada real o gris `#B9B3A5` (rotar 8 tonos) | borde 1px `line`; progreso barra 4px |
| grilla-5-titulo | 408,846 | 168x40 | Inter Bold 16px, interlineado 20 | #221E18 `tx` | máx 2 líneas, izq |
| grilla-5-autor | 408,886 | 168x18 | Inter Regular 14px | #6A6152 `tx2` | "Camilo Rey" izq |

**Barra inferior (5 pestañas, 120x72, fija)**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| nav-fondo | 0,952 | 600x72 | - | #FFFDF8 `surf` | línea superior 1px `line` |
| nav-0-icono | centro 60,975 | 22px | icono U+F015 | #6A6152 `tx2` | |
| nav-0-etiqueta | 0,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Inicio" centro |
| nav-1-pastilla-activa | 148,959 | 64x32 | r16 | #F8E9DE `accsoft` | - |
| nav-1-icono | centro 180,975 | 22px | icono U+F02D | #B04A22 `acc` | |
| nav-1-etiqueta | 120,994 | 120x20 | Inter Bold 14px | #B04A22 `acc` | "Biblioteca" centro |
| nav-2-icono | centro 300,975 | 22px | icono U+F025 | #6A6152 `tx2` | |
| nav-2-etiqueta | 240,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Escuchar" centro |
| nav-3-icono | centro 420,975 | 22px | icono U+F1DA | #6A6152 `tx2` | |
| nav-3-etiqueta | 360,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Historial" centro |
| nav-4-icono | centro 540,975 | 22px | icono U+F013 | #6A6152 `tx2` | |
| nav-4-etiqueta | 480,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Ajustes" centro |

## Biblioteca (lista) — `03-biblioteca-lista.png`
| barra-estado-hora | 24,0 | 100x40 | Inter Bold 16px | #221E18 `tx` | "21:47" izq |
| barra-estado-wifi | centro 462,20 | 18px | icono U+F1EB | #221E18 `tx` | |
| barra-estado-bateria-% | 482,0 | 64x40 | Inter Regular 16px | #221E18 `tx` | "86 %" der |
| barra-estado-bateria-icono | centro 566,20 | 22px | icono U+F240 | #221E18 `tx` | |
| titulo-pantalla | 24,48 | 360x56 | Inter Bold 28px | #221E18 `tx` | "Biblioteca" izq |

**Cabecera**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| alternar-vista | 464,48 | 112x56 | r12 | #EDE5D4 `card` | #D9CFBB |
| alternar-activo | 520,52 | 52x48 | r8 | #F8E9DE `accsoft` | - |
| alternar-icono-grilla | centro 494,76 | 22px | icono U+F00A | #6A6152 `tx2` | |
| alternar-icono-lista | centro 548,76 | 22px | icono U+F03A | #B04A22 `acc` | |
| busqueda | 24,112 | 552x56 | r12 | #EDE5D4 `card` | #D9CFBB |
| busqueda-icono | centro 52,140 | 20px | icono U+F002 | #6A6152 `tx2` | |
| busqueda-texto | 80,112 | 480x56 | Inter Regular 18px | #6A6152 `tx2` | "Buscar título o autor" izq |

**Filtros (chips 48 de alto, área táctil 56)**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| filtro-0 | 24,184 | 109x48 | r24 | #B04A22 `acc` | - |
| filtro-1 | 141,184 | 116x48 | r24 | #EDE5D4 `card` | #D9CFBB |
| filtro-2 | 265,184 | 113x48 | r24 | #EDE5D4 `card` | #D9CFBB |
| filtro-3 | 386,184 | 143x48 | r24 | #EDE5D4 `card` | #D9CFBB |

**Lista (filas de 96, portada 56x84, separador 1px desde x=96)**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| fila-0-portada | 24,254 | 56x84 | r4 | portada real o gris `#CFC8BA` (rotar 8 tonos) | borde 1px `line`; progreso barra 4px |
| fila-0-titulo | 96,260 | 392x28 | Inter Bold 19px | #221E18 `tx` | "Don Quijote de la Mancha" izq |
| fila-0-autor | 96,288 | 392x24 | Inter Regular 16px | #6A6152 `tx2` | "Miguel de Cervantes" izq |
| fila-0-meta | 96,312 | 392x22 | Inter Regular 15px | #6A6152 `tx2` | "EPUB · Leyendo" izq |
| fila-0-porcentaje | 496,260 | 80x28 | Inter Bold 17px | #B04A22 `acc` | "42 %" der |
| fila-1-portada | 24,350 | 56x84 | r4 | portada real o gris `#BDB6A8` (rotar 8 tonos) | borde 1px `line`; progreso barra 4px |
| fila-1-titulo | 96,356 | 392x28 | Inter Bold 19px | #221E18 `tx` | "Cartas desde el faro" izq |
| fila-1-autor | 96,384 | 392x24 | Inter Regular 16px | #6A6152 `tx2` | "Ismael Duarte" izq |
| fila-1-meta | 96,408 | 392x22 | Inter Regular 15px | #6A6152 `tx2` | "PDF · Leyendo" izq |
| fila-1-porcentaje | 496,356 | 80x28 | Inter Bold 17px | #B04A22 `acc` | "25 %" der |
| fila-2-portada | 24,446 | 56x84 | r4 | portada real o gris `#D9D3C6` (rotar 8 tonos) | borde 1px `line`; progreso no |
| fila-2-titulo | 96,452 | 392x28 | Inter Bold 19px | #221E18 `tx` | "Atlas de nubes menores" izq |
| fila-2-autor | 96,480 | 392x24 | Inter Regular 16px | #6A6152 `tx2` | "Lía Ferraz" izq |
| fila-2-meta | 96,504 | 392x22 | Inter Regular 15px | #6A6152 `tx2` | "EPUB · Sin leer" izq |
| fila-3-portada | 24,542 | 56x84 | r4 | portada real o gris `#AFA99B` (rotar 8 tonos) | borde 1px `line`; progreso barra 4px |
| fila-3-titulo | 96,548 | 392x28 | Inter Bold 19px | #221E18 `tx` | "Manual de la paciencia" izq |
| fila-3-autor | 96,576 | 392x24 | Inter Regular 16px | #6A6152 `tx2` | "Tomás Arce" izq |
| fila-3-meta | 96,600 | 392x22 | Inter Regular 15px | #6A6152 `tx2` | "EPUB · Leyendo" izq |
| fila-3-porcentaje | 496,548 | 80x28 | Inter Bold 17px | #B04A22 `acc` | "80 %" der |
| fila-4-portada | 24,638 | 56x84 | r4 | portada real o gris `#E0DACD` (rotar 8 tonos) | borde 1px `line`; progreso no |
| fila-4-titulo | 96,644 | 392x28 | Inter Bold 19px | #221E18 `tx` | "Los años de sal" izq |
| fila-4-autor | 96,672 | 392x24 | Inter Regular 16px | #6A6152 `tx2` | "Irene Valdés" izq |
| fila-4-meta | 96,696 | 392x22 | Inter Regular 15px | #6A6152 `tx2` | "PDF · Sin leer" izq |
| fila-5-portada | 24,734 | 56x84 | r4 | portada real o gris `#B9B3A5` (rotar 8 tonos) | borde 1px `line`; progreso barra 4px |
| fila-5-titulo | 96,740 | 392x28 | Inter Bold 19px | #221E18 `tx` | "Pequeña historia del tiempo" izq |
| fila-5-autor | 96,768 | 392x24 | Inter Regular 16px | #6A6152 `tx2` | "Camilo Rey" izq |
| fila-5-meta | 96,792 | 392x22 | Inter Regular 15px | #6A6152 `tx2` | "EPUB · Leyendo" izq |
| fila-5-porcentaje | 496,740 | 80x28 | Inter Bold 17px | #B04A22 `acc` | "10 %" der |
| fila-6-portada | 24,830 | 56x84 | r4 | portada real o gris `#C6BFB0` (rotar 8 tonos) | borde 1px `line`; progreso no |
| fila-6-titulo | 96,836 | 392x28 | Inter Bold 19px | #221E18 `tx` | "La casa de los espejos" izq |
| fila-6-autor | 96,864 | 392x24 | Inter Regular 16px | #6A6152 `tx2` | "Nora Beltrán" izq |
| fila-6-meta | 96,888 | 392x22 | Inter Regular 15px | #6A6152 `tx2` | "EPUB · Terminado" izq |

**Barra inferior (5 pestañas, 120x72, fija)**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| nav-fondo | 0,952 | 600x72 | - | #FFFDF8 `surf` | línea superior 1px `line` |
| nav-0-icono | centro 60,975 | 22px | icono U+F015 | #6A6152 `tx2` | |
| nav-0-etiqueta | 0,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Inicio" centro |
| nav-1-pastilla-activa | 148,959 | 64x32 | r16 | #F8E9DE `accsoft` | - |
| nav-1-icono | centro 180,975 | 22px | icono U+F02D | #B04A22 `acc` | |
| nav-1-etiqueta | 120,994 | 120x20 | Inter Bold 14px | #B04A22 `acc` | "Biblioteca" centro |
| nav-2-icono | centro 300,975 | 22px | icono U+F025 | #6A6152 `tx2` | |
| nav-2-etiqueta | 240,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Escuchar" centro |
| nav-3-icono | centro 420,975 | 22px | icono U+F1DA | #6A6152 `tx2` | |
| nav-3-etiqueta | 360,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Historial" centro |
| nav-4-icono | centro 540,975 | 22px | icono U+F013 | #6A6152 `tx2` | |
| nav-4-etiqueta | 480,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Ajustes" centro |

## Lectura (sin barras) — `04-lectura.png`

**Página de lectura (sin barras)**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| pagina-cabecera | 40,20 | 520x24 | Inter Regular 14px | #6A6152 `tx2` | "Capítulo I · Que trata de la condición del famoso hidalgo" izq |
| pagina-texto | 40,64 | 520x912 | DejaVu Serif 23px, interlineado 36 | #221E18 `tx` | justificado, última línea a la izquierda; sangría de párrafo 0 |
| pie-pagina | 40,992 | 300x24 | Inter Regular 14px | #6A6152 `tx2` | "pág. 142 de 338" izq |
| pie-porcentaje | 460,992 | 100x24 | Inter Regular 14px | #6A6152 `tx2` | "42 %" der |
| pie-progreso | 0,1021 | 600x3 (relleno 42 % = 252px) | - | `line` / `acc` | |

## Lectura (barras visibles) — `05-lectura-barras.png`

**Barra superior (aparece al tocar el centro; 600x72)**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| sup-volver | centro 36,36 | 22px | icono U+F053 | #221E18 `tx` | |
| sup-titulo | 80,0 | 376x72 | Inter Bold 18px | #221E18 `tx` | "Don Quijote de la Mancha" centro |
| sup-marcador | centro 492,36 | 22px | icono U+F02E | #B04A22 `acc` | |
| sup-indice | centro 548,36 | 22px | icono U+F03A | #221E18 `tx` | |

**Barra inferior (600x168 desde y=856)**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| inf-pagina-pista | 24,889 | 552x6 | r3 | #D9CFBB `line` | - |
| inf-pagina-relleno | 24,889 | 234.08x6 | r3 | #B04A22 `acc` | - |
| inf-pagina-perilla | 244.08,878 | 28x28 | r14 | #B04A22 `acc` | - |
| inf-capitulo | 24,920 | 400x24 | Inter Regular 15px | #6A6152 `tx2` | "Capítulo I · pág. 142 de 338" izq |
| inf-porcentaje | 476,920 | 100x24 | Inter Bold 15px | #221E18 `tx` | "42 %" der |
| inf-Índice-icono | centro 75,972 | 24px | icono U+F03A | #221E18 `tx` | |
| inf-Índice-etiqueta | 0,994 | 150x20 | Inter Regular 14px | #6A6152 `tx2` | "Índice" centro |
| inf-Buscar-icono | centro 225,972 | 24px | icono U+F002 | #221E18 `tx` | |
| inf-Buscar-etiqueta | 150,994 | 150x20 | Inter Regular 14px | #6A6152 `tx2` | "Buscar" centro |
| inf-Brillo-icono | centro 375,972 | 24px | icono U+F185 | #221E18 `tx` | |
| inf-Brillo-etiqueta | 300,994 | 150x20 | Inter Regular 14px | #6A6152 `tx2` | "Brillo" centro |
| inf-Texto-icono | centro 525,972 | 24px | icono U+F031 | #B04A22 `acc` | |
| inf-Texto-etiqueta | 450,994 | 150x20 | Inter Regular 14px | #B04A22 `acc` | "Texto" centro |

## Lectura (brillo y tamaño de letra) — `06-lectura-ajustes.png`

**Hoja inferior de ajustes de lectura (y=520..1024, esquinas superiores r24, escrim negro 45 %)**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| hoja-fondo | 0,520 | 600x504 | r24 arriba | #FFFDF8 `surf` | |
| hoja-titulo | 24,548 | 400x44 | Inter Bold 20px | #221E18 `tx` | "Ajustes de lectura" izq |
| hoja-cerrar | centro 548,570 | 22px | icono U+F00D | #6A6152 `tx2` | |
| brillo-rotulo | 24,600 | 300x28 | Inter Bold 17px | #221E18 `tx` | "Brillo" izq |
| brillo-valor | 436,600 | 140x28 | Inter Regular 17px | #6A6152 `tx2` | "62 %" der |
| brillo-icono-min | centro 36,654 | 14px | icono U+F185 | #6A6152 `tx2` | |
| brillo-icono-max | centro 564,654 | 26px | icono U+F185 | #6A6152 `tx2` | |
| brillo-pista | 64,651 | 472x6 | r3 | #D9CFBB `line` | - |
| brillo-relleno | 64,651 | 289.28x6 | r3 | #B04A22 `acc` | - |
| brillo-perilla | 339.28,640 | 28x28 | r14 | #B04A22 `acc` | - |
| tam-rotulo | 24,692 | 300x28 | Inter Bold 17px | #221E18 `tx` | "Tamaño de letra" izq |
| tam-valor | 436,692 | 140x28 | Inter Regular 17px | #6A6152 `tx2` | "23 px" der |
| tam-menos | 24,722 | 72x56 | r12 | #EDE5D4 `card` | #D9CFBB |
| tam-menos-texto | 24,722 | 72x56 | Inter Bold 18px | #221E18 `tx` | "A−" centro |
| tam-mas | 504,722 | 72x56 | r12 | #EDE5D4 `card` | #D9CFBB |
| tam-mas-texto | 504,722 | 72x56 | Inter Bold 24px | #221E18 `tx` | "A+" centro |
| tam-pasos | centros x=128+57.33*k, y=750 | 7 puntos (8px; activo 18px `acc`) | tamaños 17,19,21,23,26,29,33 px | | |
| fuente-rotulo | 24,796 | 300x28 | Inter Bold 17px | #221E18 `tx` | "Tipografía" izq |
| fuente-serif | 24,828 | 72x48 | r24 | #B04A22 `acc` | - |
| fuente-sans | 124,828 | 74x48 | r24 | #EDE5D4 `card` | #D9CFBB |
| fuente-mono | 220,828 | 79x48 | r24 | #EDE5D4 `card` | #D9CFBB |
| tema-rotulo | 24,892 | 300x28 | Inter Bold 17px | #221E18 `tx` | "Tema" izq |
| tema-fondo | 24,924 | 552x56 | r14 | #EDE5D4 `card` | #D9CFBB |
| tema-0 | 28,928 | 181x48 | r10 | #B04A22 `acc` | - |
| tema-segmentos | 24,924 | 3 x 184 x 56 | Inter Bold 17px | activo `acc`/`onacc` | |

## Escuchar: reproductor — `07-escuchar-reproductor.png`
| barra-estado-hora | 24,0 | 100x40 | Inter Bold 16px | #221E18 `tx` | "21:47" izq |
| barra-estado-wifi | centro 462,20 | 18px | icono U+F1EB | #221E18 `tx` | |
| barra-estado-bateria-% | 482,0 | 64x40 | Inter Regular 16px | #221E18 `tx` | "86 %" der |
| barra-estado-bateria-icono | centro 566,20 | 22px | icono U+F240 | #221E18 `tx` | |

**Cabecera**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| volver | centro 36,76 | 22px | icono U+F053 | #221E18 `tx` | |
| titulo | 80,48 | 440x56 | Inter Bold 18px | #221E18 `tx` | "Escuchando" centro |
| capitulos | centro 548,76 | 22px | icono U+F03A | #221E18 `tx` | |

**Portada y datos**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| portada | 120,128 | 360x360 | r8 | portada real o gris `#BDB6A8` (rotar 8 tonos) | borde 1px `line`; progreso no |
| titulo-obra | 24,508 | 552x40 | Inter Bold 26px | #221E18 `tx` | "Cartas desde el faro" centro |
| autor | 24,548 | 552x28 | Inter Regular 18px | #6A6152 `tx2` | "Ismael Duarte · voz de Lucía Pons" centro |
| capitulo | 24,580 | 552x26 | Inter Bold 17px | #B04A22 `acc` | "Capítulo 3 · El primer invierno" centro |

**Progreso**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| progreso-pista | 24,647 | 552x6 | r3 | #D9CFBB `line` | - |
| progreso-relleno | 24,647 | 145x6 | r3 | #B04A22 `acc` | - |
| progreso-perilla | 155,636 | 28x28 | r14 | #B04A22 `acc` | - |
| tiempo-actual | 24,680 | 200x24 | Inter Regular 15px | #6A6152 `tx2` | "1:12:08" izq |
| tiempo-restante | 376,680 | 200x24 | Inter Regular 15px | #6A6152 `tx2` | "−3:41:20" der |

**Controles (centros y=770)**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| anterior | centro 112,770 | 26px | icono U+F048 | #221E18 `tx` | |
| atras30 | centro 200,770 | 34px | icono U+F0E2 | #221E18 `tx` | |
| atras30-num | 184,756 | 32x28 | Inter Bold 14px | #221E18 `tx` | "30" centro |
| play | 256,726 | 88x88 | r44 | #B04A22 `acc` | - |
| play-icono | centro 300,770 | 34px | icono U+F04C | #FFFFFF `onacc` | |
| adelante30 | centro 400,770 | 34px | icono U+F01E | #221E18 `tx` | |
| adelante30-num | 384,756 | 32x28 | Inter Bold 14px | #221E18 `tx` | "30" centro |
| siguiente | centro 488,770 | 26px | icono U+F051 | #221E18 `tx` | |

**Atajos (3 botones 168x56)**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| velocidad | 24,846 | 168x56 | r12 | #EDE5D4 `card` | #D9CFBB |
| velocidad-texto | 84.1597,846 | 51.6807x56 | Inter Bold 18px | #221E18 `tx` | "1,25×" izq |
| dormir | 216,846 | 168x56 | r12 | #EDE5D4 `card` | #D9CFBB |
| dormir-icono | centro 265.35,874 | 20px | icono U+F186 | #221E18 `tx` | |
| dormir-texto | 285.35,846 | 63.2998x56 | Inter Bold 18px | #221E18 `tx` | "Dormir" izq |
| capitulos-btn | 408,846 | 168x56 | r12 | #EDE5D4 `card` | #D9CFBB |
| capitulos-btn-icono | centro 445.568,874 | 20px | icono U+F03A | #221E18 `tx` | |
| capitulos-btn-texto | 465.568,846 | 86.8633x56 | Inter Bold 18px | #221E18 `tx` | "Capítulos" izq |

**Barra inferior (5 pestañas, 120x72, fija)**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| nav-fondo | 0,952 | 600x72 | - | #FFFDF8 `surf` | línea superior 1px `line` |
| nav-0-icono | centro 60,975 | 22px | icono U+F015 | #6A6152 `tx2` | |
| nav-0-etiqueta | 0,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Inicio" centro |
| nav-1-icono | centro 180,975 | 22px | icono U+F02D | #6A6152 `tx2` | |
| nav-1-etiqueta | 120,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Biblioteca" centro |
| nav-2-pastilla-activa | 268,959 | 64x32 | r16 | #F8E9DE `accsoft` | - |
| nav-2-icono | centro 300,975 | 22px | icono U+F025 | #B04A22 `acc` | |
| nav-2-etiqueta | 240,994 | 120x20 | Inter Bold 14px | #B04A22 `acc` | "Escuchar" centro |
| nav-3-icono | centro 420,975 | 22px | icono U+F1DA | #6A6152 `tx2` | |
| nav-3-etiqueta | 360,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Historial" centro |
| nav-4-icono | centro 540,975 | 22px | icono U+F013 | #6A6152 `tx2` | |
| nav-4-etiqueta | 480,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Ajustes" centro |

## Escuchar: audiolibros y retomar — `08-escuchar-biblioteca.png`
| barra-estado-hora | 24,0 | 100x40 | Inter Bold 16px | #221E18 `tx` | "21:47" izq |
| barra-estado-wifi | centro 462,20 | 18px | icono U+F1EB | #221E18 `tx` | |
| barra-estado-bateria-% | 482,0 | 64x40 | Inter Regular 16px | #221E18 `tx` | "86 %" der |
| barra-estado-bateria-icono | centro 566,20 | 22px | icono U+F240 | #221E18 `tx` | |
| titulo-pantalla | 24,48 | 360x56 | Inter Bold 28px | #221E18 `tx` | "Escuchar" izq |

**Pestañas Audiolibros | Música (segmentado 552x56)**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| tabs-fondo | 24,112 | 552x56 | r14 | #EDE5D4 `card` | #D9CFBB |
| tabs-activa | 28,116 | 270x48 | r10 | #B04A22 `acc` | - |
| tab-audiolibros | 28,112 | 270x56 | Inter Bold 17px | #FFFFFF `onacc` | "Audiolibros" centro |
| tab-musica | 300,112 | 272x56 | Inter Bold 17px | #221E18 `tx` | "Música" centro |

**Tarjeta Retomar**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| retomar-fondo | 24,184 | 552x192 | r16 | #FFFDF8 `surf` | #D9CFBB |
| retomar-portada | 40,200 | 128x128 | r8 | portada real o gris `#BDB6A8` (rotar 8 tonos) | borde 1px `line`; progreso no |
| retomar-rotulo | 188,200 | 372x24 | Inter Bold 15px | #B04A22 `acc` | "Retomar" izq |
| retomar-titulo | 188,226 | 372x32 | Inter Bold 22px | #221E18 `tx` | "Cartas desde el faro" izq |
| retomar-detalle | 188,260 | 372x24 | Inter Regular 15px | #6A6152 `tx2` | "Cap. 3 · 1:12:08 de 4:53:28" izq |
| retomar-progreso | 188,290 | 372x6 | r3 | #D9CFBB `line` | - |
| retomar-boton | 188,304 | 372x56 | r12 | #B04A22 `acc` | - |
| retomar-boton-icono | centro 327.212,332 | 20px | icono U+F04B | #FFFFFF `onacc` | |
| retomar-boton-texto | 347.212,304 | 87.5752x56 | Inter Bold 18px | #FFFFFF `onacc` | "Reanudar" izq |
| lista-rotulo | 24,392 | 400x32 | Inter Bold 20px | #221E18 `tx` | "Audiolibros" izq |

**Filas (88 de alto, portada 64x64)**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| fila-0-portada | 24,448 | 64x64 | r4 | portada real o gris `#BDB6A8` (rotar 8 tonos) | borde 1px `line`; progreso no |
| fila-0-titulo | 104,444 | 380x28 | Inter Bold 18px | #221E18 `tx` | "Cartas desde el faro" izq |
| fila-0-autor | 104,472 | 380x24 | Inter Regular 15px | #6A6152 `tx2` | "Ismael Duarte · 4 h 53 min" izq |
| fila-0-progreso | 104,504 | 380x4 | r2 | #D9CFBB `line` | - |
| fila-1-portada | 24,536 | 64x64 | r4 | portada real o gris `#D9D3C6` (rotar 8 tonos) | borde 1px `line`; progreso no |
| fila-1-titulo | 104,532 | 380x28 | Inter Bold 18px | #221E18 `tx` | "Los años de sal" izq |
| fila-1-autor | 104,560 | 380x24 | Inter Regular 15px | #6A6152 `tx2` | "Irene Valdés · 7 h 10 min" izq |
| fila-1-progreso | 104,592 | 380x4 | r2 | #D9CFBB `line` | - |
| fila-2-portada | 24,624 | 64x64 | r4 | portada real o gris `#AFA99B` (rotar 8 tonos) | borde 1px `line`; progreso no |
| fila-2-titulo | 104,620 | 380x28 | Inter Bold 18px | #221E18 `tx` | "Manual de la paciencia" izq |
| fila-2-autor | 104,648 | 380x24 | Inter Regular 15px | #6A6152 `tx2` | "Tomás Arce · 3 h 02 min" izq |
| fila-2-progreso | 104,680 | 380x4 | r2 | #D9CFBB `line` | - |
| fila-3-portada | 24,712 | 64x64 | r4 | portada real o gris `#E0DACD` (rotar 8 tonos) | borde 1px `line`; progreso no |
| fila-3-titulo | 104,708 | 380x28 | Inter Bold 18px | #221E18 `tx` | "Atlas de nubes menores" izq |
| fila-3-autor | 104,736 | 380x24 | Inter Regular 15px | #6A6152 `tx2` | "Lía Ferraz · 6 h 41 min" izq |
| fila-3-progreso | 104,768 | 380x4 | r2 | #D9CFBB `line` | - |
| fila-4-portada | 24,800 | 64x64 | r4 | portada real o gris `#B9B3A5` (rotar 8 tonos) | borde 1px `line`; progreso no |
| fila-4-titulo | 104,796 | 380x28 | Inter Bold 18px | #221E18 `tx` | "Memorias de un cartógrafo" izq |
| fila-4-autor | 104,824 | 380x24 | Inter Regular 15px | #6A6152 `tx2` | "Álvaro Lugo · 9 h 25 min" izq |
| fila-4-progreso | 104,856 | 380x4 | r2 | #D9CFBB `line` | - |

**Barra inferior (5 pestañas, 120x72, fija)**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| nav-fondo | 0,952 | 600x72 | - | #FFFDF8 `surf` | línea superior 1px `line` |
| nav-0-icono | centro 60,975 | 22px | icono U+F015 | #6A6152 `tx2` | |
| nav-0-etiqueta | 0,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Inicio" centro |
| nav-1-icono | centro 180,975 | 22px | icono U+F02D | #6A6152 `tx2` | |
| nav-1-etiqueta | 120,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Biblioteca" centro |
| nav-2-pastilla-activa | 268,959 | 64x32 | r16 | #F8E9DE `accsoft` | - |
| nav-2-icono | centro 300,975 | 22px | icono U+F025 | #B04A22 `acc` | |
| nav-2-etiqueta | 240,994 | 120x20 | Inter Bold 14px | #B04A22 `acc` | "Escuchar" centro |
| nav-3-icono | centro 420,975 | 22px | icono U+F1DA | #6A6152 `tx2` | |
| nav-3-etiqueta | 360,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Historial" centro |
| nav-4-icono | centro 540,975 | 22px | icono U+F013 | #6A6152 `tx2` | |
| nav-4-etiqueta | 480,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Ajustes" centro |

## WiFi — `09-wifi.png`
| barra-estado-hora | 24,0 | 100x40 | Inter Bold 16px | #221E18 `tx` | "21:47" izq |
| barra-estado-wifi | centro 462,20 | 18px | icono U+F1EB | #221E18 `tx` | |
| barra-estado-bateria-% | 482,0 | 64x40 | Inter Regular 16px | #221E18 `tx` | "86 %" der |
| barra-estado-bateria-icono | centro 566,20 | 22px | icono U+F240 | #221E18 `tx` | |
| titulo-pantalla | 24,48 | 360x56 | Inter Bold 28px | #221E18 `tx` | "WiFi" izq |
| wifi-interruptor-pista | 508,60 | 56x32 | r16 | #B04A22 `acc` | - |
| wifi-interruptor-perilla | 536,64 | 24x24 | r12 | #FFFFFF `onacc` | - |

**Red conectada**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| conectada-fondo | 24,128 | 552x176 | r16 | #FFFDF8 `surf` | #D9CFBB |
| conectada-circulo | 40,144 | 56x56 | r28 | #F8E9DE `accsoft` | - |
| conectada-icono | centro 68,172 | 26px | icono U+F1EB | #B04A22 `acc` | |
| conectada-nombre | 112,144 | 440x32 | Inter Bold 22px | #221E18 `tx` | "Casa-5G" izq |
| conectada-estado | 112,176 | 440x24 | Inter Regular 16px | #B04A22 `acc` | "Conectado · Segura (WPA2)" izq |
| conectada-ip | 112,202 | 440x24 | Inter Regular 15px | #6A6152 `tx2` | "192.168.1.34 · Señal excelente" izq |
| conectada-detalles | 40,232 | 252x56 | r12 | #EDE5D4 `card` | #D9CFBB |
| conectada-detalles-texto | 130.751,232 | 74.4971x56 | Inter Bold 18px | #221E18 `tx` | "Detalles" izq |
| conectada-olvidar | 308,232 | 252x56 | r12 | #EDE5D4 `card` | #D9CFBB |
| conectada-olvidar-texto | 402.654,232 | 66.6924x56 | Inter Bold 18px | #221E18 `tx` | "Olvidar" izq |

**Redes disponibles**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| redes-rotulo | 24,316 | 300x56 | Inter Bold 20px | #221E18 `tx` | "Redes disponibles" izq |
| redes-buscar-icono | centro 450.594,344 | 20px | icono U+F021 | #B04A22 `acc` | |
| redes-buscar-texto | 470.594,316 | 64.8115x56 | Inter Bold 18px | #B04A22 `acc` | "Buscar" izq |
| red-0-nombre | 24,394 | 400x28 | Inter Bold 19px | #221E18 `tx` | "Vecinos_2.4" izq |
| red-0-detalle | 24,424 | 400x24 | Inter Regular 15px | #6A6152 `tx2` | "WPA2 · Señal buena" izq |
| red-0-candado | centro 520,424 | 18px | icono U+F023 | #6A6152 `tx2` | |
| red-0-senal | centro 556,424 | 22px | icono U+F1EB | #221E18 `tx` | |
| red-1-nombre | 24,474 | 400x28 | Inter Bold 19px | #221E18 `tx` | "Fibertel-A1B2" izq |
| red-1-detalle | 24,504 | 400x24 | Inter Regular 15px | #6A6152 `tx2` | "WPA2 · Señal regular" izq |
| red-1-candado | centro 520,504 | 18px | icono U+F023 | #6A6152 `tx2` | |
| red-1-senal | centro 556,504 | 22px | icono U+F1EB | #221E18 `tx` | |
| red-2-nombre | 24,554 | 400x28 | Inter Bold 19px | #221E18 `tx` | "Cafe del Centro" izq |
| red-2-detalle | 24,584 | 400x24 | Inter Regular 15px | #6A6152 `tx2` | "Abierta · Señal buena" izq |
| red-2-senal | centro 556,584 | 22px | icono U+F1EB | #221E18 `tx` | |
| red-3-nombre | 24,634 | 400x28 | Inter Bold 19px | #221E18 `tx` | "TP-Link_7C3A" izq |
| red-3-detalle | 24,664 | 400x24 | Inter Regular 15px | #6A6152 `tx2` | "WPA2 · Señal débil" izq |
| red-3-candado | centro 520,664 | 18px | icono U+F023 | #6A6152 `tx2` | |
| red-3-senal | centro 556,664 | 22px | icono U+F1EB | #6A6152 `tx2` | |
| red-4-nombre | 24,714 | 400x28 | Inter Bold 19px | #221E18 `tx` | "Oficina" izq |
| red-4-detalle | 24,744 | 400x24 | Inter Regular 15px | #6A6152 `tx2` | "WPA3 · Señal débil" izq |
| red-4-candado | centro 520,744 | 18px | icono U+F023 | #6A6152 `tx2` | |
| red-4-senal | centro 556,744 | 22px | icono U+F1EB | #6A6152 `tx2` | |
| red-5-nombre | 24,794 | 400x28 | Inter Bold 19px | #221E18 `tx` | "Invitados" izq |
| red-5-detalle | 24,824 | 400x24 | Inter Regular 15px | #6A6152 `tx2` | "Abierta · Señal débil" izq |
| red-5-senal | centro 556,824 | 22px | icono U+F1EB | #6A6152 `tx2` | |

**Barra inferior (5 pestañas, 120x72, fija)**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| nav-fondo | 0,952 | 600x72 | - | #FFFDF8 `surf` | línea superior 1px `line` |
| nav-0-icono | centro 60,975 | 22px | icono U+F015 | #6A6152 `tx2` | |
| nav-0-etiqueta | 0,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Inicio" centro |
| nav-1-icono | centro 180,975 | 22px | icono U+F02D | #6A6152 `tx2` | |
| nav-1-etiqueta | 120,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Biblioteca" centro |
| nav-2-icono | centro 300,975 | 22px | icono U+F025 | #6A6152 `tx2` | |
| nav-2-etiqueta | 240,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Escuchar" centro |
| nav-3-icono | centro 420,975 | 22px | icono U+F1DA | #6A6152 `tx2` | |
| nav-3-etiqueta | 360,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Historial" centro |
| nav-4-pastilla-activa | 508,959 | 64x32 | r16 | #F8E9DE `accsoft` | - |
| nav-4-icono | centro 540,975 | 22px | icono U+F013 | #B04A22 `acc` | |
| nav-4-etiqueta | 480,994 | 120x20 | Inter Bold 14px | #B04A22 `acc` | "Ajustes" centro |

## Ajustes (brillo y sistema) — `10-ajustes.png`
| barra-estado-hora | 24,0 | 100x40 | Inter Bold 16px | #221E18 `tx` | "21:47" izq |
| barra-estado-wifi | centro 462,20 | 18px | icono U+F1EB | #221E18 `tx` | |
| barra-estado-bateria-% | 482,0 | 64x40 | Inter Regular 16px | #221E18 `tx` | "86 %" der |
| barra-estado-bateria-icono | centro 566,20 | 22px | icono U+F240 | #221E18 `tx` | |
| titulo-pantalla | 24,48 | 360x56 | Inter Bold 28px | #221E18 `tx` | "Ajustes" izq |
| grupo-pantalla | 24,112 | 300x24 | Inter Bold 15px | #6A6152 `tx2` | "PANTALLA" izq |
| pantalla-tarjeta | 24,144 | 552x312 | r16 | #FFFDF8 `surf` | #D9CFBB |
| brillo-rotulo | 44,156 | 300x32 | Inter Bold 18px | #221E18 `tx` | "Brillo" izq |
| brillo-valor | 436,156 | 120x32 | Inter Regular 17px | #6A6152 `tx2` | "62 %" der |
| brillo-min | centro 56,224 | 14px | icono U+F185 | #6A6152 `tx2` | |
| brillo-max | centro 544,224 | 26px | icono U+F185 | #6A6152 `tx2` | |
| brillo-pista | 80,221 | 440x6 | r3 | #D9CFBB `line` | - |
| brillo-relleno | 80,221 | 269.44x6 | r3 | #B04A22 `acc` | - |
| brillo-perilla | 335.44,210 | 28x28 | r14 | #B04A22 `acc` | - |
| noche-rotulo | 44,262 | 360x32 | Inter Bold 18px | #221E18 `tx` | "Noche ámbar automática" izq |
| noche-detalle | 44,292 | 360x24 | Inter Regular 15px | #6A6152 `tx2` | "De 20:00 a 07:00" izq |
| noche-interruptor-pista | 492,278 | 56x32 | r16 | #B04A22 `acc` | - |
| noche-interruptor-perilla | 520,282 | 24x24 | r12 | #FFFFFF `onacc` | - |
| tema-rotulo | 44,352 | 300x32 | Inter Bold 18px | #221E18 `tx` | "Tema" izq |
| tema-fondo | 44,392 | 512x56 | r14 | #EDE5D4 `card` | #D9CFBB |
| tema-activo | 48,396 | 166x48 | r10 | #B04A22 `acc` | - |
| tema-opcion-0 | 44,392 | 170x56 | Inter Bold 17px | #FFFFFF `onacc` | "Papel" centro |
| grupo-sistema | 24,480 | 300x24 | Inter Bold 15px | #6A6152 `tx2` | "SISTEMA" izq |
| sistema-tarjeta | 24,512 | 552x288 | r16 | #FFFDF8 `surf` | #D9CFBB |
| sistema-0-icono | centro 56,548 | 22px | icono U+F1EB | #6A6152 `tx2` | |
| sistema-0-rotulo | 88,512 | 280x72 | Inter Bold 18px | #221E18 `tx` | "WiFi" izq |
| sistema-0-valor | 330,512 | 190x72 | Inter Regular 16px | #6A6152 `tx2` | "Casa-5G" der |
| sistema-1-icono | centro 56,620 | 22px | icono U+F07B | #6A6152 `tx2` | |
| sistema-1-rotulo | 88,584 | 280x72 | Inter Bold 18px | #221E18 `tx` | "Almacenamiento" izq |
| sistema-1-valor | 330,584 | 190x72 | Inter Regular 16px | #6A6152 `tx2` | "12,4 GB libres" der |
| sistema-2-icono | centro 56,692 | 22px | icono U+F240 | #6A6152 `tx2` | |
| sistema-2-rotulo | 88,656 | 280x72 | Inter Bold 18px | #221E18 `tx` | "Batería" izq |
| sistema-2-valor | 330,656 | 190x72 | Inter Regular 16px | #6A6152 `tx2` | "86 %" der |
| sistema-3-icono | centro 56,764 | 22px | icono U+F013 | #6A6152 `tx2` | |
| sistema-3-rotulo | 88,728 | 280x72 | Inter Bold 18px | #221E18 `tx` | "Acerca de la tableta" izq |
| sistema-3-valor | 330,728 | 190x72 | Inter Regular 16px | #6A6152 `tx2` | "Lenovo Tab M7" der |
| apagar-boton | 24,832 | 552x56 | r12 | #EDE5D4 `card` | #D9CFBB |
| apagar-boton-icono | centro 217.973,860 | 20px | icono U+F011 | #221E18 `tx` | |
| apagar-boton-texto | 237.973,832 | 158.055x56 | Inter Bold 18px | #221E18 `tx` | "Apagar o reiniciar" izq |

**Barra inferior (5 pestañas, 120x72, fija)**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| nav-fondo | 0,952 | 600x72 | - | #FFFDF8 `surf` | línea superior 1px `line` |
| nav-0-icono | centro 60,975 | 22px | icono U+F015 | #6A6152 `tx2` | |
| nav-0-etiqueta | 0,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Inicio" centro |
| nav-1-icono | centro 180,975 | 22px | icono U+F02D | #6A6152 `tx2` | |
| nav-1-etiqueta | 120,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Biblioteca" centro |
| nav-2-icono | centro 300,975 | 22px | icono U+F025 | #6A6152 `tx2` | |
| nav-2-etiqueta | 240,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Escuchar" centro |
| nav-3-icono | centro 420,975 | 22px | icono U+F1DA | #6A6152 `tx2` | |
| nav-3-etiqueta | 360,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Historial" centro |
| nav-4-pastilla-activa | 508,959 | 64x32 | r16 | #F8E9DE `accsoft` | - |
| nav-4-icono | centro 540,975 | 22px | icono U+F013 | #B04A22 `acc` | |
| nav-4-etiqueta | 480,994 | 120x20 | Inter Bold 14px | #B04A22 `acc` | "Ajustes" centro |

## Apagar (confirmación) — `11-apagar.png`

**Diálogo de confirmación (escrim negro 55 % sobre Inicio)**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| dialogo | 48,316 | 504x396 | r24 | #FFFDF8 `surf` | - |
| dialogo-circulo | 264,344 | 72x72 | r36 | #F8E9DE `accsoft` | - |
| dialogo-icono | centro 300,380 | 32px | icono U+F011 | #B04A22 `acc` | |
| dialogo-titulo | 72,432 | 456x40 | Inter Bold 24px | #221E18 `tx` | "¿Apagar la tableta?" centro |
| dialogo-texto | 72,480 | 456x52 | Inter Regular 17px, interlineado 26 | #6A6152 `tx2` | máx 2 líneas, centro |
| dialogo-apagar | 72,560 | 456x64 | r12 | #B04A22 `acc` | - |
| dialogo-apagar-icono | centro 263.188,592 | 20px | icono U+F011 | #FFFFFF `onacc` | |
| dialogo-apagar-texto | 283.188,560 | 67.624x64 | Inter Bold 18px | #FFFFFF `onacc` | "Apagar" izq |
| dialogo-reiniciar | 72,636 | 222x56 | r12 | #EDE5D4 `card` | #D9CFBB |
| dialogo-reiniciar-texto | 145.115,636 | 79.7705x56 | Inter Bold 18px | #221E18 `tx` | "Reiniciar" izq |
| dialogo-cancelar | 306,636 | 222x56 | r12 | #EDE5D4 `card` | #D9CFBB |
| dialogo-cancelar-texto | 377.994,636 | 82.0117x56 | Inter Bold 18px | #221E18 `tx` | "Cancelar" izq |

## Historial — `12-historial.png`
| barra-estado-hora | 24,0 | 100x40 | Inter Bold 16px | #221E18 `tx` | "21:47" izq |
| barra-estado-wifi | centro 462,20 | 18px | icono U+F1EB | #221E18 `tx` | |
| barra-estado-bateria-% | 482,0 | 64x40 | Inter Regular 16px | #221E18 `tx` | "86 %" der |
| barra-estado-bateria-icono | centro 566,20 | 22px | icono U+F240 | #221E18 `tx` | |
| titulo-pantalla | 24,48 | 360x56 | Inter Bold 28px | #221E18 `tx` | "Historial" izq |

**Filtros**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| filtro-0 | 24,112 | 75x48 | r24 | #B04A22 `acc` | - |
| filtro-1 | 107,112 | 84x48 | r24 | #EDE5D4 `card` | #D9CFBB |
| filtro-2 | 199,112 | 81x48 | r24 | #EDE5D4 `card` | #D9CFBB |

**Filas (88 de alto; rótulo de grupo 36)**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| grupo-Hoy | 24,176 | 400x36 | Inter Bold 15px | #6A6152 `tx2` | "Hoy" izq |
| fila-0-portada | 28,220 | 48x72 | r4 | portada real o gris `#CFC8BA` (rotar 8 tonos) | borde 1px `line`; progreso no |
| fila-0-titulo | 104,222 | 380x28 | Inter Bold 18px | #221E18 `tx` | "Don Quijote de la Mancha" izq |
| fila-0-detalle | 104,252 | 380x24 | Inter Regular 15px | #6A6152 `tx2` | "Pág. 142 de 338 · hace 2 h" izq |
| fila-0-porcentaje | 496,222 | 80x28 | Inter Bold 17px | #B04A22 `acc` | "42 %" der |
| fila-1-portada | 24,312 | 64x64 | r4 | portada real o gris `#BDB6A8` (rotar 8 tonos) | borde 1px `line`; progreso no |
| fila-1-titulo | 104,310 | 380x28 | Inter Bold 18px | #221E18 `tx` | "Cartas desde el faro" izq |
| fila-1-detalle | 104,340 | 380x24 | Inter Regular 15px | #6A6152 `tx2` | "Audio · Cap. 3 · hace 5 h" izq |
| fila-1-porcentaje | 496,310 | 80x28 | Inter Bold 17px | #B04A22 `acc` | "25 %" der |
| fila-2-portada | 28,396 | 48x72 | r4 | portada real o gris `#D9D3C6` (rotar 8 tonos) | borde 1px `line`; progreso no |
| fila-2-titulo | 104,398 | 380x28 | Inter Bold 18px | #221E18 `tx` | "Manual de la paciencia" izq |
| fila-2-detalle | 104,428 | 380x24 | Inter Regular 15px | #6A6152 `tx2` | "Pág. 201 de 252 · hace 6 h" izq |
| fila-2-porcentaje | 496,398 | 80x28 | Inter Bold 17px | #B04A22 `acc` | "80 %" der |
| grupo-Ayer | 24,476 | 400x36 | Inter Bold 15px | #6A6152 `tx2` | "Ayer" izq |
| fila-3-portada | 24,524 | 64x64 | r4 | portada real o gris `#AFA99B` (rotar 8 tonos) | borde 1px `line`; progreso no |
| fila-3-titulo | 104,522 | 380x28 | Inter Bold 18px | #221E18 `tx` | "Los años de sal" izq |
| fila-3-detalle | 104,552 | 380x24 | Inter Regular 15px | #6A6152 `tx2` | "Audio · Cap. 1 · ayer 22:10" izq |
| fila-3-porcentaje | 496,522 | 80x28 | Inter Bold 17px | #B04A22 `acc` | "4 %" der |
| fila-4-portada | 28,608 | 48x72 | r4 | portada real o gris `#E0DACD` (rotar 8 tonos) | borde 1px `line`; progreso no |
| fila-4-titulo | 104,610 | 380x28 | Inter Bold 18px | #221E18 `tx` | "Atlas de nubes menores" izq |
| fila-4-detalle | 104,640 | 380x24 | Inter Regular 15px | #6A6152 `tx2` | "Pág. 37 de 360 · ayer 19:32" izq |
| fila-4-porcentaje | 496,610 | 80x28 | Inter Bold 17px | #B04A22 `acc` | "10 %" der |
| grupo-Esta semana | 24,688 | 400x36 | Inter Bold 15px | #6A6152 `tx2` | "Esta semana" izq |
| fila-5-portada | 28,732 | 48x72 | r4 | portada real o gris `#B9B3A5` (rotar 8 tonos) | borde 1px `line`; progreso no |
| fila-5-titulo | 104,734 | 380x28 | Inter Bold 18px | #221E18 `tx` | "La casa de los espejos" izq |
| fila-5-detalle | 104,764 | 380x24 | Inter Regular 15px | #6A6152 `tx2` | "Terminado · jueves" izq |
| fila-6-portada | 28,820 | 48x72 | r4 | portada real o gris `#C6BFB0` (rotar 8 tonos) | borde 1px `line`; progreso no |
| fila-6-titulo | 104,822 | 380x28 | Inter Bold 18px | #221E18 `tx` | "Pequeña historia del tiempo" izq |
| fila-6-detalle | 104,852 | 380x24 | Inter Regular 15px | #6A6152 `tx2` | "Pág. 32 de 320 · miércoles" izq |
| fila-6-porcentaje | 496,822 | 80x28 | Inter Bold 17px | #B04A22 `acc` | "10 %" der |

**Barra inferior (5 pestañas, 120x72, fija)**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| nav-fondo | 0,952 | 600x72 | - | #FFFDF8 `surf` | línea superior 1px `line` |
| nav-0-icono | centro 60,975 | 22px | icono U+F015 | #6A6152 `tx2` | |
| nav-0-etiqueta | 0,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Inicio" centro |
| nav-1-icono | centro 180,975 | 22px | icono U+F02D | #6A6152 `tx2` | |
| nav-1-etiqueta | 120,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Biblioteca" centro |
| nav-2-icono | centro 300,975 | 22px | icono U+F025 | #6A6152 `tx2` | |
| nav-2-etiqueta | 240,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Escuchar" centro |
| nav-3-pastilla-activa | 388,959 | 64x32 | r16 | #F8E9DE `accsoft` | - |
| nav-3-icono | centro 420,975 | 22px | icono U+F1DA | #B04A22 `acc` | |
| nav-3-etiqueta | 360,994 | 120x20 | Inter Bold 14px | #B04A22 `acc` | "Historial" centro |
| nav-4-icono | centro 540,975 | 22px | icono U+F013 | #6A6152 `tx2` | |
| nav-4-etiqueta | 480,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Ajustes" centro |

## Componentes y estados — `13-componentes.png`
| barra-estado-hora | 24,0 | 100x40 | Inter Bold 16px | #221E18 `tx` | "21:47" izq |
| barra-estado-wifi | centro 462,20 | 18px | icono U+F1EB | #221E18 `tx` | |
| barra-estado-bateria-% | 482,0 | 64x40 | Inter Regular 16px | #221E18 `tx` | "86 %" der |
| barra-estado-bateria-icono | centro 566,20 | 22px | icono U+F240 | #221E18 `tx` | |
| titulo-pantalla | 24,48 | 360x56 | Inter Bold 28px | #221E18 `tx` | "Componentes" izq |

**Botones (alto 56 mín., radio 12, Inter Bold 18)**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| botones-rotulo | 24,112 | 500x24 | Inter Bold 15px | #6A6152 `tx2` | "BOTONES: normal · presionado · deshabilitado" izq |
| boton-primario-0 | 24,144 | 176x56 | r12 | #B04A22 `acc` | - |
| boton-primario-0-texto | 80.4517,144 | 67.0967x56 | Inter Bold 18px | #FFFFFF `onacc` | "Normal" izq |
| boton-secundario-0 | 24,212 | 176x56 | r12 | #EDE5D4 `card` | #D9CFBB |
| boton-secundario-0-texto | 80.4517,212 | 67.0967x56 | Inter Bold 18px | #221E18 `tx` | "Normal" izq |
| boton-texto-0-texto | 80.4517,280 | 67.0967x56 | Inter Bold 18px | #B04A22 `acc` | "Normal" izq |
| boton-primario-1 | 212,144 | 176x56 | r12 | #8A3917 `press` | - |
| boton-primario-1-texto | 250.746,144 | 102.508x56 | Inter Bold 18px | #FFFFFF `onacc` | "Presionado" izq |
| boton-secundario-1 | 212,212 | 176x56 | r12 | #D9CFBB `line` | #D9CFBB |
| boton-secundario-1-texto | 250.746,212 | 102.508x56 | Inter Bold 18px | #221E18 `tx` | "Presionado" izq |
| boton-texto-1 | 212,280 | 176x56 | r12 | #F8E9DE `accsoft` | - |
| boton-texto-1-texto | 250.746,280 | 102.508x56 | Inter Bold 18px | #B04A22 `acc` | "Presionado" izq |
| boton-primario-2 | 400,144 | 176x56 | r12 | #EDE5D4 `card` | - |
| boton-primario-2-texto | 453.143,144 | 73.7148x56 | Inter Bold 18px | #A39A88 `dis` | "Inactivo" izq |
| boton-secundario-2 | 400,212 | 176x56 | r12 | #EDE5D4 `card` | #EDE5D4 |
| boton-secundario-2-texto | 453.143,212 | 73.7148x56 | Inter Bold 18px | #A39A88 `dis` | "Inactivo" izq |
| boton-texto-2-texto | 453.143,280 | 73.7148x56 | Inter Bold 18px | #A39A88 `dis` | "Inactivo" izq |
| ctl-rotulo | 24,360 | 500x24 | Inter Bold 15px | #6A6152 `tx2` | "INTERRUPTOR · CONTROL DESLIZANTE · CHIPS" izq |
| interruptor-on-pista | 36,404 | 56x32 | r16 | #B04A22 `acc` | - |
| interruptor-on-perilla | 64,408 | 24x24 | r12 | #FFFFFF `onacc` | - |
| interruptor-off-pista | 132,404 | 56x32 | r16 | #EDE5D4 `card` | #D9CFBB |
| interruptor-off-perilla | 136,408 | 24x24 | r12 | #6A6152 `tx2` | - |
| deslizante-pista | 216,417 | 360x6 | r3 | #D9CFBB `line` | - |
| deslizante-relleno | 216,417 | 196.6x6 | r3 | #B04A22 `acc` | - |
| deslizante-perilla | 398.6,406 | 28x28 | r14 | #B04A22 `acc` | - |
| chip-activo | 24,464 | 86x48 | r24 | #B04A22 `acc` | - |
| chip-normal | 118,464 | 92x48 | r24 | #EDE5D4 `card` | #D9CFBB |
| tarjetas-rotulo | 24,536 | 500x24 | Inter Bold 15px | #6A6152 `tx2` | "TARJETAS Y FILAS" izq |
| tarjeta-ejemplo | 24,568 | 552x112 | r16 | #FFFDF8 `surf` | #D9CFBB |
| tarjeta-ejemplo-titulo | 44,584 | 500x32 | Inter Bold 18px | #221E18 `tx` | "Tarjeta sobre papel" izq |
| tarjeta-ejemplo-sub | 44,618 | 500x28 | Inter Regular 16px | #6A6152 `tx2` | "Superficie, borde de 1 px, sin sombra" izq |
| fila-presionada | 24,700 | 552x72 | r12 | #EDE5D4 `card` | - |
| fila-presionada-texto | 44,700 | 500x72 | Inter Bold 18px | #221E18 `tx` | "Fila presionada (fondo card)" izq |
| foco | 24,792 | 552x72 | r12 | #FFFDF8 `surf` | #B04A22 |
| foco-texto | 44,792 | 500x72 | Inter Bold 18px | #221E18 `tx` | "Elemento enfocado (borde acc 3 px)" izq |
| iconos-nota | 24,918 | 552x24 | Inter Regular 15px | #6A6152 `tx2` | "Iconos 28 px (Nerd Font Symbols / Font Awesome)" izq |

**Barra inferior (5 pestañas, 120x72, fija)**

| elemento | x,y | tamaño | estilo | color | notas |
|---|---|---|---|---|---|
| nav-fondo | 0,952 | 600x72 | - | #FFFDF8 `surf` | línea superior 1px `line` |
| nav-0-pastilla-activa | 28,959 | 64x32 | r16 | #F8E9DE `accsoft` | - |
| nav-0-icono | centro 60,975 | 22px | icono U+F015 | #B04A22 `acc` | |
| nav-0-etiqueta | 0,994 | 120x20 | Inter Bold 14px | #B04A22 `acc` | "Inicio" centro |
| nav-1-icono | centro 180,975 | 22px | icono U+F02D | #6A6152 `tx2` | |
| nav-1-etiqueta | 120,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Biblioteca" centro |
| nav-2-icono | centro 300,975 | 22px | icono U+F025 | #6A6152 `tx2` | |
| nav-2-etiqueta | 240,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Escuchar" centro |
| nav-3-icono | centro 420,975 | 22px | icono U+F1DA | #6A6152 `tx2` | |
| nav-3-etiqueta | 360,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Historial" centro |
| nav-4-icono | centro 540,975 | 22px | icono U+F013 | #6A6152 `tx2` | |
| nav-4-etiqueta | 480,994 | 120x20 | Inter Regular 14px | #6A6152 `tx2` | "Ajustes" centro |
