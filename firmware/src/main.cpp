// Caja de los Enigmas - objeto inteligente (contrato v3).
// - Red: portal cautivo WiFiManager; las credenciales viven en la NVS, no en el codigo.
// - Juego: la partida de tres desafios en orden aleatorio, con 180 s y errores permitidos
//   (PartidaEnigmas), corre en el ESP32 y funciona sin red.
// - Shadow: aplica el modo, la dificultad, el jugador, los parametros y el inicio por voz que
//   llegan en el delta, los guarda en la NVS y reporta el estado completo con las lecturas.
// - Eventos: cada evento del juego y de la cerradura pasa por una cola y se publica en
//   caja-enigmas/<thing>/eventos; sin conexion se guardan hasta 20.
// - Cada mensaje publicado lleva un seq unico y creciente para medir la integridad.
// Por Serial acepta comandos de prueba (escribir "ayuda").

#include <Arduino.h>
#include <string.h>

#include "AlmacenParametros.h"
#include "CerraduraServo.h"
#include "CodigoVinculacion.h"
#include "ColaEventos.h"
#include "ConexionAwsIot.h"
#include "ConexionWifi.h"
#include "ConfiguracionHardware.h"
#include "ConsolaSerial.h"
#include "ContadorSeq.h"
#include "DesafioDistancia.h"
#include "DesafioLuz.h"
#include "DesafioMemoria.h"
#include "EstadoShadow.h"
#include "EventoJson.h"
#include "GeneradorAleatorioEsp32.h"
#include "IndicadorLeds.h"
#include "ParametrosJuego.h"
#include "PartidaEnigmas.h"
#include "Pulsador.h"
#include "RelojUtc.h"
#include "SensorDistancia.h"
#include "SensorLuz.h"

#if __has_include("ConfiguracionAws.h")
#include "ConfiguracionAws.h"
#else
#include "ConfiguracionAws.ejemplo.h"
#endif

