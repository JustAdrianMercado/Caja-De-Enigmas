// Pruebas de ParametrosJuego, NombreJugador y ConfiguracionJuego en la PC: tabla de
// dificultades v3, rangos, textos del contrato, jugador y valores leidos de la NVS.
// Ejecutar desde firmware/: pio test -e pruebas

#include <unity.h>

#include "ParametrosJuego.h"

void setUp() {}
void tearDown() {}

// --- Tabla de dificultades (contrato, seccion 2) ----------------------------------------------

void test_facil_tiene_los_valores_de_la_tabla() {
    const ParametrosJuego parametros = ParametrosJuego::armar(Dificultad::Facil, 20, 40);
    TEST_ASSERT_EQUAL_UINT8(3, parametros.longitudSecuencia);
    TEST_ASSERT_EQUAL_UINT16(800, parametros.duracionColorMs);
    TEST_ASSERT_EQUAL_UINT8(1, parametros.objetivosDistancia);
    TEST_ASSERT_EQUAL_UINT8(3, parametros.toleranciaCm);
    TEST_ASSERT_EQUAL_UINT16(2000, parametros.estabilidadDistanciaMs);
    TEST_ASSERT_EQUAL_UINT8(3, parametros.aciertosLuz);
    TEST_ASSERT_EQUAL_UINT16(3000, parametros.ventanaReaccionMs);
    TEST_ASSERT_FALSE(parametros.hayLucesEnganosas);
    TEST_ASSERT_EQUAL_UINT8(3, parametros.erroresPermitidos);
}

void test_normal_tiene_los_valores_de_la_tabla() {
    const ParametrosJuego parametros = ParametrosJuego::armar(Dificultad::Normal, 20, 40);
    TEST_ASSERT_EQUAL_UINT8(5, parametros.longitudSecuencia);
    TEST_ASSERT_EQUAL_UINT16(500, parametros.duracionColorMs);
    TEST_ASSERT_EQUAL_UINT8(2, parametros.objetivosDistancia);
    TEST_ASSERT_EQUAL_UINT8(2, parametros.toleranciaCm);
    TEST_ASSERT_EQUAL_UINT16(3000, parametros.estabilidadDistanciaMs);
    TEST_ASSERT_EQUAL_UINT8(5, parametros.aciertosLuz);
    TEST_ASSERT_EQUAL_UINT16(2000, parametros.ventanaReaccionMs);
    TEST_ASSERT_TRUE(parametros.hayLucesEnganosas);
    TEST_ASSERT_EQUAL_UINT8(2, parametros.erroresPermitidos);
}

void test_dificil_tiene_los_valores_de_la_tabla() {
    const ParametrosJuego parametros = ParametrosJuego::armar(Dificultad::Dificil, 20, 40);
    TEST_ASSERT_EQUAL_UINT8(7, parametros.longitudSecuencia);
    TEST_ASSERT_EQUAL_UINT16(300, parametros.duracionColorMs);
    TEST_ASSERT_EQUAL_UINT8(3, parametros.objetivosDistancia);
    TEST_ASSERT_EQUAL_UINT8(2, parametros.toleranciaCm);
    TEST_ASSERT_EQUAL_UINT16(4000, parametros.estabilidadDistanciaMs);
    TEST_ASSERT_EQUAL_UINT8(7, parametros.aciertosLuz);
    TEST_ASSERT_EQUAL_UINT16(1000, parametros.ventanaReaccionMs);
    TEST_ASSERT_TRUE(parametros.hayLucesEnganosas);
    TEST_ASSERT_EQUAL_UINT8(1, parametros.erroresPermitidos);
}

void test_los_valores_reportados_salen_de_la_misma_tabla() {
    TEST_ASSERT_EQUAL_UINT8(3, ParametrosJuego::longitudSecuenciaDe(Dificultad::Facil));
    TEST_ASSERT_EQUAL_UINT8(7, ParametrosJuego::longitudSecuenciaDe(Dificultad::Dificil));
    TEST_ASSERT_EQUAL_UINT8(3, ParametrosJuego::toleranciaCmDe(Dificultad::Facil));
    TEST_ASSERT_EQUAL_UINT8(2, ParametrosJuego::toleranciaCmDe(Dificultad::Normal));
}

