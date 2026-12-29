#include "PartidaEnigmas.h"

namespace {

// La resta sin signo sigue funcionando cuando millis() se desborda. Con el limite de 180 s,
// ninguna duracion se acerca al maximo que acepta la Lambda (una hora).
uint32_t transcurridoMs(uint32_t desdeMs, uint32_t hastaMs) {
    return hastaMs - desdeMs;
}

}  // namespace

PartidaEnigmas::PartidaEnigmas(Desafio& memoria, Desafio& distancia, Desafio& luz,
                               ReceptorEventos& receptor, GeneradorAleatorio* generador)
    : desafiosBase_{&memoria, &distancia, &luz},
      desafios_{&memoria, &distancia, &luz},
      receptor_(receptor),
      generador_(generador) {}

void PartidaEnigmas::restaurarContadores(uint32_t idPartida, uint32_t solicitudPartida) {
    idPartida_ = idPartida;
    solicitudPartida_ = solicitudPartida;
}

void PartidaEnigmas::establecerConfiguracion(const ConfiguracionJuego& configuracion) {
    configuracion_ = configuracion;
    if (configuracion_.modo == ModoCaja::Manual) {
        abandonarPartida();
    }
}

void PartidaEnigmas::pulsarInicio(uint32_t ahoraMs) {
    if (configuracion_.modo != ModoCaja::Juego) {
        return;  // En modo manual el pulsador no hace nada.
    }
    iniciarPartida(OrigenEvento::Edge, ahoraMs);
}

void PartidaEnigmas::recibirSolicitudPartida(uint32_t solicitudPartida, uint32_t ahoraMs) {
    if (solicitudPartida == solicitudPartida_) {
        return;  // Ya atendida: llega repetida al reconectar o en el get del Shadow.
    }
    solicitudPartida_ = solicitudPartida;  // Se adopta siempre, para limpiar el delta.
    // En modo manual no se juega. Con una partida en curso, el pedido puede ser viejo: quedo
    // pendiente sin red y llega al reconectar. Reiniciarla le borraria el avance al jugador.
    if (configuracion_.modo != ModoCaja::Juego || estado_ == EstadoPartida::EnCurso) {
        return;
    }
    iniciarPartida(OrigenEvento::Voz, ahoraMs);
}

void PartidaEnigmas::actualizar(uint32_t ahoraMs) {
    if (estado_ != EstadoPartida::EnCurso) {
        return;
    }
    if (seAcaboElTiempo(ahoraMs)) {
        sumarErrores(desafioEnCurso().errores());  // Los del intento que quedo a medias.
        perderPartida(MotivoPerdida::Tiempo, ahoraMs);
        return;
    }
    Desafio& desafio = desafioEnCurso();
    desafio.actualizar();
    switch (desafio.resultado()) {
        case ResultadoDesafio::Superado:
            atenderSuperado(ahoraMs);
            break;
        case ResultadoDesafio::Fallado:
            atenderFallo(ahoraMs);
            break;
        case ResultadoDesafio::EnCurso:
            break;
    }
}

EstadoPartida PartidaEnigmas::estado() const {
    return estado_;
}

const char* PartidaEnigmas::desafioActual() const {
    if (estado_ != EstadoPartida::EnCurso) {
        return NombreSinDesafio;
    }
    return desafioEnCurso().nombre();
}

uint32_t PartidaEnigmas::idPartida() const {
    return idPartida_;
}

uint32_t PartidaEnigmas::solicitudPartida() const {
    return solicitudPartida_;
}

const ConfiguracionJuego& PartidaEnigmas::configuracion() const {
    return configuracion_;
}

uint16_t PartidaEnigmas::tiempoRestanteS(uint32_t ahoraMs) const {
    switch (estado_) {
        case EstadoPartida::EnCurso: {
            const uint32_t jugadoMs = transcurridoMs(inicioPartidaMs_, ahoraMs);
            if (jugadoMs >= LimitePartidaMs) {
                return 0;
            }
            // Se informan los segundos completos que quedan.
            return static_cast<uint16_t>((LimitePartidaMs - jugadoMs) / 1000);
        }
        case EstadoPartida::Resuelta:
        case EstadoPartida::Perdida:
            return tiempoRestanteFinalS_;
        case EstadoPartida::Esperando:
        default:
            return LimitePartidaS;
    }
}

