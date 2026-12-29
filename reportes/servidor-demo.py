"""Sirve el panel y prueba el handler real con partidas y eventos de ejemplo."""

from argparse import ArgumentParser
from datetime import datetime, timedelta
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
import sys
from urllib.parse import parse_qs, urlsplit


CARPETA = Path(__file__).resolve().parent
sys.path.insert(0, str(CARPETA.parent / "lambda-reportes"))

from lambda_function import atender_solicitud  # noqa: E402


CAJA_PRINCIPAL = "caja-enigmas-01"
CAJA_SECUNDARIA = "caja-enigmas-02"
DIA_DEMO = "2026-12-09"
ORDENES = (
    ("memoria", "distancia", "luz"),
    ("luz", "memoria", "distancia"),
    ("distancia", "luz", "memoria"),
)
MUESTRAS = (
    ("13:10", "lucia", "facil", 411, 36, 3, 0),
    ("13:24", "diego", "facil", 188, 75, 2, 1),
    ("13:58", "ana", "facil", 422, 28, 3, 2),
    ("14:16", "lucia", "normal", 563, 48, 3, 2),
    ("14:35", "ines", "normal", 516, 72, 3, 0),
    ("15:02", "diego", "normal", 280, 114, 2, 1),
    ("15:24", "ana", "normal", 540, 61, 3, 0),
    ("15:48", "lucia", "dificil", 374, 130, 2, 1),
    ("16:10", "diego", "dificil", 752, 66, 3, 2),
    ("16:24", "ines", "dificil", 176, 90, 1, 0),
    ("16:50", "lucia", "dificil", 810, 45, 3, 1),
    ("17:12", "ana", "dificil", 798, 51, 3, 2),
)


def instante(fecha):
    return fecha.isoformat(timespec="milliseconds").replace("+00:00", "Z")


def datos_partida(caja, id_partida, muestra):
    hora, jugador, dificultad, score, duracion_s, completados, indice_orden = muestra
    orden = ORDENES[indice_orden]
    fin = datetime.fromisoformat(f"{DIA_DEMO}T{hora}:00Z")
    inicio = fin - timedelta(seconds=duracion_s)
    ganada = completados == len(orden)
    partida = {
        "thingName": caja, "idPartida": id_partida, "jugador": jugador,
        "dificultad": dificultad, "score": score, "tsFin": instante(fin),
        "duracionMs": duracion_s * 1000, "desafiosCompletados": completados,
        "resultado": "ganada" if ganada else "perdida",
    }
    if not ganada:
        partida.update(desafio=orden[completados], etapa=completados + 1, motivo="tiempo")
    metadatos = {clave: partida[clave] for clave in ("thingName", "idPartida", "jugador", "dificultad")}
    inicio_ts = instante(inicio)
    eventos = [{
        **metadatos, "evento": "partida_iniciada", "orden": list(orden),
        "origen": "voz" if id_partida % 3 == 0 else "edge",
        "ts": f"{inicio_ts}#partida_iniciada",
    }]
    intervalo = duracion_s // len(orden)
    for etapa, desafio in enumerate(orden[:completados], 1):
        momento = instante(inicio + timedelta(seconds=intervalo * etapa))
        metrica = {"aciertos": 3 + id_partida % 4}
        if desafio == "distancia":
            metrica = {"objetivosLogrados": 2, "errorMedioMm": 6 + id_partida}
        eventos.append({
            **metadatos, "evento": "desafio_superado", "etapa": etapa, "desafio": desafio,
            "duracionMs": intervalo * 1000, "metricas": metrica,
            "ts": f"{momento}#desafio_superado",
        })
    if id_partida % 2 == 0:
        hora_pista = instante(inicio + timedelta(seconds=2))
        eventos.append({"thingName": caja, "evento": "pista", "origen": "voz",
                        "desafio": orden[0], "ts": f"{hora_pista}#pista"})
    if ganada:
        eventos.append({"thingName": caja, "evento": "cerradura", "origen": "edge",
                        "ts": f"{instante(fin)}#cerradura"})
    return partida, eventos


class RepositorioEjemplo:
    """Imita la selección del repositorio, con datos locales y sin AWS."""

    def __init__(self):
        self.partidas = []
        self.eventos = []
        for caja, muestras in ((CAJA_PRINCIPAL, MUESTRAS), (CAJA_SECUNDARIA, MUESTRAS[:2])):
            for id_partida, muestra in enumerate(muestras, 1):
                partida, eventos = datos_partida(caja, id_partida, muestra)
                self.partidas.append(partida)
                self.eventos.extend(eventos)
        self.eventos.sort(key=lambda evento: evento["ts"])

    def partidas_del_periodo(self, thing, desde, hasta, jugador):
        return [p for p in self.partidas if p["thingName"] == thing
                and desde <= p["tsFin"] <= hasta and (not jugador or p["jugador"] == jugador)]

    def partidas_del_ranking(self, dificultad, thing, desde, hasta):
        return (p for p in self.partidas_del_periodo(thing, desde, hasta, None)
                if p["dificultad"] == dificultad)

    def eventos_del_periodo(self, thing, desde, hasta):
        return (e for e in self.eventos if e["thingName"] == thing
                and desde <= e["ts"].split("#", 1)[0] <= hasta)

    def alertas_del_periodo(self, desde, hasta):
        alertas = [
            {
                "thingName": CAJA_SECUNDARIA, "ts": f"{DIA_DEMO}T16:20:00.000Z#alerta",
                "ultimaLectura": f"{DIA_DEMO}T16:02:00.000Z",
                "minutosSinReporte": 18,
            },
            {"thingName": "caja-enigmas-03", "ts": f"{DIA_DEMO}T13:00:00.000Z#alerta"},
        ]
        return (a for a in alertas if desde <= a["ts"].split("#", 1)[0] <= hasta)


class ServidorDemo(SimpleHTTPRequestHandler):
    repositorio = RepositorioEjemplo()

    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=str(CARPETA), **kwargs)

    def do_GET(self):
        url = urlsplit(self.path)
        if url.path == "/api/reportes":
            parametros = {clave: ",".join(valores) for clave, valores in parse_qs(url.query).items()}
            respuesta = atender_solicitud({
                "requestContext": {"http": {"method": "GET"}},
                "queryStringParameters": parametros,
            }, self.repositorio)
            self.enviar(respuesta["statusCode"], respuesta["headers"], respuesta["body"])
        elif url.path == "/config.js":
            config = {"apiUrl": "/api/reportes", "esEjemplo": True,
                      "desde": f"{DIA_DEMO}T08:00", "hasta": f"{DIA_DEMO}T20:00"}
            self.enviar(200, {"Content-Type": "text/javascript; charset=utf-8",
                              "Cache-Control": "no-store"},
                        f"globalThis.CONFIG_REPORTES = {json.dumps(config)};")
        else:
            super().do_GET()

    def enviar(self, estado, cabeceras, texto):
        contenido = texto.encode("utf-8")
        self.send_response(estado)
        for nombre, valor in cabeceras.items():
            self.send_header(nombre, valor)
        self.send_header("Content-Length", str(len(contenido)))
        self.end_headers()
        self.wfile.write(contenido)


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("--puerto", type=int, default=8074)
    opciones = parser.parse_args()
    with ThreadingHTTPServer(("127.0.0.1", opciones.puerto), ServidorDemo) as servidor:
        print(f"Demo del panel: http://127.0.0.1:{servidor.server_port}/", flush=True)
        try:
            servidor.serve_forever()
        except KeyboardInterrupt:
            pass
