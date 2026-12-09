#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Arduino.h"
#include "DesafioDistancia.h"

namespace {

constexpr uint8_t PinRojo = 1;
constexpr uint8_t PinAmarillo = 2;
constexpr uint8_t PinVerde = 3;
constexpr uint8_t PinTrig = 4;
constexpr uint8_t PinEcho = 5;
constexpr uint32_t IntervaloSensorMs = 100;
uint32_t relojMs;
unsigned long ecoUs;
uint32_t numeroAleatorio;
int pines[6];

struct BancoDistancia {
    SensorDistancia sensor{PinTrig, PinEcho};
    IndicadorLeds leds{PinRojo, PinAmarillo, PinVerde};
    DesafioDistancia desafio{sensor, leds};

    explicit BancoDistancia(Dificultad dificultad, uint8_t objetivoCm = 20,
                            uint32_t inicioMs = 0) {
        relojMs = inicioMs;
        numeroAleatorio = 0;
        sensor.iniciar();
        leds.iniciar();
        iniciar(dificultad, objetivoCm);
    }

    void iniciar(Dificultad dificultad, uint8_t objetivoCm = 20) {
        desafio.iniciar(ParametrosJuego::armar(
            dificultad, objetivoCm, UmbralLuzPorDefectoPorcentaje));
    }

