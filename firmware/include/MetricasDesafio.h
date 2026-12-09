#pragma once

#include <stddef.h>
#include <stdint.h>

/** Una metrica de un juego: su nombre en el evento y su valor (docs/contratos.md, seccion 3.2). */
struct MetricaDesafio {
    const char* nombre = nullptr;  // Cadena literal: no se copia.
    uint32_t valor = 0;
};

/**
 * Metricas que escribe un desafio al terminar un intento, para los eventos desafio_superado y
 * desafio_fallado (contrato, secciones 3.2 y 10). Cada juego elige sus claves, p. ej.
 * "reaccionMediaMs" en Light Reflex.
 *
 * Tiene lugar fijo para no usar memoria dinamica. No depende de Arduino.
 */
class MetricasDesafio {
public:
    static constexpr size_t Capacidad = 6;
    // Mismo tope que duracionMs: un valor mas grande se informa saturado, no se descarta.
    static constexpr uint32_t ValorMaximo = 3600000UL;

    // Devuelve false, sin agregar nada, si el nombre es nulo o vacio, o si ya no hay lugar.
    bool agregar(const char* nombre, uint32_t valor) {
        if (nombre == nullptr || nombre[0] == '\0' || cantidad_ >= Capacidad) {
            return false;
        }
        metricas_[cantidad_].nombre = nombre;
        metricas_[cantidad_].valor = valor > ValorMaximo ? ValorMaximo : valor;
        ++cantidad_;
        return true;
    }

    size_t cantidad() const { return cantidad_; }

    // indice tiene que ser menor que cantidad().
    const MetricaDesafio& en(size_t indice) const { return metricas_[indice]; }

private:
    MetricaDesafio metricas_[Capacidad];
    size_t cantidad_ = 0;
};
