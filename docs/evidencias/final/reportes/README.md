# Evidencia de reportes · RF17 y RF18

## Verificaciones del 10/12/2026

| Fuente | Prueba | Resultado observado |
|---|---|---|
| Tablas simuladas | Suite de la API | 5 pruebas pasaron. Se verificaron paginación, filtros, desempates, respuestas vacías y validación HTTP. |
| Demo local | Cuatro vistas en el navegador | `caja-enigmas-01` mostró 12 partidas, 4 jugadores y 66,67 % de victorias. Se verificaron los filtros por caja, dificultad y jugador. |
| Exportación del ensayo de DynamoDB | Handler del ZIP, sobre las filas de `caja-enigmas-99` del 09/12 entre 19:20 y 19:21 en La Paz | 2 partidas, 1 jugador, 50 % de victorias. Ranking con 563 puntos en normal y 160 en difícil. |
| AWS y caja física | Panel publicado, Function URL y partidas físicas | No verificado. La consulta de `CajaEnigmasPartidasV2` en AWS devolvió únicamente los dos registros del ensayo. |

[Exportación del ensayo](../datos/revision-v2-resultados.json) ·
[Código y despliegue de la API](../../../../lambda-reportes/README.md) ·
[Panel](../../../../reportes/README.md)

## Integración con AWS del 13/12/2026

Se probó la Function URL de `caja-enigmas-reportes` desde el panel
local en `http://127.0.0.1:8076`. La primera consulta recibió HTTP 502
y CloudWatch registró `Status: timeout` a los 3 s. Lucía aumentó el
tiempo de espera a 15 s. La repetición devolvió HTTP 200 con CORS para
el origen local. En el navegador, la caja `caja-enigmas-99` del 9 de
diciembre de 19:20 a 19:21 (La Paz) mostró 2 partidas, 1 jugador y
50 % de victorias. Se verificaron 563 puntos en normal y 160 en difícil
en la vista Ranking. Queda pendiente la prueba con partidas físicas y
el panel publicado.

## Medición de actualidad con la caja física

1. Abrir el panel conectado a AWS y filtrar por `caja-enigmas-01`, con un
   intervalo que incluya la sesión. Mantener el navegador en primer plano y
   dejar actuar la actualización automática de 60 s.
2. Terminar una partida física. Identificar en el histórico su evento
   `partida_resuelta` o `partida_perdida` por `idPartida` y anotar
   `tsGuardado`. Usar el mismo ID para confirmar el resumen en
   `CajaEnigmasPartidasV2`.
3. Registrar cuándo aparece la partida en el panel. Si el puntaje no
   cambia el ranking, usar el contador de partidas o la vista Jugador
   para observar su incorporación. Calcular la diferencia respecto a
   `tsGuardado`, con ambos instantes en la misma zona horaria.
4. Repetir diez veces y presentar media y máximo. Guardar capturas de las
   cuatro vistas con los filtros y el período visibles.

| Muestra | ID de partida | `tsGuardado` | Hora visible en el panel | Diferencia (s) |
|---|---|---|---|---:|
| 1 | | | | |
| 2 | | | | |
| 3 | | | | |
| 4 | | | | |
| 5 | | | | |
| 6 | | | | |
| 7 | | | | |
| 8 | | | | |
| 9 | | | | |
| 10 | | | | |
| **Media** | | | | |
| **Máximo** | | | | |
