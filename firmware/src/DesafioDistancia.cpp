#include "DesafioDistancia.h"

#include <algorithm>
#include <cstdlib>

#include <Arduino.h>
#include <esp_system.h>

namespace {

constexpr uint8_t SeparacionMinimaCm = 5;
constexpr uint32_t IntervaloMaximoEntreMuestrasMs = 200;
constexpr uint32_t MilimetrosPorCentimetro = 10;
constexpr size_t CantidadDistancias =
    DistanciaObjetivoMaximaCm - DistanciaObjetivoMinimaCm + 1;

}

DesafioDistancia::DesafioDistancia(SensorDistancia& sensor, IndicadorLeds& leds)
    : sensor_(sensor), leds_(leds) {}

void DesafioDistancia::iniciar(const ParametrosJuego& parametros) {
    cantidadObjetivos_ = std::min(parametros.objetivosDistancia, uint8_t{MaximoObjetivos});
    toleranciaCm_ = parametros.toleranciaCm;
    estabilidadMs_ = parametros.estabilidadDistanciaMs;
    objetivos_[0] = ObjetivoDistancia(parametros.distanciaObjetivoCm);
    for (uint8_t indice = 1; indice < cantidadObjetivos_; ++indice) {
        objetivos_[indice] = ObjetivoDistancia(sortearObjetivo(indice));
    }
    objetivosLogrados_ = 0;
    perdidasEstabilidad_ = 0;
    sumaErrorLogradoMm_ = 0;
    muestrasLogradas_ = 0;
    resultado_ = ResultadoDesafio::EnCurso;
    estaActivo_ = cantidadObjetivos_ > 0;
    iniciarObjetivo(millis());
}

uint8_t DesafioDistancia::sortearObjetivo(uint8_t cantidadPrevios) const {
    // Con hasta dos objetivos previos siempre quedan candidatos. No se repite el sorteo.
    uint8_t candidatosCm[CantidadDistancias];
    uint8_t cantidadCandidatos = 0;
    for (uint8_t candidatoCm = DistanciaObjetivoMinimaCm;
         candidatoCm <= DistanciaObjetivoMaximaCm; ++candidatoCm) {
        if (estaSeparadoDeLosPrevios(candidatoCm, cantidadPrevios)) {
            candidatosCm[cantidadCandidatos++] = candidatoCm;
        }
    }
    return candidatosCm[esp_random() % cantidadCandidatos];
}

bool DesafioDistancia::estaSeparadoDeLosPrevios(uint8_t candidatoCm,
                                               uint8_t cantidadPrevios) const {
    for (uint8_t indice = 0; indice < cantidadPrevios; ++indice) {
        if (std::abs(candidatoCm - objetivos_[indice].objetivoCm) < SeparacionMinimaCm) {
            return false;
        }
    }
    return true;
}

void DesafioDistancia::iniciarObjetivo(uint32_t ahoraMs) {
    inicioObjetivoMs_ = ahoraMs;
    estaEstable_ = false;
    limpiarMediana();
    leds_.apagarTodos();
}

void DesafioDistancia::limpiarMediana() {
    cantidadMuestras_ = 0;
    siguienteMuestra_ = 0;
}

void DesafioDistancia::actualizar() {
    if (!estaActivo_ || !sensor_.actualizar()) {
        return;
    }
    const uint32_t ahoraMs = millis();
    if (ahoraMs - ultimaMuestraMs_ > IntervaloMaximoEntreMuestrasMs) {
        interrumpirEstabilidad();
        limpiarMediana();
        leds_.apagarTodos();
    }
    ultimaMuestraMs_ = ahoraMs;
    if (sensor_.estadoMedicion() != EstadoMedicionDistancia::Valida) {
        interrumpirEstabilidad();
        limpiarMediana();
        leds_.apagarTodos();
        return;
    }

    muestrasCm_[siguienteMuestra_] = sensor_.ultimaDistanciaValidaCm();
    siguienteMuestra_ = (siguienteMuestra_ + 1) % TamanoMediana;
    if (cantidadMuestras_ < TamanoMediana) {
        ++cantidadMuestras_;
    }
    if (cantidadMuestras_ == TamanoMediana) {
        uint16_t ordenadasCm[] = {muestrasCm_[0], muestrasCm_[1], muestrasCm_[2]};
        std::sort(ordenadasCm, ordenadasCm + TamanoMediana);
        procesarMedida(ordenadasCm[TamanoMediana / 2], ahoraMs);
    }
}

void DesafioDistancia::interrumpirEstabilidad() {
    if (estaEstable_) {
        ++perdidasEstabilidad_;
        estaEstable_ = false;
    }
}

void DesafioDistancia::procesarMedida(uint16_t medidaCm, uint32_t ahoraMs) {
    const int desviacionCm = medidaCm - objetivos_[objetivosLogrados_].objetivoCm;
    const int errorCm = std::abs(desviacionCm);
    if (errorCm > toleranciaCm_) {
        interrumpirEstabilidad();
        leds_.encender(desviacionCm < 0 ? ColorLed::Rojo : ColorLed::Amarillo);
        return;
    }
    if (!estaEstable_) {
        estaEstable_ = true;
        inicioEstabilidadMs_ = ahoraMs;
        sumaErrorEstableMm_ = 0;
        muestrasEstables_ = 0;
        leds_.encender(ColorLed::Verde);
    }
    sumaErrorEstableMm_ += errorCm * MilimetrosPorCentimetro;
    ++muestrasEstables_;
    if (ahoraMs - inicioEstabilidadMs_ >= estabilidadMs_) {
        completarObjetivo(medidaCm, ahoraMs);
    }
}

void DesafioDistancia::completarObjetivo(uint16_t medidaCm, uint32_t ahoraMs) {
    ObjetivoDistancia& objetivo = objetivos_[objetivosLogrados_++];
    objetivo.medidaCm = medidaCm;
    objetivo.tiempoMs = ahoraMs - inicioObjetivoMs_;
    sumaErrorLogradoMm_ += sumaErrorEstableMm_;
    muestrasLogradas_ += muestrasEstables_;
    if (objetivosLogrados_ == cantidadObjetivos_) {
        resultado_ = ResultadoDesafio::Superado;
        detener();
        return;
    }
    iniciarObjetivo(ahoraMs);
}

void DesafioDistancia::detener() {
    estaActivo_ = false;
    leds_.apagarTodos();
}

ResultadoDesafio DesafioDistancia::resultado() const {
    return resultado_;
}

const char* DesafioDistancia::nombre() const {
    return "distancia";
}

void DesafioDistancia::escribirMetricas(MetricasDesafio& metricas) const {
    uint64_t sumaTiemposMs = 0;
    for (uint8_t indice = 0; indice < objetivosLogrados_; ++indice) {
        sumaTiemposMs += objetivos_[indice].tiempoMs;
    }
    const uint32_t tiempoMedioMs = objetivosLogrados_ ? sumaTiemposMs / objetivosLogrados_ : 0;
    const uint32_t errorMedioMm = muestrasLogradas_ ? sumaErrorLogradoMm_ / muestrasLogradas_ : 0;
    metricas.agregar("objetivosLogrados", objetivosLogrados_);
    metricas.agregar("errorMedioMm", errorMedioMm);
    metricas.agregar("tiempoMedioObjetivoMs", tiempoMedioMs);
    metricas.agregar("perdidasEstabilidad", perdidasEstabilidad_);
}
