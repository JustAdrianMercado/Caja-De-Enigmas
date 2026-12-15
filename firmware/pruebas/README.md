# Diagnósticos del hardware y la partida

Cada entorno de diagnóstico se compila por separado y usa sus propios
`setup()` y `loop()`. El entorno `servo` compila solo `servo/main.cpp`.
Para ver el montaje y los resultados de P4, consultar la
[guía de montaje](../../docs/GUIA_MONTAJE.md) y el [informe](../../INFORME_P4.md).

## Preparación para un diagnóstico aislado

- Revisar la fuente externa regulada de **5 V**, su polaridad y el cableado antes
  de conectar el SG90. No alimentarlo desde GPIO ni desde 3V3.
- Compartir GND de la fuente del servo con GND del ESP32. Señal en GPIO18.
- Verificar las etiquetas, especificaciones y conexiones de la fuente y del servo;
  si no permiten confirmar la alimentación y la polaridad, no conectarlo todavía.
  Esta guía no presupone que haya un multímetro disponible.
- Hacer la primera prueba del servo sin carga y sin el brazo conectado a la
  cerradura. Mantener el mecanismo separado durante la exploración inicial.

## Compilar desde la raíz del repositorio

```powershell
pio run -d firmware/pruebas -e servo
pio run -d firmware/pruebas -e distancia -e luz
pio run -d firmware -e caja
```

Si `pio` no está en PATH, usar el ejecutable instalado, por ejemplo:

```powershell
& "$env:USERPROFILE/.platformio/penv/Scripts/platformio.exe" run -d firmware/pruebas -e servo
```

## Ejecutar posteriormente, con el montaje revisado

Los siguientes comandos **cargan firmware**: se dejan como instrucciones para
la prueba física futura; no se han ejecutado como parte de esta implementación.
Cerrar el monitor antes de cargar el otro diagnóstico. Si hay varios puertos,
especificar el del ESP32 mediante `--upload-port` y `--port`, respectivamente.

```powershell
pio run -d firmware/pruebas -e servo -t upload
pio device monitor -d firmware/pruebas -e servo
```

El monitor usa 115200 baudios y envía la línea al pulsar Enter. Cargar un
diagnóstico reemplaza el programa que esté en la placa; no combina ambos.

## Servo: exploración manual de ángulos

Al arrancar no se conecta el PWM ni se ordena movimiento. Con la instalación
revisada, escribir `iniciar` y Enter: activa PWM y solicita **90° como referencia
de prueba**, no como posición de apertura o cierre. La posición física anterior
es desconocida: este primer posicionamiento puede producir un movimiento amplio,
por eso se realiza sin carga y sin conexión a la cerradura.

| Comando | Acción |
|---|---|
| `iniciar` | Activar PWM y solicitar 90°; repetirlo mientras está activo no mueve nada. |
| `+` / `-` | Aumentar o reducir un grado. |
| Un entero, por ejemplo `92` | Solicitar ese ángulo si difiere como máximo 5° del anterior. |
| `estado` | Mostrar si el PWM está activo y el último ángulo solicitado. |
| `ayuda` | Recordar comandos. |

Empezar con `+` y `-`, observando cada movimiento. El programa rechaza órdenes
separadas por menos de 300 ms, entradas inválidas y ángulos fuera de **45°–135°**.
Esa ventana limita la exploración inicial; no representa los topes físicos
verificados ni define ángulos definitivos para la cerradura. No intentar forzar
los topes; interrumpir la alimentación si se observa atasco o esfuerzo mecánico.

Se utiliza el mismo mapeo predeterminado de pulsos de ESP32Servo que utiliza
`CerraduraServo`. El ángulo mostrado es el solicitado, no una medición del eje.
No hay barridos, movimientos repetitivos ni desconexión inmediata del PWM.
Mientras está activo, el servo sigue recibiendo PWM.

Anotar ángulos candidatos y observaciones. La calibración definitiva requiere
revisar después la geometría del pestillo y comprobar que el cierre pueda
sostenerse sin depender del servo energizado. Si hace falta explorar fuera de
la ventana inicial, revisar antes el servo concreto y su recorrido admisible.

## P4: diagnósticos de distancia y luz

Los entornos `distancia` y `luz` funcionan por separado y muestran datos por
Serial a 115200 baudios.

- **Distancia.** Alimentar el HC-SR04 a 5 V con GND común. Conectar TRIG a GPIO23
  y ECHO a GPIO19 mediante el [divisor del montaje P4](../../docs/diagramas/circuito-ultrasonico.svg).
  Comparar las lecturas con una regla a 10, 20 y 30 cm. Comprobar
  también los avisos de falta de eco y de distancia fuera de 2–400 cm.
