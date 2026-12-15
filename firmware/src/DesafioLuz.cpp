#include "DesafioLuz.h"

#include <Arduino.h>
#include <esp_random.h>

namespace {

constexpr uint32_t EsperaMinimaMs = 1500;
constexpr uint32_t EsperaMaximaMs = 4000;
constexpr uint32_t DuracionEnganoMs = 200;
constexpr uint32_t MargenEnganoMs = 200;
constexpr uint32_t DuracionResultadoMs = 500;
constexpr uint32_t DuracionRecuperacionMs = 200;
constexpr uint32_t IntervaloMaximoMuestrasRecuperacionMs = 200;

uint32_t sortearEntre(uint32_t minimo, uint32_t maximo) {
    return minimo + esp_random() % (maximo - minimo + 1);
}

}

DesafioLuz::DesafioLuz(SensorLuz& sensor, IndicadorLeds& leds) : sensor_(sensor), leds_(leds) {}

void DesafioLuz::iniciar(const ParametrosJuego& parametros) {
    aciertosNecesarios_ = parametros.aciertosLuz;
    ventanaReaccionMs_ = parametros.ventanaReaccionMs;
    umbralLuzPorcentaje_ = parametros.umbralLuzPorcentaje;
    erroresPermitidos_ = parametros.erroresPermitidos;
    hayLucesEnganosas_ = parametros.hayLucesEnganosas;
    aciertos_ = 0;
    anticipaciones_ = 0;
    tardias_ = 0;
    sumaReaccionesMs_ = 0;
    reaccionMinimaMs_ = 0;
    reaccionMaximaMs_ = 0;
    resultado_ = ResultadoDesafio::EnCurso;
    sensor_.actualizar();
    empezarCiclo(sensor_.luzPorcentaje());
}

void DesafioLuz::actualizar() {
    if (estado_ == Estado::Inactivo) {
        return;
    }

    sensor_.actualizar();
    const uint8_t luzPorcentaje = sensor_.luzPorcentaje();
    const uint32_t ahoraMs = millis();
    switch (estado_) {
        case Estado::Espera:
        case Estado::Engano:
            atenderEspera(luzPorcentaje, ahoraMs);
            break;
        case Estado::Reaccion:
            atenderReaccion(luzPorcentaje, ahoraMs);
            break;
        case Estado::Resultado:
            atenderResultado(luzPorcentaje, ahoraMs);
            break;
        case Estado::Recuperacion:
            atenderRecuperacion(luzPorcentaje, ahoraMs);
            break;
        case Estado::Inactivo:
            break;
    }
}

void DesafioLuz::detener() {
    estado_ = Estado::Inactivo;
    leds_.apagarTodos();
}

ResultadoDesafio DesafioLuz::resultado() const {
    return resultado_;
}

const char* DesafioLuz::nombre() const {
    return "luz";
}

uint8_t DesafioLuz::errores() const {
    return anticipaciones_ + tardias_;
}

void DesafioLuz::escribirMetricas(MetricasDesafio& metricas) const {
    metricas.agregar("aciertos", aciertos_);
    metricas.agregar("reaccionMediaMs", aciertos_ == 0 ? 0 : sumaReaccionesMs_ / aciertos_);
    metricas.agregar("reaccionMinimaMs", reaccionMinimaMs_);
    metricas.agregar("reaccionMaximaMs", reaccionMaximaMs_);
    metricas.agregar("anticipaciones", anticipaciones_);
    metricas.agregar("tardias", tardias_);
}

uint8_t DesafioLuz::aciertos() const {
    return aciertos_;
}

uint8_t DesafioLuz::luzBasePorcentaje() const {
    return luzBasePorcentaje_;
}

uint16_t DesafioLuz::umbralEfectivoPorcentaje() const {
    return luzBasePorcentaje_ + umbralLuzPorcentaje_;
}

void DesafioLuz::empezarCiclo(uint8_t luzPorcentaje) {
    luzBasePorcentaje_ = luzPorcentaje;
    duracionEsperaMs_ = sortearEntre(EsperaMinimaMs, EsperaMaximaMs);
    // Normal y difícil tienen una posibilidad entre dos de mostrar un engaño.
    hayEnganoPendiente_ = hayLucesEnganosas_ && sortearEntre(0, 1) == 0;
    if (hayEnganoPendiente_) {
        instanteEnganoEnEsperaMs_ = sortearEntre(
            MargenEnganoMs, duracionEsperaMs_ - DuracionEnganoMs - MargenEnganoMs);
    }
    estado_ = Estado::Espera;
    leds_.encender(ColorLed::Rojo);
    inicioFaseMs_ = millis();
}

