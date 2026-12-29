# Mediciones de red, alerta y estabilidad (Proyecto Final)

Responsable: Adrián Mercado ([plan pf-02](../../../planificacion/pf-02-adrian-firmware-red.md#iteración-2--mié-9-integración-y-mediciones)). La alerta de vigilancia se mide con Santiago.

Condiciones de la consigna (§2.2):
- cada tiempo se mide **al menos 10 veces**, y se informan la **media y el máximo**;
- siempre con la **caja física**, nunca con un Thing simulado;
- lo que no se midió se declara **"No verificado"**.

Los logs completos del monitor serie se guardan en esta carpeta, con el nombre de cada prueba. **Antes de subirlos, reemplazar el código de vinculación por `****`**, como en la P4: el repositorio es público.

## Preparación

1. Cargar el firmware 0.5.1 (`pio run -e caja -t upload`).
2. Abrir el monitor con la hora de la PC en cada línea, y guardar el log:

   ```powershell
   cd firmware
   pio device monitor -f time -f log2file
   ```

   `log2file` deja el archivo `platformio-device-monitor-*.log` en `firmware/`. Al terminar cada prueba, moverlo a esta carpeta con el nombre de la tabla (por ejemplo, `red-configuracion.log`).
3. Las marcas `a los N ms` del firmware usan `millis()` de la placa. En las pruebas que no reinician la placa, los tiempos se restan con esas marcas. En las que sí la reinician, se usa la hora de la PC de cada línea.

Mensajes del firmware que marcan cada momento:

| Momento | Línea del monitor |
|---|---|
| Portal abierto | `WiFi: portal abierto en la red caja-enigmas-01 (...) durante 180 s, a los N ms.` |
| El usuario aprieta Guardar | `WiFi: se guardo una red en el portal a los N ms; probando la conexion.` |
| WiFi conectado | `WiFi: conectada a <red>. IP: <ip> a los N ms.` |
| Empieza a conectar con AWS | `AWS IoT: iniciando conexion TLS mutua y MQTT.` |
| AWS conectado | `AWS IoT: conectado; Shadow suscrito y documento solicitado a los N ms.` |
| Red perdida | `WiFi: conexion perdida a los N ms. Reintento cada 15 s, sin abrir el portal.` |
| Contraseña guardada que no conecta | `WiFi: la red guardada no conecto (contrasena cambiada o red caida).` |

## 1. Configuración en una red nueva (×10)

**Qué se mide:** el tiempo **del sistema**, desde que se aprieta Guardar en el portal hasta que la caja está conectada a AWS. El tiempo de la persona (conectarse al AP y escribir la contraseña) se anota aparte, porque depende de quién configura.

**Procedimiento, en cada repetición:**
1. Abrir el portal manteniendo el pulsador de inicio 3 s al encender.
2. Conectar el celular a `caja-enigmas-01`, elegir la red (alternar entre el router y el hotspot del celular, para que la red sea "nueva" en cada corrida) y apretar Guardar.
3. Anotar las marcas de "se guardo una red" y de "AWS IoT: conectado".

| # | Red | Portal abierto (ms) | Guardar (ms) | WiFi conectado (ms) | AWS conectado (ms) | Guardar → AWS (s) | Portal → AWS (s) |
|---|---|---|---|---|---|---|---|
| 1 | | | | | | | |
| 2 | | | | | | | |
| 3 | | | | | | | |
| 4 | | | | | | | |
| 5 | | | | | | | |
| 6 | | | | | | | |
| 7 | | | | | | | |
| 8 | | | | | | | |
| 9 | | | | | | | |
| 10 | | | | | | | |
| **Media** | | | | | | | |
| **Máximo** | | | | | | | |

## 2. Credenciales incorrectas y red no disponible

Prueban el comportamiento, no un tiempo. Basta una corrida de cada caso, con el log como evidencia.

| Caso | Qué hacer | Qué se espera (contrato §11) | Resultado | Log |
|---|---|---|---|---|
| Contraseña incorrecta en el portal | Guardar la red con una contraseña errónea. | No conecta, el portal **sigue abierto** y se puede corregir. El juego sigue funcionando. | | |
| Red guardada que ya no existe | Apagar el router y reiniciar la caja. | Prueba 20 s, abre el portal 180 s y alterna. El juego funciona sin red, y los eventos quedan en la cola. | | |
| Red caída con la caja conectada | Apagar el router 2 min durante una partida y volver a encenderlo. | Reintenta cada 15 s **sin abrir el portal**. Al volver, se reconecta sola y publica los eventos en cola, con los `seq` sin huecos. | | |
| WiFi sin Internet durante una partida | Quitar el cable de Internet del router (o los datos móviles del hotspot) sin apagar el WiFi, y seguir jugando 2 min. | El monitor repite `AWS IoT: iniciando conexion...` y el juego **no se detiene** mientras tanto: los LEDs y los pulsadores responden. Al volver Internet, se reconecta sola y publica la cola. | | |
| Páginas del portal que no se usan | Con el portal abierto y el celular en `caja-enigmas-01`, entrar a `192.168.4.1/update`, `/info`, `/restart` y `/erase`. | Las cuatro responden "Pagina no disponible" (404). La caja no se reinicia y conserva la red guardada. | | |

## 3. Reapertura del portal (×10)

**Qué se mide:** desde que se enciende la caja con el pulsador de inicio apretado hasta que aparece el AP, es decir, la línea "portal abierto". Además se comprueba que la red anterior se conserva si no se guarda otra.

| # | Encendido (hora PC) | Portal abierto (hora PC) | Encendido → portal (s) | ¿Conservó la red anterior al vencer? |
|---|---|---|---|---|
| 1 | | | | |
| 2 | | | | |
| 3 | | | | |
| 4 | | | | |
| 5 | | | | |
| 6 | | | | |
| 7 | | | | |
| 8 | | | | |
| 9 | | | | |
| 10 | | | | |
| **Media** | | | | |
| **Máximo** | | | | |

## 4. Alerta de vigilancia (×10, con Santiago)

**Preparación (consola, a mano):** bajar `MINUTOS_SIN_REPORTE` de la Lambda `caja-enigmas-vigilancia` a `2`, y el período de la regla de EventBridge `caja-enigmas-vigilancia-cada-5-min` a 1 minuto. **Al terminar, volver a `15` y a 5 minutos**, y anotarlo abajo.

**Procedimiento, en cada repetición:** desconectar la caja (apagar el router o la placa), esperar a que aparezca la alerta y volver a conectarla hasta que llegue una lectura nueva. La vigilancia no repite la alerta de una caja ya avisada: sin una lectura nueva, la repetición siguiente no genera alerta.

**Qué se mide:** en el ítem de alerta de `CajaEnigmasHistorico`, la diferencia entre `ultimaLectura` (la última lectura de la caja) y la hora en que se guardó la alerta. Se espera que quede entre el umbral y el umbral más el período (2 a 3 min con los valores de la prueba).

| # | `ultimaLectura` (UTC) | Alerta guardada (UTC) | Diferencia (min) | ¿Dentro de umbral + período? |
|---|---|---|---|---|
| 1 | | | | |
| 2 | | | | |
| 3 | | | | |
| 4 | | | | |
| 5 | | | | |
| 6 | | | | |
| 7 | | | | |
| 8 | | | | |
| 9 | | | | |
| 10 | | | | |
| **Media** | | | | |
| **Máximo** | | | | |

- Valores restaurados: `MINUTOS_SIN_REPORTE` = ___ y período = ___ min, a las ___ por ___.
- Evidencias: exportación de los ítems de alerta (`alertas-vigilancia.json`) y logs de CloudWatch de la vigilancia.

## 5. Estabilidad prolongada (≥ 30 min, con los cuatro)

**Qué se verifica:** el sistema completo funciona sin reinicios ni bloqueos, y los datos del periodo se ven en los reportes.

| Dato | Valor |
|---|---|
| Inicio y fin (hora local) | |
| Duración (min) | |
| Reinicios de la placa (líneas `Caja de los Enigmas - SIS-234 - firmware` en el log) | |
| Partidas jugadas (resueltas / perdidas) | |
| Eventos publicados (primer y último `seq`) | |
| Eventos en DynamoDB con esos `seq` (lo cruza Mateo) | |
| Huecos de `seq` y su causa | |
| ¿Se ven las partidas del periodo en los reportes? (Lucía) | |

Evidencias: `estabilidad.log` (monitor serie completo) y la captura del panel con el filtro de ese periodo.
