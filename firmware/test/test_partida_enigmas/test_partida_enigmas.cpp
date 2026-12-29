// Pruebas de PartidaEnigmas en la PC, con desafios y un generador falsos que maneja el test.
// Ejecutar desde firmware/: pio test -e pruebas

#include <unity.h>

#include <stddef.h>

#include <initializer_list>

#include "GeneradorAleatorio.h"
#include "PartidaEnigmas.h"

namespace {

/** Desafio que no mide nada: el test decide cuando termina, con cuantos errores y metricas. */
class DesafioFalso : public Desafio {
public:
    explicit DesafioFalso(const char* nombre) : nombre_(nombre) {}

    void iniciar(const ParametrosJuego& parametros) override {
        ++vecesIniciado;
        ultimosParametros = parametros;
        resultado_ = ResultadoDesafio::EnCurso;
        errores_ = 0;
    }
    void actualizar() override { ++vecesActualizado; }
    void detener() override { ++vecesDetenido; }
    ResultadoDesafio resultado() const override { return resultado_; }
    const char* nombre() const override { return nombre_; }
    uint8_t errores() const override { return errores_; }
    void escribirMetricas(MetricasDesafio& metricas) const override {
        if (aciertosInformados > 0) {
            metricas.agregar("aciertos", aciertosInformados);
        }
    }

    void superar(uint8_t errores = 0) {
        errores_ = errores;
        resultado_ = ResultadoDesafio::Superado;
    }
    // Sin errores, como los juegos de la P4: la partida le cuenta uno.
    void fallar(uint8_t errores = 0) {
        errores_ = errores;
        resultado_ = ResultadoDesafio::Fallado;
    }
    // Errores tolerados: el juego los cuenta y el intento sigue en curso.
    void equivocarse(uint8_t errores) { errores_ = errores; }

    int vecesIniciado = 0;
    int vecesActualizado = 0;
    int vecesDetenido = 0;
    uint32_t aciertosInformados = 0;
    ParametrosJuego ultimosParametros = ParametrosJuego::porDefecto();

private:
    const char* nombre_;
    ResultadoDesafio resultado_ = ResultadoDesafio::EnCurso;
    uint8_t errores_ = 0;
};

/** Anota los eventos en orden, para compararlos con la secuencia del contrato. */
class ReceptorQueAnota : public ReceptorEventos {
public:
    static constexpr size_t Capacidad = 32;

    void recibirEvento(const EventoCaja& evento) override {
        TEST_ASSERT_TRUE_MESSAGE(cantidad < Capacidad, "Demasiados eventos para el test.");
        eventos[cantidad] = evento;
        ++cantidad;
    }
    void olvidar() { cantidad = 0; }
    const EventoCaja& ultimo() const { return eventos[cantidad - 1]; }

    EventoCaja eventos[Capacidad];
    size_t cantidad = 0;
};

/**
 * Generador falso: devuelve los valores que fija el test, en orden, y anota los limites que le
 * piden. Agotados los valores, devuelve limite - 1, que en el sorteo no cambia nada de lugar.
 */
class GeneradorGuionado : public GeneradorAleatorio {
public:
    static constexpr size_t Capacidad = 8;

    void fijarValores(std::initializer_list<uint32_t> valores) {
        cantidadValores_ = 0;
        siguienteValor_ = 0;
        for (uint32_t valor : valores) {
            valores_[cantidadValores_] = valor;
            ++cantidadValores_;
        }
    }

    uint32_t numeroMenorQue(uint32_t limite) override {
        TEST_ASSERT_TRUE_MESSAGE(cantidadLimites < Capacidad, "Demasiados sorteos para el test.");
        limitesPedidos[cantidadLimites] = limite;
        ++cantidadLimites;
        if (siguienteValor_ < cantidadValores_) {
            return valores_[siguienteValor_++];
        }
        return limite - 1;
    }

    uint32_t limitesPedidos[Capacidad] = {};
    size_t cantidadLimites = 0;

private:
    uint32_t valores_[Capacidad] = {};
    size_t cantidadValores_ = 0;
    size_t siguienteValor_ = 0;
};

/**
 * Una caja de prueba: tres desafios falsos, el receptor y la partida que los une. Sin
 * generador, el orden es fijo (memoria, distancia, luz), como en el programa de prueba del
 * montaje.
 */
struct Escenario {
    DesafioFalso memoria{"memoria"};
    DesafioFalso distancia{"distancia"};
    DesafioFalso luz{"luz"};
    ReceptorQueAnota receptor;
    PartidaEnigmas partida{memoria, distancia, luz, receptor};

