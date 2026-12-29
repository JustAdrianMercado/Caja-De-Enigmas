"""Verifica los reportes sin credenciales ni llamadas a AWS."""

from decimal import Decimal
import json
import unittest
from unittest.mock import Mock

from lambda_function import atender_solicitud
from servicios.repositorio_reportes import (
    INDICE_ALERTAS, INDICE_CAJA, INDICE_JUGADOR, INDICE_RANKING,
    RepositorioReportes,
)


THING = "caja-enigmas-01"
DESDE = "2026-12-09T12:00:00.000Z"
HASTA = "2026-12-10T00:00:00.000Z"


def solicitud(**filtros):
    return {
        "requestContext": {"http": {"method": "GET"}},
        "queryStringParameters": {
            "thing": THING, "desde": "2026-12-09T08:00",
            "hasta": "2026-12-09T20:00", **filtros,
        },
    }


def partida(id_partida, jugador, fecha, duracion, resultado="ganada", **campos):
    return {
        "thingName": THING, "idPartida": Decimal(id_partida),
        "jugador": jugador, "dificultad": "normal", "tsFin": fecha,
        "duracionMs": Decimal(duracion), "resultado": resultado,
        "desafiosCompletados": Decimal(3 if resultado == "ganada" else 1),
        "score": Decimal(500 if resultado == "ganada" else 100), **campos,
    }


