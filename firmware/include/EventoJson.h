#pragma once

#include <stddef.h>
#include <stdint.h>

#include "EventoCaja.h"

/**
 * Arma el JSON de un evento para el tema caja-enigmas/<thing>/eventos (docs/contratos.md,
 * seccion 3.2). No depende de Arduino: se prueba en la PC (firmware/test/test_evento_json).
 *
 * Cada tipo lleva solo sus campos: la Lambda de almacenamiento valida todos los campos que
 * llegan, y un campo de mas con un valor fuera de rango haria descartar el evento entero.
 */
class EventoJson {
public:
    // El evento mas largo (un desafio con 6 metricas y todos los valores al maximo) ocupa
    // unos 470 bytes; test_evento_json comprueba que entra.
    static constexpr size_t TamanoMaximo = 512;

    // seq es el identificador del mensaje (seccion 3.4). tsObjeto es la hora del evento en
    // ISO-8601 UTC con ms, o nullptr si no hay hora NTP: en ese caso se omite.
    // Devuelve false si el JSON no entra en el destino.
    static bool escribir(const EventoCaja& evento, uint32_t seq, const char* tsObjeto,
                         char* destino, size_t capacidad);

    static const char* textoTipo(TipoEvento tipo);
    static const char* textoOrigen(OrigenEvento origen);
    static const char* textoMotivo(MotivoPerdida motivo);
};