    void superar(DesafioFalso& desafio, uint32_t ahoraMs, uint8_t errores = 0) {
        desafio.superar(errores);
        partida.actualizar(ahoraMs);
    }
    void fallar(DesafioFalso& desafio, uint32_t ahoraMs, uint8_t errores = 0) {
        desafio.fallar(errores);
        partida.actualizar(ahoraMs);
    }
    void configurar(void (*cambio)(ConfiguracionJuego&)) {
        ConfiguracionJuego configuracion = partida.configuracion();
        cambio(configuracion);
        partida.establecerConfiguracion(configuracion);
    }
    void pasarAModo(ModoCaja modo) {
        ConfiguracionJuego configuracion = partida.configuracion();
        configuracion.modo = modo;
        partida.establecerConfiguracion(configuracion);
    }
    void elegirDificultad(Dificultad dificultad) {
        ConfiguracionJuego configuracion = partida.configuracion();
        configuracion.dificultad = dificultad;
        partida.establecerConfiguracion(configuracion);
    }
    // Juega una partida entera: empieza en 0 ms y termina en 30 000 ms.
    void jugarPartidaCompleta() {
        partida.pulsarInicio(0);
        superar(memoria, 10000);
        superar(distancia, 25000);
        superar(luz, 30000);
    }
};

/** La misma caja, con el generador falso para elegir el orden de los desafios. */
struct EscenarioAleatorio {
    DesafioFalso memoria{"memoria"};
    DesafioFalso distancia{"distancia"};
    DesafioFalso luz{"luz"};
    ReceptorQueAnota receptor;
    GeneradorGuionado generador;
    PartidaEnigmas partida{memoria, distancia, luz, receptor, &generador};
};

void verificarTipo(TipoEvento esperado, const EventoCaja& evento) {
    TEST_ASSERT_EQUAL_INT(static_cast<int>(esperado), static_cast<int>(evento.tipo));
}

void verificarCerradura(EstadoCerradura esperada, const EventoCaja& evento) {
    verificarTipo(TipoEvento::Cerradura, evento);
    TEST_ASSERT_TRUE(evento.cerradura == esperada);
    TEST_ASSERT_TRUE(evento.origen == OrigenEvento::Edge);
}

void verificarSuperado(const char* desafio, uint8_t etapa, uint32_t duracionMs, uint8_t intentos,
                       const EventoCaja& evento) {
    verificarTipo(TipoEvento::DesafioSuperado, evento);
    TEST_ASSERT_EQUAL_STRING(desafio, evento.desafio);
    TEST_ASSERT_EQUAL_UINT8(etapa, evento.etapa);
    TEST_ASSERT_EQUAL_UINT32(duracionMs, evento.duracionMs);
    TEST_ASSERT_EQUAL_UINT8(intentos, evento.intentos);
}

void verificarOrden(const char* primero, const char* segundo, const char* tercero,
                    const EventoCaja& inicio) {
    verificarTipo(TipoEvento::PartidaIniciada, inicio);
    TEST_ASSERT_EQUAL_STRING(primero, inicio.orden[0]);
    TEST_ASSERT_EQUAL_STRING(segundo, inicio.orden[1]);
    TEST_ASSERT_EQUAL_STRING(tercero, inicio.orden[2]);
}

void verificarPerdida(MotivoPerdida motivo, const char* desafio, uint8_t etapa,
                      const EventoCaja& evento) {
    verificarTipo(TipoEvento::PartidaPerdida, evento);
    TEST_ASSERT_TRUE(evento.motivo == motivo);
    TEST_ASSERT_EQUAL_STRING(desafio, evento.desafio);
    TEST_ASSERT_EQUAL_UINT8(etapa, evento.etapa);
}

}  // namespace

void setUp() {}
void tearDown() {}

// --- Partida en modo juego -----------------------------------------------------------------

void test_al_arrancar_espera_sin_desafio() {
    Escenario caja;
    TEST_ASSERT_TRUE(caja.partida.estado() == EstadoPartida::Esperando);
    TEST_ASSERT_EQUAL_STRING("ninguno", caja.partida.desafioActual());
    TEST_ASSERT_EQUAL_UINT32(0, caja.partida.idPartida());
    TEST_ASSERT_EQUAL_UINT16(LimitePartidaS, caja.partida.tiempoRestanteS(5000));
    TEST_ASSERT_EQUAL_UINT32(0, caja.receptor.cantidad);
}

void test_pulsar_inicio_cierra_la_cerradura_y_empieza_la_primera_etapa() {
    Escenario caja;
    caja.partida.pulsarInicio(1000);

    TEST_ASSERT_EQUAL_UINT32(2, caja.receptor.cantidad);
    verificarCerradura(EstadoCerradura::Cerrada, caja.receptor.eventos[0]);
    const EventoCaja& inicio = caja.receptor.eventos[1];
    verificarOrden("memoria", "distancia", "luz", inicio);
    TEST_ASSERT_EQUAL_UINT32(1, inicio.idPartida);
    TEST_ASSERT_TRUE(inicio.origen == OrigenEvento::Edge);
    TEST_ASSERT_TRUE(inicio.dificultad == Dificultad::Normal);
    TEST_ASSERT_EQUAL_STRING(JugadorPorDefecto, inicio.jugador);

    TEST_ASSERT_TRUE(caja.partida.estado() == EstadoPartida::EnCurso);
    TEST_ASSERT_EQUAL_STRING("memoria", caja.partida.desafioActual());
    TEST_ASSERT_EQUAL_INT(1, caja.memoria.vecesIniciado);
    TEST_ASSERT_EQUAL_UINT8(5, caja.memoria.ultimosParametros.longitudSecuencia);
}