void test_armar_conserva_la_calibracion() {
    const ParametrosJuego parametros = ParametrosJuego::armar(Dificultad::Dificil, 35, 90);
    TEST_ASSERT_EQUAL_UINT8(35, parametros.distanciaObjetivoCm);
    TEST_ASSERT_EQUAL_UINT8(90, parametros.umbralLuzPorcentaje);
}

void test_por_defecto_es_normal_con_20_cm_y_40_por_ciento() {
    const ParametrosJuego parametros = ParametrosJuego::porDefecto();
    TEST_ASSERT_EQUAL_UINT8(5, parametros.longitudSecuencia);
    TEST_ASSERT_EQUAL_UINT8(20, parametros.distanciaObjetivoCm);
    TEST_ASSERT_EQUAL_UINT8(40, parametros.umbralLuzPorcentaje);
}

// --- Rangos ------------------------------------------------------------------------------------

void test_distancia_objetivo_acepta_los_extremos_10_y_40() {
    TEST_ASSERT_TRUE(ParametrosJuego::esDistanciaObjetivoValida(10));
    TEST_ASSERT_TRUE(ParametrosJuego::esDistanciaObjetivoValida(40));
}

void test_distancia_objetivo_rechaza_lo_que_queda_fuera() {
    TEST_ASSERT_FALSE(ParametrosJuego::esDistanciaObjetivoValida(9));
    TEST_ASSERT_FALSE(ParametrosJuego::esDistanciaObjetivoValida(41));
    TEST_ASSERT_FALSE(ParametrosJuego::esDistanciaObjetivoValida(-20));
    TEST_ASSERT_FALSE(ParametrosJuego::esDistanciaObjetivoValida(276));  // 20 + 256.
}

void test_umbral_de_luz_acepta_los_extremos_10_y_95() {
    TEST_ASSERT_TRUE(ParametrosJuego::esUmbralLuzValido(10));
    TEST_ASSERT_TRUE(ParametrosJuego::esUmbralLuzValido(95));
}

void test_umbral_de_luz_rechaza_lo_que_queda_fuera() {
    TEST_ASSERT_FALSE(ParametrosJuego::esUmbralLuzValido(9));
    TEST_ASSERT_FALSE(ParametrosJuego::esUmbralLuzValido(96));
    TEST_ASSERT_FALSE(ParametrosJuego::esUmbralLuzValido(-70));
}

// --- Textos de la dificultad ---------------------------------------------------------------

void test_texto_de_cada_dificultad_es_el_del_contrato() {
    TEST_ASSERT_EQUAL_STRING("facil", ParametrosJuego::textoDificultad(Dificultad::Facil));
    TEST_ASSERT_EQUAL_STRING("normal", ParametrosJuego::textoDificultad(Dificultad::Normal));
    TEST_ASSERT_EQUAL_STRING("dificil", ParametrosJuego::textoDificultad(Dificultad::Dificil));
}

void test_leer_dificultad_acepta_los_tres_textos_del_contrato() {
    Dificultad dificultad = Dificultad::Normal;
    TEST_ASSERT_TRUE(ParametrosJuego::leerDificultad("facil", dificultad));
    TEST_ASSERT_TRUE(dificultad == Dificultad::Facil);
    TEST_ASSERT_TRUE(ParametrosJuego::leerDificultad("dificil", dificultad));
    TEST_ASSERT_TRUE(dificultad == Dificultad::Dificil);
    TEST_ASSERT_TRUE(ParametrosJuego::leerDificultad("normal", dificultad));
    TEST_ASSERT_TRUE(dificultad == Dificultad::Normal);
}