void DesafioLuz::atenderEspera(uint8_t luzPorcentaje, uint32_t ahoraMs) {
    // Esta muestra precede al verde, aunque ya haya vencido el reloj de espera.
    if (luzPorcentaje >= umbralEfectivoPorcentaje()) {
        ++anticipaciones_;
        mostrarResultado();
        return;
    }

    const uint32_t esperaTranscurridaMs = ahoraMs - inicioFaseMs_;
    if (esperaTranscurridaMs >= duracionEsperaMs_) {
        estado_ = Estado::Reaccion;
        leds_.encender(ColorLed::Verde);
        inicioFaseMs_ = millis();
        return;
    }
    atenderEngano(ahoraMs, esperaTranscurridaMs);
}

void DesafioLuz::atenderEngano(uint32_t ahoraMs, uint32_t esperaTranscurridaMs) {
    if (estado_ == Estado::Engano) {
        if (ahoraMs - inicioEnganoMs_ >= DuracionEnganoMs) {
            estado_ = Estado::Espera;
            leds_.encender(ColorLed::Rojo);
        }
        return;
    }
    if (!hayEnganoPendiente_ || esperaTranscurridaMs < instanteEnganoEnEsperaMs_) {
        return;
    }
    hayEnganoPendiente_ = false;
    // Si el loop llegó tarde, omite el engaño antes de retrasar la señal verde.
    if (duracionEsperaMs_ - esperaTranscurridaMs < DuracionEnganoMs + MargenEnganoMs) {
        return;
    }
    estado_ = Estado::Engano;
    leds_.encender(ColorLed::Amarillo);
    inicioEnganoMs_ = millis();
}

void DesafioLuz::atenderReaccion(uint8_t luzPorcentaje, uint32_t ahoraMs) {
    const uint32_t reaccionMs = ahoraMs - inicioFaseMs_;
    if (reaccionMs >= ventanaReaccionMs_) {
        ++tardias_;
        mostrarResultado();
        return;
    }
    if (luzPorcentaje >= umbralEfectivoPorcentaje()) {
        registrarAcierto(reaccionMs);
        mostrarResultado();
    }
}

void DesafioLuz::registrarAcierto(uint32_t reaccionMs) {
    if (aciertos_ == 0 || reaccionMs < reaccionMinimaMs_) {
        reaccionMinimaMs_ = reaccionMs;
    }
    if (reaccionMs > reaccionMaximaMs_) {
        reaccionMaximaMs_ = reaccionMs;
    }
    ++aciertos_;
    sumaReaccionesMs_ += reaccionMs;
}

void DesafioLuz::mostrarResultado() {
    estado_ = Estado::Resultado;
    leds_.encender(ColorLed::Amarillo);
    inicioFaseMs_ = millis();
}

void DesafioLuz::atenderResultado(uint8_t luzPorcentaje, uint32_t ahoraMs) {
    if (ahoraMs - inicioFaseMs_ < DuracionResultadoMs) {
        return;
    }

    // El orquestador puede cambiar de desafío al recibir un resultado terminal.
    if (aciertos_ >= aciertosNecesarios_) {
        resultado_ = ResultadoDesafio::Superado;
        detener();
        return;
    }
    if (errores() > erroresPermitidos_) {
        resultado_ = ResultadoDesafio::Fallado;
        detener();
        return;
    }
    estado_ = Estado::Recuperacion;
    estaCercaDeLaBase_ = false;
    leds_.apagarTodos();
    atenderRecuperacion(luzPorcentaje, ahoraMs);
}

void DesafioLuz::atenderRecuperacion(uint8_t luzPorcentaje, uint32_t ahoraMs) {
    const uint16_t limiteRecuperacionPorcentaje = luzBasePorcentaje_ + umbralLuzPorcentaje_ / 2;
    if (luzPorcentaje > limiteRecuperacionPorcentaje) {
        estaCercaDeLaBase_ = false;
        return;
    }

    // Un hueco de muestreo largo no acredita que la luz se haya mantenido baja.
    if (!estaCercaDeLaBase_ ||
        ahoraMs - ultimaMuestraCercaDeLaBaseMs_ > IntervaloMaximoMuestrasRecuperacionMs) {
        estaCercaDeLaBase_ = true;
        inicioFaseMs_ = ahoraMs;
    }
    ultimaMuestraCercaDeLaBaseMs_ = ahoraMs;
    if (ahoraMs - inicioFaseMs_ >= DuracionRecuperacionMs) {
        empezarCiclo(luzPorcentaje);
    }
}