class ReportesTest(unittest.TestCase):
    def test_indicadores_con_partidas_y_eventos_paginados(self):
        p1 = partida(1, "lucia", "2026-12-09T12:00:03.000Z", 6000)
        p2 = partida(2, "lucia", "2026-12-09T12:01:00.000Z", 5000)
        p3 = partida(3, "ana", "2026-12-09T12:02:00.000Z", 4000,
                     "perdida", desafio="memoria", etapa=2)
        inicio = {
            "idPartida": 1, "evento": "partida_iniciada", "seq": 1, "origen": "edge",
            "orden": ["memoria", "distancia", "luz"],
            "ts": "2026-12-09T11:59:57.000Z#partida_iniciada",
        }
        memoria = {
            "idPartida": 1, "evento": "desafio_superado", "seq": 2,
            "desafio": "memoria", "etapa": Decimal(1), "duracionMs": Decimal(2000),
            "metricas": {"aciertos": Decimal(3)},
            "ts": "2026-12-09T11:59:59.000Z#desafio_superado",
        }
        pista = {"evento": "pista", "origen": "voz",
                 "ts": "2026-12-09T12:00:01.000Z#pista"}
        alerta = {"thingName": "caja-enigmas-02", "ts": "2026-12-09T12:00:00.000Z#alerta",
                  "minutosSinReporte": Decimal(22), "codigoVinculacion": "secreto"}
        partidas, historico = Mock(), Mock()
        partidas.query.side_effect = [
            {"Items": [p1], "LastEvaluatedKey": {"continuar": "partidas"}},
            {"Items": [p2, p3]},
        ]
        historico.query.side_effect = [
            {"Items": [], "LastEvaluatedKey": {"continuar": "eventos"}},
            {"Items": [inicio, memoria, memoria, pista]},
            {"Items": [alerta]},
        ]

        resultado = atender_solicitud(solicitud(), RepositorioReportes(partidas, historico))
        datos = json.loads(resultado["body"])
        self.assertEqual(resultado["statusCode"], 200)
        self.assertEqual(datos["filtros"]["desde"], DESDE)
        self.assertEqual(datos["rendimientoGeneral"]["tasaVictoriaPorcentaje"], 66.67)
        self.assertEqual(datos["rendimientoGeneral"]["tiempoMedioVictoriaMs"], 5500)
        self.assertEqual(datos["rendimientoGeneral"]["eventosPorOrigen"],
                         {"voz": 1, "edge": 0, "nube": 0})
        self.assertEqual([p["idPartida"] for p in datos["ranking"]["normal"]], [2, 3])
        memoria = datos["progreso"]["porDesafio"]["memoria"]
        self.assertEqual(memoria["tasaExitoPorcentaje"], 50)
        self.assertEqual(memoria["tiempoMedioMs"], 2000)
        self.assertEqual(memoria["metricasPromedio"], {"aciertos": 3})
        self.assertEqual(datos["progreso"]["porEtapa"][2]["porcentajeCompletado"], 66.67)
        self.assertNotIn("codigoVinculacion", datos["alertas"][0])
        llamadas_partidas = partidas.query.call_args_list
        self.assertEqual(llamadas_partidas[0].kwargs["IndexName"], INDICE_CAJA)
        self.assertEqual(llamadas_partidas[1].kwargs["ExclusiveStartKey"],
                         {"continuar": "partidas"})
        llamadas_historico = historico.query.call_args_list
        self.assertEqual(llamadas_historico[0].kwargs["ExpressionAttributeValues"][":desde"],
                         "2026-12-09T11:59:57.000Z")
        self.assertEqual(llamadas_historico[1].kwargs["ExclusiveStartKey"],
                         {"continuar": "eventos"})
        self.assertEqual(llamadas_historico[2].kwargs["IndexName"], INDICE_ALERTAS)
        self.assertEqual(llamadas_historico[2].kwargs["ExpressionAttributeValues"][":hasta"],
                         HASTA + "~")

    def test_filtro_jugador_y_ranking_por_dificultad(self):
        p1 = partida(1, "lucia", "2026-12-09T12:01:00.000Z", 6000)
        p2 = partida(2, "lucia", "2026-12-09T12:02:00.000Z", 6000)
        otra_caja = {**p1, "thingName": "caja-enigmas-99", "idPartida": 3}
        otro_jugador = {**p1, "jugador": "ana", "idPartida": 4}
        partidas, historico = Mock(), Mock()
        partidas.query.side_effect = [
            {"Items": [p2, otra_caja, p1]},
            {"Items": [otro_jugador, p2], "LastEvaluatedKey": {"siguiente": "ranking"}},
            {"Items": [p1]},
        ]
        historico.query.return_value = {"Items": []}
        resultado = atender_solicitud(solicitud(jugador="lucia", dificultad="normal"),
                                      RepositorioReportes(partidas, historico))
        datos = json.loads(resultado["body"])
        self.assertEqual(resultado["statusCode"], 200)
        self.assertEqual(partidas.query.call_args_list[0].kwargs["IndexName"], INDICE_JUGADOR)
        self.assertEqual(partidas.query.call_args_list[1].kwargs["IndexName"], INDICE_RANKING)
        self.assertEqual([p["idPartida"] for p in datos["ranking"]["normal"]], [1])
        evolucion = datos["evolucionIndividual"]
        self.assertEqual([p["idPartida"] for p in evolucion["partidas"]], [1, 2])
        self.assertEqual(evolucion["record"]["idPartida"], 1)

    def test_periodo_vacio(self):
        tabla = Mock()
        tabla.query.return_value = {"Items": []}
        resultado = atender_solicitud(solicitud(), RepositorioReportes(tabla, tabla))
        datos = json.loads(resultado["body"])
        self.assertEqual(datos["rendimientoGeneral"]["partidas"], 0)
        self.assertIsNone(datos["rendimientoGeneral"]["tasaVictoriaPorcentaje"])
        self.assertEqual(datos["ranking"]["normal"], [])

    def test_rechaza_filtros_invalidos_sin_consultar(self):
        tabla = Mock()
        for filtros in ({"thing": "otra-caja"}, {"jugador": "Lucía"},
                        {"dificultad": "extrema"}, {"desde": "2026-12-09"},
                        {"desde": "2026-12-10T08:00"},
                        {"desde": "2026-12-09T08:00-04:00"}):
            with self.subTest(filtros=filtros):
                resultado = atender_solicitud(solicitud(**filtros),
                                              RepositorioReportes(tabla, tabla))
                self.assertEqual(resultado["statusCode"], 400)
        tabla.query.assert_not_called()

    def test_rechaza_metodos_de_escritura(self):
        evento = solicitud()
        evento["requestContext"]["http"]["method"] = "POST"
        resultado = atender_solicitud(evento)
        self.assertEqual(resultado["statusCode"], 405)
        self.assertEqual(resultado["headers"]["Allow"], "GET")
