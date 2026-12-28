# omxdec — decodificación H.264 por hardware (VPU MediaTek) desde Alpine/musl

Prototipo: carga `libMtkOmxCore.so` (bionic) con `android_dlopen` de libhybris y habla OMX IL directo con
`OMX.MTK.VIDEO.DECODER.AVC`, sin stagefright ni binder. Entrada: H.264 Annex-B. Salida: I420 (o nada, `-`).
**No se publican binarios ni librerías de MediaTek/Lenovo**; solo `omxdec.c` y scripts.

## Uso
```
./probar.sh entrada.h264 ANCHO ALTO salida.yuv|-      # prepara nodos/binds en el chroot, compila y ejecuta
sh ../../pc/lector-pc.sh comparar salida.yuv ref.yuv     # empareja frames y da el MSE de cada uno (Rust, pc/rs)
```
A mano (en el chroot): `. /opt/hybris/env.sh; gcc -O2 -o omxdec omxdec.c -L/opt/hybris/lib -lhybris-common -ldl -lpthread`.
Requiere `/vendor` y `/system` montados (bind) en el chroot y nodos `Vcodec`, `mtk_cmdq`, `mdp_sync`, `ion`.
Referencia: `ffmpeg -f lavfi -i testsrc=size=640x360:rate=30 -t 5 -pix_fmt yuv420p -c:v libx264 -profile:v main -bsf:v h264_mp4toannexb -f h264 t.h264`
y `ffmpeg -i t.h264 -f rawvideo -pix_fmt yuv420p ref.yuv`.

## Qué hubo que resolver
- `nVersion` de las cabeceras OMX = versión 1.0 (campos mayor.menor.revisión.paso; con 1.1 falla); pila de hilos de 4 MiB (`pthread_setattr_default_np`, musl da 128 KiB).
- **Crash en PortDisable (SIGSEGV en libMtkOmxVdecEx.so)**: era una carrera. Tras `OMX_EventPortSettingsChanged`
  no hay que llamar a FreeBuffer enseguida: hay que esperar a que el componente devuelva (flush) todos los buffers
  de salida (~0.1 s), y entonces PortDisable → FreeBuffer → PortEnable → AllocateBuffer(count nuevo) → Fill. Con eso, 0 crashes en >15 ejecuciones.
- `SetParameter(nBufferCountActual)` en el puerto de salida se ignora o da BadParameter: el componente decide
  el número (9–12) y lo comunica con el PortSettingsChanged. No hace falta fijarlo.
- La cola de salida debe ser **FIFO** (con pila LIFO los frames salían desordenados).

## Resultados (tableta MT8163, 3 núcleos usados, ffmpeg de referencia en el chroot)
Corrección: 640x360 con B-frames, 150/150 frames, mismo orden que ffmpeg; 21.991 píxeles de 51,8 M difieren (±6 máx.), el resto idéntico (PSNR >60 dB).
Sin B-frames: 150/150, MSE 0.

| Contenido | HW (omxdec) | ffmpeg software 1 hilo | ffmpeg 3 hilos |
|---|---|---|---|
| 640x360 testsrc | ~105-125 fps | ~120 fps | – |
| 854x480 testsrc | ~100 fps | ~140 fps | – |
| 928x522 testsrc | ~88 fps | ~118 fps | – |
| 854x480 mandelbrot+ruido (2,7 Mb/s, contenido pesado) | ~61 fps en régimen (36,7 con el arranque) | 47 fps | 110 fps |

- **CPU**: el proceso omxdec consume 0,75–1,6 núcleos mientras decodifica: la librería del decodificador hace
  *busy-wait* sobre registros del HW (`ldr r0,[r4,#16]; tst r0,#2; beq`) en el hilo `MtkOmxVdecDecod`. No libera CPU.
- **Arranque**: ~1,1 s de latencia en la primera trama (el driver espera 1 s un `VCODEC_LOCKHW` y toma el lock a la fuerza; dmesg: "HWLockEvent TimeOut … reset power when HWLock").
- **Límite de resolución**: hasta 928x522 funciona; **960x540, 1024x576 y 1280x720 se cuelgan**: el hilo decodificador gira al 100 % esperando
  el HW, el segundo hilo falla con `VCODEC_LOCKHW failed! (-14)` y no sale ningún frame (8 AU entran, 0 salen). Causa no resuelta
  (no es el perfil, ni B-frames, ni los buffers; parece un umbral de tamaño ~>500 k píxeles). 1080p no se probó (p1080 no llega).
- dmesg: sin oops/panic/errores de ion/mdp en todas las pruebas; solo los mensajes de LOCKHW de arriba. Los cuelgues se cierran limpiamente con el timeout.

## Veredicto
No vale la pena seguir hacia `omxdec | mpv`: a 360p–480p el software de 1 hilo ya iguala o supera al HW y con 3 hilos lo triplica;
el HW ocupa igualmente un núcleo (busy-wait), añade ~1 s de arranque, y justo donde haría falta (≥720p) se cuelga.
Solo tendría sentido si se encuentra por qué se bloquea ≥960 px de ancho Y se arregla el busy-wait (p. ej. usar la IRQ vía el ioctl de espera del driver), lo que exige ingeniería inversa de libvcodec*.so.

## Advertencia de estabilidad
Usa `/dev/Vcodec` y buffers ION directamente. Un proceso muerto a mitad deja el lock de HW sucio (el siguiente espera 1 s y lo fuerza).
No ejecutar mientras otro proceso use el códec; vigilar `dmesg`. Probado solo con streams Annex-B de ffmpeg/x264 (main/high, 8 bits, 4:2:0).