void test_partida_completa_produce_la_secuencia_del_contrato_y_abre() {
    Escenario caja;
    caja.jugarPartidaCompleta();

    // cerradura, partida_iniciada, 3 x desafio_superado, cerradura, partida_resuelta.
    TEST_ASSERT_EQUAL_UINT32(7, caja.receptor.cantidad);
    verificarSuperado("memoria", 1, 10000, 1, caja.receptor.eventos[2]);
    verificarSuperado("distancia", 2, 15000, 1, caja.receptor.eventos[3]);
    verificarSuperado("luz", 3, 5000, 1, caja.receptor.eventos[4]);
    verificarCerradura(EstadoCerradura::Abierta, caja.receptor.eventos[5]);
    const EventoCaja& resuelta = caja.receptor.eventos[6];
    verificarTipo(TipoEvento::PartidaResuelta, resuelta);
    TEST_ASSERT_EQUAL_UINT32(1, resuelta.idPartida);
    TEST_ASSERT_EQUAL_UINT32(30000, resuelta.duracionMs);
    TEST_ASSERT_EQUAL_UINT8(3, resuelta.desafiosCompletados);
    TEST_ASSERT_EQUAL_UINT8(0, resuelta.errores);
    TEST_ASSERT_EQUAL_UINT16(150, resuelta.tiempoRestanteS);

    TEST_ASSERT_TRUE(caja.partida.estado() == EstadoPartida::Resuelta);
    TEST_ASSERT_EQUAL_STRING("ninguno", caja.partida.desafioActual());
    TEST_ASSERT_EQUAL_UINT16(150, caja.partida.tiempoRestanteS(90000));  // Queda fijo.
}

void test_cada_desafio_empieza_cuando_se_supera_el_anterior() {
    Escenario caja;
    caja.partida.pulsarInicio(0);
    TEST_ASSERT_EQUAL_INT(0, caja.distancia.vecesIniciado);
    caja.superar(caja.memoria, 1000);
    TEST_ASSERT_EQUAL_STRING("distancia", caja.partida.desafioActual());
    TEST_ASSERT_EQUAL_INT(1, caja.distancia.vecesIniciado);
    TEST_ASSERT_EQUAL_INT(0, caja.luz.vecesIniciado);
}

void test_actualizar_sin_partida_no_toca_los_desafios() {
    Escenario caja;
    caja.partida.actualizar(100);
    TEST_ASSERT_EQUAL_INT(0, caja.memoria.vecesActualizado);
    TEST_ASSERT_EQUAL_UINT32(0, caja.receptor.cantidad);
}

void test_iniciar_en_plena_partida_empieza_una_nueva() {
    Escenario caja;
    caja.partida.pulsarInicio(0);
    caja.superar(caja.memoria, 1000);
    caja.receptor.olvidar();

    caja.partida.pulsarInicio(2000);
    TEST_ASSERT_EQUAL_INT(1, caja.distancia.vecesDetenido);
    TEST_ASSERT_EQUAL_UINT32(2, caja.partida.idPartida());
    TEST_ASSERT_EQUAL_STRING("memoria", caja.partida.desafioActual());
    TEST_ASSERT_EQUAL_INT(2, caja.memoria.vecesIniciado);
    TEST_ASSERT_EQUAL_UINT32(2, caja.receptor.cantidad);
    verificarTipo(TipoEvento::PartidaIniciada, caja.receptor.eventos[1]);
    TEST_ASSERT_EQUAL_UINT16(LimitePartidaS, caja.partida.tiempoRestanteS(2000));
}

void test_partida_resuelta_se_puede_volver_a_jugar() {
    Escenario caja;
    caja.jugarPartidaCompleta();
    caja.partida.pulsarInicio(40000);
    TEST_ASSERT_TRUE(caja.partida.estado() == EstadoPartida::EnCurso);
    TEST_ASSERT_EQUAL_UINT32(2, caja.partida.idPartida());
    TEST_ASSERT_EQUAL_INT(2, caja.memoria.vecesIniciado);
}

// --- Orden aleatorio -------------------------------------------------------------------------

