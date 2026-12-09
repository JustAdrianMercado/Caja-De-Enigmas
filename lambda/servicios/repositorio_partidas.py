"""Lectura de los índices de récord y ranking sin Scan."""

from boto3.dynamodb.conditions import Key


INDICE_JUGADOR = "partidas-por-jugador-fecha"
INDICE_RANKING = "partidas-por-dificultad-score"
PUESTOS_RANKING = 3


class RepositorioPartidas:
    """Consulta los resúmenes de todas las cajas del juego."""

    def __init__(self, tabla):
        self.tabla = tabla

    def mejor_partida(self, jugador):
        consulta = {
            "IndexName": INDICE_JUGADOR,
            "KeyConditionExpression": Key("jugador").eq(jugador),
            "ScanIndexForward": False,
        }
        mejor = None
        while True:
            pagina = self.tabla.query(**consulta)
            for partida in pagina["Items"]:
                if mejor is None or partida["score"] > mejor["score"]:
                    mejor = partida
            siguiente = pagina.get("LastEvaluatedKey")
            if not siguiente:
                return mejor
            consulta["ExclusiveStartKey"] = siguiente

    def ranking(self, dificultad):
        consulta = {
            "IndexName": INDICE_RANKING,
            "KeyConditionExpression": Key("dificultad").eq(dificultad),
            "ScanIndexForward": False,
        }
        partidas = []
        while len(partidas) < PUESTOS_RANKING:
            pagina = self.tabla.query(
                **consulta, Limit=PUESTOS_RANKING - len(partidas)
            )
            partidas.extend(pagina["Items"])
            siguiente = pagina.get("LastEvaluatedKey")
            if not siguiente:
                break
            consulta["ExclusiveStartKey"] = siguiente
        return partidas
