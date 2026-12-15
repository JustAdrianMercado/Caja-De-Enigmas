#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <initializer_list>

#include "Arduino.h"
#include "DesafioLuz.h"
#include "esp_random.h"

namespace {

constexpr int SinLed = -1;
constexpr uint8_t PinRojo = 0;
constexpr uint8_t PinAmarillo = 1;
constexpr uint8_t PinVerde = 2;
constexpr uint8_t PinSensor = 3;
constexpr int AdcLuzIntensa = 1000;
constexpr uint32_t EsperaPredeterminadaMs = 1501;
constexpr uint32_t ResultadoMs = 500;
constexpr uint32_t RecuperacionMs = 200;
constexpr uint8_t LuzBase = 20;
constexpr uint8_t LuzObjetivo = 60;
constexpr size_t CantidadMetricas = 6;

int ledsFisicos[3];
uint32_t relojMs;
uint8_t luzActualPorcentaje;
size_t cantidadSorteos;
size_t cantidadVerdes;
std::deque<uint32_t> sorteos;

void comprobarLeds(int encendido = SinLed) {
    for (uint8_t pin : {PinRojo, PinAmarillo, PinVerde}) {
        assert(ledsFisicos[pin] == (pin == encendido ? HIGH : LOW));
    }
}

uint32_t leerMetrica(const DesafioLuz& desafio, const char* nombre) {
    MetricasDesafio metricas;
    desafio.escribirMetricas(metricas);
    assert(metricas.cantidad() == CantidadMetricas);
    for (size_t indice = 0; indice < metricas.cantidad(); ++indice) {
        const MetricaDesafio& metrica = metricas.en(indice);
        if (std::strcmp(metrica.nombre, nombre) == 0) {
            return metrica.valor;
        }
    }
    std::abort();
}

struct BancoReflex {
    SensorLuz sensor{PinSensor};
    IndicadorLeds leds{PinRojo, PinAmarillo, PinVerde};
    DesafioLuz desafio{sensor, leds};

    explicit BancoReflex(Dificultad dificultad, uint8_t base = LuzBase,
                         std::initializer_list<uint32_t> numeros = {}, uint32_t inicioMs = 0) {
        relojMs = inicioMs;
        luzActualPorcentaje = base;
        cantidadSorteos = 0;
        cantidadVerdes = 0;
        sorteos.assign(numeros);
        leds.iniciar();
        assert(sensor.configurarCalibracion(0, AdcLuzIntensa));
        sensor.iniciar();
        iniciar(dificultad, base);
    }

    void iniciar(Dificultad dificultad, uint8_t luzInicial) {
        luzActualPorcentaje = luzInicial;
        desafio.iniciar(ParametrosJuego::armar(dificultad, DistanciaObjetivoPorDefectoCm,
                                               UmbralLuzPorDefectoPorcentaje));
        comprobarLeds(PinRojo);
    }

    void avanzar(uint32_t tiempoMs) {
        relojMs += tiempoMs;
        desafio.actualizar();
    }

    void avanzar(uint32_t tiempoMs, uint8_t luzPorcentaje) {
        luzActualPorcentaje = luzPorcentaje;
        avanzar(tiempoMs);
    }

    void activarVerde(uint32_t esperaMs = EsperaPredeterminadaMs) {
        avanzar(esperaMs - 1);
        comprobarLeds(PinRojo);
        avanzar(1);
        comprobarLeds(PinVerde);
    }