void test_leer_dificultad_rechaza_otros_textos_sin_cambiar_nada() {
    Dificultad dificultad = Dificultad::Dificil;
    TEST_ASSERT_FALSE(ParametrosJuego::leerDificultad("Facil", dificultad));
    TEST_ASSERT_FALSE(ParametrosJuego::leerDificultad("medio", dificultad));  // Sinonimo de Alexa.
    TEST_ASSERT_FALSE(ParametrosJuego::leerDificultad("", dificultad));
    TEST_ASSERT_FALSE(ParametrosJuego::leerDificultad(nullptr, dificultad));
    TEST_ASSERT_TRUE(dificultad == Dificultad::Dificil);
}

// --- NombreJugador -------------------------------------------------------------------------

void test_jugador_por_defecto_es_invitado() {
    const NombreJugador jugador;
    TEST_ASSERT_EQUAL_STRING("invitado", jugador.texto());
}

void test_jugador_acepta_de_2_a_20_letras_minusculas() {
    TEST_ASSERT_TRUE(NombreJugador::esValido("ab"));
    TEST_ASSERT_TRUE(NombreJugador::esValido("lucia"));
    TEST_ASSERT_TRUE(NombreJugador::esValido("abcdefghijklmnopqrst"));  // 20 letras.
}

void test_jugador_rechaza_lo_que_no_cumple_el_contrato() {
    TEST_ASSERT_FALSE(NombreJugador::esValido("a"));                      // Corto.
    TEST_ASSERT_FALSE(NombreJugador::esValido("abcdefghijklmnopqrstu"));  // 21 letras.
    TEST_ASSERT_FALSE(NombreJugador::esValido("Lucia"));                  // Mayuscula.
    TEST_ASSERT_FALSE(NombreJugador::esValido("lucía"));                  // Tilde.
    TEST_ASSERT_FALSE(NombreJugador::esValido("ana maria"));              // Espacio.
    TEST_ASSERT_FALSE(NombreJugador::esValido("mateo2"));                 // Digito.
    TEST_ASSERT_FALSE(NombreJugador::esValido(""));
    TEST_ASSERT_FALSE(NombreJugador::esValido(nullptr));
}

void test_cambiar_jugador_invalido_no_cambia_nada() {
    NombreJugador jugador;
    TEST_ASSERT_TRUE(jugador.cambiar("santiago"));
    TEST_ASSERT_FALSE(jugador.cambiar("X"));
    TEST_ASSERT_EQUAL_STRING("santiago", jugador.texto());
}

// --- ConfiguracionJuego --------------------------------------------------------------------

void test_configuracion_de_fabrica() {
    const ConfiguracionJuego configuracion;
    TEST_ASSERT_TRUE(configuracion.modo == ModoCaja::Juego);
    TEST_ASSERT_TRUE(configuracion.dificultad == Dificultad::Normal);
    TEST_ASSERT_EQUAL_UINT8(20, configuracion.distanciaObjetivoCm);
    TEST_ASSERT_EQUAL_UINT8(40, configuracion.umbralLuzPorcentaje);
    TEST_ASSERT_EQUAL_STRING("invitado", configuracion.jugador.texto());
}

void test_parametros_de_la_configuracion_usan_la_tabla_y_la_calibracion() {
    ConfiguracionJuego configuracion;
    configuracion.dificultad = Dificultad::Facil;
    configuracion.distanciaObjetivoCm = 30;
    configuracion.umbralLuzPorcentaje = 60;
    const ParametrosJuego parametros = configuracion.parametros();
    TEST_ASSERT_EQUAL_UINT8(3, parametros.longitudSecuencia);
    TEST_ASSERT_EQUAL_UINT8(3, parametros.toleranciaCm);
    TEST_ASSERT_EQUAL_UINT8(30, parametros.distanciaObjetivoCm);
    TEST_ASSERT_EQUAL_UINT8(60, parametros.umbralLuzPorcentaje);
}

void test_solo_el_modo_manual_acepta_ordenes_de_cerradura() {
    ConfiguracionJuego configuracion;
    TEST_ASSERT_FALSE(configuracion.aceptaOrdenesDeCerradura());
    configuracion.modo = ModoCaja::Manual;
    TEST_ASSERT_TRUE(configuracion.aceptaOrdenesDeCerradura());
}

