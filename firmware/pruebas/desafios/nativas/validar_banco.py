"""Ejecuta el banco integrado en PC y valida su JSON con el código de almacenamiento."""

import itertools
import json
from pathlib import Path
import subprocess
import sys
import tempfile


RAIZ = Path(__file__).resolve().parents[4]
NATIVAS = Path(__file__).resolve().parent
FUENTES = RAIZ / "firmware/src"
ARDUINO_JSON = RAIZ / "firmware/pruebas/.pio/libdeps/desafios/ArduinoJson/src"
sys.path.insert(0, str(RAIZ / "lambda-almacenamiento"))

from enriquecimiento import construir_item, construir_partida  # noqa: E402
from validacion import validar_mensaje  # noqa: E402


METRICAS = {
    "memoria": {"rondaMaxima", "aciertos", "tiempoRespuestaMedioMs"},
    "distancia": {"objetivosLogrados", "errorMedioMm", "tiempoMedioObjetivoMs",
                  "perdidasEstabilidad"},
    "luz": {"aciertos", "reaccionMediaMs", "reaccionMinimaMs", "reaccionMaximaMs",
            "anticipaciones", "tardias"},
}
NOMBRES = {"m": "memoria", "d": "distancia", "l": "luz"}
DIFICULTADES = {"facil": (3, 1, 3), "normal": (5, 2, 5), "dificil": (7, 3, 7)}
TS_REGLA_MS = 1_800_000_000_000
PREFIJO_EVENTO = "Evento: "


def compilar(destino):
    modulos = (
        "CerraduraServo", "ConsolaSerial", "DesafioDistancia", "DesafioLuz", "DesafioMemoria",
        "EstadoShadow", "EventoJson", "GeneradorAleatorioEsp32", "IndicadorLeds",
        "ParametrosJuego", "PartidaEnigmas", "Pulsador", "SensorDistancia", "SensorLuz",
    )
    subprocess.run([
        "g++", "-std=gnu++14", "-Wall", "-Wextra", "-Werror",
        "-I", str(NATIVAS), "-I", "firmware/include", "-I", str(ARDUINO_JSON),
        str(NATIVAS / "test_banco.cpp"), "firmware/pruebas/desafios/main.cpp",
        *(str(FUENTES / f"{modulo}.cpp") for modulo in modulos),
        "-o", str(destino),
    ], cwd=RAIZ, check=True)


def ejecutar(binario, *argumentos):
    resultado = subprocess.run([str(binario), *argumentos], text=True, encoding="utf-8",
                               stdout=subprocess.PIPE, check=True)
    eventos = []
    for linea in resultado.stdout.splitlines():
        if not linea.startswith(PREFIJO_EVENTO):
            continue
        payload = json.loads(linea[len(PREFIJO_EVENTO):])
        assert payload["seq"] == len(eventos) + 1
        # Reproduce la proyección de la regla CajaEnigmasEventos.
        entrega = dict(payload, tipoMensaje="evento", thingName="caja-enigmas-01",
                       tsRegla=TS_REGLA_MS)
        item = construir_item(validar_mensaje(entrega), TS_REGLA_MS)
        assert item["evento"] == payload["tipo"]
        assert item["seq"] == payload["seq"]
        if "metricas" in payload:
            assert set(payload["metricas"]) == METRICAS[payload["desafio"]]
            assert item["metricas"] == payload["metricas"]
        eventos.append(payload)
    assert eventos, resultado.stdout
    return eventos, resultado.stdout


