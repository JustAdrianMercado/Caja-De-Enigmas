"""Composición y procesamiento del almacenamiento desde las dos reglas IoT."""

from functools import lru_cache
import json
import logging
import os
import time

from enriquecimiento import construir_item, construir_partida, DIAS_RETENCION_LECTURAS
from servicios.repositorio_historico import RepositorioHistorico
from servicios.repositorio_partidas import RepositorioPartidas
from validacion import FINES_PARTIDA, MensajeInvalido, validar_mensaje


REGISTRADOR = logging.getLogger(__name__)
REGISTRADOR.setLevel(logging.INFO)
REGION = "us-east-1"
NANOSEGUNDOS_POR_MILISEGUNDO = 1000000


def hora_actual_ms():
    """Reloj UTC de producción; los tests inyectan uno fijo."""
    return time.time_ns() // NANOSEGUNDOS_POR_MILISEGUNDO


@lru_cache(maxsize=1)
def obtener_repositorio():
    """Solo inicializa AWS al procesar un mensaje válido en producción."""
    import boto3

    tabla = boto3.resource("dynamodb", region_name=REGION).Table(
        os.environ.get("TABLA_HISTORICO", "CajaEnigmasHistorico")
    )
    return RepositorioHistorico(tabla)


@lru_cache(maxsize=1)
def obtener_repositorio_partidas():
    """Solo se usa al recibir el fin v3 de una partida."""
    import boto3

    tabla = boto3.resource("dynamodb", region_name=REGION).Table(
        os.environ.get("TABLA_PARTIDAS", "CajaEnigmasPartidasV2")
    )
    return RepositorioPartidas(tabla)


def registrar_resultado(mensaje, persistido):
    """Solo registra metadatos que ya pasaron la validación."""
    resumen = {
        "recepcion": "registrada", "persistido": persistido,
        "thingName": mensaje["thingName"], "tipo": mensaje["tipo"],
    }
    for campo in ("tipoMensaje", "seq", "idPartida"):
        if campo in mensaje:
            resumen[campo] = mensaje[campo]
    REGISTRADOR.info("%s", json.dumps(resumen, ensure_ascii=True))


def procesar_mensaje(event, repositorio=None, reloj=None,
                     dias_retencion=DIAS_RETENCION_LECTURAS, *,
                     repositorio_partidas=None):
    """Permite probar la cadena completa sin SDK, credenciales ni red."""
    try:
        mensaje = validar_mensaje(event)
    except MensajeInvalido as error:
        REGISTRADOR.warning("Mensaje descartado: %s", error)
        return {"recibido": isinstance(event, dict), "persistido": False,
                "descartado": True}

    registrar_resultado(mensaje, persistido=False)
    try:
        destino = repositorio
        if destino is None:
            destino = obtener_repositorio()
        hora_guardado_ms = (reloj or hora_actual_ms)()
        item = construir_item(mensaje, hora_guardado_ms, dias_retencion)
        es_nuevo = destino.guardar(item)
    except Exception:
        # El runtime también registra excepciones: no propagar mensajes del SDK
        # que podrían incluir payloads o endpoints privados.
        REGISTRADOR.error("Fallo de histórico: thingName=%s tipo=%s seq=%s",
                          mensaje["thingName"], mensaje["tipo"], mensaje.get("seq"))
        raise RuntimeError("Fallo de almacenamiento del histórico.") from None
    if es_nuevo is False:
        REGISTRADOR.info("Clave histórica existente: thingName=%s ts=%s seq=%s",
                         item["thingName"], item["ts"], item["seq"])
    # Un reintento puede encontrar el histórico de una invocación que falló
    # antes de completar el resumen. Siempre debe intentar ambos registros.
    if mensaje["tipo"] in FINES_PARTIDA and "seq" in mensaje:
        guardar_partida(item, repositorio_partidas)
    registrar_resultado(mensaje, persistido=True)
    return {"recibido": True, "persistido": True, "descartado": False}


def guardar_partida(item, repositorio):
    try:
        destino = repositorio if repositorio is not None else obtener_repositorio_partidas()
        es_nueva = destino.guardar(construir_partida(item))
    except Exception:
        REGISTRADOR.error("Fallo de resumen: thingName=%s idPartida=%s seq=%s",
                          item["thingName"], item["idPartida"], item["seq"])
        raise RuntimeError("Fallo de almacenamiento de partida.") from None
    REGISTRADOR.info("Resumen %s: thingName=%s idPartida=%s seq=%s",
                     "insertado" if es_nueva else "ya existente",
                     item["thingName"], item["idPartida"], item["seq"])


def lambda_handler(event, context):
    """Entrada de Lambda; un fallo de escritura provoca fallo de invocación."""
    try:
        dias_retencion = int(os.environ.get(
            "DIAS_RETENCION_LECTURAS", str(DIAS_RETENCION_LECTURAS)
        ))
        if dias_retencion <= 0:
            raise ValueError
    except ValueError:
        raise RuntimeError("Configuración de retención inválida.") from None
    return procesar_mensaje(event, dias_retencion=dias_retencion)
