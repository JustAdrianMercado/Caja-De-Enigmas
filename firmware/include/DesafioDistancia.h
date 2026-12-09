#pragma once

#include "Desafio.h"
#include "IndicadorLeds.h"
#include "SensorDistancia.h"

/** Datos de un objetivo para el banco Serial; los eventos llevan los agregados. */
struct ObjetivoDistancia {
    ObjetivoDistancia() = default;
    explicit ObjetivoDistancia(uint8_t distanciaCm) : objetivoCm(distanciaCm) {}

    uint8_t objetivoCm = 0;
    uint16_t medidaCm = 0;
    uint32_t tiempoMs = 0;
};

/** Guia al jugador por varios objetivos y mide la estabilidad con el HC-SR04. */
class DesafioDistancia : public Desafio {
public:
    DesafioDistancia(SensorDistancia& sensor, IndicadorLeds& leds);

    void iniciar(const ParametrosJuego& parametros) override;
    void actualizar() override;
    void detener() override;
    ResultadoDesafio resultado() const override;
    const char* nombre() const override;
    void escribirMetricas(MetricasDesafio& metricas) const override;

    uint8_t cantidadObjetivos() const { return cantidadObjetivos_; }
    uint8_t objetivosLogrados() const { return objetivosLogrados_; }
    // indice debe ser menor que cantidadObjetivos().
    const ObjetivoDistancia& objetivoEn(uint8_t indice) const { return objetivos_[indice]; }

private:
    static constexpr uint8_t MaximoObjetivos = 3;
    static constexpr uint8_t TamanoMediana = 3;

    SensorDistancia& sensor_;
    IndicadorLeds& leds_;
    ObjetivoDistancia objetivos_[MaximoObjetivos];
    uint16_t muestrasCm_[TamanoMediana] = {};
    uint16_t estabilidadMs_ = 0;
    uint8_t toleranciaCm_ = 0;
    uint8_t cantidadObjetivos_ = 0;
    uint8_t objetivosLogrados_ = 0;
    uint8_t cantidadMuestras_ = 0;
    uint8_t siguienteMuestra_ = 0;
    uint32_t inicioObjetivoMs_ = 0;
    uint32_t inicioEstabilidadMs_ = 0;
    uint32_t ultimaMuestraMs_ = 0;
    uint32_t perdidasEstabilidad_ = 0;
    uint32_t sumaErrorEstableMm_ = 0;
    uint32_t muestrasEstables_ = 0;
    uint32_t sumaErrorLogradoMm_ = 0;
    uint32_t muestrasLogradas_ = 0;
    bool estaActivo_ = false;
    bool estaEstable_ = false;
    ResultadoDesafio resultado_ = ResultadoDesafio::EnCurso;

    uint8_t sortearObjetivo(uint8_t cantidadPrevios) const;
    bool estaSeparadoDeLosPrevios(uint8_t candidatoCm, uint8_t cantidadPrevios) const;
    void iniciarObjetivo(uint32_t ahoraMs);
    void limpiarMediana();
    void interrumpirEstabilidad();
    void procesarMedida(uint16_t medidaCm, uint32_t ahoraMs);
    void completarObjetivo(uint16_t medidaCm, uint32_t ahoraMs);
};
