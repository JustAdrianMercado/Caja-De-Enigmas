"""Genera y verifica el ZIP de despliegue para Lambda con Python 3.12."""

import ast
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile


CARPETA = Path(__file__).resolve().parent
ARCHIVOS = (
    "lambda_function.py",
    "indicadores.py",
    "servicios/__init__.py",
    "servicios/repositorio_reportes.py",
)
DESTINO = CARPETA / "dist" / "caja-enigmas-reportes.zip"


def preparar_paquete():
    """Empaqueta los módulos de ejecución con el handler en la raíz."""
    for nombre in ARCHIVOS:
        ast.parse(
            (CARPETA / nombre).read_text(encoding="utf-8"),
            filename=nombre,
            feature_version=(3, 12),
        )
    DESTINO.parent.mkdir(exist_ok=True)
    with ZipFile(DESTINO, "w", compression=ZIP_DEFLATED) as paquete:
        for nombre in ARCHIVOS:
            paquete.write(CARPETA / nombre, arcname=nombre)
    with ZipFile(DESTINO) as paquete:
        if paquete.testzip() is not None:
            raise RuntimeError("Falló la verificación de integridad del ZIP.")
        if set(paquete.namelist()) != set(ARCHIVOS):
            raise RuntimeError("El ZIP contiene archivos inesperados.")
    return DESTINO


if __name__ == "__main__":
    print(preparar_paquete())
