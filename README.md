# Caja de los Enigmas — SIS-234, Proyecto Final

Objeto inteligente con ESP32 integrado con **Alexa** mediante **AWS IoT Core** (Device Shadow), **AWS Lambda** (Python) y **DynamoDB**: *Escape Room IoT: La Caja de los Enigmas*.

**Integrantes:** Santiago Torres · Adrián Mercado · Mateo Rojas · Lucía Escobar

## Proyecto Final (entrega del 07/01/2027)

El Proyecto Final ([consigna](docs/consigna/Proyecto_final.md)) completa el sistema de la P4 según la [propuesta *Escape Room IoT 2.0*](docs/planificacion/pf-00-resumen.md#evaluación-de-la-propuesta-de-santiago):
- **tres juegos nuevos en el ESP32:** Simón dice incremental, precisión de distancia y Light Reflex, en un **orden aleatorio** en cada partida;
- **jugadores elegidos por Alexa, con score, récords y ranking**, calculados en la Nube;
- **WiFi configurable** con un portal cautivo (WiFiManager);
- **reportes con los datos reales** de DynamoDB, servidos por una API Lambda de solo lectura a un panel web.

El plan y el reparto están en la [planificación del Proyecto Final](docs/planificacion/pf-00-resumen.md).

| Entregable (consigna, §5) | Dónde está |
|---|---|
| Informe técnico en Markdown | `INFORME_FINAL.md` (en preparación) |
| Código del objeto inteligente | [firmware/](firmware/) |
| Backend de la skill | [lambda/](lambda/README.md) |
| Procesamiento, almacenamiento y score | [lambda-almacenamiento/](lambda-almacenamiento/README.md) |
| Lógica de negocio en la Nube | [lambda-vigilancia/](lambda-vigilancia/README.md) |
| Acceso a los datos de los reportes | `lambda-reportes/` (en preparación) |
| Reportes y dashboards | `reportes/` (en preparación) |
| Configuraciones exportadas | [config/alexa/](config/alexa/) y [config/aws/](config/aws/) |
| Plantillas de configuración del objeto, sin secretos | [ConfiguracionAws.ejemplo.h](firmware/include/ConfiguracionAws.ejemplo.h) |
| Anexos: diagramas, fotos y evidencias | [docs/diagramas/](docs/diagramas/) y [docs/evidencias/final/](docs/evidencias/final/) |

## Prácticas anteriores

- **Práctica 3** (10/11/2026): cerradura por voz con Alexa y Device Shadow. [INFORME.md](INFORME.md).
- **Práctica 4** (24/11/2026): juego de tres desafíos en el Edge, histórico en DynamoDB y vigilancia en la Nube. [INFORME_P4.md](INFORME_P4.md) y [consigna](docs/consigna/Práctica_4.md).

| Entregable de la P4 (consigna, §6) | Dónde está |
|---|---|
| Informe técnico en Markdown | [INFORME_P4.md](INFORME_P4.md) |
| Código del objeto inteligente | [firmware/](firmware/) |
| Backend de la skill | [lambda/](lambda/README.md) |
| Procesamiento y almacenamiento | [lambda-almacenamiento/](lambda-almacenamiento/README.md) |
| Lógica de negocio en la Nube | [lambda-vigilancia/](lambda-vigilancia/README.md) |
| Modelo de interacción de la skill | [config/alexa/modelo-interaccion.es-US.json](config/alexa/modelo-interaccion.es-US.json) |
| Política de AWS IoT | [config/aws/politica-iot.json](config/aws/politica-iot.json) |
| Reglas de AWS IoT (SQL y acciones) | [config/aws/reglas/](config/aws/reglas/) y [permiso de invocación](config/aws/permiso-invocacion-almacenamiento.json) |
| Políticas de los roles IAM | [skill](config/aws/politica-rol-lambda.json), [almacenamiento](config/aws/politica-rol-almacenamiento.json) y [vigilancia](config/aws/politica-rol-vigilancia.json) |
| Regla programada de EventBridge | [config/aws/regla-vigilancia.json](config/aws/regla-vigilancia.json) |
| Tablas de DynamoDB | [vinculaciones](config/aws/tabla-vinculaciones.json) e [histórico](config/aws/tabla-historico.json) |
| Plantilla de configuración del objeto, sin secretos | [ConfiguracionAws.ejemplo.h](firmware/include/ConfiguracionAws.ejemplo.h). El WiFi se configura en el portal cautivo (ver [Firmware](#firmware)). |
| Mockups de reportes | [docs/mockups/](docs/mockups/README.md) |
| Anexos: diagramas, fotos y evidencias | [docs/diagramas/](docs/diagramas/), [docs/evidencias/p4/](docs/evidencias/p4/) y la [hoja de pruebas en PDF](docs/evidencias/p4/pruebas/Hoja_Pruebas_P4_Caja_Enigmas.pdf) |

## Estructura

```text
firmware/                Objeto inteligente (PlatformIO, C++ / Arduino)
lambda/                  Backend de la skill (Python 3.12)
lambda-almacenamiento/   Validación, guardado del histórico y score de las partidas
lambda-vigilancia/       Detección de cajas sin reportar
lambda-reportes/         API de solo lectura para los reportes (Proyecto Final)
reportes/                Panel web de reportes (Proyecto Final)
config/alexa/            Modelo de interacción exportado
config/aws/              Política de IoT, reglas, roles IAM, regla programada y tablas
docs/                    Contratos, planificación, consignas, diagramas, mockups y evidencias
INFORME.md               Informe técnico de la P3
INFORME_P4.md            Informe técnico de la P4
```

- [Índice de documentación](docs/README.md).
- [Backend de Alexa](lambda/README.md).
- [Contratos entre componentes](docs/contratos.md): Shadow, temas MQTT, vinculación, tablas, intents y pines.
- [Planificación del Proyecto Final](docs/planificacion/pf-00-resumen.md).
- [Consigna del Proyecto Final](docs/consigna/Proyecto_final.md).

## Firmware

Requisitos: PlatformIO (extensión de VS Code o `pio` en la terminal).

1. Crear la configuración local de AWS, que Git ignora:

   ```powershell
   Copy-Item firmware/include/ConfiguracionAws.ejemplo.h firmware/include/ConfiguracionAws.h
   ```

2. Completar el endpoint de AWS IoT, el nombre del Thing y los tres certificados. Las instrucciones están en el archivo.
3. Compilar, cargar y abrir el monitor desde `firmware/`:

   ```powershell
   cd firmware
   pio run -e caja
   pio run -e caja -t upload --upload-port COMx
   pio device monitor
   ```

4. Configurar el WiFi en el portal cautivo (RF16):
   - La primera vez, o si la red guardada no conecta en 20 s, la caja abre la red WiFi `caja-enigmas-NN` (el nombre del Thing). Mientras el portal está activo, el LED amarillo destella una vez por segundo.
   - Conectarse a esa red desde el celular, elegir la red de 2.4 GHz y escribir la contraseña. El portal también muestra el código de vinculación para Alexa. Se cierra solo tras 180 s sin visitas.
   - La caja guarda la red en su memoria y se reconecta sola en cada arranque. Para cambiarla, encender la caja con el **pulsador de inicio apretado 3 s**, o escribir `portal` en el monitor serie.

Sin la copia local de AWS, el proyecto compila con la plantilla vacía y no intenta conectarse a AWS.

Pruebas en la PC de la lógica del objeto (Shadow, partida, eventos, cola y parámetros), sin placa. Requieren `g++` en el PATH (por ejemplo, MinGW):

```powershell
cd firmware
pio test -e pruebas
```

## Seguridad

- Los certificados y la clave privada del Thing **no se versionan**: viven en `firmware/include/ConfiguracionAws.h` o en `certificados-privados/`, ambos excluidos por `.gitignore`. La contraseña del WiFi tampoco: se escribe en el portal cautivo y queda solo en la memoria del ESP32.
- No se usan access keys de AWS en ningún componente. La Lambda obtiene sus permisos de su rol IAM y el ESP32 se autentica con su certificado X.509.
- Antes de cada push, revisar `git status` para comprobar que no aparezca ningún secreto.
