# Recuperación del lector

Con `/root/.usar-lector-c` en Alpine y el binario ejecutable, `tableta sesion` inicia `lector-c`.
Si termina tres veces seguidas en menos de 20 segundos por intento, el supervisor abre KOReader y le da tres intentos propios.
Una ejecución de al menos 20 segundos reinicia el contador. Los pedidos de apagado o reinicio quedan fuera de la cuenta.

La marca se ignora hasta que termine la sesión gráfica. La próxima sesión vuelve a probar `lector-c`.
Para mantener KOReader en las siguientes sesiones, borrá `/root/.usar-lector-c` dentro de Alpine.