- **Luz.** Conectar el punto medio del divisor de LDR y 10 kΩ a GPIO34. El
  diagnóstico muestra el promedio de ocho lecturas ADC sin convertir a voltios,
  el porcentaje y, al arrancar, la calibración provisional de 0 para oscuridad
  y 4095 para luz intensa. Este ajuste supone que la lectura sube con la luz
  (LDR hacia 3,3 V y resistencia hacia GND). Registrar las lecturas con la LDR
  tapada, con luz ambiente y con una linterna. Después pasar los valores medidos
  de oscuridad y luz intensa a `configurarCalibracion()`, en ese orden, aunque
  el ADC disminuya al iluminar.

## Simón dice v2 sin red

El entorno `simon` usa únicamente los tres LEDs y sus tres pulsadores. Desde la
raíz del repositorio, compilar y, para la prueba con el ESP32 conectado, cargar
el banco y abrir el monitor a 115200 baudios.

```powershell
pio run -d firmware/pruebas -e simon
pio run -d firmware/pruebas -e simon -t upload
pio device monitor -d firmware/pruebas -e simon
```

| Comando Serial | Acción |
|---|---|
| `facil` | Inicia 3 rondas, con 800 ms por color y hasta 3 errores tolerados. |
| `normal` | Inicia 5 rondas, con 500 ms por color y hasta 2 errores tolerados. |
| `dificil` | Inicia 7 rondas, con 300 ms por color y hasta 1 error tolerado. |
| `parar` | Detiene el juego, apaga los LEDs y muestra las métricas acumuladas. |

Enviar el comando con Enter. Observar los LEDs, soltar los tres pulsadores y
repetir la ronda cuando se apague el último LED. Cada ronda superada agrega un
color. Un error tolerado vuelve a mostrar esa misma ronda. Serial informa la
ronda, el resultado, los errores y las métricas, sin imprimir los colores.
El tiempo de respuesta se mide hasta la primera pulsación estable si es
correcta. Las demás pulsaciones correctas cuentan como aciertos.

El banco nativo usa las clases reales del desafío, los pulsadores y los LEDs,
con entradas y reloj simulados. Para ejecutarlo desde la raíz con GCC en Linux
o Ubuntu por WSL:

```bash
salida_simon=$(mktemp -d)
g++ -std=c++11 -Wall -Wextra -Werror -I firmware/pruebas/simon/nativas \
    -I firmware/include firmware/pruebas/simon/nativas/test_simon.cpp \
    firmware/src/DesafioMemoria.cpp firmware/src/Pulsador.cpp \
    firmware/src/IndicadorLeds.cpp firmware/src/ParametrosJuego.cpp \
    -o "$salida_simon/test-simon"
"$salida_simon/test-simon"
```

## Light Reflex v2 sin red

El entorno `reflex` usa los tres LEDs y la LDR. Desde la raíz del repositorio,
compilar, cargar el banco y abrir el monitor a 115200 baudios.

```powershell
pio run -d firmware/pruebas -e reflex
pio run -d firmware/pruebas -e reflex -t upload
pio device monitor -d firmware/pruebas -e reflex
```

| Comando Serial | Acción |
|---|---|
| `facil` | Inicia un juego de 3 aciertos, con ventana de 3000 ms y 3 errores tolerados. |
| `normal` | Inicia un juego de 5 aciertos, con ventana de 2000 ms y 2 errores tolerados. |
| `dificil` | Inicia un juego de 7 aciertos, con ventana de 1000 ms y 1 error tolerado. |
| `parar` | Detiene el juego, apaga los LEDs y muestra las métricas acumuladas. |

Enviar el comando con Enter y la linterna apartada de la LDR. El LED rojo
indica una espera aleatoria de 1500 a 4000 ms. Iluminar solo al ver el verde.
Una lectura que alcanza el umbral antes del verde es una anticipación. Si
al vencer la ventana todavía falta una reacción válida, se registra una
tardía. El amarillo de resultado dura 500 ms, también en el ciclo que
decide si el desafío se supera o se pierde.

En normal y difícil se sortea un **50 % de probabilidad por ciclo** para
mostrar un engaño amarillo de 200 ms durante la espera. Se programa con
al menos 200 ms de rojo antes y después. Si un retraso del bucle impide
mostrarlo con ese margen final, se omite. Responder al engaño cuenta como
anticipación. La ventana de reacción empieza con el verde real.

La base se mide al empezar cada ciclo y permanece fija. El umbral efectivo
es la base más el incremento configurado en puntos porcentuales. Después
del resultado, los LEDs quedan apagados hasta que la luz permanece durante
200 ms en la base anterior más, como máximo, la mitad del incremento.
Una lectura por encima del límite o un hueco de muestreo mayor a 200 ms
reinicia esa espera. Solo después se mide la base del siguiente ciclo.

El monitor muestra la base, la lectura actual y el umbral efectivo sin
indicar cuándo aparecerá el verde. Si la suma supera el 100 %, se informa
que el umbral es inalcanzable y se conserva el valor para poder calibrar.
El banco usa 40 puntos de incremento, el valor provisional del firmware.
Para medir con ese valor, la base debe ser de 60 % o menos y la linterna
debe alcanzar el umbral efectivo. Al terminar o parar se imprimen el
resultado, los errores y las seis métricas del desafío.

