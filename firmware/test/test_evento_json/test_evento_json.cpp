// Pruebas de EventoJson y RelojUtc en la PC: el JSON de cada evento tiene que pasar la
// validacion de la Lambda de almacenamiento (docs/contratos.md, seccion 3.2).
// Ejecutar desde firmware/: pio test -e pruebas

#include <unity.h>

#include <string.h>

#include "EventoJson.h"
#include "RelojUtc.h"

namespace {

constexpr char HoraDePrueba[] = "2026-11-21T15:20:03.120Z";
constexpr uint32_t SeqDePrueba = 1533;

void escribirEvento(const EventoCaja& evento, const char* tsObjeto, char* destino,
                    size_t capacidad) {
    TEST_ASSERT_TRUE(EventoJson::escribir(evento, SeqDePrueba, tsObjeto, destino, capacidad));
}

// Los datos que comparten todos los eventos de una partida.
EventoCaja eventoDePartida(TipoEvento tipo) {
    EventoCaja evento;
    evento.tipo = tipo;
    evento.idPartida = 12;
    evento.jugador = "lucia";
    evento.dificultad = Dificultad::Normal;
    return evento;
}

}  // namespace

void setUp() {}
void tearDown() {}

// --- Un JSON por tipo, solo con sus campos ---------------------------------------------------

void test_partida_iniciada_con_el_orden_sorteado() {
    EventoCaja evento = eventoDePartida(TipoEvento::PartidaIniciada);
    evento.origen = OrigenEvento::Voz;
    evento.orden[0] = "luz";
    evento.orden[1] = "memoria";
    evento.orden[2] = "distancia";
    char json[EventoJson::TamanoMaximo];
    escribirEvento(evento, HoraDePrueba, json, sizeof(json));
    TEST_ASSERT_EQUAL_STRING(
        R"({"tipo":"partida_iniciada","seq":1533,"idPartida":12,"jugador":"lucia",)"
        R"("dificultad":"normal","origen":"voz","orden":["luz","memoria","distancia"],)"
        R"("tsObjeto":"2026-11-21T15:20:03.120Z"})",
        json);
}

void test_partida_iniciada_con_el_orden_incompleto_no_lo_informa() {
    EventoCaja evento = eventoDePartida(TipoEvento::PartidaIniciada);
    evento.orden[0] = "memoria";  // Faltan los otros dos: la Lambda rechazaria el orden.
    char json[EventoJson::TamanoMaximo];
    escribirEvento(evento, nullptr, json, sizeof(json));
    TEST_ASSERT_NULL(strstr(json, "orden"));
}

void test_sin_jugador_se_informa_invitado() {
    EventoCaja evento = eventoDePartida(TipoEvento::PartidaIniciada);
    evento.jugador = nullptr;
    char json[EventoJson::TamanoMaximo];
    escribirEvento(evento, nullptr, json, sizeof(json));
    TEST_ASSERT_NOT_NULL(strstr(json, R"("jugador":"invitado")"));
}

void test_desafio_superado_con_metricas() {
    EventoCaja evento = eventoDePartida(TipoEvento::DesafioSuperado);
    evento.desafio = "luz";
    evento.etapa = 1;
    evento.duracionMs = 18450;
    evento.intentos = 1;
    evento.errores = 1;
    evento.metricas.agregar("aciertos", 5);
    evento.metricas.agregar("reaccionMediaMs", 412);
    char json[EventoJson::TamanoMaximo];
    escribirEvento(evento, HoraDePrueba, json, sizeof(json));
    TEST_ASSERT_EQUAL_STRING(
        R"({"tipo":"desafio_superado","seq":1533,"idPartida":12,"jugador":"lucia",)"
        R"("dificultad":"normal","desafio":"luz","etapa":1,"duracionMs":18450,"intentos":1,)"
        R"("errores":1,"metricas":{"aciertos":5,"reaccionMediaMs":412},)"
        R"("tsObjeto":"2026-11-21T15:20:03.120Z"})",
        json);
}

void test_desafio_fallado_no_lleva_duracion_y_las_metricas_pueden_estar_vacias() {
    // Un juego de la P4 no escribe metricas: se publica un objeto vacio, que la Lambda acepta.
    EventoCaja evento = eventoDePartida(TipoEvento::DesafioFallado);
    evento.desafio = "memoria";
    evento.etapa = 2;
    evento.intentos = 1;
    evento.errores = 3;
    char json[EventoJson::TamanoMaximo];
    escribirEvento(evento, nullptr, json, sizeof(json));
    TEST_ASSERT_EQUAL_STRING(
        R"({"tipo":"desafio_fallado","seq":1533,"idPartida":12,"jugador":"lucia",)"
        R"("dificultad":"normal","desafio":"memoria","etapa":2,"intentos":1,"errores":3,)"
        R"("metricas":{}})",
        json);
}

