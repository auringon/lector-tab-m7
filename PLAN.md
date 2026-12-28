# Plan de trabajo (27-28/12/2026)

Objetivo del usuario: interfaz completa nueva y bonita, todo en lenguaje compilado (nada de Python ni scripts
interpretados en la tableta), todo compilado en la PC y pasado ya compilado a la tableta, y quitar lo que no se use.
Validar todo con capturas reales antes de dar nada por terminado.

## Reglas
1. Se compila SIEMPRE en la PC (`pc/compilar-arm.sh`, binarios en `~/respaldos-tablet/build-arm/`, nunca en el repo). La tableta no compila.
2. Nada de pruebas graficas sobre la pantalla real hasta que la imagen se haya validado en la PC (Xvfb/PNG). La pantalla de la tableta se toca solo para validar el resultado final.
3. Un agente por area; no se editan los archivos de otro agente. Commits chicos, en español, `git add` solo de lo propio.
4. Respaldo antes de cada despliegue (`/data/linux/n` y binarios) y reversion probada. Nunca reiniciar la tableta ni tocar /system sin respaldo; el binario de /system queda sin instalar hasta decision del usuario.
5. Cada fase termina con: captura PNG revisada, `free -m`, procesos esperados, `dmesg` sin errores, `sh revisar.sh` OK.

## Fases
| Fase | Qué | Responsable | Criterio de salida |
|---|---|---|---|
| 0 | Estabilizar: pantalla real limpia, sin pruebas vivas, KOReader visible | agente lector-c + yo | captura de inicio correcta |
| 1 | Compilar en la PC y desplegar binarios (tableta, barra, botones, papel, novt) | agente de compilación | tableta sin gcc, sesión estable |
| 2 | Diseño visual nuevo (especificación + maquetas PNG en la PC) | agente de diseño | maquetas aprobadas por mí viéndolas |
| 3 | Implementación del diseño en el lector nativo (lector-c) con pruebas en la PC | agente lector-c | capturas de PC iguales a la maqueta |
| 4 | Despliegue de la interfaz nueva a la tableta, KOReader queda de respaldo | yo + agente | capturas reales correctas |
| 5 | Limpieza: quitar del repo y de la tableta lo no usado (modo GPU, restos, paquetes) | agente de limpieza (HECHA 28-12) | revisar.sh OK, RAM/disco medidos |
| 6 | Seguridad: archivos de control a /run/tableta (0700) en una sola pasada | agente de seguridad | revisión sin avisos de /tmp |
| 7 | Informe final y documentación (README, CONTINUAR, PLAN) | yo | todo publicado |
