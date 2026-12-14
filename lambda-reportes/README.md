# API de reportes del Proyecto Final

La función `caja-enigmas-reportes` usa Python 3.12 y el handler
`lambda_function.lambda_handler`. Solo ejecuta consultas de lectura. El panel
consume el JSON y actualiza su vista cada 60 segundos.

## Solicitud

```http
GET /?thing=caja-enigmas-01&desde=2026-12-09T08:00&hasta=2026-12-09T20:00
```

`thing`, `desde` y `hasta` son obligatorios. Las fechas expresan hora local de
La Paz sin sufijo de zona. Pueden incluir segundos y hasta tres cifras
decimales. La Lambda los convierte a UTC y usa extremos inclusivos.
`dificultad` y `jugador` son filtros opcionales. El jugador utiliza el
identificador normalizado del contrato. Las solicitudes inválidas responden
400, un método distinto de GET responde 405 y un fallo de consulta responde 500.

## Respuesta

| Clave | Contenido |
|---|---|
| `filtros` | Caja, fechas en UTC, dificultad y jugador aplicados. |
| `rendimientoGeneral` | `partidas`, `jugadores`, `ganadas`, `perdidas`, `tasaVictoriaPorcentaje`, `tiempoMedioVictoriaMs`, `porDificultad` y `eventosPorOrigen`. |
| `ranking` | Objeto con `facil`, `normal` y `dificil`. Cada lista contiene una partida por jugador con `puesto`, `idPartida`, `jugador`, `dificultad`, `resultado`, `score`, `tsFin` y `duracionMs`. |
| `progreso` | `porEtapa` indica cuántas partidas terminaron cada etapa y qué porcentaje representan. `porDesafio` incluye `intentadas`, `completadas`, `tasaExitoPorcentaje`, `tiempoMedioMs`, `metricasPromedio` y el mismo desglose por etapa. |
| `evolucionIndividual` | Con `jugador`, lista de partidas en orden cronológico, `record` del período y `porDesafio`. Sin el filtro, valor `null`. |
| `alertas` | Alertas recientes de todas las cajas dentro del período, con caja, fecha, última lectura y minutos sin reportar cuando están disponibles. |

La cohorte es la de partidas terminadas entre `desde` y `hasta`. El porcentaje
de victoria usa ganadas ÷ partidas terminadas. Para etapas, el denominador
también son partidas terminadas. Para un desafío, son las partidas en las que
se conoce que el jugador alcanzó ese desafío. La media de tiempo usa las
duraciones registradas de desafíos completados. Las métricas se promedian
cuando están disponibles. Cada etapa usa su último evento de éxito o, si
carece de uno, el último evento de fallo. Sin muestras, un porcentaje,
récord o promedio se devuelve como
`null`. El ranking ordena por score descendente, duración ascendente y
fecha ascendente, con una fila por jugador y dificultad.

Las consultas P1/P2 seleccionan la cohorte por caja y fecha o jugador y fecha.
Con dificultad explícita, P3 consulta el índice de score para el ranking
respetando la cohorte seleccionada. El histórico usa el patrón 1 para recoger
eventos de esas partidas y el patrón 6 para alertas de todas las cajas.
Las consultas recorren todas las páginas. Los eventos por origen se cuentan solo
en el intervalo solicitado. Si se filtra por dificultad o jugador, se cuentan
solo los eventos atribuibles a una partida de la cohorte. Las pistas y
los movimientos sin `idPartida` permanecen en el total sin esos filtros.

## Despliegue en la consola de AWS

Generar el ZIP desde la raíz del repositorio.

```powershell
python lambda-reportes/preparar_paquete.py
```

El archivo queda en `lambda-reportes/dist/caja-enigmas-reportes.zip` con el
handler en la raíz. Python 3.12 de Lambda proporciona Boto3.