void test_partida_resuelta() {
    EventoCaja evento = eventoDePartida(TipoEvento::PartidaResuelta);
    evento.duracionMs = 135020;
    evento.desafiosCompletados = 3;
    evento.errores = 2;
    evento.tiempoRestanteS = 45;
    char json[EventoJson::TamanoMaximo];
    escribirEvento(evento, nullptr, json, sizeof(json));
    TEST_ASSERT_EQUAL_STRING(
        R"({"tipo":"partida_resuelta","seq":1533,"idPartida":12,"jugador":"lucia",)"
        R"("dificultad":"normal","duracionMs":135020,"desafiosCompletados":3,"errores":2,)"
        R"("tiempoRestanteS":45})",
        json);
}

void test_partida_perdida_por_errores() {
    EventoCaja evento = eventoDePartida(TipoEvento::PartidaPerdida);
    evento.motivo = MotivoPerdida::Errores;
    evento.desafio = "memoria";
    evento.etapa = 2;
    evento.duracionMs = 58884;
    evento.desafiosCompletados = 1;
    evento.errores = 4;
    evento.tiempoRestanteS = 121;
    char json[EventoJson::TamanoMaximo];
    escribirEvento(evento, nullptr, json, sizeof(json));
    TEST_ASSERT_EQUAL_STRING(
        R"({"tipo":"partida_perdida","seq":1533,"idPartida":12,"jugador":"lucia",)"
        R"("dificultad":"normal","motivo":"errores","desafio":"memoria","etapa":2,)"
        R"("duracionMs":58884,"desafiosCompletados":1,"errores":4,"tiempoRestanteS":121})",
        json);
}

void test_partida_perdida_por_tiempo() {
    EventoCaja evento = eventoDePartida(TipoEvento::PartidaPerdida);
    evento.motivo = MotivoPerdida::Tiempo;
    evento.desafio = "distancia";
    evento.etapa = 3;
    char json[EventoJson::TamanoMaximo];
    escribirEvento(evento, nullptr, json, sizeof(json));
    TEST_ASSERT_NOT_NULL(strstr(json, R"("motivo":"tiempo","desafio":"distancia","etapa":3)"));
}

void test_cerradura_no_lleva_datos_de_partida() {
    EventoCaja evento = eventoDePartida(TipoEvento::Cerradura);  // idPartida y jugador sobran.
    evento.cerradura = EstadoCerradura::Abierta;
    evento.origen = OrigenEvento::Edge;
    char json[EventoJson::TamanoMaximo];
    escribirEvento(evento, nullptr, json, sizeof(json));
    TEST_ASSERT_EQUAL_STRING(
        R"({"tipo":"cerradura","seq":1533,"cerradura":"abierta","origen":"edge"})", json);
}

// --- Tamano ----------------------------------------------------------------------------------

void test_el_evento_mas_largo_entra_en_el_tamano_maximo() {
    // Todos los numeros en su maximo, el jugador mas largo y 6 metricas con nombres de 22
    // letras, como tiempoRespuestaMedioMs, el nombre mas largo del contrato.
    EventoCaja evento;
    evento.tipo = TipoEvento::DesafioSuperado;
    evento.idPartida = 4294967295UL;
    evento.jugador = "abcdefghijklmnopqrst";
    evento.dificultad = Dificultad::Dificil;
    evento.desafio = "distancia";
    evento.etapa = 3;
    evento.duracionMs = DuracionMaximaInformadaMs;
    evento.intentos = IntentosMaximosInformados;
    evento.errores = ErroresMaximosInformados;
    const char* const nombresLargos[] = {"metricaDeNombreLargo01", "metricaDeNombreLargo02",
                                         "metricaDeNombreLargo03", "metricaDeNombreLargo04",
                                         "metricaDeNombreLargo05", "metricaDeNombreLargo06"};
    for (const char* nombre : nombresLargos) {
        TEST_ASSERT_TRUE(evento.metricas.agregar(nombre, MetricasDesafio::ValorMaximo));
    }
    char json[EventoJson::TamanoMaximo];
    TEST_ASSERT_TRUE(EventoJson::escribir(evento, 4294967295UL, HoraDePrueba, json, sizeof(json)));
}

