# Borrador: secciones de Adrián para `INFORME_FINAL.md`

> **Borrador de trabajo.** Cuando Lucía cree el esqueleto de `INFORME_FINAL.md`, cada sección se copia a su lugar con un commit de Adrián, y este archivo se borra en la misma rama, antes de mergear. Los números de sección siguen el informe de la P4 y se ajustan al esqueleto.
>
> Lo marcado **[pendiente]** se completa después de probar en la placa y de la sesión de mediciones. Los enlaces están escritos desde la raíz del repo, como van en `INFORME_FINAL.md`: desde esta carpeta no funcionan.

## 2.2 Diagrama de arquitectura del sistema (v3)

```mermaid
flowchart LR
    U(["Jugador"]) -- voz --> ECHO["Alexa<br/>(Echo o simulador)"]
    ECHO --> ASK["Alexa Skills Kit<br/>skill caja de enigmas"]
    ASK --> LS["Lambda caja-enigmas-skill"]
    U -- "manos, luz y pulsadores" --> HW
    OP(["Operador"]) -.->|"celular en el WiFi del portal<br/>192.168.4.1"| PORTAL
    OP -- navegador --> PANEL["Panel web de reportes<br/>(GitHub Pages)"]

    subgraph EDGE["Objeto inteligente: ESP32 caja-enigmas-01"]
        HW["Sensores, LEDs,<br/>pulsadores y servo"]
        PE["PartidaEnigmas v3<br/>(lógica del Edge)"]
        ES["EstadoShadow"]
        COLA["ColaEventos<br/>(20 eventos sin conexión)"]
        PORTAL["ConexionWifi<br/>(portal WiFiManager)"]
        CAWS["ConexionAwsIot<br/>(MQTT con TLS mutuo)"]
    end

    subgraph IOT["AWS IoT Core (us-east-1)"]
        SH[("Device Shadow<br/>desired / reported / delta")]
        TE["Tema caja-enigmas/+/eventos"]
        RL{{"Regla CajaEnigmasLecturas"}}
        RE{{"Regla CajaEnigmasEventos"}}
    end

    EB["EventBridge<br/>rate(5 minutes)"] --> LV["Lambda caja-enigmas-vigilancia<br/>(lógica de la Nube)"]
    LA["Lambda caja-enigmas-almacenamiento<br/>(valida, guarda y calcula el score)"]
    TV[("DynamoDB<br/>CajaEnigmasVinculaciones")]
    TH[("DynamoDB<br/>CajaEnigmasHistorico")]
    TP[("DynamoDB<br/>CajaEnigmasPartidasV2")]
    LR["Lambda caja-enigmas-reportes<br/>(Function URL, solo lectura)"]

    HW <--> PE
    PE -- "estado de la partida" --> ES
    PE -- "eventos con seq" --> COLA
    PORTAL -- "red WiFi" --> CAWS
    ES <--> CAWS
    COLA --> CAWS
    CAWS <-->|"MQTT/TLS: update, delta, get"| SH
    CAWS -- "MQTT/TLS: eventos" --> TE
    LS -- "GetThingShadow / UpdateThingShadow (desired)" --> SH
    LS -- "Publish evento pista" --> TE
    LS -- "GetItem / PutItem / DeleteItem" --> TV
    LS -- "Query récord y ranking" --> TP
    SH -- "update/accepted" --> RL --> LA
    TE --> RE --> LA
    LA -- PutItem --> TH
    LA -- "PutItem condicional (resumen y score)" --> TP
    LV -- "ListThings" --> IOT
    LV -- "Query / PutItem alerta" --> TH
    PANEL -- "HTTPS GET" --> LR
    LR -- Query --> TH
    LR -- Query --> TP
```

Lo nuevo frente a la P4:
- **La red se configura en la caja**, sin reprogramarla: el portal cautivo (RF16) guarda la red en la memoria del ESP32.
- **Cada mensaje del ESP32 lleva un `seq`** único y creciente, para medir la integridad del almacenamiento uno a uno.
- **El fin de cada partida** genera un resumen con su score en `CajaEnigmasPartidasV2`, del que salen el récord y el ranking por voz y los reportes.
- **Conectar con AWS ya no detiene el juego:** corre en una tarea aparte del ESP32 (sección 3.x).
- **Los reportes leen DynamoDB por una Lambda de solo lectura**, así el panel no tiene claves de AWS ni puede escribir en las tablas o en el Shadow.
- **Alexa y la Nube siguen sin hablar directo con el ESP32.** El jugador, como el resto de las órdenes, viaja por `desired` y llega en el `delta`.

