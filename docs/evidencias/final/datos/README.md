# Datos, distancia y voz para el Proyecto Final

## Implementación y flujo

```mermaid
flowchart LR
  ESP["ESP32 · partida y distancia"] -->|eventos MQTT| E["Regla Eventos"]
  ESP -->|reported · sensores, jugador y seq| S["Device Shadow"]
  S -->|update/accepted| L["Regla Lecturas"]
  E --> A["Lambda de almacenamiento"]
  L --> A
  A --> H["CajaEnigmasHistorico"]
  A -->|score y PutItem condicional| P["CajaEnigmasPartidasV2"]
  P -->|Query por jugador o dificultad| V["Lambda de Alexa"]
  V -->|desired.jugador| S
  V -->|récord, ranking y progreso| U["Jugador"]
```

El ESP32 encadena los desafíos de la partida de 180 s. Distancia usa el primer
objetivo del Shadow y sortea los restantes de una lista de candidatos
separados al menos 5 cm de cada objetivo previo. Toma la mediana móvil de tres
muestras válidas y mide el tiempo con `millis()`. Un eco inválido o un hueco
de más de 200 ms descarta la ventana anterior. Una pérdida de estabilidad
reinicia el cronómetro del objetivo y se contabiliza una vez por interrupción.
Cuenta como métrica del desafío, sin penalización de score. El sensor mantiene
su muestreo de 100 ms y su espera máxima de 25 ms por eco.

El banco Serial muestra distancia objetivo, mediana al lograrla y tiempo
desde que activó ese objetivo. El evento lleva los agregados del contrato.
`errorMedioMm` usa el valor absoluto de los errores de las medianas en los
tramos estables que completaron objetivos, expresados como promedio entero.
`tiempoMedioObjetivoMs` incluye la búsqueda y la espera de estabilidad.
La partida emite `desafio_superado` y el fin que corresponda. Si vence el
cronómetro durante distancia, el fin identifica la etapa y el desafío.