void test_evento_que_no_entra_se_rechaza() {
    EventoCaja evento;
    char json[16];
    TEST_ASSERT_FALSE(EventoJson::escribir(evento, SeqDePrueba, nullptr, json, sizeof(json)));
}

// --- Metricas --------------------------------------------------------------------------------

void test_las_metricas_se_saturan_y_tienen_un_limite() {
    MetricasDesafio metricas;
    TEST_ASSERT_TRUE(metricas.agregar("tiempoMedioObjetivoMs", 5000000UL));
    TEST_ASSERT_EQUAL_UINT32(MetricasDesafio::ValorMaximo, metricas.en(0).valor);
    for (size_t indice = 1; indice < MetricasDesafio::Capacidad; ++indice) {
        TEST_ASSERT_TRUE(metricas.agregar("aciertos", 1));
    }
    TEST_ASSERT_FALSE(metricas.agregar("tardias", 1));  // La septima no entra.
    TEST_ASSERT_EQUAL_UINT32(MetricasDesafio::Capacidad, metricas.cantidad());
}

void test_metrica_sin_nombre_se_rechaza() {
    MetricasDesafio metricas;
    TEST_ASSERT_FALSE(metricas.agregar(nullptr, 1));
    TEST_ASSERT_FALSE(metricas.agregar("", 1));
    TEST_ASSERT_EQUAL_UINT32(0, metricas.cantidad());
}

// --- Hora UTC (tsObjeto) ---------------------------------------------------------------------

void test_hora_con_el_formato_que_valida_la_lambda() {
    char texto[RelojUtc::TamanoTexto];
    TEST_ASSERT_TRUE(RelojUtc::escribir(1794088381, 7, texto, sizeof(texto)));
    TEST_ASSERT_EQUAL_STRING("2026-11-07T21:53:01.007Z", texto);
}

void test_hora_de_un_29_de_febrero() {
    char texto[RelojUtc::TamanoTexto];
    TEST_ASSERT_TRUE(RelojUtc::escribir(1835481599, 999, texto, sizeof(texto)));
    TEST_ASSERT_EQUAL_STRING("2028-02-29T23:59:59.999Z", texto);
}

void test_reloj_sin_sincronizar_no_da_hora() {
    // Sin NTP, el ESP32 arranca en 1970: el evento se publica sin tsObjeto.
    char texto[RelojUtc::TamanoTexto];
    TEST_ASSERT_FALSE(RelojUtc::escribir(120, 0, texto, sizeof(texto)));
    TEST_ASSERT_FALSE(RelojUtc::escribir(1767225599, 0, texto, sizeof(texto)));
    TEST_ASSERT_TRUE(RelojUtc::escribir(1767225600, 0, texto, sizeof(texto)));
}

void test_hora_que_no_entra_se_rechaza() {
    char texto[10];
    TEST_ASSERT_FALSE(RelojUtc::escribir(1794088381, 0, texto, sizeof(texto)));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_partida_iniciada_con_el_orden_sorteado);
    RUN_TEST(test_partida_iniciada_con_el_orden_incompleto_no_lo_informa);
    RUN_TEST(test_sin_jugador_se_informa_invitado);
    RUN_TEST(test_desafio_superado_con_metricas);
    RUN_TEST(test_desafio_fallado_no_lleva_duracion_y_las_metricas_pueden_estar_vacias);
    RUN_TEST(test_partida_resuelta);
    RUN_TEST(test_partida_perdida_por_errores);
    RUN_TEST(test_partida_perdida_por_tiempo);
    RUN_TEST(test_cerradura_no_lleva_datos_de_partida);
    RUN_TEST(test_el_evento_mas_largo_entra_en_el_tamano_maximo);
    RUN_TEST(test_evento_que_no_entra_se_rechaza);
    RUN_TEST(test_las_metricas_se_saturan_y_tienen_un_limite);
    RUN_TEST(test_metrica_sin_nombre_se_rechaza);
    RUN_TEST(test_hora_con_el_formato_que_valida_la_lambda);
    RUN_TEST(test_hora_de_un_29_de_febrero);
    RUN_TEST(test_reloj_sin_sincronizar_no_da_hora);
    RUN_TEST(test_hora_que_no_entra_se_rechaza);
    return UNITY_END();
}
