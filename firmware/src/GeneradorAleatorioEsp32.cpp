#include "GeneradorAleatorioEsp32.h"

#include <esp_system.h>

uint32_t GeneradorAleatorioEsp32::numeroMenorQue(uint32_t limite) {
    // Con limites tan chicos (3 desafios), el sesgo del modulo sobre 2^32 valores es despreciable.
    return esp_random() % limite;
}
