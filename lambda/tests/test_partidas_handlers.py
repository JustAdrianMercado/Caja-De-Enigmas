"""Las frases y los parches de Shadow se prueban a través de la skill."""

import unittest
from unittest.mock import Mock

from apoyo import crear_lambda, evento_alexa, voz
from test_juego_handlers import slot_resuelto
from servicios.repositorio_partidas import RepositorioPartidas


class TestPartidasHandlers(unittest.TestCase):
    def setUp(self):
        self.shadow = Mock()
        self.shadow.leer_reported.return_value = {
            "jugador": "lucia", "dificultad": "normal", "estadoPartida": "en_curso",
            "desafioActual": "distancia", "tiempoRestanteS": 61,
        }
        self.vinculaciones = Mock()
        self.vinculaciones.obtener.return_value = {"thingName": "caja-enigmas-01"}
        self.partidas = Mock()
        self.atender = crear_lambda(
            self.vinculaciones, Mock(), self.shadow,
            repositorio_partidas=self.partidas,
        )

    def decir(self, intent, slots=None):
        evento = evento_alexa(intent)
        evento["request"]["intent"]["slots"] = slots or {}
        return voz(self.atender(evento, None))

    def test_seleccion_normaliza_y_avisa_cuando_aplica(self):
        frase = self.decir("SeleccionarJugadorIntent", {
            "nombre": {"name": "nombre", "value": " Lucía "},
        })
        self.shadow.pedir_jugador.assert_called_once_with(
            "caja-enigmas-01", "lucia"
        )
        self.assertIn("próxima partida", frase)

    def test_jugador_invalido_y_sin_vinculacion(self):
        self.assertIn("nombre", self.decir("SeleccionarJugadorIntent"))
        self.assertIn("nombre", self.decir("SeleccionarJugadorIntent", {
            "nombre": {"name": "nombre", "value": "A<script>"},
        }))
        self.shadow.pedir_jugador.assert_not_called()
        self.vinculaciones.obtener.return_value = None
        self.decir("ConsultarRecordIntent")
        self.shadow.leer_reported.assert_not_called()
        self.partidas.mejor_partida.assert_not_called()

    def test_record_con_dificultad_fecha_y_nombre_reportado(self):
        self.partidas.mejor_partida.return_value = {
            "score": 563, "dificultad": "normal",
            "tsFin": "2026-12-09T15:30:10.310Z",
        }
        frase = self.decir("ConsultarRecordIntent")
        self.partidas.mejor_partida.assert_called_once_with("lucia")
        for texto in ("563 puntos", "normal", "9 de diciembre de 2026"):
            self.assertIn(texto, frase)

    def test_record_sin_partidas_o_jugador_valido(self):
        self.partidas.mejor_partida.return_value = None
        self.assertIn("partidas", self.decir("ConsultarRecordIntent"))
        self.shadow.leer_reported.return_value["jugador"] = "dato inválido"
        self.assertIn("jugador", self.decir("ConsultarRecordIntent"))
        self.partidas.mejor_partida.assert_called_once_with("lucia")

    def test_ranking_id_resuelto_y_respaldo_reportado(self):
        self.partidas.ranking.return_value = [{"jugador": "lucia", "score": 563}]
        frase = self.decir("ConsultarRankingIntent", {
            "dificultad": slot_resuelto("dificultad", "normal", "medio"),
        })
        self.assertIn("Lucia", frase)
        self.assertIn("563 puntos", frase)
        self.shadow.leer_reported.assert_not_called()
        self.shadow.leer_reported.return_value["dificultad"] = "dificil"
        self.partidas.ranking.return_value = []
        self.assertIn("No hay partidas", self.decir("ConsultarRankingIntent"))
        self.assertEqual(self.partidas.ranking.call_args.args, ("dificil",))

    def test_ranking_no_sustituye_slot_invalido(self):
        frase = self.decir("ConsultarRankingIntent", {
            "dificultad": {"name": "dificultad", "value": "normal"},
        })
        self.assertIn("Indica una dificultad", frase)
        self.partidas.ranking.assert_not_called()

    def test_progreso_informa_tiempo_y_derrota(self):
        self.assertIn("61 segundos", self.decir("ConsultarProgresoIntent"))
        self.shadow.leer_reported.return_value["estadoPartida"] = "perdida"
        self.assertIn("terminó en derrota", self.decir("ConsultarProgresoIntent"))

    def test_articulo_del_umbral(self):
        frase = self.decir("CambiarParametroIntent", {
            "parametro": slot_resuelto("parametro", "umbralLuzPorcentaje"),
            "valor": {"name": "valor", "value": "96"},
        })
        self.assertIn("El umbral de luz", frase)
        self.shadow.pedir_parametro.assert_not_called()


class TestConsultasPartidas(unittest.TestCase):
    def test_record_recorre_paginas_y_conserva_el_mejor(self):
        tabla = Mock()
        clave = {"thingName": "caja-enigmas-01", "idPartida": 2}
        tabla.query.side_effect = [
            {"Items": [{"score": 100}], "LastEvaluatedKey": clave},
            {"Items": [{"score": 563}, {"score": 500}]},
        ]
        self.assertEqual(RepositorioPartidas(tabla).mejor_partida("lucia"),
                         {"score": 563})
        primera, segunda = tabla.query.call_args_list
        self.assertEqual(primera.kwargs["IndexName"], "partidas-por-jugador-fecha")
        self.assertEqual(segunda.kwargs["ExclusiveStartKey"], clave)
        self.assertFalse(primera.kwargs["ScanIndexForward"])

    def test_ranking_lee_hasta_tres_en_orden_descendente(self):
        tabla = Mock()
        tabla.query.side_effect = [
            {"Items": [{"score": 900}], "LastEvaluatedKey": {"idPartida": 1}},
            {"Items": [{"score": 500}, {"score": 300}]},
        ]
        items = RepositorioPartidas(tabla).ranking("dificil")
        self.assertEqual([item["score"] for item in items], [900, 500, 300])
        primera, segunda = tabla.query.call_args_list
        self.assertEqual(primera.kwargs["IndexName"],
                         "partidas-por-dificultad-score")
        self.assertFalse(primera.kwargs["ScanIndexForward"])
        self.assertEqual((primera.kwargs["Limit"], segunda.kwargs["Limit"]), (3, 2))
