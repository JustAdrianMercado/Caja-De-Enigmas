#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Arduino.h"
#include "DesafioMemoria.h"
#include "esp_random.h"

namespace {

constexpr uint8_t Rojo = 0;
constexpr uint8_t Amarillo = 1;
constexpr uint8_t Verde = 2;
constexpr uint8_t PinesLed[] = {0, 1, 2};
constexpr uint8_t PinesPulsador[] = {3, 4, 5};
constexpr uint8_t SecuenciaSorteada[] = {Rojo, Verde, Verde, Amarillo, Rojo, Amarillo, Verde};
constexpr size_t CantidadColores = sizeof(PinesLed) / sizeof(PinesLed[0]);
constexpr size_t CantidadSorteosSimulados = sizeof(SecuenciaSorteada) / sizeof(SecuenciaSorteada[0]);
constexpr uint32_t AntirreboteMs = 50;
constexpr uint32_t PausaMs = 250;

int pines[CantidadColores * 2];
uint32_t relojMs;
size_t cantidadSorteos;

void comprobarLeds(int colorEsperado = -1) {
    for (size_t color = 0; color < CantidadColores; ++color) {
        assert(pines[PinesLed[color]] == (static_cast<int>(color) == colorEsperado ? HIGH : LOW));
    }
}

struct BancoSimon {
    IndicadorLeds leds{PinesLed[Rojo], PinesLed[Amarillo], PinesLed[Verde]};
    Pulsador rojo{PinesPulsador[Rojo]};
    Pulsador amarillo{PinesPulsador[Amarillo]};
    Pulsador verde{PinesPulsador[Verde]};
    DesafioMemoria desafio{leds, rojo, amarillo, verde};

    explicit BancoSimon(Dificultad dificultad, uint32_t inicioMs = 0) {
        relojMs = inicioMs;
        cantidadSorteos = 0;
        for (uint8_t pin : PinesPulsador) {
            pines[pin] = HIGH;
        }
        leds.iniciar();
        rojo.iniciar();
        amarillo.iniciar();
        verde.iniciar();
        iniciar(dificultad);
    }

    void iniciar(Dificultad dificultad) {
        desafio.iniciar(ParametrosJuego::armar(dificultad, DistanciaObjetivoPorDefectoCm,
                                               UmbralLuzPorDefectoPorcentaje));
    }

    void avanzar(uint32_t tiempoMs) {
        relojMs += tiempoMs;
        desafio.actualizar();
    }

    void presionar(uint8_t color, uint32_t esperaMs = 0) {
        avanzar(esperaMs);
        pines[PinesPulsador[color]] = LOW;
        avanzar(0);
        avanzar(AntirreboteMs);
    }

    void liberar(uint8_t color) {
        pines[PinesPulsador[color]] = HIGH;
        avanzar(0);
    }

    void pulsar(uint8_t color, uint32_t esperaMs = 0) {
        presionar(color, esperaMs);
        liberar(color);
    }

    void comprobarPresentacion(uint8_t ronda, uint32_t duracionColorMs) {
        for (uint8_t posicion = 0; posicion < ronda; ++posicion) {
            const uint8_t esperado = SecuenciaSorteada[posicion];
            comprobarLeds(esperado);
            avanzar(duracionColorMs - 1);
            comprobarLeds(esperado);
            avanzar(1);
            comprobarLeds();
            if (posicion + 1 < ronda) {
                avanzar(PausaMs - 1);
                comprobarLeds();
                avanzar(1);
            }
        }
    }

