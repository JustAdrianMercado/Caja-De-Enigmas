#pragma once

#include <stdint.h>

#include "MetricasDesafio.h"
#include "ParametrosJuego.h"
#include "TiposCaja.h"

// Rangos del contrato para los eventos (seccion 3.2). El ESP32 satura en estos valores para
// que la Lambda de almacenamiento no descarte un evento por una partida muy larga.
constexpr uint32_t DuracionMaximaInformadaMs = 3600000UL;  // 1 h.
constexpr uint8_t IntentosMaximosInformados = 99;
constexpr uint8_t ErroresMaximosInformados = 99;

// Una partida tiene siempre los tres desafios, en el orden que se sortea al iniciarla.
constexpr uint8_t CantidadDesafiosPartida = 3;

// Eventos que publica el ESP32 en caja-enigmas/<thing>/eventos. Las pistas las publica la
// Lambda de la skill, por eso no estan aca. La NVS no los guarda: se pueden reordenar.
enum class TipoEvento : uint8_t {
    PartidaIniciada,
    DesafioSuperado,
    DesafioFallado,
    PartidaResuelta,
    PartidaPerdida,
    Cerradura
};

/**
 * Un evento de la caja, todavia sin formato JSON ni seq (docs/contratos.md, seccion 3.2).
 *
 * Los eventos de la partida llevan siempre idPartida, jugador y dificultad. Ademas:
 * - PartidaIniciada: origen y orden.
 * - DesafioSuperado: desafio, etapa, duracionMs, intentos, errores y metricas.
 * - DesafioFallado: desafio, etapa, intentos, errores y metricas.
 * - PartidaResuelta: duracionMs, desafiosCompletados, errores y tiempoRestanteS.
 * - PartidaPerdida: lo mismo que PartidaResuelta, mas motivo, desafio y etapa.
 * - Cerradura (no es de la partida): solo cerradura y origen.
 */
struct EventoCaja {
    TipoEvento tipo = TipoEvento::PartidaIniciada;
    uint32_t idPartida = 0;
    const char* jugador = nullptr;  // Cadena de PartidaEnigmas; se copia al armar el JSON.
    Dificultad dificultad = DificultadPorDefecto;
    OrigenEvento origen = OrigenEvento::Edge;
    const char* orden[CantidadDesafiosPartida] = {};  // nombre() de cada desafio.
    const char* desafio = nullptr;  // nombre() del desafio: una cadena que nunca se libera.
    uint8_t etapa = 0;              // 1 a 3; 0 = no corresponde.
    uint32_t duracionMs = 0;
    uint8_t intentos = 0;
    uint8_t errores = 0;
    uint8_t desafiosCompletados = 0;
    uint16_t tiempoRestanteS = 0;
    MotivoPerdida motivo = MotivoPerdida::Errores;
    MetricasDesafio metricas;
    EstadoCerradura cerradura = EstadoCerradura::Cerrada;
};

/** Recibe los eventos de la partida: main.cpp mueve el servo y los publica; los tests los anotan. */
class ReceptorEventos {
public:
    virtual ~ReceptorEventos() = default;
    virtual void recibirEvento(const EventoCaja& evento) = 0;
};