void test_el_orden_sale_del_generador() {
    EscenarioAleatorio caja;
    // Fisher-Yates desde (memoria, distancia, luz): 0 de 3 cambia luz por memoria, y 0 de 2
    // cambia distancia por luz.
    caja.generador.fijarValores({0, 0});
    caja.partida.pulsarInicio(0);

    TEST_ASSERT_EQUAL_UINT32(2, caja.generador.cantidadLimites);
    TEST_ASSERT_EQUAL_UINT32(3, caja.generador.limitesPedidos[0]);
    TEST_ASSERT_EQUAL_UINT32(2, caja.generador.limitesPedidos[1]);
    verificarOrden("distancia", "luz", "memoria", caja.receptor.eventos[1]);
    TEST_ASSERT_EQUAL_STRING("distancia", caja.partida.desafioActual());
    TEST_ASSERT_EQUAL_INT(0, caja.memoria.vecesIniciado);
}

void test_la_partida_sigue_el_orden_sorteado_y_cuenta_las_etapas() {
    EscenarioAleatorio caja;
    caja.generador.fijarValores({0, 0});  // distancia, luz, memoria.
    caja.partida.pulsarInicio(0);
    caja.distancia.superar();
    caja.partida.actualizar(4000);
    caja.luz.superar();
    caja.partida.actualizar(9000);
    TEST_ASSERT_EQUAL_STRING("memoria", caja.partida.desafioActual());
    caja.memoria.superar();
    caja.partida.actualizar(20000);

    verificarSuperado("distancia", 1, 4000, 1, caja.receptor.eventos[2]);
    verificarSuperado("luz", 2, 5000, 1, caja.receptor.eventos[3]);
    verificarSuperado("memoria", 3, 11000, 1, caja.receptor.eventos[4]);
    TEST_ASSERT_TRUE(caja.partida.estado() == EstadoPartida::Resuelta);
}

void test_cada_partida_sortea_un_orden_nuevo() {
    EscenarioAleatorio caja;
    caja.generador.fijarValores({0, 0});
    caja.partida.pulsarInicio(0);
    caja.receptor.olvidar();
    caja.generador.fijarValores({1, 1});  // 1 de 3 cambia luz por distancia; 1 de 2 no cambia.
    caja.partida.pulsarInicio(1000);

    TEST_ASSERT_EQUAL_UINT32(4, caja.generador.cantidadLimites);
    verificarOrden("memoria", "luz", "distancia", caja.receptor.eventos[1]);
}

void test_sin_valores_el_generador_deja_el_orden_fijo() {
    EscenarioAleatorio caja;
    caja.partida.pulsarInicio(0);
    verificarOrden("memoria", "distancia", "luz", caja.receptor.eventos[1]);
}

// --- Errores permitidos y partida perdida -----------------------------------------------------

void test_fallo_dentro_de_lo_permitido_reintenta_el_mismo_desafio() {
    Escenario caja;
    caja.partida.pulsarInicio(0);
    caja.receptor.olvidar();

    caja.fallar(caja.memoria, 4000);  // Como un juego de la P4: cuenta un error.
    TEST_ASSERT_EQUAL_UINT32(1, caja.receptor.cantidad);
    const EventoCaja& fallo = caja.receptor.eventos[0];
    verificarTipo(TipoEvento::DesafioFallado, fallo);
    TEST_ASSERT_EQUAL_STRING("memoria", fallo.desafio);
    TEST_ASSERT_EQUAL_UINT8(1, fallo.etapa);
    TEST_ASSERT_EQUAL_UINT8(1, fallo.intentos);
    TEST_ASSERT_EQUAL_UINT8(1, fallo.errores);
    TEST_ASSERT_EQUAL_INT(2, caja.memoria.vecesIniciado);
    TEST_ASSERT_EQUAL_STRING("memoria", caja.partida.desafioActual());

    // La duracion cuenta desde el primer intento.
    caja.superar(caja.memoria, 9000);
    const EventoCaja& superado = caja.receptor.eventos[1];
    verificarSuperado("memoria", 1, 9000, 2, superado);
    TEST_ASSERT_EQUAL_UINT8(1, superado.errores);
}

void test_superar_los_errores_permitidos_pierde_la_partida() {
    Escenario caja;  // Normal: 2 errores permitidos por desafio.
    caja.partida.pulsarInicio(0);
    caja.superar(caja.memoria, 5000);
    caja.fallar(caja.distancia, 8000);
    caja.fallar(caja.distancia, 11000);
    caja.receptor.olvidar();

    caja.fallar(caja.distancia, 14000);  // Tercer error: 3 > 2.
    TEST_ASSERT_EQUAL_UINT32(2, caja.receptor.cantidad);
    const EventoCaja& fallo = caja.receptor.eventos[0];
    verificarTipo(TipoEvento::DesafioFallado, fallo);
    TEST_ASSERT_EQUAL_UINT8(3, fallo.intentos);
    TEST_ASSERT_EQUAL_UINT8(3, fallo.errores);

    const EventoCaja& perdida = caja.receptor.eventos[1];
    verificarPerdida(MotivoPerdida::Errores, "distancia", 2, perdida);
    TEST_ASSERT_EQUAL_UINT32(14000, perdida.duracionMs);
    TEST_ASSERT_EQUAL_UINT8(1, perdida.desafiosCompletados);
    TEST_ASSERT_EQUAL_UINT8(3, perdida.errores);
    TEST_ASSERT_EQUAL_UINT16(166, perdida.tiempoRestanteS);

    TEST_ASSERT_TRUE(caja.partida.estado() == EstadoPartida::Perdida);
    TEST_ASSERT_EQUAL_STRING("ninguno", caja.partida.desafioActual());
    TEST_ASSERT_EQUAL_INT(1, caja.distancia.vecesDetenido);  // Apaga sus LEDs.
    TEST_ASSERT_EQUAL_INT(3, caja.distancia.vecesIniciado);  // No hay un cuarto intento.
}

