# Almacenamiento de lecturas, eventos y partidas

Responsable: Mateo. Contrato: [v3](../docs/contratos.md), §§2, 3.2, 5, 6 y 9.4.
Runtime: Python 3.12; handler: `lambda_function.lambda_handler`.

## Archivos y flujo

- `validacion.py`: reconoce las dos salidas de IoT Rules, valida tipos,
  rangos, fechas y campos obligatorios específicos de cada evento.
- `enriquecimiento.py`: construye el ítem con los campos permitidos.
- `puntuacion.py`: aplica la fórmula pura de score y `ROUND_HALF_UP`.
- `servicios/repositorio_historico.py`: recibe un objeto con interfaz
  `DynamoDB.Table.put_item(Item=...)`; no usa `DescribeTable`.
- `servicios/repositorio_partidas.py`: conserva el primer resumen por caja e ID.
- `lambda_function.py`: compone y procesa; `procesar_mensaje` permite inyectar
  repositorio y reloj sin crear clientes AWS.
- `tests/test_recepcion.py`: usa tabla, repositorio y reloj falsos.
- `preparar_paquete.py`: crea el ZIP con una lista explícita de fuentes.

La importación no crea clientes ni consulta credenciales. Los repositorios de
producción se inicializan bajo demanda en `us-east-1`.
No invocar el handler de producción localmente con un mensaje válido salvo
que se sustituya la fábrica del repositorio, como hacen las pruebas.

## Validación

`thingName` debe tener formato `caja-enigmas-NN`. `tsRegla` es un entero epoch
no negativo en ms, representable por datetime. Los booleanos no son enteros
válidos. Son obligatorios los metadatos añadidos por la regla; no se extrae
la identidad del dispositivo de otro campo del payload.

Lecturas: `tipo = lectura`, sin `tipoMensaje`, con distancia (2–400 cm),
luz (0–100 %) o ambas. Si un sensor está presente con valor inválido se
rechaza el mensaje completo. Cada lectura válida provoca un PutItem aunque
sus valores no cambien.

Eventos de P4: `tipoMensaje = evento`, con el nombre del evento en `tipo`.

| Evento | Campos obligatorios |
|---|---|
| partida_iniciada | idPartida, origen (edge o voz), dificultad |
| desafio_superado | idPartida, desafio, duracionMs, intentos |
| desafio_fallado | idPartida, desafio |
| partida_resuelta | idPartida, duracionMs |
| cerradura | cerradura, origen |
| pista | desafio, origen (voz) |

`idPartida >= 1`, `duracionMs` entre 0 y 3 600 000 e `intentos` entre 1 y 99.
Se validan los enums del contrato. Los campos conocidos opcionales presentes
se validan también; no se exige `idPartida` a pista ni cerradura.
Los campos desconocidos se omiten, incluidos datos privados y atributos que
intenten reemplazar claves o metadatos calculados por la Lambda.
`tsObjeto`, si viene, debe ser una fecha real UTC con tres decimales y Z.

En v3, `seq` debe estar entre 1 y 4 294 967 295. Su presencia o la de otro
campo exclusivo de v3 activa los campos obligatorios de partida de §3.2.
`orden` es una permutación de los tres desafíos. `metricas` acepta las claves
del desafío con sus valores enteros y admite el objeto vacío de los juegos P4.
En una derrota, la etapa es la siguiente a los desafíos completados y una
derrota por tiempo reporta cero segundos restantes. Las lecturas y
cerraduras P4 pueden llegar sin contador. La skill publica las pistas sin él.

## Ítems, tiempos y TTL

La PK es `thingName` y la SK String es `<UTC con ms>#<lectura o evento>`.
Se prefiere `tsObjeto` para la fecha; si falta, se convierte `tsRegla`.
Una lectura guarda `tipo = lectura`. Un evento guarda `tipo = evento` y
`evento = <tipo del mensaje original>`; `tipoMensaje` no se almacena.
Se conservan los campos admitidos, `tsRegla` y `tsObjeto` solo si fue recibido.

`tsGuardado` (epoch ms) se toma inmediatamente antes de llamar al repositorio:
es la marca de la aplicación para el PutItem, no un timestamp de confirmación
emitido por DynamoDB. `expiraEn` (epoch s) se calcula desde esa recepción más
30 días, únicamente en lecturas. Eventos no tienen TTL y ninguno de estos
ítems lleva `categoriaAlerta`; las alertas son responsabilidad de vigilancia.

No se inventa `tsObjeto` ni se calcula una latencia objeto–guardado cuando
falta. Para esas muestras solo es posible estudiar regla–guardado. Comparar
objeto–guardado requiere además considerar la sincronización del reloj NTP.

