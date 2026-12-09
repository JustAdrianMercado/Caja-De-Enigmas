"""Respuestas de voz para el récord personal y los mejores scores."""

from datetime import date

from ask_sdk_core.utils import get_slot

from manejadores.juego_comun import (
    IntentCajaHandler, NOMBRES_DIFICULTAD, resolver_id_slot,
)
from servicios.servicio_shadow import es_jugador_valido


MESES = (
    "enero", "febrero", "marzo", "abril", "mayo", "junio",
    "julio", "agosto", "septiembre", "octubre", "noviembre", "diciembre",
)


class ConsultaPartidasHandler(IntentCajaHandler):
    """Comparte el acceso al repositorio de resúmenes."""

    def __init__(self, repositorio, servicio_shadow, repositorio_partidas):
        super().__init__(repositorio, servicio_shadow)
        self.partidas = repositorio_partidas


class ConsultarRecordIntentHandler(ConsultaPartidasHandler):
    """Busca el mejor score del jugador reportado por la caja vinculada."""

    nombre_intent = "ConsultarRecordIntent"

    def mensaje_para_caja(self, handler_input, thing_name):
        jugador = self.shadow.leer_reported(thing_name).get("jugador")
        if not es_jugador_valido(jugador):
            return "La caja aún no reporta un jugador válido."
        record = self.partidas.mejor_partida(jugador)
        if record is None:
            return f"Todavía no hay partidas registradas para {jugador.capitalize()}."
        dia = date.fromisoformat(record["tsFin"].split("T", 1)[0])
        fecha = f"{dia.day} de {MESES[dia.month - 1]} de {dia.year}"
        dificultad = NOMBRES_DIFICULTAD[record["dificultad"]]
        return (f"El récord de {jugador.capitalize()} es de {record['score']} puntos "
                f"en dificultad {dificultad}, el {fecha} en horario UTC.")


class ConsultarRankingIntentHandler(ConsultaPartidasHandler):
    """Lee el top tres de la dificultad indicada o reportada."""

    nombre_intent = "ConsultarRankingIntent"

    def mensaje_para_caja(self, handler_input, thing_name):
        slot = get_slot(handler_input, "dificultad")
        if getattr(slot, "value", None):
            dificultad = resolver_id_slot(handler_input, "dificultad",
                                          NOMBRES_DIFICULTAD)
            if dificultad is None:
                return "Indica una dificultad: fácil, normal o difícil."
        else:
            dificultad = self.shadow.leer_reported(thing_name).get("dificultad")
            if not isinstance(dificultad, str) or dificultad not in NOMBRES_DIFICULTAD:
                return "La caja aún no reporta una dificultad. Puedes indicarla al pedir el ranking."
        nombre = NOMBRES_DIFICULTAD[dificultad]
        partidas = self.partidas.ranking(dificultad)
        if not partidas:
            return f"No hay partidas registradas en dificultad {nombre}."
        puestos = ". ".join(
            f"Puesto {puesto}, {partida['jugador'].capitalize()}, "
            f"{partida['score']} puntos"
            for puesto, partida in enumerate(partidas, start=1)
        )
        return f"Ranking de dificultad {nombre}. {puestos}."
