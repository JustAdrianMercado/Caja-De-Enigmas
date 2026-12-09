"""Compara Serial con un Query completo de DynamoDB sin acceder a AWS."""

import argparse
from collections import Counter
from datetime import datetime, timezone
import json
from pathlib import Path
from statistics import mean


UMBRAL_LATENCIA_MS = 5000
MICROSEGUNDOS_POR_MS = 1000
EPOCH = datetime(1970, 1, 1, tzinfo=timezone.utc)


def leer_serial(ruta):
    """Extrae solo eventos y reportes con sensores que pasan por las reglas."""
    secuencias = []
    for numero, linea in enumerate(ruta.read_text(encoding="utf-8-sig").splitlines(), 1):
        if "Evento: " in linea:
            texto = linea.split("Evento: ", 1)[1]
            mensaje = json.loads(texto)
        elif "Shadow: reportado " in linea:
            texto = linea.split("Shadow: reportado ", 1)[1]
            mensaje = json.loads(texto)["state"]["reported"]
            if not {"distanciaCm", "luzPorcentaje"}.intersection(mensaje):
                continue
        else:
            continue
        seq = mensaje.get("seq")
        if type(seq) is not int or seq < 1:
            raise ValueError(f"Falta un seq v3 válido en la línea {numero} de Serial.")
        secuencias.append(seq)
    if not secuencias:
        raise ValueError("El registro Serial no contiene mensajes v3 medibles.")
    return secuencias


def leer_historico(ruta, thing):
    """Lee la forma tipada de aws dynamodb query --output json."""
    datos = json.loads(ruta.read_text(encoding="utf-8-sig"))
    if datos.get("LastEvaluatedKey") or datos.get("NextToken"):
        raise ValueError("Exportación incompleta. Incluye todas las páginas de Query.")
    campos = {"seq", "tsRegla", "tsGuardado", "tsObjeto", "thingName"}
    for item in datos["Items"]:
        if item["thingName"]["S"] != thing or "seq" not in item:
            continue
        yield {
            campo: int(valor["N"]) if "N" in valor else valor["S"]
            for campo, valor in item.items() if campo in campos
        }


def calcular_latencia(deltas_ms):
    if not deltas_ms:
        return {"muestras": 0}
    return {
        "muestras": len(deltas_ms), "mediaMs": round(mean(deltas_ms), 2),
        "maximoMs": max(deltas_ms),
        "superan5s": sum(delta > UMBRAL_LATENCIA_MS for delta in deltas_ms),
    }


def fecha_ms(texto):
    intervalo = datetime.fromisoformat(texto) - EPOCH
    return intervalo // (datetime.resolution * MICROSEGUNDOS_POR_MS)


def comparar(secuencias, items):
    esperados = Counter(secuencias)
    encontrados = Counter(item["seq"] for item in items)
    latencias_objeto_ms, latencias_regla_ms = [], []
    sin_hora_objeto, latencias_negativas = [], []
    for item in items:
        seq = item["seq"]
        if seq not in esperados or encontrados[seq] != 1:
            continue
        guardado_ms = item["tsGuardado"]
        delta_regla_ms = guardado_ms - item["tsRegla"]
        delta_objeto_ms = None
        if "tsObjeto" in item:
            delta_objeto_ms = guardado_ms - fecha_ms(item["tsObjeto"])
        else:
            sin_hora_objeto.append(seq)
        if delta_regla_ms < 0 or (delta_objeto_ms is not None and delta_objeto_ms < 0):
            latencias_negativas.append(seq)
            continue
        latencias_regla_ms.append(delta_regla_ms)
        if delta_objeto_ms is not None:
            latencias_objeto_ms.append(delta_objeto_ms)
    return {
        "seqUnicosSerial": len(esperados), "seqUnicosDynamoDB": len(encontrados),
        "coincidenciasUnoAUno": sum(
            cantidad == 1 and encontrados[seq] == 1
            for seq, cantidad in esperados.items()
        ),
        "faltantes": sorted(esperados.keys() - encontrados.keys()),
        "sinCorrespondenciaSerial": sorted(encontrados.keys() - esperados.keys()),
        "duplicadosSerial": {seq: n for seq, n in sorted(esperados.items()) if n > 1},
        "duplicadosDynamoDB": {seq: n for seq, n in sorted(encontrados.items()) if n > 1},
        "sinTsObjeto": sorted(sin_hora_objeto),
        "latenciasNegativas": sorted(latencias_negativas),
        "objetoAGuardado": calcular_latencia(latencias_objeto_ms),
        "reglaAGuardado": calcular_latencia(latencias_regla_ms),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--thing", required=True)
    parser.add_argument("--serial", type=Path, required=True)
    parser.add_argument("--historico", type=Path, required=True)
    argumentos = parser.parse_args()
    reporte = comparar(
        leer_serial(argumentos.serial),
        list(leer_historico(argumentos.historico, argumentos.thing)),
    )
    print(json.dumps(reporte, ensure_ascii=True, indent=2))


if __name__ == "__main__":
    main()
