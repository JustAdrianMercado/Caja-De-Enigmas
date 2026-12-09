#pragma once

#include <stdint.h>

#include "ContadorSeq.h"
#include "ParametrosJuego.h"

/**
 * Guarda en la NVS la configuracion del juego, con el jugador, y los contadores de partida y de
 * mensajes (docs/contratos.md, secciones 2 y 3.4). Asi, despues de un reinicio sin red, la caja
 * sigue configurada igual y no repite un idPartida, una solicitudPartida ya atendida ni un seq.
 *
 * Si la NVS esta vacia o tiene valores invalidos, devuelve los valores de fabrica.
 */
class AlmacenParametros : public AlmacenSeq {
public:
    ConfiguracionJuego cargarConfiguracion() const;
    void guardarConfiguracion(const ConfiguracionJuego& configuracion) const;

    uint32_t cargarIdPartida() const;
    void guardarIdPartida(uint32_t idPartida) const;

    uint32_t cargarSolicitudPartida() const;
    void guardarSolicitudPartida(uint32_t solicitudPartida) const;

    uint32_t cargarSeq() const override;
    void guardarSeq(uint32_t seq) const override;

private:
    uint32_t cargarContador(const char* clave) const;
    void guardarContador(const char* clave, uint32_t valor) const;
};
