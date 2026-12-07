# Plan de Santiago Torres — Simón dice, Light Reflex y prototipo físico

**Rama:** `feat/juegos-final`

**Archivos a tu cargo:**
- en `firmware/include|src/`: `DesafioMemoria.*` (Simón dice), `DesafioLuz.*` (Light Reflex), `IndicadorLeds.*`, `Pulsador.*`, `SensorLuz.*`, `SensorDistancia.*`, `CerraduraServo.*` y `ConfiguracionHardware.h`;
- `firmware/pruebas/**`, salvo `pruebas/distancia`, que es de Mateo;
- `docs/GUIA_MONTAJE.md`, `docs/diagramas/**`, `docs/propuesta/**`;
- `docs/evidencias/final/montaje/` y `docs/evidencias/final/hardware/`.

Ver los acuerdos y la evaluación de tu propuesta en [pf-00-resumen.md](pf-00-resumen.md). Al cerrar cada iteración, llenás tu [registro](#registro-de-lo-aplicado).

Sos el dueño de dos de los tres juegos y del prototipo que se presenta. La construcción vale el **20 % de la nota** (§4.4 de la consigna) y se evalúa aparte de la demo.

## Iteración 0 — lun 7 (noche): propuesta y contrato
- Subir tu PDF a `docs/propuesta/Escape_Room_IoT_2_0_Propuesta_Final.pdf`, en un commit tuyo.
- Revisar con Adrián la tabla de dificultades del contrato v3, en especial la tolerancia de la distancia y la detección relativa de Light Reflex, y aprobarla.

## Iteración 1 — mar 8: los dos juegos por Serial
- **Simón dice** (`DesafioMemoria` v2):
  - la secuencia aleatoria crece de a un color por ronda;
  - los colores se muestran **de a uno**, con la duración por dificultad;
  - el jugador responde al terminar la ronda;
  - un error repite la ronda y lo cuenta;
  - se supera al llegar a las rondas necesarias.
  - Métricas: ronda máxima, aciertos, errores y tiempo medio de respuesta.
- **Light Reflex** (`DesafioLuz` v2):
  - ciclo de espera (rojo, durante un tiempo aleatorio), reacción (verde) y resultado (amarillo);
  - iluminar antes del verde es una anticipación, y no responder dentro de la ventana es una respuesta tardía; las dos cuentan como error;
  - exigir que la LDR vuelva a oscuro antes del siguiente intento;
  - señales engañosas en normal y difícil;
  - la detección es un **aumento de `umbralLuzPorcentaje` sobre la luz base** medida al empezar cada intento.
  - Métricas: reacción media, mínima y máxima, anticipaciones y respuestas tardías.
- **Reglas:**
  - **ninguno bloquea `loop()`**: solo `millis()`, sin `delay()`;
  - **el orden de los desafíos es aleatorio** en cada partida (lo implementa Adrián en `PartidaEnigmas`). Cada juego tiene que arrancar desde cero en `iniciar()` y dejar los LEDs apagados en `detener()`, sin suponer qué juego vino antes;
  - los dos implementan la interfaz `Desafio` v3 que publica Adrián el martes temprano. Hasta entonces, constantes locales con los nombres del contrato.
- Programas de prueba por Serial en `firmware/pruebas/` (uno por juego), como en la P4.

**Listo cuando:** cada juego se supera y se falla por Serial en las tres dificultades, e imprime sus métricas.

## Iteración 1 — mar 8 (en paralelo): el prototipo físico
- Carcasa o maqueta de la caja, con los **componentes fijados** y el **cableado ordenado**, sin conexiones sueltas. Se acepta la protoboard sobre una base.
- Accesibles desde afuera:
  - el **pulsador de inicio**, que además reabre el portal WiFi si se mantiene al encender;
  - los tres LEDs y los pulsadores de colores;
  - el HC-SR04 con espacio para la mano;
  - la LDR, donde se pueda iluminar con una linterna.
- Alimentación segura: capacitor de 470–1000 µF o fuente de 5 V con GND común. El servo no tiene que reiniciar la placa.
- Si algo cambia, actualizar `GUIA_MONTAJE.md` y el diagrama del circuito.

**Listo cuando:** la caja se puede llevar armada a la defensa y se ve como el caso de uso, no como una protoboard suelta.

## Iteración 2 — mié 9: integración y mediciones
**Mañana, con Adrián y Mateo:** integrar tus juegos en la placa. **A las 12:00 es el punto de corte**: el juego que no funcione vuelve a su clase de la P4.

**Tarde, en la sesión de mediciones** (≥10 repeticiones, con media y máximo, en la caja real):

| Prueba | Procedimiento |
|---|---|
| Exactitud del HC-SR04 | 10 lecturas a 10, 20 y 30 cm, con regla. Error medio y máximo. |
| Calibración de la LDR | Luz base de la sala de la defensa, y lectura con la linterna a la distancia de juego. Elegir y justificar `umbralLuzPorcentaje`. |
| Respuesta del Edge | ×10: desde la condición cumplida hasta la orden al servo (registro serial). |
| **Cruce con la Nube: alerta de vigilancia** | Con Adrián, ×10. Bajar `MINUTOS_SIN_REPORTE` y el período de la regla en la consola solo durante la prueba, apagar la placa y medir cuánto tarda la alerta en el GSI. Al terminar, restaurar los valores. |

**Evidencias:** fotos del prototipo en `docs/evidencias/final/montaje/`, y registros y tablas en `docs/evidencias/final/hardware/`.

## Iteración 3 — jue 10: informe y presentación
- Secciones del informe:
  - el caso de uso ampliado y su justificación;
  - la cantidad y el tipo de sensores y actuadores, con el HC-SR04 justificado;
  - los diagramas de bloques y del circuito;
  - la construcción del prototipo;
  - los resultados de tus mediciones.
- En la demo **presentás el problema, el caso de uso y el valor del sistema** (unos 3 de los 20 minutos).

## Para la defensa: qué repasar de los demás

La revisión de la P4 pide que **expliques la Nube**:
- la clave `ts` (`<fecha ISO>#<tipo>`) del histórico y el GSI disperso `alertas-por-fecha`;
- cómo detecta la vigilancia una caja sin reportar y por qué no escribe en `desired`;
- la validación de la Lambda de almacenamiento;
- ahora también: cómo se calcula el score en la Nube y por qué no se duplica una partida.

Además, las preguntas comunes de [pf-00-resumen.md](pf-00-resumen.md#preguntas-de-la-defensa-que-todos-tienen-que-poder-responder) y el portal WiFi de Adrián (cómo se reabre).

## Registro de lo aplicado

Llenar al cerrar cada iteración, con lo que **de verdad** quedó hecho. Si un campo no aplica, "—". Qué va en cada campo: [pf-00-resumen.md](pf-00-resumen.md#registro-de-lo-aplicado-en-cada-iteración).

### Iteración 0 — lun 7
- **Qué quedó funcionando:**
- **Archivos, commits y PR:**
- **Decisiones y por qué:**
- **Montaje y calibración (pines, valores, alimentación):**
- **Pruebas y valores medidos:**
- **Evidencias:**
- **Cambios al contrato o al plan:**
- **Problemas y pendientes:**

### Iteración 1 — mar 8
- **Qué quedó funcionando:**
- **Archivos, commits y PR:**
- **Decisiones y por qué:**
- **Montaje y calibración (pines, valores, alimentación):**
- **Pruebas y valores medidos:**
- **Evidencias:**
- **Cambios al contrato o al plan:**
- **Problemas y pendientes:**

### Iteración 2 — mié 9
- **Qué quedó funcionando:**
- **Archivos, commits y PR:**
- **Decisiones y por qué:**
- **Montaje y calibración (pines, valores, alimentación):**
- **Pruebas y valores medidos:**
- **Evidencias:**
- **Cambios al contrato o al plan:**
- **Problemas y pendientes:**
