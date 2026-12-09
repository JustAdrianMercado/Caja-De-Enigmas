#pragma once

#include <stdint.h>

/**
 * Fuente de numeros al azar para la partida (docs/contratos.md, seccion 9.2).
 *
 * Es una interfaz para que PartidaEnigmas no dependa de Arduino: en el ESP32 la implementa
 * GeneradorAleatorioEsp32, y en los tests de la PC un generador falso que devuelve valores
 * elegidos, asi cada orden de desafios se puede probar sin depender del azar.
 */
class GeneradorAleatorio {
public:
    virtual ~GeneradorAleatorio() = default;

    // Un entero entre 0 y limite - 1, ambos incluidos. limite siempre es mayor que 0.
    virtual uint32_t numeroMenorQue(uint32_t limite) = 0;
};
