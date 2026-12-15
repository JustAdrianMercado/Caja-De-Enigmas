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

## Partida integrada sin red

El entorno `desafios` ejecuta la partida con los cuatro pulsadores, los LEDs,
el HC-SR04, la LDR y el SG90. Arranca en modo juego con dificultad normal:
5 rondas de Simón y dos objetivos de distancia con tolerancia de ±2 cm
durante 3 s por objetivo. La clase de luz todavía usa un umbral absoluto de
40 % durante 1 s. El umbral y la calibración ADC son provisionales.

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

1. Esperar el mensaje de diagnóstico preparado y pulsar inicio (GPIO17).
2. Repetir la secuencia con los tres pulsadores de colores. Probar un error
   para observar la repetición de la ronda y, luego, completar las cinco rondas.
3. Mantener la mano en el rango indicado. El LED verde señala que la lectura
   está dentro del rango. Luego, iluminar la LDR hasta superar el desafío de luz.
4. Comprobar por separado los mensajes de apertura y de partida completada,
   y verificar el movimiento del servo. Otra pulsación de inicio ordena
   cerrar y comienza una partida nueva, incluso si la anterior seguía en curso.
