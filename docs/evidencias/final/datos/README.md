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
  A -->|score y PutItem condicional| P["CajaEnigmasPartidas"]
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
[contrato §5.3](../../../contratos.md#53-cajaenigmaspartidas-nueva).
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

1. **DynamoDB → Tables → Create table.** Crear `CajaEnigmasPartidas` con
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
   `TABLA_HISTORICO=CajaEnigmasHistorico`, `TABLA_PARTIDAS=CajaEnigmasPartidas`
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
   Añadir `TABLA_PARTIDAS` y conservar las variables de vinculación y el
   endpoint existentes. Verificar el disparador de Alexa con su Skill ID.
   Lucía compila el modelo es-US con los tres intents y sus slots de §7.

Comprobaciones de solo lectura con el perfil del grupo después del cambio:

```powershell
aws dynamodb describe-table --table-name CajaEnigmasPartidas --region us-east-1 --profile caja-enigmas
aws iot get-topic-rule --rule-name CajaEnigmasLecturas --region us-east-1 --profile caja-enigmas
aws iot get-topic-rule --rule-name CajaEnigmasEventos --region us-east-1 --profile caja-enigmas
aws lambda get-function-configuration --function-name caja-enigmas-almacenamiento --region us-east-1 --profile caja-enigmas --query '{Memoria:MemorySize,Runtime:Runtime,Handler:Handler,Rol:Role,Estado:LastUpdateStatus}'
aws lambda get-policy --function-name caja-enigmas-almacenamiento --region us-east-1 --profile caja-enigmas
aws logs tail /aws/lambda/caja-enigmas-almacenamiento --since 30m --region us-east-1 --profile caja-enigmas
```

Exportar las configuraciones aplicadas y evidencias reales tras revisar que
no incluyan credenciales, códigos de vinculación o tokens.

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
incorporar las evidencias de AWS y ESP32. Las muestras de los ejemplos son
datos sintéticos de prueba.