def partida_ganada(binario, orden, dificultad):
    eventos, salida = ejecutar(binario, "ganada", orden, dificultad)
    nombres = [NOMBRES[letra] for letra in orden]
    rondas, objetivos, aciertos = DIFICULTADES[dificultad]
    assert [evento["tipo"] for evento in eventos] == [
        "cerradura", "partida_iniciada", *(["desafio_superado"] * 3),
        "cerradura", "partida_resuelta",
    ]
    assert eventos[0]["cerradura"] == "cerrada"
    assert eventos[-2]["cerradura"] == "abierta"
    assert eventos[1]["orden"] == nombres
    assert eventos[1]["dificultad"] == dificultad
    assert "desafio=memoria" in salida and "desafio=distancia" in salida and "desafio=luz" in salida
    for etapa, evento in enumerate(eventos[2:5], start=1):
        assert evento["desafio"] == nombres[etapa - 1]
        assert evento["etapa"] == etapa and evento["intentos"] == 1
        assert evento["dificultad"] == dificultad
        metricas = evento["metricas"]
        if evento["desafio"] == "memoria":
            assert evento["errores"] == 1
            assert metricas["rondaMaxima"] == rondas
            assert metricas["aciertos"] == rondas * (rondas + 1) // 2 + 1
            assert metricas["tiempoRespuestaMedioMs"] == 50
        elif evento["desafio"] == "luz":
            assert evento["errores"] == 1
            assert metricas["aciertos"] == aciertos
            assert metricas["anticipaciones"] == 1 and metricas["tardias"] == 0
            for campo in ("reaccionMinimaMs", "reaccionMediaMs", "reaccionMaximaMs"):
                assert metricas[campo] == 120
        else:
            assert evento["errores"] == 0
            assert metricas["objetivosLogrados"] == objetivos
            assert metricas["errorMedioMm"] == 0 and metricas["perdidasEstabilidad"] == 0
    final = eventos[-1]
    assert final["desafiosCompletados"] == 3 and final["errores"] == 2
    assert 0 < final["duracionMs"] < 180_000 and final["tiempoRestanteS"] > 0
    resumen = resumen_de_almacenamiento(final)
    puntos = 330 + final["tiempoRestanteS"]
    esperado = {"facil": puntos, "normal": (3 * puntos + 1) // 2, "dificil": 2 * puntos}
    assert resumen["score"] == esperado[dificultad]


def resumen_de_almacenamiento(evento):
    mensaje = validar_mensaje(dict(evento, tipoMensaje="evento", thingName="caja-enigmas-01",
                                    tsRegla=TS_REGLA_MS))
    return construir_partida(construir_item(mensaje, TS_REGLA_MS))


def perdida_por_errores(binario, caso, desafio):
    eventos, _ = ejecutar(binario, caso)
    assert [evento["tipo"] for evento in eventos] == [
        "cerradura", "partida_iniciada", "desafio_fallado", "partida_perdida",
    ]
    fallo, perdida = eventos[-2:]
    assert eventos[0]["cerradura"] == "cerrada"
    assert fallo["desafio"] == desafio and fallo["etapa"] == 1
    assert fallo["intentos"] == 1 and fallo["errores"] == 2
    assert perdida["motivo"] == "errores" and perdida["errores"] == 2
    assert perdida["desafiosCompletados"] == 0
    assert resumen_de_almacenamiento(perdida)["score"] == 0


def perdida_por_tiempo(binario):
    eventos, salida = ejecutar(binario, "tiempo")
    assert [evento["tipo"] for evento in eventos] == [
        "cerradura", "partida_iniciada", "desafio_superado", "partida_perdida",
    ]
    assert eventos[0]["cerradura"] == "cerrada"
    assert eventos[-2]["desafio"] == "distancia"
    assert "tiempoRestanteS=0 erroresDesafioActivo=1" in salida
    final = eventos[-1]
    assert final["motivo"] == "tiempo" and final["desafio"] == "memoria"
    assert final["etapa"] == 2 and final["desafiosCompletados"] == 1
    assert final["duracionMs"] == 180_000 and final["tiempoRestanteS"] == 0
    assert final["errores"] in (0, 1)
    score_reportado = resumen_de_almacenamiento(final)["score"]
    score_con_error_activo = resumen_de_almacenamiento(dict(final, errores=1))["score"]
    assert score_con_error_activo == 90
    if final["errores"] == 0:
        assert score_reportado == 100
        print("Discrepancia reproducida: 1 error activo, evento final con 0. Score: 100 en vez de 90.")
    else:
        assert score_reportado == 90
        print("El orquestador ya incorpora el error activo al vencer el tiempo.")


def reinicio_y_modo_manual(binario):
    eventos, salida = ejecutar(binario, "reinicio")
    assert [evento["tipo"] for evento in eventos] == ["cerradura", "partida_iniciada"] * 3
    assert all(evento["cerradura"] == "cerrada" for evento in eventos[::2])
    assert [evento["idPartida"] for evento in eventos[1::2]] == [1, 2, 3]
    assert [evento["dificultad"] for evento in eventos[1::2]] == ["normal", "dificil", "dificil"]
    assert len({tuple(evento["orden"]) for evento in eventos[1::2]}) == 3
    assert "dificultad=normal dificultadConfigurada=dificil" in salida
    assert "en_curso modo=juego desafio=luz dificultad=dificil dificultadConfigurada=dificil " \
           "tiempoRestanteS=180 erroresDesafioActivo=0" in salida
    assert "esperando modo=manual desafio=ninguno" in salida
    assert "abrir y cerrar solo funcionan en modo manual" in salida
    assert salida.count("Cerradura: abierta") == 1


def main():
    with tempfile.TemporaryDirectory(prefix="caja-desafios-") as carpeta:
        binario = Path(carpeta) / "test-banco"
        compilar(binario)
        for indice, orden in enumerate(itertools.permutations(NOMBRES)):
            dificultad = tuple(DIFICULTADES)[indice % len(DIFICULTADES)]
            partida_ganada(binario, "".join(orden), dificultad)
        perdida_por_errores(binario, "fallo-memoria", "memoria")
        perdida_por_errores(binario, "fallo-luz", "luz")
        perdida_por_tiempo(binario)
        reinicio_y_modo_manual(binario)
    print("Banco integrado: 10 escenarios aprobados y eventos validados con el código de almacenamiento.")


if __name__ == "__main__":
    main()
