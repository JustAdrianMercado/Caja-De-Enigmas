#include <algorithm>
#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <deque>
#include <string>

#include "Arduino.h"
#include "ConfiguracionHardware.h"
#include "ESP32Servo.h"
#include "ParametrosJuego.h"
#include "PartidaEnigmas.h"
#include "esp_system.h"

void setup();
void loop();

PuertoSerialSimulado Serial;

namespace {

constexpr size_t CantidadPines = 40;
constexpr uint32_t PasoSimulacionMs = 10;
constexpr uint32_t AntirreboteMs = 50;
constexpr uint32_t PausaSimonMs = 250;
constexpr uint32_t ReaccionSimuladaMs = 120;
constexpr uint32_t ResultadoLuzMs = 500;
constexpr uint32_t RecuperacionLuzMs = 200;
constexpr uint32_t EsperaMaximaLuzMs = 4000;
constexpr int AdcLuzAmbiente = 820;
constexpr int AdcLinterna = 3600;
constexpr int DistanciasSimuladasCm[] = {20, 11, 26};

uint32_t relojMs = 0;
int pines[CantidadPines] = {};
int adc = AdcLuzAmbiente;
int ecoCm = DistanciasSimuladasCm[0];
int anguloServoGrados = 0;
unsigned aperturas = 0;
std::deque<uint32_t> numerosSorteo;
std::string entradaSerial;

void avanzar(uint32_t tiempoMs) {
    while (tiempoMs > 0) {
        const uint32_t intervaloMs = std::min(tiempoMs, PasoSimulacionMs);
        relojMs += intervaloMs;
        tiempoMs -= intervaloMs;
        loop();
    }
}

void pulsar(uint8_t pin) {
    pines[pin] = LOW;
    loop();
    avanzar(AntirreboteMs);
    pines[pin] = HIGH;
    loop();
}

void enviar(const char* comando) {
    entradaSerial.append(comando);
    entradaSerial.push_back('\n');
    loop();
    assert(entradaSerial.empty());
}

void prepararSorteo(const char* orden) {
    const char ordenBase[] = "mdl";
    const char* ultimo = std::strchr(ordenBase, orden[2]);
    assert(ultimo != nullptr);
    const auto indiceUltimo = static_cast<uint32_t>(ultimo - ordenBase);
    char intercambio[] = "mdl";
    std::swap(intercambio[indiceUltimo], intercambio[2]);
    numerosSorteo = {indiceUltimo, intercambio[0] == orden[0] ? 1U : 0U};
}

void mostrarRondaSimon(uint8_t ronda, uint16_t duracionColorMs) {
    for (uint8_t indice = 0; indice < ronda; ++indice) {
        assert(pines[PinLedAmarillo] == HIGH);  // El azar de los colores devuelve 1.
        avanzar(duracionColorMs);
        assert(pines[PinLedAmarillo] == LOW);
        if (indice + 1 < ronda) {
            avanzar(PausaSimonMs);
        }
    }
}

void responderRondaSimon(uint8_t ronda) {
    for (uint8_t indice = 0; indice < ronda; ++indice) {
        pulsar(PinPulsadorAmarillo);
        if (indice + 1 < ronda) {
            avanzar(AntirreboteMs);
        }
    }
}

void completarSimon(const ParametrosJuego& parametros) {
    for (uint8_t ronda = 1; ronda <= parametros.longitudSecuencia; ++ronda) {
        mostrarRondaSimon(ronda, parametros.duracionColorMs);
        if (ronda == 2) {
            pulsar(PinPulsadorAmarillo);
            avanzar(AntirreboteMs);
            pulsar(PinPulsadorRojo);
            enviar("estado");
            mostrarRondaSimon(ronda, parametros.duracionColorMs);
        }
        responderRondaSimon(ronda);
    }
}

void esperarVerde(uint32_t limiteMs) {
    const uint32_t inicioMs = relojMs;
    while (pines[PinLedVerde] == LOW && relojMs - inicioMs < limiteMs) {
        avanzar(PasoSimulacionMs);
    }
    assert(pines[PinLedVerde] == HIGH);
}

void completarDistancia(const ParametrosJuego& parametros) {
    for (uint8_t indice = 0; indice < parametros.objetivosDistancia; ++indice) {
        ecoCm = DistanciasSimuladasCm[indice];
        esperarVerde(500);  // Incluye las tres muestras de la mediana.
        avanzar(parametros.estabilidadDistanciaMs);
    }
    ecoCm = DistanciasSimuladasCm[0];
}

void provocarAnticipacion() {
    assert(pines[PinLedRojo] == HIGH);
    adc = AdcLinterna;
    avanzar(PasoSimulacionMs);
    assert(pines[PinLedAmarillo] == HIGH);
    adc = AdcLuzAmbiente;
}

void completarReflex(const ParametrosJuego& parametros) {
    for (uint8_t indice = 0; indice < parametros.aciertosLuz; ++indice) {
        if (indice == 1) {
            provocarAnticipacion();
            enviar("estado");
            avanzar(ResultadoLuzMs + RecuperacionLuzMs);
        }
        esperarVerde(EsperaMaximaLuzMs + PasoSimulacionMs);
        avanzar(ReaccionSimuladaMs - PasoSimulacionMs);
        adc = AdcLinterna;
        avanzar(PasoSimulacionMs);
        assert(pines[PinLedAmarillo] == HIGH);
        adc = AdcLuzAmbiente;
        avanzar(indice + 1 == parametros.aciertosLuz
                    ? ResultadoLuzMs : ResultadoLuzMs + RecuperacionLuzMs);
    }
}

void ganar(const char* orden, const char* dificultadTexto) {
    Dificultad dificultad;
    assert(ParametrosJuego::leerDificultad(dificultadTexto, dificultad));
    const ParametrosJuego parametros = ParametrosJuego::armar(
        dificultad, DistanciaObjetivoPorDefectoCm, UmbralLuzPorDefectoPorcentaje);
    enviar(dificultadTexto);
    prepararSorteo(orden);
    pulsar(PinPulsadorInicio);
    for (size_t etapa = 0; etapa < CantidadDesafiosPartida; ++etapa) {
        assert(anguloServoGrados == AnguloCerraduraCerradaGrados);
        assert(aperturas == 0);
        switch (orden[etapa]) {
            case 'm': completarSimon(parametros); break;
            case 'd': completarDistancia(parametros); break;
            case 'l': completarReflex(parametros); break;
            default: assert(false);
        }
    }
    assert(anguloServoGrados == AnguloCerraduraAbiertaGrados);
    assert(aperturas == 1);
    enviar("estado");
}

void perderPorErrores(bool usarSimon) {
    enviar("dificil");
    prepararSorteo(usarSimon ? "mdl" : "ldm");
    enviar("iniciar");
    for (int error = 0; error < 2; ++error) {
        if (usarSimon) {
            mostrarRondaSimon(1, 300);
            pulsar(PinPulsadorRojo);
        } else {
            provocarAnticipacion();
            avanzar(error == 0 ? ResultadoLuzMs + RecuperacionLuzMs : ResultadoLuzMs);
        }
    }
    assert(aperturas == 0);
    assert(anguloServoGrados == AnguloCerraduraCerradaGrados);
    enviar("estado");
}

void perderPorTiempo() {
    enviar("facil");
    prepararSorteo("dml");
    const uint32_t inicioMs = relojMs;
    enviar("iniciar");
    completarDistancia(ParametrosJuego::armar(Dificultad::Facil, DistanciaObjetivoPorDefectoCm,
                                              UmbralLuzPorDefectoPorcentaje));
    mostrarRondaSimon(1, 800);
    pulsar(PinPulsadorRojo);
    enviar("estado");  // Un error del desafío activo antes de que venza la partida.
    avanzar(PartidaEnigmas::LimitePartidaMs - (relojMs - inicioMs) - 1);
    enviar("estado");  // El último milisegundo todavía pertenece a la partida activa.
    avanzar(1);
    assert(aperturas == 0);
    assert(anguloServoGrados == AnguloCerraduraCerradaGrados);
    enviar("estado");
}

void reiniciarYCambiarModo() {
    prepararSorteo("mdl");
    enviar("iniciar");
    avanzar(500);
    pulsar(PinPulsadorRojo);
    enviar("estado");
    enviar("dificil");
    prepararSorteo("ldm");
    pulsar(PinPulsadorInicio);
    enviar("estado");
    enviar("abrir");
    assert(aperturas == 0);
    enviar("manual");
    assert(pines[PinLedRojo] == LOW && pines[PinLedAmarillo] == LOW && pines[PinLedVerde] == LOW);
    pulsar(PinPulsadorInicio);
    enviar("iniciar");
    assert(aperturas == 0);
    enviar("abrir");
    assert(aperturas == 1);
    enviar("juego");
    prepararSorteo("dml");
    enviar("iniciar");
    assert(aperturas == 1);
    assert(anguloServoGrados == AnguloCerraduraCerradaGrados);
    enviar("estado");
}

}

