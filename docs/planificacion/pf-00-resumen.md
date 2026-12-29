# Planificación — Proyecto Final: Escape Room IoT 2.0

El Proyecto Final ([consigna](../consigna/Proyecto_final.md)) completa el sistema de la P4. Toma como base la **propuesta *Escape Room IoT 2.0*** de Santiago (PDF en `docs/propuesta/`, que sube él mismo), ajustada al tiempo disponible y a lo que exige la consigna.

**Entrega: jueves 07/01/2027 a las 17:45** (enlace del repositorio por el LMS-UCB). **Meta interna: 14:00.** La fecha original era el 10/12/2026, y el [calendario](#calendario) de abajo es el de esa fecha.

| Integrante | Porción | Plan |
|---|---|---|
| Santiago Torres | Simón dice, Light Reflex y el prototipo físico | [pf-01-santiago-juegos-prototipo.md](pf-01-santiago-juegos-prototipo.md) |
| Adrián Mercado | El objeto conectado: contrato v3, portal WiFi, partida v3 e integración | [pf-02-adrian-firmware-red.md](pf-02-adrian-firmware-red.md) |
| Mateo Rojas | Juego de distancia, datos de la partida, score y skill | [pf-03-mateo-distancia-partidas.md](pf-03-mateo-distancia-partidas.md) |
| Lucía Escobar | Reportes completos, voz e informe | [pf-04-lucia-reportes-informe.md](pf-04-lucia-reportes-informe.md) |

**Criterios del reparto:**
- **Equitativo.** Cada uno tiene una porción de tamaño parecido, con código propio y mediciones propias.
- **Pocas dependencias.** Cada porción se puede hacer de punta a punta con el contrato v3 y dobles de prueba.
- **Defensa cruzada.** La revisión de la P4 (§5) pide que cada uno explique la capa de otro. Por eso cada uno **mide o revisa** esa capa:
  - Santiago, la Nube (prueba de la alerta);
  - Adrián, el hardware (revisa el PR del montaje);
  - Mateo, el firmware (escribe `DesafioDistancia` v2 y repite las pruebas sin conexión);
  - Lucía, todo el sistema, desde los reportes.
- **Commits equilibrados.** Lucía tenía 2 commits en la P4. Ahora todas sus piezas son código: la Lambda de reportes, el panel, el modelo y las pistas. Cada uno hace commits pequeños y frecuentes desde **su propia cuenta**, en su rama, e integra con un PR revisado por otro.

## Evaluación de la propuesta de Santiago

**Es viable con el alcance acotado.** Encaja con la arquitectura actual:
- la interfaz `Desafio` permite cambiar cada juego sin tocar la partida ni la Nube;
- el hardware no cambia;
- la lógica inmediata sigue en el ESP32 y AWS sincroniza, guarda y analiza.

Ajustes necesarios:

| Punto de la propuesta | Ajuste | Por qué |
|---|---|---|
| No incluye lo obligatorio de la consigna. | Se agregan el **RF16** (portal WiFiManager), el **RF18** (flujo de datos y frecuencia), el **RF19** (observaciones de la P4), las **mediciones ×10 con `seq`**, la **estabilidad ≥30 min** y la **carcasa**. | Son requisitos de la consigna. La construcción vale el 20 % de la nota (§4.4). |
| "No hubo observaciones." | La revisión dejó 5 recomendaciones y 2 observaciones menores. | El RF19 obliga a atenderlas con evidencia (tabla más abajo). |
| Objetivos de distancia generados al azar. | El **primer objetivo es `distanciaObjetivoCm`**, que se cambia por voz. Los demás salen al azar entre 10 y 40 cm, separados al menos 5 cm. | Se mantiene el RF14 (parámetros modificables por voz). |
| Tolerancia de ±1 cm durante 4 s en difícil. | **±2 cm, con mediana de 3 lecturas**, y se confirma midiendo. | En la P4 hubo lecturas aisladas del HC-SR04 sin causa determinada. Con ±1 cm el juego sería injugable. |
| Light Reflex con un umbral fijo. | `umbralLuzPorcentaje` (por voz) es el **aumento sobre la luz base**, que se mide al empezar cada intento. Se calibra en la sala de la defensa. | En la P4, la luz ambiente superó el umbral absoluto. |
| Dificultad "Medio". | El ID del slot sigue siendo **`normal`**, con "medio" como sinónimo. | Así no se rompen la skill ni los datos de la P4. |
| Score con "redondear". | **`ROUND_HALF_UP`**, con un test del ejemplo de la propuesta: 562,5 → 563. | El `round()` de Python redondea 562,5 a 562 (redondeo bancario). |
| Dónde se calcula el score. | **En la Nube**, en la Lambda de almacenamiento, al recibir el fin de la partida. Se guarda con escritura condicional. | El ranking usa datos de todas las cajas, la fórmula cambia sin reprogramar la placa y no se duplican partidas. |
| Jugador elegido por Alexa. | Pasa por el **Shadow** (`desired.jugador`), y la caja lo copia en sus eventos. | La consigna exige que toda interacción con el objeto pase por el Shadow. |
| Partidas aleatorias (pág. 9). | **Entra.** Cada partida juega los tres desafíos en un **orden al azar**, que decide el ESP32 al iniciarla. `partida_iniciada` lleva el `orden`, y cada evento de desafío lleva su `etapa` (1 a 3). | El grupo la eligió. Es barata, porque la interfaz `Desafio` ya hace que la partida no dependa del orden, y le da variedad a un juego que se repite. |
| Resto de las funciones complementarias (pág. 9). | **Fuera de alcance:** pistas con penalización, vidas, modo entrenamiento, logros y dificultad adaptativa. Van al informe como recomendaciones. | No llegan con calidad al jueves. La dificultad adaptativa responde además la pregunta de la defensa sobre "una regla de la Nube que ajuste la dificultad". |

**Punto de corte: miércoles 9 a las 12:00.** El juego v2 que a esa hora no funcione en la placa vuelve a su clase de la P4, que implementa la misma interfaz, y el resto del sistema no cambia. Así la demo nunca depende de un juego a medio terminar.

## Alcance

**Entra:**
1. Lo obligatorio: RF1–RF19, los RNF con las condiciones de §2.2 de la consigna y el mínimo privilegio aplicado.
2. Los tres juegos v2: Simón dice incremental, precisión de distancia y Light Reflex.
3. La partida v3: **orden aleatorio de los desafíos**, cronómetro de 180 s, partida **perdida** por errores o por tiempo, jugador y métricas de cada juego en los eventos.
4. Jugadores, score, récord y ranking, consultables por Alexa.
5. Los 4 reportes de la propuesta, más las alertas y los eventos por origen del mockup de la P4.

**No entra:** el resto de las funciones complementarias de la pág. 9 de la propuesta, ni una segunda placa obligatoria. Si Santiago tiene una ESP32 libre, se usa como `caja-enigmas-02` para la prueba del RF8; si no, `caja-enigmas-02` sigue siendo un Thing sin placa.

## Acuerdos que fija el contrato v3

Adrián los escribe en [contratos.md](../contratos.md) el **lunes 7 por la noche**, el grupo los aprueba, y desde ahí cada uno trabaja contra el contrato. Se mantienen la numeración de las secciones y los IDs de la v2: `memoria`, `distancia` y `luz` siguen siendo los IDs de los desafíos, aunque el jugador los vea como Simón dice, Distancia y Light Reflex.

| Tema | Acuerdo propuesto | Sección |
|---|---|---|
| Orden aleatorio | Lo implementa Adrián en `PartidaEnigmas` v3 (iteración 1). El ESP32 sortea el orden al iniciar cada partida. `partida_iniciada` lleva `orden` (lista de los 3 IDs), y `desafio_superado`/`desafio_fallado` llevan `etapa` (1–3). El Shadow sigue informando `desafioActual`. | 3.2 y 9.2 |
| Red (RF16) | WiFiManager en modo no bloqueante. AP `caja-enigmas-NN`; portal de 180 s; credenciales en la NVS. Se reabre manteniendo el **pulsador de inicio (GPIO 17) ≥3 s al encender**, sin hardware nuevo. El LED amarillo parpadea mientras el portal está activo. El portal muestra el código de vinculación. | 8 y nueva 11 |
| Shadow | `jugador` en `desired`/`reported`: minúsculas, de 2 a 20 caracteres, con `invitado` por defecto. `estadoPartida` suma `perdida`. Se agrega `tiempoRestanteS`, que se reporta al cambiar de desafío, no cada segundo. | 2 |
| `seq` | Contador de 32 bits en la NVS. Va en **cada evento** y en **cada reporte de lecturas**, y permite medir la integridad uno a uno. | 2 y 3 |
| Eventos | `partida_iniciada` suma `jugador`. `desafio_superado` y `desafio_fallado` suman las **métricas del juego**. Nuevo **`partida_perdida`**, con `motivo` (`errores` o `tiempo`). `partida_resuelta` y `partida_perdida` llevan `jugador`, `dificultad`, `desafiosCompletados`, `errores` y `tiempoRestanteS`. | 3.2 |
| Dificultad (tabla siguiente) | La define `ParametrosJuego` v3. Cada juego lee solo sus campos. | 2 y 10 |
| Interfaz `Desafio` | Agrega un método para escribir sus métricas en el evento y la cantidad de errores. Después de `Fallado`, `PartidaEnigmas` decide si reintenta o pierde según los errores permitidos. | 10 |
| Partidas (tabla nueva) | **`CajaEnigmasPartidasV2`**: un resumen por partida, escrito por la Lambda de almacenamiento con escritura condicional sobre (`thingName`, `idPartida`). Mateo fija las claves según los patrones de acceso siguientes. | 5.3 |
| Score | `max(0, redondear((100 × desafíos + 50 si gana + segundos restantes si gana − 10 × errores) × multiplicador))`, con multiplicadores de 1, 1,5 y 2. Límite de 180 s. | 9.4 (nueva) |
| Skill | `SeleccionarJugadorIntent` (slot `nombre`, `AMAZON.FirstName`), `ConsultarRecordIntent` y `ConsultarRankingIntent` (slot opcional `dificultad`). "Medio" es sinónimo de `normal`. | 7 |
| API de reportes | `caja-enigmas-reportes` con una Function URL de solo lectura. `GET` con `thing`, `desde` y `hasta` (ISO, hora de La Paz), y `dificultad` y `jugador` opcionales. Responde JSON con los indicadores ya calculados. CORS solo para el origen del panel. | 6 |

**Dificultades ajustadas** (la propuesta de Santiago, con los cambios de la tabla anterior):

| Juego | Parámetro | Fácil | Normal ("medio") | Difícil |
|---|---|---|---|---|
| Simón dice | Rondas necesarias | 3 | 5 | 7 |
| | Duración de cada luz | 800 ms | 500 ms | 300 ms |
| | Errores permitidos | 3 | 2 | 1 |
| Distancia | Objetivos consecutivos | 1 | 2 | 3 |
| | Tolerancia | ±3 cm | ±2 cm | ±2 cm (mediana de 3) |
| | Tiempo de estabilidad | 2 s | 3 s | 4 s |
| Light Reflex | Aciertos necesarios | 3 | 5 | 7 |
| | Ventana de reacción | 3 s | 2 s | 1 s |
| | Errores permitidos | 3 | 2 | 1 |
| | Señales engañosas (amarillo) | No | Sí | Sí |
| Partida | Multiplicador de score | ×1 | ×1,5 | ×2 |

**Patrones de acceso de `CajaEnigmasPartidasV2`** (Mateo los implementa y Lucía los consume):

| # | Patrón | Lo usa |
|---|---|---|
| P1 | Partidas de una caja en un rango de fechas | Reportes 01 y 03 |
| P2 | Partidas de un jugador, en orden cronológico | Reporte 04 y "¿cuál es mi récord?" |
| P3 | Mejores scores de una dificultad | Reporte 02 y "¿quién va primero?" |
| P4 | Una partida por (`thingName`, `idPartida`), para no duplicarla | Lambda de almacenamiento |

## Calendario

| Día | Meta del grupo | Cierre |
|---|---|---|
| **0 — lun 7 (noche)** | Contrato v3 aprobado y ramas creadas. Santiago sube su PDF. | El contrato v3 está en `main`. |
| **1 — mar 8** | Temprano, Adrián publica `Desafio.h` y `ParametrosJuego` v3. Cada uno avanza con sus dobles de prueba (tabla siguiente). En AWS se crean la tabla de partidas, la Lambda de reportes y los intents nuevos. | Los juegos v2 funcionan por Serial y la partida v3 pasa los tests en la PC. Un evento de fin de partida del cliente MQTT queda en `CajaEnigmasPartidasV2` con su score. El panel muestra los datos de la P4. |
| **2 — mié 9** | Por la mañana, la integración en la placa. **Punto de corte a las 12:00.** Por la tarde, las mediciones ×10, la estabilidad ≥30 min y los reportes con los datos de la sesión. | Tablas de resultados con media y máximo. Evidencias en `docs/evidencias/final/`. **Congelamiento a las 22:00.** |
| **3 — jue 10** | Se completa `INFORME_FINAL.md` con los registros, y se ensayan la demo y la defensa (20 min). | Enlace entregado antes de las 14:00 (límite: 17:45). |

**Congelamiento** (recomendación 1 de la revisión): desde el **miércoles a las 22:00** nadie borra, mueve ni renombra archivos. El jueves solo se edita el texto del informe y se agregan evidencias.

## Cómo trabajar sin bloquearse

| Quién necesita… | …de quién | Mientras tanto usa |
|---|---|---|
| Santiago y Mateo: los campos nuevos de la dificultad | Adrián | El contrato v3. Hasta el martes temprano, constantes locales con los mismos nombres. |
| Adrián: los juegos v2 | Santiago y Mateo | Los desafíos de la P4 y los desafíos falsos de `pio test -e pruebas`. |
| Mateo: los eventos de la partida v3 | Adrián | El **cliente de pruebas MQTT** de la consola, con los payloads de ejemplo del contrato v3. |
| Lucía: datos en la tabla de partidas | Mateo | El histórico real de la P4 para los reportes de partidas, desafíos y alertas, e ítems de prueba cargados a mano en `CajaEnigmasPartidasV2`. |
| Mateo: los intents nuevos | Lucía | Los nombres de los intents y slots del contrato v3. |
| Lucía: las pistas de los juegos nuevos | Santiago | La descripción de cada juego en la propuesta. |

**Puntos de integración (solo tres):**
1. **Lun 7:** el contrato v3.
2. **Mié 9 a la mañana:** el firmware en la placa (Adrián con Santiago y Mateo).
3. **Mié 9 a la tarde:** la sesión de mediciones (los cuatro).

## Reglas de trabajo

Son las de [AGENTS.md](../../AGENTS.md):
- Cada uno trabaja en su rama: `feat/juegos-final`, `feat/firmware-red-final`, `feat/partidas-final` y `feat/reportes-final`.
- Commits pequeños, en español y desde **su propia cuenta**.
- Se integra a `main` con un PR revisado por otro integrante.
- **Cada archivo tiene un solo dueño**, indicado al principio de cada plan. Si se necesita un cambio en un archivo ajeno, se le pide a su dueño.
- `INFORME_FINAL.md` es el único archivo compartido: Lucía crea el esqueleto con el responsable de cada sección.
- **Nunca subir secretos.** Las credenciales WiFi ahora viven en la NVS de la placa, no en el código.
- Si alguien necesita cambiar el contrato, lo avisa en el grupo **antes** y actualiza `docs/contratos.md` en el mismo PR.
- Las mediciones siguen §2.2 de la consigna: **≥10 repeticiones, con media y máximo, siempre con el objeto físico**, y la integridad **por `seq`**. Lo que no se midió se declara **"No verificado"**.
- **Al cerrar cada iteración, cada uno llena su registro**, como en la P4. Lucía arma el informe a partir de los registros.

## Registro de lo aplicado en cada iteración

Mismo formato que en la P4 ([p4-00-resumen.md](p4-00-resumen.md#registro-de-lo-aplicado-en-cada-iteración)). Cada campo alimenta una sección del informe (§3.2 de la consigna):

| Campo del registro | Sección del informe |
|---|---|
| Qué quedó funcionando (con el RF o RNF que cubre) | 3. Desarrollo e implementación |
| Archivos, commits y PR | 3. Estructura del código |
| Decisiones y por qué | 2. Análisis y diseño |
| Configuración hecha en las consolas o en el montaje, sin secretos | 3. Configuraciones |
| Pruebas y valores medidos (repeticiones, media y máximo) | 4. Pruebas y 5. Resultados |
| Evidencias (rutas en `docs/evidencias/final/`) | 9. Anexos |
| Cambios al contrato o al plan | 1 y 2 |
| Problemas y pendientes | 7. Conclusiones y 8. Recomendaciones |

## RF19: observaciones de la revisión de la P4

Lucía arma esta tabla en el informe con la acción realizada y la evidencia que entrega cada responsable.

| # | Observación (revisión de la P4) | Acción prevista | Responsable |
|---|---|---|---|
| 1 | Limpieza a 27 min del cierre, que borró el informe de la P3. | Se restauró `INFORME.md` y hay congelamiento el miércoles a las 22:00. | Adrián (restauración), todos (congelamiento) |
| 2 | Pocas muestras de voz → servo (2) y de la alerta de la Nube (1). | Voz → servo ×10. Alerta ×10, con `MINUTOS_SIN_REPORTE` bajado durante la prueba. | Lucía (voz), Santiago y Adrián (alerta) |
| 3 | RF8 sin dos cuentas con cajas distintas a la vez. | Prueba con dos cuentas de Alexa y dos cajas. | Lucía |
| 4 | Commits desequilibrados (Lucía: 2). | Un reparto con código para todos y commits desde la cuenta de cada uno. | Todos |
| 5 | Mejoras propias: quitar `DescribeTable`, limitar los logs y subir la memoria de la Lambda de almacenamiento. | Se aplican en la consola, se exportan a `config/aws/` y se vuelve a medir la latencia ×10. | Mateo (almacenamiento y skill), Adrián (vigilancia) |
| 6 | Menor: los comandos de banco `abrir`/`cerrar` mueven el servo en cualquier modo. | Funcionan solo en modo `manual`. | Adrián |
| 7 | Menor: "La umbral de luz…" y las frases con unidad que no llenan el slot (§4.6 de la P4). | Se corrige el artículo y se agregan frases con "centímetros" y "por ciento". | Mateo (texto), Lucía (modelo) |

## Trazabilidad: quién cubre cada requerimiento

| Requerimiento | Responsable principal | Apoyo |
|---|---|---|
| RF1–RF3 (objeto, reporte, `delta`) | Adrián | Santiago |
| RF4–RF9 (voz y vinculación), con jugador, récord y ranking | Mateo (handlers) | Lucía (modelo, RF8 con dos cuentas) |
| RF10–RF12 (reglas, validación, eventos con `origen`) | Mateo | Adrián (eventos y `seq`) |
| RF13 Edge (juegos y partida v3) | Adrián (partida), Santiago (Simón y Reflex), Mateo (distancia) | — |
| RF13 Nube (caja sin reportar y score) | Adrián (vigilancia), Mateo (score) | Santiago (prueba de la alerta) |
| RF14 (modo y parámetros por voz) | Mateo | Adrián |
| RF16 (portal cautivo) | Adrián | Santiago (pulsador e indicador accesibles) |
| RF17 (reportes con datos reales) | Lucía | Mateo (tabla de partidas) |
| RF18 (flujo de datos y frecuencia) | Lucía | — |
| RF19 (observaciones de la P4) | Lucía (tabla) | Cada responsable de la tabla anterior |
| RNF estabilidad ≥30 min | Adrián | Todos (en la sesión del miércoles) |
| RNF configuración de red | Adrián | — |
| RNF exactitud de medición y respuesta del Edge | Santiago | Mateo (distancia) |
| RNF integridad (por `seq`) y latencia del almacenamiento | Mateo | — |
| RNF respuesta de la Nube (alerta) | Santiago | Adrián |
| RNF operación sin conexión y reconexión | Mateo (mide) | Adrián (diseño) |
| RNF actualidad de los reportes | Lucía | — |
| RNF costo, ampliado con los reportes | Lucía | Mateo y Adrián (métricas) |
| Seguridad y mínimo privilegio | El dueño de cada recurso | Adrián revisa la política de IoT, y Mateo y Lucía sus roles |
| Construcción y presentación del prototipo (§4.4) | Santiago | Todos (ensayo) |

## Preguntas de la defensa que todos tienen que poder responder

Vienen de la revisión de la P4 (§5) y valen para los cuatro, además de las de cada plan:
- **Shadow:** por qué `solicitudPartida` es el valor reportado + 1, y qué pasa si un `delta` trae `modo: manual` y `cerradura: abierta` a la vez (orden de `aplicarOrdenes()`: primero la configuración).
- **Mediciones:**
  - cómo se cruzaron las 182 lecturas y los 94 eventos con DynamoDB (ahora, por `seq`);
  - por qué 12 ítems superaron los 5 s: arranques en frío con 128 MB;
  - por qué un corte de 16 min no generó alerta: la regla corre cada 5 min con un umbral de 15, así que solo se detectan los cortes de entre 15 y 20 min si una revisión cae dentro.
- **Partidas aleatorias:** quién sortea el orden (el ESP32, al iniciar), cómo se prueba sin azar (un generador falso en los tests) y por qué los reportes separan el progreso por **etapa** del rendimiento por **desafío**.
- **Edge / Nube:** por qué el juego no podría estar en la Nube (12 ms frente a 0,2–1,2 s, y el juego seguiría congelado durante un corte), por qué el score sí está en la Nube, y qué haría una regla de dificultad adaptativa (leer la tasa de victoria del histórico y escribir `desired.dificultad`, respetando la convivencia con la voz).
- **Nuevas del Proyecto Final:** cómo se reabre el portal y qué pasa con credenciales incorrectas; cómo se evita duplicar una partida en la tabla; de qué consulta sale cada indicador del panel y cada cuánto se actualiza; por qué la Function URL no expone claves ni permite escribir.
