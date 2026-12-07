#pragma once

#include <stdint.h>

#include "GeneradorAleatorio.h"

/**
 * Generador de la placa: usa el generador de numeros aleatorios por hardware del ESP32
 * (esp_random), que no necesita semilla, asi cada arranque sortea ordenes distintos.
 */
class GeneradorAleatorioEsp32 : public GeneradorAleatorio {
public:
    uint32_t numeroMenorQue(uint32_t limite) override;
};