namespace {

constexpr char VersionFirmware[] = "0.5.1";
constexpr unsigned long IntervaloReportePeriodicoMs = 60000UL;  // Respaldo (contratos, sec. 3).
constexpr unsigned long IntervaloMonitorSensoresMs = 1000UL;   // Comando "sensores".

// Portal WiFi (contratos, secciones 8 y 11).
constexpr unsigned long TiempoPulsadoParaPortalMs = 3000UL;
constexpr unsigned long PausaLecturaPulsadorMs = 10UL;
constexpr unsigned long PeriodoIndicadorPortalMs = 1000UL;  // 0,5 s encendido y 0,5 s apagado.
constexpr unsigned long EncendidoIndicadorPortalMs = PeriodoIndicadorPortalMs / 2;

// --- Conexion, Shadow y persistencia ---------------------------------------------------------

// Primero el codigo: ConexionWifi lo muestra en el portal.
CodigoVinculacion codigoVinculacion;
ConexionWifi conexionWifi(NombreThing, codigoVinculacion.texto());
ConexionAwsIot conexionAws(conexionWifi, EndpointAwsIot, PuertoAwsIot, NombreThing,
                           CertificadoCaAmazon, CertificadoDispositivo, ClavePrivadaDispositivo);
EstadoShadow estadoShadow(codigoVinculacion.texto(), VersionFirmware);
AlmacenParametros almacenParametros;
ContadorSeq contadorSeq(almacenParametros);
ColaEventos colaEventos;
ConsolaSerial consola;

ConexionAwsIot::MensajeShadow mensajeRecibido;  // Global: 3 KB fuera de la pila de loop().
unsigned long ultimoReporteMs = 0;
bool estaMonitoreandoSensores = false;
unsigned long ultimoMonitorSensoresMs = 0;
unsigned long ultimoDestelloPortalMs = 0;

// --- Hardware (docs/contratos.md, seccion 8) y desafios ---------------------------------------

CerraduraServo cerraduraServo(PinServoCerradura, AnguloCerraduraCerradaGrados,
                              AnguloCerraduraAbiertaGrados);
IndicadorLeds leds(PinLedRojo, PinLedAmarillo, PinLedVerde);
Pulsador pulsadorRojo(PinPulsadorRojo);
Pulsador pulsadorAmarillo(PinPulsadorAmarillo);
Pulsador pulsadorVerde(PinPulsadorVerde);
Pulsador pulsadorInicio(PinPulsadorInicio);
SensorDistancia sensorDistancia(PinDistanciaTrig, PinDistanciaEcho);
SensorLuz sensorLuz(PinLdr);

DesafioMemoria desafioMemoria(leds, pulsadorRojo, pulsadorAmarillo, pulsadorVerde);
DesafioDistancia desafioDistancia(sensorDistancia, leds);
DesafioLuz desafioLuz(sensorLuz, leds);
GeneradorAleatorioEsp32 generadorAleatorio;

// --- Eventos ---------------------------------------------------------------------------------

// Se convierte a JSON en el momento, para que seq y tsObjeto sean los del evento y no los de la
// publicacion. Sin hora NTP (arranque sin red) se publica sin tsObjeto.
void encolarEvento(const EventoCaja& evento) {
    char tsObjeto[RelojUtc::TamanoTexto];
    const bool hayHora = RelojUtc::escribirAhora(tsObjeto, sizeof(tsObjeto));
    char json[EventoJson::TamanoMaximo];
    const uint32_t seq = contadorSeq.tomar();  // Uno solo para eventos y reportes.
    if (!EventoJson::escribir(evento, seq, hayHora ? tsObjeto : nullptr, json, sizeof(json))) {
        Serial.print(F("Eventos: el evento no entra en el buffer; se pierde el seq "));
        Serial.println(seq);
        return;
    }
    colaEventos.agregar(json);  // Con la cola llena se pierde el mas viejo, y se cuenta.
    // En una sola escritura: con esta linea se mide la integridad, y no la puede cortar un aviso de
    // la tarea que conecta con AWS.
    Serial.printf("Evento: %s\r\n", json);
}

// Uno por vuelta de loop(): cada publicacion espera el PUBACK, y vaciar la cola entera de una
// vez frenaria los desafios al reconectar.
void publicarEventoPendiente() {
    if (colaEventos.estaVacia() || !conexionAws.estaConectada()) {
        return;
    }
    if (conexionAws.publicarEvento(colaEventos.primero())) {
        colaEventos.quitarPrimero();
        Serial.print(F("Eventos: publicado; quedan "));
        Serial.println(colaEventos.cantidad());
        return;
    }
    if (colaEventos.registrarFalloDelPrimero()) {
        Serial.println(F("Eventos: AWS rechazo 3 veces el mismo evento; se descarta."));
        Serial.println(F("Revisar el permiso del tema de eventos en la politica de IoT."));
    }
}

// --- Cerradura -------------------------------------------------------------------------------

void moverServo(EstadoCerradura estadoPedido) {
    if (estadoPedido == EstadoCerradura::Abierta) {
        cerraduraServo.abrir();
    } else {
        cerraduraServo.cerrar();
    }
    estadoShadow.establecerCerradura(estadoPedido);
    // La marca de millis() sirve para medir el tiempo de respuesta del Edge por Serial.
    Serial.printf("Cerradura: %s a los %lu ms\r\n", EstadoShadow::textoCerradura(estadoPedido),
                  millis());
}

void moverCerraduraPorVoz(EstadoCerradura estadoPedido) {
    moverServo(estadoPedido);
    EventoCaja evento;
    evento.tipo = TipoEvento::Cerradura;
    evento.cerradura = estadoPedido;
    evento.origen = OrigenEvento::Voz;  // Solo la skill escribe desired.cerradura.
    encolarEvento(evento);
}

/** Atiende los eventos de la partida: mueve el servo cuando lo pide el juego y los encola. */
class ReceptorCaja : public ReceptorEventos {
public:
    void recibirEvento(const EventoCaja& evento) override {
        if (evento.tipo == TipoEvento::Cerradura) {
            moverServo(evento.cerradura);
        }
        if (evento.tipo == TipoEvento::PartidaIniciada) {
            almacenParametros.guardarIdPartida(evento.idPartida);  // No repetirlo tras un reinicio.
        }
        encolarEvento(evento);
    }
};

ReceptorCaja receptorCaja;
PartidaEnigmas partida(desafioMemoria, desafioDistancia, desafioLuz, receptorCaja,
                       &generadorAleatorio);

// --- Configuracion y partida -------------------------------------------------------------------

void mostrarConfiguracion() {
    const ConfiguracionJuego& configuracion = partida.configuracion();
    Serial.print(F("Configuracion: modo="));
    Serial.print(EstadoShadow::textoModo(configuracion.modo));
    Serial.print(F(" dificultad="));
    Serial.print(ParametrosJuego::textoDificultad(configuracion.dificultad));
    Serial.print(F(" jugador="));
    Serial.print(configuracion.jugador.texto());
    Serial.print(F(" distanciaObjetivoCm="));
    Serial.print(configuracion.distanciaObjetivoCm);
    Serial.print(F(" umbralLuzPorcentaje="));
    Serial.println(configuracion.umbralLuzPorcentaje);
}

void sincronizarPartidaConShadow() {
    estadoShadow.establecerPartida(partida.estado(), partida.desafioActual(), partida.idPartida(),
                                   partida.solicitudPartida());
}

void cargarEstadoGuardado() {
    partida.establecerConfiguracion(almacenParametros.cargarConfiguracion());
    partida.restaurarContadores(almacenParametros.cargarIdPartida(),
                                almacenParametros.cargarSolicitudPartida());
    contadorSeq.restaurar();
    estadoShadow.establecerConfiguracion(partida.configuracion());
    sincronizarPartidaConShadow();
    mostrarConfiguracion();
}

void atenderPulsadorInicio() {
    pulsadorInicio.actualizar();
    if (pulsadorInicio.fuePulsado()) {
        partida.pulsarInicio(millis());  // En modo manual no hace nada.
    }
}

// --- Ordenes del Shadow ----------------------------------------------------------------------

void aplicarConfiguracion(const OrdenesShadow& ordenes) {
    const ConfiguracionJuego nueva = ordenes.aplicarA(partida.configuracion());
    if (nueva == partida.configuracion()) {
        return;
    }
    partida.establecerConfiguracion(nueva);  // Pasar a manual abandona la partida.
    almacenParametros.guardarConfiguracion(nueva);
    estadoShadow.establecerConfiguracion(nueva);
    mostrarConfiguracion();
}

void aplicarOrdenCerradura(const OrdenesShadow& ordenes) {
    if (!ordenes.cerradura.esValida) {
        return;
    }
    if (!ordenes.pideMoverCerradura(partida.configuracion())) {
        Serial.println(F("Orden: en modo juego la cerradura la mueve el juego; se ignora."));
        return;
    }
    Serial.print(F("Orden del Shadow. "));
    moverCerraduraPorVoz(ordenes.cerradura.valorPedido);
}

void aplicarSolicitudPartida(const OrdenesShadow& ordenes) {
    if (!ordenes.solicitudPartida.esValida) {
        return;
    }
    if (ordenes.solicitudPartida.valorPedido == partida.solicitudPartida()) {
        return;  // Ya atendida.
    }
    if (partida.estado() == EstadoPartida::EnCurso) {
        Serial.println(F("Orden: ya hay una partida en curso; el pedido por voz no la reinicia."));
    }
    partida.recibirSolicitudPartida(ordenes.solicitudPartida.valorPedido, millis());
    almacenParametros.guardarSolicitudPartida(partida.solicitudPartida());
}

void aplicarOrdenes(const OrdenesShadow& ordenes) {
    if (!ordenes.hayAlgunaPresente()) {
        return;
    }
    if (ordenes.hayAlgunaInvalida()) {
        // Contrato: los valores invalidos no cambian nada; se reporta el estado real.
        Serial.println(F("Orden: hay valores invalidos en el delta; se ignoran."));
    }
    // Primero la configuracion: el modo nuevo decide si se obedece la cerradura y si la
    // solicitud inicia una partida.
    aplicarConfiguracion(ordenes);
    aplicarOrdenCerradura(ordenes);
    aplicarSolicitudPartida(ordenes);
    // Reportar aunque nada cambie: el delta indica que la nube tiene otros valores.
    estadoShadow.solicitarReporte();
}

void procesarMensaje(const ConexionAwsIot::MensajeShadow& mensaje) {
    OrdenesShadow ordenes;
    bool sePudoLeer = false;
    if (mensaje.tipo == ConexionAwsIot::TipoMensaje::Delta) {
        sePudoLeer = EstadoShadow::leerOrdenesDelta(mensaje.contenido, ordenes);
    } else {
        sePudoLeer = EstadoShadow::leerOrdenesDocumentoCompleto(mensaje.contenido, ordenes);
    }
    if (!sePudoLeer) {
        Serial.println(F("Shadow: mensaje con JSON invalido; se ignora."));
        return;
    }
    aplicarOrdenes(ordenes);
}

// --- Reportes --------------------------------------------------------------------------------

// Durante el desafio de distancia mide el propio desafio: llamar aca a actualizar() le quitaria
// la medicion nueva. Fuera de ese desafio, la medicion se toma justo antes de reportar.
void tomarLecturas() {
    if (strcmp(partida.desafioActual(), desafioDistancia.nombre()) != 0) {
        sensorDistancia.actualizar();
    }
    sensorLuz.actualizar();
    const bool hayDistancia =
        sensorDistancia.estadoMedicion() == EstadoMedicionDistancia::Valida;
    const int32_t distanciaCm =
        hayDistancia ? static_cast<int32_t>(sensorDistancia.ultimaDistanciaValidaCm()) : SinLectura;
    estadoShadow.actualizarLecturas(distanciaCm, sensorLuz.luzPorcentaje());
}

// El seq se usa recien al publicar: si la publicacion falla, el proximo reporte reusa el mismo
// numero, asi un reporte que nunca salio no cuenta como perdido (contratos, seccion 3.4).
void publicarReporteSiHaceFalta() {
    if (!estadoShadow.hayCambiosSinReportar() || !conexionAws.estaConectada()) {
        return;
    }
    tomarLecturas();
    estadoShadow.actualizarTiempoRestante(partida.tiempoRestanteS(millis()));
    char documento[EstadoShadow::TamanoMaximoReporte];
    if (!estadoShadow.escribirReporte(contadorSeq.siguiente(), documento, sizeof(documento))) {
        Serial.println(F("Shadow: el reporte no entra en el buffer."));
        return;
    }
    if (conexionAws.publicarActualizacion(documento)) {
        contadorSeq.tomar();
        estadoShadow.confirmarReporte();
        ultimoReporteMs = millis();
        Serial.print(F("Shadow: reportado "));
        Serial.println(documento);
    }
}

void solicitarReportePeriodico() {
    // La resta sin signo sigue funcionando cuando millis() se desborda.
    if (millis() - ultimoReporteMs >= IntervaloReportePeriodicoMs) {
        estadoShadow.solicitarReporte();
    }
}

// --- Indicador del portal WiFi (contratos, seccion 11) ------------------------------------------

// Durante una partida los LEDs son del juego. Fuera de ella, un destello amarillo por segundo.
// Se usa parpadear() con un solo destello: si un juego empieza, sus LEDs lo reemplazan y el
// amarillo no queda encendido.
void indicarPortal() {
    if (!conexionWifi.hayPortalActivo() || partida.estado() == EstadoPartida::EnCurso) {
        return;
    }
    if (millis() - ultimoDestelloPortalMs < PeriodoIndicadorPortalMs) {
        return;
    }
    ultimoDestelloPortalMs = millis();
    leds.parpadear(ColorLed::Amarillo, 1, EncendidoIndicadorPortalMs);
}

// Solo en setup(), antes de que empiece el juego: espera como maximo 3 s mientras el pulsador
// de inicio sigue apretado.
bool seMantuvoElInicioAlEncender() {
    const unsigned long inicioMs = millis();
    while (digitalRead(PinPulsadorInicio) == LOW) {
        if (millis() - inicioMs >= TiempoPulsadoParaPortalMs) {
            return true;
        }
        delay(PausaLecturaPulsadorMs);
    }
    return false;
}

// --- Consola de prueba -----------------------------------------------------------------------

void mostrarAyuda() {
    Serial.println(F("Comandos: iniciar, abrir, cerrar, estado, codigo, sensores, portal, ayuda."));
    Serial.println(F("iniciar equivale al pulsador de inicio (solo en modo juego)."));
    Serial.println(F("abrir y cerrar mueven el servo solo en modo manual, para probar el montaje."));
    Serial.println(F("sensores muestra cada 1 s la distancia, la luz y los botones; otra vez, lo detiene."));
    Serial.println(F("portal abre el portal WiFi durante 180 s."));
}

// Lee el pin directamente (no el antirrebote del juego) para revisar el cableado: con
// INPUT_PULLUP, un boton bien conectado a GND solo lee LOW mientras se lo aprieta.
const __FlashStringHelper* textoBoton(uint8_t pin) {
    return digitalRead(pin) == LOW ? F("APRETADO") : F("suelto");
}

void mostrarDistancia() {
    Serial.print(F("Sensores: distancia="));
    switch (sensorDistancia.estadoMedicion()) {
        case EstadoMedicionDistancia::Valida:
            Serial.print(sensorDistancia.ultimaDistanciaValidaCm());
            Serial.print(F(" cm"));
            break;
        case EstadoMedicionDistancia::SinEco:
            Serial.print(F("sin eco"));
            break;
        case EstadoMedicionDistancia::FueraDeRango:
            Serial.print(F("fuera de rango"));
            break;
        case EstadoMedicionDistancia::SinMedicion:
            Serial.print(F("sin medicion"));
            break;
    }
}

void mostrarSensores() {
    mostrarDistancia();
    Serial.print(F(" | luz="));
    Serial.print(sensorLuz.luzPorcentaje());
    Serial.print(F(" % (adc="));
    Serial.print(sensorLuz.valorAdc());
    Serial.print(F(") | botones: rojo="));
    Serial.print(textoBoton(PinPulsadorRojo));
    Serial.print(F(" amarillo="));
    Serial.print(textoBoton(PinPulsadorAmarillo));
    Serial.print(F(" verde="));
    Serial.print(textoBoton(PinPulsadorVerde));
    Serial.print(F(" inicio="));
    Serial.println(textoBoton(PinPulsadorInicio));
}

void alternarMonitorSensores() {
    estaMonitoreandoSensores = !estaMonitoreandoSensores;
    Serial.println(estaMonitoreandoSensores ? F("Sensores: monitor activado (cada 1 s).")
                                            : F("Sensores: monitor detenido."));
}

void atenderMonitorSensores() {
    if (!estaMonitoreandoSensores ||
        millis() - ultimoMonitorSensoresMs < IntervaloMonitorSensoresMs) {
        return;
    }
    ultimoMonitorSensoresMs = millis();
    tomarLecturas();
    mostrarSensores();
}

void mostrarEstado() {
    Serial.print(F("Estado: cerradura="));
    Serial.print(EstadoShadow::textoCerradura(estadoShadow.cerradura()));
    Serial.print(F(" wifi="));
    Serial.print(conexionWifi.textoEstado());
    Serial.print(F(" aws="));
    Serial.println(conexionAws.estaConectada() ? F("conectado") : F("desconectado"));
    Serial.print(F("Partida: "));
    Serial.print(EstadoShadow::textoEstadoPartida(partida.estado()));
    Serial.print(F(" desafio="));
    Serial.print(partida.desafioActual());
    Serial.print(F(" idPartida="));
    Serial.print(partida.idPartida());
    Serial.print(F(" tiempoRestanteS="));
    Serial.println(partida.tiempoRestanteS(millis()));
    Serial.print(F("Eventos: en cola="));
    Serial.print(colaEventos.cantidad());
    Serial.print(F(" descartados="));
    Serial.print(colaEventos.descartados());
    Serial.print(F(" ultimoSeq="));
    Serial.println(contadorSeq.ultimo());
    mostrarConfiguracion();
}

// Revision de la P4 (observacion menor): los comandos de banco respetan la seccion 9.1 y no
// mueven el servo en modo juego.
void moverServoDesdeConsola(EstadoCerradura estadoPedido) {
    if (!partida.configuracion().aceptaOrdenesDeCerradura()) {
        Serial.println(F("Consola: abrir y cerrar solo funcionan en modo manual."));
        return;
    }
    moverServo(estadoPedido);
}

void ejecutarComando(const char* comando) {
    if (strcmp(comando, "iniciar") == 0) {
        partida.pulsarInicio(millis());
    } else if (strcmp(comando, "abrir") == 0) {
        moverServoDesdeConsola(EstadoCerradura::Abierta);
    } else if (strcmp(comando, "cerrar") == 0) {
        moverServoDesdeConsola(EstadoCerradura::Cerrada);
    } else if (strcmp(comando, "estado") == 0) {
        mostrarEstado();
    } else if (strcmp(comando, "codigo") == 0) {
        Serial.print(F("Vinculacion: codigo de esta caja = "));
        Serial.println(codigoVinculacion.texto());
    } else if (strcmp(comando, "sensores") == 0) {
        alternarMonitorSensores();
    } else if (strcmp(comando, "portal") == 0) {
        conexionWifi.abrirPortal();
    } else {
        mostrarAyuda();
    }
}

void atenderConsola() {
    if (consola.leerComando()) {
        ejecutarComando(consola.comando());
    }
}

void iniciarHardwareDelJuego() {
    cerraduraServo.iniciar();  // Arranca cerrada.
    estadoShadow.establecerCerradura(EstadoCerradura::Cerrada);
    leds.iniciar();
    pulsadorRojo.iniciar();
    pulsadorAmarillo.iniciar();
    pulsadorVerde.iniciar();
    pulsadorInicio.iniciar();
    sensorDistancia.iniciar();
    sensorLuz.iniciar();
}

}  // namespace