El histórico mantiene su clave por caja, fecha y tipo de la P4. El resumen
usa caja e ID de partida y tres GSI para fecha por caja, fecha por jugador y
score por dificultad. El modelo P1–P4 y los JSON están en el
[contrato §5.3](../../../contratos.md#53-cajaenigmaspartidasv2).
Una réplica del fin o un fallo entre escrituras conserva un resumen. El
histórico puede contener una repetición de `seq` si una republicación carece
de `tsObjeto` y la regla le asigna un nuevo tiempo. El cruce identifica esos
casos. `seq` permite medir integridad aunque los mensajes lleguen desordenados.

## Despliegue manual en us-east-1

En PowerShell, desde la raíz. El directorio de destino de dependencias debe
estar vacío. Para un segundo paquete usar otro subdirectorio bajo
`lambda/paquete/` y ajustar las tres referencias al mismo destino.

```powershell
python -B lambda-almacenamiento/preparar_paquete.py
python -m pip install --platform manylinux2014_x86_64 --implementation cp --python-version 3.12 --only-binary=:all: --target lambda/paquete/v3 -r lambda/requirements-despliegue.txt
Copy-Item lambda/lambda_function.py,lambda/textos.py,lambda/pistas.py -Destination lambda/paquete/v3
Copy-Item lambda/manejadores,lambda/servicios -Recurse -Destination lambda/paquete/v3
Compress-Archive -Path lambda/paquete/v3/* -DestinationPath lambda/paquete/caja-enigmas-skill-v3.zip
python -m zipfile -t lambda/paquete/caja-enigmas-skill-v3.zip
```

El ZIP debe tener `lambda_function.py` en su raíz. Empaquetar desde la rama
que contiene el catálogo de pistas que se va a usar en la demo.

1. **DynamoDB → Tables → Create table.** Crear `CajaEnigmasPartidasV2` con
   `thingName` (String) de partición e `idPartida` (Number) de orden.
   Personalizar la tabla con capacidad On-demand. En **Indexes**, crear los
   tres GSI de [tabla-partidas.json](../../../../config/aws/tabla-partidas.json),
   proyección **All**. Esperar a que la tabla y los índices estén **Active**.
   Mantener `CajaEnigmasHistorico` y su TTL `expiraEn`.
2. **IAM → Roles → rol de ejecución de cada Lambda → Permissions.** Obtener
   el rol exacto desde **Lambda → Configuration → Permissions**. Aplicar
   las políticas de escritura y logs al rol de almacenamiento y la política
   correspondiente al rol de la skill,
   sustituyendo `<ID_CUENTA>` por el ID de la cuenta del grupo. Retirar
   `DescribeTable` del almacenamiento y el permiso administrado
   `AWSLambdaBasicExecutionRole` de la skill una vez aplicada su política
   de logs. Los permisos de Query de Alexa se limitan a sus dos índices.
   [Escritura](../../../../config/aws/politica-rol-almacenamiento.json),
   [logs](../../../../config/aws/politica-rol-almacenamiento-logs.json) y
   [skill](../../../../config/aws/politica-rol-lambda.json).
3. **Lambda → caja-enigmas-almacenamiento → Configuration.** Usar la
   [configuración objetivo](../../../../config/aws/configuracion-lambda-almacenamiento.json).
   En **General configuration** fijar **256 MB** y conservar el timeout de
   P4 si sigue en 15 s. En **Environment variables** fijar
   `TABLA_HISTORICO=CajaEnigmasHistorico`, `TABLA_PARTIDAS=CajaEnigmasPartidasV2`
   y `DIAS_RETENCION_LECTURAS=30`. En **Code → Upload from → .zip file** subir
   `lambda-almacenamiento/dist/caja-enigmas-almacenamiento.zip`. Verificar
   runtime Python 3.12 y handler `lambda_function.lambda_handler`.
4. **IoT Core → Message routing → Rules.** Editar `CajaEnigmasLecturas`
   con el SQL de su [exportación](../../../../config/aws/reglas/CajaEnigmasLecturas.json)
   y versión `2016-03-23`. Mantener ambas reglas activas, con acción Lambda
   hacia `caja-enigmas-almacenamiento`. Comprobar en **Lambda → Configuration
   → Permissions → Resource-based policy** que cada regla tenga permiso de
   invocación para su ARN de origen y cuenta. Comparar con la
   [plantilla de permisos](../../../../config/aws/permiso-invocacion-almacenamiento.json).
   [Acción Lambda de AWS IoT](https://docs.aws.amazon.com/iot/latest/developerguide/lambda-rule-action.html).
5. **Lambda → caja-enigmas-skill.** Cargar `lambda/paquete/caja-enigmas-skill-v3.zip`,
   comprobar Python 3.12 x86_64 y handler `lambda_function.lambda_handler`.
   Fijar `TABLA_PARTIDAS=CajaEnigmasPartidasV2` y conservar las variables de vinculación y el
   endpoint existentes. Verificar el disparador de Alexa con su Skill ID.
   Lucía compila el modelo es-US con los tres intents y sus slots de §7.

Comprobaciones de solo lectura con el perfil del grupo después del cambio:

```powershell
aws dynamodb describe-table --table-name CajaEnigmasPartidasV2 --region us-east-1 --profile caja-enigmas
aws iot get-topic-rule --rule-name CajaEnigmasLecturas --region us-east-1 --profile caja-enigmas
aws iot get-topic-rule --rule-name CajaEnigmasEventos --region us-east-1 --profile caja-enigmas
aws lambda get-function-configuration --function-name caja-enigmas-almacenamiento --region us-east-1 --profile caja-enigmas --query '{Memoria:MemorySize,Runtime:Runtime,Handler:Handler,Rol:Role,Estado:LastUpdateStatus}'
aws lambda get-policy --function-name caja-enigmas-almacenamiento --region us-east-1 --profile caja-enigmas
aws logs tail /aws/lambda/caja-enigmas-almacenamiento --since 30m --region us-east-1 --profile caja-enigmas
```

Exportar las configuraciones aplicadas y evidencias reales tras revisar que
no incluyan credenciales, códigos de vinculación o tokens.

### Verificación de cuenta de origen

Revisar la política basada en recursos de `caja-enigmas-almacenamiento`
para el destino exacto de cada acción IoT. Las declaraciones para
`CajaEnigmasLecturas` y `CajaEnigmasEventos` deben permitir
`lambda:InvokeFunction` a `iot.amazonaws.com`. Cada una debe tener el ARN
exacto de su regla en `AWS:SourceArn` y el ID de la cuenta propietaria
de esa regla en `AWS:SourceAccount`.
[Configuración objetivo](../../../../config/aws/permiso-invocacion-almacenamiento.json),
[documentación de AWS IoT](https://docs.aws.amazon.com/iot/latest/developerguide/lambda-rule-action.html).

En **Lambda → Configuration → Permissions → Resource-based policy**,
verificar `StringEquals` con `AWS:SourceAccount` en las dos declaraciones
de IoT y el ARN exacto de cada regla. En un reemplazo, crear las nuevas
declaraciones con ambas condiciones y verificarlas antes de retirar las
anteriores. La ejecución autorizada por CLI siguió ese orden.
[Política aplicada y verificación](revision-v2-migracion.json).

## Pruebas de banco y de integración física

| Verificación | Procedimiento | Registro |
|---|---|---|
| Juego de distancia | Cargar el entorno `distancia_v2` en el puerto de la placa. Enviar `facil`, `normal` y `dificil` por Serial. Acercar y alejar una superficie plana para obtener rojo y amarillo y dejarla dentro del rango hasta completar los 1, 2 o 3 objetivos. Sacarla del rango durante el verde y retirar el reflector para producir un eco inválido. Repetir después de `parar`. | Resultado, objetivo, mediana, tiempo y pérdidas de estabilidad. El error físico del HC-SR04 se mide con Santiago con 10 lecturas por distancia de referencia a 10, 20 y 30 cm. |
| Partida integrada | Cargar `caja`. Completar una partida por dificultad. Probar derrota por tiempo en distancia y derrota por errores en otro desafío. Cambiar el objetivo por voz y verificar que sea el primero en la próxima entrada a distancia. | Capturar Serial y MQTT. Verificar orden, etapas, métricas, jugador, resultado y apertura del servo solo al ganar. |
| Idempotencia y score | En IoT Core → MQTT test client, suscribirse al tema de eventos de la caja de ensayo. Publicar [partida-v3.json](../../../../lambda-almacenamiento/ejemplos/partida-v3.json) dos veces con el mismo ID de prueba reservado, secuencia y hora. Usar el tema `caja-enigmas/<THING_DE_PRUEBA>/eventos`. Publicar el mismo evento sin reloj para comprobar el comportamiento del histórico y del resumen. | Una fila para la clave de la partida y score 563. Repetir con derrota y con un fin inválido, por ejemplo `tiempoRestanteS = 181`. Correlacionar los logs de inserción, repetición y descarte. Registrar los valores realmente obtenidos. |
| Récord y ranking | Vincular la caja en Alexa, seleccionar un nombre y comprobar `desired` y `reported`. Crear partidas con scores y dificultades distintos. Preguntar el récord y el ranking con y sin dificultad. Repetir con jugador sin partidas. | Confirmar el jugador y la dificultad reportados, la fecha UTC, los tres puestos y las respuestas sin partidas. Volver a consultar si los GSI aún están propagando una escritura. |
| WiFi y reconexión ×10 | Cortar WiFi durante una partida. Dar por voz una orden que quede pendiente, por ejemplo cambiar el objetivo para la siguiente entrada a distancia. Completar el desafío y restaurar WiFi. | Continuidad del juego, eventos en orden de la cola, cruce por `seq`, y tiempo desde la reconexión hasta `reported` actualizado. Media, máximo y número de aplicaciones en ≤5 s. Anotar pérdidas si se supera la cola de 20. |
| Latencia ×10 como mínimo | Una vez con 256 MB, medir eventos en línea con NTP y separar las muestras que esperaron en la cola. Correlacionar `REPORT` de Lambda para identificar arranques en frío. | Media, máximo y muestras sobre 5 s de `tsGuardado − tsObjeto`. Comparar el tramo regla–guardado de toda la muestra con los 12 de 298 ítems de P4 que superaron 5 s. |

```powershell
pio run -d firmware/pruebas/distancia -e distancia_v2
pio run -d firmware/pruebas/distancia -e distancia_v2 -t upload --upload-port COMx
pio device monitor -d firmware/pruebas/distancia --port COMx
pio run -d firmware -e caja
```

Para la integridad, guardar un log de una sola caja con líneas completas
`Evento: {...}` y `Shadow: reportado {...}`. Quitar el campo
`codigoVinculacion` de los JSON antes de publicar la evidencia. En la sesión de mediciones
dejar terminar la publicación de la cola antes de cerrar la ventana UTC.
Exportar todas las páginas para la caja y una ventana que cubra eventos
retrasados. Crear `claves-sesion.json` con tres valores tipados de ejemplo
y sustituir la caja y horas por los de la sesión:

```json
{
  ":caja": {"S": "caja-enigmas-01"},
  ":desde": {"S": "2026-12-09T15:00:00.000Z#"},
  ":hasta": {"S": "2026-12-09T17:00:00.000Z#~"}
}
```

```powershell
aws dynamodb query --table-name CajaEnigmasHistorico --region us-east-1 --profile caja-enigmas --key-condition-expression 'thingName = :caja AND ts BETWEEN :desde AND :hasta' --expression-attribute-values file://claves-sesion.json --output json | Set-Content -Encoding UTF8 historico-sesion.json
python docs/evidencias/final/datos/verificar_integridad.py --thing caja-enigmas-01 --serial serial-sesion.txt --historico historico-sesion.json
```

Conservar las listas de faltantes, duplicados y secuencias fuera de la
captura. Calcular RNF-6 sobre las coincidencias uno a uno y contrastar con
la meta de 99 %. Para RNF-7, excluir de la medición en línea las corridas
del corte usando capturas y exportaciones separadas. Las lecturas del Shadow
carecen de `tsObjeto` y reportan solo la demora de regla a persistencia.
`tsGuardado` es la marca de la aplicación justo antes del PutItem.
Una demora negativa indica que hace falta revisar la sincronización de relojes.

## Defensa

| Pregunta | Respuesta |
|---|---|
| ¿Cómo ayuda la mediana? | Un pico aislado pierde frente a dos muestras representativas. Un eco inválido borra la ventana para impedir que datos viejos completen el tiempo de estabilidad. |
| ¿Por qué el score corre en la nube? | La placa decide el juego con los sensores incluso sin WiFi. La Lambda aplica la misma fórmula para todas las cajas y la regla de redondeo puede cambiarse sin reflashear. |
| ¿Qué evita dos resúmenes? | La condición se evalúa en DynamoDB sobre el par de claves en la misma escritura. Si ya existe, se trata como repetición. Los errores del servicio se propagan para permitir reintento. |
| ¿Por qué no exigir monotonicidad en la Lambda? | La cola conserva el orden de los eventos de la placa, pero hay reportes intercalados e invocaciones asíncronas. Una marca de último `seq` descartaría mensajes tardíos válidos. |
| ¿Qué pasa si la caja arranca sin Internet? | Puede jugar, encola hasta 20 eventos en RAM y fija `seq` al crear cada evento. Si aún no hay NTP, la regla aporta la hora de recepción. Los ajustes y contadores viven en NVS. |
| ¿Por qué se aplica primero la configuración de un delta? | Así una orden de cerradura se evalúa con el nuevo modo. El modo manual habilita esa orden y el modo juego deja el control al Edge. |
| ¿Cómo se reabre el portal? | Encender con el botón de inicio presionado por al menos 3 s o usar `portal` en Serial. El ESP32 guarda la red en NVS y WiFiManager atiende el portal sin detener el juego. |
| ¿Qué optimiza cada GSI? | Fecha por caja para reportes de partidas, fecha por jugador para evolución y récord, y score por dificultad para ranking. El récord recorre las páginas para comparar todos los scores de ese jugador. |

## Estado de la evidencia

### Revisión AWS inicial del 9 de diciembre de 2026

STS validó el perfil `caja-enigmas` en `us-east-1` tras habilitar la sesión.
La comprobación anterior al inicio de sesión queda en el
[diagnóstico local](revision-aws-cli-local.json).

| Comprobación real | Resultado observado |
|---|---|
| DynamoDB | Tabla y tres GSI `ACTIVE`. Los índices, proyecciones y capacidad on-demand coinciden. La clave de orden `idPartida` es `S` (String) y el contrato exige `N` (Number). Una lectura con clave numérica devolvió `ValidationException` con «The provided key element does not match the schema». El escaneo completo de la tabla devolvió 0 ítems en esta revisión. |
| Lambdas | Ambos `CodeSha256` coinciden con los ZIP locales. Las reglas apuntan a almacenamiento sin calificador y se revisaron ambas funciones en `$LATEST`. Runtime Python 3.12, handler y variables esperadas comprobados. Almacenamiento figura con `MemorySize = 128` en la configuración y los `REPORT`, frente a los 256 MB del objetivo. |
| IAM | Las políticas activas y el simulador confirman `PutItem` de almacenamiento en ambas tablas, `DescribeTable` denegado y logs limitados al grupo propio. Alexa tiene `Query` en los GSI de voz, las acciones previstas para Shadow y vinculaciones, y logs acotados. El disparador tiene condición de Skill ID. |
| Reglas de IoT | Ambas habilitadas, con SQL conforme y acción hacia `caja-enigmas-almacenamiento`. Las dos declaraciones tienen `AWS:SourceArn` exacto y carecen de `AWS:SourceAccount`. El ajuste está preparado en la sección de verificación de cuenta de origen. |
| Regla de lecturas | Basic Ingest entregó a la regla una lectura sintética con forma de Shadow aceptado, sin modificar ningún Shadow. El histórico guardó `seq=4098587986`, distancia 24 cm, luz 31 % y TTL de 30 días. Falta comprobar la emisión del ESP32. |
| Eventos | AWS IoT Data Plane aceptó 15 publicaciones en el tema de eventos de `caja-enigmas-99`. Antes de publicar se comprobó que la caja no estaba registrada y que su partición estaba vacía en ambas tablas. Se usaron IDs reservados, jugador sintético y QoS 1. |
| Victoria, derrota y repetición | Los fines válidos llegaron al histórico. Dos publicaciones idénticas dejaron una fila con la hora del objeto. La republicación sin reloj conservó el mismo `seq` y dejó una segunda fila mediante `tsRegla`. CloudWatch registró `Fallo de resumen` y la partición de partidas quedó vacía. La función de score local produjo 563 y 160 al leer los datos del histórico exportado de AWS. Falta confirmar los puntajes y la unicidad en la tabla de resúmenes. |
| Descarte e integridad | El fin con `tiempoRestanteS=181` no dejó ítem. CloudWatch registró el descarte por entero fuera de rango en la ventana de ese envío. Se encontraron 12 de 12 secuencias válidas de eventos, 0 faltantes y 13 filas por la republicación sin reloj. |

Evidencias de [configuración y reglas](revision-aws-configuracion.json),
[IAM y lecturas recientes](revision-aws-iam-y-lecturas.json),
[publicaciones MQTT](revision-aws-publicaciones.json),
[DynamoDB e integridad](revision-aws-dynamodb-sintetica.json),
[CloudWatch](revision-aws-cloudwatch-sintetica.json) y
[lectura por Basic Ingest](revision-aws-lectura-sintetica.json).

#### Latencia sintética del histórico con 128 MB

| Tramo | Muestras | Media | Máximo | Más de 5 s |
|---|---:|---:|---:|---:|
| Marca del cliente AWS CLI a `tsGuardado` | 10 | 2591,6 ms | 3148 ms | 0 |
| `tsRegla` a `tsGuardado` | 10 | 108,3 ms | 122 ms | 0 |

Las 10 muestras son eventos `desafio_superado`. El primer tramo incluye
el arranque de AWS CLI y la red del cliente. `tsGuardado` se toma antes del
`PutItem`. En el caso separado de la primera victoria, el tramo desde la
regla fue 6764 ms y su `REPORT` registró `Init Duration = 97,72 ms`.
La latencia del resumen, las mediciones de RNF-7 con la placa y la repetición
con 256 MB siguen pendientes.

### Migración autorizada a CajaEnigmasPartidasV2

`CajaEnigmasPartidasV2` quedó `ACTIVE` con `thingName` String, `idPartida`
Number, capacidad on-demand y los tres GSI de proyección `ALL` activos.
`CajaEnigmasPartidas` se conserva. Los dos roles obtuvieron los accesos a
V2 antes de cambiar `TABLA_PARTIDAS`. Tras verificar ambas Lambdas, se
retiraron los permisos sobre la tabla anterior de esos roles. Las demás
variables, runtime, arquitectura, timeout y código desplegado se
conservaron. Almacenamiento quedó en **256 MB**. Ambos permisos nuevos de
IoT con `AWS:SourceAccount` y `AWS:SourceArn` se verificaron antes de retirar
los anteriores.
[Esquema en AWS](revision-v2-tabla.json) · [Cambios aplicados](revision-v2-migracion.json) ·
[Verificación final](revision-v2-cierre.json).

| Prueba sintética en AWS | Resultado |
|---|---|
| Victoria y republicación exacta | `idPartida=4266457147` guardó **563**. El resumen leído antes del duplicado coincide con el leído al finalizar. |
| Derrota | `idPartida=4266457148` guardó **160**. La caja de ensayo tiene exactamente un resumen por cada uno de los dos IDs. |
| Republicación sin reloj | El resumen original se conservó. El histórico guardó una segunda fila con `seq=4266457147`, usando `tsRegla` como fecha. |
| Evento inválido | `tiempoRestanteS=181` se descartó. No quedó un registro histórico ni un resumen del ID inválido. |
| Integridad | 15 publicaciones de eventos aceptadas. **12 de 12** secuencias de eventos válidos, 0 faltantes y 13 filas del histórico por el caso sin reloj. |
| Lecturas | Una publicación adicional por Basic Ingest entregó la lectura directamente a la regla. Se guardaron `seq=4266457160`, distancia 24 cm, luz 31 % y TTL de 30 días. |
| CloudWatch | Dos inserciones y dos resúmenes ya existentes. Los 16 `REPORT` correlacionados muestran `Memory Size = 256`. |
| GSI | P1 devolvió ambas partidas. P2 devolvió el récord de **563**. P3 devolvió **563** en normal y **160** en difícil, en orden descendente. |
| Handlers de Alexa en AWS | Las dos invocaciones de solo lectura con identidad sintética sin vinculación ejecutaron `$LATEST`, devolvieron HTTP 200 sin `FunctionError` y ofrecieron vincular la caja. La respuesta audible del récord y ranking con una caja vinculada se verifica con el modelo de voz. |

La serie usó IDs distintos del ensayo anterior y un jugador sintético en
`caja-enigmas-99`. Los dos resúmenes permanecen en la tabla y pueden
aparecer en el ranking global de su dificultad.
[Publicaciones](revision-v2-publicaciones.json) ·
[DynamoDB y GSI](revision-v2-resultados.json) · [CloudWatch](revision-v2-cloudwatch.json) ·
[Alexa](revision-v2-alexa.json).

#### Partidas sintéticas durante la demo

| Tabla | Caja | ID numérico | Jugador sintético | Dificultad | Score |
|---|---|---:|---|---|---:|
| `CajaEnigmasPartidasV2` | `caja-enigmas-99` | 4266457147 | `pruebavrjqeudxd` | `normal` | 563 |
| `CajaEnigmasPartidasV2` | `caja-enigmas-99` | 4266457148 | `pruebavrjqeudxd` | `dificil` | 160 |

Para ver partidas reales en el panel, seleccionar la caja física
`caja-enigmas-01`. En un reporte global, excluir `caja-enigmas-99`
antes de calcular los puestos. Si el reporte lee el índice por dificultad
y score, continuar paginando hasta reunir los puestos reales que se
mostrarán, o hasta agotar el índice. Quitar las filas de prueba solo de
la primera página podría dejar posiciones vacías.

El ranking de Alexa consulta todas las cajas. Mientras los resúmenes de
prueba sigan entre sus primeros puestos, presentar `pruebavrjqeudxd` como
jugador de ensayo. Si el grupo autoriza retirar esos registros después,
abrir **DynamoDB → Explore table items → CajaEnigmasPartidasV2** en
`us-east-1`. Consultar la partición `caja-enigmas-99` y comprobar por clave
ambos IDs, jugador, dificultad y score antes de eliminar exclusivamente
las dos filas de la tabla base. Confirmar luego que ya no estén en la tabla
y volver a consultar los GSI tras su propagación. Conservar los JSON
exportados y los eventos del histórico como evidencia. El ensayo anterior
de 128 MB dejó eventos en el histórico y ningún resumen para el ranking.
[Filas verificadas](revision-v2-resultados.json).

#### Comparación sintética de latencia

Cada serie contiene 10 eventos `desafio_superado`. Las columnas muestran
media y máximo hasta `tsGuardado`, que se toma antes del `PutItem`.

| Tramo | 128 MB | 256 MB |
|---|---:|---:|
| Marca del cliente AWS CLI a `tsGuardado` | 2591,6 / 3148 ms | 1376,6 / 1515 ms |
| `tsRegla` a `tsGuardado` | 108,3 / 122 ms | 124,3 / 174 ms |

La media del tramo que incluye cliente y red bajó 1215 ms. La media del
tramo en AWS subió 16 ms. Las series se ejecutaron en momentos distintos,
por lo que la diferencia observada carece de una atribución aislada a
la memoria. Ninguna de las 20 muestras de desafío superó 5 s.

Se observó un arranque en frío separado en la primera victoria de cada
ensayo. Con 128 MB, `Init Duration` fue 97,72 ms y el tramo regla a
`tsGuardado` fue 6764 ms. Con 256 MB fueron 76,69 ms y 3421 ms,
respectivamente. `Init Duration` registra solo la inicialización de
Lambda. Pendientes la latencia desde el ESP32 y la prueba física de RNF-7.
[Comparación y muestras](revision-v2-resultados.json).

#### Integración pendiente con el equipo

- **Lucía** debe usar `TABLA_PARTIDAS=CajaEnigmasPartidasV2` para los
  reportes y ajustar `dynamodb:Query` al ARN de la nueva tabla y a sus tres
  GSI según el patrón que consuma. `caja-enigmas-reportes` devolvió
  `ResourceNotFoundException` al consultar ese nombre exacto en
  `us-east-1`. Los índices mantienen nombre, claves y proyecciones.
  Coordinar la actualización de sus referencias al nombre anterior en
  `pf-04-lucia-reportes-informe.md` y del modelo de voz es-US.
- **Adrián y el equipo** deben actualizar en su integración las
  referencias del plan general y del plan de firmware a la tabla nueva.
  El firmware conserva tópicos, eventos y campos. Quedan placa, pruebas
  físicas de integridad, latencia, WiFi y reconexión y voz con una caja
  vinculada.
- Los dos ZIP comparados siguen desplegados. El valor de respaldo de
  `TABLA_PARTIDAS` en el código fuente se actualizó para futuros paquetes.
  En AWS, el valor efectivo viene de la variable de entorno ya aplicada.
  La regresión local posterior pasó 168 pruebas de Alexa, 36 de almacenamiento
  y 20 de vigilancia.

### Verificaciones locales del código

| Verificación local | Resultado |
|---|---|
| Skill con unittest y ASK SDK, incluida la prueba del recorrido de un fin | 168 aprobadas |
| Almacenamiento y score con unittest | 36 aprobadas |
| Vigilancia con unittest | 20 aprobadas |
| Firmware PlatformIO nativo | 124 aprobadas |
| Banco de distancia con Arduino simulado | 8 aprobadas |
| Compilación PlatformIO para ESP32 | `caja` 21,2 % RAM y 82,0 % flash. `distancia_v2` 6,6 % RAM y 20,8 % flash. También compilaron los bancos P4 `distancia` y `desafios`. |
| Configuraciones y empaquetado | 13 JSON de AWS legibles. Ambos ZIP pasan la verificación de integridad y del handler en la raíz. |
| Cruce de integridad | Una comprobación sintética de faltante, duplicado, registro extra y dos tramos de latencia. |

Para reproducir las suites desde la raíz:

```powershell
python -B -m unittest discover -s lambda-almacenamiento/tests -q
python -B -m unittest discover -s lambda/tests -q
python -B -m unittest discover -s lambda-vigilancia/tests -q
pio test -d firmware -e pruebas
g++ -std=c++11 -Wall -Wextra -Werror -I firmware/pruebas/distancia/nativas -I firmware/include firmware/pruebas/distancia/nativas/test_distancia.cpp firmware/src/DesafioDistancia.cpp firmware/src/IndicadorLeds.cpp firmware/src/SensorDistancia.cpp firmware/src/ParametrosJuego.cpp -o "$env:TEMP/caja-test-distancia.exe"
& "$env:TEMP/caja-test-distancia.exe"
```

El contrato y las suites locales cubren RF4–RF9 y RF10–RF14 en la porción de
Mateo, en particular el flujo de almacenamiento, el cálculo en Nube, la
distancia en el Edge y los handlers de voz. RF19 tiene las políticas y la
corrección del artículo preparadas. Para certificar RF17 se necesitan los
reportes de Lucía con datos reales. Integridad, latencia, reconexión,
exactitud y estabilidad en la caja se declaran **No verificado** hasta
incorporar las evidencias físicas del ESP32. Las pruebas AWS de esta
sección usaron mensajes sintéticos.
