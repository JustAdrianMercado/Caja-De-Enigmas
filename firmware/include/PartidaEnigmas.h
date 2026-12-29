#pragma once

#include <stddef.h>
#include <stdint.h>

#include "Desafio.h"
#include "EventoCaja.h"
#include "GeneradorAleatorio.h"
#include "ParametrosJuego.h"
#include "TiposCaja.h"

/**
 * Logica de control del Edge: la partida de tres desafios (docs/contratos.md, seccion 9.2).
 *
 * Al iniciar sortea el orden de los desafios y fija el jugador y la dificultad. Recorre las tres
 * etapas, cuenta intentos, errores y duraciones, pierde la partida si un desafio supera sus
 * errores permitidos o si pasan 180 s, y avisa cada evento al receptor, incluidos los
 * movimientos de la cerradura que decide el juego: cerrar al iniciar y abrir al resolver.
 *
 * No usa Arduino: el tiempo y el azar llegan desde afuera, asi se prueba en la PC con desafios
 * y un generador falsos (firmware/test/test_partida_enigmas).
 */
class PartidaEnigmas {
public:
    static constexpr uint32_t LimitePartidaMs = LimitePartidaS * 1000UL;

    // Los desafios, el receptor y el generador deben existir durante toda la vida de la partida.
    // Sin generador, el orden queda fijo (memoria, distancia, luz): lo usan los programas de
    // prueba del montaje, que no necesitan el azar.
    PartidaEnigmas(Desafio& memoria, Desafio& distancia, Desafio& luz, ReceptorEventos& receptor,
                   GeneradorAleatorio* generador = nullptr);

    // Contadores guardados en la NVS, al arrancar. No inicia nada ni avisa eventos.
    void restaurarContadores(uint32_t idPartida, uint32_t solicitudPartida);

    // Modo, dificultad, calibracion y jugador vigentes. La dificultad y el jugador valen desde
    // la proxima partida; la calibracion, desde el proximo desafio. Pasar a modo manual
    // abandona la partida (seccion 9.1).
    void establecerConfiguracion(const ConfiguracionJuego& configuracion);

    // Pulsador de inicio: en modo juego empieza una partida nueva, aunque haya otra en curso.
    void pulsarInicio(uint32_t ahoraMs);

    // solicitudPartida del delta. Un valor distinto del ultimo se adopta y, en modo juego y sin
    // una partida en curso, inicia una. El mismo valor repetido no hace nada (seccion 2).
    void recibirSolicitudPartida(uint32_t solicitudPartida, uint32_t ahoraMs);

    // Llamar en cada vuelta de loop(): controla el tiempo, actualiza el desafio en curso y
    // avanza la partida.
    void actualizar(uint32_t ahoraMs);

    EstadoPartida estado() const;
    // nombre() del desafio en curso, o "ninguno".
    const char* desafioActual() const;
    uint32_t idPartida() const;
    uint32_t solicitudPartida() const;
    const ConfiguracionJuego& configuracion() const;

    // Para el Shadow: en curso, los segundos que quedan ahora; al terminar, los que quedaban;
    // esperando, el limite completo.
    uint16_t tiempoRestanteS(uint32_t ahoraMs) const;

private:
    static constexpr size_t CantidadDesafios = CantidadDesafiosPartida;

    Desafio* desafiosBase_[CantidadDesafios];  // Orden fijo: memoria, distancia, luz.
    Desafio* desafios_[CantidadDesafios];      // Orden de la partida en curso.
    ReceptorEventos& receptor_;
    GeneradorAleatorio* generador_;
    ConfiguracionJuego configuracion_;
    NombreJugador jugadorPartida_;                    // Fijo durante la partida.
    Dificultad dificultadPartida_ = DificultadPorDefecto;  // Fija durante la partida.
    EstadoPartida estado_ = EstadoPartida::Esperando;
    size_t indiceDesafio_ = 0;  // Etapa en curso, empezando en 0.
    uint8_t desafiosCompletados_ = 0;
    uint8_t intentos_ = 0;
    uint8_t erroresDesafio_ = 0;
    uint8_t erroresPartida_ = 0;
    uint32_t idPartida_ = 0;
    uint32_t solicitudPartida_ = 0;
    uint32_t inicioPartidaMs_ = 0;
    uint32_t inicioDesafioMs_ = 0;  // Primer intento del desafio en curso.
    uint16_t tiempoRestanteFinalS_ = LimitePartidaS;

    void iniciarPartida(OrigenEvento origen, uint32_t ahoraMs);
    void sortearOrden();
    void abandonarPartida();
    void empezarDesafio(size_t indice, uint32_t ahoraMs);
    void atenderSuperado(uint32_t ahoraMs);
    void atenderFallo(uint32_t ahoraMs);
    void resolverPartida(uint32_t ahoraMs);
    void perderPartida(MotivoPerdida motivo, uint32_t ahoraMs);
    void sumarErrores(uint8_t errores);

    bool seAcaboElTiempo(uint32_t ahoraMs) const;
    ParametrosJuego parametrosDeLaPartida() const;
    Desafio& desafioEnCurso() const;
    EventoCaja eventoDeLaPartida(TipoEvento tipo) const;
    EventoCaja eventoDelDesafio(TipoEvento tipo) const;
    EventoCaja eventoDelFinal(TipoEvento tipo, uint32_t ahoraMs) const;
    void avisarCerradura(EstadoCerradura cerradura);
};