void test_al_perder_la_cerradura_queda_cerrada() {
    Escenario caja;
    caja.elegirDificultad(Dificultad::Dificil);  // 1 error permitido.
    caja.partida.pulsarInicio(0);
    caja.fallar(caja.memoria, 1000);
    caja.fallar(caja.memoria, 2000);
    for (size_t indice = 0; indice < caja.receptor.cantidad; ++indice) {
        const EventoCaja& evento = caja.receptor.eventos[indice];
        if (evento.tipo == TipoEvento::Cerradura) {
            TEST_ASSERT_TRUE(evento.cerradura == EstadoCerradura::Cerrada);
        }
    }
    verificarPerdida(MotivoPerdida::Errores, "memoria", 1, caja.receptor.ultimo());
}

void test_los_errores_que_cuenta_el_juego_se_suman() {
    Escenario caja;
    caja.partida.pulsarInicio(0);
    caja.superar(caja.memoria, 5000, 2);  // Se supera con 2 errores: no se pierde.
    caja.superar(caja.distancia, 9000, 1);
    caja.superar(caja.luz, 12000);
    TEST_ASSERT_EQUAL_UINT8(2, caja.receptor.eventos[2].errores);
    TEST_ASSERT_EQUAL_UINT8(1, caja.receptor.eventos[3].errores);
    TEST_ASSERT_EQUAL_UINT8(3, caja.receptor.ultimo().errores);  // Total de la partida.
}

void test_un_fallo_con_varios_errores_puede_perder_de_una_vez() {
    Escenario caja;
    caja.partida.pulsarInicio(0);
    caja.fallar(caja.memoria, 3000, 3);  // El juego conto 3 errores: 3 > 2.
    verificarPerdida(MotivoPerdida::Errores, "memoria", 1, caja.receptor.ultimo());
}

void test_actualizar_con_la_partida_perdida_no_hace_nada() {
    Escenario caja;
    caja.elegirDificultad(Dificultad::Dificil);
    caja.partida.pulsarInicio(0);
    caja.fallar(caja.memoria, 1000);
    caja.fallar(caja.memoria, 2000);
    const size_t eventosAntes = caja.receptor.cantidad;
    const int actualizacionesAntes = caja.memoria.vecesActualizado;
    caja.partida.actualizar(500000);
    TEST_ASSERT_EQUAL_UINT32(eventosAntes, caja.receptor.cantidad);
    TEST_ASSERT_EQUAL_INT(actualizacionesAntes, caja.memoria.vecesActualizado);
}

void test_partida_perdida_se_puede_volver_a_jugar() {
    Escenario caja;
    caja.elegirDificultad(Dificultad::Dificil);
    caja.partida.pulsarInicio(0);
    caja.fallar(caja.memoria, 1000);
    caja.fallar(caja.memoria, 2000);
    caja.partida.pulsarInicio(3000);
    TEST_ASSERT_TRUE(caja.partida.estado() == EstadoPartida::EnCurso);
    TEST_ASSERT_EQUAL_UINT32(2, caja.partida.idPartida());

    caja.fallar(caja.memoria, 4000);  // Los errores empiezan de cero.
    TEST_ASSERT_TRUE(caja.partida.estado() == EstadoPartida::EnCurso);
}

// --- Limite de 180 s -------------------------------------------------------------------------

void test_el_tiempo_restante_baja_durante_la_partida() {
    Escenario caja;
    caja.partida.pulsarInicio(1000);
    TEST_ASSERT_EQUAL_UINT16(180, caja.partida.tiempoRestanteS(1000));
    TEST_ASSERT_EQUAL_UINT16(149, caja.partida.tiempoRestanteS(31500));
    TEST_ASSERT_EQUAL_UINT16(0, caja.partida.tiempoRestanteS(181000));
}