unsigned long millis() { return relojMs; }

void pinMode(uint8_t pin, int modo) {
    assert(pin < CantidadPines);
    if (modo == INPUT_PULLUP) {
        pines[pin] = HIGH;
    }
}

void digitalWrite(uint8_t pin, int nivel) { pines[pin] = nivel; }
int digitalRead(uint8_t pin) { return pines[pin]; }
int analogRead(uint8_t pin) {
    assert(pin == PinLdr);
    return adc;
}
void delayMicroseconds(unsigned int) {}

unsigned long pulseIn(uint8_t pin, int nivel, unsigned long limiteUs) {
    assert(pin == PinDistanciaEcho && nivel == HIGH && limiteUs == 25000);
    return ecoCm * 1000 / 17;
}

uint32_t esp_random() {
    if (numerosSorteo.empty()) {
        return 1;
    }
    const uint32_t valor = numerosSorteo.front();
    numerosSorteo.pop_front();
    return valor;
}

void Servo::attach(int pin) { assert(pin == PinServoCerradura); }

void Servo::write(int anguloGrados) {
    assert(anguloGrados == AnguloCerraduraAbiertaGrados ||
           anguloGrados == AnguloCerraduraCerradaGrados);
    anguloServoGrados = anguloGrados;
    if (anguloGrados == AnguloCerraduraAbiertaGrados) {
        ++aperturas;
    }
}