void setup() {
    Serial.begin(115200);
    Serial.print(F("Caja de los Enigmas - SIS-234 - firmware "));
    Serial.println(VersionFirmware);

    iniciarHardwareDelJuego();
    // Pulsador::iniciar() ya leyo el boton apretado: soltarlo no inicia una partida.
    const bool pideAbrirPortal = seMantuvoElInicioAlEncender();
    cargarEstadoGuardado();

    codigoVinculacion.iniciar();
    Serial.print(F("Vinculacion: codigo de esta caja = "));
    Serial.println(codigoVinculacion.texto());

    conexionWifi.iniciar(pideAbrirPortal);
    conexionAws.iniciar();
    mostrarAyuda();
}

void loop() {
    conexionWifi.actualizar();
    conexionAws.actualizar();

    if (conexionAws.seAcabaDeConectar()) {
        estadoShadow.solicitarReporte();
    }
    while (conexionAws.tomarMensaje(mensajeRecibido)) {
        procesarMensaje(mensajeRecibido);
    }

    // El juego corre en cada vuelta, haya red o no.
    atenderPulsadorInicio();
    partida.actualizar(millis());
    indicarPortal();
    leds.actualizar();
    sincronizarPartidaConShadow();

    atenderConsola();
    atenderMonitorSensores();
    solicitarReportePeriodico();
    publicarReporteSiHaceFalta();
    publicarEventoPendiente();
}
