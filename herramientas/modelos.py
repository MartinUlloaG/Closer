import json
import math
from pathlib import Path

CARPETA = Path(__file__).resolve().parents[1] / "perfiles" / "comunitarios"


def respuesta(graves, agudos, picos, referencia="otro"):
    def amplitud(hz):
        nivel = -10 * math.log10(1 + (graves / hz) ** 4)
        nivel -= 10 * math.log10(1 + (hz / agudos) ** 6)
        for centro, db, ancho in picos:
            nivel += db * math.exp(-0.5 * (math.log2(hz / centro) / ancho) ** 2)
        return nivel

    centro = amplitud(1000)
    hz = sorted({round(20 * 2 ** (i / 6), 2) for i in range(60)} | {1000, 20000})
    return dict(referencia=referencia, normalizada_en_hz=1000,
                puntos=[[f, round(max(-72, amplitud(f) - centro), 2)] for f in hz])


def modelo(identificador, nombre, categoria, curva, nota, *, mono=False, variante=None, estudio=False):
    datos = dict(formato="1", id=identificador, nombre=nombre, categoria=categoria,
                 roles=["oyente", "escucha"] if estudio else ["oyente"],
                 nivel="comunitario", curva=curva, limites=dict(mono=mono),
                 medicion=dict(equipo="Modelo genérico", metodo="Filtros analíticos"),
                 fuente=dict(tipo="modelo", licencia="CC-BY-SA-4.0"),
                 autores=[dict(nombre="Closer")], notas=nota)
    if variante:
        clave, etiqueta, alternativa = variante
        datos["variantes"] = [dict(id=clave, nombre=etiqueta, curva=alternativa)]
    return datos


def modelos():
    yield modelo("movil-mono", "Celular · mono", "telefono",
                 respuesta(610, 10500, [(3300, 5, 0.92)]),
                 "Comprueba si la voz y los armónicos del bajo sobreviven a la suma a mono.", mono=True)
    yield modelo("movil-estereo", "Celular · estéreo", "telefono",
                 respuesta(420, 13400, [(2650, 3, 1.1)]),
                 "Permite comparar la voz con cajas y sintetizadores en la zona de presencia.",
                 variante=("brillante", "Más presencia", respuesta(470, 12100, [(4100, 6, 0.95)])))
    yield modelo("movil-compacto", "Celular · parlante pequeño", "telefono",
                 respuesta(780, 8700, [(2200, 4, 0.7), (5500, 2, 0.5)]),
                 "Prueba extrema para arreglos que dependen del subgrave.", mono=True)
    yield modelo("boton-abierto", "Audífonos · de botón", "audifono",
                 respuesta(90, 15300, [(2700, 2, 0.9), (6200, -2, 0.56)]),
                 "Compara un ajuste estable con una fuga en graves.",
                 variante=("suelto", "Ajuste suelto", respuesta(190, 15300, [(2700, 2, 0.9), (6200, -2, 0.56)])))
    yield modelo("in-ear", "Audífonos · in-ear", "audifono",
                 respuesta(22, 16600, [(92, 4, 1.6), (2850, 1.5, 0.8), (8300, 2, 0.3)]),
                 "Revisa cómo compiten el bombo y el bajo al cambiar el sellado.",
                 variante=("fuga", "Sello parcial", respuesta(109, 16600, [(2850, 1.5, 0.8), (8300, 2, 0.3)])))
    yield modelo("estudio-cerrado", "Audífonos · estudio cerrado", "audifono",
                 respuesta(16, 18500, [(126, 2.4, 1.25), (2600, -1.3, 0.7), (7200, 2, 0.55)]),
                 "Coloración leve para comparar con escucha neutra.", estudio=True)
    yield modelo("campo-cercano", "Monitores · campo cercano", "monitor",
                 respuesta(66, 19500, [(140, 2.5, 0.8), (2100, -1.1, 0.7), (5800, 1.4, 0.7)]),
                 "El grave de tu sala puede dominar el del monitor.", estudio=True)


if __name__ == "__main__":
    for perfil in modelos():
        (CARPETA / (perfil["id"] + ".json")).write_text(
            json.dumps(perfil, ensure_ascii=False, indent=2) + "\n", encoding="utf-8", newline="\n")
