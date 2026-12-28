# Mediciones en la tableta (28-12-2026)

Misma tableta, mismo software, dos arranques en frío seguidos; solo cambia la marca `/root/.usar-lector-c` (KOReader vs lector-c). Se midió en reposo en la pantalla de inicio, con la tableta en el cargador. Scripts: `~/respaldos-tablet/medidas/` (fuera del repo).

| | KOReader (antes) | lector-c (después) |
|---|---|---|
| RAM del lector (RSS) | 48,5 MB (luajit) | 11–12 MB en Inicio, 25–29 MB con un libro de 1200 págs. |
| RAM libre al reposar (MemAvailable) | 810 MB | 832–838 MB |
| Lector listo tras el arranque | 27,6 s | 28,0 s (casi todo es el arranque de Android: ~26 s) |
| CPU en reposo, 60 s (suma lector+Xorg+IceWM+botones) | ~19 ticks (0,3 %) | ~12 ticks (0,2 %) medido a los 10 min; 109 ticks (1,8 %) medido a los 2 min del arranque |
| Procesos propios | luajit + plugins Lua | 1 binario en C (96 KB) |

Notas honestas:
- El arranque no es más rápido: lo que tarda es Android (26 s). Lo que se ahorra es RAM y trabajo del lector.
- La CPU en reposo mide distinto según cuánto lleva encendida la tableta (justo tras arrancar hay actividad residual); el valor a los 10 min es el representativo. Una corrección de esta ronda (Inicio releía el archivo de posiciones de audio cada segundo) bajó el consumo de lector-c.
- No se midió batería: con USB conectado la tableta carga y el contador no sirve.

Limpieza de esta ronda: repo de 518 a 508 archivos (scripts viejos y respaldos fuera), paquetes sobrantes quitados de la tableta (tmux, xinput, xrandr, xset), fuentes de C ya no se copian a la tableta.
