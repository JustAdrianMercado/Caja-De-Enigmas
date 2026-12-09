#include <Arduino.h>

#include "ConfiguracionHardware.h"
#include "DesafioDistancia.h"

namespace {

constexpr unsigned long VelocidadSerial = 115200;
constexpr char FinDeComando = '\n';
constexpr uint8_t LongitudMaximaComando = 8;
SensorDistancia sensor(PinDistanciaTrig, PinDistanciaEcho);
IndicadorLeds leds(PinLedRojo, PinLedAmarillo, PinLedVerde);
DesafioDistancia desafio(sensor, leds);
char comando[LongitudMaximaComando + 1];
uint8_t caracteres = 0;
bool hayComandoLargo = false;
bool hayJuego = false;

void mostrarMetricas() {
    MetricasDesafio metricas;
    desafio.escribirMetricas(metricas);
    for (size_t indice = 0; indice < metricas.cantidad(); ++indice) {
        const MetricaDesafio& metrica = metricas.en(indice);
        Serial.printf("%s=%lu\n", metrica.nombre, static_cast<unsigned long>(metrica.valor));
    }
}

void mostrarObjetivoActual() {
    const uint8_t indice = desafio.objetivosLogrados();
    Serial.printf("Objetivo %u/%u: %u cm\n", indice + 1, desafio.cantidadObjetivos(),
                  desafio.objetivoEn(indice).objetivoCm);
}

void iniciar(Dificultad dificultad) {
    desafio.iniciar(ParametrosJuego::armar(
        dificultad, DistanciaObjetivoPorDefectoCm, UmbralLuzPorDefectoPorcentaje));
    hayJuego = true;
    mostrarObjetivoActual();
}

void ejecutarComando() {
    if (strcmp(comando, "facil") == 0) {
        iniciar(Dificultad::Facil);
    } else if (strcmp(comando, "normal") == 0) {
        iniciar(Dificultad::Normal);
    } else if (strcmp(comando, "dificil") == 0) {
        iniciar(Dificultad::Dificil);
    } else if (strcmp(comando, "parar") == 0) {
        desafio.detener();
        hayJuego = false;
        mostrarMetricas();
    } else {
        Serial.println(F("Comandos: facil, normal, dificil, parar."));
    }
}

void leerComando() {
    if (!Serial.available()) {
        return;
    }
    const int letra = Serial.read();
    if (letra == FinDeComando) {
        comando[caracteres] = '\0';
        if (!hayComandoLargo) {
            ejecutarComando();
        }
        caracteres = 0;
        hayComandoLargo = false;
    } else if (letra != '\r' && caracteres < LongitudMaximaComando) {
        comando[caracteres++] = static_cast<char>(letra);
    } else if (letra != '\r') {
        hayComandoLargo = true;
    }
}

void atenderJuego() {
    if (!hayJuego) {
        return;
    }
    const uint8_t ultimoObjetivo = desafio.objetivosLogrados();
    desafio.actualizar();
    if (desafio.objetivosLogrados() == ultimoObjetivo) {
        return;
    }
    const ObjetivoDistancia& logrado = desafio.objetivoEn(ultimoObjetivo);
    Serial.printf("Logrado: objetivo=%u cm, mediana=%u cm, tiempo=%lu ms\n",
                  logrado.objetivoCm, logrado.medidaCm, static_cast<unsigned long>(logrado.tiempoMs));
    if (desafio.resultado() == ResultadoDesafio::Superado) {
        Serial.println(F("Desafio superado."));
        mostrarMetricas();
        hayJuego = false;
        return;
    }
    mostrarObjetivoActual();
}

}

void setup() {
    Serial.begin(VelocidadSerial);
    sensor.iniciar();
    leds.iniciar();
    Serial.println(F("Distancia v2. Comandos: facil, normal, dificil, parar."));
}

void loop() {
    leerComando();
    atenderJuego();
}