void PartidaEnigmas::iniciarPartida(OrigenEvento origen, uint32_t ahoraMs) {
    if (estado_ == EstadoPartida::EnCurso) {
        desafioEnCurso().detener();  // Iniciar en plena partida empieza una nueva.
    }
    ++idPartida_;
    jugadorPartida_ = configuracion_.jugador;
    dificultadPartida_ = configuracion_.dificultad;
    erroresPartida_ = 0;
    desafiosCompletados_ = 0;
    sortearOrden();
    estado_ = EstadoPartida::EnCurso;
    inicioPartidaMs_ = ahoraMs;
    empezarDesafio(0, ahoraMs);

    // Se avisa con la partida ya armada, para que el receptor vea el estado nuevo.
    avisarCerradura(EstadoCerradura::Cerrada);
    EventoCaja inicio = eventoDeLaPartida(TipoEvento::PartidaIniciada);
    inicio.origen = origen;
    for (size_t indice = 0; indice < CantidadDesafios; ++indice) {
        inicio.orden[indice] = desafios_[indice]->nombre();
    }
    receptor_.recibirEvento(inicio);
}

// Fisher-Yates desde el orden fijo: cada uno de los 6 ordenes sale con la misma probabilidad,
// y con un generador falso el resultado depende solo de los numeros que devuelve.
void PartidaEnigmas::sortearOrden() {
    for (size_t indice = 0; indice < CantidadDesafios; ++indice) {
        desafios_[indice] = desafiosBase_[indice];
    }
    if (generador_ == nullptr) {
        return;
    }
    for (size_t ultimo = CantidadDesafios - 1; ultimo > 0; --ultimo) {
        const size_t elegido = generador_->numeroMenorQue(static_cast<uint32_t>(ultimo + 1));
        Desafio* const intercambio = desafios_[ultimo];
        desafios_[ultimo] = desafios_[elegido];
        desafios_[elegido] = intercambio;
    }
}

void PartidaEnigmas::abandonarPartida() {
    if (estado_ == EstadoPartida::EnCurso) {
        desafioEnCurso().detener();
    }
    estado_ = EstadoPartida::Esperando;
}

void PartidaEnigmas::empezarDesafio(size_t indice, uint32_t ahoraMs) {
    indiceDesafio_ = indice;
    intentos_ = 1;
    erroresDesafio_ = 0;
    inicioDesafioMs_ = ahoraMs;
    desafioEnCurso().iniciar(parametrosDeLaPartida());
}

void PartidaEnigmas::atenderSuperado(uint32_t ahoraMs) {
    sumarErrores(desafioEnCurso().errores());
    EventoCaja superado = eventoDelDesafio(TipoEvento::DesafioSuperado);
    superado.duracionMs = transcurridoMs(inicioDesafioMs_, ahoraMs);
    receptor_.recibirEvento(superado);
    ++desafiosCompletados_;

    const size_t siguiente = indiceDesafio_ + 1;
    if (siguiente < CantidadDesafios) {
        empezarDesafio(siguiente, ahoraMs);
        return;
    }
    resolverPartida(ahoraMs);
}

void PartidaEnigmas::atenderFallo(uint32_t ahoraMs) {
    // Los juegos de la P4 terminan en Fallado sin contar el error: vale al menos uno.
    const uint8_t erroresDelIntento = desafioEnCurso().errores();
    sumarErrores(erroresDelIntento > 0 ? erroresDelIntento : 1);
    receptor_.recibirEvento(eventoDelDesafio(TipoEvento::DesafioFallado));

    if (erroresDesafio_ > parametrosDeLaPartida().erroresPermitidos) {
        perderPartida(MotivoPerdida::Errores, ahoraMs);
        return;
    }
    ++intentos_;  // Como mucho erroresPermitidos + 1: cada fallo suma al menos un error.
    // Se reintenta el mismo desafio, con la calibracion vigente ahora.
    desafioEnCurso().iniciar(parametrosDeLaPartida());
}

