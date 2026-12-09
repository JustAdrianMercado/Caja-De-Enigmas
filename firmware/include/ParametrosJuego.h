#pragma once

#include <stddef.h>
#include <stdint.h>

#include "TiposCaja.h"

// Parametros y configuracion del juego, tabla de dificultades, jugador y rangos validos
// (docs/contratos.md, secciones 2 y 10). Logica pura, sin Arduino: se prueba en la PC
// (firmware/test/test_parametros_juego).

// La NVS guarda el numero de cada valor: no cambiar el orden, solo agregar al final.
enum class Dificultad : uint8_t { Facil, Normal, Dificil };

// Rangos que acepta el contrato para los parametros que se cambian por voz.
constexpr uint8_t DistanciaObjetivoMinimaCm = 10;
constexpr uint8_t DistanciaObjetivoMaximaCm = 40;
constexpr uint8_t UmbralLuzMinimoPorcentaje = 10;
constexpr uint8_t UmbralLuzMaximoPorcentaje = 95;

// Valores con los que arranca una caja nueva. El umbral de luz es PROVISIONAL: Santiago lo
// calibra en la sala de la defensa y, al cambiarlo, actualiza tambien el contrato.
constexpr Dificultad DificultadPorDefecto = Dificultad::Normal;
constexpr uint8_t DistanciaObjetivoPorDefectoCm = 20;
constexpr uint8_t UmbralLuzPorDefectoPorcentaje = 40;

// Nombre del jugador: de 2 a 20 letras minusculas sin tildes (contrato, seccion 2).
constexpr size_t LongitudMinimaJugador = 2;
constexpr size_t LongitudMaximaJugador = 20;
constexpr char JugadorPorDefecto[] = "invitado";

/** El jugador que elige Alexa. Siempre tiene un nombre valido: "invitado" si no se eligio otro. */
class NombreJugador {
public:
    NombreJugador();

    // Devuelve false y deja el nombre como estaba si el texto no es valido.
    bool cambiar(const char* texto);
    const char* texto() const;

    static bool esValido(const char* texto);

private:
    char texto_[LongitudMaximaJugador + 1];
};

bool operator==(const NombreJugador& uno, const NombreJugador& otro);
bool operator!=(const NombreJugador& uno, const NombreJugador& otro);

/**
 * Lo que necesita un desafio para empezar (docs/contratos.md, secciones 2 y 10).
 *
 * La dificultad fija todos los campos salvo distanciaObjetivoCm y umbralLuzPorcentaje, que son
 * de calibracion y se cambian por separado. Cada juego lee solo sus campos.
 */
struct ParametrosJuego {
    // Simon dice (memoria).
    uint8_t longitudSecuencia;  // Rondas necesarias: largo final de la secuencia.
    uint16_t duracionColorMs;   // Cuanto se muestra cada color.

    // Precision de distancia.
    uint8_t objetivosDistancia;       // Objetivos seguidos que hay que lograr.
    uint8_t toleranciaCm;             // +- sobre cada objetivo, con la mediana de 3 lecturas.
    uint16_t estabilidadDistanciaMs;  // Tiempo seguido dentro del rango.
    uint8_t distanciaObjetivoCm;      // Calibracion por voz: el primer objetivo.

    // Light Reflex (luz).
    uint8_t aciertosLuz;          // Aciertos necesarios.
    uint16_t ventanaReaccionMs;   // Tiempo para reaccionar a la senal.
    bool hayLucesEnganosas;       // Senales enganosas en normal y dificil.
    uint8_t umbralLuzPorcentaje;  // Calibracion por voz: aumento sobre la luz base.

    // Simon dice y Light Reflex: errores que se toleran en el desafio.
    uint8_t erroresPermitidos;

    // Combina la tabla de la dificultad con la calibracion. No valida: usar los es...Valido().
    static ParametrosJuego armar(Dificultad dificultad, uint8_t distanciaObjetivoCm,
                                 uint8_t umbralLuzPorcentaje);
    static ParametrosJuego porDefecto();

    // Los dos valores de la tabla que se reportan en el Shadow.
    static uint8_t longitudSecuenciaDe(Dificultad dificultad);
    static uint8_t toleranciaCmDe(Dificultad dificultad);

    // Reciben int32_t para detectar los negativos y los mayores que 255 que llegan del Shadow.
    static bool esDistanciaObjetivoValida(int32_t distanciaCm);
    static bool esUmbralLuzValido(int32_t porcentaje);

    // "facil", "normal" o "dificil", igual que en el Shadow y en los eventos.
    static const char* textoDificultad(Dificultad dificultad);
    // Devuelve false y no cambia la dificultad si el texto no es uno de esos tres.
    static bool leerDificultad(const char* texto, Dificultad& dificultad);
};

/**
 * Lo que se cambia por voz y se guarda en la NVS: el modo, la dificultad, la calibracion y el
 * jugador. De aca salen los ParametrosJuego con los que empieza cada desafio.
 */
struct ConfiguracionJuego {
    ModoCaja modo = ModoCaja::Juego;
    Dificultad dificultad = DificultadPorDefecto;
    uint8_t distanciaObjetivoCm = DistanciaObjetivoPorDefectoCm;
    uint8_t umbralLuzPorcentaje = UmbralLuzPorDefectoPorcentaje;
    NombreJugador jugador;

    ParametrosJuego parametros() const;

    // Contrato, seccion 9.1: las ordenes de voz sobre la cerradura solo valen en modo manual.
    bool aceptaOrdenesDeCerradura() const;

    // Arma la configuracion con lo leido de la NVS. Cada valor invalido (NVS vacia o con
    // datos de otra version) se reemplaza por el de fabrica, sin tocar los demas.
    static ConfiguracionJuego desdeValoresGuardados(uint8_t modo, uint8_t dificultad,
                                                    uint8_t distanciaObjetivoCm,
                                                    uint8_t umbralLuzPorcentaje,
                                                    const char* jugador);
};

bool operator==(const ConfiguracionJuego& una, const ConfiguracionJuego& otra);
bool operator!=(const ConfiguracionJuego& una, const ConfiguracionJuego& otra);