void test_a_los_180_s_se_pierde_por_tiempo() {
    Escenario caja;
    caja.partida.pulsarInicio(0);
    caja.superar(caja.memoria, 60000);
    caja.partida.actualizar(179999);
    TEST_ASSERT_TRUE(caja.partida.estado() == EstadoPartida::EnCurso);
    caja.receptor.olvidar();
    const int actualizacionesAntes = caja.distancia.vecesActualizado;

    caja.partida.actualizar(180000);
    // Solo partida_perdida: sin desafio_fallado (contrato, seccion 3.2).
    TEST_ASSERT_EQUAL_UINT32(1, caja.receptor.cantidad);
    const EventoCaja& perdida = caja.receptor.eventos[0];
    verificarPerdida(MotivoPerdida::Tiempo, "distancia", 2, perdida);
    TEST_ASSERT_EQUAL_UINT32(180000, perdida.duracionMs);
    TEST_ASSERT_EQUAL_UINT8(1, perdida.desafiosCompletados);
    TEST_ASSERT_EQUAL_UINT16(0, perdida.tiempoRestanteS);
    TEST_ASSERT_EQUAL_INT(actualizacionesAntes, caja.distancia.vecesActualizado);
    TEST_ASSERT_EQUAL_INT(1, caja.distancia.vecesDetenido);
    TEST_ASSERT_TRUE(caja.partida.estado() == EstadoPartida::Perdida);
}

void test_al_perder_por_tiempo_se_suman_los_errores_del_desafio_en_curso() {
    Escenario caja;
    caja.partida.pulsarInicio(0);
    caja.superar(caja.memoria, 60000, 1);
    caja.distancia.equivocarse(2);  // No llego a Superado ni a Fallado: nadie los sumo todavia.

    caja.partida.actualizar(180000);
    verificarPerdida(MotivoPerdida::Tiempo, "distancia", 2, caja.receptor.ultimo());
    TEST_ASSERT_EQUAL_UINT8(3, caja.receptor.ultimo().errores);
}

void test_el_tiempo_gana_aunque_el_desafio_se_supere_en_la_misma_vuelta() {
    Escenario caja;
    caja.partida.pulsarInicio(0);
    caja.superar(caja.memoria, 200000);
    verificarPerdida(MotivoPerdida::Tiempo, "memoria", 1, caja.receptor.ultimo());
}

void test_el_tiempo_soporta_el_desborde_de_millis() {
    Escenario caja;
    caja.partida.pulsarInicio(0xFFFFF000UL);
    caja.superar(caja.memoria, 0x00000FFFUL);  // 8191 ms despues, con millis() desbordado.
    TEST_ASSERT_EQUAL_UINT32(0x1FFFUL, caja.receptor.eventos[2].duracionMs);
    TEST_ASSERT_TRUE(caja.partida.estado() == EstadoPartida::EnCurso);
}

// --- Jugador, dificultad y parametros ----------------------------------------------------------

void test_el_jugador_y_la_dificultad_van_en_los_eventos() {
    Escenario caja;
    caja.configurar([](ConfiguracionJuego& configuracion) {
        configuracion.dificultad = Dificultad::Facil;
        configuracion.jugador.cambiar("lucia");
    });
    caja.partida.pulsarInicio(0);
    caja.superar(caja.memoria, 1000);
    const EventoCaja& superado = caja.receptor.eventos[2];
    TEST_ASSERT_EQUAL_STRING("lucia", superado.jugador);
    TEST_ASSERT_TRUE(superado.dificultad == Dificultad::Facil);
    TEST_ASSERT_EQUAL_UINT8(3, caja.memoria.ultimosParametros.longitudSecuencia);
}

void test_el_jugador_y_la_dificultad_quedan_fijos_durante_la_partida() {
    Escenario caja;
    caja.configurar(
        [](ConfiguracionJuego& configuracion) { configuracion.jugador.cambiar("lucia"); });
    caja.partida.pulsarInicio(0);
    caja.configurar([](ConfiguracionJuego& configuracion) {
        configuracion.dificultad = Dificultad::Dificil;
        configuracion.jugador.cambiar("mateo");
    });
    caja.fallar(caja.memoria, 1000);  // En dificil ya habria perdido: en normal, no.
    TEST_ASSERT_TRUE(caja.partida.estado() == EstadoPartida::EnCurso);
    TEST_ASSERT_EQUAL_UINT8(5, caja.memoria.ultimosParametros.longitudSecuencia);
    caja.superar(caja.memoria, 2000);
    TEST_ASSERT_EQUAL_STRING("lucia", caja.receptor.ultimo().jugador);
    TEST_ASSERT_TRUE(caja.receptor.ultimo().dificultad == Dificultad::Normal);

    caja.partida.pulsarInicio(3000);  // La proxima partida ya usa los valores nuevos.
    TEST_ASSERT_EQUAL_STRING("mateo", caja.receptor.ultimo().jugador);
    TEST_ASSERT_TRUE(caja.receptor.ultimo().dificultad == Dificultad::Dificil);
}