    void recuperar(uint8_t base = LuzBase) {
        avanzar(ResultadoMs - 1, base);
        comprobarLeds(PinAmarillo);
        avanzar(1);
        comprobarLeds();
        avanzar(RecuperacionMs - 1);
        comprobarLeds();
        avanzar(1);
        comprobarLeds(PinRojo);
        assert(desafio.luzBasePorcentaje() == base);
    }
};

void completarDificultad(Dificultad dificultad, uint8_t aciertosNecesarios, uint32_t ventanaMs) {
    BancoReflex banco(dificultad);
    for (uint8_t acierto = 1; acierto <= aciertosNecesarios; ++acierto) {
        banco.activarVerde();
        banco.avanzar(ventanaMs - 1, LuzObjetivo);
        comprobarLeds(PinAmarillo);
        assert(banco.desafio.resultado() == ResultadoDesafio::EnCurso);
        assert(banco.desafio.aciertos() == acierto);
        if (acierto < aciertosNecesarios) {
            banco.recuperar();
            assert(banco.desafio.resultado() == ResultadoDesafio::EnCurso);
        }
    }

    banco.avanzar(ResultadoMs - 1);
    comprobarLeds(PinAmarillo);
    assert(banco.desafio.resultado() == ResultadoDesafio::EnCurso);
    banco.avanzar(1);
    comprobarLeds();
    assert(banco.desafio.resultado() == ResultadoDesafio::Superado);
    assert(banco.desafio.errores() == 0);
    assert(leerMetrica(banco.desafio, "aciertos") == aciertosNecesarios);
    assert(leerMetrica(banco.desafio, "reaccionMediaMs") == ventanaMs - 1);
    assert(leerMetrica(banco.desafio, "reaccionMinimaMs") == ventanaMs - 1);
    assert(leerMetrica(banco.desafio, "reaccionMaximaMs") == ventanaMs - 1);
}

void superarElLimiteDeErrores(Dificultad dificultad, uint8_t permitidos, uint32_t ventanaMs) {
    BancoReflex banco(dificultad);
    for (uint8_t error = 1; error <= permitidos; ++error) {
        banco.avanzar(200, LuzObjetivo);
        comprobarLeds(PinAmarillo);
        assert(banco.desafio.errores() == error);
        banco.recuperar();
        assert(banco.desafio.resultado() == ResultadoDesafio::EnCurso);
    }
    banco.activarVerde();
    banco.avanzar(ventanaMs - 1, LuzObjetivo - 1);
    comprobarLeds(PinVerde);
    banco.avanzar(1, LuzObjetivo);  // En el vencimiento ya es tarde.
    comprobarLeds(PinAmarillo);
    assert(banco.desafio.errores() == permitidos + 1);
    assert(banco.desafio.resultado() == ResultadoDesafio::EnCurso);
    banco.avanzar(ResultadoMs);
    comprobarLeds();
    assert(banco.desafio.resultado() == ResultadoDesafio::Fallado);
    assert(leerMetrica(banco.desafio, "anticipaciones") == permitidos);
    assert(leerMetrica(banco.desafio, "tardias") == 1);
    assert(leerMetrica(banco.desafio, "aciertos") == 0);
    assert(leerMetrica(banco.desafio, "reaccionMediaMs") == 0);
    assert(leerMetrica(banco.desafio, "reaccionMinimaMs") == 0);
    assert(leerMetrica(banco.desafio, "reaccionMaximaMs") == 0);
}

void esperaMinimaYMaximaEnFacil() {
    BancoReflex bancoMinimo(Dificultad::Facil, LuzBase, {0, 0, 0});
    bancoMinimo.avanzar(200);
    comprobarLeds(PinRojo);
    bancoMinimo.activarVerde(1300);
    assert(cantidadSorteos == 1);  // Fácil no sortea señales engañosas.

    BancoReflex bancoMaximo(Dificultad::Facil, LuzBase, {2500});
    bancoMaximo.activarVerde(4000);
}

void enganoDuraDoscientosMsSinMoverLaVentana() {
    BancoReflex banco(Dificultad::Normal, LuzBase, {0, 0, 0});
    banco.avanzar(199);
    comprobarLeds(PinRojo);
    banco.avanzar(1);
    comprobarLeds(PinAmarillo);
    banco.avanzar(199);
    comprobarLeds(PinAmarillo);
    banco.avanzar(1);
    comprobarLeds(PinRojo);
    banco.activarVerde(1100);
    banco.avanzar(1999, LuzObjetivo);
    assert(banco.desafio.aciertos() == 1);
    assert(leerMetrica(banco.desafio, "reaccionMediaMs") == 1999);
}

void responderAlEnganoCuentaComoAnticipacion() {
    BancoReflex banco(Dificultad::Dificil, LuzBase, {0, 0, 20});
    banco.avanzar(220);
    comprobarLeds(PinAmarillo);
    banco.avanzar(50, LuzObjetivo);
    assert(banco.desafio.errores() == 1);
    banco.avanzar(499);
    comprobarLeds(PinAmarillo);
    banco.avanzar(1);
    comprobarLeds();
    banco.avanzar(1000);
    assert(cantidadVerdes == 0);
    assert(leerMetrica(banco.desafio, "anticipaciones") == 1);
    assert(leerMetrica(banco.desafio, "aciertos") == 0);
}

void clasificaLaMuestraAnteriorAlVerdeComoAnticipacion() {
    BancoReflex banco(Dificultad::Facil);
    banco.avanzar(EsperaPredeterminadaMs, LuzObjetivo);
    comprobarLeds(PinAmarillo);
    assert(cantidadVerdes == 0);
    assert(leerMetrica(banco.desafio, "anticipaciones") == 1);
}

void cronometraDesdeElVerdeRealSiSeRetrasaElLoop() {
    BancoReflex banco(Dificultad::Dificil, LuzBase, {0, 0, 0});
    banco.avanzar(1350);
    comprobarLeds(PinRojo);  // Ya no caben el engaño y su margen.
    banco.avanzar(650);
    comprobarLeds(PinVerde);
    banco.avanzar(999, LuzObjetivo);
    assert(leerMetrica(banco.desafio, "reaccionMediaMs") == 999);
}

void conservaLaBaseYRequiereRecuperacionContinua() {
    BancoReflex banco(Dificultad::Facil, 40);
    banco.avanzar(500, 75);
    assert(banco.desafio.luzBasePorcentaje() == 40);
    assert(banco.desafio.umbralEfectivoPorcentaje() == 80);
    banco.activarVerde(EsperaPredeterminadaMs - 500);
    banco.avanzar(100, 79);
    comprobarLeds(PinVerde);
    banco.avanzar(1, 80);
    comprobarLeds(PinAmarillo);

    banco.avanzar(ResultadoMs, 95);
    comprobarLeds();
    banco.avanzar(500, 95);
    banco.avanzar(500, 61);
    comprobarLeds();
    assert(banco.desafio.aciertos() == 1);
    assert(banco.desafio.errores() == 0);
    assert(banco.desafio.luzBasePorcentaje() == 40);

    banco.avanzar(0, 60);  // La mitad del incremento cuenta para recuperar.
    banco.avanzar(199);
    comprobarLeds();
    banco.avanzar(1, 61);
    banco.avanzar(1, 55);
    banco.avanzar(201);  // El salto de muestreo invalida la continuidad.
    comprobarLeds();
    banco.avanzar(199);
    comprobarLeds();
    banco.avanzar(1);
    comprobarLeds(PinRojo);
    assert(banco.desafio.luzBasePorcentaje() == 55);
    assert(banco.desafio.umbralEfectivoPorcentaje() == 95);
    banco.activarVerde();
    banco.avanzar(100, 94);
    comprobarLeds(PinVerde);
    banco.avanzar(1, 95);
    assert(banco.desafio.aciertos() == 2);
}

void conservaElUmbralInalcanzable() {
    BancoReflex banco(Dificultad::Facil, 85);
    assert(banco.desafio.umbralEfectivoPorcentaje() == 125);
    banco.activarVerde();
    banco.avanzar(2999, 100);
    comprobarLeds(PinVerde);
    banco.avanzar(1);
    assert(banco.desafio.aciertos() == 0);
    assert(leerMetrica(banco.desafio, "tardias") == 1);
}

void metricasSoloDeAciertosYReinicioCompleto() {
    BancoReflex banco(Dificultad::Normal);
    banco.avanzar(25, LuzObjetivo);
    banco.recuperar();
    banco.activarVerde();
    banco.avanzar(321, LuzObjetivo);
    banco.recuperar();
    banco.activarVerde();
    banco.avanzar(2000);  // Sin respuesta.
    banco.recuperar();
    banco.activarVerde();
    banco.avanzar(100, LuzObjetivo);
    banco.desafio.detener();
    banco.avanzar(5000, 100);
    comprobarLeds();
    assert(banco.desafio.errores() == 2);
    assert(leerMetrica(banco.desafio, "aciertos") == 2);
    assert(leerMetrica(banco.desafio, "anticipaciones") == 1);
    assert(leerMetrica(banco.desafio, "tardias") == 1);
    assert(leerMetrica(banco.desafio, "reaccionMediaMs") == 210);
    assert(leerMetrica(banco.desafio, "reaccionMinimaMs") == 100);
    assert(leerMetrica(banco.desafio, "reaccionMaximaMs") == 321);

    banco.iniciar(Dificultad::Dificil, 30);
    assert(banco.desafio.resultado() == ResultadoDesafio::EnCurso);
    assert(banco.desafio.errores() == 0);
    assert(banco.desafio.luzBasePorcentaje() == 30);
    MetricasDesafio metricas;
    banco.desafio.escribirMetricas(metricas);
    assert(metricas.cantidad() == CantidadMetricas);
    for (size_t indice = 0; indice < metricas.cantidad(); ++indice) {
        assert(metricas.en(indice).valor == 0);
    }
}

void mideAlDesbordarseElReloj() {
    BancoReflex banco(Dificultad::Dificil, LuzBase, {}, UINT32_MAX - 1550);
    banco.activarVerde();
    banco.avanzar(200, LuzObjetivo);
    assert(leerMetrica(banco.desafio, "reaccionMediaMs") == 200);
    banco.recuperar();
}

}

