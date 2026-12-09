"""Score, contrato v3 y persistencia con dobles locales."""

import unittest
from unittest.mock import Mock

from botocore.exceptions import ClientError

from test_recepcion import MODULO, HORA_GUARDADO_MS
from puntuacion import calcular_score
from servicios.repositorio_historico import RepositorioHistorico
from servicios.repositorio_partidas import RepositorioPartidas
from validacion import MensajeInvalido, validar_mensaje


def final_v3(**cambios):
    mensaje = {
        "tipo": "partida_resuelta", "tipoMensaje": "evento",
        "thingName": "caja-enigmas-01", "tsRegla": HORA_GUARDADO_MS,
        "tsObjeto": "2026-12-09T15:30:10.310Z", "idPartida": 13,
        "seq": 1602, "jugador": "lucia", "dificultad": "normal",
        "duracionMs": 135020, "desafiosCompletados": 3, "errores": 2,
        "tiempoRestanteS": 45,
    }
    return mensaje | cambios


class TestPuntuacion(unittest.TestCase):
    def test_redondeo_medio_hacia_arriba(self):
        self.assertEqual(calcular_score("normal", True, 3, 2, 45), 563)

    def test_perdida_sin_bono(self):
        self.assertEqual(calcular_score("dificil", False, 1, 2, 180), 160)

    def test_score_minimo_y_maximo(self):
        self.assertEqual(calcular_score("facil", False, 0, 99, 0), 0)
        self.assertEqual(calcular_score("dificil", True, 3, 0, 180), 1060)

    def test_valores_invalidos(self):
        for valores in (
            ("medio", True, 3, 0, 0), ("normal", 1, 3, 0, 0),
            ("facil", True, True, 0, 0), ("facil", True, 4, 0, 0),
            ("dificil", True, 3, -1, 0), ("normal", True, 3, 0, 181),
        ):
            with self.subTest(valores=valores), self.assertRaises(ValueError):
                calcular_score(*valores)


class TestPartidas(unittest.TestCase):
    def setUp(self):
        self.historico = Mock()
        self.tabla = Mock()
        self.partidas = RepositorioPartidas(self.tabla)

    def procesar(self, evento):
        return MODULO.procesar_mensaje(
            evento, self.historico, lambda: HORA_GUARDADO_MS,
            repositorio_partidas=self.partidas,
        )

    def test_fin_autonomo_y_escritura_condicional(self):
        self.procesar(final_v3())
        historial = self.historico.guardar.call_args.args[0]
        self.assertEqual(historial["seq"], 1602)
        escritura = self.tabla.put_item.call_args.kwargs
        self.assertEqual(escritura["ConditionExpression"],
                         "attribute_not_exists(thingName)")
        item = escritura["Item"]
        self.assertEqual(item["score"], 563)
        self.assertEqual(item["resultado"], "ganada")
        self.assertEqual(item["tsFin"], "2026-12-09T15:30:10.310Z")

    def test_repeticion_condicional_y_fallo_recuperable(self):
        tabla_historico = Mock()
        tabla_historico.put_item.side_effect = [
            {},
            ClientError({"Error": {"Code": "ConditionalCheckFailedException"}},
                        "PutItem"),
            {},
        ]
        self.historico = RepositorioHistorico(tabla_historico)
        self.tabla.put_item.side_effect = [
            OSError("fallo temporal"), {},
            ClientError({"Error": {"Code": "ConditionalCheckFailedException"}},
                        "PutItem"),
        ]
        with self.assertRaises(RuntimeError):
            self.procesar(final_v3())
        self.assertTrue(self.procesar(final_v3())["persistido"])
        sin_hora = final_v3(tsRegla=HORA_GUARDADO_MS + 1)
        del sin_hora["tsObjeto"]
        self.assertTrue(self.procesar(sin_hora)["persistido"])
        self.assertEqual(tabla_historico.put_item.call_args.kwargs["ConditionExpression"],
                         "attribute_not_exists(thingName)")

    def test_seq_de_lectura_y_de_cerradura_se_conservan(self):
        metadatos = {"thingName": "caja-enigmas-01", "tsRegla": HORA_GUARDADO_MS}
        self.procesar({"tipo": "lectura", "distanciaCm": 20,
                       "seq": 2**32 - 1, **metadatos})
        self.assertEqual(self.historico.guardar.call_args.args[0]["seq"], 2**32 - 1)
        self.procesar({"tipo": "cerradura", "tipoMensaje": "evento",
                       "cerradura": "abierta", "origen": "edge",
                       "seq": 22, **metadatos})
        self.assertEqual(self.historico.guardar.call_args.args[0]["seq"], 22)
        self.tabla.put_item.assert_not_called()

    def test_perdida_y_eventos_fuera_de_orden(self):
        derrota = final_v3(tipo="partida_perdida", motivo="errores",
                           desafio="distancia", etapa=2, desafiosCompletados=1)
        self.procesar(derrota)
        self.assertEqual(self.tabla.put_item.call_args.kwargs["Item"]["score"],
                         120)
        inicio = final_v3(tipo="partida_iniciada", seq=1599, origen="edge",
                          orden=["luz", "distancia", "memoria"])
        self.procesar(inicio)
        intento = final_v3(tipo="desafio_superado", seq=1600, etapa=1,
                           desafio="distancia", intentos=1,
                           metricas={"objetivosLogrados": 2})
        self.procesar(intento)
        self.assertEqual(self.historico.guardar.call_args.args[0]["metricas"],
                         {"objetivosLogrados": 2})
        self.tabla.put_item.assert_called_once()

    def test_rechaza_incompletos_y_fuera_de_rango(self):
        for campo in ("jugador", "dificultad", "seq", "tiempoRestanteS"):
            mensaje = final_v3()
            del mensaje[campo]
            with self.subTest(campo=campo), self.assertRaises(MensajeInvalido):
                validar_mensaje(mensaje)
        for cambios in (
            {"seq": 2**32}, {"seq": True}, {"jugador": "Lucía"},
            {"desafiosCompletados": 2}, {"tiempoRestanteS": 181},
            {"tipo": "partida_iniciada", "origen": "edge",
             "orden": ["luz", "luz", "distancia"]},
            {"tipo": "desafio_superado", "etapa": 1, "intentos": 1,
             "desafio": "distancia", "metricas": {"objetivosLogrados": True}},
        ):
            with self.subTest(cambios=cambios), self.assertRaises(MensajeInvalido):
                validar_mensaje(final_v3(**cambios))
