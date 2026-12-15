#pragma once

#include "Desafio.h"
#include "IndicadorLeds.h"
#include "Pulsador.h"

/** Presenta una secuencia acumulativa y comprueba la respuesta de cada ronda. */
class DesafioMemoria : public Desafio {
public:
    DesafioMemoria(IndicadorLeds& leds, Pulsador& rojo, Pulsador& amarillo, Pulsador& verde);

    void iniciar(const ParametrosJuego& parametros) override;
    void actualizar() override;
    void detener() override;
    ResultadoDesafio resultado() const override;
    const char* nombre() const override;
    uint8_t errores() const override;
    void escribirMetricas(MetricasDesafio& metricas) const override;

    uint8_t rondasCompletadas() const;

private:
    enum class Estado : uint8_t {
        Inactivo, MostrandoColor, PausaEntreColores, EsperandoLiberacion, RecibiendoRespuesta
    };

    static constexpr uint8_t CantidadColores = 3;
    static constexpr uint8_t LongitudMaximaSecuencia = 7;

    IndicadorLeds& leds_;
    Pulsador* pulsadores_[CantidadColores];
    ColorLed secuencia_[LongitudMaximaSecuencia];
    uint8_t rondasNecesarias_ = 0;
    uint16_t duracionColorMs_ = 0;
    uint8_t erroresPermitidos_ = 0;
    uint8_t rondasCompletadas_ = 0;
    uint8_t errores_ = 0;
    uint32_t aciertos_ = 0;
    uint32_t cantidadTiemposRespuesta_ = 0;
    uint64_t sumaTiemposRespuestaMs_ = 0;
    uint8_t posicion_ = 0;
    uint32_t inicioEstadoMs_ = 0;
    Estado estado_ = Estado::Inactivo;
    ResultadoDesafio resultado_ = ResultadoDesafio::EnCurso;

    void empezarRondaNueva(uint32_t ahoraMs);
    void presentarRonda(uint32_t ahoraMs);
    void mostrarColor(uint32_t ahoraMs);
    void terminarColor(uint32_t ahoraMs);
    void prepararRespuesta(uint32_t ahoraMs);
    void actualizarRespuesta(uint32_t ahoraMs);
    void esperarLiberacion(uint32_t ahoraMs);
    void comprobarRespuesta(uint32_t ahoraMs);
    void registrarError(uint32_t ahoraMs);
    void terminar(ResultadoDesafio resultado);
};
