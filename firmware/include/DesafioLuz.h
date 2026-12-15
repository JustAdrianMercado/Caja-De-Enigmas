#pragma once

#include "Desafio.h"
#include "IndicadorLeds.h"
#include "SensorLuz.h"

/** Mide la reacción a la señal verde respecto de la iluminación base de cada ciclo. */
class DesafioLuz : public Desafio {
public:
    DesafioLuz(SensorLuz& sensor, IndicadorLeds& leds);

    void iniciar(const ParametrosJuego& parametros) override;
    void actualizar() override;
    void detener() override;
    ResultadoDesafio resultado() const override;
    const char* nombre() const override;
    uint8_t errores() const override;
    void escribirMetricas(MetricasDesafio& metricas) const override;

    uint8_t aciertos() const;
    uint8_t luzBasePorcentaje() const;
    uint16_t umbralEfectivoPorcentaje() const;

private:
    enum class Estado : uint8_t { Inactivo, Espera, Engano, Reaccion, Resultado, Recuperacion };

    SensorLuz& sensor_;
    IndicadorLeds& leds_;
    uint8_t aciertosNecesarios_ = 0;
    uint16_t ventanaReaccionMs_ = 0;
    uint8_t umbralLuzPorcentaje_ = 0;
    uint8_t erroresPermitidos_ = 0;
    bool hayLucesEnganosas_ = false;

    uint8_t luzBasePorcentaje_ = 0;
    uint32_t inicioFaseMs_ = 0;
    uint32_t duracionEsperaMs_ = 0;
    uint32_t instanteEnganoEnEsperaMs_ = 0;
    uint32_t inicioEnganoMs_ = 0;
    bool hayEnganoPendiente_ = false;
    bool estaCercaDeLaBase_ = false;
    uint32_t ultimaMuestraCercaDeLaBaseMs_ = 0;

    uint8_t aciertos_ = 0;
    uint8_t anticipaciones_ = 0;
    uint8_t tardias_ = 0;
    uint32_t sumaReaccionesMs_ = 0;
    uint32_t reaccionMinimaMs_ = 0;
    uint32_t reaccionMaximaMs_ = 0;
    Estado estado_ = Estado::Inactivo;
    ResultadoDesafio resultado_ = ResultadoDesafio::EnCurso;

    void empezarCiclo(uint8_t luzPorcentaje);
    void atenderEspera(uint8_t luzPorcentaje, uint32_t ahoraMs);
    void atenderEngano(uint32_t ahoraMs, uint32_t esperaTranscurridaMs);
    void atenderReaccion(uint8_t luzPorcentaje, uint32_t ahoraMs);
    void registrarAcierto(uint32_t reaccionMs);
    void mostrarResultado();
    void atenderResultado(uint8_t luzPorcentaje, uint32_t ahoraMs);
    void atenderRecuperacion(uint8_t luzPorcentaje, uint32_t ahoraMs);
};
