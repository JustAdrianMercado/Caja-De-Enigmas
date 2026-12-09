# Plan de Mateo Rojas — Juego de distancia, datos de la partida, score y skill

**Rama:** `feat/partidas-final`

**Archivos a tu cargo:**
- en `firmware/include|src/`: `DesafioDistancia.*`, y `firmware/pruebas/distancia/`;
- `lambda-almacenamiento/**`;
- `lambda/**`, salvo `lambda/pistas.py` y su test `lambda/tests/test_catalogo_pistas.py`, que pasan a Lucía;
- en `config/aws/`: `politica-rol-almacenamiento*.json`, `politica-rol-lambda.json`, `permiso-invocacion-almacenamiento.json`, `reglas/**`, `tabla-historico.json`, `tabla-vinculaciones.json` y `tabla-partidas.json` (nuevo);
- `docs/evidencias/final/datos/`.

Ver los acuerdos en [pf-00-resumen.md](pf-00-resumen.md). Al cerrar cada iteración, llenás tu [registro](#registro-de-lo-aplicado).

Tu porción va de punta a punta: el juego de distancia en el ESP32 y, en la Nube, todo lo que pasa con una partida cuando termina (validarla, calcular el score, guardarla sin duplicar y responder por Alexa el récord y el ranking). El juego de distancia es tu **trabajo de firmware**: la revisión de la P4 pide que puedas explicar el firmware en la defensa.

## Iteración 0 — lun 7 (noche)
- Revisar y aprobar el contrato v3.
- Proponer las claves de la tabla de partidas según los 4 patrones de acceso de [pf-00-resumen.md](pf-00-resumen.md#acuerdos-que-fija-el-contrato-v3), y agregarlas al contrato (sección 5.3) en tu primer PR.

## Iteración 1 — mar 8 (mañana): juego de distancia (`DesafioDistancia` v2)
- Varios objetivos consecutivos (1, 2 o 3 según la dificultad):
  - **el primero es `distanciaObjetivoCm`**, que se cambia por voz;
  - los demás salen al azar entre 10 y 40 cm, separados al menos 5 cm.
- LEDs de guía: **rojo** demasiado cerca, **verde** dentro del rango, **amarillo** demasiado lejos.
- Hay que mantener la mano el tiempo de estabilidad (2, 3 o 4 s). Si sale del rango, la cuenta vuelve a cero y se registra una pérdida de estabilidad.
- **Mediana de 3 lecturas** antes de comparar con la tolerancia, porque en la P4 hubo lecturas aisladas sin causa.
- Métricas: objetivo y distancia medida, error absoluto medio, tiempo hasta alcanzar cada objetivo y pérdidas de estabilidad.
- **No bloquea `loop()`**: `pulseIn` limitado a unos 25 ms, como en la P4, y nada de `delay()`. Usa `SensorDistancia` de Santiago sin modificarlo.
- Probarlo por Serial con `firmware/pruebas/distancia` en las tres dificultades.

**Listo cuando:** el juego se supera en las tres dificultades por Serial e imprime sus métricas. Le avisás a Adrián para integrarlo el miércoles.

## Iteración 1 — mar 8 (tarde): datos y score en la Nube
- **AWS (consola, a mano), arreglos de la P4** (recomendación 5 de la revisión):
  - `caja-enigmas-almacenamiento` a **256 MB**;
  - quitar `dynamodb:DescribeTable`;
  - limitar `logs:CreateLogGroup` a `/aws/lambda/caja-enigmas-almacenamiento`;
  - limitar los logs de la skill (reemplazar `AWSLambdaBasicExecutionRole` por una política sobre su propio grupo).

  Exportar todo a `config/aws/`.
- **Regla `CajaEnigmasLecturas`:** agregar `seq` al SQL. Exportarla.
- **Tabla de partidas:** crearla en modo on-demand, con los GSI para los patrones de acceso. Exportarla a `config/aws/tabla-partidas.json`. Dar permiso de `PutItem` al rol del almacenamiento y de `Query` al de la skill.
- **`lambda-almacenamiento`:**
  - validar y guardar `seq`;
  - validar `partida_perdida` y los campos nuevos del fin de partida;
  - validar y guardar los campos de las **partidas aleatorias**, que publicará el firmware de Adrián: `orden` en `partida_iniciada` (lista con los 3 IDs, sin repetir) y `etapa` (1–3) en `desafio_superado`/`desafio_fallado`. Hoy `validacion.py` los descartaría en silencio, porque solo guarda campos conocidos;
  - al recibir `partida_resuelta` o `partida_perdida`, calcular el score y escribir el resumen con **escritura condicional** (`attribute_not_exists`), para que un evento repetido no duplique la partida.
- **`lambda-almacenamiento/puntuacion.py`:** la fórmula del contrato (9.4) como función pura, con **`ROUND_HALF_UP`**. Tests:
  - el ejemplo de la propuesta: `(300 + 50 + 45 − 20) × 1,5 = 562,5 → 563`;
  - una derrota (sin bono);
  - el score mínimo 0.
- Probar con el **cliente MQTT** de la consola y los payloads del contrato v3.

**Listo cuando:** un `partida_resuelta` publicado a mano queda en la tabla de partidas con su score, y si se publica dos veces sigue habiendo una sola partida.

## Iteración 1 — mar 8 (noche): skill
- Handlers nuevos, con tests y el patrón de los existentes:
  - `SeleccionarJugadorIntent`: escribe `desired.jugador` en el Shadow;
  - `ConsultarRecordIntent`: patrón P2;
  - `ConsultarRankingIntent`: patrón P3, con dificultad opcional.
- El progreso ("¿cómo voy?") suma el tiempo restante.
- Corregir el texto "La umbral de luz…" en `lambda/manejadores/cambiar_parametro.py`: usar "El" para el umbral (observación de la P4). Agregar el test.
- Actualizar el despliegue de `caja-enigmas-skill` con el zip generado desde `lambda/`.

## Iteración 2 — mié 9: integración y mediciones
**Mañana:** integrar tu juego en la placa con Adrián. **A las 12:00 es el punto de corte.**

**Tarde, en la sesión de mediciones** (≥10 repeticiones, con media y máximo, con la caja real):

| Prueba | Procedimiento |
|---|---|
| Integridad por identificador | Cruzar **uno a uno por `seq`** los eventos y las lecturas del registro serial con los ítems de DynamoDB. Listar los faltantes y los duplicados. Dejar el script en `lambda-almacenamiento/` o en `docs/evidencias/final/datos/`. |
| Latencia del almacenamiento | ×10 después de subir a 256 MB: `tsGuardado − tsObjeto`, igual que en la P4. Compararla con los 12 ítems de más de 5 s de la P4. |
| Partidas sin duplicados | Publicar dos veces el mismo fin de partida: queda una sola en la tabla. |
| **Cruce con el firmware: sin conexión y reconexión** | ×10: cortar el WiFi en medio de una partida y comprobar que el juego sigue, que la cola publica en orden al volver y que se aplica el `desired` pendiente. Los registros te ayudan a explicar `ColaEventos` y `tsObjeto`. |

**Evidencias:** exportaciones de DynamoDB y de CloudWatch en `docs/evidencias/final/datos/`.

## Iteración 3 — jue 10: informe
Secciones del informe:
- modelo de datos de DynamoDB, con la tabla de partidas y sus patrones de acceso;
- reglas de AWS IoT;
- Lambda de almacenamiento y score (por qué en la Nube, cómo evita duplicados);
- handlers nuevos de la skill;
- roles con mínimo privilegio;
- resultados de integridad y latencia.

## Para la defensa: qué repasar de los demás

La revisión de la P4 pide que **expliques el firmware**:
- `PartidaEnigmas`: los estados y cómo encadena los desafíos;
- el orden de `aplicarOrdenes()`: primero la configuración y después la cerradura;
- cómo funciona `ColaEventos` sin conexión;
- por qué `tsObjeto` se fija al ocurrir el evento y no al publicarlo.

Para eso revisás el PR de la partida v3 de Adrián y hacés las pruebas sin conexión. Además: el portal WiFi (cómo se reabre) y las preguntas comunes de [pf-00-resumen.md](pf-00-resumen.md#preguntas-de-la-defensa-que-todos-tienen-que-poder-responder).

## Registro de lo aplicado

Llenar al cerrar cada iteración, con lo que **de verdad** quedó hecho. Si un campo no aplica, "—". Qué va en cada campo: [pf-00-resumen.md](pf-00-resumen.md#registro-de-lo-aplicado-en-cada-iteración).

### Iteración 0 — lun 7
- **Qué quedó funcionando:** contrato v3 revisado y esquema de la tabla de partidas definido para P1–P4.
- **Archivos, commits y PR:** `docs/contratos.md` §5.3 y `config/aws/tabla-partidas.json` en `68cd850`. PR pendiente.
- **Decisiones y por qué:** clave de tabla por caja e ID para la condición de unicidad. Índices por caja/fecha, jugador/fecha y dificultad/score para consultas `Query`.
- **Configuración hecha:** definición local on-demand con tres GSI.
- **Pruebas y valores medidos:** revisión de las consultas contra el esquema y lectura local de la definición JSON.
- **Evidencias:** [flujo y despliegue](../evidencias/final/datos/README.md).
- **Cambios al contrato o al plan:** §5.3 agrega GSI y precisa el origen UTC de `tsFin`, según la asignación de Mateo.
- **Problemas y pendientes:** la tabla inicial tenía `idPartida` String. Se creó `CajaEnigmasPartidasV2` con Number y los tres GSI activos, conservando la tabla inicial. Lucía debe usar V2 en los reportes.

### Iteración 1 — mar 8
- **Qué quedó funcionando:** distancia v2 con guía LED, objetivos, mediana, estabilidad y métricas (RF13 Edge). La ingesta conserva `seq`, valida eventos v3 y guarda histórico y resumen con score (RF10–RF13 Nube). Alexa permite elegir jugador, consultar récord y ranking, y escuchar el tiempo restante. Se corrigió «El umbral de luz» (RF14 y RF19).
- **Archivos, commits y PR:** código de almacenamiento, score y políticas en `68cd850`. Manejadores de Alexa, repositorio de consulta y pruebas en `0a9834f`. `DesafioDistancia.*` y banco de distancia en `b23340b`. PR pendiente.
- **Decisiones y por qué:** pérdida de estabilidad es métrica y los errores del juego quedan en cero. Una victoria puntúa con el redondeo del contrato. El resumen se inserta por condición de clave y en un reintento se intentan ambos destinos. Se conserva la compatibilidad con los mensajes P4.
- **Configuración hecha:** V2 como destino de ambas Lambdas. Almacenamiento en 256 MB. Permisos de ambas reglas limitados a su cuenta y ARN de origen. Los ZIP verificados continúan desplegados.
- **Pruebas y valores medidos:** 224 pruebas Python, 124 pruebas PlatformIO nativas y 8 casos de distancia con ecos simulados. El score del ejemplo quedó en 563. Compilan el firmware integrado y el banco Serial. La compilación `caja` usó 21,2 % de RAM y 82,0 % de flash.
- **Evidencias:** [procedimientos, resultados locales y defensa](../evidencias/final/datos/README.md).
- **Cambios al contrato o al plan:** el banco propio `distancia_v2` queda bajo `firmware/pruebas/distancia/`; el entorno de diagnóstico P4 sigue disponible. El modelo de Alexa pertenece a Lucía.
- **Problemas y pendientes:** se corrigieron los 128 MB y los dos permisos de invocación sin `AWS:SourceAccount` detectados en la auditoría inicial. Quedan la prueba Serial física y el modelo de Lucía.

### Iteración 2 — mié 9
- **Qué quedó funcionando:** prueba local de la regla de eventos con una entrada v3, histórico y resumen simulados y respuestas del SDK de Alexa. Comparador de integridad por `seq` y latencia con comprobación sintética.
- **Archivos, commits y PR:** `lambda/tests/test_flujo_partida_v3.py`, `lambda-almacenamiento/ejemplos/partida-v3.json` y `docs/evidencias/final/datos/`. PR pendiente.
- **Decisiones y por qué:** se separan mediciones en línea y eventos encolados. Los mensajes sin hora de objeto solo sirven para la latencia desde la regla. El histórico conserva la clave P4, por lo que el comparador detecta eventuales duplicados con diferente `tsRegla`.
- **Configuración hecha:** —.
- **Pruebas y valores medidos:** después de la migración, V2 guardó la victoria con 563 y la derrota con 160. El duplicado exacto y el fin sin reloj conservaron el resumen original. AWS conservó 12 de 12 secuencias válidas de eventos y una lectura por Basic Ingest. Las 10 muestras a 256 MB dieron 124,3 ms de media y 174 ms de máximo de regla a `tsGuardado`. La serie previa a 128 MB dio 108,3 y 122 ms. Exactitud, integridad, latencia y reconexión con la caja física siguen **No verificado**.
- **Evidencias:** [guía de la sesión, consultas y comparador](../evidencias/final/datos/README.md).
- **Cambios al contrato o al plan:** —.
- **Problemas y pendientes:** esquema, memoria y permisos corregidos por CLI con autorización explícita. Adrián integra y prueba placa y reconexión. Santiago aporta montaje y mediciones del HC-SR04. Lucía compila el modelo v3 y configura V2 y sus índices en los reportes. [Migración y evidencias AWS](../evidencias/final/datos/README.md#migración-autorizada-a-cajaenigmaspartidasv2).

### Iteración 3 — jue 10
- **Qué quedó funcionando:** material de informe y defensa sobre arquitectura, modelo de datos, reglas, permisos, score, firmware y voz.
- **Archivos, commits y PR:** [anexo de datos](../evidencias/final/datos/README.md) y registro de este plan. PR pendiente.
- **Decisiones y por qué:** el anexo aporta el texto para incorporar a `INFORME_FINAL.md` cuando Lucía cree el esqueleto.
- **Configuración hecha:** —.
- **Pruebas y valores medidos:** score, unicidad y tres GSI confirmados en AWS. Los handlers de Alexa responden correctamente a una identidad sintética sin vinculación. Quedan las mediciones físicas y la comprobación de voz con una caja vinculada.
- **Evidencias:** [anexo de datos e integración](../evidencias/final/datos/README.md).
- **Cambios al contrato o al plan:** —.
- **Problemas y pendientes:** incorporar al informe compartido las exportaciones AWS enlazadas en el anexo y ensayar la demo con la caja.
