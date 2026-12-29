# Contratos entre componentes — versión 3 (Proyecto Final)

Este documento fija los nombres, formatos y reglas que comparten el firmware, las Lambdas, la skill y los reportes, para que cada integrante trabaje en paralelo. **Si alguien necesita cambiar algo de aquí, lo avisa en el grupo antes de cambiar su código** y actualiza este archivo en el mismo PR.

**Versión 3, propuesta por Adrián el 09/12/2026** para el Proyecto Final ([planificación](planificacion/pf-00-resumen.md#acuerdos-que-fija-el-contrato-v3)). Entra en vigor cuando la aprueban los cuatro en el PR.
- La versión 2 (Práctica 4) está en el historial de Git (commit `9def690`) y su informe en [INFORME_P4.md](../INFORME_P4.md). La versión 1 (Práctica 3) está en el commit `176abf6` y su informe en [INFORME.md](../INFORME.md).
- La numeración de las secciones es la de la v1 y la v2, porque el código la cita (por ejemplo, "contratos.md, sección 2"). Las secciones nuevas van al final de cada capítulo.
- Los IDs de los desafíos siguen siendo `memoria`, `distancia` y `luz`, aunque el jugador los vea como **Simón dice**, **Precisión de distancia** y **Light Reflex**.

**Cambios respecto de la v2:**
- **Jugadores:** `jugador` en el Shadow y en todos los eventos de la partida. Lo elige Alexa.
- **Partida v3:** orden aleatorio de los desafíos, límite de 180 s, partida **perdida** por errores o por tiempo, y métricas de cada juego en los eventos.
- **Integridad:** `seq` en cada mensaje que publica el ESP32.
- **Tabla de dificultades** nueva (juegos de la propuesta *Escape Room IoT 2.0*).
- **Score** calculado en la Nube (sección 9.4) y tabla de partidas `CajaEnigmasPartidasV2` (sección 5.3).
- **Red:** portal cautivo con WiFiManager (sección 11). Las credenciales WiFi ya no están en el código.
- **Skill:** jugador, récord y ranking. **Reportes:** Lambda `caja-enigmas-reportes` con una Function URL de solo lectura.

**Ajustes del 28/12/2026** (firmware 0.5.1, Adrián). Los aprueba el grupo en el PR:
- Un pedido de partida por voz ya no reinicia la partida en curso; el pulsador de inicio sí (secciones 2 y 9).
- Al perder por tiempo, `errores` incluye los del intento que quedó a medias (secciones 3.2 y 10).
- La conexión con AWS corre en una tarea aparte, para que el juego no se detenga mientras conecta (sección 11).
- El portal WiFi responde 404 en las páginas que permitían cargar otro firmware o borrar la red (sección 11).
- La Lambda de reportes no reserva concurrencia, porque la cuenta no lo permite (sección 6).

## 1. AWS

| Elemento | Valor |
|---|---|
| Región | `us-east-1` (N. Virginia), para todo: IoT Core, Lambda, DynamoDB y EventBridge. |
| Cuenta | Una sola cuenta del grupo, con un usuario IAM por integrante. Nadie usa la cuenta raíz ni crea access keys. |
| Nombre de los Things | `caja-enigmas-NN`, con dos dígitos. `caja-enigmas-01` es la caja real; `caja-enigmas-02` es un Thing sin placa (o la segunda placa, si hay una para la prueba del RF8). |
| Política de IoT | `CajaEnigmasPolitica` ([config/aws/politica-iot.json](../config/aws/politica-iot.json)), asociada al certificado de cada Thing. Sin cambios en la v3: los temas del Shadow y `caja-enigmas/${iot:Connection.Thing.ThingName}/eventos`. |
| Client id MQTT | Igual al nombre del Thing (la política lo exige). |
| Endpoint de datos | `xxxxxxxx-ats.iot.us-east-1.amazonaws.com` (IoT Core → Settings). No va en el código: se guarda en la configuración local del firmware, **sin** `https://`, y en la variable `IOT_ENDPOINT` de la Lambda de la skill, **con** `https://`. |

## 2. Documento Shadow (Shadow clásico, sin nombre)

| Atributo | Sección | Tipo | Valores válidos | Por defecto | Quién lo escribe |
|---|---|---|---|---|---|
| `cerradura` | `desired` / `reported` | string | `"abierta"`, `"cerrada"` | `"cerrada"` | Lambda de la skill, solo en modo `manual` / ESP32 |
| `modo` | `desired` / `reported` | string | `"juego"`, `"manual"` | `"juego"` | Lambda de la skill / ESP32 |
| `dificultad` | `desired` / `reported` | string | `"facil"`, `"normal"`, `"dificil"` | `"normal"` | Lambda de la skill / ESP32 |
| `jugador` (**v3**) | `desired` / `reported` | string | De 2 a 20 letras **minúsculas sin tildes** (`a`–`z`). | `"invitado"` | Lambda de la skill / ESP32 |
| `distanciaObjetivoCm` | `desired` / `reported` | entero | 10–40 | 20 | Lambda de la skill / ESP32 |
| `umbralLuzPorcentaje` | `desired` / `reported` | entero | 10–95 | 40 (provisional) | Lambda de la skill / ESP32 |
| `solicitudPartida` | `desired` / `reported` | entero | ≥ 0 | 0 | Lambda de la skill (la incrementa) / ESP32 (la adopta) |
| `longitudSecuencia` | `reported` | entero | 3, 5 o 7 | según la dificultad | ESP32 |
| `toleranciaCm` | `reported` | entero | 3 o 2 | según la dificultad | ESP32 |
| `estadoPartida` | `reported` | string | `"esperando"`, `"en_curso"`, `"resuelta"`, `"perdida"` (**v3**) | `"esperando"` | ESP32 |
| `desafioActual` | `reported` | string | `"memoria"`, `"distancia"`, `"luz"`, `"ninguno"` | `"ninguno"` | ESP32 |
| `idPartida` | `reported` | entero | ≥ 0 | 0 | ESP32 (contador local en NVS) |
| `tiempoRestanteS` (**v3**) | `reported` | entero | 0–180 | 180 | ESP32 |
| `distanciaCm` | `reported` | entero | 2–400 | se omite si no hay lectura válida | ESP32 |
| `luzPorcentaje` | `reported` | entero | 0–100 | — | ESP32 |
| `codigoVinculacion` | `reported` | string de 4 dígitos | `"0000"`–`"9999"` | generado en el primer arranque | ESP32 |
| `firmware` | `reported` | string | versión semántica, p. ej. `"0.5.0"` | — | ESP32 |
| `seq` (**v3**) | `reported` | entero | ≥ 1 | — | ESP32 (sección 3.4) |

**Dificultad.** `dificultad` fija todos los valores de esta tabla (propuesta de Santiago, ajustada en la [planificación](planificacion/pf-00-resumen.md#evaluación-de-la-propuesta-de-santiago)). Solo `longitudSecuencia` y `toleranciaCm` se reportan en el Shadow; ninguno se escribe en `desired`. El código de referencia es [firmware/src/ParametrosJuego.cpp](../firmware/src/ParametrosJuego.cpp).

| Juego | Campo de `ParametrosJuego` | `facil` | `normal` ("medio") | `dificil` |
|---|---|---|---|---|
| Simón dice (`memoria`) | `longitudSecuencia`: rondas necesarias (largo final de la secuencia) | 3 | 5 | 7 |
| | `duracionColorMs`: cuánto se muestra cada color | 800 | 500 | 300 |
| Distancia (`distancia`) | `objetivosDistancia`: objetivos consecutivos | 1 | 2 | 3 |
| | `toleranciaCm`: ± sobre cada objetivo, con la mediana de 3 lecturas | 3 | 2 | 2 |
| | `estabilidadDistanciaMs`: tiempo dentro del rango | 2000 | 3000 | 4000 |
| Light Reflex (`luz`) | `aciertosLuz`: aciertos necesarios | 3 | 5 | 7 |
| | `ventanaReaccionMs`: tiempo para reaccionar | 3000 | 2000 | 1000 |
| | `hayLucesEnganosas`: señales engañosas | no | sí | sí |
| Simón y Light Reflex | `erroresPermitidos`: errores que se toleran en cada desafío | 3 | 2 | 1 |
| Partida (Nube) | Multiplicador del score (sección 9.4) | ×1 | ×1,5 | ×2 |

`distanciaObjetivoCm` y `umbralLuzPorcentaje` son parámetros de calibración que se cambian por separado, por voz:
- `distanciaObjetivoCm` es el **primer objetivo** del juego de distancia.
- `umbralLuzPorcentaje` es el **aumento** de luz, en puntos de porcentaje, sobre la luz base que Light Reflex mide al empezar cada ciclo. En la P4 era un umbral absoluto, y la luz ambiente lo superaba. Su valor por defecto es provisional: Santiago lo calibra en la sala de la defensa y lo actualiza aquí.

**`solicitudPartida`** es un contador para que la orden "iniciar partida" sea idempotente.
- La skill escribe `desired.solicitudPartida = reported.solicitudPartida + 1`.
- Cuando el ESP32 recibe un valor distinto del suyo, lo adopta y lo reporta. Si está en modo `juego` y no hay una partida en curso, además inicia una.
- Con una partida en curso la adopta sin reiniciarla: puede ser una orden vieja, que quedó pendiente mientras la caja no tenía red. Para empezar de nuevo está el pulsador de inicio.
- Un mismo valor repetido no inicia dos partidas. Una orden escrita como texto ("iniciar") quedaría en el `delta` para siempre.

**`jugador`** (v3). La skill lo normaliza antes de escribirlo: minúsculas, sin tildes ni espacios (`"Lucía"` → `"lucia"`). El ESP32 rechaza cualquier otro valor. La caja copia el jugador vigente al **iniciar** cada partida y lo pone en todos sus eventos; si cambia durante una partida, vale desde la siguiente.

**`tiempoRestanteS`** (v3). Segundos que le quedan a la partida **en el momento del reporte**: 180 en `esperando`, los que quedaban al terminar en `resuelta` y `perdida`, y 0 si se perdió por tiempo. No se reporta cada segundo. Para saber el tiempo actual, la skill usa la hora en que AWS recibió el valor:

```text
restante = max(0, tiempoRestanteS − (ahora − metadata.reported.tiempoRestanteS.timestamp))
```

Ejemplo con una orden pendiente:

```json
{
  "state": {
    "desired":  { "modo": "juego", "dificultad": "dificil", "jugador": "lucia", "solicitudPartida": 8 },
    "reported": { "cerradura": "cerrada", "modo": "juego", "dificultad": "normal",
                  "jugador": "invitado", "distanciaObjetivoCm": 20, "umbralLuzPorcentaje": 40,
                  "solicitudPartida": 7, "longitudSecuencia": 5, "toleranciaCm": 2,
                  "estadoPartida": "esperando", "desafioActual": "ninguno", "idPartida": 11,
                  "tiempoRestanteS": 180, "distanciaCm": 63, "luzPorcentaje": 22,
                  "codigoVinculacion": "4821", "firmware": "0.5.0", "seq": 1532 },
    "delta":    { "dificultad": "dificil", "jugador": "lucia", "solicitudPartida": 8 }
  }
}
```

Reglas:
- **Solo la Lambda de la skill escribe en `desired`** y **solo el ESP32 escribe en `reported`**.
- El ESP32 ignora en el `delta` los atributos que no conoce y los valores fuera de la lista o del rango. Si recibe un valor inválido, no cambia nada y vuelve a reportar su estado real.
- Después de aplicar un `delta`, el ESP32 reporta el nuevo estado. Así `reported` vuelve a coincidir con `desired` y AWS borra el `delta`.
- El ESP32 nunca borra `desired`.
- **En modo `juego`, el ESP32 ignora `cerradura` en el `delta`.** Además, al pasar a modo `juego` la skill pone `desired.cerradura` en `null` en la misma actualización. Si no lo hiciera, una orden vieja de "abrir" dada en modo manual quedaría en el `delta` y abriría la caja en medio de una partida.
- El modo, la dificultad, el jugador, los parámetros, `solicitudPartida`, `idPartida` y `seq` se guardan en NVS: después de un reinicio sin red, el juego sigue configurado igual y los contadores no se repiten.

## 3. Temas MQTT

### 3.1 Shadow (sin cambios respecto de la v1)

Prefijo: `$aws/things/<thingName>/shadow/`

| Tema | Dirección | Uso |
|---|---|---|
| `update` | ESP32 → AWS | Publica `{"state":{"reported":{...}}}`. |
| `update/delta` | AWS → ESP32 | Recibe los cambios de `desired` que difieren de `reported`. |
| `get` | ESP32 → AWS | Al conectar o reconectar pide el Shadow completo (payload vacío). |
| `get/accepted` | AWS → ESP32 | Respuesta al `get`: si trae `state.delta`, se aplica (orden pendiente). |
| `update/rejected`, `get/rejected` | AWS → ESP32 | Opcionales: registrar errores por Serial. |

<a id="32-eventos-nuevo"></a>
### 3.2 Eventos

Tema: `caja-enigmas/<thingName>/eventos`. Lo publican el ESP32 y, solo para las pistas, la Lambda de la skill. Un mensaje es un evento, en JSON plano.

| `tipo` | Lo publica | Campos, además de `tipo` y `seq` |
|---|---|---|
| `partida_iniciada` | ESP32 | `idPartida`, `jugador`, `dificultad`, `origen` (`edge` = pulsador, `voz` = `solicitudPartida`), `orden` |
| `desafio_superado` | ESP32 | `idPartida`, `jugador`, `dificultad`, `desafio`, `etapa`, `duracionMs`, `intentos`, `errores`, `metricas` |
| `desafio_fallado` | ESP32 | `idPartida`, `jugador`, `dificultad`, `desafio`, `etapa`, `intentos`, `errores`, `metricas` |
| `partida_resuelta` | ESP32 | `idPartida`, `jugador`, `dificultad`, `duracionMs`, `desafiosCompletados`, `errores`, `tiempoRestanteS` |
| `partida_perdida` (**v3**) | ESP32 | `idPartida`, `jugador`, `dificultad`, `motivo`, `desafio`, `etapa`, `duracionMs`, `desafiosCompletados`, `errores`, `tiempoRestanteS` |
| `cerradura` | ESP32 | `cerradura` (`abierta` o `cerrada`), `origen` (`voz`, `edge` o `nube`) |
| `pista` | Lambda de la skill | `desafio`, `origen` (`voz`). **No lleva `seq`**: no lo publica el ESP32. |

| Campo | Tipo | Valores válidos |
|---|---|---|
| `seq` | entero | ≥ 1 (sección 3.4) |
| `idPartida` | entero | ≥ 1 |
| `jugador` | string | Como en el Shadow (sección 2). |
| `dificultad` | string | `facil`, `normal`, `dificil` |
| `origen` | string | `voz`, `edge`, `nube` |
| `orden` | lista de 3 strings | Los tres IDs de `desafio`, sin repetir, en el orden sorteado para esa partida (sección 9.2). |
| `desafio` | string | `memoria`, `distancia`, `luz` |
| `etapa` | entero | 1–3: posición del desafío en el `orden` de su partida. |
| `duracionMs` | entero | 0–3 600 000 |
| `intentos` | entero | 1–99 |
| `errores` | entero | 0–99. En los eventos de desafío, los de ese desafío; en el fin de partida, los de toda la partida. |
| `desafiosCompletados` | entero | 0–3 |
| `tiempoRestanteS` | entero | 0–180 |
| `motivo` | string | `errores` (un desafío superó sus errores permitidos) o `tiempo` (pasaron 180 s). |
| `metricas` | objeto | Las métricas del juego (tabla siguiente). Cada valor es un entero de 0 a 3 600 000. Puede venir vacío (`{}`) con los juegos de la P4. |
| `tsObjeto` | string, ISO-8601 UTC con ms | Hora del ESP32. Se omite si todavía no hay hora NTP (por ejemplo, arrancó sin red). |

**Métricas de cada juego** (como máximo 6 por evento; las escribe cada desafío, sección 10):

| `desafio` | Claves de `metricas` |
|---|---|
| `memoria` | `rondaMaxima`, `aciertos`, `tiempoRespuestaMedioMs` |
| `distancia` | `objetivosLogrados`, `errorMedioMm`, `tiempoMedioObjetivoMs`, `perdidasEstabilidad` |
| `luz` | `aciertos`, `reaccionMediaMs`, `reaccionMinimaMs`, `reaccionMaximaMs`, `anticipaciones`, `tardias` |

Reglas:
- **`duracionMs` de `desafio_superado`** cuenta desde el primer intento de ese desafío, con los reintentos incluidos. `intentos` es 1 más la cantidad de veces que terminó en `Fallado` y se reinició.
- **`duracionMs` de `partida_resuelta` y `partida_perdida`** cuenta desde el inicio de la partida.
- **`desafio_fallado`** se publica cada vez que un intento termina en `Fallado`. Si con ese fallo el desafío supera sus errores permitidos, le sigue `partida_perdida` con `motivo = errores`.
- **`partida_perdida` por tiempo** no publica `desafio_fallado`: `desafio` y `etapa` dicen dónde estaba el jugador al vencer el tiempo, y `errores` incluye los del intento que quedó a medias.
- El ESP32 **satura** `duracionMs` en 3 600 000, `intentos` y `errores` en 99, y cada métrica en 3 600 000. Así un evento de una partida muy larga no queda fuera del rango y no se descarta.
- **`origen` de la cerradura:**
  - `voz` cuando el servo se mueve por un `delta`, porque solo la skill escribe `desired.cerradura`;
  - `edge` cuando lo mueve el juego: cierra al iniciar una partida y abre al resolverla;
  - `nube` queda reservado para una regla futura.
- El `thingName` **no** va en el payload. La regla lo toma del tema, y la política de IoT impide que una caja publique en el tema de otra.

**Payloads de ejemplo** (para probar con el cliente MQTT de la consola de IoT, en el tema `caja-enigmas/caja-enigmas-01/eventos`):

```json
{ "tipo": "partida_iniciada", "seq": 1533, "idPartida": 12, "jugador": "lucia", "dificultad": "normal",
  "origen": "voz", "orden": ["luz", "memoria", "distancia"], "tsObjeto": "2026-12-09T15:20:03.120Z" }

{ "tipo": "desafio_superado", "seq": 1536, "idPartida": 12, "jugador": "lucia", "dificultad": "normal",
  "desafio": "luz", "etapa": 1, "duracionMs": 18450, "intentos": 1, "errores": 1,
  "metricas": { "aciertos": 5, "reaccionMediaMs": 412, "reaccionMinimaMs": 301,
                "reaccionMaximaMs": 655, "anticipaciones": 1, "tardias": 0 },
  "tsObjeto": "2026-12-09T15:20:21.570Z" }

{ "tipo": "desafio_fallado", "seq": 1540, "idPartida": 12, "jugador": "lucia", "dificultad": "normal",
  "desafio": "memoria", "etapa": 2, "intentos": 1, "errores": 3,
  "metricas": { "rondaMaxima": 3, "aciertos": 8, "tiempoRespuestaMedioMs": 640 },
  "tsObjeto": "2026-12-09T15:21:02.004Z" }

{ "tipo": "partida_perdida", "seq": 1541, "idPartida": 12, "jugador": "lucia", "dificultad": "normal",
  "motivo": "errores", "desafio": "memoria", "etapa": 2, "duracionMs": 58884,
  "desafiosCompletados": 1, "errores": 4, "tiempoRestanteS": 121, "tsObjeto": "2026-12-09T15:21:02.004Z" }

{ "tipo": "partida_resuelta", "seq": 1602, "idPartida": 13, "jugador": "lucia", "dificultad": "normal",
  "duracionMs": 135000, "desafiosCompletados": 3, "errores": 2, "tiempoRestanteS": 45,
  "tsObjeto": "2026-12-09T15:30:10.310Z" }

{ "tipo": "cerradura", "seq": 1603, "cerradura": "abierta", "origen": "edge",
  "tsObjeto": "2026-12-09T15:30:10.310Z" }
```

### 3.3 Frecuencia de reporte

- **Por evento:** cada cambio de `cerradura`, `estadoPartida`, `desafioActual`, `modo`, `dificultad`, `jugador` o parámetros se reporta en el Shadow en ≤ 1 s. Cada evento de la tabla 3.2 se publica en el momento.
- **Periódico de respaldo:** reporte completo del Shadow cada **60 s**, con las lecturas `distanciaCm` y `luzPorcentaje` y el `tiempoRestanteS` del momento. Las lecturas también se reportan en cada cambio de desafío.
- **Sin conexión:**
  - el juego sigue funcionando, incluido el límite de 180 s;
  - los eventos se guardan en una cola de **20 eventos** y se publican en orden al reconectar, uno por vuelta de `loop()`; si la cola se llena, se descarta el más viejo;
  - si AWS rechaza el mismo evento 3 veces con la caja conectada (por ejemplo, porque falta el permiso en la política), se descarta y se cuenta, para que no trabe la cola;
  - las lecturas sin conexión no se guardan, porque solo interesa la actual.
- **Justificación:** el juego produce eventos discretos que se reportan de inmediato. El respaldo de 60 s mantiene el Shadow vigente y da una serie de lecturas con unos 1 440 mensajes por día y por caja. La estimación de costo completa va en el informe.

### 3.4 Identificador de mensaje `seq` (nuevo)

Sirve para medir la integridad del almacenamiento **uno a uno** (§2.2 de la consigna).
- Es **un solo contador de 32 bits** para todo lo que publica el ESP32: cada evento y cada reporte del Shadow llevan un `seq` distinto y mayor que el anterior.
- Se guarda en la NVS, así sigue creciendo después de un reinicio.
- **Eventos:** el `seq` se asigna al crear el evento, junto con `tsObjeto`, y se imprime por Serial (`Evento: {...}`). Un evento que se descarta por cola llena deja un hueco: es una pérdida real.
- **Reportes:** el `seq` se asigna al publicar. Si la publicación falla, el próximo reporte reutiliza el mismo número, así un reporte que nunca salió no cuenta como perdido.
- La regla `CajaEnigmasLecturas` copia `state.reported.seq` en cada lectura, y la regla de eventos lo recibe en el payload.
- **Medición:** se cruzan los `seq` del registro serial con los de `CajaEnigmasHistorico` (de la misma caja y el mismo rango) para listar los faltantes y los duplicados.

## 4. Vinculación usuario ↔ caja (sin cambios respecto de la v1)

1. El ESP32 muestra su código de 4 dígitos por Serial al iniciar, lo publica en `reported.codigoVinculacion` y, desde la v3, lo muestra también en el portal WiFi (sección 11).
2. El usuario dice: *"vincula mi caja **uno** con el código **cuatro ocho dos uno**"*.
3. La Lambda arma `thingName = "caja-enigmas-" + f"{numeroCaja:02d}"`.
4. Valida que el Thing exista (`DescribeThing`); si no existe, lo informa y no guarda nada.
5. Lee el Shadow (`GetThingShadow`) y compara `codigo` con `reported.codigoVinculacion`; si no coinciden, lo informa y no guarda nada.
6. Guarda o reemplaza la vinculación (`PutItem`). Una vinculación nueva **reemplaza** a la anterior (cambiar de caja).
7. Desvincular hace `DeleteItem`.

Un usuario tiene como máximo una caja vinculada.

## 5. DynamoDB

### 5.1 `CajaEnigmasVinculaciones` (sin cambios respecto de la v1)

| Elemento | Valor |
|---|---|
| Capacidad | *On-demand*. |
| Clave de partición | `userId` (S): `context.System.user.userId` de la solicitud de Alexa. |
| Atributos | `thingName` (S), `fechaVinculacion` (S, ISO-8601 UTC, p. ej. `2026-11-08T15:20:00Z`). |

<a id="52-cajaenigmashistorico-nueva"></a>
### 5.2 `CajaEnigmasHistorico`

Guarda las lecturas, los eventos y las alertas de todas las cajas. Capacidad *on-demand*.

| Elemento | Valor |
|---|---|
| Clave de partición | `thingName` (S). |
| Clave de ordenamiento | `ts` (S): `<ISO-8601 UTC con ms>#<tipo o evento>`, p. ej. `2026-11-21T15:20:03.120Z#desafio_superado`. El sufijo evita que dos ítems del mismo milisegundo se pisen, y el prefijo de fecha permite consultar por rango. |
| `tipo` (S) | `lectura`, `evento` o `alerta`. |
| `evento` (S) | Solo en los eventos: el `tipo` del mensaje de la sección 3.2. |
| Campos del mensaje | Los de la sección 3.2, o `distanciaCm` y `luzPorcentaje` en las lecturas. **v3:** también `seq` en lecturas y eventos, y `orden`, `etapa`, `metricas` y los campos del fin de partida en los eventos. |
| `tsObjeto` (S) | Si vino en el mensaje. |
| `tsRegla` (N) | Epoch en ms, de la función `timestamp()` de la regla. |
| `tsGuardado` (N) | Epoch en ms, en el momento del `PutItem`. Sirve para medir la latencia del almacenamiento. |
| `expiraEn` (N) | Epoch en s. **Solo en las lecturas**, a 30 días. Es el atributo de TTL de la tabla. |
| GSI `alertas-por-fecha` | Clave de partición `categoriaAlerta` (S) y de ordenamiento `ts` (S). Es **disperso**: solo los ítems de alerta tienen `categoriaAlerta` (`sin_reporte`). |

Para `ts` se usa `tsObjeto` si vino en el mensaje y, si no, `tsRegla`.

**Patrones de acceso** (los reportes y la lógica de la Nube usan solo estos):

| # | Patrón | Cómo se resuelve |
|---|---|---|
| 1 | Eventos de una caja en un rango de fechas (historial de partidas) | `Query` por `thingName` con `ts BETWEEN`, filtrando `tipo = evento`. |
| 2 | Partidas iniciadas y resueltas de una caja en el día | Igual que el 1, con el rango del día y filtrando `evento`. |
| 3 | Fallos, intentos, duración, etapa y métricas de cada desafío en un rango de fechas | Igual que el 1, con `desafio_superado` y `desafio_fallado`, y agrupando por `desafio` o por `etapa`. |
| 4 | Pistas pedidas por desafío | Igual que el 1, con `evento = pista`. |
| 5 | Última lectura de una caja (vigilancia) | `Query` por `thingName` con `ScanIndexForward = false`, leyendo los últimos ítems hasta encontrar una lectura. |
| 6 | Alertas recientes de todas las cajas | `Query` sobre el GSI `alertas-por-fecha` con `categoriaAlerta = sin_reporte`, `ScanIndexForward = false`. |
| 7 (**v3**) | Mensajes de una caja en un rango, para cruzar por `seq` | Igual que el 1, sin filtrar `tipo`, leyendo `seq`. |

### 5.3 `CajaEnigmasPartidasV2`

Un resumen por partida terminada, con su score. Lo escribe la Lambda de almacenamiento al recibir `partida_resuelta` o `partida_perdida`, con **escritura condicional** (`attribute_not_exists`) para que un evento repetido no duplique la partida. Capacidad *on-demand*.

`CajaEnigmasPartidasV2` reemplaza a `CajaEnigmasPartidas`, que se conserva con el esquema anterior. Los consumidores del Proyecto Final deben usar `TABLA_PARTIDAS=CajaEnigmasPartidasV2`. El contrato de los eventos y los nombres de los índices se conservan.

| Atributo | Tipo | Origen |
|---|---|---|
| `thingName`, `idPartida` | S, N | El tema y el evento. Juntos identifican la partida (patrón P4). |
| `jugador`, `dificultad` | S | El evento. |
| `resultado` | S | `ganada` (`partida_resuelta`) o `perdida` (`partida_perdida`). |
| `motivo`, `desafio`, `etapa` | S, S, N | Solo en las perdidas. |
| `duracionMs`, `desafiosCompletados`, `errores`, `tiempoRestanteS` | N | El evento. |
| `score` | N | Calculado por la Lambda (sección 9.4). |
| `tsFin` | S | Fecha del evento de fin, sin el sufijo del histórico. ISO-8601 UTC con ms, de `tsObjeto` o, en su ausencia, de `tsRegla`. |
| `seq` | N | El del evento de fin de partida. |

La [definición de la tabla](../config/aws/tabla-partidas.json) materializa los cuatro patrones de la [planificación](planificacion/pf-00-resumen.md#acuerdos-que-fija-el-contrato-v3). Los tres GSI proyectan todos los atributos.

| Patrón | Tabla o índice | Partición | Ordenamiento | Operación |
|---|---|---|---|---|
| P1 | `partidas-por-caja-fecha` | `thingName` (S) | `tsFin` (S) | `Query` por caja con `tsFin BETWEEN`. |
| P2 | `partidas-por-jugador-fecha` | `jugador` (S) | `tsFin` (S) | `Query` por jugador con rango opcional. Para el récord se recorren las páginas y se conserva el mayor score. |
| P3 | `partidas-por-dificultad-score` | `dificultad` (S) | `score` (N) | `Query` descendente. Alexa lee hasta tres partidas entre todas las cajas. Los empates de score ocupan filas separadas. |
| P4 | `CajaEnigmasPartidasV2` | `thingName` (S) | `idPartida` (N) | `PutItem` con `attribute_not_exists(thingName)`, evaluado para el par de claves. |

## 6. Lambdas, reglas de AWS IoT y regla programada

| Función | Carpeta | Disparador | Responsabilidad | Rol y permisos mínimos | Variables de entorno |
|---|---|---|---|---|---|
| `caja-enigmas-skill` | `lambda/` | Alexa Skills Kit, con verificación del Skill ID | Backend de la skill. | `caja-enigmas-lambda-rol` ([política](../config/aws/politica-rol-lambda.json)): los de la v2, más `dynamodb:Query` sobre los dos índices de voz de `CajaEnigmasPartidasV2`, y logs solo de su propio grupo. | `TABLA_VINCULACIONES=CajaEnigmasVinculaciones`, `TABLA_PARTIDAS=CajaEnigmasPartidasV2`, `PREFIJO_THING=caja-enigmas-`, `IOT_ENDPOINT`. |
| `caja-enigmas-almacenamiento` | `lambda-almacenamiento/` | Reglas `CajaEnigmasLecturas` y `CajaEnigmasEventos` | Valida tipos y rangos (secciones 2 y 3.2), descarta los mensajes inválidos registrando el motivo, enriquece (`thingName`, `ts`, `tsGuardado`, `expiraEn`) y guarda. **v3:** al recibir el fin de una partida, calcula el score y escribe el resumen en `CajaEnigmasPartidasV2`. **256 MB.** | `caja-enigmas-almacenamiento-role-l861lr23` (lo creó la consola): `dynamodb:PutItem` sobre `CajaEnigmasHistorico` y `CajaEnigmasPartidasV2`, y logs solo de su propio grupo. | `TABLA_HISTORICO=CajaEnigmasHistorico`, `TABLA_PARTIDAS=CajaEnigmasPartidasV2`, `DIAS_RETENCION_LECTURAS=30`. |
| `caja-enigmas-vigilancia` | `lambda-vigilancia/` | Regla programada de EventBridge `caja-enigmas-vigilancia-cada-5-min`, `rate(5 minutes)` | Lógica de la Nube: detecta las cajas sin reportar (sección 9.3). | `caja-enigmas-vigilancia-rol` ([política](../config/aws/politica-rol-vigilancia.json)): `iot:ListThings`, y `dynamodb:Query` y `dynamodb:PutItem` sobre `CajaEnigmasHistorico`, y logs solo de su propio grupo. No usa el GSI. | `TABLA_HISTORICO=CajaEnigmasHistorico`, `PREFIJO_THING=caja-enigmas-`, `MINUTOS_SIN_REPORTE=15`. |
| `caja-enigmas-reportes` (**v3**) | `lambda-reportes/` | **Function URL** de solo lectura, con CORS solo para el origen del panel. No reserva concurrencia: la cuenta puede correr 10 ejecuciones a la vez entre todas sus Lambdas, y AWS exige dejar 100 sin reservar | Calcula los indicadores de los reportes (sección 6.1). | `caja-enigmas-reportes-rol`: solo `dynamodb:Query` sobre `CajaEnigmasHistorico`, `CajaEnigmasPartidasV2` y sus índices, y logs solo de su propio grupo. | `TABLA_HISTORICO`, `TABLA_PARTIDAS=CajaEnigmasPartidasV2`, `ORIGEN_PANEL`. |

Todas usan Python 3.12 en us-east-1.

**Reglas de AWS IoT** (SQL versión `2016-03-23`; acción: invocar `caja-enigmas-almacenamiento`):

```sql
-- CajaEnigmasLecturas: lecturas de los sensores que llegan en el reporte del Shadow.
-- v3: copia seq para medir la integridad uno a uno.
SELECT state.reported.distanciaCm AS distanciaCm,
       state.reported.luzPorcentaje AS luzPorcentaje,
       state.reported.seq AS seq,
       'lectura' AS tipo, topic(3) AS thingName, timestamp() AS tsRegla
FROM '$aws/things/+/shadow/update/accepted'
WHERE NOT isUndefined(state.reported.distanciaCm)
   OR NOT isUndefined(state.reported.luzPorcentaje)

-- CajaEnigmasEventos: eventos del juego, de la cerradura y de las pistas (sin cambios).
SELECT *, 'evento' AS tipoMensaje, topic(2) AS thingName, timestamp() AS tsRegla
FROM 'caja-enigmas/+/eventos'
```

- La regla de eventos agrega `tipoMensaje` y no `tipo`, porque `tipo` ya viene en el payload con el nombre del evento.
- Ninguna de las dos reglas usa un rol IAM. Para invocar la Lambda, AWS IoT usa el permiso basado en recursos de la función, que la consola agrega al crear la acción.
- Lo mismo vale para la regla programada de EventBridge.
- Las definiciones exportadas van en `config/aws/reglas/` y las políticas de los roles en `config/aws/`.

### 6.1 API de reportes (nueva)

`GET <Function URL>?thing=caja-enigmas-01&desde=2026-12-09T08:00&hasta=2026-12-09T20:00[&dificultad=normal][&jugador=lucia]`

- `thing`, `desde` y `hasta` son obligatorios. `desde` y `hasta` están en **hora de La Paz** (UTC−4); la Lambda los pasa a UTC para comparar con `ts`.
- `dificultad` y `jugador` son opcionales y usan los valores del contrato.
- Responde JSON con los indicadores ya calculados de los reportes 01 a 04 de la propuesta, las alertas y los eventos por origen. **Lucía documenta la forma exacta de la respuesta** en `lambda-reportes/README.md`.
- Solo lee: no escribe en ninguna tabla ni en el Shadow, y no expone claves. El panel web (`reportes/`) la consulta cada 60 s.

## 7. Skill de Alexa

| Elemento | Valor |
|---|---|
| Idioma | Spanish (US), `es-US`. |
| Nombre de invocación | `caja de enigmas` |
| Modelo exportado | `config/alexa/modelo-interaccion.es-US.json` |

| Intent | Slots | Efecto |
|---|---|---|
| `VincularCajaIntent` | `numeroCaja` (`AMAZON.NUMBER`), `codigo` (`AMAZON.FOUR_DIGIT_NUMBER`) | Vincula o cambia la caja (RF7, RF9). |
| `DesvincularCajaIntent` | — | Elimina la vinculación (RF9). |
| `ConsultarCerraduraIntent` | — | Lee `reported.cerradura` (RF6). |
| `AbrirCerraduraIntent` | — | `desired.cerradura = "abierta"` (RF5). **Solo en modo `manual`**; en modo `juego` se rechaza (sección 9.1). |
| `CerrarCerraduraIntent` | — | `desired.cerradura = "cerrada"` (RF5). **Solo en modo `manual`**; en modo `juego` se rechaza. |
| `IniciarPartidaIntent` | — | Incrementa `desired.solicitudPartida`. En modo `manual` se rechaza. |
| `PedirPistaIntent` | — | Lee `reported.desafioActual` e `idPartida`. Entrega las tres pistas de `lambda/pistas.py` en orden y luego repite la tercera. Reinicia la secuencia al cambiar la partida, el desafío o la sesión. Publica un evento `pista` por cada pista entregada. Sin una partida en curso, lo explica. |
| `ConsultarProgresoIntent` | — | Responde con `estadoPartida` y `desafioActual`. **v3:** en `en_curso`, también el tiempo restante (sección 2); en `perdida`, el motivo no está en el Shadow, así que solo dice que se perdió. |
| `CambiarModoIntent` | `modo` (`TipoModo`) | `desired.modo`. Al pasar a `juego`, además `desired.cerradura = null` (sección 2). |
| `ConsultarModoIntent` | — | Lee `reported.modo`. |
| `CambiarDificultadIntent` | `dificultad` (`TipoDificultad`) | `desired.dificultad`. |
| `CambiarParametroIntent` | `parametro` (`TipoParametro`), `valor` (`AMAZON.NUMBER`) | Valida el rango de la sección 2. Si es válido, escribe en `desired`; si no, explica el rango y no escribe nada. |
| `ConsultarParametrosIntent` | — | La dificultad, `longitudSecuencia`, `toleranciaCm`, `distanciaObjetivoCm` y `umbralLuzPorcentaje` reportados. |
| `ConsultarSensoresIntent` | — | Lee las mediciones `reported.distanciaCm` y `reported.luzPorcentaje` de la caja vinculada. Informa cada lectura válida y avisa si alguna o ambas faltan o son inválidas. No escribe en el Shadow. |
| `SeleccionarJugadorIntent` (**v3**) | `nombre` (`AMAZON.FirstName`) | Normaliza el nombre (sección 2) y escribe `desired.jugador`. Si después de normalizar no tiene de 2 a 20 letras, lo explica y no escribe nada. Vale desde la próxima partida. |
| `ConsultarRecordIntent` (**v3**) | — | El mejor score del jugador reportado en la caja vinculada, con su dificultad y fecha (patrón P2 de `CajaEnigmasPartidasV2`). Sin partidas, lo explica. |
| `ConsultarRankingIntent` (**v3**) | `dificultad` (`TipoDificultad`, opcional) | Los 3 mejores scores de la dificultad pedida o, si no se dice, de la reportada (patrón P3). |
| `AMAZON.HelpIntent`, `CancelIntent`, `StopIntent`, `FallbackIntent`, `NavigateHomeIntent` | — | Intents integrados. |

**Tipos de slot propios.** El backend usa el **ID** de la resolución de entidades, que coincide con el valor del Shadow, y nunca el texto que dijo el usuario. `jugador` es la excepción: `AMAZON.FirstName` no tiene IDs, por eso la skill normaliza el texto.

| Tipo | ID | Valor y sinónimos |
|---|---|---|
| `TipoModo` | `juego` | juego; jugar, automático |
| `TipoModo` | `manual` | manual; operador |
| `TipoDificultad` | `facil` | fácil; sencillo |
| `TipoDificultad` | `normal` | normal; medio |
| `TipoDificultad` | `dificil` | difícil; complicado |
| `TipoParametro` | `distanciaObjetivoCm` | distancia objetivo; distancia |
| `TipoParametro` | `umbralLuzPorcentaje` | umbral de luz; luz |

Lucía puede agregar sinónimos y frases (por ejemplo, con "centímetros" y "por ciento") sin cambiar este contrato; los IDs no se cambian.

Todo intent que actúa sobre una caja resuelve primero la vinculación del `userId`. Si no la hay, la skill explica cómo vincular (RF8).

## 8. Hardware

Los valores del firmware están todos en [firmware/include/ConfiguracionHardware.h](../firmware/include/ConfiguracionHardware.h); al calibrar el montaje se cambia solo ese archivo. El cableado está en [docs/GUIA_MONTAJE.md](GUIA_MONTAJE.md).

| Elemento | Valor | Nota |
|---|---|---|
| Placa | ESP32 DOIT DEVKIT V1 (`esp32doit-devkit-v1`). | Una sola placa en el prototipo. |
| Servo SG90 (señal) | GPIO 18. | Ángulos en `ConfiguracionHardware.h`; calibrar con `firmware/pruebas/servo`. |
| LEDs rojo, amarillo y verde | GPIO 25, 26 y 27. | Cada uno con una resistencia de 220 Ω. **v3:** el amarillo también parpadea mientras el portal WiFi está activo y no hay una partida en curso (sección 11). |
| Pulsadores rojo, amarillo, verde e inicio | GPIO 13, 14, 16 y 17. | Entre el pin y GND, con `INPUT_PULLUP`: `LOW` = pulsado. Antirrebote de 50 ms. **v3:** mantener el de inicio **≥ 3 s al encender** abre el portal WiFi. |
| HC-SR04 | TRIG en GPIO 23, ECHO en GPIO 19. | Se alimenta con 5 V. **El ECHO sale a 5 V: divisor con tres resistencias de 2,2 kΩ** (dos en paralelo arriba y una a GND) para llevarlo a 3,3 V. |
| LDR | GPIO 34. | Divisor con 10 kΩ. **Tiene que ir en ADC1 (GPIO 32–39)**, porque ADC2 no funciona con el WiFi encendido. |
| Alimentación | Fuente externa de 5 V con **GND común con el ESP32**, o como mínimo un capacitor de 470–1000 µF en los 5 V del servo. | El servo y el HC-SR04 generan picos de corriente que pueden reiniciar el ESP32 si se alimentan solo desde VIN. |

Santiago puede ajustar los pines al montar, actualizando esta tabla y `ConfiguracionHardware.h` en el mismo PR.

## 9. Modos de operación y lógica de control

### 9.1 Convivencia de la voz con la lógica automática

El servo lo pueden mover el juego (al resolver los desafíos) y la voz (RF5). Para que no se contradigan, hay dos modos:

| | Modo `juego` (por defecto) | Modo `manual` (operador) |
|---|---|---|
| Para qué | Jugar. | Guardar el premio, probar o reiniciar la caja. |
| Quién mueve la cerradura | Solo el juego: cierra al iniciar una partida y abre al resolverla. | Solo la voz y, en el banco de pruebas, los comandos `abrir` y `cerrar` de la consola serial. |
| "Abre / cierra la caja" | Se rechaza con una explicación, p. ej. *"La caja está en modo juego: hay que resolver los desafíos o pasarla a modo manual"*. No escribe nada en el Shadow. | Se aplica. |
| "Inicia una partida" y pulsador de inicio | Inician una partida. Si ya hay una en curso, solo el pulsador la reinicia. | Se rechaza por voz; el pulsador no hace nada. |
| Pistas, progreso, jugador y parámetros por voz | Disponibles. | Disponibles. |

**Al cambiar de modo:**
- **A `manual`:** se detiene la partida en curso, que queda abandonada (`estadoPartida = "esperando"`, `desafioActual = "ninguno"`). No se publica ningún evento. Una partida ya resuelta o perdida también vuelve a `esperando`.
- **A `juego`:** la cerradura queda como estaba hasta que se inicie una partida. La skill pone `desired.cerradura` en `null` (sección 2).

### 9.2 Partida (lógica del Edge)

```text
esperando ──(pulsador de inicio o solicitudPartida nueva, en modo juego)──► etapa 1
etapa 1 ──superado──► etapa 2 ──superado──► etapa 3 ──superado──► resuelta
etapa N ──(errores del desafío > erroresPermitidos)──► perdida (motivo errores)
etapa N ──(pasaron 180 s desde el inicio)──────────────► perdida (motivo tiempo)
resuelta / perdida ──(pulsador de inicio o solicitudPartida nueva)──► etapa 1
```

- **Al iniciar:**
  - se incrementa `idPartida` y se **sortea el orden** de los tres desafíos (Fisher-Yates con el generador por hardware del ESP32, `esp_random`): los 6 órdenes son igual de probables;
  - el **jugador** y la **dificultad** vigentes quedan fijos para toda la partida; un cambio por voz vale desde la siguiente. Así el multiplicador del score es el de la dificultad con la que se jugó;
  - el servo cierra la cerradura (evento `cerradura` con origen `edge`) y se publica `partida_iniciada` con el `orden`;
  - pulsar inicio con una partida en curso la reinicia como partida nueva, con un sorteo nuevo. Una `solicitudPartida` no la reinicia (sección 2).
- **Cada desafío** empieza de cero con `iniciar()` y los parámetros de la dificultad de la partida, con la calibración (`distanciaObjetivoCm` y `umbralLuzPorcentaje`) vigente en ese momento.
- **Cada desafío superado** publica `desafio_superado` con su etapa, duración, intentos, errores y métricas.
- **Errores:** el juego cuenta cada error y sigue (sección 10). Cuando un intento termina en `Fallado`, se publica `desafio_fallado`. Si los errores de ese desafío superan `erroresPermitidos`, la partida se **pierde** (`partida_perdida` con `motivo = errores`); si no, el desafío se reinicia.
- **Tiempo:** la partida tiene **180 s** desde que empieza. Al vencer, el desafío en curso se detiene y se publica `partida_perdida` con `motivo = tiempo`. El cronómetro corre en el ESP32 con `millis()`, así funciona sin red.
- **Al superar la etapa 3**, sea cual sea el desafío, el servo abre la cerradura (evento `cerradura` con origen `edge`) y se publica `partida_resuelta`. El estado queda `resuelta` hasta que se inicie otra partida.
- **Al perder**, la cerradura queda cerrada y el estado queda `perdida` hasta que se inicie otra partida.

| Desafío | Cómo se juega | Se supera cuando | Error |
|---|---|---|---|
| `memoria` (Simón dice) | La secuencia al azar crece de a un color por ronda. Los LEDs muestran los colores de a uno, `duracionColorMs` cada uno, y el jugador repite la ronda con los pulsadores. | Completa `longitudSecuencia` rondas. | Pulsar un color equivocado: se cuenta y se repite la ronda. |
| `distancia` (Precisión de distancia) | `objetivosDistancia` objetivos seguidos: el primero es `distanciaObjetivoCm` y los demás salen al azar entre 10 y 40 cm, separados al menos 5 cm. Guía con LEDs: rojo, demasiado cerca; verde, dentro del rango; amarillo, demasiado lejos. Se compara la **mediana de 3 lecturas**. | Mantiene la mano en `objetivo ± toleranciaCm` durante `estabilidadDistanciaMs` en cada objetivo. | No tiene errores. Salir del rango reinicia la cuenta de estabilidad y suma una pérdida de estabilidad. |
| `luz` (Light Reflex) | Ciclos de espera (tiempo al azar), señal y resultado. En `normal` y `dificil` aparecen señales engañosas. La LDR tiene que volver a oscuro antes del siguiente ciclo. Santiago fija los colores de cada fase. | Logra `aciertosLuz` aciertos: iluminar la LDR (aumento ≥ `umbralLuzPorcentaje` sobre la luz base del ciclo) dentro de `ventanaReaccionMs` después de la señal. | Anticipación (iluminar antes de la señal o con una engañosa) o respuesta tardía (no iluminar dentro de la ventana). |

### 9.3 Ubicación de cada regla

| Regla | Dónde | Justificación |
|---|---|---|
| Partida: orden, validación de los desafíos, errores, límite de 180 s, avance y apertura del servo (9.2) | Edge (ESP32) | Necesita respuesta inmediata y tiene que funcionar sin Internet. |
| Caja sin reportar: si la última lectura de una caja tiene más de `MINUTOS_SIN_REPORTE` (15 min), guardar una alerta | Nube (`caja-enigmas-vigilancia`, cada 5 min) | El objeto no puede avisar de su propia desconexión, y se necesita el histórico. |
| Score y ranking (9.4) | Nube (`caja-enigmas-almacenamiento`) | El ranking compara partidas de todas las cajas, la fórmula cambia sin reprogramar la placa y la Lambda ya es la que guarda. |

**Detalles de la regla de la Nube:**
- La Lambda recorre los Things con el prefijo `caja-enigmas-` (`iot:ListThings`) y busca la última lectura de cada uno (patrón 5). Solo cuentan las lecturas: un evento, como una pista pedida por voz, no prueba que la caja esté encendida.
- La alerta es un ítem con:
  - `ts = "<ISO-8601 UTC con ms>#alerta"`, `tipo = alerta` y `categoriaAlerta = sin_reporte`;
  - `tsGuardado` (epoch en ms);
  - `ultimaLectura` (ISO) y `minutosSinReporte`, que se omiten si la caja nunca reportó.
- No se repite: si lo más nuevo de la caja, entre lecturas y alertas, ya es una alerta, no se guarda otra hasta que la caja vuelva a reportar.
- `caja-enigmas-02`, si no tiene placa, genera su alerta. Sirve para mostrar la regla en la demo.
- En el peor caso, la alerta aparece a los 15 + 5 = 20 min.
- **Para la demo y la medición ×10** se puede bajar `MINUTOS_SIN_REPORTE` (p. ej. a 3) y la frecuencia de la regla programada (p. ej. a 1 min) sin tocar el código. Lo que se use se documenta en el informe, y al terminar se vuelve a 15 y 5 min.

### 9.4 Score (nuevo)

La Lambda de almacenamiento lo calcula con los campos del evento de fin de partida:

```text
base  = 100 × desafiosCompletados − 10 × errores
bono  = 50 + tiempoRestanteS          (solo si la partida se ganó)
score = max(0, redondear((base + bono) × multiplicador))
```

- `multiplicador`: 1 en `facil`, 1,5 en `normal` y 2 en `dificil`.
- `redondear` es **hacia arriba en los medios** (`decimal.ROUND_HALF_UP`), no el `round()` de Python, que redondea 562,5 a 562.
- Ejemplo de la propuesta: ganada en `normal`, 3 desafíos, 45 s restantes y 2 errores → `(300 − 20 + 50 + 45) × 1,5 = 562,5 → 563`.
- Ejemplo de una perdida: en `dificil`, 1 desafío y 2 errores → `(100 − 20) × 2 = 160`.
- El límite de la partida es de 180 s, así que el bono máximo es 230.

## 10. Interfaz entre la partida y los desafíos (firmware)

`PartidaEnigmas` (Adrián) encadena los desafíos sin saber qué hardware usan. Cada desafío (Santiago: `memoria` y `luz`; Mateo: `distancia`) implementa esta interfaz:

```cpp
enum class ResultadoDesafio : uint8_t { EnCurso, Superado, Fallado };

class Desafio {
public:
    virtual ~Desafio() = default;
    // Empieza de cero con los parámetros de la partida.
    virtual void iniciar(const ParametrosJuego& parametros) = 0;
    // Se llama en cada vuelta de loop(); nunca bloquea.
    virtual void actualizar() = 0;
    // Al abandonar la partida (paso a modo manual, reinicio o tiempo vencido): apaga sus LEDs y deja de medir.
    virtual void detener() = 0;
    virtual ResultadoDesafio resultado() const = 0;
    // "memoria", "distancia" o "luz", igual que en el Shadow y los eventos.
    virtual const char* nombre() const = 0;

    // v3. Errores del intento actual, desde el último iniciar(). Por defecto, 0.
    virtual uint8_t errores() const { return 0; }
    // v3. Agrega sus métricas (sección 3.2) al terminar un intento. Por defecto, ninguna.
    virtual void escribirMetricas(MetricasDesafio& metricas) const {}
};
```

`ParametrosJuego` tiene un campo por cada fila de la tabla de dificultades (sección 2), más la calibración. El código de referencia está en [firmware/include/Desafio.h](../firmware/include/Desafio.h), [firmware/include/MetricasDesafio.h](../firmware/include/MetricasDesafio.h) y [firmware/include/ParametrosJuego.h](../firmware/include/ParametrosJuego.h).

Reglas:
- **Ningún desafío bloquea `loop()`.** Nada de `delay()`: los tiempos se manejan con `millis()`. `pulseIn` del HC-SR04 tiene un límite de unos 25 ms, y se mide como máximo cada 100 ms.
- Cada desafío maneja sus propios LEDs. Si la partida se abandona a mitad de un desafío, `PartidaEnigmas` llama a `detener()` para que no quede ningún LED encendido.
- **Ningún desafío supone qué otro se jugó antes**, porque el orden se sortea en cada partida (sección 9.2). `iniciar()` arranca desde cero, con sus propios LEDs.
- `Superado` y `Fallado` son finales: el resultado no cambia hasta el próximo `iniciar()`.
- **Errores (v3):** un error no termina el intento. El juego lo cuenta en `errores()` y sigue (Simón repite la ronda; Light Reflex pasa al ciclo siguiente). Termina en `Fallado` cuando `errores()` **supera** `parametros.erroresPermitidos`.
- **Después de `Fallado`**, `PartidaEnigmas` suma los errores del intento a los del desafío, contando **al menos 1**. Si superan `erroresPermitidos`, la partida se pierde; si no, cuenta un intento más y vuelve a llamar a `iniciar()`. Así los juegos de la P4, que terminan en `Fallado` al primer error sin contarlo, siguen funcionando como respaldo.
- Después de `Superado` o `Fallado`, `PartidaEnigmas` lee `errores()` y `escribirMetricas()` **antes** de volver a llamar a `iniciar()`. Los nombres de las métricas son cadenas literales (no se copian). Al vencer el tiempo lee `errores()` con el intento todavía en curso, antes de `detener()`.
- `iniciar()` copia los parámetros que necesita. Si la calibración cambia por voz durante la partida, se aplica recién en el próximo `iniciar()`.
- `ParametrosJuego` y la tabla de dificultades son lógica pura, sin Arduino, para probarlas en la PC (`pio test -e pruebas`). La persistencia en NVS va en una clase aparte.

## 11. Red: portal cautivo con WiFiManager (nuevo)

Implementado en `ConexionWifi` (Adrián) con la biblioteca `tzapu/WiFiManager` en **modo no bloqueante**: el juego sigue funcionando mientras el portal está abierto o la red no está disponible.

| Elemento | Valor |
|---|---|
| Credenciales | Las guarda el ESP32 en su NVS (configuración WiFi del sistema) al configurarlas en el portal. **Ya no están en el código:** el firmware no incluye `ConfiguracionWifi.h`. La plantilla `ConfiguracionWifi.ejemplo.h` se conserva marcada como obsoleta, solo porque los informes entregados de la P3 y la P4 la enlazan. |
| Punto de acceso del portal | Nombre igual al del Thing (`caja-enigmas-01`), abierto, en `192.168.4.1`. El celular muestra el portal cautivo al conectarse. |
| Qué muestra el portal | Las redes cercanas, el formulario de red y contraseña, y el **código de vinculación** de la caja (solo lectura). Las demás páginas de WiFiManager (información, reinicio, borrado de la red y carga de firmware) responden 404: la biblioteca las publica sin contraseña aunque no estén en el menú. |
| Duración del portal | **180 s desde la última visita.** Al vencer sin configurar, la caja vuelve a probar las credenciales guardadas. |

**Cuándo se abre el portal:**
1. **No hay credenciales guardadas** (caja nueva).
2. **Las guardadas no conectan en 20 s al arrancar** (contraseña cambiada o red no disponible). Mientras no conecte, alterna 20 s de intento con 180 s de portal.
3. **El pulsador de inicio se mantiene ≥ 3 s al encender** (reapertura a pedido, sin hardware nuevo). Las credenciales anteriores se conservan hasta que se guarden otras.
4. Por Serial, el comando `portal` (solo para pruebas).

**Comportamiento:**
- **Contraseña incorrecta en el portal:** la caja no conecta y el portal sigue abierto para corregirla.
- **Red perdida con la caja ya conectada:** reintenta cada 15 s con las credenciales guardadas, **sin abrir el portal**, porque un corte del router no es un problema de credenciales. Mientras tanto, los eventos van a la cola (sección 3.3).
- **Conexión con AWS:** conectar (DNS, TLS, MQTT y suscripciones) tardó entre 3 y 14 s en las pruebas de la P4. Lo hace una tarea aparte del ESP32, en el otro núcleo, así que la partida no se detiene. Si falla, reintenta a los 5 s.
- **Indicador:** el LED amarillo parpadea cada 0,5 s mientras el portal está activo y no hay una partida en curso (durante una partida, los LEDs son del juego). El estado de la red también se muestra por Serial (`WiFi: ...`).
- **Seguridad:** el punto de acceso es abierto, pero solo existe en los casos anteriores y se cierra tras 180 s sin visitas. Quien se conecte solo puede elegir la red de la caja, no cargar otro firmware ni borrar la red guardada. Los certificados de AWS no se exponen, y la caja solo habla con AWS IoT por TLS mutuo, así que una red falsa no puede suplantar a AWS.