1. En **IAM → Roles**, preparar `caja-enigmas-reportes-rol` con **Lambda** como
   servicio de confianza. Sustituir `<ID_CUENTA>` en la
   [plantilla de permisos](../config/aws/politica-rol-reportes.ejemplo.json) y
   agregarla como política en línea. El rol concede `Query` a la tabla histórica
   y los índices consultados, y la escritura de logs se limita a esta función.
2. En **Lambda → Event Functions → Create Event Function**, crear
   `caja-enigmas-reportes` en **us-east-1**, con **Python 3.12** y el rol
   anterior. En **Code → Upload from → .zip file**, cargar el ZIP. Comprobar
   que **Runtime settings → Handler** sea `lambda_function.lambda_handler`.
3. En **Configuration → Environment variables**, fijar estos valores.

   | Variable | Valor |
   |---|---|
   | `TABLA_PARTIDAS` | `CajaEnigmasPartidasV2` |
   | `TABLA_HISTORICO` | `CajaEnigmasHistorico` |
   | `ORIGEN_PANEL` | Origen del panel. Se registra para el contrato. CORS se aplica en la Function URL. |

4. En **Configuration → Concurrency**, configurar concurrencia reservada
   baja. Para la demo, usar 2 si la cuota disponible lo permite.
5. En **Configuration → Function URL**, aplicar la
   [plantilla de URL](../config/aws/funcion-url-reportes.ejemplo.json).
   `<ORIGEN_PANEL>` es el protocolo y el host del panel, sin la ruta del
   repositorio. Habilitar `GET` y dejar desactivado el envío de credenciales.
   AWS genera la dirección al guardar. El modo `NONE` permite invocar la URL
   sin autenticación. CORS controla qué orígenes pueden leer la respuesta
   desde el navegador. La API expone identificadores de juego y métricas, sin
   credenciales, códigos de vinculación ni identificadores de cuentas de Alexa.
6. Copiar la dirección generada en `apiUrl` de [config.js](../reportes/config.js),
   con `esEjemplo: false`. Exportar lo aplicado como
   `config/aws/politica-rol-reportes.json` y `config/aws/funcion-url-reportes.json`.

### Prueba con DynamoDB

Para la primera prueba de integración se pueden usar los dos registros de
ensayo ya guardados en DynamoDB. En el panel, consultar
`caja-enigmas-99` del **9 de diciembre de 2026, 19:20 a 19:21** (hora de
La Paz), sin filtros opcionales. El resultado esperado es **2 partidas,
1 jugador y 50 % de victorias**. El ranking debe mostrar 563 puntos en
normal y 160 en difícil. Estos registros corresponden al ensayo sintético
documentado en las [evidencias de almacenamiento](../docs/evidencias/final/datos/README.md#partidas-sintéticas-durante-la-demo).

#### Partidas de la caja física

En DynamoDB, abrir `CajaEnigmasPartidasV2` y consultar el índice
`partidas-por-caja-fecha` para la caja física usada en la sesión. Si todavía no
hay una partida de esa sesión, terminar una con el prototipo y buscar el
resumen guardado. Usar `tsFin` para elegir el intervalo. DynamoDB registra
`tsFin` en UTC y el panel recibe hora de La Paz (UTC−4).

Abrir el panel, aplicar la caja y el intervalo, y comparar **Partidas
terminadas** con el número de filas de la consulta. Contrastar también el
resultado, puntaje y dificultad de una partida. Usar `tsGuardado` si se mide
el tiempo desde el guardado hasta que aparece en el panel.

[Contrato de la API](../docs/contratos.md#61-api-de-reportes-nueva) ·
[Configuración de Function URL](https://docs.aws.amazon.com/lambda/latest/dg/urls-configuration.html) ·
[Formato HTTP v2.0](https://docs.aws.amazon.com/lambda/latest/dg/urls-invocation.html)

## Pruebas locales

Desde `lambda-reportes/`:

```powershell
python -m unittest discover -s tests -v
```

Las pruebas inyectan tablas simuladas. La prueba de la Function URL con datos
reales se realiza después del despliegue.
