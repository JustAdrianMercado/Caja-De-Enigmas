"""Prueba local del contrato entre ingesta y Alexa con dos runtimes Python."""

import json
from pathlib import Path
import subprocess
import sys
from textwrap import dedent
import unittest
from unittest.mock import Mock

from apoyo import crear_lambda, evento_alexa, voz
from servicios.repositorio_partidas import RepositorioPartidas


RAIZ = Path(__file__).resolve().parents[2]
CARPETA_ALMACENAMIENTO = RAIZ / "lambda-almacenamiento"


class TestFlujoPartidaV3(unittest.TestCase):
    def test_mqtt_de_fin_aparece_en_record_y_ranking(self):
        ruta = CARPETA_ALMACENAMIENTO / "ejemplos/partida-v3.json"
        payload = json.loads(ruta.read_text(encoding="utf-8"))
        tema = "caja-enigmas/caja-enigmas-01/eventos"
        regla = json.loads(
            (RAIZ / "config/aws/reglas/CajaEnigmasEventos.json").read_text(
                encoding="utf-8"
            )
        )
        for fragmento in ("'evento' AS tipoMensaje", "topic(2) AS thingName",
                          "timestamp() AS tsRegla", "'caja-enigmas/+/eventos'"):
            self.assertIn(fragmento, regla["sql"])
        entrada = dict(payload, tipoMensaje="evento", thingName=tema.split("/")[1],
                       tsRegla=1796830210400)

        # Las funciones de producción se despliegan con raíces de imports propias.
        ingesta = subprocess.run(
            [sys.executable, "-B", "-c", dedent("""
                import json
                import sys
                from unittest.mock import Mock

                from lambda_function import procesar_mensaje
                from servicios.repositorio_historico import RepositorioHistorico
                from servicios.repositorio_partidas import RepositorioPartidas

                tabla_historico, tabla_partidas = Mock(), Mock()
                evento = json.load(sys.stdin)
                procesar_mensaje(
                    evento, RepositorioHistorico(tabla_historico),
                    lambda: evento["tsRegla"] + 100,
                    repositorio_partidas=RepositorioPartidas(tabla_partidas),
                )
                print(json.dumps([
                    tabla_historico.put_item.call_args.kwargs["Item"],
                    tabla_partidas.put_item.call_args.kwargs["Item"],
                ]))
            """)],
            cwd=CARPETA_ALMACENAMIENTO, input=json.dumps(entrada), text=True,
            capture_output=True, check=True, timeout=10,
        )
        historico, resumen = json.loads(ingesta.stdout)
        self.assertEqual(historico["seq"], payload["seq"])
        self.assertEqual(resumen["idPartida"], payload["idPartida"])
        self.assertEqual(resumen["score"], 563)

        tabla = Mock()
        tabla.query.return_value = {"Items": [resumen]}
        vinculos = Mock()
        vinculos.obtener.return_value = {"thingName": resumen["thingName"]}
        shadow = Mock()
        shadow.leer_reported.return_value = {
            campo: resumen[campo] for campo in ("jugador", "dificultad")
        }
        atender = crear_lambda(vinculos, Mock(), shadow,
                               repositorio_partidas=RepositorioPartidas(tabla))
        for intent in ("ConsultarRecordIntent", "ConsultarRankingIntent"):
            self.assertIn("563 puntos", voz(atender(evento_alexa(intent), None)))