    void responderRonda(uint8_t ronda) {
        for (uint8_t posicion = 0; posicion < ronda; ++posicion) {
            pulsar(SecuenciaSorteada[posicion]);
            if (posicion + 1 < ronda) {
                avanzar(AntirreboteMs);
            }
        }
    }
};

uint32_t leerMetrica(const DesafioMemoria& desafio, const char* nombre) {
    MetricasDesafio metricas;
    desafio.escribirMetricas(metricas);
    assert(metricas.cantidad() == 3);
    for (size_t indice = 0; indice < metricas.cantidad(); ++indice) {
        if (std::strcmp(metricas.en(indice).nombre, nombre) == 0) {
            return metricas.en(indice).valor;
        }
    }
    std::abort();
}

void completarJuego(Dificultad dificultad, uint8_t cantidadRondas, uint32_t duracionColorMs) {
    BancoSimon banco(dificultad);
    for (uint8_t ronda = 1; ronda <= cantidadRondas; ++ronda) {
        assert(banco.desafio.resultado() == ResultadoDesafio::EnCurso);
        assert(cantidadSorteos == ronda);
        banco.comprobarPresentacion(ronda, duracionColorMs);
        banco.responderRonda(ronda);
        assert(banco.desafio.rondasCompletadas() == ronda);
    }
    assert(cantidadSorteos == cantidadRondas);
    assert(banco.desafio.resultado() == ResultadoDesafio::Superado);
    assert(banco.desafio.errores() == 0);
    comprobarLeds();
    assert(leerMetrica(banco.desafio, "rondaMaxima") == cantidadRondas);
    assert(leerMetrica(banco.desafio, "aciertos") == cantidadRondas * (cantidadRondas + 1U) / 2);
    assert(leerMetrica(banco.desafio, "tiempoRespuestaMedioMs") == AntirreboteMs);
}

void superarElLimite(Dificultad dificultad, uint8_t limite, uint32_t duracionColorMs) {
    BancoSimon banco(dificultad);
    for (uint8_t error = 1; error <= limite; ++error) {
        banco.comprobarPresentacion(1, duracionColorMs);
        banco.pulsar(Amarillo);
        assert(banco.desafio.resultado() == ResultadoDesafio::EnCurso);
        assert(banco.desafio.errores() == error);
        assert(cantidadSorteos == 1);
    }
    banco.comprobarPresentacion(1, duracionColorMs);
    banco.pulsar(Amarillo);
    assert(banco.desafio.resultado() == ResultadoDesafio::Fallado);
    assert(banco.desafio.errores() == limite + 1);
    banco.pulsar(Rojo);
    assert(banco.desafio.resultado() == ResultadoDesafio::Fallado);
    assert(leerMetrica(banco.desafio, "rondaMaxima") == 0);
    assert(leerMetrica(banco.desafio, "aciertos") == 0);
    assert(leerMetrica(banco.desafio, "tiempoRespuestaMedioMs") == 0);
    comprobarLeds();
}

void repiteLaRondaYAcumulaMetricas() {
    BancoSimon banco(Dificultad::Normal);
    banco.comprobarPresentacion(1, 500);
    banco.pulsar(Amarillo, 100);  // La primera pulsacion incorrecta no aporta tiempo.
    assert(leerMetrica(banco.desafio, "tiempoRespuestaMedioMs") == 0);
    banco.comprobarPresentacion(1, 500);
    banco.pulsar(Rojo, 150);  // 200 ms hasta la pulsacion estable.

    banco.comprobarPresentacion(2, 500);
    banco.pulsar(Rojo, 250);  // Esta muestra cuenta aunque luego se falle la ronda.
    banco.pulsar(Amarillo, AntirreboteMs);
    assert(banco.desafio.resultado() == ResultadoDesafio::EnCurso);
    assert(banco.desafio.errores() == 2);
    assert(cantidadSorteos == 2);
    assert(leerMetrica(banco.desafio, "rondaMaxima") == 1);
    assert(leerMetrica(banco.desafio, "aciertos") == 2);
    assert(leerMetrica(banco.desafio, "tiempoRespuestaMedioMs") == 250);

    banco.comprobarPresentacion(2, 500);
    banco.pulsar(Rojo, 350);  // 400 ms. La segunda pulsacion no aporta tiempo.
    banco.pulsar(Verde, AntirreboteMs);
    assert(cantidadSorteos == 3);
    assert(leerMetrica(banco.desafio, "rondaMaxima") == 2);
    assert(leerMetrica(banco.desafio, "aciertos") == 4);
    assert(leerMetrica(banco.desafio, "tiempoRespuestaMedioMs") == 300);
}

void ignoraPulsacionesDePresentacionYExigeLiberacion() {
    BancoSimon banco(Dificultad::Facil);
    banco.pulsar(Amarillo, 100);  // Termina a los 150 ms, con el LED aun encendido.
    banco.presionar(Rojo, 50);   // Queda mantenido desde antes de terminar la presentacion.
    banco.avanzar(550);
    comprobarLeds();
    banco.avanzar(100);
    banco.pulsar(Verde);  // Otro boton mientras todavia se espera la liberacion de rojo.
    banco.liberar(Rojo);
    banco.avanzar(AntirreboteMs - 1);
    assert(banco.desafio.rondasCompletadas() == 0);
    assert(banco.desafio.errores() == 0);
    assert(leerMetrica(banco.desafio, "aciertos") == 0);
    banco.avanzar(1);
    banco.pulsar(Rojo, 150);
    assert(banco.desafio.rondasCompletadas() == 1);
    assert(leerMetrica(banco.desafio, "tiempoRespuestaMedioMs") == 200);

    banco.avanzar(800);
    comprobarLeds();
    banco.pulsar(Amarillo, 50);  // Entre el primer y el segundo destello de la ronda 2.
    banco.avanzar(PausaMs - 100);
    comprobarLeds(Verde);
    banco.avanzar(800);
    banco.responderRonda(2);
    assert(banco.desafio.rondasCompletadas() == 2);
    assert(banco.desafio.errores() == 0);
}

void detieneYReiniciaElIntento() {
    BancoSimon banco(Dificultad::Normal);
    banco.comprobarPresentacion(1, 500);
    banco.pulsar(Rojo, 50);
    banco.comprobarPresentacion(2, 500);
    banco.pulsar(Amarillo);
    comprobarLeds(Rojo);
    banco.desafio.detener();
    banco.avanzar(2000);
    banco.pulsar(Verde);
    comprobarLeds();
    assert(banco.desafio.errores() == 1);
    assert(leerMetrica(banco.desafio, "rondaMaxima") == 1);
    assert(leerMetrica(banco.desafio, "aciertos") == 1);
    assert(leerMetrica(banco.desafio, "tiempoRespuestaMedioMs") == 100);

    banco.iniciar(Dificultad::Dificil);
    assert(banco.desafio.resultado() == ResultadoDesafio::EnCurso);
    assert(banco.desafio.errores() == 0);
    assert(cantidadSorteos == 3);
    assert(leerMetrica(banco.desafio, "rondaMaxima") == 0);
    assert(leerMetrica(banco.desafio, "aciertos") == 0);
    assert(leerMetrica(banco.desafio, "tiempoRespuestaMedioMs") == 0);
    comprobarLeds(Verde);
    banco.avanzar(300);
    banco.pulsar(Verde);
    assert(banco.desafio.rondasCompletadas() == 1);
}

void cuentaPulsacionesSimultaneasComoUnError() {
    BancoSimon banco(Dificultad::Facil);
    banco.comprobarPresentacion(1, 800);
    pines[PinesPulsador[Rojo]] = LOW;
    pines[PinesPulsador[Verde]] = LOW;
    banco.avanzar(0);
    banco.avanzar(AntirreboteMs);
    assert(banco.desafio.errores() == 1);
    assert(banco.desafio.resultado() == ResultadoDesafio::EnCurso);
    assert(leerMetrica(banco.desafio, "aciertos") == 0);
    assert(leerMetrica(banco.desafio, "tiempoRespuestaMedioMs") == 0);
}

void mideRespuestaAlDesbordarseElReloj() {
    BancoSimon banco(Dificultad::Dificil, UINT32_MAX - 400);
    banco.comprobarPresentacion(1, 300);
    banco.pulsar(Rojo, 150);
    assert(banco.desafio.rondasCompletadas() == 1);
    assert(leerMetrica(banco.desafio, "tiempoRespuestaMedioMs") == 200);
}

}

unsigned long millis() { return relojMs; }

void pinMode(uint8_t, int) {}

void digitalWrite(uint8_t pin, int nivel) { pines[pin] = nivel; }

int digitalRead(uint8_t pin) { return pines[pin]; }

uint32_t esp_random() {
    assert(cantidadSorteos < CantidadSorteosSimulados);
    return SecuenciaSorteada[cantidadSorteos++];
}

int main() {
    completarJuego(Dificultad::Facil, 3, 800);
    completarJuego(Dificultad::Normal, 5, 500);
    completarJuego(Dificultad::Dificil, 7, 300);
    superarElLimite(Dificultad::Facil, 3, 800);
    superarElLimite(Dificultad::Normal, 2, 500);
    superarElLimite(Dificultad::Dificil, 1, 300);
    repiteLaRondaYAcumulaMetricas();
    ignoraPulsacionesDePresentacionYExigeLiberacion();
    detieneYReiniciaElIntento();
    cuentaPulsacionesSimultaneasComoUnError();
    mideRespuestaAlDesbordarseElReloj();
    std::puts("Simon dice: 11 casos nativos aprobados");
}