void test_la_calibracion_nueva_vale_desde_el_proximo_desafio() {
    Escenario caja;
    caja.partida.pulsarInicio(0);
    caja.configurar([](ConfiguracionJuego& configuracion) {
        configuracion.distanciaObjetivoCm = 35;
        configuracion.umbralLuzPorcentaje = 70;
    });
    caja.superar(caja.memoria, 1000);
    TEST_ASSERT_EQUAL_UINT8(35, caja.distancia.ultimosParametros.distanciaObjetivoCm);
    caja.superar(caja.distancia, 2000);
    TEST_ASSERT_EQUAL_UINT8(70, caja.luz.ultimosParametros.umbralLuzPorcentaje);
}

void test_las_metricas_del_juego_van_en_el_evento() {
    Escenario caja;
    caja.memoria.aciertosInformados = 8;
    caja.partida.pulsarInicio(0);
    caja.superar(caja.memoria, 1000);
    const MetricasDesafio& metricas = caja.receptor.eventos[2].metricas;
    TEST_ASSERT_EQUAL_UINT32(1, metricas.cantidad());
    TEST_ASSERT_EQUAL_STRING("aciertos", metricas.en(0).nombre);
    TEST_ASSERT_EQUAL_UINT32(8, metricas.en(0).valor);
}

// --- Modo manual ---------------------------------------------------------------------------

void test_en_modo_manual_el_pulsador_no_inicia() {
    Escenario caja;
    caja.pasarAModo(ModoCaja::Manual);
    caja.partida.pulsarInicio(0);
    TEST_ASSERT_EQUAL_UINT32(0, caja.receptor.cantidad);
    TEST_ASSERT_TRUE(caja.partida.estado() == EstadoPartida::Esperando);
}

void test_pasar_a_manual_abandona_la_partida_sin_eventos() {
    Escenario caja;
    caja.partida.pulsarInicio(0);
    caja.superar(caja.memoria, 1000);  // Queda en curso la distancia.
    caja.receptor.olvidar();

    caja.pasarAModo(ModoCaja::Manual);
    TEST_ASSERT_EQUAL_INT(1, caja.distancia.vecesDetenido);
    TEST_ASSERT_TRUE(caja.partida.estado() == EstadoPartida::Esperando);
    TEST_ASSERT_EQUAL_STRING("ninguno", caja.partida.desafioActual());
    TEST_ASSERT_EQUAL_UINT32(0, caja.receptor.cantidad);

    const int actualizacionesAntes = caja.distancia.vecesActualizado;
    caja.partida.actualizar(2000);
    TEST_ASSERT_EQUAL_INT(actualizacionesAntes, caja.distancia.vecesActualizado);
}

void test_pasar_a_manual_con_la_partida_resuelta_vuelve_a_esperando() {
    Escenario caja;
    caja.jugarPartidaCompleta();
    caja.pasarAModo(ModoCaja::Manual);
    TEST_ASSERT_TRUE(caja.partida.estado() == EstadoPartida::Esperando);
    TEST_ASSERT_EQUAL_INT(0, caja.luz.vecesDetenido);  // Ya no estaba activo.
}

// --- solicitudPartida (inicio por voz) -----------------------------------------------------

void test_solicitud_nueva_inicia_por_voz() {
    Escenario caja;
    caja.partida.recibirSolicitudPartida(1, 500);
    TEST_ASSERT_EQUAL_UINT32(2, caja.receptor.cantidad);
    TEST_ASSERT_TRUE(caja.receptor.eventos[1].origen == OrigenEvento::Voz);
    TEST_ASSERT_EQUAL_UINT32(1, caja.partida.solicitudPartida());
    TEST_ASSERT_TRUE(caja.partida.estado() == EstadoPartida::EnCurso);
}

void test_solicitud_repetida_no_inicia_dos_veces() {
    Escenario caja;
    caja.partida.recibirSolicitudPartida(1, 500);
    caja.receptor.olvidar();
    caja.partida.recibirSolicitudPartida(1, 900);  // P. ej., el get del Shadow al reconectar.
    TEST_ASSERT_EQUAL_UINT32(0, caja.receptor.cantidad);
    TEST_ASSERT_EQUAL_UINT32(1, caja.partida.idPartida());
}

void test_solicitud_con_partida_en_curso_se_adopta_sin_reiniciarla() {
    Escenario caja;
    caja.partida.pulsarInicio(0);
    caja.superar(caja.memoria, 1000);
    caja.receptor.olvidar();

    // P. ej., un pedido por voz que quedo pendiente sin red y llega al reconectar.
    caja.partida.recibirSolicitudPartida(4, 2000);
    TEST_ASSERT_EQUAL_UINT32(0, caja.receptor.cantidad);
    TEST_ASSERT_EQUAL_UINT32(1, caja.partida.idPartida());
    TEST_ASSERT_EQUAL_STRING("distancia", caja.partida.desafioActual());
    TEST_ASSERT_EQUAL_UINT32(4, caja.partida.solicitudPartida());
}

