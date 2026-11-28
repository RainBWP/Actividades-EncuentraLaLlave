"""Convierte las Sofia Sans variables (WOFF2) en TTF estáticos que GDI puede usar.

Uso (requiere: pip install fonttools brotli; opcional: pip install ttfautohint-py):
    python fonts/convertir.py

Si ttfautohint-py está instalado, las fuentes se pasan por ttfautohint para que GDI
las dibuje nítidas en tamaños chicos.

Genera en fonts/:
    SofiaSans-ExtraBlack.ttf        peso 1000  (título del encabezado)
    SofiaSans-Black.ttf             peso 900   (títulos)
    SofiaSans-Regular.ttf           peso 400   (kicker del encabezado)
    SofiaSansCondensed-Regular.ttf  peso 400   (texto)
    SofiaSansCondensed-Bold.ttf     peso 700   (botones y resaltados)
Licencia: SIL OFL 1.1 (ver SofiaSans-OFL.txt). Sofia Sans no tiene nombre reservado.
"""
import io
import os
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont

try:
    import ttfautohint
except ImportError:
    ttfautohint = None

AQUI = os.path.dirname(os.path.abspath(__file__))

# (origen, peso, familia GDI, subfamilia, archivo de salida)
INSTANCIAS = [
    ("sofia-sans-latin.woff2", 1000, "Sofia Sans ExtraBlack", "Regular", "SofiaSans-ExtraBlack.ttf"),
    ("sofia-sans-latin.woff2", 900, "Sofia Sans Black", "Regular", "SofiaSans-Black.ttf"),
    ("sofia-sans-latin.woff2", 400, "Sofia Sans", "Regular", "SofiaSans-Regular.ttf"),
    ("sofia-sans-condensed-latin.woff2", 400, "Sofia Sans Condensed", "Regular", "SofiaSansCondensed-Regular.ttf"),
    ("sofia-sans-condensed-latin.woff2", 700, "Sofia Sans Condensed", "Bold", "SofiaSansCondensed-Bold.ttf"),
]


def poner_nombres(f, familia, sub, peso):
    nombre = f["name"]
    completo = familia if sub == "Regular" else f"{familia} {sub}"
    postscript = completo.replace(" ", "")
    for nid in (16, 17, 21, 22, 25):          # quita nombres tipográficos/variables
        nombre.removeNames(nameID=nid)
    for nid, texto in ((1, familia), (2, sub), (3, f"{postscript};estatico"), (4, completo), (6, postscript)):
        nombre.setName(texto, nid, 3, 1, 0x409)
        nombre.removeNames(nameID=nid, platformID=1)
    os2 = f["OS/2"]
    os2.usWeightClass = peso
    bold = sub == "Bold"
    os2.fsSelection = (os2.fsSelection & ~0b1100001) | (0b100000 if bold else 0b1000000)
    f["head"].macStyle = 1 if bold else 0


for origen, peso, familia, sub, salida in INSTANCIAS:
    f = TTFont(os.path.join(AQUI, origen))
    f = instantiateVariableFont(f, {"wght": peso}, updateFontNames=False)
    f.flavor = None
    for tabla in ("STAT", "MVAR", "HVAR"):
        if tabla in f:
            del f[tabla]
    poner_nombres(f, familia, sub, peso)
    destino = os.path.join(AQUI, salida)
    if ttfautohint:
        buf = io.BytesIO()
        f.save(buf)
        datos = ttfautohint.ttfautohint(in_buffer=buf.getvalue(), windows_compatibility=True,
                                        hint_composites=True)
        with open(destino, "wb") as out:
            out.write(datos)
    else:
        f.save(destino)
    print(f"{salida}: {familia} / {sub} ({peso}){' + hinting' if ttfautohint else ''}")
