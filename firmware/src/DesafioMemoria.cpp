#include "DesafioMemoria.h"

#include <Arduino.h>
#include <esp_random.h>

namespace {

constexpr uint32_t DuracionPausaMs = 250;

}

DesafioMemoria::DesafioMemoria(IndicadorLeds& leds, Pulsador& rojo, Pulsador& amarillo,
                             Pulsador& verde)
    : leds_(leds), pulsadores_{&rojo, &amarillo, &verde} {}

void DesafioMemoria::iniciar(const ParametrosJuego& parametros) {
    const bool sonValidos = parametros.longitudSecuencia > 0 &&
                           parametros.longitudSecuencia <= LongitudMaximaSecuencia &&
                           parametros.duracionColorMs > 0;
    const ParametrosJuego vigentes = sonValidos ? parametros : ParametrosJuego::porDefecto();
    rondasNecesarias_ = vigentes.longitudSecuencia;
    duracionColorMs_ = vigentes.duracionColorMs;
    erroresPermitidos_ = vigentes.erroresPermitidos;
    rondasCompletadas_ = 0;
    errores_ = 0;
    aciertos_ = 0;
    cantidadTiemposRespuesta_ = 0;
    sumaTiemposRespuestaMs_ = 0;
    resultado_ = ResultadoDesafio::EnCurso;
    empezarRondaNueva(millis());
}

void DesafioMemoria::actualizar() {
    const uint32_t ahoraMs = millis();
    switch (estado_) {
        case Estado::MostrandoColor:
            if (ahoraMs - inicioEstadoMs_ >= duracionColorMs_) {
                terminarColor(ahoraMs);
            }
            break;
        case Estado::PausaEntreColores:
            if (ahoraMs - inicioEstadoMs_ >= DuracionPausaMs) {
                ++posicion_;
                mostrarColor(ahoraMs);
            }
            break;
        case Estado::EsperandoLiberacion:
        case Estado::RecibiendoRespuesta:
            actualizarRespuesta(ahoraMs);
            break;
        case Estado::Inactivo:
            break;
    }
}

void DesafioMemoria::detener() {
    estado_ = Estado::Inactivo;
    leds_.apagarTodos();
}

ResultadoDesafio DesafioMemoria::resultado() const {
    return resultado_;
}

const char* DesafioMemoria::nombre() const {
    return "memoria";
}

uint8_t DesafioMemoria::errores() const {
    return errores_;
}

void DesafioMemoria::escribirMetricas(MetricasDesafio& metricas) const {
    const uint32_t tiempoMedioMs = cantidadTiemposRespuesta_ == 0 ? 0 :
        static_cast<uint32_t>(sumaTiemposRespuestaMs_ / cantidadTiemposRespuesta_);
    metricas.agregar("rondaMaxima", rondasCompletadas_);
    metricas.agregar("aciertos", aciertos_);
    metricas.agregar("tiempoRespuestaMedioMs", tiempoMedioMs);
}

uint8_t DesafioMemoria::rondasCompletadas() const {
    return rondasCompletadas_;
}

void DesafioMemoria::empezarRondaNueva(uint32_t ahoraMs) {
    // Las rondas previas ya fijaron el prefijo. Solo se sortea el color nuevo.
    secuencia_[rondasCompletadas_] = static_cast<ColorLed>(esp_random() % CantidadColores);
    presentarRonda(ahoraMs);
}

void DesafioMemoria::presentarRonda(uint32_t ahoraMs) {
    posicion_ = 0;
    mostrarColor(ahoraMs);
}

void DesafioMemoria::mostrarColor(uint32_t ahoraMs) {
    leds_.encender(secuencia_[posicion_]);
    estado_ = Estado::MostrandoColor;
    inicioEstadoMs_ = ahoraMs;
}

void DesafioMemoria::terminarColor(uint32_t ahoraMs) {
    leds_.apagarTodos();
    if (posicion_ == rondasCompletadas_) {
        prepararRespuesta(ahoraMs);
        return;
    }
    estado_ = Estado::PausaEntreColores;
    inicioEstadoMs_ = ahoraMs;
}

void DesafioMemoria::prepararRespuesta(uint32_t ahoraMs) {
    posicion_ = 0;
    // Descarta pulsaciones anteriores y toma como referencia el estado fisico actual.
    for (Pulsador* pulsador : pulsadores_) {
        pulsador->iniciar();
    }
    estado_ = Estado::EsperandoLiberacion;
    esperarLiberacion(ahoraMs);
}

void DesafioMemoria::actualizarRespuesta(uint32_t ahoraMs) {
    for (Pulsador* pulsador : pulsadores_) {
        pulsador->actualizar();
    }

    if (estado_ == Estado::EsperandoLiberacion) {
        esperarLiberacion(ahoraMs);
        return;
    }
    comprobarRespuesta(ahoraMs);
}

void DesafioMemoria::esperarLiberacion(uint32_t ahoraMs) {
    bool estanLiberados = true;
    for (Pulsador* pulsador : pulsadores_) {
        pulsador->fuePulsado();
        estanLiberados = estanLiberados && pulsador->estaLiberado();
    }
    if (estanLiberados) {
        estado_ = Estado::RecibiendoRespuesta;
        inicioEstadoMs_ = ahoraMs;
    }
}

void DesafioMemoria::comprobarRespuesta(uint32_t ahoraMs) {
    uint8_t colorPulsado = CantidadColores;
    for (uint8_t indice = 0; indice < CantidadColores; ++indice) {
        if (!pulsadores_[indice]->fuePulsado()) {
            continue;
        }
        if (colorPulsado != CantidadColores) {
            // Dos pulsaciones aceptadas en la misma vuelta no tienen un orden verificable.
            registrarError(ahoraMs);
            return;
        }
        colorPulsado = indice;
    }

    if (colorPulsado == CantidadColores) {
        return;
    }
    if (static_cast<ColorLed>(colorPulsado) != secuencia_[posicion_]) {
        registrarError(ahoraMs);
        return;
    }

    ++aciertos_;
    if (posicion_ == 0) {
        sumaTiemposRespuestaMs_ += ahoraMs - inicioEstadoMs_;
        ++cantidadTiemposRespuesta_;
    }
    ++posicion_;
    if (posicion_ <= rondasCompletadas_) {
        return;
    }

    ++rondasCompletadas_;
    if (rondasCompletadas_ == rondasNecesarias_) {
        terminar(ResultadoDesafio::Superado);
        return;
    }
    empezarRondaNueva(ahoraMs);
}

void DesafioMemoria::registrarError(uint32_t ahoraMs) {
    ++errores_;
    if (errores_ > erroresPermitidos_) {
        terminar(ResultadoDesafio::Fallado);
        return;
    }
    presentarRonda(ahoraMs);
}

void DesafioMemoria::terminar(ResultadoDesafio resultado) {
    resultado_ = resultado;
    detener();
}