void test_solicitud_despues_de_terminar_inicia_otra_partida() {
    Escenario caja;
    caja.jugarPartidaCompleta();
    caja.partida.recibirSolicitudPartida(1, 40000);
    TEST_ASSERT_TRUE(caja.partida.estado() == EstadoPartida::EnCurso);
    TEST_ASSERT_EQUAL_UINT32(2, caja.partida.idPartida());
}

void test_solicitud_restaurada_de_la_nvs_no_inicia() {
    Escenario caja;
    caja.partida.restaurarContadores(11, 7);
    caja.partida.recibirSolicitudPartida(7, 0);
    TEST_ASSERT_EQUAL_UINT32(0, caja.receptor.cantidad);

    caja.partida.recibirSolicitudPartida(8, 100);
    TEST_ASSERT_EQUAL_UINT32(12, caja.partida.idPartida());
}

void test_en_modo_manual_la_solicitud_se_adopta_sin_iniciar() {
    Escenario caja;
    caja.pasarAModo(ModoCaja::Manual);
    caja.partida.recibirSolicitudPartida(5, 0);
    TEST_ASSERT_EQUAL_UINT32(0, caja.receptor.cantidad);
    TEST_ASSERT_EQUAL_UINT32(5, caja.partida.solicitudPartida());

    // Al volver a modo juego, esa solicitud ya esta atendida: no inicia sola.
    caja.pasarAModo(ModoCaja::Juego);
    caja.partida.recibirSolicitudPartida(5, 100);
    TEST_ASSERT_EQUAL_UINT32(0, caja.receptor.cantidad);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_al_arrancar_espera_sin_desafio);
    RUN_TEST(test_pulsar_inicio_cierra_la_cerradura_y_empieza_la_primera_etapa);
    RUN_TEST(test_partida_completa_produce_la_secuencia_del_contrato_y_abre);
    RUN_TEST(test_cada_desafio_empieza_cuando_se_supera_el_anterior);
    RUN_TEST(test_actualizar_sin_partida_no_toca_los_desafios);
    RUN_TEST(test_iniciar_en_plena_partida_empieza_una_nueva);
    RUN_TEST(test_partida_resuelta_se_puede_volver_a_jugar);
    RUN_TEST(test_el_orden_sale_del_generador);
    RUN_TEST(test_la_partida_sigue_el_orden_sorteado_y_cuenta_las_etapas);
    RUN_TEST(test_cada_partida_sortea_un_orden_nuevo);
    RUN_TEST(test_sin_valores_el_generador_deja_el_orden_fijo);
    RUN_TEST(test_fallo_dentro_de_lo_permitido_reintenta_el_mismo_desafio);
    RUN_TEST(test_superar_los_errores_permitidos_pierde_la_partida);
    RUN_TEST(test_al_perder_la_cerradura_queda_cerrada);
    RUN_TEST(test_los_errores_que_cuenta_el_juego_se_suman);
    RUN_TEST(test_un_fallo_con_varios_errores_puede_perder_de_una_vez);
    RUN_TEST(test_actualizar_con_la_partida_perdida_no_hace_nada);
    RUN_TEST(test_partida_perdida_se_puede_volver_a_jugar);
    RUN_TEST(test_el_tiempo_restante_baja_durante_la_partida);
    RUN_TEST(test_a_los_180_s_se_pierde_por_tiempo);
    RUN_TEST(test_al_perder_por_tiempo_se_suman_los_errores_del_desafio_en_curso);
    RUN_TEST(test_el_tiempo_gana_aunque_el_desafio_se_supere_en_la_misma_vuelta);
    RUN_TEST(test_el_tiempo_soporta_el_desborde_de_millis);
    RUN_TEST(test_el_jugador_y_la_dificultad_van_en_los_eventos);
    RUN_TEST(test_el_jugador_y_la_dificultad_quedan_fijos_durante_la_partida);
    RUN_TEST(test_la_calibracion_nueva_vale_desde_el_proximo_desafio);
    RUN_TEST(test_las_metricas_del_juego_van_en_el_evento);
    RUN_TEST(test_en_modo_manual_el_pulsador_no_inicia);
    RUN_TEST(test_pasar_a_manual_abandona_la_partida_sin_eventos);
    RUN_TEST(test_pasar_a_manual_con_la_partida_resuelta_vuelve_a_esperando);
    RUN_TEST(test_solicitud_nueva_inicia_por_voz);
    RUN_TEST(test_solicitud_repetida_no_inicia_dos_veces);
    RUN_TEST(test_solicitud_con_partida_en_curso_se_adopta_sin_reiniciarla);
    RUN_TEST(test_solicitud_despues_de_terminar_inicia_otra_partida);
    RUN_TEST(test_solicitud_restaurada_de_la_nvs_no_inicia);
    RUN_TEST(test_en_modo_manual_la_solicitud_se_adopta_sin_iniciar);
    return UNITY_END();
}
