"""Consultas paginadas sobre los índices y el histórico del proyecto."""


INDICE_CAJA = "partidas-por-caja-fecha"
INDICE_JUGADOR = "partidas-por-jugador-fecha"
INDICE_RANKING = "partidas-por-dificultad-score"
INDICE_ALERTAS = "alertas-por-fecha"


class RepositorioReportes:
    """Lee ambas tablas de reportes sin escribir ni recorrerlas completas."""

    def __init__(self, partidas, historico):
        self.partidas = partidas
        self.historico = historico

    @staticmethod
    def consultar_paginas(tabla, **consulta):
        while True:
            pagina = tabla.query(**consulta)
            yield from pagina.get("Items", ())
            siguiente = pagina.get("LastEvaluatedKey")
            if not siguiente:
                return
            consulta["ExclusiveStartKey"] = siguiente

    def partidas_del_periodo(self, thing, desde, hasta, jugador):
        indice, campo, valor = INDICE_CAJA, "thingName", thing
        if jugador:
            indice, campo, valor = INDICE_JUGADOR, "jugador", jugador
        filas = self.consultar_paginas(
            self.partidas,
            IndexName=indice,
            KeyConditionExpression="#particion = :valor AND tsFin BETWEEN :desde AND :hasta",
            ExpressionAttributeNames={"#particion": campo},
            ExpressionAttributeValues={":valor": valor, ":desde": desde, ":hasta": hasta},
        )
        return [fila for fila in filas if fila["thingName"] == thing]

    def partidas_del_ranking(self, dificultad, thing, desde, hasta):
        return self.consultar_paginas(
            self.partidas,
            IndexName=INDICE_RANKING,
            KeyConditionExpression="dificultad = :dificultad",
            FilterExpression="thingName = :thing AND tsFin BETWEEN :desde AND :hasta",
            ExpressionAttributeValues={
                ":dificultad": dificultad, ":thing": thing, ":desde": desde,
                ":hasta": hasta,
            },
            ScanIndexForward=False,
        )

    def eventos_del_periodo(self, thing, desde, hasta):
        return self.consultar_paginas(
            self.historico,
            KeyConditionExpression="thingName = :thing AND #ts BETWEEN :desde AND :hasta",
            FilterExpression="#tipo = :evento",
            ExpressionAttributeNames={"#ts": "ts", "#tipo": "tipo"},
            # El histórico añade #tipo al instante, también en el extremo inclusivo.
            ExpressionAttributeValues={
                ":thing": thing, ":desde": desde, ":hasta": hasta + "~",
                ":evento": "evento",
            },
        )

    def alertas_del_periodo(self, desde, hasta):
        return self.consultar_paginas(
            self.historico,
            IndexName=INDICE_ALERTAS,
            KeyConditionExpression="categoriaAlerta = :categoria AND #ts BETWEEN :desde AND :hasta",
            ExpressionAttributeNames={"#ts": "ts"},
            ExpressionAttributeValues={
                ":categoria": "sin_reporte", ":desde": desde, ":hasta": hasta + "~",
            },
            ScanIndexForward=False,
        )
