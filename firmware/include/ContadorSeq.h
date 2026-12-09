#pragma once

#include <stdint.h>

/** Donde se guarda el ultimo seq: en la placa, la NVS (AlmacenParametros); en los tests, un falso. */
class AlmacenSeq {
public:
    virtual ~AlmacenSeq() = default;
    // Ultimo seq usado (0 si la caja nunca publico).
    virtual uint32_t cargarSeq() const = 0;
    virtual void guardarSeq(uint32_t seq) const = 0;
};

/**
 * Numera cada mensaje publicado, eventos y reportes, con un seq unico y creciente
 * (docs/contratos.md, seccion 3.4). Guarda cada numero usado, asi despues de un reinicio no
 * repite ninguno y la Nube puede contar los mensajes perdidos por los huecos.
 */
class ContadorSeq {
public:
    explicit ContadorSeq(const AlmacenSeq& almacen);

    // Al arrancar: sigue desde el ultimo numero guardado.
    void restaurar();

    // El numero que tendria el proximo mensaje, sin usarlo. Para un reporte que todavia puede
    // fallar al publicarse: si falla, el proximo reporte reusa el mismo numero.
    uint32_t siguiente() const;

    // Usa el proximo numero y lo guarda.
    uint32_t tomar();

    uint32_t ultimo() const;

private:
    const AlmacenSeq& almacen_;
    uint32_t ultimo_ = 0;
};