## 2.4 Diagrama de clases del objeto inteligente (v3)

```mermaid
classDiagram
    direction LR
    class Desafio {
        <<interface>>
        +iniciar(parametros)
        +actualizar()
        +detener()
        +resultado() ResultadoDesafio
        +nombre()
        +errores() uint8_t
        +escribirMetricas(metricas)
    }
    class DesafioMemoria
    class DesafioDistancia
    class DesafioLuz
    Desafio <|.. DesafioMemoria
    Desafio <|.. DesafioDistancia
    Desafio <|.. DesafioLuz
    Desafio ..> MetricasDesafio : escribe

    class IndicadorLeds {
        +encender(color)
        +parpadear(color, cantidad, intervaloMs)
        +apagarTodos()
    }
    class Pulsador {
        +actualizar()
        +fuePulsado() bool
    }
    class SensorDistancia {
        +actualizar() bool
        +ultimaDistanciaValidaCm()
    }
    class SensorLuz {
        +actualizar()
        +luzPorcentaje()
    }
    class CerraduraServo {
        +abrir()
        +cerrar()
    }
    DesafioMemoria --> "3" Pulsador
    DesafioMemoria --> IndicadorLeds
    DesafioDistancia --> SensorDistancia
    DesafioDistancia --> IndicadorLeds
    DesafioLuz --> SensorLuz
    DesafioLuz --> IndicadorLeds

    class GeneradorAleatorio {
        <<interface>>
        +numeroMenorQue(limite) uint32_t
    }
    class GeneradorAleatorioEsp32
    GeneradorAleatorio <|.. GeneradorAleatorioEsp32

    class PartidaEnigmas {
        -desafios_
        -jugadorPartida_
        -dificultadPartida_
        -estado_
        -indiceDesafio_
        -erroresDesafio_
        -inicioPartidaMs_
        +establecerConfiguracion(configuracion)
        +pulsarInicio(ahoraMs)
        +recibirSolicitudPartida(valor, ahoraMs)
        +actualizar(ahoraMs)
        +tiempoRestanteS(ahoraMs)
        +estado()
        +desafioActual()
    }
    PartidaEnigmas o-- "3" Desafio
    PartidaEnigmas --> GeneradorAleatorio : sortea el orden
    PartidaEnigmas --> ReceptorEventos
    PartidaEnigmas ..> EventoCaja : produce

    class ReceptorEventos {
        <<interface>>
        +recibirEvento(evento)
    }
    class ReceptorCaja
    ReceptorEventos <|.. ReceptorCaja
    note for ReceptorCaja "En main.cpp: mueve el servo,<br/>guarda el idPartida y encola el evento con su seq"
    ReceptorCaja --> CerraduraServo
    ReceptorCaja --> ColaEventos
    ReceptorCaja ..> EventoJson

    class ContadorSeq {
        +restaurar()
        +siguiente() uint32_t
        +tomar() uint32_t
    }
    class AlmacenSeq {
        <<interface>>
        +cargarSeq()
        +guardarSeq(seq)
    }
    class AlmacenParametros {
        +cargarConfiguracion()
        +guardarConfiguracion(configuracion)
        +guardarIdPartida(id)
        +guardarSolicitudPartida(valor)
    }
    AlmacenSeq <|.. AlmacenParametros
    ContadorSeq --> AlmacenSeq
    ReceptorCaja ..> ContadorSeq

    class ConfiguracionJuego {
        +modo
        +dificultad
        +jugador NombreJugador
        +distanciaObjetivoCm
        +umbralLuzPorcentaje
    }
    class ParametrosJuego {
        +longitudSecuencia
        +objetivosDistancia
        +aciertosLuz
        +erroresPermitidos
        +armar(dificultad, distancia, umbral)$
    }
    PartidaEnigmas --> ConfiguracionJuego
    PartidaEnigmas ..> ParametrosJuego : arma al iniciar cada desafío

    class EstadoShadow {
        +establecerConfiguracion(configuracion)
        +establecerPartida(estado, desafio, id, solicitud)
        +actualizarLecturas(distanciaCm, luzPorcentaje)
        +actualizarTiempoRestante(segundos)
        +escribirReporte(seq, destino, capacidad)
        +leerOrdenesDelta(json, ordenes)$
    }
    class OrdenesShadow {
        +aplicarA(configuracion) ConfiguracionJuego
        +pideMoverCerradura(configuracion)
    }
    EstadoShadow ..> OrdenesShadow : lee del delta

    class ConexionWifi {
        +iniciar(abrirPortalAlArrancar)
        +actualizar()
        +abrirPortal()
        +estaConectada()
        +hayPortalActivo()
    }
    class ConexionAwsIot {
        -tareaConexion_
        -estaConectando_
        +iniciar()
        +actualizar()
        +estaConectada() bool
        +tomarMensaje(destino) bool
        +publicarActualizacion(documento) bool
        +publicarEvento(json) bool
    }
    ConexionWifi --> WiFiManager : modo no bloqueante
    ConexionAwsIot --> ConexionWifi
```