void PartidaEnigmas::resolverPartida(uint32_t ahoraMs) {
    // Primero los datos del final, que se calculan con la partida todavia en curso.
    tiempoRestanteFinalS_ = tiempoRestanteS(ahoraMs);
    const EventoCaja resuelta = eventoDelFinal(TipoEvento::PartidaResuelta, ahoraMs);
    estado_ = EstadoPartida::Resuelta;
    avisarCerradura(EstadoCerradura::Abierta);
    receptor_.recibirEvento(resuelta);
}

void PartidaEnigmas::perderPartida(MotivoPerdida motivo, uint32_t ahoraMs) {
    tiempoRestanteFinalS_ = motivo == MotivoPerdida::Tiempo ? 0 : tiempoRestanteS(ahoraMs);
    EventoCaja perdida = eventoDelFinal(TipoEvento::PartidaPerdida, ahoraMs);
    perdida.motivo = motivo;
    perdida.desafio = desafioEnCurso().nombre();
    perdida.etapa = static_cast<uint8_t>(indiceDesafio_ + 1);

    desafioEnCurso().detener();  // Apaga sus LEDs. La cerradura queda cerrada.
    estado_ = EstadoPartida::Perdida;
    receptor_.recibirEvento(perdida);
}

void PartidaEnigmas::sumarErrores(uint8_t errores) {
    const auto sumarSaturando = [](uint8_t total, uint8_t mas) {
        const uint16_t suma = static_cast<uint16_t>(total) + mas;
        return static_cast<uint8_t>(suma > ErroresMaximosInformados ? ErroresMaximosInformados
                                                                     : suma);
    };
    erroresDesafio_ = sumarSaturando(erroresDesafio_, errores);
    erroresPartida_ = sumarSaturando(erroresPartida_, errores);
}

bool PartidaEnigmas::seAcaboElTiempo(uint32_t ahoraMs) const {
    return transcurridoMs(inicioPartidaMs_, ahoraMs) >= LimitePartidaMs;
}

// La dificultad es la de la partida; la calibracion, la vigente (seccion 9.2).
ParametrosJuego PartidaEnigmas::parametrosDeLaPartida() const {
    return ParametrosJuego::armar(dificultadPartida_, configuracion_.distanciaObjetivoCm,
                                  configuracion_.umbralLuzPorcentaje);
}

Desafio& PartidaEnigmas::desafioEnCurso() const {
    return *desafios_[indiceDesafio_];
}

EventoCaja PartidaEnigmas::eventoDeLaPartida(TipoEvento tipo) const {
    EventoCaja evento;
    evento.tipo = tipo;
    evento.idPartida = idPartida_;
    evento.jugador = jugadorPartida_.texto();
    evento.dificultad = dificultadPartida_;
    return evento;
}

// Se llama antes de reiniciar el desafio: errores() y las metricas son del intento que termino.
EventoCaja PartidaEnigmas::eventoDelDesafio(TipoEvento tipo) const {
    EventoCaja evento = eventoDeLaPartida(tipo);
    const Desafio& desafio = desafioEnCurso();
    evento.desafio = desafio.nombre();
    evento.etapa = static_cast<uint8_t>(indiceDesafio_ + 1);
    evento.intentos = intentos_;
    evento.errores = erroresDesafio_;
    desafio.escribirMetricas(evento.metricas);
    return evento;
}

EventoCaja PartidaEnigmas::eventoDelFinal(TipoEvento tipo, uint32_t ahoraMs) const {
    EventoCaja evento = eventoDeLaPartida(tipo);
    evento.duracionMs = transcurridoMs(inicioPartidaMs_, ahoraMs);
    evento.desafiosCompletados = desafiosCompletados_;
    evento.errores = erroresPartida_;
    evento.tiempoRestanteS = tiempoRestanteFinalS_;
    return evento;
}

void PartidaEnigmas::avisarCerradura(EstadoCerradura cerradura) {
    EventoCaja evento;
    evento.tipo = TipoEvento::Cerradura;
    evento.cerradura = cerradura;
    evento.origen = OrigenEvento::Edge;
    receptor_.recibirEvento(evento);
}
