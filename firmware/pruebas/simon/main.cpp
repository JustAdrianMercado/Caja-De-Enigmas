#include <Arduino.h>
#include <string.h>

#include "ConfiguracionHardware.h"
#include "ConsolaSerial.h"
#include "DesafioMemoria.h"

namespace {

constexpr unsigned long VelocidadSerial = 115200;

IndicadorLeds leds(PinLedRojo, PinLedAmarillo, PinLedVerde);
Pulsador rojo(PinPulsadorRojo);
Pulsador amarillo(PinPulsadorAmarillo);
Pulsador verde(PinPulsadorVerde);
DesafioMemoria desafio(leds, rojo, amarillo, verde);
ConsolaSerial consola;
uint8_t rondasNecesarias = 0;
bool hayJuegoEnCurso = false;

void mostrarAyuda() {
    Serial.println(F("Simon dice v2. Comandos: facil, normal, dificil, parar."));
}

void mostrarRonda() {
    Serial.printf("Ronda %u/%u. Observa los LEDs y responde al terminar.\n",
                  static_cast<unsigned>(desafio.rondasCompletadas() + 1),
                  static_cast<unsigned>(rondasNecesarias));
}

void mostrarResumen(const char* resultado) {
    Serial.printf("Resultado: %s. Errores: %u\n", resultado,
                  static_cast<unsigned>(desafio.errores()));
    MetricasDesafio metricas;
    desafio.escribirMetricas(metricas);
    for (size_t indice = 0; indice < metricas.cantidad(); ++indice) {
        const MetricaDesafio& metrica = metricas.en(indice);
        Serial.printf("%s=%lu\n", metrica.nombre, static_cast<unsigned long>(metrica.valor));
    }
}

void ejecutarComando(const char* comando) {
    if (strcmp(comando, "parar") == 0) {
        if (hayJuegoEnCurso) {
            desafio.detener();
            hayJuegoEnCurso = false;
            mostrarResumen("detenido");
        } else {
            Serial.println(F("No hay un juego en curso."));
        }
        return;
    }

    Dificultad dificultad;
    if (!ParametrosJuego::leerDificultad(comando, dificultad)) {
        mostrarAyuda();
        return;
    }
    const ParametrosJuego parametros = ParametrosJuego::armar(
        dificultad, DistanciaObjetivoPorDefectoCm, UmbralLuzPorDefectoPorcentaje);
    rondasNecesarias = parametros.longitudSecuencia;
    desafio.iniciar(parametros);
    hayJuegoEnCurso = true;
    Serial.printf("Dificultad: %s. Errores permitidos: %u\n", comando,
                  static_cast<unsigned>(parametros.erroresPermitidos));
    mostrarRonda();
}

void atenderJuego() {
    if (!hayJuegoEnCurso) {
        return;
    }
    const uint8_t rondasAnteriores = desafio.rondasCompletadas();
    const uint8_t erroresAnteriores = desafio.errores();
    desafio.actualizar();
    const ResultadoDesafio resultado = desafio.resultado();
    if (resultado != ResultadoDesafio::EnCurso) {
        mostrarResumen(resultado == ResultadoDesafio::Superado ? "superado" : "fallado");
        hayJuegoEnCurso = false;
        return;
    }
    if (desafio.errores() != erroresAnteriores) {
        Serial.printf("Errores: %u. Se repite la misma ronda.\n",
                      static_cast<unsigned>(desafio.errores()));
        mostrarRonda();
    } else if (desafio.rondasCompletadas() != rondasAnteriores) {
        mostrarRonda();
    }
}

}

void setup() {
    Serial.begin(VelocidadSerial);
    leds.iniciar();
    rojo.iniciar();
    amarillo.iniciar();
    verde.iniciar();
    mostrarAyuda();
}

void loop() {
    if (consola.leerComando()) {
        ejecutarComando(consola.comando());
    }
    atenderJuego();
}
