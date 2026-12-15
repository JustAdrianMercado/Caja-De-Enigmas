#include <Arduino.h>
#include <string.h>

#include "CerraduraServo.h"
#include "ConfiguracionHardware.h"
#include "ConsolaSerial.h"
#include "DesafioDistancia.h"
#include "DesafioLuz.h"
#include "DesafioMemoria.h"
#include "EstadoShadow.h"
#include "EventoJson.h"
#include "GeneradorAleatorioEsp32.h"
#include "IndicadorLeds.h"
#include "PartidaEnigmas.h"
#include "Pulsador.h"
#include "SensorDistancia.h"
#include "SensorLuz.h"

namespace {

constexpr unsigned long VelocidadSerial = 115200;
constexpr uint32_t IntervaloEstadoMs = 1000;

/** Mueve la cerradura y presenta por Serial el mismo JSON que se publica por MQTT. */
class ReceptorDiagnostico : public ReceptorEventos {
public:
    explicit ReceptorDiagnostico(CerraduraServo& cerradura) : cerradura_(cerradura) {}

    void recibirEvento(const EventoCaja& evento) override {
        if (evento.tipo == TipoEvento::Cerradura) {
            cerradura_.aplicar(EstadoShadow::textoCerradura(evento.cerradura));
        }
        if (evento.tipo == TipoEvento::PartidaIniciada) {
            dificultadPartida_ = evento.dificultad;
        }

        // En este banco seq solo identifica eventos de la sesión Serial.
        char json[EventoJson::TamanoMaximo];
        if (EventoJson::escribir(evento, siguienteSeq_++, nullptr, json, sizeof(json))) {
            Serial.print(F("Evento: "));
            Serial.println(json);
        } else {
            Serial.println(F("El evento no entra en el buffer Serial."));
        }
    }

    Dificultad dificultadPartida() const { return dificultadPartida_; }

private:
    CerraduraServo& cerradura_;
    uint32_t siguienteSeq_ = 1;
    Dificultad dificultadPartida_ = DificultadPorDefecto;
};

Pulsador pulsadorRojo(PinPulsadorRojo);
Pulsador pulsadorAmarillo(PinPulsadorAmarillo);
Pulsador pulsadorVerde(PinPulsadorVerde);
Pulsador pulsadorInicio(PinPulsadorInicio);
IndicadorLeds leds(PinLedRojo, PinLedAmarillo, PinLedVerde);
SensorDistancia sensorDistancia(PinDistanciaTrig, PinDistanciaEcho);
SensorLuz sensorLuz(PinLdr);
CerraduraServo cerradura(PinServoCerradura, AnguloCerraduraCerradaGrados,
                         AnguloCerraduraAbiertaGrados);

DesafioMemoria memoria(leds, pulsadorRojo, pulsadorAmarillo, pulsadorVerde);
DesafioDistancia distancia(sensorDistancia, leds);
DesafioLuz luz(sensorLuz, leds);
const Desafio* const desafios[] = {&memoria, &distancia, &luz};
GeneradorAleatorioEsp32 generadorAleatorio;
ReceptorDiagnostico receptor(cerradura);
PartidaEnigmas partida(memoria, distancia, luz, receptor, &generadorAleatorio);
ConsolaSerial consola;
uint32_t ultimoEstadoMs = 0;

uint8_t erroresDelDesafioActivo() {
    for (const Desafio* desafio : desafios) {
        if (strcmp(desafio->nombre(), partida.desafioActual()) == 0) {
            return desafio->errores();
        }
    }
    return 0;
}

void mostrarEstado() {
    const ConfiguracionJuego& configuracion = partida.configuracion();
    ultimoEstadoMs = millis();
    Serial.printf("Estado: %s modo=%s desafio=%s dificultad=%s dificultadConfigurada=%s "
                  "tiempoRestanteS=%u erroresDesafioActivo=%u\n",
                  EstadoShadow::textoEstadoPartida(partida.estado()),
                  EstadoShadow::textoModo(configuracion.modo), partida.desafioActual(),
                  ParametrosJuego::textoDificultad(
                      partida.estado() == EstadoPartida::Esperando
                          ? configuracion.dificultad : receptor.dificultadPartida()),
                  ParametrosJuego::textoDificultad(configuracion.dificultad),
                  static_cast<unsigned>(partida.tiempoRestanteS(ultimoEstadoMs)),
                  static_cast<unsigned>(erroresDelDesafioActivo()));
}

void mostrarAyuda() {
    Serial.println(F("Comandos: facil, normal, dificil, iniciar, estado, juego, manual, abrir, cerrar."));
    Serial.println(F("El pulsador de inicio también comienza o reinicia una partida en modo juego."));
}

void moverCerraduraDesdeConsola(const char* comando) {
    if (!partida.configuracion().aceptaOrdenesDeCerradura()) {
        Serial.println(F("Consola: abrir y cerrar solo funcionan en modo manual."));
        return;
    }
    cerradura.aplicar(strcmp(comando, "abrir") == 0 ? "abierta" : "cerrada");
    Serial.println(cerradura.estaAbierta() ? F("Cerradura: abierta") : F("Cerradura: cerrada"));
}

void ejecutarComando(const char* comando) {
    ConfiguracionJuego configuracion = partida.configuracion();
    if (ParametrosJuego::leerDificultad(comando, configuracion.dificultad)) {
        partida.establecerConfiguracion(configuracion);
    } else if (strcmp(comando, "manual") == 0) {
        configuracion.modo = ModoCaja::Manual;
        partida.establecerConfiguracion(configuracion);
    } else if (strcmp(comando, "juego") == 0) {
        configuracion.modo = ModoCaja::Juego;
        partida.establecerConfiguracion(configuracion);
    } else if (strcmp(comando, "iniciar") == 0) {
        partida.pulsarInicio(millis());
    } else if (strcmp(comando, "abrir") == 0 || strcmp(comando, "cerrar") == 0) {
        moverCerraduraDesdeConsola(comando);
        return;
    } else if (strcmp(comando, "estado") != 0) {
        mostrarAyuda();
        return;
    }
    mostrarEstado();
}

}

void setup() {
    Serial.begin(VelocidadSerial);
    cerradura.iniciar();
    leds.iniciar();
    pulsadorRojo.iniciar();
    pulsadorAmarillo.iniciar();
    pulsadorVerde.iniciar();
    pulsadorInicio.iniciar();
    sensorDistancia.iniciar();
    sensorLuz.iniciar();
    mostrarAyuda();
    mostrarEstado();
}

void loop() {
    const char* desafioAnterior = partida.desafioActual();
    const EstadoPartida estadoAnterior = partida.estado();
    const uint32_t idPartidaAnterior = partida.idPartida();

    pulsadorInicio.actualizar();
    if (pulsadorInicio.fuePulsado()) {
        partida.pulsarInicio(millis());
    }
    partida.actualizar(millis());
    leds.actualizar();

    const bool cambioPartida = idPartidaAnterior != partida.idPartida() ||
                               estadoAnterior != partida.estado() ||
                               strcmp(desafioAnterior, partida.desafioActual()) != 0;
    const bool correspondeReporte = partida.estado() == EstadoPartida::EnCurso &&
        static_cast<uint32_t>(millis()) - ultimoEstadoMs >= IntervaloEstadoMs;
    if (cambioPartida || correspondeReporte) {
        mostrarEstado();
    }
    if (consola.leerComando()) {
        ejecutarComando(consola.comando());
    }
}
