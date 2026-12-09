#include "ParametrosJuego.h"

#include <string.h>

namespace {

constexpr char TextoFacil[] = "facil";
constexpr char TextoNormal[] = "normal";
constexpr char TextoDificil[] = "dificil";

/** Una fila de la tabla de dificultades del contrato (seccion 2), sin la calibracion. */
struct FilaDificultad {
    uint8_t longitudSecuencia;
    uint16_t duracionColorMs;
    uint8_t objetivosDistancia;
    uint8_t toleranciaCm;
    uint16_t estabilidadDistanciaMs;
    uint8_t aciertosLuz;
    uint16_t ventanaReaccionMs;
    bool hayLucesEnganosas;
    uint8_t erroresPermitidos;
};

// En el orden de Dificultad. Columnas: rondas, color (ms), objetivos, tolerancia (cm),
// estabilidad (ms), aciertos, ventana (ms), senales enganosas, errores permitidos.
constexpr FilaDificultad TablaDificultades[] = {
    {3, 800, 1, 3, 2000, 3, 3000, false, 3},  // facil
    {5, 500, 2, 2, 3000, 5, 2000, true, 2},   // normal ("medio" para el jugador)
    {7, 300, 3, 2, 4000, 7, 1000, true, 1},   // dificil
};

const FilaDificultad& filaDe(Dificultad dificultad) {
    const size_t indice = static_cast<size_t>(dificultad);
    if (indice > static_cast<size_t>(Dificultad::Dificil)) {
        return TablaDificultades[static_cast<size_t>(DificultadPorDefecto)];
    }
    return TablaDificultades[indice];
}

bool esLetraMinuscula(char caracter) {
    return caracter >= 'a' && caracter <= 'z';
}

}  // namespace

// --- NombreJugador ----------------------------------------------------------------------------

NombreJugador::NombreJugador() {
    strcpy(texto_, JugadorPorDefecto);
}

bool NombreJugador::cambiar(const char* texto) {
    if (!esValido(texto)) {
        return false;
    }
    strcpy(texto_, texto);  // esValido() garantiza que entra.
    return true;
}

const char* NombreJugador::texto() const {
    return texto_;
}

bool NombreJugador::esValido(const char* texto) {
    if (texto == nullptr) {
        return false;
    }
    size_t longitud = 0;
    for (; texto[longitud] != '\0'; ++longitud) {
        if (longitud >= LongitudMaximaJugador || !esLetraMinuscula(texto[longitud])) {
            return false;
        }
    }
    return longitud >= LongitudMinimaJugador;
}

bool operator==(const NombreJugador& uno, const NombreJugador& otro) {
    return strcmp(uno.texto(), otro.texto()) == 0;
}

bool operator!=(const NombreJugador& uno, const NombreJugador& otro) {
    return !(uno == otro);
}

// --- ParametrosJuego --------------------------------------------------------------------------

ParametrosJuego ParametrosJuego::armar(Dificultad dificultad, uint8_t distanciaObjetivoCm,
                                       uint8_t umbralLuzPorcentaje) {
    const FilaDificultad& fila = filaDe(dificultad);
    ParametrosJuego parametros;
    parametros.longitudSecuencia = fila.longitudSecuencia;
    parametros.duracionColorMs = fila.duracionColorMs;
    parametros.objetivosDistancia = fila.objetivosDistancia;
    parametros.toleranciaCm = fila.toleranciaCm;
    parametros.estabilidadDistanciaMs = fila.estabilidadDistanciaMs;
    parametros.distanciaObjetivoCm = distanciaObjetivoCm;
    parametros.aciertosLuz = fila.aciertosLuz;
    parametros.ventanaReaccionMs = fila.ventanaReaccionMs;
    parametros.hayLucesEnganosas = fila.hayLucesEnganosas;
    parametros.umbralLuzPorcentaje = umbralLuzPorcentaje;
    parametros.erroresPermitidos = fila.erroresPermitidos;
    return parametros;
}

