"""Validación y selección de campos de los contratos v2 y v3."""

from datetime import datetime, timedelta, timezone
import re


PATRON_THING = re.compile(r"caja-enigmas-[0-9]{2}")
PATRON_JUGADOR = re.compile(r"[a-z]{2,20}")
PATRON_FECHA = re.compile(
    r"[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}\.[0-9]{3}Z"
)
EPOCH = datetime(1970, 1, 1, tzinfo=timezone.utc)
# Último milisegundo representable por datetime (31/12/9999 UTC).
EPOCH_MAXIMO_MS = 253402300799999
RANGOS = {
    "distanciaCm": (2, 400), "luzPorcentaje": (0, 100),
    "idPartida": (1, None), "duracionMs": (0, 3600000),
    "intentos": (1, 99),
    "seq": (1, 2**32 - 1), "etapa": (1, 3), "errores": (0, 99),
    "desafiosCompletados": (0, 3), "tiempoRestanteS": (0, 180),
}
VALORES = {
    "desafio": ("memoria", "distancia", "luz"),
    "origen": ("voz", "edge", "nube"),
    "dificultad": ("facil", "normal", "dificil"),
    "cerradura": ("abierta", "cerrada"),
    "motivo": ("errores", "tiempo"),
}
CAMPOS_POR_EVENTO = {
    "partida_iniciada": ("idPartida", "origen", "dificultad"),
    "desafio_superado": ("idPartida", "desafio", "duracionMs", "intentos"),
    "desafio_fallado": ("idPartida", "desafio"),
    "partida_resuelta": ("idPartida", "duracionMs"),
    "cerradura": ("cerradura", "origen"),
    "pista": ("desafio", "origen"),
}
SENSORES = ("distanciaCm", "luzPorcentaje")
CAMPOS_LECTURA = (*SENSORES, "seq")
FINES_PARTIDA = ("partida_resuelta", "partida_perdida")
CAMPOS_FIN = ("duracionMs", "desafiosCompletados", "errores", "tiempoRestanteS")
CAMPOS_INTENTO = ("desafio", "etapa", "intentos", "errores", "metricas")
CAMPOS_POR_PARTIDA_V3 = {
    "partida_iniciada": ("origen", "orden"),
    "desafio_superado": (*CAMPOS_INTENTO, "duracionMs"),
    "desafio_fallado": CAMPOS_INTENTO,
    "partida_resuelta": CAMPOS_FIN,
    "partida_perdida": (*CAMPOS_FIN, "motivo", "desafio", "etapa"),
}
CAMPOS_NUEVOS = (
    "seq", "jugador", "orden", "etapa", "errores", "metricas",
    "desafiosCompletados", "tiempoRestanteS", "motivo",
)
CAMPOS_EVENTO_V2 = (
    "idPartida", "duracionMs", "intentos", "desafio", "origen", "dificultad",
    "cerradura",
)
CAMPOS_EVENTO = (*CAMPOS_EVENTO_V2, *CAMPOS_NUEVOS)
CLAVES_METRICAS = {
    "memoria": ("rondaMaxima", "aciertos", "tiempoRespuestaMedioMs"),
    "distancia": ("objetivosLogrados", "errorMedioMm",
                  "tiempoMedioObjetivoMs", "perdidasEstabilidad"),
    "luz": ("aciertos", "reaccionMediaMs", "reaccionMinimaMs",
            "reaccionMaximaMs", "anticipaciones", "tardias"),
}


class MensajeInvalido(ValueError):
    """Motivo controlado de descarte, sin incluir valores del publicador."""


def validar_entero(valor, campo, minimo, maximo=None):
    """Excluye bool, que Python considera una subclase de int."""
    if type(valor) is not int or valor < minimo:
        raise MensajeInvalido(f"{campo}: entero fuera de rango")
    if maximo is not None and valor > maximo:
        raise MensajeInvalido(f"{campo}: entero fuera de rango")


def fecha_desde_epoch_ms(epoch_ms):
    """Convierte sin floats para conservar exactamente los milisegundos."""
    validar_entero(epoch_ms, "tsRegla", 0, EPOCH_MAXIMO_MS)
    return EPOCH + timedelta(milliseconds=epoch_ms)


def leer_fecha_objeto(valor):
    """Exige fecha real y formato UTC con exactamente tres decimales."""
    if not isinstance(valor, str) or not PATRON_FECHA.fullmatch(valor):
        raise MensajeInvalido("tsObjeto: formato UTC con ms inválido")
    try:
        return datetime.fromisoformat(valor.replace("Z", "+00:00"))
    except ValueError:
        raise MensajeInvalido("tsObjeto: fecha inválida") from None


