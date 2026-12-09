# Borrador: secciones de Adrián para `INFORME_FINAL.md`

> **Borrador de trabajo.** Cuando Lucía cree el esqueleto de `INFORME_FINAL.md`, cada sección se copia a su lugar con un commit de Adrián, y este archivo se borra en la misma rama, antes de mergear. Los números de sección siguen el informe de la P4 y se ajustan al esqueleto.
>
> Lo marcado **[pendiente]** se completa después de probar en la placa y de la sesión de mediciones. Los enlaces están escritos desde la raíz del repo, como van en `INFORME_FINAL.md`: desde esta carpeta no funcionan.

## 2.2 Diagrama de arquitectura del sistema (v3)

```mermaid
flowchart LR
    U(["Jugador u operador"]) -- voz --> ECHO["Alexa<br/>(Echo o simulador)"]
    ECHO --> ASK["Alexa Skills Kit<br/>skill caja de enigmas"]
    ASK --> LS["Lambda caja-enigmas-skill"]
    CEL(["Celular del operador"]) -.->|"WiFi del portal<br/>192.168.4.1"| PORTAL

    subgraph EDGE["Objeto inteligente: ESP32 caja-enigmas-01"]
        PORTAL["ConexionWifi<br/>(portal WiFiManager)"]
        PE["PartidaEnigmas v3<br/>(lógica del Edge)"]
        SEQ["ContadorSeq"]
        COLA["ColaEventos<br/>(20 eventos sin conexión)"]
        ES["EstadoShadow"]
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
    TP[("DynamoDB<br/>CajaEnigmasPartidas")]
    LR["Lambda caja-enigmas-reportes<br/>(Function URL, solo lectura)"]
    PANEL["Panel web de reportes<br/>(GitHub Pages)"]

    ES <-->|"MQTT/TLS: update, delta, get"| SH
    COLA -- "MQTT/TLS: eventos con seq" --> TE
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
- **El fin de cada partida** genera un resumen con su score en `CajaEnigmasPartidas`, del que salen el récord y el ranking por voz y los reportes.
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
        +nombre() const char*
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
    note for ReceptorCaja "En main.cpp: mueve el servo,\nguarda el idPartida y encola el evento con su seq"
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
        +actualizar()
        +tomarMensaje(destino)
        +publicarActualizacion(documento)
        +publicarEvento(json)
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
- **Los juegos de la P4 siguen siendo válidos:** `errores()` y `escribirMetricas()` tienen una implementación por defecto. Fueron el respaldo del punto de corte del miércoles.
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
    PortalActivo --> ProbandoGuardada: pasan 180 s sin configurar

    Conectada --> Reconectando: se pierde la red
    Conectada --> PortalActivo: comando portal (pruebas)
    Reconectando --> Conectada: vuelve la red
    Reconectando --> Reconectando: reintento cada 15 s, sin portal
```

- **El juego funciona en todos los estados.** El portal se atiende en `loop()` con `process()` (modo no bloqueante), y los eventos sin red esperan en la cola.
- **Un corte del router no abre el portal.** Con la caja ya conectada, perder la red no es un problema de credenciales: reintentar cada 15 s evita que cualquiera pueda reconfigurar la caja durante un corte.
- **La única pausa** es al guardar una red en el portal: WiFiManager espera 2 s y prueba la conexión hasta 10 s. Solo ocurre cuando alguien está configurando la caja.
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
        Etapa1 --> Etapa1: fallado, dentro de los errores permitidos
        Etapa2 --> Etapa2: fallado, dentro de los errores permitidos
        Etapa3 --> Etapa3: fallado, dentro de los errores permitidos
    }
    EnCurso --> Resuelta: etapa 3 superada (abre la cerradura)
    EnCurso --> Perdida: supera los errores permitidos (motivo errores)
    EnCurso --> Perdida: 180 s desde el inicio (motivo tiempo)
    EnCurso --> EnCurso: inicio con la partida en curso (partida nueva)
    Resuelta --> EnCurso: inicio
    Perdida --> EnCurso: inicio
    EnCurso --> Esperando: paso a modo manual (abandonada)
    Resuelta --> Esperando: paso a modo manual
    Perdida --> Esperando: paso a modo manual