Para ejecutar las pruebas con el ADC, el reloj y el azar simulados, usar GCC
desde la raíz del repositorio en Linux o Ubuntu por WSL.

```bash
salida_reflex=$(mktemp -d)
g++ -std=c++11 -Wall -Wextra -Werror -I firmware/pruebas/reflex/nativas \
    -I firmware/include firmware/pruebas/reflex/nativas/test_reflex.cpp \
    firmware/src/DesafioLuz.cpp firmware/src/SensorLuz.cpp \
    firmware/src/IndicadorLeds.cpp firmware/src/ParametrosJuego.cpp \
    -o "$salida_reflex/test-reflex"
"$salida_reflex/test-reflex"
```

## Partida integrada sin red

El entorno `desafios` usa los tres desafíos reales, `PartidaEnigmas` v3 y
el mismo generador aleatorio del firmware principal. Sortea el orden al
iniciar cada partida y aplica el límite global de 180 s. Arranca en modo
juego y dificultad normal. Funciona con los cuatro pulsadores, los LEDs,
el HC-SR04, la LDR y el SG90, sin red.

Desde la raíz del repositorio, compilar y, durante el montaje, cargar y abrir
el monitor a 115200 baudios:

```powershell
pio run -d firmware/pruebas -e desafios
pio run -d firmware/pruebas -e desafios -t upload
pio device monitor -d firmware/pruebas -e desafios
```

`CerraduraServo::iniciar()` activa el PWM y ordena cerrar al arrancar. Para la
primera prueba, revisar la alimentación de 5 V y el GND común, y dejar el
SG90 sin carga ni acoplado al pestillo hasta calibrar su recorrido.

| Comando Serial | Acción |
|---|---|
| `facil`, `normal`, `dificil` | Selecciona la dificultad de la próxima partida. |
| `iniciar` | Inicia o reinicia la partida, igual que el pulsador de GPIO17. |
| `estado` | Muestra estado, modo, desafío activo, dificultades, tiempo y errores del desafío activo. |
| `manual`, `juego` | Cambia el modo. Pasar a manual abandona una partida activa y apaga sus LEDs. |
| `abrir`, `cerrar` | Acciona el servo en modo manual. |

Durante la partida se informa el estado cada segundo y al cambiar de
desafío. El evento `partida_iniciada` muestra el orden sorteado y los
eventos `desafio_superado` y `desafio_fallado` muestran etapa, errores y
métricas. `partida_resuelta` indica que se completaron los tres desafíos
y se ordenó abrir. `partida_perdida` informa si venció el tiempo o se
superó el límite de errores. Las líneas `Evento:` contienen el JSON de
`EventoJson` que usa el firmware para MQTT, con un `seq` local que empieza
en 1 al arrancar el banco.

Para probar cada etapa, seguir el desafío activo que informa Serial. En
Simón, reproducir la secuencia de la ronda. En distancia, mantener la mano
en el rango marcado por el LED verde. En Light Reflex, iluminar la LDR al
aparecer el verde y retirar la luz hasta que vuelva el rojo. El incremento
de luz y la calibración ADC conservan sus valores provisionales.

### Validación integrada en PC

Después de compilar el entorno `desafios` para que esté disponible la
dependencia ArduinoJson, ejecutar desde la raíz con GCC y Python 3 en Linux
o Ubuntu por WSL:

```bash
python3 -B firmware/pruebas/desafios/nativas/validar_banco.py
```

La prueba ejecuta el `setup()` y el `loop()` reales del banco, simulando
GPIO, eco, ADC, servo, reloj, azar y puerto serie. Recorre las seis
permutaciones, reparte las victorias entre las tres dificultades y prueba
las pérdidas y los cambios de modo. Valida el JSON emitido con las
funciones reales de almacenamiento, aportando localmente los campos que
normalmente añade la regla MQTT.

### Pendiente de coordinación: errores al vencer el tiempo

La simulación en fácil completa distancia, comete un error tolerado en
memoria y agota los 180 s. El estado del banco muestra un error activo,
pero `partida_perdida` informa cero. Al construir el resumen, el código de
almacenamiento calcula 100 puntos; con el error incluido serían 90.

El cambio mínimo para Adrián está en `PartidaEnigmas::actualizar()`.
En la rama `seAcaboElTiempo(ahoraMs)`, llamar a
`sumarErrores(desafioEnCurso().errores())` inmediatamente antes de
`perderPartida(MotivoPerdida::Tiempo, ahoraMs)`. El acumulado ya contiene
los intentos terminados, y `errores()` devuelve los del intento actual.
La ruta sigue emitiendo `partida_perdida` con motivo `tiempo`, sin generar
un `desafio_fallado` adicional.
