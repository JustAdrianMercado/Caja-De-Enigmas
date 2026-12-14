"""Entrada HTTP de caja-enigmas-reportes mediante una Lambda Function URL."""

from datetime import datetime, timedelta, timezone
from decimal import Decimal
from functools import lru_cache
import json
import logging
import os
import re

from indicadores import (
    CAMPOS_ALERTA, DIFICULTADES, agrupar_eventos, calcular_ranking,
    campos_publicos, evolucion, progreso, rendimiento,
)
from servicios.repositorio_reportes import RepositorioReportes


REGION = "us-east-1"
HORA_LA_PAZ = timezone(timedelta(hours=-4))
PATRON_CAJA = re.compile(r"caja-enigmas-[0-9]{2}")
PATRON_JUGADOR = re.compile(r"[a-z]{2,20}")
PATRON_FECHA_LOCAL = re.compile(
    r"[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}"
    r"(?::[0-9]{2}(?:\.[0-9]{1,3})?)?"
)
REGISTRO = logging.getLogger(__name__)


def fecha_a_utc(valor, campo):
    if not isinstance(valor, str) or not PATRON_FECHA_LOCAL.fullmatch(valor):
        raise ValueError(f"{campo} debe ser una fecha y hora local de La Paz.")
    try:
        local = datetime.fromisoformat(valor).replace(tzinfo=HORA_LA_PAZ)
        return texto_utc(local.astimezone(timezone.utc))
    except (OverflowError, ValueError):
        raise ValueError(f"{campo} debe ser una fecha y hora válida.") from None


def texto_utc(fecha):
    return fecha.isoformat(timespec="milliseconds").replace("+00:00", "Z")


def validar_filtros(parametros):
    if not isinstance(parametros, dict):
        raise ValueError("Se requieren los parámetros thing, desde y hasta.")
    thing = parametros.get("thing")
    dificultad = parametros.get("dificultad") or None
    jugador = parametros.get("jugador") or None
    if not isinstance(thing, str) or not PATRON_CAJA.fullmatch(thing):
        raise ValueError("thing debe tener el formato caja-enigmas-NN.")
    if dificultad is not None and dificultad not in DIFICULTADES:
        raise ValueError("dificultad debe ser facil, normal o dificil.")
    if jugador is not None and (
        not isinstance(jugador, str) or not PATRON_JUGADOR.fullmatch(jugador)
    ):
        raise ValueError("jugador debe tener entre 2 y 20 letras minúsculas sin tildes.")
    desde = fecha_a_utc(parametros.get("desde"), "desde")
    hasta = fecha_a_utc(parametros.get("hasta"), "hasta")
    if desde > hasta:
        raise ValueError("desde debe ser anterior o igual a hasta.")
    return {"thing": thing, "desde": desde, "hasta": hasta,
            "dificultad": dificultad, "jugador": jugador}


@lru_cache(maxsize=1)
def crear_repositorio():
    import boto3

    dynamodb = boto3.resource("dynamodb", region_name=REGION)
    return RepositorioReportes(
        dynamodb.Table(os.environ.get("TABLA_PARTIDAS", "CajaEnigmasPartidasV2")),
        dynamodb.Table(os.environ.get("TABLA_HISTORICO", "CajaEnigmasHistorico")),
    )


def calcular_reportes(repositorio, filtros):
    thing, desde, hasta = (filtros[campo] for campo in ("thing", "desde", "hasta"))
    dificultad, jugador = filtros["dificultad"], filtros["jugador"]
    candidatas = repositorio.partidas_del_periodo(thing, desde, hasta, jugador)
    partidas = [p for p in candidatas if not dificultad or p["dificultad"] == dificultad]

    # El período selecciona por fin de partida. Sus desafíos pueden empezar antes.
    inicios = [
        texto_utc(datetime.fromisoformat(p["tsFin"]) -
                  timedelta(milliseconds=int(p["duracionMs"])))
        for p in partidas
    ]
    inicio_eventos = min([desde, *inicios])
    eventos = agrupar_eventos(repositorio.eventos_del_periodo(thing, inicio_eventos, hasta))

    partidas_ranking = {p["idPartida"]: p for p in partidas}
    if dificultad:
        # P1/P2 mantiene la cohorte aunque P3 todavía no proyecte alguna partida.
        for partida in repositorio.partidas_del_ranking(dificultad, thing, desde, hasta):
            if partida["idPartida"] in partidas_ranking:
                partidas_ranking[partida["idPartida"]] = partida

    return {
        "filtros": filtros,
        "rendimientoGeneral": rendimiento(
            partidas, eventos, desde, hasta, bool(jugador or dificultad),
        ),
        "ranking": calcular_ranking(partidas_ranking.values()),
        "progreso": progreso(partidas, eventos),
        "evolucionIndividual": evolucion(partidas, eventos, jugador),
        "alertas": [campos_publicos(a, CAMPOS_ALERTA)
                    for a in repositorio.alertas_del_periodo(desde, hasta)],
    }


def numero_json(valor):
    if isinstance(valor, Decimal):
        return int(valor) if valor == valor.to_integral_value() else float(valor)
    raise TypeError(f"Tipo JSON no soportado: {type(valor).__name__}")


def respuesta(estado, contenido):
    return {
        "statusCode": estado,
        "headers": {"Content-Type": "application/json; charset=utf-8",
                    "Cache-Control": "no-store"},
        "body": json.dumps(contenido, ensure_ascii=False, default=numero_json),
    }


def atender_solicitud(evento, repositorio=None):
    metodo = evento.get("requestContext", {}).get("http", {}).get("method")
    if metodo != "GET":
        resultado = respuesta(405, {"error": "Método no permitido."})
        resultado["headers"]["Allow"] = "GET"
        return resultado
    try:
        filtros = validar_filtros(evento.get("queryStringParameters"))
    except ValueError as error:
        return respuesta(400, {"error": str(error)})
    try:
        fuente = repositorio if repositorio is not None else crear_repositorio()
        return respuesta(200, calcular_reportes(fuente, filtros))
    except Exception:
        REGISTRO.error("Falló la consulta de reportes.")
        return respuesta(500, {"error": "No se pudieron consultar los reportes."})


def lambda_handler(event, context):
    """Usa el formato HTTP v2.0 de la Function URL."""
    return atender_solicitud(event)