- **Clases nuevas de la v3:** `ContadorSeq` (con la interfaz `AlmacenSeq`), `GeneradorAleatorio`, `MetricasDesafio` y `NombreJugador`. `ConexionWifi` se reescribió sobre WiFiManager.
- **La partida sigue sin conocer el hardware:**
  - el azar le llega por `GeneradorAleatorio` (en la placa, `esp_random`);
  - el tiempo, por parámetro (`ahoraMs`);
  - los juegos, por la interfaz `Desafio`.

  Por eso el orden sorteado, la pérdida por errores y la pérdida por tiempo se prueban en la PC con dobles de prueba.
- **Los juegos de la P4 siguen siendo válidos:** `errores()` y `escribirMetricas()` tienen una implementación por defecto. Fueron el respaldo hasta integrar los juegos v2 (PR #23 y #25).
- **`seq` vive en `ContadorSeq`, no en `main.cpp`**, para probar en la PC que sigue creciendo después de un reinicio. El almacenamiento real (la NVS) entra por la interfaz `AlmacenSeq`.

## 2.7 Diagramas de estados

### a) Arranque y configuración de la red (RF16)

```mermaid
stateDiagram-v2
    [*] --> Arranque
    Arranque --> PortalActivo: pulsador de inicio mantenido 3 s al encender
    Arranque --> PortalActivo: no hay red guardada
    Arranque --> ProbandoGuardada: hay red guardada

    ProbandoGuardada --> Conectada: conecta
    ProbandoGuardada --> PortalActivo: 20 s sin conectar

    PortalActivo --> Conectada: se guarda una red que conecta
    PortalActivo --> PortalActivo: contraseña incorrecta (el portal sigue abierto)
    PortalActivo --> ProbandoGuardada: pasan 180 s sin visitas al portal

    Conectada --> Reconectando: se pierde la red
    Conectada --> PortalActivo: comando portal (pruebas)
    Reconectando --> Conectada: vuelve la red
    Reconectando --> Reconectando: reintento cada 15 s, sin portal
```

- **El juego funciona en todos los estados.** El portal se atiende en `loop()` con `process()` (modo no bloqueante), y los eventos sin red esperan en la cola.
- **Un corte del router no abre el portal.** Con la caja ya conectada, perder la red no es un problema de credenciales: reintentar cada 15 s evita que cualquiera pueda reconfigurar la caja durante un corte.
- **Pausas que quedan en el juego:**
  - al guardar una red en el portal, WiFiManager espera 2 s y prueba la conexión hasta 10 s; al abrirlo y al cerrarlo, 0,5 s y 1 s. Solo ocurren cuando alguien está configurando la caja o la red guardada no conecta al arrancar;
  - cada publicación espera la confirmación de AWS: 0,22 s de mediana en el [registro serial de la P4](docs/evidencias/p4/pruebas/registro-serial.log).
- **Indicador:** mientras el portal está activo, el LED amarillo destella una vez por segundo si no hay una partida en curso. Durante la partida, los LEDs son de los juegos.

### b) Partida v3 (lógica del Edge)

```mermaid
stateDiagram-v2
    [*] --> Esperando
    Esperando --> EnCurso: inicio (pulsador o voz), en modo juego
    state EnCurso {
        [*] --> Etapa1
        Etapa1 --> Etapa2: superado
        Etapa2 --> Etapa3: superado
        Etapa1 --> Etapa1: error tolerado
        Etapa2 --> Etapa2: error tolerado
        Etapa3 --> Etapa3: error tolerado
    }
    EnCurso --> Resuelta: etapa 3 superada (abre la cerradura)
    EnCurso --> Perdida: supera los errores permitidos (motivo errores)
    EnCurso --> Perdida: 180 s desde el inicio (motivo tiempo)
    EnCurso --> EnCurso: pulsador de inicio (partida nueva)
    Resuelta --> EnCurso: inicio (pulsador o voz)
    Perdida --> EnCurso: inicio (pulsador o voz)
    EnCurso --> Esperando: paso a modo manual (abandonada)
    Resuelta --> Esperando: paso a modo manual
    Perdida --> Esperando: paso a modo manual
```

- **Al iniciar**, se sortea qué juego va en cada etapa (Fisher-Yates, los 6 órdenes igual de probables), y quedan fijos el jugador y la dificultad. Así el multiplicador del score es el de la dificultad con la que se jugó.
- **Un error tolerado no termina el intento:** el juego lo cuenta y sigue. Cuando los errores superan los que permite la dificultad, el desafío termina en `Fallado` y la partida se pierde.
- **El tiempo se revisa antes que el juego** en cada vuelta: si un desafío se supera en la misma vuelta en que vencen los 180 s, gana el tiempo. Al perder por tiempo también se suman los errores del intento que quedó a medias, para que el score los descuente.
- **Un pedido por voz no reinicia la partida en curso.** Puede ser una orden vieja, que quedó pendiente en el Shadow mientras la caja no tenía red. La caja la adopta para limpiar el `delta`, y para empezar de nuevo está el pulsador de inicio.
- **Al perder, la cerradura queda cerrada.** Solo `partida_resuelta` abre en modo juego.

## 2.8 Especificación del documento Shadow (v3)

Se usa el Shadow **clásico** (sin nombre) de cada Thing. **Solo la Lambda de la skill escribe `desired` y solo el ESP32 escribe `reported`**: así cada atributo tiene un único dueño.

| Atributo | `desired` | `reported` | Tipo y valores | Para qué |
|---|---|---|---|---|
| `cerradura` | ✓ | ✓ | `"abierta"`, `"cerrada"` | Mover el servo por voz, solo en modo `manual`. |
| `modo` | ✓ | ✓ | `"juego"`, `"manual"` | Quién mueve la cerradura: el juego o la voz. |
| `dificultad` | ✓ | ✓ | `"facil"`, `"normal"`, `"dificil"` | Vale desde la partida siguiente. |
| `jugador` (**nuevo**) | ✓ | ✓ | 2 a 20 letras `a`–`z` | A quién pertenece la partida. |
| `distanciaObjetivoCm` | ✓ | ✓ | entero, 10–40 | Primer objetivo del juego de distancia. |
| `umbralLuzPorcentaje` | ✓ | ✓ | entero, 10–95 | Aumento de luz que cuenta como respuesta en Light Reflex. |
| `solicitudPartida` | ✓ | ✓ | entero ≥ 0 | Contador: un valor nuevo inicia una partida, y repetido no hace nada. |
| `estadoPartida` | | ✓ | `"esperando"`, `"en_curso"`, `"resuelta"`, `"perdida"` (**nuevo**) | Progreso de la partida. |
| `desafioActual` | | ✓ | `"memoria"`, `"distancia"`, `"luz"`, `"ninguno"` | Qué juego está activo. |
| `idPartida` | | ✓ | entero ≥ 0 | Identifica la partida en la caja. |
| `tiempoRestanteS` (**nuevo**) | | ✓ | entero, 0–180 | Segundos que quedaban en el último reporte. |
| `longitudSecuencia`, `toleranciaCm` | | ✓ | enteros | Valores que fija la dificultad vigente. |
| `distanciaCm`, `luzPorcentaje` | | ✓ | enteros, 2–400 y 0–100 | Lecturas de los sensores. |
| `codigoVinculacion` | | ✓ | 4 dígitos | Lo compara la skill al vincular la caja. |
| `firmware` | | ✓ | `"0.5.1"` | Versión que corre en la caja. |
| `seq` (**nuevo**) | | ✓ | entero ≥ 1 | Identifica cada reporte, para cruzarlo con DynamoDB. |

Ejemplo con una orden pendiente (del [contrato, sección 2](docs/contratos.md#2-documento-shadow-shadow-clásico-sin-nombre)). **[pendiente]** Reemplazarlo por el documento real de `caja-enigmas-01` con el firmware 0.5.1, con el código de vinculación tapado:

```json
{
  "state": {
    "desired":  { "modo": "juego", "dificultad": "dificil", "jugador": "lucia", "solicitudPartida": 8 },
    "reported": { "cerradura": "cerrada", "modo": "juego", "dificultad": "normal",
                  "jugador": "invitado", "distanciaObjetivoCm": 20, "umbralLuzPorcentaje": 40,
                  "solicitudPartida": 7, "longitudSecuencia": 5, "toleranciaCm": 2,
                  "estadoPartida": "esperando", "desafioActual": "ninguno", "idPartida": 11,
                  "tiempoRestanteS": 180, "distanciaCm": 63, "luzPorcentaje": 22,
                  "codigoVinculacion": "****", "firmware": "0.5.1", "seq": 1532 },
    "delta":    { "dificultad": "dificil", "jugador": "lucia", "solicitudPartida": 8 }
  }
}
```

Cómo se sincroniza:
- **Con la caja conectada**, un cambio de `desired` llega por `update/delta`. La caja lo aplica, reporta el valor nuevo y AWS borra el `delta`.
- **Al reconectar**, la caja publica en `get` y recibe el documento completo. Si trae un `delta`, aplica lo que quedó pendiente.
- **Un valor inválido no cambia nada:** la caja lo ignora y vuelve a reportar su estado real.
- **`cerradura` se ignora en modo `juego`**, y la skill la pone en `null` al pasar a ese modo. Si no, una orden vieja de abrir abriría la caja en medio de una partida.
- **`tiempoRestanteS` no se reporta cada segundo**, sino en cada cambio de desafío y cada 60 s. Por eso Alexa dice cuánto quedaba en el último reporte.

## 3.x Implementación del portal cautivo (RF16)

- **Biblioteca:** `tzapu/WiFiManager@2.0.17`, en modo no bloqueante (`setConfigPortalBlocking(false)` y `process()` en cada vuelta de `loop()`).
- **Credenciales:** las guarda el propio ESP32 en su NVS al conectarse desde el portal. Por eso ya no hay SSID ni contraseña en el código.
  - `ConfiguracionWifi.h` dejó de usarse.
  - La plantilla `ConfiguracionWifi.ejemplo.h` quedó marcada como obsoleta, sin borrarla, porque los informes de la P3 y la P4 la enlazan.
- **Punto de acceso:** con el nombre del Thing (`caja-enigmas-01`), abierto. Se cierra tras 180 s sin visitas.
- **Menú del portal:** se limita a la configuración de la red y a salir.
- **Páginas bloqueadas:** WiFiManager publica otras páginas aunque no estén en el menú, y sin pedir contraseña: con ellas, cualquiera conectado al portal podía cargar otro firmware, reiniciar la caja o borrar la red guardada. `ConexionWifi::bloquearPaginas()` registra antes esas direcciones, y responden 404.
- **Parámetro propio:** el **código de vinculación** de la caja, como texto de solo lectura. Es justo lo que el usuario necesita después de configurar la red, para vincular la caja con Alexa ("vincula la caja con el código…"), sin abrir el monitor serie.
- **Reapertura sin reprogramar:** mantener el pulsador de inicio 3 s al encender. No hace falta hardware nuevo, y no se activa por error durante una partida, porque solo se lee en el arranque. La red anterior se conserva hasta que se guarde otra.
- **Seguridad:**
  - el punto de acceso es abierto, pero solo existe en los casos anteriores y se cierra tras 180 s sin visitas;
  - desde el portal solo se puede elegir la red;
  - los certificados de AWS no se exponen;
  - la caja habla con AWS IoT por TLS mutuo, así que una red falsa no puede suplantar a AWS.

Archivos: [ConexionWifi.h](firmware/include/ConexionWifi.h), [ConexionWifi.cpp](firmware/src/ConexionWifi.cpp) y [main.cpp](firmware/src/main.cpp).

## 3.x Conexión con AWS IoT sin detener el juego

- **El problema:** en la P4, cada intento de conexión (DNS, TLS, MQTT y suscripciones) corría dentro de `loop()`. En el [registro serial de la P4](docs/evidencias/p4/pruebas/registro-serial.log) hay 25 intentos: los 10 que conectaron tardaron de 3,0 a 10,7 s, y los 15 que fallaron, de 5,0 a 14,3 s. Durante ese tiempo no respondían los pulsadores ni los LEDs. Ahora sería peor, porque la partida tiene un límite de 180 s.
- **La solución:** `ConexionAwsIot` conecta en una **tarea de FreeRTOS**, en el núcleo 0 del ESP32. El juego sigue en `loop()`, en el núcleo 1.
- **Cómo no se pisan:** la bandera atómica `estaConectando_` dice de quién es la conexión. Mientras es verdadera, solo la tarea usa el cliente MQTT, y los métodos públicos responden que no hay conexión, sin esperar. Al terminar, la tarea la baja y `loop()` vuelve a publicar.
- **Los mensajes que llegan mientras conecta** (el documento del `get` y el `delta`) se copian, y `loop()` los retira después.
- **Si falla**, reintenta a los 5 s. Los eventos esperan en la cola.
- **Se descartó** no conectar durante una partida, que era más simple: la Nube se enteraría de todo recién al terminar.

**[pendiente]** Resultado de la prueba "WiFi sin Internet durante una partida".

Archivos: [ConexionAwsIot.h](firmware/include/ConexionAwsIot.h) y [ConexionAwsIot.cpp](firmware/src/ConexionAwsIot.cpp).

## 3.x Política de IoT y rol de la vigilancia

**Política de IoT** ([politica-iot.json](config/aws/politica-iot.json)), sin cambios en la v3, porque la v3 no agrega temas MQTT:

| Permiso | Recurso | Por qué |
|---|---|---|
| `iot:Connect` | `client/${iot:Connection.Thing.ThingName}`, solo con el certificado asociado al Thing | Cada caja se conecta solo con su propio nombre: un certificado robado no sirve para hacerse pasar por otra caja. |
| `iot:Publish`, `iot:Receive` | `$aws/things/<su Thing>/shadow/*` | Reportar su estado y recibir el `delta` y la respuesta del `get`, solo de su propio Shadow. |
| `iot:Publish` | `caja-enigmas/<su Thing>/eventos` | Publicar sus eventos, solo en su propio tema. |
| `iot:Subscribe` | `$aws/things/<su Thing>/shadow/*` | Suscribirse solo a los temas de su Shadow. |

**Por qué `shadow/*` y no cada tema:** la caja usa seis (`update`, `update/delta`, `update/rejected`, `get`, `get/accepted` y `get/rejected`). El comodín los cubre y sigue limitado al Shadow de su propio Thing: no alcanza al de otra caja ni a otros temas de la cuenta.

**Rol de la vigilancia** ([politica-rol-vigilancia.json](config/aws/politica-rol-vigilancia.json)):

| Permiso | Recurso | Por qué |
|---|---|---|
| `logs:CreateLogGroup`, `CreateLogStream`, `PutLogEvents` | Solo `/aws/lambda/caja-enigmas-vigilancia` | Registrar cada revisión. **v3:** `CreateLogGroup` ya no puede crear cualquier grupo de la cuenta (mejora de la revisión de la P4). |
| `iot:ListThings` | `*` (la acción no admite un recurso más chico) | Encontrar las cajas con el prefijo `caja-enigmas-`. |
| `dynamodb:Query`, `PutItem` | `CajaEnigmasHistorico` | Leer la última lectura de cada caja y guardar la alerta. |

**[pendiente]** Comprobar en la consola de IAM que el rol tiene aplicada la política exportada, y en CloudWatch que la vigilancia sigue escribiendo sus logs.

## 4.2 Pruebas automatizadas del firmware

`pio test -e pruebas`, en la PC, sin placa: **127 casos, todos aprobados**.

| Suite | Casos | Qué cubre |
|---|---|---|
| `test_partida_enigmas` | 36 | La secuencia de eventos del contrato. El orden sorteado con un generador falso: la etapa en cada evento y un sorteo nuevo en cada partida. La pérdida por errores en cada dificultad y la pérdida por tiempo a los 180 s, con los errores del intento a medias y con el desborde de `millis()`. El jugador y la dificultad fijos durante la partida, la calibración en cada desafío, las métricas, el modo manual y `solicitudPartida`, que no reinicia la partida en curso. |
| `test_estado_shadow` | 39 | El `delta` con cada atributo, el jugador válido e inválido, el reporte v3 con `seq`, `jugador`, `tiempoRestanteS` y `perdida`, el reporte más largo dentro del buffer y qué cambios piden reportar. |
| `test_evento_json` | 17 | El JSON exacto de cada evento del contrato §3.2, el evento más largo dentro de 512 bytes, el límite de las métricas y la hora UTC. |
| `test_parametros_juego` | 23 | La tabla de dificultades v3, la validación de la calibración y del nombre del jugador. |
| `test_contador_seq` | 4 | `seq` empieza en 1, se guarda en cada mensaje y sigue creciendo después de un reinicio. Un reporte que falla al publicarse no deja un hueco. |
| `test_cola_eventos` | 8 | La cola sin conexión (sin cambios desde la P4). |

Los juegos tienen sus propias pruebas en la PC, con los sensores, los LEDs, el reloj y el azar simulados ([firmware/pruebas/](firmware/pruebas/README.md)):

| Prueba | Casos | Qué cubre |
|---|---|---|
| Simón dice | 11 | `DesafioMemoria` con pulsadores y LEDs simulados. |
| Light Reflex | 15 | `DesafioLuz` con el ADC simulado. |
| Precisión de distancia | 8 | `DesafioDistancia` con el eco simulado. |
| Banco integrado | 10 escenarios | Partidas completas con los tres juegos reales: los 6 órdenes, las pérdidas, el reinicio y el modo manual. Valida cada evento con el código real de la Lambda de almacenamiento. |

## 5.x Resultados de las mediciones de red, alerta y estabilidad

Procedimiento y planillas: [docs/evidencias/final/red/](docs/evidencias/final/red/README.md). **[pendiente]** Se completa con la caja física.

| Requerimiento | Declarado | Medido (media / máximo, n) | Estado |
|---|---|---|---|
| Configuración en una red nueva (de Guardar a conectada a AWS) | ≤ 20 s: 2 s de espera de WiFiManager, hasta 10 s de conexión, y NTP más TLS **[pendiente: confirmar con el grupo; en la P4, solo conectar con AWS tardó hasta 10,7 s]** | — | No verificado |
| Contraseña incorrecta en el portal | El portal sigue abierto y el juego funciona | — | No verificado |
| Red guardada no disponible | Alterna 20 s de intento con 180 s de portal; el juego funciona sin red | — | No verificado |
| Red caída con la caja conectada | Reintenta cada 15 s sin abrir el portal; los eventos se publican al volver | — | No verificado |
| WiFi sin Internet durante una partida | El juego no se detiene mientras la caja reintenta conectar con AWS | — | No verificado |
| Páginas del portal que no se usan | Responden 404; la caja no se reinicia y conserva su red | — | No verificado |
| Reapertura del portal al encender | ≤ 5 s desde el encendido: 3 s del pulsador más el arranque **[pendiente: confirmar con el grupo]** | — | No verificado |
| Alerta de caja sin reportar | Entre el umbral y el umbral + el período | — | No verificado |
| Estabilidad prolongada | ≥ 30 min sin reinicios, con los datos en los reportes | — | No verificado |
