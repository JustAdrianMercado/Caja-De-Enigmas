"""Cálculo puro del score de la sección 9.4."""

from decimal import Decimal, ROUND_HALF_UP

from validacion import RANGOS, validar_entero


PUNTOS_POR_DESAFIO = 100
PUNTOS_POR_ERROR = 10
BONO_VICTORIA = 50
MULTIPLICADORES = {
    "facil": Decimal("1"),
    "normal": Decimal("1.5"),
    "dificil": Decimal("2"),
}


def calcular_score(dificultad, es_ganada, desafios_completados, errores,
                   tiempo_restante_s):
    """Aplica multiplicador y redondeo decimal sobre la base y el bono."""
    if not isinstance(dificultad, str) or dificultad not in MULTIPLICADORES:
        raise ValueError("dificultad inválida")
    if type(es_ganada) is not bool:
        raise ValueError("se requiere un resultado booleano")
    validar_entero(desafios_completados, "desafiosCompletados",
                   *RANGOS["desafiosCompletados"])
    validar_entero(errores, "errores", *RANGOS["errores"])
    validar_entero(tiempo_restante_s, "tiempoRestanteS", *RANGOS["tiempoRestanteS"])
    base = PUNTOS_POR_DESAFIO * desafios_completados - PUNTOS_POR_ERROR * errores
    bono = BONO_VICTORIA + tiempo_restante_s if es_ganada else 0
    bruto = (base + bono) * MULTIPLICADORES[dificultad]
    return max(0, int(bruto.to_integral_value(rounding=ROUND_HALF_UP)))
