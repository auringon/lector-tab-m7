# YouTube en Firefox (tableta M7) - diagnostico 2026-12-27

Causa: el reproductor MSE de YouTube arranca (metadatos, 19 s en buffer, video AVC/VP9 por el proceso RDD) pero
el decodificador de AUDIO (opus/aac) se crea en el proceso "Utility" y este muere al iniciar
(NS_ERROR_DOM_MEDIA_REMOTE_CRASHED_UTILITY_ERR, decenas de "[Utility Process]" zombis). strace: el proceso recibe
SIGSYS por seccomp en tkill(SIGRT_2) (musl __synccall tras aplicar el sandbox). Sin audio decodificado YouTube
reinicia el reproductor y muestra "Se produjo un error". Da igual media.utility-process.enabled (true/false).
No es red (ping/wget OK), ni memoria, ni UA movil, ni consentimiento.
No se probo desactivar el sandbox de Utility (MOZ_DISABLE_UTILITY_SANDBOX=1): pendiente de aprobacion.

Solucion practica: `yt URL` (mpv + yt-dlp 240p H.264, probado: A-V 0.000, 3 frames perdidos en 19 s).
Aparte: Firefox se lanza con ALSA_CONFIG_PATH=/root/firefox-asound.conf (dispositivo nulo) para evitar el
kernel panic de cubeb/ALSA mmap.