def seleccionar_campos(mensaje, campos):
    """Valida campos conocidos; nunca conserva atributos arbitrarios."""
    seleccion = {}
    for campo in campos:
        if campo not in mensaje:
            continue
        valor = mensaje[campo]
        if campo in RANGOS:
            validar_entero(valor, campo, *RANGOS[campo])
        elif campo == "jugador":
            if not isinstance(valor, str) or not PATRON_JUGADOR.fullmatch(valor):
                raise MensajeInvalido("jugador: nombre inválido")
        elif campo == "orden":
            desafios = VALORES["desafio"]
            if (not isinstance(valor, list) or len(valor) != len(desafios)
                    or not all(desafio in valor for desafio in desafios)):
                raise MensajeInvalido("orden: se requieren los tres desafíos")
            valor = list(valor)
        elif campo == "metricas":
            claves = CLAVES_METRICAS[seleccion["desafio"]]
            if not isinstance(valor, dict) or any(k not in claves for k in valor):
                raise MensajeInvalido("metricas: claves inválidas para el desafío")
            for medida in valor.values():
                validar_entero(medida, "metricas", *RANGOS["duracionMs"])
            valor = dict(valor)
        elif not isinstance(valor, str) or valor not in VALORES[campo]:
            raise MensajeInvalido(f"{campo}: valor inválido")
        seleccion[campo] = valor
    return seleccion


def validar_evento(mensaje, tipo):
    """Reconoce la transición de P4 al identificar campos exclusivos de v3."""
    if tipo in CAMPOS_POR_PARTIDA_V3 and (
        tipo == "partida_perdida" or any(k in mensaje for k in CAMPOS_NUEVOS)
    ):
        obligatorios = ("idPartida", "seq", "jugador", "dificultad",
                        *CAMPOS_POR_PARTIDA_V3[tipo])
        permitidos = obligatorios
    else:
        obligatorios = CAMPOS_POR_EVENTO[tipo]
        permitidos = CAMPOS_EVENTO_V2
        if tipo == "cerradura":
            permitidos = (*permitidos, "seq")
        if tipo == "pista" and "seq" in mensaje:
            raise MensajeInvalido("pista: el publicador no genera seq")
    for campo in obligatorios:
        if campo not in mensaje:
            raise MensajeInvalido(f"{campo}: campo obligatorio ausente")
    campos = seleccionar_campos(mensaje, permitidos)
    if tipo == "pista" and campos["origen"] != "voz":
        raise MensajeInvalido("pista: origen debe ser voz")
    if tipo == "partida_iniciada" and campos["origen"] not in ("edge", "voz"):
        raise MensajeInvalido("partida_iniciada: origen debe ser edge o voz")
    if "desafiosCompletados" in campos:
        completados = campos["desafiosCompletados"]
        if tipo == "partida_resuelta" and completados != RANGOS["etapa"][1]:
            raise MensajeInvalido("partida_resuelta: faltan desafíos superados")
        if tipo == "partida_perdida" and campos["etapa"] != completados + 1:
            raise MensajeInvalido("partida_perdida: etapa incoherente")
        if campos.get("motivo") == "tiempo" and campos["tiempoRestanteS"] != 0:
            raise MensajeInvalido("partida_perdida: el tiempo debe estar agotado")
    return campos


def validar_contenido(mensaje):
    """Reconoce las dos salidas SQL de §6, sin confundir tipo y tipoMensaje."""
    tipo = mensaje.get("tipo")
    if tipo == "lectura" and "tipoMensaje" not in mensaje:
        campos = seleccionar_campos(mensaje, CAMPOS_LECTURA)
        if not any(sensor in campos for sensor in SENSORES):
            raise MensajeInvalido("lectura: faltan sensores")
        return campos
    if (mensaje.get("tipoMensaje") != "evento"
            or not isinstance(tipo, str)
            or tipo not in (*CAMPOS_POR_EVENTO, "partida_perdida")):
        raise MensajeInvalido("tipo de mensaje desconocido")
    return validar_evento(mensaje, tipo)


def validar_mensaje(mensaje):
    """Devuelve una copia validada con los metadatos de la regla."""
    if not isinstance(mensaje, dict):
        raise MensajeInvalido("se esperaba un objeto JSON")
    nombre = mensaje.get("thingName")
    if not isinstance(nombre, str) or not PATRON_THING.fullmatch(nombre):
        raise MensajeInvalido("thingName: formato inválido")
    fecha_desde_epoch_ms(mensaje.get("tsRegla"))
    campos = validar_contenido(mensaje)
    campos.update(thingName=nombre, tsRegla=mensaje["tsRegla"],
                  tipo=mensaje["tipo"])
    if "tipoMensaje" in mensaje:
        campos["tipoMensaje"] = "evento"
    if "tsObjeto" in mensaje:
        leer_fecha_objeto(mensaje["tsObjeto"])
        campos["tsObjeto"] = mensaje["tsObjeto"]
    return campos
