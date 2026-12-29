#include "ConexionWifi.h"

#include <Arduino.h>
#include <WiFi.h>
#include <stdio.h>

namespace {

constexpr char TituloPortal[] = "Caja de los Enigmas";
// Solo la configuracion de la red y la salida: sin informacion del equipo ni actualizaciones.
const char* MenuPortal[] = {"wifi", "exit"};
constexpr uint8_t CantidadOpcionesMenu = sizeof(MenuPortal) / sizeof(MenuPortal[0]);
// WiFiManager publica estas paginas aunque no esten en el menu, y sin pedir contrasena: con /u
// se carga otro firmware y con /erase se borra la red guardada.
const char* const PaginasBloqueadas[] = {"/info",  "/param", "/paramsave", "/restart",
                                         "/close", "/erase", "/update",    "/u"};
constexpr int CodigoHttpNoEncontrado = 404;

// Las marcas de millis() sirven para medir el tiempo de configuracion de red (RNF de red).
void avisarRedGuardada() {
    Serial.print(F("WiFi: se guardo una red en el portal a los "));
    Serial.print(millis());
    Serial.println(F(" ms; probando la conexion."));
}

}  // namespace

ConexionWifi::ConexionWifi(const char* nombrePortal, const char* codigoVinculacion)
    : nombrePortal_(nombrePortal),
      codigoVinculacion_(codigoVinculacion),
      parametroCodigo_(htmlCodigo_) {}

void ConexionWifi::iniciar(bool abrirPortalAlArrancar) {
    // El parametro guarda el puntero a htmlCodigo_: se completa antes de agregarlo.
    snprintf(htmlCodigo_, sizeof(htmlCodigo_),
             "<p>C&oacute;digo de vinculaci&oacute;n para Alexa: <b>%s</b></p>",
             codigoVinculacion_);
    configurarGestor();
    WiFi.mode(WIFI_STA);

    if (abrirPortalAlArrancar) {
        Serial.println(F("WiFi: pulsador de inicio mantenido al encender; se abre el portal."));
        abrirPortal();
        return;
    }
    if (!gestor_.getWiFiIsSaved()) {
        Serial.println(F("WiFi: no hay una red guardada; se abre el portal."));
        abrirPortal();
        return;
    }
    probarGuardadas();
}

void ConexionWifi::actualizar() {
    switch (estado_) {
        case Estado::ProbandoGuardadas:
            atenderProbandoGuardadas();
            break;
        case Estado::PortalActivo:
            atenderPortal();
            break;
        case Estado::Conectada:
            atenderConectada();
            break;
        case Estado::Reconectando:
            atenderReconectando();
            break;
    }
}

void ConexionWifi::abrirPortal() {
    if (estado_ == Estado::PortalActivo) {
        return;
    }
    gestor_.startConfigPortal(nombrePortal_);  // No bloquea: se atiende en actualizar().
    estado_ = Estado::PortalActivo;
    inicioEstadoMs_ = millis();
    Serial.print(F("WiFi: portal abierto en la red "));
    Serial.print(nombrePortal_);
    Serial.print(F(" (http://192.168.4.1) durante "));
    Serial.print(DuracionPortalS);
    Serial.print(F(" s, a los "));
    Serial.print(inicioEstadoMs_);
    Serial.println(F(" ms."));
}

bool ConexionWifi::estaConectada() const {
    return WiFi.status() == WL_CONNECTED;
}

bool ConexionWifi::hayPortalActivo() const {
    return estado_ == Estado::PortalActivo;
}

const char* ConexionWifi::textoEstado() const {
    switch (estado_) {
        case Estado::ProbandoGuardadas:
            return "probando la red guardada";
        case Estado::PortalActivo:
            return "portal activo";
        case Estado::Conectada:
            return "conectada";
        case Estado::Reconectando:
        default:
            return "reconectando";
    }
}