La misma caja, fecha y tipo producen la misma clave histórica. En v3 se
conserva el primer ítem de esa clave con un `PutItem` condicional y se
registra la coincidencia. P4 conserva su escritura anterior. Al republicar
sin `tsObjeto` puede cambiar `tsRegla` y quedar más de una fila histórica
con el mismo `seq`. Dos mensajes distintos con igual clave histórica también
pueden colisionar. El cruce por `seq` muestra ambos casos sin alterar el esquema
histórico. [Escrituras condicionales de DynamoDB](https://docs.aws.amazon.com/amazondynamodb/latest/developerguide/Expressions.ConditionExpressions.html).

Cada fin v3 escribe además un resumen en `CajaEnigmasPartidasV2` por
`thingName` e `idPartida`. El fin es autosuficiente y puede llegar antes
del inicio. `seq` se conserva sin usarlo como marca de avance, porque
las invocaciones pueden llegar fuera de orden. Si falla el resumen tras
persistir el histórico, el reintento intenta ambas operaciones de nuevo.
Una repetición, incluso con otro `tsRegla`, conserva un solo resumen.
Los fines P4 siguen almacenándose en el histórico.

## Respuestas y logging seguro

Éxito tras retornar PutItem: `recibido: true`, `persistido: true`,
`descartado: false`. Inválidos: `persistido: false`, `descartado: true`;
`recibido` indica si la entrada era un objeto JSON. No hay escrituras para
inválidos. Un fallo de persistencia lanza una excepción de texto fijo y no
confirma éxito; permite que la invocación falle y AWS gestione sus reintentos.
Para un fin v3, el éxito incluye el resumen insertado o ya existente.
CloudWatch recibe el tipo de operación, la caja y, cuando están disponibles,
el ID de partida y la secuencia.

Solo se registran identidad y tipos validados, recepción y persistencia.
Los descartes contienen motivos controlados. No se vuelca payload, contexto,
valores rechazados ni detalles de excepciones del SDK.

## Pruebas y paquete local

Desde la raíz, sin instalar dependencias de prueba:

```powershell
python -B -m unittest discover -s lambda-almacenamiento/tests -v
python -B lambda-almacenamiento/preparar_paquete.py
```

Se conserva unittest, disponible en Python 3.12 y usado en la iteración 0;
pytest no está instalado en el entorno revisado. La suite también puede ser
recogida por pytest si se dispone de él. Los tests no usan credenciales ni AWS.

Salida: `lambda-almacenamiento/dist/caja-enigmas-almacenamiento.zip`.
El empaquetador verifica sintaxis Python 3.12, integridad y lista de archivos.
El handler y los módulos quedan en la raíz; no incluye tests, ejemplos,
credenciales ni código Alexa. Son fuentes Python puras, sin binarios locales.
Se utiliza boto3 y sus dependencias incluidos por el runtime administrado de
Lambda, sin mezclar versiones parciales de dependencias en el ZIP. La versión
del SDK del runtime puede cambiar; si el equipo requiere fijarla, debe
empaquetar su conjunto completo y repetir las comprobaciones.
Referencia: [paquetes Python Lambda](https://docs.aws.amazon.com/lambda/latest/dg/python-package.html).

Las verificaciones locales del ZIP no acreditan una ejecución en AWS.

El procedimiento del Proyecto Final está en
[despliegue y mediciones](../docs/evidencias/final/datos/README.md).

## Ejemplos MQTT y SQL del contrato

`ejemplos/mensajes.json` conserva seis eventos y dos lecturas, incluida solo
luz. Copiar solo `payload` al `tema`; `entradaLambda` ilustra la transformación
SQL para pruebas. El publicador no añade `thingName`, `tipoMensaje` ni
`tsRegla`: los añade la regla. Los timestamps son ficticios, no mediciones.
El ejemplo pista corresponde a la skill; no al ESP32.
Para lecturas se publica en `shadow/update`; AWS genera `update/accepted`.
No publicar directamente en el tema de respuesta.

SQL versión **2016-03-23**, prevalece sobre el fragmento antiguo del plan:

```sql
-- CajaEnigmasLecturas
SELECT state.reported.distanciaCm AS distanciaCm,
       state.reported.luzPorcentaje AS luzPorcentaje,
       state.reported.seq AS seq,
       'lectura' AS tipo, topic(3) AS thingName, timestamp() AS tsRegla
FROM '$aws/things/+/shadow/update/accepted'
WHERE NOT isUndefined(state.reported.distanciaCm)
   OR NOT isUndefined(state.reported.luzPorcentaje)

-- CajaEnigmasEventos
SELECT *, 'evento' AS tipoMensaje, topic(2) AS thingName, timestamp() AS tsRegla
FROM 'caja-enigmas/+/eventos'
```

El mensaje de [fin v3](ejemplos/partida-v3.json) es el que usa la prueba local
de integración con la skill. La comprobación en consola y las mediciones del
Proyecto Final están en el [procedimiento de evidencias](../docs/evidencias/final/datos/README.md).