void test_valores_guardados_validos_se_recuperan() {
    const ConfiguracionJuego configuracion =
        ConfiguracionJuego::desdeValoresGuardados(1, 2, 35, 90, "mateo");
    TEST_ASSERT_TRUE(configuracion.modo == ModoCaja::Manual);
    TEST_ASSERT_TRUE(configuracion.dificultad == Dificultad::Dificil);
    TEST_ASSERT_EQUAL_UINT8(35, configuracion.distanciaObjetivoCm);
    TEST_ASSERT_EQUAL_UINT8(90, configuracion.umbralLuzPorcentaje);
    TEST_ASSERT_EQUAL_STRING("mateo", configuracion.jugador.texto());
}

void test_cada_valor_guardado_invalido_vuelve_al_de_fabrica() {
    const ConfiguracionJuego configuracion =
        ConfiguracionJuego::desdeValoresGuardados(7, 2, 255, 90, "");
    TEST_ASSERT_TRUE(configuracion.modo == ModoCaja::Juego);           // 7 no es un modo.
    TEST_ASSERT_TRUE(configuracion.dificultad == Dificultad::Dificil);  // Valido: se conserva.
    TEST_ASSERT_EQUAL_UINT8(DistanciaObjetivoPorDefectoCm, configuracion.distanciaObjetivoCm);
    TEST_ASSERT_EQUAL_UINT8(90, configuracion.umbralLuzPorcentaje);
    TEST_ASSERT_EQUAL_STRING("invitado", configuracion.jugador.texto());  // NVS sin jugador.
}

void test_comparar_configuraciones_incluye_al_jugador() {
    ConfiguracionJuego una;
    ConfiguracionJuego otra;
    TEST_ASSERT_TRUE(una == otra);
    otra.umbralLuzPorcentaje = 41;
    TEST_ASSERT_TRUE(una != otra);
    otra = una;
    otra.jugador.cambiar("lucia");
    TEST_ASSERT_TRUE(una != otra);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_facil_tiene_los_valores_de_la_tabla);
    RUN_TEST(test_normal_tiene_los_valores_de_la_tabla);
    RUN_TEST(test_dificil_tiene_los_valores_de_la_tabla);
    RUN_TEST(test_los_valores_reportados_salen_de_la_misma_tabla);
    RUN_TEST(test_armar_conserva_la_calibracion);
    RUN_TEST(test_por_defecto_es_normal_con_20_cm_y_40_por_ciento);
    RUN_TEST(test_distancia_objetivo_acepta_los_extremos_10_y_40);
    RUN_TEST(test_distancia_objetivo_rechaza_lo_que_queda_fuera);
    RUN_TEST(test_umbral_de_luz_acepta_los_extremos_10_y_95);
    RUN_TEST(test_umbral_de_luz_rechaza_lo_que_queda_fuera);
    RUN_TEST(test_texto_de_cada_dificultad_es_el_del_contrato);
    RUN_TEST(test_leer_dificultad_acepta_los_tres_textos_del_contrato);
    RUN_TEST(test_leer_dificultad_rechaza_otros_textos_sin_cambiar_nada);
    RUN_TEST(test_jugador_por_defecto_es_invitado);
    RUN_TEST(test_jugador_acepta_de_2_a_20_letras_minusculas);
    RUN_TEST(test_jugador_rechaza_lo_que_no_cumple_el_contrato);
    RUN_TEST(test_cambiar_jugador_invalido_no_cambia_nada);
    RUN_TEST(test_configuracion_de_fabrica);
    RUN_TEST(test_parametros_de_la_configuracion_usan_la_tabla_y_la_calibracion);
    RUN_TEST(test_solo_el_modo_manual_acepta_ordenes_de_cerradura);
    RUN_TEST(test_valores_guardados_validos_se_recuperan);
    RUN_TEST(test_cada_valor_guardado_invalido_vuelve_al_de_fabrica);
    RUN_TEST(test_comparar_configuraciones_incluye_al_jugador);
    return UNITY_END();
}
