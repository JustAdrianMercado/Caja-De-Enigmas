# Plan de Lucía Escobar — Reportes completos, voz e informe

**Rama:** `feat/reportes-final`

**Archivos a tu cargo:**
- `lambda-reportes/**` (nuevo): la Lambda `caja-enigmas-reportes`;
- `reportes/**` (nuevo): el panel web;
- `config/alexa/**` y `lambda/pistas.py`, con su test `lambda/tests/test_catalogo_pistas.py`;
- en `config/aws/`: `politica-rol-reportes.json` y `funcion-url-reportes.json` (nuevos);
- `docs/mockups/**`;
- `docs/evidencias/final/reportes/` y `docs/evidencias/final/voz/`;
- `INFORME_FINAL.md`: el esqueleto y la coordinación. Cada uno escribe sus secciones.

Ver los acuerdos en [pf-00-resumen.md](pf-00-resumen.md). Al cerrar cada iteración, llenás tu [registro](#registro-de-lo-aplicado).

Tu porción es la que **ve el docente al final de la demo**: los reportes con los datos reales del prototipo (RF17 y RF18), y la voz. La revisión de la P4 te marcó con 2 commits, así que **todas tus piezas son código**. Hacé commits pequeños y frecuentes desde tu cuenta: uno por indicador, uno por vista del panel, uno por cambio del modelo. Antes del primero, revisá `git config user.name` y `user.email`, porque en la P4 apareció un commit de autor "unknown".

## Iteración 0 — lun 7 (noche)
- Revisar y aprobar el contrato v3, en especial los intents nuevos y la API de reportes.
- Crear `INFORME_FINAL.md` con el esqueleto de §3.2 de la consigna (secciones 1 a 9, incluidas la tabla del RF19 y el diseño de los reportes) y el responsable de cada sección.

## Iteración 1 — mar 8: API de reportes, indicadores y panel
**`lambda-reportes/`** (Python 3.12, con la organización de las otras Lambdas):
- `lambda_function.py`: lee los parámetros `thing`, `desde`, `hasta`, `dificultad` y `jugador`; valida que el rango de fechas sea correcto y responde JSON.
- `servicios/repositorio_reportes.py`:
  - `Query` sobre `CajaEnigmasPartidas` (patrones P1–P3);
  - `Query` sobre `CajaEnigmasHistorico` para los eventos y el GSI `alertas-por-fecha` (patrón 6 de la P4);
  - leer **todas las páginas**.
- `indicadores.py`: funciones puras, con tests. Calcula los indicadores de los 4 mockups de la propuesta:

| Reporte | Indicadores | Decisión que apoya |
|---|---|---|
| 01 Rendimiento general | Partidas, jugadores, tasa de victoria, tiempo medio de victoria, ganadas y perdidas por dificultad, **eventos por origen** (`voz`/`edge`/`nube`) | Ajustar la dificultad por defecto. |
| 02 Ranking | La mejor partida de cada jugador por dificultad, desempatando por menor tiempo y luego por fecha | Fomentar la competencia y responder "¿quién va primero?". |
| 03 Progreso por desafío | Porcentaje que completa cada **etapa** (1.ª, 2.ª, 3.ª), y por **desafío**: tasa de éxito, tiempo medio y métricas de cada juego. Como el orden es aleatorio, un desafío aparece en distintas etapas: comparar el mismo desafío jugado primero y jugado último muestra cuánto influye el cansancio. | Recalibrar el juego que concentra las derrotas. |
| 04 Evolución individual | Scores de un jugador en el tiempo, récord y rendimiento por desafío | Orientar la práctica hacia el desafío más débil. |
| Alertas (mockup de la P4) | Cajas sin reportar, la más reciente primero | Revisar una caja antes de la siguiente sesión. |

**AWS (consola, a mano):**
- crear `caja-enigmas-reportes` con un rol que solo tenga `dynamodb:Query` sobre las dos tablas y sus índices;
- una **Function URL de solo lectura**, con CORS limitado al origen del panel;
- concurrencia reservada baja, para acotar el costo si alguien abusa de la URL pública;
- exportar todo a `config/aws/`.

En el informe, justificar por qué una URL pública sin claves es aceptable: solo lee datos del juego, no escribe en las tablas ni en el Shadow y no expone ninguna clave de AWS.

**`reportes/`** (panel web estático: HTML, CSS y JS, con Chart.js):
- filtros por **Thing** y **rango de fechas** (obligatorios), y por dificultad y jugador;
- las 4 vistas más la tabla de alertas;
- **actualización automática cada 60 s** y la hora de la última actualización visible.
- **Sin claves de AWS:** solo llama a la Function URL.
- Se publica con **GitHub Pages**, porque el repo es público (por ejemplo, con la acción de despliegue de contenido estático desde `reportes/`).

**Dobles de prueba mientras no hay partidas v3:** desarrollá los indicadores con el histórico real de la P4 (`docs/evidencias/p4/datos/`) y con ítems de prueba que cargues a mano en `CajaEnigmasPartidas`.

**Listo cuando:** el panel publicado muestra datos reales de DynamoDB filtrados por Thing y por fecha, y `indicadores.py` pasa sus tests.

## Iteración 1 — mar 8 (noche): voz
- **Modelo de interacción:**
  - `SeleccionarJugadorIntent`, `ConsultarRecordIntent` y `ConsultarRankingIntent`, con los nombres del contrato v3;
  - "medio" como sinónimo de `normal`;
  - frases con unidad ("a veinte centímetros", "al setenta por ciento"): observación de la P4, §4.6.

  Compilar y exportar a `config/alexa/`.
- **`pistas.py`:** reescribir las pistas de memoria y de luz para Simón dice y Light Reflex, según la propuesta de Santiago.

## Iteración 2 — mié 9: mediciones con la caja real

| Prueba | Procedimiento |
|---|---|
| Voz → servo | ×10 en modo manual: desde la frase en el simulador hasta el movimiento del servo (recomendación 2 de la revisión). |
| RF8 con varios usuarios | Dos cuentas de Alexa vinculadas a **cajas distintas a la vez** (recomendación 3): cada una controla solo su caja. |
| Frases nuevas | Las frases de jugador, récord, ranking y unidades, más 10 frases que no están en el modelo, como en la P4. |
| Actualidad de los reportes | ×10: desde `tsGuardado` de un ítem hasta que aparece en el panel. Tiene que ser coherente con la actualización de 60 s declarada en el RF18. |
| Reportes con los datos de la sesión | Capturas de cada vista con las partidas jugadas el miércoles, en `docs/evidencias/final/reportes/`. |

## Iteración 3 — jue 10: informe y entrega
- Armar `INFORME_FINAL.md` con los registros de los cuatro. Tus secciones:
  - diseño de la skill;
  - **diseño de los reportes**: indicador, decisión que apoya, consulta de DynamoDB y flujo hasta el panel (RF18);
  - herramienta elegida y su justificación;
  - **tabla del RF19** (la de [pf-00-resumen.md](pf-00-resumen.md#rf19-observaciones-de-la-revisión-de-la-p4), con la acción y la evidencia reales);
  - **costos ampliados** con la Lambda de reportes, la Function URL y GitHub Pages;
  - conclusiones y recomendaciones, incluidas las funciones complementarias que quedaron fuera.
- Revisar que no queden notas pendientes ni texto sin revisar, porque la consigna lo exige.
- Comprobar que todos los enlaces del informe funcionen y entregar el enlace por el LMS antes de las 14:00.

## Para la defensa: qué repasar de los demás

La revisión de la P4 pide que **puedas explicar cualquier parte del sistema**, en especial:
- la skill: intents, slots y por qué se usa el **ID de la resolución de entidades** y no el texto;
- las pistas progresivas;
- **cómo se calcula cada indicador del panel con DynamoDB**, que ahora además programás vos.

Repasá también:
- el portal WiFi (cómo se reabre y qué pasa con una contraseña incorrecta);
- `PartidaEnigmas` (cuándo se pierde una partida);
- cómo evita Mateo duplicar una partida;
- el divisor del HC-SR04 y la LDR en el ADC1;
- las preguntas comunes de [pf-00-resumen.md](pf-00-resumen.md#preguntas-de-la-defensa-que-todos-tienen-que-poder-responder).

## Registro de lo aplicado

Llenar al cerrar cada iteración, con lo que **de verdad** quedó hecho. Si un campo no aplica, "—". Qué va en cada campo: [pf-00-resumen.md](pf-00-resumen.md#registro-de-lo-aplicado-en-cada-iteración).

### Iteración 0 — lun 7
- **Qué quedó funcionando:**
- **Archivos, commits y PR:**
- **Decisiones y por qué:**
- **Configuración hecha:**
- **Pruebas y valores medidos:**
- **Evidencias:**
- **Cambios al contrato o al plan:**
- **Problemas y pendientes:**

### Iteración 1 — mar 8
- **Qué quedó funcionando:**
- **Archivos, commits y PR:**
- **Decisiones y por qué:**
- **Configuración hecha:**
- **Pruebas y valores medidos:**
- **Evidencias:**
- **Cambios al contrato o al plan:**
- **Problemas y pendientes:**

### Iteración 2 — mié 9
- **Qué quedó funcionando:**
- **Archivos, commits y PR:**
- **Decisiones y por qué:**
- **Configuración hecha:**
- **Pruebas y valores medidos:**
- **Evidencias:**
- **Cambios al contrato o al plan:**
- **Problemas y pendientes:**
