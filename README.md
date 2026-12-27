# Lector Linux para Lenovo Tab M7 (TB-7305F)

Convierte la tableta en un lector: al encender abre Linux directo, sin interfaz de Android. Es Alpine Linux armv7 con KOReader, un fork de SimpleUI y pantallas propias de WiFi, música, paquetes y brillo. Todo en blanco y negro con un tono crema.

## Cómo está armado

El kernel, `init` y los drivers (`/vendor`) son los de fábrica: el chip MT8321 no tiene soporte libre completo. `init` arranca un único servicio, `lector`, que detiene lo que sobra y abre Alpine en `/data/linux/alpine`. No queda ninguna app ni pantalla de Android.

| Carpeta | Contenido |
|---|---|
| `tablet/` | Sesión, botones, WiFi, sonido, paquetes y tono de pantalla |
| `tablet/tableta.koplugin/` | Pantallas de WiFi, Música y Paquetes para KOReader |
| `tablet/escritorio/` | IceWM, PCManFM, Firefox, teclado y la barra común |
| `tablet/arranque/` | Servicio de arranque y limpieza de `/system` |
| `simpleui.koplugin/` | Fork de SimpleUI 3.2.0 |
| `gpu/` | Prueba de EGL con la Mali-400 (sólo funciona con el driver de Android) |
| `pc/` | Desplegar, capturar pantalla y ejecutar órdenes por adb (variable `ADB`) |

## Terminal y paquetes

- Botón **Terminal** en el inicio y en el menú (xterm + bash, con teclado en pantalla).
- `pk buscar|instalar|quitar|actualizar|lista|info` instala paquetes de Alpine sin recordar `apk`.

## Botones

- **Encendido:** apaga o prende la pantalla. Con batería, además suspende el equipo, salvo que haya música sonando.
- **Volumen + y − juntos, 3 segundos:** reinicia.
- Sin uso, se duerme a los 10 minutos.

## Instalación

Hace falta el bootloader desbloqueado (borra los datos) y un sistema con `adb root`; se usó una imagen genérica de phh-treble. **Antes de empezar, respaldá todas las particiones.**

1. `./armar.sh` en Linux o WSL: baja Alpine, KOReader y el idioma de Firefox, y verifica sus sha256.
2. Copiar el contenido de `armado/` a `/data/linux/`.
3. Si `armar.sh` avisó que faltan paquetes, correr en la tableta la orden `apk add` que muestra.
4. `pc/desplegar.sh`: copia los archivos, compila lo necesario y abre el lector.
5. `sh /data/linux/n/instala-arranque.sh`: deja el lector como único inicio.

Si falla más de tres veces seguidas al arrancar, no abre el lector y deja adb activo para repararlo.

### Quitar lo que sobra de Android (opcional)

`dependencias.py` calcula en la tableta qué archivos de `/system` no se usan, y `aparta.sh` los mueve sin borrarlos:

```sh
cp /data/linux/n/arranque/dependencias.py /data/linux/alpine/tmp/
sh /data/linux/entrar.sh 'python3 /tmp/dependencias.py /proc/1/root > /tmp/borrar.txt'
sh /data/linux/n/arranque/aparta.sh /data/linux/alpine/tmp/borrar.txt
# reiniciar y probar todo; si algo falla: aparta.sh volver
sh /data/linux/n/arranque/aparta.sh borrar   # definitivo
```

En la tableta de referencia `/system` pasó de 362 MB a 72 MB.

## Estado

- Probado en una sola tableta: arranque, WiFi, música, navegador, archivos, brillo y reinicio.
- `armar.sh` y la instalación desde cero no se probaron de punta a punta.
- Falta probar la suspensión con batería, los auriculares y los botones de volumen.
- Sin aceleración gráfica: la GPU Mali-400 sólo tiene driver para Android.

## Licencia

AGPL-3.0 (`LICENSE`), salvo `simpleui.koplugin/`, que es GPL-3.0. Ver `CREDITOS.md`.
