#pragma once

#include <stdint.h>

#include "MetricasDesafio.h"
#include "ParametrosJuego.h"

enum class ResultadoDesafio : uint8_t { EnCurso, Superado, Fallado };

/**
 * Interfaz comun de los tres desafios (docs/contratos.md, seccion 10).
 *
 * PartidaEnigmas los encadena sin saber que hardware usa cada uno. Reglas para implementarla:
 * - Ningun metodo bloquea loop(): nada de delay(). Los tiempos se miden con millis(), y
 *   pulseIn del HC-SR04 tiene un limite de unos 25 ms, con una medicion cada 100 ms como maximo.
 * - Cada desafio maneja sus propios LEDs.
 * - El orden de los desafios se sortea en cada partida: ninguno supone cual se jugo antes.
 * - Superado y Fallado son finales: el resultado no cambia hasta el proximo iniciar().
 * - Un error no termina el intento: se cuenta en errores() y el juego sigue. El intento termina
 *   en Fallado cuando errores() supera parametros.erroresPermitidos.
 * - Despues de Superado o Fallado, PartidaEnigmas lee errores() y escribirMetricas() antes de
 *   volver a llamar a iniciar().
 */
class Desafio {
public:
    virtual ~Desafio() = default;

    // Empieza de cero. Copia los parametros que necesita: si la calibracion cambia por voz
    // durante la partida, se aplica recien en el proximo iniciar().
    virtual void iniciar(const ParametrosJuego& parametros) = 0;

    // Se llama en cada vuelta de loop() mientras el desafio esta activo.
    virtual void actualizar() = 0;

    // Se llama al abandonar la partida (paso a modo manual, reinicio o tiempo vencido): apaga
    // sus LEDs y deja de medir. Despues solo se vuelve a usar con iniciar().
    virtual void detener() = 0;

    // EnCurso antes de iniciar() y mientras el jugador no termina.
    virtual ResultadoDesafio resultado() const = 0;

    // "memoria", "distancia" o "luz", igual que en el Shadow y en los eventos.
    virtual const char* nombre() const = 0;

    // Errores del intento actual, contados desde el ultimo iniciar(). Los juegos de la P4 no
    // los cuentan: para ellos, PartidaEnigmas cuenta un error por cada Fallado.
    virtual uint8_t errores() const { return 0; }

    // Agrega las metricas del intento que termino (claves en el contrato, seccion 3.2).
    virtual void escribirMetricas(MetricasDesafio& /*metricas*/) const {}
};