void ConexionWifi::configurarGestor() {
    gestor_.setDebugOutput(false);  // La clase informa por Serial con sus propios mensajes.
    gestor_.setConfigPortalBlocking(false);
    gestor_.setConfigPortalTimeout(DuracionPortalS);
    gestor_.setSaveConnectTimeout(EsperaConexionNuevaS);
    gestor_.setTitle(TituloPortal);
    gestor_.setMenu(MenuPortal, CantidadOpcionesMenu);
    gestor_.setWebServerCallback([this]() { bloquearPaginas(); });
    gestor_.addParameter(&parametroCodigo_);
    gestor_.setPreSaveConfigCallback(avisarRedGuardada);
}

// WiFiManager la llama cada vez que abre el portal, justo antes de registrar sus paginas. El
// servidor web atiende cada direccion con la primera funcion registrada, que asi es esta.
void ConexionWifi::bloquearPaginas() {
    for (const char* pagina : PaginasBloqueadas) {
        gestor_.server->on(pagina, [this]() {
            gestor_.server->send(CodigoHttpNoEncontrado, "text/plain", "Pagina no disponible");
        });
    }
}

// Las credenciales las guardo WiFiManager en la NVS: WiFi.begin() sin argumentos las usa.
void ConexionWifi::probarGuardadas() {
    WiFi.mode(WIFI_STA);
    WiFi.begin();
    estado_ = Estado::ProbandoGuardadas;
    inicioEstadoMs_ = millis();
    Serial.println(F("WiFi: probando la red guardada (20 s)."));
}

void ConexionWifi::reintentarGuardadas() {
    inicioEstadoMs_ = millis();
    WiFi.disconnect(false, false);  // Cancela el intento anterior sin borrar la red guardada.
    WiFi.begin();
    Serial.println(F("WiFi: reintentando la red guardada."));
}

void ConexionWifi::marcarConectada() {
    if (gestor_.getConfigPortalActive()) {
        gestor_.stopConfigPortal();
    }
    estado_ = Estado::Conectada;
    Serial.print(F("WiFi: conectada a "));
    Serial.print(WiFi.SSID());
    Serial.print(F(". IP: "));
    Serial.print(WiFi.localIP());
    Serial.print(F(" a los "));
    Serial.print(millis());
    Serial.println(F(" ms."));
}

void ConexionWifi::atenderProbandoGuardadas() {
    if (estaConectada()) {
        marcarConectada();
        return;
    }
    // La resta sin signo mantiene el intervalo al desbordarse millis().
    if (millis() - inicioEstadoMs_ >= TiempoProbandoGuardadasMs) {
        Serial.println(F("WiFi: la red guardada no conecto (contrasena cambiada o red caida)."));
        abrirPortal();
    }
}

void ConexionWifi::atenderPortal() {
    // process() devuelve true cuando el usuario guardo una red y la caja se conecto. Con el
    // portal abierto a pedido (comando "portal"), la conexion anterior sigue activa.
    if (gestor_.process()) {
        Serial.println(F("WiFi: red configurada desde el portal."));
        marcarConectada();
        return;
    }
    if (!gestor_.getConfigPortalActive()) {
        Serial.println(F("WiFi: el portal vencio sin configurar."));
        probarGuardadas();
    }
}

void ConexionWifi::atenderConectada() {
    if (estaConectada()) {
        return;
    }
    estado_ = Estado::Reconectando;
    inicioEstadoMs_ = millis();
    Serial.print(F("WiFi: conexion perdida a los "));
    Serial.print(inicioEstadoMs_);
    Serial.println(F(" ms. Reintento cada 15 s, sin abrir el portal."));
}

void ConexionWifi::atenderReconectando() {
    if (estaConectada()) {
        marcarConectada();
        return;
    }
    if (millis() - inicioEstadoMs_ >= IntervaloReintentoMs) {
        reintentarGuardadas();
    }
}