unsigned long millis() { return relojMs; }

void pinMode(uint8_t, int) {}

void digitalWrite(uint8_t pin, int nivel) {
    ledsFisicos[pin] = nivel;
    if (pin == PinVerde && nivel == HIGH) {
        ++cantidadVerdes;
    }
}

int analogRead(uint8_t pin) {
    assert(pin == PinSensor);
    return luzActualPorcentaje * AdcLuzIntensa / 100;
}

uint32_t esp_random() {
    ++cantidadSorteos;
    if (sorteos.empty()) {
        return 1;
    }
    const uint32_t valor = sorteos.front();
    sorteos.pop_front();
    return valor;
}

int main() {
    completarDificultad(Dificultad::Facil, 3, 3000);
    completarDificultad(Dificultad::Normal, 5, 2000);
    completarDificultad(Dificultad::Dificil, 7, 1000);
    superarElLimiteDeErrores(Dificultad::Facil, 3, 3000);
    superarElLimiteDeErrores(Dificultad::Normal, 2, 2000);
    superarElLimiteDeErrores(Dificultad::Dificil, 1, 1000);
    esperaMinimaYMaximaEnFacil();
    enganoDuraDoscientosMsSinMoverLaVentana();
    responderAlEnganoCuentaComoAnticipacion();
    clasificaLaMuestraAnteriorAlVerdeComoAnticipacion();
    cronometraDesdeElVerdeRealSiSeRetrasaElLoop();
    conservaLaBaseYRequiereRecuperacionContinua();
    conservaElUmbralInalcanzable();
    metricasSoloDeAciertosYReinicioCompleto();
    mideAlDesbordarseElReloj();
    std::puts("Light Reflex: 15 casos nativos aprobados");
}
