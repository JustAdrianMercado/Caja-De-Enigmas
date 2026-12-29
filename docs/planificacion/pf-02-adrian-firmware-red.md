# Plan de Adrián Mercado — El objeto conectado: contrato v3, portal WiFi, partida v3 e integración

**Rama:** `feat/firmware-red-final`

**Archivos a tu cargo:**
- `docs/contratos.md` y `firmware/platformio.ini`;
- `firmware/src/main.cpp`;
- en `firmware/include|src/`: `Desafio.h`, `ParametrosJuego.*`, `AlmacenParametros.*`, `EstadoShadow.*`, `PartidaEnigmas.*`, `EventoCaja.h`, `EventoJson.*`, `ColaEventos.*`, `ConexionAwsIot.*`, `ConexionWifi.*`, `CodigoVinculacion.*`, `ConsolaSerial.*`, `RelojUtc.*` y `ConfiguracionAws.ejemplo.h`;
- `firmware/test/**`;
- `lambda-vigilancia/**`;
- en `config/aws/`: `politica-iot.json`, `regla-vigilancia.json` y `politica-rol-vigilancia.json`;
- `docs/evidencias/final/red/`.

Ver los acuerdos en [pf-00-resumen.md](pf-00-resumen.md). Al cerrar cada iteración, llenás tu [registro](#registro-de-lo-aplicado).

Sos el responsable de que el objeto se conecte (portal WiFi), se sincronice con el Shadow y juegue la partida v3 con los juegos de Santiago y de Mateo. **En la P4 tuviste 36 de los 55 commits** (según la revisión): en este reparto tu porción tiene el mismo tamaño que la de los demás, y no tomás piezas ajenas aunque vayas adelantado. Si te sobra tiempo, revisás PRs.

## Iteración 0 — lun 7 (noche): contrato v3 (desbloquea a los demás)
1. Escribir el **contrato v3** en `docs/contratos.md` con los acuerdos de [pf-00-resumen.md](pf-00-resumen.md#acuerdos-que-fija-el-contrato-v3):
   - la red (sección 11, nueva);
   - `jugador`, `perdida`, `tiempoRestanteS` y `seq` en el Shadow y en los eventos;
   - `partida_perdida`;
   - la tabla de dificultades;
   - la interfaz `Desafio` v3;
   - el score (9.4);
   - los intents nuevos;
   - la API de reportes.

   Incluir un payload de ejemplo de cada evento nuevo, para el cliente MQTT de Mateo. La tabla `CajaEnigmasPartidasV2` (sección 5.3) la completa Mateo en su PR.
2. Avisar al grupo y conseguir la aprobación de los cuatro.

**Listo cuando:** el contrato v3 está en `main` y nadie necesita preguntarte nada para empezar.

## Iteración 1 — mar 8: interfaces temprano, luego la partida v3 y el portal
**Temprano (desbloquea a Santiago y a Mateo):**
- **`Desafio.h` v3:** agrega un método para escribir sus métricas en el evento y la cantidad de errores del último intento.
- **`ParametrosJuego` v3:** la tabla de dificultades del contrato, con la validación de rangos. Es lógica pura, probada en la PC.

**Resto del día:**
- **`PartidaEnigmas` v3:**
  - **orden aleatorio** de los desafíos, sorteado al iniciar cada partida (Fisher-Yates). El azar entra por una interfaz `GeneradorAleatorio`: en la placa, `esp_random()`; en los tests, un generador falso que fija los valores. Sin generador, el orden queda fijo, para no romper `firmware/pruebas/desafios` de Santiago. `partida_iniciada` lleva `orden`, y cada evento de desafío su `etapa`;
  - cronómetro de 180 s, con `ahoraMs` recibido desde afuera;
  - partida **perdida** por superar los errores permitidos o por tiempo;
  - evento `partida_perdida` con `motivo`;
  - `jugador`, `dificultad`, `desafiosCompletados`, `errores` y `tiempoRestanteS` en el fin de partida;
  - las métricas del desafío en `desafio_superado`/`desafio_fallado`;
  - ampliar `test_partida_enigmas`.
- **`seq`:** contador en la NVS (`AlmacenParametros`), en cada evento (`EventoJson`) y en cada reporte de lecturas. Tests nativos.
- **`EstadoShadow`:** `jugador` en `desired`/`reported`, con validación (minúsculas, de 2 a 20 caracteres) y `invitado` por defecto. Guardarlo en la NVS. Ampliar `test_estado_shadow`.
- **RF16, `ConexionWifi` sobre WiFiManager** (`tzapu/WiFiManager` en `platformio.ini`):
  - **modo no bloqueante** (`setConfigPortalBlocking(false)` y `process()` en `loop()`), para que el juego siga sin red;
  - las credenciales quedan en la NVS;
  - el AP `caja-enigmas-NN` levanta el portal si no hay credenciales o si la conexión falla;
  - se reabre con el **pulsador de inicio mantenido ≥3 s al encender**;
  - el LED amarillo parpadea con el portal activo;
  - el **código de vinculación** aparece en el portal como parámetro informativo.
  - Se quita el uso de `ConfiguracionWifi.h` y se actualizan las instrucciones del `README.md`. La plantilla `ConfiguracionWifi.ejemplo.h` no se borra: queda marcada como obsoleta porque `INFORME.md` e `INFORME_P4.md` la enlazan (recomendación 1 de la revisión).
- **`ConsolaSerial`:** `abrir`/`cerrar` solo en modo `manual` (observación menor de la revisión).

**Listo cuando:**
- `pio test -e pruebas` pasa los casos de orden sorteado (con la etapa en cada evento y un sorteo nuevo en cada partida), pérdida por errores, pérdida por tiempo, `seq` creciente después de un reinicio y `jugador` inválido descartado;
- la placa suelta levanta el portal, guarda la red y se reconecta sola después de reiniciar.

## Iteración 2 — mié 9: integración y mediciones
**Mañana, con Santiago y Mateo y la caja:** integrar los juegos v2 en `main.cpp`. **A las 12:00 es el punto de corte**: el juego que no funcione vuelve a su clase de la P4. Jugar una partida completa en cada dificultad, una perdida por tiempo y una por errores, y comprobar los eventos en el cliente MQTT.

**Tarde, en la sesión de mediciones** (≥10 repeticiones, con media y máximo):

| Prueba | Procedimiento |
|---|---|
| Configuración de red | ×10: tiempo desde que se levanta el AP hasta conectarse a AWS con una red nueva. Además, el comportamiento ante una contraseña incorrecta y ante una red no disponible (se vuelve a abrir el portal y el juego sigue). |
| Reapertura del portal | ×10 con el pulsador mantenido al encender. |
| Alerta de vigilancia | ×10 con Santiago (ver su plan). Restaurar después `MINUTOS_SIN_REPORTE=15` y el período de 5 min. |
| Estabilidad prolongada | **≥30 min** de operación continua con el sistema completo, sin reinicios. Coordinar con los cuatro, porque en ese tiempo se juntan las partidas y los datos que se ven en los reportes. |

**AWS (consola, a mano):** limitar `logs:CreateLogGroup` del rol de la vigilancia a su propio grupo de logs, y exportarlo a `config/aws/politica-rol-vigilancia.json`. Revisar que la política de IoT siga siendo mínima con los temas del contrato v3.

## Iteración 3 — jue 10: informe
Secciones del informe:
- arquitectura actualizada;
- especificación del Shadow v3;
- diagrama de clases del firmware;
- **diagrama de estados del arranque y de la configuración de red** (portal, reconexión y reapertura);
- diagrama de estados de la partida v3;
- implementación del portal;
- política de IoT y rol de la vigilancia con sus permisos justificados;
- resultados de tus mediciones.

Revisar con Lucía que el repo no tenga secretos y que el enlace sea accesible.

## Para la defensa: qué repasar de los demás

La revisión de la P4 pide que **expliques el hardware**:
- el divisor del ECHO del HC-SR04 (5 V → 3,3 V con tres resistencias de 2,2 kΩ);
- el error de cableado de los pulsadores de la P4;
- por qué la LDR va en el ADC1 (el ADC2 no funciona con el WiFi);
- cómo se calibró el umbral de luz y cómo funciona ahora la detección relativa de Light Reflex.

Para eso revisás el PR del montaje de Santiago. Además, de Mateo: el score y la tabla de partidas. De Lucía: de qué consulta sale cada indicador. Y las preguntas comunes de [pf-00-resumen.md](pf-00-resumen.md#preguntas-de-la-defensa-que-todos-tienen-que-poder-responder).

## Registro de lo aplicado

Llenar al cerrar cada iteración, con lo que **de verdad** quedó hecho. Si un campo no aplica, "—". Qué va en cada campo: [pf-00-resumen.md](pf-00-resumen.md#registro-de-lo-aplicado-en-cada-iteración).

### Iteración 0 — lun 7
- **Qué quedó funcionando:** se restauró `INFORME.md` (P3), los documentos pasaron al Proyecto Final y se escribieron los planes `pf-*`. El contrato v3 se terminó el mié 9, con un día de atraso.
- **Archivos, commits y PR:** planificación en la PR #19 (mergeada). Contrato v3, `Desafio.h` v3 y `ParametrosJuego` v3 en la PR #21 (commits `7f89011` y `3c4b81d`).
- **Decisiones y por qué:** `Desafio` v3 agrega `errores()` y `escribirMetricas()` con implementación por defecto, así los juegos de la P4 siguen compilando y sirven de respaldo en el punto de corte.
- **Configuración hecha:** —
- **Pruebas y valores medidos:** 94 tests nativos con la tabla de dificultades v3.
- **Evidencias:** —
- **Cambios al contrato o al plan:** el contrato v3 completo.
- **Problemas y pendientes:** falta la aprobación de los cuatro en la PR #21.

### Iteración 1 — mar 8 (hecha el mié 9)
- **Qué quedó funcionando:**
  - `PartidaEnigmas` v3: orden aleatorio, límite de 180 s, partida perdida por errores o por tiempo, jugador y dificultad fijos durante la partida, métricas, `etapa` y `orden` en los eventos.
  - `seq` único para eventos y reportes, guardado en la NVS (`ContadorSeq`).
  - `jugador` y `tiempoRestanteS` en el Shadow, y el estado `perdida`.
  - Portal cautivo con WiFiManager, no bloqueante: credenciales en la NVS, reapertura con el pulsador de inicio mantenido 3 s al encender o con el comando `portal`, LED amarillo y código de vinculación en el portal.
  - `abrir` y `cerrar` de la consola solo en modo manual.
- **Archivos, commits y PR:** rama `feat/firmware-red-final`, PR apilada sobre la #21.
- **Decisiones y por qué:**
  - `ConfiguracionWifi.ejemplo.h` no se borra, se marca como obsoleta: `INFORME.md` e `INFORME_P4.md` la enlazan (recomendación 1 de la revisión).
  - El contador de `seq` se separó en `ContadorSeq`, con el almacenamiento detrás de una interfaz, para probar en la PC que sigue creciendo después de un reinicio.
  - Las líneas de red del monitor serie llevan `a los N ms`, para medir el tiempo de configuración sin cronómetro.
- **Configuración hecha:** —
- **Pruebas y valores medidos:** 124 tests nativos pasan (`pio test -e pruebas`). Compilan `pio run -e caja` (RAM 21,2 %, flash 82,2 %) y `firmware/pruebas` (`pio run -e desafios`).
- **Evidencias:** —
- **Cambios al contrato o al plan:** sección 11: la plantilla WiFi se conserva marcada como obsoleta.
- **Problemas y pendientes:** **no se probó en la placa.** Falta comprobar que el portal se abre, guarda la red y se reconecta sola, y jugar partidas con el orden sorteado.

### Iteración 2 — mié 9
- **Qué quedó funcionando:**
  - Procedimiento y planillas de las mediciones en `docs/evidencias/final/red/README.md`.
  - La política de IoT, revisada contra el contrato v3: sigue siendo mínima y no cambia, porque la v3 no agrega temas MQTT.
  - La política del rol de la vigilancia, preparada con `CreateLogGroup` limitado a su grupo de logs.
  - Sin secretos versionados en el repo (búsqueda de claves privadas, certificados, access keys y endpoint).
  - Borrador de las secciones del informe en la rama `docs/informe-final-adrian`.
- **Archivos, commits y PR:** PR #22 y rama `docs/informe-final-adrian` (sin PR).
- **Decisiones y por qué:** el borrador del informe va en una rama aparte. `INFORME_FINAL.md` lo crea Lucía, y así el borrador no llega a `main`.
- **Configuración hecha:** — (la política de la vigilancia se aplica a mano en IAM).
- **Pruebas y valores medidos:** — (sin placa conectada).
- **Evidencias:** —
- **Cambios al contrato o al plan:** —
- **Problemas y pendientes:**
  - Integrar los juegos v2: Santiago y Mateo todavía no habían subido sus ramas (se integraron después, en las PR #23 y #25).
  - Las mediciones ×10 con la caja, la alerta con Santiago y la estabilidad ≥30 min con los cuatro.
  - Aplicar la política de la vigilancia en IAM.

### Ajustes — lun 28/12 (revisión antes de la entrega)
- **Qué quedó funcionando:**
  - Al perder por tiempo se suman los errores del intento que quedó a medias. Antes no se restaban del score.
  - Un pedido de partida por voz no reinicia la partida en curso: podía ser una orden vieja, que llegaba al volver la red.
  - La conexión con AWS corre en una tarea aparte, y el juego no se detiene mientras conecta.
  - El portal WiFi responde 404 en las páginas que permitían cargar otro firmware o borrar la red sin contraseña.
  - El umbral de luz guardado por la P4 en la placa ya no se usa: tiene una clave nueva en la NVS.
  - Git deja subir los `.log` de `docs/evidencias/`.
- **Archivos, commits y PR:** rama `fix/ajustes-firmware-final`.
- **Decisiones y por qué:**
  - Mientras conecta, la conexión es solo de la tarea, y `loop()` mira una bandera atómica. Así ninguna de las dos espera a la otra.
  - No se eligió "no conectar durante una partida", que era más simple: los eventos llegarían a la Nube recién al terminar.
  - El firmware se compila sin los avisos internos del núcleo de Arduino (`CORE_DEBUG_LEVEL=0`), porque podían cortar una línea `Evento: {...}` del registro con el que se mide la integridad.
- **Configuración hecha:** —
- **Pruebas y valores medidos:**
  - 127 tests nativos pasan, 3 nuevos. Compila `pio run -e caja` (RAM 21,2 %, flash 80,2 %).
  - Banco integrado de Santiago: los 10 escenarios pasan, y la partida perdida por tiempo con un error da 90 puntos en vez de 100.
  - Simulación de `ConexionAwsIot` en la PC con dos hilos (no versionada): `loop()` no se detuvo en 48 intentos de conexión, y nunca usó el cliente MQTT a la vez que la tarea. Con la conexión dentro de `loop()`, como antes, la misma simulación se detiene hasta 10 s.
- **Evidencias:** —
- **Cambios al contrato o al plan:** los que lista el contrato en "Ajustes del 28/12/2026". Se corrigieron además datos que no coincidían con el montaje ni con AWS (divisor del ECHO, rol del almacenamiento y formato del endpoint).
- **Problemas y pendientes:**
  - **No se probó en la placa.** Los casos nuevos están en la sección 2 de la [guía de red](../evidencias/final/red/README.md).
  - El Shadow todavía pide el umbral de la P4 (85): hay que bajarlo por voz antes de la primera partida, y Santiago lo calibra en la sala.
  - Con una partida en curso, la skill sigue respondiendo "está pendiente" al pedir otra. Mateo puede leer `estadoPartida` para explicarlo.
  - Santiago puede quitar la nota "Pendiente de coordinación" de `firmware/pruebas/README.md`.
