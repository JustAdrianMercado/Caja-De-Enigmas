"""Agregaciones puras de las partidas terminadas y los eventos relacionados."""

from collections import Counter, defaultdict


DIFICULTADES = ("facil", "normal", "dificil")
DESAFIOS = ("memoria", "distancia", "luz")
ETAPAS = (1, 2, 3)
ORIGENES = ("voz", "edge", "nube")
CAMPOS_PARTIDA = ("idPartida", "jugador", "dificultad", "resultado",
                  "score", "tsFin", "duracionMs")
CAMPOS_ALERTA = ("thingName", "ts", "ultimaLectura", "minutosSinReporte", "tsGuardado")


def promedio(valores):
    return round(float(sum(valores) / len(valores)), 2) if valores else None


def porcentaje(numerador, denominador):
    return round(100 * numerador / denominador, 2) if denominador else None


def campos_publicos(registro, campos):
    return {campo: registro[campo] for campo in campos if campo in registro}


def agrupar_eventos(eventos):
    por_partida = defaultdict(list)
    vistos = set()
    for evento in eventos:
        secuencia = evento.get("seq")
        if secuencia is not None:
            if secuencia in vistos:
                continue
            vistos.add(secuencia)
        por_partida[evento.get("idPartida")].append(evento)
    return por_partida


def rendimiento(partidas, eventos_por_partida, desde, hasta, con_filtros):
    resultados = Counter((p["dificultad"], p["resultado"]) for p in partidas)
    ganadas = [p for p in partidas if p["resultado"] == "ganada"]
    ids_elegidos = {p["idPartida"] for p in partidas}
    origenes = Counter(
        e.get("origen")
        for id_partida, eventos in eventos_por_partida.items()
        if not con_filtros or id_partida in ids_elegidos
        for e in eventos if desde <= e["ts"].split("#", 1)[0] <= hasta
    )
    return {
        "partidas": len(partidas),
        "jugadores": len({p["jugador"] for p in partidas}),
        "ganadas": len(ganadas),
        "perdidas": len(partidas) - len(ganadas),
        "tasaVictoriaPorcentaje": porcentaje(len(ganadas), len(partidas)),
        "tiempoMedioVictoriaMs": promedio([p["duracionMs"] for p in ganadas]),
        "porDificultad": {
            d: {r: resultados[d, r] for r in ("ganada", "perdida")}
            for d in DIFICULTADES
        },
        "eventosPorOrigen": {origen: origenes[origen] for origen in ORIGENES},
    }


def orden_ranking(partida):
    return (-partida["score"], partida["duracionMs"], partida["tsFin"],
            partida["jugador"], partida["idPartida"])


def calcular_ranking(partidas):
    mejores = {d: {} for d in DIFICULTADES}
    for partida in partidas:
        por_jugador = mejores[partida["dificultad"]]
        jugador = partida["jugador"]
        anterior = por_jugador.get(jugador)
        if anterior is None or orden_ranking(partida) < orden_ranking(anterior):
            por_jugador[jugador] = partida
    return {
        dificultad: [
            {"puesto": puesto, **campos_publicos(p, CAMPOS_PARTIDA)}
            for puesto, p in enumerate(sorted(filas.values(), key=orden_ranking), 1)
        ]
        for dificultad, filas in mejores.items()
    }


def etapas_de_partida(partida, eventos):
    """Reconstruye etapas alcanzadas usando orden, eventos y fallo final."""
    inicio = next((e for e in eventos if e.get("evento") == "partida_iniciada"), {})
    completadas = partida["desafiosCompletados"]
    alcanzadas = completadas + int(partida["resultado"] == "perdida")
    etapas = {i: {"desafio": d} for i, d in enumerate(inicio.get("orden", ()), 1)
              if i <= alcanzadas}
    for evento in eventos:
        etapa = evento.get("etapa")
        if etapa not in ETAPAS or evento.get("evento") not in (
            "desafio_superado", "desafio_fallado",
        ):
            continue
        etapa = int(etapa)
        anterior = etapas.get(etapa, {})
        if (evento["evento"] == "desafio_superado"
                or anterior.get("evento") != "desafio_superado"):
            etapas[etapa] = evento
    if partida["resultado"] == "perdida" and partida.get("etapa") in ETAPAS:
        etapas.setdefault(int(partida["etapa"]), {"desafio": partida.get("desafio")})
    for etapa, evento in etapas.items():
        if evento.get("desafio") in DESAFIOS:
            completo = etapa <= completadas or evento.get("evento") == "desafio_superado"
            yield etapa, completo, evento


def estadisticas_desafio(muestras):
    completadas = [datos for completo, datos in muestras if completo]
    metricas = defaultdict(list)
    for _, datos in muestras:
        for nombre, valor in datos.get("metricas", {}).items():
            metricas[nombre].append(valor)
    return {
        "intentadas": len(muestras),
        "completadas": len(completadas),
        "tasaExitoPorcentaje": porcentaje(len(completadas), len(muestras)),
        "tiempoMedioMs": promedio([datos["duracionMs"] for datos in completadas
                                   if "duracionMs" in datos]),
        "metricasPromedio": {nombre: promedio(valores) for nombre, valores in metricas.items()},
    }


def progreso(partidas, eventos_por_partida):
    muestras = defaultdict(list)
    for partida in partidas:
        for etapa, completo, datos in etapas_de_partida(
            partida, eventos_por_partida[partida["idPartida"]]
        ):
            muestras[datos["desafio"], etapa].append((completo, datos))
    por_etapa = []
    for etapa in ETAPAS:
        cantidad = sum(p["desafiosCompletados"] >= etapa for p in partidas)
        por_etapa.append({
            "etapa": etapa, "completadas": cantidad,
            "porcentajeCompletado": porcentaje(cantidad, len(partidas)),
        })
    por_desafio = {}
    for desafio in DESAFIOS:
        todas = [muestra for etapa in ETAPAS for muestra in muestras[desafio, etapa]]
        por_desafio[desafio] = estadisticas_desafio(todas)
        por_desafio[desafio]["porEtapa"] = [
            {"etapa": etapa, **estadisticas_desafio(muestras[desafio, etapa])}
            for etapa in ETAPAS
        ]
    return {"porEtapa": por_etapa, "porDesafio": por_desafio}


def evolucion(partidas, eventos_por_partida, jugador):
    if not jugador:
        return None
    cronologia = sorted(partidas, key=lambda p: (p["tsFin"], p["idPartida"]))
    record = min(partidas, key=orden_ranking, default=None)
    return {
        "jugador": jugador,
        "partidas": [campos_publicos(p, CAMPOS_PARTIDA) for p in cronologia],
        "record": campos_publicos(record, CAMPOS_PARTIDA) if record else None,
        "porDesafio": progreso(partidas, eventos_por_partida)["porDesafio"],
    }
