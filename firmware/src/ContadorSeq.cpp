#include "ContadorSeq.h"

ContadorSeq::ContadorSeq(const AlmacenSeq& almacen) : almacen_(almacen) {}

void ContadorSeq::restaurar() {
    ultimo_ = almacen_.cargarSeq();
}

uint32_t ContadorSeq::siguiente() const {
    return ultimo_ + 1;
}

uint32_t ContadorSeq::tomar() {
    ++ultimo_;
    almacen_.guardarSeq(ultimo_);
    return ultimo_;
}

uint32_t ContadorSeq::ultimo() const {
    return ultimo_;
}