ParametrosJuego ParametrosJuego::porDefecto() {
    return armar(DificultadPorDefecto, DistanciaObjetivoPorDefectoCm,
                 UmbralLuzPorDefectoPorcentaje);
}

uint8_t ParametrosJuego::longitudSecuenciaDe(Dificultad dificultad) {
    return filaDe(dificultad).longitudSecuencia;
}

uint8_t ParametrosJuego::toleranciaCmDe(Dificultad dificultad) {
    return filaDe(dificultad).toleranciaCm;
}

bool ParametrosJuego::esDistanciaObjetivoValida(int32_t distanciaCm) {
    return distanciaCm >= DistanciaObjetivoMinimaCm && distanciaCm <= DistanciaObjetivoMaximaCm;
}

bool ParametrosJuego::esUmbralLuzValido(int32_t porcentaje) {
    return porcentaje >= UmbralLuzMinimoPorcentaje && porcentaje <= UmbralLuzMaximoPorcentaje;
}

const char* ParametrosJuego::textoDificultad(Dificultad dificultad) {
    switch (dificultad) {
        case Dificultad::Facil:
            return TextoFacil;
        case Dificultad::Dificil:
            return TextoDificil;
        case Dificultad::Normal:
        default:
            return TextoNormal;
    }
}

bool ParametrosJuego::leerDificultad(const char* texto, Dificultad& dificultad) {
    if (texto == nullptr) {
        return false;
    }
    if (strcmp(texto, TextoFacil) == 0) {
        dificultad = Dificultad::Facil;
        return true;
    }
    if (strcmp(texto, TextoNormal) == 0) {
        dificultad = Dificultad::Normal;
        return true;
    }
    if (strcmp(texto, TextoDificil) == 0) {
        dificultad = Dificultad::Dificil;
        return true;
    }
    return false;
}

// --- ConfiguracionJuego -----------------------------------------------------------------------

ParametrosJuego ConfiguracionJuego::parametros() const {
    return ParametrosJuego::armar(dificultad, distanciaObjetivoCm, umbralLuzPorcentaje);
}

bool ConfiguracionJuego::aceptaOrdenesDeCerradura() const {
    return modo == ModoCaja::Manual;
}

ConfiguracionJuego ConfiguracionJuego::desdeValoresGuardados(uint8_t modo, uint8_t dificultad,
                                                             uint8_t distanciaObjetivoCm,
                                                             uint8_t umbralLuzPorcentaje,
                                                             const char* jugador) {
    ConfiguracionJuego configuracion;  // Arranca con los valores de fabrica.
    if (modo <= static_cast<uint8_t>(ModoCaja::Manual)) {
        configuracion.modo = static_cast<ModoCaja>(modo);
    }
    if (dificultad <= static_cast<uint8_t>(Dificultad::Dificil)) {
        configuracion.dificultad = static_cast<Dificultad>(dificultad);
    }
    if (ParametrosJuego::esDistanciaObjetivoValida(distanciaObjetivoCm)) {
        configuracion.distanciaObjetivoCm = distanciaObjetivoCm;
    }
    if (ParametrosJuego::esUmbralLuzValido(umbralLuzPorcentaje)) {
        configuracion.umbralLuzPorcentaje = umbralLuzPorcentaje;
    }
    configuracion.jugador.cambiar(jugador);  // Si no es valido, queda "invitado".
    return configuracion;
}

bool operator==(const ConfiguracionJuego& una, const ConfiguracionJuego& otra) {
    return una.modo == otra.modo && una.dificultad == otra.dificultad &&
           una.distanciaObjetivoCm == otra.distanciaObjetivoCm &&
           una.umbralLuzPorcentaje == otra.umbralLuzPorcentaje && una.jugador == otra.jugador;
}

bool operator!=(const ConfiguracionJuego& una, const ConfiguracionJuego& otra) {
    return !(una == otra);
}
