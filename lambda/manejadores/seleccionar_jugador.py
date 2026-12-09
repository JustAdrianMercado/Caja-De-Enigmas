"""Selección de jugador para la próxima partida de la caja vinculada."""

import unicodedata

from ask_sdk_core.utils import get_slot

from manejadores.juego_comun import IntentCajaHandler
from servicios.servicio_shadow import es_jugador_valido


def normalizar_jugador(texto):
    """Quita tildes y espacios, conservando la validación a–z del Shadow."""
    descompuesto = unicodedata.normalize("NFD", texto.lower())
    return "".join(
        letra for letra in descompuesto
        if not unicodedata.combining(letra) and not letra.isspace()
    )


class SeleccionarJugadorIntentHandler(IntentCajaHandler):
    """Traduce el slot de Alexa a un parche de desired.jugador."""

    nombre_intent = "SeleccionarJugadorIntent"

    def mensaje_para_caja(self, handler_input, thing_name):
        slot = get_slot(handler_input, "nombre")
        texto = getattr(slot, "value", None)
        jugador = normalizar_jugador(texto) if isinstance(texto, str) else ""
        if not es_jugador_valido(jugador):
            return "Indica un nombre de jugador de 2 a 20 letras."
        self.shadow.pedir_jugador(thing_name, jugador)
        return (f"Pedí seleccionar a {jugador.capitalize()}. "
                "Cuando la caja lo confirme, se usará desde la próxima partida.")