    void medir(int medidaCm, int repeticiones = 1) {
        // El sensor real usa 0,017 cm/us. Cero simula un eco ausente.
        ecoUs = medidaCm * 1000 / 17;
        for (int muestra = 0; muestra < repeticiones; ++muestra) {
            relojMs += IntervaloSensorMs;
            desafio.actualizar();
        }
    }
};

uint32_t leerMetrica(const DesafioDistancia& desafio, const char* nombre) {
    MetricasDesafio metricas;
    desafio.escribirMetricas(metricas);
    assert(metricas.cantidad() == 4);
    for (size_t indice = 0; indice < metricas.cantidad(); ++indice) {
        if (std::strcmp(metricas.en(indice).nombre, nombre) == 0) {
            return metricas.en(indice).valor;
        }
    }
    std::abort();
}

void orientacion() {
    BancoDistancia banco(Dificultad::Facil);
    banco.medir(10, 3);
    assert(pines[PinRojo] == HIGH && pines[PinAmarillo] == LOW);
    banco.medir(30, 3);
    assert(pines[PinAmarillo] == HIGH && pines[PinRojo] == LOW);
    banco.medir(20, 3);
    assert(pines[PinVerde] == HIGH);
}

void completarSecuencia(Dificultad dificultad, int cantidad, int estabilidadMs,
                        uint8_t primerObjetivoCm) {
    BancoDistancia banco(dificultad, primerObjetivoCm);
    assert(banco.desafio.cantidadObjetivos() == cantidad);
    assert(banco.desafio.objetivoEn(0).objetivoCm == primerObjetivoCm);
    const int muestrasEstables = estabilidadMs / IntervaloSensorMs;
    for (int indice = 0; indice < cantidad; ++indice) {
        const int objetivoCm = banco.desafio.objetivoEn(indice).objetivoCm;
        assert(objetivoCm >= 10 && objetivoCm <= 40);
        for (int previo = 0; previo < indice; ++previo) {
            assert(std::abs(objetivoCm - banco.desafio.objetivoEn(previo).objetivoCm) >= 5);
        }
        banco.medir(objetivoCm + 2, muestrasEstables + 2);
        assert(banco.desafio.objetivosLogrados() == indice);
        assert(banco.desafio.resultado() == ResultadoDesafio::EnCurso);
        banco.medir(objetivoCm + 2);
        assert(banco.desafio.objetivosLogrados() == indice + 1);
        assert(banco.desafio.objetivoEn(indice).medidaCm == objetivoCm + 2);
        assert(banco.desafio.objetivoEn(indice).tiempoMs == estabilidadMs + 300U);
        assert(pines[PinVerde] == LOW);
    }
    assert(banco.desafio.resultado() == ResultadoDesafio::Superado);
    assert(banco.desafio.errores() == 0);
    assert(leerMetrica(banco.desafio, "objetivosLogrados") == cantidad + 0U);
    assert(leerMetrica(banco.desafio, "errorMedioMm") == 20);
    assert(leerMetrica(banco.desafio, "tiempoMedioObjetivoMs") == estabilidadMs + 300U);
    assert(leerMetrica(banco.desafio, "perdidasEstabilidad") == 0);
}

void medianaRechazaUnPicoYValidaLaTolerancia() {
    BancoDistancia banco(Dificultad::Facil);
    banco.medir(17, 3);
    assert(pines[PinVerde] == HIGH);
    banco.medir(100);
    assert(pines[PinVerde] == HIGH);
    banco.medir(17, 19);
    assert(banco.desafio.resultado() == ResultadoDesafio::Superado);
    assert(leerMetrica(banco.desafio, "errorMedioMm") == 30);
    assert(leerMetrica(banco.desafio, "perdidasEstabilidad") == 0);
}

void interrupcionesReinicianLaCuenta() {
    BancoDistancia banco(Dificultad::Normal);
    banco.medir(20, 20);
    banco.medir(0, 3);    // Sin eco, cuenta una sola pérdida.
    assert(pines[PinVerde] == LOW);
    banco.medir(20, 20);
    banco.medir(401);     // Fuera del rango físico del sensor.
    banco.medir(20, 20);
    banco.medir(23, 3);   // Fuera de los ±2 cm de normal.
    banco.medir(20, 20);
    relojMs += 300;
    banco.medir(20, 3);   // El hueco invalida la ventana anterior.
    assert(banco.desafio.resultado() == ResultadoDesafio::EnCurso);
    assert(banco.desafio.errores() == 0);
    assert(leerMetrica(banco.desafio, "perdidasEstabilidad") == 4);
}

void detenerYReiniciarSinArrastrarEstado() {
    BancoDistancia banco(Dificultad::Facil);
    banco.medir(20, 3);
    banco.medir(0);
    banco.medir(20, 23);
    assert(banco.desafio.resultado() == ResultadoDesafio::Superado);
    assert(leerMetrica(banco.desafio, "perdidasEstabilidad") == 1);
    banco.iniciar(Dificultad::Dificil, 30);
    banco.medir(30, 2);
    assert(pines[PinVerde] == LOW);
    banco.medir(30);
    assert(pines[PinVerde] == HIGH);
    banco.desafio.detener();
    banco.medir(30, 45);
    assert(pines[PinVerde] == LOW);
    assert(banco.desafio.resultado() == ResultadoDesafio::EnCurso);
    assert(leerMetrica(banco.desafio, "objetivosLogrados") == 0);
    assert(leerMetrica(banco.desafio, "perdidasEstabilidad") == 0);
}

void relojSeDesbordaDuranteLaEstabilidad() {
    BancoDistancia banco(Dificultad::Facil, 20, UINT32_MAX - 1000);
    banco.medir(20, 23);
    assert(banco.desafio.resultado() == ResultadoDesafio::Superado);
    assert(banco.desafio.objetivoEn(0).tiempoMs == 2300);
}

}

unsigned long millis() { return relojMs; }
void pinMode(uint8_t, int) {}
void digitalWrite(uint8_t pin, int nivel) { pines[pin] = nivel; }
void delayMicroseconds(unsigned int) {}
unsigned long pulseIn(uint8_t, int, unsigned long limiteUs) {
    assert(limiteUs == 25000);
    return ecoUs;
}
uint32_t esp_random() { return numeroAleatorio++; }

int main() {
    orientacion();
    completarSecuencia(Dificultad::Facil, 1, 2000, 20);
    completarSecuencia(Dificultad::Normal, 2, 3000, 10);
    completarSecuencia(Dificultad::Dificil, 3, 4000, 40);
    medianaRechazaUnPicoYValidaLaTolerancia();
    interrupcionesReinicianLaCuenta();
    detenerYReiniciarSinArrastrarEstado();
    relojSeDesbordaDuranteLaEstabilidad();
    std::puts("Distancia: 8 casos nativos aprobados");
}
