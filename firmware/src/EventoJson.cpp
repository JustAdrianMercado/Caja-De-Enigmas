#include "EventoJson.h"

#include <ArduinoJson.h>

#include "EstadoShadow.h"
#include "ParametrosJuego.h"

namespace {

// --- Grupos de campos que comparten varios tipos ---------------------------------------------

void agregarDatosDeLaPartida(const EventoCaja& evento, JsonObject json) {
    json["idPartida"] = evento.idPartida;
    json["jugador"] = evento.jugador != nullptr ? evento.jugador : JugadorPorDefecto;
    json["dificultad"] = ParametrosJuego::textoDificultad(evento.dificultad);
}

void agregarDesafioYEtapa(const EventoCaja& evento, JsonObject json) {
    json["desafio"] = evento.desafio;
    json["etapa"] = evento.etapa;
}

void agregarMetricas(const MetricasDesafio& metricas, JsonObject json) {
    JsonObject objeto = json["metricas"].to<JsonObject>();  // Vacio con los juegos de la P4.
    for (size_t indice = 0; indice < metricas.cantidad(); ++indice) {
        const MetricaDesafio& metrica = metricas.en(indice);
        objeto[metrica.nombre] = metrica.valor;
    }
}

// Lo que tienen en comun partida_resuelta y partida_perdida (seccion 3.2).
void agregarResumenDelFinal(const EventoCaja& evento, JsonObject json) {
    json["duracionMs"] = evento.duracionMs;
    json["desafiosCompletados"] = evento.desafiosCompletados;
    json["errores"] = evento.errores;
    json["tiempoRestanteS"] = evento.tiempoRestanteS;
}

// --- Un agregador por tipo, en el orden de la tabla del contrato ----------------------------

void agregarInicio(const EventoCaja& evento, JsonObject json) {
    agregarDatosDeLaPartida(evento, json);
    json["origen"] = EventoJson::textoOrigen(evento.origen);
    // El orden solo se informa completo: con un nombre faltante, la Lambda lo descartaria.
    for (const char* nombre : evento.orden) {
        if (nombre == nullptr) {
            return;
        }
    }
    JsonArray orden = json["orden"].to<JsonArray>();
    for (const char* nombre : evento.orden) {
        orden.add(nombre);
    }
}

void agregarSuperado(const EventoCaja& evento, JsonObject json) {
    agregarDatosDeLaPartida(evento, json);
    agregarDesafioYEtapa(evento, json);
    json["duracionMs"] = evento.duracionMs;
    json["intentos"] = evento.intentos;
    json["errores"] = evento.errores;
    agregarMetricas(evento.metricas, json);
}

void agregarFallado(const EventoCaja& evento, JsonObject json) {
    agregarDatosDeLaPartida(evento, json);
    agregarDesafioYEtapa(evento, json);
    json["intentos"] = evento.intentos;
    json["errores"] = evento.errores;
    agregarMetricas(evento.metricas, json);
}

void agregarResuelta(const EventoCaja& evento, JsonObject json) {
    agregarDatosDeLaPartida(evento, json);
    agregarResumenDelFinal(evento, json);
}

void agregarPerdida(const EventoCaja& evento, JsonObject json) {
    agregarDatosDeLaPartida(evento, json);
    json["motivo"] = EventoJson::textoMotivo(evento.motivo);
    agregarDesafioYEtapa(evento, json);
    agregarResumenDelFinal(evento, json);
}

void agregarCerradura(const EventoCaja& evento, JsonObject json) {
    json["cerradura"] = EstadoShadow::textoCerradura(evento.cerradura);
    json["origen"] = EventoJson::textoOrigen(evento.origen);
}

void agregarCamposDelTipo(const EventoCaja& evento, JsonObject json) {
    switch (evento.tipo) {
        case TipoEvento::PartidaIniciada:
            agregarInicio(evento, json);
            break;
        case TipoEvento::DesafioSuperado:
            agregarSuperado(evento, json);
            break;
        case TipoEvento::DesafioFallado:
            agregarFallado(evento, json);
            break;
        case TipoEvento::PartidaResuelta:
            agregarResuelta(evento, json);
            break;
        case TipoEvento::PartidaPerdida:
            agregarPerdida(evento, json);
            break;
        case TipoEvento::Cerradura:
            agregarCerradura(evento, json);
            break;
    }
}

}  // namespace

bool EventoJson::escribir(const EventoCaja& evento, uint32_t seq, const char* tsObjeto,
                          char* destino, size_t capacidad) {
    if (destino == nullptr || capacidad == 0) {
        return false;
    }
    JsonDocument documento;
    JsonObject json = documento.to<JsonObject>();
    json["tipo"] = textoTipo(evento.tipo);
    json["seq"] = seq;
    agregarCamposDelTipo(evento, json);
    if (tsObjeto != nullptr) {
        json["tsObjeto"] = tsObjeto;
    }

    // measureJson no cuenta el terminador: hace falta un byte mas.
    if (measureJson(documento) >= capacidad) {
        return false;
    }
    serializeJson(documento, destino, capacidad);
    return true;
}

const char* EventoJson::textoTipo(TipoEvento tipo) {
    switch (tipo) {
        case TipoEvento::DesafioSuperado:
            return "desafio_superado";
        case TipoEvento::DesafioFallado:
            return "desafio_fallado";
        case TipoEvento::PartidaResuelta:
            return "partida_resuelta";
        case TipoEvento::PartidaPerdida:
            return "partida_perdida";
        case TipoEvento::Cerradura:
            return "cerradura";
        case TipoEvento::PartidaIniciada:
        default:
            return "partida_iniciada";
    }
}

const char* EventoJson::textoOrigen(OrigenEvento origen) {
    switch (origen) {
        case OrigenEvento::Voz:
            return "voz";
        case OrigenEvento::Nube:
            return "nube";
        case OrigenEvento::Edge:
        default:
            return "edge";
    }
}

const char* EventoJson::textoMotivo(MotivoPerdida motivo) {
    return motivo == MotivoPerdida::Tiempo ? "tiempo" : "errores";
}