```

- **Al iniciar**, se sortea qué juego va en cada etapa (Fisher-Yates, los 6 órdenes igual de probables), y quedan fijos el jugador y la dificultad. Así el multiplicador del score es el de la dificultad con la que se jugó.
- **El tiempo se revisa antes que el juego** en cada vuelta: si un desafío se supera en la misma vuelta en que vencen los 180 s, gana el tiempo.
- **Al perder, la cerradura queda cerrada.** Solo `partida_resuelta` abre en modo juego.

## 2.8 Especificación del documento Shadow (v3)

La tabla completa está en el [contrato, sección 2](docs/contratos.md#2-documento-shadow-shadow-clásico-sin-nombre). Lo nuevo:

| Atributo | Sección | Por qué |
|---|---|---|
| `jugador` | `desired` / `reported` | Toda la interacción pasa por el Shadow: la skill escribe el jugador y la caja etiqueta con él sus eventos. Se valida en la caja (2 a 20 letras a–z): un valor inválido no cambia nada. |
| `estadoPartida = "perdida"` | `reported` | La partida ahora se puede perder por errores o por tiempo. |
| `tiempoRestanteS` | `reported` | Para que Alexa diga cuánto tiempo queda sin que la caja reporte cada segundo: la skill lo descuenta con la hora en que AWS recibió el valor (`metadata`). |
| `seq` | `reported` | Identificador del reporte, para cruzar cada lectura publicada con DynamoDB. |

## 3.x Implementación del portal cautivo (RF16)

- **Biblioteca:** `tzapu/WiFiManager@2.0.17`, en modo no bloqueante (`setConfigPortalBlocking(false)` y `process()` en cada vuelta de `loop()`).
- **Credenciales:** las guarda el propio ESP32 en su NVS al conectarse desde el portal. Por eso ya no hay SSID ni contraseña en el código.
  - `ConfiguracionWifi.h` dejó de usarse.
  - La plantilla `ConfiguracionWifi.ejemplo.h` quedó marcada como obsoleta, sin borrarla, porque los informes de la P3 y la P4 la enlazan.
- **Punto de acceso:** con el nombre del Thing (`caja-enigmas-01`), abierto, durante 180 s.
- **Menú del portal:** se limita a la configuración de la red y a salir. No muestra la información del equipo ni la página de actualización del firmware.
- **Parámetro propio:** el **código de vinculación** de la caja, como texto de solo lectura. Es justo lo que el usuario necesita después de configurar la red, para vincular la caja con Alexa ("vincula la caja con el código…"), sin abrir el monitor serie.
- **Reapertura sin reprogramar:** mantener el pulsador de inicio 3 s al encender. No hace falta hardware nuevo, y no se activa por error durante una partida, porque solo se lee en el arranque. La red anterior se conserva hasta que se guarde otra.
- **Seguridad:**
  - el punto de acceso es abierto, pero solo existe en los casos anteriores y durante 180 s;
  - desde el portal solo se puede elegir la red;
  - los certificados de AWS no se exponen;
  - la caja habla con AWS IoT por TLS mutuo, así que una red falsa no puede suplantar a AWS.

Archivos: [ConexionWifi.h](firmware/include/ConexionWifi.h), [ConexionWifi.cpp](firmware/src/ConexionWifi.cpp) y [main.cpp](firmware/src/main.cpp).

## 3.x Política de IoT y rol de la vigilancia

**Política de IoT** ([politica-iot.json](config/aws/politica-iot.json)), sin cambios en la v3, porque la v3 no agrega temas MQTT:

| Permiso | Recurso | Por qué |
|---|---|---|
| `iot:Connect` | `client/${iot:Connection.Thing.ThingName}`, solo con el certificado asociado al Thing | Cada caja se conecta solo con su propio nombre: un certificado robado no sirve para hacerse pasar por otra caja. |
| `iot:Publish`, `iot:Receive` | `$aws/things/<su Thing>/shadow/*` | Reportar su estado y recibir el `delta` y la respuesta del `get`, solo de su propio Shadow. |
| `iot:Publish` | `caja-enigmas/<su Thing>/eventos` | Publicar sus eventos, solo en su propio tema. |
| `iot:Subscribe` | `$aws/things/<su Thing>/shadow/*` | Suscribirse solo a los temas de su Shadow. |

**Rol de la vigilancia** ([politica-rol-vigilancia.json](config/aws/politica-rol-vigilancia.json)):

| Permiso | Recurso | Por qué |
|---|---|---|
| `logs:CreateLogGroup`, `CreateLogStream`, `PutLogEvents` | Solo `/aws/lambda/caja-enigmas-vigilancia` | Registrar cada revisión. **v3:** `CreateLogGroup` ya no puede crear cualquier grupo de la cuenta (mejora de la revisión de la P4). |
| `iot:ListThings` | `*` (la acción no admite un recurso más chico) | Encontrar las cajas con el prefijo `caja-enigmas-`. |
| `dynamodb:Query`, `PutItem` | `CajaEnigmasHistorico` | Leer la última lectura de cada caja y guardar la alerta. |

**[pendiente]** Comprobar en la consola de IAM que el rol tiene aplicada la política exportada, y en CloudWatch que la vigilancia sigue escribiendo sus logs.

## 4.2 Pruebas automatizadas del firmware

`pio test -e pruebas`, en la PC, sin placa: **124 casos, todos aprobados**.

| Suite | Casos | Qué cubre |
|---|---|---|
| `test_partida_enigmas` | 33 | La secuencia de eventos del contrato. El orden sorteado con un generador falso: la etapa en cada evento y un sorteo nuevo en cada partida. La pérdida por errores en cada dificultad y la pérdida por tiempo a los 180 s, también con el desborde de `millis()`. El jugador y la dificultad fijos durante la partida, la calibración en cada desafío, las métricas, el modo manual y `solicitudPartida`. |
| `test_estado_shadow` | 39 | El `delta` con cada atributo, el jugador válido e inválido, el reporte v3 con `seq`, `jugador`, `tiempoRestanteS` y `perdida`, el reporte más largo dentro del buffer y qué cambios piden reportar. |
| `test_evento_json` | 17 | El JSON exacto de cada evento del contrato §3.2, el evento más largo dentro de 512 bytes, el límite de las métricas y la hora UTC. |
| `test_parametros_juego` | 23 | La tabla de dificultades v3, la validación de la calibración y del nombre del jugador. |
| `test_contador_seq` | 4 | `seq` empieza en 1, se guarda en cada mensaje y sigue creciendo después de un reinicio. Un reporte que falla al publicarse no deja un hueco. |
| `test_cola_eventos` | 8 | La cola sin conexión (sin cambios desde la P4). |

## 5.x Resultados de las mediciones de red, alerta y estabilidad

Procedimiento y planillas: [docs/evidencias/final/red/](docs/evidencias/final/red/README.md). **[pendiente]** Se completa con la caja física.

| Requerimiento | Declarado | Medido (media / máximo, n) | Estado |
|---|---|---|---|
| Configuración en una red nueva (de Guardar a conectada a AWS) | ≤ 20 s: 2 s de espera de WiFiManager, hasta 10 s de conexión, y NTP más TLS **[pendiente: confirmar con el grupo]** | — | No verificado |
| Contraseña incorrecta en el portal | El portal sigue abierto y el juego funciona | — | No verificado |
| Red guardada no disponible | Alterna 20 s de intento con 180 s de portal; el juego funciona sin red | — | No verificado |
| Red caída con la caja conectada | Reintenta cada 15 s sin abrir el portal; los eventos se publican al volver | — | No verificado |
| Reapertura del portal al encender | ≤ 5 s desde el encendido: 3 s del pulsador más el arranque **[pendiente: confirmar con el grupo]** | — | No verificado |
| Alerta de caja sin reportar | Entre el umbral y el umbral + el período | — | No verificado |
| Estabilidad prolongada | ≥ 30 min sin reinicios, con los datos en los reportes | — | No verificado |
