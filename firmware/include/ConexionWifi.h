#pragma once

#include <stdint.h>

#include <WiFiManager.h>

/**
 * Red WiFi con portal cautivo WiFiManager (docs/contratos.md, seccion 11), sin bloquear loop().
 *
 * - Al arrancar prueba las credenciales guardadas en la NVS durante 20 s. Si no hay, si no
 *   conectan o si se pidio al encender, abre el portal en el punto de acceso con el nombre del
 *   Thing durante 180 s. Al vencer sin configurar, vuelve a probar las guardadas, y asi.
 * - Si la red se pierde con la caja ya conectada, reintenta cada 15 s sin abrir el portal: un
 *   corte del router no es un problema de credenciales.
 * - El portal muestra el codigo de vinculacion para que el usuario lo tenga a mano.
 *
 * El juego sigue funcionando todo el tiempo: el portal se atiende en actualizar().
 */
class ConexionWifi {
public:
    // nombrePortal es el nombre del Thing; codigoVinculacion, el texto de CodigoVinculacion.
    // Las cadenas deben seguir existiendo durante toda la vida del objeto.
    ConexionWifi(const char* nombrePortal, const char* codigoVinculacion);

    // Llamar despues de generar el codigo de vinculacion. abrirPortalAlArrancar: el pulsador de
    // inicio se mantuvo al encender (seccion 8).
    void iniciar(bool abrirPortalAlArrancar);
    void actualizar();

    // Abre el portal aunque haya conexion (comando "portal" de la consola de pruebas).
    void abrirPortal();

    bool estaConectada() const;
    bool hayPortalActivo() const;
    const char* textoEstado() const;

private:
    enum class Estado : uint8_t { ProbandoGuardadas, PortalActivo, Conectada, Reconectando };

    static constexpr unsigned long TiempoProbandoGuardadasMs = 20000UL;
    static constexpr unsigned long IntervaloReintentoMs = 15000UL;
    static constexpr uint16_t DuracionPortalS = 180;
    // Al guardar una red en el portal, WiFiManager espera 2 s y prueba la conexion hasta 10 s.
    // Esa pausa detiene el juego, pero solo ocurre cuando alguien esta configurando la red. Las
    // otras del portal son mas cortas: 0,5 s al abrirlo, 1 s al cerrarlo, 2 s al apretar Exit y
    // la busqueda de redes.
    static constexpr uint16_t EsperaConexionNuevaS = 10;
    static constexpr size_t TamanoHtmlCodigo = 128;

    const char* nombrePortal_;
    const char* codigoVinculacion_;
    char htmlCodigo_[TamanoHtmlCodigo] = {};
    WiFiManager gestor_;
    WiFiManagerParameter parametroCodigo_;  // HTML de solo lectura con el codigo.
    Estado estado_ = Estado::ProbandoGuardadas;
    unsigned long inicioEstadoMs_ = 0;

    void configurarGestor();
    void bloquearPaginas();
    void probarGuardadas();
    void reintentarGuardadas();
    void marcarConectada();
    void atenderProbandoGuardadas();
    void atenderPortal();
    void atenderConectada();
    void atenderReconectando();
};
