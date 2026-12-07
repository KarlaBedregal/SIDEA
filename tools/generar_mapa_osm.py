"""Regenera assets/mapa_arequipa.png y assets/mapa_bbox.txt uniendo teselas de OpenStreetMap.

Uso (desde la raíz del repo):  python tools/generar_mapa_osm.py
Requiere Pillow. Descarga 72 teselas (zoom 13) UNA sola vez, de a una y con pausa, para
respetar la política de uso de tile.openstreetmap.org. El resultado está en Web Mercator,
la misma proyección que MapaArequipa::proyectar(), por eso nodos y fondo coinciden.
El mapa se muestra con la atribución "© OpenStreetMap contributors" (exigida por la licencia).
"""
import io
import math
import time
import urllib.request
from pathlib import Path

from PIL import Image

ZOOM = 13
X0, X1 = 2464, 2471   # columnas de teselas: Uchumayo/Yura (oeste) → Chiguata (este)
Y0, Y1 = 4470, 4478   # filas de teselas: Yura (norte) → Yarabamba (sur)
UA = "SIDEA-proyecto-curso/1.0 (simulador academico de despacho de emergencias, UNSA)"
RAIZ = Path(__file__).resolve().parent.parent


def latitud(y: int) -> float:
    return math.degrees(math.atan(math.sinh(math.pi * (1 - 2 * y / 2 ** ZOOM))))


def longitud(x: int) -> float:
    return x / 2 ** ZOOM * 360 - 180


def main() -> None:
    imagen = Image.new("RGB", ((X1 - X0 + 1) * 256, (Y1 - Y0 + 1) * 256))
    for x in range(X0, X1 + 1):
        for y in range(Y0, Y1 + 1):
            url = f"https://tile.openstreetmap.org/{ZOOM}/{x}/{y}.png"
            with urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": UA}),
                                        timeout=20) as respuesta:
                tesela = Image.open(io.BytesIO(respuesta.read())).convert("RGB")
            imagen.paste(tesela, ((x - X0) * 256, (y - Y0) * 256))
            time.sleep(0.5)
    imagen.save(RAIZ / "assets" / "mapa_arequipa.png", optimize=True)
    # Formato que lee MapaWidget: latNW lonNW latSE lonSE
    bbox = f"{latitud(Y0)} {longitud(X0)} {latitud(Y1 + 1)} {longitud(X1 + 1)}\n"
    (RAIZ / "assets" / "mapa_bbox.txt").write_text(bbox, encoding="ascii")
    print("Mapa", imagen.size, "bbox:", bbox.strip())


if __name__ == "__main__":
    main()
