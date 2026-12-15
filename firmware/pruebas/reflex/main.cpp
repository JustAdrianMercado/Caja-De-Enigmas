#include <Arduino.h>
#include <string.h>

#include "ConfiguracionHardware.h"
#include "ConsolaSerial.h"
#include "DesafioLuz.h"

namespace {

constexpr unsigned long VelocidadSerial = 115200;
constexpr uint32_t IntervaloReporteMs = 500;
constexpr uint16_t LuzMaximaPorcentaje = 100;

IndicadorLeds leds(PinLedRojo, PinLedAmarillo, PinLedVerde);
SensorLuz sensor(PinLdr);
DesafioLuz desafio(sensor, leds);
ConsolaSerial consola;
bool hayJuegoEnCurso = false;
uint32_t ultimoReporteMs = 0;

void mostrarAyuda() {
    Serial.println(F("Light Reflex v2. Comandos: facil, normal, dificil, parar."));
}

void mostrarLecturas() {
    const uint16_t umbralEfectivo = desafio.umbralEfectivoPorcentaje();
    Serial.printf("Base: %u %% | Luz: %u %% | Umbral efectivo: %u %%",
                  static_cast<unsigned>(desafio.luzBasePorcentaje()),
                  static_cast<unsigned>(sensor.luzPorcentaje()),
                  static_cast<unsigned>(umbralEfectivo));
    if (umbralEfectivo > LuzMaximaPorcentaje) {
        Serial.print(F(" (inalcanzable: supera el 100 %)"));
    }
    Serial.println();
    ultimoReporteMs = millis();
}

void mostrarResumen(const char* resultado) {
    Serial.printf("Resultado: %s. Errores: %u\n", resultado,
                  static_cast<unsigned>(desafio.errores()));
    mostrarLecturas();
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
    desafio.iniciar(parametros);
    hayJuegoEnCurso = true;
    Serial.printf("Dificultad: %s. Aciertos necesarios: %u. Errores permitidos: %u\n",
                  comando, static_cast<unsigned>(parametros.aciertosLuz),
                  static_cast<unsigned>(parametros.erroresPermitidos));
    mostrarLecturas();
}

void atenderJuego() {
    if (!hayJuegoEnCurso) {
        return;
    }
    const uint8_t aciertosAnteriores = desafio.aciertos();
    const uint8_t erroresAnteriores = desafio.errores();
    desafio.actualizar();
    const ResultadoDesafio resultado = desafio.resultado();
    if (resultado != ResultadoDesafio::EnCurso) {
        mostrarResumen(resultado == ResultadoDesafio::Superado ? "superado" : "fallado");
        hayJuegoEnCurso = false;
        return;
    }
    if (desafio.aciertos() != aciertosAnteriores || desafio.errores() != erroresAnteriores) {
        Serial.printf("Aciertos: %u. Errores: %u\n", static_cast<unsigned>(desafio.aciertos()),
                      static_cast<unsigned>(desafio.errores()));
    }
    if (static_cast<uint32_t>(millis()) - ultimoReporteMs >= IntervaloReporteMs) {
        mostrarLecturas();
    }
}

}

void setup() {
    Serial.begin(VelocidadSerial);
    leds.iniciar();
    sensor.iniciar();
    mostrarAyuda();
}

void loop() {
    if (consola.leerComando()) {
        ejecutarComando(consola.comando());
    }
    atenderJuego();
}