void PuertoSerialSimulado::begin(unsigned long baudios) { assert(baudios == 115200); }
int PuertoSerialSimulado::available() const { return entradaSerial.size(); }

int PuertoSerialSimulado::read() {
    assert(!entradaSerial.empty());
    const char letra = entradaSerial.front();
    entradaSerial.erase(0, 1);
    return letra;
}

void PuertoSerialSimulado::print(const char* texto) { std::fputs(texto, stdout); }
void PuertoSerialSimulado::println(const char* texto) { std::puts(texto); }

void PuertoSerialSimulado::printf(const char* formato, ...) {
    va_list argumentos;
    va_start(argumentos, formato);
    std::vprintf(formato, argumentos);
    va_end(argumentos);
}

int main(int argc, const char** argv) {
    assert(argc >= 2);
    setup();
    assert(anguloServoGrados == AnguloCerraduraCerradaGrados);
    const std::string caso = argv[1];
    if (caso == "ganada") {
        assert(argc == 4);
        ganar(argv[2], argv[3]);
    } else if (caso == "fallo-memoria" || caso == "fallo-luz") {
        perderPorErrores(caso == "fallo-memoria");
    } else if (caso == "tiempo") {
        perderPorTiempo();
    } else {
        assert(caso == "reinicio");
        reiniciarYCambiarModo();
    }
}
